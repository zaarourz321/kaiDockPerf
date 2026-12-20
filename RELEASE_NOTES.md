# kaiDockPerf 3.3.1 — ZaarourZ fork

A Switch 2 mode-control plugin with a graphical NRO and an UltraHand overlay. Based on **[kaiDockPerf by skyerday](https://github.com/skyerday/kaiDockPerf)**, with fork enhancements maintained by **[ZaarourZ](https://github.com/zaarourz321)**.

## Main features

- Graphical game library, title names, defaults, profiles and module installation.
- In-game mode selection through UltraHand: **System, Docked, Handheld and Handheld+**.
- Optional battery boost without a charger, with charge and temperature checks.
- **Clock selection:** leave clocks to **SkyOC / External**, or let **DockPerf** select CPU, GPU and memory targets.
- **Standalone clock control:** SkyOC is optional. When present, DockPerf uses temporary SkyOC overrides and restores its owned clock/governor settings when returning control.
- **Expanded clock choices:** detected firmware tables and SkyOC range tables, including GPU rates through 1389.75 MHz and hardware-dependent RAM rates above 3200 MHz.
- Runtime game/build identification, including readable and execute-only module discovery.
- Activity logs and optional game-code captures for compatibility support.

## Installation

1. Download **kaiDockPerf-3.3.1-SD.zip** and extract it to the **SD root**. Merge the `kaihen` and `switch` folders.
2. Start/restart kaiHEN and open DockPerf from hbmenu.
3. Select **Module → Install DockPerf live module**, then set the desired game's module entry to **On**. Do not enable your kaiHEN/autoloader startup host. LayeredFS must be enabled.
4. Restart the console, start kaiHEN and launch the selected game normally.
5. Open **UltraHand → DockPerf**, enable **Mode control**, select a mode and choose **Apply & save**.

For an upgrade, also install the module carried by the new NRO and fully relaunch the game. For unplugged play, enable **Battery boost**; adjust minimum charge in **NRO → Defaults**.

## Clock selection

Open **NRO → Clocks** or **UltraHand → DockPerf → Clock selection**. Choose **SkyOC / External** or **DockPerf**, set targets, then select **Apply & save**. NRO Clocks edits defaults; Game library and the overlay support individual game/build targets. **System / 0** leaves an individual clock under its existing owner.

**SkyOC defaults** applies the default physical-power limits. **Full supported table** enables the detected range in standalone operation. When SkyOC is running, its own `uncapped_clocks` setting still applies. RAM 3750/4266 MHz options require a matching reported hardware maximum. Battery/temperature checks and OS launch-boost handling remain active.

External control is the default. Managed-clock operation is pending console validation. Requested/observed rates and controller results are available in the Activity log.

## Included files

| Component | SD path |
|---|---|
| Backend v22 | `/kaihen/plugins/dockperf/dockperf.nso` |
| Graphical NRO 3.3.0 | `/switch/dockperf-ui.nro` |
| UltraHand overlay 3.3.0 | `/switch/.overlays/DockPerf.ovl` |

The NRO includes the game module. Requirements: working kaiHEN/hbmenu, LayeredFS and Switch 2-compatible UltraHand/nx-ovlloader for overlay use.

Game support depends on the title and build; some mode changes need a relaunch. This release does not unlock FPS or generate frames. SkyOC reference code and tables are credited to Souldbminer, Lightos_ and Sky OC Contributors.

[Full instructions and credits](https://github.com/zaarourz321/kaiDockPerf#readme) · **GPL-2.0**
