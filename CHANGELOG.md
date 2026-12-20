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
