// Beyond Earth - a war in three choices: the way there, the plan in front of the walls, and what becomes of the city.
// And one choice when they come to us. The march and the siege are seen on the map. Original code, MIT licence.
#include "be_int.h"
#include <stdio.h>
#include <string.h>

enum { WALLS = 0, LINE, HIDDEN };                    // how they wait
enum { STORM = 0, AROUND, SIEGE };                   // our plan
enum { CAREFUL = 0, BOLD, CLEVER, KINDS };           // what a general is like
#define SIEGE_MONTHS 6
static const char *const k_kind[KINDS] = { "careful", "bold", "clever" };

/* ------------------------------------------------------------------ */
/* generals                                                            */
/* ------------------------------------------------------------------ */
static void general_new(be_game_t *g, int n)
{
    snprintf(g->ext8.general[n], sizeof(g->ext8.general[n]), "%s", random_name(g));
    g->ext8.kind[n] = (uint8_t)rnd(g, KINDS);
}
const char *be_general(const be_game_t *g, int n) { return g->ext8.general[n % BE_NATIONS]; }
const char *be_general_kind(const be_game_t *g, int n) { return k_kind[g->ext8.kind[n % BE_NATIONS] % KINDS]; }
// who leads our soldiers: the general, or else the best soldier
int be_war_leader(const be_game_t *g)
{
    int best = -1;
    for (int i = 0; i < BE_CITIZENS; i++) {
        const be_citizen_t *c = &g->cit[i];
        if (!c->used || c->age < 18 || !g->city[c->city].used || g->city[c->city].owner != BE_PLAYER || g->city[c->city].site != BE_SITE_EARTH || be_traveller(g) == i) continue;
        if (c->title == 2) return i;
        if (c->role == BE_R_SOLDIER && !c->title && (best < 0 || c->skill > g->cit[best].skill)) best = i;
    }
    return best;
}
static int kind_of(const be_game_t *g, int cit)      // from their character, see be_trait_name
{
    static const uint8_t of[16] = { BOLD, CAREFUL, CLEVER, BOLD, CLEVER, CAREFUL, CAREFUL, CLEVER, BOLD, CAREFUL, BOLD, BOLD, CLEVER, CAREFUL, CLEVER, BOLD };
    const be_citizen_t *c = &g->cit[cit];
    return of[(c->trait ? c->trait - 1 : c->first[0] + cit) & 15];
}
static const char *leader_name(const be_game_t *g, const be_camp_t *C) { return C->lead && g->cit[(C->lead - 1) % BE_CITIZENS].used ? g->cit[(C->lead - 1) % BE_CITIZENS].first : "An old sergeant"; }

/* ------------------------------------------------------------------ */
/* chances                                                             */
/* ------------------------------------------------------------------ */
static int plan_edge(const be_game_t *g, const be_camp_t *C, int plan)
{
    static const int8_t with[3][3] = { { -14, 0, 20 }, { 0, 20, -14 }, { 20, -14, 0 } };              // [plan][how they wait]
    static const uint8_t likes[3] = { BOLD, CLEVER, CAREFUL };
    int e = with[plan][C->stance % 3] + C->route * 12;
    if (C->lead && g->cit[(C->lead - 1) % BE_CITIZENS].used && kind_of(g, (C->lead - 1) % BE_CITIZENS) == likes[plan]) e += 10;
    return e;
}
static int attack_chance(const be_game_t *g, int plan)
{
    const be_camp_t *C = &g->ext8.camp[0];
    int64_t a = (int64_t)C->men * attack_bonus(g, 0) * (100 + plan_edge(g, C, plan)) / 100, d = (int64_t)defenders(g, C->target) * defend_bonus(g, C->owner);
    if (plan == SIEGE) { a = a * 85 / 100; d = d * 75 / 100; }                      // both are weaker when it is over
    return win_chance(a, d);
}
static int hold_chance(const be_game_t *g, bool walls)
{
    const be_camp_t *C = &g->ext8.camp[1];
    int64_t a = (int64_t)C->men * attack_bonus(g, C->nation), d = (int64_t)defenders(g, C->target) * defend_bonus(g, 0);
    if (walls) d = d * 115 / 100;
    else { d = (int64_t)(g->nation[0].army * 7 / 10) * defend_bonus(g, 0); if (g->ext8.kind[C->nation] == CLEVER) d = d * 85 / 100; else if (g->ext8.kind[C->nation] == BOLD) d = d * 115 / 100; }
    return 98 - win_chance(a, d);
}
static int pay_off(const be_game_t *g) { return clampi(80 + (int)g->ext8.camp[1].men / 5 + (int)g->months / 10, 80, 500); }

/* ------------------------------------------------------------------ */
/* marching                                                            */
/* ------------------------------------------------------------------ */
const be_camp_t *be_camp(const be_game_t *g, int k) { return &g->ext8.camp[k & 1]; }
static void go_home(be_game_t *g, be_camp_t *C)
{
    if (C->state > BE_CAMP_ASK) g->nation[C->nation].army = clampi(g->nation[C->nation].army + C->men, 0, 1000000);
    memset(C, 0, sizeof(*C));
}
static int march_months(const be_game_t *g, int from, int to)
{
    int dx = g->city[from].x - g->city[to].x, dy = g->city[from].y - g->city[to].y, d = dx * dx + dy * dy;
    return d < 40 ? 1 : d < 160 ? 2 : 3;
}
bool be_act_attack(be_game_t *g, int ci, const char **msg)
{
    be_camp_t *C = &g->ext8.camp[0];
    const be_city_t *c = &g->city[ci];
    if (!c->used || c->owner == BE_PLAYER || c->site != BE_SITE_EARTH) { *msg = "Not a target"; return false; }
    if (!at_war(g, 0, c->owner)) { *msg = "Not at war with them"; return false; }
    if (C->state > BE_CAMP_ASK) { *msg = "The army is already on its way"; return false; }
    if (g->decision != BE_D_NONE) { *msg = "First answer the open question"; return false; }
    if (g->nation[0].army < 50) { *msg = "Army too small"; return false; }
    if (g->nation[0].gold < be_attack_cost(g)) { *msg = "No gold for supplies"; return false; }
    int from = nearest_city_of(g, 0, ci);
    if (from < 0) { *msg = "No city to start from"; return false; }
    memset(C, 0, sizeof(*C));
    C->state = BE_CAMP_ASK; C->target = (uint8_t)ci; C->from = (uint8_t)from; C->owner = c->owner;
    C->men = g->nation[0].army / 2;
    C->lead = (uint8_t)(be_war_leader(g) + 1);
    g->decision = BE_D_ROUTE; g->d_a = (uint8_t)ci; g->d_b = c->owner;
    *msg = "";
    return true;
}
// a rival sends an army to one of our cities; false if one is already on its way
bool war_invade(be_game_t *g, int n, int ci)
{
    be_camp_t *C = &g->ext8.camp[1];
    int from = nearest_city_of(g, n, ci), men = g->nation[n].army * 42 / 100;
    if (C->state || from < 0 || men < 10) return false;
    memset(C, 0, sizeof(*C));
    C->state = BE_CAMP_MARCH; C->nation = (uint8_t)n; C->target = (uint8_t)ci; C->from = (uint8_t)from; C->owner = BE_PLAYER; C->men = men;
    C->left = C->total = (uint8_t)(1 + march_months(g, from, ci));
    g->nation[n].army -= men;
    be_log(g, BE_LOG_WAR, "%s of %s marches on %s", be_general(g, n), g->nation[n].name, g->city[ci].name);
    return true;
}
static void leader_after(be_game_t *g, be_camp_t *C, bool win)
{
    if (!C->lead) return;
    be_ext8_t *W = &g->ext8;
    int i = (C->lead - 1) % BE_CITIZENS;
    be_citizen_t *c = &g->cit[i];
    if (!c->used) return;
    if (W->hero != C->lead) { W->hero = C->lead; W->wins = 0; }
    if (win) { if (W->wins < 250) W->wins++; c->skill = (uint8_t)clampi(c->skill + 5, 0, 100); }
    int r = rnd(g, 100);
    if (r < (win ? 3 : 10)) { deed(g, BE_DE_HERO, 0, 0, c->first); kill_citizen(g, i, "falls in battle"); W->hero = W->wins = 0; }
    else if (r < (win ? 10 : 25)) c->flags |= BE_CF_SCARRED;
}
// The fight for a city, by camp k. The chance is the one that was shown.
static bool fight(be_game_t *g, int k, int chance_of_attack)
{
    be_camp_t *C = &g->ext8.camp[k];
    int att = C->nation, ci = C->target, def = g->city[ci].owner;
    be_nation_t *A = &g->nation[att], *D = &g->nation[def];
    bool win = rnd(g, 100) < chance_of_attack;
    int garrison = (int)defenders(g, ci), al = win ? C->men * (8 + (100 - chance_of_attack) / 3) / 100 : C->men / 2, dl = garrison * (win ? 50 : 20) / 100;
    C->men -= al;
    D->army = clampi(D->army - dl, 0, 1000000);
    g->died += (uint32_t)(al + clampi(dl, 0, 1000000));
    battle_fx(g, att, ci, win);
    if (win) {
        be_log(g, BE_LOG_WAR, "%s takes %s from %s", A->name, g->city[ci].name, D->name);
        add_prestige(g, att, 15);
        A->war_months += 8;                          // a conqueror is often sated for a while
        capture_city(g, ci, att);
    } else be_log(g, BE_LOG_WAR, "%s holds %s against %s", D->name, g->city[ci].name, A->name);
    return win;
}
static void our_battle(be_game_t *g, int plan, const char **msg)
{
    be_camp_t *C = &g->ext8.camp[0];
    int ci = C->target, owner = C->owner, lead = C->lead;
    bool win = fight(g, 0, attack_chance(g, plan));
    leader_after(g, C, win);
    go_home(g, C);
    if (win) { g->ext8.camp[0].lead = (uint8_t)lead; g->decision = BE_D_CITY; g->d_a = (uint8_t)ci; g->d_b = (uint8_t)owner; }
    if (msg) *msg = win ? "" : "Our attack was repelled";
    if (!win && rnd(g, 3) == 0) general_new(g, owner);            // theirs is promoted, and another one comes
}
static void their_battle(be_game_t *g, bool walls, const char **msg)
{
    be_camp_t *C = &g->ext8.camp[1];
    int n = C->nation;
    int lead = be_war_leader(g);
    be_camp_t us = { .lead = (uint8_t)(lead + 1) };
    if (!walls) { int lost = g->nation[0].army / 12; g->nation[0].army -= lost; g->died += (uint32_t)lost; }
    bool lost = fight(g, 1, 100 - hold_chance(g, walls));
    if (!lost && !walls) C->men = C->men * 6 / 10;                // in the open they lose more
    leader_after(g, &us, !lost);
    if (lost) house_burnt(g, C->target); else { add_prestige(g, 0, 12); realm_mood(g, 3); }
    go_home(g, C);
    if (msg) *msg = lost ? "The city is lost" : "They turn back!";
    if (lost && be_nation_cities(g, 0) && at_war(g, 0, n)) g->ext8.camp[1].pad[0] = (uint8_t)(n + 1);     // a conqueror offers terms, next month
}
void war_step(be_game_t *g)
{
    be_ext8_t *W = &g->ext8;
    for (int n = 1; n < BE_NATIONS; n++) if (!W->general[n][0]) general_new(g, n);
    for (int k = 0; k < 2; k++) {
        be_camp_t *C = &W->camp[k];
        if (C->state <= BE_CAMP_ASK) {
            if (k && C->pad[0] && g->decision == BE_D_NONE) {
                int n = C->pad[0] - 1;
                C->pad[0] = 0;
                if (at_war(g, 0, n)) { g->decision = BE_D_PEACE_OFFER; g->d_a = (uint8_t)n; }
            }
            continue;
        }
        const be_city_t *c = &g->city[C->target];
        if (!c->used || c->owner != C->owner || !at_war(g, C->nation, C->owner) || !g->nation[C->nation].alive || (k && !be_nation_cities(g, C->nation))) {     // peace, or somebody else was faster
            be_log(g, BE_LOG_INFO, k ? "The army of the %s goes home" : "Our army comes home", g->nation[C->nation].name);
            go_home(g, C);
            continue;
        }
        if (C->state == BE_CAMP_SIEGE) {
            be_city_t *t = &g->city[C->target];
            C->men -= C->men * 2 / 100;
            add_mood(t, -3); add_health(t, -2);
            t->pop -= t->pop / 120;
        }
        if (C->left) C->left--;
        if (C->left) continue;
        if (C->state == BE_CAMP_SIEGE) {
            if (k == 0) { if (g->decision == BE_D_NONE) our_battle(g, SIEGE, NULL); else C->left = 1; }
            else their_battle(g, true, NULL);
            continue;
        }
        C->state = BE_CAMP_THERE;
        if (g->decision != BE_D_NONE || g->ext.ended == 1) { C->left = 1; C->state = BE_CAMP_MARCH; continue; }
        if (k == 0) {
            int kind = W->kind[C->owner] % KINDS;                              // most of the time they do what they are like
            C->stance = (uint8_t)(rnd(g, 100) < 70 ? (kind == CAREFUL ? WALLS : kind == BOLD ? LINE : HIDDEN) : rnd(g, 3));
        }
        g->decision = k ? BE_D_DEFEND : BE_D_BATTLE;
        g->d_a = C->target; g->d_b = k ? C->nation : C->owner;
    }
}

/* ------------------------------------------------------------------ */
/* questions                                                           */
/* ------------------------------------------------------------------ */
bool is_war_decision(int d) { return d >= BE_D_ROUTE && d <= BE_D_DEFEND; }
int war_options(const be_game_t *g) { return g->decision == BE_D_CITY && !g->nation[g->d_b % BE_NATIONS].alive ? 2 : 3; }
void war_text(const be_game_t *g, char *buf, size_t n)
{
    const be_camp_t *C = &g->ext8.camp[g->decision == BE_D_DEFEND];
    const char *city = g->city[g->d_a % BE_CITIES].name, *them = g->nation[g->d_b % BE_NATIONS].name;
    int foe = g->d_b % BE_NATIONS;
    switch (g->decision) {
    case BE_D_ROUTE: snprintf(buf, n, "%s will lead %ld soldiers to %s. There waits %s of the %s, who is known to be %s. Which way?", leader_name(g, C), (long)C->men, city, be_general(g, foe), them, be_general_kind(g, foe)); break;
    case BE_D_BATTLE:
        if (C->stance == LINE) snprintf(buf, n, "%s and all the soldiers of the %s stand in long lines in front of %s, with drums and flags. What is the plan?", be_general(g, foe), them, city);
        else if (C->stance == WALLS) snprintf(buf, n, "The gates of %s are shut, and there are guards on every wall. %s keeps everybody inside. What is the plan?", city, be_general(g, foe));
        else snprintf(buf, n, "%s looks empty. No guards, no smoke, not one light. Somebody is hiding out there. What is the plan?", city);
        break;
    case BE_D_CITY: snprintf(buf, n, "%s is ours. The streets are empty, and people look at us from behind their curtains. What becomes of the city?", city); break;
    default: snprintf(buf, n, "%s of the %s stands before %s with %ld soldiers, and is known to be %s. The city asks what to do.", be_general(g, foe), them, city, (long)C->men, be_general_kind(g, foe)); break;
    }
}
const char *war_option(const be_game_t *g, int opt)
{
    static const char *const o[4][3] = {
        { "Take the straight road", "Go the long way round", "Stay at home" },
        { "Storm it", "Come from behind", "Lay siege" },
        { "It belongs to us now", "Let the soldiers plunder it", "Give it back, for peace" },
        { "Meet them in the open", "Shut the gates", "" } };
    static char say[40];
    int k = clampi(opt, 0, 2), d = clampi(g->decision - BE_D_ROUTE, 0, 3);
    if (d == 3 && k == 2) { snprintf(say, sizeof(say), "Pay them to go (-%d gold)", pay_off(g)); return say; }
    return o[d][k];
}
void war_hint(const be_game_t *g, int opt, char *buf, size_t n)
{
    const be_camp_t *C = &g->ext8.camp[g->decision == BE_D_DEFEND];
    int k = clampi(opt, 0, 2);
    buf[0] = 0;
    switch (g->decision) {
    case BE_D_ROUTE: {
        int m = march_months(g, C->from, C->target);
        if (k == 0) snprintf(buf, n, "%d month%s, and %ld gold. They see us coming", m, m == 1 ? "" : "s", (long)be_attack_cost(g));
        else if (k == 1) snprintf(buf, n, "%d months, and %ld gold. Tired soldiers, but a surprise", m + 2, (long)be_attack_cost(g) * 3 / 2);
        else snprintf(buf, n, "No battle today");
        break;
    }
    case BE_D_BATTLE:
        if (k == SIEGE) snprintf(buf, n, "Chance: %d%%. It takes %d months, and hunger does the work", attack_chance(g, k), SIEGE_MONTHS);
        else snprintf(buf, n, k == STORM ? "Chance: %d%%. Good when they are scattered" : "Chance: %d%%. Good when they stand in line", attack_chance(g, k));
        break;
    case BE_D_CITY:
        snprintf(buf, n, k == 0 ? "The people will need time" : k == 1 ? "Gold now, and hate for many years" : "Peace with the %s, gold and fame", g->nation[g->d_b % BE_NATIONS].name);
        break;
    default:
        if (k == 0) snprintf(buf, n, "Chance: %d%%. If we win, few of them go home", hold_chance(g, false));
        else if (k == 1) snprintf(buf, n, "Chance: %d%%. A siege of three months, and a hungry city", hold_chance(g, true));
        else snprintf(buf, n, "They leave. The war goes on");
        break;
    }
}
int war_answer(be_game_t *g, int opt, const char **msg)          // 0 can't be paid, 1 done, 2 another question follows
{
    be_camp_t *C = &g->ext8.camp[g->decision == BE_D_DEFEND];
    be_nation_t *P = &g->nation[0];
    int k = clampi(opt, 0, 2), n = g->d_b % BE_NATIONS;
    be_city_t *c = &g->city[g->d_a % BE_CITIES];
    switch (g->decision) {
    case BE_D_ROUTE: {
        if (k == 2) { memset(C, 0, sizeof(*C)); *msg = "The maps are rolled up"; return 1; }
        int32_t cost = be_attack_cost(g) * (k ? 3 : 2) / 2;
        if (!pay(g, cost, msg)) return 0;
        C->men = P->army / 2;
        P->army -= C->men;
        if (k) { int tired = C->men / 12; C->men -= tired; g->died += (uint32_t)tired; }
        C->state = BE_CAMP_MARCH; C->route = (uint8_t)k;
        C->left = C->total = (uint8_t)(march_months(g, C->from, C->target) + k * 2);
        if (g->ext.attacks < 250) g->ext.attacks++;
        realm_mood(g, -2 - clampi(g->ext.attacks, 0, 8));         // every offensive wears the people down
        be_log(g, BE_LOG_WAR, "Our army marches on %s", c->name);
        *msg = "The drums begin";
        return 1;
    }
    case BE_D_BATTLE:
        if (k == SIEGE) { C->state = BE_CAMP_SIEGE; C->left = C->total = SIEGE_MONTHS; be_log(g, BE_LOG_WAR, "We lay siege to %s", c->name); *msg = "The tents go up"; return 1; }
        our_battle(g, k, msg);
        return g->decision == BE_D_CITY ? 2 : 1;
    case BE_D_CITY:
        g->ext8.camp[0].lead = 0;
        if (k == 2 && g->nation[n].alive) {
            for (int i = 0; i < BE_DEEDS; i++) if (g->ext7.deed[i].kind == BE_DE_TOOK && g->ext7.deed[i].a == g->d_a && !g->ext7.deed[i].told) g->ext7.deed[i].kind = 0;
            c->owner = (uint8_t)n; c->happy = 55;
            make_peace(g, 0, n);
            rel_add(g, n, 0, 30); add_prestige(g, 0, 40); P->gold += 150;
            *msg = "They can't believe it";
            return 1;
        }
        echo_add(g, BE_E_REVOLT, g->d_a, n, 2, 6);
        if (k == 1) {
            int gold = clampi(c->pop / 12, 60, 500), dead = c->pop / 12;
            P->gold += gold; c->pop -= dead; g->died += (uint32_t)dead; add_mood(c, -20);
            for (int r = 1; r < BE_NATIONS; r++) if (g->nation[r].alive) rel_add(g, r, 0, -12);
            house_burnt(g, g->d_a);
            g->ext.burn[g->d_a % BE_CITIES] = 8;
            *msg = "Smoke, and chests of gold";
        } else { add_mood(c, 10); *msg = "A new flag on the tower"; }
        return 1;
    default:
        if (k == 2) {
            if (!pay(g, pay_off(g), msg)) return 0;
            g->nation[n].gold += pay_off(g);
            g->nation[n].war_months += 6;
            go_home(g, C);
            *msg = "They count it twice, and go";
            return 1;
        }
        if (k == 1) { C->state = BE_CAMP_SIEGE; C->left = C->total = 3; *msg = "The gates are shut"; return 1; }
        their_battle(g, false, msg);
        return 1;
    }
}
