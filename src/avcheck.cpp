// Asking oysterAV (avcheck.h): the process, its answer, and the busy waits.
#include "avcheck.h"

#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QThread>

namespace uqexec {

namespace {
constexpr int kBusy = 3;      // another oysterAV job is running
// The contract: wait 5 s and ask again, about 60 times (tests shorten the wait).
int waitMs()
{
    bool ok = false;
    const int ms = qEnvironmentVariableIntValue("UQEXEC_AV_WAIT_MS", &ok);
    return ok && ms >= 0 ? ms : 5000;
}
constexpr int kTries = 60;

QStringList scanArgs(const QStringList &paths)
{
    QStringList a{QStringLiteral("scan")};
    for (const QString &p : paths)
        a.append(QFileInfo(p).absoluteFilePath());
    a.append(QStringLiteral("--ndjson"));
    return a;
}

AvResult unchecked(const QString &why)
{
    AvResult r;
    r.reason = why;
    return r;
}

AvResult notInstalled() { return unchecked(QStringLiteral("oysterAV isn't installed (oyst-cli not found)")); }
AvResult stillBusy() { return unchecked(QStringLiteral("oysterAV stayed busy with another scan for 5 minutes")); }
} // namespace

QString oystCli()
{
    const QString env = qEnvironmentVariable("UQEXEC_OYST_CLI");
    if (!env.isEmpty())
        return QFileInfo(env).isExecutable() ? env : QString();
    return QStandardPaths::findExecutable(QStringLiteral("oyst-cli"));
}

AvResult parseScan(int exitCode, const QByteArray &out, const QByteArray &err)
{
    QJsonObject result;
    for (const QByteArray &line : out.split('\n')) {
        const QJsonObject o = QJsonDocument::fromJson(line.trimmed()).object();
        if (o.value(QLatin1String("event")).toString() == QLatin1String("result"))
            result = o; // the last one counts
    }
    const QString firstErr = QString::fromUtf8(err).trimmed().section(u'\n', 0, 0).trimmed();
    if (exitCode == 5)
        return unchecked(QStringLiteral("oysterAV has no ClamAV yet (its required pack is missing)"));
    if (exitCode == 1) {
        AvResult r;
        r.verdict = AvResult::Threat;
        for (const QJsonValue &v : result.value(QLatin1String("findings")).toArray()) {
            const QJsonObject f = v.toObject();
            r.threats.append({f.value(QLatin1String("path")).toString(), f.value(QLatin1String("threat_name")).toString()});
        }
        if (r.threats.isEmpty()) // threats without names are still threats
            r.threats.append({QString(), QStringLiteral("a threat")});
        return r;
    }
    if (exitCode == 0 && !result.isEmpty() && result.value(QLatin1String("clean")).toBool()
        && result.value(QLatin1String("pack_errors")).toArray().isEmpty()) {
        AvResult r;
        r.verdict = AvResult::Clean;
        return r;
    }
    // Only exit 0 with clean: true is clean. Everything else couldn't check.
    if (!firstErr.isEmpty())
        return unchecked(firstErr);
    const QJsonArray pe = result.value(QLatin1String("pack_errors")).toArray();
    if (!pe.isEmpty())
        return unchecked(pe.first().toObject().value(QLatin1String("error")).toString());
    return unchecked(QStringLiteral("oysterAV stopped without an answer (exit %1)").arg(exitCode));
}

AvScan::AvScan(QObject *parent) : QObject(parent)
{
    m_wait.setSingleShot(true);
    m_wait.setInterval(waitMs());
    connect(&m_wait, &QTimer::timeout, this, &AvScan::ask);
    connect(&m_proc, &QProcess::finished, this, [this](int code, QProcess::ExitStatus st) {
        if (!m_running)
            return;
        const QByteArray out = m_proc.readAllStandardOutput(), err = m_proc.readAllStandardError();
        if (st == QProcess::NormalExit && code == kBusy) {
            if (++m_tries >= kTries)
                finish(stillBusy());
            else
                m_wait.start();
            return;
        }
        finish(st == QProcess::NormalExit ? parseScan(code, out, err) : unchecked(QStringLiteral("oysterAV stopped unexpectedly")));
    });
    connect(&m_proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (m_running && e == QProcess::FailedToStart)
            finish(unchecked(QStringLiteral("oysterAV could not start: %1").arg(m_proc.errorString())));
    });
}

void AvScan::start(const QStringList &paths)
{
    m_paths = paths;
    m_tries = 0;
    m_running = true;
    ask();
}

void AvScan::ask()
{
    const QString cli = oystCli();
    if (cli.isEmpty()) {
        // Queued, so done() never comes before start() returns.
        QMetaObject::invokeMethod(this, [this] { finish(notInstalled()); }, Qt::QueuedConnection);
        return;
    }
    m_proc.start(cli, scanArgs(m_paths));
}

void AvScan::cancel()
{
    if (!m_running)
        return;
    m_wait.stop();
    if (m_proc.state() != QProcess::NotRunning) {
        m_running = false;
        m_proc.kill();
        m_proc.waitForFinished(2000);
        m_running = true;
    }
    finish(unchecked(QStringLiteral("cancelled")));
}

void AvScan::finish(const AvResult &r)
{
    if (!m_running)
        return;
    m_running = false;
    emit done(r);
}

AvResult scanBlocking(const QStringList &paths)
{
    const QString cli = oystCli();
    if (cli.isEmpty())
        return notInstalled();
    for (int i = 0; i < kTries; ++i) {
        QProcess p;
        p.start(cli, scanArgs(paths));
        if (!p.waitForStarted())
            return unchecked(QStringLiteral("oysterAV could not start: %1").arg(p.errorString()));
        p.waitForFinished(-1);
        if (p.exitStatus() != QProcess::NormalExit)
            return unchecked(QStringLiteral("oysterAV stopped unexpectedly"));
        if (p.exitCode() != kBusy)
            return parseScan(p.exitCode(), p.readAllStandardOutput(), p.readAllStandardError());
        QThread::msleep(waitMs());
    }
    return stillBusy();
}

} // namespace uqexec
