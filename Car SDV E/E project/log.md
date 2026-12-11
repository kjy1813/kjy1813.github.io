# Project log

All times KST (UTC+09:00); if exact minute unavailable use date and explicitly mark time unspecified. Append-only record; correct errors with a new entry, not silent edits.

## 2026-12-11 (KST, time unspecified) — Kickoff / M0
- Actor: ChatGPT; user selected shared-platform, two-project approach and requested GitHub collaboration documentation.
- Work: established ZonalSDV scope, P1 E/E architecture/function mapping and P2 SDV integration/runtime, common testbed, provisional requirements, validation/safety plans, roadmap and backlog.
- Decision: one common hardware environment, separate technical hypotheses and evidence. Initial documentation only.
- Evidence: README, ADR-0001, roadmap, track specs and requirements.
- Tests: none. No code build, hardware connection, benchmark or safety certification performed.
- Blockers: hardware and toolchain inventory, precise vehicle model and interfaces, clock synchronization, degree/role verification for future postings.
- Next: CP-01 inventory; CP-02 workload/interface design; EE-01 and SW-01 in parallel after shared schema.

## Entry template
Date/time KST:
Actor / Task:
Base commit / branch:
Objective:
Changes:
Commands and environment:
Observed results (include failures):
Evidence:
Decision / next steps:

## 2026-12-11 (KST, time unspecified) — Performance-first and troubleshooting policy
- Actor: ChatGPT; user requested meaningful resume-grade performance improvements and troubleshooting records.
- Decision: each track targets independently verified performance improvement, with credible baseline, root-cause analysis, fair comparison, repeatability and regression evidence. Candidate target ranges remain provisional until baseline measurement.
- Changes: performance plan, achievement register, troubleshooting index/template, collaboration rules, roadmap, backlog, track objectives and validation protocol.
- Tests: documentation changes only; no hardware/software benchmark executed; no observed incident or verified performance improvement yet.
- Next: CP-01/CP-02, then baseline profiling and selection of primary KPIs. Track failures continuously.
