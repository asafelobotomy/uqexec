// Wine prefixes uQexec didn't make (~/.wine, one a script or another launcher made): its tools
// for them, from uQportal's right-click menu or `uqexec tool --prefix DIR TOOL`. They run with
// Arch's Wine outside a sandbox, as the prefix ran before; prefixes that belong to another
// runner (Proton's compatdata, Bottles, Lutris' own Wine builds) are refused, because a Wine of
// another version would update them.
#pragma once

#include <QString>
#include <QStringList>

namespace uqexec {

/// The tools `tool --prefix` runs: winecfg, regedit, taskmgr, explorer, uninstaller, kill.
QStringList foreignToolNames();

/// "" when `dir` is a Wine prefix these tools may run in, else why not (a sentence).
QString foreignPrefixProblem(const QString &dir);

/// argv for `tool` in `dir` (WINEPREFIX is set by the caller); empty for an unknown tool.
QStringList foreignToolArgv(const QString &tool);

/// Runs `tool` in the prefix `dir` and waits for it (and the prefix's other programs, as the
/// app tools do). The exit code, or -1 with `error` set.
int runForeignTool(const QString &dir, const QString &tool, QString *error);

} // namespace uqexec
