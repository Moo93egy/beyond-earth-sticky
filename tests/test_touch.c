// The touch sensor's reports, every 10 ms, become whole touches.
#include "st_touch.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); exit(1); } } while (0)
static int downs, ups;
static int64_t now, up_at;
// each letter is 10 ms: x finger at (100, 50), y at (140, 50), 0 reported as gone, - nothing new or not readable
static st_touch_t play(const char *reports)
{
    st_touch_t t = { 0 };
    downs = ups = 0;
    now = 1000;
    for (const char *p = reports; *p; p++, now += 10) {
        int n = *p == '-' ? ST_TOUCH_NEWS_NONE : *p != '0';
        st_touch_news_t e = st_touch_report(&t, n, n > 0 ? (*p == 'y' ? 140 : 100) : 0, n > 0 ? 50 : 0, now);
        downs += e == ST_TOUCH_DOWN;
        if (e == ST_TOUCH_UP) { ups++; up_at = now; }
    }
    return t;
}

int main(void)
{
    st_touch_t t = play("---xxxx0-----");
    CHECK(downs == 1 && ups == 1 && t.x0 == 100 && t.y == 50 && up_at == 1100);      // 30 ms after it was gone
    t = play("xx0xx0-xyy0----");                         // pressed lightly
    CHECK(downs == 1 && ups == 1 && t.x0 == 100 && t.x == 140);
    play("xx-----x-x0----");                             // reports that got lost
    CHECK(downs == 1 && ups == 1);
    play("xx0---xx0----");                               // two quick taps stay two
    CHECK(downs == 2 && ups == 2);
    play("xx----------------------");                    // the end got lost
    CHECK(downs == 1 && ups == 1 && up_at == 1160);
    play("000---000");
    CHECK(!downs && !ups);
    printf("touch tests passed\n");
    return 0;
}
