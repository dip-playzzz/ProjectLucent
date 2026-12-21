#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME to Android NDK r28c}"
: "${PRELOADER_ANDROID_ROOT:?Set PRELOADER_ANDROID_ROOT to the Preloader 0.2.3 source checkout}"

cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-28 \
  -DPRELOADER_ANDROID_ROOT="$PRELOADER_ANDROID_ROOT"

cmake --build build --parallel "${BUILD_JOBS:-2}"
