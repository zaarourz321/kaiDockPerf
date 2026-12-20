#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
make -C backend clean
make -C backend
make -C hook clean
make -C hook
make -C ui clean
make -C ui
make -C overlay clean
make -C overlay -j4
sh tests/run.sh
