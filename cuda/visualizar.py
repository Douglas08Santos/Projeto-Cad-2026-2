#!/usr/bin/env python3
"""Renderiza .mp4 ou .gif a partir de um .bin ("CONW" + int32[4] + frames 0/1)."""
import argparse
import os
import sys

import numpy as np
import imageio.v2 as imageio

CABECALHO = 20

COR_FUNDO = np.array([18, 18, 24], dtype=np.uint8)
COR_VIVA = np.array([120, 255, 160], dtype=np.uint8)


def ler_estados(caminho):
    with open(caminho, "rb") as f:
        if f.read(4) != b"CONW":
            sys.exit("Arquivo invalido: cabecalho 'CONW' nao encontrado.")
        linhas, colunas, passo, n_frames = np.frombuffer(f.read(16), dtype="<i4")
    tamanho_frame = int(linhas) * int(colunas)
    # Deduz n_frames pelo tamanho do arquivo caso o cabeçalho não tenha sido finalizado
    reais = (os.path.getsize(caminho) - CABECALHO) // tamanho_frame
    if n_frames <= 0 or n_frames > reais:
        n_frames = reais
    dados = np.memmap(caminho, dtype=np.uint8, mode="r", offset=CABECALHO,
                      shape=(int(n_frames), int(linhas), int(colunas)))
    return dados, int(passo)


def renderizar(frame, escala):
    img = np.where(frame[..., None] == 1, COR_VIVA, COR_FUNDO).astype(np.uint8)
    if escala > 1:
        img = np.repeat(np.repeat(img, escala, axis=0), escala, axis=1)
    # libx264/yuv420p exige dimensões pares
    h, w = img.shape[:2]
    if h % 2 or w % 2:
        img = np.pad(img, ((0, h % 2), (0, w % 2), (0, 0)), mode="edge")
    return img


def main():
    ap = argparse.ArgumentParser(description="Gera video a partir dos estados do Jogo da Vida (CUDA).")
    ap.add_argument("entrada", help="arquivo .bin gerado com --saida")
    ap.add_argument("-o", "--saida", help="arquivo de saida (.mp4 ou .gif); padrao: mesmo nome da entrada")
    ap.add_argument("--fps", type=int, default=24)
    ap.add_argument("--tamanho", type=int, default=800,
                    help="lado aproximado do video em pixels (padrao 800)")
    ap.add_argument("--max-frames", type=int, default=None,
                    help="usa so os N primeiros frames (ex.: 1440 = 60 s a 24 fps)")
    args = ap.parse_args()

    estados, passo = ler_estados(args.entrada)
    n_frames, linhas, colunas = estados.shape
    if args.max_frames:
        n_frames = min(n_frames, args.max_frames)

    escala = max(1, args.tamanho // max(linhas, colunas))
    saida = args.saida or os.path.splitext(args.entrada)[0] + ".mp4"

    print(f"Grade {linhas}x{colunas} | {n_frames} frames (passo {passo}) | escala {escala}x "
          f"| {args.fps} fps -> duracao {n_frames / args.fps:.1f} s")

    if saida.lower().endswith(".gif"):
        writer = imageio.get_writer(saida, mode="I", duration=1000 / args.fps, loop=0)
    else:
        writer = imageio.get_writer(saida, fps=args.fps, codec="libx264",
                                    quality=8, macro_block_size=1)

    with writer:
        for k in range(n_frames):
            writer.append_data(renderizar(np.asarray(estados[k]), escala))
            if (k + 1) % 100 == 0 or k + 1 == n_frames:
                print(f"  {k + 1}/{n_frames} frames", end="\r")
    print(f"\nVideo salvo em: {saida}")


if __name__ == "__main__":
    main()