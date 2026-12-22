import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Uqexec
import "logic.js" as Logic

// An install, step by step, with what the installer is saying and a Cancel that always works.
// It stays until it is closed, so how it ended (installed, or why not) can't be missed.
Popup {
    id: card
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(540, parent ? parent.width - 60 : 540)
    modal: true
    visible: App.installStep !== ""
    closePolicy: Popup.NoAutoClose
    padding: 22
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.border }

    readonly property bool failed: App.installStep === "failed"
    readonly property bool done: App.installStep === "done"

    contentItem: ColumnLayout {
        spacing: 12
        Label {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            text: card.done ? "Installed" : card.failed ? "Not installed" : "Installing"
            color: Theme.text
            font.pointSize: Theme.headingSize * 0.85
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: Logic.STEPS
                delegate: RowLayout {
                    required property var modelData
                    required property int index
                    readonly property string state: Logic.stepState(App.installStep, modelData.key)
                    spacing: 6
                    Rectangle {
                        width: 22; height: 22; radius: 11
                        color: parent.state === "done" ? Theme.success : parent.state === "now" ? Theme.accent : Theme.surfaceAlt
                        Label {
                            anchors.centerIn: parent
                            textFormat: Text.PlainText
                            text: parent.parent.state === "done" ? "✓" : String(parent.parent.index + 1)
                            color: parent.parent.state === "todo" ? Theme.textMuted : Theme.accentText
                            font.pointSize: Theme.smallSize
                        }
                    }
                    Label { textFormat: Text.PlainText; text: modelData.label; color: parent.state === "todo" ? Theme.textMuted : Theme.text }
                    Rectangle {
                        visible: index < Logic.STEPS.length - 1
                        width: 18; height: 1; color: Theme.border
                    }
                }
            }
        }
        BusyIndicator {
            visible: App.installing
            running: visible
            Layout.preferredHeight: 28
            Layout.preferredWidth: 28
        }
        Label {
            Layout.fillWidth: true
            visible: !card.failed
            textFormat: Text.PlainText
            text: App.installText
            color: Theme.text
            wrapMode: Text.Wrap
        }
        UqErrorLine {
            Layout.fillWidth: true
            visible: card.failed
            text: App.installError
            color: Theme.error
            wrapMode: Text.Wrap
        }
        Rectangle {
            Layout.fillWidth: true
            visible: App.installLog !== ""
            implicitHeight: logText.implicitHeight + 16
            radius: Theme.radiusInner
            color: Theme.bg
            Label {
                id: logText
                anchors.fill: parent
                anchors.margins: 8
                textFormat: Text.PlainText
                text: App.installLog
                color: Theme.textMuted
                font.family: Theme.fontMono
                font.pointSize: Theme.smallSize
                wrapMode: Text.WrapAnywhere
                maximumLineCount: 6
                elide: Text.ElideRight
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            PillButton {
                visible: App.installing
                text: "Cancel"
                onClicked: App.cancelInstall()
            }
            PillButton {
                visible: !App.installing
                primary: card.done
                text: card.done ? "Done" : "Close"
                onClicked: App.dismissInstall()
            }
        }
    }
}
