#pragma once
// Reserved slot for game-internal hooks (true RenderDragon fog/sky/sun projection).
// Lucent v1 does not install a game hook: no per-build signature has been verified
// for the supplied 1.26.71 binary, so this module stays inert by design.
#include <string_view>
namespace lucent::gamehooks {
inline constexpr std::string_view status() noexcept { return "game hooks inert (no verified 1.26.71 signature)"; }
inline bool install() noexcept { return false; }
inline void remove() noexcept {}
}
