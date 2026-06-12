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

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

/* reset stale accumulators when a new scroll stroke starts after a pause,
 * mirroring inorichi's reset on scroll-mode entry */
#define SCROLL_AXIS_LOCK_IDLE_RESET_MS 300

struct behavior_scroll_axis_lock_data {
    int32_t acc_x;
    int32_t acc_y;
    int64_t last_evt_time;
    int64_t last_x_tick_time;
    int64_t last_y_tick_time;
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

static int scroll_axis_lock_binding_pressed(struct zmk_behavior_binding *binding,
                                            struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    struct behavior_scroll_axis_lock_data *data = dev->data;
    const struct behavior_scroll_axis_lock_config *config = dev->config;

    struct input_event *evt = (struct input_event *)event.position;
    if (evt->type != INPUT_EV_REL || !evt->value) {
        return ZMK_BEHAVIOR_TRANSPARENT;
    }
    if (evt->code != INPUT_REL_WHEEL && evt->code != INPUT_REL_HWHEEL) {
        return ZMK_BEHAVIOR_TRANSPARENT;
    }

    int64_t now = k_uptime_get();
    if (now - data->last_evt_time > SCROLL_AXIS_LOCK_IDLE_RESET_MS) {
        data->acc_x = 0;
        data->acc_y = 0;
    }
    data->last_evt_time = now;

    if (evt->code == INPUT_REL_WHEEL) {
        data->acc_y += evt->value;
    } else {
        data->acc_x += evt->value;
    }

    /* winner-takes-all: one tick on a single axis, then both accumulators
     * reset so the weaker axis never builds up (vertical has priority).
     * After a tick the opposite axis is locked out for lockout-ms; a
     * perpendicular jerk crossing the threshold while locked is discarded,
     * not deferred. */
    if (abs(data->acc_y) > config->tick) {
        if (now - data->last_x_tick_time > config->lockout_ms) {
            send_scroll(0, data->acc_y > 0 ? 1 : -1);
            data->last_y_tick_time = now;
            data->acc_x = 0;
            data->acc_y = 0;
        } else {
            data->acc_y = 0;
        }
    } else if (abs(data->acc_x) > config->tick) {
        if (now - data->last_y_tick_time > config->lockout_ms) {
            send_scroll(data->acc_x > 0 ? 1 : -1, 0);
            data->last_x_tick_time = now;
            data->acc_x = 0;
            data->acc_y = 0;
        } else {
            data->acc_x = 0;
        }
    }

    /* scroll reporting is fully owned here; swallow the event */
    evt->value = 0;
    return ZMK_BEHAVIOR_OPAQUE;
}

static int input_behavior_scroll_axis_lock_init(const struct device *dev) {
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
