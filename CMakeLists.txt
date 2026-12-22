cmake_minimum_required(VERSION 3.22)
project(Lucent VERSION 1.0.5 LANGUAGES CXX)

if(NOT ANDROID OR NOT CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
  message(FATAL_ERROR "Use Android NDK r28c, arm64-v8a")
endif()

set(PRELOADER_LIB "" CACHE FILEPATH "Path to matching ARM64 libpreloader.so")
set(PRELOADER_ANDROID_ROOT "" CACHE PATH "Path to Preloader Android build directory")

# Resolve the compiled shared library explicitly. PRELOADER_ANDROID_ROOT is a
# directory, not a CMake source root; the workflow currently builds the
# library at build-preloader/libpreloader.so.
set(_lucent_preloader "")
if(PRELOADER_LIB)
  if(EXISTS "${PRELOADER_LIB}" AND NOT IS_DIRECTORY "${PRELOADER_LIB}")
    set(_lucent_preloader "${PRELOADER_LIB}")
  else()
    message(FATAL_ERROR "PRELOADER_LIB does not name an existing file: ${PRELOADER_LIB}")
  endif()
elseif(PRELOADER_ANDROID_ROOT)
  set(_lucent_preloader_candidates
    "${PRELOADER_ANDROID_ROOT}/libpreloader.so"
    "${PRELOADER_ANDROID_ROOT}/build/libpreloader.so"
    "${PRELOADER_ANDROID_ROOT}/lib/libpreloader.so"
    "${PRELOADER_ANDROID_ROOT}/lib/arm64-v8a/libpreloader.so"
    "${PRELOADER_ANDROID_ROOT}/build/intermediates/stripped_native_libs/release/out/lib/arm64-v8a/libpreloader.so"
  )
  foreach(_candidate IN LISTS _lucent_preloader_candidates)
    if(EXISTS "${_candidate}" AND NOT IS_DIRECTORY "${_candidate}")
      set(_lucent_preloader "${_candidate}")
      break()
    endif()
  endforeach()
endif()

if(NOT _lucent_preloader)
  message(FATAL_ERROR
    "Could not locate libpreloader.so. Set PRELOADER_LIB to the exact ARM64 shared-library file, "
    "or PRELOADER_ANDROID_ROOT to a directory containing it. "
    "PRELOADER_ANDROID_ROOT='${PRELOADER_ANDROID_ROOT}', PRELOADER_LIB='${PRELOADER_LIB}'")
endif()
message(STATUS "Lucent: linking Preloader library: ${_lucent_preloader}")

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
