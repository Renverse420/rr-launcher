#!/usr/bin/env bash
# Builds the launcher on Windows from Git Bash, with devkitPPC unpacked in C:\devkitPro (no installer, no msys2):
#   ./build.sh [make arguments]        e.g.  ./build.sh PACK=luminous      ./build.sh clean
# devkitPPC's make rules put unix-style folders in front of PATH; the dummy first entry is what a native make then loses.
set -e
export DEVKITPRO=C:/devkitPro
export DEVKITPPC=$DEVKITPRO/devkitPPC
export TMPDIR="$(cygpath -m "${TEMP:-/tmp}")"
export PATH="/c/devkitPro/tools/dummy:/c/devkitPro/tools/make:/c/devkitPro/devkitPPC/bin:/c/devkitPro/tools/bin:$PATH"
cd "$(dirname "$0")"
exec make "$@"
