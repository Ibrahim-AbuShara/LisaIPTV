#!/bin/bash
# tests/iptv/shots.sh <out dir> [name ...] : the Linux preview against the stand-in provider, a picture (and a log) of each
# screen. Run in the build box:  DOCKER_ARGS="-v <host dir>:/shots" tools/docker/run.sh tests/iptv/shots.sh /shots
# (needs tools/build.sh linux first; each case has its own home folder and its own provider, and all run together)
set -uo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; OUT="${1:?out dir}"; shift; ONLY=" $* "; mkdir -p "$OUT"; APP="${APP:-$ROOT/build/linux/stremioorigin}"
Xvfb :7 -screen 0 1920x1080x24 >/dev/null 2>&1 & sleep 1.5; export DISPLAY=:7 LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=2 SB_NO_TEXTINPUT=1 SB_WINDOW=960x540 SDL_AUDIODRIVER=dummy LANG=en_US.UTF-8 SB_OPEN_AT=300
PORT=9100
# shot <name> <seconds> <signed in 0/1> <"frame ..." list of frames> <env assignments...>
shot() { local name=$1 secs=$2 in=$3 frames=$4; shift 4; [ "$ONLY" = "  " ] || [[ "$ONLY" == *" $name "* ]] || return 0; PORT=$((PORT + 1)); local port=$PORT
  local SCRIPT=""; [[ "${1:-}" == SCRIPT=* ]] && { SCRIPT="${1#SCRIPT=}"; shift; }
  ( H="$(mktemp -d)"; D="$H/Library/Application Support/StremioOrigin"; mkdir -p "$D"
    env "$@" node "$ROOT/tests/iptv/mock.js" $port > "$OUT/$name.requests" 2>&1 & M=$!; sleep 0.7
    if [ $in = 1 ]; then python3 "$ROOT/tests/iptv/seed.py" "$D" "http://127.0.0.1:$port"; fi
    if [[ " $* " == *" ARABIC=1 "* ]]; then printf 00000000000000000000testkey > "$D/tmdb.key"; export SB_TMDB="http://127.0.0.1:$port/3"; fi # (a stand-in key for the stand-in TMDB)
    S=""; for f in $frames; do S="$S${S:+,}$f:$OUT/$name-$f.png"; done
    [ "$name" = phone ] && ( sleep 9; for p in $(seq 8080 8110); do curl -s -m 1 -o "$OUT/phone.html" "http://127.0.0.1:$p/t/0123456789abcdef/login" && grep -q Username "$OUT/phone.html" && curl -s -m 2 -w "posted to $p: %{http_code}\n" --data-urlencode "server=http://127.0.0.1:$port/get.php?username=demo&password=demo%20pass%2B1&type=m3u_plus" -d "user=&pass=" "http://127.0.0.1:$p/t/0123456789abcdef/login/set" && break; done ) &
    env "$@" HOME="$H" SB_SHOTS="$S" SB_SCRIPT="${SCRIPT//@PORT/$port}" timeout $secs "$APP" > "$OUT/$name.log" 2>&1 & A=$!
    last="$OUT/$name-${frames##* }.png"; rm -f "$last"; for i in $(seq $((secs * 2))); do [ -s "$last" ] && break; kill -0 $A 2>/dev/null || break; sleep 0.5; done
    [ -s "$last" ] && echo "$name: pictures taken" || echo "$name: STOPPED EARLY"; sleep 0.5; kill $A 2>/dev/null; wait $A; kill $M; rm -rf "$H" ) & }
. "$ROOT/tests/iptv/cases.sh"
wait $(jobs -p | tail -n +2); kill %1 2>/dev/null; exit 0
