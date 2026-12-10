// Certificate recipes: how uQexec makes the local HTTPS certificate a Windows app would make with
// Windows-only tools (PowerShell's New-SelfSignedCertificate, certutil), one JSON file per app.
//
// uQexec ships its recipes in /usr/share/uqexec/certs/; your own go in ~/.config/uqexec/certs/
// ($UQEXEC_CERT_RECIPES, a colon-separated list of folders, replaces both for tests). A recipe:
//
//   name        what the app is called ("Lovense Connect")
//   detect      a file, relative to a Windows user's folder (drive_c/users/<user>/), that only
//               this app has ("AppData/Local/Lovense/Connect/.../machine-certificate.js")
//   dir         where the app looks for its files, relative to the same user folder
//   domains     the only names the root may vouch for, ["lovense.club"]: written into the root
//               as name constraints, so it can't stand in for any other site
//   hostnames   the server certificate's names, each inside one of `domains`
//   lan         true: also every private IPv4 address of the machine (10/8, 172.16/12,
//               192.168/16), and `lanHostname` for each ("{ip}.lovense.club", {ip} = 192-168-1-5)
//   leafSubject the server certificate's CN
//   files       file name -> what goes in it: "root.der", "root.pem", "leaf.der", "leaf.pem",
//               "leaf.key.pem", "leaf.pfx", "passphrase", or a JSON object whose string values
//               "${rootThumbprint}", "${leafThumbprint}" (upper-case SHA-1, as Windows shows),
//               "${hostnames}", "${ips}" (arrays), "${createdAt}", "${expiresAt}" (ISO) are filled in
//
// A recipe that names no domain, a one-label domain ("com"), or a host outside its domains is
// refused: no recipe can make a root that vouches for the whole web.
#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace uqexec {

struct CertRecipe {
    QString file; // where it was read from
    QString name;
    QString detect;
    QString dir;
    QStringList domains;
    QStringList hostnames;
    bool lan = false;
    QString lanHostname;
    QString leafSubject;
    QJsonObject files;

    /// "" when the recipe is safe to use, else why not.
    QString problem() const;
    static CertRecipe fromJson(const QJsonObject &o, const QString &file = QString());
};

/// The folders recipes are read from, in order (later ones win for the same file name).
QStringList recipeDirs();
/// Every valid recipe; broken or unsafe ones are skipped with a warning.
QList<CertRecipe> loadRecipes();

/// The recipe that matches an app's prefix, with the Windows user folder it matched in.
struct RecipeMatch {
    CertRecipe recipe;
    QString userDir; // <prefix>/drive_c/users/<user>
    bool found = false;
};
RecipeMatch matchRecipe(const QString &prefix, const QList<CertRecipe> &recipes);

/// The server certificate's names: hostnames and 127.0.0.1, then per private IP (when lan).
struct CertNames {
    QStringList hostnames;
    QStringList ips;
};
CertNames certNames(const CertRecipe &r, const QStringList &privateIps);
bool isPrivateIpv4(const QString &address);
/// The machine's private IPv4 addresses, sorted, no duplicates.
QStringList privateIpv4Addresses();

/// openssl.cnf: section "root" (name-constrained to the recipe's domains and local IPs) and
/// "leaf" (serverAuth, the names).
QString opensslConfig(const QString &rootName, const CertRecipe &r, const CertNames &names);

/// A recipe's JSON file template with its ${...} values filled in.
QJsonObject fillTemplate(const QJsonObject &tmpl, const QMap<QString, QJsonValue> &values);

} // namespace uqexec
