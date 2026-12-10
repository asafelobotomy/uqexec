#include "perms.h"

#include <QDir>
#include <QJsonArray>
#include <QStandardPaths>

namespace uqexec {

namespace {
struct FolderKey {
    const char *key;
    const char *label;
    QStandardPaths::StandardLocation loc;
};
const FolderKey kFolders[] = {
    {"documents", "Documents", QStandardPaths::DocumentsLocation},
    {"download", "Downloads", QStandardPaths::DownloadLocation},
    {"pictures", "Pictures", QStandardPaths::PicturesLocation},
    {"music", "Music", QStandardPaths::MusicLocation},
    {"videos", "Videos", QStandardPaths::MoviesLocation},
    {"desktop", "Desktop", QStandardPaths::DesktopLocation},
};
const char *const kSwitches[] = {"home", "network", "display", "sound", "gpu", "input", "portals", "drives",
                                 "camera", "serial"};
} // namespace

QStringList folderKeys()
{
    QStringList out;
    for (const auto &f : kFolders)
        out.append(QString::fromLatin1(f.key));
    return out;
}

QString resolveFolder(const QString &keyOrPath)
{
    if (QDir::isAbsolutePath(keyOrPath))
        return QDir::cleanPath(keyOrPath);
    for (const auto &f : kFolders) {
        if (keyOrPath == QLatin1String(f.key)) {
            const QString p = QStandardPaths::writableLocation(f.loc);
            // An unset XDG dir falls back to $HOME itself: never hand out the whole home that way.
            return QDir::cleanPath(p) == QDir::cleanPath(QDir::homePath()) ? QString() : p;
        }
    }
    return QString();
}

QString folderLabel(const QString &keyOrPath)
{
    for (const auto &f : kFolders) {
        if (keyOrPath == QLatin1String(f.key))
            return QString::fromLatin1(f.label);
    }
    return keyOrPath;
}

Perms Perms::defaults()
{
    Perms p;
    p.folders = {QStringLiteral("documents"), QStringLiteral("download"), QStringLiteral("pictures"),
                 QStringLiteral("music"), QStringLiteral("videos")};
    return p;
}

QStringList Perms::switchNames()
{
    QStringList out;
    for (const char *s : kSwitches)
        out.append(QString::fromLatin1(s));
    return out;
}

bool Perms::flag(const QString &n) const
{
    if (n == QLatin1String("home")) return home;
    if (n == QLatin1String("network")) return network;
    if (n == QLatin1String("display")) return display;
    if (n == QLatin1String("sound")) return sound;
    if (n == QLatin1String("gpu")) return gpu;
    if (n == QLatin1String("input")) return input;
    if (n == QLatin1String("portals")) return portals;
    if (n == QLatin1String("drives")) return drives;
    if (n == QLatin1String("camera")) return camera;
    if (n == QLatin1String("serial")) return serial;
    return false;
}

void Perms::setFlag(const QString &n, bool on)
{
    if (n == QLatin1String("home")) home = on;
    else if (n == QLatin1String("network")) network = on;
    else if (n == QLatin1String("display")) display = on;
    else if (n == QLatin1String("sound")) sound = on;
    else if (n == QLatin1String("gpu")) gpu = on;
    else if (n == QLatin1String("input")) input = on;
    else if (n == QLatin1String("portals")) portals = on;
    else if (n == QLatin1String("drives")) drives = on;
    else if (n == QLatin1String("camera")) camera = on;
    else if (n == QLatin1String("serial")) serial = on;
}

Perms Perms::fromJson(const QJsonObject &o, const Perms &fallback)
{
    Perms p = fallback;
    if (o.contains(QLatin1String("folders"))) {
        p.folders.clear();
        for (const auto &v : o.value(QLatin1String("folders")).toArray()) {
            if (v.isString() && !v.toString().isEmpty())
                p.folders.append(v.toString());
        }
    }
    for (const QString &n : switchNames()) {
        if (o.value(n).isBool())
            p.setFlag(n, o.value(n).toBool());
    }
    return p;
}

QJsonObject Perms::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("folders"), QJsonArray::fromStringList(folders));
    for (const QString &n : switchNames())
        o.insert(n, flag(n));
    return o;
}

static bool parseBool(const QString &v, bool *ok)
{
    const QString s = v.trimmed().toLower();
    *ok = true;
    if (s == QLatin1String("on") || s == QLatin1String("true") || s == QLatin1String("yes") || s == QLatin1String("1"))
        return true;
    if (s == QLatin1String("off") || s == QLatin1String("false") || s == QLatin1String("no") || s == QLatin1String("0"))
        return false;
    *ok = false;
    return false;
}

static QString checkFolder(const QString &f)
{
    if (QDir::isAbsolutePath(f) || folderKeys().contains(f))
        return QString();
    return QStringLiteral("unknown folder \"%1\": use %2 or an absolute path")
        .arg(f, folderKeys().join(QStringLiteral(", ")));
}

QString Perms::apply(const QString &assignment)
{
    const int eq = assignment.indexOf(u'=');
    if (eq <= 0)
        return QStringLiteral("expected name=value, got \"%1\"").arg(assignment);
    QString name = assignment.left(eq).trimmed();
    const QString value = assignment.mid(eq + 1).trimmed();
    QChar op = u'=';
    if (name.endsWith(u'+') || name.endsWith(u'-')) {
        op = name.back();
        name.chop(1);
    }
    if (name == QLatin1String("folders")) {
        const QStringList items = value.split(u',', Qt::SkipEmptyParts);
        for (const QString &i : items) {
            if (const QString e = checkFolder(i.trimmed()); !e.isEmpty())
                return e;
        }
        if (op == u'=')
            folders.clear();
        for (const QString &raw : items) {
            const QString i = QDir::isAbsolutePath(raw.trimmed()) ? QDir::cleanPath(raw.trimmed()) : raw.trimmed();
            if (op == u'-')
                folders.removeAll(i);
            else if (!folders.contains(i))
                folders.append(i);
        }
        return QString();
    }
    if (!switchNames().contains(name) || op != u'=')
        return QStringLiteral("unknown permission \"%1\"").arg(assignment.left(eq));
    bool ok = false;
    const bool on = parseBool(value, &ok);
    if (!ok)
        return QStringLiteral("%1 takes on or off, not \"%2\"").arg(name, value);
    setFlag(name, on);
    return QString();
}

bool Perms::grantsMoreThan(const Perms &before) const
{
    for (const QString &n : switchNames())
        if (flag(n) && !before.flag(n))
            return true;
    for (const QString &f : folders)
        if (!before.folders.contains(f))
            return true;
    return false;
}

} // namespace uqexec
