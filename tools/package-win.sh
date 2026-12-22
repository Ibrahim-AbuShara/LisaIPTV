#!/bin/bash
# The Windows program, ready to hand out, into dist/: LisaIPTV-<version>-windows-x64.zip and, where makensis is there, LisaIPTV-<version>-windows-x64-setup.exe
# (tools/win-libs.sh once on the computer itself, then this in the build box).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; WL="${WINLIBS:-$ROOT/dist/winlibs}"
"$ROOT/tools/build.sh" windows
VER="$(sed -n 's/.*"version": *"\([^"]*\)".*/\1/p' "$ROOT/pkg/appinfo.json")"; NAME="LisaIPTV-$VER-windows-x64"
STAGE="$(mktemp -d)"; trap 'rm -rf "$STAGE"' EXIT; A="$STAGE/LisaIPTV"; mkdir -p "$A/assets" "$A/licenses" "$ROOT/dist"
cp "$ROOT/build/windows/LisaIPTV.exe" "$WL"/sdl/SDL2-*/x86_64-w64-mingw32/bin/SDL2.dll "$WL/mpv/libmpv-2.dll" "$WL"/curl/curl-*-mingw/bin/libcurl-x64.dll "$A/"
cp "$ROOT/pkg/appinfo.json" "$A/"   # (the version shown in Settings)
cp "$ROOT"/assets/{icon.png,logo.png,splashicon.png,splashbg.jpg,cacert.pem,whatsnew.json,awards.json} "$ROOT"/assets/icons*.json "$A/assets/"
cp -R "$ROOT/assets/fonts" "$ROOT/assets/i18n" "$ROOT/assets/sounds" "$ROOT/assets/guide" "$ROOT/assets/flags" "$A/assets/"
cp "$ROOT/LICENSE" "$A/LICENSE.txt"; cp "$ROOT"/pkg/windows/licenses/* "$A/licenses/"
cp "$ROOT"/third_party/licenses/{crypto-algorithms-public-domain,lucide-ISC,micro-ecc-BSD-2-Clause,phosphor-MIT}.txt "$A/licenses/"
cp "$WL"/sdl/SDL2-*/LICENSE.txt "$A/licenses/SDL2-zlib.txt"; cp "$WL"/zlib/zlib-*/LICENSE "$A/licenses/zlib.txt"; cp "$WL"/curl/curl-*-mingw/COPYING.txt "$A/licenses/curl.txt"
for d in "$WL"/curl/curl-*-mingw/dep/*/; do n="$(basename "$d")"; [ "$n" = trurl ] || cat "$d"/COPYING* "$d"/LICENSE* 2>/dev/null > "$A/licenses/curl-$n.txt" || true; done   # (the libraries inside curl's; trurl is a program we leave out)
# nothing personal may travel in the package
if grep -rlI -e "$HOME/" -e 'C:[\\/]Users[\\/]' "$A" || grep -la -e "$ROOT/src/" -e 'C:[\\/]Users[\\/]' "$A/LisaIPTV.exe"; then echo "a path of the build computer is in the package"; exit 1; fi
rm -f "$ROOT/dist/$NAME.zip" "$ROOT/dist/$NAME-setup.exe"
python3 - "$STAGE" "$ROOT/dist/$NAME.zip" <<'P'
import os, sys, time, zipfile
top, out = sys.argv[1:]
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for d, ds, fs in os.walk(top):
        ds.sort()
        for f in sorted(fs):
            p = os.path.join(d, f); i = zipfile.ZipInfo(os.path.relpath(p, top), time.gmtime()[:6]); i.compress_type = zipfile.ZIP_DEFLATED; i.external_attr = 0o644 << 16
            z.writestr(i, open(p, 'rb').read())
P
if command -v makensis >/dev/null; then makensis -V2 -INPUTCHARSET UTF8 -DVER="$VER" -DSTAGE="$A" -DOUT="$ROOT/dist/$NAME-setup.exe" -DICO="$ROOT/pkg/windows/LisaIPTV.ico" "$ROOT/pkg/windows/setup.nsi"; else echo "note: no makensis: the zip only"; fi
ls -l "$ROOT/dist/$NAME"*
