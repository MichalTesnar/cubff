#!/bin/bash -l
#SBATCH --job-name=cubff_sweep
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=8
#SBATCH --mem-per-cpu=1g
#SBATCH --time=00:35:00
#SBATCH --array=0-5
#SBATCH --output=sweep-%A_%a.out

set -e
cd "$HOME/cubff_cpu"
module load stack/2025-06
module load gcc/12.2.0
module load brotli/1.1.0
[ -x bin/main ] || { echo "ERROR: prebuilt CPU bin/main missing"; exit 1; }
export OMP_NUM_THREADS="$SLURM_CPUS_PER_TASK"

# config matrix: lang | mutation_flag | tag
CFG=(
  "bff_noheads|--mutation_prob 0.000244|mut"
  "bff_noheads|--mutation_prob 0|nomut"
  "bff|--mutation_prob 0.000244|mut"
  "bff|--mutation_prob 0|nomut"
  "forth|--mutation_prob 0.000244|mut"
  "subleq|--mutation_prob 0.000244|mut"
)
IFS='|' read -r LANG MUT TAG <<< "${CFG[$SLURM_ARRAY_TASK_ID]}"
OUT="res_${LANG}_${TAG}.csv"
echo "task $SLURM_ARRAY_TASK_ID: lang=$LANG mut='$MUT' tag=$TAG -> $OUT"
./bin/main --lang "$LANG" --num 32768 --max_epochs 5000 --print_interval 128 \
  $MUT --eval_selfrep --disable_output --log "$OUT"
echo DONE
tail -4 "$OUT"
