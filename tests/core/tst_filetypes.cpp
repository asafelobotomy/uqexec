// File types a Windows app registered in its prefix, as MIME types for its menu entries.
#include "apprecord.h"
#include "desktop.h"
#include "filetypes.h"
#include "paths.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace uqexec;

class TstFileTypes : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    static void write(const QString &path, const QByteArray &text)
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(text);
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("UQEXEC_DATA_HOME", m_dir.path().toUtf8());
    }

    void commands()
    {
        QCOMPARE(commandProgram(QStringLiteral("\"C:\\Program Files\\7-Zip\\7zFM.exe\" \"%1\"")),
                 QStringLiteral("C:\\Program Files\\7-Zip\\7zFM.exe"));
        QCOMPARE(commandProgram(QStringLiteral("C:\\Program Files\\App\\app.exe %1")),
                 QStringLiteral("C:\\Program Files\\App\\app.exe"));
        QCOMPARE(commandProgram(QStringLiteral("notepad %1")), QStringLiteral("notepad"));
        QCOMPARE(commandProgram(QStringLiteral("\"%ProgramFiles%\\App\\app.exe\" \"%1\"")),
                 QStringLiteral("C:\\Program Files\\App\\app.exe"));
        QCOMPARE(exeKey(QStringLiteral("\"C:/Program Files/App/APP.exe\"")), QStringLiteral("c:\\program files\\app\\app.exe"));
    }

    void registry()
    {
        const QString prefix = m_dir.path() + QStringLiteral("/p");
        QDir().mkpath(prefix);
        // Wine's .reg text: doubled back slashes, escaped quotes; HKCU (user.reg) wins.
        write(prefix + QStringLiteral("/system.reg"),
              "WINE REGISTRY Version 2\n\n"
              "[Software\\\\Classes\\\\.7z] 1733862400\n@=\"7-Zip.7z\"\n\n"
              "[Software\\\\Classes\\\\7-Zip.7z\\\\shell\\\\open\\\\command] 1733862400\n"
              "@=\"\\\"C:\\\\Program Files\\\\7-Zip\\\\7zFM.exe\\\" \\\"%1\\\"\"\n\n"
              "[Software\\\\Classes\\\\.zip] 1733862400\n@=\"7-Zip.zip\"\n\n"
              "[Software\\\\Classes\\\\7-Zip.zip\\\\shell\\\\open\\\\command] 1733862400\n"
              "@=\"\\\"C:\\\\Program Files\\\\7-Zip\\\\7zFM.exe\\\" \\\"%1\\\"\"\n\n"
              "[Software\\\\Classes\\\\.txt] 1733862400\n@=\"txtfile\"\n\n"
              "[Software\\\\Classes\\\\txtfile\\\\shell\\\\open\\\\command] 1733862400\n"
              "@=\"C:\\\\windows\\\\notepad.exe %1\"\n\n"
              "[Software\\\\Classes\\\\.mkv] 1733862400\n#time=1dd882bea934482\n@=\"App.mkv\"\n\n"
              "[Software\\\\Classes\\\\App.mkv\\\\shell\\\\open\\\\command] 1733862400\n"
              "@=str(2):\"\\\"%ProgramFiles%\\\\App\\\\app.exe\\\" \\\"%1\\\"\"\n\n"
              "[Software\\\\Classes\\\\.exe] 1733862400\n@=\"exefile\"\n\n"
              "[Software\\\\Classes\\\\exefile\\\\shell\\\\open\\\\command] 1733862400\n"
              "@=\"\\\"C:\\\\Program Files\\\\7-Zip\\\\7zFM.exe\\\" \\\"%1\\\"\"\n");
        write(prefix + QStringLiteral("/user.reg"),
              "WINE REGISTRY Version 2\n\n"
              "[Software\\\\Classes\\\\.zip] 1733862401\n@=\"Other.zip\"\n\n"
              "[Software\\\\Classes\\\\Other.zip\\\\shell\\\\open\\\\command] 1733862401\n"
              "@=\"C:\\\\Other\\\\other.exe %1\"\n");
        const QHash<QString, QStringList> by = extensionsByProgram(prefix);
        const QString sevenZip = exeKey(QStringLiteral("C:\\Program Files\\7-Zip\\7zFM.exe"));
        QCOMPARE(by.value(sevenZip), (QStringList{QStringLiteral(".7z"), QStringLiteral(".exe")}));
        QCOMPARE(by.value(exeKey(QStringLiteral("C:\\Other\\other.exe"))), QStringList{QStringLiteral(".zip")});
        QCOMPARE(by.value(exeKey(QStringLiteral("C:\\windows\\notepad.exe"))), QStringList{QStringLiteral(".txt")});
        QCOMPARE(by.value(exeKey(QStringLiteral("C:\\Program Files\\App\\app.exe"))), QStringList{QStringLiteral(".mkv")});
        // .exe never makes a Windows app the handler of programs.
        QCOMPARE(mimeTypesFor(by.value(sevenZip)), QStringList{QStringLiteral("application/x-7z-compressed")});
        QCOMPARE(mimeTypesFor({QStringLiteral(".zip"), QStringLiteral(".ZIP"), QStringLiteral(".lnk")}),
                 QStringList{QStringLiteral("application/zip")});
        QVERIFY(mimeTypesFor({QStringLiteral(".nosuchtypeatall")}).isEmpty());
    }

    void menuEntries()
    {
        AppRecord a;
        a.id = QStringLiteral("seven");
        a.name = QStringLiteral("7-Zip");
        Entry e;
        e.name = QStringLiteral("7-Zip File Manager");
        e.exe = QStringLiteral("C:\\Program Files\\7-Zip\\7zFM.exe");
        a.entries = {e};
        QVERIFY(!desktopText(a, 0).contains(QLatin1String("MimeType=")));
        QVERIFY(desktopText(a, 0, {QStringLiteral("application/zip"), QStringLiteral("application/x-7z-compressed")})
                    .contains(QLatin1String("MimeType=application/zip;application/x-7z-compressed;\n")));

        // writeDesktopFiles reads the prefix: the entry gets the types its program registered.
        QDir().mkpath(a.prefix());
        write(a.prefix() + QStringLiteral("/system.reg"),
              "[Software\\\\Classes\\\\.7z] 1\n@=\"7-Zip.7z\"\n"
              "[Software\\\\Classes\\\\7-Zip.7z\\\\shell\\\\open\\\\command] 1\n"
              "@=\"\\\"C:\\\\Program Files\\\\7-Zip\\\\7zFM.exe\\\" \\\"%1\\\"\"\n");
        QVERIFY(writeDesktopFiles(a));
        QFile f(applicationsDir() + QStringLiteral("/uqexec-seven-0.desktop"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.readAll().contains("MimeType=application/x-7z-compressed;\n"));
        f.close();
        // An entry that is gone loses its file; an unchanged one is left as it is.
        QFile stale(applicationsDir() + QStringLiteral("/uqexec-seven-1.desktop"));
        QVERIFY(stale.open(QIODevice::WriteOnly));
        stale.close();
        const QDateTime before = QFileInfo(f.fileName()).lastModified();
        QTest::qWait(20);
        QVERIFY(writeDesktopFiles(a));
        QVERIFY(!QFile::exists(stale.fileName()));
        QCOMPARE(QFileInfo(f.fileName()).lastModified(), before);
    }
};

QTEST_GUILESS_MAIN(TstFileTypes)
#include "tst_filetypes.moc"
