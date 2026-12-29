/*
 * Copyright (c) 2024 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <zephyr/sys/util.h>

/* Time between two reports, as far as it tells the speed: reports that come bunched are not
 * a flick, and the first one after a pause is not a crawl of the whole pause. */
#define POINTER_ACCEL_MIN_DT_MS 8
#define POINTER_ACCEL_MAX_DT_MS 40

/* pairs of speed and percent in accel-points */
#define ACCEL_MAX_POINTS 8

/* 1.0 for the cosine and the sine of a turn */
#define POINTER_ACCEL_ONE 16384

struct pointer_accel {
    int64_t last_time;
    int32_t speed; /* counts per second, smoothed */
    int32_t rem_x;
    int32_t rem_y;
};

/* points: speed, percent, speed, percent, ... by rising speed; straight lines between them */
static inline int32_t pointer_accel_percent(const int32_t *points, int count, int32_t speed) {
    if (speed <= points[0]) {
        return points[1];
    }
    for (int i = 1; i < count; i++) {
        const int32_t *a = &points[2 * (i - 1)], *b = &points[2 * i];
        if (speed < b[0]) {
            return a[1] + (int32_t)((int64_t)(b[1] - a[1]) * (speed - a[0]) / (b[0] - a[0]));
        }
    }
    return points[2 * count - 1];
}

static inline int16_t pointer_accel_scale(int64_t value, int32_t mul, int32_t div, int32_t *rem) {
    int64_t total = value * mul + *rem;
    int64_t out = total / div;
    *rem = (int32_t)(total - out * div);
    return (int16_t)CLAMP(out, INT16_MIN, INT16_MAX);
}

/* One whole report: x and y of the sensor in, of the cursor out. Both get the same factor. The turn
 * is clockwise on the screen, and one with the scale: a turn of its own would round slow motion to 0. */
static inline void pointer_accel_apply(struct pointer_accel *a, const int32_t *points, int count,
                                       int32_t multiplier, int32_t divisor, int32_t cos_q, int32_t sin_q,
                                       int16_t *x, int16_t *y, int64_t now) {
    int64_t gap = now - a->last_time;
    int32_t dt = (int32_t)CLAMP(gap, POINTER_ACCEL_MIN_DT_MS, POINTER_ACCEL_MAX_DT_MS);
    int32_t ax = abs(*x), ay = abs(*y);
    /* the length of (x, y) within 7%, without a square root */
    int32_t length = ax > ay ? ax + ay * 3 / 8 : ay + ax * 3 / 8;
    int32_t speed = length * 1000 / dt;

    a->speed = gap > POINTER_ACCEL_MAX_DT_MS ? speed : (a->speed + speed) / 2;
    a->last_time = now;

    int32_t mul = multiplier * pointer_accel_percent(points, count, a->speed);
    int32_t div = divisor * 100 * POINTER_ACCEL_ONE;
    int64_t turned_x = (int64_t)*x * cos_q - (int64_t)*y * sin_q;
    int64_t turned_y = (int64_t)*x * sin_q + (int64_t)*y * cos_q;
    *x = pointer_accel_scale(turned_x, mul, div, &a->rem_x);
    *y = pointer_accel_scale(turned_y, mul, div, &a->rem_y);
}
