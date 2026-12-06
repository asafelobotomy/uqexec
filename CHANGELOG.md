# Changelog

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
