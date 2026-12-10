// Local HTTPS certificates that Windows apps make with Windows-only tools, made by uQexec from a
// recipe (certrecipe.h) before each launch.
//
// Lovense Connect, the first recipe, serves https://127-0-0-1.lovense.club:30010 so web pages
// and OBS browser sources can reach it. On Windows it makes its own root with PowerShell's
// New-SelfSignedCertificate, which Wine doesn't have, and closes with "Unable to prepare the
// local HTTPS certificate". It first looks for the files of an earlier run, though, and uses
// them when they load: those are what a recipe describes. Every recipe gets the same locks:
//
//   - the root may only vouch for the recipe's domains and loopback/private IPs (name
//     constraints), pathlen 0, so even when trusted it can't stand in for any other site;
//   - its private key stays in dataRoot()/certs/<id>/, outside the sandbox (masked even when the
//     app has the whole home); the app gets its server certificate and key only;
//   - the server certificate (serverAuth, 365 days) is renewed 30 days before it ends, when the
//     machine's private addresses change, or when a file was changed or removed. The root
//     lasts ten years so trust stays.
//
// Nothing on Linux trusts the root until you ask (certstore.h).
#pragma once

#include "apprecord.h"

#include <QString>

namespace uqexec {

/// dataRoot()/certs: every app's root key, never seen by any sandbox.
QString certsRoot();
QString certDir(const QString &id);

/// Make or renew the app's files. Does nothing for an app no recipe matches. False with `error`
/// set when openssl fails (the launch goes on; the app shows its own error).
bool prepareLocalCert(const AppRecord &app, QString *error = nullptr);

/// The root's name, "uQexec local HTTPS (<id>)".
QString certRootName(const QString &id);
/// dataRoot()/certs/<id>/root.crt when uQexec made one for the app, else "".
QString localRootFile(const QString &id);
/// The recipe's name the app's root was made for ("Lovense Connect"), or "".
QString localRootRecipe(const QString &id);

/// Upper-case SHA-1 of a certificate, DER or PEM: the thumbprint Windows shows.
QString certThumbprint(const QByteArray &derOrPem);

} // namespace uqexec
