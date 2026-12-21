# Changelog

## 1.0.0
- Initial Lucent release: sun/moon rays, bloom, fog blend, tint/contrast/saturation/temperature, separate auto-exposure module, `.levipack` and unwrapped `.mcmod` packaging.
- Game-internal hook slot reserved and inert pending a verified 1.26.71 signature.
- Linker fix: Mod Menu integration now uses only the Preloader Android 0.2.3 public API (`registerModule`, `setModuleEnabled`, `unregisterModule`, ordinary `ModuleInfo` entries). Unsupported V2 schema calls and menu metadata refresh were removed without stubs; Lucent's own config persistence remains unchanged.
