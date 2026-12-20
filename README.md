# kaiDockPerf — ZaarourZ fork

A fork of [skyerday/kaiDockPerf](https://github.com/skyerday/kaiDockPerf), originally created by **skyerday**. The original project, commit history, copyright notices and GPL-2.0 license are retained. Fork enhancements and maintenance: **ZaarourZ ([zaarourz321](https://github.com/zaarourz321))**.

This Switch 2 homebrew plugin lets supported games query a selected System, Docked, Handheld or Handheld+ mode. Use the graphical NRO to configure defaults, game profiles and module loading, or use the UltraHand-compatible overlay while playing. **SkyOC owns the clock rates**: this fork does not write CPU/GPU/memory clocks or wait for a target frequency.

The current diagnostic build is backend **v20**, NRO **3.2.6**, game-side module **v3** with extended hook reports and execute-only module discovery, and overlay **3.2.6**, with the overlay's Plugin Start/Stop feature removed. Its host tests pass; console verification of this diagnostic update is pending.

## Download and installation

The [sd/](sd/) folder contains exactly three binaries:

| File | SD-card location |
|---|---|
| [Backend NSO](sd/kaihen/plugins/dockperf/dockperf.nso) | /kaihen/plugins/dockperf/dockperf.nso |
| [Graphical NRO](sd/switch/dockperf-ui.nro) | /switch/dockperf-ui.nro |
| [DockPerf overlay](sd/switch/.overlays/DockPerf.ovl) | /switch/.overlays/DockPerf.ovl |

Download the files as raw binaries, or use GitHub's Code → Download ZIP and copy the contents of sd/ to the SD root. There is **no repair tool**. The game module is embedded in the NRO; no loose subsdk is distributed.

1. Use a working kaiHEN setup and a Switch 2-compatible UltraHand/nx-ovlloader installation.
2. Copy the three binaries to the paths above. Restart kaiHEN to load a replaced backend.
3. Open DockPerf NRO → Module → Install DockPerf live module v3. The NRO preserves kaiHEN's original attach module as subsdk.kaihen on the first installation.
4. In the same Module list, select the desired game's row, press A and confirm that it is On. Prefer the exact runtime ID when an upgraded edition and a base ID differ. Do not enable the game used to start kaiHEN.
5. Restart the console/start kaiHEN so the whitelist is read, then relaunch the game. LayeredFS must be enabled. Installing the module file alone does not enable its per-game entry.
6. Open DockPerf through UltraHand, choose a mode and Apply & save. If unplugged, enable Battery boost and meet the configured charge/temperature limits.

Mode control Off withdraws mode overrides while keeping monitoring available. It does not stop the plugin. The overlay intentionally has no Plugin Start/Stop button.

Settings: /kaihen/config/dockperf.ini. History: /kaihen/config/dockperf-seen.ini. Log: /kaihen/logs/dockperf.log. The log records the actual backend version, sampled PID and registered PID.

## Changes and enhancements from upstream

- Replaced the backend application implementation with separate settings, state/IPC, device, storage and lifecycle modules under backend/rewrite/.
- Added a graphical NRO with a title catalog, installed/observed game lookup, defaults, per-build overrides, battery controls and module management.
- Added a standalone UltraHand-compatible overlay with a minimal UI, live telemetry and in-game settings. Removed its problematic plugin stop/start action.
- Adopted the current plugin folder layout and a shared frontend handshake. NRO offline edits and the backend use the same INI implementation.
- Mode-control requests update memory immediately and queue disk persistence. Filesystem operations do not hold the IPC state lock, avoiding the identified storage-blocking path in overlay controls.
- Release telemetry and mailbox service sessions between samples, retaining cached metadata. This change resolved the reported black-background/input interference in the user's console testing.
- Keep game identity across transient PM lookup failures. Prefer the registered process when a fresh direct lookup verifies it, protecting registration from unrelated foreground-slot changes.
- Protect fresh module registration from an older PM sample, including timestamps predating registration. This fixed the reported registration-loss behavior in the user's console testing.
- Support live pass-through imports in matched module v3, enabling later profile changes for games launched in System mode. Mode requests no longer require foreground focus for the registered game.
- Corrected the overlay's obsolete “No game focus” warning and the attachment list's misleading “not played yet” labels. Show effective inherited attachment settings and offer runtime IDs before build history exists.
- Keep clock ownership with SkyOC. Preserve battery and thermal checks without gating behavior on observed clock rates.

See [CHANGELOG.md](CHANGELOG.md) for the final snapshot scope. The original README is preserved in [docs/UPSTREAM_README.md](docs/UPSTREAM_README.md); its original clock-hold behavior and old paths are historical, not this fork's current instructions.

## Hook failure diagnostics

After updating the NSO and NRO, restart kaiHEN, use NRO → Module to install the updated embedded module, then fully close and relaunch the affected game. Existing running games retain the old module. Logging must be enabled (`[global] log = 1` in `/kaihen/config/dockperf.ini`, enabled by default).

Reproduce the failure and read `/kaihen/logs/dockperf.log` or the NRO Activity log. Send the current-version status line and following `hooks` / `hook` lines. They include the Program ID, Build ID, module version, modules/tables/relocations visited, matching/installed/failed/unresolved masks, each SDK function's result, scan warnings, and the last failed write's result/address. The summary distinguishes missing imports, missing readable relocation tables, unresolved SDK originals and write failures. Scan warnings aggregate all scanned modules, including modules that may legitimately have no imports; they are not automatically fatal. Mixed failures are visible in the masks and per-function lines even when the summary names one cause.

The v20 module walker also accepts execute-only text mappings. It reads those module headers through the existing RO memory reader using HEN's supplied SM proxy, rather than dereferencing text or changing its permissions. Remaining import inspection uses readable relocation/symbol/string tables as before. `execute-only-module-observed` is informational; `module-header-read-failed` reports a failure to discover a header. The main module's Build ID is no longer taken from the next successfully scanned module when main was skipped. **Install the new embedded module through the NRO and fully relaunch the game** to use this path. The supplied Zelda memory map demonstrates the skipped execute-only region; actual hook installation on that console remains to be verified.

Old modules remain accepted, including CMIF padding. Their reports are labeled `legacy-report-reinstall-module-for-details`. Diagnostics do not add signature scans, speculative code patches or retry loops. This build identifies the failure; it does not claim to fix an unobserved game-specific incompatibility.

## Capture a game's executable sections

The NRO's **Diagnostics** page can collect the code needed to investigate unsupported hook layouts. It needs backend v18 or newer, plus the existing game module installed and enabled. Use the matching v20 NSO for execute-only capture and stable process-handle lifetime. Copy the new binaries and restart kaiHEN before arming a capture.

1. Select **Capture next game launch**, confirm, then exit the NRO.
2. Start the affected game normally, keeping the same kaiHEN session running. The next fresh DockPerf module registration starts a one-shot capture. Rebooting or reloading kaiHEN discards an armed request.
3. Leave the game running while capture completes. It writes at most 4 MiB per worker cycle; large games can take several minutes and need sufficient free SD space. The normal polling interval still applies.
4. Open Diagnostics later to check **Completed**. If NRO access keeps the game running, **Capture running game** can also be used directly. Closing the game before completion produces a failed/partial capture.
5. Send the newest game's entire folder under `/kaihen/dumps/dockperf/`, preferably zipped, together with `/kaihen/logs/dockperf.log`. Captures are named by Program ID, PID, job and collision suffix.

Each folder contains `manifest.txt`, `memory-map.tsv` and raw `module-XX-ADDRESS.bin` segments. These are relocated runtime sections, not installable NSO files or a game package. The manifest preserves base addresses, MOD0/dynamic-table locations, initialized-data boundaries and the main Build ID. Successful captures end with `final_state=5 result=0x00000000`. `.part` files and a missing success footer mean incomplete data; they are retained for diagnosis, never presented as completed segments.

The collector reads initialized module text (including execute-only text through RO), read-only data and initialized writable data; it excludes heap and BSS, caps output at 512 MiB, 128 regions and 32 modules, and bounds map queries. It does not freeze or write game memory, so mutable data is a live, non-atomic observation. Capture IO runs outside the IPC lock. Memory-service sessions close after each bounded batch. A copied, PID-pinned process handle is retained only for the finite capture and closed on completion, failure, cancellation or plugin shutdown, avoiding repeated lookup after RO's client registration disappears. Cancellation is handled between batches. Old NRO/overlay commands stay compatible; the new Diagnostics page requires backend v18.

Capture errors `0xD001` (filesystem), `0xD002` (unsupported/malformed layout), `0xD003` (capture limit), `0xD004` (no eligible modules) and `0xD005` (registered game gone) are local diagnostics. Other results are preserved from kaiHEN's memory service. Since v19, manifest `stage=` lines distinguish opening `ro:dmnt`, acquiring the pinned application process, querying memory and reading memory. They record the failing address, PID and raw result, and flush immediately. Initial process-lookup NotFound is retried at most three times, between normal worker cycles; other operations fail directly. All handles and sessions close on every attempt. A capture read failure does not enable any speculative hook or patch.

## Build and tests

Clone recursively so the pinned kaiHEN dependency is present:

    git clone --recurse-submodules https://github.com/zaarourz321/kaiDockPerf.git
    cd kaiDockPerf

Use the ounce-devkit Docker image:

    docker run --rm -v "${PWD}:/work" -w /work ounce-devkit:latest sh tools/build-matched-suite.sh

Or build, test and package only the three deliverables:

    sh tools/release.sh v20

The submodule pins kaiHEN to 8469ea96a3d8e48794cde96dbea1d62619b32053. The vendored libultrahand source is documented in [DEPENDENCIES.md](DEPENDENCIES.md). Build scripts use repository-relative paths; no sibling workspace checkout or unpublished kaiHEN reload changes are required.

Tests cover the actual IPC dispatcher and NRO client, wire layouts, randomized requests, INI precedence and storage, registration races, observed IDs and overlay status. They do not emulate console kernel IPC, display composition or every game's rendering engine.

## Limits

Experimental, unofficial software. Back up saves and the SD card before changes. It can crash a game or the console, and online use may violate platform rules. No affiliation with Nintendo or game publishers.

A reported target or delivered notification is not proof that a game changed its rendering. Games may ignore mode changes or need a relaunch. This is not a system-wide FPS unlocker, frame-generation implementation or overclocking backend. A game must load the module to receive overrides; an already running game cannot acquire it retroactively.

## Credits and license

- **[skyerday](https://github.com/skyerday)** — original kaiDockPerf author and upstream project.
- **ZaarourZ / [zaarourz321](https://github.com/zaarourz321)** — fork enhancements, integration and console testing.
- [ouncebrew/kaiHEN](https://github.com/ouncebrew/kaihen) — plugin runtime, attach facilities, process-memory APIs and game-module foundation.
- [ouncebrew/ounce-devkit](https://github.com/ouncebrew/ounce-devkit) and libounce — toolchain and system library.
- [ppkantorski/libultrahand](https://github.com/ppkantorski/libultrahand) and [Ultrahand-Overlay](https://github.com/ppkantorski/Ultrahand-Overlay) — overlay framework; libtesla also retains **WerWolv**'s original notices.
- [SaltyNX / ReverseNX](https://github.com/masagrator/SaltyNX) and [ReverseNX-RT](https://github.com/masagrator/ReverseNX-RT) — upstream's mode-query/notification approach.
- [KaiKart](https://github.com/6rimson/KaiKart) — upstream's console clock measurements and research.
- [KaiVesper](https://github.com/Sank-kab/KaiVesper) — upstream's staging/title lookup references.
- Noto Sans and stb_truetype — font/rendering dependencies; notices are retained with the assets.

GPL-2.0. See [LICENSE](LICENSE), preserved source notices and dependency license files. This fork does not claim authorship of the original project or third-party components.
