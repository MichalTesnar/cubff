#!/bin/bash -l
#SBATCH --job-name=cubff_taint
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=16
#SBATCH --mem-per-cpu=2g
#SBATCH --time=00:40:00
#SBATCH --output=taint-%j.out

set -e
cd "$HOME/cubff_euler_work"
module load stack/2025-06
module load gcc/12.2.0
module load brotli/1.1.0
export OMP_NUM_THREADS="$SLURM_CPUS_PER_TASK"

gcc -O3 -fopenmp replay_taint.c -o replay_taint
echo "built replay_taint"

# ---- 1. VALIDATION: replay reproduces the real soup byte-for-byte ----
PROV="$HOME/cubff_prov_cpu"
( cd "$PROV"
  module load stack/2025-06; module load gcc/12.2.0; module load brotli/1.1.0
  rm -rf vck vpairs.bin; mkdir -p vck
  ./bin/main --lang bff_noheads --num 4096 --max_epochs 8 \
    --print_interval 1 --save_interval 1 --checkpoint_dir vck \
    --pairs_log vpairs.bin --seed 1 --mutation_prob 0.000244 --disable_output )
echo "=== validation (full-epoch replay == real checkpoint) ==="
for E in 1 2 3 4 5; do
  pre=$(printf %010d $((E-1))); cur=$(printf %010d $E)
  ./replay_taint "$PROV/vck/$pre.dat" "$PROV/vpairs.bin" "$E" bff_noheads vout.bin >/dev/null
  if cmp -s <(tail -c +25 "$PROV/vck/$cur.dat") vout.bin; then echo "  epoch $E: VALID (byte-identical)"; else echo "  epoch $E: MISMATCH"; fi
done

# ---- 2. SEED-1 first-mover analysis: per checkpoint, replay the next epoch ----
S1="$SCRATCH/cubff_prov/bff_noheads_n131072_seed1"
echo "epoch num_pairs a2b b2a copies plusminus noise" > flow_seed1.txt
echo "=== seed-1 flow (this prints each sample) ==="
for C in $(seq 0 128 4992); do
  ck=$(printf %010d $C)
  ./replay_taint "$S1/ckpt/$ck.dat" "$S1/pairs.bin" $((C+1)) bff_noheads >> flow_seed1.txt
done
echo "wrote flow_seed1.txt ($(wc -l < flow_seed1.txt) lines)"
column -t flow_seed1.txt | tail -8
