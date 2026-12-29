// Beyond Earth for the reTerminal Sticky - the game as a whole. Original code, MIT licence.
//
// E-paper takes about half a second for a picture, so the world moves in steps the eye can follow: every few seconds one
// new picture, a month, a season or a year later. Touches are taken at any time, also while a picture is changing. They
// count for the picture the player saw, never for one that was still on its way.
#include "st_app.h"
#include "be_art.h"
#include "be_paint.h"
#include "st_scene.h"
#include "st_ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PICTURE_MS 4000          // from one step of the world to the next
#define QUIET_MS   3000          // no step this soon after a touch: the player is reading or aiming
#define TOAST_MS   4000
#define SAVE_SOON_MS 15000       // after an order
#define SAVE_EVERY_MS 300000
#define SAVE_LATE_MS 30000       // writing holds up everything, so it waits for a pause of the player, but not longer than this
#define PREPARE_MS 60000         // after a touch: somebody is playing
#define SWIPE 90
#define SLIP 24                  // pixels, 2.6 mm: a finger that moved less than this meant the place where it went down
#define CLEAN_AFTER 20           // quick updates, then a full one clears what is left of older pictures
#define CLEAN_AT_LAST 40         // that many: even if the player is busy
#define CLEAN_QUIET_MS 5000
#define REST_MINUTES 5           // of sleep for one month, and for one new sleep picture
#define REST_MONTHS 24           // at most

ART_BIG be_game_t st_game;
mv_nav_t st_nav;
st_wants_t st_wants;

ART_BIG static mv_view_t s_v;
static st_ui_t s_ui;
static struct { st_hits_t hits; uint32_t pic; } s_seen[3];      // the picture on the glass, the one the panel works on, the one waiting
static int s_seen_at;            // of these: the newest
static bool s_sent, s_pressed;   // the panel has the newest picture; the finger on the glass has been obeyed
static uint32_t s_shown;         // the newest picture that reached the glass
static uint32_t s_pic, s_answered;    // number of the newest picture; the last one drawn before the last touch was obeyed
static mv_input_t s_last;        // that touch
static struct { mv_input_t in; uint32_t pic; bool on; } s_click;      // the last touch that clicked
static bool s_dirty, s_runs;     // s_runs: the clock of the world
static int s_film;               // pictures left of a launch
static mv_nav_t s_before;         // where the player was before it
static int64_t s_step_at, s_input_at, s_save_at, s_saved_at, s_toast_until;
static char s_toast[48], s_report[400];
static uint8_t s_decision;

static const uint8_t k_months[4] = { 0, 1, 3, 12 };

void st_app_begin(void)
{
    mv_init(&st_nav);
    memset(&s_ui, 0, sizeof(s_ui));
    memset(&st_wants, 0, sizeof(st_wants));
    s_toast[0] = s_report[0] = 0;
    s_pic = s_answered = s_shown = 0;
    memset(s_seen, 0, sizeof(s_seen));
    s_click.on = s_sent = s_pressed = false;
    s_film = 0;
    s_save_at = 0;
}

void st_app_start(bool loaded, uint32_t seed, int64_t now)
{
    if (!loaded) {
        be_init(&st_game, seed);
        st_nav.depth = 1;                        // first run: choose the era, map and rivals
        st_nav.scr[1] = MV_CONFIRM_NEW;
    }
    s_step_at = s_input_at = s_saved_at = now;
    s_toast_until = 0;
    s_decision = st_game.decision;
    s_dirty = true;
}

void st_app_toast(const char *text)
{
    snprintf(s_toast, sizeof(s_toast), "%s", text);
    s_toast_until = -1;                          // the time starts when it is on the glass
    s_dirty = true;
}

static void sound(int sfx) { if (st_nav.volume && sfx) st_wants.sfx = (uint8_t)sfx; }

static int biggest_city(void)
{
    int best = -1;
    for (int i = 0; i < BE_CITIES; i++) {
        const be_city_t *c = &st_game.city[i];
        if (c->used && c->owner == BE_PLAYER && c->site == BE_SITE_EARTH && (best < 0 || c->pop > st_game.city[best].pop)) best = i;
    }
    return best;
}

// the launch was only a look at the town: back to the screen it was ordered from
static void film_end(void)
{
    if (!s_film) return;
    s_film = 0;
    st_nav.depth = s_before.depth;
    memcpy(st_nav.scr, s_before.scr, sizeof(st_nav.scr));
    memcpy(st_nav.arg, s_before.arg, sizeof(st_nav.arg));
    memcpy(st_nav.sel, s_before.sel, sizeof(st_nav.sel));
    st_nav.help_seen = s_before.help_seen;
}

static void after_input(int64_t now)
{
    s_input_at = now;
    s_dirty = true;
    sound(st_nav.sfx);
    if (st_nav.toast[0]) st_app_toast(st_nav.toast);
    else s_toast[0] = 0;
    st_nav.toast[0] = 0;
    int home = biggest_city();
    if (st_nav.sfx == MV_SFX_LAUNCH && home >= 0 && st_game.ext.ended != 1) {      // go and see it leave: a few pictures in a row
        s_before = st_nav;
        st_nav.depth = 1;
        st_nav.scr[1] = MV_TOWN;
        st_nav.arg[1] = (int16_t)home;
        st_nav.sel[1] = -1;
        st_nav.help_seen |= 1u << MV_TOWN;
        s_ui.day = (s_ui.day / 12 + 1) * 12;
        s_film = 5;
    }
    switch (st_nav.cmd) {
    case MV_CMD_SAVE: st_wants.save = true; break;
    case MV_CMD_NEW:
        be_init_world(&st_game, ((uint32_t)now * 2654435761u) ^ p_hash((uint32_t)now, st_game.map_seed, 77), st_nav.new_opt[0], st_nav.new_opt[1], st_nav.new_opt[2]);
        be_set_difficulty(&st_game, st_nav.new_opt[3]);
        be_set_twists(&st_game, 0, 0);
        s_decision = 0;
        s_step_at = now;
        st_wants.save = true;
        st_app_toast("A new world is born");
        break;
    case MV_CMD_SLEEP: st_wants.sleep = true; break;
    case MV_CMD_LAUNCHER: st_wants.launcher = true; break;
    case MV_CMD_CLEAN: st_wants.clean = true; break;
    default: break;
    }
    st_nav.cmd = MV_CMD_NONE;
    if (st_nav.world_changed) {
        st_nav.world_changed = false;
        if (!s_save_at) s_save_at = now + SAVE_SOON_MS;
    }
}

static const st_hits_t *hits_of(uint32_t pic)
{
    for (int i = 0; pic && i < 3; i++) if (s_seen[i].pic == pic) return &s_seen[i].hits;
    return NULL;
}

bool st_app_target(int x, int y, uint32_t pic)
{
    mv_input_t in;
    const st_hits_t *h = hits_of(pic);
    return h && st_ui_find(h, x, y, &in);
}

// E-paper answers late, so people touch once more. As long as the answer is not on the glass, the same touch again means
// the same order, not a second one. That also keeps two hurried touches from starting a war.
static bool same(const mv_input_t *a, const mv_input_t *b)
{
    return a->kind == b->kind && a->screen == b->screen && a->a == b->a && a->b == b->b &&
           (a->kind == MV_IN_ROW || a->kind == MV_IN_HELP || a->kind == MV_IN_BACK || a->kind == MV_IN_TAB || a->kind == MV_IN_REALM || a->kind == MV_IN_CARD);
}
static bool again(const mv_input_t *in, uint32_t pic)
{
    return pic <= s_answered && (same(in, &s_last) || (in->kind == MV_IN_ROW && st_nav.armed_act && st_nav.armed_act == in->a && st_nav.armed_arg == in->b));
}

bool st_app_click(int x, int y, uint32_t pic)
{
    mv_input_t in;
    const st_hits_t *h = hits_of(pic);
    if (!h || !st_ui_find(h, x, y, &in) || again(&in, pic)) return false;
    if (s_click.on && s_click.pic == pic && same(&in, &s_click.in)) return false;       // the first one still waits in line
    s_click.in = in;
    s_click.pic = pic;
    s_click.on = true;
    return true;
}

void st_app_finger(int64_t now) { s_input_at = now; }

bool st_app_clean(int partials, bool drawing, int64_t now)
{
    if (!drawing && s_runs) return false;        // the next step of the world is a better moment than one more flash
    return partials >= CLEAN_AT_LAST || (partials >= CLEAN_AFTER && now - s_input_at >= CLEAN_QUIET_MS);
}

static bool touch(int x0, int y0, int x1, int y1, uint32_t pic, int64_t now)
{
    const st_hits_t *h = hits_of(pic);
    mv_input_t in;
    if (!h || st_wants.sleep) return false;
    s_input_at = now;
    int dx = x1 - x0, dy = y1 - y0;
    if ((h->pages || h->people) && abs(dx) > SWIPE && abs(dx) > 2 * abs(dy)) {           // like turning a page
        if (h->pages) in = (mv_input_t){ .kind = ST_IN_PAGE, .screen = h->screen, .a = dx < 0 ? 1 : -1 };
        else in = (mv_input_t){ .kind = dx < 0 ? MV_IN_NEXT : MV_IN_PREV, .screen = h->screen };
    } else if (!st_ui_find(h, x0, y0, &in)) return false;
    else if (in.kind != MV_IN_SCENE && (abs(dx) > SLIP || abs(dy) > SLIP)) {                                                   // slid off: changed their mind
        mv_input_t up;
        if (!st_ui_find(h, p_clamp(x1, 0, ST_W - 1), p_clamp(y1, 0, ST_H - 1), &up) || up.kind != in.kind || up.a != in.a || up.b != in.b) { s_click.on = false; return false; }
    }
    if (again(&in, pic)) return false;
    bool late = pic <= s_answered;               // aimed at a picture that did not show yet what the touch before did
    s_answered = s_pic;
    s_last = in;
    if (s_film) { film_end(); st_nav.sfx = MV_SFX_BACK; after_input(now); return true; }         // seen enough
    if (s_report[0]) { s_report[0] = 0; st_nav.sfx = MV_SFX_BACK; after_input(now); return true; }
    if (in.kind == ST_IN_PAGE) {
        if (in.screen != s_v.screen) { sound(MV_SFX_DENY); return false; }
        st_ui_turn(&s_ui, &s_v, in.a);
        st_nav.sfx = MV_SFX_MOVE;
        st_nav.armed_act = 0;
        after_input(now);
        return true;
    }
    mv_input(&st_nav, &st_game, &in);            // checks that what was touched is still there
    if (late && !st_nav.sfx) st_nav.sfx = MV_SFX_DENY;       // it clicked, so say that nothing came of it
    after_input(now);
    return true;
}

bool st_app_touch(int x0, int y0, int x1, int y1, uint32_t pic, int64_t now)
{
    if (!s_pressed) return touch(x0, y0, x1, y1, pic, now);
    s_pressed = false;
    return false;
}

// Most apps wait for the finger to leave. That is needed where a swipe can start, and it leaves a way back from what
// cannot be undone: those touches still count when the finger leaves. The others gain the time it rests on the glass.
bool st_app_press(int x, int y, uint32_t pic, int64_t now)
{
    s_pressed = false;
    const st_hits_t *h = hits_of(pic);
    mv_input_t in;
    if (!h || st_wants.sleep || h->screen == MV_DECISION || h->screen == MV_CONFIRM_NEW || h->screen == MV_GAMEOVER || !st_ui_find(h, x, y, &in)) return false;
    switch (in.kind) {
    case MV_IN_BACK: case MV_IN_HELP: case MV_IN_TAB: case MV_IN_REALM: case MV_IN_SPEED: break;
    case MV_IN_ROW: if (h->pages || st_nav.armed_act) return false; break;
    case MV_IN_PREV: case MV_IN_NEXT: break;                 // buttons beside the town, no place to swipe
    default: if (h->pages || (h->people && x < ST_TOWN_W)) return false; break;
    }
    s_pressed = true;
    return touch(x, y, x, y, pic, now);
}

void st_app_button(st_button_t b, int64_t now)
{
    if (st_wants.sleep) return;
    if (s_film) { film_end(); st_nav.sfx = MV_SFX_BACK; after_input(now); return; }
    mv_input_t in = { .kind = b == ST_BTN_AI ? MV_IN_PAUSE : b == ST_BTN_UP ? MV_IN_PREV : MV_IN_NEXT };
    mv_build(&st_nav, &st_game, &s_v);
    in.screen = (uint8_t)s_v.screen;
    if (s_report[0]) { s_report[0] = 0; st_nav.sfx = MV_SFX_BACK; }
    else if (b == ST_BTN_AI || st_nav.help_open || s_v.is_map || (s_v.is_scene && !s_v.scene_menu)) mv_input(&st_nav, &st_game, &in);
    else {
        st_ui_turn(&s_ui, &s_v, b == ST_BTN_UP ? -1 : 1);
        st_nav.sfx = MV_SFX_MOVE;
        st_nav.armed_act = 0;
    }
    after_input(now);
}

// One month. False: something needs the player, so the clock stops here.
static bool month(void)
{
    uint16_t log = st_game.log_total;
    be_step(&st_game);
    mv_check_run(&st_nav, &st_game);
    if (st_game.log_total != log) {
        const be_log_t *l = be_log_get(&st_game, 0);
        if (l && l->kind == BE_LOG_SPACE) sound(MV_SFX_SPACE);
        else if (l && l->kind == BE_LOG_WAR) sound(MV_SFX_WAR);
    }
    if (st_game.ach_new) {
        char t[48];
        snprintf(t, sizeof(t), "Achievement: %s", be_ach_name(st_game.ach_new - 1));
        be_era_text(st_game.era, t, sizeof(t));
        st_app_toast(t);
        sound(MV_SFX_FANFARE);
        st_game.ach_new = 0;
    }
    if (st_game.decision && st_game.decision != s_decision) sound(MV_SFX_EVENT);
    s_decision = st_game.decision;
    return !(st_game.decision || st_game.game_over || st_game.ext.ended == 1);
}

bool st_app_tick(int64_t now)
{
    if (st_wants.sleep) return false;
    // the clock runs while the player looks at the world; menus, help and questions stop it
    s_runs = st_nav.speed && (s_v.is_map || (s_v.is_scene && !s_v.scene_menu)) && !st_nav.help_open && !s_report[0] && s_pic &&
                !(st_game.decision || st_game.game_over || st_game.ext.ended == 1);
    if (!s_runs || s_film) s_step_at = now - PICTURE_MS + QUIET_MS;
    else if (!s_dirty && now - s_step_at >= PICTURE_MS && now - s_input_at >= QUIET_MS) {
        s_step_at = now;
        for (int i = 0; i < k_months[st_nav.speed] && month(); i++) { }
        s_ui.day++;
        s_dirty = true;
    }
    if (s_toast[0] && s_toast_until > 0 && now > s_toast_until) { s_toast[0] = 0; s_dirty = true; }
    int64_t save_at = s_save_at ? s_save_at : s_saved_at + SAVE_EVERY_MS;
    if (now > save_at && (now - s_input_at >= QUIET_MS || now > save_at + SAVE_LATE_MS)) {
        s_save_at = 0;
        s_saved_at = now;
        st_wants.save = true;
    }
    if (st_nav.settings_changed) { st_nav.settings_changed = false; st_wants.settings = true; }
    if (s_film && !s_dirty && s_shown == s_pic) {
        if (s_film == 1) film_end();
        else s_film--;
        s_ui.day++;
        s_dirty = true;
    }
    return s_dirty;
}

uint32_t st_app_draw(void)
{
    s_dirty = false;
    s_pic++;
    if (s_sent) s_seen_at = (s_seen_at + 1) % 3;             // else the newest one is replaced before anybody saw it
    s_sent = false;
    s_seen[s_seen_at].pic = 0;
    mv_build(&st_nav, &st_game, &s_v);
    st_ui_draw(&s_ui, &st_game, &st_nav, &s_v, s_toast, s_report, &s_seen[s_seen_at].hits);
    s_seen[s_seen_at].pic = s_pic;
    return s_pic;
}

void st_app_sent(uint32_t pic) { s_sent = pic == s_pic; }

void st_app_prepare(int64_t now)
{
    if (s_v.is_map && s_v.sel_city >= 0 && now - s_input_at < PREPARE_MS) st_scene_town_ready(&st_game, s_v.sel_city, st_scene_day(s_ui.day));
}

void st_app_shown(uint32_t pic, int64_t now)
{
    s_shown = pic;
    if (pic == s_pic && s_toast[0] && s_toast_until < 0) s_toast_until = now + TOAST_MS;
}

bool st_app_may_sleep(int64_t now)
{
    return st_nav.autosleep && !s_film && now - s_input_at > (st_nav.autosleep == 2 ? 900000 : 300000);
}

uint32_t st_app_rest_next(uint32_t minutes)
{
    if (!st_nav.speed || st_game.decision || st_game.game_over || st_game.ext.ended == 1 || minutes / REST_MINUTES >= REST_MONTHS) return 0;
    return REST_MINUTES - minutes % REST_MINUTES;
}

void st_app_rested(uint32_t minutes)
{
    uint32_t months = st_nav.speed && !st_nav.help_open ? minutes / REST_MINUTES : 0, done = 0;
    int32_t pop = be_nation_pop(&st_game, 0);
    uint16_t log = st_game.log_total;
    int vol = st_nav.volume;
    if (months > REST_MONTHS) months = REST_MONTHS;
    st_nav.volume = 0;
    bool on = !(st_game.decision || st_game.game_over || st_game.ext.ended == 1);
    while (on && done < months) { on = month(); done++; }
    st_nav.volume = vol;
    s_toast[0] = 0;
    if (!done) return;
    int n = snprintf(s_report, sizeof(s_report), "WHILE YOU RESTED\n%u %s passed.\nPeople: %+ld\nNew in the chronicle: %u\n",
                     (unsigned)done, done == 1 ? "month" : "months", (long)(be_nation_pop(&st_game, 0) - pop), (unsigned)(uint16_t)(st_game.log_total - log));
    for (int i = 0; i < BE_CITIZENS && n < (int)sizeof(s_report) - 90; i++) {
        const be_citizen_t *c = &st_game.cit[i];
        if (c->used && c->fav) n += snprintf(s_report + n, sizeof(s_report) - (size_t)n, "\n%s: food %d, health %d", c->first, c->food, c->health);
    }
    if (st_game.decision) snprintf(s_report + n, sizeof(s_report) - (size_t)n, "\n\nA decision awaits you!");
    st_wants.save = true;
    s_dirty = true;
}
