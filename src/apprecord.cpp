#include "apprecord.h"
#include "config.h"
#include "paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <algorithm>

namespace uqexec {

bool isRunner(const QString &r) { return r == QLatin1String("wine") || r == QLatin1String("proton"); }

QJsonObject Entry::toJson() const
{
    QJsonObject o{{QStringLiteral("name"), name}, {QStringLiteral("exe"), exe}};
    if (!args.isEmpty()) o.insert(QStringLiteral("args"), args);
    if (!workDir.isEmpty()) o.insert(QStringLiteral("workdir"), workDir);
    if (!icon.isEmpty()) o.insert(QStringLiteral("icon"), icon);
    if (!category.isEmpty()) o.insert(QStringLiteral("category"), category);
    return o;
}

// Up to the first NUL: records written before 0.1.4 could hold a shortcut's closing NUL.
static QString upToNul(const QString &s)
{
    const qsizetype n = s.indexOf(QChar(u'\0'));
    return n < 0 ? s : s.left(n);
}

Entry Entry::fromJson(const QJsonObject &o)
{
    Entry e;
    e.name = o.value(QLatin1String("name")).toString();
    e.exe = upToNul(o.value(QLatin1String("exe")).toString());
    e.args = upToNul(o.value(QLatin1String("args")).toString());
    e.workDir = upToNul(o.value(QLatin1String("workdir")).toString());
    e.icon = o.value(QLatin1String("icon")).toString();
    e.category = o.value(QLatin1String("category")).toString();
    return e;
}

QString Entry::wmClass() const
{
    QString p = exe;
    p.replace(u'\\', u'/');
    return p.section(u'/', -1).toLower();
}

QJsonObject AppRecord::toJson() const
{
    QJsonArray list;
    for (const Entry &e : entries)
        list.append(e.toJson());
    QJsonObject o{{QStringLiteral("id"), id},           {QStringLiteral("name"), name},
                  {QStringLiteral("runner"), runner},   {QStringLiteral("display"), display},
                  {QStringLiteral("source"), source},   {QStringLiteral("created"), created},
                  {QStringLiteral("entries"), list},    {QStringLiteral("perms"), perms.toJson()},
                  {QStringLiteral("graphics"), graphics.toJson()}};
    if (!proton.isEmpty())
        o.insert(QStringLiteral("proton"), proton);
    return o;
}

AppRecord AppRecord::fromJson(const QJsonObject &o)
{
    AppRecord a;
    a.id = o.value(QLatin1String("id")).toString();
    a.name = o.value(QLatin1String("name")).toString(a.id);
    const QString r = o.value(QLatin1String("runner")).toString();
    a.runner = isRunner(r) ? r : QStringLiteral("wine");
    a.proton = o.value(QLatin1String("proton")).toString();
    a.display = o.value(QLatin1String("display")).toString() == QLatin1String("wayland")
        ? QStringLiteral("wayland") : QStringLiteral("auto");
    a.source = o.value(QLatin1String("source")).toString();
    a.created = o.value(QLatin1String("created")).toString();
    for (const auto &v : o.value(QLatin1String("entries")).toArray()) {
        const Entry e = Entry::fromJson(v.toObject());
        if (!e.exe.isEmpty())
            a.entries.append(e);
    }
    a.perms = Perms::fromJson(o.value(QLatin1String("perms")).toObject(), Config::load().perms);
    a.graphics = Graphics::fromJson(o.value(QLatin1String("graphics")).toObject());
    return a;
}

QString AppRecord::dir() const { return appDir(id); }
QString AppRecord::prefix() const { return prefixDir(id); }
QString AppRecord::desktopName(int n) const { return QStringLiteral("uqexec-%1-%2.desktop").arg(id).arg(n); }

bool AppRecord::load(const QString &id, AppRecord *out, QString *error)
{
    if (id.isEmpty() || id != slugify(id) || id.startsWith(u'-')) {
        if (error) *error = QStringLiteral("\"%1\" is not an app id").arg(id);
        return false;
    }
    QFile f(appDir(id) + QStringLiteral("/app.json"));
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("no Windows app called \"%1\" (uqexec list shows them)").arg(id);
        return false;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.read(4 << 20), &pe);
    if (!doc.isObject()) {
        if (error) *error = QStringLiteral("%1: %2").arg(f.fileName(), pe.errorString());
        return false;
    }
    *out = fromJson(doc.object());
    out->id = id; // the folder decides, whatever the file says
    return true;
}

bool AppRecord::save(QString *error) const
{
    if (!QDir().mkpath(dir())) {
        if (error) *error = QStringLiteral("can't create %1").arg(dir());
        return false;
    }
    QSaveFile f(dir() + QStringLiteral("/app.json"));
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(toJson()).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error) *error = QStringLiteral("can't write %1: %2").arg(f.fileName(), f.errorString());
        return false;
    }
    return true;
}

QList<AppRecord> AppRecord::all()
{
    QList<AppRecord> out;
    const QStringList ids = QDir(appsDir()).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &id : ids) {
        AppRecord a;
        if (load(id, &a))
            out.append(a);
    }
    std::sort(out.begin(), out.end(), [](const AppRecord &x, const AppRecord &y) {
        return x.name.compare(y.name, Qt::CaseInsensitive) < 0;
    });
    return out;
}

QString AppRecord::freeId(const QString &wanted)
{
    QString base = slugify(wanted);
    if (base.isEmpty())
        base = QStringLiteral("app");
    QString id = base;
    for (int n = 2; QFileInfo::exists(appDir(id)); ++n)
        id = QStringLiteral("%1-%2").arg(base).arg(n);
    return id;
}

} // namespace uqexec
