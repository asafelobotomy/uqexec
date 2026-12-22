import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Uqexec
import "logic.js" as Logic

// The installed Windows apps, the Install button and the way to uQexec's settings.
Rectangle {
    id: list
    property string currentId
    property bool settingsOpen
    signal picked(string id)
    signal installClicked()
    signal settingsClicked()
    color: Theme.surface

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.gapOut
        spacing: Theme.gap

        RowLayout {
            Layout.fillWidth: true
            Image {
                source: "qrc:/qt/qml/Uqexec/icons/uqexec.svg"
                sourceSize: Qt.size(28, 28)
            }
            Label {
                text: "Windows apps"
                color: Theme.text
                font.pointSize: Theme.headingSize * 0.8
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            IconButton {
                iconName: "settings"
                tip: "uQexec settings"
                size: 34
                active: list.settingsOpen
                onClicked: list.settingsClicked()
            }
        }

        PillButton {
            Layout.fillWidth: true
            primary: true
            iconName: "plus"
            text: "Install a Windows program"
            enabled: !App.installing
            onClicked: list.installClicked()
        }

        ListView {
            id: view
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: App.apps
            ScrollBar.vertical: UqScrollBar {}
            delegate: AbstractButton {
                id: row
                required property var modelData
                readonly property bool selected: !list.settingsOpen && modelData.id === list.currentId
                width: ListView.view.width - ListView.view.ScrollBar.vertical.room
                height: 58
                hoverEnabled: true
                Accessible.name: modelData.name
                onClicked: list.picked(modelData.id)
                background: UqPick { selected: row.selected; hovered: row.hovered }
                leftPadding: 10
                rightPadding: 10
                contentItem: RowLayout {
                    spacing: 10
                    Image {
                        readonly property string url: row.modelData.entries.length ? App.iconUrl(row.modelData.entries[0].icon || "") : ""
                        source: url !== "" ? url : "qrc:/qt/qml/Uqexec/icons/uqexec.svg"
                        sourceSize: Qt.size(32, 32)
                        Layout.preferredWidth: 32
                        Layout.preferredHeight: 32
                        smooth: true
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Label {
                            textFormat: Text.PlainText
                            text: row.modelData.name
                            color: row.selected ? Theme.selectText : Theme.text
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            textFormat: Text.PlainText
                            text: Logic.appLine(row.modelData)
                            color: row.selected ? Theme.selectText : (Logic.avFlagged(row.modelData) ? Theme.error : Theme.textMuted)
                            font.pointSize: Theme.smallSize
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                width: parent.width - 20
                visible: view.count === 0
                text: "No Windows apps yet. Install one, or open an .exe or .msi file from your file manager."
                color: Theme.textMuted
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }
}
