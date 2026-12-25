// The reTerminal Sticky's hardware for this game: panel, touch, buttons, buzzer, battery and deep sleep.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { ST_EV_PRESS, ST_EV_TOUCH, ST_EV_AI, ST_EV_AI_HOLD, ST_EV_UP, ST_EV_DOWN } st_event_kind_t;
// PRESS: a finger went down at x0, y0. TOUCH: the same finger left at x1, y1.
typedef struct { st_event_kind_t kind; int16_t x0, y0, x1, y1; uint32_t pic; int64_t down_ms, up_ms; } st_event_t;   // times for touches only

typedef struct { uint16_t hz, ms; } st_tone_t;          // a melody ends with { 0, 0 }; hz 0 is a pause

esp_err_t st_board_init(bool *woke);                    // woke: by the AI button from deep sleep
esp_err_t st_panel_init(void);
esp_err_t st_input_init(void (*finger_down)(int x, int y, uint32_t pic));
bool st_board_event(st_event_t *e, int wait_ms);
bool st_board_finger(void);                             // a finger is on the glass

// The panel works on its own task. A picture may only be handed over when it is idle; the buffer must stay as it is
// until then. pic is the number that touches carry once the picture is on the glass. Only the rows from y0 up to y1 are
// different from the picture before.
bool st_panel_idle(void);
void st_panel_mono(const uint8_t *bits, uint32_t pic, bool full, int y0, int y1);
void st_panel_gray4(const uint8_t *bits, uint32_t pic);
int st_panel_partials(void);                            // quick updates since the last full one
uint32_t st_panel_glass(void);                          // the picture on the glass
void st_panel_same(uint32_t pic);                       // a new number for the picture that is already there

void st_board_play(const st_tone_t *melody);
int st_board_battery(void);                             // percent, -1 unknown
bool st_board_powered(void);                            // on USB power
void st_board_sleep(void) __attribute__((noreturn));    // until the AI button is pressed

#ifdef __cplusplus
}
#endif
