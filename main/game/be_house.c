// Beyond Earth - no two worlds alike: a ruler who ages and an heir to choose, two twists for each world, a promise every ten years,
// tales that remember people, rivals and deeds, and scars on the map. Original code, MIT licence.
#include "be_int.h"
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* gifts and flaws                                                     */
/* ------------------------------------------------------------------ */
enum { G_FOOD = 1, G_GOLD, G_SCI, G_ARMY, G_LOVED, G_ENVOY, G_BUILD, G_LUCK };                  // gifts
enum { F_GOLD = 1, F_TEMPER, F_BOOKS, F_ARMY, F_PROUD, F_SICK, F_FEASTS, F_OMENS };             // flaws; each number is the opposite of the gift, more or less
static const char *const k_gift[BE_TRAITS][2] = {
    { "No special gift", "" }, { "Green hands", "15% more food" }, { "Good with money", "15% more gold" }, { "Sharp mind", "15% more science" }, { "Born to lead soldiers", "the army fights 15% better" },
    { "Loved by all", "happier cities" }, { "Silver tongue", "rivals like us more each year" }, { "Great builder", "great works are done sooner" }, { "Lucky star", "journeys go better" } };
static const char *const k_flaw[BE_TRAITS][2] = {
    { "no flaw anybody knows of", "" }, { "spends too much", "10% less gold" }, { "has a hot temper", "rivals like us less each year" }, { "hates books", "10% less science" }, { "is afraid of war", "the army fights 10% worse" },
    { "is proud", "unhappier cities" }, { "is often ill", "may die early" }, { "loves feasts", "10% less food" }, { "believes in omens", "journeys go worse" } };
const char *be_gift_name(int k) { return k_gift[clampi(k, 0, BE_TRAITS - 1)][0]; }
const char *be_gift_desc(int k) { return k_gift[clampi(k, 0, BE_TRAITS - 1)][1]; }
const char *be_flaw_name(int k) { return k_flaw[clampi(k, 0, BE_TRAITS - 1)][0]; }
const char *be_flaw_desc(int k) { return k_flaw[clampi(k, 0, BE_TRAITS - 1)][1]; }

/* ------------------------------------------------------------------ */
/* twists                                                              */
/* ------------------------------------------------------------------ */
static const struct { const char *name, *desc, *tell; } k_twist[BE_TW_COUNT] = {
    { "", "", "" },
    { "Empty mines", "All mines give only half the metal", "The mines are nearly empty." },
    { "Two moons", "The way to Mars opens twice as often. High tides: 8% less food", "Two moons stand in the sky." },
    { "The one who cannot die", "This ruler never grows old, and their army never tires", "One of the rival rulers cannot die." },
    { "The sleeping mountain", "It will wake one day. Watch for smoke", "A mountain sleeps close to our cities." },
    { "Black soil", "A quarter more food, but people fall ill more easily", "The soil is black and rich, and the water is not clean." },
    { "Land of ruins", "Strange places turn up twice as often", "Somebody lived here before us, everywhere." },
    { "The old roads", "Trade pays half as much again, but fevers travel too", "Old roads run from city to city." },
    { "Long lives", "Rulers live 20 years longer. Cities grow more slowly", "People here grow very old, and have few children." },
    { "Wild years", "New ages come sooner, and pass sooner", "No two years here are alike." },
    { "Proud cities", "15% more gold, but cities are harder to please", "Every city thinks that it should be the capital." },
    { "Falling stars", "Metal falls from the sky, and not always on empty land", "Stars fall here, and some of them hit something." },
    { "Three brothers", "The rival rulers are family and stand together", "Our three rivals are brothers." },
};
const char *be_twist_name(int k) { return k_twist[clampi(k, 0, BE_TW_COUNT - 1)].name; }
const char *be_twist_desc(int k) { return k_twist[clampi(k, 0, BE_TW_COUNT - 1)].desc; }
bool be_twist(const be_game_t *g, int k) { return k && (g->ext7.twist[0] == k || g->ext7.twist[1] == k); }
bool be_undying(const be_game_t *g, int n) { return n && be_twist(g, BE_TW_UNDYING) && g->ext7.undying == n; }

// what the ruler and the world do to the output of a nation, in percent
int house_pct(const be_game_t *g, int n, int what)
{
    const be_ext7_t *H = &g->ext7;
    int p = 100, gift = n == BE_PLAYER ? H->gift : 0, flaw = n == BE_PLAYER ? H->flaw : 0;
    switch (what) {
    case BE_HP_FOOD: p += (gift == G_FOOD) * 15 - (flaw == F_FEASTS) * 10 + be_twist(g, BE_TW_SOIL) * 25 - be_twist(g, BE_TW_MOONS) * 8; break;
    case BE_HP_GOLD: p += (gift == G_GOLD) * 15 - (flaw == F_GOLD) * 10 + be_twist(g, BE_TW_PROUD) * 15; break;
    case BE_HP_SCI: p += (gift == G_SCI) * 15 - (flaw == F_BOOKS) * 10; break;
    case BE_HP_METAL: p -= be_twist(g, BE_TW_ORE) * 50; break;
    case BE_HP_ARMY: p += (gift == G_ARMY) * 15 - (flaw == F_ARMY) * 10 + be_undying(g, n) * 15; break;
    default: break;
    }
    return p;
}
int house_mood(const be_game_t *g, int n) { return (n == BE_PLAYER ? (g->ext7.gift == G_LOVED) * 6 - (g->ext7.flaw == F_PROUD) * 5 : 0) - be_twist(g, BE_TW_PROUD) * 5; }
int house_health(const be_game_t *g) { return -(be_twist(g, BE_TW_SOIL) * 6 + be_twist(g, BE_TW_ROADS) * 4); }
int house_luck(const be_game_t *g) { return (g->ext7.gift == G_LUCK) * 8 - (g->ext7.flaw == F_OMENS) * 6; }
bool house_builds(const be_game_t *g) { return g->ext7.gift == G_BUILD && g->months % 3 == 0; }

/* ------------------------------------------------------------------ */
/* deeds that people remember, and scars                               */
/* ------------------------------------------------------------------ */
void deed(be_game_t *g, int kind, int a, int b, const char *name)
{
    be_ext7_t *H = &g->ext7;
    int at = 0;
    for (int i = 0; i < BE_DEEDS; i++) {             // a free place, one whose tale was told, or the oldest
        const be_deed_t *d = &H->deed[i], *o = &H->deed[at];
        int v = !d->kind ? -2 : d->told ? -1 : d->year, w = !o->kind ? -2 : o->told ? -1 : o->year;
        if (v < w) at = i;
    }
    be_deed_t *d = &H->deed[at];
    memset(d, 0, sizeof(*d));
    d->kind = (uint8_t)kind; d->a = (uint8_t)a; d->b = (uint8_t)b; d->year = g->year;
    snprintf(d->name, sizeof(d->name), "%s", name ? name : "");
}
int be_scar_at(const be_game_t *g, int x, int y)
{
    for (int i = 0; i < BE_SCARS; i++) if (g->ext7.scar[i].kind && g->ext7.scar[i].x == x && g->ext7.scar[i].y == y) return g->ext7.scar[i].kind;
    return 0;
}
static void scar(be_game_t *g, int kind, int x, int y)
{
    be_ext7_t *H = &g->ext7;
    int at = -1;
    if (x < 0 || y < 0 || x >= BE_MAP_W || y >= BE_MAP_H) return;
    for (int i = 0; i < BE_SCARS; i++) {
        const be_scar_t *s = &H->scar[i];
        if (s->kind && s->x == x && s->y == y) { if (s->kind == BE_SC_VOLCANO) return; at = i; break; }
        if (s->kind == BE_SC_VOLCANO) continue;      // the mountain stays
        if (at < 0 || (H->scar[at].kind && (!s->kind || s->year < H->scar[at].year))) at = i;
    }
    if (at >= 0) H->scar[at] = (be_scar_t){ (uint8_t)kind, (uint8_t)x, (uint8_t)y, 0, g->year };
}
static bool city_on(const be_game_t *g, int x, int y)
{
    for (int i = 0; i < BE_CITIES; i++) if (g->city[i].used && g->city[i].site == BE_SITE_EARTH && g->city[i].x == x && g->city[i].y == y) return true;
    return false;
}
void house_burnt(be_game_t *g, int ci)               // a war went over the land around a city
{
    const be_city_t *c = &g->city[ci];
    if (c->site != BE_SITE_EARTH) return;
    for (int t = 0, k = 0; t < 12 && k < 2; t++) {
        int x = c->x + rnd(g, 5) - 2, y = c->y + rnd(g, 5) - 2;
        if (x < 0 || y < 0 || x >= BE_MAP_W || y >= BE_MAP_H || be_terrain(g, x, y) < BE_TER_PLAIN || city_on(g, x, y) || be_scar_at(g, x, y)) continue;
        scar(g, BE_SC_BURNT, x, y);
        k++;
    }
}
// Everybody leaves, and only walls stay behind. The people go to another city of theirs. Not for the last city.
bool city_ruin(be_game_t *g, int ci)
{
    be_city_t *c = &g->city[ci];
    int to = -1;
    if (!c->used || c->site != BE_SITE_EARTH) return false;
    for (int i = 0; i < BE_CITIES; i++) if (i != ci && g->city[i].used && g->city[i].owner == c->owner && g->city[i].site == BE_SITE_EARTH && (to < 0 || g->city[i].pop > g->city[to].pop)) to = i;
    if (to < 0) return false;
    g->city[to].pop += c->pop * 7 / 10;
    for (int i = 0; i < BE_FAMILIES; i++) if (g->fam[i].used && g->fam[i].city == ci) g->fam[i].city = (uint8_t)to;
    for (int i = 0; i < BE_CITIZENS; i++) if (g->cit[i].used && g->cit[i].city == ci) { g->cit[i].city = (uint8_t)to; if (g->cit[i].title == 1) g->cit[i].title = 0; }
    for (int w = 0; w < BE_W_COUNT; w++) if (g->ext2.wonder_city[w] == ci + 1) g->ext2.wonder_city[w] = 0;
    for (int n = 0; n < BE_NATIONS; n++) if (g->ext2.work[n] && g->ext2.work_city[n] == ci) g->ext2.work[n] = 0;
    for (int i = 0; i < BE_BATTLES; i++) if (g->ext.battle[i].from == ci || g->ext.battle[i].to == ci) g->ext.battle[i].months = 0;
    for (int i = 0; i < BE_PLACES; i++) if (g->ext6.place[i].city == ci) g->ext6.place[i].city = (uint8_t)to;
    for (int i = 0; i < BE_DEEDS; i++) if ((g->ext7.deed[i].kind == BE_DE_TOOK || g->ext7.deed[i].kind == BE_DE_LOST) && g->ext7.deed[i].a == ci) g->ext7.deed[i].told = 1;
    if (g->ext6.trip && g->ext6.city == ci) g->ext6.city = (uint8_t)to;
    if (g->ext5.crisis && g->ext5.crisis_city == ci) g->ext5.crisis_city = (uint8_t)to;
    g->ext5.neglect[ci] = 0;
    g->ext.burn[ci] = 0;
    scar(g, BE_SC_RUIN, c->x, c->y);
    if (c->owner == BE_PLAYER) deed(g, BE_DE_RUIN, 0, 0, c->name);
    be_log(g, BE_LOG_BAD, "%s is left to the wind", c->name);
    c->used = 0;
    return true;
}

/* ------------------------------------------------------------------ */
/* the ruler and the heirs                                             */
/* ------------------------------------------------------------------ */
static int old_age(const be_game_t *g) { return 60 + be_twist(g, BE_TW_LONG) * 20 - (g->ext7.flaw == F_SICK) * 12; }
static int fits(const be_game_t *g, int i)           // could this citizen wear the crown? how well, or 0
{
    const be_citizen_t *c = &g->cit[i];
    if (!c->used || c->age < 20 || c->age > 52 || g->city[c->city].owner != BE_PLAYER || !g->city[c->city].used || g->city[c->city].site != BE_SITE_EARTH || be_traveller(g) == i) return 0;
    for (int m = 0; m < BE_MISSIONS; m++) if (g->mis[m].used && g->mis[m].commander == i + 1) return 0;
    return 1 + c->skill + (c->title ? 30 : 0) + (c->fav ? 40 : 0) + (g->ext8.hero == i + 1 ? 30 : 0) + ((c->flags & BE_CF_EXPLORER) ? 30 : 0);
}
static void heirs_new(be_game_t *g, bool first)
{
    static const uint8_t of_role[BE_R_COUNT] = { G_FOOD, G_BUILD, G_SCI, G_GOLD, G_ARMY, G_LUCK };
    be_ext7_t *H = &g->ext7;
    memset(H->heir, 0, sizeof(H->heir));
    int best = -1;
    if (!first) for (int i = 0; i < BE_CITIZENS; i++) if (fits(g, i) > (best < 0 ? 24 : fits(g, best))) best = i;
    for (int k = 0; k < 3; k++) {
        be_heir_t *h = &H->heir[k];
        if (k == 2 && best >= 0) {                   // the third is somebody whom the people know
            const be_citizen_t *c = &g->cit[best];
            memcpy(h->name, c->first, sizeof(h->name));
            h->age = c->age; h->from = (uint8_t)(best + 1); h->gift = of_role[c->role % BE_R_COUNT];
        } else {
            for (int t = 0; t < 20; t++) {
                snprintf(h->name, sizeof(h->name), "%s", random_name(g));
                bool same = !strcmp(h->name, g->nation[0].leader);
                for (int j = 0; j < k; j++) same |= !strcmp(h->name, H->heir[j].name);
                if (!same) break;
            }
            h->age = (uint8_t)(first ? g->nation[0].leader_age : 19 + rnd(g, 22));
            h->gift = (uint8_t)(1 + rnd(g, BE_TRAITS - 1));
            if (k == 0 && !first && H->raised) h->gift = H->raised == 1 ? G_SCI : G_ARMY;       // what the council was told years ago
        }
        for (int t = 0; t < 30 && k != 2; t++) {
            bool same = false;
            for (int j = 0; j < k; j++) same |= h->gift == H->heir[j].gift;
            if (!same) break;
            h->gift = (uint8_t)(1 + rnd(g, BE_TRAITS - 1));
        }
        static const uint8_t against[BE_TRAITS] = { 0, F_FEASTS, F_GOLD, F_BOOKS, F_ARMY, F_PROUD, F_TEMPER, 0, F_OMENS };      // not a gift and its opposite in one head
        do h->flaw = (uint8_t)(1 + rnd(g, BE_TRAITS - 1)); while (h->flaw == against[h->gift] || (k && h->flaw == H->heir[0].flaw) || (k == 2 && h->flaw == H->heir[1].flaw));
    }
    H->raised = 0;
}
static void crown(be_game_t *g, int k, const char **msg)
{
    be_ext7_t *H = &g->ext7;
    be_heir_t *h = &H->heir[clampi(k, 0, 2)];
    be_nation_t *P = &g->nation[0];
    static char say[48];
    if (!H->crowning) return;
    if (H->crowning > 1) {                           // not at the beginning of the world
        snprintf(H->last, sizeof(H->last), "%s", P->leader);
        H->last_from = H->since_year; H->last_to = g->year;
        deed(g, BE_DE_RULER, H->crowning == 3, 0, P->leader);
        if (H->reigns < 250) H->reigns++;
        if (h->from && fits(g, h->from - 1)) {       // a new house: they move into the palace
            be_citizen_t *c = &g->cit[h->from - 1];
            snprintf(H->house, sizeof(H->house), "%s", g->fam[c->family].name);
            g->fam[c->family].wealth = (int16_t)clampi(g->fam[c->family].wealth + 150, -50, 2000);
            add_mood(&g->city[c->city], 10);
            c->used = 0;
        }
        snprintf(P->leader, sizeof(P->leader), "%s", h->name);
        P->leader_age = h->age;
        be_log(g, BE_LOG_FAMILY, "%s of the %s family wears the crown", h->name, H->house);
        snprintf(say, sizeof(say), "Long live %s!", h->name);
    } else snprintf(say, sizeof(say), "The crown is yours, %s", P->leader);
    H->gift = h->gift; H->flaw = h->flaw;
    H->since_year = g->year;
    H->crowning = 0;
    static const uint8_t face[BE_TRAITS] = { 1, 1, 1, 2, 0, 1, 1, 2, 0 };
    P->leader_trait = face[H->gift % BE_TRAITS];
    *msg = say;
}
bool be_can_step_down(const be_game_t *g) { return g->nation[0].leader_age >= 45 && !g->ext7.crowning && g->year >= g->ext7.since_year + 10; }
bool be_act_step_down(be_game_t *g, const char **msg)
{
    if (!be_can_step_down(g)) { *msg = "Not yet"; return false; }
    g->ext7.crowning = 3;
    heirs_new(g, false);
    *msg = "The bells ring";
    if (g->decision == BE_D_NONE) { g->decision = BE_D_THRONE; g->d_a = 3; }
    return true;
}
static void ruler_dies(be_game_t *g)
{
    be_nation_t *P = &g->nation[0];
    g->ext7.crowning = 2;
    heirs_new(g, false);
    be_log(g, BE_LOG_FAMILY, "%s dies, aged %d", P->leader, P->leader_age);
    realm_mood(g, -3);
    if (g->ext5.diff == BE_DIFF_HARD) for (int n = 1; n < BE_NATIONS; n++) if (g->nation[n].alive) rel_add(g, n, 0, -8);     // they try the new one
}

/* ------------------------------------------------------------------ */
/* promises: one every ten years                                       */
/* ------------------------------------------------------------------ */
enum { V_NONE = 0, V_PEOPLE, V_CITY, V_SCI, V_WORK, V_FRIEND, V_PEACE, V_HAPPY, V_ARMY, V_TRIPS, V_SETTLE, V_TRADE, V_GOLD, V_COUNT };
#define VOW_MONTHS 120
static const struct { const char *say, *unit; } k_vow[V_COUNT] = {
    { "", "" }, { "A quarter more people", "people" }, { "One more city", "cities" }, { "Three new sciences", "sciences known" }, { "One more great work", "great works" }, { "One more true friend", "rivals like us (40 or more)" },
    { "Eight years without war", "months of peace" }, { "No unhappy city", "mood of the unhappiest city" }, { "An army that nobody can match", "% of the strongest rival" }, { "Three more journeys", "journeys" },
    { "More people in the colonies", "colonists" }, { "Gold from trade", "gold from trade" }, { "A full treasury", "gold" } };
static int32_t vow_value(const be_game_t *g, int k)
{
    int32_t v = 0, best = 1;
    switch (k) {
    case V_PEOPLE: return be_nation_pop(g, 0);
    case V_CITY: return be_nation_cities(g, 0);
    case V_SCI: return __builtin_popcount(g->techs);
    case V_WORK: for (int w = 0; w < BE_W_COUNT; w++) v += be_has_wonder(g, 0, w); return v;
    case V_FRIEND: for (int n = 1; n < BE_NATIONS; n++) v += g->nation[n].alive && g->nation[n].rel[0] >= 40; return v;
    case V_PEACE: return g->ext7.peace;
    case V_HAPPY: v = 100; for (int i = 0; i < BE_CITIES; i++) if (g->city[i].used && g->city[i].owner == BE_PLAYER && g->city[i].happy < v) v = g->city[i].happy; return v;
    case V_ARMY: for (int n = 1; n < BE_NATIONS; n++) if (g->nation[n].alive && be_military_strength(g, n) > best) best = be_military_strength(g, n); return be_military_strength(g, 0) * 100 / best;
    case V_TRIPS: return g->ext6.done_n;
    case V_SETTLE: for (int i = 0; i < BE_CITIES; i++) if (g->city[i].used && g->city[i].owner == BE_PLAYER && g->city[i].site != BE_SITE_EARTH) v += g->city[i].pop; return v;
    case V_TRADE: return (int32_t)g->ext4.trade;
    case V_GOLD: return g->nation[0].gold;
    default: return 0;
    }
}
// what it takes to keep this promise from now on, or 0 if it makes no sense now
static int32_t vow_goal(const be_game_t *g, int k)
{
    int32_t v = vow_value(g, k), alive = be_rivals_alive(g), pacts = __builtin_popcount(g->nation[0].pact);
    switch (k) {
    case V_PEOPLE: return v > 500 ? v + v / 4 : 0;
    case V_CITY: return v < 12 ? v + 1 : 0;
    case V_SCI: return v + 3 <= BE_T_COUNT ? v + 3 : 0;
    case V_WORK: { int free = 0; for (int w = 0; w < BE_W_COUNT; w++) free += !g->ext2.wonder_city[w] && be_has_tech(g, be_wonder_tech(w)); return free ? v + 1 : 0; }
    case V_FRIEND: return v < alive ? v + 1 : 0;
    case V_PEACE: return g->nation[0].war || !alive ? 0 : 96;
    case V_HAPPY: return v < 60 ? 70 : 0;
    case V_ARMY: return alive && v < 90 ? 120 : 0;
    case V_TRIPS: return v < 240 && (g->ext6.place[0].kind || g->ext6.place[1].kind || g->ext6.place[2].kind) ? v + 3 : 0;
    case V_SETTLE: return v > 0 ? v + 20 : 0;
    case V_TRADE: return pacts ? v + 700 * pacts : 0;
    case V_GOLD: return clampi(v * 2, 900, 6000) > v ? clampi(v * 2, 900, 6000) : 0;
    default: return 0;
    }
}
const char *be_vow_name(const be_game_t *g) { return k_vow[g->ext7.vow % V_COUNT].say; }
int be_vow_pct(const be_game_t *g, char *buf, size_t n)
{
    const be_ext7_t *H = &g->ext7;
    if (n) buf[0] = 0;
    if (!H->vow) return 0;
    int32_t v = vow_value(g, H->vow), from = H->vow == V_HAPPY || H->vow == V_ARMY || H->vow == V_GOLD ? 0 : H->vow_from;
    if (n) snprintf(buf, n, "%ld of %ld %s", (long)v, (long)H->vow_goal, k_vow[H->vow].unit);
    return H->vow_goal > from ? clampi((int)((int64_t)(v - from) * 100 / (H->vow_goal - from)), 0, 100) : 100;
}
int be_vow_months(const be_game_t *g) { return g->ext7.vow && g->ext7.vow_end > g->months ? (int)(g->ext7.vow_end - g->months) : 0; }
static bool vow_ask(be_game_t *g)
{
    be_ext7_t *H = &g->ext7;
    int list[V_COUNT], n = 0;
    for (int k = 1; k < V_COUNT; k++) if (k != H->vow_last && vow_goal(g, k)) list[n++] = k;
    if (n < 3) return false;
    for (int i = 0; i < 3; i++) { int j = i + rnd(g, n - i), t = list[i]; list[i] = list[j]; list[j] = t; H->offer[i] = (uint8_t)list[i]; }
    g->decision = BE_D_VOW; g->d_a = 0;
    return true;
}
static void vow_step(be_game_t *g)
{
    be_ext7_t *H = &g->ext7;
    if (g->nation[0].war) H->peace = 0; else if (H->peace < 60000) H->peace++;
    if (H->vow) {
        bool kept = vow_value(g, H->vow) >= H->vow_goal;
        if (kept || g->months >= H->vow_end) { g->decision = BE_D_VOW_END; g->d_a = kept; g->d_b = H->vow; }
        return;
    }
    if (!H->vow_due) { H->vow_due = (uint16_t)(g->months + 60 + rnd(g, 24)); return; }
    if (g->months >= H->vow_due && !quiet(g) && be_nation_cities(g, 0) > 0 && !vow_ask(g)) H->vow_due = (uint16_t)(g->months + 12);
}

/* ------------------------------------------------------------------ */
/* the sleeping mountain and falling stars                             */
/* ------------------------------------------------------------------ */
static int volcano_city(const be_game_t *g)          // our city closest to it, or -1
{
    int best = -1, bd = 30;
    for (int i = 0; i < BE_CITIES; i++) {
        const be_city_t *c = &g->city[i];
        int dx = c->x - g->ext7.vx, dy = c->y - g->ext7.vy, d = dx * dx + dy * dy;
        if (c->used && c->owner == BE_PLAYER && c->site == BE_SITE_EARTH && d < bd) { bd = d; best = i; }
    }
    return best;
}
static void erupt(be_game_t *g)
{
    be_ext7_t *H = &g->ext7;
    for (int t = 0; t < 4; t++) { int x = H->vx + rnd(g, 5) - 2, y = H->vy + rnd(g, 5) - 2; if (x >= 0 && y >= 0 && x < BE_MAP_W && y < BE_MAP_H && be_terrain(g, x, y) >= BE_TER_PLAIN && !city_on(g, x, y)) scar(g, BE_SC_BURNT, x, y); }
    for (int i = 0; i < BE_CITIES; i++) {
        be_city_t *c = &g->city[i];
        int dx = c->x - H->vx, dy = c->y - H->vy;
        if (!c->used || c->site != BE_SITE_EARTH || dx * dx + dy * dy >= 30) continue;
        bool safe = c->owner == BE_PLAYER && H->warned;
        int lost = c->pop * (safe ? 3 : 30) / 100;
        c->pop -= lost; g->died += (uint32_t)lost;
        add_mood(c, safe ? -8 : -25); add_health(c, safe ? -5 : -20);
        for (int b = 0; b < BE_B_COUNT; b++) if (c->lvl[b] > 1 && rnd(g, 3) == 0) c->lvl[b]--;
        g->ext.burn[i] = 8;
        be_log(g, BE_LOG_BAD, "The mountain burst over %s: %d dead", c->name, lost);
    }
}
static void world_step(be_game_t *g)
{
    be_ext7_t *H = &g->ext7;
    if (be_twist(g, BE_TW_STARS) && g->months % 5 == 0 && rnd(g, 14) == 0) {
        int x = rnd(g, BE_MAP_W), y = rnd(g, BE_MAP_H);
        if (be_terrain(g, x, y) >= BE_TER_PLAIN) {
            int hit = -1;
            for (int i = 0; i < BE_CITIES; i++) if (g->city[i].used && g->city[i].site == BE_SITE_EARTH && p2(g->city[i].x - x) + p2(g->city[i].y - y) < 3) hit = i;
            if (hit >= 0) {
                be_city_t *c = &g->city[hit];
                int lost = c->pop / 25; c->pop -= lost; g->died += (uint32_t)lost; add_mood(c, -6); g->ext.burn[hit] = 6;
                be_log(g, BE_LOG_BAD, "A star falls on %s: %d dead", c->name, lost);
            } else be_log(g, BE_LOG_GOOD, "A star falls from the sky. We find metal in it");
            if (!city_on(g, x, y)) scar(g, BE_SC_CRATER, x, y);
            g->nation[0].metal += 90;
        }
    }
    if (g->month == 0) for (int i = 0; i < BE_SCARS; i++) if (H->scar[i].kind == BE_SC_BURNT && (g->year > H->scar[i].year + 25 || be_terrain(g, H->scar[i].x, H->scar[i].y) < BE_TER_PLAIN)) H->scar[i].kind = 0;       // the trees grow again
    if (be_twist(g, BE_TW_VOLCANO) && g->months >= H->volcano_due) {
        int ci = volcano_city(g);
        if (ci < 0) { if (H->smoke) erupt(g); H->smoke = H->warned = 0; H->volcano_due = (uint16_t)(g->months + 300); return; }
        if (g->decision != BE_D_NONE) return;
        if (H->smoke) erupt(g);
        g->decision = BE_D_VOLCANO; g->d_a = (uint8_t)ci; g->d_b = H->smoke;
    }
}

/* ------------------------------------------------------------------ */
/* tales that remember                                                 */
/* ------------------------------------------------------------------ */
// In the texts: @ one of our people, # their city, & a rival nation, ^ its ruler, ~ our ruler, < the one before, * a name from the past, $ the year of a deed
enum { N_ANY = 0, N_DEED, N_WHO, N_RIVAL, N_RULER, N_WORLD };                                                            // what the tale needs ..
enum { W_EXPLORER = 0, W_SCARRED, W_BORN, W_OLD, W_CHILD, W_MASTER, W_SOLDIER, W_SCHOLAR, W_TITLE, W_MERCHANT, W_GENERAL };          // .. of a person
enum { R_FRIEND = 0, R_FOE, R_WED, R_VASSAL, R_UNDYING, R_ANY, R_BROTHERS };                                              // .. of a rival
enum { U_OLD = 0, U_YOUNG, U_LINE, U_GIFT = 16, U_FLAW = 32 };                                                           // .. of the ruler
enum { O_RICH = 0, O_POOR, O_BIG, O_WORK, O_WINTER, O_COLONY, O_LATE, O_SMALL, O_TWIST = 32 };                            // .. of the realm
enum { X_NONE = 0, X_DIE, X_SKILL, X_FRIEND, X_ANGRY, X_WAR, X_PEACE, X_YOUNG, X_HEAL, X_PLACE, X_WED, X_LEAVE, X_BAND, X_TRAITOR, X_HEIR, X_HOME };  // what follows, besides the numbers
typedef struct { uint8_t need, val, pic, x[2]; be_tale_ch_t c; } mem_t;
#define P(...) { __VA_ARGS__ }
static const mem_t k_mem[] = {
    // deeds
    { N_DEED, BE_DE_TOOK, BE_MP_GATE, { 0, 0 }, { "In $ our soldiers marched into *. A girl who saw it is its mayor now. She asks for a day of mourning.", { "Mourn with them", "It is long ago" }, { P(0, 0, 0, 0, 0, 14, 25, 0), P(0, 0, 0, 0, 0, -12, 0, 0) } } },
    { N_DEED, BE_DE_TOOK, BE_MP_BOOK, { 0, X_ANGRY }, { "Under the floor of a school in * lie the old maps. They still show the border of the &.", { "Hang them on the wall", "Burn them" }, { P(0, 80, 0, 0, 0, 8, 10, 0), P(0, 0, 0, 0, 0, -8, 0, 0) } } },
    { N_DEED, BE_DE_LOST, BE_MP_LETTER, { 0, 0 }, { "A letter from *, which we lost in $: \"We still count in your money. We still light a candle in your window.\"", { "Read it aloud in every square", "Keep it in a drawer" }, { P(0, 0, 0, 0, 6, 6, 0, 0), P(0, 0, 0, 0, 0, 0, 15, 0) } } },
    { N_DEED, BE_DE_LOST, BE_MP_SPY, { X_ANGRY, 0 }, { "Old friends in * offer to open a gate at night. It has been in the hands of the & since $.", { "Send them gold (-80 gold)", "Too dangerous for them" }, { P(-80, 0, 0, 0, 8, 0, 20, 0), P(0, 0, 0, 0, 0, 3, 0, 0) } } },
    { N_DEED, BE_DE_KEPT, BE_MP_CROWD, { 0, 0 }, { "Children sing about the promise that was kept in $. They have added a verse in which the ruler can fly.", { "Sing along", "Correct the verse" }, { P(0, 0, 0, 0, 0, 10, 15, 0), P(0, 60, 0, 0, 0, -2, 0, 0) } } },
    { N_DEED, BE_DE_BROKEN, BE_MP_CROWD, { 0, 0 }, { "Somebody has painted the promise of $ on the palace wall, in letters as tall as a man. It was never kept.", { "Keep it now (-120 gold)", "Paint it over" }, { P(-120, 0, 0, 0, 0, 12, 30, 0), P(0, 0, 0, 0, 0, -6, -10, 0) } } },
    { N_DEED, BE_DE_RULER, BE_MP_STATUE, { 0, 0 }, { "The people want a statue of *, who ruled until $. The sculptor asks if it should look like them, or better.", { "Better (-70 gold)", "No statue" }, { P(-70, 0, 0, 0, 0, 6, 35, 0), P(0, 0, 0, 0, 0, -4, 0, 0) } } },
    { N_DEED, BE_DE_RULER, BE_MP_BOOK, { 0, 0 }, { "Behind a stove they find the diary of old *. Half of it is about the council, and none of it is polite.", { "Print it (+90 gold)", "Lock it away" }, { P(90, 0, 0, 0, 0, 5, -10, 0), P(0, 0, 0, 0, 0, 0, 15, 0) } } },
    { N_DEED, BE_DE_HERO, BE_MP_LIGHT, { X_PLACE, 0 }, { "* never came home from the journey of $. Now a fisherman has found a boot, with a map sewn into it.", { "Follow the map", "Bury the boot with honour" }, { P(0, 90, 0, 0, 0, 0, 5, 0), P(0, 0, 0, 0, 0, 7, 15, 0) } } },
    { N_DEED, BE_DE_HERO, BE_MP_CHILD, { 0, 0 }, { "The child of *, lost in $, stands before you with a packed bag. \"I will go and look,\" says the child. \"I am nine.\"", { "Send them to the academy (-40 gold)", "Take them for a walk" }, { P(-40, 60, 0, 0, 0, 8, 10, 0), P(0, 0, 0, 0, 0, 5, 0, 0) } } },
    { N_DEED, BE_DE_WAR, BE_MP_RUIN, { X_FRIEND, 0 }, { "Soldiers of the war against the & in $ want to meet the ones they fought. They have grown old on both sides.", { "Pay for the meeting (-50 gold)", "Let the dead rest" }, { P(-50, 0, 0, 0, 0, 5, 20, 0), P(0, 0, 0, 0, 3, 0, 0, 0) } } },
    { N_DEED, BE_DE_WAR, BE_MP_SWORDS, { 0, 0 }, { "A plough hits iron: a whole wagon of swords from the war of $. The smiths would like to have them.", { "Make ploughs", "Sharpen them" }, { P(0, 0, 220, 0, 0, 4, 0, 4), P(0, 0, 0, 0, 7, 0, 0, -4) } } },
    { N_DEED, BE_DE_BUILT, BE_MP_CRANE, { 0, 0 }, { "The great work of $ has a crack from top to bottom. The builder's daughter says that she can mend it.", { "Let her try (-90 gold)", "Put a fence around it" }, { P(-90, 60, 0, 0, 0, 6, 40, 0), P(0, 0, 0, 0, 0, -3, -20, 0) } } },
    { N_DEED, BE_DE_FALL, BE_MP_MASK, { 0, 0 }, { "An old woman sells soup in #. She was a princess of the &, before they fell in $. The soup is excellent.", { "Offer her a house (-40 gold)", "Order another bowl" }, { P(-40, 0, 0, 0, 0, 5, 25, 3), P(0, 0, 40, 0, 0, 4, 0, 0) } } },
    { N_DEED, BE_DE_RUIN, BE_MP_RUIN, { X_PLACE, 0 }, { "Grass grows in the streets of *, but at night somebody lights the lamps there.", { "Go and see", "Leave them their lamps" }, { P(0, 100, 0, 0, 0, 0, 10, 0), P(0, 0, 0, 0, 0, 5, 0, 0) } } },
    // people
    { N_WHO, W_EXPLORER, BE_MP_BOOK, { X_SKILL, 0 }, { "@ has written a book about the journey. It is long. The part with the wolves is said to be good.", { "Print a thousand (-60 gold)", "Ask for a shorter one" }, { P(-60, 140, 0, 0, 0, 6, 15, 0), P(0, 50, 0, 0, 0, -2, 0, 0) } } },
    { N_WHO, W_EXPLORER, BE_MP_CROWD, { 0, X_SKILL }, { "Since the journey people bow to @ in the streets of #. They bow lower than they do to you.", { "Bow too", "Give them work far away" }, { P(0, 0, 0, 0, 0, 12, 20, 0), P(0, 0, 0, 0, 5, -10, 0, 0) } } },
    { N_WHO, W_SCARRED, BE_MP_TENT, { X_HEAL, 0 }, { "@ still walks with a stick, and opens a house in # for all who came back hurt.", { "Pay for the roof (-70 gold)", "Send a kind letter" }, { P(-70, 0, 0, 0, 3, 12, 20, 0), P(0, 0, 0, 0, 0, 2, 0, 0) } } },
    { N_WHO, W_BORN, BE_MP_CHILD, { 0, 0 }, { "@ was born in the colonies and has never felt rain. They write to ask what it is like.", { "Invite them home (-60 gold)", "Send a bottle of it" }, { P(-60, 0, 0, 0, 0, 10, 15, 0), P(0, 40, 0, 0, 0, 8, 0, 0) } } },
    { N_WHO, W_OLD, BE_MP_TREE, { X_DIE, X_SKILL }, { "@, the oldest in #, wants to plant one more tree and then rest. \"Come and hold the spade,\" says the note.", { "Hold the spade", "Ask them to teach instead" }, { P(0, 0, 0, 0, 0, 15, 20, 0), P(0, 90, 0, 0, 0, 0, 0, 0) } } },
    { N_WHO, W_CHILD, BE_MP_CHILD, { X_SKILL, 0 }, { "Little @ from # has a question for the ruler: \"Who told you that you are the ruler?\"", { "Answer honestly", "Give them a sweet" }, { P(0, 70, 0, 0, 0, 7, 10, 0), P(0, 0, 0, 0, 0, 3, 0, 0) } } },
    { N_WHO, W_MASTER, BE_MP_GEARS, { X_NONE, X_LEAVE }, { "The & offer @ three times the pay, a house and a garden. @ has not said no.", { "Pay the same (-110 gold)", "Wish them luck" }, { P(-110, 120, 0, 0, 0, 5, 0, 0), P(0, 0, 0, 0, 0, -3, 0, 6) } } },
    { N_WHO, W_MASTER, BE_MP_BOOK, { X_SKILL, 0 }, { "@ has found a mistake in the great calendar. By rights, today is Thursday.", { "Change the calendar", "Keep it Wednesday" }, { P(0, 150, 0, 0, 0, -5, 0, 0), P(0, 0, 0, 0, 0, 4, 0, 0) } } },
    { N_WHO, W_SOLDIER, BE_MP_SWORDS, { X_NONE, X_LEAVE }, { "@ has refused an order, and it was a bad order. The officers want a trial.", { "Try the officer", "Try the soldier" }, { P(0, 0, 0, 0, -4, 9, 15, 0), P(0, 0, 0, 0, 5, -9, 0, 0) } } },
    { N_WHO, W_SCHOLAR, BE_MP_LIGHT, { X_SKILL, 0 }, { "@ asks for a tower, a big glass and ten quiet years. \"I think that somebody out there is answering.\"", { "Build the tower (-130 gold)", "Give them one year" }, { P(-130, 380, 0, 0, 0, 0, 20, 0), P(0, 60, 0, 0, 0, 0, 0, 0) } } },
    { N_WHO, W_TITLE, BE_MP_LETTER, { X_NONE, X_ANGRY }, { "A box of letters: @, who holds high office, has been writing to ^ of the & for years. They are love letters.", { "Give them back unread", "Read them all" }, { P(0, 0, 0, 0, 0, 8, 10, 5), P(0, 130, 0, 0, 0, -6, 0, 0) } } },
    { N_WHO, W_MERCHANT, BE_MP_CARAVAN, { X_SKILL, 0 }, { "@ wants to sell ice to people who live in the snow. The plan is forty pages long.", { "Invest (-100 gold)", "Close the folder" }, { P(-100, 0, 0, 90, 0, 3, 15, 5), P(20, 0, 0, 0, 0, 0, 0, 0) } } },
    // rivals
    { N_RIVAL, R_FRIEND, BE_MP_TABLE, { X_FRIEND, X_NONE }, { "^ of the & comes to visit, with two hundred guests and one very large dog.", { "Feed them all (-150 food)", "Feed the dog" }, { P(0, 0, -150, 0, 0, 5, 20, 0), P(0, 0, -20, 0, 0, 3, 0, -2) } } },
    { N_RIVAL, R_FRIEND, BE_MP_CHILD, { X_FRIEND, 0 }, { "^ of the & asks if their children may go to school in #. \"Ours only teach riding,\" says the letter.", { "Open the doors", "Charge for it (+120 gold)" }, { P(0, 60, 0, 0, 0, 3, 15, 0), P(120, 0, 0, 0, 0, 0, 0, -3) } } },
    { N_RIVAL, R_FOE, BE_MP_SPY, { X_NONE, X_ANGRY }, { "A song from the & makes fun of ~. The worst of it is that people in # whistle it too.", { "Whistle it as well", "Forbid the song" }, { P(0, 0, 0, 0, 0, 10, 10, 0), P(0, 0, 0, 0, 0, -10, 0, 0) } } },
    { N_RIVAL, R_FOE, BE_MP_GATE, { X_FRIEND, X_ANGRY }, { "At night somebody moves the border stones of the &, one step a week. They are now in a farmer's kitchen.", { "Measure again, together", "Move them back, and one more" }, { P(0, 30, 0, 0, 0, 0, 10, 0), P(0, 0, 60, 0, 4, 4, 0, 0) } } },
    { N_RIVAL, R_FOE, BE_MP_DOVE, { X_FRIEND, 0 }, { "Snow has cut off a whole army of the &. They would freeze. ^ would never ask us for help.", { "Send blankets (-60 gold)", "Look the other way" }, { P(-60, 0, 0, 0, 0, 6, 40, 4), P(0, 0, 0, 0, 0, -4, -10, 0) } } },
    { N_RIVAL, R_WED, BE_MP_RINGS, { X_FRIEND, X_ANGRY }, { "The two houses have a grandchild. The & want to name it after ^, we after ~. It is three weeks old and has no name.", { "Their name", "Our name" }, { P(0, 0, 0, 0, 0, 0, 15, 0), P(0, 0, 0, 0, 0, 6, 10, 0) } } },
    { N_RIVAL, R_VASSAL, BE_MP_CROWN, { X_FRIEND, X_NONE }, { "Every year ^ of the & kneels before you. This year the knees no longer bend. ^ has grown old.", { "Bring a chair", "Wait" }, { P(0, 0, 0, 0, 0, 6, 25, 5), P(0, 0, 0, 0, 0, -6, -10, -6) } } },
    { N_RIVAL, R_UNDYING, BE_MP_CROWN, { X_YOUNG, X_NONE }, { "^ of the &, who cannot die, offers ~ a small green bottle. \"One sip is twenty years. I would like some company.\"", { "Drink", "Pour it into the river" }, { P(0, 0, 0, 0, 0, -8, 0, 5), P(0, 0, 0, 0, 0, 10, 20, 0) } } },
    { N_RIVAL, R_UNDYING, BE_MP_BOOK, { X_NONE, X_FRIEND }, { "^ of the & remembers the first winter of the world, and is tired of it. \"Ask me something,\" says the message.", { "Ask how it all began", "Ask how they are" }, { P(0, 300, 0, 0, 0, 0, 0, 0), P(0, 0, 0, 0, 0, 3, 20, 0) } } },
    { N_RIVAL, R_BROTHERS, BE_MP_TABLE, { X_ANGRY, X_FRIEND }, { "The three brothers have not spoken since a dinner. ^ of the & writes to us: it was about a chair.", { "Send them one more chair", "Offer our table (-60 gold)" }, { P(0, 0, 0, 0, 0, 4, 0, -4), P(-60, 0, 0, 0, 0, 0, 25, 8) } } },
    { N_RIVAL, R_ANY, BE_MP_CARAVAN, { X_FRIEND, 0 }, { "A ship of the & has lost its way and lies on our beach, full of oranges.", { "Help it back out", "Have oranges" }, { P(0, 0, 0, 0, 0, 0, 10, 0), P(0, 0, 160, 0, 0, 6, 0, -4) } } },
    // the ruler
    { N_RULER, U_OLD, BE_MP_THRONE, { X_NONE, X_YOUNG }, { "~ falls asleep in the council. Nobody dares to wake them. Outside, three hundred people wait for an answer.", { "Let the council answer", "Take a year by the sea (-80 gold)" }, { P(0, 0, 0, 0, 0, 5, -10, 0), P(-80, 0, 0, 0, 0, -3, 0, 0) } } },
    { N_RULER, U_YOUNG, BE_MP_THRONE, { 0, 0 }, { "The old ministers of < explain to ~, slowly, how things are done here.", { "Listen to them", "Send them home" }, { P(0, 120, 0, 0, 0, -3, 0, 0), P(0, 0, 0, 0, 0, 8, 5, 0) } } },
    { N_RULER, U_LINE, BE_MP_STATUE, { 0, 0 }, { "~ dreams of <, who stands at the window and says: \"You moved my chair.\"", { "Put the chair back", "Leave it where it is" }, { P(0, 0, 0, 0, 0, 5, 10, 0), P(0, 0, 0, 0, 3, 0, 5, 0) } } },
    { N_RULER, U_GIFT + G_FOOD, BE_MP_WHEAT, { 0, 0 }, { "~ has grown a pumpkin that does not fit through the palace door.", { "Soup for the whole city", "Sell the seeds (+110 gold)" }, { P(0, 0, 250, 0, 0, 8, 0, 0), P(110, 0, 0, 0, 0, 0, 5, 0) } } },
    { N_RULER, U_GIFT + G_SCI, BE_MP_GEARS, { 0, 0 }, { "~ has built something in the cellar. It hums. The guards would like to know if it should.", { "Open the cellar to scholars", "Say that it is a clock" }, { P(0, 260, 0, 0, 0, -3, 0, 0), P(0, 90, 0, 0, 0, 4, 0, 0) } } },
    { N_RULER, U_GIFT + G_ARMY, BE_MP_SWORDS, { 0, 0 }, { "The soldiers carry ~ on their shoulders through #, and do not want to put them down.", { "Double their bread (-120 food)", "Climb down, politely" }, { P(0, 0, -120, 0, 10, 0, 10, 0), P(0, 0, 0, 0, 3, 3, 0, 0) } } },
    { N_RULER, U_FLAW + F_GOLD, BE_MP_GOLD, { X_NONE, X_HEAL }, { "~ has bought a golden bath. The treasurer has read the bill twice, and has gone for a walk.", { "Keep it (-100 gold)", "Send it back and learn" }, { P(-100, 0, 0, 0, 0, -4, 15, 0), P(0, 0, 0, 0, 0, 6, 0, 0) } } },
    { N_RULER, U_FLAW + F_TEMPER, BE_MP_TABLE, { X_ANGRY, X_HEAL }, { "At dinner ~ threw a plate at the envoy of the &. It was a full one.", { "The plate missed, after all", "Say sorry (-90 gold)" }, { P(0, 0, 0, 0, 0, 3, 0, 0), P(-90, 0, 0, 0, 0, 3, 5, 4) } } },
    { N_RULER, U_FLAW + F_BOOKS, BE_MP_BOOK, { X_NONE, X_HEAL }, { "~ has used the only copy of a famous book to level a table. The scholars stand in the yard, in silence.", { "It is a good table", "Read it with them (-60 gold)" }, { P(0, -80, 0, 0, 0, 0, 0, 0), P(-60, 80, 0, 0, 0, 5, 0, 0) } } },
    { N_RULER, U_FLAW + F_SICK, BE_MP_TENT, { X_HEAL, X_NONE }, { "A travelling doctor promises to heal ~ with a strong tea and a week without the council.", { "Try it (-120 gold)", "Trust our own doctors" }, { P(-120, 0, 0, 0, 0, 0, 0, 0), P(0, 30, 0, 0, 0, 0, 0, 0) } } },
    { N_RULER, U_FLAW + F_PROUD, BE_MP_STATUE, { X_NONE, X_HEAL }, { "~ wants to rename # after ~. The people of # have other ideas, and some of them are rude.", { "Rename it for one year", "Laugh about it" }, { P(0, 0, 0, 0, 0, -12, 30, 0), P(0, 0, 0, 0, 0, 10, 0, 0) } } },
    { N_RULER, U_FLAW + F_OMENS, BE_MP_LIGHT, { X_NONE, X_HEAL }, { "Two black birds sat on the palace roof this morning. ~ will not leave the bed.", { "Ask the star reader (-50 gold)", "They are pigeons" }, { P(-50, 0, 0, 0, 0, 0, 5, 0), P(0, 40, 0, 0, 0, 4, 0, 0) } } },
    // the realm
    { N_WORLD, O_RICH, BE_MP_GOLD, { 0, 0 }, { "The treasury is so full that the door no longer shuts. A guard has slept on the coins and now has a cold.", { "Give a coin to each child (-200 gold)", "Buy a stronger door" }, { P(-200, 0, 0, 0, 0, 14, 30, 0), P(-20, 0, 0, 0, 0, -3, 0, 0) } } },
    { N_WORLD, O_POOR, BE_MP_GOLD, { 0, 0 }, { "The treasurer turns the last chest upside down. A moth flies out, and the council watches it go.", { "Sell the palace carpets (+120 gold)", "Borrow from the people (+200 gold)" }, { P(120, 0, 0, 0, 0, 2, -15, 0), P(200, 0, 0, 0, 0, -9, 0, 0) } } },
    { N_WORLD, O_BIG, BE_MP_LETTER, { 0, 0 }, { "The realm is so big now that a letter takes a month to cross it. In # they still celebrate last year's feast.", { "Pay for fast riders (-80 gold)", "Let them celebrate" }, { P(-80, 40, 0, 0, 3, 5, 10, 0), P(0, 0, 0, 0, 0, 6, 0, 0) } } },
    { N_WORLD, O_SMALL, BE_MP_TREE, { 0, 0 }, { "In a small realm everybody knows everybody. Someone from # leaves a cake at the palace gate, without a name.", { "Find out who it was", "Eat it" }, { P(0, 0, 0, 0, 0, 9, 10, 0), P(0, 0, 30, 0, 0, 5, 0, 0) } } },
    { N_WORLD, O_WORK, BE_MP_CRANE, { 0, 0 }, { "Travellers scratch their names into our great works. One of the names is ^, and it is misspelled.", { "Sell better chisels (+100 gold)", "Polish the stone (-50 gold)" }, { P(100, 0, 0, 0, 0, 0, -15, 0), P(-50, 0, 0, 0, 0, 0, 40, 0) } } },
    { N_WORLD, O_WINTER, BE_MP_DOVE, { 0, 0 }, { "In the long winter the wolves come into the streets of #. They do not bite. They are cold too.", { "Leave them the barns (-80 food)", "Drive them out" }, { P(0, 0, -80, 0, 0, 9, 15, 0), P(0, 0, 0, 0, 3, -2, 0, 0) } } },
    { N_WORLD, O_COLONY, BE_MP_LIGHT, { 0, 0 }, { "Once a month the colony sends news. This time it is only a drawing: our whole world, as small as a pea.", { "Hang it in every school (-30 gold)", "Keep it by the bed" }, { P(-30, 120, 0, 0, 0, 6, 15, 0), P(0, 0, 0, 0, 0, 3, 10, 0) } } },
    { N_WORLD, O_LATE, BE_MP_BOOK, { 0, 0 }, { "The chronicle of the realm fills forty volumes. The writer asks if anything will ever just stay as it is.", { "Hire a second writer (-60 gold)", "Ask for the short version" }, { P(-60, 100, 0, 0, 0, 0, 30, 0), P(0, 50, 0, 0, 0, 3, 0, 0) } } },
    { N_WORLD, O_LATE, BE_MP_RUIN, { X_PLACE, 0 }, { "Workers in # dig a well and find a street, twelve steps down. There are shoes in front of the doors.", { "Dig on (-70 gold)", "Close it again" }, { P(-70, 200, 0, 0, 0, 0, 20, 0), P(0, 0, 0, 0, 0, 3, 0, 0) } } },
    { N_WORLD, O_LATE, BE_MP_SPY, { X_BAND, 0 }, { "Someone takes from the rich of # and leaves it at the doors of the poor. The rich have written a very long letter.", { "Look for them, slowly", "Set a trap" }, { P(-40, 0, 0, 0, 0, 13, 0, 0), P(60, 0, 0, 0, 0, -9, 0, 0) } } },
    { N_WORLD, O_TWIST + BE_TW_MOONS, BE_MP_MOONS, { 0, 0 }, { "Tonight one moon will cover the other. In # they say that a wish made in that minute must come true.", { "Wish for a good harvest", "Watch it with a glass" }, { P(0, 0, 250, 0, 0, 5, 0, 0), P(0, 160, 0, 0, 0, 0, 5, 0) } } },
    { N_WORLD, O_TWIST + BE_TW_ORE, BE_MP_GEARS, { 0, 0 }, { "Metal is so rare that # has built a bridge of glass. It holds. Nobody knows why.", { "Study it", "Cross it first" }, { P(0, 180, 0, 0, 0, 0, 0, 0), P(0, 0, 0, 0, 0, 8, 20, 0) } } },
    { N_WORLD, O_TWIST + BE_TW_ROADS, BE_MP_CARAVAN, { X_PLACE, 0 }, { "One of the old roads goes straight into the sea. At low tide you can see that it goes on.", { "Follow it", "Put up a sign" }, { P(0, 80, 0, 0, 0, 0, 10, 0), P(0, 0, 0, 0, 0, 2, 0, 0) } } },
    { N_WORLD, O_TWIST + BE_TW_LONG, BE_MP_TREE, { 0, 0 }, { "The oldest woman in # is a hundred and forty. She has outlived four rulers and would like a better chair.", { "Give her yours", "Ask what she remembers" }, { P(0, 0, 0, 0, 0, 12, 20, 0), P(0, 150, 0, 0, 0, 0, 0, 0) } } },
    { N_WORLD, O_TWIST + BE_TW_PROUD, BE_MP_TABLE, { 0, 0 }, { "# has built a palace of its own, one floor higher than yours. They say that it is a barn.", { "Admire the barn", "Tax the top floor (+140 gold)" }, { P(0, 0, 0, 0, 0, 12, 0, 0), P(140, 0, 0, 0, 0, -10, 0, 0) } } },
    { N_WORLD, O_TWIST + BE_TW_SOIL, BE_MP_WHEAT, { 0, 0 }, { "In the black soil near # a dropped spoon has grown leaves. The farmers have stopped laughing.", { "Plant more spoons", "Boil the water (-60 gold)" }, { P(0, 90, 120, 0, 0, 0, 0, 0), P(-60, 0, 0, 0, 0, 9, 0, 0) } } },
    // generals, who win too often
    { N_WHO, W_GENERAL, BE_MP_SWORDS, { X_SKILL, X_TRAITOR }, { "@ has won battle after battle. In # the soldiers drink to @, and nobody drinks to ~.", { "A house, and honours (-150 gold)", "A quiet post at the border" }, { P(-150, 0, 0, 0, 5, 6, 30, 0), P(0, 0, 0, 0, 0, -4, 0, 0) } } },
    { N_WHO, W_GENERAL, BE_MP_CROWN, { X_HEIR, X_TRAITOR }, { "The soldiers ask if @ could wear the crown one day. They ask politely, and there are nine hundred of them.", { "Why not? One day", "There is only one crown" }, { P(0, 0, 0, 0, 5, 8, 0, 0), P(0, 0, 0, 0, -4, 0, 20, 0) } } },
    { N_DEED, BE_DE_TRAITOR, BE_MP_LETTER, { X_HOME, 0 }, { "* went over to the & in $, and now writes: \"The food is bad here, and nobody sings. May I come home?\"", { "Come home", "Never" }, { P(0, 0, 0, 0, 8, -3, 15, 0), P(0, 0, 0, 0, 0, 4, 0, 0) } } },
    { N_DEED, BE_DE_TRAITOR, BE_MP_SWORDS, { 0, X_FRIEND }, { "The & have a new way to fight, and our soldiers know it well. * has taught it to them.", { "Learn a new one (-100 gold)", "Send * a kind letter" }, { P(-100, 0, 0, 0, 14, 0, 0, 0), P(0, 0, 0, 0, 0, -2, 5, 0) } } },
    { N_RIVAL, R_FOE, BE_MP_TREE, { X_FRIEND, X_ANGRY }, { "An old general of the & has left the army to grow roses. ^ is furious, and the roses are very good.", { "Ask for a cutting (-30 gold)", "Ask for the battle plans" }, { P(-30, 0, 0, 0, 0, 5, 15, 0), P(0, 0, 0, 0, 7, 0, -5, 0) } } },
    { N_DEED, BE_DE_WAR, BE_MP_CHILD, { X_FRIEND, 0 }, { "Children from # and from the & play the war of $ with sticks. This time they have agreed that nobody wins.", { "Give them cake", "Teach them the real story" }, { P(0, 0, -20, 0, 0, 7, 10, 0), P(0, 70, 0, 0, 0, 0, 0, 0) } } },
};
#undef P
#define MEMS ((int)(sizeof(k_mem) / sizeof(k_mem[0])))
_Static_assert(sizeof(k_mem) / sizeof(k_mem[0]) == BE_MEMORIES && BE_MEMORIES <= 96, "ext7.heard has 96 bits");

static bool ours(const be_game_t *g, int ci) { return ci >= 0 && ci < BE_CITIES && g->city[ci].used && g->city[ci].owner == BE_PLAYER; }
static bool who_ok(const be_game_t *g, int i, int what)
{
    const be_citizen_t *c = &g->cit[i];
    if (!c->used || !ours(g, c->city) || be_traveller(g) == i) return false;
    switch (what) {
    case W_EXPLORER: return c->flags & BE_CF_EXPLORER;
    case W_SCARRED: return c->flags & BE_CF_SCARRED;
    case W_BORN: return (c->flags & BE_CF_SPACEBORN) && c->age > 6;
    case W_OLD: return c->age > 70;
    case W_CHILD: return c->age > 5 && c->age < 13;
    case W_MASTER: return c->age >= 20 && c->skill >= 65;
    case W_SOLDIER: return c->age >= 18 && c->role == BE_R_SOLDIER;
    case W_SCHOLAR: return c->age >= 18 && c->role == BE_R_SCHOLAR && c->skill >= 35;
    case W_TITLE: return c->title && c->age < 60;
    case W_GENERAL: return g->ext8.hero == i + 1 && g->ext8.wins >= 3;
    default: return c->age >= 18 && c->role == BE_R_MERCHANT;
    }
}
static bool rival_ok(const be_game_t *g, int n, int what)
{
    const be_nation_t *N = &g->nation[n];
    if (!N->alive) return false;
    bool war = at_war(g, 0, n);
    switch (what) {
    case R_FRIEND: return !war && N->rel[0] >= 25;
    case R_FOE: return N->rel[0] <= -10;
    case R_WED: return !war && be_is_wed(g, n);
    case R_VASSAL: return be_is_vassal(g, n);
    case R_UNDYING: return !war && be_undying(g, n);
    case R_BROTHERS: return !war && be_twist(g, BE_TW_BROTHERS) && be_rivals_alive(g) == 3;
    default: return !war;
    }
}
// finds the people, the city and the rival for a tale; false if it can't be told now
static bool cast(be_game_t *g, int m)
{
    be_ext7_t *H = &g->ext7;
    const mem_t *M = &k_mem[m];
    int any = 1 + rnd(g, BE_NATIONS - 1), age = g->nation[0].leader_age, home = player_city_random(g);
    if (home < 0) return false;
    H->who = 0; H->city = (uint8_t)home; H->with = 0; H->of = 0;
    for (int k = 0; k < BE_NATIONS - 1; k++) { int n = 1 + (any + k) % (BE_NATIONS - 1); if (g->nation[n].alive && !at_war(g, 0, n)) { H->with = (uint8_t)n; break; } }
    switch (M->need) {
    case N_DEED:
        for (int i = 0, k = rnd(g, BE_DEEDS); i < BE_DEEDS; i++, k = (k + 1) % BE_DEEDS) {
            const be_deed_t *d = &H->deed[k];
            if (d->kind != M->val || d->told || g->year < d->year + 6) continue;
            if (d->kind == BE_DE_TOOK && !ours(g, d->a)) continue;
            if (d->kind == BE_DE_LOST && (!g->city[d->a].used || g->city[d->a].owner == BE_PLAYER || strcmp(g->city[d->a].name, d->name))) continue;
            if (d->kind == BE_DE_LOST || d->kind == BE_DE_TOOK || d->kind == BE_DE_FALL || d->kind == BE_DE_WAR || d->kind == BE_DE_TRAITOR) H->with = d->kind == BE_DE_LOST ? g->city[d->a].owner : d->b;
            if (d->kind == BE_DE_WAR && (!g->nation[d->b].alive || at_war(g, 0, d->b))) continue;
            if (d->kind == BE_DE_TRAITOR && !g->nation[d->b].alive) continue;
            if (d->kind == BE_DE_FALL && g->nation[d->b].alive) continue;
            if (d->kind == BE_DE_BUILT && !be_has_wonder(g, 0, d->a)) continue;
            H->of = (uint8_t)(k + 1);
            if (d->kind == BE_DE_TOOK) H->city = d->a;
            return true;
        }
        return false;
    case N_WHO:
        for (int i = 0, k = rnd(g, BE_CITIZENS); i < BE_CITIZENS; i++, k = (k + 1) % BE_CITIZENS) {
            if (!who_ok(g, k, M->val)) continue;
            H->who = (uint8_t)(k + 1); H->city = g->cit[k].city;
            return !strchr(M->c.text, '&') || H->with;
        }
        return false;
    case N_RIVAL:
        for (int k = 0; k < BE_NATIONS - 1; k++) { int n = 1 + (any + k) % (BE_NATIONS - 1); if (rival_ok(g, n, M->val)) { H->with = (uint8_t)n; return true; } }
        return false;
    case N_RULER:
        if (M->val >= U_FLAW) return H->flaw == M->val - U_FLAW && (!strchr(M->c.text, '&') || H->with);
        if (M->val >= U_GIFT) return H->gift == M->val - U_GIFT;
        return M->val == U_OLD ? age > old_age(g) - 4 : M->val == U_YOUNG ? age < 34 && H->last[0] : H->last[0] != 0;
    case N_WORLD: {
        int cities = be_nation_cities(g, 0), works = 0;
        for (int w = 0; w < BE_W_COUNT; w++) works += be_has_wonder(g, 0, w);
        if (M->val >= O_TWIST) return be_twist(g, M->val - O_TWIST);
        return M->val == O_RICH ? g->nation[0].gold > 1500 : M->val == O_POOR ? g->nation[0].gold < 60 : M->val == O_BIG ? cities > 8 : M->val == O_SMALL ? cities < 6 :
               M->val == O_WORK ? works && H->with : M->val == O_WINTER ? g->ext4.age == BE_AGE_WINTER : M->val == O_COLONY ? g->moon_city || g->mars_city : g->months > 480;
    }
    default: return true;
    }
}
static void tale_next(be_game_t *g)
{
    be_ext7_t *H = &g->ext7;
    bool quiet = be_tale_current(g) < 0 && g->plot_step >= BE_CHAPTERS;          // the other stories are told: these come more often
    if (!H->mem_due) { H->mem_due = (uint16_t)(g->months + 84 + rnd(g, 48)); return; }
    if (g->months < H->mem_due) return;
    H->mem_due = (uint16_t)(g->months + (quiet ? 24 : 40) + rnd(g, 24));
    int pick = -1;
    for (int pass = 0; pass < 2 && pick < 0; pass++) {
        for (int want = pass ? 1 : 0; want < 2 && pick < 0; want++)              // first the tales about what we did
            for (int i = 0, k = rnd(g, MEMS); i < MEMS; i++, k = (k + 1) % MEMS)
                if (!(H->heard[k >> 5] >> (k & 31) & 1) && (want || (k_mem[k].need == N_DEED && rnd(g, 3))) && cast(g, k)) { pick = k; break; }
        if (pick < 0 && !pass) {                     // all told: begin again, but not with the last one
            memset(H->heard, 0, sizeof(H->heard));
            H->heard[H->mem >> 5] |= 1u << (H->mem & 31);
        }
    }
    if (pick < 0) return;
    H->mem = (uint8_t)pick;
    H->heard[pick >> 5] |= 1u << (pick & 31);
    g->decision = BE_D_MEMORY; g->d_a = (uint8_t)pick;
}
static void fill(const be_game_t *g, char *buf, size_t n, const char *t)
{
    const be_ext7_t *H = &g->ext7;
    const be_deed_t *d = H->of ? &H->deed[(H->of - 1) % BE_DEEDS] : NULL;
    char year[8];
    size_t k = 0;
    snprintf(year, sizeof(year), "%d", d ? d->year : g->year);
    for (; *t && k + 1 < n; t++) {
        const char *s = *t == '@' ? (H->who ? g->cit[(H->who - 1) % BE_CITIZENS].first : "somebody") : *t == '#' ? g->city[H->city % BE_CITIES].name : *t == '&' ? g->nation[H->with % BE_NATIONS].name :
                        *t == '^' ? g->nation[H->with % BE_NATIONS].leader : *t == '~' ? g->nation[0].leader : *t == '<' ? H->last : *t == '*' ? (d ? d->name : "") : *t == '$' ? year : NULL;
        if (!s) { buf[k++] = *t; continue; }
        while (*s && k + 1 < n) buf[k++] = *s++;
    }
    buf[k] = 0;
}
static bool tale_answer(be_game_t *g, int opt, const char **msg)
{
    be_ext7_t *H = &g->ext7;
    const mem_t *M = &k_mem[H->mem % MEMS];
    opt = opt ? 1 : 0;
    if (!apply_fx(g, &M->c, opt, H->city % BE_CITIES, msg)) return false;
    be_citizen_t *c = H->who ? &g->cit[(H->who - 1) % BE_CITIZENS] : NULL;
    int n = H->with % BE_NATIONS;
    switch (M->x[opt]) {
    case X_DIE: if (c) kill_citizen(g, H->who - 1, "rests under a young tree"); break;
    case X_SKILL: if (c) c->skill = (uint8_t)clampi(c->skill + 15, 0, 100); break;
    case X_LEAVE: if (c) { be_log(g, BE_LOG_FAMILY, "%s leaves the realm", c->first); c->used = 0; } break;
    case X_FRIEND: if (n) { rel_add(g, n, 0, 18); *msg = "They will remember it"; } break;
    case X_ANGRY: if (n) { rel_add(g, n, 0, -14); if (!strcmp(*msg, "So it is decided")) *msg = "They will remember it"; } break;
    case X_YOUNG: g->nation[0].leader_age = (uint8_t)clampi(g->nation[0].leader_age - (M->need == N_RIVAL ? 20 : 4), 20, 120); *msg = "Years fall away"; break;
    case X_HEAL:
        if (M->need == N_RULER) { H->flaw = 0; *msg = "People can change"; }
        else if (c) { c->health = 95; c->flags &= (uint8_t)~BE_CF_SCARRED; }
        break;
    case X_TRAITOR:                                  // often they stay, and sometimes they go over to a rival
        g->ext8.wins = 0;
        if (c && n && rnd(g, 100) < 60) {
            char name[sizeof(g->ext8.general[n])];
            snprintf(name, sizeof(name), "%s", c->first);
            memcpy(g->ext8.general[n], name, sizeof(name));
            g->ext8.kind[n] = 1;
            g->nation[n].army += g->nation[n].army / 10;
            be_log(g, BE_LOG_BAD, "%s goes over to %s", c->first, g->nation[n].name);
            deed(g, BE_DE_TRAITOR, 0, n, c->first);
            c->used = 0; g->ext8.hero = 0;
            *msg = "In the morning the tent is empty";
        }
        break;
    case X_HEIR: if (c) c->fav = 1; break;           // see fits()
    case X_HOME: if (n) { g->ext8.general[n][0] = 0; rel_add(g, n, 0, -6); } break;
    case X_PLACE: g->ext6.place_due = (uint16_t)(g->months + 2); break;
    default: break;
    }
    if (H->of) H->deed[(H->of - 1) % BE_DEEDS].told = 1;
    char what[40];
    snprintf(what, sizeof(what), "%s", M->c.opt[opt]);
    char *cut = strstr(what, " (");
    if (cut) *cut = 0;
    be_log(g, BE_LOG_FAMILY, "%s decides: %s", g->nation[0].leader, what);
    return true;
}
int be_memory_pic(const be_game_t *g) { return k_mem[g->ext7.mem % MEMS].pic; }

/* ------------------------------------------------------------------ */
/* a new world, and every month                                        */
/* ------------------------------------------------------------------ */
void be_set_twists(be_game_t *g, int a, int b)       // for a new world; 0, 0 draws them
{
    be_ext7_t *H = &g->ext7;
    if (!a) {
        a = 1 + rnd(g, BE_TW_COUNT - 1);
        do b = 1 + rnd(g, BE_TW_COUNT - 1); while (b == a);
    }
    if (a == BE_TW_VOLCANO || b == BE_TW_VOLCANO) {   // it stands on land, close to one of our cities, but not too close
        for (int t = 0; t < 400 && !H->vx; t++) {
            int ci = player_city_random(g);
            if (ci < 0) break;
            int x = g->city[ci].x + rnd(g, 9) - 4, y = g->city[ci].y + rnd(g, 9) - 4, d = p2(x - g->city[ci].x) + p2(y - g->city[ci].y);
            if (x < 1 || y < 1 || x >= BE_MAP_W - 1 || y >= BE_MAP_H - 1 || d < 4 || d > 18 || be_terrain(g, x, y) < BE_TER_PLAIN || city_on(g, x, y) || city_on(g, x, y - 1) || city_on(g, x, y + 1)) continue;
            H->vx = (uint8_t)x; H->vy = (uint8_t)y;
        }
        if (!H->vx) { if (a == BE_TW_VOLCANO) a = b == BE_TW_WILD ? BE_TW_LONG : BE_TW_WILD; else b = a == BE_TW_WILD ? BE_TW_LONG : BE_TW_WILD; }
        else { scar(g, BE_SC_VOLCANO, H->vx, H->vy); H->volcano_due = (uint16_t)(g->months + 180 + rnd(g, 240)); }
    }
    H->twist[0] = (uint8_t)a; H->twist[1] = (uint8_t)b;
    if (be_twist(g, BE_TW_ORE)) g->nation[0].metal += 200;
    if (be_twist(g, BE_TW_UNDYING)) { H->undying = (uint8_t)(1 + rnd(g, BE_NATIONS - 1)); g->nation[H->undying].leader_age = 212; }
    if (be_twist(g, BE_TW_WILD)) ages_new(g, 40);
    if (be_twist(g, BE_TW_BROTHERS)) for (int i = 1; i < BE_NATIONS; i++) for (int j = 1; j < BE_NATIONS; j++) if (i != j) { g->nation[i].rel[j] = 70; g->nation[i].ally |= (uint8_t)(1u << j); }
    H->crowning = 1;
    heirs_new(g, true);
    H->intro = 1;
}
static void house_name(be_game_t *g)                 // the ruling house: the richest family of ours
{
    int best = -1;
    for (int i = 0; i < BE_FAMILIES; i++) if (g->fam[i].used && ours(g, g->fam[i].city) && (best < 0 || g->fam[i].wealth > g->fam[best].wealth)) best = i;
    snprintf(g->ext7.house, sizeof(g->ext7.house), "%s", best < 0 ? "Old" : g->fam[best].name);
}
void house_step(be_game_t *g)
{
    be_ext7_t *H = &g->ext7;
    be_nation_t *P = &g->nation[0];
    if (!H->house[0]) { house_name(g); H->since_year = g->year; }
    if (g->month == 5) {                             // a birthday
        P->leader_age++;
        int over = P->leader_age - old_age(g);
        if (over > 0 && !H->crowning && chance(g, over * 32)) ruler_dies(g);
        if (H->gift == G_ENVOY || H->flaw == F_TEMPER) for (int n = 1; n < BE_NATIONS; n++) if (g->nation[n].alive) rel_add(g, n, 0, H->gift == G_ENVOY ? 3 : -2);
        if (be_twist(g, BE_TW_BROTHERS)) for (int i = 1; i < BE_NATIONS; i++) for (int j = 1; j < BE_NATIONS; j++) if (i != j && g->nation[i].alive && g->nation[j].alive) rel_add(g, i, j, 6);
    }
    world_step(g);
    if (g->decision != BE_D_NONE || g->ext.ended == 1) return;
    if (H->intro) { H->intro = 0; g->decision = BE_D_TWISTS; g->d_a = H->twist[0]; g->d_b = H->twist[1]; return; }
    if (H->crowning) { g->decision = BE_D_THRONE; g->d_a = H->crowning; return; }
    vow_step(g);
    if (g->decision == BE_D_NONE && !quiet(g)) tale_next(g);
}

/* ------------------------------------------------------------------ */
/* questions                                                           */
/* ------------------------------------------------------------------ */
bool is_house_decision(int d) { return d >= BE_D_TWISTS && d <= BE_D_VOLCANO; }
int house_options(const be_game_t *g) { return g->decision == BE_D_THRONE || g->decision == BE_D_VOW || (g->decision == BE_D_VOW_END && g->d_a) ? 3 : 2; }
bool house_text(const be_game_t *g, char *buf, size_t n)
{
    const be_ext7_t *H = &g->ext7;
    const be_nation_t *P = &g->nation[0];
    const char *city = g->city[g->d_a % BE_CITIES].name;
    switch (g->decision) {
    case BE_D_TWISTS: snprintf(buf, n, "No other world is like this one. %s\n%s", k_twist[g->d_a % BE_TW_COUNT].tell, k_twist[g->d_b % BE_TW_COUNT].tell); break;
    case BE_D_THRONE:
        if (g->d_a == 1) snprintf(buf, n, "You are %s of the %s family, %d years old, and this morning they gave you a crown. What do people say about you?", P->leader, H->house, P->leader_age);
        else if (g->d_a == 3) snprintf(buf, n, "%s takes off the crown and puts it on the table. \"I would like to see my garden,\" says the old ruler. Who comes next?", P->leader);
        else snprintf(buf, n, "%s is dead. The crown lies on the table, and three people are trying not to look at it. Who comes next?", P->leader);
        break;
    case BE_D_VOW: snprintf(buf, n, H->kept + H->broken ? "Ten more years have passed, and the squares are full again. What does %s promise the people this time?" : "The people fill the squares. They want something to believe in. What does %s promise them for the next ten years?", P->leader); break;
    case BE_D_VOW_END:
        if (g->d_a) snprintf(buf, n, "\"%s\": so it was promised, and so it is. The bells ring in every city. How shall we thank the people?", k_vow[g->d_b % V_COUNT].say);
        else snprintf(buf, n, "\"%s\": that was the promise. Ten years are over, and everybody can count. What does %s say?", k_vow[g->d_b % V_COUNT].say, P->leader);
        break;
    case BE_D_MEMORY: fill(g, buf, n, k_mem[H->mem % MEMS].c.text); break;
    case BE_D_VOLCANO:
        if (!g->d_b) snprintf(buf, n, "Smoke rises from the mountain near %s. The wells are warm, and all the birds have left.", city);
        else snprintf(buf, n, H->warned ? "The mountain near %s has burst. Ash lies on the roofs, but the streets were empty. What becomes of the city?" : "The mountain near %s has burst in the night. Many never woke up. What becomes of the city?", city);
        break;
    default: return false;
    }
    return true;
}
const char *house_option(const be_game_t *g, int opt)
{
    static char say[48];
    const be_ext7_t *H = &g->ext7;
    int k = clampi(opt, 0, 2);
    switch (g->decision) {
    case BE_D_TWISTS: return opt ? "Make songs about it (+20 fame)" : "Study it (+60 science)";
    case BE_D_THRONE:
        if (g->d_a == 1) snprintf(say, sizeof(say), "%s", be_gift_name(H->heir[k].gift));
        else snprintf(say, sizeof(say), H->heir[k].from ? "%s, %d, not of the family" : "%s, %d", H->heir[k].name, H->heir[k].age);
        return say;
    case BE_D_VOW: return k_vow[H->offer[k] % V_COUNT].say;
    case BE_D_VOW_END:
        if (g->d_a) return k == 0 ? "A feast in every city" : k == 1 ? "New schools" : "Share the gold, and keep some";
        return opt ? "It was the council" : "I have failed you";
    case BE_D_MEMORY: return k_mem[H->mem % MEMS].c.opt[opt ? 1 : 0];
    default:
        if (!g->d_b) return opt ? "It has always smoked" : "Bring them away (-120 gold)";
        return opt ? "Leave it to the ash" : "Dig it out";
    }
}
void house_hint(const be_game_t *g, int opt, char *buf, size_t n)
{
    const be_ext7_t *H = &g->ext7;
    int k = clampi(opt, 0, 2), more = 150 + clampi((int)g->months / 3, 0, 350);
    buf[0] = 0;
    switch (g->decision) {
    case BE_D_THRONE: {
        const be_heir_t *h = &H->heir[k];
        if (g->d_a == 1) snprintf(buf, n, "%c%s. But %s: %s", be_gift_desc(h->gift)[0] >= 'a' ? be_gift_desc(h->gift)[0] - 32 : be_gift_desc(h->gift)[0], be_gift_desc(h->gift) + 1, be_flaw_name(h->flaw), be_flaw_desc(h->flaw));
        else snprintf(buf, n, "%s: %s. But %s: %s", be_gift_name(h->gift), be_gift_desc(h->gift), be_flaw_name(h->flaw), be_flaw_desc(h->flaw));
        break;
    }
    case BE_D_VOW: { int v = H->offer[k] % V_COUNT; snprintf(buf, n, "Goal: %ld %s. Now: %ld", (long)vow_goal(g, v), k_vow[v].unit, (long)(v == V_PEACE ? 0 : vow_value(g, v))); break; }
    case BE_D_VOW_END: if (g->d_a) { if (k == 0) snprintf(buf, n, "All cities are happier"); else snprintf(buf, n, "+%d %s", more, k == 1 ? "science" : "gold"); } else snprintf(buf, n, opt ? "The cities grumble" : "Less fame, but they respect it"); break;
    case BE_D_VOLCANO: if (g->d_b) snprintf(buf, n, opt ? "The people move to another city, and only ruins stay" : "It will take years until it is what it was"); break;
    default: break;
    }
}
int house_answer(be_game_t *g, int opt, const char **msg)
{
    be_ext7_t *H = &g->ext7;
    be_nation_t *P = &g->nation[0];
    int k = clampi(opt, 0, 2), more = 150 + clampi((int)g->months / 3, 0, 350);
    switch (g->decision) {
    case BE_D_TWISTS:
        if (opt) add_prestige(g, 0, 20); else P->science += 60;
        *msg = opt ? "Our fame grows" : "+60 science";
        return 1;
    case BE_D_THRONE: crown(g, k, msg); return 1;
    case BE_D_VOW:
        H->vow = H->offer[k]; H->vow_last = H->vow;
        H->vow_goal = vow_goal(g, H->vow);
        H->vow_from = vow_value(g, H->vow);
        if (H->vow == V_PEACE) { H->peace = 0; H->vow_from = 0; }
        H->vow_end = (uint16_t)(g->months + VOW_MONTHS);
        H->vow_due = (uint16_t)(g->months + VOW_MONTHS);
        be_log(g, BE_LOG_INFO, "%s promises: %s", P->leader, k_vow[H->vow].say);
        *msg = "They will hold you to it";
        return 1;
    case BE_D_VOW_END: {
        bool calm = g->ext5.diff == BE_DIFF_CALM;
        if (g->d_a) {
            if (H->kept < 250) H->kept++;
            add_prestige(g, 0, 50); g->celebrate = 2;
            if (k == 0) realm_mood(g, 12); else if (k == 1) P->science += more; else P->gold += more;
            be_log(g, BE_LOG_GOOD, "A promise is kept: %s", k_vow[H->vow].say);
            *msg = k == 0 ? "They dance until morning" : k == 1 ? "The first bell rings" : "Gold for everyone";
        } else {
            if (H->broken < 250) H->broken++;
            if (opt) realm_mood(g, calm ? -4 : -9); else add_prestige(g, 0, calm ? -10 : -30);
            be_log(g, BE_LOG_BAD, "A promise is broken: %s", k_vow[H->vow].say);
            *msg = opt ? "Nobody believes it" : "They nod, slowly";
        }
        deed(g, g->d_a ? BE_DE_KEPT : BE_DE_BROKEN, H->vow, 0, NULL);
        H->vow = 0;
        if (H->vow_due < g->months + 12) H->vow_due = (uint16_t)(g->months + 12);
        return 1;
    }
    case BE_D_MEMORY: return tale_answer(g, opt, msg);
    default: {
        int ci = g->d_a % BE_CITIES;
        be_city_t *c = &g->city[ci];
        if (!g->d_b) {
            if (!opt && !pay(g, 120, msg)) return 0;
            H->warned = !opt; H->smoke = 1;
            H->volcano_due = (uint16_t)(g->months + 5 + rnd(g, 10));
            if (!opt) add_mood(c, -6);
            *msg = opt ? "The wells get warmer" : "Long lines of carts leave";
        } else {
            H->smoke = H->warned = 0;
            H->volcano_due = (uint16_t)(g->months + 420 + rnd(g, 360));
            if (opt && city_ruin(g, ci)) *msg = "They look back only once";
            else { add_mood(c, 12); add_prestige(g, 0, 20); *msg = "Shovels, day and night"; }
        }
        return 1;
    }
    }
}
