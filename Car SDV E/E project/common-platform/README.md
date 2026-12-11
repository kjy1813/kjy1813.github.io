# Common testbed

## Proposed hardware (verify in CP-01)
| Node | Candidate | Role |
|---|---|---|
| Central HPC | Jetson AGX Orin (available) | Linux services, runtime, TensorRT AI workload |
| Zone A | Jetson Orin Nano (available) | CAN/Ethernet gateway |
| Zone B | PC process initially; Ethernet MCU/board optional | second logical zone |
| Local ECU A/B | STM32 or equivalent (not yet acquired/verified) | RTOS, local signals and fallback |
| Test host | PC | simulated plant, logging, orchestration |
| Network | isolated Ethernet switch and compatible CAN FD transceivers | no connection to production vehicle |

```mermaid
flowchart TD
  H[AGX Orin: central vehicle services] --- E[Isolated Ethernet]
  E --- A[Zone A: Orin Nano]
  E --- B[Zone B: PC or optional board]
  A --- CA[Local CAN or virtual bus]
  B --- CB[Local CAN or virtual bus]
  CA --- MA[MCU A / virtual ECU]
  CB --- MB[MCU B / virtual ECU]
  P[PC: simulated plant and test runner] --- E
```

## Hardware check
Record board revision, JetPack/L4T, OS/kernel, compiler, power mode, CPU/GPU clocks, CAN controller exposure, transceiver compatibility, bus termination and switch capacity. Confirm pinout from board documentation; do not assume the two Jetson variants have identical routing. Do not use real vehicle actuators. Virtual CAN is functional simulation, not physical CAN timing evidence.

## Interface model (initial proposal)
Vehicle signals: simulated speed, position, temperature, body state, synthetic actuator request, health state. Use explicit units, monotonic sample time, source ID, sequence, validity, interface version. Define CAN ID/DBC mapping and service schema in M0, no production identifiers. Reject invalid, stale and unsupported-version data. Use COVESA VSS concepts where useful.
Services: state publisher, synthetic control request, health, telemetry, AI results. Use vSomeIP initially; ROS2/DDS can supply AI workload, not automatically part of the vehicle middleware.

## Initial workload
| Task | Period ms | Relative deadline ms | Criticality (bench only) |
|---|---:|---:|---|
| Simulated control | 10 | 10 | High |
| Health | 20 | 20 | High |
| AI/ADAS synthetic | 33 | 33 | Medium |
| Body | 50 | 50 | Medium |
| Telemetry | 100 | 100 | Low |
| Logging | 500 | 500 | Low |

These are synthetic starting conditions, not OEM requirements or ASIL assignments. Freeze actual payload sizes, rates, seed and processing costs in a versioned config before comparisons.

## Measurement contract
Use monotonic local timestamps; cross-node one-way latency only with measured clock alignment/uncertainty (PTP if supported, otherwise RTT or local segments, explicitly labelled). Preserve missing/late samples; distinguish generated, transmitted, received and completed events. Log CPU/GPU frequency, thermal state, load and configuration. Keep raw data and analysis scripts separate.
