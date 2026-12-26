/*
 * input.c — IMU task, touch/BOOT polling, command queue.
 */
#include "input.h"

#include "bsp.h"
#include "imu_sim.h"

#include "freertos/FreeRTOS.h" /* IWYU pragma: keep */
#include "freertos/queue.h"
#include "freertos/task.h"

#define IMU_PERIOD_MS     (1000 / GESTURE_RATE_HZ) /* 20 ms */
#define CLASSIFY_EVERY    5    /* run classifier every 5 samples (10 Hz) */
#define GESTURE_COOLDOWN  50   /* samples (1 s) between gesture commands */
#define BOOT_BTN_MASK     2u   /* ws28p: bit1 = BOOT */
#define BOOT_LONG_MS      700

static QueueHandle_t s_q_tilt; /* depth 1, overwrite */
static QueueHandle_t s_q_cmd;  /* depth 8 */
static input_tilt_t s_last;

static void imu_task(void *arg)
{
    static gesture_window_t win; /* 2.4 KB — keep off the task stack */
    float acc[3];
    float gyro[3];
    float t = 0.0f;
    uint32_t rng = 1u;
    unsigned n = 0;
    unsigned cooldown = 0;
    input_tilt_t out = { 0 };
    TickType_t wake = xTaskGetTickCount();

    (void)arg;
    gesture_window_reset(&win);

    for (;;) {
        imu_sample_t s;

        out.live = (bsp_imu_read(acc, gyro) == 0) ? 1u : 0u;
        if (!out.live) {
            imu_sim_fill(acc, gyro, t, &rng);
            t += IMU_PERIOD_MS / 1000.0f;
        }
        s.ax = acc[0];
        s.ay = acc[1];
        s.az = acc[2];
        s.gx = gyro[0];
        s.gy = gyro[1];
        s.gz = gyro[2];
        gesture_window_push(&win, &s);

        if (cooldown > 0u) {
            cooldown--;
        }
        if (++n % CLASSIFY_EVERY == 0u && cooldown == 0u) {
            gesture_t g = gesture_classify(&win);

            out.last_gesture = g;
            if (g == GESTURE_SHAKE) {
                input_post(CMD_SHIELD);
                cooldown = GESTURE_COOLDOWN;
            }
        }

        out.ax = s.ax;
        (void)xQueueOverwrite(s_q_tilt, &out);
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(IMU_PERIOD_MS));
    }
}

int input_begin(void)
{
    s_q_tilt = xQueueCreate(1, sizeof(input_tilt_t));
    s_q_cmd = xQueueCreate(8, sizeof(game_cmd_t));
    if (s_q_tilt == NULL || s_q_cmd == NULL) {
        return -1;
    }
    if (xTaskCreatePinnedToCore(imu_task, "imu", 4096, NULL, 5, NULL, 0) !=
        pdPASS) {
        return -1;
    }
    return 0;
}

void input_post(game_cmd_t cmd)
{
    if (cmd != CMD_NONE && s_q_cmd != NULL) {
        (void)xQueueSend(s_q_cmd, &cmd, 0);
    }
}

game_cmd_t input_next_cmd(void)
{
    game_cmd_t cmd = CMD_NONE;

    if (s_q_cmd != NULL) {
        (void)xQueueReceive(s_q_cmd, &cmd, 0);
    }
    return cmd;
}

void input_get_tilt(input_tilt_t *out)
{
    if (s_q_tilt != NULL) {
        (void)xQueueReceive(s_q_tilt, &s_last, 0);
    }
    *out = s_last;
}

void input_poll_buttons(void)
{
    static uint8_t touch_was;
    static uint8_t boot_was;
    static uint8_t boot_long_sent;
    static TickType_t boot_down_at;
    bsp_touch_sample_t smp;
    uint8_t touching = 0;
    uint8_t boot;

    /* touch: rising edge = tap */
    if (bsp_touch_read(&smp) == 0) {
        touching = (smp.n > 0u || smp.gesture == BOARD_GEST_CLICK) ? 1u : 0u;
    }
    if (touching && !touch_was) {
        input_post(CMD_CONFIRM);
    }
    touch_was = touching;

    /* BOOT: short press on release = confirm, hold = pause */
    boot = (bsp_buttons() & BOOT_BTN_MASK) ? 1u : 0u;
    if (boot && !boot_was) {
        boot_down_at = xTaskGetTickCount();
        boot_long_sent = 0;
    } else if (boot && !boot_long_sent &&
               (xTaskGetTickCount() - boot_down_at) >=
                   pdMS_TO_TICKS(BOOT_LONG_MS)) {
        input_post(CMD_PAUSE);
        boot_long_sent = 1;
    } else if (!boot && boot_was && !boot_long_sent) {
        input_post(CMD_CONFIRM);
    }
    boot_was = boot;
}
