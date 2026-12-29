// Beyond Earth for the reTerminal Sticky - the screens. Original code, MIT licence.
#include "st_ui.h"
#include "be_art.h"
#include "be_paint.h"
#include "st_art.h"
#include "st_scene.h"
#include <stdio.h>
#include <string.h>

#define HEAD_H 52
#define NEAR 4                   // pixels around a button that still count: half the gap between two rows
#define SMALL_H 21           // line heights
#define BODY_H 26

static st_hits_t *s_hits;
static const mv_view_t *s_v;

/* ---------------- parts ---------------- */
static void hit(int x, int y, int w, int h, int kind, int a, int b)
{
    if (s_hits->n >= ST_HITS) return;
    s_hits->hit[s_hits->n++] = (st_hit_t){ (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h,
        { .kind = (uint8_t)kind, .screen = (uint8_t)s_v->screen, .a = (int16_t)a, .b = (int16_t)b } };
}
static void centred(int x, int y, int w, const st_font_t *f, const char *s, int grey)
{
    int tw = st_text_width(f, s);
    st_text_fit(x + p_max((w - tw) / 2, 0), y, w, f, s, grey);
}
static void button(int x, int y, int w, int h, const char *label, bool black)
{
    if (black) st_round(x, y, w, h, 10, ST_BLACK);
    else { st_round(x, y, w, h, 10, ST_WHITE); st_box(x, y, w, h, 10, 3, ST_BLACK); }
    centred(x + 6, y + (h - st_font_bold.height) / 2, w - 12, &st_font_bold, label, black ? ST_WHITE : ST_BLACK);
}
static void arrow(int cx, int cy, int size, int dir, int grey)     // dir: 0 left, 1 right, 2 up, 3 down
{
    int s = size;
    if (dir == 0) st_triangle(cx + s / 2, cy - s, cx + s / 2, cy + s, cx - s / 2, cy, grey);
    else if (dir == 1) st_triangle(cx - s / 2, cy - s, cx - s / 2, cy + s, cx + s / 2, cy, grey);
    else if (dir == 2) st_triangle(cx - s, cy + s / 2, cx + s, cy + s / 2, cx, cy - s / 2, grey);
    else st_triangle(cx - s, cy - s / 2, cx + s, cy - s / 2, cx, cy + s / 2, grey);
}
static void bar(int x, int y, int w, int h, int pct)
{
    st_box(x, y, w, h, 0, 2, ST_BLACK);
    st_fill(x + 2, y + 2, w - 4, h - 4, ST_WHITE);
    st_fill(x + 3, y + 3, (w - 6) * p_clamp(pct, 0, 100) / 100, h - 6, ST_BLACK);
}
static int nation_of(int color) { return color >= MV_C_N0 && color <= MV_C_N3 ? color - MV_C_N0 : -1; }

static void header(const be_game_t *g, const mv_nav_t *nav, const mv_view_t *v)
{
    int x = 14;
    if (v->can_back) {
        arrow(30, 25, 13, 0, ST_BLACK);
        st_fill(34, 22, 18, 7, ST_BLACK);
        st_fill(70, 8, 2, 34, ST_BLACK);
        hit(0, 0, 76, HEAD_H + 4, MV_IN_BACK, 0, 0);
        x = 84;
    }
    char date[40], right[80];
    snprintf(date, sizeof(date), "%s %d", be_month_name(g->month), g->year);
    bool clock = v->is_map || (v->is_scene && !v->scene_menu), modal = v->screen == MV_DECISION || v->screen == MV_ENDING || v->screen == MV_GAMEOVER;
    snprintf(right, sizeof(right), "%s", date);
    if (v->is_map) snprintf(right, sizeof(right), "Gold %d   Metal %d", (int)g->nation[0].gold, (int)g->nation[0].metal);
    else if (!clock && !modal) {
        char a[12], b[12];
        art_fmt_num(a, sizeof(a), g->nation[0].gold);
        art_fmt_num(b, sizeof(b), g->nation[0].metal);
        snprintf(right, sizeof(right), "Gold %s   Metal %s", a, b);
    }
    be_era_text(g->era, right, sizeof(right));
    int end = modal ? 790 : clock ? 596 : 734;
    if (nav->battery >= 0) {                                 // a small battery, always at the same place in the bar
        end -= 40;
        st_box(end, 17, 32, 17, 2, 2, ST_BLACK);
        st_fill(end + 32, 22, 3, 7, ST_BLACK);
        st_fill(end + 4, 21, 24 * p_clamp(nav->battery, 4, 100) / 100, 9, ST_BLACK);
        end -= 10;
    }
    int rw = st_text_width(&st_font_small, right);
    st_text(end - rw - 4, 16, &st_font_small, right, ST_BLACK);
    st_text_fit(x, 6, end - rw - 20 - x, &st_font_title, v->is_map ? date : v->title, ST_BLACK);
    if (clock) {
        static const char *const name[4] = { "Paused", "Month", "Season", "Year" };
        st_round(600, 5, 130, 41, 8, nav->speed ? ST_WHITE : ST_BLACK);
        st_box(600, 5, 130, 41, 8, 2, ST_BLACK);
        if (!nav->speed) { st_fill(613, 16, 5, 19, ST_WHITE); st_fill(622, 16, 5, 19, ST_WHITE); }
        else for (int i = 0; i < nav->speed; i++) arrow(614 + i * 10, 25, 8, 1, ST_BLACK);
        st_text(nav->speed ? 632 + (nav->speed - 1) * 4 : 638, 15, &st_font_small_bold, name[nav->speed], nav->speed ? ST_BLACK : ST_WHITE);
        hit(594, 0, 142, HEAD_H + 4, MV_IN_SPEED, 0, 0);
    }
    if (!modal) {
        st_disc(767, 25, 18, ST_BLACK);
        st_disc(767, 25, 15, ST_WHITE);
        centred(757, 12, 21, &st_font_bold, "?", ST_BLACK);
        hit(738, 0, 62, HEAD_H + 4, MV_IN_HELP, 0, 0);
    }
    st_fill(0, HEAD_H - 2, ST_W, 2, ST_BLACK);
}

/* ---------------- rows ---------------- */
static const st_font_t *row_font(const mv_row_t *r) { return r->kind == MV_ROW_ACTION || r->color == MV_C_N0 ? &st_font_bold : &st_font_body; }
enum { ICON = 36, ICON_W = ICON + 12 };
static int text_space(const mv_row_t *r, int w)              // for the label of an order or a number row
{
    int tw = w - (r->kind == MV_ROW_ACTION ? 32 : 16) - (r->icon ? ICON_W : 0);
    if (r->bar >= 0) return tw - w * 2 / 5 - 52;
    if (r->value[0]) tw -= st_text_width(&st_font_bold, r->value) + 14;
    return nation_of(r->color) >= 0 ? tw - 26 : tw;
}
static int more_lines(const mv_row_t *r, int w)              // a long label goes on in further lines
{
    return st_text_wrap(0, 0, text_space(r, w), BODY_H, 0, row_font(r), r->text, 0, false) - 1;
}

static int row_height(const mv_row_t *r, int w)
{
    switch (r->kind) {
    case MV_ROW_HEAD: return 38;
    case MV_ROW_INFO: return 6 + BODY_H * st_text_wrap(0, 0, w - 16, BODY_H, 0, &st_font_body, r->text, 0, false)
                             + (r->hint[0] ? SMALL_H * st_text_wrap(0, 0, w - 16, SMALL_H, 0, &st_font_small, r->hint, 0, false) : 0);
    case MV_ROW_ACTION: {
        int h = 26 + BODY_H;
        if (r->hint[0]) h = 20 + BODY_H + SMALL_H * st_text_wrap(0, 0, w - 32 - (r->icon ? ICON_W : 0), SMALL_H, 0, &st_font_small, r->hint, 0, false);
        return p_max(h, 56) + more_lines(r, w) * BODY_H + 8;                             // 8: gap to the next one
    }
    default: return more_lines(r, w) * BODY_H + (r->hint[0] ? BODY_H + 6 + SMALL_H * st_text_wrap(0, 0, w - 16, SMALL_H, 0, &st_font_small, r->hint, 0, false) : BODY_H + 8);
    }
}

static void draw_row(const mv_row_t *r, int x, int y, int w)
{
    int h = row_height(r, w), fg = ST_BLACK, n = nation_of(r->color);
    if (r->kind == MV_ROW_HEAD) {
        st_text_fit(x + 2, y + 8, w - 4, &st_font_bold, r->text, ST_BLACK);
        st_fill(x, y + 34, w, 2, ST_BLACK);
        return;
    }
    if (r->kind == MV_ROW_INFO) {
        int k = st_text_wrap(x + 8, y + 2, w - 16, BODY_H, 0, &st_font_body, r->text, ST_BLACK, true);
        if (r->hint[0]) st_text_wrap(x + 8, y + 2 + k * BODY_H, w - 16, SMALL_H, 0, &st_font_small, r->hint, ST_BLACK, true);
        return;
    }
    bool action = r->kind == MV_ROW_ACTION, dim = r->color == MV_C_DIM;
    int tx = x + 8, ty = y + 3, tw = w - 16;
    if (action) {
        h -= 8;
        if (r->armed) { st_round(x, y, w, h, 8, ST_BLACK); fg = ST_WHITE; }
        else if (dim) st_dashed_box(x, y, w, h);
        else st_box(x, y, w, h, 8, r->color == MV_C_BAD ? 4 : 2, ST_BLACK);
        hit(x, y, w, h, MV_IN_ROW, r->act, r->arg);
        tx = x + 16; tw = w - 32;
        if (r->icon) { st_art_icon(x + 12, y + (h - ICON) / 2, ICON, r->icon, r->armed); tx += ICON_W; tw -= ICON_W; }
        ty = y + (r->hint[0] ? 9 : (h - BODY_H * (1 + more_lines(r, w))) / 2 + 1);
    }
    int hx = tx;
    const char *value = r->value;
    if (r->color == MV_C_ACCENT && s_v->screen == MV_RESEARCH && action) value = "AIM";
    if (r->bar >= 0) {                                       // label, bar, number
        int bw = w * 2 / 5, nw = 44;
        st_text_wrap(tx, ty, text_space(r, w), BODY_H, 0, &st_font_body, r->text, fg, true);
        bar(x + w - 8 - nw - bw, ty + 5, bw, 16, r->bar);
        int vw = st_text_width(&st_font_small_bold, value);
        st_text(x + w - 6 - vw, ty + 3, &st_font_small_bold, value, fg);
    } else {
        int vw = value[0] ? st_text_width(&st_font_bold, value) : 0, vx = tx + tw - vw;
        if (vw) {
            if (r->vcolor == MV_C_BAD && !r->armed) { st_round(vx - 7, ty - 1, vw + 14, BODY_H + 2, 5, ST_BLACK); st_text(vx, ty, &st_font_bold, value, ST_WHITE); }
            else st_text(vx, ty, &st_font_bold, value, fg);
            tw -= vw + 14;
        }
        if (n >= 0) { st_scene_marker(tx + 8, ty + 13, 7, n); tx += 26; tw -= 26; }
        st_text_wrap(tx, ty, tw, BODY_H, 0, row_font(r), r->text, fg, true);
    }
    if (r->hint[0]) st_text_wrap(hx, ty + BODY_H * (1 + more_lines(r, w)), x + w - (action ? 16 : 8) - hx, SMALL_H, 0, &st_font_small, r->hint, fg, true);
}

// Puts the rows into columns, then the columns on pages. Returns the pages. A headline stays with what follows it.
static int layout(const mv_view_t *v, int x, int y0, int y1, int w, int cols, int gap, int page)
{
    int col = 0, y = y0;
    for (int i = 0; i < v->n_rows; i++) {
        const mv_row_t *r = &v->rows[i];
        int h = row_height(r, w), need = h - (r->kind == MV_ROW_ACTION ? 8 : 0);
        if (r->kind == MV_ROW_HEAD && i + 1 < v->n_rows) need = h + row_height(&v->rows[i + 1], w) - (v->rows[i + 1].kind == MV_ROW_ACTION ? 8 : 0);
        if (y + need > y1 && y > y0) { col++; y = y0; }
        if (page >= 0 && col / cols == page) draw_row(r, x + col % cols * (w + gap), y, w);
        y += h;
    }
    return col / cols + 1;
}

static int page_of(st_ui_t *ui, const mv_view_t *v)
{
    int d = p_clamp(v->depth, 0, MV_DEPTH - 1);
    if (ui->at[d].screen != v->screen || ui->at[d].arg != v->arg) { ui->at[d].screen = (uint8_t)v->screen; ui->at[d].arg = (int16_t)v->arg; ui->at[d].page = 0; }
    ui->at[d].page = (int16_t)p_clamp(ui->at[d].page, 0, p_max(ui->pages - 1, 0));
    return ui->at[d].page;
}

static void rows(st_ui_t *ui, const mv_view_t *v, int x, int y0, int w, int cols, int gap)
{
    enum { BOTTOM = 474, FOOT = 428 };
    ui->pages = layout(v, x, y0, BOTTOM, w, cols, gap, -1);
    if (ui->pages > 1) ui->pages = layout(v, x, y0, FOOT - 4, w, cols, gap, -1);
    int page = page_of(ui, v), all = cols * w + (cols - 1) * gap;
    layout(v, x, y0, ui->pages > 1 ? FOOT - 4 : BOTTOM, w, cols, gap, page);
    if (ui->pages < 2) return;
    int bw = p_min(all / 3, 190);
    char t[24];
    snprintf(t, sizeof(t), "%d of %d", page + 1, ui->pages);
    centred(x + bw, FOOT + 12, all - 2 * bw, &st_font_body, t, ST_BLACK);
    for (int k = 0; k < 2; k++) {
        int bx = k ? x + all - bw : x;
        if (k ? page + 1 >= ui->pages : !page) continue;
        st_round(bx, FOOT, bw, 48, 10, ST_BLACK);
        arrow(k ? bx + bw - 26 : bx + 26, FOOT + 24, 11, k, ST_WHITE);
        centred(k ? bx + 6 : bx + 40, FOOT + 12, bw - 46, &st_font_bold, k ? "Next" : "Back", ST_WHITE);
        hit(bx, FOOT - 2, bw, 54, ST_IN_PAGE, k ? 1 : -1, 0);
    }
    s_hits->pages = true;
}

/* ---------------- screens ---------------- */
static void map_screen(st_ui_t *ui, const be_game_t *g, const mv_view_t *v)
{
    enum { CX = 556, CW = 236 };
    st_scene_map(0, HEAD_H, g, v->sel_city, st_scene_day(ui->day));
    hit(0, HEAD_H + 4, ST_MAP_W, ST_MAP_H - 4, MV_IN_SCENE, 0, 0);
    st_fill(ST_MAP_W, HEAD_H, 2, ST_H - HEAD_H, ST_BLACK);
    st_fill(0, HEAD_H + ST_MAP_H, ST_MAP_W, 2, ST_BLACK);

    // the realm at the right
    st_scene_marker(CX + 9, 74, 8, 0);
    st_text_fit(CX + 26, 61, CW - 26, &st_font_bold, g->nation[0].name, ST_BLACK);
    char goal[64], t[64];
    int pct, y = 92;
    be_goal(g, goal, sizeof(goal), &pct);
    be_era_text(g->era, goal, sizeof(goal));
    y += SMALL_H * st_text_wrap(CX, y, CW, SMALL_H, 2, &st_font_small, goal, ST_BLACK, true);
    bar(CX, y + 5, CW - 50, 16, pct);
    snprintf(t, sizeof(t), "%d%%", pct);
    st_text(CX + CW - 42, y + 3, &st_font_small_bold, t, ST_BLACK);
    y += 34;
    static const char *const what[3] = { "People", "Army", "Food a month" };
    for (int k = 0; k < 3; k++, y += 27) {
        int32_t val;
        int rank = art_stat_rank(g, k, &val);
        art_fmt_num(t, sizeof(t), val);
        st_text(CX, y + 3, &st_font_small, what[k], ST_BLACK);
        int w = st_text_width(&st_font_bold, t);
        st_text(CX + CW - 44 - w, y, &st_font_bold, t, ST_BLACK);
        snprintf(t, sizeof(t), "#%d", rank);
        if (rank == 1) { st_round(CX + CW - 34, y + 1, 34, 23, 5, ST_BLACK); st_text(CX + CW - 28, y + 4, &st_font_small_bold, t, ST_WHITE); }
        else st_text(CX + CW - 28, y + 4, &st_font_small, t, ST_BLACK);
    }
    bool urgent;
    char advice[120];
    snprintf(advice, sizeof(advice), "%s", be_advice(g, &urgent));
    be_era_text(g->era, advice, sizeof(advice));
    int lines = st_text_wrap(0, 0, CW - 20, BODY_H, 4, &st_font_body, advice, 0, false), ay = y + 10;
    st_round(CX, ay, CW, lines * BODY_H + 16, 6, urgent ? ST_BLACK : ST_WHITE);
    if (!urgent) st_box(CX, ay, CW, lines * BODY_H + 16, 6, 1, ST_BLACK);
    st_text_wrap(CX + 10, ay + 7, CW - 20, BODY_H, 4, &st_font_body, advice, urgent ? ST_WHITE : ST_BLACK, true);
    button(CX, 402, CW, 70, "Your realm", true);
    hit(ST_MAP_W + 4, 394, 256, 86, MV_IN_REALM, 0, 0);

    // below the map: the picked city, or the news
    int top = HEAD_H + ST_MAP_H + 6;
    if (v->sel_city >= 0) {
        int n = g->city[v->sel_city].owner;
        st_scene_marker(16, top + 11, 7, n);
        st_text_fit(34, top - 2, 350, &st_font_bold, v->info[0], ST_BLACK);
        st_text_fit(10, top + 22, 380, &st_font_small, v->info[1], ST_BLACK);
        st_text_fit(10, top + 41, 380, &st_font_small, v->info[2], ST_BLACK);
        const be_log_t *l = be_log_get(g, 0);
        char text[BE_LOG_TEXT + 16];
        snprintf(text, sizeof(text), "%s", l ? l->text : "");
        be_era_text(g->era, text, sizeof(text));
        st_text_fit(10, top + 60, ST_MAP_W - 20, &st_font_small, text, ST_BLACK);
        button(400, top + 1, 132, 56, "Visit", false);
    } else {
        for (int i = 0; i < 4; i++) {
            const be_log_t *l = be_log_get(g, i);
            if (!l) break;
            char text[BE_LOG_TEXT + 16];
            snprintf(text, sizeof(text), "%d  %s", l->year, l->text);
            be_era_text(g->era, text, sizeof(text));
            st_text_fit(10, top + i * 19, ST_MAP_W - 20, i ? &st_font_small : &st_font_small_bold, text, ST_BLACK);
        }
    }
    hit(0, HEAD_H + ST_MAP_H, ST_MAP_W, 86, MV_IN_CARD, 0, 0);
}

static void card(const be_game_t *g, const mv_view_t *v, int w, bool bars)
{
    int x = 14, y = HEAD_H + ST_TOWN_H;                       // 356
    st_fill(0, y, w, ST_H - y, ST_WHITE);
    st_fill(0, y, w, 2, ST_BLACK);
    if (v->focus >= 0) { st_scene_face(14, y + 18, g, v->focus); x = 118; }
    int tw = (bars ? 460 : w - 8) - x;
    st_text_fit(x, y + 10, tw, &st_font_bold, v->info[0], ST_BLACK);
    for (int i = 1; i < 4; i++) {
        if (v->focus >= 0 && i == 3 && bars) break;           // the bars say it
        st_text_wrap(x, y + 14 + i * 22, tw, SMALL_H, i == 3 ? 2 : 1, &st_font_small, v->info[i], ST_BLACK, true);
    }
    if (!bars) return;
    static const char *const need[2][3] = { { "Mood", "Health", "" }, { "Food", "Health", "Mood" } };
    int val[3] = { g->city[v->scene_city].happy, g->city[v->scene_city].health, 0 };
    if (v->focus >= 0) { val[0] = g->cit[v->focus].food; val[1] = g->cit[v->focus].health; val[2] = g->cit[v->focus].mood; }
    for (int k = 0; k < (v->focus >= 0 ? 3 : 2); k++) {
        int by = y + 16 + k * 34;
        st_text(474, by, &st_font_small, need[v->focus >= 0][k], ST_BLACK);
        bar(534, by + 2, 88, 16, val[k]);
        char t[8];
        snprintf(t, sizeof(t), "%d", val[k]);
        st_text(630, by, &st_font_small_bold, t, ST_BLACK);
    }
}

static void town_screen(st_ui_t *ui, const be_game_t *g, const mv_view_t *v)
{
    enum { CX = ST_TOWN_W + 2, BX = CX + 7, BW = 112 };
    st_scene_town(0, HEAD_H, ST_TOWN_W, 0, g, v->scene_city, v->focus, st_scene_day(ui->day), false);
    hit(0, HEAD_H + 4, ST_TOWN_W, ST_TOWN_H - 4, MV_IN_SCENE, 0, 0);
    card(g, v, ST_TOWN_W, true);
    hit(0, HEAD_H + ST_TOWN_H, ST_TOWN_W, ST_H - HEAD_H - ST_TOWN_H, MV_IN_CARD, 0, 0);
    st_fill(ST_TOWN_W, HEAD_H, 2, ST_H - HEAD_H, ST_BLACK);
    if (v->n_people) {
        char t[32];
        centred(CX, 60, 126, &st_font_small_bold, "People", ST_BLACK);
        for (int k = 0; k < 2; k++) {
            int y = k ? 206 : 88;
            st_box(BX, y, BW, 74, 10, 3, ST_BLACK);
            arrow(BX + BW / 2, y + 37, 18, 2 + k, ST_BLACK);
            hit(CX, y - 4, 126, 82, k ? MV_IN_NEXT : MV_IN_PREV, 0, 0);
        }
        int16_t res[BE_CITIZENS];
        int n = mv_residents(g, v->scene_city, res, BE_CITIZENS), at = -1;
        for (int i = 0; i < n; i++) if (res[i] == v->focus) at = i;
        if (at < 0) snprintf(t, sizeof(t), "%d", n);
        else snprintf(t, sizeof(t), "%d of %d", at + 1, n);
        centred(CX, 172, 126, &st_font_bold, t, ST_BLACK);
        s_hits->people = true;
    }
    button(BX, 364, BW, 108, v->focus >= 0 ? "Help" : "Orders", true);
    hit(CX, 356, 126, 124, MV_IN_CARD, 0, 0);
}

static void sheet_screen(st_ui_t *ui, const be_game_t *g, const mv_view_t *v)
{
    enum { PX = 392 };
    // the town stays visible at the left, turned to the person the menu is for
    int crop = (ST_TOWN_W - PX) / 2, x, y;
    if (v->focus >= 0 && mv_person_pos(v->focus, &x, &y)) crop = p_clamp(x * 2 - PX / 2, 0, ST_TOWN_W - PX);
    st_scene_town(0, HEAD_H, PX, crop, g, v->scene_city, v->focus, st_scene_day(ui->day), false);
    hit(0, HEAD_H + 4, PX, ST_H - HEAD_H - 4, MV_IN_SCENE, 0, 0);
    card(g, v, PX, false);
    st_fill(PX, HEAD_H, 3, ST_H - HEAD_H, ST_BLACK);
    rows(ui, v, PX + 10, HEAD_H + 8, ST_W - PX - 18, 1, 0);
}

static void tabs(const mv_view_t *v)
{
    static const char *const realm[4] = { "Goal", "Realm", "Rivals", "More" }, *const chart[4] = { "People", "Army", "Science", "Cities" };
    for (int k = 0; k < 4; k++) {
        bool on = k == v->tab;
        st_round(4 + k * 199, 56, 195, 48, 8, on ? ST_BLACK : ST_WHITE);
        st_box(4 + k * 199, 56, 195, 48, 8, 2, ST_BLACK);
        centred(8 + k * 199, 68, 187, &st_font_bold, (v->chart ? chart : realm)[k], on ? ST_WHITE : ST_BLACK);
        hit(2 + k * 199, 54, 199, 54, MV_IN_TAB, k, 0);
    }
}

static void chart_screen(const be_game_t *g, const mv_view_t *v)
{
    enum { X = 74, Y = 126, W = 390, H = 300, LX = 486 };
    int what = v->chart - 1, n = g->ext3.hist_n;
    int32_t top = 1;
    for (int k = 0; k < BE_NATIONS; k++) for (int i = 0; i < n; i++) top = p_max(top, be_hist(g, k, what, i));
    int32_t round = 1;                                       // the axis ends at 1, 2 or 5 times a power of ten
    while (round < top) { if (round * 2 >= top) round *= 2; else if (round * 5 >= top) round *= 5; else round *= 10; }
    top = p_max(round, 4);
    char t[24];
    for (int k = 0; k <= 4; k++) {
        int y = Y + H - H * k / 4;
        for (int x = X; x < X + W; x += 6) st_fill(x, y, k ? 1 : 6, k ? 1 : 2, ST_BLACK);
        if (k & 1) continue;
        art_fmt_num(t, sizeof(t), top / 4 * k);
        st_text(X - 8 - st_text_width(&st_font_small, t), y - 10, &st_font_small, t, ST_BLACK);
    }
    st_fill(X, Y, 2, H, ST_BLACK);
    if (n >= 2) {
        snprintf(t, sizeof(t), "%d", g->ext3.hist_year0);
        st_text(X, Y + H + 10, &st_font_small, t, ST_BLACK);
        snprintf(t, sizeof(t), "%d", g->ext3.hist_year0 + (n - 1) * g->ext3.hist_step);
        st_text(X + W - st_text_width(&st_font_small, t), Y + H + 10, &st_font_small, t, ST_BLACK);
        for (int k = BE_NATIONS - 1; k >= 0; k--) {          // ours last, on top and thickest
            int px = 0, py = 0;
            for (int i = 0; i < n; i++) {
                int x = X + (W - 1) * i / (n - 1), y = Y + H - 1 - (int)((int64_t)(H - 1) * be_hist(g, k, what, i) / top);
                if (i) st_line(px, py, x, y, k ? 2 : 5, ST_BLACK);
                px = x; py = y;
            }
            for (int m = 1; m <= 4; m++) {                   // the nation's sign on its line tells them apart
                int i = (n - 1) * (m * 8 - k * 2) / 32;
                if (m > 1 && n < 9) break;
                int x = X + (W - 1) * i / (n - 1), y = Y + H - 1 - (int)((int64_t)(H - 1) * be_hist(g, k, what, i) / top);
                st_scene_marker(x, y, 6, k);
            }
        }
    }
    int y = Y - 6;
    for (int i = 0; i < v->n_rows; i++) {
        draw_row(&v->rows[i], LX, y, ST_W - LX - 6);
        y += row_height(&v->rows[i], ST_W - LX - 6) + 8;
    }
}

// words in the middle of a box, as large as they fit
static void big_text(int x, int y, int w, int h, const char *s)
{
    static const struct { const st_font_t *f; int lh; } size[3] = { { &st_font_title, 38 }, { &st_font_bold, 30 }, { &st_font_body, 25 } };
    int k = 0, lines;
    while ((lines = st_text_wrap(0, 0, w, size[k].lh, 0, size[k].f, s, 0, false)) * size[k].lh > h && k < 2) k++;
    st_text_wrap(x, y + p_max((h - lines * size[k].lh) / 2, 0), w, size[k].lh, 0, size[k].f, s, ST_BLACK, true);
}

static void ending_screen(const be_game_t *g, const mv_view_t *v)
{
    st_art(10, HEAD_H + 8, 380, 322, st_art_ending(g->era, g->ext2.ending), g->era);
    big_text(406, HEAD_H + 8, 384, 322, v->body);
    for (int i = 0; i < v->n_rows && i < 2; i++) {
        button(10 + i * 396, 392, 384, 80, v->rows[i].text, i == 0);
        hit(10 + i * 396, 392, 384, 80, MV_IN_ROW, v->rows[i].act, v->rows[i].arg);
    }
}

static void fallen_screen(st_ui_t *ui, const be_game_t *g, const mv_view_t *v)
{
    st_art(10, HEAD_H + 8, 380, 412, ST_PIC_RUIN, g->era);
    int y = HEAD_H + 8 + BODY_H * st_text_wrap(406, HEAD_H + 8, 384, BODY_H, 0, &st_font_body, v->body, ST_BLACK, true) + 10;
    rows(ui, v, 406, y, 384, 1, 0);
}

static void face_top(const be_game_t *g, const mv_view_t *v, int n, bool speech)     // a ruler, and what there is to say
{
    enum { X = 14, Y = HEAD_H + 8, S = 96, TX = X + S + 34 };
    st_art_ruler(X, Y, S, g, n);
    if (!speech) { st_text_wrap(X + S + 16, Y + 4, ST_W - X - S - 28, BODY_H, 0, &st_font_body, v->body, ST_BLACK, true); return; }
    st_box(TX, Y + 14, ST_W - TX - 12, 78, 16, 3, ST_BLACK);
    st_triangle(TX + 3, Y + 38, TX + 3, Y + 64, TX - 20, Y + 56, ST_BLACK);
    st_triangle(TX + 4, Y + 42, TX + 4, Y + 60, TX - 13, Y + 55, ST_WHITE);
    big_text(TX + 20, Y + 20, ST_W - TX - 52, 66, v->body);
}

static void rival_cards(const be_game_t *g, const mv_view_t *v)
{
    enum { X = 6, Y0 = 114, W = 788, H = 112, STEP = 121, S = 90 };
    int32_t us[3], th[3];
    art_stat_values(g, 0, us);
    for (int i = 0; i < v->n_rows && i < 3; i++) {
        const mv_row_t *r = &v->rows[i];
        int y = Y0 + i * STEP, n = nation_of(r->color);
        if (r->kind != MV_ROW_ACTION || n < 0) { draw_row(r, X, y, W); continue; }
        st_box(X, y, W, H, 12, r->vcolor == MV_C_BAD ? 5 : 3, ST_BLACK);
        hit(X, y, W, H, MV_IN_ROW, r->act, r->arg);
        st_art_ruler(X + 12, y + 6, S - 2, g, n);
        int tx = X + S + 26, vw = st_text_width(&st_font_bold, r->value);
        st_scene_marker(tx + 8, y + 22, 7, n);
        st_text_fit(tx + 26, y + 9, 300, &st_font_bold, r->text, ST_BLACK);
        st_text_fit(tx, y + 38, 410, &st_font_small, r->hint, ST_BLACK);
        // state at the right
        bool war = r->vcolor == MV_C_BAD;
        st_round(X + W - 60 - vw, y + 10, vw + 24, 30, 8, war ? ST_BLACK : ST_WHITE);
        st_box(X + W - 60 - vw, y + 10, vw + 24, 30, 8, 2, ST_BLACK);
        st_text(X + W - 48 - vw, y + 12, &st_font_bold, r->value, war ? ST_WHITE : ST_BLACK);
        arrow(X + W - 18, y + H / 2, 11, 1, ST_BLACK);
        // opinion from -100 to 100, with the middle marked; then what they have beside what we have
        char t[40];
        int bx = tx + 82, by = y + 70, bw = 220, op = g->nation[n].rel[0], half = bw / 2;
        st_text(tx, by - 4, &st_font_small, "Opinion", ST_BLACK);
        st_box(bx, by, bw, 14, 0, 2, ST_BLACK);
        if (op > 0) st_fill(bx + half, by + 3, (half - 3) * op / 100, 8, ST_BLACK);
        else for (int k = 0; k < (half - 3) * -op / 100; k++) if (k % 3) st_fill(bx + half - k, by + 3, 1, 8, ST_BLACK);
        st_fill(bx + half - 1, by - 4, 3, 22, ST_BLACK);
        snprintf(t, sizeof(t), "%+d", op);
        st_text(bx + bw + 10, by - 4, &st_font_small_bold, t, ST_BLACK);
        art_stat_values(g, n, th);
        static const char *const what[2] = { "Army", "People" };
        for (int k = 0; k < 2; k++) {
            char a[12], b[12];
            art_fmt_num(a, sizeof(a), th[1 - k]); art_fmt_num(b, sizeof(b), us[1 - k]);
            snprintf(t, sizeof(t), "%s, ours %s", a, b);
            st_text(X + 536, y + 52 + k * 24, &st_font_small, what[k], ST_BLACK);
            st_text(X + 600, y + 52 + k * 24, &st_font_small_bold, t, ST_BLACK);
        }
    }
}

static void ways_screen(const mv_view_t *v)                  // eight cards, a full medal for what is reached
{
    enum { W = 390, H = 100, STEP = 104 };
    for (int i = 0; i < v->n_rows && i < 8; i++) {
        const mv_row_t *r = &v->rows[i];
        int x = 6 + i / 4 * (W + 8), y = HEAD_H + 6 + i % 4 * STEP;
        bool done = r->color == MV_C_GOOD, go = r->kind == MV_ROW_ACTION;
        st_box(x, y, W, H, 10, go ? 4 : 2, ST_BLACK);
        if (done) st_round(x, y, 58, H, 10, ST_BLACK);
        st_art_icon(x + 11, y + 32, ICON, done ? MV_I_STAR : go ? MV_I_ROCKET : MV_I_CUP, done);
        st_text_fit(x + 68, y + 6, W - 78, &st_font_bold, r->text, ST_BLACK);
        st_text_wrap(x + 68, y + 31, W - 78, 19, 2, &st_font_small, r->hint, ST_BLACK, true);
        if (!r->value[0]) { if (go) hit(x, y, W, H, MV_IN_ROW, r->act, r->arg); continue; }
        int vw = st_text_width(&st_font_small_bold, r->value);
        st_text(x + W - 12 - vw, y + 74, &st_font_small_bold, r->value, ST_BLACK);
        bar(x + 68, y + 77, W - 68 - vw - 24, 13, r->bar);
        if (go) hit(x, y, W, H, MV_IN_ROW, r->act, r->arg);
    }
}

static void choice_screen(const be_game_t *g, const mv_view_t *v)      // a decision: a picture, big words, big buttons
{
    int pic = v->screen == MV_PLACE ? st_art_place_pic(g, v->arg) : st_art_decision(g), d = v->screen == MV_PLACE ? 0 : g->decision, face = ((d >= BE_D_LOAN_DUE && d <= BE_D_WEDDING) || d == BE_D_RUMOUR || d == BE_D_PLAN_NEAR) && g->d_a > 0 && g->d_a < BE_NATIONS ? g->d_a : 0;
    int bh = v->n_rows > 2 ? 64 : 86, top = ST_H - 8 - v->n_rows * (bh + 8);
    int x = 28, h = top - HEAD_H - 16;
    if (face) { st_art_ruler(14, HEAD_H + 8, h * 8 / 9, g, face); x = 14 + h * 8 / 9 + 24; }
    else if (pic) { st_art(12, HEAD_H + 8, 256, h, pic, g->era); x = 292; }
    big_text(x, HEAD_H + 8, ST_W - 24 - x, h, v->body);
    for (int i = 0; i < v->n_rows; i++) {
        const mv_row_t *r = &v->rows[i];
        int y = top + i * (bh + 8);
        if (r->kind == MV_ROW_ACTION) st_box(12, y, 776, bh, 12, 3, ST_BLACK);
        centred(24, y + (r->hint[0] ? (bh < 80 ? 7 : 17) : (bh < 80 ? 17 : 28)), 752, &st_font_bold, r->text, ST_BLACK);
        if (r->hint[0]) centred(24, y + (bh < 80 ? 36 : 47), 752, &st_font_small, r->hint, ST_BLACK);
        if (r->kind == MV_ROW_ACTION) hit(12, y, 776, bh, MV_IN_ROW, r->act, r->arg);
    }
}

// a short list leaves the right half free: one or two pictures
static void beside(const be_game_t *g, const mv_view_t *v, int y, int a, int b)
{
    if (layout(v, 8, y, 474, 386, 1, 12, -1) > 1) return;
    int h = b ? (474 - y - 10) / 2 : p_min(474 - y, 280);
    st_art(412, y, 376, h, a, g->era);
    if (b) st_art(412, y + h + 10, 376, h, b, g->era);
}
static void list_screen(st_ui_t *ui, const be_game_t *g, const mv_view_t *v)
{
    int y = HEAD_H + 10;
    if (v->tab >= 0) { tabs(v); y = 116; }
    if (v->chart) { chart_screen(g, v); return; }
    if (v->screen == MV_REALM && v->tab == 2) { rival_cards(g, v); return; }
    if (v->screen == MV_WAYS) { ways_screen(v); return; }
    if (v->screen == MV_RIVAL || v->screen == MV_DEAL || v->screen == MV_HOUSE) { face_top(g, v, v->screen == MV_HOUSE ? 0 : v->arg & 3, v->screen == MV_DEAL); rows(ui, v, 8, HEAD_H + 126, 386, 2, 12); if (v->screen == MV_HOUSE) beside(g, v, HEAD_H + 130, g->ext7.gift ? ST_PIC_THRONE : ST_PIC_CROWN, 0); return; }
    if (v->body[0]) y += BODY_H * st_text_wrap(14, y, 772, BODY_H, 0, &st_font_body, v->body, ST_BLACK, true) + 10;
    rows(ui, v, 8, y, 386, 2, 12);
    if (v->screen == MV_THIS) beside(g, v, y + 2, st_art_twist(g->ext7.twist[0]), g->ext7.twist[1] ? st_art_twist(g->ext7.twist[1]) : 0);
}

static void popup(const char *text, const char *foot)
{
    enum { W = 640, X = (ST_W - W) / 2 };
    int lines = st_text_wrap(0, 0, W - 56, BODY_H, 0, &st_font_body, text, 0, false), h = lines * BODY_H + 78, y = p_max((ST_H - h) / 2, 4);
    st_round(X - 6, y - 6, W + 12, h + 12, 18, ST_WHITE);
    st_box(X, y, W, h, 14, 4, ST_BLACK);
    st_text_wrap(X + 28, y + 20, W - 56, BODY_H, 0, &st_font_body, text, ST_BLACK, true);
    centred(X, y + h - 36, W, &st_font_small_bold, foot, ST_BLACK);
    s_hits->n = 0;                                            // a touch anywhere closes it
    s_hits->pages = s_hits->people = false;
    hit(0, 0, ST_W, ST_H, MV_IN_HELP, 0, 0);
}

void st_ui_draw(st_ui_t *ui, const be_game_t *g, const mv_nav_t *nav, const mv_view_t *v, const char *toast, const char *report, st_hits_t *hits)
{
    s_hits = hits;
    s_v = v;
    memset(hits, 0, sizeof(*hits));
    hits->screen = (uint8_t)v->screen;
    ui->pages = 1;
    st_fill(0, 0, ST_W, ST_H, ST_WHITE);
    header(g, nav, v);
    if (v->is_map) map_screen(ui, g, v);
    else if (v->scene_menu) sheet_screen(ui, g, v);
    else if (v->is_scene) town_screen(ui, g, v);
    else if (v->screen == MV_DECISION || v->screen == MV_PLACE) choice_screen(g, v);
    else if (v->screen == MV_ENDING) ending_screen(g, v);
    else if (v->screen == MV_GAMEOVER) fallen_screen(ui, g, v);
    else list_screen(ui, g, v);
    if (report && report[0]) popup(report, "Touch to go on");
    else if (v->help[0]) popup(v->help, "Touch to close");
    if (toast && toast[0]) {
        // over the title, so that it hides nothing one could touch or needs to read
        int x = v->can_back ? 80 : 6, w = 590 - x;
        const st_font_t *f = st_text_width(&st_font_bold, toast) <= w - 24 ? &st_font_bold : &st_font_small_bold;
        st_fill(x - 4, 0, w + 6, HEAD_H - 2, ST_WHITE);
        st_round(x, 4, w, 42, 10, ST_BLACK);
        centred(x + 12, 4 + (42 - f->height) / 2, w - 24, f, toast, ST_WHITE);
    }
}

void st_ui_turn(st_ui_t *ui, const mv_view_t *v, int pages)
{
    int d = p_clamp(v->depth, 0, MV_DEPTH - 1);
    ui->at[d].page = (int16_t)p_clamp(ui->at[d].page + pages, 0, p_max(ui->pages - 1, 0));
}

static bool find(const st_hits_t *hits, int x, int y, int near, mv_input_t *in)
{
    for (int i = 0; i < hits->n; i++) {
        const st_hit_t *h = &hits->hit[i];
        if (x < h->x - near || y < h->y - near || x >= h->x + h->w + near || y >= h->y + h->h + near) continue;
        if (near && h->in.kind == MV_IN_SCENE) continue;
        *in = h->in;
        if (in->kind == MV_IN_SCENE) {                        // the game thinks in the pixels of its own pictures
            bool map = in->screen == MV_WORLD;
            in->a = (int16_t)(map ? x * 8 / ST_MAP_TILE : x / 2);
            in->b = (int16_t)(map ? (y - HEAD_H) * 8 / ST_MAP_TILE : (y - HEAD_H) / 2);
        }
        return true;
    }
    return false;
}
// A finger that lands in the gap beside a button means the button.
bool st_ui_find(const st_hits_t *hits, int x, int y, mv_input_t *in) { return find(hits, x, y, 0, in) || find(hits, x, y, NEAR, in); }

/* ---------------- still pictures, in four greys ---------------- */
void st_ui_splash(const be_game_t *g, bool loaded)
{
    st_scene_title();
    st_text(440, 150, &st_font_huge, "BEYOND", ST_WHITE);
    st_text(440, 218, &st_font_huge, "EARTH", ST_WHITE);
    char t[80];
    if (loaded) snprintf(t, sizeof(t), "%s, %d", be_era_name(g->era), g->year);
    else snprintf(t, sizeof(t), "A new world waits");
    st_text(444, 300, &st_font_bold, t, ST_WHITE);
    centred(0, 440, ST_W, &st_font_small, "Loading", ST_WHITE);
}

void st_ui_sleep(const be_game_t *g, const mv_nav_t *nav)
{
    int home = -1;
    for (int i = 0; i < BE_CITIES; i++)
        if (g->city[i].used && g->city[i].owner == BE_PLAYER && (home < 0 || g->city[i].pop > g->city[home].pop)) home = i;
    st_fill(0, 0, ST_W, ST_H, ST_WHITE);
    if (home >= 0) st_scene_town(64, 24, ST_TOWN_W, 0, g, home, -1, st_scene_day(2), true);
    else st_scene_title();
    st_box(61, 21, ST_TOWN_W + 6, ST_TOWN_H + 6, 0, 3, ST_BLACK);
    char t[96], goal[64];
    int pct;
    st_fill(0, 340, ST_W, ST_H - 340, ST_WHITE);
    snprintf(t, sizeof(t), "%s, %s %d", g->nation[0].name, be_month_name(g->month), g->year);
    centred(20, 344, 760, &st_font_title, t, ST_BLACK);
    be_goal(g, goal, sizeof(goal), &pct);
    snprintf(t, sizeof(t), "%s: %d%%", goal, pct);
    be_era_text(g->era, t, sizeof(t));
    centred(20, 388, 760, &st_font_body, t, ST_BLACK);
    snprintf(t, sizeof(t), "%s. Press any button to wake.", g->decision ? "A question waits for you" : nav->speed ? "Time passes slowly while you rest" : "The clock is paused");
    centred(20, 440, 760, &st_font_small_bold, t, ST_BLACK);
}
