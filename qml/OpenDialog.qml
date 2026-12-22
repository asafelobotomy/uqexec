import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Uqexec

// Asked when a Windows file is opened: install it as an app, or run it once. An installer
// defaults to Install; a lone program defaults to Run once, with Install as an app beside it.
Popup {
    id: dlg
    readonly property var file: App.pending
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(520, parent ? parent.width - 60 : 520)
    modal: true
    visible: file.path !== undefined && !App.installing
    closePolicy: Popup.CloseOnEscape
    onClosed: App.clearPending()
    padding: 22
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.border }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.motionBase } }

    property string runner: App.config.runner || "wine"

    contentItem: ColumnLayout {
        spacing: 12
        Label {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            text: !dlg.file.windows ? "Not a Windows program"
                : dlg.file.installer ? "Install " + dlg.file.name + "?" : "Open " + dlg.file.name
            color: Theme.text
            font.pointSize: Theme.headingSize * 0.85
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            text: !dlg.file.windows ? dlg.file.file + " isn't a Windows program or installer, so uQexec can't run it."
                : dlg.file.installer
                    ? dlg.file.file + " is an installer. uQexec runs it in a new sandbox of its own, then adds what it installs to your app menu."
                    : dlg.file.file + " is a program on its own. Run it once in a sandbox, or keep it as an app in your menu."
            color: Theme.textMuted
            wrapMode: Text.Wrap
        }
        RowLayout {
            visible: dlg.file.windows === true
            Layout.fillWidth: true
            Label { textFormat: Text.PlainText; text: "Run it on"; color: Theme.text }
            UqCombo {
                id: runnerBox
                Layout.preferredWidth: 220
                model: ["Wine (apps)", "Proton (games)"]
                currentIndex: dlg.runner === "proton" ? 1 : 0
                onActivated: i => dlg.runner = i === 1 ? "proton" : "wine"
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 6
            spacing: 8
            Item { Layout.fillWidth: true }
            PillButton { text: "Cancel"; onClicked: dlg.close() }
            PillButton {
                visible: dlg.file.windows === true && !dlg.file.msi
                text: dlg.file.installer ? "Run once" : "Install as an app"
                onClicked: {
                    if (dlg.file.installer) App.runOnce(dlg.file.path);
                    else App.install(dlg.file.path, "", dlg.runner, true);
                }
            }
            PillButton {
                visible: dlg.file.windows === true
                primary: true
                text: dlg.file.installer ? "Install" : "Run once"
                onClicked: {
                    if (dlg.file.installer) App.install(dlg.file.path, "", dlg.runner, false);
                    else App.runOnce(dlg.file.path);
                }
            }
        }
    }
}
