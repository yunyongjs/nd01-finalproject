/*
 * gesture.c — window buffer + placeholder classifier.
 */
#include "gesture.h"

#include <string.h>

/* Heuristic: a left-right shake makes ax swing hard over a short span. */
#define SHAKE_SPAN       25    /* last 0.5 s */
#define SHAKE_MAD_MPS2   5.0f  /* mean |ax - mean(ax)| threshold */

void gesture_window_reset(gesture_window_t *w)
{
    memset(w, 0, sizeof(*w));
}

void gesture_window_push(gesture_window_t *w, const imu_sample_t *s)
{
    w->buf[w->head] = *s;
    w->head = (uint16_t)((w->head + 1u) % GESTURE_WINDOW);
    if (w->count < GESTURE_WINDOW) {
        w->count++;
    }
}

const imu_sample_t *gesture_window_at(const gesture_window_t *w, uint16_t i)
{
    uint16_t start = (uint16_t)((w->head + GESTURE_WINDOW - w->count) %
                                GESTURE_WINDOW);

    return &w->buf[(start + i) % GESTURE_WINDOW];
}

gesture_t gesture_classify(const gesture_window_t *w)
{
    /*
     * TODO(edge-ai): replace this heuristic with the model trained on
     * data/imu_dataset from nd01-mini-project-2. Feed all GESTURE_WINDOW
     * samples (gesture_window_at(w, 0..99)) and return the argmax label.
     */
    uint16_t n = w->count < SHAKE_SPAN ? w->count : SHAKE_SPAN;
    uint16_t first = (uint16_t)(w->count - n);
    float mean = 0.0f;
    float mad = 0.0f;
    uint16_t i;

    if (n < SHAKE_SPAN) {
        return GESTURE_IDLE;
    }
    for (i = 0; i < n; i++) {
        mean += gesture_window_at(w, (uint16_t)(first + i))->ax;
    }
    mean /= (float)n;
    for (i = 0; i < n; i++) {
        float d = gesture_window_at(w, (uint16_t)(first + i))->ax - mean;
        mad += d < 0.0f ? -d : d;
    }
    mad /= (float)n;

    return mad > SHAKE_MAD_MPS2 ? GESTURE_SHAKE : GESTURE_IDLE;
}

const char *gesture_name(gesture_t g)
{
    static const char *const names[GESTURE_COUNT] = {
        "idle", "shake", "lift", "walk", "run",
    };

    return (g < GESTURE_COUNT) ? names[g] : "?";
}
