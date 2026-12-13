# WP1 verdict: native-GDI+ modal-dialog hang is not reproducible

**Date:** 2026-12-13

**Status:** closed as unreproducible. No GDI+ workaround or patch is justified.

## Claim under test

The working hypothesis was that Microsoft's native `gdiplus.dll`
(`*gdiplus=native`) makes Rhino's modal dialogs hang, while Wine's builtin
`gdiplus` does not. This was the main reason the previous branch forced
`*gdiplus=builtin` and carried patch 32.

## What was tested

- **Rhino 9.2**, Wine 12.0-rc1, native vs builtin GDI+.
- **Rhino 8**, Wine 11.20, native vs builtin GDI+.
- Generic Win32 `DialogBoxParam`, hand-written nested modal loops, WinForms
  `ShowDialog`, WPF `ShowDialog`, layered/transparent windows, startup dialogs,
  splash windows, DXVK d3d9 WPF, and background GDI+ painting.
- Real Rhino dialogs opened through `Rhino.Interface` COM automation:
  About, Options, Document Properties, Print, Select Color, and the
  Grasshopper startup chain.

## Result

Every real dialog was message-responsive:

- `IsHungAppWindow == 0`
- `SendMessageTimeout(WM_CLOSE, SMTO_ABORTIFHUNG|SMTO_BLOCK, 5000)` returned 1
  immediately and the dialog disappeared.
- `RunScript` returned normally.
- All-thread stacks showed a normal nested modal pump:
  `NtUserGetMessage` / `DispatchMessageW` / `CWnd::RunModalLoop`, not a deadlock.
- Native and builtin GDI+ produced identical dialog identity, timing and
  responsiveness.

The only reliable difference found was that `/runscript` silently ignores UI
commands such as `_Options` and `_Print` during startup. The same commands work
through COM after the main window exists. That looks like a hang but is a
no-op, not a GDI+ defect.

## Real issues found during the audit

1. **Karamba3D/LunchBox EPPlus conflict.** Karamba3D 3.1.60921 requires EPPlus
   4.5.3.3; LunchBox 2026.11.23.0 ships EPPlus 7.4.1.0. Grasshopper loads
   LunchBox's copy and Karamba aborts with a compatibility dialog, followed by
   Loading Errors and a breakpoint. Native and builtin GDI+ behave identically.
   This is a third-party plugin conflict, not Wine/GDI+.
2. **Octopus is a legacy plugin.** The installed `Octopus.gha` is a 2018
   32-bit .NET Framework build (Encog 3.3.0, HelixToolkit.Wpf 1.5). It is a
   compatibility risk in Rhino 9/.NET 10, independent of GDI+.
3. **Wine 12.0-rc2 is available.** It changes the layered-window/surface code
   that patches 07 and 18 modify; those patches need a controlled rebase. This
   is a candidate baseline fix for WPF/layered-window behaviour, not for a
   native-GDI+ dialog hang.

## Implication

Do not reintroduce a global `*gdiplus=builtin` override or a GDI+ compatibility
shim for the dialog issue. The clean path is native GDI+ plus:
- plugin version alignment (Karamba3D/LunchBox);
- an Octopus update or replacement;
- a controlled Wine 12.0-rc2/upstream rebase if layered-window behaviour still
  needs fixing.

The archived `gdiplus-canvas-parity` branch remains available for the canvas
findings, but it is not the solution to WP1.
