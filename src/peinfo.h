// What a Windows program says about itself: its name (from the version resource) and whether
// it is an installer, so opening it can offer the right thing first.
#pragma once

#include <QByteArray>
#include <QString>

namespace uqexec {

struct ExeInfo {
    bool isWindows = false;   // a PE program ("MZ" ... "PE\0\0") or an .msi
    bool isMsi = false;
    bool installer = false;   // looks like an installer (name, description or known maker)
    QString productName;      // "7-Zip", or ""
    QString description;      // "7-Zip Installer", or ""
    /// The best display name: product, else description, else the file name without .exe and
    /// without "setup", version and architecture tails.
    QString displayName;
};

/// Reads at most the first 16 MiB of the file.
ExeInfo inspectExe(const QString &path);
/// The same from bytes already read and the file's name (tests).
ExeInfo inspectBytes(const QByteArray &head, const QString &fileName);
/// A version-resource string ("ProductName") from the bytes, or "".
QString versionString(const QByteArray &data, const QString &key);

} // namespace uqexec
