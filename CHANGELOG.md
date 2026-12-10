# Changelog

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
