/**
 * Jogo da Vida de Conway em CUDA (bordas mortas, seed 42, densidade 0.35).
 * Compilação: nvcc -O3 -arch=sm_80 cuda_conway.cu -o cuda_conway [-DUSE_SHARED]
 * Uso: ./cuda_conway [LINHAS] [max_geracoes] [arquivo_entrada.txt] [--saida estados.bin] [--passo N]
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <cuda_runtime.h>

#define BLOCK_X 32
#define BLOCK_Y 8

#define CUDA_CHECK(call)                                                        \
    do {                                                                        \
        cudaError_t err__ = (call);                                             \
        if (err__ != cudaSuccess) {                                             \
            fprintf(stderr, "Erro CUDA em %s:%d: %s\n", __FILE__, __LINE__,     \
                    cudaGetErrorString(err__));                                 \
            exit(EXIT_FAILURE);                                                 \
        }                                                                       \
    } while (0)

static double agora(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

void inicializar_padrao_random(int LINHAS, int COLUNAS,
    int *tabuleiro, unsigned int seed, double densidade) {
    srand(seed);
    for (int i = 0; i < LINHAS; i++) {
        for (int j = 0; j < COLUNAS; j++) {
            size_t idx = ((size_t)(i) * (COLUNAS) + (j));
            double r = (double) rand() / (double) RAND_MAX;
            tabuleiro[idx] = (r < densidade) ? 1 : 0;
        }
    }
}

void imprimir_tabuleiro(int LINHAS, int COLUNAS, int *tabuleiro, int contador) {
    printf("\nGeracao %d\n", contador);
    for (int i = 0; i < LINHAS; i++) {
        for (int j = 0; j < COLUNAS; j++) {
            size_t idx = ((size_t)(i) * (COLUNAS) + (j));
            printf("%c ", tabuleiro[idx] == 0 ? '.' : 'o');
        }
        printf("\n");
    }
    printf("\n");
}

int carregar_padrao(const char *nome_arquivo, int LINHAS, int COLUNAS, int *tabuleiro) {
    FILE *arquivo = fopen(nome_arquivo, "r");
    if (arquivo == NULL) {
        perror("Erro ao abrir o arquivo de padrao");
        return 0;
    }

    char linha_txt[128];
    int lin, col;
    int num_linha = 0;
    while (fgets(linha_txt, sizeof(linha_txt), arquivo) != NULL) {
        num_linha++;

        if (linha_txt[0] == '#' || linha_txt[0] == '\n' || linha_txt[0] == '\r') {
            continue;
        }

        if (sscanf(linha_txt, "%d %d", &lin, &col) == 2) {
            if (lin >= 0 && lin < LINHAS && col >= 0 && col < COLUNAS) {
                size_t idx = ((size_t)(lin) * (COLUNAS) + (col));
                tabuleiro[idx] = 1;
            } else {
                fprintf(stderr, "Aviso (linha %d): coordenada (%d, %d) fora dos limites (%dx%d).\n",
                        num_linha, lin, col, LINHAS, COLUNAS);
            }
        }
    }

    fclose(arquivo);
    return 1;
}

long long num_vivas(int LINHAS, int COLUNAS, int *tabuleiro) {
    long long total = 0;
    for (int i = 0; i < LINHAS; i++) {
        for (int j = 0; j < COLUNAS; j++) {
            total += tabuleiro[(size_t)(i) * (COLUNAS) + (j)];
        }
    }
    return total;
}

/* Cabeçalho (20 bytes): "CONW" + int32[4] (linhas, colunas, passo, n_frames) */
static void escrever_cabecalho(FILE *f, int linhas, int colunas, int passo, int n_frames) {
    int32_t h[4] = {linhas, colunas, passo, n_frames};
    fseek(f, 0, SEEK_SET);
    fwrite("CONW", 1, 4, f);
    fwrite(h, sizeof(int32_t), 4, f);
    fseek(f, 0, SEEK_END);
}

static void salvar_frame(FILE *f, const int *tab, unsigned char *buf, size_t n) {
    for (size_t k = 0; k < n; k++) buf[k] = (unsigned char) tab[k];
    fwrite(buf, 1, n, f);
}

__device__ __forceinline__ int proximo_estado(int celula, int vizinhos) {
    if (celula == 1) return (vizinhos == 2 || vizinhos == 3) ? 1 : 0;
    return (vizinhos == 3) ? 1 : 0;
}

/* Reduz o flag por bloco via __syncthreads_or para evitar atomics globais */
__global__ void kernel_vida_global(int LINHAS, int COLUNAS,
                                   const int * __restrict__ atual,
                                   int * __restrict__ proximo,
                                   int *flag) {
    int j = blockIdx.x * blockDim.x + threadIdx.x;
    int i = blockIdx.y * blockDim.y + threadIdx.y;
    int mudou = 0;

    if (i < LINHAS && j < COLUNAS) {
        int vizinhos = 0;
        for (int l = -1; l <= 1; l++) {
            for (int c = -1; c <= 1; c++) {
                if (l == 0 && c == 0) continue;
                int ni = i + l;
                int nj = j + c;
                if (ni >= 0 && ni < LINHAS && nj >= 0 && nj < COLUNAS) {
                    vizinhos += atual[(size_t)ni * COLUNAS + nj];
                }
            }
        }
        size_t idx = (size_t)i * COLUNAS + j;
        int celula = atual[idx];
        int novo = proximo_estado(celula, vizinhos);
        proximo[idx] = novo;
        mudou = (novo != celula);
    }

    if (__syncthreads_or(mudou) && threadIdx.x == 0 && threadIdx.y == 0) {
        *flag = 1;
    }
}

/* Tile em memória compartilhada com halo de 1 célula (bordas fora da grade = 0) */
__global__ void kernel_vida_shared(int LINHAS, int COLUNAS,
                                   const int * __restrict__ atual,
                                   int * __restrict__ proximo,
                                   int *flag) {
    __shared__ int tile[BLOCK_Y + 2][BLOCK_X + 2];

    int tx = threadIdx.x, ty = threadIdx.y;
    int j = blockIdx.x * BLOCK_X + tx;
    int i = blockIdx.y * BLOCK_Y + ty;

    for (int y = ty; y < BLOCK_Y + 2; y += BLOCK_Y) {
        for (int x = tx; x < BLOCK_X + 2; x += BLOCK_X) {
            int gi = blockIdx.y * BLOCK_Y + y - 1;
            int gj = blockIdx.x * BLOCK_X + x - 1;
            tile[y][x] = (gi >= 0 && gi < LINHAS && gj >= 0 && gj < COLUNAS)
                         ? atual[(size_t)gi * COLUNAS + gj] : 0;
        }
    }
    __syncthreads();

    int mudou = 0;
    if (i < LINHAS && j < COLUNAS) {
        int y = ty + 1, x = tx + 1;
        int vizinhos = tile[y-1][x-1] + tile[y-1][x] + tile[y-1][x+1]
                     + tile[y  ][x-1]                + tile[y  ][x+1]
                     + tile[y+1][x-1] + tile[y+1][x] + tile[y+1][x+1];
        int celula = tile[y][x];
        int novo = proximo_estado(celula, vizinhos);
        proximo[(size_t)i * COLUNAS + j] = novo;
        mudou = (novo != celula);
    }

    if (__syncthreads_or(mudou) && tx == 0 && ty == 0) {
        *flag = 1;
    }
}

int main(int argc, char const *argv[]) {
    const char *pos[8];
    int npos = 0;
    const char *arq_saida = NULL;
    int passo = 1;
    for (int a = 0; a < argc; a++) {
        if (strcmp(argv[a], "--saida") == 0 && a + 1 < argc) arq_saida = argv[++a];
        else if (strcmp(argv[a], "--passo") == 0 && a + 1 < argc) passo = atoi(argv[++a]);
        else if (npos < 8) pos[npos++] = argv[a];
    }
    if (passo < 1) passo = 1;
    argc = npos;
    argv = pos;

    if (argc < 3) {
        fprintf(stderr, "Uso: %s [LINHAS] [max_geracoes] [arquivo_entrada.txt] [--saida estados.bin] [--passo N]\n",
                argv[0]);
        return EXIT_FAILURE;
    }

    if (argc == 4) {
        printf("Modo: leitura de arquivo (%s)\n", argv[3]);
    } else {
        printf("Modo: gerador randomico (Seed: 42 | Densidade: 0.35)\n");
    }

    int LINHAS = atoi(argv[1]);
    int COLUNAS = LINHAS;
    int max_geracoes = atoi(argv[2]);

    size_t total_celulas = (size_t)LINHAS * COLUNAS;
    size_t bytes = total_celulas * sizeof(int);

    int *tabuleiro_atual = (int *) calloc(total_celulas, sizeof(int));
    if (!tabuleiro_atual) {
        fprintf(stderr, "Erro ao alocar memoria na RAM.\n");
        return EXIT_FAILURE;
    }

    if (argc == 4) {
        if (!carregar_padrao(argv[3], LINHAS, COLUNAS, tabuleiro_atual)) {
            free(tabuleiro_atual);
            return EXIT_FAILURE;
        }
    } else {
        inicializar_padrao_random(LINHAS, COLUNAS, tabuleiro_atual, 42, 0.35);
    }

    if (LINHAS <= 64) imprimir_tabuleiro(LINHAS, COLUNAS, tabuleiro_atual, 0);
    long long num_vivas_inicio = num_vivas(LINHAS, COLUNAS, tabuleiro_atual);

    int num_gpus = 0;
    CUDA_CHECK(cudaGetDeviceCount(&num_gpus));
    int dev_id = 0;
    CUDA_CHECK(cudaSetDevice(dev_id));
    cudaDeviceProp prop;
    CUDA_CHECK(cudaGetDeviceProperties(&prop, dev_id));
    printf("Dispositivos disponiveis: %d (usando dispositivo %d: %s)\n", num_gpus, dev_id, prop.name);

    /* Aquece o contexto CUDA antes de iniciar a medição */
    CUDA_CHECK(cudaFree(0));

    double inicio_total = agora();

    int *d_atual, *d_seguinte, *d_flag;
    CUDA_CHECK(cudaMalloc((void **)&d_atual, bytes));
    CUDA_CHECK(cudaMalloc((void **)&d_seguinte, bytes));
    CUDA_CHECK(cudaMalloc((void **)&d_flag, sizeof(int)));

    CUDA_CHECK(cudaMemcpy(d_atual, tabuleiro_atual, bytes, cudaMemcpyHostToDevice));

    FILE *fsaida = NULL;
    unsigned char *buf_frame = NULL;
    int frames_salvos = 0;
    if (arq_saida) {
        fsaida = fopen(arq_saida, "wb");
        buf_frame = (unsigned char *) malloc(total_celulas);
        if (!fsaida || !buf_frame) {
            fprintf(stderr, "Erro ao abrir '%s' para gravar os estados.\n", arq_saida);
            return EXIT_FAILURE;
        }
        escrever_cabecalho(fsaida, LINHAS, COLUNAS, passo, 0);
        salvar_frame(fsaida, tabuleiro_atual, buf_frame, total_celulas);
        frames_salvos = 1;
        printf("Salvando estados em '%s' (passo %d). Atencao: o tempo total inclui a gravacao.\n",
               arq_saida, passo);
    }

    dim3 bloco(BLOCK_X, BLOCK_Y);
    dim3 grade((COLUNAS + BLOCK_X - 1) / BLOCK_X, (LINHAS + BLOCK_Y - 1) / BLOCK_Y);

    cudaEvent_t ev_ini, ev_fim;
    CUDA_CHECK(cudaEventCreate(&ev_ini));
    CUDA_CHECK(cudaEventCreate(&ev_fim));

    float ms_kernel_total = 0.0f;
    int contador = 0;

    for (int g = 0; g < max_geracoes; g++) {
        CUDA_CHECK(cudaMemset(d_flag, 0, sizeof(int)));

        CUDA_CHECK(cudaEventRecord(ev_ini));
#ifdef USE_SHARED
        kernel_vida_shared<<<grade, bloco>>>(LINHAS, COLUNAS, d_atual, d_seguinte, d_flag);
#else
        kernel_vida_global<<<grade, bloco>>>(LINHAS, COLUNAS, d_atual, d_seguinte, d_flag);
#endif
        CUDA_CHECK(cudaGetLastError());
        CUDA_CHECK(cudaEventRecord(ev_fim));
        CUDA_CHECK(cudaEventSynchronize(ev_fim));

        float ms = 0.0f;
        CUDA_CHECK(cudaEventElapsedTime(&ms, ev_ini, ev_fim));
        ms_kernel_total += ms;
        contador++;

        int *temp = d_atual;
        d_atual = d_seguinte;
        d_seguinte = temp;

        if (fsaida && contador % passo == 0) {
            CUDA_CHECK(cudaMemcpy(tabuleiro_atual, d_atual, bytes, cudaMemcpyDeviceToHost));
            salvar_frame(fsaida, tabuleiro_atual, buf_frame, total_celulas);
            frames_salvos++;
        }

        int flag = 0;
        CUDA_CHECK(cudaMemcpy(&flag, d_flag, sizeof(int), cudaMemcpyDeviceToHost));
        if (flag == 0) {
            printf("\nExecucao parada: o tabuleiro nao mudou na geracao %d\n", contador);
            break;
        }
    }

    if (fsaida) {
        escrever_cabecalho(fsaida, LINHAS, COLUNAS, passo, frames_salvos);
        fclose(fsaida);
        free(buf_frame);
        printf("Estados salvos: %d frames em '%s' (%.2f MB)\n", frames_salvos, arq_saida,
               (double) frames_salvos * total_celulas / (1024.0 * 1024.0));
    }

    CUDA_CHECK(cudaMemcpy(tabuleiro_atual, d_atual, bytes, cudaMemcpyDeviceToHost));

    CUDA_CHECK(cudaFree(d_atual));
    CUDA_CHECK(cudaFree(d_seguinte));
    CUDA_CHECK(cudaFree(d_flag));
    CUDA_CHECK(cudaEventDestroy(ev_ini));
    CUDA_CHECK(cudaEventDestroy(ev_fim));

    double fim_total = agora();
    long long num_vivas_fim = num_vivas(LINHAS, COLUNAS, tabuleiro_atual);

    if (contador == max_geracoes) {
        printf("Limite de %d geracoes atingido.\n", max_geracoes);
    }

    if (LINHAS <= 64) imprimir_tabuleiro(LINHAS, COLUNAS, tabuleiro_atual, contador);

    /* Formato esperado pelo extrair_csv.py; altera o banner quando --saida é usado */
#ifdef USE_SHARED
    const char *variante = "memoria compartilhada";
#else
    const char *variante = "memoria global";
#endif
    if (arq_saida) {
        printf("---------------------- CUDA GPU (%s, com gravacao de estados) ----------------------\n", variante);
    } else {
        printf("---------------------- CUDA GPU (%s) ----------------------\n", variante);
    }
    printf("Grade: %dx%d | Geracoes: %d | Memoria/buffer: %.6f MB (%zu bytes)\n",
           LINHAS, COLUNAS, contador, bytes / (1024.0 * 1024.0), bytes);
    printf("Celulas vivas (Inicial -> Final): %lld -> %lld\n", num_vivas_inicio, num_vivas_fim);
    printf("Bloco: %dx%d threads | Grid: %dx%d blocos | GPU: %s\n",
           BLOCK_X, BLOCK_Y, grade.x, grade.y, prop.name);
    printf("Tempo somente GPU: %.6f segundos\n", ms_kernel_total / 1000.0);
    printf("Tempo total (com transferência CPU <-> GPU): %.6f segundos\n", fim_total - inicio_total);

    free(tabuleiro_atual);
    return 0;
}