#include "pidspace.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QProcess>
#include <QSaveFile>
#include <QThread>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace uqexec {

namespace {
QString nsLink(qint64 pid, const char *kind)
{
    return QFile::symLinkTarget(QStringLiteral("/proc/%1/ns/%2").arg(pid).arg(QLatin1String(kind))).section(u'/', -1);
}

qint64 firstChild(qint64 pid)
{
    QFile f(QStringLiteral("/proc/%1/task/%1/children").arg(pid));
    if (f.open(QIODevice::ReadOnly))
        return f.readAll().simplified().split(' ').value(0).toLongLong();
    // A kernel without that file: look through every process for one whose parent it is.
    const QStringList pids = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &p : pids) {
        QFile stat(QStringLiteral("/proc/%1/stat").arg(p));
        if (p.toLongLong() <= 0 || !stat.open(QIODevice::ReadOnly))
            continue;
        const QByteArray s = stat.readAll(); // "pid (name) state ppid ..."
        if (s.mid(s.lastIndexOf(')') + 2).split(' ').value(1).toLongLong() == pid)
            return p.toLongLong();
    }
    return 0;
}

void touch(const QString &path)
{
    const int fd = ::open(QFile::encodeName(path).constData(), O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
    if (fd >= 0) {
        ::futimens(fd, nullptr);
        ::close(fd);
    }
}

// The process a run joins (the keeper's first, inside the room), or 0 when the record is of a
// room that has gone: its number may belong to something else by now.
qint64 liveKeeper(const QString &dir)
{
    QFile f(dir + QStringLiteral("/keeper"));
    if (!f.open(QIODevice::ReadOnly))
        return 0;
    const QList<QByteArray> rec = f.readAll().simplified().split(' ');
    const qint64 pid = rec.value(0).toLongLong();
    const QString link = pid > 0 ? nsLink(pid, "pid") : QString();
    if (link.isEmpty() || link != QString::fromLatin1(rec.value(1)) || link == nsLink(getpid(), "pid"))
        return 0;
    return pid;
}

QString holdProgram()
{
    const QString set = qEnvironmentVariable("UQEXEC_HOLD");
    return set.isEmpty() ? QStringLiteral(UQEXEC_LIBDIR "/uqexec/uqexec-hold") : set;
}

qint64 startKeeper(const QString &dir, QString *why)
{
    const QString hold = holdProgram();
    if (!QFileInfo(hold).isExecutable()) {
        *why = QStringLiteral("%1 is missing").arg(hold);
        return 0;
    }
    const int idle = qEnvironmentVariableIntValue("UQEXEC_HOLD_IDLE");
    QProcess p;
    p.setProgram(QStringLiteral("bwrap"));
    p.setArguments(PidSpace::keeperArgs(dir, hold, idle > 0 ? idle : 20));
    p.setStandardInputFile(QProcess::nullDevice());
    p.setStandardOutputFile(QProcess::nullDevice());
    p.setStandardErrorFile(QProcess::nullDevice());
    qint64 bwrap = 0;
    if (!p.startDetached(&bwrap) || bwrap <= 0) {
        *why = QStringLiteral("bwrap did not start");
        return 0;
    }
    const QString ours = nsLink(getpid(), "pid");
    for (int i = 0; i < 100 && QFileInfo::exists(QStringLiteral("/proc/%1").arg(bwrap)); ++i) {
        const qint64 child = firstChild(bwrap);
        const QString link = child > 0 ? nsLink(child, "pid") : QString();
        // Ready once uqexec-hold runs in it: bwrap has written the user map by then.
        if (!link.isEmpty() && link != ours && firstChild(child) > 0) {
            QSaveFile rec(dir + QStringLiteral("/keeper"));
            if (!rec.open(QIODevice::WriteOnly) || rec.write(QStringLiteral("%1 %2\n").arg(child).arg(link).toLatin1()) < 0 ||
                !rec.commit()) {
                *why = QStringLiteral("can't write %1").arg(rec.fileName());
                return 0;
            }
            return child;
        }
        QThread::msleep(30);
    }
    *why = QStringLiteral("bwrap could not make a process namespace");
    return 0;
}
} // namespace

void PidSpace::close()
{
    for (int *fd : {&userFd, &pidFd}) {
        if (*fd >= 0)
            ::close(*fd);
        *fd = -1;
    }
}

QString PidSpace::dirFor(const QString &appId)
{
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    return runtime.isEmpty() ? QString() : runtime + QStringLiteral("/uqexec/room-") + appId;
}

QStringList PidSpace::keeperArgs(const QString &dir, const QString &hold, int idle)
{
    return {QStringLiteral("--unshare-all"), QStringLiteral("--new-session"),
            QStringLiteral("--ro-bind"), QStringLiteral("/usr"), QStringLiteral("/usr"),
            QStringLiteral("--symlink"), QStringLiteral("usr/lib"), QStringLiteral("/lib"),
            QStringLiteral("--symlink"), QStringLiteral("usr/lib64"), QStringLiteral("/lib64"),
            QStringLiteral("--proc"), QStringLiteral("/proc"),
            QStringLiteral("--bind"), dir, QStringLiteral("/room"),
            QStringLiteral("--ro-bind"), hold, QStringLiteral("/hold"),
            QStringLiteral("--chdir"), QStringLiteral("/"), QStringLiteral("--"),
            QStringLiteral("/hold"), QStringLiteral("/room"), QString::number(idle)};
}

PidSpace PidSpace::join(const AppRecord &app, QString *why)
{
    QString unused;
    if (!why)
        why = &unused;
    if (qEnvironmentVariable("UQEXEC_PIDSPACE") == QLatin1String("0")) {
        *why = QStringLiteral("turned off (UQEXEC_PIDSPACE=0)");
        return {};
    }
    const QString dir = dirFor(app.id);
    if (dir.isEmpty() || !QDir().mkpath(dir)) {
        *why = QStringLiteral("no XDG_RUNTIME_DIR to keep its record in");
        return {};
    }
    for (const QString &d : {QFileInfo(dir).path(), dir})
        QFile::setPermissions(d, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    // One launch at a time decides: two rooms for one app is what must not happen.
    QLockFile lock(dir + QStringLiteral("/lock"));
    lock.setStaleLockTime(15000);
    if (!lock.tryLock(8000)) {
        *why = QStringLiteral("another launch holds %1").arg(dir + QStringLiteral("/lock"));
        return {};
    }
    touch(dir + QStringLiteral("/pending")); // before looking: the keeper stays for what comes
    qint64 keeper = liveKeeper(dir);
    if (keeper <= 0)
        keeper = startKeeper(dir, why);
    if (keeper <= 0)
        return {};
    PidSpace s;
    // Not close-on-exec: bwrap is given them by number.
    s.userFd = ::open(QStringLiteral("/proc/%1/ns/user").arg(keeper).toLatin1().constData(), O_RDONLY);
    s.pidFd = ::open(QStringLiteral("/proc/%1/ns/pid").arg(keeper).toLatin1().constData(), O_RDONLY);
    if (!s.valid()) {
        s.close();
        *why = QStringLiteral("its keeper left at that moment");
    }
    return s;
}

} // namespace uqexec
