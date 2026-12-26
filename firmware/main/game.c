/*
 * game.c — starter game rules. Pure C: no board calls, no malloc.
 * Tunables are grouped at the top; change them, rebuild, play.
 */
#include "game.h"

#include <string.h>

/* ---- tunables ---------------------------------------------------------- */
#define TILT_SMOOTH      0.25f  /* low-pass weight of the newest sample   */
#define TILT_DEADZONE    0.6f   /* m/s^2 ignored around level             */
#define STEER_GAIN       1.6f   /* px per tick per m/s^2                  */
#define NUDGE_KICK       6.0f   /* px per tick from a voice left/right    */
#define NUDGE_DECAY      0.85f

#define PLAYER_W         28.0f
#define PLAYER_H         14.0f
#define PLAYER_MARGIN_Y  18.0f  /* gap from bottom edge                   */

#define FALL_SPEED_START 2.0f
#define FALL_SPEED_STEP  0.35f  /* added per level                        */
#define SPAWN_TICKS_START 26
#define SPAWN_TICKS_MIN   9
#define STAR_PERCENT      30

#define METEOR_R_MIN     7
#define METEOR_R_RANGE   7
#define STAR_R           6.0f
#define STAR_POINTS      10u

#define SHIELD_TICKS     90     /* ~3 s at 30 ticks/s */
#define HURT_TICKS       45

/* ---- helpers ----------------------------------------------------------- */
static uint32_t rnd(game_t *g)
{
    /* xorshift32 — deterministic for a given seed */
    uint32_t x = g->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng = x;
    return x;
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static int hits_player(const game_t *g, const game_obj_t *o)
{
    float hx = g->pw * 0.5f;
    float hy = g->ph * 0.5f;
    float cx = clampf(o->x, g->px - hx, g->px + hx);
    float cy = clampf(o->y, g->py - hy, g->py + hy);
    float dx = o->x - cx;
    float dy = o->y - cy;

    return (dx * dx + dy * dy) <= (o->r * o->r);
}

static uint16_t spawn_interval(const game_t *g)
{
    int t = SPAWN_TICKS_START - 2 * (int)(g->level - 1u);

    return (uint16_t)(t < SPAWN_TICKS_MIN ? SPAWN_TICKS_MIN : t);
}

static void spawn(game_t *g)
{
    unsigned i;

    for (i = 0; i < GAME_MAX_OBJS; i++) {
        game_obj_t *o = &g->obj[i];

        if (o->kind != OBJ_NONE) {
            continue;
        }
        if ((rnd(g) % 100u) < STAR_PERCENT) {
            o->kind = OBJ_STAR;
            o->r = STAR_R;
        } else {
            o->kind = OBJ_METEOR;
            o->r = (float)(METEOR_R_MIN + (int)(rnd(g) % METEOR_R_RANGE));
        }
        o->x = o->r + (float)(rnd(g) % (uint32_t)(g->w - 2.0f * o->r));
        o->y = -o->r;
        o->vy = g->fall_speed + (float)(rnd(g) % 100u) / 100.0f;
        return;
    }
    /* pool full: skip this spawn */
}

static void reset_round(game_t *g)
{
    memset(g->obj, 0, sizeof(g->obj));
    g->px = g->w * 0.5f;
    g->tilt = 0.0f;
    g->nudge = 0.0f;
    g->lives = GAME_START_LIVES;
    g->level = 1;
    g->shield_charges = 1;
    g->shield_ticks = 0;
    g->hurt_ticks = 0;
    g->score = 0;
    g->fall_speed = FALL_SPEED_START;
    g->spawn_cd = 10;
}

/* ---- API --------------------------------------------------------------- */
void game_init(game_t *g, uint16_t w, uint16_t h, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    g->w = w;
    g->h = h;
    g->pw = PLAYER_W;
    g->ph = PLAYER_H;
    g->py = (float)h - PLAYER_MARGIN_Y;
    g->rng = seed ? seed : 0x1234567u;
    g->phase = PHASE_TITLE;
    reset_round(g);
}

game_sfx_t game_command(game_t *g, game_cmd_t cmd)
{
    switch (cmd) {
    case CMD_CONFIRM:
        if (g->phase == PHASE_TITLE || g->phase == PHASE_OVER) {
            reset_round(g);
            g->phase = PHASE_PLAY;
            return SFX_START;
        }
        if (g->phase == PHASE_PAUSE) {
            g->phase = PHASE_PLAY;
            return SFX_START;
        }
        return SFX_NONE;

    case CMD_PAUSE:
        if (g->phase == PHASE_PLAY) {
            g->phase = PHASE_PAUSE;
        }
        return SFX_NONE;

    case CMD_SHIELD:
        if (g->phase == PHASE_PLAY && g->shield_charges > 0u &&
            g->shield_ticks == 0u) {
            g->shield_charges--;
            g->shield_ticks = SHIELD_TICKS;
            return SFX_SHIELD;
        }
        return SFX_NONE;

    case CMD_LEFT:
        g->nudge = -NUDGE_KICK;
        return SFX_NONE;

    case CMD_RIGHT:
        g->nudge = NUDGE_KICK;
        return SFX_NONE;

    default:
        return SFX_NONE;
    }
}

game_sfx_t game_tick(game_t *g, float tilt_x)
{
    game_sfx_t sfx = SFX_NONE;
    float steer;
    unsigned i;

    g->tick++;
    if (g->phase != PHASE_PLAY) {
        return SFX_NONE;
    }

    /* steer */
    g->tilt += (tilt_x - g->tilt) * TILT_SMOOTH;
    steer = g->tilt;
    if (steer > -TILT_DEADZONE && steer < TILT_DEADZONE) {
        steer = 0.0f;
    }
    g->px += steer * STEER_GAIN + g->nudge;
    g->nudge *= NUDGE_DECAY;
    g->px = clampf(g->px, g->pw * 0.5f, (float)g->w - g->pw * 0.5f);

    if (g->shield_ticks > 0u) {
        g->shield_ticks--;
    }
    if (g->hurt_ticks > 0u) {
        g->hurt_ticks--;
    }

    /* spawn */
    if (g->spawn_cd > 0u) {
        g->spawn_cd--;
    }
    if (g->spawn_cd == 0u) {
        spawn(g);
        g->spawn_cd = spawn_interval(g);
    }

    /* move + collide */
    for (i = 0; i < GAME_MAX_OBJS; i++) {
        game_obj_t *o = &g->obj[i];

        if (o->kind == OBJ_NONE) {
            continue;
        }
        o->y += o->vy;
        if (o->y - o->r > (float)g->h) {
            o->kind = OBJ_NONE;
            continue;
        }
        if (!hits_player(g, o)) {
            continue;
        }

        if (o->kind == OBJ_STAR) {
            o->kind = OBJ_NONE;
            g->score += STAR_POINTS;
            if (sfx == SFX_NONE) {
                sfx = SFX_PICK;
            }
            continue;
        }

        /* meteor */
        o->kind = OBJ_NONE;
        if (g->shield_ticks > 0u || g->hurt_ticks > 0u) {
            continue;
        }
        g->lives--;
        g->hurt_ticks = HURT_TICKS;
        sfx = SFX_HIT;
        if (g->lives == 0u) {
            g->phase = PHASE_OVER;
            if (g->score > g->best) {
                g->best = g->score;
            }
            return SFX_OVER;
        }
    }

    /* level up */
    if (g->score >= (uint32_t)g->level * GAME_POINTS_PER_LEVEL) {
        g->level++;
        g->fall_speed += FALL_SPEED_STEP;
        g->shield_charges = 1;
        if (sfx == SFX_NONE || sfx == SFX_PICK) {
            sfx = SFX_LEVEL;
        }
    }

    return sfx;
}
