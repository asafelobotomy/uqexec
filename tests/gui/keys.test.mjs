// The shortcuts list (qml/KeysHelp.qml) names every key that qml/Main.qml gives the window.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const root = new URL("../../qml/", import.meta.url);
const main = readFileSync(new URL("Main.qml", root), "utf8");
const help = readFileSync(new URL("KeysHelp.qml", root), "utf8");

// What Qt's standard keys are on Linux.
const standard = { Open: "Ctrl+O", Quit: "Ctrl+Q" };

function bound() {
    const out = new Set();
    for (const m of main.matchAll(/sequences?:\s*(\[[^\]]*\]|"[^"]+")/g)) {
        for (const q of m[1].matchAll(/"([^"]+)"|StandardKey\.(\w+)/g)) {
            const k = q[1] || standard[q[2]];
            assert.ok(k, `StandardKey.${q[2]} has no entry in this test`);
            // The keyboard's media keys need no list.
            if (!k.startsWith("Media "))
                out.add(k);
        }
    }
    return out;
}
function listed() {
    const out = new Set();
    for (const m of help.matchAll(/\["([^"]+)",\s*"/g))
        for (const k of m[1].split("  "))
            out.add(k);
    return out;
}

test("every window key is in the shortcuts list", () => {
    const shown = listed();
    assert.deepEqual([...bound()].filter(k => !shown.has(k)), []);
});

test("the shortcuts list names no key the window doesn't have", () => {
    const real = bound();
    assert.deepEqual([...listed()].filter(k => !real.has(k)), []);
});
