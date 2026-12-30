#include "stub.h"

int64_t now_ms = 100000;
bool layer_on = true;
struct k_work_delayable *works[8];
int n_works;

#include "move_to_keypress.inc"
#undef DT_DRV_COMPAT
#include "scroll_axis_lock.inc"
#include "../../src/pointer_accel.h"

static int failed;
#define CHECK(ok, ...)                                                                             \
    do {                                                                                           \
        bool ok_ = (ok);                                                                           \
        failed += !ok_;                                                                            \
        printf(ok_ ? "ok    " : "FAIL  ");                                                         \
        printf(__VA_ARGS__);                                                                       \
        puts("");                                                                                  \
    } while (0)

/* ---- the keyboard around the two behaviors */
static int held[4], presses, vertical, late;
static int sh, sv, sum_h, sum_v;
static struct zmk_pointing_resolution_multipliers mult;

static int kp_press(struct zmk_behavior_binding *b, struct zmk_behavior_binding_event e) { held[b->param1]++; presses++; vertical += b->param1 > 1; return 0; }
static int kp_release(struct zmk_behavior_binding *b, struct zmk_behavior_binding_event e) { held[b->param1]--; return 0; }
static const struct behavior_driver_api kp_api = {kp_press, kp_release};
static const struct device kp = {"kp", NULL, NULL, &kp_api};
static struct behavior_move_to_keypress_data arrow_data;
static struct behavior_move_to_keypress_config arrow_cfg = {
    250, 200, 300, 15, false, false, true, {{"kp", 0}, {"kp", 1}, {"kp", 2}, {"kp", 3}}};
static const struct device arrow = {"arrow", &arrow_cfg, &arrow_data, NULL};
static struct behavior_scroll_axis_lock_data scroll_data;
static const struct behavior_scroll_axis_lock_config scroll_cfg = {100, 250};
static const struct device scroll = {"scroll", &scroll_cfg, &scroll_data, NULL};

const struct device *zmk_behavior_get_binding(const char *n) { return n[0] == 'k' ? &kp : n[0] == 'a' ? &arrow : &scroll; }
struct zmk_pointing_resolution_multipliers zmk_pointing_resolution_multipliers_get_current_profile(void) { return mult; }
void zmk_hid_mouse_scroll_set(int16_t h, int16_t v) { sh = h; sv = v; }
int zmk_endpoints_send_mouse_report(void) { sum_h += sh; sum_v += sv; return 0; }

static void run(int64_t ms) {
    for (int64_t end = now_ms + ms; now_ms < end;) {
        now_ms++;
        for (int i = 0; i < n_works; i++) {
            if (works[i]->on && now_ms >= works[i]->due + late) {
                works[i]->on = false;
                works[i]->fn(&works[i]->work);
            }
        }
    }
}

static void send(const char *dev, binding_fn f, int code, int v, bool sync) {
    struct input_event e = {.sync = sync, .type = INPUT_EV_REL, .code = code, .value = v};
    struct zmk_behavior_binding b = {dev};
    f(&b, (struct zmk_behavior_binding_event){.layer = 2, .position = (uintptr_t)&e, .timestamp = now_ms});
}

/* one report of the sensor: X first, then Y; the last one has sync */
static void roll_arrows(int x, int y) {
    if (x) send("arrow", move_to_keypress_keymap_binding_pressed, INPUT_REL_X, x, !y);
    if (y) send("arrow", move_to_keypress_keymap_binding_pressed, INPUT_REL_Y, y, true);
}
static void roll_scroll(int x, int y) {
    if (x) send("scroll", scroll_axis_lock_binding_pressed, INPUT_REL_HWHEEL, x, !y);
    if (y) send("scroll", scroll_axis_lock_binding_pressed, INPUT_REL_WHEEL, y, true);
}
static void many(int n, int x, int y) {
    while (n--) {
        roll_scroll(x, y);
        now_ms += 8;
    }
}

static void fresh(void) {
    now_ms += 5000;
    n_works = 0;
    late = presses = vertical = sum_h = sum_v = 0;
    layer_on = true;
    mult = (struct zmk_pointing_resolution_multipliers){0, 0};
    for (int i = 0; i < 4; i++) held[i] = 0;
    arrow_data = (struct behavior_move_to_keypress_data){0};
    input_behavior_move_to_keypress_init(&arrow);
    scroll_data = (struct behavior_scroll_axis_lock_data){0};
    input_behavior_scroll_axis_lock_init(&scroll);
}
static bool any_held(void) { return held[0] || held[1] || held[2] || held[3]; }

/* ---- cursor acceleration: scale 1/6, as on the keyboard */
static const int32_t curve[] = {500, 50, 3000, 100, 15000, 250};
static struct pointer_accel accel;
static int moved_x, moved_y;
static int32_t turn_cos = POINTER_ACCEL_ONE, turn_sin;

static void cursor(int n, int x, int y, int dt) {
    while (n--) {
        int16_t rx = x, ry = y;
        pointer_accel_apply(&accel, curve, 3, 1, 6, turn_cos, turn_sin, &rx, &ry, now_ms);
        moved_x += rx;
        moved_y += ry;
        now_ms += dt;
    }
}
static void cursor_fresh(void) {
    now_ms += 5000;
    accel = (struct pointer_accel){0};
    moved_x = moved_y = 0;
}

static void test_accel(void) {
    int32_t in[] = {0, 500, 1750, 3000, 9000, 15000, 60000}, want[] = {50, 50, 75, 100, 175, 250, 250};
    for (int i = 0; i < 7; i++) {
        int32_t got = pointer_accel_percent(curve, 3, in[i]);
        CHECK(got == want[i], "accel: %d counts/s -> %d%% (%d%%)", in[i], want[i], got);
    }

    cursor_fresh();
    cursor(3000, 1, 0, 8); /* 125 counts/s */
    CHECK(abs(moved_x - 250) <= 1, "accel: a slow roll goes at half speed and loses nothing (%d of 250)", moved_x);
    cursor_fresh();
    cursor(500, -160, 0, 8); /* 20000 counts/s */
    CHECK(abs(moved_x + 33333) < 300, "accel: a flick goes at 2.5 (%d of -33333)", moved_x);
    cursor_fresh();
    cursor(300, 24, 0, 8); /* 3000 counts/s */
    CHECK(abs(moved_x - 1200) < 20, "accel: an ordinary roll keeps its speed (%d of 1200)", moved_x);

    cursor_fresh();
    cursor(500, 60, 30, 8);
    CHECK(abs(moved_x - 2 * moved_y) <= 3, "accel: the direction is kept (x %d y %d)", moved_x, moved_y);

    int last = 0, drops = 0;
    for (int v = 1; v <= 200; v++) {
        cursor_fresh();
        cursor(100, v, 0, 8);
        drops += moved_x < last;
        last = moved_x;
    }
    CHECK(!drops, "accel: a faster ball never moves the cursor slower (%d times)", drops);

    cursor_fresh();
    cursor(100, 160, 0, 8);
    now_ms += 3000;
    moved_x = 0;
    cursor(1, 12, 0, 8);
    CHECK(moved_x == 1, "accel: a touch after a flick and a pause is slow again (%d)", moved_x);

    /* 15 degrees: a ball rolled up and to the left by them moves the cursor straight up */
    turn_cos = 0.9659258f * POINTER_ACCEL_ONE;
    turn_sin = 0.2588190f * POINTER_ACCEL_ONE;
    cursor_fresh();
    cursor(500, -26, -97, 8);
    CHECK(moved_y < -7000 && abs(moved_x) < -moved_y / 100, "turn: up and left by 15 degrees becomes up (x %d y %d)", moved_x, moved_y);
    cursor_fresh();
    cursor(3000, 0, -1, 8); /* 3000 counts at half of 1/6 */
    CHECK(abs(moved_y + 241) <= 1 && abs(moved_x - 64) <= 1, "turn: the slowest roll is turned too, nothing lost (x %d of 64, y %d of -241)", moved_x, moved_y);
    turn_cos = POINTER_ACCEL_ONE;
    turn_sin = 0;

    cursor_fresh();
    for (int i = 0; i < 300; i++) cursor(1, 24, 0, i % 2 ? 1 : 15); /* reports in pairs, as over the dongle */
    CHECK(abs(moved_x - 1200) < 240, "accel: uneven report times change little (%d of 1200)", moved_x);
}

/* ---- arrows with acceleration, on the same thresholds: 200 counts across, 300 down */
static int arrows(int reports, int x, int y) {
    fresh();
    while (reports--) {
        roll_arrows(x, y);
        run(8);
    }
    run(100);
    return presses;
}

static void test_arrow_accel(void) {
    int plain = arrows(500, 64, 0);
    static const int32_t points[] = {500, 60, 3000, 100, 10000, 250};
    memcpy(arrow_cfg.accel_points, points, sizeof(points));
    arrow_cfg.accel_count = 3;

    int n = arrows(2000, 3, 0); /* 375 counts/s: 6000 counts at 60% */
    CHECK(n == 18, "arrow accel: slowly they come at 60%% (%d of 18)", n);
    n = arrows(1000, 24, 0); /* 3000 counts/s */
    CHECK(abs(n - 120) <= 2, "arrow accel: an ordinary roll is as before (%d of 120)", n);
    n = arrows(500, 64, 0); /* 8000 counts/s for 4 s */
    CHECK(n > plain * 3 / 2 && n <= 4000 / 15, "arrow accel: a fast roll runs further (%d, was %d)", n, plain);

    n = arrows(1000, 0, 24);
    CHECK(abs(n - 80) <= 2, "arrow accel: down has its own threshold (%d of 80)", n);

    fresh();
    for (int k = 0; k < 500; k++) {
        roll_arrows(64, 20);
        run(8);
    }
    CHECK(presses && !vertical, "arrow accel: a tilted roll across does not jump lines (%d of %d)", vertical, presses);

    int stuck = 0;
    for (int off = 0; off < 200; off++) {
        fresh();
        late = off % 20;
        for (int t = 0; t < 600 + off; t++) {
            if (t % 8 == 0) roll_arrows(90, off % 3 ? 0 : 90);
            run(1);
        }
        layer_on = false;
        run(100);
        stuck += any_held();
    }
    CHECK(!stuck, "arrow accel: none stays pressed when the layer goes (%d of 200 did)", stuck);
    arrow_cfg.accel_count = 0;
}

int main(void) {
    int stuck = 0;
    for (int off = 0; off < 200; off++) {
        fresh();
        for (int t = 0; t < 600 + off; t++) {
            if (t % 16 == 0) roll_arrows(40, 0);
            run(1);
        }
        layer_on = false;
        run(100);
        stuck += any_held();
    }
    CHECK(!stuck, "arrows: none stays pressed when the layer goes while the ball rolls (%d of 200 did)", stuck);

    stuck = 0;
    for (int l = 0; l <= 40; l++) {
        fresh();
        late = l;
        for (int k = 0; k < 200; k++) {
            roll_arrows(k % 3 ? 210 : 0, k % 3 ? 0 : -310);
            run(16);
        }
        run(200);
        stuck += any_held();
    }
    CHECK(!stuck, "arrows: every press gets its own release with the work queue 0..40 ms late (%d of 41 did not)", stuck);

    fresh();
    for (int k = 0; k < 200; k++) {
        roll_arrows(40, 0);
        run(16);
    }
    CHECK(presses == 40, "arrows: 8000 counts at 200 each are 40 arrows (%d)", presses);

    fresh();
    roll_arrows(199, 0);
    run(60000);
    roll_arrows(1, 0);
    run(50);
    CHECK(presses == 0, "arrows: motion from before a pause is forgotten (%d)", presses);

    int speeds[] = {1, 10, 30, 51, 60, 90, 101, 150, 350, 600};
    for (int m = 0; m <= 15; m += 15) {
        for (int i = 0; i < 10; i++) {
            fresh();
            mult = (struct zmk_pointing_resolution_multipliers){m, m};
            many(400, 0, speeds[i]);
            int want = 400 * speeds[i] * (m + 1) / 100;
            CHECK(abs(sum_v - want) <= 1 && !sum_h, "scroll x%d: %3d counts a report give all their motion (%d of %d)", m + 1, speeds[i], sum_v, want);
        }
    }

    fresh();
    mult.wheel = mult.hor_wheel = 15;
    many(200, 0, 1);
    many(200, 0, -1);
    CHECK(abs(sum_v) <= 1, "scroll: there and back ends where it began (%d)", sum_v);

    fresh();
    many(200, 150, 40);
    CHECK(sum_h == 300 && !sum_v, "scroll: mostly sideways goes sideways only (h %d v %d)", sum_h, sum_v);
    fresh();
    many(200, 40, 150);
    CHECK(sum_v == 300 && !sum_h, "scroll: mostly down goes down only (h %d v %d)", sum_h, sum_v);
    fresh();
    mult.wheel = mult.hor_wheel = 15;
    many(1, 30, 40);
    many(100, 0, 40);
    CHECK(sum_v && !sum_h, "scroll: X and Y of one report are judged together (h %d v %d)", sum_h, sum_v);

    fresh();
    many(50, 0, 60);
    many(3, 120, 0);
    many(50, 0, 60);
    CHECK(!sum_h, "scroll: a jerk sideways is ignored (h %d)", sum_h);
    fresh();
    many(50, 0, 60);
    int v = sum_v;
    many(60, 60, 0);
    CHECK(sum_h > 10 && sum_v == v, "scroll: rolling on sideways changes the axis (h %d)", sum_h);

    test_accel();
    test_arrow_accel();

    printf("%d failed\n", failed);
    return failed != 0;
}
