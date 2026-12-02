import re
import csv
import sys

if len(sys.argv) < 2:
    print("Uso: python3 extrair_csv.py <arquivo.out> [saida.csv]")
    sys.exit(1)

arquivo_entrada = sys.argv[1]
arquivo_saida = sys.argv[2] if len(sys.argv) > 2 else "resultados_hibrido.csv"

with open(arquivo_entrada, "r", encoding="utf-8") as f:
    conteudo = f.read()

padrao = re.compile(
    r"Processos MPI:\s*(\d+)\s*\|\s*Threads OpenMP/proc:\s*(\d+)\s*\|\s*Total cores:\s*(\d+)\s*\n"
    r"Grade:\s*(\d+)x(\d+)\s*\|\s*Geracoes:\s*(\d+)\s*\|\s*Memoria/buffer global:\s*([\d.]+)\s*MB.*?\n"
    r"Celulas vivas \(Inicial -> Final\):\s*(\d+)\s*->\s*(\d+)\s*\n"
    r"Tempo total:\s*([\d.]+)\s*segundos\s*\n"
    r"Tempo computacao \(medio\):\s*([\d.]+)\s*segundos\s*\n"
    r"Tempo comunicacao MPI \(medio\):\s*([\d.]+)\s*segundos\s*\(([\d.]+)%\)",
    re.MULTILINE
)

colunas = [
    "mpi_processos", "openmp_threads", "total_cores",
    "grade_linhas", "grade_colunas", "geracoes", "memoria_mb",
    "vivas_inicial", "vivas_final",
    "tempo_total_s", "tempo_computacao_s", "tempo_comunicacao_s", "overhead_comm_pct"
]

linhas = padrao.findall(conteudo)

with open(arquivo_saida, "w", newline="", encoding="utf-8") as f:
    writer = csv.writer(f)
    writer.writerow(colunas)
    writer.writerows(linhas)

print(f"Extraidos {len(linhas)} registros para '{arquivo_saida}'.")