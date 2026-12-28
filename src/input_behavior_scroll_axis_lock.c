/*
 * Copyright (c) 2024 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_input_behavior_scroll_axis_lock

#include <stdlib.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zephyr/input/input.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/behavior.h>
#include <zmk/endpoints.h>
#include <zmk/hid.h>
#if IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
#include <zmk/pointing/resolution_multipliers.h>
#endif

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

/* reset stale accumulators when a new scroll stroke starts after a pause,
 * mirroring inorichi's reset on scroll-mode entry */
#define SCROLL_AXIS_LOCK_IDLE_RESET_MS 300

/* a new stroke takes its axis after 1/4 of a tick; nothing of it is lost */
#define SCROLL_AXIS_LOCK_START_DIV 4

enum scroll_axis { AXIS_V, AXIS_H, AXIS_NONE };

struct behavior_scroll_axis_lock_data {
    int32_t acc[2];         /* counts of each axis not scrolled yet */
    int32_t rem;            /* what is left under one step, in counts x steps a tick */
    int32_t progress;       /* counts on the locked axis since its last full tick */
    enum scroll_axis axis;  /* the only axis that scrolls now */
    int64_t last_evt_time;
    int64_t last_tick_time; /* of the locked axis */
};

struct behavior_scroll_axis_lock_config {
    int32_t tick;
    int32_t lockout_ms;
};

static void send_scroll(int16_t h, int16_t v) {
#if IS_ENABLED(CONFIG_ZMK_MOUSE)
    zmk_hid_mouse_scroll_set(h, v);
    zmk_endpoints_send_mouse_report();
    zmk_hid_mouse_scroll_set(0, 0);
#endif
}

/* steps the host counts as one tick (wheel detent): 1, or up to 16 with smooth scrolling */
static int32_t steps_per_tick(enum scroll_axis axis) {
#if IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
    struct zmk_pointing_resolution_multipliers m =
        zmk_pointing_resolution_multipliers_get_current_profile();
    return (axis == AXIS_V ? m.wheel : m.hor_wheel) + 1;
#else
    return 1;
#endif
}

static void lock_axis(struct behavior_scroll_axis_lock_data *data, enum scroll_axis axis,
                      int64_t now) {
    data->axis = axis;
    data->acc[!axis] = 0;
    data->rem = 0;
    data->progress = 0;
    data->last_tick_time = now;
}

static int scroll_axis_lock_binding_pressed(struct zmk_behavior_binding *binding,
                                            struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    struct behavior_scroll_axis_lock_data *data = dev->data;
    const struct behavior_scroll_axis_lock_config *config = dev->config;

    struct input_event *evt = (struct input_event *)event.position;
    if (evt->type != INPUT_EV_REL ||
        (evt->code != INPUT_REL_WHEEL && evt->code != INPUT_REL_HWHEEL)) {
        return ZMK_BEHAVIOR_TRANSPARENT;
    }

    int64_t now = k_uptime_get();
    if (now - data->last_evt_time > SCROLL_AXIS_LOCK_IDLE_RESET_MS) {
        data->acc[AXIS_V] = data->acc[AXIS_H] = 0;
        data->axis = AXIS_NONE;
    }
    data->last_evt_time = now;
    data->acc[evt->code == INPUT_REL_WHEEL ? AXIS_V : AXIS_H] += evt->value;

    /* scroll reporting is fully owned here; swallow the event */
    evt->value = 0;

    /* X and Y of one report come as two events: judge them together */
    if (!evt->sync) {
        return ZMK_BEHAVIOR_OPAQUE;
    }

    if (data->axis == AXIS_NONE) {
        /* vertical wins a tie */
        enum scroll_axis axis = abs(data->acc[AXIS_V]) >= abs(data->acc[AXIS_H]) ? AXIS_V : AXIS_H;
        if (abs(data->acc[axis]) * SCROLL_AXIS_LOCK_START_DIV < config->tick) {
            return ZMK_BEHAVIOR_OPAQUE;
        }
        lock_axis(data, axis, now);
    } else if (abs(data->acc[!data->axis]) > config->tick) {
        /* the other axis takes over only when the locked one has made no tick for lockout-ms;
         * a perpendicular jerk before that is discarded, not deferred */
        if (now - data->last_tick_time > config->lockout_ms) {
            lock_axis(data, !data->axis, now);
        } else {
            data->acc[!data->axis] = 0;
        }
    }

    int32_t moved = data->acc[data->axis];
    data->acc[data->axis] = 0;

    data->progress += moved;
    if (abs(data->progress) >= config->tick) {
        data->progress %= config->tick;
        data->last_tick_time = now;
        data->acc[!data->axis] = 0;
    }

    data->rem += moved * steps_per_tick(data->axis);
    int32_t steps = data->rem / config->tick;
    data->rem -= steps * config->tick;
    if (steps) {
        send_scroll(data->axis == AXIS_H ? steps : 0, data->axis == AXIS_V ? steps : 0);
    }

    return ZMK_BEHAVIOR_OPAQUE;
}

static int input_behavior_scroll_axis_lock_init(const struct device *dev) {
    struct behavior_scroll_axis_lock_data *data = dev->data;
    data->axis = AXIS_NONE;
    return 0;
}

static const struct behavior_driver_api behavior_scroll_axis_lock_driver_api = {
    .binding_pressed = scroll_axis_lock_binding_pressed,
};

#define SAL_INST(n)                                                                            \
    static struct behavior_scroll_axis_lock_data behavior_scroll_axis_lock_data_##n = {};      \
    static const struct behavior_scroll_axis_lock_config behavior_scroll_axis_lock_config_##n = { \
        .tick = DT_INST_PROP(n, tick),                                                         \
        .lockout_ms = DT_INST_PROP(n, lockout_ms),                                             \
    };                                                                                         \
    BEHAVIOR_DT_INST_DEFINE(n, input_behavior_scroll_axis_lock_init, NULL,                     \
                            &behavior_scroll_axis_lock_data_##n,                               \
                            &behavior_scroll_axis_lock_config_##n,                             \
                            POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,                  \
                            &behavior_scroll_axis_lock_driver_api);

DT_INST_FOREACH_STATUS_OKAY(SAL_INST)

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
