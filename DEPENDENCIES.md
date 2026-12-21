# Dependencies and provenance

- Upstream project: skyerday/kaiDockPerf, base commit 1cd7766b1d7709beb53bcd9cfc4fb5087bffffee. Original author: skyerday. GPL-2.0.
- [kaiHEN](https://github.com/ouncebrew/kaihen) by ouncebrew supplies the vendored libkaihen runtime at `4ca9fe75f0c78b7e466dde5873c30b976a9fd130` and the attach sources at `94ad64a5ee27e68bcd3e2f5610e97c1947a8873f`. The combined build adds a DockPerf callback to the sampler in attach.c. See the retained source notices and third_party/kaihen/libkaihen/LICENSE.
- libultrahand: vendored from ppkantorski's libultrahand tree at 543ab8c0d4a8f5d9216d76cc187d995ed91e4e6e, as checked out by Ultrahand-Overlay nx2-develop. Overlay/library paths are project-relative; the unused module_funcs.cpp is excluded from this overlay build. See overlay/lib/libultrahand/LICENSE and SUB_LICENSE, and retained ppkantorski/WerWolv source notices.
- ounce-devkit: the local build used the image based on 707bcc9f2ce4042bd34eff03b6d3f7eb2670aa2b. Installed libounce/portlibs versions also affect reproducibility.
- Noto Sans: ui/assets/NotoSans-Regular.ttf with ui/assets/NotoSans-OFL.txt.
- Clock-selection reference: [Horizon-OC/Sky-OC](https://github.com/Horizon-OC/Sky-OC), clean local source at `45266730bc2cc09b4ebbadacbadbee29dd18ebbc`. Range tables adapted from `Source/sky-clk/sysmodule/src/board/board_freq_table.cpp`; power policy from `mgr/clock_manager.cpp`; KaiHEN IPC layouts and CPU repeat-write reference from its client/board code. Copyright Souldbminer, Lightos_ and Sky OC Contributors, GPL-2.0. SkyOC is optional at runtime; DockPerf does not copy its voltage-control implementation.
- stb_truetype: retained upstream license in the source headers.
- Combined game-name/build catalog: reference identifiers and names under ui/assets/. It is an offline snapshot, not a claim that every listed game supports live mode changes.

The three checked-in SD binaries were copied from the final local build, then rebuilt and checked from this standalone repository.
