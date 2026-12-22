import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Uqexec
import "logic.js" as Logic

// What one app may see and reach, Flatseal-style: the folders it sees and a switch for each
// kind of access. `perms` is the app's (or the defaults'); `apply(assignment)` changes one.
ColumnLayout {
    id: view
    property var perms: ({})
    property var apply: function (assignment) { return ""; }
    /// What a new install has, to mark what differs; null for one app's own permissions.
    property var standard: null
    signal failed(string text)
    /// Put the folders back to `standard`'s.
    signal foldersBack()
    spacing: 10

    component Mark: UqChangedMark {
        on: Theme.tokens.highlightChanged !== false
        accent: Theme.accent
        radius: Theme.radius
    }

    function change(assignment) {
        const e = view.apply(assignment);
        if (e !== "")
            view.failed(e);
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Label { Layout.fillWidth: true; textFormat: Text.PlainText; text: "Folders it can see"; color: Theme.text; font.weight: Font.DemiBold }
        Mark {
            changed: view.standard !== null && (view.perms.folders || []).slice().sort().join() !== (view.standard.folders || []).slice().sort().join()
            defaultText: view.standard ? (App.folderChoices.filter(c => view.standard.folders.indexOf(c.key) >= 0).map(c => c.label).join(", ") || "None") : ""
            settingName: "Folders it can see"
            onPutBack: view.foldersBack()
        }
    }
    Label {
        Layout.fillWidth: true
        visible: view.perms.home === true
        text: "It sees your whole home folder (switch it off below to choose folders)."
        color: Theme.warning
        wrapMode: Text.Wrap
    }
    Flow {
        Layout.fillWidth: true
        spacing: 6
        visible: view.perms.home !== true
        Repeater {
            model: App.folderChoices
            delegate: AbstractButton {
                id: chip
                required property var modelData
                readonly property bool on: (view.perms.folders || []).indexOf(modelData.key) >= 0
                hoverEnabled: true
                checkable: true
                checked: on
                implicitHeight: 32
                implicitWidth: chipLabel.implicitWidth + 28
                Accessible.name: modelData.label
                onClicked: view.change("folders" + (on ? "-=" : "+=") + modelData.key)
                background: UqPick { selected: chip.on; hovered: chip.hovered; radius: height / 2; rest: Theme.surfaceAlt }
                contentItem: Label {
                    id: chipLabel
                    textFormat: Text.PlainText
                    text: (chip.on ? "✓ " : "") + chip.modelData.label
                    color: chip.on ? Theme.selectText : Theme.text
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
        Repeater {
            model: (view.perms.folders || []).filter(f => f.startsWith("/"))
            delegate: AbstractButton {
                id: extra
                required property string modelData
                hoverEnabled: true
                implicitHeight: 32
                implicitWidth: extraLabel.implicitWidth + 28
                ToolTip.visible: hovered
                // "<" + U+2060: this control would take text that looks like HTML as HTML.
                ToolTip.text: "Stop sharing " + modelData.replace(/</g, "<\u2060")
                onClicked: view.change("folders-=" + modelData)
                background: UqPick { selected: true; hovered: extra.hovered; radius: height / 2 }
                contentItem: Label {
                    id: extraLabel
                    textFormat: Text.PlainText
                    text: "✓ " + extra.modelData
                    color: Theme.selectText
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
        PillButton {
            implicitHeight: 32
            iconName: "folder"
            text: "Add a folder"
            onClicked: folderDialog.open()
        }
    }

    Label { textFormat: Text.PlainText; text: "Access"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6 }
    Repeater {
        model: Logic.SWITCHES
        delegate: RowLayout {
            required property var modelData
            Layout.fillWidth: true
            spacing: 10
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label { textFormat: Text.PlainText; text: modelData.label; color: Theme.text }
                Label {
                    textFormat: Text.PlainText
                    text: modelData.hint
                    color: Theme.textMuted
                    font.pointSize: Theme.smallSize
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
            Mark {
                changed: view.standard !== null && view.perms[modelData.key] !== view.standard[modelData.key]
                defaultText: view.standard && view.standard[modelData.key] ? "On" : "Off"
                settingName: modelData.label
                onPutBack: view.change(modelData.key + "=" + (view.standard[modelData.key] ? "on" : "off"))
            }
            ThemedSwitch {
                checked: view.perms[modelData.key] === true
                Accessible.name: modelData.label
                onToggled: view.change(modelData.key + "=" + (checked ? "on" : "off"))
            }
        }
    }

    FolderDialog {
        id: folderDialog
        title: "Share a folder with the app"
        onAccepted: view.change("folders+=" + decodeURIComponent(String(selectedFolder).replace(/^file:\/\//, "")))
    }
}
