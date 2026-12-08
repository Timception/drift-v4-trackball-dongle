#!/bin/sh
# SPDX-License-Identifier: MIT
# Host tests with GPIO/sensor fakes; firmware compilation remains a separate check.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM
mkdir -p "$test_dir/include/zephyr/drivers" "$test_dir/include/zephyr/pm" "$test_dir/include/zephyr/sys"
for header in device.h init.h drivers/gpio.h drivers/sensor.h pm/device.h sys/util.h; do
    touch "$test_dir/include/zephyr/$header"
done
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$test_dir/include" -I"$root/boards/shields/drift" \
    "$root/tests/encoder-power/main.c" -o "$test_dir/test"
"$test_dir/test"
