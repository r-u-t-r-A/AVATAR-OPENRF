#!/bin/bash
# Builds libt4u.so (the RTL8812BU's receiver) for this PC into build/linux, after get_radio.sh. Then build pc/ as usual: it takes the library when it is there.
# Needs a C++20 compiler, CMake, pkg-config and libusb-1.0. ARCH: the processor to build for (native).
set -e; cd "$(dirname "$0")"; W=${T4U_WSDR:-$PWD/build/wifi-sdr}; B=${T4U_BUILD:-build/linux}
[ -s "$W/fw/stream8822b_res.h" ] || { echo "Run native/t4u/get_radio.sh first."; exit 1; }
cmake -S . -B "$B" -DCMAKE_BUILD_TYPE=Release -DARCH="${ARCH:-native}" -DDEVOURER_LOG_MAX_LEVEL=INFO -DT4U_WSDR="$W" -DT4U_FW="${T4U_FW:-$W/fw}" >/dev/null
cmake --build "$B" -j "$(nproc)" --target t4u; ls -la "$B/libt4u.so"
