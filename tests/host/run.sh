#!/bin/sh
# The behaviors' own C code on this computer, without Zephyr: tests/host/run.sh
set -e
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for h in zephyr/kernel zephyr/device zephyr/input/input zephyr/dt-bindings/input/input-event-codes zephyr/sys/util \
    zephyr/logging/log drivers/behavior zmk/keymap zmk/behavior zmk/event_manager zmk/events/layer_state_changed \
    zmk/endpoints zmk/hid zmk/pointing/resolution_multipliers; do
    mkdir -p "$out/$(dirname $h)"
    echo '#include "stub.h"' >"$out/$h.h"
done
# all but the devicetree instances at the end of each file
for b in move_to_keypress scroll_axis_lock; do
    { sed -e 's/^#if DT_HAS_COMPAT_STATUS_OKAY.*/#if 1/' -e '/^#define .*(n\(, .*\)\?) .*\\$\|^#define MOVE_TO_KEYPRESS_BINDING/,$d' \
        "../../src/input_behavior_$b.c"; echo '#endif'; } >"$out/$b.inc"
done
${CC:-cc} -std=gnu11 -Wall -Wno-unused-function -Wno-unused-variable -I. -I"$out" -I../../src test.c -o "$out/test"
"$out/test"
