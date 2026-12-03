"""Extrai resultados de .out (sequencial, OpenMP GPU, CUDA) para CSV, ignorando blocos com gravação."""
import argparse
import csv
import re
import sys
from collections import defaultdict

RE_BANNER = re.compile(
    r"^-{5,}\s*(SEQUENCIAL|OPENMP GPU|CUDA GPU \(memoria (?:global|compartilhada)\))\s*-{5,}\s*$")
RE_BANNER_QUALQUER = re.compile(r"^-{5,}\s+\S.*\S\s+-{5,}\s*$")
RE_GRADE = re.compile(
    r"Grade:\s*(\d+)x(\d+)\s*\|\s*Geracoes:\s*(\d+)\s*\|\s*Memoria/buffer(?: global)?:\s*([\d.]+)\s*MB")
RE_VIVAS = re.compile(r"Celulas vivas \(Inicial -> Final\):\s*(\d+)\s*->\s*(\d+)")
RE_KERNEL = re.compile(r"Tempo somente GPU:\s*([\d.]+)")
RE_TOTAL = re.compile(r"Tempo total[^:]*:\s*([\d.]+)")

COLUNAS = [
    "implementacao", "grade_linhas", "grade_colunas", "geracoes", "memoria_mb",
    "vivas_inicial", "vivas_final", "tempo_kernel_s", "tempo_total_s", "arquivo_origem",
]


def nome_impl(banner):
    if banner.startswith("SEQUENCIAL"):
        return "sequencial"
    if banner.startswith("OPENMP"):
        return "openmp_gpu"
    return "cuda_global" if "global" in banner else "cuda_shared"


def extrair(caminho):
    registros = []
    atual = None
    with open(caminho, "r", encoding="utf-8", errors="replace") as f:
        for linha in f:
            linha = linha.rstrip("\n")

            m = RE_BANNER.match(linha)
            if m:
                atual = {"implementacao": nome_impl(m.group(1)), "tempo_kernel_s": "",
                         "arquivo_origem": caminho}
                continue
            if RE_BANNER_QUALQUER.match(linha):
                atual = None
                continue
            if atual is None:
                continue

            m = RE_GRADE.search(linha)
            if m:
                atual.update(grade_linhas=int(m.group(1)), grade_colunas=int(m.group(2)),
                             geracoes=int(m.group(3)), memoria_mb=float(m.group(4)))
                continue
            m = RE_VIVAS.search(linha)
            if m:
                atual.update(vivas_inicial=int(m.group(1)), vivas_final=int(m.group(2)))
                continue
            m = RE_KERNEL.search(linha)
            if m:
                atual["tempo_kernel_s"] = float(m.group(1))
                continue
            m = RE_TOTAL.search(linha)
            if m:
                atual["tempo_total_s"] = float(m.group(1))
                if all(c in atual for c in ("grade_linhas", "vivas_final", "tempo_total_s")):
                    registros.append(atual)
                atual = None
    return registros


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("entradas", nargs="+", help="um ou mais arquivos .out")
    ap.add_argument("-o", "--saida", default="resultados_cuda.csv")
    args = ap.parse_args()

    registros = []
    for caminho in args.entradas:
        r = extrair(caminho)
        print(f"{caminho}: {len(r)} registros")
        registros.extend(r)

    if not registros:
        sys.exit("Nenhum registro encontrado. Confira se os .out tem os banners esperados.")

    registros.sort(key=lambda r: (r["grade_linhas"], r["implementacao"]))
    with open(args.saida, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=COLUNAS)
        w.writeheader()
        w.writerows(registros)
    print(f"Extraidos {len(registros)} registros para '{args.saida}'.")

    por_grade = defaultdict(dict)
    for r in registros:
        por_grade[r["grade_linhas"]][r["implementacao"]] = r["vivas_final"]
    print("\nValidacao (celulas vivas finais por grade):")
    for grade in sorted(por_grade):
        valores = por_grade[grade]
        ok = len(set(valores.values())) == 1
        detalhe = ", ".join(f"{k}={v}" for k, v in sorted(valores.items()))
        print(f"  {grade}x{grade}: {'OK ' if ok else 'DIVERGE '}{detalhe}")


if __name__ == "__main__":
    main()