#include "cli.h"
#include "avcheck.h"
#include "certstore.h"
#include "localcert.h"
#include "desktop.h"
#include "apprecord.h"
#include "clijson.h"
#include "config.h"
#include "installer.h"
#include "paths.h"
#include "peinfo.h"
#include "runner.h"
#include "session.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>

namespace uqexec {

QString usage()
{
    return QStringLiteral(
        "uqexec " UQEXEC_VERSION ": Windows programs as uQ apps, each in its own sandbox\n\n"
        "  uqexec [FILE.exe|FILE.msi]           open the window (and offer to install FILE)\n"
        "  uqexec --app ID                      open the window at one app\n"
        "  uqexec install FILE [--name N] [--id ID] [--runner wine|proton] [--portable] [-- ARGS]\n"
        "  uqexec run [--app ID] FILE [ARGS]    run a program once, sandboxed, without installing\n"
        "                                       (--app: inside an installed app, e.g. a patch or mod)\n"
        "  uqexec launch ID [--entry N] [FILES] start an app (what its menu entry runs)\n"
        "  uqexec list [--json]                 installed Windows apps\n"
        "  uqexec info ID [--json]              one app: runner, entries, permissions\n"
        "  uqexec perms ID [NAME=on|off ...] [folders+=PATH] [folders-=KEY] [--json]\n"
        "  uqexec set ID name|runner|proton|display VALUE\n"
        "  uqexec set ID card auto|builtin|discrete     the graphics card its programs use\n"
        "  uqexec set ID overlay on|off                 frame rate display (MangoHud)\n"
        "  uqexec set ID upscale off|fsr|nis            draw smaller and enlarge (gamescope, experimental)\n"
        "  uqexec set ID render 77|67|59|50             how much smaller, in percent of the screen\n"
        "  uqexec entry-add ID PATH [--name N]  add a program of the app to the menu\n"
        "  uqexec entry-remove ID N             take entry N out of the menu\n"
        "  uqexec check ID [--all]              have oysterAV look at what the app changed (--all: everything)\n"
        "  uqexec certs ID [--json]             certificates the app could have Linux trust\n"
        "  uqexec trust ID on|off [THUMBPRINT]  trust one on Linux (none: the one uQexec made for it)\n"
        "  uqexec tool ID winecfg|regedit|taskmgr|explorer|cmd|uninstaller|kill\n"
        "  uqexec tool --prefix DIR winecfg|regedit|taskmgr|explorer|uninstaller|kill\n"
        "                                       the same for a Wine prefix uQexec didn't make\n"
        "  uqexec remove ID                     remove the app (its folder goes to the trash)\n"
        "  uqexec inspect FILE [--json]         what a Windows file is (name, installer or not)\n"
        "  uqexec config [KEY [VALUE]] [--json] defaults for new apps\n"
        "  uqexec doctor [--json]               check Wine, umu-launcher, bwrap and icoutils\n"
        "\nEvery program installed or run, and every file an app adds, is checked by oysterAV first\n"
        "(config virus_check: block, warn or off). A blocked step exits 3.\n");
}

bool isCliCommand(const QStringList &args)
{
    static const QStringList cmds = {
        QStringLiteral("install"), QStringLiteral("run"), QStringLiteral("launch"), QStringLiteral("list"),
        QStringLiteral("info"), QStringLiteral("perms"), QStringLiteral("set"), QStringLiteral("entry-add"),
        QStringLiteral("entry-remove"), QStringLiteral("tool"), QStringLiteral("trust"), QStringLiteral("certs"), QStringLiteral("check"), QStringLiteral("remove"), QStringLiteral("inspect"),
        QStringLiteral("config"), QStringLiteral("doctor"), QStringLiteral("--help"), QStringLiteral("-h"),
        QStringLiteral("help"), QStringLiteral("--version")};
    return !args.isEmpty() && cmds.contains(args.first());
}

static QString unixFile(const QString &a)
{
    return a.startsWith(QLatin1String("file://")) ? QUrl(a).toLocalFile() : QFileInfo(a).absoluteFilePath();
}

int launchApp(const QString &id, int entry, const QStringList &files, QTextStream &err)
{
    AppRecord app;
    QString e;
    if (!AppRecord::load(id, &app, &e)) {
        err << "uqexec: " << e << Qt::endl;
        return 2;
    }
    if (entry < 0 || entry >= app.entries.size()) {
        err << "uqexec: " << app.name << " has no menu entry " << entry << Qt::endl;
        return 2;
    }
    const Entry &en = app.entries.at(entry);
    const QString exe = windowsToUnix(app.prefix(), en.exe);
    if (exe.isEmpty() || !QFileInfo::exists(exe)) {
        qWarning("[UQEXEC-006] %s: the program %s is gone from its prefix", qPrintable(id), qPrintable(en.exe));
        err << "uqexec: " << en.exe << " is no longer installed in " << app.name << Qt::endl;
        return 1;
    }
    QStringList args = splitWindowsArgs(en.args);
    QStringList shared;
    for (const QString &f : files) {
        const QString path = unixFile(f);
        args.append(unixToWindows(app.prefix(), path));
        shared.append(path); // a file you open with the app is the app's to read and save
    }
    // oysterAV first: what the app added or changed since its last check (avcheck.h).
    if (QString ae; !avGateApp(app, app.name, &ae)) {
        err << "uqexec: " << ae << Qt::endl;
        return 3;
    }
    // Certificates some apps make with Windows-only tools (Lovense Connect's local HTTPS).
    if (QString ce; !prepareLocalCert(app, &ce))
        qWarning("[UQEXEC-008] %s: can't make its local HTTPS certificate: %s", qPrintable(id), qPrintable(ce));
    Command cmd = programCommand(app, exe, args, en.workDir.isEmpty() ? QString() : windowsToUnix(app.prefix(), en.workDir));
    cmd.readWrite.append(shared);
    cmd.game = en.category == QLatin1String("Game");
    applyGraphics(app, GraphicsHost::current(), cmd);
    const int code = Session::runBlocking(app, cmd, QStringLiteral("run"), &e);
    if (code < 0 && !e.isEmpty())
        err << "uqexec: " << e << Qt::endl;
    noticeNewRoots(app); // a root certificate the app added for itself (certstore.h)
    avAfterRun(app);     // what it downloaded or updated while it ran
    // Programs often register their file types on first run: pick them up for "Open with".
    QString de;
    if (!writeDesktopFiles(app, &de))
        qWarning("[UQEXEC-012] can't refresh the menu entries of %s: %s", qPrintable(id), qPrintable(de));
    return code < 0 ? 1 : code;
}

int runOnce(const QString &file, const QStringList &args, QTextStream &err, const QString &inApp)
{
    const QString path = unixFile(file);
    if (!inspectExe(path).isWindows) {
        err << "uqexec: " << file << " is not a Windows program" << Qt::endl;
        return 2;
    }
    // oysterAV looks at it before Wine does (avcheck.h).
    if (QString ae; !avGateFiles({path}, QFileInfo(path).fileName(), &ae)) {
        err << "uqexec: " << ae << ". It was not run." << Qt::endl;
        return 3;
    }
    AppRecord app;
    if (!inApp.isEmpty()) {
        // A patch, mod or second program for an app already installed: its prefix, its sandbox.
        QString le;
        if (!AppRecord::load(inApp, &app, &le)) {
            err << "uqexec: " << le << Qt::endl;
            return 2;
        }
    } else if (!AppRecord::load(QStringLiteral("run-once"), &app)) {
        const Config cfg = Config::load();
        app.id = QStringLiteral("run-once");
        app.name = QStringLiteral("Run once");
        app.runner = cfg.runner;
        app.perms = cfg.perms;
        app.save();
    }
    // The app it runs in must itself be clear.
    if (QString ae; !avGateApp(app, app.name, &ae)) {
        err << "uqexec: " << ae << Qt::endl;
        return 3;
    }
    QString e;
    const bool msi = path.endsWith(QLatin1String(".msi"), Qt::CaseInsensitive);
    Command cmd = msi ? installerCommand(app, path, args) : programCommand(app, path, args);
    if (!msi)
        applyGraphics(app, GraphicsHost::current(), cmd);
    const int code = Session::runBlocking(app, cmd, QStringLiteral("run"), &e);
    if (code < 0 && !e.isEmpty())
        err << "uqexec: " << e << Qt::endl;
    avAfterRun(app);
    // What it ran may have registered file types (a plug-in, a second program): pick them up.
    if (!inApp.isEmpty() && !writeDesktopFiles(app, &e))
        qWarning("[UQEXEC-012] can't refresh the menu entries of %s: %s", qPrintable(app.id), qPrintable(e));
    return code < 0 ? 1 : code;
}

int runCli(const QStringList &args, QTextStream &out, QTextStream &err)
{
    const QString cmd = args.value(0);
    const bool json = args.contains(QStringLiteral("--json"));
    QStringList rest = args.mid(1);
    rest.removeAll(QStringLiteral("--json"));
    auto fail = [&](const QString &m, int code = 1) {
        err << "uqexec: " << m << Qt::endl;
        return code;
    };
    if (cmd == QLatin1String("--version")) {
        out << "uqexec " << UQEXEC_VERSION << Qt::endl;
        return 0;
    }
    if (cmd == QLatin1String("--help") || cmd == QLatin1String("-h") || cmd == QLatin1String("help")) {
        out << usage();
        return 0;
    }
    if (cmd == QLatin1String("install")) {
        InstallOptions opt;
        QString file;
        for (int i = 0; i < rest.size(); ++i) {
            const QString &a = rest.at(i);
            if (a == QLatin1String("--")) { opt.args = rest.mid(i + 1); break; }
            if (a == QLatin1String("--name") && i + 1 < rest.size()) opt.name = rest.at(++i);
            else if (a == QLatin1String("--id") && i + 1 < rest.size()) opt.id = rest.at(++i);
            else if (a == QLatin1String("--runner") && i + 1 < rest.size()) opt.runner = rest.at(++i);
            else if (a == QLatin1String("--portable")) opt.portable = true;
            else if (file.isEmpty()) file = unixFile(a);
            else return fail(QStringLiteral("unexpected argument %1").arg(a), 2);
        }
        if (file.isEmpty())
            return fail(QStringLiteral("install needs a file"), 2);
        if (!opt.runner.isEmpty() && !isRunner(opt.runner))
            return fail(QStringLiteral("--runner is wine or proton"), 2);
        AppRecord app;
        QString e;
        if (!Installer::installBlocking(file, opt, &app, &e, [&](const QString &l) { if (!l.isEmpty()) out << l << Qt::endl; }))
            return fail(e);
        out << "Installed " << app.name << " as " << app.id << " (" << app.entries.size() << " menu "
            << (app.entries.size() == 1 ? "entry" : "entries") << ")" << Qt::endl;
        return 0;
    }
    if (cmd == QLatin1String("run")) {
        QString inApp;
        if (rest.value(0) == QLatin1String("--app")) {
            inApp = rest.value(1);
            rest = rest.mid(2);
            if (inApp.isEmpty())
                return fail(QStringLiteral("--app needs an app id"), 2);
        }
        if (rest.isEmpty())
            return fail(QStringLiteral("run needs a file"), 2);
        return runOnce(rest.first(), rest.mid(1), err, inApp);
    }
    if (cmd == QLatin1String("launch")) {
        int entry = 0;
        const int e = int(rest.indexOf(QStringLiteral("--entry")));
        if (e >= 0 && e + 1 < rest.size()) {
            entry = rest.at(e + 1).toInt();
            rest.remove(e, 2);
        }
        if (rest.isEmpty())
            return fail(QStringLiteral("launch needs an app id"), 2);
        return launchApp(rest.first(), entry, rest.mid(1), err);
    }
    if (cmd == QLatin1String("check")) {
        AppRecord app;
        QString e;
        if (!AppRecord::load(rest.value(0), &app, &e))
            return fail(e, 2);
        const AvResult r = checkApp(app, rest.contains(QStringLiteral("--all")));
        const AvState st = loadAvState(app.id);
        if (r.verdict == AvResult::Unchecked)
            return fail(avSentence(r, app.name), 2);
        if (st.flagged()) {
            AvResult f;
            f.verdict = AvResult::Threat;
            f.threats = st.threats;
            out << avSentence(f, app.name) << Qt::endl;
            for (const Threat &t : st.threats)
                out << "  " << t.name << "  " << t.path << Qt::endl;
            return 1;
        }
        out << avSentence(r, app.name) << Qt::endl;
        return 0;
    }
    return runInfoCli(cmd, rest, json, out, err);
}

} // namespace uqexec
