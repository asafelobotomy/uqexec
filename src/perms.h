// What a Windows app may see and reach from its sandbox, Flatpak-style. Each app keeps its own
// copy (app.json "perms"); new apps start from the defaults in config.json.
#pragma once

#include <QJsonObject>
#include <QStringList>

namespace uqexec {

struct Perms {
    /// Folders of yours the app sees, at their real paths: the keys below ("documents") or
    /// absolute paths ("/mnt/games").
    QStringList folders;
    bool home = false;     // the whole home folder
    bool network = true;   // internet and local network
    bool display = true;   // Wayland and X11 (Xwayland) sockets
    bool sound = true;     // PipeWire / PulseAudio
    bool gpu = true;       // /dev/dri: Vulkan and OpenGL
    bool input = true;     // game controllers (/dev/input, /dev/hidraw*)
    bool portals = true;   // desktop services over D-Bus: portals and notifications only
    bool drives = false;   // removable drives (/run/media)
    bool camera = false;   // webcams and virtual cameras such as OBS's (/dev/video*, /dev/media*)
    bool serial = false;   // USB serial ports, e.g. device dongles (/dev/ttyUSB*, /dev/ttyACM*): COM ports

    /// The owner's choice (2026-12-06): Documents, Downloads, Pictures, Music and Videos.
    static Perms defaults();
    static Perms fromJson(const QJsonObject &o, const Perms &fallback = defaults());
    QJsonObject toJson() const;

    /// Change one permission from text: "network=off", "folders+=/mnt/games", "folders-=music",
    /// "folders=documents,download". Returns an error, or "" when it applied.
    QString apply(const QString &assignment);

    /// The switch names, in the order the window and `uqexec perms` show them.
    static QStringList switchNames();
    /// Whether this gives anything `before` didn't: a switch turned on or a folder added.
    bool grantsMoreThan(const Perms &before) const;
    bool flag(const QString &name) const;
    void setFlag(const QString &name, bool on);
};

/// The folder keys a person can pick by name.
QStringList folderKeys();
/// A key's folder on this machine ("documents" -> ~/Documents, from the XDG user dirs), an
/// absolute path as it is, or "" for an unknown key.
QString resolveFolder(const QString &keyOrPath);
/// A key's label ("documents" -> "Documents"); a path as it is.
QString folderLabel(const QString &keyOrPath);

} // namespace uqexec
