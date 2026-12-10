// Tests for the window's pure helpers (qml/logic.js).
//   node --test 'tests/**/*.test.mjs'
import assert from "node:assert/strict";
import test from "node:test";

import { loadLogic } from "../uq/load-logic.mjs";

const L = loadLogic(new URL("../../qml/logic.js", import.meta.url));
const CHOICES = [{ key: "documents", label: "Documents" }, { key: "download", label: "Downloads" }];

test("every switch has a key, label and hint", () => {
  const keys = L.SWITCHES.map((s) => s.key);
  assert.deepEqual(keys, ["network", "display", "sound", "gpu", "input", "portals", "drives", "camera", "serial", "home"]);
  for (const s of L.SWITCHES)
    assert.ok(s.label && s.hint, s.key);
});

test("stepState follows the install", () => {
  assert.equal(L.stepState("prefix", "prefix"), "now");
  assert.equal(L.stepState("prefix", "installer"), "todo");
  assert.equal(L.stepState("installer", "prefix"), "done");
  assert.equal(L.stepState("done", "entries"), "done");
  assert.equal(L.stepState("failed", "prefix"), "todo");
  assert.equal(L.stepState("", "prefix"), "todo");
  assert.deepEqual(L.STEPS.map((s) => s.key), ["prefix", "installer", "entries"]);
});

test("app lines", () => {
  assert.equal(L.runnerLabel("proton"), "Proton");
  assert.equal(L.runnerLabel("wine"), "Wine");
  assert.equal(L.appLine({ runner: "wine", entries: [{}] }), "Wine · 1 program");
  assert.equal(L.appLine({ runner: "proton" }), "Proton · 0 programs");
  assert.equal(L.foldersLine({ perms: { folders: ["documents", "/data/Games"] } }, CHOICES), "Documents, /data/Games");
  assert.equal(L.foldersLine({ perms: { folders: [], home: true } }, CHOICES), "Whole home folder");
  assert.equal(L.foldersLine({ perms: { folders: [] } }, CHOICES), "Only its own files");
  assert.equal(L.foldersLine({}, CHOICES), "");
  assert.equal(L.folderTitle(CHOICES, "download"), "Downloads");
});

test("isWindowsFile", () => {
  assert.ok(L.isWindowsFile("file:///home/a/Setup.EXE"));
  assert.ok(L.isWindowsFile("/tmp/7z.msi"));
  assert.ok(!L.isWindowsFile("/tmp/readme.txt"));
  assert.ok(!L.isWindowsFile("/tmp/x.exe.txt"));
});

test("certSummary", () => {
  assert.equal(L.certSummary({ source: "uqexec", recipe: "Lovense Connect", broad: false, trusted: true,
                               permitted: ["DNS:lovense.club", "IP:127.0.0.0/255.0.0.0"] }),
               "Made by uQexec for Lovense Connect · only lovense.club and local addresses · trusted on this computer");
  assert.equal(L.certSummary({ source: "app", broad: true, trusted: false, permitted: [] }),
               "Added by the app · could vouch for any website · not trusted on Linux");
});
