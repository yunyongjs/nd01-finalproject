/*
 * game — pure game logic (no ESP-IDF / board calls).
 *
 * Builds for the ESP32-S3 and for the host (see firmware/test/), so the
 * rules can be tested on a laptop with a fixed seed and fixed input.
 *
 * Starter game: steer a ship along the bottom of the screen by tilting
 * the board, catch falling stars (+10), dodge meteors (-1 life).
 * Shake the board for a short shield (one charge per level).
 */
#ifndef ND01_GAME_H
#define ND01_GAME_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    GAME_MAX_OBJS = 16,
    GAME_START_LIVES = 3,
    GAME_POINTS_PER_LEVEL = 100,
};

typedef enum {
    PHASE_TITLE = 0,
    PHASE_PLAY,
    PHASE_PAUSE,
    PHASE_OVER,
} game_phase_t;

typedef enum {
    OBJ_NONE = 0,
    OBJ_METEOR,
    OBJ_STAR,
} obj_kind_t;

/* Discrete commands. Any input source can produce them: touch, BOOT,
 * an IMU gesture, or (later) a voice keyword from the Edge AI model. */
typedef enum {
    CMD_NONE = 0,
    CMD_CONFIRM, /* tap / BOOT / voice "forward"  : start, resume, retry */
    CMD_PAUSE,   /* voice "stop" / BOOT long-press: pause                */
    CMD_SHIELD,  /* gesture "shake"               : shield                */
    CMD_LEFT,    /* voice "left"                  : nudge left            */
    CMD_RIGHT,   /* voice "right"                 : nudge right           */
} game_cmd_t;

/* One sound per tick; the app turns it into a beep. */
typedef enum {
    SFX_NONE = 0,
    SFX_START,
    SFX_PICK,
    SFX_HIT,
    SFX_SHIELD,
    SFX_LEVEL,
    SFX_OVER,
} game_sfx_t;

typedef struct {
    float x, y;  /* centre */
    float vy;    /* px per tick */
    float r;     /* radius */
    uint8_t kind;
} game_obj_t;

typedef struct {
    uint16_t w, h;
    game_phase_t phase;

    float px, py;     /* player centre */
    float pw, ph;     /* player size   */
    float tilt;       /* low-pass filtered tilt */
    float nudge;      /* voice nudge velocity, decays */

    uint8_t lives;
    uint8_t level;
    uint8_t shield_charges;
    uint16_t shield_ticks; /* >0 = shield active */
    uint16_t hurt_ticks;   /* >0 = blink, invulnerable */

    uint32_t score;
    uint32_t best;
    uint32_t tick;

    float fall_speed;   /* base px per tick, grows with level */
    uint16_t spawn_cd;  /* ticks until next spawn */
    uint32_t rng;

    game_obj_t obj[GAME_MAX_OBJS];
} game_t;

void game_init(game_t *g, uint16_t w, uint16_t h, uint32_t seed);

/* Apply a discrete command. Returns a sound to play (or SFX_NONE). */
game_sfx_t game_command(game_t *g, game_cmd_t cmd);

/* Advance one tick. tilt_x = accel X in m/s^2 (+ = steer right). */
game_sfx_t game_tick(game_t *g, float tilt_x);

#ifdef __cplusplus
}
#endif

#endif /* ND01_GAME_H */
