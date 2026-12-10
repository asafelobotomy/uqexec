#include "localcert.h"
#include "certrecipe.h"
#include "paths.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QProcess>
#include <QRandomGenerator>
#include <QSaveFile>

namespace uqexec {

namespace {
const int kLeafDays = 365;
const int kRootDays = 3650;
const qint64 kRenewSecs = 30LL * 24 * 3600;
const QFileDevice::Permissions kOwner = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

bool openssl(const QStringList &args, QString *error)
{
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(QStringLiteral("openssl"), args);
    if (!p.waitForFinished(60000) || p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) {
        if (error)
            *error = QStringLiteral("openssl %1 failed: %2").arg(args.value(0),
                p.error() == QProcess::FailedToStart ? QStringLiteral("not installed") : QString::fromUtf8(p.readAll()).trimmed());
        return false;
    }
    return true;
}

bool writePrivate(const QString &path, const QByteArray &data)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.setPermissions(kOwner);
    f.write(data);
    return f.commit();
}

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QJsonObject readJson(const QString &path) { return QJsonDocument::fromJson(readAll(path)).object(); }

QString sha256(const QByteArray &b) { return QString::fromLatin1(QCryptographicHash::hash(b, QCryptographicHash::Sha256).toHex()); }

QByteArray pemToDer(const QByteArray &pem)
{
    QByteArray b64;
    for (const QByteArray &l : pem.split('\n'))
        if (!l.startsWith("-----"))
            b64 += l.trimmed();
    return QByteArray::fromBase64(b64);
}

bool makeRoot(const QString &dir, const QString &cnf, QString *error)
{
    return openssl({QStringLiteral("req"), QStringLiteral("-x509"), QStringLiteral("-newkey"), QStringLiteral("ec"),
                    QStringLiteral("-pkeyopt"), QStringLiteral("ec_paramgen_curve:P-256"), QStringLiteral("-sha256"),
                    QStringLiteral("-nodes"), QStringLiteral("-days"), QString::number(kRootDays),
                    QStringLiteral("-keyout"), dir + QStringLiteral("/root.key"), QStringLiteral("-out"), dir + QStringLiteral("/root.crt"),
                    QStringLiteral("-config"), cnf, QStringLiteral("-extensions"), QStringLiteral("root")}, error);
}

// A new server certificate and key, signed by the root, in every form a recipe can ask for. The
// key exists only in these bytes; nothing of it stays in the folder.
bool makeLeaf(const QString &dir, const QString &cnf, const QString &subject, QMap<QString, QByteArray> *out, QString *error)
{
    const QString key = dir + QStringLiteral("/leaf.key"), csr = dir + QStringLiteral("/leaf.csr"),
                  crt = dir + QStringLiteral("/leaf.crt"), pfx = dir + QStringLiteral("/leaf.pfx"),
                  root = dir + QStringLiteral("/root.crt");
    QByteArray raw(32, Qt::Uninitialized);
    QRandomGenerator::system()->generate(reinterpret_cast<quint32 *>(raw.data()), reinterpret_cast<quint32 *>(raw.data() + raw.size()));
    const QByteArray pass = raw.toHex(); // 64 hex digits
    qputenv("UQEXEC_CERT_PASS", pass);   // to openssl through its environment, never its arguments
    const bool ok =
        openssl({QStringLiteral("req"), QStringLiteral("-newkey"), QStringLiteral("ec"), QStringLiteral("-pkeyopt"),
                 QStringLiteral("ec_paramgen_curve:P-256"), QStringLiteral("-nodes"), QStringLiteral("-keyout"), key,
                 QStringLiteral("-subj"), QStringLiteral("/CN=") + subject, QStringLiteral("-out"), csr}, error) &&
        openssl({QStringLiteral("x509"), QStringLiteral("-req"), QStringLiteral("-in"), csr, QStringLiteral("-CA"), root,
                 QStringLiteral("-CAkey"), dir + QStringLiteral("/root.key"), QStringLiteral("-set_serial"),
                 QString::number(QRandomGenerator::system()->generate64() >> 2), QStringLiteral("-days"), QString::number(kLeafDays),
                 QStringLiteral("-sha256"), QStringLiteral("-extfile"), cnf, QStringLiteral("-extensions"), QStringLiteral("leaf"),
                 QStringLiteral("-out"), crt}, error) &&
        openssl({QStringLiteral("pkcs12"), QStringLiteral("-export"), QStringLiteral("-inkey"), key, QStringLiteral("-in"), crt,
                 QStringLiteral("-passout"), QStringLiteral("env:UQEXEC_CERT_PASS"), QStringLiteral("-out"), pfx}, error);
    qunsetenv("UQEXEC_CERT_PASS");
    if (ok) {
        const QByteArray rootPem = readAll(root), leafPem = readAll(crt);
        *out = {{QStringLiteral("root.pem"), rootPem}, {QStringLiteral("root.der"), pemToDer(rootPem)},
                {QStringLiteral("leaf.pem"), leafPem}, {QStringLiteral("leaf.der"), pemToDer(leafPem)},
                {QStringLiteral("leaf.key.pem"), readAll(key)}, {QStringLiteral("leaf.pfx"), readAll(pfx)},
                {QStringLiteral("passphrase"), pass + '\n'}};
    }
    for (const QString &f : {key, csr, crt, pfx})
        QFile::remove(f);
    return ok;
}
} // namespace

QString certsRoot() { return dataRoot() + QStringLiteral("/certs"); }
QString certDir(const QString &id) { return certsRoot() + u'/' + id; }
QString certRootName(const QString &id) { return QStringLiteral("uQexec local HTTPS (%1)").arg(id); }

QString localRootFile(const QString &id)
{
    const QString f = certDir(id) + QStringLiteral("/root.crt");
    return QFileInfo::exists(f) ? f : QString();
}

QString localRootRecipe(const QString &id)
{
    return readJson(certDir(id) + QStringLiteral("/state.json")).value(QLatin1String("recipe")).toString();
}

QString certThumbprint(const QByteArray &derOrPem)
{
    const QByteArray der = derOrPem.startsWith("-----BEGIN") ? pemToDer(derOrPem) : derOrPem;
    return der.isEmpty() ? QString() : QString::fromLatin1(QCryptographicHash::hash(der, QCryptographicHash::Sha1).toHex()).toUpper();
}

bool prepareLocalCert(const AppRecord &app, QString *error)
{
    const RecipeMatch m = matchRecipe(app.prefix(), loadRecipes());
    if (!m.found)
        return true;
    const CertRecipe &r = m.recipe;
    const QString dir = certDir(app.id), target = m.userDir + u'/' + r.dir;
    const CertNames names = certNames(r, app.perms.network ? privateIpv4Addresses() : QStringList());
    const QJsonObject state = readJson(dir + QStringLiteral("/state.json"));
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const QString cnf = dir + QStringLiteral("/openssl.cnf");
    if (!QDir().mkpath(dir) || !QDir().mkpath(target) || !QFile::setPermissions(dir, kOwner | QFileDevice::ExeOwner) ||
        !writePrivate(cnf, opensslConfig(certRootName(app.id), r, names).toUtf8())) {
        if (error)
            *error = QStringLiteral("can't write %1").arg(dir);
        return false;
    }
    QFile::setPermissions(target, kOwner | QFileDevice::ExeOwner);
    // A new root when there is none, it nears its end, or the recipe (its domains) changed.
    // (0.1.8 wrote no recipe name: its root was Lovense Connect's, which is still this one.)
    const bool sameRecipe = state.value(QLatin1String("recipe")).isUndefined() ||
                            (state.value(QLatin1String("recipe")).toString() == r.name &&
                            state.value(QLatin1String("domains")).toArray() == QJsonArray::fromStringList(r.domains));
    bool newRoot = false;
    if (!QFileInfo::exists(dir + QStringLiteral("/root.key")) || !sameRecipe ||
        state.value(QLatin1String("rootEnds")).toInteger() - now < kRenewSecs) {
        if (!makeRoot(dir, cnf, error))
            return false;
        newRoot = true;
    }
    // The server certificate stays while it is good and every file is as uQexec wrote it.
    const QJsonObject written = state.value(QLatin1String("files")).toObject();
    bool fresh = !newRoot && state.value(QLatin1String("leafEnds")).toInteger() - now > kRenewSecs &&
                 state.value(QLatin1String("ips")).toArray() == QJsonArray::fromStringList(names.ips) &&
                 written.keys() == r.files.keys();
    for (auto it = written.begin(); fresh && it != written.end(); ++it)
        fresh = sha256(readAll(target + u'/' + it.key())) == it.value().toString();
    if (fresh)
        return true;

    QMap<QString, QByteArray> made;
    if (!makeLeaf(dir, cnf, r.leafSubject, &made, error))
        return false;
    const QString iso = QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzzZ");
    const QDateTime start = QDateTime::currentDateTimeUtc();
    const QMap<QString, QJsonValue> values{
        {QStringLiteral("rootThumbprint"), certThumbprint(made.value(QStringLiteral("root.der")))},
        {QStringLiteral("leafThumbprint"), certThumbprint(made.value(QStringLiteral("leaf.der")))},
        {QStringLiteral("hostnames"), QJsonArray::fromStringList(names.hostnames)},
        {QStringLiteral("ips"), QJsonArray::fromStringList(names.ips)},
        {QStringLiteral("createdAt"), start.toString(iso)},
        {QStringLiteral("expiresAt"), start.addDays(kLeafDays).toString(iso)}};
    QJsonObject hashes;
    for (auto it = r.files.begin(); it != r.files.end(); ++it) {
        const QByteArray data = it.value().isObject()
            ? QJsonDocument(fillTemplate(it.value().toObject(), values)).toJson()
            : made.value(it.value().toString());
        if (!writePrivate(target + u'/' + it.key(), data)) {
            if (error)
                *error = QStringLiteral("can't write %1/%2").arg(target, it.key());
            return false;
        }
        hashes.insert(it.key(), sha256(data));
    }
    const QJsonObject s{{QStringLiteral("recipe"), r.name}, {QStringLiteral("domains"), QJsonArray::fromStringList(r.domains)},
                        {QStringLiteral("rootEnds"), newRoot ? now + kRootDays * 86400LL : state.value(QLatin1String("rootEnds")).toInteger()},
                        {QStringLiteral("leafEnds"), now + kLeafDays * 86400LL},
                        {QStringLiteral("ips"), QJsonArray::fromStringList(names.ips)}, {QStringLiteral("files"), hashes}};
    if (!writePrivate(dir + QStringLiteral("/state.json"), QJsonDocument(s).toJson())) {
        if (error)
            *error = QStringLiteral("can't write %1/state.json").arg(dir);
        return false;
    }
    return true;
}

} // namespace uqexec
