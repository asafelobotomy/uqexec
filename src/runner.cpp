#include "runner.h"
#include "config.h"
#include "paths.h"

#include <QDir>
#include <QFileInfo>

namespace uqexec {

QStringList toolNames()
{
    return {QStringLiteral("winecfg"), QStringLiteral("regedit"), QStringLiteral("taskmgr"),
            QStringLiteral("explorer"), QStringLiteral("cmd"), QStringLiteral("uninstaller"),
            QStringLiteral("kill"), QStringLiteral("boot")};
}

QStringList runnerPrograms(const QString &runner)
{
    if (runner == QLatin1String("proton"))
        return {QStringLiteral("umu-run"), QStringLiteral("bwrap")};
    return {QStringLiteral("wine"), QStringLiteral("wineserver"), QStringLiteral("bwrap")};
}

QStringList splitWindowsArgs(const QString &text)
{
    QStringList out;
    QString cur;
    bool quoted = false, any = false;
    for (const QChar c : text) {
        if (c == u'"') {
            quoted = !quoted;
            any = true;
        } else if (c.isSpace() && !quoted) {
            if (any || !cur.isEmpty())
                out.append(cur);
            cur.clear();
            any = false;
        } else {
            cur.append(c);
        }
    }
    if (any || !cur.isEmpty())
        out.append(cur);
    return out;
}

namespace {
// The environment both runners share.
Command base(const AppRecord &app)
{
    Command c;
    c.env.insert(QStringLiteral("WINEPREFIX"), app.prefix());
    // Wine's own menu builder stays off: uQexec writes the menu entries itself, and only for
    // what it installed (Wine bugs 19182, 20612).
    c.env.insert(QStringLiteral("WINEDLLOVERRIDES"), QStringLiteral("winemenubuilder.exe=d"));
    if (qEnvironmentVariableIsEmpty("UQEXEC_DEBUG"))
        c.env.insert(QStringLiteral("WINEDEBUG"), QStringLiteral("-all"));
    if (app.runner == QLatin1String("proton")) {
        const QString shared = dataHome();
        // umu keeps Proton and the Steam runtime here: shared by every app, downloaded once.
        c.readWrite = {shared + QStringLiteral("/umu"), shared + QStringLiteral("/Steam/compatibilitytools.d"),
                       QDir::homePath() + QStringLiteral("/.cache/umu")};
        c.nestsSandbox = true;
        c.env.insert(QStringLiteral("GAMEID"), QStringLiteral("umu-default"));
        c.env.insert(QStringLiteral("STORE"), QStringLiteral("none"));
        c.env.insert(QStringLiteral("PROTONPATH"), app.proton.isEmpty() ? Config::load().proton : app.proton);
        if (app.display == QLatin1String("wayland"))
            c.env.insert(QStringLiteral("PROTON_ENABLE_WAYLAND"), QStringLiteral("1"));
    }
    return c;
}

// Wine returns when the first program exits; an installer that hands over to a second one would
// look finished. `wineserver -w` waits until the prefix has no Windows processes left.
QStringList wineWaiting(const QStringList &argv)
{
    QStringList a{QStringLiteral("sh"), QStringLiteral("-c"),
                  QStringLiteral("\"$@\"; rc=$?; wineserver -w; exit $rc"), QStringLiteral("uqexec")};
    a.append(argv);
    return a;
}

Command wrap(const AppRecord &app, Command c, const QStringList &wineArgv, bool wait)
{
    if (app.runner == QLatin1String("proton")) {
        // umu's default verb (waitforexitandrun) already waits for the prefix.
        QStringList a{QStringLiteral("umu-run")};
        a.append(wineArgv.mid(1));
        c.argv = a;
    } else {
        if (app.display == QLatin1String("wayland"))
            c.env.insert(QStringLiteral("DISPLAY"), QString()); // Wine picks Wayland when DISPLAY is empty
        c.argv = wait ? wineWaiting(wineArgv) : wineArgv;
    }
    return c;
}
} // namespace

Command programCommand(const AppRecord &app, const QString &exe, const QStringList &args, const QString &workDir)
{
    Command c = base(app);
    c.cwd = workDir.isEmpty() ? QFileInfo(exe).path() : workDir;
    if (!isInside(exe, app.dir()))
        c.readOnly.append(QFileInfo(exe).path());
    c.outputToLog = true;
    QStringList argv{QStringLiteral("wine"), exe};
    argv.append(args);
    return wrap(app, c, argv, true);
}

Command installerCommand(const AppRecord &app, const QString &file, const QStringList &args)
{
    Command c = base(app);
    const QFileInfo fi(file);
    c.cwd = fi.path();
    c.readOnly.append(fi.path());
    QStringList argv{QStringLiteral("wine")};
    if (fi.suffix().compare(QLatin1String("msi"), Qt::CaseInsensitive) == 0)
        argv << QStringLiteral("msiexec") << QStringLiteral("/i");
    argv << fi.absoluteFilePath();
    argv.append(args);
    return wrap(app, c, argv, true);
}

Command toolCommand(const AppRecord &app, const QString &tool)
{
    Command c = base(app);
    c.cwd = app.prefix() + QStringLiteral("/drive_c");
    if (tool == QLatin1String("kill")) {
        // Ends every Windows program of this app at once.
        c.argv = app.runner == QLatin1String("proton")
            ? QStringList{QStringLiteral("umu-run"), QStringLiteral("wineserver"), QStringLiteral("-k")}
            : QStringList{QStringLiteral("wineserver"), QStringLiteral("-k")};
        return c;
    }
    if (tool == QLatin1String("boot")) {
        c.cwd = app.dir();
        return wrap(app, c, {QStringLiteral("wine"), QStringLiteral("wineboot"), QStringLiteral("-i")}, true);
    }
    return wrap(app, c, {QStringLiteral("wine"), tool}, true);
}

} // namespace uqexec
