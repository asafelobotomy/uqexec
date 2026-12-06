// What runs inside an app's sandbox: Arch's Wine, or Proton through umu-launcher, for a
// program, an installer, or one of Wine's tools.
#pragma once

#include "apprecord.h"
#include "sandbox.h"

namespace uqexec {

/// The tools `uqexec tool` runs in an app's prefix.
QStringList toolNames();

/// Run `exe` (a Unix path) with `args` in `app`; `workDir` "" = the exe's folder.
Command programCommand(const AppRecord &app, const QString &exe, const QStringList &args,
                       const QString &workDir = QString());
/// Run an installer: an .msi through msiexec, anything else as a program. The installer's
/// folder is shown read-only. Waits for every Windows process it started.
Command installerCommand(const AppRecord &app, const QString &file, const QStringList &args = {});
/// One of toolNames(): winecfg, regedit, taskmgr, explorer, cmd, uninstaller, kill, boot.
Command toolCommand(const AppRecord &app, const QString &tool);

/// Windows-style command-line text split into arguments ("a \"b c\"" -> a, b c).
QStringList splitWindowsArgs(const QString &text);

/// The programs a runner needs, for `uqexec doctor` and the Settings page.
QStringList runnerPrograms(const QString &runner);

} // namespace uqexec
