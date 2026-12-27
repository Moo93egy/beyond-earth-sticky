// Beyond Earth for the reTerminal Sticky - the game as a whole, without the board: clock, touches, pictures.
// main.c feeds it with touches and buttons and carries out what it asks for; the tests do the same on a PC.
#pragma once
#include "mv_view.h"
#include "st_canvas.h"

typedef enum { ST_BTN_AI = 0, ST_BTN_UP, ST_BTN_DOWN } st_button_t;

typedef struct {             // the board carries these out and clears them
    bool save;               // write the world
    bool settings;           // write the settings
    bool sleep;              // go to sleep
    bool launcher;           // save and start the launcher
    bool clean;              // next picture with a full, flashing update
    uint8_t sfx;             // mv_sfx_t
} st_wants_t;

extern be_game_t st_game;
extern mv_nav_t st_nav;
extern st_wants_t st_wants;

void st_app_begin(void);                                     // before the settings are read
void st_app_start(bool loaded, uint32_t seed, int64_t now_ms);    // st_game holds the saved world if loaded
// A finger went down at x0, y0 and left at x1, y1. pic: number of the picture on the glass when it went down.
// Returns true if it touched something. Does nothing if st_app_press has obeyed that finger already.
bool st_app_touch(int x0, int y0, int x1, int y1, uint32_t pic, int64_t now_ms);
// A finger went down. Obeyed at once if that is what a finger there can only mean; else it depends on where it leaves.
bool st_app_press(int x, int y, uint32_t pic, int64_t now_ms);
bool st_app_target(int x, int y, uint32_t pic);              // is there something to touch?
bool st_app_click(int x, int y, uint32_t pic);               // a finger went down here: is it worth the click, at once?
void st_app_finger(int64_t now_ms);                          // a finger is on the glass: the world waits
// Time for a full, flashing update after so many quick ones? drawing: there is a new picture to show anyway.
bool st_app_clean(int partials, bool drawing, int64_t now_ms);
void st_app_button(st_button_t b, int64_t now_ms);
bool st_app_tick(int64_t now_ms);                            // runs the world; true: draw a new picture when the panel is free
uint32_t st_app_draw(void);                                  // fills the canvas, returns the number of the picture. Also while the panel is busy
void st_app_sent(uint32_t pic);                              // the panel has it. One that never got there is forgotten
void st_app_prepare(int64_t now_ms);                         // there is time to paint what the player may want to see next
void st_app_shown(uint32_t pic, int64_t now_ms);             // the panel has finished this picture
void st_app_toast(const char *text);
void st_app_rested(uint32_t minutes);         // the board slept: the world went on, slowly
uint32_t st_app_rest_next(uint32_t minutes);                  // asleep for that long: minutes until the next month, 0 = the world stands still
bool st_app_may_sleep(int64_t now_ms);                       // nobody has touched it for the time set in the settings
