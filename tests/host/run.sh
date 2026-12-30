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
# handle_rel_code is in two of the files, and the listener passes the event as an address in 32 bits
sed -e '/^#define IBL_EXTRACT_BINDING/,$d' -e 's/\bhandle_rel_code\b/listener_handle_rel_code/g' \
    ../../src/input_behavior_listener.c >"$out/listener.inc"
flags="-std=gnu11 -O1 -w -Wno-int-conversion -fpermissive -fsanitize=address,undefined -fno-sanitize-recover=undefined"
for t in test listener; do
    ${CC:-cc} $flags -I. -I"$out" -I../../src $t.c -o "$out/$t" -lm
done
"$out/test"
"$out/listener"
