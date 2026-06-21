# Symmetric Pairing — removing the first-mover lottery without killing life

Companion experiment to [`../first_mover_provenance/`](../first_mover_provenance/).
That study shows the program in the **first** tape slot enjoys a universal
**first-mover advantage** (it copies into its partner far more than the reverse).
This experiment asks the natural follow-up: **is that positional lottery
necessary for life to emerge, or only the copy directionality underneath it?**

**Answer:** the lottery is *not* necessary. Run every reaction in **both** orders
`[X|Y]` and `[Y|X]` and keep the **second positional half of each** (the
downstream slot where a replicating leader writes its copy). Soup size is
preserved; each reaction costs two executions. Per-execution semantics are
unchanged — a leader still copies downstream into the follower — so the
load-bearing leader→follower mechanism survives while the population-level
coordinate advantage is gone. **Life still emerges** (3/10 seeds), confirming the
mechanism (directionality), not the lottery (which slot), is what matters.

![Symmetric pairing seed 4: self-replicators spike to ~120k as Brotli size
collapses, showing replication still emerges](figures/symmetric_replication.png)

See [`RESULTS_symmetric_pairing.md`](RESULTS_symmetric_pairing.md) for the full
result, the resolution of the earlier `bff_rndstart` / `bff_dualip` failures, and
caveats.

## Validation
`validation/confirm_seed{1,4,8}.csv` re-runs the three emergers with the
**flag-gated** build on this branch (GPU, Euler, 2026-06-21). The max
self-replicator counts reproduce the original unconditional version **exactly**
(seed 4: 119,321; seed 1: 8,267; seed 8: 6,502), confirming the `--symmetric_pairing`
refactor preserves the reaction semantics bit-for-bit.

## The code change
This experiment is driven entirely by the **`--symmetric_pairing`** flag added in
this repo (default off; the default BFF dynamics are unchanged). The reaction
logic lives in the `RunSymmetricPairing` device helper in `common_language.h`.

## Data
`data/sympair_seed{0..9}.csv` — `bff_noheads`, 131,072 programs, 10 seeds,
`--mutation_prob 0.000244`, `--max_epochs 8192`, `--eval_selfrep`,
`--stopping_selfrep_count 40000`. Columns:
`epoch, brotli_size, soup_size, higher_entropy, number_selfreps`.
Seeds 1, 4, 8 emerge (seed 4 hits the self-rep stop at epoch 3841 with 119,321
replicators); the rest stay random.

## Reproduce
```
# build this branch (Euler: module load stack/2025-06 gcc/12.2.0 cuda/12.6.2 brotli/1.1.0)
make CUDA=1 PYTHON=0
# run the 10-seed sweep
sbatch code/jobs/emerge_sympair.sbatch          # adds --symmetric_pairing
# or a single seed:
bin/main --lang bff_noheads --num 131072 --seed 4 --symmetric_pairing \
  --max_epochs 8192 --print_interval 128 --mutation_prob 0.000244 \
  --eval_selfrep --stopping_selfrep_count 40000 --disable_output --log sympair_seed4.csv
```
