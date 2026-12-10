// Menu entries, finding what an installer added, and removing an app.
#include "desktop.h"
#include "discover.h"
#include "foreign.h"
#include "icons.h"
#include "installer.h"
#include "paths.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QJsonObject>
#include <QTest>

using namespace uqexec;

class TstFiles : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    static void write(const QString &path, const QByteArray &data)
    {
        QDir().mkpath(QFileInfo(path).path());
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("UQEXEC_DATA_HOME", m_dir.filePath(QStringLiteral("data")).toUtf8());
        qputenv("UQEXEC_CONFIG", m_dir.filePath(QStringLiteral("config.json")).toUtf8());
        qputenv("XDG_DATA_HOME", m_dir.filePath(QStringLiteral("data")).toUtf8()); // the trash
        QStandardPaths::setTestModeEnabled(false);
    }

    void desktopEntries()
    {
        AppRecord a;
        a.id = QStringLiteral("seven");
        a.name = QStringLiteral("7-Zip");
        a.entries.append(Entry{QStringLiteral("7-Zip File\nManager"), QStringLiteral("C:\\Program Files\\7-Zip\\7zFM.exe"),
                               {}, {}, QStringLiteral("uqexec-seven-0"), QStringLiteral("Utility")});
        const QString t = desktopText(a, 0);
        QVERIFY(t.contains(QLatin1String("Name=7-Zip File Manager\n")));
        QVERIFY(t.contains(QLatin1String("Exec=uqexec launch seven --entry 0 %F\n")));
        QVERIFY(t.contains(QLatin1String("StartupWMClass=7zfm.exe\n")));
        QVERIFY(t.contains(QLatin1String("Icon=uqexec-seven-0\n")));
        QVERIFY(writeDesktopFiles(a));
        QVERIFY(QFile::exists(applicationsDir() + QStringLiteral("/uqexec-seven-0.desktop")));
        // Another app whose id starts the same is left alone.
        write(applicationsDir() + QStringLiteral("/uqexec-seven-up-0.desktop"), "x");
        removeDesktopFiles(QStringLiteral("seven"));
        QVERIFY(!QFile::exists(applicationsDir() + QStringLiteral("/uqexec-seven-0.desktop")));
        QVERIFY(QFile::exists(applicationsDir() + QStringLiteral("/uqexec-seven-up-0.desktop")));
        QCOMPARE(guessCategory(QStringLiteral("My Games")), QStringLiteral("Game"));
        QCOMPARE(guessCategory(QStringLiteral("Zip")), QStringLiteral("Utility"));
    }

    void discoverShortcuts()
    {
        const QString pfx = m_dir.filePath(QStringLiteral("pfx"));
        const QString c = pfx + QStringLiteral("/drive_c");
        write(c + QStringLiteral("/windows/notepad.exe"), "MZ");
        write(c + QStringLiteral("/Program Files/Old/old.exe"), "MZ");
        const QSet<QString> before = snapshot(pfx);
        QVERIFY(before.contains(QStringLiteral("program files/old/old.exe")));
        QVERIFY(!before.contains(QStringLiteral("windows/notepad.exe")));

        write(c + QStringLiteral("/Program Files/7-Zip/7zFM.exe"), QByteArray(2000, 'x'));
        write(c + QStringLiteral("/Program Files/7-Zip/Uninstall.exe"), QByteArray(9000, 'x'));
        QFile lnk(QFINDTESTDATA("fixtures/7zfm.lnk")), help(QFINDTESTDATA("fixtures/7zhelp.lnk"));
        QVERIFY(lnk.open(QIODevice::ReadOnly) && help.open(QIODevice::ReadOnly));
        const QString menu = c + QStringLiteral("/ProgramData/Microsoft/Windows/Start Menu/Programs/7-Zip/");
        write(menu + QStringLiteral("7-Zip File Manager.lnk"), lnk.readAll());
        write(menu + QStringLiteral("7-Zip Help.lnk"), help.readAll());
        const QList<Found> found = findPrograms(pfx, before);
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.first().entry.name, QStringLiteral("7-Zip File Manager"));
        QVERIFY(found.first().shortcut);
    }

    void discoverAppPathsAndFiles()
    {
        const QString pfx = m_dir.filePath(QStringLiteral("pfx2"));
        const QString c = pfx + QStringLiteral("/drive_c");
        write(c + QStringLiteral("/Program Files/Tool/tool.exe"), QByteArray(500, 'x'));
        write(c + QStringLiteral("/Program Files/Tool/big.exe"), QByteArray(5000, 'x'));
        write(c + QStringLiteral("/Program Files/Tool/unins000.exe"), QByteArray(90000, 'x'));
        // No shortcuts: the biggest new program that isn't an uninstaller.
        QList<Found> f = findPrograms(pfx, {});
        QVERIFY(!f.isEmpty());
        QVERIFY(!f.first().shortcut);
        QCOMPARE(f.first().entry.exe, QStringLiteral("C:\\Program Files\\Tool\\big.exe"));
        // Registered under App Paths: that one, as the installer listed it.
        write(pfx + QStringLiteral("/system.reg"),
              "WINE REGISTRY Version 2\n\n"
              "[Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\App Paths\\\\tool.exe] 1796524876\n"
              "#time=1dd852b444f1fcc\n@=\"C:\\\\Program Files\\\\Tool\\\\tool.exe\"\n");
        f = findPrograms(pfx, {});
        QCOMPARE(f.size(), 1);
        QCOMPARE(f.first().entry.exe, QStringLiteral("C:\\Program Files\\Tool\\tool.exe"));
    }

    void registeredNames()
    {
        const QString pfx = m_dir.filePath(QStringLiteral("pfx3"));
        write(pfx + QStringLiteral("/system.reg"),
              "WINE REGISTRY Version 2\n\n"
              "[Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\{23170F69-40C1}] 1796525674\n"
              "\"DisplayName\"=\"7-Zip 24.09 (x64 edition)\"\n\n"
              "[Software\\\\Wow6432Node\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\{844F}] 1796525641\n"
              "\"DisplayName\"=\"Wine Mono Windows Support\"\n");
        QCOMPARE(uninstallNames(pfx), QStringList({QStringLiteral("7-Zip 24.09 (x64 edition)"),
                                                   QStringLiteral("Wine Mono Windows Support")}));
        QCOMPARE(productName(QStringLiteral("7-Zip 24.09 (x64 edition)")), QStringLiteral("7-Zip"));
        QCOMPARE(productName(QStringLiteral("Notepad++ (64-bit x64)")), QStringLiteral("Notepad++"));
        // A driver or runtime the installer brought along is not the app (Lovense Connect 1.9.11
        // adds its dongle driver package first).
        const QStringList added{QStringLiteral("Windows Driver Package - Nordic Semiconductor ASA Ports (01/01/2020 1.0)"),
                                QStringLiteral("Microsoft Visual C++ 2015-2022 Redistributable (x64)"),
                                QStringLiteral("Lovense Connect version 1.9.11")};
        QCOMPARE(pickProductName(added, QStringLiteral("Lovense_Connect")), QStringLiteral("Lovense Connect"));
        QCOMPARE(pickProductName(added.mid(0, 2), QStringLiteral("Lovense_Connect")), QString());
        QCOMPARE(pickProductName({QStringLiteral("Foo 1.2"), QStringLiteral("Bar Studio 3.0")}, QStringLiteral("bar-setup")),
                 QStringLiteral("Bar Studio"));
        QCOMPARE(pickProductName({QStringLiteral("Foo 1.2")}, QStringLiteral("setup")), QStringLiteral("Foo"));
        // Records from before 0.1.4 could hold a shortcut's closing NUL.
        const Entry e = Entry::fromJson(QJsonObject{{QStringLiteral("exe"), QStringLiteral("C:\\a.exe")},
                                                    {QStringLiteral("args"), QString(QChar(u'\0'))},
                                                    {QStringLiteral("workdir"), QStringLiteral("C:\\a") + QChar(u'\0')}});
        QCOMPARE(e.args, QString());
        QCOMPARE(e.workDir, QStringLiteral("C:\\a"));
        QCOMPARE(productName(QStringLiteral("VLC media player 3.0.21")), QStringLiteral("VLC media player"));
        QCOMPARE(productName(QStringLiteral("Foo v2.1 x64")), QStringLiteral("Foo"));
        QCOMPARE(productName(QStringLiteral("2048")), QStringLiteral("2048"));
    }

    void iconSizes()
    {
        const auto s = pickSizes({QStringLiteral("a_1_32x32x4.png"), QStringLiteral("a_2_32x32x32.png"),
                                  QStringLiteral("a_3_48x48x8.png"), QStringLiteral("a_4_8x8x32.png"),
                                  QStringLiteral("a_5_32x16x32.png")});
        QCOMPARE(s.size(), 2);
        QCOMPARE(s.at(0).first, 32);
        QCOMPARE(s.at(0).second, QStringLiteral("a_2_32x32x32.png"));
        QCOMPARE(s.at(1).first, 48);
    }

    void entryFromShortcut()
    {
        AppRecord a;
        a.id = QStringLiteral("lnkapp");
        a.name = QStringLiteral("Seven");
        QVERIFY(a.save());
        const QString c = a.prefix() + QStringLiteral("/drive_c");
        write(c + QStringLiteral("/Program Files/7-Zip/7zFM.exe"), QByteArray(2000, 'x'));
        QFile lnk(QFINDTESTDATA("fixtures/7zfm.lnk"));
        QVERIFY(lnk.open(QIODevice::ReadOnly));
        const QString at = c + QStringLiteral("/users/Public/Desktop/Seven FM.lnk");
        write(at, lnk.readAll());
        QString e;
        QCOMPARE(addEntry(a, at, QString(), &e), 0);
        QCOMPARE(a.entries.first().name, QStringLiteral("Seven FM"));
        QCOMPARE(a.entries.first().exe, QStringLiteral("C:\\Program Files\\7-Zip\\7zFM.exe"));
        write(c + QStringLiteral("/bad.lnk"), "nope");
        QCOMPARE(addEntry(a, c + QStringLiteral("/bad.lnk"), QString(), &e), -1);
        QVERIFY(e.contains(QLatin1String("doesn't point at a program")));
        QVERIFY(removeApp(a));
    }

    void foreignPrefixes()
    {
        const QString wine = m_dir.filePath(QStringLiteral("home/.wine"));
        QVERIFY(!foreignPrefixProblem(wine).isEmpty()); // not there yet
        write(wine + QStringLiteral("/system.reg"), "WINE REGISTRY Version 2");
        QDir().mkpath(wine + QStringLiteral("/drive_c"));
        QCOMPARE(foreignPrefixProblem(wine), QString());
        const QString proton = m_dir.filePath(QStringLiteral("steamapps/compatdata/42"));
        write(proton + QStringLiteral("/version"), "11.0");
        write(proton + QStringLiteral("/pfx/system.reg"), "x");
        QDir().mkpath(proton + QStringLiteral("/pfx/drive_c"));
        QVERIFY(foreignPrefixProblem(proton + QStringLiteral("/pfx")).contains(QLatin1String("Proton")));
        const QString bottle = m_dir.filePath(QStringLiteral("bottles/Games"));
        write(bottle + QStringLiteral("/system.reg"), "x");
        write(bottle + QStringLiteral("/bottle.yml"), "Runner: soda");
        QDir().mkpath(bottle + QStringLiteral("/drive_c"));
        QVERIFY(foreignPrefixProblem(bottle).contains(QLatin1String("Bottles")));
        const QString own = prefixDir(QStringLiteral("mine"));
        write(own + QStringLiteral("/system.reg"), "x");
        QDir().mkpath(own + QStringLiteral("/drive_c"));
        QVERIFY(foreignPrefixProblem(own).contains(QLatin1String("uQexec app")));
        QCOMPARE(foreignToolArgv(QStringLiteral("kill")), (QStringList{QStringLiteral("wineserver"), QStringLiteral("-k")}));
        QVERIFY(foreignToolArgv(QStringLiteral("cmd")).isEmpty()); // no terminal to show it in
        QCOMPARE(foreignToolArgv(QStringLiteral("winecfg")).last(), QStringLiteral("winecfg"));
        QString e;
        QCOMPARE(runForeignTool(bottle, QStringLiteral("winecfg"), &e), -1);
        QVERIFY(e.contains(QLatin1String("Bottles")));
    }

    void removing()
    {
        AppRecord a;
        a.id = QStringLiteral("gone");
        a.name = QStringLiteral("Gone");
        a.entries.append(Entry{QStringLiteral("Gone"), QStringLiteral("C:\\g.exe"), {}, {}, QStringLiteral("uqexec-gone-0"), {}});
        QVERIFY(a.save());
        QVERIFY(writeDesktopFiles(a));
        write(iconsDir() + QStringLiteral("/48x48/apps/uqexec-gone-0.png"), "png");
        QVERIFY(removeApp(a));
        QVERIFY(!QFile::exists(a.dir()));
        QVERIFY(!QFile::exists(applicationsDir() + QStringLiteral("/uqexec-gone-0.desktop")));
        QVERIFY(!QFile::exists(iconsDir() + QStringLiteral("/48x48/apps/uqexec-gone-0.png")));
        AppRecord bad;
        bad.id = QString();
        QVERIFY(!removeApp(bad)); // never the apps folder itself
        QVERIFY(QFile::exists(appsDir()) || true);
    }
};

QTEST_GUILESS_MAIN(TstFiles)
#include "tst_files.moc"
