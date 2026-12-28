# uQexec

uQ's Windows app support. Open a `.exe` or `.msi` file and uQexec installs it in a Windows
folder and sandbox of its own, then puts its programs in your app menu with their own icons.
They start, show in the dock and close like any other app. Built on Wine, with Proton
(umu-launcher) one switch away for games, and bubblewrap for the sandbox.

![An installed app in uQexec](docs/screenshots/app.png)

## What it does

- **Install from Files**: open a Windows installer or program and uQexec asks before it runs
  anything. An installer runs in a new sandbox and its windows are its own; a program on its
  own is copied into the app's C: drive. **Run once** starts a program without installing it.
- **App menu entries**: the shortcuts the installer made become menu entries with the
  program's own icon (read from the shortcut, then the program), and the app's name is the one
  the installer registered ("7-Zip", not "7z2409-x64"). No shortcuts: the programs registered
  under App Paths, else the biggest new program that isn't an uninstaller or updater.
- **A sandbox per app**: each app has its own Windows folder (prefix) and its own home folder.
  It sees Documents, Downloads, Pictures, Music and Videos and nothing else of your home, unless
  you add a folder or switch on the whole home folder. Network, sound, graphics acceleration,
  game controllers, removable drives, cameras, USB serial devices and desktop services (open a link, show a notification)
  are switches on the app's page.
- **Graphics, per app**: which of two graphics cards it uses (games go to the separate one by
  themselves), a frame rate display (MangoHud), and upscaling with FSR 1 or NIS (gamescope,
  experimental).
- **Wine or Proton, per app**: new apps run on Arch's Wine; games can switch to Proton (through
  umu-launcher), with UMU-Proton, GE-Proton or a pinned version.
- **Windows tools** for each app: Wine settings, the registry editor, the task manager, the
  file explorer, a command prompt, the app's own uninstaller, and Stop everything.
- **In uQportal's right-click menu** (uQportal 0.18.0): a `.exe` or `.msi` offers Install as an
  app, Run once in a sandbox and Run in an installed app (patches, mods); a program or shortcut
  inside an app's C: drive can be added to the app menu; an app's folder, prefix or C: drive
  (or empty space anywhere in it) has Open in uQexec, Open its C: drive and the Windows tools.
  Other Wine prefixes (~/.wine) get their C: drive and the Windows tools; Proton's and Bottles'
  get only their C: drive.
- **Certificates**: an app that makes its local HTTPS certificate with Windows-only tools
  (Lovense Connect) gets one made by uQexec from a recipe (`certs/*.json`), limited to the app's
  own names. Roots an app adds to its Windows trust list are listed on its page; Linux apps trust
  either only when you say so (`uqexec certs ID`, `uqexec trust ID on|off`).
- **Virus check**: oysterAV looks at every installer and program before Wine runs it, at what an
  install leaves, and at the files an app adds or changes before it starts again. A flagged app
  doesn't start and gets no new permission or certificate until it checks clean (`uqexec check
  ID --all`). `uqexec config virus_check block|warn|off`; block, the default, also stops what
  oysterAV couldn't check.
- **Remove** takes away the app's menu entries and icons and moves its folder to the trash.
- **uQ Settings › Windows apps**: the installed apps, and the defaults new apps get.

![Installing from Files](docs/screenshots/install.png)

## Command line

```
uqexec [FILE.exe|FILE.msi]         open the window (and offer to install FILE)
uqexec install FILE [--name N] [--runner wine|proton] [--portable]
uqexec run FILE [ARGS]             run a program once, sandboxed, without installing it
uqexec run --app ID FILE [ARGS]    run it inside an installed app (a patch, a mod, a second program)
uqexec launch ID [--entry N] [FILES]
uqexec list | info ID | remove ID
uqexec perms ID [network=off ...] [folders+=PATH] [folders-=KEY]
uqexec set ID name|runner|proton|display VALUE
uqexec set ID card|overlay|upscale|render VALUE
                                   its graphics card, frame rate display and upscaling
uqexec tool ID winecfg|regedit|taskmgr|explorer|cmd|uninstaller|kill
uqexec tool --prefix DIR winecfg|regedit|taskmgr|explorer|uninstaller|kill
                                   the same for a Wine prefix uQexec didn't make (not Proton's or Bottles')
uqexec config [KEY [VALUE]] | doctor | inspect FILE      (--json on reads)
```

Apps live in `~/.local/share/uqexec/apps/<id>/` (`app.json`, `prefix/`, `home/`, `logs/`).
Defaults are in `~/.config/uqexec/config.json`.

## Install

Arch: `uqexec` or `uqexec-bin` from the AUR. For Proton, also `umu-launcher` (multilib).

Build: Qt 6.7+ (base, declarative, svg), CMake and Ninja.

```
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
```

## Credits

App discovery (App Paths, the helpers it skips) and the icon order follow WinBoat's
`apps.ps1` (MIT, TibixDev/winboat). License: GPL-3.0-or-later.
