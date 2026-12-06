import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Uqexec

// What the right side shows before any Windows app is installed.
Item {
    id: empty
    signal installClicked()
    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 80, 460)
        spacing: 14
        Image {
            Layout.alignment: Qt.AlignHCenter
            source: "qrc:/qt/qml/Uqexec/icons/uqexec.svg"
            sourceSize: Qt.size(96, 96)
        }
        Label {
            Layout.fillWidth: true
            text: "Run Windows programs like any other app"
            color: Theme.text
            font.pointSize: Theme.headingSize
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
        }
        Label {
            Layout.fillWidth: true
            text: "Open an installer (.exe or .msi) and uQexec installs it into its own sandbox, "
                + "then puts it in your app menu with its icon. Each app gets its own Windows "
                + "folder and only sees the folders you allow."
            color: Theme.textMuted
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
        }
        PillButton {
            Layout.alignment: Qt.AlignHCenter
            primary: true
            iconName: "plus"
            text: "Install a Windows program"
            enabled: !App.installing
            onClicked: empty.installClicked()
        }
    }
}
