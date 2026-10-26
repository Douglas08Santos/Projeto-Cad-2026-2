#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h> // adicionar o sleeps só para visualização

#define LINHAS 20
#define COLUNAS 20

void imprimir_tabuleiro(int tabuleiro[LINHAS][COLUNAS], int contador){
    printf("\nGeracao %d\n", contador);

    for (int i = 0; i < LINHAS; i++)
    {
        for (int j = 0; j < COLUNAS; j++)
        {
            if (tabuleiro[i][j] == 0)
            {
                printf(". ");
            }else
            {
                printf("o ");
            }
        }
        printf("\n");
        
    }
    printf("\n");
    
}
/**
 * @brief Cada célula pode estar viva (1) ou morta (0)
 * 
 *  É considerado as oito células vizinhas.
 *          . . .
 *          . + .
 *          . . . 
 *  - Célula morta com exatamente 3 vizinhos vivos = Vive
 *  - Célula viva com menos de 2 vizinhos vivos = Morre (isolada)
 *  - Célula viva com mais de 3 vizinhos vivos = Morre (muita gente)
 *  - Célula viva com dois ou três vizinhos vivos = Vive
 * @param tabuleiro 
 * @param linha 
 * @param coluna 
 * @return int 
 */
int calcular_vizinhos(int tabuleiro[LINHAS][COLUNAS], int linha, int coluna){
    int vizinhos_vivos = 0;

    // linhas de cima até embaixo (-1,) a (1,)
    for (int l = -1; l <= 1; l++)
    {
        // colunas da esquerda até a direita (,-1) a (, 1)
        for (int c = -1; c <= 1; c++)
        {
            // Não é contado a propria celula (0, 0)
            if (l == 0 && c == 0)
            {
                continue;
            }

            int nova_linha = linha + l;
            int nova_coluna = coluna + c;

            // Verificar se a nova_linha e nova_coluna está dentro do tabuleiro
            if (nova_linha >= 0 && nova_linha < LINHAS && 
                nova_coluna >= 0 && nova_coluna < COLUNAS)
            {
                // como os vivos valem 1, é só somar o que aparecer
                vizinhos_vivos += tabuleiro[nova_linha][nova_coluna];
            }
                        
        }
        
    }

    return vizinhos_vivos;
    
}

int calcular_vida(int atual[LINHAS][COLUNAS], int proximo[LINHAS][COLUNAS]){
    
    // flag para sinalizar mudança entre os tabuleiros
    int flag = 0;
    
    for (int i = 0; i < LINHAS; i++)
    {
        for (int j = 0; j < COLUNAS; j++)
        {
            int celula = atual[i][j];
            int n_vizinhos = calcular_vizinhos(atual, i, j);

            /**
             *  - Célula morta com exatamente 3 vizinhos vivos = Vive
             *  - Célula viva com menos de 2 vizinhos vivos = Morre (isolada)
             *  - Célula viva com mais de 3 vizinhos vivos = Morre (muita gente)
             *  - Célula viva com dois ou três vizinhos vivos = Vive
             */

            // Se está viva
            if (celula == 1)
            {
                // Célula viva com menos de 2 vizinhos vivos = Morre
                // Célula viva com mais de 3 vizinhos vivos = Morre
                if (n_vizinhos < 2 || n_vizinhos > 3)
                {
                    proximo[i][j] = 0;
                }

                if (n_vizinhos == 3 || n_vizinhos == 2)
                {
                    proximo[i][j] = 1;
                }                
            } else // Se está morta; celula == 0
            {
                if (n_vizinhos == 3)
                {
                    // Célula morta com exatamente 3 vizinhos vivos = Vive
                    proximo[i][j] = 1;
                }else{

                    proximo[i][j] = 0;
                }
                
            }
            
            if (proximo[i][j] != atual[i][j])
            {
                flag = 1;
            }
        
        }
        
    }

    return flag;
    
}
int main(int argc, char const *argv[])
{
    int max_geracoes = 20;

    /* Dois tabuleiros, uma para o estado atual das celulas e outro para a geração.*/
    int tabuleiro_atual[LINHAS][COLUNAS] = {0};
    int tabuleiro_seguinte[LINHAS][COLUNAS] = {0};

    /*Padrão inicial; colocar @todo: colocar inserção de arquivo??*/
    int i = 1;
    // Padrao inicial: planador (glider)
    // tabuleiro_atual[i][i + 1] = 1;
    // tabuleiro_atual[i + 1][i + 2] = 1;
    // tabuleiro_atual[i + 2][i] = 1;
    // tabuleiro_atual[i + 2][i + 1] = 1;
    // tabuleiro_atual[i + 2][i + 2] = 1;

    // Padrão whatsapp
    tabuleiro_atual[3][5] = 1;
    tabuleiro_atual[3][6] = 1;
    tabuleiro_atual[3][7] = 1;
    tabuleiro_atual[3][11] = 1;
    tabuleiro_atual[3][12] = 1;
    tabuleiro_atual[3][13] = 1;

    tabuleiro_atual[5][3] = 1;
    tabuleiro_atual[5][8] = 1;
    tabuleiro_atual[5][10] = 1;
    tabuleiro_atual[5][15] = 1;

    tabuleiro_atual[6][3] = 1;
    tabuleiro_atual[6][8] = 1;
    tabuleiro_atual[6][10] = 1;
    tabuleiro_atual[6][15] = 1;

    tabuleiro_atual[7][3] = 1;
    tabuleiro_atual[7][8] = 1;
    tabuleiro_atual[7][10] = 1;
    tabuleiro_atual[7][15] = 1;

    tabuleiro_atual[8][5] = 1;
    tabuleiro_atual[8][6] = 1;
    tabuleiro_atual[8][7] = 1;
    tabuleiro_atual[8][11] = 1;
    tabuleiro_atual[8][12] = 1;
    tabuleiro_atual[8][13] = 1;

    tabuleiro_atual[10][5] = 1;
    tabuleiro_atual[10][6] = 1;
    tabuleiro_atual[10][7] = 1;
    tabuleiro_atual[10][11] = 1;
    tabuleiro_atual[10][12] = 1;
    tabuleiro_atual[10][13] = 1;

    tabuleiro_atual[11][3] = 1;
    tabuleiro_atual[11][8] = 1;
    tabuleiro_atual[11][10] = 1;
    tabuleiro_atual[11][15] = 1;

    tabuleiro_atual[12][3] = 1;
    tabuleiro_atual[12][8] = 1;
    tabuleiro_atual[12][10] = 1;
    tabuleiro_atual[12][15] = 1;

    tabuleiro_atual[13][3] = 1;
    tabuleiro_atual[13][8] = 1;
    tabuleiro_atual[13][10] = 1;
    tabuleiro_atual[13][15] = 1;

    tabuleiro_atual[15][5] = 1;
    tabuleiro_atual[15][6] = 1;
    tabuleiro_atual[15][7] = 1;
    tabuleiro_atual[15][11] = 1;
    tabuleiro_atual[15][12] = 1;
    tabuleiro_atual[15][13] = 1;


    imprimir_tabuleiro(tabuleiro_atual, 0);

    int contador = 0;

    for (int i = 0; i < max_geracoes; i++)
    {
       int flag = calcular_vida(tabuleiro_atual, tabuleiro_seguinte);
       contador++;

        /* Copia o resultado para o tabuleiro atual. */
        memcpy(tabuleiro_atual, tabuleiro_seguinte, sizeof(tabuleiro_atual));

        imprimir_tabuleiro(tabuleiro_atual, contador);
        sleep(1);

        if (flag == 0)
        {
            printf("\nExecução parada: o tabuleiro não mudou na geracao %d\n", contador);
            break;
        }

        
        
    }

    if (contador == max_geracoes)
    {
        printf("Limite de %d geracoes atingindo.\n", max_geracoes);
    }

    return 0;
}
