#include "discover.h"
#include "desktop.h"
#include "lnk.h"
#include "paths.h"
#include "peinfo.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>

namespace uqexec {

QSet<QString> snapshot(const QString &prefix)
{
    QSet<QString> out;
    const QString root = prefix + QStringLiteral("/drive_c");
    const QString windows = root + QStringLiteral("/windows");
    QDirIterator it(root, {QStringLiteral("*.exe"), QStringLiteral("*.EXE"), QStringLiteral("*.lnk"), QStringLiteral("*.LNK")},
                    QDir::Files | QDir::Hidden | QDir::System, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString p = it.next();
        if (!isInside(p, windows))
            out.insert(p.mid(root.size() + 1).toLower());
    }
    return out;
}

namespace {
// Folders shortcuts are found in, best first: the Start Menu, then desktops.
QStringList shortcutDirs(const QString &root)
{
    QStringList dirs{root + QStringLiteral("/ProgramData/Microsoft/Windows/Start Menu/Programs")};
    const QStringList users = QDir(root + QStringLiteral("/users")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &u : users)
        dirs.append(root + QStringLiteral("/users/") + u + QStringLiteral("/AppData/Roaming/Microsoft/Windows/Start Menu/Programs"));
    for (const QString &u : users)
        dirs.append(root + QStringLiteral("/users/") + u + QStringLiteral("/Desktop"));
    return dirs;
}

// Programs registered under App Paths in the registry files (system.reg, user.reg): the
// installer's own list of its programs. Rules from WinBoat's apps.ps1 (MIT, TibixDev/winboat).
QStringList appPaths(const QString &prefix)
{
    QStringList out;
    // In the .reg text every backslash is doubled: [Software\\Microsoft\\...\\App Paths\\app.exe]
    static const QString key = QStringLiteral("\\\\currentversion\\\\app paths\\\\");
    for (const QString &reg : {QStringLiteral("/system.reg"), QStringLiteral("/user.reg")}) {
        QFile f(prefix + reg);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        bool inKey = false;
        while (!f.atEnd()) {
            const QString line = QString::fromUtf8(f.readLine()).trimmed();
            if (line.startsWith(u'['))
                inKey = line.toLower().indexOf(key) > 0 && !line.toLower().endsWith(key + u']');
            else if (inKey && line.startsWith(QLatin1String("@=\"")) && line.endsWith(u'"'))
                out.append(line.mid(3, line.size() - 4).replace(QStringLiteral("\\\\"), QStringLiteral("\\")));
        }
    }
    return out;
}

bool looksLikeHelper(const QString &file)
{
    static const QRegularExpression re(
        QStringLiteral("^(unins|uninst|setup|install|update|updater|crash|report|helper|vcredist|"
                       "dxsetup|dotnet|elevate|repair|notification|bugreport)"),
        QRegularExpression::CaseInsensitiveOption);
    return re.match(file).hasMatch();
}
} // namespace

QList<Found> findPrograms(const QString &prefix, const QSet<QString> &before)
{
    const QString root = prefix + QStringLiteral("/drive_c");
    QList<Found> out;
    QSet<QString> targets;
    for (const QString &dir : shortcutDirs(root)) {
        QDirIterator it(dir, {QStringLiteral("*.lnk"), QStringLiteral("*.LNK")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            if (before.contains(path.mid(root.size() + 1).toLower()))
                continue;
            const Shortcut s = readShortcut(path);
            const QString name = QFileInfo(path).completeBaseName();
            if (!s.ok || !isAppShortcut(name, s.target))
                continue;
            const QString exe = windowsToUnix(prefix, s.target);
            if (exe.isEmpty() || !QFileInfo::exists(exe) || targets.contains(exe.toLower()))
                continue;
            targets.insert(exe.toLower());
            Found f;
            f.entry.name = name;
            f.entry.exe = s.target;
            f.entry.args = s.args;
            f.entry.workDir = s.workDir;
            const QString folder = QFileInfo(path).dir().dirName();
            f.entry.category = guessCategory(folder + u' ' + name);
            const QString iconFile = s.iconPath.isEmpty() ? QString() : windowsToUnix(prefix, s.iconPath);
            f.iconSource = QFileInfo::exists(iconFile) ? iconFile : exe;
            f.iconIndex = QFileInfo::exists(iconFile) ? s.iconIndex : 0;
            f.size = QFileInfo(exe).size();
            f.shortcut = true;
            out.append(f);
        }
    }
    if (!out.isEmpty())
        return out;

    // No shortcuts: programs the installer registered under App Paths.
    for (const QString &win : appPaths(prefix)) {
        const QString exe = windowsToUnix(prefix, win);
        const QString rel = exe.mid(root.size() + 1).toLower();
        if (exe.isEmpty() || !isInside(exe, root) || before.contains(rel) || !QFileInfo::exists(exe) ||
            targets.contains(exe.toLower()) || looksLikeHelper(QFileInfo(exe).fileName()))
            continue;
        targets.insert(exe.toLower());
        Found f;
        const ExeInfo info = inspectExe(exe);
        f.entry.name = info.description.isEmpty() ? QFileInfo(exe).completeBaseName() : info.description;
        f.entry.exe = win;
        f.entry.category = guessCategory(f.entry.name);
        f.iconSource = exe;
        f.size = QFileInfo(exe).size();
        f.shortcut = true; // listed by the installer: every one is a program
        out.append(f);
    }
    if (!out.isEmpty())
        return out;

    // Nothing listed: the new programs themselves.
    QDirIterator it(root, {QStringLiteral("*.exe"), QStringLiteral("*.EXE")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QString rel = path.mid(root.size() + 1);
        if (rel.startsWith(QLatin1String("windows/"), Qt::CaseInsensitive) || before.contains(rel.toLower()) ||
            looksLikeHelper(QFileInfo(path).fileName()))
            continue;
        Found f;
        const ExeInfo info = inspectExe(path);
        f.entry.name = info.description.isEmpty() ? QFileInfo(path).completeBaseName() : info.description;
        f.entry.exe = unixToWindows(prefix, path);
        f.entry.category = guessCategory(f.entry.name);
        f.iconSource = path;
        f.size = QFileInfo(path).size();
        out.append(f);
    }
    std::sort(out.begin(), out.end(), [](const Found &a, const Found &b) { return a.size > b.size; });
    return out;
}

QStringList uninstallNames(const QString &prefix)
{
    QStringList out;
    static const QString key = QStringLiteral("\\\\currentversion\\\\uninstall\\\\");
    for (const QString &reg : {QStringLiteral("/system.reg"), QStringLiteral("/user.reg")}) {
        QFile f(prefix + reg);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        bool inKey = false;
        while (!f.atEnd()) {
            const QString line = QString::fromUtf8(f.readLine()).trimmed();
            if (line.startsWith(u'['))
                inKey = line.toLower().indexOf(key) > 0;
            else if (inKey && line.startsWith(QLatin1String("\"DisplayName\"=\"")) && line.endsWith(u'"'))
                out.append(line.mid(15, line.size() - 16).replace(QStringLiteral("\\\\"), QStringLiteral("\\")));
        }
    }
    return out;
}

QString productName(const QString &displayName)
{
    QString n = displayName;
    n.remove(QRegularExpression(QStringLiteral("\\s*[\\(\\[][^\\)\\]]*[\\)\\]]")));
    n.remove(QRegularExpression(QStringLiteral("\\s+(v(ersion)?\\s*)?\\d+(\\.\\d+)+\\S*"), QRegularExpression::CaseInsensitiveOption));
    n.remove(QRegularExpression(QStringLiteral("\\s+(x64|x86|64-bit|32-bit|win64|win32)\\b.*$"), QRegularExpression::CaseInsensitiveOption));
    n = n.simplified();
    return n.isEmpty() ? displayName.simplified() : n;
}

QString pickProductName(const QStringList &newNames, const QString &hint)
{
    static const QRegularExpression extra(
        QStringLiteral("driver|redistributable|runtime|visual c\\+\\+|vc_?redist|directx|\\.net |"
                       "webview2|framework|service pack|hotfix|update for"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression word(QStringLiteral("[^a-z0-9]+"));
    const QStringList hintWords = hint.toLower().split(word, Qt::SkipEmptyParts);
    QString first;
    for (const QString &n : newNames) {
        if (extra.match(n).hasMatch())
            continue;
        const QString name = productName(n);
        for (const QString &w : name.toLower().split(word, Qt::SkipEmptyParts)) {
            if (w.size() > 2 && hintWords.contains(w))
                return name;
        }
        if (first.isEmpty())
            first = name;
    }
    return first;
}

} // namespace uqexec
