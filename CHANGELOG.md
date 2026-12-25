# Changelog

## 0.1.3

Faster answers, after a study of how other apps for the Sticky do it:

- A town is only painted again when something in it changed. Opening a menu over it, closing it or choosing the next person
  takes about 1/40 of the work; the pictures are the same, dot for dot. Borders on the map are redrawn with 1/4 of it.
- The town picked on the map is painted in advance, while the panel shows the map.
- The next picture is drawn while the panel still shows the one before, and the panel only ever gets the newest.
- Buttons act when the finger lands. Where a swipe can start, for questions, a new world and the second touch of a
  drastic order they still act when it leaves.
- The panel gets its data at 20 MHz instead of 10 (SSD1677), only the rows that changed, and not a second time afterwards.
  It stays powered for 3 seconds instead of 1.2, and a finger wakes it before there is anything to show.
- The world moves every 4 seconds, and 3 seconds after a touch. Saving waits for a pause.
- Larger processor caches, because the pictures lie in the slow external memory.
- The log on USB splits the time from touch to picture into finger, drawing, waiting and panel.
- New test: the main loop with a simulated finger and panel (`tests/test_loop.c`).

## 0.1.2

Touch, after the first report from a real Sticky:

- A quick touch on another row counts at once, or answers with the "no" sound if the row is gone. The same row again,
  before the picture has answered, is the same order and stays silent. Before, both clicked and nothing happened.
- Full, flashing updates wait until the screen has been left alone for 5 seconds (or 40 quick updates).
- No step of the world while a finger is on the glass or in the 4 seconds after it (3 before); no saving either.
- A finger that slips up to 24 pixels, a short loss of contact, and the edge of a button all count. The sensor is asked
  every 10 ms instead of 20.
- The log on USB says how long it took from touch to picture.

## 0.1.1

- The world has its own partition with two copies: a power cut while saving leaves the older one, and installing the
  same image again keeps the world.
- Ready for bmorcelli's Launcher: its NVS is too small to replace a saved world, and the game no longer clears an NVS it
  shares with other firmware.
- The image asks for 16 MB of flash instead of 32: Seeed's documents name both sizes, and this one starts on either.

Not yet tried on a board.

## 0.1.0

First version for the reTerminal Sticky. Rules of the AI Passport version 0.7 (tales, echoes of old decisions, battles on
the map, conquest, best runs) with the history charts of the ESP-Mosaico version. Not yet tried on a board.
