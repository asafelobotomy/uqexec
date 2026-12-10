#include "lnk.h"

#include <QFile>
#include <QRegularExpression>

namespace uqexec {

namespace {
enum : quint32 {
    HasIdList = 0x1,
    HasLinkInfo = 0x2,
    HasName = 0x4,
    HasRelativePath = 0x8,
    HasWorkingDir = 0x10,
    HasArguments = 0x20,
    HasIconLocation = 0x40,
    IsUnicode = 0x80,
};

struct Reader {
    const QByteArray &d;
    bool fail = false;
    quint32 u16(qsizetype at)
    {
        if (at < 0 || at + 2 > d.size()) { fail = true; return 0; }
        return quint8(d[at]) | quint8(d[at + 1]) << 8;
    }
    quint32 u32(qsizetype at)
    {
        if (at < 0 || at + 4 > d.size()) { fail = true; return 0; }
        return u16(at) | u16(at + 2) << 16;
    }
    // A NUL-ended 8-bit string (the system code page; Latin-1 is close enough for paths).
    QString cstr(qsizetype at)
    {
        if (at < 0 || at >= d.size()) { fail = true; return QString(); }
        const qsizetype end = d.indexOf('\0', at);
        return QString::fromLatin1(d.mid(at, (end < 0 ? d.size() : end) - at));
    }
    // A NUL-ended UTF-16 string.
    QString wstr(qsizetype at)
    {
        QString s;
        for (qsizetype i = at; !fail; i += 2) {
            const quint32 c = u16(i);
            if (c == 0) break;
            s.append(QChar(char16_t(c)));
        }
        return s;
    }
};
} // namespace

Shortcut parseShortcut(const QByteArray &data)
{
    Shortcut s;
    Reader r{data};
    // The header: size 0x4C and the ShellLink class id 00021401-0000-0000-C000-000000000046.
    static const QByteArray clsid = QByteArray::fromHex("0114020000000000c000000000000046");
    if (r.u32(0) != 0x4C || data.mid(4, 16) != clsid)
        return s;
    const quint32 flags = r.u32(0x14);
    s.iconIndex = int(qint32(r.u32(0x38)));
    qsizetype at = 0x4C;
    if (flags & HasIdList)
        at += 2 + r.u16(at);

    if (flags & HasLinkInfo) {
        const quint32 size = r.u32(at), headerSize = r.u32(at + 4), liFlags = r.u32(at + 8);
        if (liFlags & 0x1) { // VolumeIDAndLocalBasePath
            QString base, suffix;
            if (headerSize >= 0x24 && r.u32(at + 0x1C))
                base = r.wstr(at + r.u32(at + 0x1C));
            else
                base = r.cstr(at + r.u32(at + 0x10));
            if (headerSize >= 0x24 && r.u32(at + 0x20))
                suffix = r.wstr(at + r.u32(at + 0x20));
            else
                suffix = r.cstr(at + r.u32(at + 0x18));
            s.target = suffix.isEmpty() ? base
                : base + (base.endsWith(u'\\') ? QString() : QStringLiteral("\\")) + suffix;
        }
        at += size;
    }

    // StringData: each one a 16-bit count of characters, then the characters.
    auto next = [&](quint32 bit) -> QString {
        if (!(flags & bit) || r.fail)
            return QString();
        const quint32 n = r.u16(at);
        at += 2;
        QString v;
        if (flags & IsUnicode) {
            for (quint32 i = 0; i < n && !r.fail; ++i)
                v.append(QChar(char16_t(r.u16(at + 2 * i))));
            at += 2 * n;
        } else {
            v = QString::fromLatin1(data.mid(at, n));
            at += n;
        }
        // Some writers count the closing NUL (Lovense Connect's: args "\0"); a NUL in a path or
        // argument breaks the launch ("Broken filename").
        if (const qsizetype nul = v.indexOf(QChar(u'\0')); nul >= 0)
            v.truncate(nul);
        return v;
    };
    s.description = next(HasName);
    const QString relative = next(HasRelativePath);
    s.workDir = next(HasWorkingDir);
    s.args = next(HasArguments);
    s.iconPath = next(HasIconLocation);
    if (r.fail)
        return Shortcut();
    // Some installers write only a path relative to the shortcut; the caller can't use those
    // without the shortcut's own folder, so they are left to the .exe scan.
    Q_UNUSED(relative);
    s.ok = s.target.size() > 2 && s.target.at(1) == u':';
    return s;
}

Shortcut readShortcut(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > (1 << 20))
        return Shortcut();
    return parseShortcut(f.readAll());
}

bool isAppShortcut(const QString &name, const QString &target)
{
    if (!target.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive))
        return false;
    static const QRegularExpression skip(
        QStringLiteral("uninst|unins\\d|remove|help|readme|read me|manual|documentation|license|"
                       "licence|changelog|release notes|website|web site|homepage|support|faq"),
        QRegularExpression::CaseInsensitiveOption);
    const QString file = QString(target).replace(u'\\', u'/').section(u'/', -1);
    return !skip.match(name).hasMatch() && !skip.match(file).hasMatch();
}

} // namespace uqexec
