#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
sh backend/rewrite/test.sh
test_dir=$(mktemp -d)
trap 'rm -f "$test_dir"/*; rmdir "$test_dir"' EXIT
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Icommon \
  tests/ui_test.c ui/source/kaihen_ini.c ui/source/module.c ui/source/games.c ui/source/rates.c \
  backend/source/seen.c -o "$test_dir/ui"
"$test_dir/ui"
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Icommon \
  -c ui/source/rates.c -o "$test_dir/rates.o"
c++ -std=gnu++17 -Wall -Wextra -Werror -fsanitize=address,undefined -Icommon -Iui/source \
  tests/overlay_status.cpp "$test_dir/rates.o" -o "$test_dir/overlay-status"
"$test_dir/overlay-status"
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Icommon \
  tests/live_sync.c backend/rewrite/core.c backend/rewrite/settings.c -o "$test_dir/live-sync"
"$test_dir/live-sync"
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Icommon \
  tests/capture.c backend/rewrite/capture.c -o "$test_dir/capture"
"$test_dir/capture"
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Itests/capture_mock -Icommon \
  tests/capture_device.c backend/rewrite/capture.c backend/rewrite/capture_device.c -o "$test_dir/capture-device"
"$test_dir/capture-device"
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined \
  tests/module_scan.c -o "$test_dir/module-scan"
"$test_dir/module-scan"
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Icommon \
  tests/clock_policy.c backend/rewrite/clock_policy.c backend/rewrite/core.c backend/rewrite/settings.c -o "$test_dir/clock-policy"
"$test_dir/clock-policy"
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Itests/clocks_mock -Icommon \
  tests/clock_device.c backend/rewrite/clock_device.c backend/rewrite/clock_policy.c \
  backend/rewrite/core.c backend/rewrite/settings.c -o "$test_dir/clock-device"
"$test_dir/clock-device"
