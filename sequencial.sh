#!/bin/bash

# Para executar: sbatch <nome_arquivo>.sh
    # Gera um JOB ID
# Para verificar a saída: cat <nome definido em '--output' com o final JOB ID>.out

# Mesmo sendo 'comentário' a diretiva SBATCH é interpretada pelo SLURM

# Defição do nome do job na fila
#SBATCH --job-name=conway_sequencial

#Definição da partição para qual o job é enviado
#SBATCH --partition=amd-512

# Quando não é definido o número de nós a ser utilizado, 
    # o supercomputador executará o job em apenas um nó e em um núcleo desse nó. 
# Solicita a quantidade de nós
#SBATCH --nodes=1

# Solicita a quantidade tarefa/processo
#SBATCH --ntasks=1

# Reserva uma CPU para essa tarefa
#SBATCH --cpus-per-task=1

# Define o limite de execução de 20 minutos
#SBATCH --time=00:20:00

# Salva a saída padrão em arquivo (%j = Job id)
#SBATCH --output=conway_sequencial_%j.out

# Salva as mensagens de erro em arquivo (%j = Job id)
#SBATCH --error=conway_sequencial_%j.err

# Info da execução
echo "-----------------------------------------------"
echo "CONWAY - SEQUENCIAL"
# Imprime em qual nó do NPAD foi executado
echo "Nó de execução: $(hostname)"
echo "Data: $(date)"
echo "-----------------------------------------------"
# Comando de execução o mesmo que é usado no terminal
# -O3 garante que os teste sejam executados com os mesmo niveis de otimizações explicitas
gcc -O3 -fopenmp sequencial_conway.c -o sequencial_conway

# if para verificar se foi compilado corretamente
if [ $? -ne 0 ]; then
    echo "ERRO durante a execução."
    exit 1
fi

echo "Sucesso na compilação"

# Execução
echo "Iniciando execução"

# Fazer os teste para os tamanhos 2048 4096 8192, com 500 geracoes
for n in 2048 4096 8192; do
    echo "+++++++++++++++++++++++++++++++++++++++++++++++"
    echo "Executando com tamanho: $n"
    ./sequencial_conway "$n" 500
    echo "Sequencial ($n x $n) finalizado em: $(date)"
done
echo "+++++++++++++++++++++++++++++++++++++++++++++++"
echo "Execução feita"
echo "Finalizado em: $(date)"
echo "-----------------------------------------------"
