#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME to Android NDK r28c}"

resolve_preloader() {
  if [[ -n "${PRELOADER_LIB:-}" && -f "${PRELOADER_LIB}" ]]; then
    printf '%s\n' "${PRELOADER_LIB}"
    return 0
  fi
  if [[ -n "${PRELOADER_ANDROID_ROOT:-}" ]]; then
    local root="$PRELOADER_ANDROID_ROOT"
    local candidate
    for candidate in \
      "$root/libpreloader.so" \
      "$root/build/libpreloader.so" \
      "$root/lib/arm64-v8a/libpreloader.so" \
      "$root/lib/libpreloader.so" \
      "$root/build/intermediates/stripped_native_libs/release/out/lib/arm64-v8a/libpreloader.so"
    do
      if [[ -f "$candidate" ]]; then
        printf '%s\n' "$candidate"
        return 0
      fi
    done
  fi
  echo "Set PRELOADER_ANDROID_ROOT (preferred, contains libpreloader.so) or PRELOADER_LIB to matching ARM64 libpreloader.so" >&2
  return 1
}

PRELOADER_LIB_RESOLVED="$(resolve_preloader)"
NDK_BIN="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin"
mkdir -p build
"$NDK_BIN/clang++" --target=aarch64-linux-android28 -std=c++20 -O2 -fPIC -shared -fvisibility=hidden \
  -Wall -Wextra -Werror -fexceptions \
  -Wl,--no-undefined -Wl,-soname,liblucent.so -Wl,-z,max-page-size=16384 \
  -Isrc src/mod.cpp "$PRELOADER_LIB_RESOLVED" -lEGL -lGLESv3 -llog -ldl -o build/liblucent.so
