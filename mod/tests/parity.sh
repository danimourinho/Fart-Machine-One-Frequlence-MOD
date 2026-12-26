#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Compare the port's engine with the original firmware's. Usage: parity.sh <Fart-Machine-One checkout>
set -eu
here="$(cd "$(dirname "$0")" && pwd)"; fw="$1/firmware/src/dsp"; out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
cc -O2 -ffp-contract=off -DOM_HOST -I"$fw" -c "$fw/omni.c" -o "$out/omni.o"
c++ -std=c++11 -O2 -ffp-contract=off -Wall -Wextra -I"$here/../plugins/fart-tracker" -I"$fw" \
    "$here/parity.cpp" "$out/omni.o" -o "$out/parity"
"$out/parity"
