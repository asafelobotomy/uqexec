import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Uqexec
import "logic.js" as Logic

// uQexec's window: Windows apps on the left, the one picked (or uQexec's settings) on the right.
// Opening an .exe or .msi (from the file manager, by dropping it here or with Install) asks
// whether to install it or run it once.
ApplicationWindow {
    id: win
    width: 1000
    height: 680
    minimumWidth: 720
    minimumHeight: 480
    visible: true
    title: "uQexec"
    color: Theme.bg
    palette.window: Theme.surface
    palette.windowText: Theme.text
    palette.base: Theme.bg
    palette.alternateBase: Theme.surface
    palette.text: Theme.text
    palette.button: Theme.surfaceAlt
    palette.buttonText: Theme.text
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.accentText
    palette.light: Theme.overlay
    palette.mid: Theme.border
    palette.dark: Theme.border
    palette.link: Theme.accent
    palette.toolTipBase: Theme.overlay
    palette.toolTipText: Theme.text
    palette.placeholderText: Theme.textMuted
    font.family: Theme.fontUi
    font.pointSize: Theme.bodySize

    property string currentId: App.startApp !== "" ? App.startApp : (App.apps.length ? App.apps[0].id : "")
    property bool settingsOpen: false

    function pickFile() { fileDialog.get().open(); }
    function say(text) { toast.show(text); }
    function showKeys() { keysHelp.get().open(); }
    /// The app `step` rows below (or above) the one shown.
    function stepApp(step) {
        const ids = App.apps.map(a => a.id);
        if (ids.length === 0)
            return;
        const at = ids.indexOf(currentId);
        currentId = ids[Math.max(0, Math.min(ids.length - 1, (at < 0 ? 0 : at + step)))];
        settingsOpen = false;
    }

    // ---- keys (listed in KeysHelp.qml)
    Shortcut { sequences: [StandardKey.Open]; enabled: !App.installing; onActivated: win.pickFile() }
    Shortcut { sequence: "Ctrl+,"; onActivated: win.settingsOpen = !win.settingsOpen }
    Shortcut { sequence: "Escape"; enabled: win.settingsOpen; onActivated: win.settingsOpen = false }
    Shortcut { sequence: "Ctrl+Down"; onActivated: win.stepApp(1) }
    Shortcut { sequence: "Ctrl+Up"; onActivated: win.stepApp(-1) }
    Shortcut { sequence: "F1"; onActivated: win.showKeys() }
    Shortcut { sequences: [StandardKey.Quit]; onActivated: win.close() }

    Connections {
        target: App
        function onMessage(text) { win.say(text); }
        function onInstallChanged() {
            if (App.installStep === "done" && App.installedId !== "") {
                win.currentId = App.installedId;
                win.settingsOpen = false;
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        AppList {
            Layout.preferredWidth: 290
            Layout.fillHeight: true
            currentId: win.currentId
            settingsOpen: win.settingsOpen
            onPicked: id => { win.currentId = id; win.settingsOpen = false; }
            onInstallClicked: win.pickFile()
            onSettingsClicked: win.settingsOpen = true
        }

        Rectangle { Layout.fillHeight: true; width: 1; color: Theme.border; opacity: 0.6 }

        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: win.settingsOpen ? settingsView : (App.app(win.currentId).id ? appPage : emptyView)
        }
    }

    Component { id: settingsView; SettingsView { onToast: t => win.say(t); onShowKeys: win.showKeys() } }
    Component { id: emptyView; EmptyView { onInstallClicked: win.pickFile() } }
    Component {
        id: appPage
        AppPage {
            appId: win.currentId
            onToast: t => win.say(t)
            onRemoved: win.currentId = App.apps.length ? App.apps[0].id : ""
        }
    }

    // Drop an .exe or .msi anywhere on the window.
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: drop => {
            const url = drop.urls.length ? String(drop.urls[0]) : "";
            if (Logic.isWindowsFile(url))
                App.setPending(url);
            else
                win.say("uQexec takes Windows programs: .exe and .msi files");
        }
    }

    Lazy {
        id: fileDialog
        FileDialog {
            title: "Install a Windows program"
            nameFilters: ["Windows programs and installers (*.exe *.msi *.EXE *.MSI)", "All files (*)"]
            onAccepted: App.setPending(selectedFile)
        }
    }

    Lazy {
        id: openDialog
        readonly property bool needed: App.pending.path !== undefined
        onNeededChanged: if (needed) get()
        OpenDialog {}
    }
    Lazy {
        id: installCard
        readonly property bool needed: App.installStep !== ""
        onNeededChanged: if (needed) get()
        InstallCard {}
    }
    Lazy {
        id: keysHelp
        KeysHelp {}
    }
    Toast { id: toast }
}
