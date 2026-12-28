// Which card a program is drawn on, and how MangoHud and gamescope are put around it.
#include "apprecord.h"
#include "graphics.h"
#include "sandbox.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace uqexec;

class TstGraphics : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    void put(const QString &path, const QByteArray &text)
    {
        QFile f(m_dir.path() + u'/' + path);
        QVERIFY(QDir().mkpath(QFileInfo(f).path()));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(text + '\n');
    }
    // sys/devices/<bus>/... with drm/<card>/device linking to it, as in /sys.
    void addCard(const QString &set, const QString &card, const QString &pci, const QByteArray &vendor,
              const QByteArray &device, const QString &driver, bool boot)
    {
        const QString dev = set + QStringLiteral("/devices/") + pci;
        put(dev + QStringLiteral("/vendor"), "0x" + vendor);
        put(dev + QStringLiteral("/device"), "0x" + device);
        put(dev + QStringLiteral("/boot_vga"), boot ? "1" : "0");
        put(set + QStringLiteral("/drivers/") + driver + QStringLiteral("/x"), "");
        const QString root = m_dir.path() + u'/' + set;
        QVERIFY(QFile::link(root + QStringLiteral("/drivers/") + driver, root + QStringLiteral("/devices/") + pci + QStringLiteral("/driver")));
        QVERIFY(QDir().mkpath(root + QStringLiteral("/drm/") + card));
        QVERIFY(QFile::link(root + QStringLiteral("/devices/") + pci, root + QStringLiteral("/drm/") + card + QStringLiteral("/device")));
    }
    QString drm(const char *set) const { return m_dir.path() + u'/' + QLatin1String(set) + QStringLiteral("/drm"); }

    GraphicsHost laptop() const { return {readCards(drm("laptop")), QSize(1920, 1080), [](const QString &) { return true; }, QStringLiteral("/egl/mesa.json")}; }
    static AppRecord app()
    {
        AppRecord a;
        a.id = QStringLiteral("demo");
        a.perms.gpu = a.perms.display = true;
        return a;
    }
    static Command run(bool game)
    {
        Command c;
        c.argv = QStringList{QStringLiteral("wine"), QStringLiteral("x.exe")};
        c.game = game;
        return c;
    }

private slots:
    void initTestCase()
    {
        addCard(QStringLiteral("laptop"), QStringLiteral("card0"), QStringLiteral("0000:01:00.0"), "10de", "1c20", QStringLiteral("nvidia"), false);
        addCard(QStringLiteral("laptop"), QStringLiteral("card1"), QStringLiteral("0000:00:02.0"), "8086", "3e9b", QStringLiteral("i915"), true);
        addCard(QStringLiteral("amd"), QStringLiteral("card0"), QStringLiteral("0000:03:00.0"), "1002", "73ff", QStringLiteral("amdgpu"), false);
        addCard(QStringLiteral("amd"), QStringLiteral("card1"), QStringLiteral("0000:05:00.0"), "1002", "1638", QStringLiteral("amdgpu"), true);
        // A desktop that starts on its separate card, with the processor's graphics on as well.
        addCard(QStringLiteral("desktop"), QStringLiteral("card0"), QStringLiteral("0000:01:00.0"), "1002", "73ff", QStringLiteral("amdgpu"), true);
        addCard(QStringLiteral("desktop"), QStringLiteral("card1"), QStringLiteral("0000:00:02.0"), "8086", "4680", QStringLiteral("i915"), false);
        addCard(QStringLiteral("one"), QStringLiteral("card0"), QStringLiteral("0000:01:00.0"), "10de", "1c20", QStringLiteral("nvidia"), true);
        for (const auto &[n, on, modes] : {std::tuple("card1-eDP-1", "enabled", "2560x1440\n1920x1080"),
                                           std::tuple("card1-HDMI-A-1", "disabled", "3840x2160")}) {
            put(QStringLiteral("laptop/drm/%1/enabled").arg(QLatin1String(n)), on);
            put(QStringLiteral("laptop/drm/%1/modes").arg(QLatin1String(n)), modes);
        }
    }

    void cards()
    {
        const QList<Card> c = readCards(drm("laptop"));
        QCOMPARE(c.size(), 2);
        QCOMPARE(c.at(0).name(), QStringLiteral("NVIDIA"));
        QVERIFY(c.at(0).nvidiaDriver && !c.at(0).builtin);
        QVERIFY(c.at(1).builtin && !c.at(1).nvidiaDriver);
        QVERIFY(readCards(drm("amd")).at(1).builtin);
        QVERIFY(readCards(drm("desktop")).at(1).builtin);
        QVERIFY(!readCards(drm("desktop")).at(0).builtin);
        QVERIFY(!readCards(drm("one")).at(0).builtin);
        QVERIFY(readCards(drm("none")).isEmpty());
        QCOMPARE(screenSize(drm("laptop")), QSize(2560, 1440)); // the one that is on
        QCOMPARE(screenSize(drm("amd")), QSize(1920, 1080));
    }

    void pick()
    {
        const QList<Card> c = readCards(drm("laptop"));
        QCOMPARE(pickCard(c, QStringLiteral("auto"), false), -1);
        QCOMPARE(pickCard(c, QStringLiteral("auto"), true), 0);
        QCOMPARE(pickCard(c, QStringLiteral("discrete"), false), 0);
        QCOMPARE(pickCard(c, QStringLiteral("builtin"), true), 1);
        for (const char *choice : {"auto", "builtin", "discrete"})
            QCOMPARE(pickCard(readCards(drm("one")), QLatin1String(choice), true), -1);
    }

    void environment()
    {
        const QList<Card> c = readCards(drm("laptop"));
        QMap<QString, QString> e = cardEnv(c, 0);
        QCOMPARE(e.value(QStringLiteral("__NV_PRIME_RENDER_OFFLOAD")), QStringLiteral("1"));
        QCOMPARE(e.value(QStringLiteral("__GLX_VENDOR_LIBRARY_NAME")), QStringLiteral("nvidia"));
        QCOMPARE(e.value(QStringLiteral("__VK_LAYER_NV_optimus")), QStringLiteral("NVIDIA_only"));
        QVERIFY(!e.contains(QStringLiteral("DRI_PRIME")));
        e = cardEnv(c, 1);
        QCOMPARE(e.value(QStringLiteral("__VK_LAYER_NV_optimus")), QStringLiteral("non_NVIDIA_only"));
        QCOMPARE(e.value(QStringLiteral("__GLX_VENDOR_LIBRARY_NAME")), QStringLiteral("mesa"));
        QCOMPARE(e.value(QStringLiteral("DRI_PRIME")), QStringLiteral("8086:3e9b!"));
        e = cardEnv(readCards(drm("amd")), 0);
        QCOMPARE(e, (QMap<QString, QString>{{QStringLiteral("DRI_PRIME"), QStringLiteral("1002:73ff!")}}));
        QVERIFY(cardEnv(c, -1).isEmpty());
    }

    void plainRun()
    {
        Command c = run(false);
        applyGraphics(app(), laptop(), c); // nothing chosen: nothing changes
        QCOMPARE(c.argv, run(false).argv);
        QVERIFY(c.env.isEmpty());
        c = run(true);
        applyGraphics(app(), laptop(), c); // a game goes to the separate card
        QCOMPARE(c.env.value(QStringLiteral("__VK_LAYER_NV_optimus")), QStringLiteral("NVIDIA_only"));

        AppRecord in = app();
        in.graphics.card = QStringLiteral("builtin");
        c = run(true);
        applyGraphics(in, laptop(), c); // Wine's OpenGL is EGL, where NVIDIA's comes first
        QCOMPARE(c.env.value(QStringLiteral("__EGL_VENDOR_LIBRARY_FILENAMES")), QStringLiteral("/egl/mesa.json"));
        in.runner = QStringLiteral("proton");
        c = run(true);
        applyGraphics(in, laptop(), c);
        QVERIFY(!c.env.contains(QStringLiteral("__EGL_VENDOR_LIBRARY_FILENAMES")));

        AppRecord off = app();
        off.perms.gpu = false;
        off.graphics.overlay = true;
        c = run(true);
        applyGraphics(off, laptop(), c); // without graphics access there is no card to choose
        QVERIFY(c.env.isEmpty());
        QCOMPARE(c.argv, run(true).argv);
    }

    void overlay()
    {
        AppRecord a = app();
        a.graphics.overlay = true;
        Command c = run(false);
        applyGraphics(a, laptop(), c);
        QCOMPARE(c.argv, (QStringList{QStringLiteral("mangohud"), QStringLiteral("wine"), QStringLiteral("x.exe")}));
        a.runner = QStringLiteral("proton");
        c = run(false);
        applyGraphics(a, laptop(), c);
        QCOMPARE(c.argv, run(false).argv);
        QCOMPARE(c.env.value(QStringLiteral("MANGOHUD")), QStringLiteral("1"));
    }

    void upscale()
    {
        AppRecord a = app();
        a.graphics.upscale = QStringLiteral("fsr");
        a.graphics.overlay = true;
        Command c = run(true);
        c.env.insert(QStringLiteral("DISPLAY"), QString()); // set to Wayland: gamescope has its own X server
        applyGraphics(a, laptop(), c);
        QVERIFY(!c.env.contains(QStringLiteral("DISPLAY")));
        QVERIFY(!c.env.contains(QStringLiteral("__VK_LAYER_NV_optimus"))); // the program's, not gamescope's
        QCOMPARE(c.argv.join(u' '), QStringLiteral(
            "gamescope -f -W 1920 -H 1080 -w 1286 -h 722 -F fsr --prefer-vk-device 8086:3e9b --mangoapp -- "
            "env __GLX_VENDOR_LIBRARY_NAME=nvidia __NV_PRIME_RENDER_OFFLOAD=1 __VK_LAYER_NV_optimus=NVIDIA_only wine x.exe"));

        // Not installed: the program runs as it is, and says so.
        GraphicsHost bare = laptop();
        bare.has = [](const QString &) { return false; };
        c = run(false);
        QTest::ignoreMessage(QtWarningMsg, "[UQEXEC-015] demo runs without the frame rate display: mangohud isn't installed");
        QTest::ignoreMessage(QtWarningMsg, "[UQEXEC-015] demo runs without upscaling: gamescope isn't installed");
        applyGraphics(a, bare, c);
        QCOMPARE(c.argv, run(false).argv);
    }

    void record()
    {
        Graphics g;
        QVERIFY(g.set(QStringLiteral("card"), QStringLiteral("discrete")));
        QVERIFY(g.set(QStringLiteral("overlay"), QStringLiteral("on")));
        QVERIFY(g.set(QStringLiteral("upscale"), QStringLiteral("nis")));
        QVERIFY(g.set(QStringLiteral("render"), QStringLiteral("50")));
        for (const auto &[k, v] : {std::pair("card", "nvidia"), std::pair("overlay", "yes"), std::pair("upscale", "dlss"),
                                   std::pair("render", "10"), std::pair("name", "x")})
            QVERIFY(!g.set(QLatin1String(k), QLatin1String(v)));
        QCOMPARE(Graphics::fromJson(g.toJson()).toJson(), g.toJson());
        QCOMPARE(Graphics::fromJson({}).toJson(), Graphics().toJson()); // records from before 0.1.22
    }
};

QTEST_GUILESS_MAIN(TstGraphics)
#include "tst_graphics.moc"
