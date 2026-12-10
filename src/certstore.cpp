#include "certstore.h"
#include "localcert.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>

namespace uqexec {

namespace {
QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QStringList readList(const QString &path)
{
    QStringList out;
    for (const QJsonValue &v : QJsonDocument::fromJson(readAll(path)).array())
        out.append(v.toString());
    return out;
}

bool writeList(const QString &path, const QStringList &list)
{
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(QJsonArray::fromStringList(list)).toJson());
    return f.commit();
}

// A serialized certificate store element (crypt32): properties of {id, 1, length, data}; the
// certificate itself is property 32 (CERT_CERT_PROP_ID).
QByteArray certFromBlob(const QByteArray &blob)
{
    auto u32 = [&](qsizetype at) {
        return quint32(uchar(blob[at])) | quint32(uchar(blob[at + 1])) << 8 | quint32(uchar(blob[at + 2])) << 16 |
               quint32(uchar(blob[at + 3])) << 24;
    };
    qsizetype at = 0;
    while (at + 12 <= blob.size()) {
        const quint32 id = u32(at), len = u32(at + 8);
        if (at + 12 + qsizetype(len) > blob.size())
            break;
        if (id == 32)
            return blob.mid(at + 12, len);
        at += 12 + len;
    }
    return QByteArray();
}

// Every [...\SystemCertificates\Root\Certificates\<thumbprint>] "Blob"=hex:... in a .reg file.
void rootsInReg(const QString &file, QMap<QString, QByteArray> *out)
{
    static const QRegularExpression key(
        QStringLiteral("^\\[Software\\\\\\\\Microsoft\\\\\\\\SystemCertificates\\\\\\\\Root\\\\\\\\Certificates\\\\\\\\([0-9A-Fa-f]{40})\\]"));
    const QStringList lines = QString::fromUtf8(readAll(file)).split(u'\n');
    for (qsizetype i = 0; i < lines.size(); ++i) {
        if (!key.match(lines.at(i)).hasMatch())
            continue;
        for (qsizetype j = i + 1; j < lines.size() && !lines.at(j).startsWith(u'['); ++j) {
            if (!lines.at(j).startsWith(QLatin1String("\"Blob\"=hex:")))
                continue;
            QString hex = lines.at(j).mid(11);
            while (hex.endsWith(u'\\') && ++j < lines.size())
                hex = hex.chopped(1) + lines.at(j).trimmed();
            const QByteArray der = certFromBlob(QByteArray::fromHex(hex.remove(u',').toLatin1()));
            if (!der.isEmpty())
                out->insert(certThumbprint(der), der);
            break;
        }
    }
}

// The Microsoft roots Wine's crypt32 adds to every prefix itself (dlls/crypt32/rootstore.c).
const QSet<QString> &wineBuiltinRoots()
{
    static const QSet<QString> s{
        QStringLiteral("A43489159A520F0D93D032CCAF37E7FE20A8B419"), // Microsoft Root Authority
        QStringLiteral("CDD4EEAE6000AC7F40C3802C171E30148030C072"), // Microsoft Root Certificate Authority
        QStringLiteral("3B1EFD3A66EA28B16697394703A72CA340A05BD5"), // ... 2010
        QStringLiteral("8F43288AD272F3103B6FB1428485EA3014C0BCFE"), // ... 2011
        QStringLiteral("7F88CD7223F3C813818C994614A89C99FA3B5247"), // Microsoft Authenticode(tm) Root Authority
    };
    return s;
}

QString knownFile(const QString &id) { return certDir(id) + QStringLiteral("/known-roots.json"); }
QString toldFile(const QString &id) { return certDir(id) + QStringLiteral("/told-roots.json"); }
} // namespace

QMap<QString, QByteArray> wineRoots(const QString &prefix)
{
    QMap<QString, QByteArray> out;
    rootsInReg(prefix + QStringLiteral("/system.reg"), &out);
    rootsInReg(prefix + QStringLiteral("/user.reg"), &out);
    return out;
}

QSet<QString> hostTrusted()
{
    const QByteArray env = qgetenv("UQEXEC_CA_BUNDLE");
    const QByteArray pem = readAll(env.isEmpty() ? QStringLiteral("/etc/ssl/certs/ca-certificates.crt") : QString::fromLocal8Bit(env));
    QSet<QString> out;
    qsizetype at = 0;
    while ((at = pem.indexOf("-----BEGIN CERTIFICATE-----", at)) >= 0) {
        const qsizetype end = pem.indexOf("-----END CERTIFICATE-----", at);
        if (end < 0)
            break;
        out.insert(certThumbprint(pem.mid(at, end - at + 25)));
        at = end;
    }
    return out;
}

void writeKnownRoots(const AppRecord &app, const QStringList &thumbprints)
{
    writeList(knownFile(app.id), thumbprints);
}

void describeCert(CertEntry *e)
{
    QProcess p;
    p.start(QStringLiteral("openssl"), {QStringLiteral("x509"), QStringLiteral("-inform"), QStringLiteral("DER"), QStringLiteral("-noout"),
                                        QStringLiteral("-subject"), QStringLiteral("-nameopt"), QStringLiteral("multiline"),
                                        QStringLiteral("-ext"), QStringLiteral("nameConstraints")});
    p.write(e->der);
    p.closeWriteChannel();
    p.waitForFinished(15000);
    bool inPermitted = false;
    for (const QString &raw : QString::fromUtf8(p.readAllStandardOutput()).split(u'\n')) {
        const QString l = raw.trimmed();
        if (l.startsWith(QLatin1String("commonName")))
            e->name = l.section(u'=', 1).trimmed();
        else if (l.startsWith(QLatin1String("Permitted")))
            inPermitted = true;
        else if (l.startsWith(QLatin1String("Excluded")))
            inPermitted = false;
        else if (inPermitted && (l.startsWith(QLatin1String("DNS:")) || l.startsWith(QLatin1String("IP:"))))
            e->permitted.append(l);
    }
    e->broad = std::none_of(e->permitted.begin(), e->permitted.end(), [](const QString &s) { return s.startsWith(QLatin1String("DNS:")); });
    if (e->name.isEmpty())
        e->name = e->thumbprint;
}

QList<CertEntry> appCerts(const AppRecord &app)
{
    QList<CertEntry> out;
    const QSet<QString> trusted = hostTrusted();
    if (const QString f = localRootFile(app.id); !f.isEmpty()) {
        CertEntry e;
        const QByteArray pem = readAll(f);
        e.thumbprint = certThumbprint(pem);
        e.source = QStringLiteral("uqexec");
        e.recipe = localRootRecipe(app.id);
        QByteArray b64;
        for (const QByteArray &l : pem.split('\n'))
            if (!l.startsWith("-----"))
                b64 += l.trimmed();
        e.der = QByteArray::fromBase64(b64);
        describeCert(&e);
        e.trusted = trusted.contains(e.thumbprint);
        out.append(e);
    }
    // The app's own: not one Linux trusts on its own (Wine copies those in the first time a
    // program opens the Root store), not one of Wine's built-in Microsoft roots, and not one the
    // prefix held before the app's installer ran.
    const QStringList known = readList(knownFile(app.id));
    const QMap<QString, QByteArray> roots = wineRoots(app.prefix());
    for (auto it = roots.begin(); it != roots.end(); ++it) {
        const bool ours = QFileInfo::exists(certDir(app.id) + QStringLiteral("/app-") + it.key() + QStringLiteral(".crt"));
        if (known.contains(it.key()) || wineBuiltinRoots().contains(it.key()) || (trusted.contains(it.key()) && !ours))
            continue;
        CertEntry e;
        e.thumbprint = it.key();
        e.der = it.value();
        e.source = QStringLiteral("app");
        describeCert(&e);
        e.trusted = trusted.contains(e.thumbprint);
        out.append(e);
    }
    return out;
}

bool setCertTrusted(const AppRecord &app, const QString &thumbprint, bool on, QString *error)
{
    const QList<CertEntry> certs = appCerts(app);
    const auto it = std::find_if(certs.begin(), certs.end(), [&](const CertEntry &e) {
        return thumbprint.isEmpty() ? e.source == QLatin1String("uqexec") : e.thumbprint.compare(thumbprint, Qt::CaseInsensitive) == 0;
    });
    if (it == certs.end()) {
        if (error)
            *error = thumbprint.isEmpty() ? QStringLiteral("%1 has no local HTTPS certificate yet (start it once)").arg(app.id)
                                          : QStringLiteral("%1 has no certificate %2").arg(app.id, thumbprint);
        return false;
    }
    // trust anchor --remove takes the same file it stored.
    QString file = localRootFile(app.id);
    if (it->source == QLatin1String("app")) {
        file = certDir(app.id) + QStringLiteral("/app-") + it->thumbprint + QStringLiteral(".crt");
        QSaveFile f(file);
        if (!QDir().mkpath(certDir(app.id)) || !f.open(QIODevice::WriteOnly)) {
            if (error)
                *error = QStringLiteral("can't write %1").arg(file);
            return false;
        }
        f.write("-----BEGIN CERTIFICATE-----\n" + it->der.toBase64() + "\n-----END CERTIFICATE-----\n");
        f.commit();
    }
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(QStringLiteral("pkexec"), {QStringLiteral("trust"), QStringLiteral("anchor"),
                                      on ? QStringLiteral("--store") : QStringLiteral("--remove"), file});
    if (!p.waitForFinished(300000) || p.exitCode() != 0) {
        if (error)
            *error = QStringLiteral("trust anchor failed: %1").arg(QString::fromUtf8(p.readAll()).trimmed());
        return false;
    }
    return true;
}

QList<CertEntry> newAppRoots(const AppRecord &app)
{
    QStringList told = readList(toldFile(app.id));
    QList<CertEntry> fresh;
    for (const CertEntry &e : appCerts(app)) {
        if (e.source == QLatin1String("app") && !e.trusted && !told.contains(e.thumbprint)) {
            fresh.append(e);
            told.append(e.thumbprint);
        }
    }
    if (!fresh.isEmpty())
        writeList(toldFile(app.id), told);
    return fresh;
}

void noticeNewRoots(const AppRecord &app)
{
    const QList<CertEntry> fresh = newAppRoots(app);
    if (fresh.isEmpty())
        return;
    QStringList names;
    for (const CertEntry &e : fresh)
        names.append(e.name);
    const bool broad = std::any_of(fresh.begin(), fresh.end(), [](const CertEntry &e) { return e.broad; });
    const QString body = QStringLiteral("%1 trusts %2 inside its sandbox. Linux apps don't; open %1 in uQexec to choose.%3")
                             .arg(app.name, names.join(QStringLiteral(", ")),
                                  broad ? QStringLiteral(" It could vouch for any website.") : QString());
    qInfo("uqexec: %s added certificates: %s", qPrintable(app.id), qPrintable(names.join(QStringLiteral(", "))));
    // gdbus (glib2, a dependency) so the CLI needs no D-Bus module of its own. Its arguments are
    // GVariant text: strings go quoted.
    auto gv = [](QString t) { return u'\'' + t.replace(u'\\', QStringLiteral("\\\\")).replace(u'\'', QStringLiteral("\\'")) + u'\''; };
    QProcess::startDetached(QStringLiteral("gdbus"), {
        QStringLiteral("call"), QStringLiteral("--session"), QStringLiteral("--dest"), QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("--object-path"), QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("--method"), QStringLiteral("org.freedesktop.Notifications.Notify"), gv(QStringLiteral("uQexec")), QStringLiteral("0"),
        gv(QStringLiteral("io.github.asafelobotomy.uqexec")), gv(QStringLiteral("%1 added a certificate").arg(app.name)), gv(body),
        QStringLiteral("@as []"), QStringLiteral("@a{sv} {}"), QStringLiteral("-1")});
}

} // namespace uqexec
