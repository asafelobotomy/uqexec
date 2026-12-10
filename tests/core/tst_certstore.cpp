// Certificates an app could have Linux trust (certstore.h): roots read from a prefix's registry,
// Linux's own told apart, the recipe root described by its name constraints.
#include "apprecord.h"
#include "certstore.h"
#include "localcert.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using namespace uqexec;

class TstCertStore : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    // A self-signed root (no name constraints) as DER.
    QByteArray makeRoot(const QString &cn) const
    {
        const QString out = m_dir.path() + u'/' + cn + QStringLiteral(".der");
        QProcess p;
        p.start(QStringLiteral("openssl"), {QStringLiteral("req"), QStringLiteral("-x509"), QStringLiteral("-newkey"), QStringLiteral("ec"),
                                            QStringLiteral("-pkeyopt"), QStringLiteral("ec_paramgen_curve:P-256"), QStringLiteral("-nodes"),
                                            QStringLiteral("-keyout"), m_dir.path() + QStringLiteral("/k.pem"), QStringLiteral("-subj"),
                                            QStringLiteral("/CN=") + cn, QStringLiteral("-outform"), QStringLiteral("DER"), QStringLiteral("-out"), out});
        p.waitForFinished(30000);
        QFile f(out);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    // How Wine keeps a root in a .reg file: a serialized store element, hex, 25 bytes a line.
    static QByteArray regEntry(const QByteArray &der)
    {
        auto u32 = [](quint32 v) { return QByteArray(1, char(v & 0xff)) + char((v >> 8) & 0xff) + char((v >> 16) & 0xff) + char(v >> 24); };
        const QByteArray sha1 = QByteArray::fromHex(certThumbprint(der).toLatin1());
        const QByteArray blob = u32(3) + u32(1) + u32(20) + sha1 + u32(32) + u32(1) + u32(der.size()) + der;
        QByteArray hex;
        for (int i = 0; i < blob.size(); ++i) {
            hex += QByteArray::number(uchar(blob[i]), 16).rightJustified(2, '0');
            if (i + 1 < blob.size())
                hex += (i % 25 == 24) ? ",\\\n  " : ",";
        }
        return "[Software\\\\Microsoft\\\\SystemCertificates\\\\Root\\\\Certificates\\\\" + certThumbprint(der).toLatin1() +
               "] 1796902301\n#time=1dd889a0711b8e6\n\"Blob\"=hex:" + hex + "\n\n";
    }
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
        qputenv("UQEXEC_DATA_HOME", m_dir.path().toUtf8());
        qputenv("UQEXEC_CERT_RECIPES", QByteArray(QT_TESTCASE_SOURCEDIR "/certs"));
    }

    void appRoots()
    {
        AppRecord a;
        a.id = QStringLiteral("proxy");
        a.name = QStringLiteral("Proxy");
        const QByteArray linuxRoot = makeRoot(QStringLiteral("Linux Root"));
        const QByteArray appRoot = makeRoot(QStringLiteral("Proxy Root"));
        const QByteArray userRoot = makeRoot(QStringLiteral("Proxy User Root"));
        QVERIFY(!linuxRoot.isEmpty() && !appRoot.isEmpty());
        // Linux trusts one root, which Wine copied into the machine store; the app added one there
        // and one for the user.
        write(m_dir.path() + QStringLiteral("/bundle.pem"),
              "-----BEGIN CERTIFICATE-----\n" + linuxRoot.toBase64() + "\n-----END CERTIFICATE-----\n");
        qputenv("UQEXEC_CA_BUNDLE", (m_dir.path() + QStringLiteral("/bundle.pem")).toUtf8());
        QCOMPARE(hostTrusted(), (QSet<QString>{certThumbprint(linuxRoot)}));
        write(a.prefix() + QStringLiteral("/system.reg"), "WINE REGISTRY Version 2\n\n" + regEntry(linuxRoot) + regEntry(appRoot));
        write(a.prefix() + QStringLiteral("/user.reg"), "WINE REGISTRY Version 2\n\n" + regEntry(userRoot));
        const QMap<QString, QByteArray> roots = wineRoots(a.prefix());
        QCOMPARE(roots.size(), 3);
        QCOMPARE(roots.value(certThumbprint(appRoot)), appRoot);

        const QList<CertEntry> certs = appCerts(a);
        QCOMPARE(certs.size(), 2); // Linux's own root isn't the app's
        for (const CertEntry &e : certs) {
            QCOMPARE(e.source, QStringLiteral("app"));
            QVERIFY(e.broad);
            QVERIFY(!e.trusted);
            QVERIFY(e.name == QLatin1String("Proxy Root") || e.name == QLatin1String("Proxy User Root"));
        }
        // Told once.
        QCOMPARE(newAppRoots(a).size(), 2);
        QCOMPARE(newAppRoots(a).size(), 0);

        // An app installed by 0.1.9 knows its prefix's roots from before its installer ran.
        writeKnownRoots(a, {certThumbprint(linuxRoot), certThumbprint(appRoot)});
        QCOMPARE(appCerts(a).size(), 1);
    }

    void recipeRoot()
    {
        AppRecord a;
        a.id = QStringLiteral("lovense-connect");
        a.perms.network = false;
        write(a.prefix() + QStringLiteral("/drive_c/users/me/AppData/Local/Lovense/Connect/resources/app/dist/cert/machine-certificate.js"), "");
        QString e;
        QVERIFY2(prepareLocalCert(a, &e), qPrintable(e));
        const QList<CertEntry> certs = appCerts(a);
        QCOMPARE(certs.size(), 1);
        QCOMPARE(certs.first().source, QStringLiteral("uqexec"));
        QCOMPARE(certs.first().recipe, QStringLiteral("Lovense Connect"));
        QCOMPARE(certs.first().name, certRootName(a.id));
        QVERIFY(!certs.first().broad);
        QVERIFY(certs.first().permitted.contains(QStringLiteral("DNS:lovense.club")));
    }
};

QTEST_GUILESS_MAIN(TstCertStore)
#include "tst_certstore.moc"
