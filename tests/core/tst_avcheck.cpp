// oysterAV checks (avcheck.h) against a stand-in oyst-cli that speaks the documented contract:
// --ndjson result lines, exit 0 clean, 1 threats, 2 error, 3 busy, 5 no ClamAV.
#include "avcheck.h"
#include "config.h"
#include "installer.h"
#include "paths.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

using namespace uqexec;


class TstAvCheck : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    QString path(const QString &rel) const { return m_dir.path() + u'/' + rel; }
    static void write(const QString &p, const QByteArray &data)
    {
        QDir().mkpath(QFileInfo(p).path());
        QFile f(p);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
    static void setMode(const QString &m)
    {
        Config c = Config::load();
        QCOMPARE(c.set(QStringLiteral("virus_check"), m), QString());
        QVERIFY(c.save());
    }
    // A Windows program to the peinfo check: MZ, e_lfanew at 0x40, "PE\0\0".
    static QByteArray pe(const QByteArray &body)
    {
        QByteArray b(0x40, '\0');
        b[0] = 'M';
        b[1] = 'Z';
        b[0x3C] = 0x40;
        return b + QByteArray("PE\0\0", 4) + QByteArray(0x200, '\0') + body;
    }
    AppRecord makeApp(const QString &id)
    {
        AppRecord a;
        a.id = id;
        a.name = id;
        [&] { QVERIFY(a.save()); }();
        write(a.prefix() + QStringLiteral("/drive_c/Program Files/App/app.exe"), pe("clean"));
        return a;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("UQEXEC_DATA_HOME", path(QStringLiteral("data")).toUtf8());
        qputenv("UQEXEC_CONFIG", path(QStringLiteral("config.json")).toUtf8());
        qputenv("UQEXEC_AV_WAIT_MS", "10");
        qputenv("FAKE_LOG", path(QStringLiteral("calls.log")).toUtf8());
        // Flags any file holding FAKE-VIRUS; a file named in $FAKE_BUSY makes it answer "busy" once.
        QVERIFY(QFile::copy(QStringLiteral(QT_TESTCASE_SOURCEDIR "/tests/core/fixtures/fake-oyst-cli"), path(QStringLiteral("oyst-cli"))));
        QFile(path(QStringLiteral("oyst-cli"))).setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        qputenv("UQEXEC_OYST_CLI", path(QStringLiteral("oyst-cli")).toUtf8());
    }

    void parse()
    {
        const QByteArray clean = "{\"event\":\"progress\"}\n{\"event\":\"result\",\"clean\":true,\"findings\":[],\"pack_errors\":[]}\n";
        QCOMPARE(parseScan(0, clean, {}).verdict, AvResult::Clean);
        const AvResult t = parseScan(1, "{\"event\":\"result\",\"clean\":false,\"findings\":[{\"path\":\"/a/x.exe\",\"threat_name\":\"Win.Trojan\"}]}", {});
        QCOMPARE(t.verdict, AvResult::Threat);
        QCOMPARE(t.threats.size(), 1);
        QCOMPARE(t.threats.first().name, QStringLiteral("Win.Trojan"));
        QCOMPARE(parseScan(1, {}, {}).verdict, AvResult::Threat); // threats without names still count
        // Only exit 0 with clean: true is clean.
        const AvResult pe = parseScan(0, "{\"event\":\"result\",\"clean\":true,\"pack_errors\":[{\"error\":\"clamd died\"}]}", {});
        QCOMPARE(pe.verdict, AvResult::Unchecked);
        QCOMPARE(pe.reason, QStringLiteral("clamd died"));
        QCOMPARE(parseScan(0, "garbage", {}).verdict, AvResult::Unchecked);
        QCOMPARE(parseScan(2, {}, "database too old\nmore").reason, QStringLiteral("database too old"));
        QVERIFY(parseScan(5, {}, {}).reason.contains(QStringLiteral("ClamAV")));
    }

    void scans()
    {
        write(path(QStringLiteral("in/good.exe")), "hello");
        write(path(QStringLiteral("in/bad.exe")), "FAKE-VIRUS");
        QCOMPARE(scanBlocking({path(QStringLiteral("in/good.exe"))}).verdict, AvResult::Clean);
        const AvResult bad = scanBlocking({path(QStringLiteral("in/bad.exe"))});
        QCOMPARE(bad.verdict, AvResult::Threat);
        QCOMPARE(avSentence(bad, QStringLiteral("bad.exe")), QStringLiteral("oysterAV found Fake.Test in bad.exe"));
        // Busy: wait and ask again.
        write(path(QStringLiteral("busy")), "1");
        qputenv("FAKE_BUSY", path(QStringLiteral("busy")).toUtf8());
        QCOMPARE(scanBlocking({path(QStringLiteral("in/good.exe"))}).verdict, AvResult::Clean);
        QVERIFY(!QFile::exists(path(QStringLiteral("busy"))));
        // Broken or missing oysterAV: could not check, never clean.
        qputenv("FAKE_BROKEN", "1");
        const AvResult broken = scanBlocking({path(QStringLiteral("in/good.exe"))});
        QCOMPARE(broken.verdict, AvResult::Unchecked);
        QCOMPARE(broken.reason, QStringLiteral("ClamAV database is out of date"));
        qunsetenv("FAKE_BROKEN");
        qputenv("UQEXEC_OYST_CLI", path(QStringLiteral("nope")).toUtf8());
        QVERIFY(scanBlocking({path(QStringLiteral("in/good.exe"))}).reason.contains(QStringLiteral("isn't installed")));
        qputenv("UQEXEC_OYST_CLI", path(QStringLiteral("oyst-cli")).toUtf8());
        // Without blocking.
        AvScan scan;
        QSignalSpy spy(&scan, &AvScan::done);
        scan.start({path(QStringLiteral("in"))});
        QVERIFY(spy.wait(10000));
        QCOMPARE(spy.first().first().value<AvResult>().verdict, AvResult::Threat);
    }

    void changed()
    {
        const QString d = path(QStringLiteral("ch"));
        write(d + QStringLiteral("/old.dll"), "x");
        QFile::link(QStringLiteral("/etc"), d + QStringLiteral("/z:")); // dosdevices: never followed
        QThread::msleep(20);
        const qint64 mark = QDateTime::currentMSecsSinceEpoch();
        QThread::msleep(20);
        write(d + QStringLiteral("/sub/new.dll"), "y");
        QCOMPARE(changedFiles(d, mark), QStringList{d + QStringLiteral("/sub/new.dll")});
        QCOMPARE(changedFiles(d, 0).size(), 2);
    }

    void apps()
    {
        setMode(QStringLiteral("block"));
        const AppRecord a = makeApp(QStringLiteral("game"));
        QString e;
        QThread::msleep(100); // past the slack around the check mark (avstate.cpp)
        // First check: the whole app; then only what changed.
        QVERIFY(avGateApp(a, a.name, &e));
        QVERIFY(loadAvState(a.id).checked > 0);
        QFile::remove(path(QStringLiteral("calls.log")));
        QVERIFY(avGateApp(a, a.name, &e));
        QVERIFY(!QFile::exists(path(QStringLiteral("calls.log")))); // nothing changed: nothing asked
        // It downloads something nasty while it runs.
        QThread::msleep(100);
        const QString bad = a.prefix() + QStringLiteral("/drive_c/users/me/AppData/update.exe");
        write(bad, "FAKE-VIRUS");
        avAfterRun(a);
        QVERIFY(loadAvState(a.id).flagged());
        QVERIFY(!avGateApp(a, a.name, &e)); // it won't start
        QVERIFY(e.contains(QStringLiteral("Fake.Test")));
        QVERIFY(!avAppClear(a, &e)); // and gets no new permission
        Perms more = a.perms;
        more.camera = true;
        QVERIFY(more.grantsMoreThan(a.perms));
        QVERIFY(!a.perms.grantsMoreThan(more));
        // Warn lets it through but keeps the flag; once the file is gone it is clear again.
        setMode(QStringLiteral("warn"));
        QVERIFY(avGateApp(a, a.name, &e));
        QVERIFY(avAppClear(a, &e));
        setMode(QStringLiteral("block"));
        QFile::remove(bad);
        QVERIFY(avGateApp(a, a.name, &e));
        QVERIFY(!loadAvState(a.id).flagged());
        // A broken oysterAV stops a launch with changes in "block", never moving the mark.
        QThread::msleep(100);
        write(a.prefix() + QStringLiteral("/drive_c/new.dll"), "x");
        const qint64 before = loadAvState(a.id).checked;
        qputenv("FAKE_BROKEN", "1");
        QVERIFY(!avGateApp(a, a.name, &e));
        QVERIFY(e.contains(QStringLiteral("couldn't check")));
        QCOMPARE(loadAvState(a.id).checked, before);
        qunsetenv("FAKE_BROKEN");
        // Off asks nothing.
        setMode(QStringLiteral("off"));
        QVERIFY(avGateFiles({path(QStringLiteral("in/bad.exe"))}, QStringLiteral("bad.exe"), &e));
        setMode(QStringLiteral("block"));
        QVERIFY(!avGateFiles({path(QStringLiteral("in/bad.exe"))}, QStringLiteral("bad.exe"), &e));
    }

    void installer()
    {
        setMode(QStringLiteral("block"));
        // An infected installer never reaches Wine: no app is made at all.
        write(path(QStringLiteral("setup.exe")), pe("FAKE-VIRUS"));
        AppRecord out;
        QString e;
        QVERIFY(!Installer::installBlocking(path(QStringLiteral("setup.exe")), {}, &out, &e));
        QVERIFY2(e.contains(QStringLiteral("Fake.Test")) && e.contains(QStringLiteral("not run")), qPrintable(e));
        QVERIFY(out.id.isEmpty());
        QCOMPARE(QDir(appsDir()).entryList(QDir::Dirs | QDir::NoDotAndDotDot), QStringList{QStringLiteral("game")});
    }

    void config()
    {
        Config c;
        QCOMPARE(c.virusCheck, QStringLiteral("block"));
        QVERIFY(!c.set(QStringLiteral("virus_check"), QStringLiteral("maybe")).isEmpty());
        QCOMPARE(c.set(QStringLiteral("virus_check"), QStringLiteral("warn")), QString());
        QCOMPARE(c.get(QStringLiteral("virus_check")), QStringLiteral("warn"));
    }
};

QTEST_GUILESS_MAIN(TstAvCheck)
#include "tst_avcheck.moc"
