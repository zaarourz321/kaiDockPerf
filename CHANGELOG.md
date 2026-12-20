# Final fork snapshot

One downstream commit on main preserves the upstream history and includes the final working DockPerf code, rather than the intermediate experimental builds.

- Backend v16: rewritten implementation; short-lived telemetry/mailbox sessions; queued persistence; registration/PID/race fixes; accurate logs.
- NRO 3.2.2: graphical UI, catalog and observed IDs, settings, battery threshold and attach-module installation/whitelist support.
- Game module v3: embedded in the NRO, with live pass-through capability.
- Overlay 3.2.2: minimal settings/status UI; plugin Start/Stop removed.
- Repository-relative pinned dependency and build/test/release scripts.
- Exactly three distributed binaries under sd/: NRO, overlay and NSO.
- No repair installer, kaiHEN reload overlay work, earlier release ZIPs or sibling-project modifications included.

The user reported the black/stuck overlay and subsequent registration-loss issues resolved with the final backend changes. That report applies to their tested console setup; it is not a compatibility guarantee for every game or firmware.
