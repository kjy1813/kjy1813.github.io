# ADR-0001 — Shared testbed, two independent project tracks

Date: 2026-12-11 KST
Status: Accepted project direction from user discussion; implementation specifics provisional.

Context: E/E architecture roles focus on function allocation, ECU/network topology and system constraints. SDV roles focus on service software, runtime, integration and validation. Independent hardware projects would duplicate work; a single undifferentiated project would obscure contributions.

Decision: one versioned common testbed; P1 E/E mapping/architecture and P2 SDV runtime/validation have distinct hypotheses, baselines, metrics and reports. P1 defines topology/interface artifacts consumed by P2; P2 can start on baseline topology without waiting for final P1 optimization.

Alternatives: one monolithic project; two unrelated testbeds. Rejected for depth/clarity or resource cost.
Consequences: interfaces and workload must be versioned; shared evidence not counted twice; scope cut if integration delays occur. Initial documentation remains in specified Pages repository folder. No code repository split decided.
