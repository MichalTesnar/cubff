# Experiments: execution asymmetry in BFF self-replicator soups

This directory holds two self-contained experiments built on cubff, plus the
small derived data, analysis code, and figures behind each. Everything here sits
**on top of** the source tree — the source changes that enable these experiments
are two opt-in flags that leave the default cubff dynamics unchanged:

| flag | default | what it does | experiment |
|------|---------|--------------|------------|
| `--pairs_log <file>` | off | dump the realized interaction pairs `(slot_a, slot_b)` each epoch (binary, self-describing header) for offline provenance replay | [`first_mover_provenance/`](first_mover_provenance/) |
| `--symmetric_pairing` | off (`false`) | run each reaction in both orders `[a\|b]` and `[b\|a]` and keep each second half, removing the first-mover positional lottery while preserving copy directionality; soup size preserved | [`symmetric_pairing/`](symmetric_pairing/) |

Both flags are additive; with neither set, the binary reproduces upstream cubff
exactly. The symmetric-pairing reaction is isolated in the `RunSymmetricPairing`
device helper in `common_language.h`, and `--pairs_log` only writes a log — the
simulation kernel carries no instrumentation logic.

## The two experiments

**1. First-mover advantage (`first_mover_provenance/`).** A provenance-resolved
study of *who copies into whom* during emergence. A shadow-taint replay (data
path byte-identical to the kernel, validated against checkpoints) shows the
program that executes first (slot A) copies into its partner's territory far more
than the reverse — a **universal** first-mover advantage across 10 seeds
(A→B : B→A = 3.6–43×), present from epoch 1 and amplified at emergence. Uses
`--pairs_log`.

**2. Symmetric pairing (`symmetric_pairing/`).** Removes the positional lottery
from experiment 1 by running both pair orders and keeping both downstream halves,
while keeping per-execution copy directionality intact. **Life still emerges**
(3/10 seeds, punctuated), isolating *directionality* (load-bearing) from *which
slot goes first* (not load-bearing). Uses `--symmetric_pairing`.

Together: the first experiment finds the asymmetry; the second surgically removes
its positional component and shows life survives — so the leader→follower copy
mechanism, not the coordinate convention, is what makes BFF replicators emerge.

## Reproduce
Each subdirectory has its own README with exact build/run/plot commands and a data
note (large raw provenance lives on cluster scratch and is regenerable from the
seeds given cubff's determinism in `(seed, num, lang, mutation_prob)`).
