# Bancada de buques: materiais do papel de embrulho (chamado por init_unreal.rodar_etapas).
#   M_PapelBuque  papel de embrulho (kraft, seda, coreano): Two Sided Foliage (a luz atravessa as folhas finas),
#                 fibra leve por ruido no espaco do mundo. Parametros: Cor, Rugosidade, Brilho (especular),
#                 Transmissao (0 opaco .. 1 seda contra a luz).
#   M_Celofane    celofane: translucido com luz na superficie (reflexo), mais opaco de lado (fresnel).
#                 Parametros: Cor, Opacidade, Rugosidade, Brilho.
# Lidos pelo C++ em BuqueGeo.cpp (BuqueMatPapel). Sem estes assets o jogo usa M_Cor / M_Filme.
# Se mudar um grafo, suba VERSAO: o material existente e refeito (as instancias dinamicas do jogo continuam valendo).

VERSAO = "1"
TAG = "floricultura_bancada_versao"


def _props(k, m, **props):
    for nome, valor in props.items():
        try:
            m.set_editor_property(nome, valor)
        except Exception as e:
            k.unreal.log_warning("Floricultura: bancada: %s sem %s (%s)" % (m.get_name(), nome, e))


def _ligar(k, no, propriedade):
    k.MEL.connect_material_property(no, "", propriedade)


def _papel(k, m):
    u = k.unreal
    MP = u.MaterialProperty
    modelo = getattr(u.MaterialShadingModel, "MSM_TWO_SIDED_FOLIAGE", None)
    if modelo is not None:
        _props(k, m, shading_model=modelo)
    _props(k, m, two_sided=True)
    cor = k.vetor(m, "Cor", (0.57, 0.32, 0.13, 1), -900, -200)
    rug = k.escalar(m, "Rugosidade", 0.85, -500, 150)
    brilho = k.escalar(m, "Brilho", 0.35, -500, 250)
    transm = k.escalar(m, "Transmissao", 0.3, -900, 300)
    # Fibra do papel: ruido suave no espaco do mundo (sem textura), clareia/escurece poucos por cento.
    ruido = k.expr(m, u.MaterialExpressionNoise, -900, 0)
    for nome, valor in (("scale", 0.35), ("output_min", 0.9), ("output_max", 1.05), ("levels", 3)):
        try:
            ruido.set_editor_property(nome, valor)
        except Exception as e:
            k.unreal.log_warning("Floricultura: bancada: ruido sem %s (%s)" % (nome, e))
    base = k.operar(m, u.MaterialExpressionMultiply, cor, ruido, -600, -100)
    _ligar(k, base, MP.MP_BASE_COLOR)
    _ligar(k, rug, MP.MP_ROUGHNESS)
    _ligar(k, brilho, MP.MP_SPECULAR)
    if modelo is not None:
        sub = k.operar(m, u.MaterialExpressionMultiply, cor, transm, -600, 300)
        _ligar(k, sub, MP.MP_SUBSURFACE_COLOR)


def _celofane(k, m):
    u = k.unreal
    MP = u.MaterialProperty
    _props(k, m, blend_mode=u.BlendMode.BLEND_TRANSLUCENT, two_sided=True)
    modo = getattr(u.TranslucencyLightingMode, "TLM_SURFACE", None)
    if modo is not None:
        _props(k, m, translucency_lighting_mode=modo)
    cor = k.vetor(m, "Cor", (0.85, 0.93, 0.95, 1), -700, -200)
    opa = k.escalar(m, "Opacidade", 0.2, -900, 100)
    rug = k.escalar(m, "Rugosidade", 0.08, -500, 300)
    brilho = k.escalar(m, "Brilho", 0.9, -500, 400)
    # De lado o filme fica mais visivel (fresnel), de frente quase some.
    fres = k.expr(m, u.MaterialExpressionFresnel, -900, 200)
    try:
        fres.set_editor_property("exponent", 3.0)
    except Exception:
        pass
    mais = k.operar(m, u.MaterialExpressionAdd, opa, k.constante(m, 0.45, -900, 350), -700, 250)
    lerp = k.expr(m, u.MaterialExpressionLinearInterpolate, -450, 150)
    k.MEL.connect_material_expressions(opa, "", lerp, "A")
    k.MEL.connect_material_expressions(mais, "", lerp, "B")
    k.MEL.connect_material_expressions(fres, "", lerp, "Alpha")
    sat = k.expr(m, u.MaterialExpressionSaturate, -250, 150)
    k.MEL.connect_material_expressions(lerp, "", sat, "")
    _ligar(k, cor, MP.MP_BASE_COLOR)
    _ligar(k, sat, MP.MP_OPACITY)
    _ligar(k, rug, MP.MP_ROUGHNESS)
    _ligar(k, brilho, MP.MP_SPECULAR)


def _garantir(k, nome, montar):
    eal = k.eal
    caminho = k.BASE + "/Materiais/" + nome
    if not eal.does_asset_exist(caminho):
        m = k.material(nome, montar)
        if m is not None:
            eal.set_metadata_tag(m, TAG, VERSAO)
            eal.save_asset(caminho)
        return
    m = eal.load_asset(caminho)
    if m is None or eal.get_metadata_tag(m, TAG) == VERSAO:
        return
    k.MEL.delete_all_material_expressions(m)
    montar(m)
    for p in k.USOS:
        try:
            m.set_editor_property(p, True)
        except Exception:
            pass
    erros = k.MEL.recompile_material(m)
    if erros:
        k.unreal.log_error("Floricultura: %s: %s" % (nome, list(erros)))
    eal.set_metadata_tag(m, TAG, VERSAO)
    eal.save_asset(caminho)
    k.log("material da bancada atualizado para a versao %s: %s" % (VERSAO, nome))


def preparar(kit):
    for nome, montar in (("M_PapelBuque", _papel), ("M_Celofane", _celofane)):
        try:
            _garantir(kit, nome, lambda m, f=montar: f(kit, m))
        except Exception as e:
            kit.unreal.log_error("Floricultura: bancada: falha em %s: %s" % (nome, e))
    kit.log("materiais da bancada prontos")
