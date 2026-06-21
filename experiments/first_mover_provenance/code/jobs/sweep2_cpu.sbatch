#!/bin/bash -l
#SBATCH --job-name=cubff_emerge
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=16
#SBATCH --mem-per-cpu=1g
#SBATCH --time=01:30:00
#SBATCH --array=0-3
#SBATCH --output=emerge-%A_%a.out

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
)
IFS='|' read -r LANG MUT TAG <<< "${CFG[$SLURM_ARRAY_TASK_ID]}"
OUT="emerge_${LANG}_${TAG}.csv"
echo "task $SLURM_ARRAY_TASK_ID: lang=$LANG mut='$MUT' tag=$TAG -> $OUT"
# 65536 programs, up to 20000 epochs, stop once replicators clearly sweep the soup
./bin/main --lang "$LANG" --num 65536 --max_epochs 20000 --print_interval 256 \
  $MUT --eval_selfrep --stopping_selfrep_count 16000 \
  --disable_output --log "$OUT"
echo DONE
tail -5 "$OUT"
