// oysterAV looks at what Windows apps bring in (the owner, 2026-12-10: nothing infectious may be
// approved or installed). uQexec asks it at every step that lets a program in or gives it more:
//
//   install      the installer or program before Wine sees it, then every file it left behind
//   run once     the program before it runs
//   launch       the files the app added or changed since its last check, before it starts and
//                again when it ends (self-updaters, downloads into its own folders)
//   add program  a program from outside the app before it joins the menu
//   trust        a certificate is trusted only for an app whose files are checked and clean
//   permissions  an app oysterAV flagged gets no new permission
//
// The contract is oysterAV's docs/cli/gui-contract.md, "Apps that save files": `oyst-cli scan
// PATH... --ndjson`, the last {"event":"result"} line; exit 0 clean, 1 threats, 3 busy (wait 5 s
// and ask again, about 60 times), anything else "could not check", which is never taken as clean.
// Quarantine is never automatic: what happens to a flagged file is chosen in oysterAV.
//
// Config "virus_check": "block" (the default) stops a threat and anything oysterAV couldn't
// check, "warn" only says so, "off" asks nothing.
#pragma once

#include "apprecord.h"

#include <QList>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>

namespace uqexec {

struct Threat {
    QString path;
    QString name; // oysterAV's threat name ("Eicar-Signature")
};

struct AvResult {
    enum Verdict { Clean, Threat, Unchecked };
    Verdict verdict = Unchecked;
    QList<uqexec::Threat> threats;
    QString reason; // why oysterAV couldn't check, in its words when it gave some
    bool clean() const { return verdict == Clean; }
};

/// oyst-cli: $UQEXEC_OYST_CLI (tests use a stand-in), else on PATH, else "".
QString oystCli();
/// Reads oysterAV's answer: the exit code and the last "result" line of its --ndjson output.
AvResult parseScan(int exitCode, const QByteArray &out, const QByteArray &err);

/// One scan, without blocking: done() comes once, after any "busy" waits.
class AvScan : public QObject
{
    Q_OBJECT
public:
    explicit AvScan(QObject *parent = nullptr);
    void start(const QStringList &paths);
    void cancel();
    bool isRunning() const { return m_running; }

signals:
    void done(const uqexec::AvResult &result);

private:
    void ask();
    void finish(const AvResult &r);

    QProcess m_proc;
    QTimer m_wait;
    QStringList m_paths;
    int m_tries = 0;
    bool m_running = false;
};

/// The same, to the end (the CLI).
AvResult scanBlocking(const QStringList &paths);

// What oysterAV last said about an app: av/<id>.json under uQexec's data, kept out of every
// sandbox (sandbox.cpp) so an app can't clear its own flag.
struct AvState {
    qint64 checked = 0;       // ms since the epoch: files changed before this were looked at
    QList<Threat> threats;    // files oysterAV flagged that are still there
    bool flagged() const { return !threats.isEmpty(); }
};

QString avRoot();
AvState loadAvState(const QString &id);
bool saveAvState(const QString &id, const AvState &s);
/// Files under `dir` (links not followed) created or changed at or after `sinceMs`.
QStringList changedFiles(const QString &dir, qint64 sinceMs);
/// Asks oysterAV about the app's files that changed since its last check (`all`: every file),
/// and records what it said. Nothing changed: Clean without asking.
AvResult checkApp(const AppRecord &app, bool all = false);

/// "warn" or "off" from the config; anything else is "block".
QString avMode();
/// One sentence on a result that isn't clean: what was found where, or why it couldn't check.
QString avSentence(const AvResult &r, const QString &what);
/// What became of the step a result that isn't clean was about.
enum class AvOutcome {
    Stopped,     // it didn't happen ("block")
    LetThrough,  // it went ahead ("warn")
    Flagged,     // it had already run: the app won't start again until it checks clean
};
/// Logs (UQEXEC-009 threat, UQEXEC-010 couldn't check) and notifies about a result that isn't
/// clean, saying what became of `what`.
void avReport(const AvResult &r, const QString &what, AvOutcome outcome);
/// After an app ran (launch, run inside it): what it added is checked, and a find flags it.
void avAfterRun(const AppRecord &app);

/// The gates. Each returns false, with `error` saying why, when the setting stops the step.
bool avGateFiles(const QStringList &paths, const QString &what, QString *error);
bool avGateApp(const AppRecord &app, const QString &what, QString *error, bool all = false);
/// No scan: false when the app is flagged (permissions, from the window too).
bool avAppClear(const AppRecord &app, QString *error);

} // namespace uqexec
