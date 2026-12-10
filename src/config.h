// uQexec's own settings (config.json, see paths.h): what new apps start with.
#pragma once

#include "perms.h"

#include <QString>
#include <QStringList>

namespace uqexec {

struct Config {
    /// The owner's choice (2026-12-06): Arch's Wine for apps; an app can switch to Proton.
    QString runner = QStringLiteral("wine");
    /// What umu-launcher runs for apps on Proton: "UMU-Proton" (umu's own, kept up to date),
    /// "GE-Proton" (the newest GE build), a version name, or a Proton folder.
    QString proton = QStringLiteral("UMU-Proton");
    /// Ask before an installer runs ("ask") or go straight to it ("install").
    QString openInstaller = QStringLiteral("ask");
    /// What oysterAV's verdicts do (avcheck.h; owner, 2026-12-10: nothing infected gets in):
    /// "block" stops a threat and anything oysterAV couldn't check, "warn" only says so, "off".
    QString virusCheck = QStringLiteral("block");
    Perms perms = Perms::defaults();

    static Config load();
    bool save(QString *error = nullptr) const;

    /// The keys `uqexec config` takes, and get/set by key. set() returns an error or "".
    static QStringList keys();
    QString get(const QString &key) const;
    QString set(const QString &key, const QString &value);
};

} // namespace uqexec
