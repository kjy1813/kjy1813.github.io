# ADR-0002 — AGX Orin first; optional distributed extension

Date: 2026-12-11 KST
Status: ACCEPTED — decision from project owner; hardware capability inventory remains pending.

## Context
The project has one shared testbed and two independently evaluated contributions: P1 ECU/E/E architecture function mapping; P2 SDV services/runtime and integration validation. Previously proposed multi-device setup risked introducing equipment, network, and integration dependencies before either project demonstrated a reproducible optimization result. AGX Orin is available and sufficient to start meaningful single-host work.

## Decision
1. **Jetson AGX Orin is the only mandatory development and performance target.** Run topology models, function mapping, virtual ECU/zone processes, Linux service framework, queue/runtime algorithms, TensorRT AI load and reproducible tests there.
2. Use deterministic virtual network/ECU emulation (local IPC, Linux namespaces, SocketCAN vcan if available) to validate correctness and software scheduling before investing in physically distributed nodes.
3. **Optional extensions after core AGX evidence:** MCU+RTOS/physical CAN, Orin Nano as independent Ethernet zone, PC for CI/scale. Choose only if a specific research question cannot be answered honestly by the single-host testbed, hardware is ready and baseline is stable.
4. Keep two project contributions separated, and preserve performance-first and troubleshooting documentation.
5. Same-hardware matched baseline/proposed measurements are mandatory for any quantitative improvement claim. Different hardware means separate experiments and separate baselines.

## Stage gates
- Gate 0: AGX environment and clock/power settings documented; virtual ECU/service baseline reproducible.
- Gate 1: P1 and P2 each have a credible performance baseline, bottleneck evidence, and feasible improvement experiment on AGX.
- Gate 2 (optional): documented need for physical network/CAN timing or independent fault domain, bill of materials, interface compatibility, expansion risks and time budget.
- Gate 3 (optional): physical node added, clock calibration and relevant integration measurements completed, independent of AGX-only evidence.

## Validity boundaries
- A virtual ECU hosted on AGX does not reproduce physical independent ECU failure domains. AGX kernel/power loss affects all local services.
- SocketCAN vcan is not physical CAN arbitration, transceiver latency or actual bus loading. Loopback IP is not Ethernet wire latency.
- P1 model-predicted inter-node traffic is a model result, not an experimentally measured multi-node network gain.
- P2 single-host scheduling contention and service response can be valid physical AGX measurements, but cannot establish certified hard real-time behavior.
- SIL/host integration != hardware-in-the-loop. ISO 26262-like documents do not constitute certification.

## Consequences
Pros: early reproducible baselines, reduced purchasing/driver risk, faster root-cause analysis, clear AGX performance claims. Cons: architecture/network realism and independent fault tolerance require later physical expansion. If extension is skipped, the portfolio explicitly states simulation and measurement scope rather than implying actual ECU integration.

Supersedes any prior documents that described Nano/MCU/PC as mandatory, but preserves [ADR-0001](0001-shared-testbed.md) (shared testbed and independent tracks).
