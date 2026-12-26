/*
 * render — draws a game_t to the LCD (ST7789, 320x240 landscape on ws28p).
 */
#ifndef ND01_RENDER_H
#define ND01_RENDER_H

#include <stdint.h>

#include "game.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t fps_x10;  /* measured frames per second x10 */
    uint8_t imu_live;  /* 1 = real IMU, 0 = SIM */
} render_stats_t;

int render_begin(void);
uint16_t render_width(void);
uint16_t render_height(void);
void render_frame(const game_t *g, const render_stats_t *st);

#ifdef __cplusplus
}
#endif

#endif /* ND01_RENDER_H */
