#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
set -e
cd "$(dirname "$0")/../.."
mkdir -p "${1:-build/engine}"
cc -std=c11 -D_GNU_SOURCE -O2 -g -fsanitize=undefined,address -fno-sanitize=shift -fno-sanitize-recover=undefined -Wall -Wextra -Wno-unused-parameter -Ibase/include -Iapp/dsp tests/engine/test_engine.c app/dsp/pl_scene.c -lm -o build/engine/test
build/engine/test ${1:+"$1"}
