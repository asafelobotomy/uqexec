cmake_minimum_required(VERSION 3.21)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" UQEXEC_VERSION LIMIT_COUNT 1)
project(uqexec VERSION ${UQEXEC_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(UQEXEC_TESTS "Build the core tests" ON)

find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.7)
qt_policy(SET QTP0004 NEW)
include(GNUInstallDirs)

# Everything that needs no window: app records, permissions, the sandbox, runners, shortcuts,
# icons, menu entries, installing. The CLI and the tests use only this.
add_library(uqexec_core STATIC
    src/paths.cpp src/paths.h
    src/perms.cpp src/perms.h
    src/config.cpp src/config.h
    src/apprecord.cpp src/apprecord.h
    src/sandbox.cpp src/sandbox.h
    src/pidspace.cpp src/pidspace.h
    src/runner.cpp src/runner.h
    src/session.cpp src/session.h
    src/gamemode.cpp src/gamemode.h
    src/graphics.cpp src/graphics.h
    src/lnk.cpp src/lnk.h
    src/peinfo.cpp src/peinfo.h
    src/icons.cpp src/icons.h
    src/desktop.cpp src/desktop.h
    src/filetypes.cpp src/filetypes.h
    src/localcert.cpp src/localcert.h
    src/certrecipe.cpp src/certrecipe.h
    src/certstore.cpp src/certstore.h
    src/avcheck.cpp src/avstate.cpp src/avcheck.h src/uqhandoff.cpp src/uqhandoff.h
    src/notify.cpp src/notify.h
    src/discover.cpp src/discover.h
    src/installer.cpp src/installer.h
    src/cli.cpp src/cli.h
    src/clijson.cpp src/clijson.h
    src/foreign.cpp src/foreign.h
    src/theme.h src/uqtheme.cpp src/uqtheme.h
    src/uqdiag.cpp src/uqdiag.h
)
target_include_directories(uqexec_core PUBLIC src)
target_compile_definitions(uqexec_core PUBLIC UQEXEC_VERSION="${PROJECT_VERSION}"
    UQEXEC_LIBDIR="${CMAKE_INSTALL_FULL_LIBDIR}")
target_link_libraries(uqexec_core PUBLIC Qt6::Core Qt6::Gui)

qt_add_executable(uqexec
    src/main.cpp
    src/uqwheel_quick.cpp src/uqwheel.h
    src/app.cpp src/app.h
)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(uqexec
    URI Uqexec
    VERSION 1.0
    QML_FILES
        qml/Lazy.qml
        qml/Main.qml
        qml/Theme.qml
        qml/AppList.qml
        qml/AppPage.qml
        qml/PermsView.qml
        qml/GraphicsView.qml
        qml/InstallCard.qml
        qml/OpenDialog.qml
        qml/EmptyView.qml
        qml/SettingsView.qml
        qml/IconButton.qml
        qml/KeysHelp.qml
        qml/PillButton.qml
        qml/ThemedSwitch.qml
        qml/Toast.qml
        qml/UqCombo.qml
        qml/UqChangedMark.qml
        qml/UqMenuItem.qml
        qml/UqScrollBar.qml
        qml/UqScrollView.qml
        qml/UqThemeBase.qml
        qml/UqPick.qml
        qml/UqCopy.qml
        qml/UqErrorLine.qml
        qml/logic.js
    RESOURCES
        icons/uqexec.svg
        icons/plus.svg
        icons/settings.svg
        icons/back.svg
        icons/play.svg
        icons/folder.svg
        icons/trash.svg
        icons/close.svg
        icons/copy.svg
        icons/check.svg
        icons/wrench.svg
)
target_link_libraries(uqexec PRIVATE uqexec_core Qt6::Quick Qt6::QuickControls2)

install(TARGETS uqexec RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/desktop/io.github.asafelobotomy.uqexec.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/desktop/io.github.asafelobotomy.uqexec.metainfo.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES icons/uqexec.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
        RENAME io.github.asafelobotomy.uqexec.svg)
# Inside every sandbox: links an app opens go to your browser through the OpenURI portal.
install(PROGRAMS packaging/shim/xdg-open DESTINATION ${CMAKE_INSTALL_LIBDIR}/uqexec/bin)
# The keeper of an app's process room (src/pidspace.h). No Qt: its sandbox holds /usr alone.
add_executable(uqexec-hold src/hold.cpp)
install(TARGETS uqexec-hold RUNTIME DESTINATION ${CMAKE_INSTALL_LIBDIR}/uqexec)

# The tray bridge: Wine draws tray icons as XEmbed icons only, uQ's bar shows StatusNotifierItems.
# KDE's xembed-sni-proxy (LGPL-2.1-or-later, third_party/xembed-sni-proxy) as uqexec-tray.
option(UQEXEC_TRAY "Build uqexec-tray, the XEmbed to StatusNotifierItem bridge" ON)
if(UQEXEC_TRAY)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    find_package(KF6WindowSystem 6.6 REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(TRAY_X11 REQUIRED IMPORTED_TARGET x11 xcb xcb-image xcb-damage xcb-composite
                      xcb-xfixes xcb-util xcb-shape xtst xcb-xtest xcb-res xcb-ewmh)
    set(tray third_party/xembed-sni-proxy)
    set(TRAY_SOURCES ${tray}/main.cpp ${tray}/fdoselectionmanager.cpp ${tray}/snidbus.cpp
        ${tray}/sniproxy.cpp ${tray}/xtestsender.cpp)
    qt_add_dbus_adaptor(TRAY_SOURCES ${tray}/org.kde.StatusNotifierItem.xml ${tray}/sniproxy.h SNIProxy)
    qt_add_dbus_interface(TRAY_SOURCES ${tray}/org.kde.StatusNotifierWatcher.xml statusnotifierwatcher_interface)
    add_executable(uqexec-tray ${TRAY_SOURCES})
    target_include_directories(uqexec-tray PRIVATE ${tray} ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
    # Upstream code: not held to uQexec's -Werror.
    target_compile_options(uqexec-tray PRIVATE -Wno-error)
    target_link_libraries(uqexec-tray PRIVATE Qt6::Core Qt6::Gui Qt6::DBus KF6::WindowSystem PkgConfig::TRAY_X11)
    install(TARGETS uqexec-tray RUNTIME DESTINATION ${CMAKE_INSTALL_LIBDIR}/uqexec)
    install(FILES ${tray}/LICENSE.LGPL-2.1-or-later.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/uqexec)
endif()
# uQ: the Settings page and the problem codes (inert without uQ).
install(DIRECTORY uq/pages/uqexec DESTINATION ${CMAKE_INSTALL_DATADIR}/uq/settings/pages)
install(FILES uq/diag/uqexec.toml DESTINATION ${CMAKE_INSTALL_DATADIR}/uq/diag)
# Certificate recipes (certrecipe.h)
install(DIRECTORY certs/ DESTINATION ${CMAKE_INSTALL_DATADIR}/uqexec/certs FILES_MATCHING PATTERN "*.json")

if(UQEXEC_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    foreach(t core graphics sandbox pidspace files filetypes localcert certstore avcheck)
        add_executable(tst_${t} tests/core/tst_${t}.cpp)
        target_link_libraries(tst_${t} PRIVATE uqexec_core Qt6::Test)
        add_test(NAME ${t} COMMAND tst_${t})
    endforeach()
endif()
