# ADR-0003 — Research-first design and evidence-based conclusion

Date 2026-12-11 KST. Status: PROPOSED technical methods; owner requested depth and meaningful performance evidence. AGX-first ADR-0002 remains accepted.

Decision proposal: P1 scenario-aware robust allocation with nominal vs robust objectives and equal-objective heuristic/solver comparison; P2 interference/slack-aware AI admission with fixed-rate and simple feedback baselines. Shared testbed and synthetic scenarios; distinct main experiments and optional cross-track study. Select primary KPI after baseline and freeze before holdout. Record independent root-cause evidence, falsifiers, failures and owner-approved conclusion.

Alternatives rejected for initial plan: generic stack demo, adding many technologies without controlled evaluation, claiming novelty from using MILP or EDF alone, mandatory hardware expansion before evidence. Standard solver or static policy remain legitimate winners if proposed approach fails.

Consequences: must invest in independent validators, trace accounting and credible baseline; proposed methods can be changed or abandoned through ADR after experiments. No completed implementation, verified novelty or performance claim. Owner's personal view to be documented after evidence, not assigned by AI.
