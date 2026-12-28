// Pure helpers for the window (tested in Node: tests/gui/logic.test.mjs).
.pragma library

// The permission switches, in the order the window shows them, with what each one means.
var SWITCHES = [
    { key: "network", label: "Internet and local network", hint: "Off: the app can't go online." },
    { key: "display", label: "Show windows", hint: "Wayland and X11. Off only for programs without windows." },
    { key: "sound", label: "Sound", hint: "Play and record through PipeWire." },
    { key: "gpu", label: "Graphics acceleration", hint: "Vulkan and OpenGL for games and 3D." },
    { key: "input", label: "Game controllers", hint: "Gamepads and joysticks." },
    { key: "portals", label: "Desktop services", hint: "Open links in your browser, notifications." },
    { key: "drives", label: "Removable drives", hint: "USB sticks and discs under /run/media." },
    { key: "camera", label: "Cameras", hint: "Webcams, and virtual cameras such as OBS's." },
    { key: "serial", label: "USB serial devices", hint: "Dongles and boards that show up as COM ports." },
    { key: "home", label: "Your whole home folder", hint: "Everything in your home, dotfiles included. Rarely needed." }
];

// "documents" -> "Documents"; a path stays a path.
function folderTitle(choices, key) {
    for (var i = 0; i < choices.length; ++i)
        if (choices[i].key === key)
            return choices[i].label;
    return key;
}

// The install card's steps and which are done for the step in progress.
// "scan" and "check" are oysterAV looking at the installer, then at what it left.
var STEPS = [
    { key: "scan", label: "Virus check" },
    { key: "prefix", label: "Windows folder" },
    { key: "installer", label: "Installer" },
    { key: "check", label: "Files checked" },
    { key: "entries", label: "App menu" }
];
function stepState(current, key) {
    var order = ["prepare", "scan", "prefix", "installer", "check", "entries", "done"];
    var c = order.indexOf(current), k = order.indexOf(key);
    if (current === "failed" || c < 0 || k < 0)
        return "todo";
    if (current === "done" || c > k)
        return "done";
    return c === k ? "now" : "todo";
}

// "wine" -> "Wine", "proton" -> "Proton".
function runnerLabel(r) {
    return r === "proton" ? "Proton" : "Wine";
}

// A short line about an app for the list: "Wine · 2 programs".
function appLine(app) {
    var n = app.entries ? app.entries.length : 0;
    return runnerLabel(app.runner) + " · " + n + (n === 1 ? " program" : " programs")
        + (avFlagged(app) ? " · flagged by oysterAV" : "");
}

// The folders an app sees, as one line: "Documents, Downloads" / "Whole home" / "Only its own".
function foldersLine(app, choices) {
    if (!app.perms)
        return "";
    if (app.perms.home)
        return "Whole home folder";
    var f = app.perms.folders || [];
    if (!f.length)
        return "Only its own files";
    return f.map(function (k) { return folderTitle(choices, k); }).join(", ");
}

// Is a dropped or picked URL one uQexec takes?
function isWindowsFile(url) {
    return /\.(exe|msi)$/i.test(String(url));
}

// What a certificate can vouch for, in a line (certstore.h's entries): who made it and its reach.
// {source: "uqexec", recipe: "Lovense Connect", permitted: ["DNS:lovense.club", "IP:..."]} ->
// "Made by uQexec for Lovense Connect · only lovense.club and local addresses · trusted".
function certSummary(c) {
    var who = c.source === "uqexec" ? "Made by uQexec for " + (c.recipe || "this app") : "Added by the app";
    var names = (c.permitted || []).filter(function (p) { return p.indexOf("DNS:") === 0; })
                                   .map(function (p) { return p.substring(4); });
    var ips = (c.permitted || []).some(function (p) { return p.indexOf("IP:") === 0; });
    var reach = c.broad ? "could vouch for any website"
                        : "only " + names.join(", ") + (ips ? " and local addresses" : "");
    return who + " · " + reach + " · " + (c.trusted ? "trusted on this computer" : "not trusted on Linux");
}

// What oysterAV last said about an app (avcheck.h; clijson's "av": {checked, threats}).
function avFlagged(app) {
    return !!(app && app.av && app.av.threats && app.av.threats.length);
}
// "oysterAV found Win.Trojan.X in update.exe, Eicar in a.dll and 2 more".
function avThreatText(app) {
    var t = (app && app.av && app.av.threats) || [];
    var parts = t.slice(0, 3).map(function (x) {
        var file = String(x.path || "").split("/").pop();
        return (x.name || "a threat") + (file ? " in " + file : "");
    });
    if (t.length > 3)
        parts.push((t.length - 3) + " more");
    return "oysterAV found " + parts.join(", ");
}
// The quiet line under an app's name: when oysterAV last looked, or that it is off.
function avLine(app, now, mode) {
    if (mode === "off")
        return "Virus check is off (uQexec settings)";
    var checked = app && app.av ? app.av.checked : 0;
    if (!checked)
        return "oysterAV checks it before it next starts";
    var s = Math.max(0, Math.round((now - checked) / 1000));
    var ago = s < 60 ? "just now"
            : s < 3600 ? Math.round(s / 60) + " min ago"
            : s < 86400 ? Math.round(s / 3600) + " h ago"
            : Math.round(s / 86400) + " days ago";
    return "Checked by oysterAV " + ago;
}

// The graphics card choices: "Automatic (games on NVIDIA)", "Built-in (Intel)", "NVIDIA".
function cardLabels(cards) {
    var d = (cards && cards.discrete) || "separate card";
    return ["Automatic (games on " + d + ")", "Built-in (" + ((cards && cards.builtin) || "") + ")", d];
}
