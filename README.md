# Lucent

Cinematic, customisable visual module for Minecraft Bedrock 1.26.71 Android ARM64 (LeviLauncher / LeviLaunchroid). Lucent adds configurable sun/moon rays, bloom/glow, screen-space fog blend, ambient tint, contrast/saturation/temperature, and a separate auto-exposure module.

**Version:** 1.0.5 (Minecraft target: 1.26.71)

## Features / modules
- **Lucent - Look:** depth-assisted screen-space sun/moon rays, bloom, fog color/density blend, ambient tint, contrast, saturation, temperature.
- **Lucent - Exposure:** separate auto-exposure with adaptation speeds, EV limits, compensation, metering, highlight roll-off, in-game-only or always-on modes.
- Game-internal hooks are reserved but inert: no unverified game signature is used. Screen-space passes work through EGL/GLES3 and a verified GL hook.

## Requirements
- Android ARM64 (`arm64-v8a`), GLES3 renderer, LeviLauncher with Preloader native-mod support.
- Minecraft Bedrock 1.26.71. The supplied 1.26.71 binary BuildID is `fe42af0577971740c92ff18cd32978ef4287d824`.

## Build
Set `ANDROID_NDK_HOME` (NDK r28c) and provide Preloader Android 0.2.3 via `PRELOADER_ANDROID_ROOT` (preferred, directory containing `libpreloader.so`) or `PRELOADER_LIB` (explicit path to matching ARM64 `libpreloader.so`), then:
```bash
bash build.sh
python3 scripts/package.py dist
```
Outputs `dist/Lucent.levipack` and `dist/Lucent.mcmod`.

## Install
Import `Lucent.levipack` in LeviLauncher, enable both Lucent modules, restart the game with a GLES3 renderer. Tune values in the in-game mod menu; settings persist to `config/config.json`.

## Limitations
- Fog is a screen-space color blend, not true world fog with depth-aware scattering for all blocks.
- Sun/moon rays are screen-space approximations, not true world-space volumetric rays; opaque depth-writing objects can extinguish rays where depth is exposed.
- Game hooks stay inert until a signature is verified for the exact game build.
- Without a verified game hook, Lucent uses verified EGL surface/context frame gating only (no broken frame-counter world heuristic). Exposure mode controls whether exposure is off/on/always-on.
- The pinned Preloader Android 0.2.3 Mod Menu API has no V2 schema/current-value refresh; module toggles and ordinary config entries work through that release's public API, and Lucent's own `config/config.json` persistence is unchanged.

## Credits
GPL-3.0. GodRays logic by TheRealBatu (used with permission); Auto-Exposure by Electrocharge; GL hooking approach from Custom Buffers by chr (chromehaert), MIT. See `NOTICES.md`. Author: dip-playzzz.
