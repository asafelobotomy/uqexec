// What oysterAV said about each app, which of its files changed since, and the gates the CLI and
// installer pass through (avcheck.h).
#include "avcheck.h"
#include "config.h"
#include "notify.h"
#include "paths.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace uqexec {

namespace {
// More changed files than this and the app's whole folder is scanned instead (one argument,
// not thousands).
constexpr int kMaxFiles = 400;
// File times come from the kernel's coarse clock, a tick or so behind the one read here: a file
// changed just as a scan starts may carry an earlier time. Files that close to the mark are
// asked about again next time.
constexpr qint64 kSlackMs = 50;

QString stateFile(const QString &id) { return avRoot() + u'/' + id + QStringLiteral(".json"); }

// "Win.Trojan (update.exe)"; just the name when the file is what the sentence is about.
QString threatText(const Threat &t, const QString &what)
{
    const QString file = QFileInfo(t.path).fileName();
    return file.isEmpty() || file == what ? t.name : QStringLiteral("%1 (%2)").arg(t.name, file);
}
} // namespace

QString avRoot() { return dataRoot() + QStringLiteral("/av"); }

AvState loadAvState(const QString &id)
{
    AvState s;
    QFile f(stateFile(id));
    if (!f.open(QIODevice::ReadOnly))
        return s;
    const QJsonObject o = QJsonDocument::fromJson(f.read(1 << 20)).object();
    s.checked = qint64(o.value(QLatin1String("checked")).toDouble());
    for (const QJsonValue &v : o.value(QLatin1String("threats")).toArray())
        s.threats.append({v[QLatin1String("path")].toString(), v[QLatin1String("name")].toString()});
    return s;
}

bool saveAvState(const QString &id, const AvState &s)
{
    QDir().mkpath(avRoot());
    QJsonArray list;
    for (const Threat &t : s.threats)
        list.append(QJsonObject{{QStringLiteral("path"), t.path}, {QStringLiteral("name"), t.name}});
    QSaveFile f(stateFile(id));
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(QJsonObject{{QStringLiteral("checked"), double(s.checked)}, {QStringLiteral("threats"), list}}).toJson());
    return f.commit();
}

QStringList changedFiles(const QString &dir, qint64 sinceMs)
{
    QStringList out;
    // No FollowSymlinks: dosdevices/z: is the whole file system, and the user folders link out.
    QDirIterator it(dir, QDir::Files | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo fi = it.nextFileInfo();
        if (fi.isSymLink() || !fi.isFile())
            continue;
        // ctime: set by the kernel on every write or rename, so an old mtime can't hide a file.
        const qint64 t = std::max(fi.metadataChangeTime().toMSecsSinceEpoch(), fi.lastModified().toMSecsSinceEpoch());
        if (t >= sinceMs)
            out.append(fi.absoluteFilePath());
    }
    return out;
}

AvResult checkApp(const AppRecord &app, bool all)
{
    AvState st = loadAvState(app.id);
    const qint64 start = QDateTime::currentMSecsSinceEpoch() - kSlackMs;
    const bool first = st.checked == 0;
    QStringList files = all || first ? QStringList() : changedFiles(app.dir(), st.checked);
    const bool whole = all || first || files.size() > kMaxFiles;
    const QStringList paths = whole ? (QFileInfo::exists(app.dir()) ? QStringList{app.dir()} : QStringList()) : files;
    AvResult r;
    if (paths.isEmpty())
        r.verdict = AvResult::Clean;
    else
        r = scanBlocking(paths);
    if (r.verdict == AvResult::Unchecked)
        return r; // nothing learnt: the same files are asked about next time
    // Earlier finds stay until the file is gone or a scan has looked at it again.
    QList<Threat> keep;
    for (const Threat &t : std::as_const(st.threats)) {
        const bool looked = whole ? isInside(t.path, app.dir()) : files.contains(t.path);
        if (QFileInfo::exists(t.path) && !looked)
            keep.append(t);
    }
    st.threats = keep + r.threats;
    st.checked = start;
    saveAvState(app.id, st);
    return r;
}

QString avMode()
{
    const QString m = Config::load().virusCheck;
    return m == QLatin1String("warn") || m == QLatin1String("off") ? m : QStringLiteral("block");
}

QString avSentence(const AvResult &r, const QString &what)
{
    if (r.verdict == AvResult::Clean)
        return QStringLiteral("oysterAV found nothing in %1").arg(what);
    if (r.verdict == AvResult::Unchecked)
        return QStringLiteral("oysterAV couldn't check %1: %2").arg(what, r.reason);
    QStringList names;
    for (const Threat &t : r.threats.mid(0, 3))
        names.append(threatText(t, what));
    if (r.threats.size() > 3)
        names.append(QStringLiteral("%1 more").arg(r.threats.size() - 3));
    return QStringLiteral("oysterAV found %1 in %2").arg(names.join(QStringLiteral(", ")), what);
}

void avReport(const AvResult &r, const QString &what, AvOutcome outcome)
{
    if (r.clean())
        return;
    const QString s = avSentence(r, what);
    static const char *const tag[] = {"stopped", "let through (virus_check=warn)", "app flagged"};
    if (r.verdict == AvResult::Threat)
        qWarning("[UQEXEC-009] %s; %s", qPrintable(s), tag[int(outcome)]);
    else
        qWarning("[UQEXEC-010] %s; %s", qPrintable(s), tag[int(outcome)]);
    if (r.verdict == AvResult::Threat) {
        switch (outcome) {
        case AvOutcome::Stopped:
            notify(QStringLiteral("uQexec stopped %1").arg(what),
                   s + QStringLiteral(". Open oysterAV to quarantine it, or remove the app in uQexec."));
            break;
        case AvOutcome::LetThrough:
            notify(QStringLiteral("oysterAV found a threat"), s + QStringLiteral(". Virus check is set to Warn, so it was let through."));
            break;
        case AvOutcome::Flagged:
            notify(QStringLiteral("oysterAV found a threat in %1").arg(what),
                   s + QStringLiteral(". It won't start again until it checks clean: quarantine the file in oysterAV, or remove the app."));
            break;
        }
        return;
    }
    // Couldn't check: said out loud only when it stopped something; otherwise it is logged.
    if (outcome == AvOutcome::Stopped)
        notify(QStringLiteral("uQexec stopped %1").arg(what),
               s + QStringLiteral(". Nothing unchecked gets in; fix oysterAV, or set Virus check to Warn in uQexec."));
}

void avAfterRun(const AppRecord &app)
{
    const QString mode = avMode();
    if (mode == QLatin1String("off"))
        return;
    const AvResult r = checkApp(app);
    avReport(r, app.name, mode == QLatin1String("block") && r.verdict == AvResult::Threat ? AvOutcome::Flagged : AvOutcome::LetThrough);
}

bool avGateFiles(const QStringList &paths, const QString &what, QString *error)
{
    const QString mode = avMode();
    if (mode == QLatin1String("off") || paths.isEmpty())
        return true;
    const AvResult r = scanBlocking(paths);
    const bool stop = !r.clean() && mode == QLatin1String("block");
    avReport(r, what, stop ? AvOutcome::Stopped : AvOutcome::LetThrough);
    if (stop && error)
        *error = avSentence(r, what);
    return !stop;
}

bool avGateApp(const AppRecord &app, const QString &what, QString *error, bool all)
{
    const QString mode = avMode();
    if (mode == QLatin1String("off"))
        return true;
    AvResult r = checkApp(app, all);
    const AvState st = loadAvState(app.id);
    if (r.verdict != AvResult::Unchecked && st.flagged()) {
        r.verdict = AvResult::Threat; // an earlier find still there counts too
        r.threats = st.threats;
    }
    const bool stop = !r.clean() && mode == QLatin1String("block");
    avReport(r, what, stop ? AvOutcome::Stopped : AvOutcome::LetThrough);
    if (stop && error)
        *error = avSentence(r, what);
    return !stop;
}

bool avAppClear(const AppRecord &app, QString *error)
{
    if (avMode() != QLatin1String("block"))
        return true;
    const AvState st = loadAvState(app.id);
    if (!st.flagged())
        return true;
    if (error) {
        AvResult r;
        r.verdict = AvResult::Threat;
        r.threats = st.threats;
        *error = avSentence(r, app.name) + QStringLiteral(". Quarantine it in oysterAV and check the app again, or remove it.");
    }
    return false;
}

} // namespace uqexec
