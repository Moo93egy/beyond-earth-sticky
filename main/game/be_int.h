// Beyond Earth - what the parts of the simulation share: be_sim.c, be_rival.c and be_age.c. Not for the screens.
#pragma once
#include "be_sim.h"

static inline int p2(int v) { return v * v; }
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// be_sim.c
int rnd(be_game_t *g, int n);                        // 0 .. n - 1
bool chance(be_game_t *g, int per_mille);
bool pay(be_game_t *g, int32_t gold, const char **msg);
void rel_add(be_game_t *g, int a, int b, int d);     // what a thinks of b
void declare_war(be_game_t *g, int a, int b);
void make_peace(be_game_t *g, int a, int b);
void capture_city(be_game_t *g, int ci, int to);
void unlock(be_game_t *g, int achievement);
void echo_add(be_game_t *g, int kind, int a, int b, int min_years, int max_years);
void kill_citizen(be_game_t *g, int i, const char *why);
int player_city_random(be_game_t *g);
int random_city_of(be_game_t *g, int n);
int new_family(be_game_t *g, int city, int trade);
int new_citizen(be_game_t *g, int fam, int city, int age);
void make_city_name(be_game_t *g, char *out);
const char *random_name(be_game_t *g);
static inline void add_prestige(be_game_t *g, int n, int d) { g->nation[n].prestige = (uint16_t)clampi(g->nation[n].prestige + d, 0, 60000); }
static inline void add_mood(be_city_t *c, int d) { c->happy = (uint8_t)clampi(c->happy + d, 0, 100); }
static inline void add_health(be_city_t *c, int d) { c->health = (uint8_t)clampi(c->health + d, 0, 100); }
static inline bool at_war(const be_game_t *g, int a, int b) { return (g->nation[a].war >> b) & 1; }
void realm_mood(be_game_t *g, int d);                // in all our cities

// be_rival.c: rivals who come to us. Each works like its namesake in be_sim.c.
void rivals_step(be_game_t *g);
bool rival_text(const be_game_t *g, char *buf, size_t n);              // false: not a decision of this file
const char *rival_option(const be_game_t *g, int opt);                 // NULL: not of this file
bool rival_decide(be_game_t *g, int opt, const char **msg);            // false: can't pay
bool is_rival_decision(int d);

void rise_again(be_game_t *g, int n, int ci);        // a fallen nation gets a city back

// be_peril.c: difficulty, plans of the rivals, league, crises
void peril_step(be_game_t *g);
void plan_delay(be_game_t *g, int n, int months, bool damage);
bool peril_text(const be_game_t *g, char *buf, size_t n);
const char *peril_option(const be_game_t *g, int opt);
bool peril_decide(be_game_t *g, int opt, const char **msg);
bool is_peril_decision(int d);

// be_trip.c: journeys
void trip_step(be_game_t *g);
void trip_flight(be_game_t *g, int mission, int commander);            // a crew has just left
bool trip_holds(const be_game_t *g, int mission);                      // it can't land yet
void trip_rocket_ready(be_game_t *g, bool crew, bool first);
bool is_trip_decision(int d);
bool trip_text(const be_game_t *g, char *buf, size_t n);
const char *trip_option(const be_game_t *g, int opt);
int trip_answer(be_game_t *g, int opt, const char **msg);              // 0 can't be paid, 1 done, 2 another question follows

// be_house.c: rulers, twists, promises, memories, scars
enum { BE_HP_FOOD = 0, BE_HP_GOLD, BE_HP_SCI, BE_HP_METAL, BE_HP_ARMY };
int house_pct(const be_game_t *g, int n, int what);  // 100 = as usual
int house_mood(const be_game_t *g, int n);
int house_health(const be_game_t *g);
int house_luck(const be_game_t *g);                  // for the chances on a journey
bool house_builds(const be_game_t *g);               // one more month of work on a great work
void house_burnt(be_game_t *g, int city);
bool city_ruin(be_game_t *g, int city);              // false: it is their last one
void deed(be_game_t *g, int kind, int a, int b, const char *name);
void house_step(be_game_t *g);
bool is_house_decision(int d);
bool house_text(const be_game_t *g, char *buf, size_t n);
const char *house_option(const be_game_t *g, int opt);
int house_options(const be_game_t *g);
void house_hint(const be_game_t *g, int opt, char *buf, size_t n);
int house_answer(be_game_t *g, int opt, const char **msg);             // 0 can't be paid
bool apply_fx(be_game_t *g, const be_tale_ch_t *ch, int opt, int city, const char **msg);          // be_sim.c

int32_t defenders(const be_game_t *g, int ci);       // be_sim.c, for be_war.c
int attack_bonus(const be_game_t *g, int att);
int defend_bonus(const be_game_t *g, int def);
int win_chance(int64_t a, int64_t d);
int nearest_city_of(const be_game_t *g, int n, int to);
void battle_fx(be_game_t *g, int att, int ci, bool win);

// be_war.c: our wars, and theirs against us
void war_step(be_game_t *g);
bool war_invade(be_game_t *g, int n, int ci);
bool is_war_decision(int d);
void war_text(const be_game_t *g, char *buf, size_t n);
const char *war_option(const be_game_t *g, int opt);
int war_options(const be_game_t *g);
void war_hint(const be_game_t *g, int opt, char *buf, size_t n);
int war_answer(be_game_t *g, int opt, const char **msg);
#define BE_D_HOLD 255                                // not a question: nobody may ask one now
static inline bool quiet(const be_game_t *g) { return g->months < g->ext8.quiet; }

// be_age.c: ages, more events, endings
void ages_step(be_game_t *g);
void ages_new(be_game_t *g, int months);             // the next age begins after about this time
bool age_event(be_game_t *g, int decision, int city);                  // true if it can happen now
bool age_text(const be_game_t *g, char *buf, size_t n);
const char *age_option(const be_game_t *g, int opt);
bool age_decide(be_game_t *g, int opt, const char **msg);
bool is_age_decision(int d);
void end_reached(be_game_t *g, int end, const char *news);
void ends_step(be_game_t *g);
