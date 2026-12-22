cmake_minimum_required(VERSION 3.22)
project(Lucent VERSION 1.0.4 LANGUAGES CXX)

if(NOT ANDROID OR NOT CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
  message(FATAL_ERROR "Use Android NDK r28c, arm64-v8a")
endif()

set(PRELOADER_LIB "" CACHE FILEPATH "Path to matching ARM64 libpreloader.so")
set(PRELOADER_ANDROID_ROOT "" CACHE PATH "Path to Preloader Android build/root containing libpreloader.so")

# Resolve the compiled Preloader shared library. PRELOADER_ANDROID_ROOT is a
# search root, not necessarily the Preloader source tree.
set(_lucent_preloader "")
if(PRELOADER_LIB)
  if(NOT EXISTS "${PRELOADER_LIB}" OR IS_DIRECTORY "${PRELOADER_LIB}")
    message(FATAL_ERROR "PRELOADER_LIB does not point to an existing file: ${PRELOADER_LIB}")
  endif()
  set(_lucent_preloader "${PRELOADER_LIB}")
elseif(PRELOADER_ANDROID_ROOT)
  set(_lucent_preloader_candidates
    "${PRELOADER_ANDROID_ROOT}/libpreloader.so"
    "${PRELOADER_ANDROID_ROOT}/build/libpreloader.so"
    "${PRELOADER_ANDROID_ROOT}/lib/arm64-v8a/libpreloader.so"
    "${PRELOADER_ANDROID_ROOT}/lib/libpreloader.so"
    "${PRELOADER_ANDROID_ROOT}/build/intermediates/stripped_native_libs/release/out/lib/arm64-v8a/libpreloader.so"
  )
  foreach(_candidate IN LISTS _lucent_preloader_candidates)
    if(EXISTS "${_candidate}" AND NOT IS_DIRECTORY "${_candidate}")
      set(_lucent_preloader "${_candidate}")
      break()
    endif()
  endforeach()

  # Keep find_library as a fallback for conventional library layouts. Use a
  # distinct, initially-unset result variable: find_library skips searching
  # when its result variable is already defined as an empty string.
  if(NOT _lucent_preloader)
    unset(_lucent_preloader_found CACHE)
    unset(_lucent_preloader_found)
    find_library(_lucent_preloader_found
      NAMES preloader
      PATHS
        "${PRELOADER_ANDROID_ROOT}"
        "${PRELOADER_ANDROID_ROOT}/build"
        "${PRELOADER_ANDROID_ROOT}/lib"
        "${PRELOADER_ANDROID_ROOT}/lib/arm64-v8a"
        "${PRELOADER_ANDROID_ROOT}/build/intermediates/stripped_native_libs/release/out/lib/arm64-v8a"
      NO_DEFAULT_PATH
    )
    if(_lucent_preloader_found)
      set(_lucent_preloader "${_lucent_preloader_found}")
    endif()
  endif()
endif()

if(NOT _lucent_preloader OR NOT EXISTS "${_lucent_preloader}")
  message(FATAL_ERROR
    "Preloader library not found. Set PRELOADER_LIB to the full path of an ARM64 libpreloader.so, "
    "or PRELOADER_ANDROID_ROOT to a directory containing it. "
    "Searched root: '${PRELOADER_ANDROID_ROOT}'")
endif()
message(STATUS "Using Preloader library: ${_lucent_preloader}")

add_library(lucent SHARED src/mod.cpp)
set_target_properties(lucent PROPERTIES
  CXX_STANDARD 20
  CXX_STANDARD_REQUIRED YES
  CXX_VISIBILITY_PRESET hidden
)
target_include_directories(lucent PRIVATE src)
target_compile_options(lucent PRIVATE -Wall -Wextra -Werror -fexceptions)
target_link_options(lucent PRIVATE -Wl,--no-undefined -Wl,-z,max-page-size=16384)
target_link_libraries(lucent PRIVATE "${_lucent_preloader}" EGL GLESv3 log dl)
