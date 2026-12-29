# Bringing 0.2.0 to the other versions

For the Folotoy AI Passport, the ESP-Mosaico and the CardputerZero. Source: this repository, commit 9a645b2 (0.2.0);
`git diff 42dec71 9a645b2 -- main/game` shows every change to the rules since 0.1.3.
State: compiled for the Sticky and tested on a PC. Not yet tried on a board.

## What is new in the game

- **Rivals**: 18 deals in four groups (was 5). Ask: gold, food, a loan (300, pay back 360 within 8 years), teachers. Offer: gift,
  food for sale, science, wedding. Treaties: trade pact, alliance, joint expedition, join our war, make peace between others.
  War and peace: offer peace, declare war, demand gold, spy, make them obey (needs 3 times their army; they pay tribute).
- **Rivals act too**: they ask for loans back, for help, for allies and for weddings, quarrel among themselves, have civil
  wars, and fallen nations can rise again.
- **Ages** of 6 to 12 years: winter, fever, golden years, trade, war drums, rising sea. Winter lowers and the rising sea raises
  the coast for good, so the map has to be drawn again.
- **New towns** founded by the player and by rivals.
- **Eight endings** (were two): colony, conquest, union (all rivals allied 10 years), five wonders, 20,000 gold of trade, all
  rivals obey 5 years, star ship (5 parts), republic. The world goes on after each.
- **Stories**: 6 chapters per era (was 4), 5 tales per era of which a world tells 4 (was 3 and 2), 18 new questions.
- Fix worth taking even without the rest: `make_city_name` and `make_family_name` compared a name with itself, so all 20 tries
  failed and two towns could share a name. The test is now `g->city[i].name != out`.

## Files to take

| File | What to do |
|---|---|
| `main/game/be_rival.c`, `be_age.c`, `be_peril.c`, `be_trip.c`, `be_house.c`, `be_war.c`, `be_int.h` | new: add them to the build |
| `main/game/be_sim.c`, `be_sim.h`, `be_era.c` | changed: merge if your copy differs from 0.1.3 |
| `main/st_art.c`, `st_art.h` | optional: 36 ink pictures, faces of the rulers, 16 icons, all drawn by code in black, white and greys. Drawing goes through `span()`, `memset` on an 8-bit 800 x 480 canvas and the `ST_*` sizes: replace those for your screen. Scenes scale, best from about 240 x 200 up |
| `tests/test_sim.c`, `test_save.c`, `worlds-v7.bin` | the rules run on a PC without a board: `tests/run.sh` |

The rules need no screen, float or new library. `st_art.c` uses float.

## What the screens have to call

- Deals: for each `d < BE_X_DEALS` with `be_deal_group(d)` equal to the open group, `be_deal_info(g, nation, d, &info)` gives name,
  value, hint, `can` (else dimmed, the hint says why), `here` (else leave it out) and `drastic` (ask twice).
  `be_act_deal(g, nation, d, &msg)` does it. Groups: `BE_G_ASK, OFFER, TREATY, THREAT`. On the Sticky: a rival, then its
  group, then at most five rows.
- Age: `g->ext4.age`, `age_left` (months), `be_age_name(era, age)`, `be_age_desc(age)`.
- Endings: `be_end_name(era, e)`, `be_end_how(e)`, `be_end_progress(g, e, buf, n)`, `be_end_text(g, e, buf, n)`; star ship
  `be_ship_can(g, &why)`, `be_act_ship(g, &msg)`. `ext2.ending` is the one to show while `ext.ended == 1`.
- `ext2.won` now has bit e - 1 for ending e. `ext.recorded` is only a flag; `ext4.rec_won` holds the wins already in the
  best-runs list. See `mv_check_run` in `main/mv_view.c`.
- Questions go up to `BE_D_COUNT` (48): remove any fixed limit such as 32. The story has `BE_CHAPTERS` (6) chapters.
- Coast: anything cached from `be_terrain()` depends on `g->ext4.sea` now; put it into the cache key.

- War: `be_act_attack` only opens a question now (`BE_D_ROUTE`); `BE_D_BATTLE`, `BE_D_CITY` and `BE_D_DEFEND` follow. `be_camp(g, 0)`
  is our army on its way, `be_camp(g, 1)` theirs: from, target, months left of total, marching or besieging.
- Eras: `BE_ERA_COUNT` is 5. Look for `era & 3`, `% 4` and arrays of four.

## Saved worlds

The save format is 12: `ext4` came with version 8 (11,020 bytes here), `ext5` with 9, `ext6` with 10 `ext7` with 11 and `ext8` with 12. `be_load` also reads versions 4 to 11 with the
sizes `V4_SIZE` to `V11_SIZE` in `be_sim.c`; tested with 24 worlds of version 4 and 8 of version 7. Compare these sizes and version
numbers with your own saves before you release: a device whose layout differs needs its own step in `be_load`, or its worlds are lost.
Check that the save area and the load buffer hold the larger world.

## Small screens

Longest texts: a deal's hint up to 95 characters, a question about 120, a ruler's title and name about 20. On the Passport and the
CardputerZero (keys, small screen) the four groups with at most five rows each keep a menu short; the pictures are optional.
