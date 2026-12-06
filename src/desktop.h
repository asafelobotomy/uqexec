// The app menu entries uQexec writes for a Windows app: one .desktop file per entry, in the
// user's applications folder, named uqexec-<id>-<n>.desktop (see paths.h).
#pragma once

#include "apprecord.h"

namespace uqexec {

/// The text of entry `n`'s desktop file.
QString desktopText(const AppRecord &app, int n);
/// Writes every entry's desktop file and removes ones left from entries that are gone.
bool writeDesktopFiles(const AppRecord &app, QString *error = nullptr);
/// Removes every desktop file of the app (any uqexec-<id>-*.desktop).
void removeDesktopFiles(const QString &id);

/// A freedesktop main category from a Start Menu folder or program name ("Games" -> Game).
QString guessCategory(const QString &hint);

} // namespace uqexec
