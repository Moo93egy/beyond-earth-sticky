# Beyond Earth for the reTerminal Sticky

A small civilization that lives on e-paper: a world map, towns with people who have names, rivals, sciences, laws, great
works, and eight ways to win, from a colony on Mars to a union of all nations. Five eras tell five stories. It is the same game as on the
Folotoy AI Passport, the ESP-Mosaico and the CardputerZero, with new screens for a black and white 800 x 480 touch panel.

## Playing

| Touch or key | What it does |
|---|---|
| Tap a city, tap it again | pick it, visit it |
| Tap a person, tap again | meet them, help them or decide for them |
| Swipe left or right | next page, or the next person in a town |
| UP / DOWN | next city, person or page |
| AI button | pause the clock or go on; hold it 2 seconds to sleep; any button wakes it |
| Clock button at the top | one picture is a month, a season or a year |
| ? | help for the screen you see |

- The world moves in steps: about every 4 seconds one new picture. Menus, help and questions stop the clock.
- Rivals have shapes, not colours: ours is a filled circle, the others are an open square, triangle and diamond.
- Ages come and go: a long winter, a fever, golden years, a trade boom, war drums, a rising sea that redraws the coast.
- Your realm, Rivals: touch a ruler to ask for gold, food, a loan or teachers, to offer gifts or a wedding, to sign
  treaties, or to threaten, spy and make war. The number beside each group shows how much of it they would accept now.
- Danger, chosen for each new world: Calm, Fair or Hard. Rivals follow secret plans and may win before you, unite against
  a giant, and crises come in three steps.
- War: march on a city from its menu. Three questions follow, each a few months after the other: the way, the plan and what
  becomes of the city. The map shows the armies. One campaign at a time, and half of your army goes.
- Your realm, Goal, Ways to win: the eight endings and how far you are. The world goes on after each of them.
- A dashed box is an order that is not possible now. War, attacks and other drastic orders ask for a second tap, and that
  tap only counts once the question is on the glass.
- Asleep, the world goes on by one month every 5 minutes and the picture on the panel with it, two years at most. It stops
  at the first question. Below 6% battery the picture stays as it is.
- With bmorcelli's Launcher, waking goes straight back to the game. The way to the Launcher is Settings, Open the Launcher.
- A click means that the touch was taken. Until the picture answers, touching the same thing again changes nothing.
- The world is saved 15 seconds after an order, once you pause, every 5 minutes, and before sleep.
- Settings: sound, sleep after 5 or 15 minutes (on battery only), turn the picture around, clean the screen.

## Building

ESP-IDF 5.4, nothing else to download:

    . $IDF_PATH/export.sh
    idf.py build
    idf.py -p PORT flash

Flashing replaces the firmware that is on the board. The world has its own partition (`be_world`), so installing the game
again keeps it. How to submit the game to Seeed's Playground and to bmorcelli's Launcher: `publish/README.md`.

## Testing without a board

    tests/run.sh pictures

runs the rules for hundreds of years, opens worlds saved by older versions, plays the first minutes by touching the real
screens, cuts the power while saving, looks at every screen of all eras for cut or overlapping text and small targets, and lets a random player loose.
It needs a C compiler; the pictures end up in the directory given.

## How it is built

| File | Part |
|---|---|
| `main/game/` | rules (`be_sim`, `be_war`, `be_trip`, `be_house`, `be_peril`, `be_rival`, `be_age`, `be_era`) and coloured pixel art, shared with the other versions |
| `main/mv_view.c` | which screen is open and what is on it |
| `main/st_canvas.c`, `st_scene.c`, `st_ui.c` | drawing for e-paper: text and shapes, map and towns in ink, the screens |
| `main/st_art.c` | ink pictures for questions and endings, faces of the rulers, icons: all drawn by code |
| `main/st_app.c` | the game without the board: clock, touches, pictures |
| `main/st_slots.c` | two copies of the saved world, safe against power cuts |
| `main/st_touch.c` | whole touches from the reports of the sensor |
| `tests/test_loop.c` | the main loop with a simulated finger and panel |
| `main/st_board.cpp`, `main.c` | panel, touch, keys, buzzer, battery, sleep, storage |

The save format is version 12. The loader also accepts versions 4 to 11; the tests open 64 older worlds: 24 of version 4 and
8 each of version 7 (0.1.3), 8 (0.2.1), 9 (0.3.0), 10 (0.4.0) and 11 (0.5.0).

MIT licence; parts of others are listed in `THIRD_PARTY_NOTICES.md`.
