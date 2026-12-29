# Publishing

Before either route: try the image on a real Sticky, take a photo of the game running, make this repository public.

## Test on a real Sticky

0.2.0, 2026-12-26: the owner reported that everything on this list works. The revision was not given.

- [x] First start: title, then the map
- [x] Main workflow: visit a town, give an order, open every menu, answer a question
- [x] Touch in all corners; UP, DOWN and AI buttons; sound
- [x] Sleep (hold AI 2 seconds) and wake
- [x] Power off and on: the world is still there
- [x] Unplug USB, plug it in, install the same image again: the world is still there
- [ ] Note the device revision

0.2.1, 2026-12-27: installed from the Launcher; the owner reported that sleep, waking and the way back to the Launcher
work as intended.

0.6.0, 2026-12-29: tested on a PC only so far. The device list above still has to be gone through with it.

## Seeed's Sticky Playground

Use the website form; every field is written out in [seeed/form.md](seeed/form.md). Seeed's registry says its pull request
route is closing, so `seeed/firmware.json` is only kept as the record of the texts.

## bmorcelli's Launcher

Without a catalog: copy the merged image to the SD card, or upload it on the Launcher's web page, and install it there.
Since 0.2.1 waking goes straight back to the game. With 0.2.0, turn "DeepSleep starts Launcher" off in the Launcher.

Catalog: listed since 0.2.1 (https://github.com/bmorcelli/Launcher/issues/531). A new version needs no request: the
maintainer's server looks for new GitHub releases every 15 minutes and goes by the file name, so keep
`beyond-earth-sticky-<version>.bin`. Never replace the file of a published release, make a new one (issue 525 there).
