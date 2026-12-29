#!/bin/sh
# Tests on a PC, no board needed. With a directory as argument it keeps the pictures (PNG if Pillow is there, else PGM).
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F="-O1 -g -Wall -Wextra -Wno-sign-compare -Wno-format-truncation -fsanitize=address,undefined -fno-sanitize-recover=undefined -DST_TEST -Imain -Imain/game"
SIM="main/game/be_sim.c main/game/be_rival.c main/game/be_age.c main/game/be_peril.c main/game/be_trip.c main/game/be_house.c main/game/be_war.c main/game/be_era.c"
( cc $F $SIM tests/test_sim.c -lm -o "$T/sim" && "$T/sim" && : > "$T/sim.ok" ) > "$T/sim.log" 2>&1 &
( cc $F $SIM tests/test_save.c -lm -o "$T/save" && "$T/save" tests/worlds-v4.bin tests/worlds-v7.bin tests/worlds-v8.bin tests/worlds-v9.bin tests/worlds-v10.bin tests/worlds-v11.bin && : > "$T/save.ok" ) > "$T/save.log" 2>&1 &
( cc $F main/st_slots.c tests/test_slots.c -o "$T/slots" && "$T/slots" && : > "$T/slots.ok" ) > "$T/slots.log" 2>&1 &
( cc $F main/st_touch.c tests/test_touch.c -o "$T/touch" && "$T/touch" && : > "$T/touch.ok" ) > "$T/touch.log" 2>&1 &
mkdir -p "$T/stub/freertos"
for h in esp_err esp_heap_caps esp_log esp_ota_ops esp_partition esp_random esp_system esp_timer nvs_flash freertos/FreeRTOS freertos/task; do echo '#include "stub.h"' > "$T/stub/$h.h"; done
[ -n "$1" ] && mkdir -p "$1"
( for f in main/game/*.c main/mv_view.c main/st_canvas.c main/st_font_data.c main/st_scene.c main/st_art.c main/st_ui.c main/st_app.c tests/test_ui.c; do echo "$f"; done |
    xargs -P 4 -I{} sh -c 'cc '"$F"' -c "$1" -o "'"$T"'/$(basename "$1").o"' _ {} && cc $F "$T"/*.c.o -lm -o "$T/ui" &&
  rm "$T/test_ui.c.o" && cc $F -Wno-clobbered -Wno-unused-value -I"$T/stub" -Itests tests/test_loop.c main/st_slots.c "$T"/*.c.o -lm -o "$T/loop" ) > "$T/build.log" 2>&1 &
wait
cat "$T/build.log"
( "$T/loop" && : > "$T/loop.ok" ) > "$T/loop.log" 2>&1 &
for t in play screens0 screens1 screens2 screens3 screens4 random; do
    D=; [ -n "$1" ] && D="$1/${t%[0-9]}" && mkdir -p "$D"
    ( "$T/ui" $t $D && : > "$T/$t.ok" ) > "$T/$t.log" 2>&1 &
done
wait
[ -n "$1" ] && python3 2>/dev/null -c '
import glob, os, sys
from PIL import Image
for p in glob.glob(sys.argv[1] + "/*/*.pgm"): Image.open(p).save(p[:-3] + "png"); os.remove(p)' "$1"
BAD=0
for t in sim save slots touch loop play screens0 screens1 screens2 screens3 screens4 random; do [ -f "$T/$t.ok" ] && tail -n 1 "$T/$t.log" || { BAD=1; echo "== $t FAILED"; sort "$T/$t.log" | uniq -c | sort -rn | head -n 60; }; done
exit $BAD
