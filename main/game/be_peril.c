// Beyond Earth - a world that fights back: difficulty, rivals with a plan of their own, the league against the leader,
// and crises that take three steps. A Calm world has none of it. Original code, MIT licence.
#include "be_int.h"
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* difficulty                                                          */
/* ------------------------------------------------------------------ */
const char *be_diff_name(int d)
{
    static const char *const n[BE_DIFF_COUNT] = { "Calm", "Fair", "Hard" };
    return n[clampi(d, 0, BE_DIFF_COUNT - 1)];
}
const char *be_diff_desc(int d)
{
    static const char *const n[BE_DIFF_COUNT] = {
        "Time to look around. Rivals quarrel, but nobody hurries you",
        "Rivals have secret plans and may win first. Crises test you",
        "A strong realm costs more, and the others unite against it",
    };
    return n[clampi(d, 0, BE_DIFF_COUNT - 1)];
}
static int diff(const be_game_t *g) { return clampi(g->ext5.diff, 0, BE_DIFF_COUNT - 1); }

// what a large realm and a full treasury cost each month
void be_realm_costs(const be_game_t *g, int32_t *governors, int32_t *thieves)
{
    static const struct { uint8_t free, city; int16_t people, cap; uint8_t leak; } k[BE_DIFF_COUNT] = { { 0, 0, 0, 0, 0 }, { 4, 5, 2500, 2000, 3 }, { 3, 9, 1200, 1200, 5 } };
    int d = diff(g);
    *governors = *thieves = 0;
    if (!d) return;
    int cities = be_nation_cities(g, 0);
    *governors = (cities > k[d].free ? (cities - k[d].free) * k[d].city : 0) + be_nation_pop(g, 0) / k[d].people;
    if (g->nation[0].gold > k[d].cap) *thieves = (g->nation[0].gold - k[d].cap) * k[d].leak / 100;
}
// how far ahead we are: our weight in percent of the heaviest rival's
static int weight(const be_game_t *g, int n) { return (int)(be_nation_pop(g, n) / 50) + be_military_strength(g, n) / 4 + be_nation_cities(g, n) * 30; }
static int lead(const be_game_t *g)
{
    int top = 1;
    for (int n = 1; n < BE_NATIONS; n++) if (g->nation[n].alive && weight(g, n) > top) top = weight(g, n);
    return clampi((int)((int64_t)weight(g, 0) * 100 / top), 0, 10000);
}

/* ------------------------------------------------------------------ */
/* the plans of the rivals                                             */
/* ------------------------------------------------------------------ */
enum { FULL = 30000 };
static const uint8_t k_end[BE_AIM_COUNT] = { BE_END_NONE, BE_END_STARS, BE_END_WONDERS, BE_END_MERCHANT };
const char *be_aim_name(int a)
{
    static const char *const n[BE_AIM_COUNT] = { "", "a star ship", "five great works", "all the trade" };
    return a > 0 && a < BE_AIM_COUNT ? n[a] : "";
}
int be_end_aim(int e) { for (int a = 1; a < BE_AIM_COUNT; a++) if (k_end[a] == e) return a; return BE_AIM_NONE; }
int be_aim(const be_game_t *g, int n) { return n > 0 && n < BE_NATIONS && g->nation[n].alive && g->ext5.aim[n] < BE_AIM_COUNT ? g->ext5.aim[n] : BE_AIM_NONE; }
bool be_aim_known(const be_game_t *g, int n) { return be_aim(g, n) && (g->ext5.known >> n & 1); }
int be_end_taker(const be_game_t *g, int e)
{
    int a = be_end_aim(e);
    return a && g->ext5.taker[a] ? (g->ext5.taker[a] - 1) % BE_NATIONS : 0;
}
int be_aim_pct(const be_game_t *g, int n)
{
    int a = be_aim(g, n);
    if (!a) return 0;
    if (a != BE_AIM_WORKS) return clampi(g->ext5.pts[n] / (FULL / 100), 0, 100);
    int have = 0;
    for (int w = 0; w < BE_W_COUNT; w++) have += be_has_wonder(g, n, w);
    return clampi(have * 100 / BE_WONDERS_WIN + (g->ext2.work[n] ? g->ext2.work_done[n] * 100 / BE_WONDERS_WIN / BE_WORK_MONTHS : 0), 0, 100);
}
static bool can_aim(const be_game_t *g, int n, int a)
{
    if (g->ext5.taker[a] || be_end_done(g, k_end[a])) return false;
    for (int k = 1; k < BE_NATIONS; k++) if (k != n && be_aim(g, k) == a) return false;
    if (a != BE_AIM_WORKS) return true;
    int open = 0;
    for (int w = 0; w < BE_W_COUNT; w++) { int o = be_wonder_owner(g, w); open += o < 0 || o == n; }
    return open >= BE_WONDERS_WIN;
}
static void new_aim(be_game_t *g, int n)
{
    be_ext5_t *X = &g->ext5;
    int from = rnd(g, BE_AIM_COUNT - 1);
    X->aim[n] = BE_AIM_NONE;
    X->pts[n] = 0;
    X->known &= (uint8_t)~(1u << n); X->told &= (uint8_t)~(1u << n); X->near &= (uint8_t)~(1u << n); X->join &= (uint8_t)~(1u << n);
    for (int i = 0; i < BE_AIM_COUNT - 1; i++) {
        int a = 1 + (from + i) % (BE_AIM_COUNT - 1);
        if (can_aim(g, n, a)) { X->aim[n] = (uint8_t)a; return; }
    }
}

void be_set_difficulty(be_game_t *g, int d)
{
    be_ext5_t *X = &g->ext5;
    X->diff = (uint8_t)clampi(d, 0, BE_DIFF_COUNT - 1);
    if (!X->diff) return;
    for (int n = 1; n < BE_NATIONS; n++) new_aim(g, n);
    X->crisis_due = (uint16_t)(g->months + (X->diff == BE_DIFF_HARD ? 60 : 84) + rnd(g, 36));
    X->league_due = (uint16_t)(g->months + (X->diff == BE_DIFF_HARD ? 120 : 180));
}

// sabotage, or a price paid: the plan stands still, or falls back
void plan_delay(be_game_t *g, int n, int months, bool damage)
{
    be_ext5_t *X = &g->ext5;
    X->pause[n] = (uint8_t)clampi(X->pause[n] + months, 0, 120);
    if (!damage) return;
    X->pts[n] = (uint16_t)(X->pts[n] > FULL * 12 / 100 ? X->pts[n] - FULL * 12 / 100 : 0);
    if (g->ext2.work[n]) g->ext2.work_done[n] = (uint8_t)(g->ext2.work_done[n] > 15 ? g->ext2.work_done[n] - 15 : 0);
}

static void plan_done(be_game_t *g, int n)
{
    be_ext5_t *X = &g->ext5;
    int a = X->aim[n];
    static const char *const news[BE_AIM_COUNT] = { "", "sends off a star ship before us", "owns five great works. The world bows", "holds all the trade of the world" };
    X->taker[a] = (uint8_t)(n + 1);
    X->aim[n] = BE_AIM_NONE;
    add_prestige(g, n, 200);
    g->nation[n].gold += 500;
    be_log(g, BE_LOG_BAD, "%s %s", g->nation[n].name, news[a]);
    if (X->join >> n & 1) {                          // we helped, and share it
        X->join &= (uint8_t)~(1u << n);
        end_reached(g, k_end[a], "We share the triumph with our partner");
        return;
    }
    g->decision = BE_D_PLAN_DONE; g->d_a = (uint8_t)n; g->d_b = (uint8_t)a;
}

static void plans_step(be_game_t *g)
{
    be_ext5_t *X = &g->ext5;
    int d = diff(g);
    static const uint8_t pace[BE_DIFF_COUNT] = { 0, 26, 40 };
    for (int n = 1; n < BE_NATIONS; n++) {
        if (X->plan_cd[n]) X->plan_cd[n]--;
        if (!g->nation[n].alive) { X->aim[n] = BE_AIM_NONE; X->join &= (uint8_t)~(1u << n); continue; }
        int a = X->aim[n];
        if (!a) { if (g->month == n && chance(g, 80)) new_aim(g, n); continue; }        // years later they dream again
        if (!can_aim(g, n, a)) {
            if (X->known >> n & 1) be_log(g, BE_LOG_GOOD, "%s gives up its dream of %s", g->nation[n].name, be_aim_name(a));
            X->aim[n] = BE_AIM_NONE;
            continue;
        }
        if ((X->join >> n & 1) && (at_war(g, 0, n) || g->nation[n].rel[0] < 0)) {
            X->join &= (uint8_t)~(1u << n);
            be_log(g, BE_LOG_BAD, "%s no longer wants us in its plan", g->nation[n].name);
        }
        if (X->pause[n]) { X->pause[n]--; continue; }
        if (a != BE_AIM_WORKS) {
            int v = pace[d] * clampi(40 + be_nation_cities(g, n) * 20, 60, 160) / 100;
            if (g->nation[n].war) v = v * 2 / 3;
            if (X->join >> n & 1) v = v * 5 / 4;
            if (a == BE_AIM_TRADE) v = v * (90 + 10 * __builtin_popcount(g->nation[n].pact)) / 100;
            X->pts[n] = (uint16_t)clampi(X->pts[n] + v + rnd(g, 5) - 2, 0, FULL);
        }
        if (g->decision != BE_D_NONE || g->ext.ended == 1) continue;
        int pct = be_aim_pct(g, n);
        if (pct >= 100) { plan_done(g, n); return; }
        if (X->join >> n & 1) continue;
        if (pct >= 70 && !(X->near >> n & 1)) {
            X->near |= (uint8_t)(1u << n); X->told |= (uint8_t)(1u << n); X->known |= (uint8_t)(1u << n);
            g->decision = BE_D_PLAN_NEAR; g->d_a = (uint8_t)n; g->d_b = (uint8_t)a;
            return;
        }
        if (pct >= 25 && !((X->told | X->known) >> n & 1) && chance(g, 60)) {
            X->told |= (uint8_t)(1u << n);
            g->decision = BE_D_RUMOUR; g->d_a = (uint8_t)n; g->d_b = (uint8_t)a;
            return;
        }
    }
}

/* ------------------------------------------------------------------ */
/* the league against the leader                                       */
/* ------------------------------------------------------------------ */
bool be_in_league(const be_game_t *g, int n) { return g->ext5.league >> n & 1; }
static bool would_join(const be_game_t *g, int n)
{
    return g->nation[n].alive && !be_is_vassal(g, n) && !be_is_wed(g, n) && !(g->nation[0].ally >> n & 1) && g->nation[n].rel[0] < 35;
}
static void league_step(be_game_t *g)
{
    be_ext5_t *X = &g->ext5;
    int d = diff(g), n1 = 0, k = 0, them = 0;
    uint8_t mask = 0;
    if (X->league) {
        for (int n = 1; n < BE_NATIONS; n++) {
            if (!(X->league >> n & 1)) continue;
            if (!would_join(g, n) || (X->league_war && !at_war(g, 0, n))) {
                X->league &= (uint8_t)~(1u << n);
                if (g->nation[n].alive) be_log(g, BE_LOG_GOOD, "%s leaves the coalition", g->nation[n].name);
                continue;
            }
            k++; n1 = n; them += be_military_strength(g, n);
        }
        if (k < 2 || (!X->league_war && g->month == 2 && lead(g) < 110)) {
            be_log(g, BE_LOG_GOOD, "The coalition against us falls apart");
            X->league = 0; X->league_war = 0;
            X->league_due = (uint16_t)(g->months + (d == BE_DIFF_HARD ? 96 : 144));
            return;
        }
        if (X->league_war || them * 10 < be_military_strength(g, 0) * 8 || !chance(g, d == BE_DIFF_HARD ? 60 : 35)) return;
        X->league_war = 1;
        be_log(g, BE_LOG_WAR, "The coalition marches against us");
        for (int n = 1; n < BE_NATIONS; n++) if (X->league >> n & 1) declare_war(g, n, 0);
        return;
    }
    if (g->month != 3 || g->months < X->league_due || g->decision != BE_D_NONE || lead(g) < (d == BE_DIFF_HARD ? 125 : 150)) return;
    for (int n = BE_NATIONS - 1; n > 0; n--) if (would_join(g, n)) { mask |= (uint8_t)(1u << n); k++; n1 = n; }
    if (k < 2 || !chance(g, 500)) return;
    g->decision = BE_D_LEAGUE; g->d_a = (uint8_t)n1; g->d_b = mask;
}

/* ------------------------------------------------------------------ */
/* crises: a warning, a hard choice, and what comes of it              */
/* ------------------------------------------------------------------ */
typedef struct { const char *text; const char *opt[2]; } crisis_part_t;     // text: %s = the city; opt: %d = the price
// parts: 0 the warning; 1, 2 the choice after a good and a bad start; 3, 4, 5 the end after 0, 1 or 2 good steps
static const crisis_part_t k_crisis[BE_CRISIS_COUNT][6] = {
    { { 0 } },
    {   // famine
        { "The harvest around %s is thin, and the next one looks worse. The millers already lock their doors.", { "Fill the stores now (-%d gold)", "Wait for rain" } },
        { "The stores are full, but carts of grain vanish on the road to %s. Somebody grows fat on hunger.", { "Let soldiers guard the carts", "Let the council look into it" } },
        { "No rain came. In %s they eat the seed corn, and families walk away with all they own.", { "Open the stores of the army", "Share what there is" } },
        { "Half the houses of %s stand empty. The people who are left ask only one thing: where were you?", { "Give them land and bread (-%d gold)", "Blame the weather" } },
        { "Spring comes to a quiet %s. There are new graves, but the fields are green again.", { "Look after the orphans (-%d gold)", "Back to work" } },
        { "Spring comes, and nobody in %s has starved. Children bring a loaf of bread to your gate.", { "Hold a feast (-%d gold)", "Keep the grain for bad years" } },
    },
    {   // plague
        { "Rats die in the streets of %s. An old doctor says: close the gates tonight, not tomorrow.", { "Close the gates (-%d gold)", "Do not frighten the people" } },
        { "Behind its closed gates %s is hungry and afraid. Young people offer to nurse the sick.", { "Send doctors with them (-%d gold)", "Keep the gates shut" } },
        { "The fever has left %s with the merchants. Two more cities count their dead each morning.", { "Burn the sick houses", "Pray that it passes" } },
        { "The fever stops when there is nobody left to catch it. %s has become a city of locked doors.", { "Build it up again (-%d gold)", "Send settlers from other cities" } },
        { "The fever burns out in %s. Those who lived plant a tree for each name.", { "Plant one with them", "Open the markets at once" } },
        { "The bells of %s ring: a week without a death. Doctors come from every land to learn how.", { "Found a school of medicine (-%d gold)", "Let the people dance" } },
    },
    {   // revolt
        { "In %s they sing songs about you, and not the kind ones. Somebody pays for the printing.", { "Go there and listen (-%d gold)", "Arrest the singers" } },
        { "You hear them out in %s. They want their own judges, and to keep more of their taxes.", { "Grant it (-%d gold)", "Promise to think about it" } },
        { "The singers are martyrs now. %s has closed its gates and flies a flag of its own.", { "Send a friend to talk", "Send the army" } },
        { "%s declares itself free. Its gates are open to whoever will protect it from you.", { "Let it go in peace", "Take it back by force" } },
        { "%s stays with us, for now. The flag is folded, not burned.", { "Send a feast and a judge (-%d gold)", "Leave soldiers there" } },
        { "%s takes its flag down by itself, and sends you bread and salt.", { "Let them choose their governor", "Ask for their young soldiers" } },
    },
};
int be_crisis_part(const be_game_t *g)
{
    const be_ext5_t *X = &g->ext5;
    return X->crisis_step == 0 ? 0 : X->crisis_step == 1 ? (X->crisis_good ? 1 : 2) : 3 + clampi(X->crisis_good, 0, 2);
}
static const crisis_part_t *part_of(const be_game_t *g) { return &k_crisis[g->ext5.crisis < BE_CRISIS_COUNT && g->ext5.crisis ? g->ext5.crisis : 1][be_crisis_part(g)]; }
// the price grows with the realm, or a rich ruler would not notice it
static int crisis_price(const be_game_t *g)
{
    int v = 60 + (int)(be_nation_pop(g, 0) / 150);
    if (diff(g) == BE_DIFF_HARD) v = v * 3 / 2;
    if (g->ext5.crisis_step) v = v * 2 / 3;
    return clampi(v, 40, 600) / 10 * 10;
}
const char *be_crisis_name(int k)
{
    static const char *const n[BE_CRISIS_COUNT] = { "", "The hungry year", "The fever", "The songs of revolt" };
    return k > 0 && k < BE_CRISIS_COUNT ? n[k] : "";
}

// a city leaves us: to a fallen nation that rises again, or to the rival who lives closest
static void break_away(be_game_t *g, int ci)
{
    be_city_t *c = &g->city[ci];
    int to = -1, best = 1 << 30;
    for (int n = 1; n < BE_NATIONS; n++) if (!g->nation[n].alive) { rise_again(g, n, ci); return; }
    for (int i = 0; i < BE_CITIES; i++) {
        const be_city_t *o = &g->city[i];
        if (!o->used || o->owner == BE_PLAYER || o->site != BE_SITE_EARTH) continue;
        int dx = o->x - c->x, dy = o->y - c->y;
        if (dx * dx + dy * dy < best) { best = dx * dx + dy * dy; to = o->owner; }
    }
    if (to < 0) return;
    capture_city(g, ci, to);
    add_mood(c, 35);
    be_log(g, BE_LOG_BAD, "%s leaves us and joins %s", c->name, g->nation[to].name);
}
static void lose_people(be_game_t *g, be_city_t *c, int pct)
{
    int lost = (int)(c->pop * pct / 100);
    c->pop -= lost;
    if (c->pop < 100) c->pop = 100;
    g->died += (uint32_t)lost;
}

static void crisis_step(be_game_t *g)
{
    be_ext5_t *X = &g->ext5;
    if (g->decision != BE_D_NONE || g->ext.ended == 1) return;
    if (X->crisis) {
        const be_city_t *c = &g->city[X->crisis_city % BE_CITIES];
        if (!c->used || c->owner != BE_PLAYER) {     // the city is gone, and its troubles with it
            X->crisis = 0;
            X->crisis_due = (uint16_t)(g->months + 60);
            return;
        }
        if (g->months < X->crisis_due) return;
        g->decision = BE_D_CRISIS; g->d_a = X->crisis_city; g->d_b = X->crisis_step;
        return;
    }
    if (g->months < X->crisis_due) return;
    int ci = random_city_of(g, 0), low = -1;
    if (ci < 0) { X->crisis_due = (uint16_t)(g->months + 24); return; }
    for (int i = 0; i < BE_CITIES; i++)
        if (g->city[i].used && g->city[i].owner == BE_PLAYER && g->city[i].site == BE_SITE_EARTH && (low < 0 || g->city[i].happy < g->city[low].happy)) low = i;
    int kind = 1 + rnd(g, BE_CRISIS_COUNT - 1);
    if (kind == X->crisis_last) kind = 1 + kind % (BE_CRISIS_COUNT - 1);
    if (g->city[low].happy < 40 && rnd(g, 3)) kind = BE_CRISIS_REVOLT;
    if (kind == BE_CRISIS_REVOLT) { if (be_nation_cities(g, 0) < 2) kind = BE_CRISIS_FAMINE; else ci = low; }
    X->crisis = X->crisis_last = (uint8_t)kind;
    X->crisis_city = (uint8_t)ci;
    X->crisis_step = X->crisis_good = 0;
    g->decision = BE_D_CRISIS; g->d_a = (uint8_t)ci; g->d_b = 0;
}

static bool crisis_decide(be_game_t *g, int opt, const char **msg)
{
    be_ext5_t *X = &g->ext5;
    be_nation_t *P = &g->nation[0];
    be_city_t *c = &g->city[X->crisis_city % BE_CITIES];
    int part = be_crisis_part(g), kind = X->crisis, ci = X->crisis_city % BE_CITIES;
    if (!opt && strstr(part_of(g)->opt[0], "%d") && !pay(g, crisis_price(g), msg)) return false;
    if (part < 3) {
        bool good = opt == 0;
        *msg = good ? "It may be enough" : "Let us hope so";
        if (kind == BE_CRISIS_FAMINE && part == 1 && good) P->army -= P->army / 20;
        if (kind == BE_CRISIS_FAMINE && part == 2) { if (good) P->army -= P->army / 8; else realm_mood(g, -5); }
        if (kind == BE_CRISIS_PLAGUE && part == 0) add_mood(c, good ? -6 : 0);
        if (kind == BE_CRISIS_PLAGUE && part == 2) {
            if (good) add_mood(c, -12);
            for (int i = 0; i < BE_CITIES; i++) if (g->city[i].used && g->city[i].owner == BE_PLAYER && g->city[i].site == BE_SITE_EARTH) add_health(&g->city[i], good ? -4 : -10);
        }
        if (kind == BE_CRISIS_REVOLT && part == 0) add_mood(c, good ? 6 : -10);
        if (kind == BE_CRISIS_REVOLT && part == 2) {
            if (good) { good = rnd(g, 100) < 60; add_prestige(g, 0, -15); *msg = good ? "They listen to your friend" : "Your friend is sent away"; }
            else { P->army -= P->army / 10; good = rnd(g, 100) < 45; add_mood(c, -8); *msg = good ? "The gates are forced open" : "The gates hold against us"; }
        }
        X->crisis_good = (uint8_t)(X->crisis_good + good);
        X->crisis_step++;
        X->crisis_due = (uint16_t)(g->months + 3 + rnd(g, 4));
        return true;
    }
    int end = part - 3;
    if (kind == BE_CRISIS_FAMINE) {
        lose_people(g, c, end == 0 ? 22 : end == 1 ? 8 : 0);
        if (end == 0) { P->food /= 2; add_mood(c, opt ? -25 : 5); *msg = opt ? "They will not forget this" : "Slowly, they come back"; }
        else if (end == 1) { add_mood(c, opt ? -4 : 12); *msg = opt ? "The ploughs go out" : "They call you mother and father"; }
        else if (opt) { P->food += 350; *msg = "+350 food"; }
        else { realm_mood(g, 7); add_prestige(g, 0, 25); g->celebrate = 2; *msg = "There is bread for all"; }
    } else if (kind == BE_CRISIS_PLAGUE) {
        lose_people(g, c, end == 0 ? 25 : end == 1 ? 9 : 2);
        if (end == 0) {
            for (int i = 0; i < BE_CITIES; i++) if (i != ci && g->city[i].used && g->city[i].owner == BE_PLAYER && g->city[i].site == BE_SITE_EARTH) lose_people(g, &g->city[i], 7);
            if (opt) { c->pop += 200; realm_mood(g, -5); *msg = "Strangers move into the houses"; } else { add_health(c, 25); add_mood(c, 10); *msg = "New roofs, new hope"; }
        } else if (end == 1) { if (opt) { P->gold += 80; add_health(c, -6); *msg = "+80 gold"; } else { add_mood(c, 10); *msg = "A small green wood grows"; } }
        else if (opt) { add_mood(c, 15); g->celebrate = 2; *msg = "They dance until morning"; }
        else { if (c->lvl[BE_B_HOSPITAL] < 9) c->lvl[BE_B_HOSPITAL]++; P->science += 200; unlock(g, 19); *msg = "+200 science, a new hospital"; }
    } else {
        if (end == 0) {
            bool held = opt && rnd(g, 100) < 50;
            if (opt) { P->army -= P->army / 4; lose_people(g, c, 12); }
            if (held) { add_mood(c, -20); *msg = "It is ours, and it hates us"; }
            else if (be_nation_cities(g, 0) > 1) { break_away(g, ci); if (!opt) add_prestige(g, 0, 15); *msg = opt ? "Our army turns back" : "Its people wave goodbye"; }
            else { P->gold /= 2; *msg = "They take half the treasury"; }
        } else if (end == 1) { add_mood(c, opt ? -6 : 16); if (opt) P->gold = P->gold > 60 ? P->gold - 60 : 0; *msg = opt ? "Quiet streets, for now" : "They raise a glass to you"; }
        else if (opt) { P->army += 80 + P->army / 10; *msg = "The army grows"; }
        else { add_mood(c, 20); add_prestige(g, 0, 25); *msg = "They choose well"; }
    }
    static const char *const how[3] = { "ends badly", "is over", "ends well" };
    be_log(g, end ? BE_LOG_GOOD : BE_LOG_BAD, "%s in %s %s", be_crisis_name(kind), c->name, how[end]);
    X->crisis = 0; X->crisis_step = X->crisis_good = 0;
    X->crisis_n = (uint8_t)clampi(X->crisis_n + 1, 0, 250);
    X->crisis_due = (uint16_t)(g->months + (diff(g) == BE_DIFF_HARD ? 64 : 108) + rnd(g, 42));
    return true;
}

/* ------------------------------------------------------------------ */
/* each month                                                          */
/* ------------------------------------------------------------------ */
int be_leaving_city(const be_game_t *g)
{
    int worst = -1;
    for (int i = 0; i < BE_CITIES; i++)
        if (g->city[i].used && g->city[i].owner == BE_PLAYER && g->ext5.neglect[i] >= 5 && (worst < 0 || g->ext5.neglect[i] > g->ext5.neglect[worst])) worst = i;
    return worst;
}
static void neglect_step(be_game_t *g)
{
    int limit = diff(g) == BE_DIFF_HARD ? 26 : 20;
    for (int i = 0; i < BE_CITIES; i++) {
        be_city_t *c = &g->city[i];
        uint8_t *k = &g->ext5.neglect[i];
        if (!c->used || c->owner != BE_PLAYER || c->site != BE_SITE_EARTH || be_nation_cities(g, 0) < 2) { *k = 0; continue; }
        if (c->happy >= limit) { if (*k) --*k; continue; }
        if (++*k == 5) be_log(g, BE_LOG_BAD, "%s talks about leaving our realm", c->name);
        if (*k >= 18) { *k = 0; break_away(g, i); }
    }
}
// rivals look at our walls once a year
static void envy_step(be_game_t *g)
{
    int us = be_military_strength(g, 0);
    if (g->months < 120) return;                     // time to build a wall first
    for (int n = 1; n < BE_NATIONS; n++) {
        if (!g->nation[n].alive || at_war(g, 0, n) || be_is_vassal(g, n) || be_is_wed(g, n) || (g->nation[0].ally >> n & 1)) continue;
        if (us * 10 < be_military_strength(g, n) * (diff(g) == BE_DIFF_HARD ? 8 : 7)) rel_add(g, n, 0, diff(g) == BE_DIFF_HARD ? -22 : -7);
    }
}

void peril_step(be_game_t *g)
{
    be_ext5_t *X = &g->ext5;
    if (!diff(g) || be_nation_cities(g, 0) == 0) return;
    int32_t gov, thief;
    be_realm_costs(g, &gov, &thief);
    g->nation[0].gold -= gov + thief;
    if (g->nation[0].gold < 0) g->nation[0].gold = 0;
    X->stolen += (uint32_t)thief;
    if (g->month == 11) {
        if (X->stolen > 100) be_log(g, BE_LOG_BAD, "Thieves and governors took %ld gold this year", (long)X->stolen);
        X->stolen = 0;
        envy_step(g);
    }
    neglect_step(g);
    plans_step(g);
    league_step(g);
    crisis_step(g);
}

/* ------------------------------------------------------------------ */
/* questions                                                           */
/* ------------------------------------------------------------------ */
bool is_peril_decision(int d) { return d >= BE_D_RUMOUR && d <= BE_D_CRISIS; }

static int plan_price(const be_game_t *g) { return clampi(80 + (int)(be_nation_pop(g, 0) / 200), 80, 400) / 10 * 10; }

bool peril_text(const be_game_t *g, char *buf, size_t n)
{
    const be_nation_t *T = &g->nation[g->d_a % BE_NATIONS];
    const char *title = be_leader_title(g->era, T->leader_trait);
    int a = g->d_b % BE_AIM_COUNT;
    static const char *const near[BE_AIM_COUNT] = { "",
        "The %s has a star ship on its stocks, and it is almost finished. If it leaves first, nobody will remember ours.",
        "The %s builds one great work after the other. A few more, and the world will only look at them.",
        "Nearly every coin in the world now passes through the %s. Soon their merchants will set all the prices.",
    };
    static const char *const done[BE_AIM_COUNT] = { "",
        "A new star climbs over the %s: their star ship has left. Our children wave at it. That road is closed to us now.",
        "The %s owns five great works. Travellers no longer stop in our cities. That road is closed to us now.",
        "All the trade of the world belongs to the %s. Our merchants ask them for work. That road is closed to us now.",
    };
    switch (g->decision) {
    case BE_D_RUMOUR: snprintf(buf, n, "Merchants whisper: %s %s of %s has a great plan, and pays people to be silent about it.", title, T->leader, T->name); return true;
    case BE_D_PLAN_NEAR: snprintf(buf, n, near[a], T->name); return true;
    case BE_D_PLAN_DONE: snprintf(buf, n, done[a], T->name); return true;
    case BE_D_LEAGUE: {
        int o = 0;
        for (int k = BE_NATIONS - 1; k > 0; k--) if ((g->d_b >> k & 1) && k != g->d_a) o = k;
        snprintf(buf, n, "We have grown too strong for them. The %s and the %s sign a paper at night: a coalition against us.", T->name, g->nation[o].name);
        return true;
    }
    case BE_D_CRISIS: snprintf(buf, n, part_of(g)->text, g->city[g->ext5.crisis_city % BE_CITIES].name); return true;
    default: return false;
    }
}
const char *peril_option(const be_game_t *g, int opt)
{
    static char say[48];
    int price = plan_price(g);
    switch (g->decision) {
    case BE_D_RUMOUR: snprintf(say, sizeof(say), "Find out what it is (-%d gold)", price / 2); return opt ? "Let them dream" : say;
    case BE_D_PLAN_NEAR: snprintf(say, sizeof(say), "Send people to stop it (-%d gold)", price); return opt ? "We will be faster" : say;
    case BE_D_PLAN_DONE: return opt ? "Work harder than ever" : "Send them our best wishes";
    case BE_D_LEAGUE: snprintf(say, sizeof(say), "Split them with gold (-%d gold)", price * 2); return opt ? "Let them come" : say;
    case BE_D_CRISIS: snprintf(say, sizeof(say), part_of(g)->opt[0], crisis_price(g)); return opt ? part_of(g)->opt[1] : say;
    default: return NULL;
    }
}
bool peril_decide(be_game_t *g, int opt, const char **msg)
{
    be_ext5_t *X = &g->ext5;
    int n = g->d_a % BE_NATIONS, price = plan_price(g);
    be_nation_t *T = &g->nation[n];
    switch (g->decision) {
    case BE_D_RUMOUR:
        if (opt) { *msg = "The whispers go on"; break; }
        if (!pay(g, price / 2, msg)) return false;
        X->known |= (uint8_t)(1u << n);
        be_log(g, BE_LOG_INFO, "%s dreams of %s", T->name, be_aim_name(X->aim[n]));
        *msg = "Now we know. See Rivals";
        break;
    case BE_D_PLAN_NEAR:
        if (opt) { g->nation[0].science += 100; *msg = "The scholars work at night"; break; }
        if (!pay(g, price, msg)) return false;
        if (rnd(g, 100) < 60) { plan_delay(g, n, 12, true); be_log(g, BE_LOG_GOOD, "A fire sets back the plan of %s", T->name); *msg = "A fire, and nobody saw a thing"; }
        else { rel_add(g, n, 0, -30); be_log(g, BE_LOG_BAD, "%s catches our people at its works", T->name); *msg = "Our people are caught"; }
        break;
    case BE_D_PLAN_DONE:
        if (opt) { realm_mood(g, -5); g->nation[0].science += 300; *msg = "+300 science"; }
        else { rel_add(g, n, 0, 25); *msg = "They are surprised, and pleased"; }
        break;
    case BE_D_LEAGUE:
        if (opt == 0) {
            if (!pay(g, price * 2, msg)) return false;
            for (int k = 1; k < BE_NATIONS; k++) if (g->d_b >> k & 1) rel_add(g, k, 0, 12);
            X->league_due = (uint16_t)(g->months + 84);
            *msg = "They no longer trust each other";
            break;
        }
        X->league = g->d_b; X->league_war = 0;
        for (int a = 1; a < BE_NATIONS; a++) {
            if (!(X->league >> a & 1)) continue;
            rel_add(g, a, 0, -20);
            g->nation[a].pact &= (uint8_t)~1u; g->nation[0].pact &= (uint8_t)~(1u << a);
            for (int b = 1; b < BE_NATIONS; b++) {
                if (b == a || !(X->league >> b & 1)) continue;
                if (at_war(g, a, b)) make_peace(g, a, b);
                g->nation[a].ally |= (uint8_t)(1u << b);
                rel_add(g, a, b, 30);
            }
        }
        be_log(g, BE_LOG_WAR, "A coalition forms against us");
        *msg = "Look to our walls";
        break;
    case BE_D_CRISIS: return crisis_decide(g, opt, msg);
    default: break;
    }
    return true;
}
