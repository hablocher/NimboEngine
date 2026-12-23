"""Verifica que o núcleo não dependa de caminhos ou nomes das demos."""

from pathlib import Path
import re
import sys


RAIZ = Path(__file__).resolve().parent.parent
PADROES = (
    r"demos[/\\]GameFPS",
    r"NimboGameFPS",
)


def principal():
    violacoes = []
    for arquivo in (RAIZ / "src").rglob("*"):
        if arquivo.suffix not in {".h", ".hpp", ".cpp", ".cmake", ".txt"}:
            continue
        texto = arquivo.read_text(encoding="utf-8")
        for padrao in PADROES:
            for ocorrencia in re.finditer(padrao, texto):
                linha = texto.count("\n", 0, ocorrencia.start()) + 1
                violacoes.append(f"{arquivo.relative_to(RAIZ)}:{linha}: {ocorrencia.group()}")
    if violacoes:
        raise RuntimeError("\n".join(violacoes))
    print("Fronteira da engine validada.")


if __name__ == "__main__":
    try:
        principal()
    except (RuntimeError, OSError) as erro:
        print(f"Erro: {erro}", file=sys.stderr)
        sys.exit(1)
