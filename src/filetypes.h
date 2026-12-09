// The file types a Windows app registered for itself (HKCR\.ext -> ProgID -> shell\open\command
// in the prefix's registry), as MIME types, so its menu entries show up in "Open with" for them.
#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

namespace uqexec {

/// A Windows path in one form for comparing: back slashes, lower case, no quotes.
QString exeKey(const QString &windowsPath);

/// The program a shell\open\command runs: "\"C:\\A\\app.exe\" \"%1\"" -> C:\A\app.exe.
QString commandProgram(const QString &command);

/// Every extension the prefix's registry (system.reg, then user.reg, which wins) opens with a
/// program, by that program's exeKey(): {"c:\program files\7-zip\7zfm.exe": [".7z", ".zip"]}.
QHash<QString, QStringList> extensionsByProgram(const QString &prefix);

/// The MIME types of those extensions, without duplicates and without types that would make a
/// Windows app the handler of programs or links (.exe, .lnk, .bat ...).
QStringList mimeTypesFor(const QStringList &extensions);

} // namespace uqexec
