// uQexec's page in uQ Settings (docs/settings-pages.md in the uQ repository), laid out like
// Settings' own pages (uq_api = 2). Every read and change is a `uqexec` command declared in
// page.toml; all text goes through UqLabel. The pure parts live in logic.js.
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.uq.settings
import "logic.js" as Logic

SettingsPage {
    id: page

    property var ctx
    property string highlight
    /// What the last reads said: null until the first answer.
    property var config: null
    /// The rows that aren't at their default: Settings marks them and puts one back.
    readonly property var changedSettings: Logic.changed(page.config)
    property string configError: ""
    property var apps: []
    property var doctor: null
    /// The key whose change is running ("" when none), and what each change said, by key.
    property string workingKey: ""
    property var notes: ({})
    property bool dead: false
    property var watches: []
    readonly property bool ready: config !== null && workingKey === ""
    readonly property color errorColor: (ctx && ctx.theme.colors && ctx.theme.colors.error) || "red"
    readonly property color mutedColor: (ctx && ctx.theme.colors && ctx.theme.colors.text_muted) || "gray"
    readonly property string appId: "io.github.asafelobotomy.uqexec.desktop"

    pageId: "uqexec"

    Component.onDestruction: dead = true

    onCtxChanged: {
        if (!ctx)
            return;
        page.watches.push(ctx.command.watch("config", r => {
            if (page.dead)
                return;
            const c = Logic.parseConfig(r);
            page.configError = c.ok ? "" : c.error;
            if (c.ok)
                page.config = c.values;
        }));
        page.watches.push(ctx.command.watch("apps", r => {
            if (!page.dead)
                page.apps = Logic.parseApps(r);
        }));
        ctx.command.run("doctor", [], r => {
            if (!page.dead)
                page.doctor = Logic.parseDoctor(r);
        });
    }

    function resetSetting(settingId) {
        const [key, value] = Logic.resetArgs(page.config, settingId);
        page.setKey(key, value);
    }

    function value(key) {
        return page.config ? page.config[key] : undefined;
    }

    function finish(key, r) {
        if (page.dead)
            return;
        page.workingKey = "";
        page.notes = Logic.noteFor(page.notes, key, r);
    }

    /// One change; the watched read shows the new value when the file changes.
    function setKey(key, value) {
        if (!ctx || page.workingKey !== "")
            return;
        page.workingKey = key;
        ctx.command.run("config-set", [key, value], r => page.finish(key, r));
    }

    function removeApp(id) {
        if (!ctx || page.workingKey !== "")
            return;
        page.workingKey = "apps";
        ctx.command.run("remove", [id], r => page.finish("apps", r));
    }

    /// A switch row for one on/off default.
    component Toggle: SwitchRow {
        required property string key
        settingId: key
        highlight: page.highlight
        value: page.value(key) === "on"
        enabled: page.ready
        onChosen: v => page.setKey(key, v ? "on" : "off")
    }

    /// A note under a card: the first failure among `keys`.
    component Note: UqLabel {
        property var keys: []
        visible: text !== ""
        text: keys.map(k => page.notes[k] || "").filter(t => t !== "")[0] || ""
        color: page.errorColor
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }

    headerItems: [
        QQC2.Button {
            text: "Open uQexec"
            onClicked: page.ctx.openApp(page.appId)
        }
    ]

    banners: [
        ErrorCard {
            visible: page.configError !== ""
            title: "Couldn't read uQexec's settings"
            detail: page.configError
        }
    ]

    SettingsTab {
        title: "Windows apps"
        iconName: "io.github.asafelobotomy.uqexec"

        SettingsCard {
            title: "Installed Windows apps"
            iconName: "application-x-ms-dos-executable"
            help: "Open a .exe or .msi file from Files to install it. Each app gets its own Windows folder and sandbox."

            SettingRow {
                settingId: "apps"
                label: Logic.appCount(page.apps.length)
                iconName: "application-x-ms-dos-executable"
                highlight: page.highlight
            }
            Repeater {
                model: page.apps
                delegate: SettingRow {
                    required property var modelData
                    settingId: "app-" + modelData.id
                    label: modelData.name
                    iconName: "application-x-executable"
                    help: modelData.line
                    highlight: page.highlight
                    QQC2.Button {
                        text: "Remove"
                        enabled: page.workingKey === ""
                        onClicked: page.removeApp(modelData.id)
                    }
                }
            }
            Note { keys: ["apps"] }
        }

        SettingsCard {
            title: "New apps"
            iconName: "system-run"
            help: "What a newly installed app starts with. Each app can change these on its own page in uQexec."

            SettingRow {
                settingId: "runner"
                label: "New apps run on"
                iconName: "system-run"
                highlight: page.highlight
                UqComboBox {
                    model: Logic.RUNNER_LABELS
                    enabled: page.ready
                    currentIndex: Logic.indexOf(Logic.RUNNERS, page.value("runner"))
                    onActivated: i => page.setKey("runner", Logic.RUNNERS[i])
                }
                HelpTip { tip: "Wine is Arch's own Wine and suits most apps. Proton runs through umu-launcher and suits games." }
            }
            SettingRow {
                settingId: "proton"
                label: "Proton version"
                iconName: "applications-games"
                highlight: page.highlight
                QQC2.TextField {
                    id: proton
                    placeholderText: "UMU-Proton"
                    text: page.value("proton") || ""
                    Layout.preferredWidth: 180
                    onAccepted: saveProton.clicked()
                }
                QQC2.Button {
                    id: saveProton
                    text: "Save"
                    enabled: page.ready && /^(UMU-Proton|GE-Proton[A-Za-z0-9._-]{0,40})$/.test(proton.text)
                             && proton.text !== page.value("proton")
                    onClicked: page.setKey("proton", proton.text)
                }
            }
            Note { keys: ["runner", "proton"] }
        }

        SettingsCard {
            title: "Virus check"
            iconName: "security-high"
            help: "oysterAV looks at every installer and program before Wine runs it, at what each install leaves, and at what an app adds before it starts again."

            SettingRow {
                settingId: "virus_check"
                label: "When oysterAV finds a threat"
                iconName: "security-high"
                highlight: page.highlight
                UqComboBox {
                    model: Logic.AV_LABELS
                    enabled: page.ready
                    currentIndex: Math.max(0, Logic.indexOf(Logic.AV_MODES, page.value("virus_check") || "block"))
                    onActivated: i => page.setKey("virus_check", Logic.AV_MODES[i])
                }
                HelpTip { tip: "Block also stops anything oysterAV couldn't check. A flagged app doesn't start and gets no new permission or certificate until it checks clean." }
            }
            Note { keys: ["virus_check"] }
        }

        SettingsCard {
            title: "Folders new apps see"
            iconName: "folder"
            help: "Everything else in your home folder stays hidden from Windows apps."

            SettingRow {
                settingId: "folders"
                label: "Shown to new apps as drive Z:"
                iconName: "drive-harddisk"
                highlight: page.highlight
            }
            Repeater {
                model: Logic.FOLDERS
                delegate: SwitchRow {
                    required property string modelData
                    required property int index
                    settingId: "folder-" + modelData
                    label: Logic.FOLDER_LABELS[index]
                    iconName: modelData === "desktop" ? "user-desktop" : "folder-" + modelData
                    highlight: page.highlight
                    value: Logic.folderList(page.value("folders")).indexOf(modelData) >= 0
                    enabled: page.ready
                    onChosen: v => page.setKey("folders", Logic.toggledFolders(page.value("folders"), modelData, v))
                }
            }
            Note { keys: ["folders"] }
        }

        SettingsCard {
            title: "What new apps may use"
            iconName: "security-medium"

            Toggle { key: "network"; label: "Internet and local network"; iconName: "network-wired" }
            Toggle { key: "sound"; label: "Sound"; iconName: "audio-volume-high" }
            Toggle { key: "gpu"; label: "Graphics acceleration"; iconName: "video-display" }
            Toggle { key: "input"; label: "Game controllers"; iconName: "input-gaming" }
            Toggle { key: "portals"; label: "Desktop services (links, notifications)"; iconName: "preferences-desktop-notification" }
            Toggle { key: "drives"; label: "Removable drives"; iconName: "drive-removable-media" }
            Toggle { key: "camera"; label: "Cameras"; iconName: "camera-web" }
            Toggle { key: "serial"; label: "USB serial devices"; iconName: "drive-removable-media-usb" }
            Toggle {
                key: "home"
                label: "Whole home folder"
                iconName: "user-home"
                HelpTip { tip: "Lets apps read and change every file in your home folder, settings and keys included. Leave off unless an app needs it." }
            }
            Note { keys: Logic.SWITCHES }
        }

        SettingsCard {
            title: "What uQexec uses"
            iconName: "dialog-information"

            SettingRow {
                settingId: "doctor"
                label: page.doctor ? page.doctor.summary : "Checking…"
                iconName: "dialog-information"
                highlight: page.highlight
            }
        }
    }
}
