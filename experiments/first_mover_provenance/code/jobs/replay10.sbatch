#!/bin/bash -l
#SBATCH --job-name=cubff_replay10
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=16
#SBATCH --mem-per-cpu=2g
#SBATCH --time=01:30:00
#SBATCH --array=0-9
#SBATCH --output=replay10-%A_%a.out

set -e
cd "$HOME/cubff_euler_work"
module load stack/2025-06
module load gcc/12.2.0
export OMP_NUM_THREADS="$SLURM_CPUS_PER_TASK"
[ -x replay_full ] || { echo "ERROR: replay_full not prebuilt"; exit 1; }

SEED=$SLURM_ARRAY_TASK_ID
S="$SCRATCH/cubff_prov/bff_noheads_n131072_seed${SEED}"
# end epoch = largest checkpoint epoch <= 8192
END=$(ls "$S/ckpt" | sed 's/\.dat$//' | awk '{n=$0+0; if(n<=8192) print n}' | sort -n | tail -1)
echo "seed $SEED: replaying epochs 1..$END"
./replay_full "$S/ckpt" "$S/pairs.bin" bff_noheads "$END" \
  > "flow_seed${SEED}_full.txt" 2> "val_seed${SEED}.txt"
echo "seed $SEED done: $(wc -l < flow_seed${SEED}_full.txt) lines"
echo "validation summary:"; grep -c OK "val_seed${SEED}.txt" | xargs echo "  OK checkpoints:"; grep MISMATCH "val_seed${SEED}.txt" | head
