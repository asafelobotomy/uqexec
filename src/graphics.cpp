#include "graphics.h"
#include "apprecord.h"
#include "sandbox.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <algorithm>

namespace uqexec {

namespace {
const QLatin1String kNvidia("10de"), kAmd("1002"), kIntel("8086");

QString readLine(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.readLine(256)).trimmed() : QString();
}

QString pciId(const QString &path)
{
    static const QRegularExpression hex(QStringLiteral("^0x([0-9a-f]{4})$"));
    return hex.match(readLine(path).toLower()).captured(1);
}

QString ids(const Card &c) { return c.vendor + u':' + c.device; }
} // namespace

QJsonObject Graphics::toJson() const
{
    return {{QStringLiteral("card"), card}, {QStringLiteral("overlay"), overlay},
            {QStringLiteral("upscale"), upscale}, {QStringLiteral("render"), render}};
}

Graphics Graphics::fromJson(const QJsonObject &o)
{
    Graphics g; // what can't be read stays at its default
    g.set(QStringLiteral("card"), o.value(QLatin1String("card")).toString());
    g.overlay = o.value(QLatin1String("overlay")).toBool();
    g.set(QStringLiteral("upscale"), o.value(QLatin1String("upscale")).toString());
    g.set(QStringLiteral("render"), QString::number(o.value(QLatin1String("render")).toInt()));
    return g;
}

bool Graphics::set(const QString &key, const QString &value)
{
    const auto one = [&value](std::initializer_list<const char *> all) {
        return std::any_of(all.begin(), all.end(), [&value](const char *x) { return value == QLatin1String(x); });
    };
    if (key == QLatin1String("card") && one({"auto", "builtin", "discrete"}))
        card = value;
    else if (key == QLatin1String("overlay") && one({"on", "off"}))
        overlay = value == QLatin1String("on");
    else if (key == QLatin1String("upscale") && one({"off", "fsr", "nis"}))
        upscale = value;
    else if (key == QLatin1String("render") && one({"77", "67", "59", "50"}))
        render = value.toInt();
    else
        return false;
    return true;
}

QString Card::name() const
{
    return vendor == kNvidia ? QStringLiteral("NVIDIA") : vendor == kAmd ? QStringLiteral("AMD")
        : vendor == kIntel ? QStringLiteral("Intel") : QStringLiteral("Graphics card");
}

QList<Card> readCards(const QString &drm)
{
    QList<Card> out;
    int builtin = -1;
    static const QRegularExpression whole(QStringLiteral("^card[0-9]+$")); // not card0-eDP-1
    for (const QString &d : QDir(drm).entryList({QStringLiteral("card*")}, QDir::Dirs, QDir::Name)) {
        const QString dev = drm + u'/' + d + QStringLiteral("/device");
        Card c;
        c.vendor = pciId(dev + QStringLiteral("/vendor"));
        c.device = pciId(dev + QStringLiteral("/device"));
        if (!whole.match(d).hasMatch() || c.vendor.isEmpty() || c.device.isEmpty())
            continue;
        c.nvidiaDriver = QFileInfo(QFileInfo(dev + QStringLiteral("/driver")).symLinkTarget()).fileName() == QLatin1String("nvidia");
        // Intel's own graphics sit on the processor's bus. Otherwise it is the card the computer
        // starts on, which on a laptop is the built-in one.
        const bool intel = c.vendor == kIntel
            && QFileInfo(dev).symLinkTarget().contains(QLatin1String("0000:00:"));
        if (intel || (builtin < 0 && c.vendor != kNvidia && readLine(dev + QStringLiteral("/boot_vga")) == QLatin1String("1")))
            builtin = int(out.size());
        out.append(c);
    }
    if (out.size() > 1 && builtin >= 0)
        out[builtin].builtin = true;
    return out;
}

QSize screenSize(const QString &drm)
{
    QSize best;
    static const QRegularExpression mode(QStringLiteral("^([0-9]{3,5})x([0-9]{3,5})"));
    for (const QString &d : QDir(drm).entryList({QStringLiteral("card*-*")}, QDir::Dirs, QDir::Name)) {
        const QString out = drm + u'/' + d;
        if (readLine(out + QStringLiteral("/enabled")) != QLatin1String("enabled"))
            continue;
        const auto m = mode.match(readLine(out + QStringLiteral("/modes"))); // its own mode is first
        const QSize s(m.captured(1).toInt(), m.captured(2).toInt());
        if (m.hasMatch() && s.width() * s.height() > best.width() * best.height())
            best = s;
    }
    return best.isEmpty() ? QSize(1920, 1080) : best;
}

int pickCard(const QList<Card> &cards, const QString &choice, bool game)
{
    if (choice == QLatin1String("auto") && !game)
        return -1;
    const bool wantBuiltin = choice == QLatin1String("builtin");
    int found = -1;
    bool any = false;
    for (int i = 0; i < cards.size(); ++i) {
        any = any || cards.at(i).builtin;
        if (cards.at(i).builtin == wantBuiltin && (found < 0 || (!wantBuiltin && cards.at(i).nvidiaDriver)))
            found = i;
    }
    return any ? found : -1; // one card, or no telling them apart: nothing to choose
}

QMap<QString, QString> cardEnv(const QList<Card> &cards, int n)
{
    QMap<QString, QString> env;
    if (n < 0 || n >= cards.size())
        return env;
    const Card &c = cards.at(n);
    const bool nvidiaHere = std::any_of(cards.begin(), cards.end(), [](const Card &x) { return x.nvidiaDriver; });
    if (nvidiaHere) {
        // The first one loads NVIDIA's Vulkan layer, which then hides the other cards or its own.
        env.insert(QStringLiteral("__NV_PRIME_RENDER_OFFLOAD"), QStringLiteral("1"));
        env.insert(QStringLiteral("__VK_LAYER_NV_optimus"),
                   c.nvidiaDriver ? QStringLiteral("NVIDIA_only") : QStringLiteral("non_NVIDIA_only"));
        env.insert(QStringLiteral("__GLX_VENDOR_LIBRARY_NAME"), c.nvidiaDriver ? QStringLiteral("nvidia") : QStringLiteral("mesa"));
    }
    if (!c.nvidiaDriver) // Mesa: this card, and "!" shows a Vulkan program no other
        env.insert(QStringLiteral("DRI_PRIME"), ids(c) + u'!');
    return env;
}

GraphicsHost GraphicsHost::current()
{
    const QString drm = QStringLiteral("/sys/class/drm");
    const QString egl = QStringLiteral("/usr/share/glvnd/egl_vendor.d/50_mesa.json");
    return {readCards(drm), screenSize(drm),
            [](const QString &p) { return !QStandardPaths::findExecutable(p).isEmpty(); },
            QFileInfo::exists(egl) ? egl : QString()};
}

void applyGraphics(const AppRecord &app, const GraphicsHost &host, Command &cmd)
{
    if (!app.perms.gpu)
        return;
    const Graphics &g = app.graphics;
    QMap<QString, QString> card = cardEnv(host.cards, pickCard(host.cards, g.card, cmd.game));
    // Wine draws OpenGL through EGL, where NVIDIA's comes first; keep it off a Mesa card. Proton
    // runs in a system of its own, where this path is another file.
    if (card.value(QStringLiteral("__GLX_VENDOR_LIBRARY_NAME")) == QLatin1String("mesa") && !host.mesaEgl.isEmpty()
        && app.runner != QLatin1String("proton"))
        card.insert(QStringLiteral("__EGL_VENDOR_LIBRARY_FILENAMES"), host.mesaEgl);
    const auto usable = [&](const char *program, const char *what) {
        if (host.has(QLatin1String(program)))
            return true;
        qWarning("[UQEXEC-015] %s runs without %s: %s isn't installed", qPrintable(app.id), what, program);
        return false;
    };
    const bool overlay = g.overlay && usable("mangohud", "the frame rate display");
    const bool scale = g.upscale != QLatin1String("off") && app.perms.display && usable("gamescope", "upscaling");
    if (!scale) {
        cmd.env.insert(card);
        if (overlay && app.runner == QLatin1String("proton"))
            cmd.env.insert(QStringLiteral("MANGOHUD"), QStringLiteral("1")); // a Vulkan layer; Proton draws with Vulkan
        else if (overlay)
            cmd.argv.prepend(QStringLiteral("mangohud")); // plain Wine draws with OpenGL, which needs the wrapper
        return;
    }
    // gamescope is a small desktop of its own with one program in it, on an X server of its own.
    cmd.env.remove(QStringLiteral("DISPLAY"));
    cmd.env.remove(QStringLiteral("PROTON_ENABLE_WAYLAND"));
    const auto part = [&g](int full) { return QString::number((full * g.render / 100) & ~1); };
    QStringList a{QStringLiteral("gamescope"), QStringLiteral("-f"),
                  QStringLiteral("-W"), QString::number(host.screen.width()), QStringLiteral("-H"), QString::number(host.screen.height()),
                  QStringLiteral("-w"), part(host.screen.width()), QStringLiteral("-h"), part(host.screen.height()),
                  QStringLiteral("-F"), g.upscale};
    // It scales on the card that draws the desktop, whichever the program uses: its picture then
    // needs no trip between cards, and NVIDIA's driver has open crash reports with its filters.
    if (const int b = pickCard(host.cards, QStringLiteral("builtin"), false); b >= 0)
        a << QStringLiteral("--prefer-vk-device") << ids(host.cards.at(b));
    if (overlay)
        a << QStringLiteral("--mangoapp"); // MangoHud's own way into gamescope
    a << QStringLiteral("--");
    if (!card.isEmpty()) {
        a << QStringLiteral("env"); // for the program alone
        for (auto it = card.cbegin(); it != card.cend(); ++it)
            a << it.key() + u'=' + it.value();
    }
    cmd.argv = a + cmd.argv;
}

} // namespace uqexec
