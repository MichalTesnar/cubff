# RESULTS: symmetric pairing — life emerges, symmetrically

Status: **success — genuine self-replicators emerge under fair, fitness-only competition.**

## What was tested
Symmetric pairing (branch `symmetric-pairing`, off `main`; one-function change to
`MutateAndRunPrograms`): for each pair (X, Y) run **both** orders `[X|Y]` and
`[Y|X]`, and keep the **second positional half of each** — the downstream slot,
where a replicating leader writes its copy. Two tapes in, two out → soup size
unchanged; each reaction costs two executions. Per-execution semantics are
unchanged from baseline `bff_noheads`; only the positional lottery (which program
is the leader) is removed — both orders always run.

Keeping the *second* half is the load-bearing choice: a replicator's offspring
lands in the downstream slot, so keeping it preserves replication. (Keeping the
first half would discard the copy and silently break it.)

## Experiment
`bff_noheads`, 131,072 programs, **10 seeds**, `--mutation_prob 0.000244`,
`--max_epochs 8192`, `--eval_selfrep`, `--stopping_selfrep_count 40000`. GPU.
CSVs in `results/sympair_seed{0..9}.csv`.

## Result
| seed | end epoch | max self-replicators | final Brotli (raw 8.39M) |
|---|---:|---:|---:|
| 1 | 8192 | 8,267 | 5.97 M |
| **4** | **3,841** (hit stop) | **119,321** | 2.97 M |
| 8 | 8192 | 6,502 | 6.02 M |
| 0,2,3,5,6,7,9 | 8192 | 0 | ~8.30 M (random) |

**3 / 10 seeds emerged** with genuine self-replicators. Trajectory of an emerger
(seed4) is textbook punctuated emergence: flat-random Brotli (~8.3M) until
~epoch 3073 (first replicators), then a sudden collapse to 3.78M as replicators
spike to 7,576 at epoch 3585 — the Brotli drop is **causally tied to the replicator
spike** (contrast `bff_rndstart`, where Brotli fell with zero replicators).

## Interpretation — this resolves the symmetry arc
Earlier symmetric variants failed for a specific reason, now clear:
- `bff_rndstart` (random offset + budget-only halt) → trivial collapse, no life.
- `bff_dualip` (two concurrent IPs) → inert, no life.

Both **destroyed the per-execution copy mechanism itself** (consistent
reader-then-writer directionality within a reaction). Symmetric pairing instead
**keeps each execution exactly standard** — a leader still copies downstream into
the follower — and removes only the *population-level coordinate advantage* (which
program is leader) by running both orders and keeping both downstream results.

So the refined conclusion: the per-reaction **leader→follower copy directionality
is load-bearing** for emergence, but **which program holds the first slot (the
positional lottery) is not**. Symmetric pairing removes the lottery while
preserving the mechanism — and life emerges. This is the surgery that achieves
symmetry without killing life.

Emergence rate (3/10) is somewhat below baseline `bff_noheads` (~5–6/10), and
fixation is expected to be slower because running both orders dampens competitive
exclusion between equally-fit lineages (keeps the population polymorphic longer) —
as predicted. Fitness-based selection (copy speed/fidelity within the step budget)
still drives everything; only the coordinate-convention advantage is gone.

## Caveats
- 10 seeds × 8192 epochs × 131k. Lower emergence rate may partly reflect the 2×
  cost / dampened exclusion; a longer budget could raise the count.
- Round-A-then-B within the kernel resolves nothing positionally (different tapes,
  different slots kept), so no residual positional bias is introduced.
