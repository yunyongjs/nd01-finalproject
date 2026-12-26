/*
 * gesture — IMU motion classifier slot.
 *
 * The window matches the Mini-Project 2 IMU dataset exactly:
 * 50 Hz, 100 samples (2.0 s), columns ax ay az (m/s^2) gx gy gz (rad/s),
 * labels idle / shake / lift / walk / run.
 *
 * gesture_classify() is a HEURISTIC PLACEHOLDER (shake only). Replace its
 * body with the trained Edge AI model; nothing else in the app changes.
 * Pure C — builds on host for tests.
 */
#ifndef ND01_GESTURE_H
#define ND01_GESTURE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GESTURE_RATE_HZ 50
#define GESTURE_WINDOW  100 /* 2.0 s @ 50 Hz, same as the dataset CSVs */

typedef struct {
    float ax, ay, az; /* m/s^2 */
    float gx, gy, gz; /* rad/s */
} imu_sample_t;

/* Same order as the dataset labels. */
typedef enum {
    GESTURE_IDLE = 0,
    GESTURE_SHAKE,
    GESTURE_LIFT,
    GESTURE_WALK,
    GESTURE_RUN,
    GESTURE_COUNT
} gesture_t;

typedef struct {
    imu_sample_t buf[GESTURE_WINDOW]; /* ring buffer */
    uint16_t head;                    /* next write index */
    uint16_t count;                   /* valid samples (<= GESTURE_WINDOW) */
} gesture_window_t;

void gesture_window_reset(gesture_window_t *w);
void gesture_window_push(gesture_window_t *w, const imu_sample_t *s);

/* i = 0 is the oldest sample in the window. */
const imu_sample_t *gesture_window_at(const gesture_window_t *w, uint16_t i);

gesture_t gesture_classify(const gesture_window_t *w);
const char *gesture_name(gesture_t g);

#ifdef __cplusplus
}
#endif

#endif /* ND01_GESTURE_H */
