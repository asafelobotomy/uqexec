// Local HTTPS certificates (localcert.h): Lovense Connect's files, made with the real openssl.
#include "apprecord.h"
#include "certrecipe.h"
#include "localcert.h"

#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using namespace uqexec;

class TstLocalCert : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    static QString run(const QStringList &args, int *code = nullptr)
    {
        QProcess p;
        p.setProcessChannelMode(QProcess::MergedChannels);
        p.start(QStringLiteral("openssl"), args);
        p.waitForFinished(60000);
        if (code)
            *code = p.exitCode();
        return QString::fromUtf8(p.readAll());
    }
    static QJsonObject json(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    }
    // A prefix with Lovense Connect's certificate module, as its installer leaves it.
    AppRecord lovense() const
    {
        AppRecord a;
        a.id = QStringLiteral("lovense-connect");
        a.name = QStringLiteral("Lovense Connect");
        a.perms.network = false; // no LAN names: the result doesn't depend on the test machine
        const QString cert = a.prefix() + QStringLiteral("/drive_c/users/me/AppData/Local/Lovense/Connect/resources/app/dist/cert");
        QDir().mkpath(cert);
        QFile f(cert + QStringLiteral("/machine-certificate.js"));
        if (!f.open(QIODevice::WriteOnly))
            qFatal("can't write the fake Lovense prefix");
        return a;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("UQEXEC_DATA_HOME", m_dir.path().toUtf8());
        qputenv("UQEXEC_CERT_RECIPES", QByteArray(QT_TESTCASE_SOURCEDIR "/certs"));
    }

    // uQexec's own recipes load, and a recipe that could vouch for more than its app is refused.
    void recipes()
    {
        const QList<CertRecipe> all = loadRecipes();
        QVERIFY(std::any_of(all.begin(), all.end(), [](const CertRecipe &r) { return r.name == QLatin1String("Lovense Connect"); }));
        const QJsonObject good{{QStringLiteral("name"), QStringLiteral("X")}, {QStringLiteral("detect"), QStringLiteral("AppData/x")},
                               {QStringLiteral("dir"), QStringLiteral("AppData/y")},
                               {QStringLiteral("domains"), QJsonArray{QStringLiteral("x.example")}},
                               {QStringLiteral("hostnames"), QJsonArray{QStringLiteral("local.x.example")}},
                               {QStringLiteral("files"), QJsonObject{{QStringLiteral("a.cer"), QStringLiteral("root.der")}}}};
        QCOMPARE(CertRecipe::fromJson(good).problem(), QString());
        auto with = [&](const QString &k, const QJsonValue &v) { QJsonObject o = good; o.insert(k, v); return CertRecipe::fromJson(o).problem(); };
        QVERIFY(!with(QStringLiteral("domains"), QJsonArray{}).isEmpty());
        QVERIFY(!with(QStringLiteral("domains"), QJsonArray{QStringLiteral("com")}).isEmpty());
        QVERIFY(!with(QStringLiteral("domains"), QJsonArray{QStringLiteral("*.example")}).isEmpty());
        QVERIFY(!with(QStringLiteral("hostnames"), QJsonArray{QStringLiteral("bank.example.com")}).isEmpty());
        QVERIFY(!with(QStringLiteral("dir"), QStringLiteral("../../.ssh")).isEmpty());
        QVERIFY(!with(QStringLiteral("files"), QJsonObject{{QStringLiteral("../a"), QStringLiteral("root.der")}}).isEmpty());
        QVERIFY(!with(QStringLiteral("files"), QJsonObject{{QStringLiteral("a"), QStringLiteral("root.key")}}).isEmpty()); // never the root key
        QVERIFY(!with(QStringLiteral("lan"), true).isEmpty()); // lan needs a lanHostname
        const QJsonObject filled = fillTemplate(QJsonObject{{QStringLiteral("t"), QStringLiteral("${rootThumbprint}")},
                                                            {QStringLiteral("n"), QJsonObject{{QStringLiteral("h"), QStringLiteral("${hostnames}")}}},
                                                            {QStringLiteral("keep"), QStringLiteral("${nope}")}},
                                                {{QStringLiteral("rootThumbprint"), QStringLiteral("AB")},
                                                 {QStringLiteral("hostnames"), QJsonArray{QStringLiteral("h1")}}});
        QCOMPARE(filled.value(QLatin1String("t")).toString(), QStringLiteral("AB"));
        QCOMPARE(filled.value(QLatin1String("n")).toObject().value(QLatin1String("h")).toArray().first().toString(), QStringLiteral("h1"));
        QCOMPARE(filled.value(QLatin1String("keep")).toString(), QStringLiteral("${nope}"));
    }

    void names()
    {
        QVERIFY(isPrivateIpv4(QStringLiteral("192.168.1.5")));
        QVERIFY(isPrivateIpv4(QStringLiteral("172.20.0.1")));
        QVERIFY(!isPrivateIpv4(QStringLiteral("172.32.0.1")));
        QVERIFY(!isPrivateIpv4(QStringLiteral("8.8.8.8")));
        QVERIFY(!isPrivateIpv4(QStringLiteral("127.0.0.1"))); // loopback is added on its own
        const CertRecipe lov = matchRecipe(lovense().prefix(), loadRecipes()).recipe;
        const CertNames n = certNames(lov, {QStringLiteral("192.168.1.5"), QStringLiteral("10.0.0.2"), QStringLiteral("10.0.0.2")});
        QCOMPARE(n.hostnames, (QStringList{QStringLiteral("127-0-0-1.lovense.club"), QStringLiteral("10-0-0-2.lovense.club"),
                                           QStringLiteral("192-168-1-5.lovense.club")}));
        QCOMPARE(n.ips, (QStringList{QStringLiteral("127.0.0.1"), QStringLiteral("10.0.0.2"), QStringLiteral("192.168.1.5")}));
        const QString cnf = opensslConfig(QStringLiteral("Root"), lov, n);
        QVERIFY(cnf.contains(QLatin1String("nameConstraints = critical,permitted;DNS:lovense.club")));
        QVERIFY(cnf.contains(QLatin1String("pathlen:0")));
        QVERIFY(cnf.contains(QLatin1String("DNS:192-168-1-5.lovense.club")));
    }

    void otherAppsNeedNone()
    {
        AppRecord a;
        a.id = QStringLiteral("notepad");
        QVERIFY(!matchRecipe(a.prefix(), loadRecipes()).found);
        QVERIFY(prepareLocalCert(a));
        QVERIFY(localRootFile(a.id).isEmpty());
    }

    void lovenseFiles()
    {
        const AppRecord a = lovense();
        const RecipeMatch match = matchRecipe(a.prefix(), loadRecipes());
        QVERIFY(match.found);
        const QString target = match.userDir + u'/' + match.recipe.dir;
        QVERIFY(target.endsWith(QLatin1String("/users/me/AppData/Roaming/Lovense/LocalHttps")));
        QString e;
        QVERIFY2(prepareLocalCert(a, &e), qPrintable(e));
        QVERIFY(!localRootFile(a.id).isEmpty());
        QCOMPARE(localRootRecipe(a.id), QStringLiteral("Lovense Connect"));
        // The app's files; the root key stays with uQexec, the server key only in the PFX.
        for (const char *f : {"root-ca.cer", "connect-server.cer", "connect-server.pfx", "connect-server.passphrase", "connect-server.json"})
            QVERIFY2(QFile::exists(target + u'/' + QLatin1String(f)), f);
        QVERIFY(!QDir(target).entryList().join(u' ').contains(QLatin1String(".key")));
        QVERIFY(QFile::exists(certDir(a.id) + QStringLiteral("/root.key")));
        QCOMPARE(QFile::permissions(target + QStringLiteral("/connect-server.pfx")) & 0x0077, QFileDevice::Permissions());
        const QJsonObject m = json(target + QStringLiteral("/connect-server.json"));
        QCOMPARE(m.value(QLatin1String("version")).toInt(), 5);
        QCOMPARE(m.value(QLatin1String("subject")).toString(), QStringLiteral("Lovense_Internal_Root_CA"));
        // The thumbprints the app compares: SHA-1 of each file as it is (DER).
        auto sha1 = [](const QString &path) {
            QFile f(path);
            if (!f.open(QIODevice::ReadOnly))
                return QString();
            return QString::fromLatin1(QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha1).toHex()).toUpper();
        };
        QCOMPARE(m.value(QLatin1String("thumbprint")).toString(), sha1(target + QStringLiteral("/root-ca.cer")));
        QCOMPARE(m.value(QLatin1String("serverThumbprint")).toString(), sha1(target + QStringLiteral("/connect-server.cer")));

        // The PFX opens with the passphrase, and its certificate is good for the app's name only.
        QFile pf(target + QStringLiteral("/connect-server.passphrase"));
        QVERIFY(pf.open(QIODevice::ReadOnly));
        const QString pass = QString::fromLatin1(pf.readAll()).trimmed();
        QCOMPARE(pass.size(), 64);
        int code = 0;
        const QString leaf = m_dir.path() + QStringLiteral("/leaf.pem");
        run({QStringLiteral("pkcs12"), QStringLiteral("-in"), target + QStringLiteral("/connect-server.pfx"), QStringLiteral("-nokeys"),
             QStringLiteral("-clcerts"), QStringLiteral("-passin"), QStringLiteral("pass:") + pass, QStringLiteral("-out"), leaf}, &code);
        QCOMPARE(code, 0);
        const QString root = certDir(a.id) + QStringLiteral("/root.crt");
        const QString ok = run({QStringLiteral("verify"), QStringLiteral("-CAfile"), root, QStringLiteral("-verify_hostname"),
                                QStringLiteral("127-0-0-1.lovense.club"), leaf}, &code);
        QVERIFY2(code == 0, qPrintable(ok));
        run({QStringLiteral("verify"), QStringLiteral("-CAfile"), root, QStringLiteral("-verify_hostname"), QStringLiteral("example.com"), leaf}, &code);
        QVERIFY(code != 0);

        // The root can't vouch for any other site, even if someone got its key.
        const QString cnf = m_dir.path() + QStringLiteral("/evil.cnf"), evil = m_dir.path() + QStringLiteral("/evil.pem");
        QFile c(cnf);
        QVERIFY(c.open(QIODevice::WriteOnly));
        c.write("[e]\nsubjectAltName = DNS:bank.example.com\n");
        c.close();
        run({QStringLiteral("req"), QStringLiteral("-x509"), QStringLiteral("-newkey"), QStringLiteral("ec"), QStringLiteral("-pkeyopt"),
             QStringLiteral("ec_paramgen_curve:P-256"), QStringLiteral("-nodes"), QStringLiteral("-subj"), QStringLiteral("/CN=bank.example.com"),
             QStringLiteral("-CA"), root, QStringLiteral("-CAkey"), certDir(a.id) + QStringLiteral("/root.key"),
             QStringLiteral("-keyout"), m_dir.path() + QStringLiteral("/evil.key"), QStringLiteral("-out"), evil,
             QStringLiteral("-config"), cnf, QStringLiteral("-extensions"), QStringLiteral("e")}, &code);
        QCOMPARE(code, 0);
        const QString refused = run({QStringLiteral("verify"), QStringLiteral("-CAfile"), root, evil}, &code);
        QVERIFY2(code != 0, qPrintable(refused));

        // A second launch keeps the same certificate; a deleted file brings a new server one.
        const QString serverThumb = m.value(QLatin1String("serverThumbprint")).toString();
        QVERIFY(prepareLocalCert(a));
        QCOMPARE(json(target + QStringLiteral("/connect-server.json")).value(QLatin1String("serverThumbprint")).toString(), serverThumb);
        QFile::remove(target + QStringLiteral("/connect-server.pfx"));
        QVERIFY(prepareLocalCert(a));
        const QJsonObject m2 = json(target + QStringLiteral("/connect-server.json"));
        QVERIFY(m2.value(QLatin1String("serverThumbprint")).toString() != serverThumb);
        QCOMPARE(m2.value(QLatin1String("thumbprint")).toString(), m.value(QLatin1String("thumbprint")).toString()); // same root
    }
};

QTEST_GUILESS_MAIN(TstLocalCert)
#include "tst_localcert.moc"
