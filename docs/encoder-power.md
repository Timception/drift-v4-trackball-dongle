# Left encoder power management

The left half uses an EC11 encoder with two internal GPIO pull-ups. Depending
on the encoder's resting position, closed contacts can conduct current through
one or both pull-ups even when the knob is stationary. The ZMK EC11 driver does
not provide a device suspend callback to release those pins.

The left shield's `encoder_power.c` adds a companion PM device. Immediately
before deep sleep it disables both encoder interrupts and disconnects both
inputs, including their pull-ups. If sleep is rolled back, it restores the
inputs, resynchronizes EC11's AB state, clears the suspension-time delta, and
rearms interrupts. It does not replace the EC11 driver or change sensor bindings,
rotation direction, steps per revolution, debounce, or the sleep timeout.

The encoder continues to work during normal use and ordinary idle. After the
existing 45-minute deep-sleep timeout, press a key to wake the left half before
using the encoder. The encoder was not configured as a deep-sleep wake source.

This addresses a sleep-current path; it is not proof that it accounts for a
particular keyboard's battery imbalance. Pull-up current while awake remains.
Reducing that current without losing rotation detection requires a hardware
review (for example, suitable external weak pull-ups or a switched encoder
common). Do not simply remove the pull-ups and leave open contacts floating.

## Hardware validation

Run `sh tests/encoder-power/run.sh` for host tests covering pin disconnection,
resume ordering, and recovery when each suspend-time GPIO operation fails.
These use fakes and do not replace the firmware build or hardware measurements.

1. Measure battery current without USB connected. Compare the original and
   patched left firmware with the encoder stationary at several detents.
2. In a temporary test build, set `CONFIG_ZMK_IDLE_SLEEP_TIMEOUT=60000` in
   `config/drift_left.conf`. Wait over one minute without touching any keys or
   the encoder. Compare sleep current at the same encoder positions.
3. Press a key to wake the left half. Verify clockwise and counterclockwise
   rotation, slow turns, fast turns, and the scroll/volume bindings on each layer.
4. Verify rotation still works after ordinary idle, before deep sleep. Restore
   the original 2700000 ms timeout for normal use.
5. If sleep current remains high, check the battery, charging circuit, board
   leakage, and whether unexpected key/encoder events are preventing sleep.

No battery-life improvement can be quantified until current is measured on
real hardware. The repository's bundled precompiled firmware is unchanged;
build the PR source to test this change.
