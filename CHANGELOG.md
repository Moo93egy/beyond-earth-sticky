# Changelog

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
