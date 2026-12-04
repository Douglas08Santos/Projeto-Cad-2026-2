#!/bin/bash

#SBATCH --job-name=conway_omp_gpu
#SBATCH --partition=gpu-4-a100
#SBATCH --gres=gpu:1
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=1
#SBATCH --time=00:10:00
#SBATCH --output=conway_omp_gpu_%j.out
#SBATCH --error=conway_omp_gpu_%j.err

echo "-----------------------------------------------"
echo "CONWAY - OPENMP GPU"
echo "Nó de execução: $(hostname)"
echo "Data: $(date)"
echo "-----------------------------------------------"

# Carrega o NVIDIA HPC SDK
module load compilers/nvidia/nvhpc/24.11

nvc -O3 -mp=gpu -gpu=cc80 gpu_conway.c -o gpu_conway

if [ $? -ne 0 ]; then
    echo "ERRO durante a compilação."
    exit 1
fi
echo "Sucesso na compilação"

# Execução
echo "Iniciando execução"

for n in 2048 4096 8192 16384; do
    echo "+++++++++++++++++++++++++++++++++++++++++++++++"
    echo "Executando com tamanho: $n"
    ./gpu_conway "$n" 1000
    echo "OpenMP GPU ($n x $n) finalizado em: $(date)"
done
echo "+++++++++++++++++++++++++++++++++++++++++++++++"
echo "Execução feita"
echo "Finalizado em: $(date)"
echo "-----------------------------------------------"