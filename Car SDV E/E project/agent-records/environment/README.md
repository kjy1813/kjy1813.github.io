# Environment snapshots

Record first AGX inventory under AGX-01 and new snapshot whenever toolchain, OS, power/clock policy, relevant dependencies or hardware changes. Use TEMPLATE.md. Record actual verified values only; unavailable or not run is explicit. Capture read-only checks first. Do not publish serial numbers, MAC/IP, hostnames, user paths, access tokens or complete environment dumps.

| Environment ID | Platform | Date/time KST | Task | Snapshot | Status |
|---|---|---|---|---|---|
| ENV-20261211-224804-AGX-ORIN | Jetson AGX Orin Developer Kit | 2026-12-11 22:48 KST | AGX-01 / CP-01 | [Snapshot](ENV-20261211-224804-AGX-ORIN.md) | Initial inventory; follow-up checks remain |
| ENV-20261211-231150-AGX-ORIN | Jetson AGX Orin Developer Kit | 2026-12-11 23:11 KST | AGX-01 / CP-01 continuation | [Follow-up](ENV-20261211-231150-AGX-ORIN.md) | Driver/CAN/permissions checks recorded; board revision and JetPack unknown |
| ENV-20261214-020543-AGX-ORIN-SW-RUNTIME | Jetson AGX Orin Developer Kit | 2026-12-14 02:05 KST | SW-03 runtime CPU baseline | [Snapshot](ENV-20261214-020543-AGX-ORIN-SW-RUNTIME.md) | Pre-run read-only snapshot; affinity 8–11 selected; no environment settings changed |
