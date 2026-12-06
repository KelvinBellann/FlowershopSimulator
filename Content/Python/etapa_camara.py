# Etapa da camara fria (deposito, agente CAMARA): material proprio (chamado por init_unreal.rodar_etapas).
#   M_CamaraNevoa  nevoa fria barata: ar frio saindo do evaporador e escorrendo pela porta aberta.
#                  Plano translucido iluminado (pega a luz da sala), duas faces, borda macia, desenho que anda
#                  sozinho pelo tempo (sem Tick no C++), some de lado (plano visto de quina), perto da camera e
#                  onde encosta em outra superficie (depth fade). Sem textura.
#                  Parametros lidos pelo C++ (Deposito.cpp): Cor, Opacidade, Brilho, Velocidade.
# As tiras de PVC e as prateleiras aramadas usam M_EstFilme e M_EstTela (etapa_estufas.py), com parametros proprios.
# Se mudar o grafo, suba VERSAO: o material existente e refeito (as instancias dinamicas do jogo continuam valendo).

VERSAO = "1"
TAG = "floricultura_camara_versao"


def _avisar(k, m, nome, e):
    k.unreal.log_warning("Floricultura: camara: %s sem %s (%s)" % (m.get_name(), nome, e))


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


def _unario(k, m, classe, entrada, x, y):
    e = k.expr(m, classe, x, y)
    k.MEL.connect_material_expressions(entrada, "", e, "")
    return e


def _seno(k, m, entrada, x, y):
    # Periodo 1: sin(2*pi*entrada).
    e = k.expr(m, k.unreal.MaterialExpressionSine, x, y)
    try:
        e.set_editor_property("period", 1.0)
    except Exception as erro:
        _avisar(k, m, "period", erro)
    k.MEL.connect_material_expressions(entrada, "", e, "")
    return e


def _onda(k, m, coord, freq, tempo, vel, fase, x, y):
    # sin(2*pi*(coord*freq + tempo*vel + fase))
    arg = _somar(k, m, _mul(k, m, coord, k.constante(m, freq, x - 150, y + 60), x, y),
                 _mul(k, m, tempo, k.constante(m, vel, x - 150, y + 140), x, y + 90), x + 150, y)
    arg = _somar(k, m, arg, fase, x + 300, y)
    return _seno(k, m, arg, x + 450, y)


def _nevoa(k, m):
    u = k.unreal
    P = u.MaterialProperty
    _props(k, m, blend_mode=u.BlendMode.BLEND_TRANSLUCENT, two_sided=True)
    _props(k, m, enable_responsive_aa=True)
    cor = k.vetor(m, "Cor", (0.90, 0.95, 1.0, 1), -900, -400)
    opa = k.escalar(m, "Opacidade", 0.12, -900, -50)
    brilho = k.escalar(m, "Brilho", 0.08, -900, -250)
    vel = k.escalar(m, "Velocidade", 1.0, -2600, 700)

    # Borda macia: sin(pi*u) * sin(pi*v) (0 nas quatro bordas do plano, 1 no meio).
    uv = k.expr(m, u.MaterialExpressionTextureCoordinate, -2600, 200)
    cu = k.mascara(m, uv, "r", -2400, 150)
    cv = k.mascara(m, uv, "g", -2400, 300)
    meia = k.constante(m, 0.5, -2400, 420)
    borda = _mul(k, m, _seno(k, m, _mul(k, m, cu, meia, -2250, 150), -2100, 150),
                 _seno(k, m, _mul(k, m, cv, meia, -2250, 300), -2100, 300), -1900, 200)

    # Desenho que anda: tres ondas cruzadas com o tempo e uma fase pela posicao (cada plano fica diferente).
    t = _mul(k, m, k.expr(m, u.MaterialExpressionTime, -2600, 800), vel, -2400, 800)
    wp = k.expr(m, u.MaterialExpressionWorldPosition, -2600, 1000)
    fase = _mul(k, m, _somar(k, m, k.mascara(m, wp, "r", -2400, 1000), k.mascara(m, wp, "g", -2400, 1100), -2250, 1000),
                k.constante(m, 0.004, -2250, 1150), -2100, 1000)
    o1 = _onda(k, m, cu, 1.7, t, 0.06, fase, -1900, 500)
    o2 = _onda(k, m, cv, 1.3, t, -0.09, _somar(k, m, fase, k.constante(m, 0.31, -2100, 1250), -1950, 1200), -1900, 700)
    o3 = _onda(k, m, _somar(k, m, cu, cv, -2100, 900), 2.9, t, 0.13, k.constante(m, 0.0, -2100, 1400), -1900, 900)
    soma = _somar(k, m, _somar(k, m, _mul(k, m, o1, k.constante(m, 0.22, -1300, 550), -1150, 550),
                               _mul(k, m, o2, k.constante(m, 0.18, -1300, 750), -1150, 750), -1000, 650),
                  _mul(k, m, o3, k.constante(m, 0.10, -1300, 950), -1150, 950), -850, 750)
    ruido = _unario(k, m, u.MaterialExpressionSaturate, _somar(k, m, soma, k.constante(m, 0.5, -850, 900), -700, 750), -550, 750)

    # Some com o plano de quina: |camera . normal| (duas faces, por isso o modulo).
    vista = _unario(k, m, u.MaterialExpressionAbs,
                    k.operar(m, u.MaterialExpressionDotProduct, k.expr(m, u.MaterialExpressionCameraVectorWS, -1300, 1150),
                             k.expr(m, u.MaterialExpressionVertexNormalWS, -1300, 1250), -1150, 1150), -1000, 1150)
    vista = _unario(k, m, u.MaterialExpressionSaturate, _mul(k, m, vista, k.constante(m, 1.6, -900, 1250), -850, 1150), -700, 1150)

    alfa = _mul(k, m, _mul(k, m, _mul(k, m, opa, borda, -700, 100), ruido, -550, 300), vista, -400, 400)

    # Depth fade: some suave onde encosta no chao, na parede e nos baldes (nada de corte reto).
    saida = alfa
    try:
        df = k.expr(m, u.MaterialExpressionDepthFade, -250, 400)
        try:
            df.set_editor_property("fade_distance_default", 30.0)
        except Exception as e:
            _avisar(k, m, "fade_distance_default", e)
        if k.MEL.connect_material_expressions(alfa, "", df, "Opacity") or k.MEL.connect_material_expressions(alfa, "", df, "InOpacity"):
            saida = df
    except Exception as e:
        _avisar(k, m, "DepthFade", e)
    # Some perto da camera (o jogador atravessa a nevoa sem um plano grudado no rosto).
    try:
        cdf = k.expr(m, u.MaterialExpressionCameraDepthFade, -250, 600)
        try:
            cdf.set_editor_property("fade_length_default", 80.0)
            cdf.set_editor_property("fade_offset_default", 15.0)
        except Exception as e:
            _avisar(k, m, "camera depth fade", e)
        saida = _mul(k, m, saida, cdf, -100, 500)
    except Exception as e:
        _avisar(k, m, "CameraDepthFade", e)

    emis = _mul(k, m, cor, brilho, -500, -300)
    _ligar(k, cor, P.MP_BASE_COLOR)
    _ligar(k, emis, P.MP_EMISSIVE_COLOR)
    _ligar(k, saida, P.MP_OPACITY)
    _ligar(k, k.constante(m, 1.0, -300, 800), P.MP_ROUGHNESS)
    _ligar(k, k.constante(m, 0.0, -300, 880), P.MP_SPECULAR)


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
    k.log("material da camara atualizado para a versao %s: %s" % (VERSAO, nome))


def preparar(kit):
    try:
        _garantir(kit, "M_CamaraNevoa", lambda m: _nevoa(kit, m))
    except Exception as e:
        kit.unreal.log_error("Floricultura: camara: falha em M_CamaraNevoa: %s" % e)
    kit.log("material da camara fria pronto")
