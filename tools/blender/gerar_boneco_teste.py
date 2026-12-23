"""Gera um boneco com esqueleto e uma animação para validar o pipeline Ogre."""

import argparse
import math
from pathlib import Path
import sys

import bpy


def limpar_cena():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def criar_esqueleto():
    armadura = bpy.data.armatures.new("ArmaduraTeste")
    objeto = bpy.data.objects.new("BonecoTeste", armadura)
    bpy.context.collection.objects.link(objeto)
    bpy.context.view_layer.objects.active = objeto
    objeto.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")

    raiz = armadura.edit_bones.new("raiz")
    raiz.head = (0.0, 0.0, 0.0)
    raiz.tail = (0.0, 0.0, 1.0)
    ponta = armadura.edit_bones.new("ponta")
    ponta.head = raiz.tail
    ponta.tail = (0.0, 0.0, 2.0)
    ponta.parent = raiz
    ponta.use_connect = True
    bpy.ops.object.mode_set(mode="OBJECT")
    return objeto


def criar_malha(armadura):
    vertices = []
    faces = []
    for z in (0.0, 1.0, 2.0):
        base = len(vertices)
        vertices.extend(
            ((-0.25, -0.25, z), (0.25, -0.25, z),
             (0.25, 0.25, z), (-0.25, 0.25, z))
        )
        if base:
            for indice in range(4):
                faces.append((base - 4 + indice, base - 4 + (indice + 1) % 4,
                              base + (indice + 1) % 4, base + indice))
    faces.extend(((3, 2, 1, 0), (8, 9, 10, 11)))

    malha = bpy.data.meshes.new("MalhaBonecoTeste")
    malha.from_pydata(vertices, [], faces)
    malha.update()
    uv = malha.uv_layers.new(name="UVMap")
    for poligono in malha.polygons:
        for indice in poligono.loop_indices:
            vertice = vertices[malha.loops[indice].vertex_index]
            if abs(poligono.normal.z) > 0.5:
                uv.data[indice].uv = (vertice[0] + 0.25, vertice[1] + 0.25)
            elif abs(poligono.normal.x) > 0.5:
                uv.data[indice].uv = (vertice[1] + 0.25, vertice[2] / 2.0)
            else:
                uv.data[indice].uv = (vertice[0] + 0.25, vertice[2] / 2.0)
    objeto = bpy.data.objects.new("MalhaBonecoTeste", malha)
    bpy.context.collection.objects.link(objeto)

    grupos = {nome: objeto.vertex_groups.new(name=nome) for nome in ("raiz", "ponta")}
    for indice, vertice in enumerate(vertices):
        if vertice[2] == 0.0:
            grupos["raiz"].add([indice], 1.0, "REPLACE")
        elif vertice[2] == 2.0:
            grupos["ponta"].add([indice], 1.0, "REPLACE")
        else:
            grupos["raiz"].add([indice], 0.5, "REPLACE")
            grupos["ponta"].add([indice], 0.5, "REPLACE")

    modificador = objeto.modifiers.new("Armadura", "ARMATURE")
    modificador.object = armadura
    objeto.parent = armadura
    return objeto


def criar_animacao(armadura):
    acao = bpy.data.actions.new("OscilacaoTeste")
    slot = acao.slots.new("OBJECT", "ArmaduraTeste")
    camada = acao.layers.new("Principal")
    faixa = camada.strips.new(type="KEYFRAME")
    canais = faixa.channelbag(slot, ensure=True)
    armadura.animation_data_create()
    armadura.animation_data.action = acao
    armadura.animation_data.action_slot = slot
    osso = armadura.pose.bones["ponta"]
    osso.rotation_mode = "XYZ"
    for indice, valores in enumerate(((0.0, 0.0, 0.0), (0.0, 0.0, math.radians(35.0)),
                                       (0.0, 0.0, 0.0), (0.0, 0.0, math.radians(-35.0)),
                                       (0.0, 0.0, 0.0))):
        for eixo, valor in enumerate(valores):
            curva = canais.fcurves.find(f'pose.bones["ponta"].rotation_euler', index=eixo)
            if curva is None:
                curva = canais.fcurves.new(f'pose.bones["ponta"].rotation_euler', index=eixo)
            curva.keyframe_points.insert(indice * 6 + 1, valor, options={"FAST"})
    for curva in canais.fcurves:
        curva.update()
    return acao


def exportar(destino):
    armadura = criar_esqueleto()
    malha = criar_malha(armadura)
    criar_animacao(armadura)
    bpy.context.scene.frame_start = 1
    bpy.context.scene.frame_end = 25
    bpy.context.scene.render.fps = 24
    bpy.context.scene.frame_set(1)
    bpy.context.preferences.filepaths.save_version = 0

    destino.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    armadura.select_set(True)
    malha.select_set(True)
    bpy.context.view_layer.objects.active = armadura
    bpy.ops.wm.save_as_mainfile(filepath=str(destino / "boneco_teste.blend"))
    bpy.ops.export_scene.gltf(
        filepath=str(destino / "boneco_teste.glb"),
        export_format="GLB",
        use_selection=True,
        export_skins=True,
        export_animations=True,
        export_animation_mode="ACTIONS",
        export_force_sampling=True,
        export_anim_slide_to_zero=True,
        export_yup=True,
        export_materials="NONE",
    )


def principal():
    argumentos = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    analisador = argparse.ArgumentParser(description=__doc__)
    analisador.add_argument("--saida", type=Path, required=True)
    opcoes = analisador.parse_args(argumentos)
    limpar_cena()
    exportar(opcoes.saida.resolve())


if __name__ == "__main__":
    principal()
