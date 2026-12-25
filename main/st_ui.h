// Beyond Earth for the reTerminal Sticky - draws a screen of the game on the canvas and knows what a finger touches.
#pragma once
#include "mv_view.h"
#include "st_canvas.h"

#define ST_IN_PAGE 100       // extra mv_input_t kind: a = pages to turn, handled by the UI itself
#define ST_HITS 40

typedef struct { int16_t x, y, w, h; mv_input_t in; } st_hit_t;
typedef struct {             // everything that can be touched in one picture
    st_hit_t hit[ST_HITS];
    int n;
    uint8_t screen;
    bool pages, people;      // swipes turn pages, or go to the next person
} st_hits_t;

typedef struct {
    struct { uint8_t screen; int16_t arg, page; } at[MV_DEPTH];    // the open page of each screen in the stack
    int pages;               // of the picture drawn last
    uint32_t day;            // picture number: moves the people and ships
} st_ui_t;

// Draws the whole canvas. toast: short message or NULL. report: text box over everything, or NULL.
void st_ui_draw(st_ui_t *ui, const be_game_t *g, const mv_nav_t *nav, const mv_view_t *v, const char *toast, const char *report, st_hits_t *hits);
void st_ui_turn(st_ui_t *ui, const mv_view_t *v, int pages);
bool st_ui_find(const st_hits_t *hits, int x, int y, mv_input_t *in);
void st_ui_splash(const be_game_t *g, bool loaded);
void st_ui_sleep(const be_game_t *g, const mv_nav_t *nav);     // stays on the glass while the board sleeps
