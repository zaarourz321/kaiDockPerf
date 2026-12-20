#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
test_dir=$(mktemp -d)
trap 'rm -f "$test_dir"/*; rmdir "$test_dir"' EXIT
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -g -Icommon \
  backend/rewrite/test.c backend/rewrite/core.c backend/rewrite/settings.c backend/rewrite/store.c \
  -o "$test_dir/test"
"$test_dir/test"
cc -std=gnu11 -Wall -Wextra -Werror -Icommon tests/abi.c -o "$test_dir/abi"
"$test_dir/abi"
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -g -Itests/ipc_mock -Icommon \
  tests/ipc_roundtrip.c ui/source/client.c backend/rewrite/core.c backend/rewrite/settings.c \
  -o "$test_dir/roundtrip"
"$test_dir/roundtrip"
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -g -Itests/ipc_mock -Icommon \
  tests/request_no_io.c backend/rewrite/core.c backend/rewrite/settings.c -Wl,--wrap,fopen \
  -o "$test_dir/no-io"
"$test_dir/no-io"
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined tests/observed.c -o "$test_dir/observed"
"$test_dir/observed"
