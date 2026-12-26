/*
 * render.c — full repaint into the PSRAM framebuffer, one flush per frame.
 * The display lock is held once per frame (draw + flush).
 */
#include "render.h"

#include "bsp.h"
#include "rb_screen.h"
#include "ui/gfx.h"

#include "esp_timer.h"

#include <stdio.h>

#define COL_BG      RBGFX_RGB(6, 8, 22)
#define COL_HUD     RBGFX_WHITE
#define COL_SHIP    RBGFX_RGB(60, 200, 255)
#define COL_SHIP_HI RBGFX_RGB(200, 240, 255)
#define COL_METEOR  RBGFX_RGB(150, 90, 60)
#define COL_STAR    RBGFX_RGB(255, 220, 60)
#define COL_SHIELD  RBGFX_RGB(80, 255, 160)
#define COL_PANEL   RBGFX_BLACK

static rb_display_t s_disp;

int render_begin(void)
{
    return rb_display_open(&s_disp) == 0 ? 0 : -1;
}

uint16_t render_width(void)
{
    return rb_display_width(&s_disp);
}

uint16_t render_height(void)
{
    return rb_display_height(&s_disp);
}

static void text(rbgfx_t *gx, int x, int y, const char *s, uint16_t fg,
                 uint8_t scale)
{
    (void)rbgfx_text_scaled(gx, (int16_t)x, (int16_t)y, s, fg, COL_BG, scale);
}

static void text_center(rbgfx_t *gx, const game_t *g, int y, const char *s,
                        uint16_t fg, uint16_t bg, uint8_t scale)
{
    int len = 0;

    while (s[len] != '\0') {
        len++;
    }
    (void)rbgfx_text_scaled(gx, (int16_t)((g->w - len * 8 * scale) / 2),
                            (int16_t)y, s, fg, bg, scale);
}

static void draw_ship(rbgfx_t *gx, const game_t *g)
{
    int x = (int)(g->px - g->pw * 0.5f);
    int y = (int)(g->py - g->ph * 0.5f);

    /* blink while hurt */
    if (g->hurt_ticks > 0u && (g->hurt_ticks / 4u) % 2u == 0u) {
        return;
    }
    if (g->shield_ticks > 0u) {
        rbgfx_fill_arc(gx, (int16_t)g->px, (int16_t)g->py, 24, 21, 0, 360,
                       COL_SHIELD);
    }
    rbgfx_fill_round_rect(gx, (int16_t)x, (int16_t)(y + 4), (uint16_t)g->pw,
                          (uint16_t)(g->ph - 4), 3, COL_SHIP);
    rbgfx_fill_rect(gx, (int16_t)(g->px - 4), (int16_t)y, 8, 6, COL_SHIP_HI);
}

static void draw_objects(rbgfx_t *gx, const game_t *g)
{
    unsigned i;

    for (i = 0; i < GAME_MAX_OBJS; i++) {
        const game_obj_t *o = &g->obj[i];

        if (o->kind == OBJ_METEOR) {
            rbgfx_fill_circle(gx, (int16_t)o->x, (int16_t)o->y,
                              (uint16_t)o->r, COL_METEOR);
        } else if (o->kind == OBJ_STAR) {
            rbgfx_fill_circle(gx, (int16_t)o->x, (int16_t)o->y,
                              (uint16_t)o->r, COL_STAR);
            rbgfx_fill_rect(gx, (int16_t)(o->x - 1), (int16_t)(o->y - o->r - 3),
                            2, (uint16_t)(2 * o->r + 6), COL_STAR);
        }
    }
}

static void draw_hud(rbgfx_t *gx, const game_t *g, const render_stats_t *st)
{
    char line[32];
    unsigned i;

    (void)snprintf(line, sizeof(line), "%lu", (unsigned long)g->score);
    text(gx, 4, 2, line, COL_HUD, 1);
    (void)snprintf(line, sizeof(line), "LV%u", (unsigned)g->level);
    text(gx, 70, 2, line, RBGFX_CYAN, 1);

    for (i = 0; i < g->lives; i++) {
        rbgfx_fill_rect(gx, (int16_t)(120 + i * 12), 6, 8, 8, RBGFX_RED);
    }
    if (g->shield_charges > 0u) {
        text(gx, 165, 2, "S", COL_SHIELD, 1);
    }

    (void)snprintf(line, sizeof(line), "%u.%u", st->fps_x10 / 10u,
                   st->fps_x10 % 10u);
    text(gx, g->w - 84, 2, line, RBGFX_GRAY, 1);
    text(gx, g->w - 36, 2, st->imu_live ? "IMU" : "SIM",
         st->imu_live ? RBGFX_GREEN : RBGFX_YELLOW, 1);
}

static void draw_panel(rbgfx_t *gx, const game_t *g, const char *title,
                       uint16_t title_col, const char *l1, const char *l2)
{
    int y0 = g->h / 2 - 50;

    rbgfx_fill_round_rect(gx, 24, (int16_t)y0, (uint16_t)(g->w - 48), 100, 8,
                          COL_PANEL);
    text_center(gx, g, y0 + 12, title, title_col, COL_PANEL, 2);
    if (l1) {
        text_center(gx, g, y0 + 50, l1, COL_HUD, COL_PANEL, 1);
    }
    if (l2) {
        text_center(gx, g, y0 + 72, l2, RBGFX_YELLOW, COL_PANEL, 1);
    }
}

void render_frame(const game_t *g, const render_stats_t *st,
                  render_timing_t *t)
{
    rbgfx_t *gx = &s_disp.gfx;
    char line[32];
    int64_t t0;
    int64_t t1;

    bsp_display_lock();
    t0 = esp_timer_get_time();
    rbgfx_fill(gx, COL_BG);

    switch (g->phase) {
    case PHASE_TITLE:
        text_center(gx, g, 40, "STAR DODGE", COL_STAR, COL_BG, 3);
        text_center(gx, g, 100, "tilt = move   shake = shield", COL_HUD,
                    COL_BG, 1);
        text_center(gx, g, 122, "catch stars, dodge meteors", COL_HUD,
                    COL_BG, 1);
        if ((g->tick / 15u) % 2u == 0u) {
            text_center(gx, g, 165, "TAP / BOOT to start", RBGFX_YELLOW,
                        COL_BG, 1);
        }
        if (g->best > 0u) {
            (void)snprintf(line, sizeof(line), "best %lu",
                           (unsigned long)g->best);
            text_center(gx, g, 200, line, RBGFX_GRAY, COL_BG, 1);
        }
        break;

    case PHASE_PAUSE:
        draw_objects(gx, g);
        draw_ship(gx, g);
        draw_hud(gx, g, st);
        draw_panel(gx, g, "PAUSED", RBGFX_CYAN, "hold BOOT = pause",
                   "TAP / BOOT resume");
        break;

    case PHASE_OVER:
        draw_objects(gx, g);
        draw_hud(gx, g, st);
        (void)snprintf(line, sizeof(line), "score %lu  best %lu",
                       (unsigned long)g->score, (unsigned long)g->best);
        draw_panel(gx, g, "GAME OVER", RBGFX_RED, line, "TAP / BOOT retry");
        break;

    default:
        draw_objects(gx, g);
        draw_ship(gx, g);
        draw_hud(gx, g, st);
        break;
    }

    t1 = esp_timer_get_time();
    (void)rbgfx_flush(gx);
    t->draw_us = (uint32_t)(t1 - t0);
    t->flush_us = (uint32_t)(esp_timer_get_time() - t1);
    bsp_display_unlock();
}
