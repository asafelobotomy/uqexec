#include "config.h"
#include "apprecord.h"
#include "paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace uqexec {

Config Config::load()
{
    Config c;
    QFile f(configPath());
    if (!f.open(QIODevice::ReadOnly))
        return c;
    const QJsonObject o = QJsonDocument::fromJson(f.read(1 << 20)).object();
    if (isRunner(o.value(QLatin1String("runner")).toString()))
        c.runner = o.value(QLatin1String("runner")).toString();
    if (!o.value(QLatin1String("proton")).toString().isEmpty())
        c.proton = o.value(QLatin1String("proton")).toString();
    if (o.value(QLatin1String("open_installer")).toString() == QLatin1String("install"))
        c.openInstaller = QStringLiteral("install");
    if (const QString v = o.value(QLatin1String("virus_check")).toString();
        v == QLatin1String("warn") || v == QLatin1String("off"))
        c.virusCheck = v;
    c.perms = Perms::fromJson(o.value(QLatin1String("perms")).toObject());
    return c;
}

bool Config::save(QString *error) const
{
    QDir().mkpath(QFileInfo(configPath()).path());
    QSaveFile f(configPath());
    QJsonObject o{{QStringLiteral("runner"), runner},
                  {QStringLiteral("proton"), proton},
                  {QStringLiteral("open_installer"), openInstaller},
                  {QStringLiteral("virus_check"), virusCheck},
                  {QStringLiteral("perms"), perms.toJson()}};
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error) *error = QStringLiteral("can't write %1: %2").arg(f.fileName(), f.errorString());
        return false;
    }
    return true;
}

QStringList Config::keys()
{
    QStringList k{QStringLiteral("runner"), QStringLiteral("proton"), QStringLiteral("open_installer"),
                  QStringLiteral("virus_check"), QStringLiteral("folders")};
    for (const QString &s : Perms::switchNames())
        k.append(s);
    return k;
}

QString Config::get(const QString &key) const
{
    if (key == QLatin1String("runner")) return runner;
    if (key == QLatin1String("proton")) return proton;
    if (key == QLatin1String("open_installer")) return openInstaller;
    if (key == QLatin1String("virus_check")) return virusCheck;
    if (key == QLatin1String("folders")) return perms.folders.join(u',');
    if (Perms::switchNames().contains(key))
        return perms.flag(key) ? QStringLiteral("on") : QStringLiteral("off");
    return QString();
}

QString Config::set(const QString &key, const QString &value)
{
    if (key == QLatin1String("runner")) {
        if (!isRunner(value))
            return QStringLiteral("runner is wine or proton");
        runner = value;
        return QString();
    }
    if (key == QLatin1String("proton")) {
        if (value.trimmed().isEmpty())
            return QStringLiteral("proton needs a value: UMU-Proton, GE-Proton, a version or a folder");
        proton = value.trimmed();
        return QString();
    }
    if (key == QLatin1String("open_installer")) {
        if (value != QLatin1String("ask") && value != QLatin1String("install"))
            return QStringLiteral("open_installer is ask or install");
        openInstaller = value;
        return QString();
    }
    if (key == QLatin1String("virus_check")) {
        if (value != QLatin1String("block") && value != QLatin1String("warn") && value != QLatin1String("off"))
            return QStringLiteral("virus_check is block, warn or off");
        virusCheck = value;
        return QString();
    }
    if (key == QLatin1String("folders") || Perms::switchNames().contains(key))
        return perms.apply(key + u'=' + value);
    return QStringLiteral("unknown setting \"%1\" (one of: %2)").arg(key, keys().join(QStringLiteral(", ")));
}

} // namespace uqexec
