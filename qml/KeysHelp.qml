import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Uqexec

// The list of keyboard shortcuts (F1, or Keyboard shortcuts in the settings). Esc closes it; the
// arrow keys, Page Up and Page Down scroll it. What it lists is checked against Main.qml's
// Shortcuts by tests/gui/keys.test.mjs.
Popup {
    id: pop
    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 0
    parent: Overlay.overlay
    width: Math.min(540, Overlay.overlay ? Overlay.overlay.width - 40 : 540)
    height: Math.min(300, Overlay.overlay ? Overlay.overlay.height - 40 : 300)
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onOpened: flick.forceActiveFocus()
    background: Rectangle {
        color: Theme.surface
        radius: Theme.radius
        border.color: Theme.border
    }

    /// Each group: a title and rows of [keys, what they do]. Keys are separated by two spaces.
    readonly property var groups: [
        { title: "Apps", rows: [
            ["Ctrl+O", "Install a Windows program"],
            ["Ctrl+Down  Ctrl+Up", "Next and previous app"]] },
        { title: "Window", rows: [
            ["Ctrl+,", "Settings, and back to the apps"],
            ["Escape", "From the settings back to the apps"],
            ["F1", "This list"],
            ["Ctrl+Q", "Quit"]] }
    ]

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Label {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                Layout.margins: 18
                text: "Keyboard shortcuts"
                font.pointSize: Theme.bodySize + 3
                font.weight: Font.DemiBold
                color: Theme.text
            }
            IconButton {
                Layout.rightMargin: 10
                iconName: "close"
                tip: "Close"
                size: 32
                onClicked: pop.close()
            }
        }
        Flickable {
            id: flick
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentHeight: list.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: UqScrollBar {}
            function by(d) {
                contentY = Math.max(0, Math.min(Math.max(0, contentHeight - height), contentY + d));
            }
            Keys.onUpPressed: by(-48)
            Keys.onDownPressed: by(48)
            Keys.onPressed: ev => {
                if (ev.key === Qt.Key_PageDown || ev.key === Qt.Key_PageUp) {
                    by(ev.key === Qt.Key_PageDown ? height - 40 : 40 - height);
                    ev.accepted = true;
                }
            }
            ColumnLayout {
                id: list
                width: flick.width
                spacing: 2
                Repeater {
                    model: pop.groups
                    delegate: ColumnLayout {
                        id: group
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.leftMargin: 18
                        Layout.rightMargin: 22
                        spacing: 2
                        Label {
                            textFormat: Text.PlainText
                            Layout.topMargin: 12
                            Layout.bottomMargin: 4
                            text: group.modelData.title
                            color: Theme.accent
                            font.weight: Font.DemiBold
                        }
                        Repeater {
                            model: group.modelData.rows
                            delegate: RowLayout {
                                id: line
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 6
                                Accessible.role: Accessible.StaticText
                                Accessible.name: line.modelData[1] + ": " + line.modelData[0].replace(/  /g, ", ")
                                Label {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    text: line.modelData[1]
                                    color: Theme.text
                                    elide: Text.ElideRight
                                }
                                Repeater {
                                    model: line.modelData[0].split("  ")
                                    delegate: Rectangle {
                                        id: chip
                                        required property string modelData
                                        implicitWidth: key.implicitWidth + 14
                                        implicitHeight: key.implicitHeight + 6
                                        radius: 5
                                        color: Theme.surfaceAlt
                                        border.color: Theme.border
                                        Label {
                                            textFormat: Text.PlainText
                                            id: key
                                            anchors.centerIn: parent
                                            text: chip.modelData
                                            color: Theme.text
                                            font.family: Theme.fontMono
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                Item { implicitHeight: 14 }
            }
        }
    }
}
