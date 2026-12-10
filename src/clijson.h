// The CLI commands that read and change app records and settings (list, info, perms, set,
// entry-add, entry-remove, tool, remove, inspect, config, doctor), with --json forms the uQ
// Settings page and the window read.
#pragma once

#include "apprecord.h"

#include <QJsonObject>
#include <QStringList>
#include <QTextStream>

namespace uqexec {

int runInfoCli(const QString &cmd, const QStringList &rest, bool json, QTextStream &out, QTextStream &err);

/// An app as JSON: the record plus what the page shows (folder labels, sizes are left out).
QJsonObject appJson(const AppRecord &app);
/// Which programs are installed: {wine, umu-run, bwrap, xdg-dbus-proxy, wrestool, ...: bool}.
QJsonObject doctorJson();
struct CertEntry;
QJsonObject certJson(const CertEntry &c);

} // namespace uqexec
