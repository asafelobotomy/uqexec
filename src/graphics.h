// How a program is drawn: on which graphics card, with a frame rate display (MangoHud), and
// upscaled (gamescope). Each app has its own choice (AppRecord::graphics).
#pragma once

#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QSize>

#include <functional>

namespace uqexec {

struct AppRecord;
struct Command;

struct Graphics {
    QString card = QStringLiteral("auto");   // "auto", "builtin" or "discrete"
    bool overlay = false;                    // MangoHud
    QString upscale = QStringLiteral("off"); // "off", "fsr" or "nis"
    int render = 67;                         // percent of the screen the program draws, before upscaling

    QJsonObject toJson() const;
    static Graphics fromJson(const QJsonObject &o);
    /// Sets one of card, overlay (on, off), upscale and render; false when it can't be that.
    bool set(const QString &key, const QString &value);
};

/// A graphics card, from /sys/class/drm.
struct Card {
    QString vendor; // "10de"
    QString device; // "1c20"
    bool nvidiaDriver = false; // NVIDIA's own driver, which is steered its own way
    bool builtin = false;      // part of the processor; at most one card is

    QString name() const; // "NVIDIA", "AMD", "Intel" or "Graphics card"
};

/// What the choice is made from. `current()` reads the real machine.
struct GraphicsHost {
    QList<Card> cards;
    QSize screen{1920, 1080};
    std::function<bool(const QString &)> has; // is this program installed?
    QString mesaEgl; // libglvnd's file for Mesa's EGL; "" when not there

    static GraphicsHost current();
};

/// The cards under `drm` (/sys/class/drm). `builtin` is only set where there are several.
QList<Card> readCards(const QString &drm);
/// The size of the largest screen that is on, from the same folder; 1920x1080 when unknown.
QSize screenSize(const QString &drm);
/// The card `choice` means for a program: -1 to leave it to the system. "auto" puts games on the
/// separate card.
int pickCard(const QList<Card> &cards, const QString &choice, bool game);
/// The environment that shows a program only cards[n].
QMap<QString, QString> cardEnv(const QList<Card> &cards, int n);

/// Makes `cmd` (which starts a program of `app`) follow the app's choice.
void applyGraphics(const AppRecord &app, const GraphicsHost &host, Command &cmd);

} // namespace uqexec
