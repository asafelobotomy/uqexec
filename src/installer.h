// Installing a Windows program as an app, one visible step at a time (the research thread's top
// finding: front ends that sit silent for hours are the common complaint):
//
//   prepare -> prefix (wineboot) -> installer -> find programs -> icons and menu entries -> done
//
// A program that is not an installer ("portable") is copied into the app's C: drive instead of
// being run. Cancel stops the current step and moves the half-made app to the trash.
#pragma once

#include "apprecord.h"
#include "avcheck.h"
#include "session.h"

#include <QObject>
#include <QSet>

namespace uqexec {

struct InstallOptions {
    QString name;          // "" = from the program's version info or file name
    QString id;            // "" = from the name
    QString runner;        // "" = the config default
    bool portable = false; // copy the program in instead of running it as an installer
    QStringList args;      // passed to the installer
};

class Installer : public QObject
{
    Q_OBJECT
public:
    explicit Installer(QObject *parent = nullptr);

    /// Starts installing `file`; progress comes as stage() and output(), the end as finished().
    void start(const QString &file, const InstallOptions &opt);
    void cancel();
    bool isRunning() const { return m_running; }
    const AppRecord &app() const { return m_app; }

    /// Runs to the end (the CLI): true when the app has at least one menu entry.
    static bool installBlocking(const QString &file, const InstallOptions &opt, AppRecord *out,
                                QString *error, const std::function<void(const QString &)> &onLine = {});

signals:
    void stage(const QString &step, const QString &text);
    void output(const QString &line);
    void finished(bool ok, const QString &appId, const QString &error);

private:
    void startPrefix();
    void scanDone(const AvResult &r);
    void afterInstall();
    void bootDone(int code, const QString &error);
    void installerDone(int code, const QString &error);
    void takeRegisteredName();
    void collect();
    void fail(const QString &error);

    Session m_session;
    AvScan m_scan;         // oysterAV: the installer first, then what it left (avcheck.h)
    qint64 m_bootEnd = 0;  // ms: files changed after this are the installer's
    qint64 m_scanStart = 0;
    AppRecord m_app;
    QString m_file;
    InstallOptions m_opt;
    QSet<QString> m_before;
    QStringList m_namesBefore;
    QStringList m_rootsBefore; // the prefix's Windows root certificates before the installer ran
    int m_step = 0;
    bool m_running = false;
};

/// Adds a program already in the app's prefix (or a Unix path) as another menu entry, with its
/// icon; a shortcut (.lnk) adds its target. Returns the new entry's index, or -1 with `error` set.
int addEntry(AppRecord &app, const QString &exe, const QString &name, QString *error = nullptr);
/// Removes the menu entries, icons and the app's folder (moved to the trash, prefix included).
bool removeApp(const AppRecord &app, QString *error = nullptr);

} // namespace uqexec
