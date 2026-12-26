// The process room (pidspace.h), with the real bwrap: what an app's runs see of each other, of
// another app and of the session, and when the room ends.
#include "pidspace.h"
#include "sandbox.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <unistd.h>

using namespace uqexec;

namespace {
struct Ran {
    int code = -99;
    QString out;
};
AppRecord app(const QString &id)
{
    AppRecord a;
    a.id = id;
    a.name = id;
    a.perms.network = false;
    for (const char *d : {"/tmp", "/home"})
        QDir().mkpath(a.dir() + QLatin1String(d));
    return a;
}
// One run of `script` in the app's sandbox, as Session starts it.
Ran run(const AppRecord &a, const QString &script, bool wantRoom = true)
{
    Ran r;
    QString why;
    PidSpace room = PidSpace::join(a, &why);
    if (room.valid() != wantRoom) {
        r.out = QStringLiteral("room: ") + why;
        return r;
    }
    Host host = Host::current();
    host.userNs = room.userFd;
    host.pidNs = room.pidFd;
    Command c;
    c.argv = {QStringLiteral("sh"), QStringLiteral("-c"), script};
    c.cwd = QStringLiteral("/");
    const QStringList argv = bwrapArgs(a, host, c);
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.setStandardInputFile(QProcess::nullDevice());
    p.start(argv.first(), argv.mid(1));
    const bool started = p.waitForStarted(5000);
    room.close();
    if (!started || !p.waitForFinished(20000))
        return r;
    r.code = p.exitCode();
    r.out = QString::fromUtf8(p.readAll()).trimmed();
    return r;
}
const QString kList = QStringLiteral("for p in /proc/[0-9]*; do tr '\\0' ' ' <$p/cmdline 2>/dev/null; echo; done");
} // namespace

class TstPidSpace : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    bool m_real = false;

private slots:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("UQEXEC_DATA_HOME", m_dir.filePath("data").toUtf8());
        qputenv("XDG_RUNTIME_DIR", m_dir.filePath("run").toUtf8());
        QDir().mkpath(m_dir.filePath("run"));
        qputenv("UQEXEC_HOLD", (QCoreApplication::applicationDirPath() + QStringLiteral("/uqexec-hold")).toUtf8());
        qputenv("UQEXEC_HOLD_IDLE", "2");
        // A builder that may not make namespaces (a plain container) can't run the real thing.
        m_real = !QStandardPaths::findExecutable(QStringLiteral("bwrap")).isEmpty() &&
                 QProcess::execute(QStringLiteral("bwrap"), {QStringLiteral("--unshare-all"), QStringLiteral("--ro-bind"),
                     QStringLiteral("/usr"), QStringLiteral("/usr"), QStringLiteral("--symlink"), QStringLiteral("usr/lib"),
                     QStringLiteral("/lib"), QStringLiteral("--symlink"), QStringLiteral("usr/lib64"), QStringLiteral("/lib64"),
                     QStringLiteral("--proc"), QStringLiteral("/proc"), QStringLiteral("/usr/bin/true")}) == 0;
    }

    void commandLines()
    {
        const QStringList k = PidSpace::keeperArgs(QStringLiteral("/run/user/1000/uqexec/room-demo"), QStringLiteral("/usr/lib/uqexec/uqexec-hold"), 20);
        QVERIFY(k.contains(QStringLiteral("--unshare-all")));
        // The keeper sees /usr and its own record, nothing of the app or the home.
        QVERIFY(!k.join(u' ').contains(QStringLiteral("/home")));
        QVERIFY(!k.contains(QStringLiteral("--die-with-parent"))); // it outlives the launch that made it
        QCOMPARE(k.mid(k.indexOf(QStringLiteral("--")) + 1), (QStringList{QStringLiteral("/hold"), QStringLiteral("/room"), QStringLiteral("20")}));

        Host h = Host::current();
        Command c;
        c.argv = {QStringLiteral("true")};
        QStringList a = bwrapArgs(app(QStringLiteral("lines")), h, c);
        QVERIFY(!a.contains(QStringLiteral("--userns")));
        h.userNs = 7;
        h.pidNs = 9;
        c.nestsSandbox = true;
        a = bwrapArgs(app(QStringLiteral("lines")), h, c);
        const QString line = a.join(u' ');
        QVERIFY(line.contains(QStringLiteral("--userns 7 --pidns 9")));
        QVERIFY(line.contains(QStringLiteral("--proc /proc")));
        QVERIFY(!line.contains(QStringLiteral("bind /proc /proc"))); // the session's own is not let in
        QVERIFY(a.contains(QStringLiteral("--die-with-parent")));
    }

    void oneRoomForAllRunsOfAnApp()
    {
        if (!m_real)
            QSKIP("bwrap can't make namespaces here");
        const AppRecord a = app(QStringLiteral("one"));
        // A launcher that starts the real program and leaves, as Windows ones do.
        const Ran first = run(a, QStringLiteral("readlink /proc/self/ns/pid; (setsid sleep 37 >/dev/null 2>&1 &); exit 7"));
        QCOMPARE(first.code, 7);
        // The next run finds that program, and may end it (wineserver -k does the same).
        const Ran second = run(a, QStringLiteral("readlink /proc/self/ns/pid; ") + kList + QStringLiteral("; pkill -x sleep; echo ended $?"));
        QCOMPARE(second.code, 0);
        QCOMPARE(second.out.section(u'\n', 0, 0), first.out.section(u'\n', 0, 0));
        QVERIFY2(second.out.contains(QStringLiteral("sleep 37")), qPrintable(second.out));
        QVERIFY2(second.out.contains(QStringLiteral("ended 0")), qPrintable(second.out));
    }

    void nothingOfTheSessionOrOfAnotherApp()
    {
        if (!m_real)
            QSKIP("bwrap can't make namespaces here");
        QProcess mine; // a program of the session
        mine.start(QStringLiteral("sleep"), {QStringLiteral("41")});
        QVERIFY(mine.waitForStarted());
        const AppRecord a = app(QStringLiteral("alpha")), b = app(QStringLiteral("beta"));
        const Ran other = run(b, QStringLiteral("readlink /proc/self/ns/pid; (setsid sleep 43 >/dev/null 2>&1 &)"));
        QCOMPARE(other.code, 0);
        const Ran r = run(a, QStringLiteral("readlink /proc/self/ns/pid; ") + kList +
                                 QStringLiteral("; kill %1 2>/dev/null; echo kill $?; pkill -x sleep; echo pkill $?").arg(mine.processId()));
        QCOMPARE(r.code, 0);
        QVERIFY2(!r.out.contains(QStringLiteral("sleep 41")), qPrintable(r.out));
        QVERIFY2(!r.out.contains(QStringLiteral("sleep 43")), qPrintable(r.out));
        QVERIFY2(!r.out.contains(QStringLiteral("/tst_pidspace ")), qPrintable(r.out));
        QVERIFY2(r.out.contains(QStringLiteral("kill 1")) && r.out.contains(QStringLiteral("pkill 1")), qPrintable(r.out));
        QVERIFY(r.out.section(u'\n', 0, 0) != other.out.section(u'\n', 0, 0));
        QCOMPARE(mine.state(), QProcess::Running);
        mine.kill();
        mine.waitForFinished();
        // Without a room (the way it was), the same run reaches it: this is what the room is for.
        qputenv("UQEXEC_PIDSPACE", "0");
        const Ran old = run(a, kList, false);
        qunsetenv("UQEXEC_PIDSPACE");
        QVERIFY2(old.out.contains(QStringLiteral("/tst_pidspace ")), qPrintable(old.out));
        run(b, QStringLiteral("pkill -x sleep"));
    }

    void aSandboxInsideStillStarts()
    {
        if (!m_real)
            QSKIP("bwrap can't make namespaces here");
        // umu's Steam runtime (pressure-vessel) makes user and PID namespaces of its own inside.
        if (geteuid() == 0)
            QSKIP("as root the kernel refuses the inner /proc; uQexec never runs as root");
        const Ran r = run(app(QStringLiteral("nest")),
                          QStringLiteral("bwrap --unshare-user --unshare-pid --ro-bind /usr /usr --symlink usr/lib /lib "
                                         "--symlink usr/lib64 /lib64 --proc /proc -- /usr/bin/echo inside"));
        QVERIFY2(r.code == 0 && r.out == QStringLiteral("inside"), qPrintable(r.out));
    }

    void anEmptyRoomEnds()
    {
        if (!m_real)
            QSKIP("bwrap can't make namespaces here");
        const AppRecord a = app(QStringLiteral("ends"));
        const Ran first = run(a, QStringLiteral("readlink /proc/self/ns/pid"));
        QCOMPARE(first.code, 0);
        const QString record = PidSpace::dirFor(a.id) + QStringLiteral("/keeper");
        QVERIFY(QFileInfo::exists(record));
        QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(record), 15000);
        // And the next run gets a new one.
        const Ran next = run(a, QStringLiteral("readlink /proc/self/ns/pid"));
        QCOMPARE(next.code, 0);
        QVERIFY(next.out != first.out);
    }
};

QTEST_GUILESS_MAIN(TstPidSpace)
#include "tst_pidspace.moc"
