#!/bin/bash -l
#SBATCH --job-name=cubff_gpu_prov
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --mem-per-cpu=2g
#SBATCH --gpus=1
#SBATCH --gres=gpumem:10g
#SBATCH --time=00:40:00
#SBATCH --array=0-2
#SBATCH --output=gpuprov-%A_%a.out

set -e
cd "$HOME/cubff_prov_gpu"
module load stack/2025-06
module load gcc/12.2.0
module load cuda/12.6.2
module load brotli/1.1.0
[ -x bin/main ] || { echo "ERROR: prebuilt CUDA bin/main missing"; exit 1; }

LANG=bff_noheads
NUM=131072
SEED=$SLURM_ARRAY_TASK_ID            # one seed per array task: 0,1,2
MUT=0.000244                         # 1/4096
STEPS=8192                           # hardcoded per-interaction budget (for the record)
TAG="${LANG}_n${NUM}_seed${SEED}"
OUTDIR="$SCRATCH/cubff_prov/$TAG"
mkdir -p "$OUTDIR/ckpt"

nvidia-smi --query-gpu=name,compute_cap --format=csv,noheader

echo "=== run $TAG (provenance: pairs-log + checkpoints) ==="
./bin/main --lang "$LANG" --num "$NUM" --seed "$SEED" \
  --max_epochs 16384 --print_interval 128 --save_interval 128 \
  --mutation_prob "$MUT" --eval_selfrep --stopping_selfrep_count 40000 \
  --checkpoint_dir "$OUTDIR/ckpt" --pairs_log "$OUTDIR/pairs.bin" \
  --disable_output --log "${TAG}.csv"

# self-documenting sidecar so the run is never ambiguous
cat > "${TAG}.meta" <<META
lang=$LANG
num_programs=$NUM
seed=$SEED
mutation_prob=$MUT
steps_per_interaction=$STEPS
binary=cubff_prov_gpu (CUDA sm_75)
csv=${TAG}.csv
pairs_log=$OUTDIR/pairs.bin
checkpoints=$OUTDIR/ckpt (every 128 epochs)
META

echo "=== done $TAG ==="
tail -3 "${TAG}.csv"
echo "pairs.bin: $(ls -la "$OUTDIR/pairs.bin" | awk '{print $5}') bytes ; checkpoints: $(ls "$OUTDIR/ckpt" | wc -l)"
