// uQexec's uQ Settings page against the stub org.uq.settings module and a fake ctx:
//   QT_QPA_PLATFORM=offscreen qmltestrunner -import tests/uq/stub -input tests/uq/tst_page.qml
import QtQuick
import QtTest

Item {
    id: root
    width: 900
    height: 900

    readonly property url pageUrl: Qt.resolvedUrl("../../uq/pages/uqexec/Page.qml")

    property var answers: ({
                config: { code: 0, output: { runner: "wine", proton: "UMU-Proton", open_installer: "ask",
                                             folders: "documents,download", network: "on", display: "on", sound: "on",
                                             gpu: "on", input: "off", portals: "on", drives: "off", camera: "off", serial: "off", home: "off" } },
                apps: { code: 0, output: [{ id: "7-zip", name: "7-Zip", runner: "wine", entries: [{ name: "7-Zip File Manager" }] }] },
                doctor: { code: 0, output: { wine: true, wineserver: true, "umu-run": false, bwrap: true,
                                             "xdg-dbus-proxy": true, wrestool: true, icotool: true } },
                "config-set": { code: 0, output: "" },
                remove: { code: 0, output: "" }
            })

    FakeContext {
        id: fake
        confirmed: ["remove"]
        commands: root.answers
    }

    Loader {
        id: loader
        anchors.fill: parent
    }

    function find(item, pred) {
        if (pred(item))
            return item;
        for (let i = 0; i < item.children.length; ++i) {
            const hit = find(item.children[i], pred);
            if (hit)
                return hit;
        }
        if (item.contentItem && item.contentItem !== item) {
            const hit = find(item.contentItem, pred);
            if (hit)
                return hit;
        }
        return null;
    }
    function label(text) { return find(loader.item, i => i.text === text && i.hasOwnProperty("wrapMode")); }
    function row(id) { return find(loader.item, i => i.settingId === id); }
    function button(text) { return find(loader.item, i => i.text === text && i.hasOwnProperty("checkable")); }
    function combo(id) { return find(row(id), i => i.hasOwnProperty("currentIndex") && i.hasOwnProperty("displayText")); }
    function setCall() { return fake.calls.find(c => c[0] === "run" && c[1] === "config-set"); }

    TestCase {
        name: "UqexecPage"
        when: windowShown

        function init() {
            fake.commands = root.answers;
            fake.calls = [];
            loader.source = "";
            loader.source = root.pageUrl;
            verify(loader.status === Loader.Ready, "the page loads");
            loader.item.ctx = fake.ctx;
        }

        function test_reads_and_shows() {
            tryCompare(row("apps"), "label", "1 app");
            tryVerify(() => row("app-7-zip") !== null);
            compare(row("app-7-zip").label, "7-Zip");
            compare(row("app-7-zip").help, "Wine · 1 program");
            tryCompare(row("network"), "value", true);
            compare(row("input").value, false);
            compare(row("folder-documents").value, true);
            compare(row("folder-music").value, false);
            compare(combo("runner").currentIndex, 0);
            tryVerify(() => row("doctor").label.indexOf("Missing: umu-launcher.") === 0);
        }

        function test_a_switch_sets_the_key() {
            tryCompare(row("input"), "enabled", true);
            row("input").chosen(true);
            tryVerify(() => setCall() !== undefined);
            compare(setCall()[2], ["input", "on"]);
        }

        function test_a_folder_switch_sets_the_list() {
            tryCompare(row("folder-music"), "enabled", true);
            row("folder-music").chosen(true);
            tryVerify(() => setCall() !== undefined);
            compare(setCall()[2], ["folders", "documents,download,music"]);
        }

        function test_runner_choice() {
            tryCompare(combo("runner"), "enabled", true);
            combo("runner").activated(1);
            tryVerify(() => setCall() !== undefined);
            compare(setCall()[2], ["runner", "proton"]);
        }

        function test_remove_app() {
            tryVerify(() => row("app-7-zip") !== null);
            find(row("app-7-zip"), i => i.text === "Remove" && i.hasOwnProperty("checkable")).clicked();
            tryVerify(() => fake.calls.some(c => c[1] === "remove" && c[2][0] === "7-zip"));
        }

        function test_open_app() {
            tryVerify(() => button("Open uQexec") !== null);
            button("Open uQexec").clicked();
            tryVerify(() => fake.calls.some(c => c[0] === "openApp" && c[1] === "io.github.asafelobotomy.uqexec.desktop"));
        }

        function test_failed_change_shows_why() {
            fake.commands = Object.assign({}, fake.commands, { "config-set": { code: 2, error: "exit 2: uqexec: no such setting" } });
            tryCompare(row("sound"), "enabled", true);
            row("sound").chosen(false);
            tryVerify(() => label("no such setting") !== null);
        }

        function test_failed_read_shows_error() {
            fake.commands = Object.assign({}, fake.commands, { config: { error: "timed out" } });
            loader.source = "";
            loader.source = root.pageUrl;
            loader.item.ctx = fake.ctx;
            tryCompare(loader.item, "configError", "timed out");
        }
    }
}
