# Live Flatpak migration — 2026-12-13

## State

- Fresh Flatpak `io.github.jabern.RhinoOnLinux` 1.5.23, commit
  `c1e584b6…`, Rhino 9.2.26342.13001.
- Pre-migration prefix backup:
  `/home/miquel/rhino-wp1/live-backup-20261213/prefix-rhino9`
- Migrated from the native prefixes:
  - plugin packages from `rhino9-fork-test`, plus `compas` from `.wine-rhino9`;
  - `AppData/Roaming/McNeel/Rhinoceros` settings and packages;
  - `AppData/Roaming/Grasshopper` (libraries, Octopus, settings);
  - fonts.
- Native Microsoft `gdiplus.dll` (2,165,248 bytes) in system32, syswow64
  companion, and `*gdiplus=native`.
- Flatpak user overrides:
  `DOTNET_SYSTEM_GLOBALIZATION_USENLS=1`, `RHINO_COLORS=dark`.
- Windows colors: dark Aero2 (`ThemeActive=0`, `ReportTheme=Y`), modern WPF
  splash.
- `.gh` / Grasshopper definition MIME association points at the Flatpak Rhino 9
  entry.

## Grasshopper notification correction

The migrated `grasshopper_kernel.xml` had these settings from the old native
prefix:

```
ObjectServer:CheckPluginCompatibility = false
ObjectServer:TrackPluginLoading = false
ObjectServer:TryDownloadMissingPlugins = false
```

These silenced expected GH notifications. They are now `true`. Backup:
`/home/miquel/rhino-wp1/live-backup-20261213/grasshopper_kernel.xml.pre-notification-fix`.

## Missing-plugin dialog hang (Squid Font List)

Opening the torus definition with a missing **Squid (ShapeDiver Edition) Font List**
object showed GH's “Unrecognized Objects” dialog, then Rhino/GH became
unresponsive. Live process inspection showed the main thread spinning at ~24%
CPU with an established HTTPS connection, i.e. Grasshopper's automatic
missing-plugin downloader, not a dead dialog.

`ObjectServer:TryDownloadMissingPlugins` is now `false`. The compatibility and
plugin-loading notifications stay `true`, so the missing-object dialog still
appears and `Close` can skip the unknown object and continue opening the file
with the component missing. The dialog's manual “Download and Install” path is
still available if Squid is wanted. Backup:
`/home/miquel/rhino-wp1/live-backup-20261213/grasshopper_kernel.xml.before-download-toggle`.

## Known workaround, not a plugin fix

LunchBox 2026.11.23.0 ships EPPlus 7.4.1.0; Karamba3D 3.1.60921 requires EPPlus
4.5.3.3. The live prefix has LunchBox’s `net10.0/EPPlus.dll` and
`net48/EPPlus.dll` renamed to `.wp1bak`, so Karamba’s copy wins. This removes
the Karamba compatibility dialog, but it is a workaround: LunchBox Excel export
paths may break, and the compatibility warning would appear on Windows with the
same plugin versions. The proper fix is plugin version alignment.

The remaining Karamba console message about `Objects, Version=2.21.0.16402` is
the expected Speckle-export warning when Speckle is not installed; the message
itself says not to worry. Karamba core components load.

## Repo fixes

Branch `fix/rhino9-stability`:

- `3e6fdd1` desktop: Grasshopper definition MIME association.
- `8f030a5` rhino-linux: NLS globalization.
- `3a1bf26` docs: root-cause plan and verdict.

Not pushed.
