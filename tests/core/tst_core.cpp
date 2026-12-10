// Paths, permissions, settings, records, what a Windows file is, and shortcuts.
#include "apprecord.h"
#include "config.h"
#include "lnk.h"
#include "paths.h"
#include "peinfo.h"
#include "runner.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace uqexec;

class TstCore : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    static QByteArray utf16(const QString &s)
    {
        QByteArray b;
        for (const QChar c : s) {
            b.append(char(c.unicode() & 0xff));
            b.append(char(c.unicode() >> 8));
        }
        return b;
    }
    // A minimal PE head ("MZ", e_lfanew -> "PE\0\0") followed by version strings.
    static QByteArray fakeExe(const QString &product, const QString &description)
    {
        QByteArray d(0x80, '\0');
        d[0] = 'M';
        d[1] = 'Z';
        d[0x3C] = char(0x40);
        d.replace(0x40, 4, QByteArray("PE\0\0", 4));
        d += utf16(QStringLiteral("FileDescription")) + QByteArray(2, '\0') + QByteArray(2, '\0') +
             utf16(description) + QByteArray(2, '\0');
        d += utf16(QStringLiteral("ProductName")) + QByteArray(2, '\0') + utf16(product) + QByteArray(2, '\0');
        return d;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("UQEXEC_DATA_HOME", m_dir.filePath(QStringLiteral("data")).toUtf8());
        qputenv("UQEXEC_CONFIG", m_dir.filePath(QStringLiteral("config.json")).toUtf8());
    }

    void slugs()
    {
        QCOMPARE(slugify(QStringLiteral("7-Zip 24.09 (x64)")), QStringLiteral("7-zip-24-09-x64"));
        QCOMPARE(slugify(QStringLiteral("  Notepad++  ")), QStringLiteral("notepad"));
        QCOMPARE(slugify(QStringLiteral("../../etc")), QStringLiteral("etc"));
        QCOMPARE(slugify(QStringLiteral("!!!")), QString());
    }

    void windowsPaths()
    {
        const QString prefix = m_dir.filePath(QStringLiteral("pfx"));
        QDir().mkpath(prefix + QStringLiteral("/drive_c/Program Files/7-Zip"));
        // Case-blind like Windows, matching what is on disk.
        QCOMPARE(windowsToUnix(prefix, QStringLiteral("c:\\PROGRAM FILES\\7-zip\\7zFM.exe")),
                 prefix + QStringLiteral("/drive_c/Program Files/7-Zip/7zFM.exe"));
        QCOMPARE(windowsToUnix(prefix, QStringLiteral("Z:\\home\\me\\a.txt")), QStringLiteral("/home/me/a.txt"));
        QCOMPARE(windowsToUnix(prefix, QStringLiteral("D:\\x")), QString());
        QCOMPARE(windowsToUnix(prefix, QStringLiteral("/usr/bin/x")), QStringLiteral("/usr/bin/x"));
        QCOMPARE(unixToWindows(prefix, prefix + QStringLiteral("/drive_c/Program Files/7-Zip/7zFM.exe")),
                 QStringLiteral("C:\\Program Files\\7-Zip\\7zFM.exe"));
        QCOMPARE(unixToWindows(prefix, QStringLiteral("/home/me/a b.txt")), QStringLiteral("Z:\\home\\me\\a b.txt"));
        QVERIFY(isInside(QStringLiteral("/a/b/c"), QStringLiteral("/a/b")));
        QVERIFY(!isInside(QStringLiteral("/a/bc"), QStringLiteral("/a/b")));
    }

    void permissions()
    {
        Perms p = Perms::defaults();
        QCOMPARE(p.folders, (QStringList{QStringLiteral("documents"), QStringLiteral("download"), QStringLiteral("pictures"),
                                         QStringLiteral("music"), QStringLiteral("videos")}));
        QVERIFY(!p.home && p.network && p.portals && !p.drives && !p.camera && !p.serial);
        QCOMPARE(p.apply(QStringLiteral("camera=on")), QString());
        QVERIFY(p.camera);
        QCOMPARE(p.apply(QStringLiteral("network=off")), QString());
        QVERIFY(!p.network);
        QCOMPARE(p.apply(QStringLiteral("folders-=music,videos")), QString());
        QCOMPARE(p.apply(QStringLiteral("folders+=/mnt/games/")), QString());
        QVERIFY(p.folders.contains(QStringLiteral("/mnt/games")));
        QVERIFY(!p.folders.contains(QStringLiteral("music")));
        QVERIFY(!p.apply(QStringLiteral("folders+=secrets")).isEmpty());
        QVERIFY(!p.apply(QStringLiteral("network=maybe")).isEmpty());
        QVERIFY(!p.apply(QStringLiteral("root=on")).isEmpty());
        const Perms back = Perms::fromJson(p.toJson());
        QCOMPARE(back.folders, p.folders);
        QCOMPARE(back.network, false);
        QCOMPARE(back.camera, true);
        QCOMPARE(folderLabel(QStringLiteral("download")), QStringLiteral("Downloads"));
    }

    void configRoundTrip()
    {
        Config c = Config::load();
        QCOMPARE(c.runner, QStringLiteral("wine"));
        QCOMPARE(c.set(QStringLiteral("runner"), QStringLiteral("proton")), QString());
        QVERIFY(!c.set(QStringLiteral("runner"), QStringLiteral("dosbox")).isEmpty());
        QCOMPARE(c.set(QStringLiteral("sound"), QStringLiteral("off")), QString());
        QVERIFY(c.save());
        const Config d = Config::load();
        QCOMPARE(d.runner, QStringLiteral("proton"));
        QCOMPARE(d.get(QStringLiteral("sound")), QStringLiteral("off"));
        QFile::remove(configPath());
    }

    void records()
    {
        AppRecord a;
        a.id = AppRecord::freeId(QStringLiteral("My App"));
        QCOMPARE(a.id, QStringLiteral("my-app"));
        a.name = QStringLiteral("My App");
        a.entries.append(Entry{QStringLiteral("Main"), QStringLiteral("C:\\Program Files\\My\\MyApp.EXE"), {}, {}, {}, {}});
        QVERIFY(a.save());
        QCOMPARE(AppRecord::freeId(QStringLiteral("my app")), QStringLiteral("my-app-2"));
        AppRecord b;
        QVERIFY(AppRecord::load(QStringLiteral("my-app"), &b));
        QCOMPARE(b.name, QStringLiteral("My App"));
        QCOMPARE(b.entries.first().wmClass(), QStringLiteral("myapp.exe"));
        QVERIFY(!AppRecord::load(QStringLiteral("../etc"), &b));
        QCOMPARE(AppRecord::all().size(), 1);
    }

    void exeInfo()
    {
        const ExeInfo i = inspectBytes(fakeExe(QStringLiteral("7-Zip"), QStringLiteral("7-Zip Installer")),
                                       QStringLiteral("7z2409-x64.exe"));
        QVERIFY(i.isWindows);
        QVERIFY(i.installer);
        QCOMPARE(i.productName, QStringLiteral("7-Zip"));
        QCOMPARE(i.displayName, QStringLiteral("7-Zip"));
        const ExeInfo p = inspectBytes(fakeExe(QString(), QStringLiteral("Tiny Tool")), QStringLiteral("tool.exe"));
        QVERIFY(!p.installer);
        QCOMPARE(p.displayName, QStringLiteral("Tiny Tool"));
        const ExeInfo n = inspectBytes(QByteArray("MZ") + QByteArray(0x80, '\0'), QStringLiteral("Foo_Setup_v1.2.exe"));
        QVERIFY(!n.isWindows); // no PE header
        QCOMPARE(inspectBytes(QByteArray("\x7f" "ELF"), QStringLiteral("a.exe")).isWindows, false);
    }

    void shortcuts()
    {
        QFile f(QFINDTESTDATA("fixtures/7zfm.lnk"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const Shortcut s = parseShortcut(f.readAll());
        QVERIFY(s.ok);
        QCOMPARE(s.target, QStringLiteral("C:\\Program Files\\7-Zip\\7zFM.exe"));
        QVERIFY(isAppShortcut(QStringLiteral("7-Zip File Manager"), s.target));
        const Shortcut h = readShortcut(QFINDTESTDATA("fixtures/7zhelp.lnk"));
        QVERIFY(!isAppShortcut(QStringLiteral("7-Zip Help"), h.target));
        QVERIFY(!isAppShortcut(QStringLiteral("Uninstall Foo"), QStringLiteral("C:\\Foo\\unins000.exe")));
        QVERIFY(!parseShortcut(QByteArray(100, 'x')).ok);
        QVERIFY(!parseShortcut(f.readAll().left(0x50)).ok);
    }

    void windowsArgs()
    {
        QCOMPARE(splitWindowsArgs(QStringLiteral("-a \"b c\" d")),
                 (QStringList{QStringLiteral("-a"), QStringLiteral("b c"), QStringLiteral("d")}));
        QCOMPARE(splitWindowsArgs(QStringLiteral("\"\"")), QStringList{QString()});
        QVERIFY(splitWindowsArgs(QStringLiteral("  ")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstCore)
#include "tst_core.moc"
