# Etapa 5 (estufas): materiais proprios das estufas (chamado por init_unreal.rodar_etapas).
#   M_EstFilme  filme agricola difusor (e tela aluminizada): translucido, duas faces, brilho especular leve,
#               mais opaco de lado (fresnel) e um pouco de luz espalhada (o filme "acende" com o sol).
#               Parametros: Cor, Opacidade, Brilho (especular), Rugosidade, Difusao (emissivo fraco).
#   M_EstTela   tela soldada galvanizada (tampo das bancadas): mascarada, fios desenhados pela posicao no
#               mundo (sem textura e sem esticar), vira superficie cheia ao longe para nao cintilar.
#               Parametros: Cor, Rugosidade, Metalico, Passo (cm), Fio (fracao do passo), Longe (cm).
# Se mudar um grafo, suba VERSAO: o material existente e refeito (as instancias dinamicas continuam valendo).

VERSAO = "1"
TAG = "floricultura_estufas_versao"


def _avisar(k, m, nome, e):
    k.unreal.log_warning("Floricultura: estufas: %s sem %s (%s)" % (m.get_name(), nome, e))


def _props(k, m, **props):
    for nome, valor in props.items():
        try:
            m.set_editor_property(nome, valor)
        except Exception as e:
            _avisar(k, m, nome, e)


def _ligar(k, no, propriedade):
    k.MEL.connect_material_property(no, "", propriedade)


def _mul(k, m, a, b, x, y):
    return k.operar(m, k.unreal.MaterialExpressionMultiply, a, b, x, y)


def _somar(k, m, a, b, x, y):
    return k.operar(m, k.unreal.MaterialExpressionAdd, a, b, x, y)


def _menos(k, m, a, b, x, y):
    return k.operar(m, k.unreal.MaterialExpressionSubtract, a, b, x, y)


def _maior(k, m, a, b, x, y):
    return k.operar(m, k.unreal.MaterialExpressionMax, a, b, x, y)


def _unario(k, m, classe, entrada, x, y):
    e = k.expr(m, classe, x, y)
    k.MEL.connect_material_expressions(entrada, "", e, "")
    return e


def _filme(k, m):
    u = k.unreal
    P = u.MaterialProperty
    _props(k, m, blend_mode=u.BlendMode.BLEND_TRANSLUCENT, two_sided=True)
    # Luz por pixel na superficie: o sol faz um brilho especular suave no filme (como o polietileno real).
    for nome in ("TLM_SURFACE_PER_PIXEL_LIGHTING", "TLM_SURFACE"):
        modo = getattr(u.TranslucencyLightingMode, nome, None)
        if modo is not None:
            try:
                m.set_editor_property("translucency_lighting_mode", modo)
                break
            except Exception as e:
                _avisar(k, m, nome, e)
    cor = k.vetor(m, "Cor", (0.95, 0.96, 0.94, 1), -900, -300)
    opa = k.escalar(m, "Opacidade", 0.42, -900, 0)
    brilho = k.escalar(m, "Brilho", 0.6, -900, 300)
    rug = k.escalar(m, "Rugosidade", 0.3, -900, 400)
    dif = k.escalar(m, "Difusao", 0.05, -900, -150)
    # Mais opaco olhando de lado (fresnel): o filme parece uma pele leitosa, nao um vidro.
    fres = k.expr(m, u.MaterialExpressionFresnel, -900, 150)
    try:
        fres.set_editor_property("exponent", 3.0)
        fres.set_editor_property("base_reflect_fraction", 0.08)
    except Exception as e:
        _avisar(k, m, "fresnel", e)
    fator = _somar(k, m, k.constante(m, 1.0, -700, 200), _mul(k, m, fres, k.constante(m, 0.8, -700, 300), -550, 200), -400, 150)
    alfa = _unario(k, m, u.MaterialExpressionSaturate, _mul(k, m, opa, fator, -250, 50), -100, 50)
    emis = _mul(k, m, cor, dif, -400, -250)
    _ligar(k, cor, P.MP_BASE_COLOR)
    _ligar(k, emis, P.MP_EMISSIVE_COLOR)
    _ligar(k, alfa, P.MP_OPACITY)
    _ligar(k, rug, P.MP_ROUGHNESS)
    _ligar(k, brilho, P.MP_SPECULAR)


def _linha(k, m, coord, passo, limiar, x, y):
    # 1 em cima de um fio (perto de cada multiplo do passo), 0 no furo.
    u = k.unreal
    div = k.operar(m, u.MaterialExpressionDivide, coord, passo, x, y)
    fr = _unario(k, m, u.MaterialExpressionFrac, div, x + 150, y)
    centro = _menos(k, m, fr, k.constante(m, 0.5, x + 150, y + 90), x + 300, y)
    dist = _mul(k, m, _unario(k, m, u.MaterialExpressionAbs, centro, x + 450, y), k.constante(m, 2.0, x + 450, y + 90), x + 600, y)
    duro = _mul(k, m, _menos(k, m, dist, limiar, x + 750, y), k.constante(m, 400.0, x + 750, y + 90), x + 900, y)
    return _unario(k, m, u.MaterialExpressionSaturate, duro, x + 1050, y)


def _tela(k, m):
    u = k.unreal
    P = u.MaterialProperty
    _props(k, m, blend_mode=u.BlendMode.BLEND_MASKED, two_sided=True, opacity_mask_clip_value=0.5)
    cor = k.vetor(m, "Cor", (0.62, 0.64, 0.62, 1), -500, -500)
    rug = k.escalar(m, "Rugosidade", 0.45, -500, -350)
    met = k.escalar(m, "Metalico", 0.7, -500, -250)
    passo = k.escalar(m, "Passo", 5.0, -2600, 0)
    fio = k.escalar(m, "Fio", 0.14, -2600, 100)
    longe = k.escalar(m, "Longe", 900.0, -2600, 900)
    limiar = _unario(k, m, u.MaterialExpressionOneMinus, fio, -2400, 100)
    wp = k.expr(m, u.MaterialExpressionWorldPosition, -2600, 300)
    wx = k.mascara(m, wp, "r", -2400, 250)
    wy = k.mascara(m, wp, "g", -2400, 350)
    wz = k.mascara(m, wp, "b", -2400, 450)
    lx = _linha(k, m, wx, passo, limiar, -2200, 200)
    ly = _linha(k, m, wy, passo, limiar, -2200, 400)
    lz = _linha(k, m, wz, passo, limiar, -2200, 600)
    # Cada face usa o plano dela (tampo: x e y; laterais: com z), escolhido pela normal.
    gxy = _maior(k, m, lx, ly, -1000, 200)
    gyz = _maior(k, m, ly, lz, -1000, 400)
    gxz = _maior(k, m, lx, lz, -1000, 600)
    nrm = _unario(k, m, u.MaterialExpressionAbs, k.expr(m, u.MaterialExpressionVertexNormalWS, -1200, 800), -1050, 800)
    nx = k.mascara(m, nrm, "r", -900, 750)
    ny = k.mascara(m, nrm, "g", -900, 850)
    nz = k.mascara(m, nrm, "b", -900, 950)
    g = _somar(k, m, _somar(k, m, _mul(k, m, gxy, nz, -750, 200), _mul(k, m, gyz, nx, -750, 400), -600, 300), _mul(k, m, gxz, ny, -750, 600), -450, 400)
    # Longe da camera a tela vira superficie cheia e mais escura (media dos fios e furos): sem moire.
    prof = k.expr(m, u.MaterialExpressionPixelDepth, -1000, 1000)
    fade = _unario(k, m, u.MaterialExpressionSaturate, k.operar(m, u.MaterialExpressionDivide, _menos(k, m, prof, longe, -850, 1000), longe, -700, 1000), -550, 1000)
    masc = _maior(k, m, g, fade, -300, 500)
    escurece = k.expr(m, u.MaterialExpressionLinearInterpolate, -350, -500)
    k.MEL.connect_material_expressions(k.constante(m, 1.0, -500, -600), "", escurece, "A")
    k.MEL.connect_material_expressions(k.constante(m, 0.6, -500, -650), "", escurece, "B")
    k.MEL.connect_material_expressions(fade, "", escurece, "Alpha")
    base = _mul(k, m, cor, escurece, -200, -500)
    _ligar(k, base, P.MP_BASE_COLOR)
    _ligar(k, met, P.MP_METALLIC)
    _ligar(k, rug, P.MP_ROUGHNESS)
    _ligar(k, masc, P.MP_OPACITY_MASK)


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
    k.log("material das estufas atualizado para a versao %s: %s" % (VERSAO, nome))


def preparar(kit):
    for nome, montar in (("M_EstFilme", _filme), ("M_EstTela", _tela)):
        try:
            _garantir(kit, nome, lambda m, f=montar: f(kit, m))
        except Exception as e:
            kit.unreal.log_error("Floricultura: estufas: falha em %s: %s" % (nome, e))
    kit.log("materiais das estufas prontos")
