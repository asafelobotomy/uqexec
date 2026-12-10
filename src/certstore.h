// Which certificates a Windows app could ask Linux to trust, and trusting them.
//
// Two kinds:
//   - the root uQexec made for the app from a recipe (localcert.h): limited to the recipe's
//     domains and local addresses;
//   - roots the app added to its own Windows trust list (Root, for the user or the machine, in
//     its prefix's registry), as installers of local servers and proxies do. Wine copies Linux's
//     own trusted roots into a prefix the first time a program opens that store, and adds a few
//     Microsoft roots of its own: those don't count, nor do roots the prefix held before the
//     app's installer ran (`known-roots.json`).
//
// Inside the sandbox an app's roots only change what that app trusts. Trusting one on Linux
// (`pkexec trust anchor`) is your choice per root: uQexec shows which names it can vouch for, and
// a root with no name constraints (it could vouch for any website) is marked broad.
#pragma once

#include "apprecord.h"

#include <QByteArray>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

namespace uqexec {

struct CertEntry {
    QString thumbprint;   // upper-case SHA-1
    QString name;         // the subject's CN (or the whole subject)
    QString source;       // "uqexec" (a recipe's root) or "app" (the app added it)
    QString recipe;       // the recipe's name, for "uqexec"
    QStringList permitted; // name constraints: "DNS:lovense.club", "IP:127.0.0.0/255.0.0.0"
    bool broad = true;    // no DNS name constraint: it could vouch for any website
    bool trusted = false; // in the system trust store
    QByteArray der;
};

/// Roots in a prefix's Root stores (user.reg and system.reg), as DER, by thumbprint.
QMap<QString, QByteArray> wineRoots(const QString &prefix);
/// Thumbprints of the roots Linux trusts ($UQEXEC_CA_BUNDLE or /etc/ssl/certs/ca-certificates.crt).
QSet<QString> hostTrusted();
/// Remember these roots (thumbprints) as the prefix's own, so only later ones count as the app's.
void writeKnownRoots(const AppRecord &app, const QStringList &thumbprints);

/// Subject CN and name constraints of a DER certificate (through openssl).
void describeCert(CertEntry *e);
/// The app's certificates that Linux could trust, recipe root first.
QList<CertEntry> appCerts(const AppRecord &app);
/// Trust one (by thumbprint, or the recipe root when empty) on Linux, or stop.
bool setCertTrusted(const AppRecord &app, const QString &thumbprint, bool on, QString *error = nullptr);
/// Roots the app added since uQexec last told you about them; remembers them as told.
QList<CertEntry> newAppRoots(const AppRecord &app);
/// newAppRoots, as a desktop notification ("Lovense Connect added a certificate").
void noticeNewRoots(const AppRecord &app);

} // namespace uqexec
