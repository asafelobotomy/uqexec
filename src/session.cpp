#include "session.h"

#include "gamemode.h"
#include "pidspace.h"
#include "runner.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QStandardPaths>
#include <QThread>
#include <atomic>
#include <unistd.h>

namespace uqexec {

Session::Session(QObject *parent) : QObject(parent)
{
    m_proc.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_proc, &QProcess::readyRead, this, &Session::readOutput);
    connect(&m_proc, &QProcess::finished, this, &Session::done);
}

Session::~Session()
{
    if (m_proc.state() != QProcess::NotRunning) {
        m_proc.terminate();
        m_proc.waitForFinished(3000);
    }
    stopProxy();
}

QStringList Session::missingPrograms(const QString &runner)
{
    QStringList missing;
    for (const QString &p : runnerPrograms(runner)) {
        if (QStandardPaths::findExecutable(p).isEmpty())
            missing.append(p);
    }
    return missing;
}

bool Session::startProxy(const AppRecord &app, QString *socket)
{
    const QString bus = qEnvironmentVariable("DBUS_SESSION_BUS_ADDRESS");
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (!app.perms.portals || bus.isEmpty() || runtime.isEmpty() ||
        QStandardPaths::findExecutable(QStringLiteral("xdg-dbus-proxy")).isEmpty())
        return false;
    static std::atomic<int> counter{0};
    const QString dir = runtime + QStringLiteral("/uqexec");
    QDir().mkpath(dir);
    QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    *socket = QStringLiteral("%1/%2-%3-%4.bus").arg(dir, app.id).arg(getpid()).arg(++counter);
    m_proxy = new QProcess(this);
    m_proxy->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    m_proxy->start(QStringLiteral("xdg-dbus-proxy"), dbusProxyArgs(bus, *socket));
    for (int i = 0; i < 60 && !QFileInfo::exists(*socket); ++i) {
        if (m_proxy->state() == QProcess::NotRunning)
            break;
        QThread::msleep(50);
    }
    if (!QFileInfo::exists(*socket)) {
        qWarning("[UQEXEC-005] the desktop-services proxy (xdg-dbus-proxy) did not start; %s runs without portals",
                 qPrintable(app.id));
        stopProxy();
        socket->clear();
        return false;
    }
    return true;
}

void Session::stopProxy()
{
    if (m_proxy) {
        m_proxy->terminate();
        m_proxy->waitForFinished(2000);
        delete m_proxy;
        m_proxy = nullptr;
    }
    if (!m_socket.isEmpty())
        QFile::remove(m_socket);
    m_socket.clear();
}

bool Session::start(const AppRecord &app, const Command &cmd, const QString &logName, QString *error)
{
    const QStringList missing = missingPrograms(app.runner);
    if (!missing.isEmpty()) {
        const QString e = QStringLiteral("[UQEXEC-001] %1 needs %2, which is not installed")
                              .arg(app.runner == QLatin1String("proton") ? QStringLiteral("Proton") : QStringLiteral("Wine"),
                                   missing.join(QStringLiteral(", ")));
        qWarning("%s", qPrintable(e)); // uq-diag: passed on
        if (error) *error = e.mid(e.indexOf(u']') + 2);
        return false;
    }
    m_app = app;
    m_cancelled = false;
    for (const QString &d : {QStringLiteral("/tmp"), QStringLiteral("/home"), QStringLiteral("/logs")})
        QDir().mkpath(app.dir() + d);
    QFile::setPermissions(app.dir() + QStringLiteral("/tmp"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    for (const QString &rw : cmd.readWrite)
        QDir().mkpath(rw);

    m_log.close();
    m_log.setFileName(app.dir() + QStringLiteral("/logs/") + logName + QStringLiteral(".log"));
    if (!m_log.open(QIODevice::WriteOnly | QIODevice::Truncate))
        qWarning("[UQEXEC-013] can't write the log %s", qPrintable(m_log.fileName()));
    m_log.write(QStringLiteral("# %1 %2\n").arg(QDateTime::currentDateTime().toString(Qt::ISODate),
                                                cmd.argv.join(u' ')).toUtf8());

    Host host = Host::current();
    if (startProxy(app, &m_socket))
        host.dbusProxy = m_socket;
    if (app.perms.display && app.display != QLatin1String("wayland") && !host.x11Display.isEmpty())
        startTrayBridge();
    QString noRoom;
    PidSpace room = PidSpace::join(app, &noRoom);
    if (room.valid()) {
        host.userNs = room.userFd;
        host.pidNs = room.pidFd;
    } else if (qEnvironmentVariable("UQEXEC_PIDSPACE") != QLatin1String("0")) {
        qWarning("[UQEXEC-014] %s runs where it can see your other programs: no process room (%s)",
                 qPrintable(app.id), qPrintable(noRoom));
    }
    const QStringList argv = bwrapArgs(app, host, cmd);
    if (!qEnvironmentVariableIsEmpty("UQEXEC_DEBUG"))
        m_log.write("# " + argv.join(u' ').toUtf8() + '\n');
    // Nothing to read on stdin; a pipe there (QProcess's default) is one more handle Wine turns
    // into a Windows pipe.
    m_proc.setStandardInputFile(QProcess::nullDevice());
    if (cmd.outputToLog) {
        // Straight into the log file: Electron's Node can't open a Unix pipe that Wine hands it
        // as stdout (uv_pipe_open EINVAL), so apps such as Lovense Connect die before a window.
        m_log.close();
        m_proc.setStandardOutputFile(m_log.fileName(), QIODevice::Append);
    } else {
        m_proc.setStandardOutputFile(QString());
    }
    m_proc.start(argv.first(), argv.mid(1));
    const bool started = m_proc.waitForStarted(5000);
    room.close();
    if (!started) {
        const QString e = QStringLiteral("[UQEXEC-002] the sandbox (bwrap) did not start: %1").arg(m_proc.errorString());
        qWarning("%s", qPrintable(e)); // uq-diag: passed on
        if (error) *error = e.mid(e.indexOf(u']') + 2);
        stopProxy();
        return false;
    }
    m_gamePid = cmd.game && registerGame(m_proc.processId()) ? m_proc.processId() : 0;
    return true;
}

void Session::startTrayBridge()
{
    // Wine shows tray icons as XEmbed icons only; uQ's bar shows StatusNotifierItems. The bridge
    // runs outside the sandbox, one per session (it quits at once when one is already running).
    const QString bridge = QStringLiteral(UQEXEC_LIBDIR "/uqexec/uqexec-tray");
    if (qEnvironmentVariable("UQEXEC_TRAY") == QLatin1String("0") || !QFileInfo(bridge).isExecutable())
        return;
    QProcess p;
    p.setProgram(bridge);
    p.setStandardOutputFile(QProcess::nullDevice());
    p.setStandardErrorFile(QProcess::nullDevice());
    if (!p.startDetached())
        qWarning("[UQEXEC-007] the tray bridge (%s) did not start: tray icons of Windows apps won't show",
                 qPrintable(bridge));
}

bool Session::isRunning() const { return m_proc.state() != QProcess::NotRunning; }

void Session::readOutput()
{
    const QByteArray chunk = m_proc.readAll();
    m_log.write(chunk);
    m_log.flush();
    m_partial += chunk;
    qsizetype nl;
    while ((nl = m_partial.indexOf('\n')) >= 0) {
        emit output(QString::fromUtf8(m_partial.left(nl)).trimmed());
        m_partial.remove(0, nl + 1);
    }
    if (m_partial.size() > 8192) // a progress bar with carriage returns only: pass it on anyway
        emit output(QString::fromUtf8(std::exchange(m_partial, {})).trimmed());
}

void Session::cancel()
{
    if (!isRunning())
        return;
    m_cancelled = true;
    // End the Windows programs first (they may live outside bwrap's direct child), then bwrap.
    Session::runBlocking(m_app, toolCommand(m_app, QStringLiteral("kill")), QStringLiteral("kill"));
    if (!m_proc.waitForFinished(3000))
        m_proc.terminate();
}

void Session::done(int code, QProcess::ExitStatus status)
{
    readOutput();
    if (!m_partial.isEmpty())
        emit output(QString::fromUtf8(std::exchange(m_partial, {})).trimmed());
    m_log.close();
    stopProxy();
    if (m_gamePid > 0)
        unregisterGame(std::exchange(m_gamePid, 0));
    QString error;
    if (m_cancelled)
        error = QStringLiteral("cancelled");
    else if (status != QProcess::NormalExit)
        error = QStringLiteral("the sandbox stopped unexpectedly");
    emit finished(status == QProcess::NormalExit ? code : -1, error);
}

int Session::runBlocking(const AppRecord &app, const Command &cmd, const QString &logName, QString *error,
                         const std::function<void(const QString &)> &onLine)
{
    Session s;
    QEventLoop loop;
    int result = -1;
    QString err;
    if (onLine)
        QObject::connect(&s, &Session::output, &s, onLine);
    QObject::connect(&s, &Session::finished, &loop, [&](int code, const QString &e) {
        result = code;
        err = e;
        loop.quit();
    });
    if (!s.start(app, cmd, logName, &err)) {
        if (error) *error = err;
        return -1;
    }
    loop.exec();
    if (error) *error = err;
    return result;
}

} // namespace uqexec
