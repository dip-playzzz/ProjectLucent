cmake_minimum_required(VERSION 3.22)
project(Lucent VERSION 1.0.5 LANGUAGES CXX)

if(NOT ANDROID OR NOT CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
  message(FATAL_ERROR "Use Android NDK r28c, arm64-v8a")
endif()

set(PRELOADER_LIB "" CACHE FILEPATH "Path to matching ARM64 libpreloader.so")
set(PRELOADER_ANDROID_ROOT "" CACHE PATH "Path to Preloader Android root/build containing libpreloader.so")

set(_lucent_preloader "")
if(PRELOADER_LIB AND EXISTS "${PRELOADER_LIB}")
  set(_lucent_preloader "${PRELOADER_LIB}")
elseif(PRELOADER_ANDROID_ROOT)
  unset(_lucent_preloader_found CACHE)
  set(_lucent_preloader_found "_lucent_preloader_found-NOTFOUND")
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

if(NOT _lucent_preloader OR NOT EXISTS "${_lucent_preloader}")
  message(FATAL_ERROR "Set PRELOADER_ANDROID_ROOT (preferred, contains libpreloader.so) or PRELOADER_LIB to matching ARM64 libpreloader.so")
endif()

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
