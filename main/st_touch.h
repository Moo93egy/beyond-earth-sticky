// Turns the reports of the touch sensor into whole touches: one down, one up. Contact is lost for a moment when a finger
// presses lightly or a report cannot be read; that is still the same touch. Knows nothing of the board.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { ST_TOUCH_NEWS_NONE = -1 };                       // reports: finger count, or "nothing new, or not readable"
typedef enum { ST_TOUCH_NOTHING, ST_TOUCH_DOWN, ST_TOUCH_UP } st_touch_news_t;

typedef struct {
    int x0, y0, x, y;                                   // where it went down, where it was last
    int64_t down_at, seen_at, gone_at;                  // ms; gone_at 0: not reported as gone
    bool on;
} st_touch_t;

st_touch_news_t st_touch_report(st_touch_t *t, int fingers, int x, int y, int64_t now_ms);

#ifdef __cplusplus
}
#endif
