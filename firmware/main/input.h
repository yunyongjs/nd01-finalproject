/*
 * input — every way a player talks to the game, turned into game_cmd_t.
 *
 *   IMU (QMI8658, 50 Hz task)  -> tilt value + gesture commands (shake)
 *   Touch (CST328/CST3530)     -> tap = CMD_CONFIRM
 *   BOOT button (GPIO0)        -> short = CMD_CONFIRM, long = CMD_PAUSE
 *   input_post()               -> any other source (e.g. a voice/KWS task)
 */
#ifndef ND01_INPUT_H
#define ND01_INPUT_H

#include <stdint.h>

#include "game.h"
#include "gesture.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float ax;       /* m/s^2, + = tilt right */
    uint8_t live;   /* 1 = real IMU, 0 = imu_sim fallback */
    gesture_t last_gesture;
} input_tilt_t;

/* Create queues and start the IMU task (core 0). 0 = ok. */
int input_begin(void);

/* Poll touch + BOOT; call once per frame from the game task. */
void input_poll_buttons(void);

/* Latest tilt sample (non-blocking; keeps previous value if none new). */
void input_get_tilt(input_tilt_t *out);

/* Next queued command, CMD_NONE if empty (non-blocking). */
game_cmd_t input_next_cmd(void);

/* Inject a command from any task (thread-safe). Hook for voice / KWS:
 *   "forward" -> CMD_CONFIRM, "stop" -> CMD_PAUSE,
 *   "left" -> CMD_LEFT, "right" -> CMD_RIGHT                         */
void input_post(game_cmd_t cmd);

#ifdef __cplusplus
}
#endif

#endif /* ND01_INPUT_H */
