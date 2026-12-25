// Beyond Earth for the reTerminal Sticky - the pictures: an ink map of the world and the towns in black and white.
#pragma once
#include "mv_view.h"
#include "st_canvas.h"

#define ST_MAP_TILE 18                             // screen pixels for one tile of the world
#define ST_MAP_W (BE_MAP_W * ST_MAP_TILE)          // 540
#define ST_MAP_H (BE_MAP_H * ST_MAP_TILE)          // 342
#define ST_TOWN_W 672                              // the whole town, 2 screen pixels for one art pixel
#define ST_TOWN_H 304

// Memory for the pictures (external RAM on the board): a coloured work picture, a plane of the
// town that was painted last, two planes to work on, and two for the map.
#define ST_SCENE_WORK_BYTES ((size_t)480 * ST_TOWN_H * 2)
#define ST_SCENE_PLANE_BYTES ((size_t)ST_TOWN_W * ST_TOWN_H)
void st_scene_init(uint16_t *work, uint8_t *plane_a, uint8_t *plane_b, uint8_t *map_base, uint8_t *town, uint8_t *shore);

// The world as an ink map, at x, y of the canvas. sel: picked city or -1. ms: moves the ships and armies.
void st_scene_map(int x, int y, const be_game_t *g, int sel, uint32_t ms);
void st_scene_map_city(const be_game_t *g, int city, int *x, int *y);   // where it lies on the map picture
void st_scene_marker(int cx, int cy, int r, int nation);                // each nation has its own shape

// A town or colony. Shows w columns of it from column crop on. fine: for the four greys of a still picture.
void st_scene_town(int x, int y, int w, int crop, const be_game_t *g, int city, int focus, uint32_t ms, bool fine);
void st_scene_town_ready(const be_game_t *g, int city, uint32_t ms);    // paints it in advance, so showing it is quick
void st_scene_face(int x, int y, const be_game_t *g, int citizen);      // 88 x 88
void st_scene_title(void);                                              // the whole canvas
uint32_t st_scene_day(uint32_t step);                                   // a moment in bright daylight for picture number step
