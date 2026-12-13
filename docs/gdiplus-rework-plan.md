# GDI+ rework plan: native GDI+ first

**Status:** groundwork only. This branch intentionally contains no GDI+ fix yet.

**Baseline:** upstream `Jabern/rhino-linux` v1.5.23, commit `0d82ad7`.

**Archived experiment:** branch `gdiplus-canvas-parity` at `9dd26fd`, plus the
working-tree diff in `~/rhino-gdiplus-shim-wip-20261212.patch`.

## 1. Why we are restarting

The previous attempt added one large commit on top of upstream: patch 32
(`dlls/gdiplus/graphicspath.c`), a parity harness, launcher changes that force
`*gdiplus=builtin` for every launch, and deploy/repair code that deletes
Microsoft's `gdiplus.dll` and runs `wineboot -u`.

It produced convincing pixel parity for a few Grasshopper canvas primitives.
It was not a stable solution:

- **It bypassed the real blocker.** The original problem was that Microsoft's
  native GDI+ makes Rhino's modal dialogs hang. Instead of fixing that Wine bug,
  the fork replaced the renderer for the whole application.
- **The blast radius was global.** `GdipWidenPath` and `GdipClosePathFigures`
  are used by every .NET/WinForms consumer, not just Grasshopper wires. The
  fork became responsible for the splash screen, progress bars, dialogs and
  every other GDI+ user in Rhino.
- **The XP-style loading progress bar is a direct warning.** It is absent on
  the original native-GDI+ branch and appears when the whole app is switched to
  builtin GDI+. The splash z-order problem may involve the Wine window patches
  as well, but the changed appearance points at the renderer swap.
- **Validation measured pixels, not behavior.** The harness had no tests for
  drag-and-drop, splash/z-order, modal dialogs, Octopus/Galapagos or hit
  testing. Passing render diffs cannot establish that a global renderer change
  is safe.
- **The patch is a compatibility shim, not an upstream-quality GDI+
  implementation.** It hand-rolls arc approximations, cap trimming and dash
  phases. A dash shorter than the cap diameter still produces an empty widened
  path. Those holes are expected in a shim and unacceptable in a default
  renderer.
- **Deployment was destructive and not reproducible.** The live Flatpak
  runtime/prefix was overwritten, the launcher overrides user settings, repair
  deletes DLLs, and the installed DLL was built from uncommitted changes.
  `main` and the feature branch pointed at the same commit.

The canvas work contains useful findings, but it cannot remain the default
architecture. The experimental branch is kept for reference only.

## 2. Baseline and archive

- Clean work branch: `rework/gdiplus-root-cause`, based on `origin/main`
  (`0d82ad7`).
- Experimental branch: `gdiplus-canvas-parity` (`9dd26fd`), unpushed changes
  saved as `~/rhino-gdiplus-shim-wip-20261212.patch`.
- Native installs are untouched: `~/.local/share/rhino9-eval/wine-rhino` and
  the prefix `~/.local/share/wineprefixes/rhino9-fork-test` still use
  Microsoft's GDI+.
- Daily-use launcher during the rework: `rhino9-native` (application menu and
  desktop shortcut), which runs `/home/miquel/.local/bin/rhino9`.
- The Flatpak installation has been restored to the clean upstream system
  build: version 1.5.23, commit
  `c1e584b63e61c964d75e83ff08e48e0c4113423dec804b6a6bec4c8a1345c321`, with the
  stock Wine GDI+ runtime and Microsoft's `gdiplus.dll` plus
  `*gdiplus=native` in the prefixes. The experimental user Flatpak and its local
  remote were removed; app data was kept.

## 3. Rules for this rework

1. **No global GDI+ override by default.** Do not force `*gdiplus=builtin` in
   the normal launcher.
2. **No destructive repair.** Do not delete `gdiplus.dll` or run
   `wineboot -u` to force a renderer choice.
3. **Native GDI+ first.** The preferred end state is Rhino using Microsoft's
   GDI+ with working modal dialogs and the canvas rendering correctly.
4. **Fix the root cause, not the symptom.** The priority is the native-GDI+
   modal-dialog hang, not another canvas-only workaround.
5. **Isolate experiments.** Every candidate build gets its own disposable
   prefix/runtime or an explicit experimental launcher. The daily prefix is
   read-only during experiments.
6. **One change per patch.** Small, reviewable, upstreamable patches with a
   regression test and a rollback story.
7. **App-level acceptance.** A change is not accepted because a pixel diff
   passes. It must pass the Rhino/GH workflow checks below.
8. **Reproducibility.** Record the commit, build hash, runtime path, prefix and
   launcher for every candidate. Do not install uncommitted DLLs into a daily
   environment.

## 4. Phase 0: reproduce and attribute (no fixes)

Use the same Rhino and Grasshopper versions and the same test files across all
builds. Record the exact `gdiplus.dll` identity and `*gdiplus` override for each
run.

| Build | GDI+ | Purpose |
|---|---|---|
| upstream `0d82ad7` | Microsoft native | reference for dialogs, splash, drag-and-drop, solvers |
| upstream `0d82ad7` | Wine builtin | isolate builtin-vs-native effects without patch 32 |
| `gdiplus-canvas-parity` `9dd26fd` | Wine builtin + patch 32 | reproduce the reported regressions |
| archived WIP | Wine builtin + dash phase | confirm the last change did not cause the regressions |

For each build, test:

1. **Modal dialog hang.** Open the missing-font substitution dialog, a
   missing-plug-in dialog, and the Grasshopper message-log prompt. Record
   whether the dialog draws, responds and stays on top.
2. **Loading screen.** Capture before/after screenshots and the window tree
   (top-level windows, z-order, window class). Confirm whether the progress bar
   is absent, classic, or misplaced.
3. **Drag-and-drop.** Drop a `.gh` and a `.3dm` file from Dolphin onto a
   running Rhino window and onto the launcher. Record whether Rhino receives
   the drop, whether it opens, and any Wine/OLE errors.
4. **Octopus/Galapagos.** Run the same definition and record the exact failure:
   solver does not start, UI freezes, exception, or wrong result. Capture the
   Grasshopper message log and the relevant .NET exception.
5. **Canvas.** Run the existing canvas cases and compare with Microsoft GDI+.

Deliverables from Phase 0:

- a minimal, repeatable reproducer for the native-GDI+ dialog hang;
- a short evidence note per issue (build, GDI+ mode, steps, logs, result);
- a decision on which issues are actually fork regressions.

## 5. Work packages (in order)

### WP1: native GDI+ modal-dialog hang (highest priority)

**Hypothesis:** a Wine GDI+ / window-message / COM interaction hangs when
Rhino's modal WinForms dialogs run with Microsoft's DLL.

- Build the smallest possible native-GDI+ dialog reproducer (WinForms or a Rhino
  dialog path).
- Capture Wine debug channels and stack traces during the hang.
- Bisect the relevant Wine components; compare with a newer Wine if available.
- Fix the root cause upstream-style and add a regression test if practical.
- Acceptance: all three modal dialogs work with native GDI+ and the canvas
  renders correctly, with no builtin override.

If WP1 succeeds, patch 32 and the forced builtin renderer are no longer needed.

### WP2: loading screen / progress bar appearance and z-order

- Determine whether the XP-style bar appears with builtin GDI+ alone
  (upstream + builtin, no patch 32) or only with patch 32.
- Compare native GDI+ and builtin GDI+ for the same splash window.
- If the bar appearance follows the renderer, do not patch around it; it is an
  argument for WP1.
- If the z-order problem remains with native GDI+, investigate the Wine window
  patches (child-window composition, layered windows, popup management,
  follow-WM-frame) separately.
- Acceptance: original loading behavior with native GDI+; if builtin is ever
  used, the bar is drawn correctly and stays above Rhino.

### WP3: drag-and-drop of `.gh` files

- Compare upstream and the fork on the same prefix and file manager.
- Confirm whether the drop reaches the Rhino window at all (OLE target,
  `IDropTarget`, Xdnd/portal).
- Capture Wine OLE/drag-and-drop logs and Rhino's startup/argument handling.
- Test opening the same files through the launcher and through Rhino's File >
  Open to separate transport from file handling.
- Do not assume GDI+ is involved; this is probably a Wine/window/portal issue.

### WP4: Octopus solver instability

- Reproduce on upstream native GDI+ and on the fork build with the same
  definition and inputs.
- Capture the exact failure, Grasshopper message log and .NET exception.
- Check whether the difference is runtime/prefix-related, UI/hit-testing, or
  solver threading.
- Do not change the solver path until the failure is characterized.

### WP5: canvas parity (only after WP1)

- If native GDI+ can be used, no GDI+ reimplementation is needed for the
  default path.
- If a Wine builtin fallback is still required, port behavior faithfully from
  the GDI+ specification or a newer Wine implementation. Do not extend the
  hand-rolled shim unless a narrowly scoped, opt-in fallback is explicitly
  chosen.
- Keep the existing pixel harness as a diagnostic, not as proof of stability.

## 6. Decision gate

After Phase 0:

- **Preferred:** WP1 fixed -> default to native GDI+, remove the forced builtin
  override, remove the destructive repair, and delete patch 32 from the default
  path.
- **Fallback:** WP1 blocked -> keep the experiment opt-in, isolate it to a
  separate prefix/launcher, and do not ship it as the default. Any GDI+ patch
  must be split, reviewed and tested against the full acceptance list.

## 7. Acceptance checklist

A candidate is accepted only if all of these pass on the same build:

- Rhino starts and reaches the normal window without a renderer override.
- Loading screen matches the original behavior and stays on top.
- All modal dialogs open, draw and respond.
- Drag-and-drop of `.gh` and `.3dm` files opens reliably.
- Grasshopper opens and the canvas draws compound/list/tree wires correctly.
- Octopus/Galapagos run the reference definition without new failures.
- Wine GDI+ tests relevant to the change pass.
- The build is reproducible from a committed commit, with recorded DLL hashes.
- The daily prefix was not modified to produce the result.

## 8. Groundwork completed in this branch

- Created `rework/gdiplus-root-cause` from upstream `0d82ad7`.
- Reset local `main` to upstream; the experiment remains on
  `gdiplus-canvas-parity`.
- Saved the uncommitted dash-phase work to
  `~/rhino-gdiplus-shim-wip-20261212.patch`.
- Restored the native KDE launcher `rhino9-native` (also on the Desktop).
- Removed the experimental parity harness from the clean branch working tree;
  it remains available on the archived branch.
- Removed the experimental user Flatpak installation (data kept), restored the
  stock Wine `gdiplus.dll` in the Flatpak runtime, restored Microsoft's
  `gdiplus.dll` and `*gdiplus=native` in both Flatpak prefixes, restored the
  upstream host launcher, and removed the local Flatpak remote.
- The Flatpak is now the clean upstream system installation (commit
  `c1e584b6`), and `flatpak run --command=rhino-linux ... --help` uses the
  upstream launcher.

No GDI+ fixes have been applied on this branch.

## 9. Open questions

- Which build was used when the three regressions were observed: the Flatpak/host
  entry, `rhino9`, or another native install?
- Which upstream build is the "original branch" reference: v1.5.23 or the older
  native runtime recipe?
- What exactly fails in Octopus, and is there an exception/log?
- Is the native-GDI+ dialog hang reproducible on the untouched `rhino9` prefix,
  or only on the Flatpak prefix?
