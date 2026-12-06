#include "paths.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace uqexec {

static QString absEnv(const char *name)
{
    const QString v = qEnvironmentVariable(name);
    return QDir::isAbsolutePath(v) ? QDir::cleanPath(v) : QString();
}

QString dataHome()
{
    QString d = absEnv("UQEXEC_DATA_HOME");
    if (d.isEmpty())
        d = absEnv("XDG_DATA_HOME");
    return d.isEmpty() ? QDir::homePath() + QStringLiteral("/.local/share") : d;
}

QString dataRoot() { return dataHome() + QStringLiteral("/uqexec"); }
QString appsDir() { return dataRoot() + QStringLiteral("/apps"); }
QString appDir(const QString &id) { return appsDir() + u'/' + id; }
QString prefixDir(const QString &id) { return appDir(id) + QStringLiteral("/prefix"); }
QString applicationsDir() { return dataHome() + QStringLiteral("/applications"); }
QString iconsDir() { return dataHome() + QStringLiteral("/icons/hicolor"); }

QString configPath()
{
    const QString c = absEnv("UQEXEC_CONFIG");
    if (!c.isEmpty())
        return c;
    QString base = absEnv("XDG_CONFIG_HOME");
    if (base.isEmpty())
        base = QDir::homePath() + QStringLiteral("/.config");
    return base + QStringLiteral("/uqexec/config.json");
}

// One step down from `dir` to the entry called `part`, ignoring case if the exact name is absent.
static QString childNoCase(const QString &dir, const QString &part)
{
    if (QFileInfo::exists(dir + u'/' + part))
        return part;
    const QStringList names = QDir(dir).entryList(QDir::AllEntries | QDir::Hidden | QDir::System |
                                                  QDir::NoDotAndDotDot);
    for (const QString &n : names) {
        if (n.compare(part, Qt::CaseInsensitive) == 0)
            return n;
    }
    return part;
}

QString windowsToUnix(const QString &prefix, const QString &winPath)
{
    QString p = winPath.trimmed();
    if (p.startsWith(u'"') && p.endsWith(u'"') && p.size() >= 2)
        p = p.mid(1, p.size() - 2);
    if (p.startsWith(u'/'))
        return p;
    if (p.size() < 2 || p.at(1) != u':')
        return QString();
    const QChar drive = p.at(0).toLower();
    QString cur;
    if (drive == u'z')
        cur = QStringLiteral("/");
    else if (drive == u'c')
        cur = prefix + QStringLiteral("/drive_c");
    else
        return QString();
    const QStringList parts = p.mid(2).split(QRegularExpression(QStringLiteral("[\\\\/]+")),
                                             Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part == QLatin1String("."))
            continue;
        if (part == QLatin1String("..")) {
            cur = QFileInfo(cur).path();
            continue;
        }
        cur = QDir::cleanPath(cur + u'/' + childNoCase(cur, part));
    }
    return cur;
}

QString unixToWindows(const QString &prefix, const QString &unixPath)
{
    const QString c = QDir::cleanPath(prefix + QStringLiteral("/drive_c"));
    const QString p = QDir::cleanPath(unixPath);
    if (isInside(p, c)) {
        QString rest = p.mid(c.size());
        rest.replace(u'/', u'\\');
        return QStringLiteral("C:") + (rest.isEmpty() ? QStringLiteral("\\") : rest);
    }
    QString rest = p;
    rest.replace(u'/', u'\\');
    return QStringLiteral("Z:") + rest;
}

QString slugify(const QString &name)
{
    QString out;
    for (const QChar ch : name.toLower()) {
        if ((ch >= u'a' && ch <= u'z') || (ch >= u'0' && ch <= u'9'))
            out.append(ch);
        else if (!out.isEmpty() && !out.endsWith(u'-'))
            out.append(u'-');
    }
    while (out.endsWith(u'-'))
        out.chop(1);
    return out.left(48);
}

bool isInside(const QString &path, const QString &dir)
{
    const QString p = QDir::cleanPath(path), d = QDir::cleanPath(dir);
    return p == d || p.startsWith(d.endsWith(u'/') ? d : d + u'/');
}

} // namespace uqexec
