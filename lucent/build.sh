#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME to Android NDK r28c}"
: "${PRELOADER_LIB:?Set PRELOADER_LIB to matching ARM64 libpreloader.so}"
NDK_BIN="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin"
mkdir -p build
"$NDK_BIN/clang++" --target=aarch64-linux-android28 -std=c++20 -O2 -fPIC -shared -fvisibility=hidden -Wall -Wextra -Werror -Wl,--no-undefined -Wl,-soname,liblucent.so -Wl,-z,max-page-size=16384 -Isrc src/mod.cpp "$PRELOADER_LIB" -lEGL -lGLESv3 -llog -ldl -o build/liblucent.so
