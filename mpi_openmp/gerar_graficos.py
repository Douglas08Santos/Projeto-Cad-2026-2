import os
import pandas as pd
import matplotlib.pyplot as plt

ARQUIVO_CSV = "resultados_hibrido.csv"
PASTA_SAIDA = "graficos_hibrido"

os.makedirs(PASTA_SAIDA, exist_ok=True)
plt.rcParams.update({"font.size": 11, "figure.dpi": 150})

# 1. Leitura dos dados do modelo hibrido
df = pd.read_csv(ARQUIVO_CSV)
df["config"] = df["mpi_processos"].astype(str) + "x" + df["openmp_threads"].astype(str)

# Seleciona a melhor configuracao (menor tempo) para cada (grade, total_cores)
melhores = df.loc[df.groupby(["grade_linhas", "total_cores"])["tempo_total_s"].idxmin()].copy()

# Usa o melhor tempo de 4 cores de cada grade como baseline (T_4)
base_4cores = melhores[melhores["total_cores"] == 4].set_index("grade_linhas")["tempo_total_s"].to_dict()

df["tempo_base_4c"] = df["grade_linhas"].map(base_4cores)
df["speedup_relativo"] = df["tempo_base_4c"] / df["tempo_total_s"]
df["eficiencia_rel_pct"] = (df["speedup_relativo"] / (df["total_cores"] / 4.0)) * 100.0

melhores["tempo_base_4c"] = melhores["grade_linhas"].map(base_4cores)
melhores["speedup_relativo"] = melhores["tempo_base_4c"] / melhores["tempo_total_s"]
melhores["eficiencia_rel_pct"] = (melhores["speedup_relativo"] / (melhores["total_cores"] / 4.0)) * 100.0

# Salva o CSV com as metricas calculadas apenas a partir do hibrido
df.to_csv(os.path.join(PASTA_SAIDA, "resultados_hibrido_metricas.csv"), index=False)

grades = sorted(df["grade_linhas"].unique())
cores_disponiveis = sorted(melhores["total_cores"].unique())  # [4, 8, 16, 32]
cores_palette = {2048: "#1f77b4", 4096: "#ff7f0e", 8192: "#2ca02c"}

# ==============================================================================
# GRAFICO 1: ESCALABILIDADE FORTE (TEMPO DE EXECUCAO)
# ==============================================================================
fig, ax = plt.subplots(figsize=(8, 5))
for grade in grades:
    sub = melhores[melhores["grade_linhas"] == grade].sort_values("total_cores")
    ax.plot(sub["total_cores"], sub["tempo_total_s"], marker="o", linewidth=2,
            color=cores_palette.get(grade), label=f"Grade {grade}x{grade}")

ax.set_title("Escalabilidade Forte — Tempo de Execução (MPI + OpenMP)")
ax.set_xlabel("Número Total de Núcleos")
ax.set_ylabel("Tempo Total (segundos)")
ax.set_xticks(cores_disponiveis)
ax.set_yscale("log")
ax.grid(True, which="both", linestyle="--", alpha=0.5)
ax.legend()
plt.tight_layout()
plt.savefig(os.path.join(PASTA_SAIDA, "01_escalabilidade_forte_tempo.png"), dpi=300)
plt.close()

# ==============================================================================
# GRAFICO 2: SPEEDUP RELATIVO (BASE = 4 NUCLEOS)
# ==============================================================================
fig, ax = plt.subplots(figsize=(8, 5))
ideal_rel = [c / 4.0 for c in cores_disponiveis]
ax.plot(cores_disponiveis, ideal_rel, linestyle="--", color="gray",
        linewidth=1.5, label="Speedup Relativo Ideal (p / 4)")

for grade in grades:
    sub = melhores[melhores["grade_linhas"] == grade].sort_values("total_cores")
    ax.plot(sub["total_cores"], sub["speedup_relativo"], marker="s", linewidth=2,
            color=cores_palette.get(grade), label=f"Grade {grade}x{grade}")

ax.set_title("Speedup Relativo vs. Número de Núcleos (Base: 4 núcleos)")
ax.set_xlabel("Número Total de Núcleos")
ax.set_ylabel("Speedup Relativo (T_4 / T_p)")
ax.set_xticks(cores_disponiveis)
ax.grid(True, linestyle="--", alpha=0.5)
ax.legend()
plt.tight_layout()
plt.savefig(os.path.join(PASTA_SAIDA, "02_speedup_relativo.png"), dpi=300)
plt.close()

# ==============================================================================
# GRAFICO 3: EFICIENCIA RELATIVA (%)
# ==============================================================================
fig, ax = plt.subplots(figsize=(8, 5))
ax.axhline(100, linestyle="--", color="gray", linewidth=1.5, label="Eficiência Ideal (100%)")

for grade in grades:
    sub = melhores[melhores["grade_linhas"] == grade].sort_values("total_cores")
    ax.plot(sub["total_cores"], sub["eficiencia_rel_pct"], marker="^", linewidth=2,
            color=cores_palette.get(grade), label=f"Grade {grade}x{grade}")

ax.set_title("Eficiência Paralela Relativa vs. Número de Núcleos (Base: 4 núcleos)")
ax.set_xlabel("Número Total de Núcleos")
ax.set_ylabel("Eficiência Relativa (%)")
ax.set_xticks(cores_disponiveis)
ax.set_ylim(0, 115)
ax.grid(True, linestyle="--", alpha=0.5)
ax.legend()
plt.tight_layout()
plt.savefig(os.path.join(PASTA_SAIDA, "03_eficiencia_relativa.png"), dpi=300)
plt.close()

# ==============================================================================
# GRAFICO 4: ESCALABILIDADE FRACA (APENAS HIBRIDO: 4 cores/4096 -> 16 cores/8192)
# ==============================================================================
pares_fraca = [(4, 4096), (16, 8192)]
dados_fraca = []
t_base_fraca = melhores[(melhores["total_cores"] == 4) & (melhores["grade_linhas"] == 4096)]["tempo_total_s"].values[0]

for p, grade in pares_fraca:
    sub = melhores[(melhores["total_cores"] == p) & (melhores["grade_linhas"] == grade)]
    if not sub.empty:
        t_p = sub["tempo_total_s"].values[0]
        ef_fraca = (t_base_fraca / t_p) * 100.0
        dados_fraca.append({
            "label": f"{p} cores\n({grade}x{grade})",
            "tempo_s": t_p,
            "eficiencia_fraca_pct": ef_fraca
        })

df_fraca = pd.DataFrame(dados_fraca)

fig, ax1 = plt.subplots(figsize=(7, 5))
barras = ax1.bar(df_fraca["label"], df_fraca["tempo_s"], width=0.4,
                 color="#4c72b0", alpha=0.85, label="Tempo de Execução (s)")
ax1.set_ylabel("Tempo de Execução (segundos)", color="#4c72b0")
ax1.tick_params(axis="y", labelcolor="#4c72b0")
ax1.set_ylim(0, df_fraca["tempo_s"].max() * 1.25)

for barra in barras:
    h = barra.get_height()
    ax1.text(barra.get_x() + barra.get_width() / 2, h + 0.15, f"{h:.2f}s",
             ha="center", va="bottom", fontweight="bold", color="#2c4a7c")

ax2 = ax1.twinx()
ax2.plot(df_fraca["label"], df_fraca["eficiencia_fraca_pct"], color="#d62728",
         marker="o", linewidth=2.5, label="Eficiência Fraca (%)")
ax2.set_ylabel("Eficiência Fraca (%)", color="#d62728")
ax2.tick_params(axis="y", labelcolor="#d62728")
ax2.set_ylim(0, 115)

ax1.set_title("Escalabilidade Fraca — Modelo Híbrido (4,19M células/núcleo)")
ax1.grid(True, axis="y", linestyle="--", alpha=0.4)
plt.tight_layout()
plt.savefig(os.path.join(PASTA_SAIDA, "04_escalabilidade_fraca.png"), dpi=300)
plt.close()

# ==============================================================================
# GRAFICO 5: OVERHEAD DE COMUNICACAO MPI (32 CORES) - LEGENDA CORRIGIDA
# ==============================================================================
for grade in grades:
    sub = df[(df["grade_linhas"] == grade) & (df["total_cores"] == 32)].sort_values("mpi_processos")
    if sub.empty:
        continue

    fig, ax = plt.subplots(figsize=(8, 5))
    x = sub["config"]
    comp = sub["tempo_computacao_s"]
    comm = sub["tempo_comunicacao_s"]

    ax.bar(x, comp, label="Computação (OpenMP)", color="#2ca02c", alpha=0.85)
    ax.bar(x, comm, bottom=comp, label="Comunicação MPI", color="#d62728", alpha=0.9)

    for i, (_, row) in enumerate(sub.iterrows()):
        topo = row["tempo_computacao_s"] + row["tempo_comunicacao_s"]
        ax.text(i, topo + (topo * 0.02), f"{row['overhead_comm_pct']:.1f}%",
                ha="center", va="bottom", fontsize=9.5, fontweight="bold")

    ax.set_title(f"Computação vs. Comunicação MPI — Grade {grade}x{grade} (32 núcleos)")
    ax.set_xlabel("Configuração (Processos MPI × Threads OpenMP)")
    ax.set_ylabel("Tempo (segundos)")
    ax.set_ylim(0, (comp + comm).max() * 1.28)
    ax.grid(True, axis="y", linestyle="--", alpha=0.5)
    ax.legend(loc="upper left")
    plt.tight_layout()
    plt.savefig(os.path.join(PASTA_SAIDA, f"05_overhead_mpi_32cores_{grade}.png"), dpi=300)
    plt.close()

print(f"Graficos e CSV salvos na pasta '{PASTA_SAIDA}/'.")