#include <stdio.h>
#include <stdlib.h>
#include <omp.h>

/**
 * No NPAD (particao gpu-4-a100):
 * module load nvhpc
 * nvc -O3 -mp=gpu -gpu=cc80 omp_gpu_conway.c -o omp_gpu_conway
 */

/**
 * Obs: Poderia fica mudando os nomes das funções para o contexto da GPU
 * mas a vantagem de usar os #pragmas é reaproveitar o código sequencial
 */
void inicializar_padrao_random(int LINHAS, int COLUNAS, 
    int *tabuleiro, unsigned int seed, double densidade){
    srand(seed);
    for (int i = 0; i < LINHAS; i++)
    {
        for (int j = 0; j < COLUNAS; j++)
        {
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

#pragma omp declare target
int calcular_vizinhos(int LINHAS, int COLUNAS, int *tabuleiro, int linha, int coluna) {
    int vizinhos_vivos = 0;

    for (int l = -1; l <= 1; l++) {
        for (int c = -1; c <= 1; c++) {
            if (l == 0 && c == 0) continue;

            int nova_linha = linha + l;
            int nova_coluna = coluna + c;

            if (nova_linha >= 0 && nova_linha < LINHAS && 
                nova_coluna >= 0 && nova_coluna < COLUNAS) {
                size_t idx = ((size_t)(nova_linha) * (COLUNAS) + (nova_coluna));
                vizinhos_vivos += tabuleiro[idx];
            }
        }
    }
    return vizinhos_vivos;
}
#pragma omp end declare target

int calcular_vida(int LINHAS, int COLUNAS, int *atual, int *proximo) {
    int flag = 0;

    #pragma omp target teams distribute parallel for collapse(2) \
        is_device_ptr(atual, proximo) reduction(|:flag)
    for (int i = 0; i < LINHAS; i++) {
        for (int j = 0; j < COLUNAS; j++) {
            size_t idx = ((size_t)(i) * (COLUNAS) + (j));
            int celula = atual[idx];
            int n_vizinhos = calcular_vizinhos(LINHAS, COLUNAS, atual, i, j);

            int novo_estado;
            if (celula == 1) {
                proximo[idx] = (n_vizinhos == 2 || n_vizinhos == 3) ? 1 : 0;
            } else {
                proximo[idx] = (n_vizinhos == 3) ? 1 : 0;
            }
            proximo[idx] = novo_estado;
            if (novo_estado != celula) {
                flag = 1;
            }
        }
    }
    return flag;
}

/**
 * @brief Lê coordenadas (linha coluna) de células vivas a partir de um arquivo.
 * Ignora linhas vazias ou iniciadas com '#'.
 */
int carregar_padrao(const char *nome_arquivo, int LINHAS, int COLUNAS, int *tabuleiro) {
    FILE *arquivo = fopen(nome_arquivo, "r");
    if (arquivo == NULL) {
        perror("Erro ao abrir o arquivo de padrao");
        return 0;
    }

    char linha_txt[128];
    int lin, col;
    int num_linha = 0;
    size_t idx = 0;
    while (fgets(linha_txt, sizeof(linha_txt), arquivo) != NULL) {
        num_linha++;
        
        // Ignora comentários (#) e linhas em branco
        if (linha_txt[0] == '#' || linha_txt[0] == '\n' || linha_txt[0] == '\r') {
            continue;
        }

        if (sscanf(linha_txt, "%d %d", &lin, &col) == 2) {
            if (lin >= 0 && lin < LINHAS && col >= 0 && col < COLUNAS) {
                idx = ((size_t)(lin) * (COLUNAS) + (col));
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

long long num_vivas(int LINHAS, int COLUNAS, int *tabuleiro){
    long long total = 0;
    size_t idx = 0;
    for (int i = 0; i < LINHAS; i++)
    {
        for (int j = 0; j < COLUNAS; j++)
        {
            idx = ((size_t)(i) * (COLUNAS) + (j));
            total += tabuleiro[idx];
        }
    }
    return total;
}


int main(int argc, char const *argv[]) {
    // É matriz quadrada, o numero de linhas é o mesmo das colunas.
    // printf("Numero de argumentos: %d\n", argc);
    if (argc < 3) {
        fprintf(stderr, "Uso: %s [LINHAS] [max_geracoes] [arquivo_entrada].txt, # para arquivo como entrada\nou \
            \nUso: %s [LINHAS] [max_geracoes] # para geracao randomica do tabuleiro", argv[0], argv[0]);
        return EXIT_FAILURE;
    }

    if (argc == 4)
    {
        printf("Modo: leitura de arquivo\n");
    }else{
        printf("Modo: gerador randomico\n");
        printf("Seed: 42\n");
        printf("Densidade: 0.35\n");
    }
    

    char *labels[] = {"Executavel:", "Numero de linhas:", "Numero de geracoes:", "Arquivo entrada:"};
    int LINHAS = atoi(argv[1]); // matriz quadrada
    int COLUNAS = atoi(argv[1]);
    int max_geracoes = (argc >= 3) ? atoi(argv[2]) : 20;

    for (int i = 0; i < argc; i++)
    {
        printf("%s %s\n", labels[i], argv[i]);
    }
  
    size_t total_celulas = (size_t) LINHAS * COLUNAS;
    size_t bytes = (size_t)LINHAS * COLUNAS * sizeof(int);

    // calloc: preenche todos os bits/bytes com 0, malloc deixaria lixo
    int *tabuleiro_atual = (int *) calloc(total_celulas, sizeof(int));
    int *tabuleiro_seguinte = (int *) calloc(total_celulas, sizeof(int));
    

    if (!tabuleiro_atual || !tabuleiro_seguinte) {
        fprintf(stderr, "Erro ao alocar memoria na RAM.\n");
        return EXIT_FAILURE;
    }

    if (argc == 4)
    {
        const char *arquivo_entrada = argv[3];
        if (!carregar_padrao(arquivo_entrada, LINHAS, COLUNAS, tabuleiro_atual)) {
            free(tabuleiro_atual);
            free(tabuleiro_seguinte);
            return EXIT_FAILURE; 
        }
    }else{
        inicializar_padrao_random(LINHAS, COLUNAS, tabuleiro_atual, 42, 0.35); // topo de 35% de celulas vivas
    }
    
    imprimir_tabuleiro(LINHAS, COLUNAS, tabuleiro_atual, 0);
    long long num_vivas_inicio = num_vivas(LINHAS, COLUNAS, tabuleiro_atual);

    // Ids da gpu
    int num_gpus = omp_get_num_devices();
    int dev_id = omp_get_default_device();
    int host_id = omp_get_initial_device();
    printf("Dispositivos disponiveis: %d (usando dispositivo %d)\n", num_gpus, dev_id);

    // Marcação desde o inicio, como desde até tentar alocar a memoria da VRAM
    double inicio_total = omp_get_wtime();

    // Alocação dos dois buffers diretamente na VRAM
    int *d_atual = (int *) omp_target_alloc(bytes, dev_id);
    int *d_seguinte = (int *) omp_target_alloc(bytes, dev_id);

    if (!d_atual || !d_seguinte)
    {
        fprintf(stderr, "Erro ao alocar na memória na VRAM\n");
        // Liberar os tabuleiros já alocados
        free(tabuleiro_atual);
        free(tabuleiro_seguinte);
        return EXIT_FAILURE;
    }
    
    // Copia o tabuleiro inicial para a VRAM
    // (..., 0, 0, ...) Deslocamento em bytes no destion e na origem
    omp_target_memcpy(d_atual, tabuleiro_atual, bytes, 0, 0, dev_id, host_id);

    // Marcação do tempo no kernel
    double inicio_kernel = omp_get_wtime();
    int contador = 0;

    for (int i = 0; i < max_geracoes; i++) {
        int flag = calcular_vida(LINHAS, COLUNAS, d_atual, d_seguinte);
        contador++;

        // Troca os ponteiros em O(1)
        int *temp = d_atual;
        d_atual = d_seguinte;
        d_seguinte = temp;

        // imprimir_tabuleiro(LINHAS, COLUNAS, tabuleiro_atual, contador);
        // sleep(1);

        if (flag == 0) {
            printf("\nExecucao parada: o tabuleiro nao mudou na geracao %d\n", contador);
            break;
        }
    }
    double fim_kernel = omp_get_wtime();

    // Copia o resultado final para a CPU
    omp_target_memcpy(tabuleiro_atual, d_atual, bytes, 0, 0, host_id, dev_id);

    // Liberação de memória da VRAM
    omp_target_free(d_atual, dev_id);
    omp_target_free(d_seguinte, dev_id);

    double fim_total = omp_get_wtime();
    long long num_vivas_fim = num_vivas(LINHAS, COLUNAS, tabuleiro_atual);
    
    if (contador == max_geracoes) {
        printf("Limite de %d geracoes atingido.\n", max_geracoes);
    }
    
    //printf("Estado Final\n");
    // imprimir_tabuleiro(LINHAS, COLUNAS, tabuleiro_atual, contador);
    
    printf("----------------------  OPENMP GPU ----------------------\n");
    printf("Grade: %dx%d | Geracoes: %d | Memoria/buffer: %.6f MB (%lld bytes)\n", 
        LINHAS, COLUNAS, max_geracoes, bytes / (1024.0 * 1024.0), bytes
    );
    printf("Celulas vivas (Inicial -> Final): %lld -> %lld\n", num_vivas_inicio, num_vivas_fim);
    printf("Tempo somente GPU: %.6f segundos\n", fim_kernel - inicio_kernel);
    printf("Tempo total (com transferência CPU <-> GPU): %.6f segundos\n", fim_total - inicio_total);

    free(tabuleiro_atual);
    free(tabuleiro_seguinte);
    return 0;
}   