# Jogo da Vida de Conway — Implementação e Análise de Desempenho BSP

Implementação e análise comparativa de desempenho do **Jogo da Vida de Conway** (*Conway's Game of Life*) sob o paradigma **BSP (*Bulk Synchronous Parallel*)**, explorando diferentes modelos de programação paralela em arquiteturas de CPU multi-nó e GPU.

Grupo:

* Douglas Alexandre dos Santos [Github: Douglas08Santos](https://github.com/Douglas08Santos)
* Gabriel Soares de Vasconcelos Lira [Github: Gsdvl](https://github.com/Gsdvl)
* Thaise Miriele Silva Nogueira [Github: nogueirathai](https://github.com/nogueirathai)

Projeto desenvolvido para a disciplina de **Computação de Alto Desempenho (CAD)** e executado no supercomputador **NPAD/UFRN** utilizando os nós `amd-512` e `gpu-4-a100`.

---

## Visão Geral e Modelo BSP

O Jogo da Vida é um autômato celular bidimensional e um exemplo canônico de computação baseada em *stencil* de 9 pontos (vizinhança de Moore). Cada célula da grade altera seu estado (`0` = morta, `1` = viva) de forma síncrona a cada geração de acordo com seus 8 vizinhos imediatos:

* **Subpopulação:** Célula viva com `< 2` vizinhos vivos $\rightarrow$ **morre** (`0`).
* **Sobrevivência:** Célula viva com `2` ou `3` vizinhos vivos $\rightarrow$ **vive** (`1`).
* **Superpopulação:** Célula viva com `> 3` vizinhos vivos $\rightarrow$ **morre** (`0`).
* **Reprodução:** Célula morta com exatamente `3` vizinhos vivos $\rightarrow$ **nasce** (`1`).

### Mapeamento para o Modelo BSP
Cada geração corresponde a um **superpasso BSP** composto por três fases distintas:
1. **Computação Local:** Avaliação independente de cada célula usando *double buffering* (`atual` $\rightarrow$ `proximo`), eliminando condições de corrida (*race conditions*).
2. **Comunicação:** Na versão distribuída (MPI), troca das linhas de fronteira (*ghost cells / halo*) entre processos vizinhos via `MPI_Sendrecv`.
3. **Barreira de Sincronização:** Sincronização global ao término da geração e redução lógica (`flag`) para detectar estabilização do tabuleiro (`MPI_Allreduce` / `reduction(|:flag)` / `__syncthreads_or`).

---

## Estrutura do Projeto

| Arquivo | Modelo Paralelo | Principais Características Técnicas | Feito por |
| :--- | :--- | :--- | :--- | 
| `sequencial_conway.c` | **Sequencial (Baseline)** | Alocação contígua 1D (`calloc`), *pointer swap* em $O(1)$, leitura de arquivo ou gerador determinístico. |  Douglas Santos |
| `hibrido_conway.c` | **MPI + OpenMP (CPU)** | Decomposição 1D por blocos de linhas, tipo derivado `MPI_LINHA`, troca de *halo* com `MPI_Sendrecv` e paralelismo intra-nó com OpenMP. | Thaise  Nogueira |
| `gpu_conway.c` | **OpenMP Offloading (GPU)** | Diretivas `#pragma omp target teams distribute parallel for collapse(2)` com persistência na VRAM via `omp_target_alloc`. | Douglas Santos |
| `cuda_conway.cu` | **CUDA (GPU)** | Blocos 2D `32x8` (acesso coalescido), redução por bloco via `__syncthreads_or`, exportação binária opcional e versão com **Shared Memory (*tiling*)** (`-DUSE_SHARED`). | Gabriel Soares |

---

## Compilação e Execução

Todas as implementações compartilham a mesma interface de linha de comando e parâmetros padrão (`seed = 42`, `densidade = 0.35`, condições de contorno fixas com bordas mortas) para garantir **reprodutibilidade** e validação cruzada pelo total final de células vivas.

### 1. Versão Sequencial (Baseline)
```bash
gcc -O3 -fopenmp sequencial_conway.c -o sequencial

# Execução com gerador randômico (Grade 4096x4096, 500 gerações):
./sequencial 4096 500

# Execução com arquivo de coordenadas (ex: grade 20x20, 30 gerações):
./sequencial 20 30 padroes/pulsar.txt
```

### 2. Versão Híbrida: MPI + OpenMP (CPU)
```bash
mpicc -O3 -fopenmp hibrido_conway.c -o hibrido

# Execução com 4 processos MPI e 16 threads OpenMP por processo:
OMP_NUM_THREADS=16 mpirun -np 4 ./hibrido 4096 500
```

### 3. Versão OpenMP Offloading (GPU)
Requer compilador com suporte a offloading para GPU NVIDIA (ex.: NVIDIA HPC SDK `nvc`):
```bash
module load nvhpc
nvc -O3 -mp=gpu -gpu=cc80 gpu_conway.c -o omp_gpu

./omp_gpu 4096 500
```

### 4. Versão CUDA (Memória Global e Shared Memory)
```bash
# Variante 1: Memória Global
nvcc -O3 -arch=sm_80 cuda_conway.cu -o cuda_global

# Variante 2: Memória Compartilhada (Tiling com halo 10x34)
nvcc -O3 -arch=sm_80 -DUSE_SHARED cuda_conway.cu -o cuda_shared

# Execução padrão:
./cuda_shared 4096 500

# Execução opcional salvando frames binários para visualização:
./cuda_shared 256 200 --saida estados.bin --passo 1
```

---

## Formato dos Arquivos de Entrada

Para testes funcionais e visualização em grades menores (ex.: `20x20`), os códigos aceitam arquivos `.txt` contendo pares de coordenadas `linha coluna` das células inicialmente vivas. Linhas em branco e comentários iniciados com `#` são ignorados:

```text
# Exemplo: Glider (Planador)
1 2
2 3
3 1
3 2
3 3
```

---

## Submissão no Cluster NPAD (SLURM)

### Partição CPU (`amd-512`) — Exemplo MPI + OpenMP
```bash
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
echo "----------------------------------------------
```

### Partição GPU (`gpu-4-a100`) — Exemplo CUDA / OpenMP GPU
```bash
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

...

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

...

echo "+++++++++++++++++++++++++++++++++++++++++++++++"
ls -lh "$SAIDA"
echo "Execução feita"
echo "Finalizado em: $(date)"
echo "-----------------------------------------------"
```

---

## Metodologia de Avaliação

* **Tamanhos de Grade (`N x N`):** `2048x2048` (16 MB/buffer), `4096x4096` (64 MB/buffer) e `8192x8192` (256 MB/buffer), executados por `500` gerações.
* **Validação de Corretude:** Todas as versões reportam a contagem exata de células vivas no início e no fim da simulação (`Celulas vivas (Inicial -> Final)`), garantindo equivalência matemática estrita em relação ao *baseline* sequencial.
* **Métricas Coletadas:**
  * Tempo total de execução (incluindo comunicação/transferência);
  * Tempo puro de computação (kernels GPU ou laço local MPI);
  * Overhead de comunicação (`MPI_Sendrecv` + `MPI_Allreduce`) e transferência (`Host <-> Device`);
  * *Speedup* ($S = T_{\text{seq}} / T_{\text{par}}$) e Eficiência Paralela ($E = S / P$).