// Local HTTPS certificates that Windows apps make with Windows-only tools.
//
// Lovense Connect serves https://127-0-0-1.lovense.club:30010 (and 192-168-x-x.lovense.club for
// phones) so web pages and OBS browser sources can reach it. On Windows it makes its own root
// with PowerShell's New-SelfSignedCertificate, which Wine doesn't have, and closes with "Unable
// to prepare the local HTTPS certificate". It first looks for the files of an earlier run in
// %APPDATA%\Lovense\LocalHttps, though, and uses them when they load. uQexec makes those files
// before each launch, with openssl, locked down:
//
//   - the root may only vouch for *.lovense.club and loopback/private IPs (name constraints),
//     pathlen 0, so even when trusted it can't stand in for any other site;
//   - its private key stays in dataRoot()/certs/<id>/, outside the sandbox (masked even when the
//     app has the whole home); the app gets its server certificate and key only;
//   - the server certificate (serverAuth, 365 days) is renewed 30 days before it ends, or when
//     the machine's private addresses change. The root lasts ten years so trust stays.
//
// Nothing on Linux trusts the root until you ask (uqexec trust ID on): then it goes to the
// system trust store (p11-kit, which browsers, curl and Flatpak apps such as OBS read).
#pragma once

#include "apprecord.h"

#include <QString>
#include <QStringList>

namespace uqexec {

/// dataRoot()/certs: every app's root key, never seen by any sandbox.
QString certsRoot();
QString certDir(const QString &id);

/// Where Lovense Connect in this prefix wants its files (…/AppData/Roaming/Lovense/LocalHttps),
/// or "" when the prefix has no Lovense Connect that makes its own certificate.
QString lovenseCertTarget(const QString &prefix);

/// The names Lovense Connect asks for: 127-0-0-1.lovense.club plus a-b-c-d.lovense.club for
/// every private IPv4 address (sorted, as the app sorts them), and the addresses themselves.
struct CertNames {
    QStringList hostnames;
    QStringList ips;
};
CertNames lovenseNames(const QStringList &privateIps);
bool isPrivateIpv4(const QString &address);
/// The machine's private IPv4 addresses (10/8, 172.16/12, 192.168/16), sorted, no duplicates.
QStringList privateIpv4Addresses();

/// openssl.cnf for the root ("root" section) and the server certificate ("leaf").
QString opensslConfig(const QString &rootName, const CertNames &names);

/// Make or renew the app's files. Does nothing for an app that needs none. False with
/// `error` set when openssl fails (the launch goes on; the app shows its own error).
bool prepareLocalCert(const AppRecord &app, QString *error = nullptr);

/// The root's name in trust stores, "uQexec local HTTPS (<id>)".
QString certRootName(const QString &id);
/// Has the app a root, and does the system trust it?
bool hasLocalCert(const QString &id);
bool isCertTrusted(const QString &id);
/// Add the root to the system trust store, or take it out (pkexec trust anchor ...).
bool setCertTrusted(const QString &id, bool on, QString *error = nullptr);

} // namespace uqexec
