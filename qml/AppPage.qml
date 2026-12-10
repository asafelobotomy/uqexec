import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Uqexec
import "logic.js" as Logic

// One Windows app: its programs in the menu, what it runs on, its sandbox, Windows' own tools,
// and removing it.
ScrollView {
    id: page
    property string appId
    readonly property var app: App.app(appId)
    signal toast(string text)
    signal removed()
    contentWidth: availableWidth
    clip: true

    function report(e) { if (e !== "") page.toast("Couldn't change it: " + e); }

    ColumnLayout {
        width: page.availableWidth - 2 * Theme.gapOut
        x: Theme.gapOut
        spacing: 14

        RowLayout {
            Layout.topMargin: Theme.gapOut
            spacing: 14
            Image {
                readonly property string url: page.app.entries && page.app.entries.length ? App.iconUrl(page.app.entries[0].icon || "") : ""
                source: url !== "" ? url : "qrc:/qt/qml/Uqexec/icons/uqexec.svg"
                sourceSize: Qt.size(56, 56)
                Layout.preferredWidth: 56
                Layout.preferredHeight: 56
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label { text: page.app.name || ""; color: Theme.text; font.pointSize: Theme.headingSize; elide: Text.ElideRight; Layout.fillWidth: true }
                RowLayout {
                    spacing: 4
                    Label { text: "Windows app · " + page.app.id; color: Theme.textMuted; font.pointSize: Theme.smallSize }
                    UqCopy { copyText: page.app.id || "" }
                }
            }
        }

        Label { text: "In your app menu"; color: Theme.text; font.weight: Font.DemiBold }
        Repeater {
            model: page.app.entries || []
            delegate: Rectangle {
                required property var modelData
                required property int index
                Layout.fillWidth: true
                implicitHeight: 52
                radius: Theme.radiusControl
                color: Theme.surface
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 8
                    spacing: 10
                    Image {
                        readonly property string url: App.iconUrl(modelData.icon || "")
                        source: url !== "" ? url : "qrc:/qt/qml/Uqexec/icons/uqexec.svg"
                        sourceSize: Qt.size(28, 28)
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Label { text: modelData.name; color: Theme.text; elide: Text.ElideRight; Layout.fillWidth: true }
                        Label { text: modelData.exe; color: Theme.textMuted; font.pointSize: Theme.smallSize; elide: Text.ElideMiddle; Layout.fillWidth: true }
                    }
                    PillButton { iconName: "play"; text: "Open"; primary: true; onClicked: App.launch(page.appId, index) }
                    IconButton {
                        iconName: "close"
                        tip: "Take it out of the app menu"
                        size: 32
                        onClicked: page.report(App.removeEntry(page.appId, index))
                    }
                }
            }
        }
        PillButton {
            iconName: "plus"
            text: "Add a program from its C: drive"
            onClicked: programDialog.open()
        }

        Label { text: "Runs on"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6 }
        GridLayout {
            columns: 2
            columnSpacing: 12
            rowSpacing: 8
            Label { text: "Runner"; color: Theme.text }
            UqCombo {
                Layout.preferredWidth: 240
                model: ["Wine (apps)", "Proton (games)"]
                currentIndex: page.app.runner === "proton" ? 1 : 0
                onActivated: i => page.report(App.set(page.appId, "runner", i === 1 ? "proton" : "wine"))
            }
            Label { text: "Windows"; color: Theme.text }
            UqCombo {
                Layout.preferredWidth: 240
                model: ["XWayland (works everywhere)", "Wayland (sharper, newer)"]
                currentIndex: page.app.display === "wayland" ? 1 : 0
                onActivated: i => page.report(App.set(page.appId, "display", i === 1 ? "wayland" : "auto"))
            }
            Label { text: "Proton version"; color: Theme.text; visible: page.app.runner === "proton" }
            TextField {
                visible: page.app.runner === "proton"
                Layout.preferredWidth: 240
                placeholderText: (App.config.proton || "UMU-Proton") + " (default)"
                text: page.app.proton || ""
                color: Theme.text
                background: Rectangle { color: Theme.bg; radius: Theme.radiusControl; border.color: Theme.border }
                onEditingFinished: page.report(App.set(page.appId, "proton", text))
            }
        }

        Label { text: "Sandbox"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6 }
        PermsView {
            Layout.fillWidth: true
            perms: page.app.perms || ({})
            apply: function (a) { return App.setPerm(page.appId, a); }
            onFailed: t => page.report(t)
        }

        Label {
            visible: page.app.localHttps === true
            text: "Local HTTPS"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6
        }
        Label {
            visible: page.app.localHttps === true
            Layout.fillWidth: true
            text: "uQexec made the certificate this app's local HTTPS server uses. It can only vouch for the app's own addresses (lovense.club and local IPs). Trust it so browsers and OBS on this computer can connect."
            color: Theme.textMuted
            wrapMode: Text.Wrap
        }
        RowLayout {
            id: certRow
            visible: page.app.localHttps === true
            property bool trusted: false
            function check() { certRow.trusted = visible && App.certTrusted(page.appId); }
            Component.onCompleted: check()
            onVisibleChanged: check()
            Label { text: certRow.trusted ? "Trusted on this computer" : "Not trusted yet"; color: Theme.text }
            PillButton {
                iconName: certRow.trusted ? "close" : "check"
                text: certRow.trusted ? "Stop trusting" : "Trust in browsers and OBS"
                onClicked: { App.trustCert(page.appId, !certRow.trusted); certPoll.left = 30; certPoll.restart(); }
            }
            // The password prompt runs on its own: look again for a while after a click.
            Timer {
                id: certPoll
                property int left: 0
                interval: 2000
                repeat: true
                onTriggered: { certRow.check(); if (--left <= 0) stop(); }
            }
        }

        Label { text: "Windows tools"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6 }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [
                    { tool: "winecfg", label: "Wine settings" },
                    { tool: "uninstaller", label: "Add or remove programs" },
                    { tool: "taskmgr", label: "Task manager" },
                    { tool: "regedit", label: "Registry" },
                    { tool: "explorer", label: "File explorer" },
                    { tool: "cmd", label: "Command prompt" },
                    { tool: "kill", label: "Stop all its programs" }
                ]
                delegate: PillButton {
                    required property var modelData
                    iconName: "wrench"
                    text: modelData.label
                    onClicked: App.tool(page.appId, modelData.tool)
                }
            }
        }

        RowLayout {
            Layout.topMargin: 10
            Layout.bottomMargin: Theme.gapOut
            Item { Layout.fillWidth: true }
            PillButton { iconName: "trash"; text: "Remove " + (page.app.name || ""); onClicked: confirm.open() }
        }
    }

    FileDialog {
        id: programDialog
        title: "Pick a program of " + (page.app.name || "")
        currentFolder: App.driveUrl(page.appId)
        nameFilters: ["Programs (*.exe *.EXE)"]
        onAccepted: page.report(App.addProgram(page.appId, selectedFile))
    }

    Popup {
        id: confirm
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        padding: 20
        width: 440
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.border }
        contentItem: ColumnLayout {
            spacing: 12
            Label { text: "Remove " + (page.app.name || "") + "?"; color: Theme.text; font.pointSize: Theme.headingSize * 0.8 }
            Label {
                Layout.fillWidth: true
                text: "Its menu entries go, and its folder (the Windows programs and anything saved inside them) moves to the trash. Files in your own folders stay."
                color: Theme.textMuted
                wrapMode: Text.Wrap
            }
            RowLayout {
                Item { Layout.fillWidth: true }
                PillButton { text: "Keep it"; onClicked: confirm.close() }
                PillButton {
                    primary: true
                    text: "Remove"
                    onClicked: {
                        const e = App.remove(page.appId);
                        confirm.close();
                        if (e !== "") page.report(e); else page.removed();
                    }
                }
            }
        }
    }
}
