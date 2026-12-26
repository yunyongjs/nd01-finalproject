/*
 * app.c — FreeRTOS wiring.
 *
 *   core 0: imu_task  (input.c)  50 Hz  -> tilt queue, gesture -> cmd queue
 *   core 1: game_task            30 Hz  -> poll touch/BOOT, apply cmds,
 *                                          game_tick, render_frame
 *   core 1: sfx_task                    -> beep_play from sfx queue
 *
 * Every STATS_PERIOD_MS the game task logs fps / frame time / heap to the
 * serial monitor: evidence for the proposal's performance numbers.
 */
#include "app.h"

#include "game.h"
#include "input.h"
#include "render.h"

#include "lab_beep.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"

#include "freertos/FreeRTOS.h" /* IWYU pragma: keep */
#include "freertos/queue.h"
#include "freertos/task.h"

#define FRAME_MS        33u    /* ~30 fps target */
#define STATS_PERIOD_MS 5000

static const char *TAG = "game";
static QueueHandle_t s_q_sfx;

static void sfx_task(void *arg)
{
    game_sfx_t kind;

    (void)arg;
    for (;;) {
        if (xQueueReceive(s_q_sfx, &kind, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        switch (kind) {
        case SFX_START:
        case SFX_LEVEL:
            (void)beep_play(BEEP_CHIME, NULL);
            break;
        case SFX_PICK:
            (void)beep_play(BEEP_CLICK, NULL);
            break;
        case SFX_SHIELD:
            (void)beep_tone(1320, 120);
            break;
        case SFX_HIT:
        case SFX_OVER:
            (void)beep_play(BEEP_ALARM, NULL);
            break;
        default:
            break;
        }
    }
}

static void push_sfx(game_sfx_t s)
{
    if (s != SFX_NONE) {
        (void)xQueueSend(s_q_sfx, &s, 0);
    }
}

static void game_task(void *arg)
{
    static game_t game; /* keep the object pool off the stack */
    render_stats_t st = { 0 };
    input_tilt_t tilt = { 0 };
    TickType_t wake = xTaskGetTickCount();
    int64_t win_start = esp_timer_get_time();
    int64_t busy_us = 0;
    int64_t worst_us = 0;
    int64_t draw_us = 0;
    int64_t flush_us = 0;
    render_timing_t rt;
    uint32_t frames = 0;

    (void)arg;
    game_init(&game, render_width(), render_height(), esp_random());
    ESP_LOGI(TAG, "screen %ux%u", game.w, game.h);

    for (;;) {
        int64_t t0 = esp_timer_get_time();
        int64_t dt;
        game_cmd_t cmd;

        input_poll_buttons();
        while ((cmd = input_next_cmd()) != CMD_NONE) {
            push_sfx(game_command(&game, cmd));
        }
        input_get_tilt(&tilt);
        st.imu_live = tilt.live;

        push_sfx(game_tick(&game, tilt.ax));
        render_frame(&game, &st, &rt);

        dt = esp_timer_get_time() - t0;
        busy_us += dt;
        draw_us += rt.draw_us;
        flush_us += rt.flush_us;
        if (dt > worst_us) {
            worst_us = dt;
        }
        frames++;

        if (t0 - win_start >= (int64_t)STATS_PERIOD_MS * 1000) {
            int64_t span = t0 - win_start;

            st.fps_x10 = (uint16_t)((int64_t)frames * 10000000 / span);
            ESP_LOGI(TAG,
                     "fps=%u.%u frame_avg=%lldus frame_max=%lldus "
                     "draw=%lldus flush=%lldus "
                     "heap=%u psram=%u imu=%s gesture=%s",
                     st.fps_x10 / 10u, st.fps_x10 % 10u,
                     (long long)(busy_us / frames), (long long)worst_us,
                     (long long)(draw_us / frames),
                     (long long)(flush_us / frames),
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                     tilt.live ? "live" : "sim",
                     gesture_name(tilt.last_gesture));
            win_start = t0;
            busy_us = 0;
            worst_us = 0;
            draw_us = 0;
            flush_us = 0;
            frames = 0;
        }

        vTaskDelayUntil(&wake, pdMS_TO_TICKS(FRAME_MS));
    }
}

void app_start(void)
{
    s_q_sfx = xQueueCreate(4, sizeof(game_sfx_t));
    if (s_q_sfx == NULL) {
        ESP_LOGE(TAG, "sfx queue alloc failed");
        return;
    }
    if (render_begin() != 0) {
        ESP_LOGE(TAG, "display open failed");
        return;
    }
    if (input_begin() != 0) {
        ESP_LOGE(TAG, "input start failed");
        return;
    }
    (void)xTaskCreatePinnedToCore(sfx_task, "sfx", 4096, NULL, 4, NULL, 1);
    (void)xTaskCreatePinnedToCore(game_task, "game", 6144, NULL, 5, NULL, 1);
}
