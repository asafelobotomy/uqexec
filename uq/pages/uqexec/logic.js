.pragma library
.import "uq-page.js" as UqPage
// Pure helpers for uQexec's uQ Settings page: no Qt calls, so tests/uq/logic.test.mjs runs them
// with Node.

var RUNNERS = ["wine", "proton"];
var RUNNER_LABELS = ["Wine (best for apps)", "Proton (best for games)"];
// What oysterAV's verdicts do (config virus_check).
var AV_MODES = ["block", "warn", "off"];
var AV_LABELS = ["Block threats and anything unchecked", "Warn only", "Off"];
var FOLDERS = ["documents", "download", "pictures", "music", "videos", "desktop"];
var FOLDER_LABELS = ["Documents", "Downloads", "Pictures", "Music", "Videos", "Desktop"];
var SWITCHES = ["network", "sound", "gpu", "input", "portals", "drives", "camera", "serial", "home"];
var SWITCH_LABELS = ["Internet and local network", "Sound", "Graphics acceleration", "Game controllers",
                     "Desktop services (links, notifications)", "Removable drives", "Cameras",
                     "USB serial devices", "Whole home folder"];

/// `uqexec config --json` -> {ok, values}, or {ok:false, error}.
function parseConfig(result) {
    if (!result || result.error)
        return { ok: false, error: (result && result.error) || "No answer from uQexec" };
    if (!UqPage.isObject(result.output) || typeof result.output.runner !== "string")
        return { ok: false, error: "uQexec gave an answer this page doesn't understand" };
    return { ok: true, values: result.output };
}

/// `uqexec list --json` -> [{id, name, line}] for the list of installed apps.
function parseApps(result) {
    if (!result || result.error || !Array.isArray(result.output))
        return [];
    return result.output.filter(a => UqPage.isObject(a) && typeof a.id === "string").map(a => {
        const n = Array.isArray(a.entries) ? a.entries.length : 0;
        const flagged = UqPage.isObject(a.av) && Array.isArray(a.av.threats) && a.av.threats.length > 0;
        return { id: a.id, name: a.name || a.id,
                 line: (a.runner === "proton" ? "Proton" : "Wine") + " · " + UqPage.plural(n, "program", "programs")
                     + (flagged ? " · flagged by oysterAV" : "") };
    });
}

/// "documents,download" -> ["documents", "download"]
function folderList(value) {
    return String(value || "").split(",").filter(s => s !== "");
}

/// The folders value with `key` turned on or off.
function toggledFolders(value, key, on) {
    const now = folderList(value).filter(k => k !== key);
    if (on)
        now.push(key);
    return now.join(",");
}

/// `uqexec doctor --json` -> {ok, missing: ["wine (package wine)"], summary}.
function parseDoctor(result) {
    if (!result || result.error || !UqPage.isObject(result.output))
        return { ok: false, missing: [], summary: "Couldn't check what uQexec needs." };
    const o = result.output;
    const need = [["wine", "wine"], ["bwrap", "bubblewrap"], ["umu-run", "umu-launcher"],
                  ["xdg-dbus-proxy", "xdg-dbus-proxy"], ["wrestool", "icoutils"]];
    const missing = need.filter(n => o[n[0]] !== true).map(n => n[1]);
    // oysterAV is on the AUR, not pacman's: said on its own.
    const av = o["oyst-cli"] === false ? " oysterAV isn't installed (AUR: oysterav), so nothing can be virus-checked." : "";
    return { ok: true, missing: missing,
             summary: (missing.length === 0 ? "Wine, Proton (umu-launcher), the sandbox and the icon reader are all installed."
                 : "Missing: " + missing.join(", ") + ". Install with: sudo pacman -S " + missing.join(" ")) + av };
}

function failure(result) {
    return UqPage.clip(String((result && result.error) || "It didn't change").replace(/^exit \d+: (uqexec: )?/, ""), 200);
}

function indexOf(list, value) {
    const i = list.indexOf(value);
    return i < 0 ? 0 : i;
}

/// The notes with `key` set to why `result` failed, or cleared when it worked or was cancelled.
function noteFor(notes, key, result) {
    const failed = !!result && !!result.error && !UqPage.isCancelled(result);
    return UqPage.withNote(notes, key, failed ? failure(result) : null);
}

function appCount(n) {
    return n === 0 ? "No Windows apps yet." : UqPage.plural(n, "app", "apps");
}

/// The rows that aren't at their default, {settingId: the default in words}, from `config
/// --json` (its `defaults`; none from an older uQexec): Settings marks them. Each shared folder
/// has a row of its own, `folder-<name>`.
function changed(config) {
    const defaults = config && config.defaults;
    const out = UqPage.changedFrom(UqPage.asSettings(config, defaults),
                                   { runner: [RUNNERS, RUNNER_LABELS], virus_check: [AV_MODES, AV_LABELS] });
    delete out.open_installer;
    delete out.folders;
    delete out.display;
    if (defaults) {
        const now = folderList(config.folders), normal = folderList(defaults.folders);
        for (const f of FOLDERS)
            if (now.indexOf(f) !== normal.indexOf(f) && (now.indexOf(f) < 0 || normal.indexOf(f) < 0))
                out["folder-" + f] = normal.indexOf(f) >= 0 ? "On" : "Off";
    }
    return out;
}

/// What puts the row `id` back: the key and value `config` takes.
function resetArgs(config, id) {
    const m = /^folder-(.+)$/.exec(id);
    if (!m)
        return [id, String(config.defaults[id])];
    return ["folders", toggledFolders(config.folders, m[1], folderList(config.defaults.folders).indexOf(m[1]) >= 0)];
}
