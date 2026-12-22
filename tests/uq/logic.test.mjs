// Tests for uQexec's uQ Settings page (uq/pages/uqexec/): logic.js and the manifest.
//   node --test 'tests/**/*.test.mjs'
import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import { dirname, join } from "node:path";
import test from "node:test";
import { fileURLToPath } from "node:url";

import { loadLogic } from "./load-logic.mjs";
import { parseToml } from "./toml-lite.mjs";

const here = dirname(fileURLToPath(import.meta.url));
const pageDir = join(here, "..", "..", "uq", "pages", "uqexec");
const L = loadLogic(join(pageDir, "logic.js"));
const manifest = parseToml(readFileSync(join(pageDir, "page.toml"), "utf8"));
const qml = readdirSync(pageDir).filter((f) => f.endsWith(".qml"))
  .map((f) => readFileSync(join(pageDir, f), "utf8")).join("\n");

test("manifest: uq_api 2, every command used, every arg pattern anchored", () => {
  assert.equal(manifest.uq_api, 2);
  assert.equal(manifest.id, "uqexec");
  for (const c of manifest.command) {
    assert.ok(c.argv[0] === "/usr/bin/uqexec", c.id);
    assert.ok(qml.includes(`"${c.id}"`), `${c.id} is used by the page`);
    for (const a of c.args || [])
      assert.match(a.pattern, /^\^.*\$$/, `${c.id}.${a.name}`);
  }
  for (const s of manifest.setting)
    assert.ok(qml.includes(`settingId: "${s.id}"`) || qml.includes(`key: "${s.id}"`), `setting ${s.id} has a row`);
});

test("manifest: the key pattern names every key the page sets", () => {
  const set = manifest.command.find((c) => c.id === "config-set");
  const key = new RegExp(set.args[0].pattern);
  for (const k of ["runner", "proton", "folders", "virus_check", ...L.SWITCHES])
    assert.ok(key.test(k), k);
  for (const m of qml.matchAll(/key: "([a-z_]+)"/g))
    assert.ok(key.test(m[1]), m[1]);
});

test("manifest: the value pattern takes what the page sends and nothing that starts with -", () => {
  const set = manifest.command.find((c) => c.id === "config-set");
  const value = new RegExp(set.args[1].pattern);
  for (const ok of ["on", "off", ...L.RUNNERS, ...L.AV_MODES, "UMU-Proton", "GE-Proton10-25", "", "documents", L.FOLDERS.join(","),
                    "documents,/data/My Games"])
    assert.ok(value.test(ok), ok);
  for (const bad of ["-rf", "on;rm", "relative/dir", "documents,-x", "a\nb", "~/x"])
    assert.ok(!value.test(bad), bad);
  const remove = new RegExp(manifest.command.find((c) => c.id === "remove").args[0].pattern);
  assert.ok(remove.test("7-zip"));
  for (const bad of ["../x", "-rf", "A", "run once"])
    assert.ok(!remove.test(bad), bad);
});

test("parseConfig", () => {
  const ok = L.parseConfig({ code: 0, output: { runner: "wine", proton: "UMU-Proton", folders: "documents", network: "on" } });
  assert.equal(ok.ok, true);
  assert.equal(ok.values.network, "on");
  assert.equal(L.parseConfig({ error: "timed out" }).error, "timed out");
  assert.equal(L.parseConfig({ code: 0, output: {} }).ok, false);
  assert.equal(L.parseConfig({ code: 0, output: [] }).ok, false);
  assert.equal(L.parseConfig(null).ok, false);
});

test("parseApps", () => {
  const apps = L.parseApps({ code: 0, output: [
    { id: "7-zip", name: "7-Zip", runner: "wine", entries: [{ name: "7-Zip File Manager" }] },
    { id: "game", runner: "proton", entries: [{}, {}] }, { name: "no id" }, null] });
  assert.deepEqual(apps, [{ id: "7-zip", name: "7-Zip", line: "Wine · 1 program" },
                          { id: "game", name: "game", line: "Proton · 2 programs" }]);
  assert.equal(L.parseApps({ code: 0, output: [{ id: "x", entries: [], av: { threats: [{ name: "T" }] } }] })[0].line,
               "Wine · 0 programs · flagged by oysterAV");
  assert.deepEqual(L.parseApps({ error: "x" }), []);
  assert.deepEqual(L.parseApps({ code: 0, output: {} }), []);
  assert.equal(L.appCount(0), "No Windows apps yet.");
  assert.equal(L.appCount(3), "3 apps");
});

test("folders", () => {
  assert.deepEqual(L.folderList("documents,download"), ["documents", "download"]);
  assert.deepEqual(L.folderList(""), []);
  assert.deepEqual(L.folderList(undefined), []);
  assert.equal(L.toggledFolders("documents,download", "download", false), "documents");
  assert.equal(L.toggledFolders("documents", "music", true), "documents,music");
  assert.equal(L.toggledFolders("documents", "documents", true), "documents");
  assert.equal(L.toggledFolders("documents", "documents", false), "");
  assert.equal(L.FOLDERS.length, L.FOLDER_LABELS.length);
  assert.equal(L.SWITCHES.length, L.SWITCH_LABELS.length);
  assert.equal(L.RUNNERS.length, L.RUNNER_LABELS.length);
});

test("parseDoctor", () => {
  const all = { wine: true, wineserver: true, "umu-run": true, bwrap: true, "xdg-dbus-proxy": true, wrestool: true, icotool: true };
  assert.deepEqual(L.parseDoctor({ code: 0, output: all }).missing, []);
  const some = L.parseDoctor({ code: 0, output: Object.assign({}, all, { "umu-run": false, wrestool: false }) });
  assert.deepEqual(some.missing, ["umu-launcher", "icoutils"]);
  assert.match(some.summary, /sudo pacman -S umu-launcher icoutils$/);
  assert.equal(L.parseDoctor({ error: "x" }).ok, false);
  assert.match(L.parseDoctor({ code: 0, output: Object.assign({}, all, { "oyst-cli": false }) }).summary, /oysterAV isn't installed/);
  assert.doesNotMatch(L.parseDoctor({ code: 0, output: Object.assign({}, all, { "oyst-cli": true }) }).summary, /oysterAV/);
});

test("failure, notes and indexOf", () => {
  assert.equal(L.failure({ code: 2, error: "exit 2: uqexec: runner is wine or proton" }), "runner is wine or proton");
  assert.deepEqual(L.noteFor({}, "runner", { error: "exit 1: uqexec: nope" }), { runner: "nope" });
  assert.deepEqual(L.noteFor({ runner: "nope" }, "runner", { code: 0 }), {});
  assert.deepEqual(L.noteFor({}, "runner", { error: "Cancelled", cancelled: true }), {});
  assert.equal(L.indexOf(L.RUNNERS, "proton"), 1);
  assert.equal(L.indexOf(L.RUNNERS, undefined), 0);
});

test("changed names the default of each row, and resetArgs puts it back", () => {
  const defaults = { runner: "wine", virus_check: "block", folders: "documents,download", network: "on", camera: "off", open_installer: "ask" };
  const now = { runner: "proton", virus_check: "off", folders: "documents,music", network: "off", camera: "off", open_installer: "install", defaults };
  assert.deepEqual({ ...L.changed(now) }, { runner: "Wine (best for apps)", virus_check: "Block threats and anything unchecked",
                                            network: "On", "folder-download": "On", "folder-music": "Off" });
  assert.deepEqual([...L.resetArgs(now, "network")], ["network", "on"]);
  assert.deepEqual([...L.resetArgs(now, "folder-music")], ["folders", "documents"]);
  assert.deepEqual([...L.resetArgs(now, "folder-download")], ["folders", "documents,music,download"]);
  assert.deepEqual({ ...L.changed(null) }, {});
  assert.deepEqual({ ...L.changed({ runner: "proton" }) }, {});
});
