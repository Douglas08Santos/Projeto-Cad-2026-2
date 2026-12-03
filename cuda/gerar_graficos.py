"""Gera gráficos de tempo, speedup, throughput e overhead a partir do CSV de resultados."""
import os
import sys

import numpy as np
import pandas as pd
import matplotlib.pyplot as plt

ARQUIVO_CSV = sys.argv[1] if len(sys.argv) > 1 else "resultados_cuda.csv"
PASTA_SAIDA = "graficos_cuda"

os.makedirs(PASTA_SAIDA, exist_ok=True)
plt.rcParams.update({"font.size": 11, "figure.dpi": 150})

ORDEM = ["sequencial", "openmp_gpu", "cuda_global", "cuda_shared"]
ROTULOS = {
    "sequencial": "Sequencial (CPU)",
    "openmp_gpu": "OpenMP GPU",
    "cuda_global": "CUDA (memória global)",
    "cuda_shared": "CUDA (memória compartilhada)",
}
CORES = {
    "sequencial": "#7f7f7f",
    "openmp_gpu": "#ff7f0e",
    "cuda_global": "#1f77b4",
    "cuda_shared": "#2ca02c",
}
GPUS = ["openmp_gpu", "cuda_global", "cuda_shared"]

df = pd.read_csv(ARQUIVO_CSV)

# Mantém o menor tempo total em caso de execuções repetidas
df = (df.sort_values("tempo_total_s")
        .groupby(["implementacao", "grade_linhas"], as_index=False)
        .first())

df["tempo_compute_s"] = df["tempo_kernel_s"].fillna(df["tempo_total_s"])
df["overhead_s"] = df["tempo_total_s"] - df["tempo_kernel_s"]
df["overhead_pct"] = df["overhead_s"] / df["tempo_total_s"] * 100.0
df["gcelulas_por_s"] = (df["grade_linhas"].astype(float) ** 2 * df["geracoes"]
                        / df["tempo_compute_s"] / 1e9)

seq_total = (df[df["implementacao"] == "sequencial"]
             .set_index("grade_linhas")["tempo_total_s"].to_dict())
df["speedup_total"] = df["grade_linhas"].map(seq_total) / df["tempo_total_s"]
df["speedup_kernel"] = df["grade_linhas"].map(seq_total) / df["tempo_compute_s"]
if not seq_total:
    df["speedup_total"] = np.nan
    df["speedup_kernel"] = np.nan

df.to_csv(os.path.join(PASTA_SAIDA, "resultados_cuda_metricas.csv"), index=False)

grades = sorted(df["grade_linhas"].unique())
impls = [i for i in ORDEM if i in set(df["implementacao"])]


def tabela(coluna, implementacoes=None):
    cols = implementacoes if implementacoes is not None else impls
    cols = [c for c in cols if c in set(df["implementacao"])]
    t = df.pivot(index="grade_linhas", columns="implementacao", values=coluna)
    return t.reindex(index=grades, columns=cols)


def barras_agrupadas(ax, t, fmt="{:.2f}", sufixo=""):
    colunas = list(t.columns)
    x = np.arange(len(t.index))
    largura = 0.8 / max(len(colunas), 1)
    for k, impl in enumerate(colunas):
        valores = t[impl].values
        barras = ax.bar(x + (k - (len(colunas) - 1) / 2) * largura, valores, largura,
                        label=ROTULOS[impl], color=CORES[impl], alpha=0.9)
        for b, v in zip(barras, valores):
            if np.isfinite(v):
                ax.text(b.get_x() + b.get_width() / 2, v, fmt.format(v) + sufixo,
                        ha="center", va="bottom", fontsize=8)
    ax.set_xticks(x)
    ax.set_xticklabels([f"{g}x{g}" for g in t.index])
    ax.set_xlabel("Tamanho da grade")
    ax.grid(True, axis="y", linestyle="--", alpha=0.5)


fig, ax = plt.subplots(figsize=(9, 5.5))
barras_agrupadas(ax, tabela("tempo_total_s"), fmt="{:.3f}", sufixo="s")
ax.set_yscale("log")
ax.set_ylabel("Tempo total (segundos, escala log)")
ax.set_title("Tempo Total de Execução — 500 gerações\n(GPU inclui alocação e transferências CPU↔GPU)")
ax.legend()
plt.tight_layout()
plt.savefig(os.path.join(PASTA_SAIDA, "01_tempo_total.png"), dpi=300)
plt.close()

if seq_total:
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(14, 5.5))
    barras_agrupadas(ax1, tabela("speedup_total", GPUS), fmt="{:.1f}", sufixo="x")
    ax1.set_ylabel("Speedup (T_seq / T_gpu)")
    ax1.set_title("Speedup total (com transferências)")
    ax1.axhline(1, color="gray", linestyle="--", linewidth=1)
    ax1.legend()

    barras_agrupadas(ax2, tabela("speedup_kernel", GPUS), fmt="{:.0f}", sufixo="x")
    ax2.set_ylabel("Speedup (T_seq / T_kernel)")
    ax2.set_title("Speedup somente kernel (sem transferências)")
    ax2.axhline(1, color="gray", linestyle="--", linewidth=1)
    fig.suptitle("Speedup sobre a versão sequencial", fontweight="bold")
    plt.tight_layout()
    plt.savefig(os.path.join(PASTA_SAIDA, "02_speedup_sobre_sequencial.png"), dpi=300)
    plt.close()
else:
    print("Aviso: sem dados do sequencial; grafico 02 (speedup) pulado.")

if {"cuda_global", "cuda_shared"} <= set(impls):
    t = tabela("tempo_kernel_s", ["cuda_global", "cuda_shared"])
    ganho = t["cuda_global"] / t["cuda_shared"]
    fig, ax = plt.subplots(figsize=(7.5, 5))
    barras = ax.bar([f"{g}x{g}" for g in ganho.index], ganho.values, width=0.5, color="#2ca02c", alpha=0.9)
    for b, v in zip(barras, ganho.values):
        ax.text(b.get_x() + b.get_width() / 2, v, f"{v:.2f}x", ha="center", va="bottom", fontweight="bold")
    ax.axhline(1, color="gray", linestyle="--", linewidth=1.5, label="Sem ganho (1x)")
    ax.set_ylabel("Tempo kernel global / Tempo kernel compartilhada")
    ax.set_xlabel("Tamanho da grade")
    ax.set_title("Ganho da Memória Compartilhada sobre a Memória Global (CUDA)")
    ax.set_ylim(0, max(ganho.max() * 1.2, 1.2))
    ax.grid(True, axis="y", linestyle="--", alpha=0.5)
    ax.legend()
    plt.tight_layout()
    plt.savefig(os.path.join(PASTA_SAIDA, "03_global_vs_compartilhada.png"), dpi=300)
    plt.close()
else:
    print("Aviso: faltam cuda_global e/ou cuda_shared; grafico 03 pulado.")

fig, ax = plt.subplots(figsize=(9, 5.5))
barras_agrupadas(ax, tabela("gcelulas_por_s"), fmt="{:.2f}")
ax.set_yscale("log")
ax.set_ylabel("Giga-células atualizadas por segundo (escala log)")
ax.set_title("Vazão de Computação (sequencial: tempo total; GPU: somente kernel)")
ax.legend()
plt.tight_layout()
plt.savefig(os.path.join(PASTA_SAIDA, "04_vazao_gcelulas_s.png"), dpi=300)
plt.close()

gpu_df = df[df["implementacao"].isin(GPUS)].copy()
if not gpu_df.empty:
    gpu_df["ordem"] = gpu_df["implementacao"].map({k: i for i, k in enumerate(ORDEM)})
    gpu_df = gpu_df.sort_values(["grade_linhas", "ordem"])
    rotulos = [f"{int(r.grade_linhas)}\n{ROTULOS[r.implementacao].replace(' (', chr(10) + '(')}"
               for r in gpu_df.itertuples()]
    x = np.arange(len(gpu_df))

    fig, ax = plt.subplots(figsize=(max(9, 1.4 * len(gpu_df)), 5.5))
    ax.bar(x, gpu_df["tempo_kernel_s"], label="Kernel (GPU)", color="#2ca02c", alpha=0.85)
    ax.bar(x, gpu_df["overhead_s"], bottom=gpu_df["tempo_kernel_s"],
           label="Overhead (alocação, transferências, flag)", color="#d62728", alpha=0.9)
    for i, r in enumerate(gpu_df.itertuples()):
        ax.text(i, r.tempo_total_s * 1.02, f"{r.overhead_pct:.1f}%", ha="center", va="bottom",
                fontsize=9, fontweight="bold")
    ax.set_xticks(x)
    ax.set_xticklabels(rotulos, fontsize=8)
    ax.set_ylabel("Tempo (segundos)")
    ax.set_ylim(0, gpu_df["tempo_total_s"].max() * 1.15)
    ax.set_title("Kernel vs. Overhead no Tempo Total das GPUs (% = overhead)")
    ax.grid(True, axis="y", linestyle="--", alpha=0.5)
    ax.legend(loc="upper left")
    plt.tight_layout()
    plt.savefig(os.path.join(PASTA_SAIDA, "05_kernel_vs_overhead.png"), dpi=300)
    plt.close()

print(f"Graficos e CSV de metricas salvos na pasta '{PASTA_SAIDA}/'.")