import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Uqexec

// uQexec's own settings: what new apps start with, and whether everything it needs is installed.
UqScrollView {
    id: view
    signal toast(string text)
    signal showKeys()
    contentWidth: availableWidth
    clip: true

    function report(e) { if (e !== "") view.toast("Couldn't change it: " + e); }
    function permsOf(c) {
        return {
            folders: c.folderList || [],
            home: c.home === "on", network: c.network === "on", display: c.display === "on",
            sound: c.sound === "on", gpu: c.gpu === "on", input: c.input === "on",
            portals: c.portals === "on", drives: c.drives === "on",
            camera: c.camera === "on", serial: c.serial === "on"
        };
    }
    readonly property var defaults: permsOf(App.config)

    /// Marks a setting that isn't at its default, and puts it back.
    component Mark: UqChangedMark {
        property string key
        on: Theme.tokens.highlightChanged !== false
        changed: String(App.config[key] ?? "") !== String(App.configDefaults[key] ?? "")
        accent: Theme.accent
        radius: Theme.radius
        onPutBack: view.report(App.setConfig(key, App.configDefaults[key]))
    }

    ColumnLayout {
        width: view.availableWidth - 2 * Theme.gapOut
        x: Theme.gapOut
        spacing: 14

        Label { Layout.topMargin: Theme.gapOut; textFormat: Text.PlainText; text: "Settings"; color: Theme.text; font.pointSize: Theme.headingSize }
        Label { textFormat: Text.PlainText; text: "New apps run on"; color: Theme.text; font.weight: Font.DemiBold }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            UqCombo {
                Layout.preferredWidth: 280
                model: ["Wine (best for apps)", "Proton (best for games)"]
                currentIndex: App.config.runner === "proton" ? 1 : 0
                onActivated: i => view.report(App.setConfig("runner", i === 1 ? "proton" : "wine"))
            }
            Mark { key: "runner"; defaultText: "Wine (best for apps)"; settingName: "New apps run on" }
            Item { Layout.fillWidth: true }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label { textFormat: Text.PlainText; text: "Proton for apps on Proton"; color: Theme.text }
            TextField {
                Layout.preferredWidth: 220
                Accessible.name: "Proton for apps on Proton"
                text: App.config.proton || ""
                color: Theme.text
                background: Rectangle { color: Theme.bg; radius: Theme.radiusControl; border.color: Theme.border }
                onEditingFinished: view.report(App.setConfig("proton", text))
            }
            Mark { key: "proton"; defaultText: App.configDefaults.proton; settingName: "Proton for apps on Proton" }
            Item { Layout.fillWidth: true }
        }
        Label {
            Layout.fillWidth: true
            text: "UMU-Proton is kept up to date by umu-launcher. GE-Proton takes the newest GE build; a version name (GE-Proton10-34) or a folder pins one."
            color: Theme.textMuted
            font.pointSize: Theme.smallSize
            wrapMode: Text.Wrap
        }

        Label { textFormat: Text.PlainText; text: "Virus check (oysterAV)"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6 }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            UqCombo {
                Layout.preferredWidth: 360
                model: ["Block threats and anything unchecked", "Warn only", "Off"]
                currentIndex: App.config.virus_check === "warn" ? 1 : App.config.virus_check === "off" ? 2 : 0
                onActivated: i => view.report(App.setConfig("virus_check", ["block", "warn", "off"][i]))
            }
            Mark { key: "virus_check"; defaultText: "Block threats and anything unchecked"; settingName: "Virus check" }
            Item { Layout.fillWidth: true }
        }
        Label {
            Layout.fillWidth: true
            text: "oysterAV looks at every installer and program before Wine runs it, at what each install leaves, and at the files an app adds or changes before it starts again. A flagged app gets no new permission or certificate. Block also stops anything oysterAV couldn't check."
            color: Theme.textMuted
            font.pointSize: Theme.smallSize
            wrapMode: Text.Wrap
        }

        Label { textFormat: Text.PlainText; text: "New apps' sandbox"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6 }
        PermsView {
            Layout.fillWidth: true
            perms: view.defaults
            standard: view.permsOf(App.configDefaults)
            onFoldersBack: view.report(App.setConfig("folders", App.configDefaults.folders))
            apply: function (a) {
                const eq = a.indexOf("=");
                const key = a.substring(0, eq).replace(/[+-]$/, "");
                if (key !== "folders")
                    return App.setConfig(key, a.substring(eq + 1));
                const now = (App.config.folderList || []).slice();
                const item = a.substring(eq + 1);
                const next = a.charAt(eq - 1) === "-" ? now.filter(f => f !== item) : now.concat(now.indexOf(item) < 0 ? [item] : []);
                return App.setConfig("folders", next.join(","));
            }
            onFailed: t => view.report(t)
        }

        Label { textFormat: Text.PlainText; text: "What uQexec uses"; color: Theme.text; font.weight: Font.DemiBold; Layout.topMargin: 6 }
        Repeater {
            model: [
                { key: "wine", label: "Wine", pkg: "wine" },
                { key: "umu-run", label: "umu-launcher (Proton)", pkg: "umu-launcher" },
                { key: "bwrap", label: "bubblewrap (the sandbox)", pkg: "bubblewrap" },
                { key: "xdg-dbus-proxy", label: "Desktop services filter", pkg: "xdg-dbus-proxy" },
                { key: "wrestool", label: "Icon reader", pkg: "icoutils" },
                { key: "oyst-cli", label: "oysterAV (virus check)", hint: "install oysterAV (AUR: oysterav)" }
            ]
            delegate: RowLayout {
                required property var modelData
                readonly property bool ok: App.doctor[modelData.key] === true
                spacing: 8
                Label { textFormat: Text.PlainText; text: ok ? "✓" : "✕"; color: ok ? Theme.success : Theme.error }
                Label { textFormat: Text.PlainText; text: modelData.label; color: Theme.text }
                Label { visible: !ok; textFormat: Text.PlainText; text: "missing: " + (modelData.hint || "sudo pacman -S " + modelData.pkg); color: Theme.textMuted; font.pointSize: Theme.smallSize }
            }
        }
        PillButton {
            Layout.topMargin: 6
            text: "Keyboard shortcuts"
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: "F1"
            onClicked: view.showKeys()
        }
        Label {
            Layout.bottomMargin: Theme.gapOut
            textFormat: Text.PlainText
            text: "uQexec " + App.version
            color: Theme.textMuted
            font.pointSize: Theme.smallSize
        }
    }
}
