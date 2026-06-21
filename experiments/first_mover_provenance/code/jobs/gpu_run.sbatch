#!/bin/bash -l
#SBATCH --job-name=cubff_gpu
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --mem-per-cpu=2g
#SBATCH --gpus=1
#SBATCH --gres=gpumem:10g
#SBATCH --time=00:40:00
#SBATCH --output=gpu-%j.out

set -e
cd "$HOME/cubff_gpu"
module load stack/2025-06
module load gcc/12.2.0
module load cuda/12.6.2
module load brotli/1.1.0
[ -x bin/main ] || { echo "ERROR: prebuilt CUDA bin/main missing"; exit 1; }

nvidia-smi --query-gpu=name,compute_cap,memory.total --format=csv,noheader

echo "=== paper-scale run: bff_noheads, 131072 programs ==="
./bin/main --lang bff_noheads --num 131072 \
  --max_epochs 16384 --print_interval 128 \
  --eval_selfrep --stopping_selfrep_count 40000 \
  --disable_output --log gpu_bff_noheads.csv
echo "=== done; CSV tail ==="
tail -12 gpu_bff_noheads.csv
