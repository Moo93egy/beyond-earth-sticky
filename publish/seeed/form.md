# Seeed Playground form, field by field

Form: https://www.seeedstudio.com/sticky/playground/firmware/ , "Submit with the form". Read on 2026-12-26.

0.2.0 was sent as a new project on 2026-12-27 and was not listed yet that day. Once Beyond Earth is on the Playground, send
a new version as "Update an existing project", "Update a .bin project": it asks only for the project, version, image,
notes, channel, name and email. Don't send a second new project.

| Field | Enter |
|---|---|
| What are you sharing? | New project |
| Submission type | Upload firmware |
| Project name | Beyond Earth |
| Category | Fun |
| One-sentence summary (up to 140) | A small civilization on e-paper: grow cities, meet people, face rivals, and leave for Mars. |
| License | MIT |
| Real photo | `publish/seeed/assets/preview.jpg` |
| Logo | leave empty |
| Version | 0.2.1 |
| Complete image | `beyond-earth-sticky-0.2.1.bin` (written at 0x0) |
| Channel | Beta |
| I flashed this exact package ... | tick it yourself |
| Project page | https://github.com/Moo93egy/beyond-earth-sticky |
| Author / submitter name | Moo93egy |
| Author page | https://github.com/Moo93egy |
| Email for the review result | your own; Seeed says it is not shown |
| Documentation link | https://github.com/Moo93egy/beyond-earth-sticky#readme |

## Release & device test notes (up to 1000)

```text
0.2.1: sleep and waking. Waking goes straight back to the game, also with bmorcelli's Launcher installed; UP, DOWN and AI all wake it; the sleep picture is redrawn every 5 minutes as the world moves on, for two hours at most. One merged image for address 0x0.

What is in it: a world map with towns to visit, four eras, 18 kinds of deals with rivals, world ages that change the map, and eight endings. The world is saved on the device and goes on after sleep and power off.

Tested by the author on a real reTerminal Sticky: sleep, waking and opening the Launcher in 0.2.1; first start, the main game, touch and buttons, power off and on, and installing again in 0.2.0. Built with ESP-IDF 5.4.
```

## Usage instructions (up to 2000)

```text
Install: choose Flash Now and connect the Sticky by USB. The image replaces the firmware on the device. Installing it again keeps your world but resets the settings.

Play: touch a town on the map and choose Visit to walk through it, talk to people and give orders. "Your realm" opens sciences, laws, rivals, charts and the ways to win. The button at the top changes how fast time passes, and ? explains the picture you are looking at. A question from your people opens by itself: touch an answer.

Buttons: hold AI for 2 seconds to sleep; the last picture stays on the panel. Press any button to wake. The world moves on slowly while the device sleeps.

No account, network or SD card is needed.
```
