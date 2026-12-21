cmake_minimum_required(VERSION 3.22)
project(Lucent VERSION 1.0.0 LANGUAGES CXX)

if(NOT ANDROID OR NOT CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
  message(FATAL_ERROR "Use Android NDK r28c with ABI arm64-v8a")
endif()

set(PRELOADER_ANDROID_ROOT "" CACHE PATH "Path to LiteLDev/preloader-android 0.2.3")
if(NOT EXISTS "${PRELOADER_ANDROID_ROOT}/CMakeLists.txt" OR
   NOT EXISTS "${PRELOADER_ANDROID_ROOT}/include/pl/Mod.hpp" OR
   NOT EXISTS "${PRELOADER_ANDROID_ROOT}/include/pl/ModMenu.hpp")
  message(FATAL_ERROR
    "Set PRELOADER_ANDROID_ROOT to a Preloader Android 0.2.3 source checkout")
endif()

# Build the exact pinned Preloader source as part of this Android build.
if(NOT TARGET preloader)
  add_subdirectory("${PRELOADER_ANDROID_ROOT}" "${CMAKE_BINARY_DIR}/_preloader_android")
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
target_link_libraries(lucent PRIVATE preloader EGL GLESv3 log dl)
