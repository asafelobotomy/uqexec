// Windows shortcuts (.lnk, MS-SHLLINK): what an installer leaves in the Start Menu, turned into
// uQ menu entries. Only the parts a menu entry needs are read.
#pragma once

#include <QByteArray>
#include <QString>

namespace uqexec {

struct Shortcut {
    bool ok = false;
    QString target;     // a Windows path ("C:\Program Files\App\app.exe")
    QString args;       // the command-line arguments, as written
    QString workDir;    // a Windows path, or ""
    QString iconPath;   // a Windows path to an .exe, .dll or .ico, or ""
    int iconIndex = 0;
    QString description;
};

/// Parses a shortcut file's bytes. Shortcuts without a local target (network or virtual folder
/// shortcuts) come back with ok = false.
Shortcut parseShortcut(const QByteArray &data);
Shortcut readShortcut(const QString &path);

/// Should a Start Menu shortcut called `name` pointing at `target` become a menu entry? Not
/// uninstallers, help, read-me files, web links or anything that is not a program.
bool isAppShortcut(const QString &name, const QString &target);

} // namespace uqexec
