// One sandboxed run: the filtered D-Bus proxy (portals and notifications only), then bwrap with
// the runner inside, its output kept in the app's logs/ folder. Cancel ends every Windows program
// of the app (wineserver -k in the same sandbox), so nothing is left running unseen.
#pragma once

#include "apprecord.h"
#include "sandbox.h"

#include <QFile>
#include <QObject>
#include <QProcess>
#include <functional>

namespace uqexec {

class Session : public QObject
{
    Q_OBJECT
public:
    explicit Session(QObject *parent = nullptr);
    ~Session() override;

    /// Starts `cmd` in `app`'s sandbox; output goes to logs/<logName>.log. False (and finished
    /// is not emitted) when it could not start: `error` says why.
    bool start(const AppRecord &app, const Command &cmd, const QString &logName, QString *error = nullptr);
    void cancel();
    bool isRunning() const;
    QString logPath() const { return m_log.fileName(); }

    /// Runs to the end and returns the exit code (-1 = could not start or crashed).
    static int runBlocking(const AppRecord &app, const Command &cmd, const QString &logName,
                           QString *error = nullptr,
                           const std::function<void(const QString &)> &onLine = {});

    /// Programs uQexec needs that are missing from PATH, for `runner`.
    static QStringList missingPrograms(const QString &runner);

signals:
    void output(const QString &line);
    void finished(int exitCode, const QString &error);

private:
    void startTrayBridge();
    void readOutput();
    void done(int code, QProcess::ExitStatus status);
    void stopProxy();
    bool startProxy(const AppRecord &app, QString *socket);

    QProcess m_proc;
    QProcess *m_proxy = nullptr;
    QString m_socket;
    QFile m_log;
    QByteArray m_partial;
    AppRecord m_app;
    bool m_cancelled = false;
    qint64 m_gamePid = 0; // registered with GameMode
};

} // namespace uqexec
