# xembed-sni-proxy (vendored)

KDE's XEmbed-to-StatusNotifierItem proxy from plasma-workspace, as made standalone by
https://github.com/BLumia/xembed-sni-proxy at commit c3afbd4c1d26a19622cd7c2cae3db3d35fdd0d33.
LGPL-2.1-or-later (see the SPDX lines and LICENSE.LGPL-2.1-or-later.txt).

uQexec builds it as `uqexec-tray` (/usr/lib/uqexec/uqexec-tray) and starts it when a Windows
app runs on X11: Wine draws tray icons only as XEmbed icons, and uQ's bar shows StatusNotifierItems.

Changes from upstream, all marked "uQexec:":
- `debug.h` replaces the ECM-generated logging header (no extra-cmake-modules needed).
- `main.cpp`: one instance per session (a lock file in $XDG_RUNTIME_DIR), and the logging
  category is defined here.
- `sniproxy.cpp`: the container window waits off screen (-32000,-32000) between clicks. On
  Wayland, Xwayland shows an override-redirect window as a surface whatever its opacity or
  stacking, which on Hyprland is a black square in the corner. Icons are read through Composite,
  wherever the window is, and a click still moves it under the pointer first.
