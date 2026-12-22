# Changelog

## 1.0.5
- CMake fix: use a separate `find_library` result variable (`_lucent_preloader_found`) and clear it before searching so `PRELOADER_ANDROID_ROOT` discovery is not skipped; preserves `PRELOADER_LIB` and ARM64/fatal-error behavior.

## 1.0.4
- Moved config persistence off EGL swap/render callbacks into a dedicated async background worker (no disk I/O in render callbacks).
- Hardened persistence state: serialized writes, latest-snapshot wins, no main config mutex held during disk I/O, failed writes retained for retry, worker shutdown on unload.
- External config reloads are read/parsed by the worker and applied as in-memory snapshots on the render thread (no render-thread file I/O).
- Module-specific reset: Look reset resets only Look settings; Exposure reset resets only Exposure settings; other module config preserved.
- Reset actions refresh module enable state and queue persistence; reset toggle UI refresh is limited by Preloader 0.2.3 (no config-entry refresh API).
- Licensing/NOTICES reviewed against supplied source archives; Auto Exposure upstream URL/license not verifiable from supplied metadata (maintainer action required).
- Preserved 1.0.3 rendering fixes (grade/tint, independent Look/Exposure paths, GL state restore, context/resource cleanup, safety checks).

## 1.0.3
- Critical shader fix: `grade()` no longer overwrites scene color with tint/white; tint is applied multiplicatively to the original color.
- Final shader audited for neutral/default safety (temperature/tint/contrast/saturation/exposure/highlight roll-off clamped; fog/glow clamped).
- Look and Exposure are gated independently: Look off passes neutral look grading; Exposure off passes neutral exposure (1.0) and no highlight roll-off.
- Look master toggle now controls look grading pass; exposure-only mode still works when Look is off.

- Removed broken frame-counter "world detection" heuristic; rendering now uses verified EGL surface/context gating only.
- Fixed GL state restore (restores original draw/read framebuffers, texture bindings, viewport/masks/caps, PBO binding) to avoid render-state leaks.
- Moved config persistence off the config mutex/render path; disk writes are best-effort outside lock.
- Fixed exposure meter to downsample/read the actual scene target.
- Hardened renderer context/resource cleanup (no wrong-context deletion).
- Unified build scripts on `PRELOADER_ANDROID_ROOT` (preferred) or explicit `PRELOADER_LIB`.
- Expanded `config.schema.json` to cover all supported fields/ranges; config integer values clamp to range.
- Package script derives/validates version from project metadata; added CI workflow for ARM64 build/link/package validation.

## 1.0.1
- Linker hotfix: adapted Mod Menu integration to the pinned Preloader Android 0.2.3 public API (`registerModule`, `setModuleEnabled`, `unregisterModule`, ordinary `ModuleInfo` entries).
- Removed unsupported V2 schema calls/metadata refresh and unsupported `Button` config entries (no fake stubs). Reset is now a supported toggle action.
- Preserved Lucent config persistence (`config/config.json`) and existing settings behavior.

## 1.0.0
- Initial Lucent release: sun/moon rays, bloom, fog blend, tint/contrast/saturation/temperature, separate auto-exposure module, `.levipack` and unwrapped `.mcmod` packaging.
- Game-internal hook slot reserved and inert pending a verified 1.26.71 signature.
