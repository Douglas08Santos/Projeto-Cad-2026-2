#!/bin/bash

#SBATCH --job-name=conway_hibrido
#SBATCH --partition=amd-512
#SBATCH --nodes=1
#SBATCH --ntasks=32
#SBATCH --cpus-per-task=1
#SBATCH --time=01:00:00
#SBATCH --output=conway_hibrido_%j.out
#SBATCH --error=conway_hibrido_%j.err

module load compilers/gnu/14.2.0 libraries/openmpi/5.0.10-gnu14-ucxmt

echo "-----------------------------------------------"
echo "CONWAY - HIBRIDO (MPI + OpenMP - Memoria Compartilhada)"
echo "No de execucao: $(hostname)"
echo "Data: $(date)"
echo "-----------------------------------------------"

mpicc -O3 -fopenmp hibrido_conway.c -o hibrido_conway

if [ $? -ne 0 ]; then
    echo "ERRO durante a compilacao."
    exit 1
fi

echo "Sucesso na compilacao"
echo "Iniciando execucoes experimentais..."

CONFIGS=(
    "1:4"  "2:2"  "4:1"
    "1:8"  "2:4"  "4:2"  "8:1"
    "1:16" "2:8"  "4:4"  "8:2"  "16:1"
    "1:32" "2:16" "4:8"  "8:4"  "16:2" "32:1"
)

for n in 2048 4096 8192; do
    echo "==============================================="
    echo "GRADE: ${n}x${n} (500 geracoes)"
    echo "==============================================="

    for cfg in "${CONFIGS[@]}"; do
        NP="${cfg%%:*}"
        THREADS="${cfg##*:}"

        echo "+++++++++++++++++++++++++++++++++++++++++++++++"
        echo "Executando: Grade=${n}x${n} | MPI=${NP} | OpenMP=${THREADS} (Total=$((NP * THREADS)) cores)"

        export OMP_NUM_THREADS=$THREADS
        export OMP_PROC_BIND=close
        export OMP_PLACES=cores

        mpirun -np "$NP" --map-by "ppr:${NP}:node:PE=${THREADS}" --bind-to core ./hibrido_conway "$n" 500

        echo "Finalizado em: $(date)"
    done
done

echo "==============================================="
echo "Todas as execucoes concluidas em: $(date)"
echo "-----------------------------------------------"