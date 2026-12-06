// Icons for menu entries, taken from the Windows program (or the .ico its shortcut names) with
// icoutils (wrestool, icotool) and installed into the user's hicolor theme.
#pragma once

#include <QString>
#include <QStringList>

namespace uqexec {

/// Extracts icon `index` (0 = the first; a negative number is a resource id, as shortcuts write
/// them) from `source` (.exe, .dll or .ico) and installs every size it has as
/// <iconsDir>/<N>x<N>/apps/<name>.png. Returns false when there was no icon to take.
bool installIcon(const QString &source, int index, const QString &name, QString *error = nullptr);
/// Removes <name>.png from every size folder.
void removeIcon(const QString &name);

/// From icotool's file names ("x_3_48x48x32.png"), the best file for each size: the most
/// colours wins. Sizes come back as "48" -> file.
QList<QPair<int, QString>> pickSizes(const QStringList &pngNames);

} // namespace uqexec
