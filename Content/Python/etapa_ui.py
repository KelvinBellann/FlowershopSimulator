# Etapa da interface (agente UI), chamada por init_unreal.rodar_etapas:
#   1) Icones do HUD: Importar/ui/T_UI_<nome>.png (gerados por gerador/ui_icones.py) -> /Game/Floricultura/UI/T_UI_<nome>
#      (reimporta quando o arquivo muda: assinatura md5 no metadado). Sem mipmap ruim: UserInterface2D (RGBA sem perda),
#      mips por media simples (o icone de 128 px aparece com 20-40 px no HUD), sem streaming.
#   2) M_UI_Tela: material dos murais/paineis em render target (UFlorTela no FlorUI.cpp).
#      Parametros: Tex (textura, o C++ troca pelo render target) e Brilho (emissivo: 0,2 lousa, 1,0 tela digital).
#      BaseColor = Tex, Emissive = Tex * Brilho, rugosidade alta, duas faces. Se mudar o grafo, suba VERSAO_TELA.
import os

VERSAO_ICONES = "1"
VERSAO_TELA = "1"
TAG_ICONE = "floricultura_ui_arquivo"
TAG_TELA = "floricultura_ui_tela"
PASTA_UI = "/UI"


def _assinatura(arq):
    import hashlib
    with open(arq, "rb") as f:
        return hashlib.md5(f.read()).hexdigest() + "-" + VERSAO_ICONES


def _props(k, obj, **props):
    mudou = False
    for nome, valor in props.items():
        try:
            if obj.get_editor_property(nome) != valor:
                obj.set_editor_property(nome, valor)
                mudou = True
        except Exception as e:
            k.unreal.log_warning("Floricultura: ui: %s sem %s (%s)" % (obj.get_name(), nome, e))
    return mudou


def _ajustar_icone(k, t):
    u = k.unreal
    return _props(k, t,
                  compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
                  srgb=True,
                  mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
                  never_stream=True)


def importar_icones(k):
    pasta = os.path.join(k.ORIGEM, "ui")
    if not os.path.isdir(pasta):
        k.log("ui: sem a pasta Importar/ui (rode gerador/ui_icones.py)")
        return None
    destino = k.BASE + PASTA_UI
    novos = 0
    exemplo = None
    for arq in sorted(os.listdir(pasta)):
        if not arq.lower().endswith(".png"):
            continue
        nome = arq[:-4]
        caminho = destino + "/" + nome
        ass = _assinatura(os.path.join(pasta, arq))
        existe = k.eal.does_asset_exist(caminho)
        if not existe or k.eal.get_metadata_tag(k.eal.load_asset(caminho), TAG_ICONE) != ass:
            k.importar_arquivo(os.path.join(pasta, arq), destino, nome)
            if k.eal.does_asset_exist(caminho):
                t = k.eal.load_asset(caminho)
                _ajustar_icone(k, t)
                k.eal.set_metadata_tag(t, TAG_ICONE, ass)
                k.eal.save_asset(caminho)
                novos += 1
        if k.eal.does_asset_exist(caminho):
            t = k.eal.load_asset(caminho)
            if _ajustar_icone(k, t):
                k.eal.save_asset(caminho)
            if exemplo is None or nome == "T_UI_lista":
                exemplo = t
    if novos:
        k.log("ui: icones importados/atualizados: %d" % novos)
    return exemplo


def _montar_tela(k, m, padrao):
    u = k.unreal
    P = u.MaterialProperty
    _props(k, m, two_sided=True)
    tex = k.expr(m, u.MaterialExpressionTextureSampleParameter2D, -700, -100)
    tex.set_editor_property("parameter_name", "Tex")
    if padrao is not None:
        tex.set_editor_property("texture", padrao)
    brilho = k.escalar(m, "Brilho", 0.2, -700, 200)
    emis = k.operar(m, u.MaterialExpressionMultiply, tex, brilho, -350, 100)
    k.MEL.connect_material_expressions(tex, "RGB", emis, "A")
    k.MEL.connect_material_property(tex, "RGB", P.MP_BASE_COLOR)
    k.MEL.connect_material_property(emis, "", P.MP_EMISSIVE_COLOR)
    k.MEL.connect_material_property(k.constante(m, 0.9, -350, 300), "", P.MP_ROUGHNESS)
    k.MEL.connect_material_property(k.constante(m, 0.2, -350, 400), "", P.MP_SPECULAR)


def criar_tela(k, padrao):
    u = k.unreal
    nome = "M_UI_Tela"
    caminho = k.BASE + "/Materiais/" + nome
    if k.eal.does_asset_exist(caminho):
        m = k.eal.load_asset(caminho)
        if k.eal.get_metadata_tag(m, TAG_TELA) == VERSAO_TELA:
            return m
        k.MEL.delete_all_material_expressions(m)
    else:
        m = k.ferramentas.create_asset(nome, k.BASE + "/Materiais", u.Material, u.MaterialFactoryNew())
    if padrao is None:
        padrao = k.eal.load_asset("/Engine/EngineResources/DefaultTexture")
    _montar_tela(k, m, padrao)
    erros = k.MEL.recompile_material(m)
    if erros:
        u.log_error("Floricultura: ui: M_UI_Tela: %s" % list(erros))
    k.eal.set_metadata_tag(m, TAG_TELA, VERSAO_TELA)
    k.eal.save_asset(caminho)
    k.log("ui: material criado/atualizado: " + nome)
    return m


def preparar(k):
    padrao = importar_icones(k)
    criar_tela(k, padrao)
