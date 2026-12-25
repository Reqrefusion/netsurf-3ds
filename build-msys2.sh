#!/usr/bin/env bash
#
# Build NetSurf 3DS from an MSYS2 shell on Windows.
#
# The host tools (convert_image, convert_font, split-messages, xxd) are
# compiled with the MSYS2 UCRT64 compiler, while the browser is cross-built
# with devkitARM.
#
# Override these variables when the tools are installed elsewhere:
#   MSYS2_PREFIX  (default: /c/msys64/ucrt64)
#   DEVKITPRO     (default: /opt/devkitpro)
#   DEVKITARM     (default: $DEVKITPRO/devkitARM)
#   JOBS          (default: 4)

set -euo pipefail

MSYS2_PREFIX=${MSYS2_PREFIX:-/c/msys64/ucrt64}
# Ignore Windows-style DEVKITPRO/DEVKITARM from the parent environment.
# Use NETSURF_DEVKITPRO/NETSURF_DEVKITARM to select a custom POSIX prefix.
DEVKITPRO=${NETSURF_DEVKITPRO:-/opt/devkitpro}
DEVKITARM=${NETSURF_DEVKITARM:-$DEVKITPRO/devkitARM}
DEVKIT_TOOLS=${NETSURF_DEVKIT_TOOLS:-/c/devkitPro/tools}
JOBS=${JOBS:-4}

MSYS2_WIN=$(cygpath -m "$MSYS2_PREFIX")

export PATH="$MSYS2_PREFIX/bin:/c/msys64/usr/bin:$DEVKITARM/bin:$DEVKIT_TOOLS/bin:$PATH"
export DEVKITPRO
export DEVKITARM
export BUILD_CC="$MSYS2_PREFIX/bin/gcc.exe"
export PKG_CONFIG="$MSYS2_PREFIX/bin/pkg-config.exe"
export HOST_PKG_CONFIG="PKG_CONFIG_PATH=$MSYS2_WIN/lib/pkgconfig $MSYS2_PREFIX/bin/pkg-config.exe"
export SDL3DS_PKGCONFIG="$DEVKITPRO/portlibs/3ds/lib/pkgconfig"

if [[ "${WITH_CIA:-0}" == "1" ]]; then
  exec make -j"$JOBS" "$@"
else
  exec make NOCIA=1 -j"$JOBS" "$@"
fi
