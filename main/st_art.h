// Beyond Earth for the reTerminal Sticky - ink pictures: a scene for every question and ending, and the faces of the rulers.
// All of it is drawn with a few shapes, in black, white and two greys, the way a woodcut would be.
#pragma once
#include "be_sim.h"
#include <stdbool.h>

typedef enum {
    ST_PIC_NONE = 0, ST_PIC_DROUGHT, ST_PIC_WALKERS, ST_PIC_GEARS, ST_PIC_SWORDS, ST_PIC_STORM, ST_PIC_DOVE, ST_PIC_BOOK, ST_PIC_RINGS,
    ST_PIC_COMET, ST_PIC_SPY, ST_PIC_FIREWORKS, ST_PIC_MINE, ST_PIC_FLIGHT, ST_PIC_RAID, ST_PIC_SHIP, ST_PIC_GOLD, ST_PIC_MASK,
    ST_PIC_CROWD, ST_PIC_CRANE, ST_PIC_WINTER, ST_PIC_FEVER, ST_PIC_FLOOD, ST_PIC_DRUM, ST_PIC_CARAVAN, ST_PIC_TENT, ST_PIC_FIRE,
    ST_PIC_BEAST, ST_PIC_CROWN, ST_PIC_BALLOT, ST_PIC_CRADLE, ST_PIC_SUNRISE, ST_PIC_RUIN, ST_PIC_LETTER, ST_PIC_DOME, ST_PIC_TREE,
    ST_PIC_TOWER, ST_PIC_TABLE, ST_PIC_GATE, ST_PIC_WHEAT,
    ST_PIC_COLUMNS, ST_PIC_WRECK, ST_PIC_LIGHT, ST_PIC_CAMP, ST_PIC_BRIDGE, ST_PIC_DOOR, ST_PIC_CAVE, ST_PIC_DECK, ST_PIC_LANDING, ST_PIC_ROCKS, ST_PIC_ICE,
    ST_PIC_SILENT, ST_PIC_THRONE, ST_PIC_VOLCANO, ST_PIC_MOONS, ST_PIC_VOW, ST_PIC_STATUE, ST_PIC_CHILD, ST_PIC_MARCH, ST_PIC_SIEGE, ST_PIC_CONQUEST, ST_PIC_COUNT
} st_pic_t;

void st_art(int x, int y, int w, int h, int pic, int era);            // with a frame; best from about 240 x 200 up
void st_art_ruler(int x, int y, int size, const be_game_t *g, int nation);     // size: width; the height is size * 9 / 8
int st_art_decision(const be_game_t *g);                              // the picture for the open question
int st_art_twist(int twist);                                           // be_twist_t
int st_art_ending(int era, int ending);                               // be_end_t, 0 = the realm fell
int st_art_place_pic(const be_game_t *g, int target);                 // the picture for a strange place, see be_act_trip
void st_art_place(int cx, int cy, int kind);                          // its sign of 30 x 30 for the map, be_trip_t
void st_art_age(int cx, int cy, int age);                             // a sign of 26 x 26 for the map
void st_art_icon(int x, int y, int size, int icon, bool white);   // mv_icon_t in a square; white: on black
