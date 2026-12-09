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

# Everything that needs no window: app records, permissions, the sandbox, runners, shortcuts,
# icons, menu entries, installing. The CLI and the tests use only this.
add_library(uqexec_core STATIC
    src/paths.cpp src/paths.h
    src/perms.cpp src/perms.h
    src/config.cpp src/config.h
    src/apprecord.cpp src/apprecord.h
    src/sandbox.cpp src/sandbox.h
    src/runner.cpp src/runner.h
    src/session.cpp src/session.h
    src/lnk.cpp src/lnk.h
    src/peinfo.cpp src/peinfo.h
    src/icons.cpp src/icons.h
    src/desktop.cpp src/desktop.h
    src/filetypes.cpp src/filetypes.h
    src/discover.cpp src/discover.h
    src/installer.cpp src/installer.h
    src/cli.cpp src/cli.h
    src/clijson.cpp src/clijson.h
    src/theme.h src/uqtheme.cpp src/uqtheme.h
    src/uqdiag.cpp src/uqdiag.h
)
target_include_directories(uqexec_core PUBLIC src)
target_compile_definitions(uqexec_core PUBLIC UQEXEC_VERSION="${PROJECT_VERSION}")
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
        qml/Main.qml
        qml/Theme.qml
        qml/AppList.qml
        qml/AppPage.qml
        qml/PermsView.qml
        qml/InstallCard.qml
        qml/OpenDialog.qml
        qml/EmptyView.qml
        qml/SettingsView.qml
        qml/IconButton.qml
        qml/PillButton.qml
        qml/ThemedSwitch.qml
        qml/Toast.qml
        qml/UqCombo.qml
        qml/UqMenuItem.qml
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

include(GNUInstallDirs)
install(TARGETS uqexec RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/desktop/io.github.asafelobotomy.uqexec.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/desktop/io.github.asafelobotomy.uqexec.metainfo.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES icons/uqexec.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
        RENAME io.github.asafelobotomy.uqexec.svg)
# Inside every sandbox: links an app opens go to your browser through the OpenURI portal.
install(PROGRAMS packaging/shim/xdg-open DESTINATION ${CMAKE_INSTALL_LIBDIR}/uqexec/bin)
# uQ: the Settings page and the problem codes (inert without uQ).
install(DIRECTORY uq/pages/uqexec DESTINATION ${CMAKE_INSTALL_DATADIR}/uq/settings/pages)
install(FILES uq/diag/uqexec.toml DESTINATION ${CMAKE_INSTALL_DATADIR}/uq/diag)

if(UQEXEC_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    foreach(t core sandbox files filetypes)
        add_executable(tst_${t} tests/core/tst_${t}.cpp)
        target_link_libraries(tst_${t} PRIVATE uqexec_core Qt6::Test)
        add_test(NAME ${t} COMMAND tst_${t})
    endforeach()
endif()
