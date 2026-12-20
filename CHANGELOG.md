# v20 execute-only module discovery (NRO/overlay 3.2.6)

- The supplied Zelda map shows execute-only text (`perm=4`) at `0x161E620000`; the old hook and capture scanners required readable text and skipped that region. Discover execute-only modules through RO's existing code-read API, using HEN's supplied SM proxy and the game's own process handle. No text permission changes or speculative inline patches are added.
- Keep main's identity tied to its expected executable mapping; don't take the following SDK/submodule's Build ID when main is unreadable. Add execute-only/header-read diagnostics; preserve earlier errors when later reads succeed.
- The capture acquired PID 282 and scanned modules, then failed reacquiring the same PID on the following batch. Retain its copied process handle across batches while still closing RO memory-service sessions each time. Release the handle on all terminal paths and shutdown.
- Capture execute-only module sections too. Tests cover the actual module walker with readable/execute-only/denied headers, scan bounds, exact execute-only capture bytes and handle reuse when later process lookups fail. Console verification of Zelda mode switching remains pending.

# v19 capture startup diagnostics (NRO/overlay 3.2.5)

- A console capture failed with `0x1359` and zero copied bytes before producing any memory-map rows. The v18 manifest did not identify the failing startup call; no root cause or hook fix is claimed from that result.
- Flush precise startup/query/read stages, failed addresses and raw results to the manifest. Retry initial application-process lookup NotFound at most three times, keeping the same PID and releasing all sessions/handles on every attempt. Other failures and partially read jobs are not retried.
- Test the actual capture adapter with injected open-service, process-lookup, query and read failures, including retry limits, stage output and handle/session cleanup.

# v18 runtime-code capture (NRO/overlay 3.2.4)

- Add an NRO Diagnostics page with Capture running game, Capture next game launch, cancellation, progress and error reporting.
- Queue a one-shot PID-pinned capture from IPC; collect initialized executable-module sections on the existing backend worker, outside the IPC lock. No game-memory writes or pauses are added.
- Save raw segments with addresses, MOD0/dynamic metadata, Build ID, memory map and a completion manifest. Exclude heap/BSS and retain incomplete `.part` files on failure/cancellation.
- Bound output, map/module counts and batch size; close memory-service sessions/process handles after each batch. Old frontend commands and module reports remain compatible.
- Test exact captured bytes, heap/BSS exclusion, invalid maps, read/IO errors, cancellation, next-launch selection, request roundtrips and no IO in IPC. Console validation remains pending; this adds evidence collection rather than claiming an untested Zelda hook fix.

# v17 hook diagnostics (NRO/overlay 3.2.3)

- Extend the game module's hook report with unresolved SDK imports, relocation-table/entry counts, scan warnings and last failed write address. Keep the original 40-byte prefix compatible, including padded IPC requests.
- Write hook reasons, individual SDK-function masks, Build ID and error/address details to the existing Activity log. Log late-arriving reports without waiting for status flags to change; retain the existing worker/IPC separation.
- Guard malformed relocation tables and unreadable/unaligned import slots before writes.
- Host tests cover diagnostic output, same-status report changes, legacy/padded reports and rejection of truncated reports. No claim of a game-specific hook fix until console logs identify the cause.

# Initial fork snapshot

One downstream commit on main preserves the upstream history and includes the final working DockPerf code, rather than the intermediate experimental builds.

- Backend v16: rewritten implementation; short-lived telemetry/mailbox sessions; queued persistence; registration/PID/race fixes; accurate logs.
- NRO 3.2.2: graphical UI, catalog and observed IDs, settings, battery threshold and attach-module installation/whitelist support.
- Game module v3: embedded in the NRO, with live pass-through capability.
- Overlay 3.2.2: minimal settings/status UI; plugin Start/Stop removed.
- Repository-relative pinned dependency and build/test/release scripts.
- Exactly three distributed binaries under sd/: NRO, overlay and NSO.
- No repair installer, kaiHEN reload overlay work, earlier release ZIPs or sibling-project modifications included.

The user reported the black/stuck overlay and subsequent registration-loss issues resolved with the final backend changes. That report applies to their tested console setup; it is not a compatibility guarantee for every game or firmware.
