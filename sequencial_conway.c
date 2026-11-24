#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// #define LINHAS 20
// #define COLUNAS 20

void imprimir_tabuleiro(int LINHAS, int COLUNAS, int tabuleiro[LINHAS][COLUNAS], int contador) {
    printf("\nGeracao %d\n", contador);
    for (int i = 0; i < LINHAS; i++) {
        for (int j = 0; j < COLUNAS; j++) {
            printf("%c ", tabuleiro[i][j] == 0 ? '.' : 'o');
        }
        printf("\n");
    }
    printf("\n");
}

int calcular_vizinhos(int LINHAS, int COLUNAS, int tabuleiro[LINHAS][COLUNAS], int linha, int coluna) {
    int vizinhos_vivos = 0;

    for (int l = -1; l <= 1; l++) {
        for (int c = -1; c <= 1; c++) {
            if (l == 0 && c == 0) continue;

            int nova_linha = linha + l;
            int nova_coluna = coluna + c;

            if (nova_linha >= 0 && nova_linha < LINHAS && 
                nova_coluna >= 0 && nova_coluna < COLUNAS) {
                vizinhos_vivos += tabuleiro[nova_linha][nova_coluna];
            }
        }
    }
    return vizinhos_vivos;
}

int calcular_vida(int LINHAS, int COLUNAS, int atual[LINHAS][COLUNAS], int proximo[LINHAS][COLUNAS]) {
    int flag = 0;
    
    for (int i = 0; i < LINHAS; i++) {
        for (int j = 0; j < COLUNAS; j++) {
            int celula = atual[i][j];
            int n_vizinhos = calcular_vizinhos(LINHAS, COLUNAS, atual, i, j);

            if (celula == 1) {
                proximo[i][j] = (n_vizinhos == 2 || n_vizinhos == 3) ? 1 : 0;
            } else {
                proximo[i][j] = (n_vizinhos == 3) ? 1 : 0;
            }
            if (proximo[i][j] != atual[i][j]) {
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
int carregar_padrao(const char *nome_arquivo, int LINHAS, int COLUNAS, int tabuleiro[LINHAS][COLUNAS]) {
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
        
        // Ignora comentários (#) e linhas em branco
        if (linha_txt[0] == '#' || linha_txt[0] == '\n' || linha_txt[0] == '\r') {
            continue;
        }

        if (sscanf(linha_txt, "%d %d", &lin, &col) == 2) {
            if (lin >= 0 && lin < LINHAS && col >= 0 && col < COLUNAS) {
                tabuleiro[lin][col] = 1;
            } else {
                fprintf(stderr, "Aviso (linha %d): coordenada (%d, %d) fora dos limites (%dx%d).\n", 
                        num_linha, lin, col, LINHAS, COLUNAS);
            }
        }
    }

    fclose(arquivo);
    return 1;
}


int main(int argc, char const *argv[]) {
    // É matriz quadrada, o numero de linhas é o mesmo das colunas.
    if (argc < 5) {
        fprintf(stderr, "Uso: %s <arquivo_padrao.txt> [LINHAS] [max_geracoes]\n", argv[0]);
        return EXIT_FAILURE;
    }

    char *labels[] = {"arquivo entrada", "número de linhas:", "número de gerações"};
    const char *arquivo_entrada = argv[1];
    int LINHAS = atoi(argv[2]);
    int COLUNAS = atoi(argv[2]);
    int max_geracoes = (argc >= 5) ? atoi(argv[4]) : 20;

   
    for (int i = 0; i < argc; i++)
    {
        printf("%s - %s\n", labels[i], argv[i]);
    }
  
    int tabuleiro_atual[LINHAS][COLUNAS];
    int tabuleiro_seguinte[LINHAS][COLUNAS];

    for (int i = 0; i < LINHAS; i++) {
        for (int j = 0; j < COLUNAS; j++) {
            tabuleiro_atual[i][j] = 0;
            tabuleiro_seguinte[i][j] = 0;
        }
    }

    if (!carregar_padrao(arquivo_entrada, LINHAS, COLUNAS, tabuleiro_atual)) {
        return EXIT_FAILURE;
    }

    imprimir_tabuleiro(LINHAS, COLUNAS, tabuleiro_atual, 0);

    int contador = 0;
    for (int i = 0; i < max_geracoes; i++) {
        int flag = calcular_vida(LINHAS, COLUNAS, tabuleiro_atual, tabuleiro_seguinte);
        contador++;

        memcpy(tabuleiro_atual, tabuleiro_seguinte, sizeof(tabuleiro_atual));

        imprimir_tabuleiro(LINHAS, COLUNAS, tabuleiro_atual, contador);
        sleep(1);

        if (flag == 0) {
            printf("\nExecucao parada: o tabuleiro nao mudou na geracao %d\n", contador);
            break;
        }
    }

    if (contador == max_geracoes) {
        printf("Limite de %d geracoes atingido.\n", max_geracoes);
    }

    return 0;
}