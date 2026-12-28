import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Uqexec
import "logic.js" as Logic

// One Windows app: its programs in the menu, what it runs on, its sandbox, Windows' own tools,
// and removing it.
UqScrollView {
    id: page
    property string appId
    // Read again whenever the list is (a check or a trust that ran on its own ended).
    readonly property var app: App.apps.length >= 0 ? App.app(appId) : ({})
    signal toast(string text)
    signal removed()
    contentWidth: availableWidth
    // Said here because the dialogs below are items too: a ScrollView works its height out itself
    // only while it holds one item, and the page couldn't scroll.
    contentHeight: body.implicitHeight
    clip: true

    function report(e) { if (e !== "") page.toast("Couldn't change it: " + e); }

    ColumnLayout {
        id: body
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
                Label { textFormat: Text.PlainText; text: page.app.name || ""; color: Theme.text; font.pointSize: Theme.headingSize; elide: Text.ElideRight; Layout.fillWidth: true }
                RowLayout {
                    spacing: 4
                    Label { textFormat: Text.PlainText; text: "Windows app · " + page.app.id; color: Theme.textMuted; font.pointSize: Theme.smallSize }
                    UqCopy { copyText: page.app.id || "" }
                }
                Label {
                    visible: !Logic.avFlagged(page.app)
                    textFormat: Text.PlainText
                    text: Logic.avLine(page.app, page.now, App.config.virus_check)
                    color: Theme.textMuted
                    font.pointSize: Theme.smallSize
                }
            }
        }

        // oysterAV flagged a file of this app (avcheck.h): what, and the way back.
        Rectangle {
            visible: Logic.avFlagged(page.app)
            Layout.fillWidth: true
            implicitHeight: avCol.implicitHeight + 24
            radius: Theme.radiusControl
            color: Theme.surface
            border.color: Theme.error
            ColumnLayout {
                id: avCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    Label { textFormat: Text.PlainText; text: Logic.avThreatText(page.app); color: Theme.error; font.weight: Font.DemiBold; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    UqCopy { copyText: (page.app.av && page.app.av.threats || []).map(t => t.name + "  " + t.path).join("\n") }
                }
                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: App.config.virus_check === "block"
                          ? "It won't start, and gets no new permission or certificate, until oysterAV checks it clean. Quarantine the file in oysterAV and check again, or remove the app."
                          : "Virus check is set to Warn, so it still starts. Quarantine the file in oysterAV and check again, or remove the app."
                    color: Theme.textMuted
                    font.pointSize: Theme.smallSize
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    spacing: 6
                    PillButton { iconName: "check"; text: avPoll.running ? "Checking…" : "Check again"; primary: true; enabled: !avPoll.running; onClicked: page.checkAgain() }
                    PillButton { iconName: "trash"; text: "Remove " + (page.app.name || ""); onClicked: confirm.get().open() }
                }
            }
        }

        Label { textFormat: Text.PlainText; text: "In your app menu"; color: Theme.text; font.weight: Font.DemiBold }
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
                        Label { textFormat: Text.PlainText; text: modelData.name; color: Theme.text; elide: Text.ElideRight; Layout.fillWidth: true }
                        Label { textFormat: Text.PlainText; text: modelData.exe; color: Theme.textMuted; font.pointSize: Theme.smallSize; elide: Text.ElideMiddle; Layout.fillWidth: true }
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
            onClicked: programDialog.get().open()
        }

        Label { textFormat: Text.PlainText; text: "Runs on"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6 }
        GridLayout {
            columns: 2
            columnSpacing: 12
            rowSpacing: 8
            Label { textFormat: Text.PlainText; text: "Runner"; color: Theme.text }
            UqCombo {
                Layout.preferredWidth: 240
                model: ["Wine (apps)", "Proton (games)"]
                currentIndex: page.app.runner === "proton" ? 1 : 0
                onActivated: i => page.report(App.set(page.appId, "runner", i === 1 ? "proton" : "wine"))
            }
            Label { textFormat: Text.PlainText; text: "Windows"; color: Theme.text }
            UqCombo {
                Layout.preferredWidth: 240
                model: ["XWayland (works everywhere)", "Wayland (sharper, newer)"]
                currentIndex: page.app.display === "wayland" ? 1 : 0
                onActivated: i => page.report(App.set(page.appId, "display", i === 1 ? "wayland" : "auto"))
            }
            Label { textFormat: Text.PlainText; text: "Proton version"; color: Theme.text; visible: page.app.runner === "proton" }
            TextField {
                visible: page.app.runner === "proton"
                Layout.preferredWidth: 240
                placeholderText: (App.config.proton || "UMU-Proton") + " (default)"
                Accessible.name: "Proton version"
                text: page.app.proton || ""
                color: Theme.text
                background: Rectangle { color: Theme.bg; radius: Theme.radiusControl; border.color: Theme.border }
                onEditingFinished: page.report(App.set(page.appId, "proton", text))
            }
        }

        Label { textFormat: Text.PlainText; text: "Graphics"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6; visible: graphicsView.visible }
        GraphicsView {
            id: graphicsView
            Layout.fillWidth: true
            visible: !page.app.perms || page.app.perms.gpu === true
            graphics: page.app.graphics || ({})
            apply: function (key, value) { return App.set(page.appId, key, value); }
            onFailed: t => page.report(t)
        }

        Label { textFormat: Text.PlainText; text: "Sandbox"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6 }
        PermsView {
            Layout.fillWidth: true
            perms: page.app.perms || ({})
            apply: function (a) { return App.setPerm(page.appId, a); }
            onFailed: t => page.report(t)
        }

        // Certificates the app could have Linux trust (certstore.h): the one uQexec made for its
        // local HTTPS server, and roots the app added to its own Windows trust list.
        ColumnLayout {
            id: certs
            property var list: []
            function check() { certs.list = App.certs(page.appId); }
            Component.onCompleted: check()
            Connections { target: page; function onAppIdChanged() { certs.check(); } }
            visible: list.length > 0
            Layout.fillWidth: true
            Layout.topMargin: 6
            spacing: 8
            Label { textFormat: Text.PlainText; text: "Certificates"; color: Theme.text; font.weight: Font.DemiBold }
            Label {
                Layout.fillWidth: true
                text: "Inside its sandbox the app trusts these. Linux apps (browsers, OBS) only do once you say so."
                color: Theme.textMuted
                wrapMode: Text.Wrap
            }
            Repeater {
                model: certs.list
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 10
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { textFormat: Text.PlainText; text: modelData.name; color: Theme.text; elide: Text.ElideRight; Layout.fillWidth: true }
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: Logic.certSummary(modelData)
                            color: modelData.broad ? Theme.warning : Theme.textMuted
                            font.pointSize: Theme.smallSize
                            wrapMode: Text.Wrap
                        }
                    }
                    PillButton {
                        iconName: modelData.trusted ? "close" : "check"
                        text: modelData.trusted ? "Stop trusting" : (modelData.broad ? "Trust anyway…" : "Trust in browsers and OBS")
                        onClicked: {
                            if (!modelData.trusted && modelData.broad) {
                                const ask = broadConfirm.get();
                                ask.cert = modelData;
                                ask.open();
                            } else {
                                page.trust(modelData.thumbprint, !modelData.trusted);
                            }
                        }
                    }
                }
            }
            // The password prompt runs on its own: look again for a while after a click.
            Timer {
                id: certPoll
                property int left: 0
                interval: 2000
                repeat: true
                onTriggered: { certs.check(); if (--left <= 0) stop(); }
            }
        }

        Label { textFormat: Text.PlainText; text: "Windows tools"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6 }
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
            PillButton { iconName: "trash"; text: "Remove " + (page.app.name || ""); onClicked: confirm.get().open() }
        }
    }

    property double now: Date.now()
    Timer { interval: 30000; running: page.visible; repeat: true; onTriggered: page.now = Date.now() }
    // `uqexec check --all` runs on its own: read the app again for a while.
    function checkAgain() {
        App.checkApp(page.appId);
        avPoll.left = 30;
        avPoll.restart();
    }
    Timer {
        id: avPoll
        property int left: 0
        interval: 2000
        repeat: true
        onTriggered: {
            App.refresh();
            page.now = Date.now();
            if (--left <= 0 || !Logic.avFlagged(page.app))
                stop();
        }
    }

    function trust(thumbprint, on) {
        App.trustCert(page.appId, thumbprint, on);
        certPoll.left = 30;
        certPoll.restart();
    }

    Lazy {
        id: broadConfirm
        Popup {
            id: broadBox
            property var cert: ({})
            parent: Overlay.overlay
            anchors.centerIn: parent
            modal: true
            padding: 20
            width: 460
            background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.border }
            contentItem: ColumnLayout {
                spacing: 12
                Label { textFormat: Text.PlainText; text: "Trust " + (broadBox.cert.name || "") + "?"; color: Theme.text; font.pointSize: Theme.headingSize * 0.8 }
                Label {
                    Layout.fillWidth: true
                    text: "This certificate isn't limited to the app's own addresses: whoever holds its key could pretend to be any website, your bank included, to every app on this computer. Only trust it if you know why the app needs it."
                    color: Theme.textMuted
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    Item { Layout.fillWidth: true }
                    PillButton { text: "Don't trust"; primary: true; onClicked: broadBox.close() }
                    PillButton {
                        text: "Trust anyway"
                        onClicked: { page.trust(broadBox.cert.thumbprint, true); broadBox.close(); }
                    }
                }
            }
        }
    }

    Lazy {
        id: programDialog
        FileDialog {
            title: "Pick a program of " + (page.app.name || "")
            currentFolder: App.driveUrl(page.appId)
            nameFilters: ["Programs (*.exe *.EXE)"]
            onAccepted: page.report(App.addProgram(page.appId, selectedFile))
        }
    }

    Lazy {
        id: confirm
        Popup {
            id: confirmBox
            parent: Overlay.overlay
            anchors.centerIn: parent
            modal: true
            padding: 20
            width: 440
            background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.border }
            contentItem: ColumnLayout {
                spacing: 12
                Label { textFormat: Text.PlainText; text: "Remove " + (page.app.name || "") + "?"; color: Theme.text; font.pointSize: Theme.headingSize * 0.8 }
                Label {
                    Layout.fillWidth: true
                    text: "Its menu entries go, and its folder (the Windows programs and anything saved inside them) moves to the trash. Files in your own folders stay."
                    color: Theme.textMuted
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    Item { Layout.fillWidth: true }
                    PillButton { text: "Keep it"; onClicked: confirmBox.close() }
                    PillButton {
                        primary: true
                        text: "Remove"
                        onClicked: {
                            const e = App.remove(page.appId);
                            confirmBox.close();
                            if (e !== "") page.report(e); else page.removed();
                        }
                    }
                }
            }
        }
    }
}
