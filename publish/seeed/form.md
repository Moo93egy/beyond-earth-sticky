# Seeed Playground form, field by field

Form: https://www.seeedstudio.com/sticky/playground/firmware/ , "Submit with the form". Read on 2026-12-26.

0.2.0 was sent as a new project on 2026-12-27 and is on the Playground (seen 2026-12-29). Send a new
version as "Update an existing project", "Update a .bin project": it asks only for the project, version, image, notes,
channel, name and email. Don't send a second new project.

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
| Version | 0.6.0 |
| Complete image | `beyond-earth-sticky-0.6.0.bin` (written at 0x0) |
| Channel | Stable, as 0.2.0 is listed |
| I flashed this exact package ... | tick it yourself |
| Project page | https://github.com/Moo93egy/beyond-earth-sticky |
| Author / submitter name | Moo93egy |
| Author page | https://github.com/Moo93egy |
| Email for the review result | your own; Seeed says it is not shown |
| Documentation link | https://github.com/Moo93egy/beyond-earth-sticky#readme |

## Release & device test notes (up to 1000)

```text
0.6.0, a much bigger game. New since 0.2.0:
- Choose Calm, Fair or Hard. Rivals follow secret plans and can win; hunger, fever and revolt come in steps you can turn.
- Journeys to strange places and flights with a crew, with answers that show their chance.
- You are a ruler who grows old and chooses an heir; every ten years the people ask for a promise.
- War in three choices, with generals.
- A fifth era under the sea, twists in every new world, tales that remember, scars and roads on the map.
- Any button wakes the game, straight back to it, and the sleep picture is redrawn every 5 minutes for up to two hours.
- After a rocket launch the game goes back to the screen it was ordered from.

Worlds from 0.2.0 load and go on. One merged image for address 0x0. Tested by the author on a real reTerminal Sticky. Built with ESP-IDF 5.4.
```

## Usage instructions (up to 2000)

```text
Install: choose Flash Now and connect the Sticky by USB. The image replaces the firmware on the device. Installing it again keeps your world but resets the settings.

Play: touch a town on the map and choose Visit to walk through it, talk to people and give orders. "Your realm" opens sciences, laws, rivals, charts and the ways to win. The button at the top changes how fast time passes, and ? explains the picture you are looking at. A question from your people opens by itself: touch an answer.

Buttons: hold AI for 2 seconds to sleep; the last picture stays on the panel. Press any button to wake. The world moves on slowly while the device sleeps.

No account, network or SD card is needed.
```
