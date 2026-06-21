# First-Mover Advantage in Self-Replicating Program Soups (cubff / BFF)

Provenance-resolved study of *who copies into whom* during the spontaneous
emergence of self-replicators in the BFF "primordial soup", built on
[`paradigms-of-intelligence/cubff`](https://github.com/paradigms-of-intelligence/cubff)
(the code behind *Computational Life: How Well-formed, Self-replicating Programs
Emerge from Simple Interaction*, [arXiv:2406.19108](https://arxiv.org/abs/2406.19108)).

**Headline result:** in a pairwise reaction the program that executes first
(region **A**, the program-counter starts at position 0) copies itself into its
partner's territory (**B**) far more than the reverse. This **first-mover
advantage is universal** across 10 independent replicate runs (A→B : B→A ratio
3.6–43×, never < 3.6×), is present as a weak bias from the very first epoch,
grows under selection during the pre-emergence ramp, and explodes when a
self-replicator emerges and sweeps the soup.

All experiments ran on the **ETH Euler** cluster (CPU and one RTX 2080 Ti GPU
per GPU run). Everything here is reproducible from the seeds.

---

## 1. The model (what "A" and "B" mean)

A soup of `N` programs, each a **64-byte tape**. Each epoch the programs are
randomly shuffled into disjoint pairs; for each pair the two tapes are
concatenated into one **128-byte tape `[A | B]`** and executed as a BFF program
(BrainFuck-family: `[ ] + - . , < > { }`, with two data heads). `.`/`,` copy a
byte between the two halves — the only ops that move information across the A/B
boundary. After ≤8192 steps both halves are written back. Optional per-byte
mutation is applied before execution.

For `bff_noheads` (used throughout) the program counter starts at **position 0**,
i.e. **inside region A** — so **A's code runs first**. "First-mover advantage" =
does A, by going first, systematically copy itself into B more than B copies into A?

Self-replicators **emerge spontaneously** (no fitness function); the signature is
a collapse in Brotli compressibility of the soup and a jump in the count of
programs that reproduce under a self-rep test.

## 2. Why endpoints are not enough → the taint method

You **cannot** recover true cross-region flow from start/end tapes alone. The map
(start, end) → history is many-to-one and lossy: A can copy itself into B and B's
code can then overwrite that region back to its original bytes — end == start,
zero footprint, yet full replication happened. And byte collisions (the alphabet
is mostly no-ops/zeros) falsely credit flow that never occurred. Both false
negatives and false positives are structural.

The correct measurement is a **shadow taint array** propagated in lockstep with
the data (`code/analysis/replay_taint.c`):

```
init:        taint[i] = i                  # byte origin = start position; <64 = A, 64..127 = B
mutation:    mutated byte  -> taint = NOISE (200)
kCopy01 (.): tape[head1]=tape[head0] -> taint[head1]=taint[head0]   # only places taint moves
kCopy10 (,): tape[head0]=tape[head1] -> taint[head0]=taint[head1]
+ - < > { } [ ]                       -> taint unchanged
```

Readout after a reaction:
- **A→B** = #positions in `[64,128)` whose `taint < 64`  (B-territory now holding A-origin bytes)
- **B→A** = #positions in `[0,64)` whose `64 ≤ taint < 128`
- **NOISE** = #positions that are mutation artifacts (neither parent)

The simulation itself carries **no** taint logic. cubff is fully deterministic in
`(seed, num, lang, mutation_prob)`; we log only the realized pairs per epoch
(`--pairs_log`, see the patch) and the soup is checkpointed periodically, so any
reaction is **replayed offline** by a host interpreter whose data path is
**byte-identical** to the kernel's `EvaluateOne`.

**Validation:** the host interpreter replays a whole epoch with write-back and the
result is compared to the real next checkpoint. Across **all 40 blocks of seed-1
and all 10 ensemble seeds, every checkpoint matched byte-for-byte** (0 mismatches)
— so the taint numbers are exact, not approximate, and only the taint array is
added on top of the verified data path.

## 3. Instrumentation (the code change)

One ~25-line addition to cubff: `--pairs_log <file>` dumps, each epoch, the
realized interaction pairs `(slot_a, slot_b)` as a binary stream with a
self-describing header (`num_programs, seed, mutation_prob`). Saved as
`code/cubff_pairs_log.patch`; lives on git branch **`provenance-instrumentation`**
in the local `cubff` checkout.

## 4. Experiments

| # | experiment | scale | purpose | artifacts |
|---|------------|-------|---------|-----------|
| E1a | CPU substrate × mutation sweep | 32k progs, 5k ep | replicate emergence; pre-transition regime | `data/runs/res_*.csv` |
| E1b | CPU emergence (`bff` ± mutation) | 65k, ≤20k ep | emergence **with and without** mutation | `data/runs/emerge_*.csv` |
| E1c | GPU paper-scale (`bff_noheads`) | 131k | reproduce the canonical punctuated emergence | `data/runs/gpu_bff_noheads.csv`, fig1 |
| E2 | First-mover taint analysis, seed-1 | 131k, per-epoch | A→B vs B→A flow through emergence | `data/flow/flow_seed1_full.txt`, fig4–8 |
| E3 | Copy-op decomposition | 3 epochs | explain copy-ops ≫ net territory | (numbers in §5) |
| E4 | 10-seed replicate ensemble | 131k × 10, ≤8192 ep | is first-mover advantage universal? | `data/flow/flow_seed{0..9}_full.txt`, fig9 |

## 5. Results

### Emergence is real and punctuated (E1)
Soup sits near-random (Brotli ≈ 8 bits/byte) for thousands of epochs, then
collapses as self-replicators sweep it. `bff` (heads) emerges **even with mutation
turned off** (45,013 replicators, Brotli −70%), confirming the paper's claim that
replication is driven by the copy ops, not mutation. `bff_noheads` needs the full
~131k population. (figs 1–3)

### First-mover advantage, seed-1 (E2)
Per-epoch, single-epoch resolution (`flow_seed1_full.txt`, 5,120 epochs):
- **Overall A→B : B→A = 9.4×** (377.9M vs 40.3M bytes).
- Near-symmetric at epoch 1 (1.35×) → grows monotonically to ~3.8× before any
  replicator exists (selection favouring first-movers) → erupts at emergence.
- **Two-wave structure** (visible only at fine resolution; 128-epoch sampling
  aliased it into a single false "spike"): a partial sweep peaking ~epoch 4480
  (A→B 629k) that **decays**, then the true **fixation** ~epoch 5060–5120
  (A→B → 3.61M ≈ 86% of all B-territory; ratio → 1329×; B-origin nearly erased).
  (figs 6–8)

### Why copy-ops ≫ net territory (E3)
The copy-ops line and the A→B/B→A areas are on different axes *and* measure
different things (dynamic event count vs surviving final state). Exact
decomposition (`gross = noncross + crossing`; verified to the byte):

| epoch | total copies | non-crossing | gross A→B | net A→B (survives) |
|------:|-------------:|-------------:|----------:|-------------------:|
| 3073 (pre) | 526,140 | 325,679 (62%) | 153,662 | 35,096 (23%) |
| 4481 (wave 1) | 2,023,236 | 532,427 | 1,443,739 | 619,568 (43%) |
| 5072 (wave 2) | 20,223,817 | 8,866,750 | 11,202,213 | 3,025,141 (27%) |

Most copies are intra-region churn; of the cross-boundary ones, only 23–43%
survive overwrites/reversion — exactly the lossiness that makes the taint array
necessary.

### Universal across 10 replicates (E4)
10 independent seeds (`flow_seed{0..9}_full.txt`; all validated byte-identical):

| seed | epochs | A→B total | B→A total | A:B ratio | outcome |
|---:|---:|---:|---:|---:|:--|
| 0 | 8192 | 291.6M | 79.8M | 3.7× | no emergence |
| 1 | 5120 | 377.9M | 40.3M | 9.4× | emerged |
| 2 | 8192 | 287.8M | 78.7M | 3.7× | no emergence |
| 3 | 8192 | 301.8M | 81.1M | 3.7× | no emergence |
| 4 | 3200 | 1,348M | 31.6M | 42.7× | emerged |
| 5 | 5888 | 495.1M | 66.5M | 7.4× | emerged |
| 6 | 4992 | 1,386M | 53.5M | 25.9× | emerged |
| 7 | 8192 | 1,398M | 57.9M | 24.1× | partial (mid-run wave, no fixation) |
| 8 | 8192 | 301.0M | 83.0M | 3.6× | no emergence |
| 9 | 896 | 17.5M | 3.5M | 5.0× | emerged (very fast) |

- **First-mover advantage is universal**: every seed has A→B > B→A, no exceptions.
- Non-emerged runs cluster tightly at **3.6–3.7×** (the structural baseline);
  emergence amplifies it to 7–43×.
- **Emergence is stochastic**: ~5–6/10 within 8192 epochs, onset anywhere from
  epoch ~840 to ~5800. (fig9 grid; `figures/seeds/seed{0..9}_log.png`)

## 6. Figures (`figures/`)
- `fig1_gpu_emergence.png` — paper-scale emergence (Brotli + replicators)
- `fig2_mutation_cpu.png` — emergence with/without mutation (CPU)
- `fig3_substrate_population.png` — substrate/population dependence
- `fig4_firstmover.png`, `fig5_firstmover_log.png` — seed-1 first-mover (coarse)
- `fig6/7/8_firstmover_full*` — seed-1 per-epoch (full / zoom / log) — the two-wave truth
- `fig9_grid10_log.png` — 10-seed ensemble log grid (+ `seeds/seed{0..9}_log.png`)

## 7. Reproduce
```
# 1. instrument cubff  (already present on this branch via --pairs_log;
#    step kept for standalone use against upstream cubff)
git -C cubff checkout provenance-instrumentation     # or: git apply code/cubff_pairs_log.patch
# 2. build (Euler: module load stack/2025-06 gcc/12.2.0 [cuda/12.6.2] brotli/1.1.0)
make CUDA=1 PYTHON=0                                  # GPU; CUDA=0 for CPU/OpenMP
# 3. run with provenance (see code/jobs/gpu_prov*.sbatch)
bin/main --lang bff_noheads --num 131072 --seed S --max_epochs 8192 \
  --print_interval 128 --save_interval 128 --eval_selfrep --stopping_selfrep_count 40000 \
  --checkpoint_dir CK --pairs_log P.bin --disable_output --log run.csv
# 4. taint replay every epoch (host; gcc -O3 -fopenmp)
replay_full CK P.bin bff_noheads <end_epoch> > flow.txt   # self-validates vs checkpoints
# 5. plots
python3 code/plots/plot_grid10.py
```

## 8. Data note
Small derived data (run CSVs, per-epoch flow series) is included here. The **raw
provenance** — pairs-logs (2.6–8 GB/seed) and checkpoints — is large and lives on
Euler scratch: `$SCRATCH/cubff_prov/bff_noheads_n131072_seed{0..9}/{pairs.bin,ckpt/}`.
Given determinism, it is fully regenerable from the seeds via the jobs in
`code/jobs/`.

## 9. Layout
```
first_mover_advantage/
  README.md
  code/  cubff_pairs_log.patch | analysis/*.c,*.py | plots/*.py | jobs/*.sbatch
  data/  runs/*.csv,*.meta | flow/flow_seed*_full.txt
  figures/  fig1..fig9 + seeds/seed{0..9}_log.png
```
