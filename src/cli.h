// `uqexec <command>`: everything the window and the uQ Settings page do, from a terminal.
#pragma once

#include <QStringList>
#include <QTextStream>

namespace uqexec {

/// Is args[0] a CLI command (or --help / --version)? Anything else opens the window.
bool isCliCommand(const QStringList &args);
int runCli(const QStringList &args, QTextStream &out, QTextStream &err);

/// Starts entry `entry` of app `id` with `files` (Unix paths) and waits for it to end.
int launchApp(const QString &id, int entry, const QStringList &files, QTextStream &err);
/// Runs `file` once in the shared "run-once" sandbox (the config's default permissions), or,
/// with `inApp`, in that installed app's prefix and sandbox.
int runOnce(const QString &file, const QStringList &args, QTextStream &err, const QString &inApp = QString());

/// The help text.
QString usage();

} // namespace uqexec
