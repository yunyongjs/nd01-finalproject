/*
 * Host tests for the pure-C game rules and gesture classifier.
 * Run: scripts/test_host.sh   (no board, no ESP-IDF needed)
 */
#include "game.h"
#include "gesture.h"

#include <stdio.h>
#include <string.h>

static int s_fail;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);       \
            s_fail++;                                                      \
        }                                                                  \
    } while (0)

static void start(game_t *g)
{
    game_init(g, 320, 240, 42);
    CHECK(g->phase == PHASE_TITLE);
    CHECK(game_command(g, CMD_CONFIRM) == SFX_START);
    CHECK(g->phase == PHASE_PLAY);
    memset(g->obj, 0, sizeof(g->obj));
    g->spawn_cd = 60000; /* no random spawns unless a test wants them */
}

static void put(game_t *g, int i, obj_kind_t k, float x, float y)
{
    g->obj[i].kind = (uint8_t)k;
    g->obj[i].x = x;
    g->obj[i].y = y;
    g->obj[i].r = 6.0f;
    g->obj[i].vy = 0.0f;
}

static void test_steer(void)
{
    game_t g;
    float x0;
    int i;

    puts("steer");
    start(&g);
    x0 = g.px;
    for (i = 0; i < 20; i++) {
        (void)game_tick(&g, 5.0f);
    }
    CHECK(g.px > x0);
    for (i = 0; i < 500; i++) {
        (void)game_tick(&g, 9.8f);
    }
    CHECK(g.px <= g.w - g.pw * 0.5f); /* clamped */
    x0 = g.px;
    for (i = 0; i < 10; i++) {
        (void)game_tick(&g, 0.0f);
    }
    /* deadzone: once tilt filter settles inside it, ship stops */
    x0 = g.px;
    (void)game_tick(&g, 0.0f);
    CHECK(g.px == x0);
}

static void test_star_and_level(void)
{
    game_t g;
    int i;

    puts("star + level");
    start(&g);
    put(&g, 0, OBJ_STAR, g.px, g.py);
    CHECK(game_tick(&g, 0.0f) == SFX_PICK);
    CHECK(g.score == 10u);
    CHECK(g.obj[0].kind == OBJ_NONE);

    g.score = 90;
    g.shield_charges = 0;
    put(&g, 0, OBJ_STAR, g.px, g.py);
    CHECK(game_tick(&g, 0.0f) == SFX_LEVEL);
    CHECK(g.level == 2u);
    CHECK(g.shield_charges == 1u);
    for (i = 0; i < 3; i++) {
        (void)game_tick(&g, 0.0f);
    }
    CHECK(g.level == 2u); /* no double level-up */
}

static void test_meteor_lives_over(void)
{
    game_t g;

    puts("meteor + lives + game over");
    start(&g);
    put(&g, 0, OBJ_METEOR, g.px, g.py);
    CHECK(game_tick(&g, 0.0f) == SFX_HIT);
    CHECK(g.lives == GAME_START_LIVES - 1);

    /* invulnerable while hurt */
    put(&g, 0, OBJ_METEOR, g.px, g.py);
    (void)game_tick(&g, 0.0f);
    CHECK(g.lives == GAME_START_LIVES - 1);

    g.hurt_ticks = 0;
    put(&g, 0, OBJ_METEOR, g.px, g.py);
    (void)game_tick(&g, 0.0f);
    g.hurt_ticks = 0;
    g.score = 55;
    put(&g, 0, OBJ_METEOR, g.px, g.py);
    CHECK(game_tick(&g, 0.0f) == SFX_OVER);
    CHECK(g.phase == PHASE_OVER);
    CHECK(g.best == 55u);

    CHECK(game_command(&g, CMD_CONFIRM) == SFX_START);
    CHECK(g.lives == GAME_START_LIVES && g.score == 0u && g.best == 55u);
}

static void test_shield(void)
{
    game_t g;

    puts("shield");
    start(&g);
    CHECK(game_command(&g, CMD_SHIELD) == SFX_SHIELD);
    CHECK(g.shield_charges == 0u);
    CHECK(game_command(&g, CMD_SHIELD) == SFX_NONE); /* no charge left */
    put(&g, 0, OBJ_METEOR, g.px, g.py);
    (void)game_tick(&g, 0.0f);
    CHECK(g.lives == GAME_START_LIVES);
}

static void test_pause(void)
{
    game_t g;
    float y;

    puts("pause / resume");
    start(&g);
    put(&g, 0, OBJ_METEOR, 20.0f, 20.0f);
    g.obj[0].vy = 3.0f;
    (void)game_command(&g, CMD_PAUSE);
    CHECK(g.phase == PHASE_PAUSE);
    y = g.obj[0].y;
    (void)game_tick(&g, 0.0f);
    CHECK(g.obj[0].y == y); /* frozen */
    CHECK(game_command(&g, CMD_CONFIRM) == SFX_START);
    CHECK(g.phase == PHASE_PLAY);
}

static void test_deterministic(void)
{
    game_t a, b;
    int i;

    puts("deterministic replay");
    game_init(&a, 320, 240, 7);
    game_init(&b, 320, 240, 7);
    (void)game_command(&a, CMD_CONFIRM);
    (void)game_command(&b, CMD_CONFIRM);
    for (i = 0; i < 3000; i++) {
        float tilt = (float)((i / 40) % 3 - 1) * 4.0f;
        (void)game_tick(&a, tilt);
        (void)game_tick(&b, tilt);
    }
    CHECK(a.score == b.score && a.lives == b.lives && a.phase == b.phase);
    CHECK(memcmp(a.obj, b.obj, sizeof(a.obj)) == 0);
    printf("  after 3000 ticks: phase=%d score=%lu level=%u lives=%u\n",
           (int)a.phase, (unsigned long)a.score, (unsigned)a.level,
           (unsigned)a.lives);
}

static void test_gesture(void)
{
    gesture_window_t w;
    imu_sample_t s = { 0.0f, 0.0f, 9.8f, 0.0f, 0.0f, 0.0f };
    int i;

    puts("gesture");
    gesture_window_reset(&w);
    for (i = 0; i < 150; i++) {
        s.ax = (i % 7 == 0) ? 0.3f : 0.0f; /* small noise */
        gesture_window_push(&w, &s);
    }
    CHECK(w.count == GESTURE_WINDOW);
    CHECK(gesture_classify(&w) == GESTURE_IDLE);

    for (i = 0; i < 30; i++) {
        s.ax = ((i / 3) % 2) ? 12.0f : -12.0f; /* hard left-right */
        gesture_window_push(&w, &s);
    }
    CHECK(gesture_classify(&w) == GESTURE_SHAKE);
    CHECK(gesture_window_at(&w, GESTURE_WINDOW - 1)->ax == s.ax); /* newest */
}

int main(void)
{
    test_steer();
    test_star_and_level();
    test_meteor_lives_over();
    test_shield();
    test_pause();
    test_deterministic();
    test_gesture();

    if (s_fail) {
        printf("%d check(s) FAILED\n", s_fail);
        return 1;
    }
    puts("all host tests passed");
    return 0;
}
