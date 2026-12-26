// The bubblewrap command line that puts one Windows app in its sandbox (Flatpak-style, see
// perms.h). Pure: everything it needs from the machine comes in through Host, so tests can
// check the exact argv.
//
// The PID namespace is the app's own, shared by all its runs (pidspace.h): Wine keeps one
// wineserver per prefix, and a second launch of the same app must reach it (in separate PID
// namespaces it would hang, as Bottles #4892 shows). The app's own /tmp (where that server's
// socket lives) is shared by its launches for the same reason.
#pragma once

#include "apprecord.h"

#include <QMap>
#include <QString>
#include <QStringList>
#include <functional>

namespace uqexec {

/// What the sandbox takes from the session it starts in.
struct Host {
    QString home;
    QString user;
    uint uid = 0;
    QString runtimeDir;     // $XDG_RUNTIME_DIR
    QString waylandDisplay; // "wayland-1", or ""
    QString x11Display;     // ":0", or ""
    QString xauthority;     // a file, or ""
    QString dbusProxy;      // the filtered bus socket (xdg-dbus-proxy), or ""
    // The app's process room (pidspace.h), as open file numbers bwrap inherits. Without them
    // (-1) the sandbox shares the session's processes, as it did before 0.1.21.
    int userNs = -1;
    int pidNs = -1;
    QMap<QString, QString> passEnv; // LANG, LC_*, XDG_CURRENT_DESKTOP, ... as they are
    std::function<bool(const QString &)> exists;  // does a path exist?
    std::function<QStringList(const QString &)> glob; // "/dev/hidraw*" -> matches

    /// The real session: environment, uid, the file system.
    static Host current();
};

/// What runs inside: the program and its arguments, its working folder (a Unix path),
/// extra environment, and host paths it must see besides the app's own.
struct Command {
    QStringList argv;
    QString cwd;
    QMap<QString, QString> env;
    QStringList readOnly;  // e.g. the folder of an installer being run
    QStringList readWrite; // e.g. umu's shared Proton and runtime folders
    // Runs a sandbox of its own inside (umu's Steam runtime, through pressure-vessel's bwrap),
    // which writes its uid map under /proc: without a process room, /proc is bound writable
    // instead of read-only.
    bool nestsSandbox = false;
    // Output goes straight to the log file instead of a pipe uQexec reads (programs; installers
    // keep the pipe so their lines reach the install card).
    bool outputToLog = false;
    // A game (its menu entry is in the Game category): registered with GameMode while it runs.
    bool game = false;
};

/// ["bwrap", ...options..., "--", argv...] for `app` with its permissions.
QStringList bwrapArgs(const AppRecord &app, const Host &host, const Command &cmd);

/// xdg-dbus-proxy's arguments for a bus that reaches portals and notifications only.
QStringList dbusProxyArgs(const QString &busAddress, const QString &socket);

} // namespace uqexec
