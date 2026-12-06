# Etapa 3 (agua): materiais de agua criados por codigo no editor (chamado por init_unreal.rodar_etapas).
#   M_AguaGota       gotas e fios d'agua: plano virado para a camera, borda macia, brilho leve.
#   M_AguaNevoa      flocos de nevoa dos microaspersores: bem transparente, alfa por instancia (dado 0), depth fade.
#   M_AguaSuperficie espelho d'agua (chafariz, visor das caixas): fresnel, ondinhas animadas (parametro Ondas), refracao.
#   M_AguaMolhado    mancha de chao/bancada molhada: escura e brilhante, seca pelo parametro Umidade e pelo dado 0.
# Parametros lidos pelo C++ (Agua.cpp): Cor, Opacidade, Brilho, Ondas, Velocidade, Umidade.
# Se mudar um grafo, suba VERSAO: o material existente e refeito (as instancias dinamicas do jogo continuam valendo).

VERSAO = "1"
TAG = "floricultura_agua_versao"
TAU = 6.2832


def _avisar(k, m, nome, e):
    k.unreal.log_warning("Floricultura: agua: %s sem %s (%s)" % (m.get_name(), nome, e))


def _props(k, m, **props):
    for nome, valor in props.items():
        try:
            m.set_editor_property(nome, valor)
        except Exception as e:
            _avisar(k, m, nome, e)


def _translucido(k, m, duas_faces, luz_de_superficie):
    u = k.unreal
    _props(k, m, blend_mode=u.BlendMode.BLEND_TRANSLUCENT, two_sided=duas_faces)
    if luz_de_superficie:
        # Luz por pixel na superficie: da reflexo especular (agua e chao molhado brilham).
        modo = getattr(u.TranslucencyLightingMode, "TLM_SURFACE", None)
        if modo is not None:
            _props(k, m, translucency_lighting_mode=modo)


def _ligar(k, no, propriedade):
    k.MEL.connect_material_property(no, "", propriedade)


def _mul(k, m, a, b, x, y):
    return k.operar(m, k.unreal.MaterialExpressionMultiply, a, b, x, y)


def _somar(k, m, a, b, x, y):
    return k.operar(m, k.unreal.MaterialExpressionAdd, a, b, x, y)


def _unario(k, m, classe, entrada, x, y):
    e = k.expr(m, classe, x, y)
    k.MEL.connect_material_expressions(entrada, "", e, "")
    return e


def _seno(k, m, entrada, x, y):
    e = k.expr(m, k.unreal.MaterialExpressionSine, x, y)
    e.set_editor_property("period", TAU)
    k.MEL.connect_material_expressions(entrada, "", e, "")
    return e


def _disco(k, m, x, y):
    # 1 no centro do plano, 0 na borda (circulo inscrito no quadrado das UVs).
    u = k.unreal
    uv = k.expr(m, u.MaterialExpressionTextureCoordinate, x, y)
    meio = k.expr(m, u.MaterialExpressionConstant2Vector, x, y + 120)
    meio.set_editor_property("r", 0.5)
    meio.set_editor_property("g", 0.5)
    dist = k.operar(m, u.MaterialExpressionDistance, uv, meio, x + 180, y)
    dobro = _mul(k, m, dist, k.constante(m, 2.0, x + 180, y + 120), x + 340, y)
    inv = _unario(k, m, u.MaterialExpressionOneMinus, dobro, x + 500, y)
    return _unario(k, m, u.MaterialExpressionSaturate, inv, x + 640, y)


def _dado(k, m, x, y):
    # Dado 0 da instancia (escrito pelo C++); sem dado vale 1.
    e = k.expr(m, k.unreal.MaterialExpressionPerInstanceCustomData, x, y)
    e.set_editor_property("data_index", 0)
    try:
        e.set_editor_property("const_default_value", 1.0)
    except Exception as erro:
        _avisar(k, m, "const_default_value", erro)
    return e


def _mundo_xyz(k, m, x, y):
    wp = k.expr(m, k.unreal.MaterialExpressionWorldPosition, x, y)
    return (k.mascara(m, wp, "r", x + 160, y), k.mascara(m, wp, "g", x + 160, y + 90), k.mascara(m, wp, "b", x + 160, y + 180))


def _gota(k, m):
    u = k.unreal
    P = u.MaterialProperty
    _translucido(k, m, True, False)
    _props(k, m, enable_responsive_aa=True)
    cor = k.vetor(m, "Cor", (0.75, 0.88, 1.0, 1), -900, -300)
    opa = k.escalar(m, "Opacidade", 0.6, -900, 0)
    brilho = k.escalar(m, "Brilho", 0.35, -900, -150)
    disco = _disco(k, m, -1700, 250)
    macio = _mul(k, m, disco, disco, -800, 250)
    alfa = _mul(k, m, opa, macio, -500, 100)
    emis = _mul(k, m, cor, brilho, -500, -200)
    _ligar(k, cor, P.MP_BASE_COLOR)
    _ligar(k, emis, P.MP_EMISSIVE_COLOR)
    _ligar(k, alfa, P.MP_OPACITY)
    _ligar(k, k.constante(m, 0.1, -500, 300), P.MP_ROUGHNESS)
    _ligar(k, k.constante(m, 1.0, -500, 400), P.MP_SPECULAR)


def _nevoa(k, m):
    u = k.unreal
    P = u.MaterialProperty
    _translucido(k, m, True, False)
    _props(k, m, enable_responsive_aa=True)
    cor = k.vetor(m, "Cor", (0.88, 0.93, 1.0, 1), -900, -300)
    opa = k.escalar(m, "Opacidade", 0.14, -900, 0)
    brilho = k.escalar(m, "Brilho", 0.25, -900, -150)
    disco = _disco(k, m, -1700, 250)
    macio = _mul(k, m, disco, disco, -800, 250)
    alfa = _mul(k, m, _mul(k, m, opa, macio, -650, 100), _dado(k, m, -800, 450), -500, 150)
    # Depth fade: o floco some suave onde encosta nas plantas e nas bancadas (sem corte reto).
    saida = alfa
    try:
        df = k.expr(m, u.MaterialExpressionDepthFade, -300, 150)
        try:
            df.set_editor_property("fade_distance_default", 35.0)
        except Exception as e:
            _avisar(k, m, "fade_distance_default", e)
        if k.MEL.connect_material_expressions(alfa, "", df, "Opacity") or k.MEL.connect_material_expressions(alfa, "", df, "InOpacity"):
            saida = df
    except Exception as e:
        _avisar(k, m, "DepthFade", e)
    emis = _mul(k, m, cor, brilho, -500, -200)
    _ligar(k, cor, P.MP_BASE_COLOR)
    _ligar(k, emis, P.MP_EMISSIVE_COLOR)
    _ligar(k, saida, P.MP_OPACITY)
    _ligar(k, k.constante(m, 1.0, -500, 300), P.MP_ROUGHNESS)


def _molhado(k, m):
    u = k.unreal
    P = u.MaterialProperty
    _translucido(k, m, False, True)
    cor = k.vetor(m, "Cor", (0.035, 0.025, 0.015, 1), -900, -300)
    opa = k.escalar(m, "Opacidade", 0.5, -900, 0)
    umid = k.escalar(m, "Umidade", 1.0, -900, 100)
    secar = _unario(k, m, u.MaterialExpressionSaturate, _mul(k, m, umid, _dado(k, m, -900, 200), -700, 150), -550, 150)
    # Borda irregular: disco das UVs mais uma ondulacao pela posicao no mundo (barata, sem textura).
    disco = _disco(k, m, -1900, 500)
    wx, wy, _wz = _mundo_xyz(k, m, -1900, 800)
    s1 = _seno(k, m, _mul(k, m, wx, k.constante(m, 0.031, -1600, 900), -1450, 800), -1300, 800)
    s2 = _seno(k, m, _somar(k, m, _mul(k, m, wy, k.constante(m, 0.043, -1600, 1000), -1450, 900), k.constante(m, 1.7, -1450, 1000), -1300, 900), -1150, 900)
    onda = _mul(k, m, s1, s2, -1000, 850)
    forma = _somar(k, m, _mul(k, m, disco, k.constante(m, 2.2, -1050, 600), -900, 500), _mul(k, m, onda, k.constante(m, 0.35, -900, 950), -800, 850), -700, 600)
    forma = k.operar(m, u.MaterialExpressionSubtract, forma, k.constante(m, 0.25, -650, 700), -550, 600)
    forma = _unario(k, m, u.MaterialExpressionSaturate, forma, -420, 600)
    alfa = _mul(k, m, _mul(k, m, opa, secar, -400, 100), forma, -250, 300)
    _ligar(k, cor, P.MP_BASE_COLOR)
    _ligar(k, alfa, P.MP_OPACITY)
    _ligar(k, k.constante(m, 0.12, -250, 450), P.MP_ROUGHNESS)
    _ligar(k, k.constante(m, 0.9, -250, 550), P.MP_SPECULAR)


def _superficie(k, m):
    u = k.unreal
    P = u.MaterialProperty
    _translucido(k, m, False, True)
    cor = k.vetor(m, "Cor", (0.10, 0.30, 0.36, 1), -900, -400)
    opa = k.escalar(m, "Opacidade", 0.6, -900, -100)
    ondas = k.escalar(m, "Ondas", 0.2, -900, 700)
    vel = k.escalar(m, "Velocidade", 1.0, -1900, 1300)
    # Mais opaca de lado (fresnel), quase transparente olhando de cima: le o fundo do chafariz.
    fres = k.expr(m, u.MaterialExpressionFresnel, -900, 0)
    try:
        fres.set_editor_property("exponent", 4.0)
        fres.set_editor_property("base_reflect_fraction", 0.04)
    except Exception as e:
        _avisar(k, m, "fresnel", e)
    lerp = k.expr(m, u.MaterialExpressionLinearInterpolate, -700, 0)
    k.MEL.connect_material_expressions(k.constante(m, 0.6, -900, 100), "", lerp, "A")
    k.MEL.connect_material_expressions(k.constante(m, 1.0, -900, 180), "", lerp, "B")
    k.MEL.connect_material_expressions(fres, "", lerp, "Alpha")
    alfa = _mul(k, m, opa, lerp, -500, -50)
    # Ondinhas: normal inclinada por senos da posicao e do tempo (a parte em z faz fios descendo em paredes de agua).
    wx, wy, wz = _mundo_xyz(k, m, -2300, 800)
    t = _mul(k, m, k.expr(m, u.MaterialExpressionTime, -1900, 1200), vel, -1750, 1250)

    def termo(coord, freq, vt, fase, x, y):
        arg = _somar(k, m, _mul(k, m, coord, k.constante(m, freq, x - 150, y + 60), x, y),
                     _mul(k, m, t, k.constante(m, vt, x - 150, y + 140), x, y + 90), x + 150, y)
        if fase:
            arg = _somar(k, m, arg, k.constante(m, fase, x + 150, y + 90), x + 300, y)
        return _seno(k, m, arg, x + 450, y)

    nx = _somar(k, m, termo(wx, 0.045, 1.3, 0.0, -1600, 700),
                _mul(k, m, termo(_somar(k, m, wx, wy, -1750, 900), 0.09, -2.1, 0.0, -1600, 900), k.constante(m, 0.6, -1000, 1000), -900, 900), -750, 750)
    ny = _somar(k, m, termo(wy, 0.05, -1.6, 0.7, -1600, 1100),
                _mul(k, m, termo(wz, 0.25, 6.0, 0.0, -1600, 1300), k.constante(m, 0.8, -1000, 1400), -900, 1300), -750, 1150)
    xy = k.operar(m, u.MaterialExpressionAppendVector, _mul(k, m, nx, ondas, -600, 750), _mul(k, m, ny, ondas, -600, 1150), -450, 900)
    normal = k.operar(m, u.MaterialExpressionAppendVector, xy, k.constante(m, 1.0, -450, 1050), -300, 900)
    emis = _mul(k, m, cor, k.constante(m, 0.05, -700, -250), -500, -300)
    _ligar(k, cor, P.MP_BASE_COLOR)
    _ligar(k, emis, P.MP_EMISSIVE_COLOR)
    _ligar(k, alfa, P.MP_OPACITY)
    _ligar(k, normal, P.MP_NORMAL)
    _ligar(k, k.constante(m, 0.04, -300, 300), P.MP_ROUGHNESS)
    _ligar(k, k.constante(m, 1.0, -300, 380), P.MP_SPECULAR)
    # Refracao leve (indice da agua um pouco abaixo de 1,33 para nao distorcer demais). Opcional: se a
    # versao da engine nao aceitar, o material fica sem refracao e o resto continua igual.
    try:
        modo = getattr(u.RefractionMode, "RM_INDEX_OF_REFRACTION", None)
        if modo is not None:
            for nome in ("refraction_method", "refraction_mode"):
                try:
                    m.set_editor_property(nome, modo)
                    break
                except Exception:
                    pass
        _ligar(k, k.constante(m, 1.12, -300, 460), P.MP_REFRACTION)
    except Exception as e:
        _avisar(k, m, "refracao", e)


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
    k.log("material de agua atualizado para a versao %s: %s" % (VERSAO, nome))


def preparar(kit):
    for nome, montar in (("M_AguaGota", _gota), ("M_AguaNevoa", _nevoa),
                         ("M_AguaSuperficie", _superficie), ("M_AguaMolhado", _molhado)):
        try:
            _garantir(kit, nome, lambda m, f=montar: f(kit, m))
        except Exception as e:
            kit.unreal.log_error("Floricultura: agua: falha em %s: %s" % (nome, e))
    kit.log("materiais de agua prontos")
