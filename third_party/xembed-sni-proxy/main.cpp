/*
    Main
    SPDX-FileCopyrightText: 2015 David Edmundson <davidedmundson@kde.org>

    SPDX-License-Identifier: LGPL-2.1-or-later
*/

#include <QGuiApplication>

#include "fdoselectionmanager.h"

#include "debug.h"
#include "snidbus.h"
#include "xcbutils.h"

#ifdef None
#ifndef FIXX11H_None
#define FIXX11H_None
inline constexpr XID XNone = None;
#undef None
inline constexpr XID None = XNone;
#endif
#undef None
#endif

#include <QDBusMetaType>

#include <KWindowSystem>
#include <QLockFile>
#include <QStandardPaths>

namespace Xcb
{
Xcb::Atoms *atoms;
}

// uQexec: the logging category ECM declared upstream.
Q_LOGGING_CATEGORY(SNIPROXY, "kde.xembedsniproxy", QtInfoMsg)

int main(int argc, char **argv)
{
    // the whole point of this is to interact with X, if we are in any other session, force trying to connect to X
    // if the QPA can't load xcb, this app is useless anyway.
    qputenv("QT_QPA_PLATFORM", "xcb");

    QGuiApplication::setDesktopSettingsAware(false);
    QCoreApplication::setAttribute(Qt::AA_DisableSessionManager);

    QGuiApplication app(argc, argv);

    // uQexec: every Windows app's launch starts this; one per session is enough. The lock goes
    // with the process, so a crashed proxy doesn't block the next one.
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + QStringLiteral("/uqexec-tray.lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(0))
        return 0;

    if (!KWindowSystem::isPlatformX11()) {
        qFatal("xembed-sni-proxy is only useful XCB. Aborting");
    }

    app.setQuitOnLastWindowClosed(false);

    qDBusRegisterMetaType<KDbusImageStruct>();
    qDBusRegisterMetaType<KDbusImageVector>();
    qDBusRegisterMetaType<KDbusToolTipStruct>();

    Xcb::atoms = new Xcb::Atoms();

    // KDBusService service(KDBusService::Unique);
    FdoSelectionManager manager;

    auto rc = app.exec();

    delete Xcb::atoms;
    return rc;
}
