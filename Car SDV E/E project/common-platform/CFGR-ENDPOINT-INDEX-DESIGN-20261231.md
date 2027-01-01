# CFGR endpoint index design

Status: PROPOSED, before implementation; no performance improvement established.
P07's CFGR arms visited thousands of mapped candidates and had pooled process
elapsed medians of approximately 496 to 545 ms. These mixed-input descriptive
values do not isolate endpoint lookup or demonstrate that it is a bottleneck.
The counter-hypothesis is that the index costs more than it saves.

The proposed optimization resolves each edge's source and destination function
indices once after the existing input validation. Each later candidate still
enumerates routes in the original order and goes through full validation.
Logical budgets, feedback and empty-route handling must remain unchanged. The
index belongs to one invocation and is never reused across model instances.
The implementation is an application-specific indexing technique, not a
scientific novelty claim. Compare it against the unmodified implementation with
deterministic clock and exact search-budget cases before performance studies.
The P07 packet and all prior analyses remain untouched.
