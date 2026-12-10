#include "foreign.h"
#include "paths.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>

namespace uqexec {

QStringList foreignToolNames()
{
    return {QStringLiteral("winecfg"), QStringLiteral("regedit"), QStringLiteral("taskmgr"),
            QStringLiteral("explorer"), QStringLiteral("uninstaller"), QStringLiteral("kill")};
}

QString foreignPrefixProblem(const QString &dir)
{
    const QString d = QDir::cleanPath(QFileInfo(dir).absoluteFilePath());
    const QDir q(d);
    if (!QFileInfo(d + QStringLiteral("/system.reg")).isFile() || !QFileInfo(d + QStringLiteral("/drive_c")).isDir())
        return QStringLiteral("%1 is not a Wine prefix (it has no system.reg and drive_c)").arg(d);
    if (isInside(d, appsDir()))
        return QStringLiteral("%1 belongs to a uQexec app: use uqexec tool with its id").arg(d);
    // Proton: <library>/steamapps/compatdata/<appid>/pfx, with Proton's "version" file beside it.
    if (q.dirName() == QLatin1String("pfx") && QFileInfo(d + QStringLiteral("/../version")).isFile())
        return QStringLiteral("%1 is a Proton prefix: open it from the game's launcher").arg(d);
    if (d.contains(QLatin1String("/compatdata/")))
        return QStringLiteral("%1 is a Proton prefix: open it from the game's launcher").arg(d);
    // Bottles keeps bottle.yml in the prefix itself, with the runner it pinned.
    if (QFileInfo(d + QStringLiteral("/bottle.yml")).isFile())
        return QStringLiteral("%1 is a Bottles bottle: open its tools in Bottles").arg(d);
    return QString();
}

QStringList foreignToolArgv(const QString &tool)
{
    if (!foreignToolNames().contains(tool))
        return {};
    if (tool == QLatin1String("kill"))
        return {QStringLiteral("wineserver"), QStringLiteral("-k")};
    // As the app tools do: wait for every Windows program the tool started (wineserver -w).
    return {QStringLiteral("sh"), QStringLiteral("-c"), QStringLiteral("\"$@\"; rc=$?; wineserver -w; exit $rc"),
            QStringLiteral("uqexec"), QStringLiteral("wine"), tool};
}

int runForeignTool(const QString &dir, const QString &tool, QString *error)
{
    const QString problem = foreignPrefixProblem(dir);
    const QStringList argv = foreignToolArgv(tool);
    if (!problem.isEmpty() || argv.isEmpty()) {
        if (error)
            *error = !problem.isEmpty() ? problem : QStringLiteral("tool is one of %1").arg(foreignToolNames().join(QStringLiteral(", ")));
        return -1;
    }
    QProcess p;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("WINEPREFIX"), QDir::cleanPath(QFileInfo(dir).absoluteFilePath()));
    env.insert(QStringLiteral("WINEDLLOVERRIDES"), QStringLiteral("winemenubuilder.exe=d"));
    p.setProcessEnvironment(env);
    p.setWorkingDirectory(dir + QStringLiteral("/drive_c"));
    p.setProcessChannelMode(QProcess::ForwardedChannels);
    p.start(argv.first(), argv.mid(1));
    if (!p.waitForStarted()) {
        if (error)
            *error = QStringLiteral("can't start %1: %2").arg(argv.first(), p.errorString());
        return -1;
    }
    p.waitForFinished(-1);
    return p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
}

} // namespace uqexec
