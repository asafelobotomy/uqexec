#include "icons.h"
#include "paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>

namespace uqexec {

static bool run(const QString &program, const QStringList &args, QString *error)
{
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(program, args);
    if (!p.waitForStarted(5000)) {
        if (error) *error = QStringLiteral("%1 is not installed (package icoutils)").arg(program);
        return false;
    }
    p.waitForFinished(30000);
    if (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) {
        if (error) *error = QStringLiteral("%1: %2").arg(program, QString::fromLocal8Bit(p.readAll()).trimmed().left(300));
        return false;
    }
    return true;
}

QList<QPair<int, QString>> pickSizes(const QStringList &pngNames)
{
    static const QRegularExpression re(QStringLiteral("_(\\d+)x(\\d+)x(\\d+)\\.png$"));
    QMap<int, QPair<int, QString>> best; // size -> (bpp, file)
    for (const QString &n : pngNames) {
        const auto m = re.match(n);
        if (!m.hasMatch() || m.captured(1) != m.captured(2))
            continue;
        const int size = m.captured(1).toInt(), bpp = m.captured(3).toInt();
        if (size < 16 || size > 512)
            continue;
        if (!best.contains(size) || best[size].first < bpp)
            best[size] = {bpp, n};
    }
    QList<QPair<int, QString>> out;
    for (auto it = best.cbegin(); it != best.cend(); ++it)
        out.append({it.key(), it.value().second});
    return out;
}

bool installIcon(const QString &source, int index, const QString &name, QString *error)
{
    QTemporaryDir tmp;
    if (!tmp.isValid() || !QFileInfo::exists(source)) {
        if (error) *error = QStringLiteral("no icon file %1").arg(source);
        return false;
    }
    QString ico = source;
    if (!source.endsWith(QLatin1String(".ico"), Qt::CaseInsensitive)) {
        const QString out = tmp.path() + QStringLiteral("/res");
        QDir().mkpath(out);
        // Group icons (type 14) as .ico files; a program without icons gives none.
        if (!run(QStringLiteral("wrestool"), {QStringLiteral("-x"), QStringLiteral("-t"), QStringLiteral("14"),
                                              QStringLiteral("-o"), out, source}, error))
            return false;
        QStringList icos = QDir(out).entryList({QStringLiteral("*.ico")}, QDir::Files, QDir::Name);
        if (icos.isEmpty()) {
            if (error) *error = QStringLiteral("%1 has no icon").arg(QFileInfo(source).fileName());
            return false;
        }
        // A negative index names a resource id ("_14_101.ico"); otherwise count in the order
        // the resources are stored, which wrestool keeps when names are numbers.
        QString pick = icos.first();
        if (index < 0) {
            for (const QString &i : icos) {
                if (i.endsWith(QStringLiteral("_14_%1.ico").arg(-index)))
                    pick = i;
            }
        } else if (index < icos.size()) {
            pick = icos.at(index);
        }
        ico = out + u'/' + pick;
    }
    const QString pngDir = tmp.path() + QStringLiteral("/png");
    QDir().mkpath(pngDir);
    if (!run(QStringLiteral("icotool"), {QStringLiteral("-x"), QStringLiteral("-o"), pngDir, ico}, error))
        return false;
    const auto sizes = pickSizes(QDir(pngDir).entryList({QStringLiteral("*.png")}, QDir::Files));
    if (sizes.isEmpty()) {
        if (error) *error = QStringLiteral("no usable icon sizes in %1").arg(QFileInfo(source).fileName());
        return false;
    }
    for (const auto &[size, file] : sizes) {
        const QString dir = iconsDir() + QStringLiteral("/%1x%1/apps").arg(size);
        QDir().mkpath(dir);
        const QString dest = dir + u'/' + name + QStringLiteral(".png");
        QFile::remove(dest);
        if (!QFile::copy(pngDir + u'/' + file, dest)) {
            if (error) *error = QStringLiteral("can't write %1").arg(dest);
            return false;
        }
    }
    return true;
}

void removeIcon(const QString &name)
{
    if (name.isEmpty() || name.contains(u'/'))
        return;
    const QStringList sizes = QDir(iconsDir()).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &s : sizes)
        QFile::remove(iconsDir() + u'/' + s + QStringLiteral("/apps/") + name + QStringLiteral(".png"));
}

} // namespace uqexec
