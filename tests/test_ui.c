// Plays the real screens on a PC. A simulated finger touches the 800x480 glass by coordinates, a simulated panel takes
// half a second for each picture. Every screen is checked for cut or overlapping text and for small touch targets.
// With a directory as argument it also writes every picture as it leaves for the panel (PGM).
#include "be_art.h"
#include "st_app.h"
#include "st_scene.h"
#include "st_ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static uint8_t s_px[ST_CANVAS_BYTES], s_a[ST_SCENE_PLANE_BYTES], s_b[ST_SCENE_PLANE_BYTES], s_base[ST_MAP_W * ST_MAP_H], s_town[ST_SCENE_PLANE_BYTES], s_shore[ST_MAP_W * ST_MAP_H], s_out[ST_GRAY4_BYTES];
static uint16_t s_work[ST_SCENE_WORK_BYTES / 2];
static const char *s_dir;
static int64_t s_now = 1000;
static uint32_t s_on_glass;
static bool s_look, s_over;                            // s_over: a box lies over the screen, texts under it are fine
static char s_where[80];

/* ---------------- looking at the texts ---------------- */
typedef struct { int x, y, w, h, n; char s[64]; } box_t;
static box_t s_box[400];
static int s_boxes;
static void on_text(int x, int y, int w, int h, const char *s, int n, bool cut)
{
    if (!s_look || !n) return;
    if (cut) { printf("  cut on %s: \"%s\"\n", s_where, s); fails++; return; }
    if (x < 0 || y < 0 || x + w > ST_W || y + h > ST_H + 2) { printf("  off the glass on %s: \"%.*s\" at %d,%d\n", s_where, n, s, x, y); fails++; }
    if (s_boxes < 400) { box_t *b = &s_box[s_boxes++]; *b = (box_t){ x, y + 4, w, h - 8, n, "" }; snprintf(b->s, sizeof(b->s), "%.*s", n, s); }
}
static uint32_t draw(void) { uint32_t p = st_app_draw(); st_app_sent(p); st_app_shown(p, s_now); s_on_glass = p; return p; }
static void picture(const char *name, bool grey)
{
    static int n;
    char path[300];
    if (!s_dir) return;
    snprintf(path, sizeof(path), "%s/%03d_%s.pgm", s_dir, n++, name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); fails++; return; }
    fprintf(f, "P5\n%d %d\n255\n", ST_W, ST_H);
    if (grey) st_canvas_to_gray4(s_px, s_out, false); else st_canvas_to_mono(s_px, s_out, false);
    for (int i = 0; i < ST_W * ST_H; i++) fputc(grey ? (s_out[i / 4] >> (6 - i % 4 * 2) & 3) * 85 : (s_out[i / 8] >> (7 - i % 8) & 1) * 255, f);
    fclose(f);
}
static void look(const char *name)                       // draws and checks one picture
{
    extern void (*st_text_hook)(int, int, int, int, const char *, int, bool);
    snprintf(s_where, sizeof(s_where), "%s", name);
    st_text_hook = on_text;
    s_look = true;
    s_boxes = 0;
    draw();
    s_look = false;
    for (int i = 0; i < s_boxes && !s_over; i++)
        for (int j = i + 1; j < s_boxes; j++) {
            const box_t *a = &s_box[i], *b = &s_box[j];
            if (!strcmp(a->s, b->s) && abs(a->x - b->x) < 5) continue;       // the white edge of a map name
            if (a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h) {
                printf("  overlap on %s: \"%s\" and \"%s\"\n", name, a->s, b->s);
                fails++;
            }
        }
}
static void shot_over(const char *name) { s_over = true; look(name); s_over = false; picture(name, false); }
static void shot(const char *name) { look(name); picture(name, false); }

/* ---------------- the finger ---------------- */
static bool drag(int x0, int y0, int x1, int y1) { s_now += 700; return st_app_touch(x0, y0, x1, y1, s_on_glass, s_now); }
static bool touch(int x, int y) { bool hit = drag(x, y, x, y); draw(); return hit; }
static mv_view_t s_view;
static const mv_view_t *view(void) { mv_build(&st_nav, &st_game, &s_view); return &s_view; }
static bool find_row(const char *text, int *x, int *y)   // looks for a row with this text, on all pages
{
    for (int page = 0; page < 12; page++) {
        s_boxes = 0; s_look = true; draw(); s_look = false;
        for (int i = 0; i < s_boxes; i++) if (s_box[i].y > 52 && !strncmp(s_box[i].s, text, strlen(text))) { *x = s_box[i].x + 10; *y = s_box[i].y + 5; return true; }
        st_app_button(ST_BTN_DOWN, s_now += 700);
    }
    return false;
}
static void touch_text(const char *text)
{
    int x, y;
    if (!find_row(text, &x, &y)) { printf("  \"%s\" is not on the glass\n", text); fails++; return; }
    touch(x, y);
}
static bool s_launched;                                     // with the way back to the launcher: Settings then has two pages
static void open_screen(int scr, int arg)
{
    st_nav.launched = s_launched;
    st_nav.depth = 1; st_nav.scr[1] = (mv_screen_t)scr; st_nav.arg[1] = (int16_t)arg; st_nav.sel[1] = -1;
    st_nav.armed_act = 0; st_nav.help_open = false;
}
static void check_targets(const char *name)
{
    static st_hits_t h;
    static st_ui_t ui;
    st_ui_draw(&ui, &st_game, &st_nav, view(), NULL, NULL, &h);
    for (int i = 0; i < h.n; i++) if (h.hit[i].w < 48 || h.hit[i].h < 48) { printf("  small target %dx%d on %s\n", h.hit[i].w, h.hit[i].h, name); fails++; }
    CHECK(h.n < ST_HITS);
}
static void all_pages(const char *name)
{
    char t[80];
    look(name);
    check_targets(name);
    picture(name, false);
    for (int p = 1; p < 12; p++) {
        static uint8_t before[ST_CANVAS_BYTES];
        memcpy(before, s_px, sizeof(before));
        st_app_button(ST_BTN_DOWN, s_now += 700);
        snprintf(t, sizeof(t), "%s-%d", name, p + 1);
        look(t);
        if (!memcmp(before, s_px, sizeof(before))) return;
        picture(t, false);
    }
}

static void play(int months, bool rich)                  // rich: goes to space as fast as it can, so that there are colonies to look at
{
    for (int i = 0; i < months; i++) {
        const char *why;
        if (rich) { be_nation_t *us = &st_game.nation[0]; us->gold = 5000; us->metal = 3000; us->fuel = 3000; us->food += 500; us->army += 20; be_act_space(&st_game, &why); }
        be_step(&st_game);
        if (st_game.decision) { const char *m; if (!be_act_decide(&st_game, i & 1, &m)) be_act_decide(&st_game, !(i & 1), &m); for (int k = 0; k < 6 && st_game.decision == BE_D_TRIP; k++) be_act_decide(&st_game, k & 1, &m); st_game.decision = 0; }
        if (st_game.ext.ended == 1) st_game.ext.ended = 2;
    }
    st_game.ach_new = 0;
}

static int colonies;
static void rich(void);
static void walk(int era, uint32_t seed, int months)     // every screen of one world
{
    char t[64];
    const char *dir = s_dir;
    st_app_begin();
    st_app_start(false, seed, s_now);
    st_nav.depth = 0;
    be_init_world(&st_game, seed, era, (int)(seed % BE_MAPK_COUNT), 0);
    if (months < 500) be_set_difficulty(&st_game, era % 2 ? BE_DIFF_HARD : BE_DIFF_FAIR);        // the long ones stay calm: they shall reach Mars
    static const uint8_t tw[BE_ERA_COUNT][2] = { { BE_TW_VOLCANO, BE_TW_ROADS }, { BE_TW_STARS, BE_TW_UNDYING }, { BE_TW_MOONS, BE_TW_VOLCANO }, { BE_TW_RUINS, BE_TW_BROTHERS }, { BE_TW_VOLCANO, BE_TW_STARS } };
    if (months < 500) be_set_twists(&st_game, tw[era][0], tw[era][1]);
    play(months, months > 500);
    if (st_game.game_over) printf("  (world %d fell in %d)\n", era, st_game.year);
    st_nav.help_seen = ~0u;
#define N(s) (snprintf(t, sizeof(t), "e%d-%s", era, s), t)
    st_nav.depth = 0; shot(N("map")); check_targets(t);
    for (int i = 0; i < BE_CITIES; i++) if (st_game.city[i].used) { st_nav.sel[0] = (int16_t)i; look(N("map-city")); }
    picture(t, false);
    for (int i = 0; i < BE_CITIES; i++) {
        if (!st_game.city[i].used) continue;
        bool ours = st_game.city[i].owner == BE_PLAYER;
        if (ours) s_dir = dir;
        open_screen(MV_TOWN, i); shot(N(st_game.city[i].site != BE_SITE_EARTH ? "colony" : "town"));
        colonies += st_game.city[i].site != BE_SITE_EARTH; check_targets(t);
        int16_t res[BE_CITIZENS];
        int n = mv_residents(&st_game, i, res, BE_CITIZENS);
        for (int k = 0; k < n; k++) { st_nav.sel[1] = res[k]; look(N("town-person")); if (!k) { picture(t, false); check_targets(t); } }
        open_screen(MV_CITY_MENU, i); all_pages(N("orders"));
        if (ours && st_game.city[i].site == BE_SITE_EARTH) { open_screen(MV_BUILD, i); all_pages(N("build")); open_screen(MV_WORKS, i); all_pages(N("works")); }
        if (st_game.city[i].site != BE_SITE_EARTH) { open_screen(MV_COLONY, i); all_pages(N("colony-orders")); open_screen(MV_SETTLERS, i); all_pages(N("settlers")); }
        s_dir = NULL;
    }
    for (int i = 0, seen = 0; i < BE_CITIZENS; i++) {
        if (!st_game.cit[i].used) continue;
        s_dir = seen++ < 1 ? dir : NULL;
        open_screen(MV_PERSON_MENU, i); all_pages(N("person"));
        open_screen(MV_PERSON_DECIDE, i); all_pages(N("person-decide"));
    }
    s_dir = dir;
    for (int k = 0; k < 4; k++) { open_screen(MV_REALM, k); snprintf(t, sizeof(t), "e%d-realm%d", era, k); all_pages(t); }
    for (int k = 0; k < 4; k++) { open_screen(MV_CHART, k); snprintf(t, sizeof(t), "e%d-chart%d", era, k); shot(t); }
    for (int k = 1; k < BE_NATIONS; k++) { open_screen(MV_RIVAL, k); all_pages(N("rival")); for (int q = 0; q < BE_G_COUNT; q++) { open_screen(MV_DEAL, k | q << 2); all_pages(N("deal")); } }
    static const struct { int scr; const char *name; } more[] = { { MV_CHRONICLE, "chronicle" }, { MV_ACHIEVEMENTS, "achievements" },
        { MV_RESEARCH, "research" }, { MV_LAWS, "laws" }, { MV_FAMILIES, "families" }, { MV_HEROES, "heroes" }, { MV_SETTINGS, "settings" },
        { MV_WAYS, "ways" }, { MV_HELP, "help" }, { MV_RUNS, "runs" }, { MV_CONFIRM_NEW, "new" } };
    for (size_t k = 0; k < sizeof(more) / sizeof(more[0]); k++) { open_screen(more[k].scr, 0); all_pages(N(more[k].name)); }
    for (int k = 0; k < 4; k++) { open_screen(MV_MORE, k); CHECK(view()->n_rows <= 5 && (k == 1 || view()->n_rows <= 4)); snprintf(t, sizeof(t), "e%d-more%d", era, k); all_pages(t); }
    {                                                    // danger: every plan, known and secret, every crisis, the coalition
        be_ext5_t keep = st_game.ext5;
        be_ext5_t *X = &st_game.ext5;
        X->diff = BE_DIFF_HARD;
        for (int i = 1; i < BE_NATIONS; i++) { st_game.nation[i].alive = 1; st_game.nation[0].war = st_game.nation[i].war = 0; X->aim[i] = (uint8_t)i; X->pts[i] = (uint16_t)(9000 * i); }
        for (int known = 0; known < 2; known++) {
            X->known = known ? 14 : 0; X->league = known ? 12 : 0;
            snprintf(t, sizeof(t), "e%d-plans%d", era, known); open_screen(MV_REALM, 2); shot(t);
            for (int i = 1; i < BE_NATIONS; i++) { open_screen(MV_RIVAL, i); snprintf(t, sizeof(t), "e%d-rival%d-plan%d", era, i, known); shot(t); open_screen(MV_DEAL, i | BE_G_PLAN << 2); snprintf(t, sizeof(t), "e%d-plan%d-%d", era, i, known); all_pages(t); }
        }
        open_screen(MV_WAYS, 0); snprintf(t, sizeof(t), "e%d-ways-plans", era); shot(t);
        X->taker[1] = 2; snprintf(t, sizeof(t), "e%d-ways-closed", era); shot(t);
        open_screen(MV_REALM, 0); X->pts[1] = 27000; snprintf(t, sizeof(t), "e%d-goal-urgent", era); shot(t);
        st_nav.depth = 0;
        for (int d = BE_D_RUMOUR; d <= BE_D_PLAN_DONE; d++) for (int a = 1; a < BE_AIM_COUNT; a++) {
            st_game.decision = (uint8_t)d; st_game.d_a = (uint8_t)a; st_game.d_b = (uint8_t)a;
            snprintf(t, sizeof(t), "e%d-peril%d-%d", era, d, a); look(t); check_targets(t); picture(t, false);
        }
        st_game.decision = BE_D_LEAGUE; st_game.d_a = 2; st_game.d_b = 12; snprintf(t, sizeof(t), "e%d-league", era); shot(t);
        st_game.decision = BE_D_CRISIS;
        for (int k = 1; k < BE_CRISIS_COUNT; k++) for (int p = 0; p < 6; p++) {
            X->crisis = (uint8_t)k; X->crisis_step = p == 0 ? 0 : p < 3 ? 1 : 2; X->crisis_good = p == 1 ? 1 : p > 3 ? (uint8_t)(p - 3) : 0; X->crisis_city = 0;
            snprintf(t, sizeof(t), "e%d-crisis%d-%d", era, k, p); look(t); check_targets(t); picture(t, false);
        }
        st_game.decision = 0; st_game.ext5 = keep;
    }
    {                                                    // journeys: signs on the map, who can go, every picture with every beginning
        be_ext6_t keep = st_game.ext6;
        be_ext6_t *J = &st_game.ext6;
        memset(J, 0, sizeof(*J));
        for (int k = 0, i = 0; k < BE_PLACES && i < BE_CITIES; i++) if (st_game.city[i].used && st_game.city[i].site == BE_SITE_EARTH && i % 4 == 1) { J->place[k] = (be_place_t){ (uint8_t)(k + 1), (uint8_t)(st_game.city[i].x > 24 ? 22 : st_game.city[i].x + 3), st_game.city[i].y, (uint8_t)i }; k++; }
        st_nav.depth = 0; st_nav.sel[0] = -1; shot(N("map-places")); check_targets(t);
        if (J->place[2].kind) for (int i = 0; i < BE_CITIES; i++) if (abs(st_game.city[i].x - J->place[2].x) + abs(st_game.city[i].y - J->place[2].y) < 3) J->place[2].kind = 0;
        if (J->place[2].kind) { touch(J->place[2].x * ST_MAP_TILE + 9, 52 + J->place[2].y * ST_MAP_TILE + 9); CHECK(view()->screen == MV_PLACE); }
        int far[2] = { st_game.moon_city, st_game.mars_city }, rk = st_game.rockets, gold = st_game.nation[0].gold;
        uint32_t techs = st_game.techs;
        for (int ready = 0; ready < 2; ready++) {
            if (ready) { st_game.moon_city = st_game.mars_city = 1; st_game.rockets = 1; rich(); st_game.techs = ~0u; J->far = 2; }
            for (int k = 0; k < 7; k++) { if (k == 3) continue; open_screen(MV_PLACE, k); snprintf(t, sizeof(t), "e%d-place%d-%d", era, k, ready); shot(t); check_targets(t); }
            open_screen(MV_FAR, 0); snprintf(t, sizeof(t), "e%d-far%d", era, ready); all_pages(t);
        }
        st_game.moon_city = (uint8_t)far[0]; st_game.mars_city = (uint8_t)far[1]; st_game.rockets = (uint8_t)rk; st_game.nation[0].gold = gold; st_game.techs = techs;
        st_nav.depth = 0;
        J->trip = 1; J->who = 1; J->city = 0; J->slot = 0; shot(N("map-journey"));
        J->trip = 0; st_game.decision = BE_D_LOAD; shot(N("load"));
        for (int k = 0; k < BE_PLACES; k++) if (J->place[k].kind) { st_game.decision = BE_D_PLACE; st_game.d_a = (uint8_t)k; snprintf(t, sizeof(t), "e%d-found%d", era, k); shot(t); check_targets(t); }
        be_game_t *back = malloc(sizeof(be_game_t));
        *back = st_game;
        for (int kind = 1; kind < BE_TR_COUNT; kind++) for (int s = 0; s < 14; s++) {
            const char *m;
            int who = 0;
            st_game = *back; st_game.rng += (uint32_t)(s * 7919 + kind);
            for (int i = 0; i < BE_CITIZENS; i++) if (st_game.cit[i].used && st_game.city[st_game.cit[i].city].owner == BE_PLAYER) who = i;
            st_game.mis[0].used = 1; st_game.mis[0].kind = BE_M_MARS_CREW; st_game.mis[0].crew = 12; st_game.mis[0].eta = 3;
            memset(J, 0, sizeof(*J)); J->trip = (uint8_t)kind; J->who = (uint8_t)(who + 1); J->city = st_game.cit[who].city;
            st_game.decision = 0; st_game.ext.ended = 2; st_game.game_over = 0; st_game.ext5.diff = 0; st_game.cit[who].health = 90;
            for (int i = 0; i < 5 && st_game.decision != BE_D_TRIP; i++) { st_game.decision = 0; be_step(&st_game); if (st_game.ext.ended == 1) st_game.ext.ended = 2; }
            for (int step = 0; st_game.decision == BE_D_TRIP; step++) {
                snprintf(t, sizeof(t), "e%d-trip%d-%d-%d", era, kind, s, step); look(t);
                if (s < 2) { check_targets(t); picture(t, false); }
                be_act_decide(&st_game, (s + step) % be_decision_options(&st_game), &m);
            }
        }
        st_game = *back; free(back);
        st_game.decision = 0; st_game.ext6 = keep;
    }
    {                                                    // the ruling house, twists, promises, memories, scars
        be_game_t *back = malloc(sizeof(be_game_t));
        *back = st_game;
        be_ext7_t *H = &st_game.ext7;
        snprintf(H->last, sizeof(H->last), "Oona"); H->last_from = 1950; H->last_to = 1990; H->reigns = 3; H->gift = 4; H->flaw = 5;
        for (int k = 0; k < 13; k++) {
            H->vow = (uint8_t)k; H->vow_goal = 120000; H->vow_end = (uint16_t)(st_game.months + k * 9); H->twist[0] = (uint8_t)k; H->twist[1] = (uint8_t)((k + 5) % 13);
            if (k > 8) st_game.nation[0].leader_age = 60;
            open_screen(MV_HOUSE, 0); snprintf(t, sizeof(t), "e%d-house%d", era, k); all_pages(t); open_screen(MV_THIS, 0); snprintf(t, sizeof(t), "e%d-this%d", era, k); all_pages(t);
            open_screen(MV_REALM, 3); snprintf(t, sizeof(t), "e%d-realm3-%d", era, k); all_pages(t);
            st_nav.depth = 0; H->offer[0] = (uint8_t)(1 + k % 12); H->offer[1] = (uint8_t)(1 + (k + 1) % 12); H->offer[2] = (uint8_t)(1 + (k + 2) % 12);
            st_game.decision = BE_D_TWISTS; st_game.d_a = (uint8_t)(k ? k : 1); st_game.d_b = (uint8_t)(1 + (k + 4) % 12); snprintf(t, sizeof(t), "e%d-twists%d", era, k); look(t); check_targets(t); picture(t, false);
            st_game.decision = BE_D_VOW; snprintf(t, sizeof(t), "e%d-vow%d", era, k); look(t); check_targets(t); picture(t, false);
            st_game.decision = BE_D_VOW_END; st_game.d_a = k & 1; st_game.d_b = (uint8_t)(k ? k : 1); snprintf(t, sizeof(t), "e%d-vowend%d", era, k); look(t); check_targets(t); picture(t, false);
            for (int i = 0; i < 3; i++) H->heir[i] = (be_heir_t){ "Rhiannona", 33, (uint8_t)(1 + (k + i) % 8), (uint8_t)(1 + (k + i * 3) % 8), (uint8_t)(i == 2) };
            st_game.decision = BE_D_THRONE; st_game.d_a = (uint8_t)(1 + k % 3); snprintf(t, sizeof(t), "e%d-throne%d", era, k); look(t); check_targets(t); picture(t, false);
            st_game.decision = 0;
        }
        for (int k = 0; k < 4; k++) { st_game.decision = BE_D_VOLCANO; st_game.d_a = 0; st_game.d_b = k > 1; H->warned = k & 1; snprintf(t, sizeof(t), "e%d-volcano%d", era, k); shot(t); check_targets(t); }
        H->who = 1; H->city = 0; H->with = 1; H->of = 1; H->deed[0] = (be_deed_t){ 1987, 1, 0, 1, 0, "Brightmoor" };
        for (int k = 0; k < BE_MEMORIES; k++) { H->mem = (uint8_t)k; st_game.decision = BE_D_MEMORY; st_game.d_a = (uint8_t)k; snprintf(t, sizeof(t), "e%d-memory%d", era, k); look(t); check_targets(t); picture(t, false); }
        st_game.decision = 0;
        for (int i = 0, k = 0; i < BE_CITIES && k < 12; i++) if (st_game.city[i].used && st_game.city[i].site == BE_SITE_EARTH) for (int q = 0; q < 2; q++, k++)
            H->scar[k] = (be_scar_t){ (uint8_t)(1 + k % 4), (uint8_t)(st_game.city[i].x + (q ? 2 : -2) + 1), (uint8_t)(st_game.city[i].y + (q ? 1 : -1)), 0, 1990 };
        H->smoke = 1; shot(N("map-scars"));
        st_game = *back; free(back);
    }
    {                                                    // war: the questions, and armies and sieges on the map
        be_game_t *back = malloc(sizeof(be_game_t));
        *back = st_game;
        be_ext8_t *W = &st_game.ext8;
        int mine = -1, theirs = -1;
        for (int i = 0; i < BE_CITIES; i++) if (st_game.city[i].used && st_game.city[i].site == BE_SITE_EARTH) { if (st_game.city[i].owner == BE_PLAYER) mine = i; else theirs = i; }
        if (mine >= 0 && theirs >= 0) {
            int n = st_game.city[theirs].owner;
            const char *m;
            st_game.nation[0].war |= 1 << n; st_game.nation[n].war |= 1; st_game.nation[0].army = 5000; rich(); st_game.decision = 0; st_game.ext.ended = 2; st_game.game_over = 0;
            memset(W->camp, 0, sizeof(W->camp));
            for (int k = 1; k < BE_NATIONS; k++) snprintf(W->general[k], sizeof(W->general[k]), "Rhiannona");
            open_screen(MV_CITY_MENU, theirs); all_pages(N("orders-war"));
            touch_text("March on this city!"); touch_text("March on this city!");       // a second tap, and the first question is there
            CHECK(st_game.decision == BE_D_ROUTE && view()->screen == MV_DECISION); shot(N("war-route")); check_targets(t);
            CHECK(be_act_decide(&st_game, 1, &m) && st_game.decision == 0);
            open_screen(MV_CITY_MENU, theirs); all_pages(N("orders-march"));
            W->camp[0].left = 2; W->camp[1] = (be_camp_t){ .state = BE_CAMP_MARCH, .nation = (uint8_t)n, .target = (uint8_t)mine, .from = (uint8_t)theirs, .owner = 0, .left = 1, .total = 3, .men = 900 };
            st_nav.depth = 0; st_nav.sel[0] = -1; shot(N("map-march")); check_targets(t); st_nav.sel[0] = (int16_t)mine; shot(N("map-march-picked")); st_nav.sel[0] = -1;
            open_screen(MV_REALM, 0); shot(N("goal-march")); st_nav.depth = 0;
            W->camp[0].state = W->camp[1].state = BE_CAMP_SIEGE; shot(N("map-siege")); open_screen(MV_REALM, 0); shot(N("goal-siege")); open_screen(MV_CITY_MENU, theirs); all_pages(N("orders-siege")); st_nav.depth = 0;
            W->camp[0].state = W->camp[1].state = BE_CAMP_THERE;
            st_game.d_a = (uint8_t)theirs; st_game.d_b = (uint8_t)n; st_game.decision = BE_D_BATTLE;
            for (int k = 0; k < 3; k++) { W->camp[0].stance = (uint8_t)k; snprintf(t, sizeof(t), "e%d-war-battle%d", era, k); shot(t); check_targets(t); }
            st_game.decision = BE_D_CITY; shot(N("war-city")); check_targets(t);
            st_game.decision = BE_D_DEFEND; st_game.d_a = (uint8_t)mine; shot(N("war-defend")); check_targets(t);
        }
        st_game = *back; free(back);
    }
    for (int d = 1; d < BE_D_RUMOUR; d++)
        for (int a = 0; a < (d == BE_D_AGE ? BE_AGE_COUNT : d == BE_D_PLOT ? BE_CHAPTERS : d >= BE_D_LOAN_DUE && d <= BE_D_FREEDOM ? BE_NATIONS : 1); a++) {     // all questions
        st_nav.depth = 0;
        st_game.decision = (uint8_t)d;
        if (!a && (d == BE_D_AGE || (d >= BE_D_LOAN_DUE && d <= BE_D_FREEDOM))) continue;
        st_game.d_a = (uint8_t)a; st_game.d_b = 1;
        if (!be_decision_option(&st_game, 0)[0]) continue;
        snprintf(t, sizeof(t), "e%d-decision%d", era, d);
        look(t);
        if (a <= 1 || d == BE_D_AGE) { check_targets(t); picture(t, false); }
    }
    st_game.decision = 0;
    for (int e = 1; e < BE_END_COUNT; e++) {             // all endings
        st_nav.depth = 0; st_game.ext.ended = 1; st_game.ext2.ending = (uint8_t)e;
        snprintf(t, sizeof(t), "e%d-ending%d", era, e);
        look(t); check_targets(t); picture(t, false);
    }
    st_game.ext.ended = 2;
    for (int a = 0; a < BE_AGE_COUNT; a++) {             // the map and a town in all ages
        st_game.ext4.age = (uint8_t)a; st_game.ext4.age_left = 60;
        st_game.ext4.sea = a == BE_AGE_SEAS ? 10 : 0;
        snprintf(t, sizeof(t), "e%d-map-age%d", era, a);
        look(t); picture(t, false);
        for (int i = 0; i < BE_CITIES; i++) if (st_game.city[i].used && st_game.city[i].owner == BE_PLAYER && st_game.city[i].site == BE_SITE_EARTH) {
            open_screen(MV_TOWN, i); snprintf(t, sizeof(t), "e%d-town-age%d", era, a); look(t); picture(t, false); st_nav.depth = 0; break;
        }
    }
}

static void first_minutes(void)
{
    /* the first minutes, touched as a player would */
    st_app_begin();
    st_app_start(false, 5, s_now);
    st_ui_splash(&st_game, false); picture("splash", true);
    CHECK(view()->screen == MV_CONFIRM_NEW);
    CHECK(st_app_tick(s_now));
    shot("first-run");
    touch_text("Begin this world");
    CHECK(view()->screen == MV_WORLD && st_nav.help_open && st_wants.save);
    st_wants.save = false;
    s_now += 6000; st_app_tick(s_now); draw();
    shot_over("map-help");
    touch(400, 240); CHECK(!st_nav.help_open);
    shot("map");
    // what is special about this world, and then the ruler: who are you?
    for (int i = 0; i < 40 && st_game.decision != BE_D_TWISTS; i++) { s_now += 500; if (st_app_tick(s_now)) draw(); }
    CHECK(st_game.decision == BE_D_TWISTS); shot("first-twists");
    touch_text("Study it (+60 science)");
    s_now += 3000; st_app_tick(s_now); draw();
    CHECK(st_game.decision == BE_D_THRONE); shot("first-throne");
    { char o[48]; snprintf(o, sizeof(o), "%s", be_decision_option(&st_game, 1)); touch_text(o); }
    CHECK(!st_game.decision && st_game.ext7.gift == st_game.ext7.heir[1].gift && st_game.ext7.gift);
    uint32_t m0 = st_game.months;
    for (int i = 0; i < 40; i++) { s_now += 500; if (st_game.decision) { st_game.decision = 0; draw(); } if (st_app_tick(s_now)) draw(); }
    CHECK(st_game.months - m0 >= 4 && st_game.months - m0 <= 5);      // slow: a month a picture, one each 4 s
    st_game.decision = 0; draw();
    touch(660, 25); CHECK(st_nav.speed == 2);
    m0 = st_game.months;
    for (int i = 0; i < 42; i++) { s_now += 500; if (st_game.decision) { st_game.decision = 0; draw(); } if (st_app_tick(s_now)) draw(); }
    CHECK(st_game.months - m0 >= 12 && st_game.months - m0 <= 15);
    int home = -1, x, y;
    for (int i = 0; i < BE_CITIES && home < 0; i++) if (st_game.city[i].used && st_game.city[i].owner == BE_PLAYER) home = i;
    st_game.decision = 0; draw();
    st_scene_map_city(&st_game, home, &x, &y);
    touch(x, y + 52); CHECK(st_nav.sel[0] == home);
    touch(x, y + 52); CHECK(view()->screen == MV_TOWN && st_nav.help_open);
    touch(10, 10); CHECK(view()->screen == MV_TOWN && !st_nav.help_open);
    shot("town");
    int who = -1;
    for (int i = 0; i < BE_CITIZENS && who < 0; i++) if (mv_person_pos(i, &x, &y)) who = i;
    CHECK(who >= 0);
    touch(x * 2, 52 + y * 2 - 8); CHECK(view()->focus >= 0);
    int was = view()->focus;
    drag(500, 200, 200, 210); draw(); CHECK(view()->focus != was);
    touch(735, 420); CHECK(view()->screen == MV_PERSON_MENU);
    m0 = st_game.months;
    for (int i = 0; i < 40; i++) { s_now += 500; if (st_game.decision) { st_game.decision = 0; draw(); } if (st_app_tick(s_now)) draw(); }
    CHECK(st_game.months == m0);                         // a menu stops the clock
    touch(100, 200); CHECK(view()->screen == MV_TOWN);
    touch(30, 20); CHECK(view()->screen == MV_WORLD);
    st_app_button(ST_BTN_AI, s_now += 700); CHECK(st_nav.speed == 0);
    draw();
    st_app_button(ST_BTN_AI, s_now += 700); CHECK(st_nav.speed == 2);
    st_nav.sel[0] = -1;
    draw();
    touch(680, 440); CHECK(view()->screen == MV_REALM);
    shot("realm");
    /* two hurried taps must not start a war: the second one came before the question was on the glass */
    open_screen(MV_DEAL, 1 | BE_G_THREAT << 2);
    if (find_row("Declare war", &x, &y)) {
        uint32_t seen = s_on_glass;
        CHECK(st_app_touch(x, y, x, y, seen, s_now += 300));
        st_app_sent(st_app_draw());                      // on its way to the panel
        st_app_touch(x, y, x, y, seen, s_now += 150);
        CHECK(!(st_game.nation[0].war & 2));
        shot("war-question");
        CHECK(find_row("Declare war", &x, &y));
        touch(x, y);
        CHECK(st_game.nation[0].war & 2);
        shot_over("war");
    } else CHECK(!"no war row");
    /* quick touches: another row counts at once, the same one again is no second order and does not click */
    open_screen(MV_SETTINGS, 0);
    if (find_row("Sound", &x, &y)) {
        uint32_t seen = s_on_glass;
        int x2, y2, vol = st_nav.volume, flip;
        CHECK(st_app_click(x, y, seen) && !st_app_click(x, y, seen));       // the second one while the first waits in line
        CHECK(st_app_touch(x, y, x + 20, y + 15, seen, s_now += 200));      // a finger that slips a little
        CHECK(st_nav.volume != vol);
        CHECK(!st_app_click(x, y, seen) && !st_app_touch(x, y, x, y, seen, s_now += 200) && st_nav.volume != vol);
        s_boxes = 0; s_look = true; st_app_sent(st_app_draw()); s_look = false;           // on its way to the panel
        x2 = y2 = -1;
        for (int i = 0; i < s_boxes; i++) if (!strncmp(s_box[i].s, "Turn", 4)) { x2 = s_box[i].x + 10; y2 = s_box[i].y + 5; }
        CHECK(x2 >= 0);
        flip = st_nav.flip;
        CHECK(st_app_click(x2, y2, seen) && st_app_touch(x2, y2, x2, y2, seen, s_now += 200) && st_nav.flip != flip);
        st_nav.flip = flip;
        draw();
        CHECK(st_app_click(x, y, s_on_glass));                               // the answer is there: now it counts again
        touch(x, y); CHECK(st_nav.volume == vol);
        seen = s_on_glass;                                                   // gone to another screen meanwhile: it says no
        st_nav.volume = 1;
        st_app_touch(30, 20, 30, 20, seen, s_now += 200);
        CHECK(view()->screen != MV_SETTINGS);
        st_wants.sfx = 0;
        st_app_touch(x2, y2, x2, y2, seen, s_now += 200);
        CHECK(st_wants.sfx == MV_SFX_DENY);
        draw();
    } else CHECK(!"no sound row");
    /* pictures drawn while the panel is busy: touches still count for what is on the glass, however often it is drawn again */
    open_screen(MV_SETTINGS, 0);
    if (find_row("Sound", &x, &y)) {
        uint32_t seen = s_on_glass;
        int vol = st_nav.volume;
        CHECK(st_app_press(x, y, seen, s_now += 200) && st_nav.volume != vol);      // at once when the finger lands
        CHECK(!st_app_touch(x, y, x, y, seen, s_now += 100) && st_nav.volume != vol);   // and not again when it leaves
        st_app_sent(st_app_draw());
        for (int i = 0; i < 5; i++) {
            uint32_t p = st_app_draw();
            CHECK(st_app_target(x, y, seen) && st_app_target(x, y, p) && !st_app_target(x, y, p - 1) == (i > 0));
        }
        CHECK(!st_app_press(x, y, seen, s_now += 100) && !st_app_touch(x, y, x, y, seen, s_now += 100) && st_nav.volume != vol);
        draw();
        CHECK(st_app_press(x, y, s_on_glass, s_now += 100) && st_nav.volume == vol);
        st_app_touch(x, y, x, y, s_on_glass, s_now += 100);
        draw();
    }
    open_screen(MV_DEAL, 1 | BE_G_THREAT << 2);
    if (st_game.nation[0].war & 2) st_game.nation[0].war &= ~2, st_game.nation[1].war &= ~1, draw();
    if (find_row("Declare war", &x, &y)) {                      // what cannot be undone waits until the finger leaves in the same place
        st_app_press(x, y, s_on_glass, s_now += 200); st_app_touch(x, y, x, y, s_on_glass, s_now += 100); draw();
        CHECK(find_row("Declare war", &x, &y));
        CHECK(!st_app_press(x, y, s_on_glass, s_now += 200) && !(st_game.nation[0].war & 2));
        st_app_touch(x, y, x, y + 200, s_on_glass, s_now += 100);
        CHECK(!(st_game.nation[0].war & 2));
    }
    /* the world waits for the finger, and the flashing update for a quiet moment */
    st_nav.depth = 0; st_nav.speed = 1; st_game.decision = 0; draw();
    m0 = st_game.months;
    for (int i = 0; i < 40; i++) { s_now += 500; st_app_finger(s_now); if (st_app_tick(s_now)) draw(); }
    CHECK(st_game.months == m0);
    CHECK(!st_app_clean(20, true, s_now + 1000) && st_app_clean(20, true, s_now + 5000) && !st_app_clean(19, true, s_now + 60000) && st_app_clean(40, true, s_now));
    CHECK(!st_app_clean(40, false, s_now + 60000));              // the clock runs: with the next picture
    st_nav.speed = 0; st_app_tick(s_now);
    CHECK(st_app_clean(20, false, s_now + 5000));
    st_nav.speed = 1;
    /* sleep */
    st_nav.depth = 0; st_nav.help_open = false; st_game.decision = 0;
    st_ui_sleep(&st_game, &st_nav); picture("sleep", true);
    st_app_rested(65);
    CHECK(st_app_tick(s_now)); shot_over("rested");
    touch(400, 300);
    shot("after-rest");
}

static int film(void) { int n = 0; for (int i = 0; i < 400; i++) { s_now += 50; if (st_app_tick(s_now)) { draw(); n++; } } return n; }
static void rich(void)
{
    be_nation_t *us = &st_game.nation[0];
    us->gold = us->metal = us->fuel = us->food = us->science = 9000;
    st_game.decision = 0;
}
static void liftoff(void)
{
    /* after a launch the player is back where it was ordered; building a rocket never leaves the screen */
    int flown = 0;
    for (uint32_t seed = 1; seed < 40 && flown < 3; seed++) {
        int x, y;
        st_app_begin(); be_init_world(&st_game, seed, 0, 0, 0); st_app_start(true, 1, s_now);
        st_nav.help_seen = flown == 1 ? 1u << MV_WORLD : ~0u;        // one player who never saw a town
        st_nav.speed = 0;
        st_game.techs = 1u << BE_T_ROCKETRY; st_game.rockets = 1; rich();
        open_screen(MV_REALM, 0); draw();
        if (!find_row("Launch: ", &x, &y)) { CHECK(!"no launch row"); return; }
        touch(x, y);
        if (st_game.failures) { CHECK(view()->screen == MV_REALM); continue; }
        CHECK(st_game.launches == 1 && view()->screen == MV_TOWN && !st_nav.help_open);
        if (flown == 2) touch(400, 240);                             // seen enough: any touch ends it
        else if (flown == 1) { int n = film(); CHECK(n >= 5 && n <= 7); }
        else { s_now += 700; draw(); s_now += 50; if (st_app_tick(s_now)) draw(); st_app_button(ST_BTN_DOWN, s_now += 700); draw(); }
        CHECK(view()->screen == MV_REALM && st_nav.depth == 1 && !st_nav.help_open);
        if (flown == 1) CHECK(!((st_nav.help_seen >> MV_TOWN) & 1u));
        CHECK(st_game.launch_fx);
        rich();
        if (find_row("Build a rocket", &x, &y)) { touch(x, y); CHECK(st_game.rocket_build); CHECK(view()->screen == MV_REALM); film(); CHECK(view()->screen == MV_REALM); }
        else CHECK(!"no build row");
        flown++;
    }
    CHECK(flown == 3);
}

static void every_screen(int from, int to)               // the eras from .. to - 1, so that the test can run in parts
{
    s_launched = true;
    const char *dir = s_dir;
    /* every screen of all eras, young and old worlds */
    for (int era = from; era < to; era++) { s_dir = era < 2 || era == BE_ERA_DEEP ? dir : NULL; walk(era, 5 + (uint32_t)era * 7, 700); }
    s_dir = NULL;
    for (int era = from; era < to; era++) { walk(era, 105 + (uint32_t)era, 120); walk(era, 205 + (uint32_t)era, 1500); }
    s_dir = dir;
    CHECK(colonies >= 2 * (to - from));
    st_nav.depth = 0; st_game.game_over = 0; st_game.ext.ended = 1; st_game.ext2.ending = 1; mv_check_run(&st_nav, &st_game); shot("ending");
    st_game.ext.ended = 2; st_game.game_over = 1; st_game.ext4.lost_to = 2; st_game.ext2.won = 5; mv_check_run(&st_nav, &st_game); shot("gameover");
}

static void random_player(void)
{
    /* a player who touches everything, everywhere */
    srand(7);
    int late = 0;
    int screens[MV_SCREEN_COUNT] = { 0 };
    st_app_begin(); st_app_start(false, 99, s_now); draw();
    for (int i = 0; i < 12000; i++) {
        int px = rand() % ST_W, py = rand() % ST_H;
        for (int k = 0; k < 9 && i % 5 && (py < 54 || !st_app_target(px, py, s_on_glass) || (px < 392 && view()->scene_menu)); k++) { px = rand() % ST_W; py = rand() % ST_H; }
        s_now += rand() % 5 ? rand() % 900 : 5000 + rand() % 6000;
        if (rand() % 20 == 0) st_app_button((st_button_t)(rand() % 3), s_now);
        else if (rand() % (st_nav.depth > 3 ? 3 : 9) == 0) st_app_touch(30, 20, 30, 20, s_on_glass, s_now);
        else {
            uint32_t p = s_on_glass - (rand() % 8 == 0);
            if (rand() % 2) st_app_press(px, py, p, s_now);
            st_app_touch(px, py, rand() % 12 ? px : rand() % ST_W, py, p, s_now);
        }
        st_wants.launcher = false;
        if (st_wants.sleep) { st_wants.sleep = false; st_app_rested((uint32_t)rand() % 300); }
        if (st_app_tick(s_now)) { if (rand() % 4) draw(); else st_app_draw(); }
        CHECK(st_game.year < 3000 && st_nav.depth < MV_DEPTH);
        int s = view()->screen;
        if (s >= 0 && s < MV_SCREEN_COUNT) screens[s]++;
        if (st_game.year > late) late = st_game.year;
    }
    int seen = 0;
    for (int i = 0; i < MV_SCREEN_COUNT; i++) seen += screens[i] > 0;
    printf("random player: %d of %d screens, year %d\n", seen, MV_SCREEN_COUNT, late);
    for (int i = 0; i < MV_SCREEN_COUNT; i++) printf("%d ", screens[i]);
    printf("\n");
    CHECK(seen > 15 && screens[MV_DEAL] + screens[MV_RIVAL] + screens[MV_REALM] > 0);
}

// what: play, screens, screens0 .. screens4 (one era), random; then a directory for the pictures
int main(int argc, char **argv)
{
    const char *what = argc > 1 ? argv[1] : "play";
    s_dir = argc > 2 ? argv[2] : NULL;
    st_canvas_use(s_px);
    st_scene_init(s_work, s_a, s_b, s_base, s_town, s_shore);
    if (!strcmp(what, "play")) { first_minutes(); liftoff(); }
    else if (!strncmp(what, "screens", 7)) every_screen(what[7] ? what[7] - '0' : 0, what[7] ? what[7] - '0' + 1 : BE_ERA_COUNT);
    else random_player();
    if (fails) printf("%d problems\n", fails);
    else printf("ui tests passed: %s\n", what);
    return fails != 0;
}
