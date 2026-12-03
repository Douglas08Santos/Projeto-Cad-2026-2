#!/bin/bash

#SBATCH --job-name=conway_cuda
#SBATCH --partition=gpu-4-a100
#SBATCH --gres=gpu:1
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=1
#SBATCH --time=00:15:00
#SBATCH --output=conway_cuda_%j.out
#SBATCH --error=conway_cuda_%j.err

# Parâmetros da etapa 2 (ex.: sbatch --export=ALL,N_VIDEO=512,GER_VIDEO=2880,PASSO_VIDEO=2 cuda.sh)
N_VIDEO=${N_VIDEO:-256}
GER_VIDEO=${GER_VIDEO:-1440}
PASSO_VIDEO=${PASSO_VIDEO:-1}
PADRAO=${PADRAO:-}

echo "-----------------------------------------------"
echo "CONWAY - CUDA"
echo "Nó de execução: $(hostname)"
echo "Data: $(date)"
echo "-----------------------------------------------"

# Limpa módulos herdados do shell para evitar conflito com o Lmod/nvhpc
module purge

for m in compilers/nvidia/nvhpc nvhpc; do
    if module load "$m" 2>/dev/null; then
        echo "Módulo carregado: $m"
        break
    fi
    echo "AVISO: 'module load $m' falhou."
done

if ! command -v nvcc >/dev/null 2>&1 && ! command -v nvc++ >/dev/null 2>&1; then
    echo "Diagnóstico (nenhum compilador NVIDIA no PATH):"
    module -r spider '.*nvhpc.*' 2>&1 | head -60
    echo "--- módulos carregados:"
    module list 2>&1
fi

command -v nvcc >/dev/null 2>&1 || module load cuda

echo "Diretório: $(pwd)"
echo "Arquivos: $(ls)"
echo "nvcc: $(command -v nvcc || echo 'não encontrado')"
echo "nvc++: $(command -v nvc++ || echo 'não encontrado')"

# Compila para compute capability 8.0 (A100) usando nvcc ou nvc++ -cuda
compilar() {
    local bin=$1; shift
    if command -v nvcc >/dev/null 2>&1; then
        echo "Compilando $bin com nvcc ($(nvcc --version | tail -n 1))"
        nvcc -O3 -arch=sm_80 "$@" cuda_conway.cu -o "$bin" 2>&1 && return 0
        echo "nvcc falhou para $bin."
    fi
    if command -v nvc++ >/dev/null 2>&1; then
        echo "Compilando $bin com nvc++ -cuda"
        nvc++ -O3 -cuda -gpu=cc80 "$@" cuda_conway.cu -o "$bin" 2>&1 && return 0
        echo "nvc++ falhou para $bin."
    fi
    return 1
}

compilar cuda_conway || { echo "ERRO durante a compilação (versão global)."; exit 1; }
compilar cuda_conway_sh -DUSE_SHARED || { echo "ERRO durante a compilação (versão shared)."; exit 1; }
echo "Sucesso na compilação"

# Etapa 1: benchmarks sem gravar estados
echo "Iniciando execuções experimentais..."

for n in 2048 4096 8192; do
    echo "==============================================="
    echo "GRADE: ${n}x${n} (500 geracoes)"
    echo "==============================================="

    echo "+++++++++++++++++++++++++++++++++++++++++++++++"
    echo "Executando: Grade=${n}x${n} | CUDA memória global"
    ./cuda_conway "$n" 500
    echo "Finalizado em: $(date)"

    echo "+++++++++++++++++++++++++++++++++++++++++++++++"
    echo "Executando: Grade=${n}x${n} | CUDA memória compartilhada"
    ./cuda_conway_sh "$n" 500
    echo "Finalizado em: $(date)"
done

# Etapa 2: geração de estados para o vídeo (separada do benchmark)
SAIDA="estados_${N_VIDEO}x${N_VIDEO}_g${GER_VIDEO}_p${PASSO_VIDEO}.bin"

echo "==============================================="
echo "ESTADOS PARA VIDEO: ${N_VIDEO}x${N_VIDEO} | ${GER_VIDEO} geracoes | passo ${PASSO_VIDEO} | padrao: ${PADRAO:-randomico}"
echo "Arquivo: ${SAIDA}"
echo "==============================================="

if [ -n "$PADRAO" ]; then
    ./cuda_conway "$N_VIDEO" "$GER_VIDEO" "$PADRAO" --saida "$SAIDA" --passo "$PASSO_VIDEO"
else
    ./cuda_conway "$N_VIDEO" "$GER_VIDEO" --saida "$SAIDA" --passo "$PASSO_VIDEO"
fi

echo "+++++++++++++++++++++++++++++++++++++++++++++++"
ls -lh "$SAIDA"
echo "Execução feita"
echo "Finalizado em: $(date)"
echo "-----------------------------------------------"