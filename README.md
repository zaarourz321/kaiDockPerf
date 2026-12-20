# kaiDockPerf — ZaarourZ fork

Choose how supported Switch 2 games behave in handheld play: **System, Docked, Handheld or Handheld+**. Set up games in the graphical NRO, then change their mode while playing through the UltraHand overlay.

Based on **[kaiDockPerf by skyerday](https://github.com/skyerday/kaiDockPerf)**. Fork enhancements and maintenance by **[ZaarourZ](https://github.com/zaarourz321)**. The original author's credits, license and project history are retained.

**[Download the latest release](https://github.com/zaarourz321/kaiDockPerf/releases/latest)** — choose `kaiDockPerf-3.2.6-SD.zip` for installation.

## What this fork adds

- **Graphical NRO:** game library, title names, default settings, per-game/build profiles and module management.
- **UltraHand overlay:** change mode, enable battery boost and save settings without leaving the game.
- **Battery play:** optional docked-mode requests without a charger, with a configurable minimum charge and temperature checks.
- **SkyOC compatibility:** clock control stays with SkyOC or your chosen clock tool. DockPerf does not change CPU, GPU or memory clocks or wait for a particular frequency.
- **Expanded module discovery:** support for readable and execute-only game code, with runtime game/build identification.
- **Diagnostics:** activity logs and an optional capture tool for investigating game compatibility.

The release contains a backend NSO, a graphical NRO and an UltraHand overlay. The NRO carries and installs the in-game module.

## Requirements

- A working **kaiHEN** setup, **hbmenu** and an SD card.
- **LayeredFS enabled** in kaiHEN.
- Switch 2-compatible **UltraHand and nx-ovlloader** to use the overlay.

## Install

1. Download `kaiDockPerf-3.2.6-SD.zip` from [Releases](https://github.com/zaarourz321/kaiDockPerf/releases/latest).
2. Extract it to the **SD card root**, merging the `kaihen` and `switch` folders. The files should be:

   | File | SD location |
   |---|---|
   | Backend | `/kaihen/plugins/dockperf/dockperf.nso` |
   | NRO app | `/switch/dockperf-ui.nro` |
   | Overlay | `/switch/.overlays/DockPerf.ovl` |

3. Start/restart kaiHEN, open **DockPerf** from hbmenu, then select **Module → Install DockPerf live module**.
4. In the same Module list, select each game you want to use and set its entry to **On**. **Do not enable the game used to start kaiHEN**, such as your autoloader host.
5. Restart the console and start kaiHEN again so the per-game module settings are loaded. Launch your selected game normally.
6. Open UltraHand using your configured combo and select **DockPerf**.

## Use while playing

In the DockPerf overlay:

1. Turn **Mode control** on.
2. Select a **Mode** from the table below.
3. Choose **Apply & save**.

| Mode | What it requests |
|---|---|
| **System** | The console's normal mode. |
| **Docked** | Docked operation and performance mode from the game. |
| **Handheld** | Handheld operation and normal performance mode. |
| **Handheld+** | Handheld layout with boosted game performance mode. |

For unplugged use, turn on **Battery boost** and choose **Apply & save**. Set the minimum charge in **NRO → Defaults → Minimum battery charge**. Battery and temperature checks still apply.

Use **NRO → Defaults** for general settings and **Game library** for individual profiles. Clock settings belong in **SkyOC**, not DockPerf. Turning **Mode control** off withdraws overrides while leaving monitoring available.

Game behaviour varies: some games may need a relaunch or may not respond to a particular mode. Docked mode can increase rendering workload; choose clocks separately to suit it. This is not an FPS unlocker or frame-generation tool.

## Update an existing installation

Copy the new release files over the old ones, restart kaiHEN, then open **NRO → Module → Install** to update the embedded game module. Fully close and relaunch the game afterward. Replacing only the NSO does not update the module already installed in games.

## Diagnostics and settings

- Settings: `/kaihen/config/dockperf.ini`
- Game history: `/kaihen/config/dockperf-seen.ini`
- Log: `/kaihen/logs/dockperf.log`, also available in **NRO → Activity log**.

For a requested compatibility capture, choose **NRO → Diagnostics → Capture next game launch**, exit the NRO and launch the affected game. Keep the game and kaiHEN running while it saves; large captures can take several minutes. Check Diagnostics for **Completed** afterward. Captures are stored under `/kaihen/dumps/dockperf/`; send the complete capture folder and log when reporting the issue. Rebooting or reloading kaiHEN cancels an armed request.

Unofficial homebrew; game compatibility varies. Back up saves before use. The NRO's Module page can restore the original attach module saved during installation.

## Build from source

With the `ounce-devkit:latest` Docker image available:

```sh
git clone --recurse-submodules https://github.com/zaarourz321/kaiDockPerf.git
cd kaiDockPerf
sh tools/release.sh 3.2.6
```

This builds the backend, module, NRO and overlay, runs the host tests and creates the SD ZIP. See [DEPENDENCIES.md](DEPENDENCIES.md) for the pinned toolchain, kaiHEN and overlay dependencies.

## Credits and license

- **[skyerday](https://github.com/skyerday)** — original kaiDockPerf project.
- **[ZaarourZ](https://github.com/zaarourz321)** — fork enhancements, integration and console testing.
- **ouncebrew** — kaiHEN, ounce-devkit and libounce.
- **ppkantorski and WerWolv** — libultrahand, UltraHand and libtesla components.
- **masagrator's SaltyNX/ReverseNX projects**, **KaiKart** and **KaiVesper** — approaches and references credited by the original project.
- **Noto Sans and stb_truetype** — font and rendering components.

Licensed under **GPL-2.0**. See [LICENSE](LICENSE), [DEPENDENCIES.md](DEPENDENCIES.md) and the retained third-party notices.
