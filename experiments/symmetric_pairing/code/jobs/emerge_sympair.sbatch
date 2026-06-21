#!/bin/bash -l
#SBATCH --job-name=cubff_sp_em
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --mem-per-cpu=2g
#SBATCH --gpus=1
#SBATCH --gres=gpumem:10g
#SBATCH --time=02:00:00
#SBATCH --array=0-9
#SBATCH --output=spem-%A_%a.out

# Symmetric-pairing emergence sweep, 10 seeds. Requires a cubff build from the
# branch that provides --symmetric_pairing (this repo). The flag is what makes
# the run use the both-orders / keep-second-half reaction; without it the binary
# runs the default (asymmetric) BFF dynamics.
set -e
cd "$HOME/cubff_sympair"
module load stack/2025-06
module load gcc/12.2.0
module load cuda/12.6.2
module load brotli/1.1.0
[ -x bin/main ] || { echo "ERROR: GPU bin/main missing"; exit 1; }

SEED=$SLURM_ARRAY_TASK_ID
nvidia-smi --query-gpu=name,compute_cap --format=csv,noheader
echo "=== symmetric-pairing emergence, bff_noheads 131072, seed $SEED ==="
./bin/main --lang bff_noheads --num 131072 --seed "$SEED" \
  --symmetric_pairing \
  --max_epochs 8192 --print_interval 128 \
  --mutation_prob 0.000244 --eval_selfrep --stopping_selfrep_count 40000 \
  --disable_output --log "sympair_seed${SEED}.csv"
echo "=== done seed $SEED ==="
tail -2 "sympair_seed${SEED}.csv"
echo "max selfreps: $(awk -F, 'NR>1{if($5>m)m=$5}END{print m+0}' sympair_seed${SEED}.csv)"
