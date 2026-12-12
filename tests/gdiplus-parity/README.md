# GDI+ parity harness

Runs the Grasshopper canvas primitives through Wine's builtin `gdiplus.dll` and
through Microsoft's `gdiplus.dll`, then diffs the raw pixels. This is how patch
32 was written: each primitive is drawn at fixed coordinates, so a difference is
a difference in GDI+, not in Grasshopper layout or window size.

## Layout

- `scene.c` — Windows GDI+ program. Scenes: `capsule`, `wire`, `grad`, `list`,
  `tree`, `joins`, `zoom`, `text`, `lines`. `MODE=hdc` renders into a memory DC
  (like a real window) instead of a `Graphics.FromImage` surface.
- `flatten.c` — dumps `GdipFlattenPath`/`GdipWidenPath` points, used to compare
  the geometry Wine produces with Microsoft's, point by point.
- `run.sh` — builds the programs and renders every scene in both prefixes.
- `diff.py` — compares the dumps, writes side-by-side PNGs and a diff image,
  and exits 1 when a scene crosses the regression thresholds.

## Running it

Microsoft's `gdiplus.dll` cannot be shipped with the app; use a throwaway prefix
for the comparison. Both prefixes must share the same patched Wine runtime (the
runtime's builtin `gdiplus.dll` is what is under test):

```bash
# Builtin prefix: no override.
WINEPREFIX=$HOME/rhino-prefix-tests/probe-builtin "$WINE" wineboot -u

# Native prefix: copy Microsoft's DLL in (from an existing Windows install or
# a prefix where winetricks gdiplus was run) and set the override.
cp /path/to/gdiplus.dll \
   $HOME/rhino-prefix-tests/probe-native/drive_c/windows/system32/gdiplus.dll
WINEPREFIX=$HOME/rhino-prefix-tests/probe-native "$WINE" \
   reg add 'HKCU\Software\Wine\DllOverrides' /v '*gdiplus' /t REG_SZ /d native /f

WINE=/path/to/wine-rhino/bin/wine SCENES="list tree joins" ./run.sh
```

`out/` holds the raw dumps and `<scene>-{native,builtin,diff}.png`.

## What the scenes are for

| Scene | Grasshopper primitive | Finds |
|---|---|---|
| `capsule` | `GH_Capsule` 1-px rounded border + gradient inner contour | thin-stroke branch, round joins |
| `ghcapsule` | the exact arc-only `CreateRoundedRectangle` + `CloseAllFigures` at GH zoom | closed figures: the left edge is the closing segment |
| `wire` | 3-px cubic Bezier wire | widening, Bezier flattening |
| `grad` | 5/4-px gradient brush wire | gradient pens on a wide path |
| `list` | 5-px pen, `CompoundArray {0,.4,.6,1}` | compound pens (two parallel bands) |
| `tree` | compound + `DashPattern {3,.5}` + `DashCap.Round` | compound dashes and dash caps |
| `joins` | 10-px V with `Round`, `Miter`, `Bevel` | line joins |
| `zoom` | `UnitWorld` pens under a 2.35× transform | the canvas zoom transform |
| `text` | 9-pt Segoe UI, `ClearTypeGridFit`/`AntiAlias` | text hinting |
| `lines` | 1/3-px straight lines and circles | the AA rasterizer and thin caps |

## Results

With patch 32:

- Compound pens produce the same point-for-point outline as Microsoft's DLL for
  a straight line, and the same two-band pixels on a Bezier.
- Round joins produce the same 16 points as Microsoft's DLL (outer corners are
  one cubic Bezier, inner corners a bevel).
- Round dash caps keep the same dash and gap lengths.
- Straight wide lines match within 1/255; the remaining wire/circle differences
  (max ~44/255 at edge pixels) are Bezier flattening phase, not stroking.
- Text is grayscale AA in Wine and ClearType in Microsoft's DLL; the glyph
  fringes differ, the shapes do not.

The thresholds in `diff.py` are set just above these measured values, so an
unimplemented feature (the old solid compound line reached 170/255) fails.
`ghcapsule` catches the `CloseAllFigures` regression: before the fix, the left
edge of the capsule was not drawn at all.

## Dialog checklist

The native `gdiplus.dll` froze every modal WinForms window. With the builtin DLL
and the launcher's forced `*gdiplus=builtin`, check these by hand in Rhino 9:

1. Open a document whose font family is not installed (or remove a family from
   `drive_c/windows/Fonts`) and accept the missing-font substitution dialog.
2. Open a Grasshopper definition that uses a plug-in that is not installed; the
   "missing plug-in" dialog must open and draw.
3. Trigger Grasshopper's message log (`GH_Archive` / "IO generated N messages")
   on a definition with warnings; the modal prompt must open and respond.
4. In the app, **Repair**, then `rhino-linux --doctor`: both `gdiplus` lines say
   `Wine builtin` and there is no `*gdiplus` override.
