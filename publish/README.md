# Publishing

Before either route: try the image on a real Sticky, take a photo of the game running, make this repository public.

## Test on a real Sticky

- [ ] First start: title, then the map
- [ ] Main workflow: visit a town, give an order, open every menu, answer a question
- [ ] Touch in all corners; UP, DOWN and AI buttons; sound
- [ ] Sleep (hold AI 2 seconds) and wake
- [ ] Power off and on: the world is still there
- [ ] Unplug USB, plug it in, install the same image again: the world is still there
- [ ] Note the device revision and the version, 0.1.1

## Seeed's Sticky Playground

Form: https://www.seeedstudio.com/sticky/playground/firmware/ ("Submit with the form"). It takes the texts of
`seeed/firmware.json`, the photo and the merged image (address 0x0), and opens the pull request itself.

By hand: a pull request to https://github.com/Seeed-Projects/reterminal-sticky-playground-registry with
`seeed/firmware.json` in `firmwares/beyond-earth/`, a README with the test results, the photo as `assets/preview.jpg` and
the image in `firmware/0.1.1/`. `npm run create:manifest -- beyond-earth 0.1.1` writes the manifest.

## bmorcelli's Launcher

Without a catalog: copy the merged image to the SD card, or upload it on the Launcher's web page, and install it there.
In the Launcher's settings turn "DeepSleep starts Launcher" off, or waking the game opens the Launcher.

Catalog: ask in an issue at https://github.com/bmorcelli/Launcher/issues, or publish on M5Burner. An issue needs:

- name and version: Beyond Earth 0.1.1
- category: `seeedstudio-reterminal-sticky`
- the merged image of the GitHub release (its partition table tells the Launcher to make the `be_world` partition)
- a cover picture and a short text
