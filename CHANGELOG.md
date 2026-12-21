# Release features

## 3.3.2 prerelease

- Combined DockPerf and kaiHEN FPS module with a shared background sampler.
- Live mode delivery and feedback for each request, including return to System.
- Reapply, inherited settings and game-query status in UltraHand.
- Backend v23 retains support for earlier modules. Install module v4 for live feedback.

## 3.3.1

- Optional Clock selection in the NRO and overlay: SkyOC / External or DockPerf.
- CPU/GPU/memory targets from runtime tables and SkyOC's range tables, including higher GPU and hardware-dependent RAM rates.
- Standalone clock service operation when SkyOC is absent; temporary SkyOC overrides with restored governor/clock settings when present.
- Default and per-game/build targets, default/uncapped power policies, battery/temperature checks and OS boost handling.
- Requested/observed clock status, rollback on write errors and queued settings with no hardware or file IO in IPC handlers.

Backend v22, NRO/overlay 3.3.0. External clock control remains the default. Console validation of managed-clock operation is pending.

## 3.2.6

Switch 2 edition of ZaarourZ's fork of skyerday/kaiDockPerf.

- Graphical NRO with game library, defaults, profiles and module installation.
- UltraHand overlay for in-game mode selection, battery boost and saved settings.
- System, Docked, Handheld and Handheld+ modes.
- Optional unplugged use with minimum-charge and temperature checks.
- External clock ownership for use alongside SkyOC.
- Runtime game/build identification and readable/execute-only module discovery.
- Activity logs and optional executable-section capture for compatibility support.

Package: NRO, backend NSO and UltraHand overlay. The in-game module is embedded in the NRO. Includes backend v20 and NRO/overlay 3.2.6.

See [README.md](README.md) for installation, usage and original-author credits.
