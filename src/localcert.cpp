#include "localcert.h"
#include "paths.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRandomGenerator>
#include <QSaveFile>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>

namespace uqexec {

namespace {
const QString kHost = QStringLiteral("127-0-0-1.lovense.club");
const int kLeafDays = 365;
const int kRootDays = 3650;
const qint64 kRenewSecs = 30LL * 24 * 3600;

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
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    f.write(data);
    return f.commit();
}

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Upper-case SHA-1 of a DER file: Windows' thumbprint, which the app compares.
QString thumbprint(const QString &derPath) // DER or PEM
{
    QByteArray der = readAll(derPath);
    if (der.startsWith("-----BEGIN")) { // PEM: the DER is the base64 between the lines
        const QList<QByteArray> lines = der.split('\n');
        QByteArray b64;
        for (const QByteArray &l : lines)
            if (!l.startsWith("-----"))
                b64 += l.trimmed();
        der = QByteArray::fromBase64(b64);
    }
    return der.isEmpty() ? QString() : QString::fromLatin1(QCryptographicHash::hash(der, QCryptographicHash::Sha1).toHex()).toUpper();
}

QJsonObject readJson(const QString &path)
{
    return QJsonDocument::fromJson(readAll(path)).object();
}
} // namespace

QString certsRoot() { return dataRoot() + QStringLiteral("/certs"); }
QString certDir(const QString &id) { return certsRoot() + u'/' + id; }
QString certRootName(const QString &id) { return QStringLiteral("uQexec local HTTPS (%1)").arg(id); }

QString lovenseCertTarget(const QString &prefix)
{
    const QDir users(prefix + QStringLiteral("/drive_c/users"));
    for (const QString &u : users.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = users.filePath(u) + QStringLiteral("/AppData");
        if (QFileInfo::exists(base + QStringLiteral("/Local/Lovense/Connect/resources/app/dist/cert/machine-certificate.js")))
            return base + QStringLiteral("/Roaming/Lovense/LocalHttps");
    }
    return QString();
}

bool isPrivateIpv4(const QString &address)
{
    const QStringList p = address.split(u'.');
    if (p.size() != 4)
        return false;
    int o[4];
    for (int i = 0; i < 4; ++i) {
        bool ok = false;
        o[i] = p.at(i).toInt(&ok);
        if (!ok || o[i] < 0 || o[i] > 255)
            return false;
    }
    return o[0] == 10 || (o[0] == 172 && o[1] >= 16 && o[1] <= 31) || (o[0] == 192 && o[1] == 168);
}

QStringList privateIpv4Addresses()
{
    QStringList out;
    ifaddrs *list = nullptr;
    if (getifaddrs(&list) != 0)
        return out;
    for (ifaddrs *i = list; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET)
            continue;
        char buf[INET_ADDRSTRLEN];
        const auto *in = reinterpret_cast<const sockaddr_in *>(i->ifa_addr);
        if (inet_ntop(AF_INET, &in->sin_addr, buf, sizeof buf) && isPrivateIpv4(QString::fromLatin1(buf)))
            out.append(QString::fromLatin1(buf));
    }
    freeifaddrs(list);
    out.removeDuplicates();
    out.sort();
    return out;
}

CertNames lovenseNames(const QStringList &privateIps)
{
    QStringList ips = privateIps;
    ips.removeDuplicates();
    ips.sort();
    CertNames n{{kHost}, {QStringLiteral("127.0.0.1")}};
    for (const QString &ip : ips) {
        n.hostnames.append(QString(ip).replace(u'.', u'-') + QStringLiteral(".lovense.club"));
        n.ips.append(ip);
    }
    return n;
}

QString opensslConfig(const QString &rootName, const CertNames &names)
{
    QStringList san;
    for (const QString &h : names.hostnames)
        san.append(QStringLiteral("DNS:") + h);
    for (const QString &ip : names.ips)
        san.append(QStringLiteral("IP:") + ip);
    return QStringLiteral(
        "[req]\nprompt = no\ndistinguished_name = dn\n[dn]\nCN = %1\n"
        "[root]\nbasicConstraints = critical,CA:TRUE,pathlen:0\nkeyUsage = critical,keyCertSign,cRLSign\n"
        "subjectKeyIdentifier = hash\n"
        "nameConstraints = critical,permitted;DNS:lovense.club,permitted;IP:127.0.0.0/255.0.0.0,"
        "permitted;IP:10.0.0.0/255.0.0.0,permitted;IP:172.16.0.0/255.240.0.0,permitted;IP:192.168.0.0/255.255.0.0\n"
        "[leaf]\nbasicConstraints = critical,CA:FALSE\nkeyUsage = critical,digitalSignature,keyEncipherment\n"
        "extendedKeyUsage = serverAuth\nsubjectAltName = %2\nsubjectKeyIdentifier = hash\n"
        "authorityKeyIdentifier = keyid,issuer\n").arg(rootName, san.join(u','));
}

static bool makeRoot(const QString &dir, const QString &cnf, QString *error)
{
    return openssl({QStringLiteral("req"), QStringLiteral("-x509"), QStringLiteral("-newkey"), QStringLiteral("ec"),
                    QStringLiteral("-pkeyopt"), QStringLiteral("ec_paramgen_curve:P-256"), QStringLiteral("-sha256"),
                    QStringLiteral("-nodes"), QStringLiteral("-days"), QString::number(kRootDays),
                    QStringLiteral("-keyout"), dir + QStringLiteral("/root.key"), QStringLiteral("-out"), dir + QStringLiteral("/root.crt"),
                    QStringLiteral("-config"), cnf, QStringLiteral("-extensions"), QStringLiteral("root")}, error);
}

// The server certificate and key, signed by the root, written as the app's own files.
static bool makeLeaf(const QString &dir, const QString &cnf, const QString &target, QString *error)
{
    const QString key = dir + QStringLiteral("/leaf.key"), csr = dir + QStringLiteral("/leaf.csr"), crt = dir + QStringLiteral("/leaf.crt");
    QByteArray raw(32, Qt::Uninitialized);
    QRandomGenerator::system()->generate(reinterpret_cast<quint32 *>(raw.data()), reinterpret_cast<quint32 *>(raw.data() + raw.size()));
    const QByteArray pass = raw.toHex(); // 64 hex digits, as the app makes its own
    qputenv("UQEXEC_CERT_PASS", pass); // to openssl through its environment, never its arguments
    const bool ok =
        openssl({QStringLiteral("req"), QStringLiteral("-newkey"), QStringLiteral("ec"), QStringLiteral("-pkeyopt"),
                 QStringLiteral("ec_paramgen_curve:P-256"), QStringLiteral("-nodes"), QStringLiteral("-keyout"), key,
                 QStringLiteral("-subj"), QStringLiteral("/CN=Lovense_Internal_Local_Server"), QStringLiteral("-out"), csr}, error) &&
        openssl({QStringLiteral("x509"), QStringLiteral("-req"), QStringLiteral("-in"), csr, QStringLiteral("-CA"), dir + QStringLiteral("/root.crt"),
                 QStringLiteral("-CAkey"), dir + QStringLiteral("/root.key"), QStringLiteral("-set_serial"),
                 QString::number(QRandomGenerator::system()->generate64() >> 2), QStringLiteral("-days"), QString::number(kLeafDays),
                 QStringLiteral("-sha256"), QStringLiteral("-extfile"), cnf, QStringLiteral("-extensions"), QStringLiteral("leaf"),
                 QStringLiteral("-out"), crt}, error) &&
        openssl({QStringLiteral("pkcs12"), QStringLiteral("-export"), QStringLiteral("-inkey"), key, QStringLiteral("-in"), crt,
                 QStringLiteral("-passout"), QStringLiteral("env:UQEXEC_CERT_PASS"), QStringLiteral("-out"),
                 target + QStringLiteral("/connect-server.pfx")}, error) &&
        openssl({QStringLiteral("x509"), QStringLiteral("-in"), crt, QStringLiteral("-outform"), QStringLiteral("DER"),
                 QStringLiteral("-out"), target + QStringLiteral("/connect-server.cer")}, error) &&
        openssl({QStringLiteral("x509"), QStringLiteral("-in"), dir + QStringLiteral("/root.crt"), QStringLiteral("-outform"),
                 QStringLiteral("DER"), QStringLiteral("-out"), target + QStringLiteral("/root-ca.cer")}, error);
    qunsetenv("UQEXEC_CERT_PASS");
    QFile::remove(key); // the server key lives only in the PFX
    QFile::remove(csr);
    QFile::setPermissions(target + QStringLiteral("/connect-server.pfx"), QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return ok && writePrivate(target + QStringLiteral("/connect-server.passphrase"), pass + '\n');
}

bool prepareLocalCert(const AppRecord &app, QString *error)
{
    const QString target = lovenseCertTarget(app.prefix());
    if (target.isEmpty())
        return true;
    const QString dir = certDir(app.id);
    const CertNames names = lovenseNames(app.perms.network ? privateIpv4Addresses() : QStringList());
    const QJsonObject state = readJson(dir + QStringLiteral("/state.json"));
    const QJsonObject meta = readJson(target + QStringLiteral("/connect-server.json"));
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const QString cnf = dir + QStringLiteral("/openssl.cnf");
    if (!QDir().mkpath(dir) || !QDir().mkpath(target) || !QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner) ||
        !writePrivate(cnf, opensslConfig(certRootName(app.id), names).toUtf8())) {
        if (error)
            *error = QStringLiteral("can't write %1").arg(dir);
        return false;
    }
    QFile::setPermissions(target, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    bool newRoot = false;
    if (!QFileInfo::exists(dir + QStringLiteral("/root.key")) || state.value(QLatin1String("rootEnds")).toInteger() - now < kRenewSecs) {
        if (!makeRoot(dir, cnf, error))
            return false;
        newRoot = true;
    }
    const QString rootThumb = thumbprint(dir + QStringLiteral("/root.crt"));
    const QJsonArray wanted = QJsonArray::fromStringList(names.ips);
    const bool fresh = !newRoot && state.value(QLatin1String("leafEnds")).toInteger() - now > kRenewSecs &&
                       state.value(QLatin1String("ips")).toArray() == wanted &&
                       meta.value(QLatin1String("thumbprint")).toString() == rootThumb &&
                       meta.value(QLatin1String("serverThumbprint")).toString() == thumbprint(target + QStringLiteral("/connect-server.cer")) &&
                       QFileInfo::exists(target + QStringLiteral("/connect-server.pfx")) &&
                       QFileInfo::exists(target + QStringLiteral("/connect-server.passphrase"));
    if (fresh)
        return true;
    if (!makeLeaf(dir, cnf, target, error))
        return false;
    const QString iso = QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzzZ");
    const QDateTime start = QDateTime::currentDateTimeUtc();
    const QJsonObject m{{QStringLiteral("version"), 5}, {QStringLiteral("hostname"), kHost},
                        {QStringLiteral("hostnames"), QJsonArray::fromStringList(names.hostnames)},
                        {QStringLiteral("ipAddresses"), QJsonArray::fromStringList(names.ips)},
                        {QStringLiteral("subject"), QStringLiteral("Lovense_Internal_Root_CA")}, // the app checks this name
                        {QStringLiteral("thumbprint"), rootThumb},
                        {QStringLiteral("serverThumbprint"), thumbprint(target + QStringLiteral("/connect-server.cer"))},
                        {QStringLiteral("createdAt"), start.toString(iso)},
                        {QStringLiteral("expiresAt"), start.addDays(kLeafDays).toString(iso)},
                        {QStringLiteral("supersedesThumbprint"), QString()}};
    const QJsonObject s{{QStringLiteral("rootEnds"), newRoot ? now + kRootDays * 86400LL : state.value(QLatin1String("rootEnds")).toInteger()},
                        {QStringLiteral("leafEnds"), now + kLeafDays * 86400LL}, {QStringLiteral("ips"), wanted}};
    if (!writePrivate(target + QStringLiteral("/connect-server.json"), QJsonDocument(m).toJson()) ||
        !writePrivate(dir + QStringLiteral("/state.json"), QJsonDocument(s).toJson())) {
        if (error)
            *error = QStringLiteral("can't write the certificate's details");
        return false;
    }
    return true;
}

bool hasLocalCert(const QString &id)
{
    return QFileInfo::exists(certDir(id) + QStringLiteral("/root.crt"));
}

bool isCertTrusted(const QString &id)
{
    QProcess p;
    p.start(QStringLiteral("trust"), {QStringLiteral("list"), QStringLiteral("--filter=ca-anchors")});
    if (!p.waitForFinished(15000))
        return false;
    return QString::fromUtf8(p.readAllStandardOutput()).contains(QStringLiteral("label: ") + certRootName(id));
}

bool setCertTrusted(const QString &id, bool on, QString *error)
{
    if (!hasLocalCert(id)) {
        if (error)
            *error = QStringLiteral("%1 has no local HTTPS certificate yet (start it once)").arg(id);
        return false;
    }
    // trust anchor --remove takes the same file it stored.
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(QStringLiteral("pkexec"), {QStringLiteral("trust"), QStringLiteral("anchor"),
                                      on ? QStringLiteral("--store") : QStringLiteral("--remove"), certDir(id) + QStringLiteral("/root.crt")});
    if (!p.waitForFinished(300000) || p.exitCode() != 0) {
        if (error)
            *error = QStringLiteral("trust anchor failed: %1").arg(QString::fromUtf8(p.readAll()).trimmed());
        return false;
    }
    return true;
}

} // namespace uqexec
