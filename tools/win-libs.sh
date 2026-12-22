#!/bin/bash
# The Windows build's libraries, into dist/winlibs: each file from its maker's own page, checked against the SHA-256 noted
# here. Run on the computer itself (Git Bash on Windows, or Linux with bsdtar: the player comes as a .7z).
#   tools/win-libs.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; D="$ROOT/dist/winlibs"; mkdir -p "$D/dl"
SDL=2.32.10 CURL=8.24.0_4 ZLIB=1.4 MPV=20261210 MPVGIT=afd386480c
TAR="$(command -v bsdtar || echo /c/Windows/System32/tar.exe)"
get() { # <folder> <sha256> <address>
  local f="$D/dl/$(basename "$3")"; [ -f "$f" ] || { echo "== $3"; curl -fL --retry 3 -o "$f.part" "$3"; mv "$f.part" "$f"; }
  local h; h="$(sha256sum "$f" | cut -d' ' -f1)"; [ "$h" = "$2" ] || { echo "$(basename "$f"): SHA-256 is $h, expected $2"; exit 1; }
  [ -d "$D/$1" ] && return
  local t; t="$(mktemp -d "$D/unpack.XXXXXX")"; ( cd "$t" && "$TAR" -xf "../dl/$(basename "$f")" )
  for _ in 1 2 3 4 5 6; do mv "$t" "$D/$1" && return; sleep 2; done; return 1; }   # (a virus scanner may hold the new files for a moment)
get sdl  83a5d74012311edc3c0d40ea6faecbe57ad692aa033fa5dc273cc937e3938ff2 "https://github.com/libsdl-org/SDL/releases/download/release-$SDL/SDL2-devel-$SDL-mingw.tar.gz"
get mpv  9f7cb0c52e4e1297aa5ab2e33fe59273b81646a8d93b9361042d8d4c875d3af5 "https://github.com/shinchiro/mpv-winbuild-cmake/releases/download/$MPV/mpv-dev-x86_64-$MPV-git-$MPVGIT.7z"
get curl 0dde57adcdb805c3eb0a1200d944527c19c16bddc84c5465ce3efdad7b4e4064 "https://curl.se/windows/dl-$CURL/curl-$CURL-win64-mingw.zip"
get zlib 02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584 "https://github.com/madler/zlib/releases/download/v$ZLIB/zlib-$ZLIB.tar.gz"
echo "libraries ready in dist/winlibs"
