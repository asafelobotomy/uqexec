#include "desktop.h"
#include "filetypes.h"
#include "paths.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>

namespace uqexec {

// A value on one line: no line breaks, and the escapes the spec reads.
static QString line(QString v)
{
    v.replace(u'\\', QStringLiteral("\\\\"));
    v.replace(u'\n', u' ');
    v.replace(u'\r', u' ');
    v.replace(u'\t', u' ');
    return v.trimmed();
}

QString guessCategory(const QString &hint)
{
    static const QList<QPair<QRegularExpression, const char *>> map = {
        {QRegularExpression(QStringLiteral("game|play|steam|launcher"), QRegularExpression::CaseInsensitiveOption), "Game"},
        {QRegularExpression(QStringLiteral("office|word|excel|writer|pdf|note"), QRegularExpression::CaseInsensitiveOption), "Office"},
        {QRegularExpression(QStringLiteral("photo|paint|image|draw|graphic"), QRegularExpression::CaseInsensitiveOption), "Graphics"},
        {QRegularExpression(QStringLiteral("audio|music|video|media|player|sound"), QRegularExpression::CaseInsensitiveOption), "AudioVideo"},
        {QRegularExpression(QStringLiteral("browser|mail|chat|ftp|net|web"), QRegularExpression::CaseInsensitiveOption), "Network"},
        {QRegularExpression(QStringLiteral("code|studio|develop|compiler|ide"), QRegularExpression::CaseInsensitiveOption), "Development"},
    };
    for (const auto &[re, cat] : map) {
        if (re.match(hint).hasMatch())
            return QString::fromLatin1(cat);
    }
    return QStringLiteral("Utility");
}

QString desktopText(const AppRecord &app, int n, const QStringList &mimeTypes)
{
    const Entry &e = app.entries.at(n);
    QString t;
    t += QStringLiteral("[Desktop Entry]\nType=Application\n");
    t += QStringLiteral("Name=%1\n").arg(line(e.name));
    t += QStringLiteral("Comment=Windows app (%1), run by uQexec\n").arg(line(app.name));
    // The id is a slug and n a number: nothing in the command line needs quoting.
    t += QStringLiteral("Exec=uqexec launch %1 --entry %2 %F\n").arg(app.id).arg(n);
    t += QStringLiteral("Icon=%1\n").arg(e.icon.isEmpty() ? QStringLiteral("application-x-ms-dos-executable") : e.icon);
    t += QStringLiteral("StartupWMClass=%1\n").arg(line(e.wmClass()));
    t += QStringLiteral("Categories=%1;\n").arg(e.category.isEmpty() ? QStringLiteral("Utility") : e.category);
    // The file types the program registered in its prefix: it shows up in "Open with" for them.
    if (!mimeTypes.isEmpty())
        t += QStringLiteral("MimeType=%1;\n").arg(line(mimeTypes.join(u';')));
    t += QStringLiteral("Keywords=windows;wine;%1;\n").arg(line(app.name).replace(u';', u' '));
    t += QStringLiteral("Actions=settings;\n");
    t += QStringLiteral("X-Uqexec-App=%1\n").arg(app.id);
    t += QStringLiteral("\n[Desktop Action settings]\nName=Sandbox and settings\n");
    t += QStringLiteral("Exec=uqexec --app %1\n").arg(app.id);
    return t;
}

void removeDesktopFiles(const QString &id)
{
    if (id.isEmpty() || id != slugify(id))
        return;
    const QDir dir(applicationsDir());
    const QStringList names = dir.entryList({QStringLiteral("uqexec-%1-*.desktop").arg(id)}, QDir::Files);
    static const QRegularExpression own(QStringLiteral("^uqexec-(.+)-\\d+\\.desktop$"));
    for (const QString &n : names) {
        // "uqexec-foo-1" must not take "uqexec-foo-bar-1" with it.
        if (own.match(n).captured(1) == id)
            QFile::remove(dir.filePath(n));
    }
}

bool writeDesktopFiles(const AppRecord &app, QString *error)
{
    if (!QDir().mkpath(applicationsDir())) {
        if (error) *error = QStringLiteral("can't create %1").arg(applicationsDir());
        return false;
    }
    const QHash<QString, QStringList> types = extensionsByProgram(app.prefix());
    QStringList keep;
    for (int n = 0; n < app.entries.size(); ++n) {
        const QString path = applicationsDir() + u'/' + app.desktopName(n);
        keep.append(app.desktopName(n));
        const QStringList mimes = mimeTypesFor(types.value(exeKey(app.entries.at(n).exe)));
        const QByteArray text = desktopText(app, n, mimes).toUtf8();
        QFile old(path);
        if (old.open(QIODevice::ReadOnly) && old.readAll() == text)
            continue; // unchanged: leave it, so menus don't reload for nothing
        QSaveFile f(path);
        if (!f.open(QIODevice::WriteOnly)) {
            if (error) *error = f.errorString();
            return false;
        }
        f.write(text);
        if (!f.commit()) {
            if (error) *error = QStringLiteral("can't write %1: %2").arg(f.fileName(), f.errorString());
            return false;
        }
    }
    // Entries that are gone.
    const QDir dir(applicationsDir());
    static const QRegularExpression own(QStringLiteral("^uqexec-(.+)-\\d+\\.desktop$"));
    for (const QString &n : dir.entryList({QStringLiteral("uqexec-%1-*.desktop").arg(app.id)}, QDir::Files)) {
        if (own.match(n).captured(1) == app.id && !keep.contains(n))
            QFile::remove(dir.filePath(n));
    }
    return true;
}

} // namespace uqexec
