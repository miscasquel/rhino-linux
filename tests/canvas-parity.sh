#!/usr/bin/env bash
# canvas-parity.sh — compare Wine's builtin GDI+ with Microsoft's on the
# Grasshopper canvas primitives. See tests/gdiplus-parity/README.md for the
# two prefixes this needs; it is a developer test, not part of a fresh install.
set -euo pipefail
exec "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/gdiplus-parity/run.sh" "$@"
