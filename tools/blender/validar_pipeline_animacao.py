"""Gera e valida o caminho Blender -> glTF -> Ogre para animação esquelética."""

import argparse
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import xml.etree.ElementTree as ET


def executar(comando, diretorio):
    print("+ " + " ".join(map(str, comando)), flush=True)
    resultado = subprocess.run(comando, cwd=diretorio, check=False)
    if resultado.returncode != 0:
        raise RuntimeError(f"Comando encerrou com código {resultado.returncode}: {comando[0]}")


def localizar(executavel, variavel, nome):
    if executavel is not None:
        caminho = Path(executavel)
    elif os.environ.get(variavel):
        caminho = Path(os.environ[variavel])
    else:
        encontrado = shutil.which(nome)
        if encontrado is None:
            opcao = {"blender": "blender", "OgreAssimpConverter": "conversor",
                     "OgreXMLConverter": "xml"}.get(nome, nome)
            raise RuntimeError(f"Informe --{opcao} ou configure {variavel}.")
        caminho = Path(encontrado)
    if not caminho.is_file():
        raise RuntimeError(f"Executável não encontrado: {caminho}")
    return caminho.resolve()


def localizar_ogre(executavel, variavel, nome):
    if executavel is not None or os.environ.get(variavel):
        return localizar(executavel, variavel, nome)
    if os.environ.get("NIMBO_OGRE_ROOT"):
        raiz = Path(os.environ["NIMBO_OGRE_ROOT"]) / "bin"
        for configuracao in ("release", "debug"):
            for sufixo in (".exe", "_d.exe"):
                candidato = raiz / configuracao / (nome + sufixo)
                if candidato.is_file():
                    return candidato.resolve()
    return localizar(executavel, variavel, nome)


def validar_gltf(arquivo):
    dados = arquivo.read_bytes()
    if len(dados) < 20:
        raise RuntimeError("Arquivo glTF incompleto.")
    assinatura, versao, tamanho = struct.unpack_from("<4sII", dados)
    if assinatura != b"glTF" or versao != 2 or tamanho != len(dados):
        raise RuntimeError("Cabeçalho glTF 2 inválido.")
    tamanho_json, tipo = struct.unpack_from("<I4s", dados, 12)
    if tipo != b"JSON":
        raise RuntimeError("Primeiro bloco glTF não é JSON.")
    documento = json.loads(dados[20:20 + tamanho_json])
    if len(documento.get("skins", [])) != 1 or len(documento["skins"][0]["joints"]) != 2:
        raise RuntimeError("O glTF precisa conter uma pele com dois ossos.")
    if not any(animacao.get("name") == "OscilacaoTeste" and len(animacao.get("channels", [])) > 0
               for animacao in documento.get("animations", [])):
        raise RuntimeError("A animação OscilacaoTeste não foi exportada.")
    if not any("JOINTS_0" in primitiva.get("attributes", {}) and
               "WEIGHTS_0" in primitiva.get("attributes", {})
               for malha in documento.get("meshes", []) for primitiva in malha.get("primitives", [])):
        raise RuntimeError("A malha não contém pesos de esqueleto.")


def validar_ogre(saida, xml_converter):
    malha = saida / "boneco_teste.mesh"
    esqueleto = saida / "boneco_teste.skeleton"
    if not malha.is_file() or not esqueleto.is_file():
        raise RuntimeError("O conversor não gerou boneco_teste.mesh e boneco_teste.skeleton.")
    if b"[MeshSerializer_v1." not in malha.read_bytes()[:32]:
        raise RuntimeError("Cabeçalho da malha Ogre inválido.")
    if b"[Serializer_v1." not in esqueleto.read_bytes()[:32]:
        raise RuntimeError("Cabeçalho do esqueleto Ogre inválido.")
    executar([xml_converter, "-o", malha, saida / "boneco_teste.mesh.xml"], saida)
    executar([xml_converter, "-o", esqueleto, saida / "boneco_teste.skeleton.xml"], saida)
    raiz_malha = ET.parse(saida / "boneco_teste.mesh.xml").getroot()
    if raiz_malha.find("skeletonlink") is None:
        raise RuntimeError("A malha Ogre não referencia um esqueleto.")
    pesos = raiz_malha.findall(".//vertexboneassignment")
    if not pesos:
        raise RuntimeError("A malha Ogre não contém pesos de ossos.")
    raiz_esqueleto = ET.parse(saida / "boneco_teste.skeleton.xml").getroot()
    nomes = {osso.get("name") for osso in raiz_esqueleto.findall(".//bone")}
    if not {"raiz", "ponta"}.issubset(nomes):
        raise RuntimeError("O esqueleto Ogre não contém os ossos raiz e ponta.")
    if not any(animacao.get("name") == "OscilacaoTeste" and
               any(trilha.get("bone") == "ponta" and len(trilha.findall("keyframes/keyframe")) > 2
                   for trilha in animacao.findall(".//track"))
               for animacao in raiz_esqueleto.findall(".//animation")):
        raise RuntimeError("A animação OscilacaoTeste não contém trilhas no esqueleto Ogre.")


def principal():
    analisador = argparse.ArgumentParser(description=__doc__)
    analisador.add_argument("--blender", type=Path, help="Executável do Blender; alternativa: NIMBO_BLENDER")
    analisador.add_argument("--conversor", type=Path, help="Executável OgreAssimpConverter; alternativa: NIMBO_OGRE_ASSIMP")
    analisador.add_argument("--xml", type=Path, help="Executável OgreXMLConverter; alternativa: NIMBO_OGRE_XML")
    analisador.add_argument("--saida", type=Path, default=Path("build/animacao-blender"),
                            help="Diretório de saída (padrão: build/animacao-blender)")
    opcoes = analisador.parse_args()
    blender = localizar(opcoes.blender, "NIMBO_BLENDER", "blender")
    conversor = localizar_ogre(opcoes.conversor, "NIMBO_OGRE_ASSIMP", "OgreAssimpConverter")
    xml_converter = localizar_ogre(opcoes.xml, "NIMBO_OGRE_XML", "OgreXMLConverter")
    saida = opcoes.saida.resolve()
    saida.mkdir(parents=True, exist_ok=True)
    gerador = Path(__file__).with_name("gerar_boneco_teste.py").resolve()
    executar([blender, "-b", "--factory-startup", "--python-exit-code", "1", "--python", gerador,
              "--", "--saida", saida], saida)
    validar_gltf(saida / "boneco_teste.glb")
    executar([conversor, "-log", saida / "conversao.log", "boneco_teste.glb", "."], saida)
    validar_ogre(saida, xml_converter)
    print("Pipeline Blender -> glTF -> Ogre validado: pele, pesos e animação OscilacaoTeste.")


if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    if hasattr(sys.stderr, "reconfigure"):
        sys.stderr.reconfigure(encoding="utf-8")
    try:
        principal()
    except (RuntimeError, ValueError, ET.ParseError) as erro:
        print(f"Erro: {erro}", file=sys.stderr)
        sys.exit(1)
