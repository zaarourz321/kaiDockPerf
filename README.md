# kaiDockPerf — ZaarourZ fork

Choose how supported Switch 2 games behave in handheld play: **System, Docked, Handheld or Handheld+**. Set up games in the graphical NRO, then change their mode while playing through the UltraHand overlay.

Based on **[kaiDockPerf by skyerday](https://github.com/skyerday/kaiDockPerf)**. Fork enhancements and maintenance by **[ZaarourZ](https://github.com/zaarourz321)**. The original author's credits, license and project history are retained.

**[Download the 3.3.2 prerelease](https://github.com/zaarourz321/kaiDockPerf/releases/tag/v3.3.2)** · [Stable releases](https://github.com/zaarourz321/kaiDockPerf/releases/latest)

**3.3.2** pairs the NRO and overlay with backend **v23** and in-game module **v4**. The module includes kaiHEN FPS telemetry for use with FPS Monitor. Live switching has passed simulated tests and still needs console verification. External clock control remains the default.

## What this fork adds

- **Graphical NRO:** game library, title names, default settings, per-game/build profiles and module management.
- **UltraHand overlay:** change mode, enable battery boost and save settings without leaving the game.
- **Battery play:** optional docked-mode requests without a charger, with a configurable minimum charge and temperature checks.
- **Clock selection:** choose **SkyOC / External** or let **DockPerf** select CPU, GPU and memory targets. External control is the default. DockPerf can operate without SkyOC; when SkyOC is present, it applies temporary overrides through SkyOC instead of competing with its clock writer.
- **Expanded module discovery:** support for readable and execute-only game code, with runtime game/build identification.
- **Diagnostics:** activity logs and an optional capture tool for investigating game compatibility.

The release contains a backend NSO, a graphical NRO and an UltraHand overlay. The NRO carries and installs the in-game module.

## Requirements

- A working **kaiHEN** setup, **hbmenu** and an SD card.
- **LayeredFS enabled** in kaiHEN.
- Switch 2-compatible **UltraHand and nx-ovlloader** to use the overlay.

## Install

1. Close the game and back up your current files. Download `kaiDockPerf-3.3.2-SD.zip` from [Releases](https://github.com/zaarourz321/kaiDockPerf/releases/tag/v3.3.2).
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
3. Leave **Notifications** on, choose **Apply & save** and return to the game.

**Auto** indicates an inherited setting. **Live mode** tracks the most recent request. **Module received** confirms delivery to the in-game module. **Event received** means the game took a change notification. **Game queried mode** means the game requested an operation or performance mode for this change. A query alone cannot confirm a visible graphics change. Choose **Reapply** on the same row to resend the request.

### Using FPS Monitor

DockPerf and kaiHEN share `/kaihen/bin/attach/subsdk`. Install the combined module from this NRO after a kaiHEN update. Leave the FPS Monitor plugin and overlay installed. Only one UltraHand overlay runs at once, so reopen FPS Monitor when finished with DockPerf. The module continues to sync mode changes when the overlay is closed.

| Mode | What it requests |
|---|---|
| **System** | The console's normal mode. |
| **Docked** | Docked operation and performance mode from the game. |
| **Handheld** | Handheld operation and normal performance mode. |
| **Handheld+** | Handheld layout with boosted game performance mode. |

For unplugged use, turn on **Battery boost** and choose **Apply & save**. Set the minimum charge in **NRO → Defaults → Minimum battery charge**. Battery and temperature checks still apply.

Use **NRO → Defaults** for general settings and **Game library** for individual profiles. Turning **Mode control** off withdraws mode and managed-clock overrides while leaving monitoring available.

Game behaviour varies: some games may need a relaunch or may not respond to a particular mode. Docked mode can increase rendering workload; choose clocks separately to suit it. This is not an FPS unlocker or frame-generation tool.

## Update an existing installation

Copy the new release files over the old ones, restart kaiHEN, then open **NRO → Module → Install** to update the embedded game module. Fully close and relaunch the game afterward. Replacing only the NSO does not update the module already installed in games.

## Choose who selects clocks

Open **NRO → Clocks**, or **UltraHand → DockPerf → Clock selection**.

1. Choose **SkyOC / External** to leave clock selection to SkyOC or normal system management. DockPerf makes no clock writes in this mode.
2. Choose **DockPerf** to select CPU, GPU and memory targets in DockPerf. The NRO Clocks page edits default targets; Game library provides per-game/build overrides. The overlay edits the active game's clock profile. **System / 0** leaves an individual clock under its existing owner.
3. Select **Power limits → SkyOC defaults** for SkyOC's default physical-power policy, or **Full supported table** to request the full detected table in standalone operation. When SkyOC is running, its own `uncapped_clocks` setting still applies; enable that in SkyOC if you want its uncapped range.
4. Choose **Apply & save**, enable Mode control and select a non-System game mode. For battery or weak-charger play, opt into Battery boost and meet the minimum-charge and temperature checks.

Available rates come from the console's discrete tables or the local SkyOC range tables, not the old DockPerf presets. The range tables include GPU rates through **1389.75 MHz**, and RAM **3750 or 4266 MHz only when the console reports that matching maximum**. Other discrete rates are retained when the firmware advertises them. Unsupported or unknown tables do not produce speculative clock writes.

With SkyOC running, DockPerf uses temporary clock/governor overrides and restores those it owns when handing control back. Without SkyOC, it uses the clock service directly and restores its owned rates or requests the current physical APM mode on a power-profile transition. It respects the OS launch-boost phase and does not wait for CPU/GPU clocks to equal a particular value. No manual voltage controls are added.

The clock page shows **Direct clocks**, **Via SkyOC**, **OS launch boost**, or an error result. A write/verification error triggers restoration and blocks repeated writes until settings are saved again or a new game launches. Mode control off, System mode, game exit, low battery and thermal pauses relinquish managed clocks. The Activity log includes requested/observed rates and clock-controller results.

## Diagnostics and settings

- Settings: `/kaihen/config/dockperf.ini`
- Game history: `/kaihen/config/dockperf-seen.ini`
- Log: `/kaihen/logs/dockperf.log`, also available in **NRO → Activity log**.

For a requested compatibility capture, choose **NRO → Diagnostics → Capture next game launch**, exit the NRO and launch the affected game. Keep the game and kaiHEN running while it saves; large captures can take several minutes. Check Diagnostics for **Completed** afterward. Captures are stored under `/kaihen/dumps/dockperf/`; send the complete capture folder and log when reporting the issue. Rebooting or reloading kaiHEN cancels an armed request.

Unofficial homebrew; game compatibility varies. Back up saves before use. The NRO's Module page can restore the original attach module saved during installation.

## Build from source

With the `ounce-devkit:latest` Docker image available:

```sh
git clone https://github.com/zaarourz321/kaiDockPerf.git
cd kaiDockPerf
sh tools/release.sh 3.3.2
```

This builds the backend, module, NRO and overlay, runs the host tests and creates the SD ZIP. See [DEPENDENCIES.md](DEPENDENCIES.md) for the pinned toolchain, kaiHEN and overlay dependencies.

## Credits and license

- **[skyerday](https://github.com/skyerday)** — original kaiDockPerf project.
- **[ZaarourZ](https://github.com/zaarourz321)** — fork enhancements, integration and console testing.
- **ouncebrew** — kaiHEN, ounce-devkit and libounce.
- **ppkantorski and WerWolv** — libultrahand, UltraHand and libtesla components.
- **Souldbminer, Lightos_ and Sky OC Contributors** — SkyOC range tables, power-limit policy, IPC layouts and CPU clock-write reference; see [DEPENDENCIES.md](DEPENDENCIES.md).
- **masagrator's SaltyNX/ReverseNX projects**, **KaiKart** and **KaiVesper** — approaches and references credited by the original project.
- **Noto Sans and stb_truetype** — font and rendering components.

Licensed under **GPL-2.0**. See [LICENSE](LICENSE), [DEPENDENCIES.md](DEPENDENCIES.md) and the retained third-party notices.
