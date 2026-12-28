// One installed Windows app: its record (app.json in its folder, see paths.h) and the menu
// entries it has.
#pragma once

#include "graphics.h"
#include "perms.h"

#include <QJsonObject>
#include <QList>
#include <QString>

namespace uqexec {

struct Entry {
    QString name;     // as in the app menu
    QString exe;      // a Windows path ("C:\Program Files\App\app.exe") or a Unix path
    QString args;     // extra arguments from the shortcut, as Windows writes them
    QString workDir;  // a Windows path, or "" for the exe's own folder
    QString icon;     // the icon name in the hicolor theme, or ""
    QString category; // a freedesktop main category, or ""

    QJsonObject toJson() const;
    static Entry fromJson(const QJsonObject &o);
    /// What the window class of this exe's windows is under Wine: the exe's file name in lower
    /// case ("7zfm.exe"), which the menu entry's StartupWMClass names so the dock groups them.
    QString wmClass() const;
};

struct AppRecord {
    QString id;
    QString name;
    QString runner = QStringLiteral("wine"); // "wine" (Arch's Wine) or "proton" (umu-launcher)
    QString proton;                          // Proton for this app: "" = config default, else a
                                             // version name (GE-Proton10-34) or a folder
    QString display = QStringLiteral("auto"); // "auto" (X11 via Xwayland) or "wayland"
    QString source;                          // the installer or exe it came from
    QString created;                         // ISO date-time
    QList<Entry> entries;
    Perms perms;
    Graphics graphics;

    QJsonObject toJson() const;
    static AppRecord fromJson(const QJsonObject &o);

    QString dir() const;
    QString prefix() const;
    /// The desktop file name for entry `n`: uqexec-<id>-<n>.desktop
    QString desktopName(int n) const;

    /// Reads apps/<id>/app.json; false (and `error` set) when it is missing or broken.
    static bool load(const QString &id, AppRecord *out, QString *error = nullptr);
    /// Writes app.json in one step (a half-written record never replaces a good one).
    bool save(QString *error = nullptr) const;
    /// Every app with a readable record, by name.
    static QList<AppRecord> all();
    /// `wanted` made into an id no other app has: "7-zip", then "7-zip-2" ...
    static QString freeId(const QString &wanted);
};

/// "runner" values a record may hold.
bool isRunner(const QString &r);

} // namespace uqexec
