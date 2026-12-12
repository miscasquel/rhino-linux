#!/usr/bin/env bash
# run.sh — build scene.exe and render every scene with builtin and native gdiplus.
#
# Needs two Wine prefixes sharing one runtime:
#   $WINE_BUILTIN_PREFIX  no gdiplus override (Wine's builtin gdiplus)
#   $WINE_NATIVE_PREFIX   Microsoft's gdiplus.dll + "*gdiplus"="native"
# and the runtime at $WINE (defaults match the test layout under $HOME).
# MODE=hdc renders through a memory DC like a real window; the default is an
# image surface (Graphics.FromImage), which takes gdiplus' software paths.
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WINE="${WINE:-$HOME/rhino-prefix-tests/wine-test/bin/wine}"
BUILTIN="${WINE_BUILTIN_PREFIX:-$HOME/rhino-prefix-tests/probe-builtin}"
NATIVE="${WINE_NATIVE_PREFIX:-$HOME/rhino-prefix-tests/probe-native}"
SCENES="${SCENES:-capsule ghcapsule wire grad list tree joins zoom text lines}"
MODE="${MODE:-bitmap}"

x86_64-w64-mingw32-gcc -O2 -o "$here/scene.exe" "$here/scene.c" -lgdiplus -lgdi32 -luser32 || exit 1
mkdir -p "$here/out"

export WINEDEBUG=-all
failed=0
for scene in $SCENES; do
    WINEPREFIX="$BUILTIN" "$WINE" "$here/scene.exe" "$here/out/$scene-$MODE-builtin.raw" "$scene" "$MODE" >/dev/null 2>&1 ||
        { echo "FAIL $scene: builtin gdiplus render failed"; failed=1; continue; }
    WINEPREFIX="$NATIVE"  "$WINE" "$here/scene.exe" "$here/out/$scene-$MODE-native.raw"  "$scene" "$MODE" >/dev/null 2>&1 ||
        { echo "FAIL $scene: native gdiplus render failed"; failed=1; continue; }
    python3 "$here/diff.py" "$here/out/$scene-$MODE-native.raw" "$here/out/$scene-$MODE-builtin.raw" "$scene" || failed=1
done
exit "$failed"
