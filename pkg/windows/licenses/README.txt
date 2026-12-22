LisaIPTV for Windows is free software under the GNU General Public License, version 3 (LICENSE.txt, in the folder above).
It is a modified version of Stremio Origin for webOS (https://github.com/stremio-origin/webos).

Its full source code, with the scripts that build this program: https://github.com/Ibrahim-AbuShara/LisaIPTV

Libraries that come with it as separate files, as their makers built them:

libmpv-2.dll
  The video player mpv, v0.42.0-269-gafd386480 (GPL, version 2 or later; this build is under version 3), with FFmpeg
  (N-129782-ga08586ab6), libass, libplacebo and the other libraries those use inside it, each under its own GPL-compatible licence.
  mpv's source:      https://github.com/mpv-player/mpv/tree/afd386480
  FFmpeg's source:   https://github.com/FFmpeg/FFmpeg/tree/a08586ab6
  How it was built, with the source address of every library in it:
                     https://github.com/shinchiro/mpv-winbuild-cmake/tree/20261210
SDL2.dll
  SDL 2.32.10 (zlib licence, SDL2-zlib.txt). https://github.com/libsdl-org/SDL
libcurl-x64.dll
  curl 8.24.0 (curl.txt) with LibreSSL, nghttp2, nghttp3, ngtcp2, libssh2, libpsl, brotli, zstd and zlib-ng inside it
  (curl-*.txt). https://curl.se/windows/

Inside LisaIPTV.exe:
  zlib 1.4 (zlib.txt); SHA-256 and AES by Brad Conte (public domain, crypto-algorithms-public-domain.txt); micro-ecc
  (BSD-2-Clause, micro-ecc-BSD-2-Clause.txt); FreeType, HarfBuzz, FriBidi, libass, cJSON, stb, qrcodegen and libwebp, whose
  licences are with their sources in the program's source code, under third_party.
  Icons: some drawn from Lucide (ISC, lucide-ISC.txt); the Settings icon is from Phosphor Icons (MIT, phosphor-MIT.txt).

This software comes with no warranty.
This product uses the TMDB API but is not endorsed or certified by TMDB.
