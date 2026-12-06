#include "app.h"
#include "cli.h"
#include "uqdiag.h"
#include "uqwheel.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QTextStream>

int main(int argc, char **argv)
{
    // uQ's log format and crash records (uQ's native/uq-diag).
    uqdiag::init("uqexec", UQEXEC_VERSION);
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args.append(QString::fromLocal8Bit(argv[i]));

    if (uqexec::isCliCommand(args)) {
        QCoreApplication core(argc, argv);
        QTextStream out(stdout), err(stderr);
        return uqexec::runCli(args, out, err);
    }

    // The window: `uqexec [FILE]` offers to install or run FILE; `uqexec --app ID` opens an app.
    QString file, startApp;
    for (int i = 0; i < args.size(); ++i) {
        if (args.at(i) == QLatin1String("--app") && i + 1 < args.size())
            startApp = args.at(++i);
        else if (args.at(i) == QLatin1String("open") && i + 1 < args.size())
            file = args.at(++i);
        else if (!args.at(i).startsWith(QLatin1String("--")))
            file = args.at(i);
    }

    QGuiApplication gui(argc, argv);
    // The mouse wheel only scrolls: it never changes a drop-down box or switch it passes over.
    uqwheel::guardQuick();
    QGuiApplication::setApplicationName(QStringLiteral("uqexec"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("uQexec"));
    QGuiApplication::setApplicationVersion(QStringLiteral(UQEXEC_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.asafelobotomy.uqexec"));
    QGuiApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("io.github.asafelobotomy.uqexec"),
                                                    QIcon(QStringLiteral(":/qt/qml/Uqexec/icons/uqexec.svg"))));
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        QQuickStyle::setStyle(QStringLiteral("Basic"));

    uqexec::App app(file, startApp);
    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &gui,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Uqexec", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    return QGuiApplication::exec();
}
