#include "peinfo.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace uqexec {

static QByteArray utf16(const QString &s)
{
    QByteArray b;
    for (const QChar c : s) {
        b.append(char(c.unicode() & 0xff));
        b.append(char(c.unicode() >> 8));
    }
    return b;
}

QString versionString(const QByteArray &data, const QString &key)
{
    // In a StringTable each entry is: length, value length, type, the key (UTF-16, NUL-ended),
    // padding to 32 bits, then the value (UTF-16, NUL-ended).
    const QByteArray needle = utf16(key) + QByteArray(2, '\0');
    for (qsizetype at = data.indexOf(needle); at >= 0; at = data.indexOf(needle, at + 2)) {
        if (at % 2)
            continue;
        qsizetype i = at + needle.size();
        while (i + 1 < data.size() && data[i] == 0 && data[i + 1] == 0 && i - at < needle.size() + 4)
            i += 2;
        QString v;
        for (; i + 1 < data.size() && v.size() < 200; i += 2) {
            const char16_t c = char16_t(quint8(data[i]) | quint8(data[i + 1]) << 8);
            if (c == 0)
                break;
            v.append(QChar(c));
        }
        v = v.trimmed();
        if (!v.isEmpty() && v.at(0).isPrint())
            return v;
    }
    return QString();
}

static QString nameFromFile(const QString &fileName)
{
    QString n = QFileInfo(fileName).completeBaseName();
    static const QRegularExpression tails(
        QStringLiteral("([-_ .](setup|installer|install|x64|x86|win64|win32|amd64|64bit|32bit|"
                       "v?\\d+(\\.\\d+)*))+$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression glued(QStringLiteral("^([A-Za-z]+[A-Za-z]{1})(\\d{3,})$"));
    n.remove(tails);
    if (const auto m = glued.match(n); m.hasMatch())
        n = m.captured(1); // "7z2409" stays; "npp8" -> "npp"
    n.replace(u'_', u' ');
    return n.trimmed().isEmpty() ? QFileInfo(fileName).completeBaseName() : n.trimmed();
}

ExeInfo inspectBytes(const QByteArray &head, const QString &fileName)
{
    ExeInfo info;
    static const QByteArray ole = QByteArray::fromHex("d0cf11e0a1b11ae1");
    if (head.startsWith(ole) && fileName.endsWith(QLatin1String(".msi"), Qt::CaseInsensitive)) {
        info.isWindows = info.isMsi = info.installer = true;
    } else if (head.startsWith("MZ") && head.size() > 0x40) {
        const quint32 pe = quint8(head[0x3C]) | quint8(head[0x3D]) << 8 | quint8(head[0x3E]) << 16 |
            quint32(quint8(head[0x3F])) << 24;
        info.isWindows = pe + 4 <= quint32(head.size()) && head.mid(pe, 4) == QByteArray("PE\0\0", 4);
    }
    if (!info.isWindows)
        return info;
    info.productName = versionString(head, QStringLiteral("ProductName"));
    info.description = versionString(head, QStringLiteral("FileDescription"));

    static const QRegularExpression setupWord(QStringLiteral("setup|install"), QRegularExpression::CaseInsensitiveOption);
    static const QByteArray makers[] = {"Nullsoft", "Inno Setup", "InstallShield", "WixBundle", "Setup Factory",
                                        "Squirrel", "InstallAware", "Advanced Installer"};
    if (!info.installer) {
        info.installer = setupWord.match(QFileInfo(fileName).fileName()).hasMatch() ||
            setupWord.match(info.description).hasMatch();
        for (const QByteArray &m : makers) {
            if (!info.installer && head.contains(m))
                info.installer = true;
        }
    }
    QString name = info.productName;
    if (name.isEmpty() || name.contains(QLatin1String("Microsoft"), Qt::CaseInsensitive))
        name = info.description;
    name.remove(QRegularExpression(QStringLiteral("\\s+(setup|installer|install)$"), QRegularExpression::CaseInsensitiveOption));
    info.displayName = name.trimmed().isEmpty() ? nameFromFile(fileName) : name.trimmed();
    return info;
}

ExeInfo inspectExe(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return ExeInfo();
    return inspectBytes(f.read(16 << 20), path);
}

} // namespace uqexec
