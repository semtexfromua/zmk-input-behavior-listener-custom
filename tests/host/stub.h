/* Just enough of Zephyr and ZMK to run the behaviors' own code on a computer. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CLAMP(v, l, h) ((v) < (l) ? (l) : (v) > (h) ? (h) : (v))
#define CONTAINER_OF(p, t, f) ((t *)((char *)(p)-offsetof(t, f)))
#define LOG_MODULE_DECLARE(...)
#define IS_ENABLED(x) 1
#define K_MSEC(x) (x)
#define INPUT_EV_REL 2
#define INPUT_REL_X 0
#define INPUT_REL_Y 1
#define INPUT_REL_HWHEEL 6
#define INPUT_REL_WHEEL 8
#define ZMK_BEHAVIOR_OPAQUE 0
#define ZMK_BEHAVIOR_TRANSPARENT 1
#define ZMK_EV_EVENT_BUBBLE 0

struct device { const char *name; const void *config; void *data; const void *api; };
struct input_event { const struct device *dev; uint8_t sync; uint8_t type; uint16_t code; int32_t value; };
struct k_work { int unused; };
struct k_work_delayable { struct k_work work; void (*fn)(struct k_work *); int64_t due; bool on; };
struct zmk_behavior_binding { const char *behavior_dev; uint32_t param1, param2; };
struct zmk_behavior_binding_event { int layer; int64_t timestamp; uintptr_t position; };
typedef int (*binding_fn)(struct zmk_behavior_binding *, struct zmk_behavior_binding_event);
struct behavior_driver_api { binding_fn binding_pressed, binding_released; void *sensor_binding_process, *sensor_binding_accept_data; };
typedef int zmk_event_t;
struct zmk_pointing_resolution_multipliers { uint8_t wheel, hor_wheel; };

extern int64_t now_ms;
extern bool layer_on;
extern struct k_work_delayable *works[8];
extern int n_works;

static inline int64_t k_uptime_get(void) { return now_ms; }
static inline bool zmk_keymap_layer_active(uint8_t l) { return layer_on; }
static inline void k_work_init_delayable(struct k_work_delayable *w, void (*f)(struct k_work *)) {
    w->fn = f;
    w->on = false;
    works[n_works++] = w;
}
static inline void k_work_schedule(struct k_work_delayable *w, int64_t d) {
    if (!w->on) {
        w->on = true;
        w->due = now_ms + d;
    }
}
const struct device *zmk_behavior_get_binding(const char *);
struct zmk_pointing_resolution_multipliers zmk_pointing_resolution_multipliers_get_current_profile(void);
void zmk_hid_mouse_scroll_set(int16_t, int16_t);
int zmk_endpoints_send_mouse_report(void);
#define INPUT_EV_KEY 1
#define INPUT_EV_ABS 3
#define INPUT_BTN_0 0x100
#define INPUT_BTN_1 0x101
#define INPUT_BTN_2 0x102
#define INPUT_BTN_3 0x103
#define INPUT_BTN_4 0x104
#define INPUT_BTN_8 0x108
#define ZMK_KEYMAP_LAYERS_LEN 6
#define BIT(n) (1U<<(n))
#define WRITE_BIT(v,b,s) ((v)=(s)?(v)|BIT(b):(v)&~BIT(b))
#define LOG_WRN(...)
#define DT_INST_FOREACH_STATUS_OKAY(x) 1 +
#define SENSOR_CHAN_ALL 0
#define BEHAVIOR_SENSOR_BINDING_PROCESS_MODE_TRIGGER 0
enum behavior_sensor_binding_process_mode{BSP};
struct zmk_sensor_config{int x;}; struct zmk_sensor_channel_data{struct{uintptr_t val1;}value;int channel;};
int cur_layer(void); 
#define zmk_keymap_highest_layer_active() cur_layer()
void zmk_hid_mouse_movement_set(int16_t,int16_t); int zmk_hid_mouse_button_press(int); int zmk_hid_mouse_button_release(int);
int behavior_sensor_keymap_binding_accept_data(struct zmk_behavior_binding*,struct zmk_behavior_binding_event,const struct zmk_sensor_config*,size_t,const struct zmk_sensor_channel_data*);
int behavior_sensor_keymap_binding_process(struct zmk_behavior_binding*,struct zmk_behavior_binding_event,enum behavior_sensor_binding_process_mode);
