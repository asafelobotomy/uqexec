#include "clijson.h"
#include "avcheck.h"
#include "config.h"
#include "desktop.h"
#include "foreign.h"
#include "installer.h"
#include "certstore.h"
#include "localcert.h"
#include "paths.h"
#include "peinfo.h"
#include "runner.h"
#include "session.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>

namespace uqexec {

static void printJson(QTextStream &out, const QJsonValue &v)
{
    out << (v.isArray() ? QJsonDocument(v.toArray()) : QJsonDocument(v.toObject())).toJson(QJsonDocument::Compact)
        << Qt::endl;
}

QJsonObject appJson(const AppRecord &app)
{
    QJsonObject o = app.toJson();
    QJsonArray folders;
    for (const QString &f : app.perms.folders)
        folders.append(QJsonObject{{QStringLiteral("key"), f}, {QStringLiteral("label"), folderLabel(f)},
                                   {QStringLiteral("path"), resolveFolder(f)}});
    o.insert(QStringLiteral("folders"), folders);
    o.insert(QStringLiteral("localHttps"), !localRootFile(app.id).isEmpty());
    // What oysterAV last said (avcheck.h): when, and anything it flagged that is still there.
    const AvState av = loadAvState(app.id);
    QJsonArray threats;
    for (const Threat &t : av.threats)
        threats.append(QJsonObject{{QStringLiteral("path"), t.path}, {QStringLiteral("name"), t.name}});
    o.insert(QStringLiteral("av"), QJsonObject{{QStringLiteral("checked"), double(av.checked)}, {QStringLiteral("threats"), threats}});
    return o;
}

QJsonObject certJson(const CertEntry &c)
{
    return {{QStringLiteral("thumbprint"), c.thumbprint}, {QStringLiteral("name"), c.name}, {QStringLiteral("source"), c.source},
            {QStringLiteral("recipe"), c.recipe}, {QStringLiteral("permitted"), QJsonArray::fromStringList(c.permitted)},
            {QStringLiteral("broad"), c.broad}, {QStringLiteral("trusted"), c.trusted}};
}

QJsonObject doctorJson()
{
    QJsonObject o;
    for (const char *p : {"wine", "wineserver", "umu-run", "bwrap", "xdg-dbus-proxy", "wrestool", "icotool", "gamescope", "mangohud"})
        o.insert(QString::fromLatin1(p), !QStandardPaths::findExecutable(QString::fromLatin1(p)).isEmpty());
    o.insert(QStringLiteral("oyst-cli"), !oystCli().isEmpty());
    return o;
}

static bool loadApp(const QStringList &rest, AppRecord *app, QTextStream &err)
{
    QString e;
    if (rest.isEmpty()) {
        err << "uqexec: this command needs an app id (uqexec list shows them)" << Qt::endl;
        return false;
    }
    if (!AppRecord::load(rest.first(), app, &e)) {
        err << "uqexec: " << e << Qt::endl;
        return false;
    }
    return true;
}

static void printApp(const AppRecord &a, QTextStream &out)
{
    out << a.name << " (" << a.id << ")\n  runner: " << a.runner;
    if (a.runner == QLatin1String("proton"))
        out << " (" << (a.proton.isEmpty() ? Config::load().proton : a.proton) << ")";
    out << "\n  display: " << a.display << "\n  card: " << a.graphics.card
        << "\n  overlay: " << (a.graphics.overlay ? "on" : "off") << "\n  upscale: " << a.graphics.upscale;
    if (a.graphics.upscale != QLatin1String("off"))
        out << " from " << a.graphics.render << "%";
    out << "\n  folder: " << a.dir() << "\n";
    for (int i = 0; i < a.entries.size(); ++i)
        out << "  entry " << i << ": " << a.entries.at(i).name << "  " << a.entries.at(i).exe << "\n";
    QStringList perms;
    for (const QString &s : Perms::switchNames())
        perms.append(s + u'=' + (a.perms.flag(s) ? QStringLiteral("on") : QStringLiteral("off")));
    out << "  permissions: " << perms.join(u' ') << "\n  folders: "
        << (a.perms.home ? QStringLiteral("whole home") : a.perms.folders.join(QStringLiteral(", "))) << Qt::endl;
}

int runInfoCli(const QString &cmd, const QStringList &rest, bool json, QTextStream &out, QTextStream &err)
{
    auto fail = [&](const QString &m, int code = 1) {
        err << "uqexec: " << m << Qt::endl;
        return code;
    };
    QString e;
    AppRecord app;
    if (cmd == QLatin1String("list")) {
        QJsonArray list;
        for (const AppRecord &a : AppRecord::all()) {
            if (a.id == QLatin1String("run-once"))
                continue;
            if (json)
                list.append(appJson(a));
            else
                out << a.id << "\t" << a.name << "\t" << a.runner << "\t" << a.entries.size() << " entries" << Qt::endl;
        }
        if (json)
            printJson(out, list);
        return 0;
    }
    if (cmd == QLatin1String("info") || cmd == QLatin1String("perms")) {
        if (!loadApp(rest, &app, err))
            return 2;
        bool changed = false;
        const Perms before = app.perms;
        for (const QString &a : rest.mid(1)) {
            if (cmd != QLatin1String("perms"))
                return fail(QStringLiteral("unexpected argument %1").arg(a), 2);
            if (const QString pe = app.perms.apply(a); !pe.isEmpty())
                return fail(pe, 2);
            changed = true;
        }
        // An app oysterAV flagged gets nothing more (avcheck.h).
        if (changed && app.perms.grantsMoreThan(before) && !avAppClear(app, &e))
            return fail(e, 3);
        if (changed && !app.save(&e))
            return fail(e);
        if (json)
            printJson(out, cmd == QLatin1String("perms") ? app.perms.toJson() : appJson(app));
        else
            printApp(app, out);
        return 0;
    }
    if (cmd == QLatin1String("set")) {
        if (!loadApp(rest, &app, err))
            return 2;
        const QString key = rest.value(1), value = rest.value(2);
        if (key == QLatin1String("name") && !value.trimmed().isEmpty()) app.name = value.trimmed();
        else if (key == QLatin1String("runner") && isRunner(value)) app.runner = value;
        else if (key == QLatin1String("proton")) app.proton = value.trimmed();
        else if (key == QLatin1String("display") && (value == QLatin1String("auto") || value == QLatin1String("wayland"))) app.display = value;
        else if (app.graphics.set(key, value)) {}
        else return fail(QStringLiteral("set takes name TEXT, runner wine|proton, proton VERSION|\"\", display auto|wayland, "
                                        "card auto|builtin|discrete, overlay on|off, upscale off|fsr|nis or render 77|67|59|50"), 2);
        if (!app.save(&e) || !writeDesktopFiles(app, &e))
            return fail(e);
        return 0;
    }
    if (cmd == QLatin1String("entry-add")) {
        if (!loadApp(rest, &app, err) || rest.size() < 2)
            return rest.size() < 2 ? fail(QStringLiteral("entry-add needs an app id and a program"), 2) : 2;
        const int n = rest.indexOf(QStringLiteral("--name"));
        if (!avAppClear(app, &e))
            return fail(e, 3);
        // A program from outside the app is looked at before it joins (avcheck.h); one inside
        // its prefix is covered by the app's own checks.
        if (const QString path = windowsToUnix(app.prefix(), rest.at(1));
            !path.isEmpty() && !isInside(path, app.prefix()) && !avGateFiles({path}, QFileInfo(path).fileName(), &e))
            return fail(e, 3);
        const int added = addEntry(app, rest.at(1), n > 0 ? rest.value(n + 1) : QString(), &e);
        if (added < 0)
            return fail(e);
        out << "Added entry " << added << ": " << app.entries.at(added).name << Qt::endl;
        return 0;
    }
    if (cmd == QLatin1String("entry-remove")) {
        if (!loadApp(rest, &app, err))
            return 2;
        bool ok = false;
        const int n = rest.value(1).toInt(&ok);
        if (!ok || n < 0 || n >= app.entries.size())
            return fail(QStringLiteral("no entry %1").arg(rest.value(1)), 2);
        app.entries.removeAt(n);
        if (!app.save(&e) || !writeDesktopFiles(app, &e))
            return fail(e);
        return 0;
    }
    if (cmd == QLatin1String("tool") && rest.value(0) == QLatin1String("--prefix")) {
        if (rest.size() < 3)
            return fail(QStringLiteral("tool --prefix needs a folder and a tool"), 2);
        const int code = runForeignTool(rest.at(1), rest.at(2), &e);
        return code < 0 ? fail(e, 2) : code;
    }
    if (cmd == QLatin1String("tool")) {
        if (!loadApp(rest, &app, err))
            return 2;
        if (!toolNames().contains(rest.value(1)) || rest.value(1) == QLatin1String("boot"))
            return fail(QStringLiteral("tool is one of winecfg, regedit, taskmgr, explorer, cmd, uninstaller, kill"), 2);
        const int code = Session::runBlocking(app, toolCommand(app, rest.value(1)), QStringLiteral("tool"), &e);
        return code < 0 ? fail(e) : code;
    }
    if (cmd == QLatin1String("certs") || cmd == QLatin1String("trust")) {
        if (!loadApp(rest, &app, err))
            return 2;
        if (cmd == QLatin1String("trust")) {
            const QString v = rest.value(1);
            if (v != QLatin1String("on") && v != QLatin1String("off"))
                return fail(QStringLiteral("trust takes on or off, and a certificate's thumbprint (uqexec certs ID) unless it's uQexec's own"), 2);
            // Linux trusts a certificate only for an app whose files are checked and clean.
            if (v == QLatin1String("on") && !avGateApp(app, app.name, &e))
                return fail(e + QStringLiteral(". Its certificate was not trusted."), 3);
            if (!setCertTrusted(app, rest.value(2), v == QLatin1String("on"), &e))
                return fail(e);
        }
        QJsonArray list;
        for (const CertEntry &c : appCerts(app)) {
            if (json)
                list.append(certJson(c));
            else
                out << (c.trusted ? "trusted      " : "not trusted  ") << c.thumbprint << "  " << c.name << "  ("
                    << (c.source == QLatin1String("uqexec") ? QStringLiteral("made by uQexec for ") + c.recipe : QStringLiteral("added by the app"))
                    << "; " << (c.broad ? QStringLiteral("could vouch for any website") : c.permitted.join(QStringLiteral(", "))) << ")" << Qt::endl;
        }
        if (json)
            printJson(out, list);
        return 0;
    }
    if (cmd == QLatin1String("remove")) {
        if (!loadApp(rest, &app, err))
            return 2;
        if (!removeApp(app, &e))
            return fail(e);
        out << "Removed " << app.name << " (its folder is in the trash)" << Qt::endl;
        return 0;
    }
    if (cmd == QLatin1String("inspect")) {
        const QString path = QFileInfo(rest.value(0)).absoluteFilePath();
        const ExeInfo i = inspectExe(path);
        const QJsonObject o{{QStringLiteral("windows"), i.isWindows}, {QStringLiteral("msi"), i.isMsi},
                            {QStringLiteral("installer"), i.installer}, {QStringLiteral("name"), i.displayName},
                            {QStringLiteral("product"), i.productName}, {QStringLiteral("description"), i.description}};
        if (json)
            printJson(out, o);
        else
            out << (i.isWindows ? (i.installer ? "installer: " : "program: ") : "not a Windows program: ")
                << (i.displayName.isEmpty() ? path : i.displayName) << Qt::endl;
        return i.isWindows ? 0 : 1;
    }
    if (cmd == QLatin1String("config")) {
        Config c = Config::load();
        if (rest.size() >= 2) {
            if (const QString ce = c.set(rest.at(0), rest.mid(1).join(u' ')); !ce.isEmpty())
                return fail(ce, 2);
            return c.save(&e) ? 0 : fail(e);
        }
        if (rest.size() == 1) {
            if (!Config::keys().contains(rest.first()))
                return fail(QStringLiteral("unknown setting %1").arg(rest.first()), 2);
            out << c.get(rest.first()) << Qt::endl;
            return 0;
        }
        QJsonObject o;
        for (const QString &k : Config::keys())
            o.insert(k, c.get(k));
        if (json) {
            // What a new install has, so the Settings page can mark what was changed.
            QJsonObject defaults;
            for (const QString &k : Config::keys())
                defaults.insert(k, Config().get(k));
            o.insert(QStringLiteral("defaults"), defaults);
            printJson(out, o);
        }
        else
            for (const QString &k : Config::keys())
                out << k << " = " << c.get(k) << Qt::endl;
        return 0;
    }
    if (cmd == QLatin1String("doctor")) {
        const QJsonObject d = doctorJson();
        if (json) {
            printJson(out, d);
        } else {
            for (auto it = d.begin(); it != d.end(); ++it)
                out << (it.value().toBool() ? "ok       " : "missing  ") << it.key() << Qt::endl;
        }
        // --json always answers 0: the page reads what is missing from the answer itself.
        return json || (d.value(QLatin1String("wine")).toBool() && d.value(QLatin1String("bwrap")).toBool()) ? 0 : 1;
    }
    return fail(QStringLiteral("unknown command %1 (uqexec --help)").arg(cmd), 2);
}

} // namespace uqexec
