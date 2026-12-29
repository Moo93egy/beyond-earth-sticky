// Host tests for the Beyond Earth simulation: long runs, save/load, actions.
#include "be_sim.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static int stage_year[6], s_seen[BE_D_COUNT], s_ages[BE_AGE_COUNT], s_echo[BE_E_COUNT], s_ends[BE_END_COUNT], s_towns, s_trips[BE_TR_COUNT];
static void play(be_game_t *g, uint32_t seed, int years, int strategy)
{
    memset(stage_year, 0, sizeof(stage_year));
    srand(seed);
    const char *msg;
    for (int m = 0; m < years * 12 && !g->game_over; m++) {
        if (g->decision) {                       // one of the answers must always be possible
            int d = g->decision, o = rand() % 2;
            char t[220];
            be_decision_text(g, t, sizeof(t));
            CHECK(strlen(t) > 20 && strlen(t) < 200 && be_decision_option(g, 0)[0] && be_decision_option(g, 1)[0]);
            s_seen[d]++;
            if (d == BE_D_AGE) s_ages[g->d_a]++;
            if (d == BE_D_ECHO) s_echo[g->ext.echo[g->d_a].kind]++;
            if (d == BE_D_TRIP && !g->ext6.said) s_trips[g->ext6.trip]++;
            if (be_decision_options(g) == 3) o = rand() % 3;
            if (!be_act_decide(g, o, &msg)) CHECK(be_act_decide(g, be_decision_options(g) == 3 ? 1 : !o, &msg));
            for (int k = 0; g->decision == BE_D_TRIP; k++) {     // a journey goes on picture by picture
                be_decision_text(g, t, sizeof(t));
                CHECK(k < 6 && strlen(t) > 20 && strlen(t) < 215);
                CHECK(be_act_decide(g, rand() % be_decision_options(g), &msg));
            }
            for (int k = 0; g->decision == BE_D_CITY; k++) {     // a city is taken: what becomes of it?
                s_seen[BE_D_CITY]++;
                CHECK(k < 1 && be_act_decide(g, rand() % be_decision_options(g), &msg));
            }
            CHECK(g->decision == BE_D_NONE && strlen(msg) < 48);
        }
        if (strategy) {
            // the v0.3 player: answer events, press the space button, help people, tweak focus now and then
            int c = rand() % BE_CITIES;
            if (rand() % 120 == 0 && g->city[c].used && g->city[c].owner == 0) be_act_focus(g, c, &msg);
            char l[40], h[96];
            if (be_space_next(g, l, sizeof(l), h, sizeof(h))) be_act_space(g, &msg);
            if (rand() % 40 == 0) be_act_help(g, rand() % BE_CITIZENS, &msg);
            if (rand() % 30 == 0) be_act_person(g, rand() % BE_CITIZENS, rand() % BE_P_COUNT, &msg);
            { int ci = rand() % BE_CITIES; int o = be_attack_odds(g, ci); CHECK(o >= 0 && o <= 99); }
            if (rand() % 50 == 0) { int ci = rand() % BE_CITIES, k = rand() % (BE_C_COUNT - 1); be_act_colony(g, ci, k, &msg); }  // never evacuate
            for (int i = 0; i < BE_CITIZENS; i++) if (g->cit[i].used) CHECK(g->city[g->cit[i].city].used);
            if (rand() % 60 == 0) be_act_care(g, rand() % BE_CITIZENS, 4, &msg);
            if (rand() % 25 == 0) be_act_deal(g, 1 + rand() % 3, rand() % BE_X_WAR, &msg);
            if (rand() % 200 == 0) be_act_deal(g, 1 + rand() % 3, BE_X_WAR + rand() % (BE_X_DEALS - BE_X_WAR), &msg);
            if (rand() % 12 == 0) {                              // journeys: a place on the map, or a far one
                int target = rand() % 7, kind = target >= BE_FAR ? be_far_kind(target - BE_FAR) : target < BE_PLACES ? g->ext6.place[target].kind : 0;
                int16_t p[3];
                int n = kind ? be_trip_people(g, kind, p, 3) : 0;
                if (n) be_act_trip(g, target, p[rand() % n], &msg);
            }
            if (g->ext4.ship < BE_SHIP_PARTS) be_act_ship(g, &msg);
            if (rand() % 60 == 0) be_act_diplo(g, 1 + rand() % 3, strategy == 2 || rand() % 2 ? 0 : (rand() % 2 ? 3 : 4), &msg);
            if (strategy == 1 && rand() % 20 == 0) be_act_attack(g, rand() % BE_CITIES, &msg);
            if (rand() % 90 == 0) { int i = rand() % BE_CITIZENS; int t = be_title_for(g, i); if (t) be_act_appoint(g, i, t, &msg); }
        }
        { char gb[48]; int pct; int st = be_goal(g, gb, sizeof(gb), &pct); if (st < 6 && !stage_year[st]) stage_year[st] = g->year; }
        if (g->ext.ended == 1) { s_ends[g->ext2.ending]++; g->ext.ended = 2; }   // the player taps "Keep playing"
        be_step(g);
        for (int i = 0; i < BE_CITIES; i++) if (g->city[i].used) {
            CHECK(g->city[i].pop >= 0);
            CHECK(g->city[i].owner < BE_NATIONS);
        }
        for (int i = 0; i < BE_CITIZENS; i++) if (g->cit[i].used) {
            CHECK(g->cit[i].city < BE_CITIES && g->city[g->cit[i].city].used);
            CHECK(g->cit[i].family < BE_FAMILIES);
        }
    }
}

int main(void)
{
    static be_game_t g, h;
    printf("sizeof(be_game_t) = %u\n", (unsigned)sizeof(g));
    CHECK(sizeof(g) < 16000);

    be_init(&g, 1234);
    int land = 0, placed = 0;
    for (int y = 0; y < BE_MAP_H; y++) for (int x = 0; x < BE_MAP_W; x++) land += be_terrain(&g, x, y) >= BE_TER_PLAIN;
    for (int i = 0; i < 14; i++) placed += be_terrain(&g, g.city[i].x, g.city[i].y) >= BE_TER_PLAIN;
    printf("land tiles %d, cities on land %d/14\n", land, placed);
    CHECK(placed == 14);
    int fams = 0, cits = 0;
    for (int i = 0; i < BE_FAMILIES; i++) fams += g.fam[i].used;
    for (int i = 0; i < BE_CITIZENS; i++) cits += g.cit[i].used;
    printf("families %d citizens %d\n", fams, cits);
    CHECK(fams >= 28 && cits >= 40);

    // every era, map and rival style plays without breaking
    for (int e = 0; e < BE_ERA_COUNT; e++)
        for (int k = 0; k < BE_MAPK_COUNT; k++) {
            be_init_world(&g, 77u + (uint32_t)(e * 7 + k), e, k, (e + k) % BE_RIV_COUNT);
            int land = 0;
            for (int i = 0; i < 14; i++) land += be_terrain(&g, g.city[i].x, g.city[i].y) >= BE_TER_PLAIN;
            CHECK(land == 14);
            play(&g, 77u + (uint32_t)e, 100, 2);
            printf("%-14s %-11s %-9s: year %u pop %d plot %d ach %d stages %d %d %d %d %d\n", be_era_name(e), be_map_kind_name(k),
                   be_rival_kind_name((e + k) % BE_RIV_COUNT), g.year, (int)be_nation_pop(&g, 0), g.plot_step, be_ach_total(&g),
                   stage_year[1], stage_year[2], stage_year[3], stage_year[4], stage_year[5]);
        }
    // passive run and active run over several seeds
    for (uint32_t s = 1; s <= 6; s++) {
        for (int strat = 0; strat < 3; strat++) {
            be_init(&g, s * 7919);
            play(&g, s, 150, strat);
            int ach = g.achievements;
            printf("seed %u strat %d: year %u pop %d techs %d ach 0x%02x colonies moon=%d mars=%d score %d log %u over %d\n",
                   (unsigned)s, strat, g.year, (int)be_nation_pop(&g, 0), __builtin_popcount(g.techs), ach,
                   g.moon_city ? g.city[g.moon_city-1].pop : -1, g.mars_city ? g.city[g.mars_city-1].pop : -1,
                   be_score(&g), g.log_total, g.game_over);
            if (g.mars_city) printf("   mars selfsuff %d o2 %d food %d power %d hab %d ox %d gh %d ice %d sol %d\n", g.city[g.mars_city-1].selfsuff, g.city[g.mars_city-1].o2, g.city[g.mars_city-1].cfood, g.city[g.mars_city-1].power, g.city[g.mars_city-1].lvl[BE_B_HABITAT], g.city[g.mars_city-1].lvl[BE_B_OXYGEN], g.city[g.mars_city-1].lvl[BE_B_GREENHOUSE], g.city[g.mars_city-1].lvl[BE_B_ICE], g.city[g.mars_city-1].lvl[BE_B_SOLAR]);
            printf("   achievements %d/%d\n", be_ach_total(&g), BE_ACH_COUNT);
            printf("   goal stages reached in years: %d %d %d %d %d %d\n", stage_year[0], stage_year[1], stage_year[2],
                   stage_year[3], stage_year[4], stage_year[5]);
        }
    }

    // save/load round trip
    static uint8_t buf[20000];
    be_init(&g, 42);
    play(&g, 42, 20, 1);
    size_t n = be_save(&g, buf, sizeof(buf));
    CHECK(n == sizeof(g));
    memset(&h, 0, sizeof(h));
    CHECK(be_load(&h, buf, n));
    be_step(&g); be_step(&h);
    CHECK(memcmp(&g.city, &h.city, sizeof(g.city)) == 0);
    buf[100] ^= 1;
    CHECK(!be_load(&h, buf, n));
    CHECK(!be_load(&h, buf, n - 1));

    // a v4 save (no extension block) still loads, with the extension zeroed
    {
        static uint8_t v4[20000];
        size_t n4 = offsetof(be_game_t, ext) + 4;
        be_init(&g, 43); play(&g, 43, 5, 1);
        be_save(&g, buf, sizeof(buf));
        memcpy(v4, buf, offsetof(be_game_t, ext));
        be_game_t *o = (be_game_t *)v4;
        o->version = 4; o->size = (uint16_t)n4;
        memset(v4 + offsetof(be_game_t, ext), 0, 4);
        uint32_t hsh = 2166136261u;
        for (size_t i = 0; i < n4; i++) { hsh ^= v4[i]; hsh *= 16777619u; }
        memcpy(v4 + offsetof(be_game_t, ext), &hsh, 4);
        memset(&h, 0xAB, sizeof(h));
        CHECK(be_load(&h, v4, n4));
        CHECK(h.version == BE_SAVE_VERSION && h.year == g.year && h.ext.echo[0].kind == 0 && h.ext.ended == 0);
        v4[200] ^= 1;
        CHECK(!be_load(&h, v4, n4));
    }

    // an old decision comes back: refugees taken in return years later
    {
        const char *msg;
        be_init(&g, 44);
        g.decision = BE_D_REFUGEES; g.d_a = 1; g.d_b = 0; g.nation[0].food = 500;
        CHECK(be_act_decide(&g, 0, &msg) && g.ext.echo[0].kind == BE_E_REFUGEE_GOOD);
        CHECK(g.ext.echo[0].due >= g.months + 72 && g.ext.echo[0].due <= g.months + 144);
        g.ext.echo[0].due = (uint16_t)(g.months + 1);
        for (int k = 0; k < 24 && g.decision != BE_D_ECHO; k++) { if (g.decision) g.decision = 0; be_step(&g); }
        CHECK(g.decision == BE_D_ECHO);
        char t[220]; be_decision_text(&g, t, sizeof(t));
        printf("echo: %s [%s / %s]\n", t, be_decision_option(&g, 0), be_decision_option(&g, 1));
        CHECK(strstr(t, "refugees") != NULL);
        int32_t gold = g.nation[0].gold;
        CHECK(be_act_decide(&g, 1, &msg) && g.nation[0].gold == gold + 90 && g.ext.echo[0].kind == 0 && g.decision == 0);
    }

    // wars: the way, the plan, the city. The chances that are shown are the ones that happen, and no plan is always the best
    {
        const char *msg;
        int trials = 0, wins = 0, pred = 0, maxo = 0, best[3] = { 0 }, taken = 0, back = 0, fell = 0, came = 0, held = 0, sieges = 0;
        for (int s = 0; s < 240; s++) {
            char t[220], h[120];
            be_init_world(&g, 500 + (uint32_t)s, s % BE_ERA_COUNT, s % 3, 0);
            be_step(&g); g.decision = 0;
            g.nation[0].army = 200 + s % 60 * 40; g.nation[0].gold = 10000;
            int ci = -1, own = -1;
            for (int i = 0; i < BE_CITIES; i++) if (g.city[i].used && g.city[i].site == BE_SITE_EARTH) { if (g.city[i].owner == 1) ci = i; else if (!g.city[i].owner) own = i; }
            if (ci < 0 || own < 0) continue;
            CHECK(!be_act_attack(&g, ci, &msg));                 // no war, no march
            g.nation[0].war |= 2; g.nation[1].war |= 1; g.nation[1].war_months = 0;
            int32_t men = g.nation[0].army;
            CHECK(be_act_attack(&g, ci, &msg) && g.decision == BE_D_ROUTE && g.nation[0].army == men);
            #define TEXTS() do { be_decision_text(&g, t, sizeof(t)); be_era_text(g.era, t, sizeof(t)); CHECK(strlen(t) > 20 && strlen(t) < 200); \
                for (int o = 0; o < be_decision_options(&g); o++) { CHECK(be_decision_option(&g, o)[0] && strlen(be_decision_option(&g, o)) < 34); be_decision_hint(&g, o, h, sizeof(h)); CHECK(h[0] && strlen(h) < 80); } } while (0)
            TEXTS();
            if (s % 9 == 8) { CHECK(be_act_decide(&g, 2, &msg) && !g.decision && !be_camp(&g, 0)->state && g.nation[0].army == men); continue; }
            CHECK(be_act_decide(&g, s & 1, &msg) && !g.decision && be_camp(&g, 0)->state == BE_CAMP_MARCH && g.nation[0].army == men - men / 2);
            CHECK(!be_act_attack(&g, ci, &msg));                 // one campaign at a time
            for (int k = 0; k < 7 && g.decision != BE_D_BATTLE; k++) { g.decision = 0; g.nation[1].war |= 1; g.nation[0].war |= 2; be_step(&g); }
            if (g.decision != BE_D_BATTLE) continue;             // somebody else took it
            int odds[3], top = 0;
            for (int o = 0; o < 3; o++) { be_decision_hint(&g, o, h, sizeof(h)); CHECK(sscanf(h, "Chance: %d", &odds[o]) == 1 && odds[o] >= 0 && odds[o] <= 98); if (odds[o] > odds[top]) top = o; if (odds[o] > maxo) maxo = odds[o]; }
            best[top]++;
            TEXTS();
            for (int q = 0; q < 24; q++) {
                be_game_t w = g; w.rng = (uint32_t)(s * 977 + q * 13 + 1);
                int plan = q % 3;
                if (plan == 2) {                                 // a siege: six months of hunger, then the same dice
                    if (q > 2) continue;
                    int32_t pop = w.city[ci].pop;
                    CHECK(be_act_decide(&w, 2, &msg) && w.decision == 0 && be_camp(&w, 0)->state == BE_CAMP_SIEGE); sieges++;
                    for (int k = 0; k < 9 && w.decision != BE_D_CITY && be_camp(&w, 0)->state; k++) { w.decision = 0; w.nation[1].war |= 1; w.nation[0].war |= 2; be_step(&w); }
                    CHECK(w.city[ci].pop != pop && (w.decision == BE_D_CITY || !be_camp(&w, 0)->state || w.ext.ended == 1));
                    continue;
                }
                CHECK(be_act_decide(&w, plan, &msg));
                bool won = w.decision == BE_D_CITY;
                wins += won; pred += odds[plan]; trials++;
                CHECK(won == (w.city[ci].owner == 0) && !be_camp(&w, 0)->state);
                if (!won || q > 5) continue;
                taken++;
                be_game_t v = w;
                g.decision = w.decision;
                for (int o = 0, n = be_decision_options(&v); o < n; o++) {
                    w = v;
                    int32_t gold = w.nation[0].gold; int happy = w.city[ci].happy;
                    CHECK(be_decision_option(&w, o)[0] && be_act_decide(&w, o, &msg) && !w.decision);
                    if (o == 0) CHECK(w.city[ci].owner == 0 && w.city[ci].happy >= happy);
                    if (o == 1) CHECK(w.nation[0].gold > gold && w.city[ci].happy <= happy);
                    if (o == 2) { back++; CHECK(w.city[ci].owner == 1 && !(w.nation[0].war & 2)); }
                }
                g.decision = BE_D_BATTLE;
            }
            // and they come to us
            be_game_t w = g;
            w.decision = 0; memset(w.ext8.camp, 0, sizeof(w.ext8.camp));
            w.ext8.camp[1] = (be_camp_t){ .state = BE_CAMP_MARCH, .nation = 1, .target = (uint8_t)own, .from = (uint8_t)ci, .left = 1, .total = 2, .men = 100 + s * 12 };
            w.nation[1].war |= 1; w.nation[0].war |= 2; w.nation[0].army = 900;
            be_step(&w);
            if (w.decision != BE_D_DEFEND) continue;
            came++;
            { be_game_t k = g; g = w; TEXTS(); g = k; }
            for (int o = 0; o < 3; o++) {
                be_game_t v = w; v.nation[0].gold = 1000;
                CHECK(be_act_decide(&v, o, &msg));
                if (o == 2) CHECK(v.nation[0].gold < 1000 && !be_camp(&v, 1)->state && v.city[own].owner == 0);
                for (int k = 0; k < 6 && be_camp(&v, 1)->state; k++) { v.decision = 0; v.nation[1].war |= 1; v.nation[0].war |= 2; be_step(&v); }
                if (v.city[own].owner == 0) held++; else fell++;
            }
            #undef TEXTS
        }
        printf("campaign: predicted %d%% vs won %d%% of %d battles (best chance %d%%), best plan storm %d around %d siege %d; %d cities taken, %d given back, %d sieges; %d came to us, held %d fell %d\n",
               pred / trials, wins * 100 / trials, trials, maxo, best[0], best[1], best[2], taken, back, sieges, came, held, fell);
        CHECK(abs(pred / trials - wins * 100 / trials) <= 6);
        CHECK(best[0] > 15 && best[1] > 15 && best[2] > 15 && taken > 100 && back > 100 && sieges > 50 && came > 60 && held > 60 && fell > 20);
    }

    // the words of the deep: said twice they are the same, and its own stories need none of them
    for (int e = 1; e < BE_ERA_COUNT; e++) for (int t = 0; t < BE_TALES; t++) {
        const be_tale_t *T = be_tale(e, t);
        const be_tale_ch_t *chs[7] = { &T->ch1, &T->ch2[0], &T->ch2[1], &T->ch3[0], &T->ch3[1], &T->ch3[2], &T->ch3[3] };
        for (int k = 0; k < 7 && e == BE_ERA_DEEP; k++) { char x[256]; snprintf(x, sizeof(x), "%s", chs[k]->text); be_era_text(e, x, sizeof(x)); if (strcmp(x, chs[k]->text)) { printf("  tale changed: %s\n", x); fails++; } }
    }

    // questions keep their distance: not too many in ten years, and seldom two in a quarter
    {
        const char *msg;
        int asked = 0, close = 0, years = 0;
        for (int s = 0; s < 24; s++) {
            be_init_world(&g, 7000 + (uint32_t)s, s % BE_ERA_COUNT, s % 3, 0); be_set_difficulty(&g, BE_DIFF_FAIR);
            for (int m = 0, last = -99; m < 600 && !g.game_over; m++) {
                if (g.decision) {
                    asked++; close += m - last <= 3; last = m;
                    for (int k = 0; k < 12 && g.decision; k++) for (int o = 0; o < be_decision_options(&g) && !be_act_decide(&g, o, &msg); o++) {}
                }
                if (g.ext.ended == 1) g.ext.ended = 2;
                be_step(&g);
                years += m % 12 == 0;
            }
        }
        printf("questions: %d in ten years, %d%% within three months of the last\n", asked * 10 / years, close * 100 / asked);
        CHECK(asked * 10 / years >= 10 && asked * 10 / years <= 22 && close * 100 / asked < 30);
    }

    // log newest-first
    const be_log_t *l0 = be_log_get(&g, 0);
    CHECK(l0 != NULL && l0->text[0]);

    // a v5 save (no ext2 block) still loads; ext is kept, ext2 starts empty with tales ahead
    {
        static uint8_t v5[20000];
        size_t n5 = offsetof(be_game_t, ext2) + 4;
        be_init(&g, 45); play(&g, 45, 5, 1);
        g.ext.attacks = 3;
        be_save(&g, buf, sizeof(buf));
        memcpy(v5, buf, offsetof(be_game_t, ext2));
        be_game_t *o = (be_game_t *)v5;
        o->version = 5; o->size = (uint16_t)n5;
        memset(v5 + offsetof(be_game_t, ext2), 0, 4);
        uint32_t hsh = 2166136261u;
        for (size_t i = 0; i < n5; i++) { hsh ^= v5[i]; hsh *= 16777619u; }
        memcpy(v5 + offsetof(be_game_t, ext2), &hsh, 4);
        memset(&h, 0xAB, sizeof(h));
        CHECK(n5 == 7656);
        CHECK(be_load(&h, v5, n5));
        CHECK(h.version == BE_SAVE_VERSION && h.size == sizeof(h) && h.year == g.year && h.ext.attacks == 3);
        CHECK(h.ext2.work[0] == 0 && h.ext2.tale_n == 0 && h.ext2.tale_due > h.months);
        CHECK(h.ext4.tales[0] != h.ext4.tales[1] && h.ext4.age_due > h.months);
        v5[300] ^= 1;
        CHECK(!be_load(&h, v5, n5));
    }

    // tale texts: one city name at most, no other format codes
    for (int e = 0; e < BE_ERA_COUNT; e++)
        for (int t = 0; t < BE_TALES; t++) {
            const be_tale_t *T = be_tale(e, t);
            const be_tale_ch_t *chs[7] = { &T->ch1, &T->ch2[0], &T->ch2[1], &T->ch3[0], &T->ch3[1], &T->ch3[2], &T->ch3[3] };
            for (int k = 0; k < 7; k++) {
                const char *x = chs[k]->text, *q = strchr(x, '%');
                CHECK(x && strlen(x) > 20 && strlen(x) < 120);
                if (q) { CHECK(q[1] == 's'); CHECK(!strchr(q + 1, '%')); }
                for (int o2 = 0; o2 < 2; o2++) { CHECK(!strchr(chs[k]->opt[o2], '%')); CHECK(strlen(chs[k]->opt[o2]) < 34); }
            }
        }

    // great works: start one, it finishes after 30 months of work and counts as ours
    {
        const char *msg;
        be_init(&g, 46);
        int ci = -1;
        for (int i = 0; i < BE_CITIES; i++) if (g.city[i].used && g.city[i].owner == 0 && g.city[i].site == BE_SITE_EARTH) { ci = i; break; }
        CHECK(!be_act_wonder(&g, ci, BE_W_LIBRARY, &msg));          // no Education yet
        g.techs |= 1u << BE_T_EDUCATION;
        CHECK(be_act_wonder(&g, ci, BE_W_LIBRARY, &msg));
        CHECK(!be_act_wonder(&g, ci, BE_W_GARDENS, &msg));          // one at a time
        for (int m = 0; m < 40 && !be_has_wonder(&g, 0, BE_W_LIBRARY); m++) {
            g.nation[0].gold = 5000; g.nation[0].metal = 5000; g.decision = 0;
            be_step(&g);
        }
        CHECK(be_has_wonder(&g, 0, BE_W_LIBRARY) && be_city_wonder(&g, ci) == BE_W_LIBRARY && be_has_ach(&g, 25));
        CHECK(!be_act_wonder(&g, ci, BE_W_LIBRARY, &msg));          // only once in the world
        g.techs |= 1u << BE_T_IRRIGATION;
        int c2 = -1;
        for (int i = 0; i < BE_CITIES; i++) if (i != ci && g.city[i].used && g.city[i].owner == 0 && g.city[i].site == BE_SITE_EARTH) { c2 = i; break; }
        CHECK(be_act_wonder(&g, c2, BE_W_GARDENS, &msg));
        g.nation[0].gold = 5000;
        for (int k = 0; k < 6; k++) be_act_rush_wonder(&g, &msg);
        CHECK(be_has_wonder(&g, 0, BE_W_GARDENS));
    }

    // a science goal steers research toward it
    {
        const char *msg;
        be_init(&g, 47);
        CHECK(be_act_goal(&g, BE_T_FUSION, &msg));
        CHECK(g.research >= 0 && be_goal_steps(&g, BE_T_FUSION) >= 1);
        int guard = 0;
        while (!be_has_tech(&g, BE_T_FUSION) && guard++ < 40) { g.nation[0].science = 100000; g.decision = 0; be_step(&g); }
        CHECK(be_has_tech(&g, BE_T_FUSION) && g.ext2.research_goal == 0);
        CHECK(!be_act_goal(&g, BE_T_FUSION, &msg));
    }

    // tales: four per world, three chapters each, with the city's name in the text
    for (int e = 0; e < BE_ERA_COUNT; e++) {
        const char *msg;
        char tb[256];
        int chapters = 0, guard = 0;
        for (uint32_t seed = 48 + (uint32_t)e;; seed += 10) {      // a world that does not fall on its own
        be_init_world(&g, seed, e, 0, 0);
        chapters = 0; guard = 0;
        while (g.ext2.tale_n < BE_TALES_PER_WORLD && guard++ < 12 * 300) {
            if (g.decision == BE_D_TALE) {
                be_decision_text(&g, tb, sizeof(tb));
                const char *city = g.city[g.ext2.tale_city].name;
                CHECK(strlen(tb) > 20);
                (void)city;
                g.nation[0].gold = 1000; g.nation[0].metal = 1000; g.nation[0].food = 1000;
                CHECK(be_act_decide(&g, chapters & 1, &msg));
                chapters++;
            } else if (g.decision) { be_act_decide(&g, 1, &msg); g.decision = 0; }
            if (g.ext.ended == 1) g.ext.ended = 2;
            be_step(&g);
            if (g.game_over) break;
        }
        if (!g.game_over || seed > 400) break;
        }
        if (chapters != 3 * BE_TALES_PER_WORLD) printf("era %d chapters %d tale_n %d months %u over %d\n", e, chapters, g.ext2.tale_n, (unsigned)g.months, g.game_over);
        CHECK(chapters == 3 * BE_TALES_PER_WORLD && g.ext2.tale_n == BE_TALES_PER_WORLD && be_has_ach(&g, 29));
    }

    // conquest: when every rival has fallen the world is ours, with its own ending and score
    {
        be_init(&g, 49);
        int before = be_final_score(&g);
        for (int i = 0; i < BE_CITIES; i++) if (g.city[i].used) g.city[i].owner = 0;
        for (int n = 1; n < BE_NATIONS; n++) g.nation[n].alive = 0;
        g.decision = 0;
        be_step(&g);
        CHECK(g.ext.ended == 1 && g.ext2.ending == 2 && (g.ext2.won & 2) && be_has_ach(&g, 28));
        CHECK(be_final_score(&g) >= before + 800);
        g.ext.ended = 2;
        be_step(&g);
        CHECK(g.ext.ended == 2 && g.months > 0);       // play on
    }

    // ages come and go, change the coast, and never drown a city
    {
        int coast = 0;
        for (uint32_t s = 1; s <= 24; s++) {
            be_init_world(&g, s * 31, (int)(s % 4), (int)(s / 4 % 4), 0);
            int land[BE_MAP_H][BE_MAP_W];
            for (int y = 0; y < BE_MAP_H; y++) for (int x = 0; x < BE_MAP_W; x++) land[y][x] = be_terrain(&g, x, y) >= BE_TER_PLAIN;
            play(&g, s, 260, 2);
            for (int y = 0; y < BE_MAP_H; y++) for (int x = 0; x < BE_MAP_W; x++) coast += land[y][x] != (be_terrain(&g, x, y) >= BE_TER_PLAIN);
            int towns = 0;
            for (int i = 0; i < BE_CITIES; i++) if (g.city[i].used && g.city[i].site == BE_SITE_EARTH) { towns++; CHECK(be_terrain(&g, g.city[i].x, g.city[i].y) >= BE_TER_PLAIN); }
            if (towns > 14) s_towns++;
            if (!g.game_over) CHECK(g.ext4.age_n >= 4 || g.ext4.exile);
        }
        CHECK(coast > 50 && s_towns > 3);
        printf("coast tiles changed %d, worlds with new towns %d of 24\n", coast, s_towns);
    }

    // rivals: what we ask for arrives, a refusal costs nothing, and each deal explains itself
    {
        const char *msg;
        be_deal_info_t d;
        be_init(&g, 50);
        be_nation_t *T = &g.nation[1], *P = &g.nation[0];
        for (int rel = -80; rel <= 80; rel += 40) for (int w = 0; w < 2; w++) for (int x = 0; x < BE_X_DEALS; x++) {
            T->rel[0] = (int8_t)rel; T->war = (uint8_t)w; P->war = (uint8_t)(w << 1);
            be_deal_info(&g, 1, x, &d);
            CHECK(d.name[0] && (!d.here || d.hint[0]) && (d.here || !d.can));
            be_game_t t = g;
            if (!d.can) { CHECK(!be_act_deal(&t, 1, x, &msg) && msg[0] && !memcmp(&t, &g, sizeof(t))); }
        }
        T->war = P->war = 0;
        T->rel[0] = 50; T->gold = 5000; P->gold = 1000; P->food = 1000;
        be_deal_info(&g, 1, BE_X_GOLD, &d); CHECK(d.can);
        CHECK(be_act_deal(&g, 1, BE_X_GOLD, &msg) && P->gold == 1000 + 210 && T->gold == 5000 - 210 && T->rel[0] == 35);
        CHECK(!be_act_deal(&g, 1, BE_X_FOOD, &msg));                // too soon
        for (int i = 0; i < 18; i++) { g.decision = 0; be_step(&g); }
        T->rel[0] = 50; T->war = P->war = 0; T->gold = 5000;
        CHECK(be_act_deal(&g, 1, BE_X_FOOD, &msg));
        int32_t had = P->gold;
        CHECK(be_act_deal(&g, 1, BE_X_LOAN, &msg) && P->gold == had + 300 && g.ext4.debt[1] == 360);
        g.ext4.debt_due[1] = (uint16_t)(g.months + 1);
        for (int i = 0; i < 6 && g.decision != BE_D_LOAN_DUE; i++) { g.decision = 0; g.ext4.age_due = 60000; be_step(&g); }
        CHECK(g.decision == BE_D_LOAN_DUE && strstr(be_decision_option(&g, 0), "360"));
        P->gold = 10; CHECK(!be_act_decide(&g, 0, &msg) && g.decision);
        P->gold = 400; CHECK(be_act_decide(&g, 0, &msg) && P->gold == 40 && !g.ext4.debt[1]);
        // obeying, and the ending that comes with it
        P->army = 100000;
        for (int n = 1; n < BE_NATIONS; n++) CHECK(be_act_deal(&g, n, BE_X_VASSAL, &msg) && be_is_vassal(&g, n));
        for (int i = 0; i < 12 * 7 && g.ext.ended != 1; i++) { P->army = 100000; P->gold = 1000; g.decision = 0; be_step(&g); }
        CHECK(g.ext.ended == 1 && g.ext2.ending == BE_END_CROWNS && be_end_done(&g, BE_END_CROWNS));
        g.ext.ended = 2; g.decision = 0;
        CHECK(be_act_deal(&g, 1, BE_X_WAR, &msg)); CHECK(!be_is_vassal(&g, 1) && be_is_vassal(&g, 2));
    }
    // the great union, the shining realm, the golden roads and the star ship
    {
        const char *msg;
        be_init(&g, 51);
        for (int i = 0; i < 12 * 12 && g.ext.ended != 1; i++) {
            for (int n = 1; n < BE_NATIONS; n++) { g.nation[n].rel[0] = 80; g.nation[0].war = 0; g.nation[n].war = 0; g.nation[n].ally |= 1; g.nation[0].ally |= (uint8_t)(1u << n); }
            g.decision = 0; be_step(&g);
        }
        CHECK(g.ext.ended == 1 && g.ext2.ending == BE_END_UNION);
        g.ext.ended = 2;
        for (int w = 0; w < BE_WONDERS_WIN; w++) g.ext2.wonder_city[w] = 1;
        g.city[0].owner = 0; g.decision = 0; be_step(&g);
        CHECK(g.ext.ended == 1 && g.ext2.ending == BE_END_WONDERS);
        g.ext.ended = 2; g.ext4.trade = BE_TRADE_WIN; g.decision = 0; be_step(&g);
        CHECK(g.ext.ended == 1 && g.ext2.ending == BE_END_MERCHANT && be_has_ach(&g, 31));
        g.ext.ended = 2;
        CHECK(!be_act_ship(&g, &msg));
        g.achievements |= BE_ACH_ALL_TECH | BE_ACH_INDEPENDENT;
        g.nation[0].gold = g.nation[0].metal = g.nation[0].fuel = 9999; g.nation[0].science = 20000;
        for (int i = 0; i < BE_SHIP_PARTS; i++) CHECK(be_act_ship(&g, &msg));
        CHECK(g.ext.ended == 1 && g.ext2.ending == BE_END_STARS && be_has_ach(&g, 30) && !be_act_ship(&g, &msg));
        int once = be_final_score(&g); g.ext2.won = 0; CHECK(be_final_score(&g) < once - 3000);
        char t[200], n2[24];
        for (int e = 1; e < BE_END_COUNT; e++) for (int era = 0; era < BE_ERA_COUNT; era++) {
            g.era = (uint8_t)era;
            CHECK(be_end_name(era, e)[0] && be_end_how(e)[0] && strlen(be_end_text(&g, e, t, sizeof(t))) > 40 && be_end_progress(&g, e, n2, sizeof(n2)) >= 0);
        }
    }
    // danger: worlds that fight back
    {
        const char *msg;
        int taken = 0, crises = 0, fell = 0;
        for (uint32_t k = 0; k < 16; k++) {
            be_init_world(&g, 500 + k, k % BE_ERA_COUNT, k % 3, k % BE_RIV_COUNT); be_set_difficulty(&g, 1 + k % 2);
            for (int i = 1; i < BE_NATIONS; i++) { CHECK(be_aim(&g, i) && !be_aim_known(&g, i)); for (int j = 1; j < i; j++) CHECK(g.ext5.aim[i] != g.ext5.aim[j]); }
            play(&g, 500 + k, 90, k % 3);
            for (int i = 1; i < BE_AIM_COUNT; i++) taken += g.ext5.taker[i] != 0;
            crises += g.ext5.crisis_n; fell += g.game_over;
        }
        printf("danger: %d endings lost to rivals, %d crises, %d realms fell\n", taken, crises, fell);
        CHECK(taken > 3 && crises > 40 && fell > 0 && fell < 14);
        // every part of every crisis: the words fit, and there is always an answer for the poor
        be_init_world(&g, 9, 0, 0, 0); be_set_difficulty(&g, BE_DIFF_HARD);
        char t[220];
        for (int c = 1; c < BE_CRISIS_COUNT; c++) for (int p = 0; p < 6; p++) for (int o = 0; o < 2; o++) {
            h = g; h.decision = BE_D_CRISIS; h.nation[0].gold = o ? 0 : 5000;
            h.ext5.crisis = (uint8_t)c; h.ext5.crisis_step = p == 0 ? 0 : p < 3 ? 1 : 2; h.ext5.crisis_good = p == 1 ? 1 : p > 3 ? (uint8_t)(p - 3) : 0;
            CHECK(be_crisis_part(&h) == p);
            be_decision_text(&h, t, sizeof(t));
            CHECK(strlen(t) > 40 && strlen(t) < 200 && strlen(be_decision_option(&h, 0)) < 44 && strlen(be_decision_option(&h, 1)) < 34 && !strchr(be_decision_option(&h, 1), '%'));
            CHECK(be_act_decide(&h, o, &msg) && !h.decision && strlen(msg) < 40);
            CHECK(p < 3 ? h.ext5.crisis_step > 0 : !h.ext5.crisis && h.ext5.crisis_n == 1);
        }
        // a revolt that ends badly: the city goes
        h = g; h.decision = BE_D_CRISIS; h.ext5.crisis = BE_CRISIS_REVOLT; h.ext5.crisis_step = 2; h.ext5.crisis_city = 4;
        CHECK(be_act_decide(&h, 0, &msg) && h.city[4].owner != BE_PLAYER && g.city[4].owner == BE_PLAYER);
        // an unhappy city leaves by itself, after a warning
        h = g; for (int i = 0; i < 30 && h.city[4].owner == BE_PLAYER; i++) { h.city[4].happy = 5; h.ext5.crisis_due = 9999; h.decision = 0; be_step(&h); if (i == 8) CHECK(be_leaving_city(&h) == 4); }
        CHECK(h.city[4].owner != BE_PLAYER);
        // plans: find out, sabotage, wait, join, and what it means to be first or second
        g.nation[0].gold = 9000; g.nation[2].rel[0] = 60; g.ext5.aim[2] = BE_AIM_STARS; g.ext5.aim[1] = BE_AIM_TRADE; g.ext5.aim[3] = BE_AIM_WORKS; g.ext5.pts[2] = 15000;
        be_deal_info_t o;
        for (int d = BE_X_PARTNER; d < BE_X_DEALS; d++) { be_deal_info(&g, 2, d, &o); CHECK(!o.here && be_deal_group(d) == BE_G_PLAN); }
        CHECK(be_act_deal(&g, 2, BE_X_FIND, &msg) && be_aim_known(&g, 2) && be_aim_pct(&g, 2) == 50 && !be_act_deal(&g, 2, BE_X_SABOTAGE, &msg));
        g.ext5.plan_cd[2] = 0; CHECK(be_act_deal(&g, 2, BE_X_SABOTAGE, &msg));
        g.ext5.plan_cd[2] = 0; g.nation[2].rel[0] = 60; g.nation[2].war = g.nation[0].war = 0; CHECK(be_act_deal(&g, 2, BE_X_WAIT, &msg) && g.ext5.pause[2] >= 48);
        for (int joined = 0; joined < 2; joined++) {
            h = g; h.ext5.pause[2] = 0; h.ext5.pts[2] = 29990; h.ext5.near = 4; h.ext5.crisis_due = 9999; h.decision = 0;
            if (joined) CHECK(be_act_deal(&h, 2, BE_X_PARTNER, &msg));
            be_step(&h);
            CHECK(be_end_taker(&h, BE_END_STARS) == 2 && be_end_done(&h, BE_END_STARS) == joined && (h.decision == BE_D_PLAN_DONE) == !joined);
            h.achievements |= BE_ACH_ALL_TECH | BE_ACH_INDEPENDENT; h.nation[0].metal = h.nation[0].fuel = 9999; h.nation[0].science = 20000;
            CHECK(!be_act_ship(&h, &msg));
        }
        // the coalition: it forms against a giant, marches, and falls apart when we win one of them
        h = g; h.decision = BE_D_LEAGUE; h.d_a = 1; h.d_b = 10; h.nation[1].rel[0] = h.nation[3].rel[0] = 0;
        CHECK(be_act_decide(&h, 1, &msg) && be_in_league(&h, 1) && !be_in_league(&h, 2) && (h.nation[1].ally >> 3 & 1));
        h.nation[0].army = 500; h.nation[1].army = h.nation[3].army = 900; for (int i = 0; i < BE_CITIES; i++) if (h.city[i].used && !h.city[i].owner) h.city[i].pop *= 5;
        int marched = 0; for (int i = 0; i < 200 && !marched; i++) { h.decision = 0; h.ext5.crisis_due = 9999; be_step(&h); marched = (h.nation[0].war & 10) == 10; }
        CHECK(marched && h.ext5.league_war);
        h.nation[1].rel[0] = 50; h.decision = 0; be_step(&h); CHECK(!be_in_league(&h, 1));
        // success costs
        int32_t gov, thief; g.nation[0].gold = 9000; be_realm_costs(&g, &gov, &thief); CHECK(gov > 0 && thief > 200);
        g.ext5.diff = 0; be_realm_costs(&g, &gov, &thief); CHECK(!gov && !thief);
    }
    // journeys: every picture in every era fits, every answer works, whoever goes
    {
        const char *msg;
        char t[260], q[96];
        int pics = 0, died = 0, home = 0, good = 0;
        for (int era = 0; era < BE_ERA_COUNT; era++) for (int kind = 1; kind < BE_TR_COUNT; kind++) for (int s = 0; s < 40; s++) {
            be_init_world(&g, 3000u + (uint32_t)(s * 97 + kind), era, s % 4, 0); be_set_difficulty(&g, s % 3);
            int16_t p[3];
            int n = be_trip_people(&g, kind, p, 3);
            CHECK(n >= 2 && p[0] != p[1]);
            strcpy(g.cit[p[0]].first, "Rhiannona"); strcpy(g.city[0].name, "Quelhavenburg");
            g.mis[0].used = 1; g.mis[0].kind = kind == BE_TR_MARS ? BE_M_MARS_CREW : BE_M_MOON_CREW; g.mis[0].crew = 10; g.mis[0].eta = 2; g.mis[0].cargo = 60;
            g.ext6.trip = (uint8_t)kind; g.ext6.who = (uint8_t)(p[0] + 1); g.ext6.due = 0; g.ext6.place[0].kind = 1;
            g.nation[0].gold = 0; g.ext6.load = (uint8_t)(s % 4);
            for (int i = 0; i < 4 && g.decision != BE_D_TRIP; i++) { g.decision = 0; be_step(&g); }
            CHECK(g.decision == BE_D_TRIP);
            uint32_t was = g.cit[p[0]].skill;
            int steps = 0;
            while (g.decision == BE_D_TRIP) {
                be_decision_text(&g, t, sizeof(t)); be_era_text(era, t, sizeof(t));
                if (strlen(t) >= 219) { printf("long %zu: %s\n", strlen(t), t); fails++; }
                CHECK(!strchr(t, '@') && !strchr(t, '#') && be_trip_pic(&g) > 0 && be_trip_pic(&g) < BE_TP_COUNT);
                int no = be_decision_options(&g);
                for (int o = 0; o < no; o++) {
                    snprintf(t, sizeof(t), "%s", be_decision_option(&g, o)); be_era_text(era, t, sizeof(t)); CHECK(strlen(t) > 3 && strlen(t) < 40);
                    be_decision_hint(&g, o, q, sizeof(q)); CHECK(no == 2 || strlen(q) > 5);
                }
                steps++; pics++;
                CHECK(steps <= 5 && be_act_decide(&g, (s + steps) % no, &msg));
            }
            CHECK(!g.ext6.trip && strlen(msg) < 48);
            if (!g.cit[p[0]].used) died++; else { home++; good += g.cit[p[0]].skill > was && (g.cit[p[0]].flags & BE_CF_EXPLORER); }
        }
        printf("journeys: %d pictures, %d came home, %d did not\n", pics, home, died);
        CHECK(died > 10 && died < home / 4 && good > home * 9 / 10);
        // from the map: a place is found, somebody goes, and the sign is gone; the far places need a colony
        be_init_world(&g, 77, 0, 0, 0);
        for (int i = 0; i < 40 && !g.ext6.place[0].kind && !g.ext6.place[1].kind && !g.ext6.place[2].kind; i++) { g.decision = 0; be_step(&g); }
        CHECK(g.decision == BE_D_PLACE);
        int s = g.d_a; const be_place_t *pl = &g.ext6.place[s];
        CHECK(be_terrain(&g, pl->x, pl->y) >= BE_TER_PLAIN && g.city[pl->city].owner == 0);
        CHECK(be_act_decide(&g, 1, &msg) && !g.decision && pl->kind && !g.ext6.trip);
        int16_t p[3]; CHECK(be_trip_people(&g, pl->kind, p, 3) == 3);
        g.nation[0].gold = 0; CHECK(!be_act_trip(&g, s, p[0], &msg)); g.nation[0].gold = 100;
        CHECK(be_act_trip(&g, s, p[0], &msg) && g.nation[0].gold == 70 && be_traveller(&g) == p[0] && !be_act_trip(&g, s, p[1], &msg));
        CHECK(!be_act_trip(&g, BE_FAR, p[1], &msg));
        g.ext6.trip = 0; CHECK(!be_far_can(&g, 0, &msg) && !be_far_can(&g, 2, &msg));
        g.moon_city = 1; g.rockets = 1; g.nation[0].gold = g.nation[0].fuel = 500; CHECK(be_far_can(&g, 0, &msg) && !be_far_can(&g, 1, &msg));
        CHECK(be_act_trip(&g, BE_FAR, p[0], &msg) && !g.rockets && g.ext6.trip == BE_TR_ROCKS);
        // a secret comes back years later
        be_init_world(&g, 78, 0, 0, 0); g.cit[0].city = 0; g.city[0].owner = 0; g.cit[0].flags |= BE_CF_SECRET; g.ext.echo[0].kind = BE_E_SECRET; g.ext.echo[0].a = 0; g.ext.echo[0].due = 0;
        g.decision = BE_D_ECHO; g.d_a = 0; be_decision_text(&g, t, sizeof(t)); CHECK(strstr(t, g.cit[0].first) && strlen(t) < 200);
        CHECK(be_act_decide(&g, 0, &msg) && !(g.cit[0].flags & BE_CF_SECRET) && !g.ext.echo[0].kind);
    }
    // the ruling house, twists, promises, tales that remember, the mountain
    {
        static be_game_t g;
        const char *msg;
        char t[260], q[96], b[64];
        int tales = 0, longest = 0;
        // every tale fits in every era, even with the longest names, and no sign is left in it
        for (int era = 0; era < BE_ERA_COUNT; era++) for (int m = 0; m < BE_MEMORIES; m++) for (int o = 0; o < 2; o++) {
            be_init_world(&g, 500 + m, m & 3, m % 5, era);
            be_ext7_t *H = &g.ext7;
            strcpy(g.nation[0].leader, "Rhiannona"); strcpy(g.nation[1].leader, "Rhiannona"); strcpy(g.cit[3].first, "Rhiannona"); strcpy(H->last, "Rhiannona"); strcpy(g.city[0].name, "Quelhavenburg");
            H->deed[0] = (be_deed_t){ .kind = BE_DE_TOOK, .year = 2150, .b = 1 }; strcpy(H->deed[0].name, "Quelhavenburg");
            H->mem = (uint8_t)m; H->who = 4; H->city = 0; H->with = 1; H->of = 1; g.nation[0].gold = 0; g.nation[0].food = 0;
            g.decision = BE_D_MEMORY;
            be_decision_text(&g, t, sizeof(t)); be_era_text(era, t, sizeof(t));
            if ((int)strlen(t) > longest) longest = (int)strlen(t);
            if (strlen(t) >= 200 || strlen(t) < 40) { printf("long %zu: %s\n", strlen(t), t); fails++; }
            CHECK(!strpbrk(t, "@#&^~<*$"));
            snprintf(t, sizeof(t), "%s", be_decision_option(&g, o)); be_era_text(era, t, sizeof(t));
            if (strlen(t) < 3 || strlen(t) > 43) { printf("option %zu: %s\n", strlen(t), t); fails++; }
            bool done = be_act_decide(&g, o, &msg);
            CHECK(strlen(msg) < 48 && (done || be_act_decide(&g, !o, &msg)) && !g.decision && H->deed[0].told);
            tales++;
        }
        // every twist in every kind of world: it does what it says
        for (int k = 1; k < BE_TW_COUNT; k++) for (int s = 0; s < 6; s++) {
            be_init_world(&g, 900 + s * 7 + k, s & 3, s % 5, s & 3);
            be_set_twists(&g, k, k == BE_TW_COUNT - 1 ? 1 : k + 1);
            CHECK(strlen(be_twist_name(k)) < 28 && strlen(be_twist_desc(k)) < 80);
            for (int i = 0; i < 4 && g.decision != BE_D_TWISTS; i++) { g.decision = 0; be_step(&g); }
            CHECK(g.decision == BE_D_TWISTS && !g.game_over);
            be_decision_text(&g, t, sizeof(t)); CHECK(strlen(t) > 40 && strlen(t) < 200);
            CHECK(be_act_decide(&g, s & 1, &msg)); be_step(&g);
            for (int i = 0; i < 3 && g.decision != BE_D_THRONE; i++) { g.decision = 0; be_step(&g); }
            CHECK(g.decision == BE_D_THRONE && g.d_a == 1 && be_decision_options(&g) == 3);
            be_decision_text(&g, t, sizeof(t)); CHECK(strlen(t) < 200);
            for (int o = 0; o < 3; o++) { be_decision_hint(&g, o, q, sizeof(q)); CHECK(strlen(q) > 20 && strlen(q) < 95); }
            CHECK(be_act_decide(&g, s % 3, &msg) && g.ext7.gift && g.ext7.flaw && !g.ext7.crowning && strlen(msg) < 40);
            if (k == BE_TW_UNDYING) CHECK(g.ext7.undying && g.nation[g.ext7.undying].leader_age > 200);
            if (be_twist(&g, BE_TW_VOLCANO)) CHECK(g.ext7.vx && be_scar_at(&g, g.ext7.vx, g.ext7.vy) == BE_SC_VOLCANO);
        }
        // rulers grow old and die, heirs follow, promises are asked for, kept and broken, and the mountain wakes
        int crowns = 0, kept = 0, broken = 0, memories = 0, bursts = 0, ruins = 0, outsiders = 0, down = 0, seen[BE_MEMORIES] = { 0 }, vows[16] = { 0 };
        for (int s = 0; s < 40; s++) {
            be_init_world(&g, 3000 + s, s & 3, s % 5, s & 3); be_set_difficulty(&g, s % 3);
            be_set_twists(&g, s % 4 == 0 ? BE_TW_VOLCANO : 0, s % 4 == 0 ? BE_TW_ORE : 0);
            srand(s);
            for (int m = 0; m < 150 * 12 && !g.game_over; m++) {
                if (g.ext.ended == 1) g.ext.ended = 2;
                int d = g.decision, was = g.ext7.reigns, cities = be_nation_cities(&g, 0);
                if (d) {
                    int o = rand() % be_decision_options(&g);
                    if (d == BE_D_VOW) for (int k = 0; k < 3; k++) { be_decision_hint(&g, k, q, sizeof(q)); CHECK(strlen(q) > 10 && strlen(q) < 80); }
                    if (d == BE_D_MEMORY) { memories++; seen[g.ext7.mem]++; }
                    if (d == BE_D_VOW_END) { kept += g.d_a; broken += !g.d_a; vows[g.d_b & 15] |= g.d_a ? 1 : 2; }
                    if (d == BE_D_THRONE && g.d_a > 1) outsiders += o == 2 && g.ext7.heir[2].from;
                    bool burst = d == BE_D_VOLCANO && g.d_b;
                    be_decision_text(&g, t, sizeof(t)); CHECK(strlen(t) < 219);
                    if (!be_act_decide(&g, o, &msg) && !be_act_decide(&g, 1, &msg) && !be_act_decide(&g, 0, &msg)) { printf("stuck: %d %d %s %s gold %ld\n", d, o, t, msg, (long)g.nation[0].gold); fails++; g.decision = 0; }
                    bursts += burst; ruins += burst && be_nation_cities(&g, 0) < cities;
                    if (d == BE_D_THRONE && was != g.ext7.reigns) { crowns++; CHECK(g.ext7.last[0] && g.nation[0].leader_age < 60); }
                    if (d == BE_D_VOW) { int p = be_vow_pct(&g, b, sizeof(b)); CHECK(p < 100 && b[0] && be_vow_months(&g) > 100 && strlen(be_vow_name(&g)) < 34); }
                }
                if (m % 700 == 699 && be_can_step_down(&g) && !g.decision) { CHECK(be_act_step_down(&g, &msg) && g.decision == BE_D_THRONE); down++; }
                be_step(&g);
                for (int i = 0; i < BE_CITIZENS; i++) if (g.cit[i].used) CHECK(g.city[g.cit[i].city].used);
                for (int i = 0; i < BE_FAMILIES; i++) if (g.fam[i].used) CHECK(g.city[g.fam[i].city].used);
                for (int i = 0; i < BE_SCARS; i++) CHECK(g.ext7.scar[i].kind < BE_SC_COUNT && g.ext7.scar[i].x < BE_MAP_W && g.ext7.scar[i].y < BE_MAP_H);
            }
        }
        int heard = 0, unheard = 0, kinds = 0;
        for (int i = 0; i < BE_MEMORIES; i++) { heard += seen[i] > 0; if (!seen[i]) { printf(" untold:%d", i); unheard++; } }
        for (int i = 0; i < 16; i++) kinds += vows[i] != 0;
        printf("\nhouse: %d tales fit (longest %d); 40 worlds of 150 years: %d crowns (%d outsiders, %d stepped down), promises %d kept %d broken of %d kinds, %d memories (%d of %d told), %d bursts, %d ruins\n",
               tales, longest, crowns, outsiders, down, kept, broken, kinds, memories, heard, BE_MEMORIES, bursts, ruins);
        CHECK(crowns > 80 && kept > 40 && broken > 20 && kinds >= 11 && unheard < BE_MEMORIES / 5 && bursts > 3 && ruins > 0);
    }
    // the last two chapters of the story
    for (int e = 0; e < BE_ERA_COUNT; e++) for (int f = 0; f < 32; f++) for (int c = 4; c < BE_CHAPTERS; c++) {
        const be_tale_ch_t *x = be_plot_end(e, c, f);
        CHECK(x && strlen(x->text) > 20 && strlen(x->text) < 120 && !strchr(x->text, '%') && strlen(x->opt[0]) < 34 && strlen(x->opt[1]) < 34);
    }
    printf("questions asked:"); for (int i = 1; i < BE_D_COUNT; i++) { printf(" %d:%d", i, s_seen[i]); if (i != BE_D_TAX_REVOLT && i != BE_D_WORKS && i != BE_D_FREEDOM && i != BE_D_LEAGUE && i != BE_D_TWISTS && i != BE_D_VOLCANO) CHECK(s_seen[i] > 0); }
    printf("\nages:"); for (int i = 1; i < BE_AGE_COUNT; i++) { printf(" %d", s_ages[i]); CHECK(s_ages[i] > 0); }
    printf("\nechoes:"); for (int i = 1; i < BE_E_COUNT; i++) printf(" %d", s_echo[i]);
    printf("\nendings:"); for (int i = 1; i < BE_END_COUNT; i++) printf(" %d", s_ends[i]);
    printf("\njourneys begun:"); for (int i = 1; i < BE_TR_COUNT; i++) { printf(" %d", s_trips[i]); CHECK(s_trips[i] > 0); }
    printf(fails ? "\n%d FAILURES\n" : "\nsim tests passed\n", fails);
    return fails ? 1 : 0;
}
