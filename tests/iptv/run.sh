#!/bin/bash
# tests/iptv/run.sh : core/iptv.c against the stand-in provider (tools/docker/run.sh tests/iptv/run.sh)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"; P=8899
gcc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter -Wno-misleading-indentation -Wno-format-truncation -g -fsanitize=${SAN:-address,undefined} -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$ROOT/tests/iptv/test.c" "$ROOT/src/core/iptv.c" "$ROOT/src/core/fresh.c" "$ROOT/src/core/art.c" "$ROOT/third_party/cjson/cJSON.c" -lcurl -lpthread -lm -o "$ROOT/build/iptv_test"
node "$ROOT/tests/iptv/mock.js" $P > "$ROOT/build/iptv_requests.txt" & M=$!; ARABIC=1 node "$ROOT/tests/iptv/mock.js" $((P + 1)) > /dev/null & M2=$!; trap 'kill $M $M2' EXIT; sleep 1
"$ROOT/build/iptv_test" "http://127.0.0.1:$P" "http://127.0.0.1:$((P + 1))"
gcc -std=c11 -D_GNU_SOURCE -Wall -Wno-misleading-indentation -Wno-format-truncation -g -fsanitize=${SAN:-address,undefined} -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$ROOT/tests/iptv/art_test.c" "$ROOT/src/core/art.c" "$ROOT/third_party/cjson/cJSON.c" -lpthread -lm -o "$ROOT/build/art_test"
"$ROOT/build/art_test"
