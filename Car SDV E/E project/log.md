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

## 2026-12-11 (KST, time unspecified) — ADR-0002 AGX-first primary platform
- Actor: ChatGPT; user explicitly selected AGX Orin as the initial development and evaluation platform, with Orin Nano or other hosts only if expansion is useful.
- Decision: AGX-only development, virtual ECUs and all core P1/P2 optimization measurements are on the critical path. Optional physical MCU/CAN, Orin Nano zone and PC/CI are gated expansions, not prerequisites.
- Changes: ADR-0002, common-platform architecture, README, roadmap, backlog, project-specific measurement guidance, collaboration and status docs.
- Evidence: documentation commit. No code execution, hardware inventory or measured performance yet.
- Next: AGX-01 environment and hardware capabilities; AGX-02 virtual ECU baseline; compare proposed vs baseline on the same AGX.

## 2026-12-11 (KST, time unspecified) — Research-first detailed design v0.2
- Actor: ChatGPT; owner requested personal differentiation, technical depth, meaningful problem solving, performance and an evidence-based personal conclusion.
- Decision/proposal: common thesis on conditional centralization; P1 scenario-aware robust placement; P2 interference/slack-aware AI admission. Owner's stated project goals are confirmed; technical hypotheses and conclusion are not yet confirmed.
- Work: initial public literature/doc screening, detailed system design, algorithm definitions, comparison/falsification protocol, weekly implementation packages, owner decision and conclusion templates.
- Evidence: planning documents only. No hardware commands, code builds, performance data, resolved incidents or literature reproduction executed. Prior art does not establish novelty.
- Next: AGX-01 inventory, R-01/R-02 shared workload & instrumentation; freeze baselines before choosing improvements.

## 2026-12-11 22:36 KST (request time) — Agent execution evidence archive
- Actor: ChatGPT; owner requested all project work performed on AGX Orin, results, process, problems and troubleshooting be captured on GitHub.
- Change: created agent-records/ with structured environment/session/experiment/result/review/handoff templates and indices; updated collaboration rules and links to canonical troubleshooting and achievement registers.
- Evidence: documentation commit only; no AGX access, hardware commands, code builds, test results or observed incidents.
- Next: executing agent records AGX-01 environment snapshot and first session, then commits/pushes scoped evidence and reports PR/commit and sync status.
