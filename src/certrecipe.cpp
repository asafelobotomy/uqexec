#include "certrecipe.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <QRegularExpression>
#include <QStandardPaths>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>

namespace uqexec {

static const QStringList kFileKinds = {QStringLiteral("root.der"), QStringLiteral("root.pem"), QStringLiteral("leaf.der"),
                                       QStringLiteral("leaf.pem"), QStringLiteral("leaf.key.pem"), QStringLiteral("leaf.pfx"),
                                       QStringLiteral("passphrase")};

static QStringList strings(const QJsonValue &v)
{
    QStringList out;
    for (const QJsonValue &x : v.toArray())
        out.append(x.toString().trimmed().toLower());
    return out;
}

CertRecipe CertRecipe::fromJson(const QJsonObject &o, const QString &file)
{
    CertRecipe r;
    r.file = file;
    r.name = o.value(QLatin1String("name")).toString();
    r.detect = o.value(QLatin1String("detect")).toString();
    r.dir = o.value(QLatin1String("dir")).toString();
    r.domains = strings(o.value(QLatin1String("domains")));
    r.hostnames = strings(o.value(QLatin1String("hostnames")));
    r.lan = o.value(QLatin1String("lan")).toBool();
    r.lanHostname = o.value(QLatin1String("lanHostname")).toString().toLower();
    r.leafSubject = o.value(QLatin1String("leafSubject")).toString(QStringLiteral("localhost"));
    r.files = o.value(QLatin1String("files")).toObject();
    return r;
}

static bool insideDomains(const QString &host, const QStringList &domains)
{
    for (const QString &d : domains)
        if (host == d || host.endsWith(u'.' + d))
            return true;
    return false;
}

QString CertRecipe::problem() const
{
    static const QRegularExpression label(QStringLiteral("^[a-z0-9]([a-z0-9-]*[a-z0-9])?$"));
    auto relative = [](const QString &p) {
        return !p.isEmpty() && !p.startsWith(u'/') && !p.split(u'/').contains(QStringLiteral(".."));
    };
    if (name.isEmpty() || !relative(detect) || !relative(dir))
        return QStringLiteral("needs a name, and detect and dir inside the Windows user folder");
    if (domains.isEmpty())
        return QStringLiteral("names no domain, so its root could vouch for any site");
    for (const QString &d : domains) {
        const QStringList labels = d.split(u'.');
        if (labels.size() < 2 || !std::all_of(labels.begin(), labels.end(), [](const QString &l) { return label.match(l).hasMatch(); }))
            return QStringLiteral("domain %1 is too broad or not a name").arg(d);
    }
    if (hostnames.isEmpty())
        return QStringLiteral("names no host");
    for (const QString &h : hostnames)
        if (!insideDomains(h, domains))
            return QStringLiteral("host %1 is outside its domains").arg(h);
    if (lan && (!lanHostname.contains(QLatin1String("{ip}")) || !insideDomains(QString(lanHostname).replace(QLatin1String("{ip}"), QLatin1String("x")), domains)))
        return QStringLiteral("lanHostname must hold {ip} and be inside its domains");
    if (files.isEmpty())
        return QStringLiteral("writes no files");
    for (auto it = files.begin(); it != files.end(); ++it) {
        if (it.key().contains(u'/') || it.key().startsWith(u'.'))
            return QStringLiteral("file %1 must be a plain name").arg(it.key());
        if (!it.value().isObject() && !kFileKinds.contains(it.value().toString()))
            return QStringLiteral("file %1: unknown content %2").arg(it.key(), it.value().toString());
    }
    return QString();
}

QStringList recipeDirs()
{
    const QByteArray env = qgetenv("UQEXEC_CERT_RECIPES");
    if (!env.isEmpty())
        return QString::fromLocal8Bit(env).split(u':', Qt::SkipEmptyParts);
    QStringList dirs = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, QStringLiteral("uqexec/certs"),
                                                 QStandardPaths::LocateDirectory);
    std::reverse(dirs.begin(), dirs.end()); // system first, then the user's own
    dirs.append(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/uqexec/certs"));
    return dirs;
}

QList<CertRecipe> loadRecipes()
{
    QMap<QString, CertRecipe> byName;
    for (const QString &d : recipeDirs()) {
        for (const QFileInfo &fi : QDir(d).entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name)) {
            QFile f(fi.filePath());
            if (!f.open(QIODevice::ReadOnly))
                continue;
            const CertRecipe r = CertRecipe::fromJson(QJsonDocument::fromJson(f.readAll()).object(), fi.filePath());
            if (const QString p = r.problem(); !p.isEmpty()) {
                qWarning("[UQEXEC-011] certificate recipe %s skipped: %s", qPrintable(fi.filePath()), qPrintable(p));
                continue;
            }
            byName.insert(fi.fileName(), r);
        }
    }
    return byName.values();
}

RecipeMatch matchRecipe(const QString &prefix, const QList<CertRecipe> &recipes)
{
    const QDir users(prefix + QStringLiteral("/drive_c/users"));
    for (const QString &u : users.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        for (const CertRecipe &r : recipes) {
            if (QFileInfo::exists(users.filePath(u) + u'/' + r.detect))
                return {r, users.filePath(u), true};
        }
    }
    return {};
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

CertNames certNames(const CertRecipe &r, const QStringList &privateIps)
{
    CertNames n{r.hostnames, {QStringLiteral("127.0.0.1")}};
    if (!r.lan)
        return n;
    QStringList ips = privateIps;
    ips.removeDuplicates();
    ips.sort();
    for (const QString &ip : ips) {
        n.hostnames.append(QString(r.lanHostname).replace(QLatin1String("{ip}"), QString(ip).replace(u'.', u'-')));
        n.ips.append(ip);
    }
    return n;
}

QString opensslConfig(const QString &rootName, const CertRecipe &r, const CertNames &names)
{
    QStringList permitted;
    for (const QString &d : r.domains)
        permitted.append(QStringLiteral("permitted;DNS:") + d);
    permitted.append(QStringLiteral("permitted;IP:127.0.0.0/255.0.0.0"));
    if (r.lan)
        permitted << QStringLiteral("permitted;IP:10.0.0.0/255.0.0.0") << QStringLiteral("permitted;IP:172.16.0.0/255.240.0.0")
                  << QStringLiteral("permitted;IP:192.168.0.0/255.255.0.0");
    QStringList san;
    for (const QString &h : names.hostnames)
        san.append(QStringLiteral("DNS:") + h);
    for (const QString &ip : names.ips)
        san.append(QStringLiteral("IP:") + ip);
    return QStringLiteral(
        "[req]\nprompt = no\ndistinguished_name = dn\n[dn]\nCN = %1\n"
        "[root]\nbasicConstraints = critical,CA:TRUE,pathlen:0\nkeyUsage = critical,keyCertSign,cRLSign\n"
        "subjectKeyIdentifier = hash\nnameConstraints = critical,%2\n"
        "[leaf]\nbasicConstraints = critical,CA:FALSE\nkeyUsage = critical,digitalSignature,keyEncipherment\n"
        "extendedKeyUsage = serverAuth\nsubjectAltName = %3\nsubjectKeyIdentifier = hash\n"
        "authorityKeyIdentifier = keyid,issuer\n").arg(rootName, permitted.join(u','), san.join(u','));
}

static QJsonValue fill(const QJsonValue &v, const QMap<QString, QJsonValue> &values)
{
    if (v.isString()) {
        const QString s = v.toString();
        if (s.startsWith(QLatin1String("${")) && s.endsWith(u'}') && values.contains(s.mid(2, s.size() - 3)))
            return values.value(s.mid(2, s.size() - 3));
        return v;
    }
    if (v.isArray()) {
        QJsonArray a;
        for (const QJsonValue &x : v.toArray())
            a.append(fill(x, values));
        return a;
    }
    if (v.isObject())
        return fillTemplate(v.toObject(), values);
    return v;
}

QJsonObject fillTemplate(const QJsonObject &tmpl, const QMap<QString, QJsonValue> &values)
{
    QJsonObject out;
    for (auto it = tmpl.begin(); it != tmpl.end(); ++it)
        out.insert(it.key(), fill(it.value(), values));
    return out;
}

} // namespace uqexec
