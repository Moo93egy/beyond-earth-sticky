#include "st_touch.h"

#define GONE_MS  30              // reported as gone for this long: really lifted
#define STALE_MS 150             // no report at all for this long: lifted, and the sensor's word for it got lost

st_touch_news_t st_touch_report(st_touch_t *t, int fingers, int x, int y, int64_t now)
{
    if (fingers > 0) {
        t->x = x;
        t->y = y;
        t->seen_at = now;
        t->gone_at = 0;
        if (t->on) return ST_TOUCH_NOTHING;
        t->on = true;
        t->x0 = x;
        t->y0 = y;
        t->down_at = now;
        return ST_TOUCH_DOWN;
    }
    if (!t->on) return ST_TOUCH_NOTHING;
    if (!fingers && !t->gone_at) t->gone_at = now;
    if (t->gone_at ? now - t->gone_at < GONE_MS : now - t->seen_at < STALE_MS) return ST_TOUCH_NOTHING;
    t->on = false;
    t->gone_at = 0;
    return ST_TOUCH_UP;
}
