// Where uQexec keeps things. Every Windows app has one folder:
//
//   $XDG_DATA_HOME/uqexec/apps/<id>/
//       app.json     the record (name, runner, menu entries, permissions)
//       prefix/      the Wine prefix (its C: drive)
//       home/        the app's own home folder, seen as $HOME inside its sandbox
//       tmp/         its /tmp (Wine's server socket lives here, so launches share it)
//       logs/        the last run's output
//
// Menu entries go to $XDG_DATA_HOME/applications/uqexec-<id>-<n>.desktop and their icons to
// $XDG_DATA_HOME/icons/hicolor/<size>/apps/uqexec-<id>-<n>.png. $UQEXEC_DATA_HOME replaces
// $XDG_DATA_HOME for all of it (tests).
#pragma once

#include <QString>
#include <QStringList>

namespace uqexec {

/// $UQEXEC_DATA_HOME, else $XDG_DATA_HOME (absolute only), else ~/.local/share.
QString dataHome();
/// dataHome()/uqexec
QString dataRoot();
QString appsDir();
QString appDir(const QString &id);
QString prefixDir(const QString &id);
QString applicationsDir();
QString iconsDir();
/// $UQEXEC_CONFIG, else $XDG_CONFIG_HOME/uqexec/config.json (~/.config/... by default).
QString configPath();

/// "C:\Program Files\App\app.exe" -> <prefix>/drive_c/Program Files/App/app.exe, matching each
/// part without regard to case where the disk already has it (Windows paths are case-blind).
/// A path that is already a Unix path is returned as it is; an unknown drive gives "".
QString windowsToUnix(const QString &prefix, const QString &winPath);
/// The reverse for paths inside <prefix>/drive_c; anything else becomes Z:\ + the path, as Wine
/// maps the whole file system there.
QString unixToWindows(const QString &prefix, const QString &unixPath);

/// A lower-case id from a name: letters, digits and single dashes ("7-Zip 24.09" -> "7-zip-24-09").
QString slugify(const QString &name);

/// Is `path` inside `dir` (after cleaning both)? `dir` itself counts.
bool isInside(const QString &path, const QString &dir);

} // namespace uqexec
