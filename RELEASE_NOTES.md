# kaiDockPerf 3.2.6 — ZaarourZ fork

A Switch 2 mode-control plugin with a graphical NRO and an UltraHand overlay. Based on **[kaiDockPerf by skyerday](https://github.com/skyerday/kaiDockPerf)**, with fork enhancements maintained by **[ZaarourZ](https://github.com/zaarourz321)**.

## Main features

- Graphical game library, title names, defaults, profiles and module installation.
- In-game mode selection through UltraHand: **System, Docked, Handheld and Handheld+**.
- Optional battery boost without a charger, with charge and temperature checks.
- Clock control stays with **SkyOC** or your chosen clock tool.
- Runtime game/build identification, including readable and execute-only module discovery.
- Activity logs and optional game-code captures for compatibility support.

## Installation

1. Download **kaiDockPerf-3.2.6-SD.zip** and extract it to the **SD root**. Merge the `kaihen` and `switch` folders.
2. Start/restart kaiHEN and open DockPerf from hbmenu.
3. Select **Module → Install DockPerf live module**, then set the desired game's module entry to **On**. Do not enable your kaiHEN/autoloader startup host. LayeredFS must be enabled.
4. Restart the console, start kaiHEN and launch the selected game normally.
5. Open **UltraHand → DockPerf**, enable **Mode control**, select a mode and choose **Apply & save**.

For an upgrade, also install the module carried by the new NRO and fully relaunch the game. For unplugged play, enable **Battery boost**; adjust minimum charge in **NRO → Defaults**.

## Included files

| Component | SD path |
|---|---|
| Backend v20 | `/kaihen/plugins/dockperf/dockperf.nso` |
| Graphical NRO 3.2.6 | `/switch/dockperf-ui.nro` |
| UltraHand overlay 3.2.6 | `/switch/.overlays/DockPerf.ovl` |

The NRO includes the game module. Requirements: working kaiHEN/hbmenu, LayeredFS and Switch 2-compatible UltraHand/nx-ovlloader for overlay use.

Game support depends on the title and build; some mode changes need a relaunch. This release does not set clocks, unlock FPS or generate frames.

[Full instructions and credits](https://github.com/zaarourz321/kaiDockPerf#readme) · **GPL-2.0**
