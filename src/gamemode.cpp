#include "gamemode.h"

#include <QProcess>
#include <QStandardPaths>

namespace uqexec {

QStringList gameModeArgs(const QString &method, qint64 pid)
{
    return {QStringLiteral("--user"), QStringLiteral("call"), QStringLiteral("com.feralinteractive.GameMode"),
            QStringLiteral("/com/feralinteractive/GameMode"), QStringLiteral("com.feralinteractive.GameMode"),
            method, QStringLiteral("i"), QString::number(pid)};
}

static bool call(const QString &method, qint64 pid)
{
    QProcess p;
    p.setStandardOutputFile(QProcess::nullDevice());
    p.setStandardErrorFile(QProcess::nullDevice());
    p.start(QStringLiteral("busctl"), gameModeArgs(method, pid));
    return p.waitForFinished(5000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

bool registerGame(qint64 pid)
{
    if (pid <= 0 || qEnvironmentVariable("UQEXEC_GAMEMODE") == QLatin1String("0") ||
        QStandardPaths::findExecutable(QStringLiteral("gamemoded")).isEmpty())
        return false;
    return call(QStringLiteral("RegisterGame"), pid);
}

void unregisterGame(qint64 pid)
{
    call(QStringLiteral("UnregisterGame"), pid);
}

} // namespace uqexec
