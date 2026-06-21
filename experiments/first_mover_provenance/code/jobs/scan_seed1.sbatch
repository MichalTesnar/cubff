#!/bin/bash -l
#SBATCH --job-name=cubff_scan
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=8
#SBATCH --mem-per-cpu=2g
#SBATCH --time=00:25:00
#SBATCH --array=0-39
#SBATCH --output=scan-%A_%a.out

set -e
cd "$HOME/cubff_euler_work"
module load stack/2025-06
module load gcc/12.2.0
export OMP_NUM_THREADS="$SLURM_CPUS_PER_TASK"
[ -x replay_range ] || gcc -O3 -fopenmp replay_range.c -o replay_range

S1="$SCRATCH/cubff_prov/bff_noheads_n131072_seed1"
K=$SLURM_ARRAY_TASK_ID
C=$((128 * K))                  # start checkpoint epoch
N=$((128 * (K + 1)))            # next checkpoint epoch
start=$((C + 1)); end=$N        # replay epochs C+1 .. N (inclusive)
sc=$(printf %010d $C); nc=$(printf %010d $N)

echo "block $K: replay epochs $start..$end from $sc.dat, validate vs $nc.dat"
./replay_range "$S1/ckpt/$sc.dat" "$S1/ckpt/$nc.dat" "$S1/pairs.bin" "$start" "$end" bff_noheads \
  > "flow_block_$(printf %02d $K).txt"
echo "block $K done"
