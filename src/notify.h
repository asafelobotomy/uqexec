// A desktop notification from uQexec, sent with gdbus (glib2, a dependency) so the CLI needs no
// D-Bus module of its own. Fire and forget: no notification daemon, no notification.
#pragma once

#include <QString>

namespace uqexec {

void notify(const QString &summary, const QString &body);

} // namespace uqexec
