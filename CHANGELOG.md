# Changelog

## 0.6.0

The new parts as one game, looked at again as a whole. War, a fifth era, and fewer questions. War comes to older worlds too.

- War in three choices. Which way do you march, straight or the long way round? What is the plan in front of the city: storm
  it, come from behind or lay siege? Each answer shows its chance. And what becomes of the city: keep it, plunder it or give
  it back for peace. The map shows armies on their way and tents around a besieged city.
- When rivals march on you, you see them coming. Meet them in the open, shut the gates or pay them.
- Generals: each rival has one, careful, bold or clever, and it shows in how they wait for you. Your best soldier leads
  yours, learns, gets scars, and can fall. Six new tales tell of them.
- A fifth era, Under the Sea: domes on the sea floor, a kraken, whales, and a way up to dry land. With its own story, five
  tales, eight great works, words, map, towns and pictures.
- Fewer questions: after an answer the world is quiet for half a year, unless there is war, a crisis, a journey or a
  promise. A decade asks about as often as in 0.3.0, and seldom twice in a short time.
- More has four rows again: Your people (with Your house), This world, History and fame, The game.
- Hard is harder than in 0.5.0, and its sciences cost a little less.

## 0.5.0 (test version)

A house of your own, and a world that remembers. Rulers, promises and tales come to older worlds too; twists need a new one.

- You are a ruler with a gift and a flaw, and you grow old. When the ruler dies or hands over the crown, you choose one
  of three who could come next. More, Your house shows them all.
- Every new world gets two of twelve twists: two moons, a sleeping mountain, a rival who cannot die, empty mines, black
  soil, falling stars, three brothers and more. They change the rules, for the rivals as well. More, This world.
- Every ten years the people want a promise. You pick one of three, out of twelve kinds. They remember if it was kept.
- 66 tales that remember: cities taken and lost, old rulers, people who came back from a journey, wars, broken promises.
- The map keeps scars: burnt land after a war, ruins, craters and the mountain. Roads run between friends.
- Rivals burn land and leave ruins in their own wars. 6 new pictures.

## 0.4.0 (test version)

Journeys. They come to every world, older ones too.

- Strange places appear on the map: ruins, a wreck, a light. Send one of your people. Four pictures follow, each with two
  or three answers, and every answer shows its chance. It depends on who went: trade, skill and character.
- They bring home metal, science, fame and secrets, which come back years later. They can also get scars, or die.
- Flights with a crew are journeys: choose what the rocket takes along, get through trouble on the way, and land it.
- Far journeys, only from a colony: the asteroid field, the ice moon and the silent ship, with other names in other eras.
- 37 scenes, 18 ways to come home and 12 new pictures.

## 0.3.0 (test version)

A world that fights back. Older worlds load and stay Calm, as they were; choose the danger when you begin a new one.

- After a launch the game goes back to the screen it was ordered from. Before, the player was left in the town after the
  liftoff. Building a rocket soon after a launch opened the town too, and so did the star ship at its ending.
- Danger for a new world: Calm (as before), Fair or Hard.
- Rivals with a plan: each works in secret on a star ship, five great works or all the trade. Find out, sabotage it, pay
  them to wait or join in. If a rival is first, that ending is closed to you.
- A coalition of rivals against a realm that is far ahead. Gifts, weddings and alliances break it up.
- Crises in three steps: a hungry year, a fever, songs of revolt. What you do in the first two steps decides the end.
- Success costs: a large realm pays governors, a full treasury draws thieves, and a city that stays unhappy leaves.
- Easier menus: the advice under Goal opens the place where you can follow it, and More has four rows instead of eight.


## 0.2.1

Sleep, also together with bmorcelli's Launcher. Tried on a real Sticky with the Launcher installed.

- Waking goes straight back to the game. The Launcher's bootloader opens the Launcher after every deep sleep; the game now
  turns the wake-up into an ordinary restart, after which that bootloader starts the last firmware.
- UP and DOWN wake the game too.
- The sleep picture is drawn again every 5 minutes, one month later each time (it was a month per 10 minutes, shown only
  after waking). After 24 months, two hours, or at a question the world waits and the picture stays.
- The world also went to sleep for nothing when the Launcher came in between: the months asleep were lost. Fixed.
- Settings, Open the Launcher: only there when a launcher started the game.

## 0.2.0

A bigger world. Worlds of 0.1.x load and go on.

- Rivals: 18 things to do with them instead of 5, in four groups. Ask for gold, food, a loan or their teachers; offer a
  gift, food, science or a wedding; trade pact, alliance, joint expedition, help in a war, peace between others; demand
  gold, spy, war and peace, or make them obey and pay tribute. Rivals also come to you, quarrel among themselves, and a
  fallen nation can rise again.
- Ages: every few years the whole world changes for 6 to 12 years. Winter and the rising sea redraw the coast.
- New towns are founded, by you and by rivals.
- Eight endings instead of two, listed under Ways to win. The world goes on after each.
- Stories: two more chapters in each era, two more tales per era and four instead of two in a world, 18 new questions.
- Pictures: an ink picture for every question and ending, a face for every ruler, icons in the menus, a compass, a sea
  serpent, stars over great works and the current age on the map, snow, rain and bunting over the towns.
- Two cities no longer get the same name.
- Drawing a picture takes no more work than in 0.1.3 (instructions counted on a PC).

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
