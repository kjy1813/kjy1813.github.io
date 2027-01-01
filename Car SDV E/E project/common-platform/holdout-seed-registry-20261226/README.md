# Final holdout V4 seed and check registry

This directory is the sanitized pre-evaluation publication for the frozen final
holdout V4 protocol. It publishes five accepted counter-0 seeds and the complete
registry of the 60 retained checks performed before acceptance. No evaluator or
holdout workload had been invoked when the retained result packet declared it
ready for external seed commitment.

## Contents

- `seed-manifest.tsv` publishes the five accepted seeds and decisions.
- `candidate-derivations.tsv` publishes the five counter-0 candidate derivation
  digests and candidate values.
- `search-status-summary.txt` is the retained six-line status summary.
- `public-check-registry.tsv` contains one row for each of five explicit
  exclusion-list checks and 55 frozen prior-store checks.

The first three files above are byte-for-byte copies of the corresponding
retained source files. Their SHA-256 values are:

| File | SHA-256 |
| --- | --- |
| `seed-manifest.tsv` | `fedff831980632a579c197fb204304d951c45343abd2a2c6a491b1bf8ff452f6` |
| `candidate-derivations.tsv` | `883fc0d316cf00efc817c5d88ae64d7b074a55b541dd335bfcddf03121782c64` |
| `search-status-summary.txt` | `b956b1bfa58232e6c5ea8182c797caef2a3ae9712714a91c9ebb110cc694fdf3` |

## Check result

All 60 checks returned exit status 1, the frozen protocol's absence result.
Every retained stdout and stderr file was empty. There were zero matches, zero
candidate rejections, and zero search errors. Each block therefore accepted its
counter-0 candidate, for five accepted seeds in total.

`excluded-seeds` identifies the explicit exact-line exclusion-list check.
`store01` through `store11` map in order to the first through eleventh
non-comment entries of the frozen mandatory prior-store inventory. The exact
inventory file SHA-256 is
`e3c77ae46c10adcc85ec372ef56c25a9d4ab07d36356584200af4b210fa4aad2`.
The underlying inventory entries are controlled local raw evidence and are not
public; no public store ID reveals a path.

## Registry schema and retention boundary

`candidate_ref` identifies the corresponding row in
`candidate-derivations.tsv` without repeating the candidate in every check row.
`check_type` distinguishes the exact-line exclusion check from the exact
fixed-string recursive prior-store check. `stdout_bytes` and `stderr_bytes` are
the retained byte lengths. Each `*_sha256` column hashes the exact bytes of its
private retained file: command, start timestamp, stdout, stderr, status, or end
timestamp. Commands and raw transcripts are intentionally not republished.

The private raw files remain in controlled local retention and are required to
verify the public registry. This public packet contains no private filesystem
paths, usernames, hostnames, tokens, or command contents. The hashes permit
comparison with retained exact files, but hashes of empty, status-only, or other
low-entropy content do not provide secrecy and are not a substitute for access
control.

The retained relay agreement and signature/randomness SHA-256 relation were
consistency checks only. This publication makes no BLS signature-authenticity
claim and does not independently authenticate the randomness source.
