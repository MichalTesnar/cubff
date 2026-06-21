#!/bin/bash -l
#SBATCH --job-name=cubff_gpu10
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --mem-per-cpu=2g
#SBATCH --gpus=1
#SBATCH --gres=gpumem:10g
#SBATCH --time=00:30:00
#SBATCH --array=0-6
#SBATCH --output=gpu10-%A_%a.out

set -e
cd "$HOME/cubff_prov_gpu"
module load stack/2025-06
module load gcc/12.2.0
module load cuda/12.6.2
module load brotli/1.1.0
[ -x bin/main ] || { echo "ERROR: prebuilt CUDA bin/main missing"; exit 1; }

LANG=bff_noheads
NUM=131072
SEED=$((3 + SLURM_ARRAY_TASK_ID))   # seeds 3..9
MUT=0.000244
TAG="${LANG}_n${NUM}_seed${SEED}"
OUTDIR="$SCRATCH/cubff_prov/$TAG"
mkdir -p "$OUTDIR/ckpt"

nvidia-smi --query-gpu=name,compute_cap --format=csv,noheader
echo "=== run $TAG (max 8192 epochs) ==="
./bin/main --lang "$LANG" --num "$NUM" --seed "$SEED" \
  --max_epochs 8192 --print_interval 128 --save_interval 128 \
  --mutation_prob "$MUT" --eval_selfrep --stopping_selfrep_count 40000 \
  --checkpoint_dir "$OUTDIR/ckpt" --pairs_log "$OUTDIR/pairs.bin" \
  --disable_output --log "${TAG}.csv"
echo "=== done $TAG ==="
tail -2 "${TAG}.csv"
echo "pairs $(ls -la "$OUTDIR/pairs.bin" | awk '{print $5}')B ; ckpts $(ls "$OUTDIR/ckpt" | wc -l)"
