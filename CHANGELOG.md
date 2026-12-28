# Changelog

## 0.1.22 — 2026-12-28

- **Choose the graphics card for each Windows app.** On a computer with two cards, an app's page has a Graphics section: Automatic, Built-in or the separate card. Automatic starts programs that are in the Games category on the separate card.
- **A frame rate display.** A switch on each app shows MangoHud over it (needs `mangohud`).
- **Upscaling, experimental.** The app draws a smaller picture and gamescope enlarges it to the full screen with FSR 1 or NIS, for more frames per second on an older card (needs `gamescope`). NVIDIA's driver has open reports of gamescope closing or staying black, so uQexec has it scale on the built-in card; if an app still doesn't show, turn upscaling off.
- The same choices from a terminal: `uqexec set ID card|overlay|upscale|render`.

## 0.1.21 — 2026-12-26

The last sandbox gap from the review of 25 December.

- **A Windows app can no longer see or stop your other programs.** Its files were already limited to its own folders, but it ran among the session's processes: it could read the name and command line of everything you had open, and it could end any of them, your browser or your terminal included. Each app's programs are now in a process room of their own. Inside it, the app sees itself and nothing else, and its signals reach nothing outside.
- Every run of one app shares that app's room, so a second window, a tool such as Wine settings, and Stop all its programs still find the app's running programs as before. Two different apps can't see each other. The room is kept by a small helper (`uqexec-hold`, in a sandbox with nothing in it) and goes 20 seconds after the app's last program does.
- If the room can't be made, the app runs the old way and Settings › Problems says so (UQEXEC-014). `UQEXEC_PIDSPACE=0` turns the room off, should an app need that.
- Checked with real Wine: two launches of one app share one wineserver, Stop all its programs ends both, the app's `/proc` lists 10 processes where the machine has 254, and a `kill` from inside the app no longer reaches a program outside. Not checked: Proton (umu), which can't be downloaded in the test rig; its Steam runtime starts a sandbox of its own inside the room, which is tested with a stand-in.
- CI: `tst_pidspace` runs real sandboxes: one room per app, nothing of the session or of another app in it, and the room ends when it is empty.

## 0.1.20 — 2026-12-26

- **The window has keyboard shortcuts.** Ctrl+O installs a Windows program, Ctrl+Down and Ctrl+Up go to the next and previous app, Ctrl+comma opens the settings (Escape goes back), and Ctrl+Q quits. Before, the window had none.
- **A list of keyboard shortcuts.** F1, or Keyboard shortcuts at the end of the settings.

## 0.1.19 — 2026-12-23

- **Icon buttons can be reached with the keyboard.** Tab stops at them, a ring shows where you are, and Enter or Space presses one.

## 0.1.18 — 2026-12-22

- **Text from outside, such as an installer's name, is shown as plain text.** Before, text written like a web page could make the app load a picture from the internet.

## 0.1.17 — 2026-12-22

- Screen readers say what the two Proton version fields are for.

## 0.1.16 — 2026-12-22

- **Scroll bars are thin and stay where you can see them.** Every list shows a thin scroll bar while there is more than fits, in uQ's colours and with room of its own, so it never covers a row. Settings › Look and layouts › Windows in uQ sets how wide it is and whether it hides until you scroll (uQ 0.3.112 or newer).
- **An app's page scrolls again.** In a window shorter than the page, Windows tools and Remove were out of reach.

## 0.1.15 — 2026-12-22

- Every problem this app can report has a way out in uQ's Settings › Problems: a button that fixes it, a page to open or a command to copy. A crash record can be read only by you.
- Trouble with a certificate, a Windows program's session or the command line now has a code and shows up in uQ's Settings › Problems.

## 0.1.14 — 2026-12-22

- **Changed settings stand out.** In the app's settings and on its page in uQ Settings, a setting that isn't at its default is tinted, and a button beside it says what the default is and puts it back. The highlighter button in uQ Settings turns the marks off everywhere.

## 0.1.13 — 2026-12-21

The window opens about 15% faster: file pickers and questions are built when you first open them, not at start.

## 0.1.12 — 2026-12-11

- **Settings page looks like uQ's own.** An icon on every setting row in its uQ Settings page, and the page laid out like uQ's own.

## 0.1.11 — 2026-12-10

- A Windows game tells GameMode it is running: when its menu entry is in the Game category and
  GameMode is installed, uQexec registers the app's sandbox while it runs, so uQ's scheduler
  (scdr 0.8.0+) gives the game and every Wine process under it game priority and can switch to
  its gaming scheduler. `UQEXEC_GAMEMODE=0` turns it off.
- Uses uQ's shared uq-qml and uq-handoff kits (#13).

## 0.1.10 — 2026-12-10

- oysterAV checks Windows programs at every step (`virus_check`: block, the default; warn; off).
  The installer or program is checked before Wine sees it, and what an install leaves is checked
  before it reaches the menu. An app's added or changed files are checked before it starts and
  again when it ends (self-updaters, downloads). A run once or a run inside an app is checked
  first, and so is a program added from outside the app.
- A flagged app doesn't start, gets no new permission and has no certificate trusted until it
  checks clean. Its page shows what oysterAV found, with Check again (`uqexec check ID --all`).
  Quarantine stays oysterAV's to do; uQexec never moves a file.
- Block also stops anything oysterAV couldn't check: not installed, no ClamAV, busy for five
  minutes. Never treated as clean. UQEXEC-009 (threat) and UQEXEC-010 (couldn't check).
- Verdicts are kept in `~/.local/share/uqexec/av/`, covered over in every sandbox so an app can't
  clear its own flag. The package now depends on oysterav.
- Settings and the uQ page have a Virus check choice; doctor reports oysterAV.

## 0.1.9 — 2026-12-10

- **Certificate recipes.** The Lovense Connect fix is now a recipe, a small JSON file
  (`/usr/share/uqexec/certs/lovense-connect.json`); your own go in `~/.config/uqexec/certs/`.
  A recipe says which file shows the app is installed, where it keeps its certificate files, the
  names it needs and each file's form (DER, PEM, PFX, passphrase, a JSON with the thumbprints).
  Every recipe gets the same locks as before (name-constrained root, key outside every sandbox,
  nothing trusted until you ask), and a recipe that could vouch for more than its own domains
  (no domain, a bare `com`, a host outside them, files outside the app's folder) is refused.
- **Certificates an app adds are noticed.** When a Windows app puts a root certificate in its own
  Windows trust list (as local servers and proxies do), uQexec tells you once in a notification
  and lists it on the app's page under Certificates, with what it can vouch for. Linux's own
  roots, which Wine copies into every prefix, and Wine's built-in Microsoft roots don't count.
  Trusting one on Linux is your choice; one that could vouch for any website asks again with a
  plain warning. `uqexec certs ID` lists them, `uqexec trust ID on|off [THUMBPRINT]` trusts one.

## 0.1.8 — 2026-12-10

- **Lovense Connect starts.** It makes a certificate for its local HTTPS server
  (`https://127-0-0-1.lovense.club:30010`) with Windows PowerShell, which Wine doesn't have, and
  closed with "Unable to prepare the local HTTPS certificate". It reuses the files of an earlier
  run, though, so uQexec now makes them with openssl before each launch, and renews them 30 days
  before they end or when your network addresses change. Locked down: the root may only vouch for
  `*.lovense.club` and local or home-network IPs (name constraints, so even trusted it can't stand
  in for any other site), and its private key stays in `~/.local/share/uqexec/certs/`, which no
  sandbox sees, not even one with your whole home. Removing the app deletes the key.
- **Trust in browsers and OBS** (app page, or `uqexec trust ID on|off`): adds that root to the
  system trust store with `pkexec trust anchor`, so browsers, curl and Flatpak apps such as OBS
  accept Connect's local HTTPS. Off until you ask.
- Problem code UQEXEC-008 when the certificate can't be made.
- New dependencies: openssl, p11-kit, polkit (all usually installed).

## 0.1.7 — 2026-12-10

For uQportal's right-click menu (uQportal 0.18.0), which offers these on Windows programs and
Wine prefixes.

- **Run a program inside an installed app**: `uqexec run --app ID FILE`. A patch, a mod
  installer or a second program runs in that app's prefix and sandbox, and file types it
  registers reach "Open with".
- **A shortcut (.lnk) can be a menu entry**: `uqexec entry-add ID FILE.lnk` adds the program it
  points at, with its arguments and folder, named after the shortcut.
- **Wine tools for prefixes uQexec didn't make**: `uqexec tool --prefix DIR winecfg|regedit|
  taskmgr|explorer|uninstaller|kill` (for ~/.wine and the like). They run with Arch's Wine
  outside a sandbox, as that prefix ran before. Proton's prefixes (compatdata) and Bottles'
  bottles are refused, because a Wine of another version would update them.

## 0.1.6 — 2026-12-10

- **Cameras switch** (off by default). On, the app sees /dev/video* and /dev/media*: webcams and
  virtual cameras such as OBS's (v4l2loopback), which Wine offers to Windows apps through
  DirectShow.
- **USB serial devices switch** (off by default). On, the app sees /dev/ttyUSB* and /dev/ttyACM*,
  which Wine lists as COM ports: dongles, boards and radios. Your user still needs access to them
  (on Arch, the `uucp` group).
- Both switches are in the app's settings in the window and on uQ Settings' uQexec page, and in
  `uqexec perms <app> camera=on`.

## 0.1.5 — 2026-12-10

- **Tray icons of Windows apps show in uQ's bar.** Wine draws tray icons only the old X11 way
  (XEmbed); uQ's bar shows StatusNotifierItems. uQexec now carries KDE's xembed-sni-proxy
  (LGPL-2.1-or-later, `third_party/xembed-sni-proxy`) as `/usr/lib/uqexec/uqexec-tray` and starts
  it when a Windows app runs on X11; one runs per session. Clicks on the icon reach the app. Its
  helper window waits off screen between clicks, so Hyprland shows no black square in the corner.
  `UQEXEC_TRAY=0` turns it off; problem code UQEXEC-007 when it can't start.
- New dependencies: kwindowsystem, libxtst, xcb-util, xcb-util-image, xcb-util-wm.

## 0.1.4 — 2026-12-10

Found by installing Lovense Connect 1.9.11 (Electron, Inno Setup with a dongle driver package).

- **Electron apps start.** A program's output now goes straight to its log file, and stdin is
  /dev/null, instead of pipes: Electron's Node can't open a Unix pipe that Wine hands it as stdout
  (`uv_pipe_open` EINVAL) and quit before showing a window. Installers keep the pipe.
- **Shortcuts with a closing NUL** (some writers count it in the length) no longer leave `\0` in
  an entry's arguments and working folder, which broke the launch ("Broken filename"). Records
  saved by earlier versions are read without it.
- **The app's name** comes from the Uninstall entry that is the app, not a driver, runtime or
  redistributable the installer added first ("Windows Driver Package - Nordic Semiconductor ASA
  Ports" became the name of Lovense Connect).

## 0.1.3 — 2026-12-09

Windows apps work with the rest of the desktop.

- **Open with.** A Windows app's menu entries now carry the file types its program registered
  in its prefix (`HKCR\.ext` -> ProgID -> `shell\open\command`), so 7-Zip shows up in "Open
  with" for .7z files, and double-clicking a file can open it in the Windows app you choose.
  Programs, links and scripts (.exe, .lnk, .bat ...) are never taken over. Types a program
  registers on its first run are picked up when it closes. Unchanged menu files are left alone.
- **Opening files from a Windows app.** A file in the app's own home or its `/tmp` has a
  different path on the desktop's side; xdg-open sent the sandbox path, so the desktop opened the
  wrong file or none. The shim now turns those paths into the real ones (and undoes and redoes
  `%XX` escapes); files in the shared folders keep their paths.
- **Names resolve on systemd-resolved and NetworkManager-symlink systems.** `/etc/resolv.conf`
  is a link into `/run` there, and the sandbox has a `/run` of its own: apps with network now see
  `/run/systemd/resolve` (and NetworkManager's resolv.conf files) read-only.
- **Printing.** Apps on screen see CUPS's socket, so Wine's print dialog lists your printers.

## 0.1.2 — 2026-12-07

- uQ's shared kits at 1.2.0. uq-consts 1.2.0 teaches its path helpers about Flatpak; uQexec
  only carries its QML files (`UqThemeBase.qml`, `UqPick.qml`), where just the version line
  changes, so nothing looks or works differently. CI's shared uQ workflows are pinned at uQ 0.3.85.

## 0.1.1 — 2026-12-06

- Graphics on NVIDIA's own driver: the sandbox now has `/dev/nvidia*` besides `/dev/dri`, so
  Vulkan and OpenGL reach an NVIDIA GPU instead of failing or falling back.
- Proton apps start: umu runs the Steam runtime in a bubblewrap sandbox of its own, which needs
  to write its uid map in `/proc`. Apps on Proton get a writable `/proc`; Wine apps keep it
  read-only.
- A portable program (one `.exe`, no shortcuts) is named after the app in the menu, not after
  its file ("notepad").

## 0.1.0 — 2026-12-06

- First release. Install `.exe` and `.msi` programs into a Windows folder and bubblewrap
  sandbox of their own, with app menu entries and icons; run on Wine or Proton (umu-launcher)
  per app; per-app folders and switches (network, sound, graphics, controllers, drives, desktop
  services); Windows tools; remove to the trash; a CLI; and a Windows apps page in uQ Settings.
