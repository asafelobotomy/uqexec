// The bubblewrap command line: what an app sees with each permission, and what it never sees.
#include "paths.h"
#include "runner.h"
#include "localcert.h"
#include "avcheck.h"
#include "gamemode.h"
#include "sandbox.h"

#include <QTemporaryDir>
#include <QTest>

using namespace uqexec;

class TstSandbox : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    Host host() const
    {
        Host h;
        h.home = QStringLiteral("/home/me");
        h.user = QStringLiteral("me");
        h.uid = 1000;
        h.runtimeDir = QStringLiteral("/run/user/1000");
        h.waylandDisplay = QStringLiteral("wayland-1");
        h.x11Display = QStringLiteral(":0");
        h.dbusProxy = QStringLiteral("/run/user/1000/uqexec/x.bus");
        h.passEnv.insert(QStringLiteral("LANG"), QStringLiteral("en_GB.UTF-8"));
        h.exists = [](const QString &p) { return !p.contains(QLatin1String("missing")); };
        h.glob = [](const QString &pattern) {
            if (pattern.startsWith(QLatin1String("/dev/nvidia")))
                return QStringList{QStringLiteral("/dev/nvidia0"), QStringLiteral("/dev/nvidiactl"), QStringLiteral("/dev/nvidia-caps")};
            QString one = pattern;
            return QStringList{one.replace(u'*', u'0')}; // /dev/hidraw0, /dev/video0, ...
        };
        return h;
    }
    static AppRecord app()
    {
        AppRecord a;
        a.id = QStringLiteral("demo");
        a.name = QStringLiteral("Demo");
        return a;
    }
    // Does argv hold the option followed by these values?
    static bool has(const QStringList &a, const QStringList &seq)
    {
        for (int i = 0; i + seq.size() <= a.size(); ++i) {
            if (a.mid(i, seq.size()) == seq)
                return true;
        }
        return false;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("UQEXEC_DATA_HOME", m_dir.path().toUtf8());
    }

    void gameModeCall()
    {
        const QStringList a = gameModeArgs(QStringLiteral("RegisterGame"), 4242);
        QCOMPARE(a.mid(0, 2), (QStringList{QStringLiteral("--user"), QStringLiteral("call")}));
        QCOMPARE(a.at(2), QStringLiteral("com.feralinteractive.GameMode"));
        QCOMPARE(a.mid(5), (QStringList{QStringLiteral("RegisterGame"), QStringLiteral("i"), QStringLiteral("4242")}));
        // Off by switch, whatever is installed; a pid of 0 is never sent.
        qputenv("UQEXEC_GAMEMODE", "0");
        QVERIFY(!registerGame(4242));
        qunsetenv("UQEXEC_GAMEMODE");
        QVERIFY(!registerGame(0));
    }

    void defaults()
    {
        const AppRecord a = app();
        Command c;
        c.argv = {QStringLiteral("wine"), QStringLiteral("x.exe")};
        const QStringList argv = bwrapArgs(a, host(), c);
        QCOMPARE(argv.first(), QStringLiteral("bwrap"));
        QCOMPARE(argv.mid(argv.indexOf(QStringLiteral("--")) + 1), c.argv);
        // The app's own home replaces the real one; its folder is seen at its real path.
        QVERIFY(has(argv, {QStringLiteral("--bind"), a.dir() + QStringLiteral("/home"), QStringLiteral("/home/me")}));
        QVERIFY(has(argv, {QStringLiteral("--bind"), a.dir(), a.dir()}));
        QVERIFY(has(argv, {QStringLiteral("--bind"), a.dir() + QStringLiteral("/tmp"), QStringLiteral("/tmp")}));
        QVERIFY(!has(argv, {QStringLiteral("--bind"), QStringLiteral("/home/me"), QStringLiteral("/home/me")}));
        QVERIFY(!argv.contains(QStringLiteral("--unshare-net")));
        QVERIFY(!argv.contains(QStringLiteral("--unshare-pid"))); // launches share the wineserver
        QVERIFY(has(argv, {QStringLiteral("--ro-bind"), QStringLiteral("/usr"), QStringLiteral("/usr")}));
        QVERIFY(has(argv, {QStringLiteral("--dev-bind"), QStringLiteral("/dev/dri"), QStringLiteral("/dev/dri")}));
        QVERIFY(has(argv, {QStringLiteral("--dev-bind"), QStringLiteral("/dev/hidraw0"), QStringLiteral("/dev/hidraw0")}));
        // NVIDIA's driver needs its own nodes besides /dev/dri.
        QVERIFY(has(argv, {QStringLiteral("--dev-bind"), QStringLiteral("/dev/nvidiactl"), QStringLiteral("/dev/nvidiactl")}));
        QVERIFY(has(argv, {QStringLiteral("--dev-bind"), QStringLiteral("/dev/nvidia-caps"), QStringLiteral("/dev/nvidia-caps")}));
        // Wine runs nothing sandboxed inside, so /proc stays read-only.
        QVERIFY(has(argv, {QStringLiteral("--ro-bind"), QStringLiteral("/proc"), QStringLiteral("/proc")}));
        // Display, sound and the filtered bus land in the sandbox's own runtime dir.
        QVERIFY(has(argv, {QStringLiteral("--ro-bind"), QStringLiteral("/run/user/1000/wayland-1"), QStringLiteral("/run/user/1000/wayland-0")}));
        QVERIFY(has(argv, {QStringLiteral("--ro-bind"), QStringLiteral("/tmp/.X11-unix/X0"), QStringLiteral("/tmp/.X11-unix/X0")}));
        QVERIFY(has(argv, {QStringLiteral("--setenv"), QStringLiteral("DISPLAY"), QStringLiteral(":0")}));
        QVERIFY(has(argv, {QStringLiteral("--ro-bind"), QStringLiteral("/run/user/1000/pipewire-0"), QStringLiteral("/run/user/1000/pipewire-0")}));
        QVERIFY(has(argv, {QStringLiteral("--ro-bind"), QStringLiteral("/run/user/1000/uqexec/x.bus"), QStringLiteral("/run/user/1000/bus")}));
        QVERIFY(argv.contains(QStringLiteral("--clearenv")));
        QVERIFY(has(argv, {QStringLiteral("--setenv"), QStringLiteral("LANG"), QStringLiteral("en_GB.UTF-8")}));
        // DNS when /etc/resolv.conf points into /run; printing through CUPS's socket.
        QVERIFY(has(argv, {QStringLiteral("--ro-bind"), QStringLiteral("/run/systemd/resolve"), QStringLiteral("/run/systemd/resolve")}));
        QVERIFY(has(argv, {QStringLiteral("--ro-bind"), QStringLiteral("/run/cups/cups.sock"), QStringLiteral("/run/cups/cups.sock")}));
        // xdg-open learns which paths are the real ones and which are the app's own.
        QVERIFY(has(argv, {QStringLiteral("--setenv"), QStringLiteral("UQEXEC_APP_DIR"), a.dir()}));
        QVERIFY(has(argv, {QStringLiteral("--setenv"), QStringLiteral("UQEXEC_OWN_HOME"), QStringLiteral("1")}));
        const int shared = argv.indexOf(QStringLiteral("UQEXEC_SHARED"));
        QVERIFY(shared > 0);
        QVERIFY(argv.at(shared + 1).split(u'\n').contains(a.dir()));
        // Cameras and serial ports stay out until the app is given them.
        QVERIFY(!argv.contains(QStringLiteral("/dev/video0")));
        QVERIFY(!argv.contains(QStringLiteral("/dev/ttyUSB0")));
    }

    void cameraAndSerial()
    {
        AppRecord a = app();
        a.perms.camera = true;
        a.perms.serial = true;
        const QStringList argv = bwrapArgs(a, host(), Command{{QStringLiteral("true")}, {}, {}, {}, {}});
        for (const char *n : {"/dev/video0", "/dev/media0", "/dev/ttyUSB0", "/dev/ttyACM0"}) {
            const QString d = QString::fromLatin1(n);
            QVERIFY2(has(argv, {QStringLiteral("--dev-bind"), d, d}), n);
        }
    }

    void closedDown()
    {
        AppRecord a = app();
        for (const QString &s : Perms::switchNames())
            a.perms.setFlag(s, false);
        a.perms.folders = {QStringLiteral("/mnt/games"), QStringLiteral("/missing/dir")};
        const QStringList argv = bwrapArgs(a, host(), Command{{QStringLiteral("true")}, {}, {}, {}, {}});
        QVERIFY(argv.contains(QStringLiteral("--unshare-net")));
        QVERIFY(!argv.contains(QStringLiteral("/dev/dri")));
        QVERIFY(!argv.contains(QStringLiteral("/dev/nvidiactl")));
        QVERIFY(!argv.contains(QStringLiteral("/dev/input")));
        QVERIFY(!argv.contains(QStringLiteral("DISPLAY")));
        QVERIFY(!argv.contains(QStringLiteral("DBUS_SESSION_BUS_ADDRESS")));
        QVERIFY(!argv.contains(QStringLiteral("/run/user/1000/pipewire-0")));
        QVERIFY(has(argv, {QStringLiteral("--bind"), QStringLiteral("/mnt/games"), QStringLiteral("/mnt/games")}));
        QVERIFY(!argv.contains(QStringLiteral("/missing/dir"))); // a folder that isn't there is skipped
        QVERIFY(!argv.contains(QStringLiteral("/run/systemd/resolve"))); // no network, no DNS
        QVERIFY(!argv.contains(QStringLiteral("/run/cups/cups.sock")));
    }

    void wholeHome()
    {
        AppRecord a = app();
        a.perms.home = true;
        const QStringList argv = bwrapArgs(a, host(), Command{{QStringLiteral("true")}, {}, {}, {}, {}});
        QVERIFY(has(argv, {QStringLiteral("--bind"), QStringLiteral("/home/me"), QStringLiteral("/home/me")}));
        QVERIFY(!argv.contains(QStringLiteral("UQEXEC_OWN_HOME"))); // home is the real one
        // uQexec's local HTTPS root keys and oysterAV verdicts are covered over (the test host
        // says every path exists).
        QVERIFY(has(argv, {QStringLiteral("--tmpfs"), certsRoot()}));
        QVERIFY(has(argv, {QStringLiteral("--tmpfs"), avRoot()}));
    }

    void runners()
    {
        AppRecord a = app();
        const Command inst = installerCommand(a, QStringLiteral("/home/me/Downloads/Setup.MSI"));
        QVERIFY(inst.argv.contains(QStringLiteral("msiexec")));
        QVERIFY(inst.readOnly.contains(QStringLiteral("/home/me/Downloads")));
        QVERIFY(inst.argv.join(u' ').contains(QLatin1String("wineserver -w")));
        QCOMPARE(inst.env.value(QStringLiteral("WINEPREFIX")), a.prefix());
        QCOMPARE(inst.env.value(QStringLiteral("WINEDLLOVERRIDES")), QStringLiteral("winemenubuilder.exe=d"));

        a.runner = QStringLiteral("proton");
        a.proton = QStringLiteral("GE-Proton10-34");
        const Command p = programCommand(a, a.prefix() + QStringLiteral("/drive_c/x/game.exe"), {QStringLiteral("-w")});
        QCOMPARE(p.argv, (QStringList{QStringLiteral("umu-run"), a.prefix() + QStringLiteral("/drive_c/x/game.exe"), QStringLiteral("-w")}));
        QCOMPARE(p.env.value(QStringLiteral("PROTONPATH")), QStringLiteral("GE-Proton10-34"));
        QVERIFY(p.readOnly.isEmpty()); // the program is the app's own
        QVERIFY(!p.readWrite.isEmpty()); // umu's shared Proton and runtime
        // umu starts the Steam runtime in a bwrap of its own, which writes its uid map in /proc.
        QVERIFY(p.nestsSandbox);
        QVERIFY(p.outputToLog);    // programs log to the file, not a pipe (Electron under Wine)
        QVERIFY(!inst.outputToLog); // installers keep the pipe for the install card
        QVERIFY(has(bwrapArgs(a, host(), p), {QStringLiteral("--bind"), QStringLiteral("/proc"), QStringLiteral("/proc")}));

        a.runner = QStringLiteral("wine");
        a.display = QStringLiteral("wayland");
        const Command w = toolCommand(a, QStringLiteral("winecfg"));
        const QStringList argv = bwrapArgs(a, host(), w);
        QVERIFY(has(argv, {QStringLiteral("--unsetenv"), QStringLiteral("DISPLAY")}));
        QCOMPARE(toolCommand(a, QStringLiteral("kill")).argv, (QStringList{QStringLiteral("wineserver"), QStringLiteral("-k")}));
    }

    void dbusFilter()
    {
        const QStringList a = dbusProxyArgs(QStringLiteral("unix:path=/run/user/1000/bus"), QStringLiteral("/tmp/s"));
        QVERIFY(a.contains(QStringLiteral("--filter")));
        QVERIFY(a.contains(QStringLiteral("--talk=org.freedesktop.portal.*")));
        for (const QString &x : a)
            QVERIFY(!x.startsWith(QLatin1String("--own")));
    }
};

QTEST_GUILESS_MAIN(TstSandbox)
#include "tst_sandbox.moc"
