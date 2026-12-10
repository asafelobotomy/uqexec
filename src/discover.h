// Finding what an installer added to a prefix: new Start Menu and Desktop shortcuts first (the
// installer's own idea of its programs), else new programs under Program Files.
#pragma once

#include "apprecord.h"

#include <QSet>

namespace uqexec {

/// Every .exe and .lnk under drive_c outside drive_c/windows, as paths relative to drive_c,
/// in lower case.
QSet<QString> snapshot(const QString &prefix);

struct Found {
    Entry entry;
    QString iconSource; // a Unix path to the .exe/.dll/.ico the icon comes from
    int iconIndex = 0;
    qint64 size = 0;    // the program's size, to rank programs found without shortcuts
    bool shortcut = false; // found through a shortcut the installer made
};

/// Programs the installer added: shortcuts that are new since `before` (or all of them when
/// `before` is empty), one per program; when there are none, new .exe files that look like
/// programs (not uninstallers, updaters or crash reporters), biggest first.
QList<Found> findPrograms(const QString &prefix, const QSet<QString> &before);

/// The DisplayName of every program in the prefix's Uninstall list (system.reg and user.reg):
/// the installer's own name for what it installed, such as "7-Zip 24.09 (x64 edition)".
QStringList uninstallNames(const QString &prefix);

/// A product name without its version and edition: "7-Zip 24.09 (x64 edition)" -> "7-Zip".
QString productName(const QString &displayName);

/// Which of the names an installer added to the Uninstall list is the app itself, as a product
/// name: not a driver, runtime or redistributable it brought along ("Windows Driver Package -
/// Nordic Semiconductor ASA Ports"), and, among the rest, one that shares a word with `hint`
/// (the installer's file name, "Lovense Connect"). "" when there is none.
QString pickProductName(const QStringList &newNames, const QString &hint);

} // namespace uqexec
