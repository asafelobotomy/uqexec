# Agent notes for uQexec

| Path | What |
|---|---|
| `src/paths, perms, config, apprecord` | where apps live, the sandbox permissions, defaults, `app.json` |
| `src/sandbox, runner, session` | the bubblewrap argv (pure, tested), Wine/umu commands, a running sandbox (xdg-dbus-proxy, logs) |
| `src/graphics` | per app: which graphics card (env for NVIDIA PRIME and Mesa), MangoHud, gamescope upscaling; wraps a run's `Command` |
| `src/lnk, peinfo, icons, discover, desktop` | .lnk and PE parsing, hicolor icons (icoutils), what an installer added (shortcuts, App Paths, Uninstall names), .desktop files |
| `src/filetypes` | file types a program registered in its prefix (HKCR), as `MimeType=` for "Open with" |
| `packaging/shim/xdg-open` | links and files a Windows app opens go to the OpenURI portal; own-home and `/tmp` paths become real ones (`tests/shim`) |
| `third_party/xembed-sni-proxy` | KDE's XEmbed to StatusNotifierItem proxy, built as `uqexec-tray` (vendored, LGPL; changes marked "uQexec:") |
| `src/localcert, certrecipe` | local HTTPS certificates apps make with Windows-only tools, from recipes in `certs/*.json` (Lovense Connect): openssl, name-constrained root kept out of sandboxes |
| `src/certstore` | roots an app added to its prefix's Root store (user.reg/system.reg blobs), told apart from Linux's and Wine's own; `uqexec certs`/`trust` via pkexec trust anchor |
| `src/avcheck, avstate, notify` | oysterAV checks (`oyst-cli scan --ndjson`, gui-contract "Apps that save files"): installer, run, launch, trust and permission gates, per-app verdicts in `av/` kept out of sandboxes; tests use `tests/core/fixtures/fake-oyst-cli` |
| `src/foreign` | Wine tools for prefixes uQexec didn't make (`tool --prefix`): unsandboxed, Arch's Wine; Proton and Bottles prefixes refused |
| `src/installer` | prefix, installer, menu entries; a failed install goes to the trash |
| `src/cli, clijson` | the CLI; the uQ page uses only `--json` reads and `config`/`remove` |
| `src/app` | the `App` QML singleton |
| `qml/` | the window; pure helpers in `qml/logic.js` (Node-tested); the window's keys are in `Main.qml` and listed in `KeysHelp.qml` (`tests/gui/keys.test.mjs` checks they agree) |
| `uq/pages/uqexec` | the uQ Settings page (uq_api 2) |

Rules: every launch of an app joins the app's one PID namespace (`src/pidspace.h`, kept by
`uqexec-hold`) and shares the app's own `/tmp`, so they share its wineserver; never give a
launch a PID namespace of its own (`--unshare-pid`), and never bind the session's `/proc`. Never bind the real home; folders are bound at their real paths. Wine runs
wait for `wineserver -w` so a run ends when the app's last process does. Uninstall only moves
the app's own folder to the trash. The `App` singleton has no default constructor. Every text
the uQ page shows goes through `UqLabel`. Keep files under 400 lines of code.

Verify: `cmake --build build && ctest --test-dir build && node --test 'tests/**/*.test.mjs' &&
qmltestrunner -import tests/uq/stub -input tests/uq && sh tests/gui/smoke.sh build`. Real
installs need user namespaces (not a plain chroot or CI container).

GitHub Actions is not used. Before merging to main: `scripts/uq-release check uqexec` (in the uQ repo; runs
`scripts/check.sh` in a container). Release: bump `VERSION` (and the metainfo release), commit `release: X.Y.Z` on main,
then `scripts/uq-release publish uqexec`: it checks, builds every file here, publishes and pushes the AUR.
