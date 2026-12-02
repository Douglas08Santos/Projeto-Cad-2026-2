#include <stdio.h>
#include <stdlib.h>
#include <omp.h>

/**
 * gcc sequencial_conway.c -o sequencial -fopenmp
 * 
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

int calcular_vida(int LINHAS, int COLUNAS, int *atual, int *proximo) {
    int flag = 0;
    
    size_t idx = (size_t) 0;
    for (int i = 0; i < LINHAS; i++) {
        for (int j = 0; j < COLUNAS; j++) {
            idx = ((size_t)(i) * (COLUNAS) + (j));
            int celula = atual[idx];
            int n_vizinhos = calcular_vizinhos(LINHAS, COLUNAS, atual, i, j);

            if (celula == 1) {
                proximo[idx] = (n_vizinhos == 2 || n_vizinhos == 3) ? 1 : 0;
            } else {
                proximo[idx] = (n_vizinhos == 3) ? 1 : 0;
            }
            if (proximo[idx] != atual[idx]) {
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
    
    //imprimir_tabuleiro(LINHAS, COLUNAS, tabuleiro_atual, 0);
    long long num_vivas_inicio = num_vivas(LINHAS, COLUNAS, tabuleiro_atual);
    double inicio = omp_get_wtime();
    int contador = 0;
    for (int i = 0; i < max_geracoes; i++) {
        int flag = calcular_vida(LINHAS, COLUNAS, tabuleiro_atual, tabuleiro_seguinte);
        contador++;

        // Troca os ponteiros em O(1) em vez de usar memcpy com sizeof(ponteiro)
        int *temp = tabuleiro_atual;
        tabuleiro_atual = tabuleiro_seguinte;
        tabuleiro_seguinte = temp;

        //imprimir_tabuleiro(LINHAS, COLUNAS, tabuleiro_atual, contador);
        // sleep(1);

        if (flag == 0) {
            printf("\nExecucao parada: o tabuleiro nao mudou na geracao %d\n", contador);
            break;
        }
    }

    double fim = omp_get_wtime();
    long long num_vivas_fim = num_vivas(LINHAS, COLUNAS, tabuleiro_atual);
    if (contador == max_geracoes) {
        printf("Limite de %d geracoes atingido.\n", max_geracoes);
    }
    //printf("Estado Final\n");
    //imprimir_tabuleiro(LINHAS, COLUNAS, tabuleiro_atual, contador);
    size_t bytes = (size_t)LINHAS * LINHAS * sizeof(int);
    printf("----------------------  SEQUENCIAL ----------------------\n");
    printf("Grade: %dx%d | Geracoes: %d | Memoria/buffer: %.6f MB (%lld bytes)\n", 
        LINHAS, COLUNAS, max_geracoes, bytes / (1024.0 * 1024.0), bytes
    );
    printf("Celulas vivas (Inicial -> Final): %lld -> %lld\n", num_vivas_inicio, num_vivas_fim);
    printf("Tempo total: %.6f segundos\n", fim - inicio);

    free(tabuleiro_atual);
    free(tabuleiro_seguinte);
    return 0;
}   