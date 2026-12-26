#include "sandbox.h"
#include "avcheck.h"
#include "localcert.h"
#include "paths.h"

#include <algorithm>

#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <unistd.h>

namespace uqexec {

Host Host::current()
{
    const QProcessEnvironment e = QProcessEnvironment::systemEnvironment();
    Host h;
    h.home = QDir::homePath();
    h.user = e.value(QStringLiteral("USER"));
    h.uid = getuid();
    h.runtimeDir = e.value(QStringLiteral("XDG_RUNTIME_DIR"));
    h.waylandDisplay = e.value(QStringLiteral("WAYLAND_DISPLAY"));
    h.x11Display = e.value(QStringLiteral("DISPLAY"));
    h.xauthority = e.value(QStringLiteral("XAUTHORITY"));
    for (const QString &k : e.keys()) {
        if (k == QLatin1String("LANG") || k.startsWith(QLatin1String("LC_")) || k == QLatin1String("TZ") ||
            k == QLatin1String("XDG_CURRENT_DESKTOP") || k == QLatin1String("XDG_SESSION_TYPE") ||
            k == QLatin1String("TERM") || k == QLatin1String("UQEXEC_DEBUG"))
            h.passEnv.insert(k, e.value(k));
    }
    h.exists = [](const QString &p) { return QFileInfo::exists(p); };
    h.glob = [](const QString &pattern) {
        const QFileInfo fi(pattern);
        QStringList out;
        for (const QString &n : QDir(fi.path()).entryList({fi.fileName()}, QDir::System | QDir::Files | QDir::Dirs))
            out.append(fi.path() + u'/' + n);
        return out;
    };
    return h;
}

namespace {
struct Builder {
    QStringList a;
    const Host &host;
    void add(std::initializer_list<QString> xs) { for (const QString &x : xs) a.append(x); }
    void bind(const QString &opt, const QString &path, const QString &dest = QString())
    {
        if (!path.isEmpty() && host.exists(path))
            add({opt, path, dest.isEmpty() ? path : dest});
    }
    void env(const QString &k, const QString &v) { add({QStringLiteral("--setenv"), k, v}); }
};

// "X0" from ":0" or ":0.0"; "" when DISPLAY is a TCP address.
QString x11Socket(const QString &display)
{
    if (!display.startsWith(u':'))
        return QString();
    const QString n = display.mid(1).section(u'.', 0, 0);
    return n.isEmpty() ? QString() : QStringLiteral("/tmp/.X11-unix/X") + n;
}
} // namespace

QStringList bwrapArgs(const AppRecord &app, const Host &host, const Command &cmd)
{
    const Perms &p = app.perms;
    const QString run = QStringLiteral("/run/user/%1").arg(host.uid);
    Builder b{{QStringLiteral("bwrap")}, host};
    b.add({QStringLiteral("--die-with-parent"), QStringLiteral("--new-session"),
           QStringLiteral("--unshare-ipc"), QStringLiteral("--unshare-uts"), QStringLiteral("--unshare-cgroup-try")});
    if (!p.network)
        b.add({QStringLiteral("--unshare-net")});
    // In the app's process room, /proc is a new one that shows the room and nothing else.
    const bool room = host.userNs >= 0 && host.pidNs >= 0;
    if (room)
        b.add({QStringLiteral("--userns"), QString::number(host.userNs), QStringLiteral("--pidns"), QString::number(host.pidNs)});

    // The system, read-only, and the usual merged-/usr links.
    b.add({QStringLiteral("--ro-bind"), QStringLiteral("/usr"), QStringLiteral("/usr"),
           QStringLiteral("--symlink"), QStringLiteral("usr/bin"), QStringLiteral("/bin"),
           QStringLiteral("--symlink"), QStringLiteral("usr/bin"), QStringLiteral("/sbin"),
           QStringLiteral("--symlink"), QStringLiteral("usr/lib"), QStringLiteral("/lib"),
           QStringLiteral("--symlink"), QStringLiteral("usr/lib"), QStringLiteral("/lib64"),
           QStringLiteral("--ro-bind"), QStringLiteral("/etc"), QStringLiteral("/etc")});
    if (room)
        b.add({QStringLiteral("--proc"), QStringLiteral("/proc")});
    else
        b.add({cmd.nestsSandbox ? QStringLiteral("--bind") : QStringLiteral("--ro-bind"), QStringLiteral("/proc"), QStringLiteral("/proc")});
    b.add({QStringLiteral("--ro-bind"), QStringLiteral("/sys"), QStringLiteral("/sys"),
           QStringLiteral("--dev"), QStringLiteral("/dev"),
           QStringLiteral("--tmpfs"), QStringLiteral("/run"),
           QStringLiteral("--perms"), QStringLiteral("0700"), QStringLiteral("--dir"), run,
           QStringLiteral("--bind"), app.dir() + QStringLiteral("/tmp"), QStringLiteral("/tmp")});
    if (p.gpu) {
        b.bind(QStringLiteral("--dev-bind"), QStringLiteral("/dev/dri"));
        // NVIDIA's own driver opens /dev/nvidia0, nvidiactl, nvidia-modeset and nvidia-uvm
        // besides /dev/dri; without them Vulkan and OpenGL on that GPU fail (as in Flatpak).
        for (const QString &n : host.glob(QStringLiteral("/dev/nvidia*")))
            b.bind(QStringLiteral("--dev-bind"), n);
    }
    if (p.camera) {
        // Wine's DirectShow capture (qcap) reads V4L2: real webcams and v4l2loopback devices
        // such as OBS's virtual camera.
        for (const QString &v : host.glob(QStringLiteral("/dev/video*")))
            b.bind(QStringLiteral("--dev-bind"), v);
        for (const QString &m : host.glob(QStringLiteral("/dev/media*")))
            b.bind(QStringLiteral("--dev-bind"), m);
    }
    if (p.serial) {
        // Wine shows these as COM ports (USB dongles, Arduinos, radios).
        for (const QString &t : host.glob(QStringLiteral("/dev/ttyUSB*")) + host.glob(QStringLiteral("/dev/ttyACM*")))
            b.bind(QStringLiteral("--dev-bind"), t);
    }
    if (p.input) {
        b.bind(QStringLiteral("--dev-bind"), QStringLiteral("/dev/input"));
        for (const QString &h : host.glob(QStringLiteral("/dev/hidraw*")))
            b.bind(QStringLiteral("--dev-bind"), h);
    }

    // Files: the app's own home (or the real one), then its own folder at its real path, then
    // the folders it was given, then what this command needs.
    b.add({QStringLiteral("--bind"), p.home ? host.home : app.dir() + QStringLiteral("/home"), host.home});
    b.add({QStringLiteral("--bind"), app.dir(), app.dir()});
    if (!p.home) {
        for (const QString &f : p.folders) {
            const QString path = resolveFolder(f);
            if (!path.isEmpty() && !isInside(path, app.dir()))
                b.bind(QStringLiteral("--bind"), path);
        }
    }
    // Local HTTPS root keys (localcert.h) and oysterAV's verdicts (avcheck.h) stay out of every
    // sandbox, even one with the whole home: an app can't sign with the one or clear the other.
    for (const QString &hidden : {certsRoot(), avRoot()})
        if (host.exists(hidden) && (p.home || std::any_of(p.folders.begin(), p.folders.end(), [&hidden](const QString &f) {
                const QString path = resolveFolder(f);
                return !path.isEmpty() && isInside(hidden, path);
            })))
            b.add({QStringLiteral("--tmpfs"), hidden});
    if (p.drives)
        b.bind(QStringLiteral("--bind"), QStringLiteral("/run/media"));
    for (const QString &rw : cmd.readWrite)
        b.bind(QStringLiteral("--bind"), rw);
    for (const QString &ro : cmd.readOnly)
        b.bind(QStringLiteral("--ro-bind"), ro);

    // /run is the sandbox's own, but /etc/resolv.conf is often a link into it: systemd-resolved
    // (/run/systemd/resolve/stub-resolv.conf, and nss-resolve's socket beside it) or
    // NetworkManager in symlink mode. Without them names don't resolve and nothing connects.
    if (p.network) {
        b.bind(QStringLiteral("--ro-bind"), QStringLiteral("/run/systemd/resolve"));
        b.bind(QStringLiteral("--ro-bind"), QStringLiteral("/run/NetworkManager/resolv.conf"));
        b.bind(QStringLiteral("--ro-bind"), QStringLiteral("/run/NetworkManager/no-stub-resolv.conf"));
    }
    // Printing: Wine prints through CUPS's socket (Flatpak's --socket=cups does the same).
    if (p.display)
        b.bind(QStringLiteral("--ro-bind"), QStringLiteral("/run/cups/cups.sock"));

    // The desktop: display, sound and the filtered bus, under the sandbox's own runtime dir.
    b.add({QStringLiteral("--clearenv")});
    if (p.display) {
        const QString x = x11Socket(host.x11Display);
        if (!x.isEmpty() && host.exists(x)) {
            b.bind(QStringLiteral("--ro-bind"), x);
            b.env(QStringLiteral("DISPLAY"), host.x11Display);
            if (!host.xauthority.isEmpty() && host.exists(host.xauthority)) {
                b.bind(QStringLiteral("--ro-bind"), host.xauthority, run + QStringLiteral("/Xauthority"));
                b.env(QStringLiteral("XAUTHORITY"), run + QStringLiteral("/Xauthority"));
            }
        }
        if (!host.waylandDisplay.isEmpty()) {
            const QString w = QDir::isAbsolutePath(host.waylandDisplay)
                ? host.waylandDisplay : host.runtimeDir + u'/' + host.waylandDisplay;
            if (host.exists(w)) {
                b.bind(QStringLiteral("--ro-bind"), w, run + QStringLiteral("/wayland-0"));
                b.env(QStringLiteral("WAYLAND_DISPLAY"), QStringLiteral("wayland-0"));
            }
        }
    }
    if (p.sound && !host.runtimeDir.isEmpty()) {
        b.bind(QStringLiteral("--ro-bind"), host.runtimeDir + QStringLiteral("/pulse/native"), run + QStringLiteral("/pulse/native"));
        b.bind(QStringLiteral("--ro-bind"), host.runtimeDir + QStringLiteral("/pipewire-0"), run + QStringLiteral("/pipewire-0"));
    }
    if (p.portals && !host.dbusProxy.isEmpty() && host.exists(host.dbusProxy)) {
        b.bind(QStringLiteral("--ro-bind"), host.dbusProxy, run + QStringLiteral("/bus"));
        b.env(QStringLiteral("DBUS_SESSION_BUS_ADDRESS"), QStringLiteral("unix:path=") + run + QStringLiteral("/bus"));
    }

    for (auto it = host.passEnv.cbegin(); it != host.passEnv.cend(); ++it)
        b.env(it.key(), it.value());
    b.env(QStringLiteral("HOME"), host.home);
    if (!host.user.isEmpty())
        b.env(QStringLiteral("USER"), host.user);
    b.env(QStringLiteral("XDG_RUNTIME_DIR"), run);
    b.env(QStringLiteral("PATH"), QStringLiteral("/usr/lib/uqexec/bin:/usr/local/bin:/usr/bin"));
    b.env(QStringLiteral("UQEXEC_APP"), app.id);
    // For xdg-open: a file in the app's own home or /tmp is somewhere else on the desktop's side,
    // so the shim turns those paths into the real ones before the portal opens them.
    b.env(QStringLiteral("UQEXEC_APP_DIR"), app.dir());
    if (!p.home) {
        QStringList shared{app.dir()};
        for (const QString &f : p.folders) {
            const QString path = resolveFolder(f);
            if (!path.isEmpty())
                shared.append(path);
        }
        if (p.drives)
            shared.append(QStringLiteral("/run/media"));
        shared.append(cmd.readWrite);
        shared.append(cmd.readOnly);
        b.env(QStringLiteral("UQEXEC_OWN_HOME"), QStringLiteral("1"));
        b.env(QStringLiteral("UQEXEC_SHARED"), shared.join(u'\n'));
    }
    // An empty value takes the variable away (a Wayland-only app drops DISPLAY).
    for (auto it = cmd.env.cbegin(); it != cmd.env.cend(); ++it) {
        if (it.value().isEmpty())
            b.add({QStringLiteral("--unsetenv"), it.key()});
        else
            b.env(it.key(), it.value());
    }

    b.add({QStringLiteral("--chdir"), cmd.cwd.isEmpty() ? host.home : cmd.cwd, QStringLiteral("--")});
    b.a.append(cmd.argv);
    return b.a;
}

QStringList dbusProxyArgs(const QString &busAddress, const QString &socket)
{
    return {busAddress, socket, QStringLiteral("--filter"),
            QStringLiteral("--talk=org.freedesktop.portal.*"),
            QStringLiteral("--talk=org.freedesktop.Notifications"),
            QStringLiteral("--call=org.freedesktop.portal.*=*"),
            QStringLiteral("--broadcast=org.freedesktop.portal.*=@/org/freedesktop/portal/*")};
}

} // namespace uqexec
