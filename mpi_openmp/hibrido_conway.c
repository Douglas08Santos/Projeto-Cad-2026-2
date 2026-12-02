/**
 * Compilacao:
 *   mpicc -O3 -fopenmp hibrido_conway.c -o hibrido
 *
 * Exemplo de execucao (2 processos MPI, 4 threads OpenMP por processo):
 *   OMP_NUM_THREADS=4 mpirun -np 2 ./hibrido 2000 100
 */

 #include <stdio.h>
#include <stdlib.h>
#include <mpi.h>
#include <omp.h>

void inicializar_padrao_random(int LINHAS, int COLUNAS,
                               int *tabuleiro, unsigned int seed, double densidade) {
    srand(seed);
    for (int i = 0; i < LINHAS; i++) {
        for (int j = 0; j < COLUNAS; j++) {
            size_t idx = (size_t)i * COLUNAS + j;
            double r = (double)rand() / (double)RAND_MAX;
            tabuleiro[idx] = (r < densidade) ? 1 : 0;
        }
    }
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
                size_t idx = (size_t)lin * COLUNAS + col;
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

static inline int calcular_vizinhos(int COLUNAS, const int *tabuleiro, int linha, int coluna) {
    int vizinhos_vivos = 0;

    for (int l = -1; l <= 1; l++) {
        size_t offset_linha = (size_t)(linha + l) * COLUNAS;
        for (int c = -1; c <= 1; c++) {
            if (l == 0 && c == 0) continue;

            int nova_coluna = coluna + c;
            if (nova_coluna >= 0 && nova_coluna < COLUNAS) {
                vizinhos_vivos += tabuleiro[offset_linha + nova_coluna];
            }
        }
    }
    return vizinhos_vivos;
}

int calcular_vida_local(int linhas_locais, int COLUNAS, const int *atual, int *proximo) {
    int flag = 0;

    #pragma omp parallel for reduction(|:flag) schedule(static)
    for (int i = 1; i <= linhas_locais; i++) {
        size_t offset = (size_t)i * COLUNAS;
        for (int j = 0; j < COLUNAS; j++) {
            size_t idx = offset + j;
            int celula = atual[idx];
            int n_vizinhos = calcular_vizinhos(COLUNAS, atual, i, j);

            int novo_estado;
            if (celula == 1) {
                novo_estado = (n_vizinhos == 2 || n_vizinhos == 3) ? 1 : 0;
            } else {
                novo_estado = (n_vizinhos == 3) ? 1 : 0;
            }

            proximo[idx] = novo_estado;
            if (novo_estado != celula) {
                flag = 1;
            }
        }
    }
    return flag;
}

long long num_vivas_local(int linhas_locais, int COLUNAS, const int *tabuleiro) {
    long long total = 0;

    #pragma omp parallel for reduction(+:total) schedule(static)
    for (int i = 1; i <= linhas_locais; i++) {
        size_t offset = (size_t)i * COLUNAS;
        for (int j = 0; j < COLUNAS; j++) {
            total += tabuleiro[offset + j];
        }
    }
    return total;
}

void trocar_bordas(int linhas_locais, int COLUNAS, int *tabuleiro,
                   int vizinho_cima, int vizinho_baixo, MPI_Datatype MPI_LINHA) {
    MPI_Sendrecv(
        &tabuleiro[(size_t)1 * COLUNAS], 1, MPI_LINHA, vizinho_cima, 0,
        &tabuleiro[(size_t)(linhas_locais + 1) * COLUNAS], 1, MPI_LINHA, vizinho_baixo, 0,
        MPI_COMM_WORLD, MPI_STATUS_IGNORE
    );

    MPI_Sendrecv(
        &tabuleiro[(size_t)linhas_locais * COLUNAS], 1, MPI_LINHA, vizinho_baixo, 1,
        &tabuleiro[0], 1, MPI_LINHA, vizinho_cima, 1,
        MPI_COMM_WORLD, MPI_STATUS_IGNORE
    );
}

int main(int argc, char *argv[]) {
    int provided;
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if (provided < MPI_THREAD_FUNNELED) {
        if (rank == 0) {
            fprintf(stderr, "Erro: implementacao MPI nao suporta MPI_THREAD_FUNNELED.\n");
        }
        MPI_Abort(MPI_COMM_WORLD, EXIT_FAILURE);
    }

    if (argc < 3) {
        if (rank == 0) {
            fprintf(stderr, "Uso: %s [LINHAS] [max_geracoes] [arquivo_entrada.txt]\n", argv[0]);
        }
        MPI_Finalize();
        return EXIT_FAILURE;
    }

    int LINHAS = atoi(argv[1]);
    int COLUNAS = LINHAS;
    int max_geracoes = atoi(argv[2]);

    if (LINHAS < size) {
        if (rank == 0) {
            fprintf(stderr, "Erro: numero de linhas (%d) menor que processos MPI (%d).\n", LINHAS, size);
        }
        MPI_Finalize();
        return EXIT_FAILURE;
    }

    int num_threads = omp_get_max_threads();

    if (rank == 0) {
        if (argc == 4) {
            printf("Modo: leitura de arquivo (%s)\n", argv[3]);
        } else {
            printf("Modo: gerador randomico (Seed: 42 | Densidade: 0.35)\n");
        }
    }

    int base = LINHAS / size;
    int resto = LINHAS % size;
    int linhas_locais = base + (rank < resto ? 1 : 0);

    MPI_Datatype MPI_LINHA;
    MPI_Type_contiguous(COLUNAS, MPI_INT, &MPI_LINHA);
    MPI_Type_commit(&MPI_LINHA);

    size_t celulas_locais_com_halo = (size_t)(linhas_locais + 2) * COLUNAS;
    int *tabuleiro_atual = (int *)calloc(celulas_locais_com_halo, sizeof(int));
    int *tabuleiro_seguinte = (int *)calloc(celulas_locais_com_halo, sizeof(int));

    if (!tabuleiro_atual || !tabuleiro_seguinte) {
        fprintf(stderr, "Rank %d: erro ao alocar memoria local.\n", rank);
        MPI_Abort(MPI_COMM_WORLD, EXIT_FAILURE);
    }

    int *tabuleiro_global = NULL;
    int *sendcounts = NULL;
    int *displs = NULL;
    int erro_leitura = 0;

    if (rank == 0) {
        tabuleiro_global = (int *)calloc((size_t)LINHAS * COLUNAS, sizeof(int));
        sendcounts = (int *)malloc(size * sizeof(int));
        displs = (int *)malloc(size * sizeof(int));

        if (!tabuleiro_global || !sendcounts || !displs) {
            fprintf(stderr, "Rank 0: erro ao alocar memoria global.\n");
            MPI_Abort(MPI_COMM_WORLD, EXIT_FAILURE);
        }

        if (argc == 4) {
            if (!carregar_padrao(argv[3], LINHAS, COLUNAS, tabuleiro_global)) {
                erro_leitura = 1;
            }
        } else {
            inicializar_padrao_random(LINHAS, COLUNAS, tabuleiro_global, 42, 0.35);
        }

        int deslocamento = 0;
        for (int r = 0; r < size; r++) {
            sendcounts[r] = base + (r < resto ? 1 : 0);
            displs[r] = deslocamento;
            deslocamento += sendcounts[r];
        }
    }

    MPI_Bcast(&erro_leitura, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (erro_leitura) {
        free(tabuleiro_atual);
        free(tabuleiro_seguinte);
        if (rank == 0) {
            free(tabuleiro_global);
            free(sendcounts);
            free(displs);
        }
        MPI_Type_free(&MPI_LINHA);
        MPI_Finalize();
        return EXIT_FAILURE;
    }

    MPI_Scatterv(
        tabuleiro_global, sendcounts, displs, MPI_LINHA,
        &tabuleiro_atual[COLUNAS], linhas_locais, MPI_LINHA,
        0, MPI_COMM_WORLD
    );

    if (rank == 0) {
        free(tabuleiro_global);
        free(sendcounts);
        free(displs);
    }

    long long vivas_local_ini = num_vivas_local(linhas_locais, COLUNAS, tabuleiro_atual);
    long long num_vivas_inicio = 0;
    MPI_Reduce(&vivas_local_ini, &num_vivas_inicio, 1, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

    int vizinho_cima = (rank == 0) ? MPI_PROC_NULL : rank - 1;
    int vizinho_baixo = (rank == size - 1) ? MPI_PROC_NULL : rank + 1;

    double tempo_comm_local = 0.0;
    double tempo_comp_local = 0.0;

    MPI_Barrier(MPI_COMM_WORLD);
    double inicio = MPI_Wtime();

    int contador = 0;
    for (int g = 0; g < max_geracoes; g++) {
        double t0 = MPI_Wtime();
        trocar_bordas(linhas_locais, COLUNAS, tabuleiro_atual, vizinho_cima, vizinho_baixo, MPI_LINHA);
        double t1 = MPI_Wtime();

        int flag_local = calcular_vida_local(linhas_locais, COLUNAS, tabuleiro_atual, tabuleiro_seguinte);
        contador++;

        int *temp = tabuleiro_atual;
        tabuleiro_atual = tabuleiro_seguinte;
        tabuleiro_seguinte = temp;
        double t2 = MPI_Wtime();

        int flag_global = 0;
        MPI_Allreduce(&flag_local, &flag_global, 1, MPI_INT, MPI_LOR, MPI_COMM_WORLD);
        double t3 = MPI_Wtime();

        tempo_comm_local += (t1 - t0) + (t3 - t2);
        tempo_comp_local += (t2 - t1);

        if (flag_global == 0) {
            if (rank == 0) {
                printf("\nExecucao parada: o tabuleiro nao mudou na geracao %d\n", contador);
            }
            break;
        }
    }

    MPI_Barrier(MPI_COMM_WORLD);
    double fim = MPI_Wtime();

    long long vivas_local_fim = num_vivas_local(linhas_locais, COLUNAS, tabuleiro_atual);
    long long num_vivas_fim = 0;
    MPI_Reduce(&vivas_local_fim, &num_vivas_fim, 1, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

    double tempo_comm_soma = 0.0, tempo_comp_soma = 0.0;
    MPI_Reduce(&tempo_comm_local, &tempo_comm_soma, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&tempo_comp_local, &tempo_comp_soma, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        if (contador == max_geracoes) {
            printf("Limite de %d geracoes atingido.\n", max_geracoes);
        }
        double tempo_total = fim - inicio;
        double tempo_comm_medio = tempo_comm_soma / size;
        double tempo_comp_medio = tempo_comp_soma / size;
        double pct_comm = (tempo_total > 0.0) ? (tempo_comm_medio / tempo_total) * 100.0 : 0.0;

        size_t bytes_globais = (size_t)LINHAS * COLUNAS * sizeof(int);
        printf("------------------ HIBRIDO (MPI + OpenMP) ------------------\n");
        printf("Processos MPI: %d | Threads OpenMP/proc: %d | Total cores: %d\n",
               size, num_threads, size * num_threads);
        printf("Grade: %dx%d | Geracoes: %d | Memoria/buffer global: %.6f MB (%zu bytes)\n",
               LINHAS, COLUNAS, contador, bytes_globais / (1024.0 * 1024.0), bytes_globais);
        printf("Celulas vivas (Inicial -> Final): %lld -> %lld\n", num_vivas_inicio, num_vivas_fim);
        printf("Tempo total: %.6f segundos\n", tempo_total);
        printf("Tempo computacao (medio): %.6f segundos\n", tempo_comp_medio);
        printf("Tempo comunicacao MPI (medio): %.6f segundos (%.2f%%)\n", tempo_comm_medio, pct_comm);
    }

    free(tabuleiro_atual);
    free(tabuleiro_seguinte);
    MPI_Type_free(&MPI_LINHA);
    MPI_Finalize();
    return 0;
}
