#include "notify.h"

#include <QProcess>

namespace uqexec {

void notify(const QString &summary, const QString &body)
{
    // gdbus takes GVariant text: strings go quoted.
    auto gv = [](QString t) { return u'\'' + t.replace(u'\\', QStringLiteral("\\\\")).replace(u'\'', QStringLiteral("\\'")) + u'\''; };
    QProcess::startDetached(QStringLiteral("gdbus"), {
        QStringLiteral("call"), QStringLiteral("--session"), QStringLiteral("--dest"), QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("--object-path"), QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("--method"), QStringLiteral("org.freedesktop.Notifications.Notify"), gv(QStringLiteral("uQexec")), QStringLiteral("0"),
        gv(QStringLiteral("io.github.asafelobotomy.uqexec")), gv(summary), gv(body),
        QStringLiteral("@as []"), QStringLiteral("@a{sv} {}"), QStringLiteral("-1")});
}

} // namespace uqexec
