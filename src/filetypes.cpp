#include "filetypes.h"

#include <QFile>
#include <QMimeDatabase>
#include <QSet>

namespace uqexec {

namespace {
const QString kClasses = QStringLiteral("software\\classes\\");

// A .reg string body (between the quotes) with Wine's escapes undone: \\ \" \n \t.
QString unescape(QStringView s)
{
    QString out;
    out.reserve(s.size());
    for (qsizetype i = 0; i < s.size(); ++i) {
        if (s[i] == u'\\' && i + 1 < s.size()) {
            const QChar n = s[++i];
            out.append(n == u'n' ? QChar(u'\n') : n == u't' ? QChar(u'\t') : n);
        } else {
            out.append(s[i]);
        }
    }
    return out;
}

// The default value (@="...") of every key under Software\Classes, by key path in lower case
// without the "software\classes\" part: ".7z" -> "7-Zip.7z".
void readClasses(const QString &file, QHash<QString, QString> *defaults)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    QString key;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        if (line.startsWith(u'[')) {
            const qsizetype end = line.lastIndexOf(u']');
            const QString k = end > 0 ? unescape(QStringView(line).mid(1, end - 1)).toLower() : QString();
            key = k.startsWith(kClasses) ? k.mid(kClasses.size()) : QString();
        } else if (!key.isEmpty() && line.startsWith(QLatin1String("@=\"")) && line.endsWith(u'"')) {
            defaults->insert(key, unescape(QStringView(line).mid(3, line.size() - 4)));
        } else if (!key.isEmpty() && line.startsWith(QLatin1String("@=str(2):\"")) && line.endsWith(u'"')) {
            defaults->insert(key, unescape(QStringView(line).mid(10, line.size() - 11))); // REG_EXPAND_SZ
        }
    }
}

// Types a Windows app must never take over: programs, scripts, links and installers.
bool isProgramType(const QString &ext)
{
    static const QSet<QString> skip = {
        QStringLiteral(".exe"), QStringLiteral(".com"), QStringLiteral(".bat"), QStringLiteral(".cmd"),
        QStringLiteral(".lnk"), QStringLiteral(".url"), QStringLiteral(".dll"), QStringLiteral(".msi"),
        QStringLiteral(".msp"), QStringLiteral(".scr"), QStringLiteral(".pif"), QStringLiteral(".vbs"),
        QStringLiteral(".js"), QStringLiteral(".ps1"), QStringLiteral(".reg"), QStringLiteral(".inf"),
        QStringLiteral(".sh"), QStringLiteral(".desktop"), QStringLiteral(".appimage"), QStringLiteral(".flatpakref"),
    };
    return skip.contains(ext);
}
} // namespace

QString exeKey(const QString &windowsPath)
{
    QString p = windowsPath.trimmed();
    p.remove(u'"');
    p.replace(u'/', u'\\');
    return p.toLower();
}

QString commandProgram(const QString &command)
{
    // REG_EXPAND_SZ commands name folders by variable: the ones a Wine prefix always has.
    static const QList<QPair<QString, QString>> vars = {
        {QStringLiteral("%systemroot%"), QStringLiteral("C:\\windows")},
        {QStringLiteral("%windir%"), QStringLiteral("C:\\windows")},
        {QStringLiteral("%programfiles%"), QStringLiteral("C:\\Program Files")},
        {QStringLiteral("%programfiles(x86)%"), QStringLiteral("C:\\Program Files (x86)")},
        {QStringLiteral("%commonprogramfiles%"), QStringLiteral("C:\\Program Files\\Common Files")},
    };
    QString c = command.trimmed();
    for (const auto &[var, value] : vars)
        c.replace(var, value, Qt::CaseInsensitive);
    if (c.startsWith(u'"')) {
        const qsizetype end = c.indexOf(u'"', 1);
        return end > 1 ? c.mid(1, end - 1) : QString();
    }
    // Unquoted: up to the first ".exe" (paths with spaces are often written that way), else the
    // first word.
    const qsizetype exe = c.indexOf(QLatin1String(".exe"), 0, Qt::CaseInsensitive);
    if (exe > 0)
        return c.left(exe + 4);
    return c.section(u' ', 0, 0);
}

QHash<QString, QStringList> extensionsByProgram(const QString &prefix)
{
    QHash<QString, QString> d;
    readClasses(prefix + QStringLiteral("/system.reg"), &d);
    readClasses(prefix + QStringLiteral("/user.reg"), &d); // HKCU over HKLM, as Windows does
    QHash<QString, QStringList> out;
    for (auto it = d.cbegin(); it != d.cend(); ++it) {
        const QString &key = it.key();
        if (!key.startsWith(u'.') || key.contains(u'\\'))
            continue; // only the extension keys themselves: ".7z"
        // The extension's own open command, else its ProgID's.
        QString cmd = d.value(key + QStringLiteral("\\shell\\open\\command"));
        if (cmd.isEmpty() && !it.value().isEmpty())
            cmd = d.value(it.value().toLower() + QStringLiteral("\\shell\\open\\command"));
        const QString program = commandProgram(cmd);
        if (program.isEmpty())
            continue;
        QStringList &exts = out[exeKey(program)];
        if (!exts.contains(key))
            exts.append(key);
    }
    for (QStringList &exts : out)
        exts.sort();
    return out;
}

QStringList mimeTypesFor(const QStringList &extensions)
{
    static const QMimeDatabase db;
    QStringList out;
    for (const QString &raw : extensions) {
        const QString ext = raw.toLower();
        if (ext.size() < 2 || isProgramType(ext))
            continue;
        const QMimeType t = db.mimeTypeForFile(QStringLiteral("file") + ext, QMimeDatabase::MatchExtension);
        if (!t.isValid() || t.isDefault() || t.inherits(QStringLiteral("application/x-executable")) ||
            t.name() == QLatin1String("application/x-ms-dos-executable"))
            continue;
        if (!out.contains(t.name()))
            out.append(t.name());
    }
    return out;
}

} // namespace uqexec
