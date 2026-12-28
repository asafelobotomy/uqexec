import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Uqexec
import "logic.js" as Logic

// How one app is drawn: its graphics card, the frame rate display and upscaling (graphics.h).
// `apply(key, value)` changes one and returns what went wrong.
ColumnLayout {
    id: view
    property var graphics: ({})
    property var apply: function (key, value) { return ""; }
    signal failed(string text)
    readonly property var cards: App.cards
    readonly property bool twoCards: (cards.builtin || "") !== "" && (cards.discrete || "") !== ""
    readonly property bool upscaling: (graphics.upscale || "off") !== "off"
    spacing: 10

    function change(key, value) {
        const e = view.apply(key, value);
        if (e !== "")
            view.failed(e);
    }

    component Hint: Label {
        Layout.fillWidth: true
        textFormat: Text.PlainText
        color: Theme.textMuted
        font.pointSize: Theme.smallSize
        wrapMode: Text.Wrap
    }
    component Missing: Hint {
        property string program
        visible: App.doctor[program] !== true
        text: "missing: sudo pacman -S " + program
        color: Theme.warning
    }
    component Choice: RowLayout {
        id: choice
        property string label
        property string hint
        property string key
        property var values: []
        property var labels: []
        property string current
        Layout.fillWidth: true
        spacing: 10
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label { textFormat: Text.PlainText; text: choice.label; color: Theme.text }
            Hint { text: choice.hint; visible: text !== "" }
        }
        UqCombo {
            Layout.preferredWidth: 240
            Accessible.name: choice.label
            model: choice.labels
            currentIndex: Math.max(0, choice.values.indexOf(choice.current))
            onActivated: i => view.change(choice.key, choice.values[i])
        }
    }

    Choice {
        visible: view.twoCards
        label: "Graphics card"
        hint: "Automatic starts games on the " + (view.cards.discrete || "") + " card and leaves the rest to the program."
        key: "card"
        values: ["auto", "builtin", "discrete"]
        labels: Logic.cardLabels(view.cards)
        current: view.graphics.card || "auto"
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label { textFormat: Text.PlainText; text: "Frame rate display"; color: Theme.text }
            Hint { text: "MangoHud shows the frame rate and how busy the graphics card is, over the program." }
            Missing { program: "mangohud" }
        }
        ThemedSwitch {
            checked: view.graphics.overlay === true
            Accessible.name: "Frame rate display"
            onToggled: view.change("overlay", checked ? "on" : "off")
        }
    }
    Choice {
        label: "Upscaling (experimental)"
        hint: "The program draws a smaller picture and gamescope enlarges it, full screen, for more frames per second. If it closes at once or stays black, turn this off."
        key: "upscale"
        values: ["off", "fsr", "nis"]
        labels: ["Off", "FSR 1", "NIS"]
        current: view.graphics.upscale || "off"
    }
    Missing { program: "gamescope"; visible: view.upscaling && App.doctor.gamescope !== true }
    Choice {
        visible: view.upscaling
        label: "Quality"
        hint: "The smaller the picture, the faster and the softer."
        key: "render"
        values: ["77", "67", "59", "50"]
        labels: ["Best (77% of the screen)", "Good (67%)", "Balanced (59%)", "Fastest (50%)"]
        current: String(view.graphics.render || 67)
    }
}
