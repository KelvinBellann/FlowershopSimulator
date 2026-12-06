# Roda sozinho quando o editor da Unreal abre este projeto (plugin de Python).
# Na primeira vez: importa as texturas e as plantas exportadas do jogo (Importar/), cria os materiais
# e liga o Nanite nas plantas. Nas proximas vezes so confere se esta tudo la.
import os
import unreal

BASE = "/Game/Floricultura"
eal = unreal.EditorAssetLibrary
ferramentas = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
ORIGEM = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Importar")


def log(m):
    unreal.log("Floricultura: " + m)


def importar_arquivo(arquivo, destino, nome=None):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", arquivo)
    t.set_editor_property("destination_path", destino)
    # Com Interchange o destination_name e ignorado: o nome vem do arquivo/malha (iguais aqui).
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", True)
    ferramentas.import_asset_tasks([t])
    return [str(p) for p in (t.get_editor_property("imported_object_paths") or [])]


def _assinatura(arq):
    import hashlib
    with open(arq, "rb") as f:
        return hashlib.md5(f.read()).hexdigest()


def _ajustar_textura(t, nome):
    # Atlas de folhas/petalas: normal (_n) e mascaras (_m) sao dados lineares; no albedo, a cobertura do alfa
    # e preservada nos mips (senao petalas finas somem a distancia com o recorte em 0,5).
    # So mexe no que estiver diferente (cada set_editor_property recomprime a textura). Devolve True se mudou.
    quer = {}
    if nome.endswith("_n") and nome[:-2] in ("folhas", "petalas"):
        quer = {"srgb": False, "compression_settings": unreal.TextureCompressionSettings.TC_NORMALMAP}
    elif nome.endswith("_m") and nome[:-2] in ("folhas", "petalas"):
        quer = {"srgb": False, "compression_settings": unreal.TextureCompressionSettings.TC_MASKS}
    elif nome in ("folhas", "petalas"):
        quer = {"srgb": True, "do_scale_mips_for_alpha_coverage": True,
                "alpha_coverage_thresholds": unreal.Vector4(0.0, 0.0, 0.0, 0.5)}
    mudou = False
    for prop, valor in quer.items():
        try:
            atual = t.get_editor_property(prop)
            if prop == "alpha_coverage_thresholds":
                igual = abs(atual.w - valor.w) < 1e-4 and abs(atual.x) + abs(atual.y) + abs(atual.z) < 1e-4
            else:
                igual = atual == valor
            if not igual:
                t.set_editor_property(prop, valor)
                mudou = True
        except Exception as e:
            unreal.log_warning("Floricultura: textura %s sem %s (%s)" % (nome, prop, e))
    return mudou


def textura(nome):
    # Importa a textura de Importar/texturas e reimporta quando o arquivo muda (assinatura md5 no metadado).
    caminho = BASE + "/Texturas/" + nome
    arq = None
    for ext in (".png", ".jpg"):
        a = os.path.join(ORIGEM, "texturas", nome + ext)
        if os.path.exists(a):
            arq = a
            break
    if arq:
        ass = _assinatura(arq)
        existe = eal.does_asset_exist(caminho)
        if not existe or eal.get_metadata_tag(eal.load_asset(caminho), "floricultura_arquivo") != ass:
            importar_arquivo(arq, BASE + "/Texturas", nome)
            if eal.does_asset_exist(caminho):
                t = eal.load_asset(caminho)
                _ajustar_textura(t, nome)
                eal.set_metadata_tag(t, "floricultura_arquivo", ass)
                eal.save_asset(caminho)
                log(("textura reimportada: " if existe else "textura importada: ") + nome)
    if not eal.does_asset_exist(caminho):
        return None
    t = eal.load_asset(caminho)
    if _ajustar_textura(t, nome):    # ex.: alguem reimportou na mao e perdeu o tipo normal/mascara
        eal.save_asset(caminho)
    return t


def expr(m, classe, x, y):
    return MEL.create_material_expression(m, classe, x, y)


def escalar(m, nome, valor, x, y):
    e = expr(m, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", nome)
    e.set_editor_property("default_value", valor)
    return e


def vetor(m, nome, cor, x, y):
    e = expr(m, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", nome)
    e.set_editor_property("default_value", unreal.LinearColor(*cor))
    return e


def material(nome, montar):
    caminho = BASE + "/Materiais/" + nome
    if eal.does_asset_exist(caminho):
        return eal.load_asset(caminho)
    m = ferramentas.create_asset(nome, BASE + "/Materiais", unreal.Material, unreal.MaterialFactoryNew())
    for p in USOS:
        try:
            m.set_editor_property(p, True)
        except Exception:
            pass
    montar(m)
    erros = MEL.recompile_material(m)
    if erros:
        unreal.log_error("Floricultura: %s: %s" % (nome, list(erros)))
    eal.set_metadata_tag(m, "floricultura_versao", VERSAO_PLANTAS)   # recem criado ja esta na versao atual
    eal.save_asset(caminho)
    log("material criado: " + nome)
    return m


USOS = ("used_with_instanced_static_meshes", "used_with_nanite")
VERSAO_MALHAS = "4"   # 2: vaso apoiado no chao; 3: atlas 4 x 8 celulas (UV novo, folhas.png/petalas.png 2048 x 4096); 4: vasos novos + perlita
VERSAO_PLANTAS = "4"   # 2: murcha por instancia (PerInstanceCustomData); 3: vento; 4: folhagem (Two Sided Foliage, normal, mascaras, molhado)


def atualizar_material(nome, montar):
    # Refaz o grafo de um material antigo quando a versao muda (as instancias MI_* continuam valendo).
    caminho = BASE + "/Materiais/" + nome
    if not eal.does_asset_exist(caminho):
        return
    m = eal.load_asset(caminho)
    # Versao numerica: uma etapa (ex.: etapa_flores.py) pode subir a versao do material e assumir o grafo dele.
    try:
        atual = int(eal.get_metadata_tag(m, "floricultura_versao") or 0)
    except ValueError:
        atual = 0
    if atual >= int(VERSAO_PLANTAS):
        return
    MEL.delete_all_material_expressions(m)
    montar(m)
    for p in USOS:
        try:
            m.set_editor_property(p, True)
        except Exception:
            pass
    erros = MEL.recompile_material(m)
    if erros:
        unreal.log_error("Floricultura: %s: %s" % (nome, list(erros)))
    eal.set_metadata_tag(m, "floricultura_versao", VERSAO_PLANTAS)
    eal.save_asset(caminho)
    log("material atualizado para a versao %s: %s" % (VERSAO_PLANTAS, nome))


def garantir_usos(nome):
    # Sem o flag de ISM a engine troca o material pelo padrao (tudo branco/cinza) nos grupos instanciados.
    caminho = BASE + "/Materiais/" + nome
    if not eal.does_asset_exist(caminho):
        return
    m = eal.load_asset(caminho)
    mudou = False
    for p in USOS:
        try:
            if not m.get_editor_property(p):
                m.set_editor_property(p, True)
                mudou = True
        except Exception as e:
            unreal.log_warning("Floricultura: %s sem a propriedade %s (%s)" % (nome, p, e))
    if mudou:
        MEL.recompile_material(m)
        eal.save_asset(caminho)
        log("usos de instancia/Nanite ligados em " + nome)


def m_cor(m):
    m.set_editor_property("two_sided", True)
    cor = vetor(m, "Cor", (0.5, 0.5, 0.5, 1), -400, -100)
    rug = escalar(m, "Rugosidade", 0.85, -400, 100)
    met = escalar(m, "Metalico", 0.0, -400, 200)
    MEL.connect_material_property(cor, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(rug, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)


def m_chao(m):
    # Textura projetada de cima pela posicao no mundo (piso, grama, asfalto), sem esticar.
    tex = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -300, -100)
    tex.set_editor_property("parameter_name", "Textura")
    padrao = textura("grama_cor")
    if padrao:
        tex.set_editor_property("texture", padrao)
    pos = expr(m, unreal.MaterialExpressionWorldPosition, -900, -100)
    masc = expr(m, unreal.MaterialExpressionComponentMask, -750, -100)
    masc.set_editor_property("r", True)
    masc.set_editor_property("g", True)
    masc.set_editor_property("b", False)
    masc.set_editor_property("a", False)
    esc = escalar(m, "Escala", 200.0, -750, 50)
    div = expr(m, unreal.MaterialExpressionDivide, -550, -100)
    MEL.connect_material_expressions(pos, "", masc, "")
    MEL.connect_material_expressions(masc, "", div, "A")
    MEL.connect_material_expressions(esc, "", div, "B")
    MEL.connect_material_expressions(div, "", tex, "UVs")
    cor = vetor(m, "Cor", (1, 1, 1, 1), -300, 150)
    mul = expr(m, unreal.MaterialExpressionMultiply, -100, 0)
    MEL.connect_material_expressions(tex, "RGB", mul, "A")
    MEL.connect_material_expressions(cor, "", mul, "B")
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rug = escalar(m, "Rugosidade", 0.92, -300, 300)
    MEL.connect_material_property(rug, "", unreal.MaterialProperty.MP_ROUGHNESS)


def m_filme(m):
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("two_sided", True)
    cor = vetor(m, "Cor", (0.95, 0.96, 0.94, 1), -400, -100)
    opa = escalar(m, "Opacidade", 0.4, -400, 100)
    rug = escalar(m, "Rugosidade", 0.9, -400, 200)
    MEL.connect_material_property(cor, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(opa, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(rug, "", unreal.MaterialProperty.MP_ROUGHNESS)


def m_emissivo(m):
    cor = vetor(m, "Cor", (1, 1, 1, 1), -400, -100)
    forca = escalar(m, "Forca", 3.0, -400, 100)
    mul = expr(m, unreal.MaterialExpressionMultiply, -200, 0)
    MEL.connect_material_expressions(cor, "", mul, "A")
    MEL.connect_material_expressions(forca, "", mul, "B")
    MEL.connect_material_property(cor, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)


def murcha(m, base, pino, x, y):
    # Murcha por vaso (dado 0 da instancia, escrito pelo jogo): seca, doente ou passada puxa para o marrom.
    dado = expr(m, unreal.MaterialExpressionPerInstanceCustomData, x, y + 250)
    dado.set_editor_property("data_index", 0)
    marrom = expr(m, unreal.MaterialExpressionConstant3Vector, x, y + 400)
    marrom.set_editor_property("constant", unreal.LinearColor(0.16, 0.11, 0.05, 1))
    lerp = expr(m, unreal.MaterialExpressionLinearInterpolate, x + 220, y)
    MEL.connect_material_expressions(base, pino, lerp, "A")
    MEL.connect_material_expressions(marrom, "", lerp, "B")
    MEL.connect_material_expressions(dado, "", lerp, "Alpha")
    return lerp


def constante(m, valor, x, y):
    e = expr(m, unreal.MaterialExpressionConstant, x, y)
    e.set_editor_property("r", valor)
    return e


def mascara(m, entrada, canal, x, y):
    e = expr(m, unreal.MaterialExpressionComponentMask, x, y)
    for c in ("r", "g", "b", "a"):
        e.set_editor_property(c, c == canal)
    MEL.connect_material_expressions(entrada, "", e, "")
    return e


def operar(m, classe, a, b, x, y):
    e = expr(m, classe, x, y)
    MEL.connect_material_expressions(a, "", e, "A")
    MEL.connect_material_expressions(b, "", e, "B")
    return e


def vento(m):
    # Balanco de vento: so a parte alta da planta mexe (altura local do vaso), com fase pela posicao no mundo
    # para os vasos nao balancarem juntos. Amplitude pequena (ate 1,6 cm), o suficiente para dar vida.
    try:
        local = expr(m, unreal.MaterialExpressionLocalPosition, -1500, 700)
    except Exception as e:
        unreal.log_warning("Floricultura: sem LocalPosition, plantas sem vento (%s)" % e)
        return
    altura = mascara(m, local, "b", -1350, 700)
    alt = operar(m, unreal.MaterialExpressionDivide, altura, constante(m, 45.0, -1350, 800), -1200, 700)
    sat = expr(m, unreal.MaterialExpressionSaturate, -1050, 700)
    MEL.connect_material_expressions(alt, "", sat, "")
    mundo = expr(m, unreal.MaterialExpressionWorldPosition, -1500, 950)
    fase = operar(m, unreal.MaterialExpressionAdd, mascara(m, mundo, "r", -1350, 950), mascara(m, mundo, "g", -1350, 1050), -1200, 1000)
    fase = operar(m, unreal.MaterialExpressionMultiply, fase, constante(m, 0.018, -1200, 1100), -1050, 1000)
    tempo = expr(m, unreal.MaterialExpressionTime, -1500, 1200)
    ondas = []
    for i, (vel, mult, classe) in enumerate(((1.6, 1.0, unreal.MaterialExpressionSine), (1.15, 1.7, unreal.MaterialExpressionCosine))):
        y = 1200 + i * 200
        t = operar(m, unreal.MaterialExpressionMultiply, tempo, constante(m, vel, -1350, y + 80), -1200, y)
        f = operar(m, unreal.MaterialExpressionMultiply, fase, constante(m, mult, -1050, y + 80), -900, y + 80)
        arg = operar(m, unreal.MaterialExpressionAdd, t, f, -750, y)
        onda = expr(m, classe, -600, y)
        onda.set_editor_property("period", 6.2832)
        MEL.connect_material_expressions(arg, "", onda, "")
        ondas.append(onda)
    xy = operar(m, unreal.MaterialExpressionAppendVector, ondas[0], ondas[1], -450, 1250)
    xyz = operar(m, unreal.MaterialExpressionAppendVector, xy, constante(m, 0.0, -450, 1350), -300, 1250)
    forca = escalar(m, "Vento", 1.6, -300, 1400)
    amp = operar(m, unreal.MaterialExpressionMultiply, sat, forca, -300, 800)
    wpo = operar(m, unreal.MaterialExpressionMultiply, xyz, amp, -150, 1000)
    MEL.connect_material_property(wpo, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)


def cor_do_vertice(m, x, y):
    # A cor por vertice chega ao shader codificada em sRGB: o gerador grava COLOR_0 linear (glTF) e a Unreal, ao
    # montar a malha, converte para FColor em sRGB, e o no VertexColor devolve esses bytes sem decodificar
    # (cores claras/lavadas, petalas acinzentadas). CorVerticeSRGB = 1 decodifica (pow 2,2); 0 usa direto.
    vc = expr(m, unreal.MaterialExpressionVertexColor, x, y)
    pot = expr(m, unreal.MaterialExpressionPower, x + 180, y + 60)
    MEL.connect_material_expressions(vc, "", pot, "Base")
    MEL.connect_material_expressions(constante(m, 2.2, x, y + 140), "", pot, "Exponent")
    lerp = expr(m, unreal.MaterialExpressionLinearInterpolate, x + 360, y)
    MEL.connect_material_expressions(vc, "", lerp, "A")
    MEL.connect_material_expressions(pot, "", lerp, "B")
    MEL.connect_material_expressions(escalar(m, "CorVerticeSRGB", 1.0, x + 180, y + 200), "", lerp, "Alpha")
    return lerp


def molhado(m, x, y):
    # Dado 1 da instancia (escrito pelo jogo ao regar, seca com o tempo): 0 seco .. 1 encharcado.
    dado = expr(m, unreal.MaterialExpressionPerInstanceCustomData, x, y)
    dado.set_editor_property("data_index", 1)
    sat = expr(m, unreal.MaterialExpressionSaturate, x + 200, y)
    MEL.connect_material_expressions(dado, "", sat, "")
    return sat


GOTAS_HLSL = r"""
// Gotinhas de agua procedurais no UV do atlas (sem textura). Saida: xy = normal da gota (espaco tangente),
// z = componente normal, w = mascara da gota. Celulas quadradas no atlas 2048 x 4096 (V vale o dobro).
float2 p = UV * float2(Escala, Escala * 2.0);
float2 i0 = floor(p);
float2 f0 = frac(p);
float melhor = 0.0;
float2 nn = float2(0.0, 0.0);
for (int y = -1; y <= 1; y++)
{
    for (int x = -1; x <= 1; x++)
    {
        float2 g = float2(x, y);
        float2 cc = i0 + g;
        float h1 = frac(sin(dot(cc, float2(127.1, 311.7))) * 43758.5453);
        float h2 = frac(sin(dot(cc, float2(269.5, 183.3))) * 43758.5453);
        float h3 = frac(sin(dot(cc, float2(419.2, 371.9))) * 43758.5453);
        float tem = step(h3, Densidade);
        float2 o = g + 0.2 + 0.6 * float2(h1, h2) - f0;
        float raio = 0.12 + 0.2 * frac(h3 * 7.31);
        float d = length(o) / raio;
        float v = tem * saturate(1.0 - d);
        if (v > melhor)
        {
            melhor = v;
            nn = -o / raio;
        }
    }
}
float masc = smoothstep(0.0, 0.12, melhor);
nn *= masc;
return float4(nn * 0.85, sqrt(saturate(1.0 - dot(nn, nn) * 0.72)), masc);
"""


def gotas(m, molh, x, y):
    # Custom node com as gotinhas; devolve (normal xyz, mascara) ou None se a API recusar.
    try:
        cus = expr(m, unreal.MaterialExpressionCustom, x, y)
        cus.set_editor_property("code", GOTAS_HLSL)
        cus.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
        cus.set_editor_property("description", "Gotas")
        entradas = []
        for n in ("UV", "Escala", "Densidade"):
            ci = unreal.CustomInput()
            ci.set_editor_property("input_name", n)
            entradas.append(ci)
        cus.set_editor_property("inputs", entradas)
        uv = expr(m, unreal.MaterialExpressionTextureCoordinate, x - 300, y)
        MEL.connect_material_expressions(uv, "", cus, "UV")
        MEL.connect_material_expressions(escalar(m, "GotasEscala", 64.0, x - 300, y + 100), "", cus, "Escala")
        # Quanto mais seca, menos gotas (densidade cai junto com o dado de molhado).
        dens = operar(m, unreal.MaterialExpressionMultiply, molh, escalar(m, "GotasDensidade", 0.45, x - 450, y + 260),
                      x - 300, y + 200)
        MEL.connect_material_expressions(dens, "", cus, "Densidade")
        nrm = expr(m, unreal.MaterialExpressionComponentMask, x + 250, y)
        for c in ("r", "g", "b", "a"):
            nrm.set_editor_property(c, c != "a")
        MEL.connect_material_expressions(cus, "", nrm, "")
        masc = mascara(m, cus, "a", x + 250, y + 120)
        return nrm, masc
    except Exception as e:
        unreal.log_warning("Floricultura: gotas de agua desligadas (%s)" % e)
        return None


def m_folhagem(m):
    # Folhas e petalas: cartoes do atlas (alfa recortado, duas faces) com shading model Two Sided Foliage
    # (luz atravessa a lamina: Subsurface Color = transmissao), normal e mascaras do atlas
    # (R rugosidade, G transmissao, B aveludado), murcha (dado 0), molhado (dado 1) e vento (WPO).
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    try:
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    except Exception as e:
        unreal.log_warning("Floricultura: sem Two Sided Foliage (%s)" % e)

    def amostra(nome_param, padrao, tipo, x, y):
        t = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
        t.set_editor_property("parameter_name", nome_param)
        if tipo is not None:
            t.set_editor_property("sampler_type", tipo)
        tx = textura(padrao)
        if tx:
            t.set_editor_property("texture", tx)
        return t, tx is not None

    tex, _ = amostra("Textura", "folhas", None, -1400, -400)
    texn, tem_n = amostra("TexturaNormal", "folhas_n", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -1400, 400)
    texm, tem_m = amostra("TexturaMascara", "folhas_m", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -1400, 0)
    if not tem_n:
        MEL.delete_material_expression(m, texn)
    if not tem_m:
        MEL.delete_material_expression(m, texm)

    molh = molhado(m, -1400, 900)
    gt = gotas(m, molh, -900, 1100)

    # ---- cor: atlas x cor do vertice, murcha, aveludado, molhado escurece
    vc = cor_do_vertice(m, -1400, -200)
    cor = operar(m, unreal.MaterialExpressionMultiply, tex, vc, -900, -300)
    MEL.connect_material_expressions(tex, "RGB", cor, "A")
    cor = murcha(m, cor, "", -750, -300)
    if tem_m:
        # aveludado (violeta, gerbera, geranio): pelos clareiam a borda vista de lado; a agua assenta os pelos.
        fres = expr(m, unreal.MaterialExpressionFresnel, -900, -600)
        fres.set_editor_property("exponent", 3.0)
        fres.set_editor_property("base_reflect_fraction", 0.0)
        vel = mascara(m, texm, "b", -900, -500)
        seco = expr(m, unreal.MaterialExpressionOneMinus, -900, -700)
        MEL.connect_material_expressions(molh, "", seco, "")
        k = operar(m, unreal.MaterialExpressionMultiply, fres, vel, -700, -600)
        k = operar(m, unreal.MaterialExpressionMultiply, k, seco, -550, -600)
        k = operar(m, unreal.MaterialExpressionMultiply, k, escalar(m, "Aveludado", 0.35, -700, -700), -400, -600)
        brilho = operar(m, unreal.MaterialExpressionAdd, cor, constante(m, 0.06, -550, -450), -400, -450)
        lv = expr(m, unreal.MaterialExpressionLinearInterpolate, -250, -400)
        MEL.connect_material_expressions(cor, "", lv, "A")
        MEL.connect_material_expressions(brilho, "", lv, "B")
        MEL.connect_material_expressions(k, "", lv, "Alpha")
        cor = lv
    escuro = expr(m, unreal.MaterialExpressionLinearInterpolate, -100, -300)
    MEL.connect_material_expressions(constante(m, 1.0, -250, -250), "", escuro, "A")
    MEL.connect_material_expressions(escalar(m, "MolhadoEscurece", 0.62, -250, -150), "", escuro, "B")
    MEL.connect_material_expressions(molh, "", escuro, "Alpha")
    cor_final = operar(m, unreal.MaterialExpressionMultiply, cor, escuro, 50, -300)
    MEL.connect_material_property(cor_final, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(tex, "A", unreal.MaterialProperty.MP_OPACITY_MASK)

    # ---- transmissao (Subsurface Color): a propria cor, filtrada pela espessura da mascara G
    trans = escalar(m, "Transmissao", 0.9, -250, 0)
    if tem_m:
        trans = operar(m, unreal.MaterialExpressionMultiply, mascara(m, texm, "g", -400, 50), trans, -100, 50)
    sss = operar(m, unreal.MaterialExpressionMultiply, cor_final, trans, 200, 0)
    MEL.connect_material_property(sss, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)

    # ---- rugosidade: mascara R; molhado fica liso (filme d'agua) e a gota mais ainda
    rug = mascara(m, texm, "r", -400, 250) if tem_m else escalar(m, "Rugosidade", 0.6, -400, 250)
    rug_m = expr(m, unreal.MaterialExpressionLinearInterpolate, -100, 250)
    MEL.connect_material_expressions(rug, "", rug_m, "A")
    MEL.connect_material_expressions(escalar(m, "RugosidadeMolhado", 0.2, -250, 350), "", rug_m, "B")
    MEL.connect_material_expressions(molh, "", rug_m, "Alpha")
    if gt:
        rg = expr(m, unreal.MaterialExpressionLinearInterpolate, 50, 250)
        MEL.connect_material_expressions(rug_m, "", rg, "A")
        MEL.connect_material_expressions(constante(m, 0.04, -100, 400), "", rg, "B")
        MEL.connect_material_expressions(gt[1], "", rg, "Alpha")
        rug_m = rg
    MEL.connect_material_property(rug_m, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(escalar(m, "Especular", 0.5, 50, 450), "", unreal.MaterialProperty.MP_SPECULAR)

    # ---- normal: atlas (forca ajustavel), gotas por cima quando molhado
    if tem_n:
        plano = expr(m, unreal.MaterialExpressionConstant3Vector, -900, 500)
        plano.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
        nl = expr(m, unreal.MaterialExpressionLinearInterpolate, -700, 450)
        MEL.connect_material_expressions(plano, "", nl, "A")
        MEL.connect_material_expressions(texn, "RGB", nl, "B")
        MEL.connect_material_expressions(escalar(m, "ForcaNormal", 1.0, -900, 650), "", nl, "Alpha")
        normal = nl
    else:
        normal = expr(m, unreal.MaterialExpressionConstant3Vector, -700, 450)
        normal.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
    if gt:
        ng = expr(m, unreal.MaterialExpressionLinearInterpolate, -300, 700)
        MEL.connect_material_expressions(normal, "", ng, "A")
        MEL.connect_material_expressions(gt[0], "", ng, "B")
        MEL.connect_material_expressions(gt[1], "", ng, "Alpha")
        normal = ng
    MEL.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)
    vento(m)


def m_solido(m):
    # Caules, miolos, suculentas e cactos: cor por vertice (decodificada), murcha, molhado e vento.
    m.set_editor_property("two_sided", True)
    vc = cor_do_vertice(m, -900, 0)
    cor = murcha(m, vc, "", -450, 0)
    molh = molhado(m, -900, 500)
    escuro = expr(m, unreal.MaterialExpressionLinearInterpolate, -250, 150)
    MEL.connect_material_expressions(constante(m, 1.0, -400, 150), "", escuro, "A")
    MEL.connect_material_expressions(escalar(m, "MolhadoEscurece", 0.65, -400, 250), "", escuro, "B")
    MEL.connect_material_expressions(molh, "", escuro, "Alpha")
    MEL.connect_material_property(operar(m, unreal.MaterialExpressionMultiply, cor, escuro, -100, 0), "",
                                  unreal.MaterialProperty.MP_BASE_COLOR)
    rug = expr(m, unreal.MaterialExpressionLinearInterpolate, -250, 350)
    MEL.connect_material_expressions(escalar(m, "Rugosidade", 0.55, -400, 350), "", rug, "A")
    MEL.connect_material_expressions(escalar(m, "RugosidadeMolhado", 0.18, -400, 450), "", rug, "B")
    MEL.connect_material_expressions(molh, "", rug, "Alpha")
    MEL.connect_material_property(rug, "", unreal.MaterialProperty.MP_ROUGHNESS)
    vento(m)


def garantir_texturas(mi, texturas):
    # Liga as texturas pedidas numa instancia ja existente (MI_Folha/MI_Petala de versoes antigas nao tinham
    # normal nem mascara).
    mudou = False
    for nome, tx in texturas.items():
        if tx is None:
            continue
        try:
            atual = MEL.get_material_instance_texture_parameter_value(mi, nome)
        except Exception:
            atual = None
        if atual is None or atual.get_path_name() != tx.get_path_name():
            MEL.set_material_instance_texture_parameter_value(mi, nome, tx)
            mudou = True
    if mudou:
        MEL.update_material_instance(mi)
        eal.save_asset(mi.get_path_name().split(".")[0])


def instancia(nome, pai, cor=None, tex=None):
    caminho = BASE + "/Materiais/" + nome
    if eal.does_asset_exist(caminho):
        return eal.load_asset(caminho)
    mi = ferramentas.create_asset(nome, BASE + "/Materiais", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, pai)
    if cor is not None:
        MEL.set_material_instance_vector_parameter_value(mi, "Cor", unreal.LinearColor(*cor))
    if tex is not None:
        MEL.set_material_instance_texture_parameter_value(mi, "Textura", tex)
    MEL.update_material_instance(mi)
    eal.save_asset(caminho)
    return mi


def criar_materiais():
    for nome in ("folhas", "petalas", "folhas_n", "petalas_n", "folhas_m", "petalas_m", "grama_cor", "concreto_cor", "asfalto_cor", "madeira_cor", "terracota_cor",
                 "parede_cor", "piso_cor", "terra_cor", "cascalho_cor", "casca_cor"):
        textura(nome)
    cor = material("M_Cor", m_cor)
    material("M_Chao", m_chao)
    material("M_Filme", m_filme)
    material("M_Emissivo", m_emissivo)
    fol = material("M_Folhagem", m_folhagem)
    sol = material("M_Solido", m_solido)
    for nome in ("M_Cor", "M_Chao", "M_Filme", "M_Emissivo", "M_Folhagem", "M_Solido"):
        garantir_usos(nome)
    atualizar_material("M_Folhagem", m_folhagem)
    atualizar_material("M_Solido", m_solido)
    for mi, k in ((instancia("MI_Folha", fol, tex=textura("folhas")), "folhas"),
                  (instancia("MI_Petala", fol, tex=textura("petalas")), "petalas")):
        garantir_texturas(mi, {"Textura": textura(k), "TexturaNormal": textura(k + "_n"),
                               "TexturaMascara": textura(k + "_m")})
    mats = {
        "folha": instancia("MI_Folha", fol, tex=textura("folhas")),
        "petala": instancia("MI_Petala", fol, tex=textura("petalas")),
        "solido": sol,
        "terra": instancia("MI_Terra", cor, cor=(0.08, 0.05, 0.03, 1)),
        "vaso_preto": instancia("MI_Vaso_Preto", cor, cor=(0.012, 0.012, 0.012, 1)),
        "vaso_terracota": instancia("MI_Vaso_Terracota", cor, cor=(0.45, 0.16, 0.07, 1)),
        "vaso_branco": instancia("MI_Vaso_Branco", cor, cor=(0.86, 0.85, 0.82, 1)),
        "vaso_cuia": instancia("MI_Vaso_Cuia", cor, cor=(0.3, 0.2, 0.12, 1)),
        "vaso_bandeja": instancia("MI_Vaso_Bandeja", cor, cor=(0.04, 0.025, 0.02, 1)),
    }
    return mats


def material_do_slot(nome_slot, mats):
    n = nome_slot.lower()
    for chave in ("vaso_terracota", "vaso_branco", "vaso_cuia", "vaso_bandeja", "vaso_preto", "petala", "folha", "solido", "terra"):
        if chave in n:
            return mats[chave]
    unreal.log_warning("Floricultura: slot sem material conhecido: " + nome_slot)
    return mats["solido"]


def importar_plantas(mats):
    pasta = os.path.join(ORIGEM, "plantas")
    if not os.path.isdir(pasta):
        return
    arquivos = sorted(f for f in os.listdir(pasta) if f.endswith(".glb"))
    # Malhas de versao antiga (ate a 1 o vaso flutuava 13 cm acima do apoio) sao apagadas e reimportadas.
    for f in arquivos:
        c = BASE + "/Plantas/" + f[:-4]
        if eal.does_asset_exist(c) and eal.get_metadata_tag(eal.load_asset(c), "floricultura_malha") != VERSAO_MALHAS:
            eal.delete_asset(c)
    faltando = [f for f in arquivos if not eal.does_asset_exist(BASE + "/Plantas/" + f[:-4])]
    if not faltando:
        log("plantas ja importadas (%d)" % len(arquivos))
        return
    with unreal.ScopedSlowTask(len(faltando), "Floricultura: importando plantas do jogo") as tarefa:
        tarefa.make_dialog(True)
        for f in faltando:
            if tarefa.should_cancel():
                break
            nome = f[:-4]
            tarefa.enter_progress_frame(1, "Planta " + nome)
            temp = BASE + "/Importados/" + nome
            caminhos = importar_arquivo(os.path.join(pasta, f), temp, nome)
            malha = None
            for c in caminhos + list(eal.list_assets(temp, recursive=True)):
                a = eal.load_asset(str(c).split(".")[0]) if eal.does_asset_exist(str(c).split(".")[0]) else None
                if isinstance(a, unreal.StaticMesh):
                    malha = a
                    break
            if malha is None:
                unreal.log_warning("Floricultura: nao achei a malha de " + nome)
                continue
            destino = BASE + "/Plantas/" + nome
            atual = malha.get_path_name().split(".")[0]
            if atual != destino:
                eal.rename_asset(atual, destino)
                malha = eal.load_asset(destino)
            slots = malha.get_editor_property("static_materials")
            for i, s in enumerate(slots):
                mi = s.get_editor_property("material_interface")
                chave = str(s.get_editor_property("material_slot_name")) + " " + (mi.get_name() if mi else "")
                malha.set_material(i, material_do_slot(chave, mats))
            try:
                ns = malha.get_editor_property("nanite_settings")
                ns.set_editor_property("enabled", True)
                malha.set_editor_property("nanite_settings", ns)
            except Exception as e:
                unreal.log_warning("Floricultura: Nanite nao ligou em %s (%s)" % (nome, e))
            eal.set_metadata_tag(malha, "floricultura_malha", VERSAO_MALHAS)
            eal.save_asset(destino)
    if eal.does_directory_exist(BASE + "/Importados"):
        eal.delete_directory(BASE + "/Importados")
    log("plantas importadas: %d" % len(faltando))


VERSAO_HASTES = "1"   # hastes de corte (gerador/Hastes.cs): 1 = primeira versao (haste_* e cabeca_*, base na origem)


def importar_hastes(mats):
    # Flores de corte avulsas (baldes, camara fria, buque 3D, maos dos clientes): Importar/hastes/*.glb ->
    # /Game/Floricultura/Hastes, mesmo esquema e mesmos materiais das plantas (slots folha/solido/petala), versao
    # propria (metadado floricultura_haste). O jogo acha pelo nome (HastesCorte.cpp) e desenha o antigo se faltar.
    pasta = os.path.join(ORIGEM, "hastes")
    if not os.path.isdir(pasta):
        return
    destino_pasta = BASE + "/Hastes/"
    arquivos = sorted(f for f in os.listdir(pasta) if f.endswith(".glb"))
    for f in arquivos:
        c = destino_pasta + f[:-4]
        if eal.does_asset_exist(c) and eal.get_metadata_tag(eal.load_asset(c), "floricultura_haste") != VERSAO_HASTES:
            eal.delete_asset(c)
    faltando = [f for f in arquivos if not eal.does_asset_exist(destino_pasta + f[:-4])]
    if not faltando:
        log("hastes de corte ja importadas (%d)" % len(arquivos))
        return
    temp_base = BASE + "/ImportadosHastes/"
    with unreal.ScopedSlowTask(len(faltando), "Floricultura: importando flores de corte") as tarefa:
        tarefa.make_dialog(True)
        for f in faltando:
            if tarefa.should_cancel():
                break
            nome = f[:-4]
            tarefa.enter_progress_frame(1, "Haste " + nome)
            temp = temp_base + nome
            caminhos = importar_arquivo(os.path.join(pasta, f), temp, nome)
            malha = None
            for c in caminhos + list(eal.list_assets(temp, recursive=True)):
                a = eal.load_asset(str(c).split(".")[0]) if eal.does_asset_exist(str(c).split(".")[0]) else None
                if isinstance(a, unreal.StaticMesh):
                    malha = a
                    break
            if malha is None:
                unreal.log_warning("Floricultura: nao achei a malha da haste " + nome)
                continue
            destino = destino_pasta + nome
            atual = malha.get_path_name().split(".")[0]
            if atual != destino:
                eal.rename_asset(atual, destino)
                malha = eal.load_asset(destino)
            slots = malha.get_editor_property("static_materials")
            for i, s in enumerate(slots):
                mi = s.get_editor_property("material_interface")
                chave = str(s.get_editor_property("material_slot_name")) + " " + (mi.get_name() if mi else "")
                malha.set_material(i, material_do_slot(chave, mats))
            try:
                ns = malha.get_editor_property("nanite_settings")
                ns.set_editor_property("enabled", True)
                malha.set_editor_property("nanite_settings", ns)
            except Exception as e:
                unreal.log_warning("Floricultura: Nanite nao ligou na haste %s (%s)" % (nome, e))
            eal.set_metadata_tag(malha, "floricultura_haste", VERSAO_HASTES)
            eal.save_asset(destino)
    if eal.does_directory_exist(temp_base):
        eal.delete_directory(temp_base)
    log("hastes de corte importadas: %d" % len(faltando))


def importar_sons():
    # Sons sintetizados por codigo (Importar/sons/*.wav, gerados por gerador/sons.py). Os de loops.txt repetem.
    pasta = os.path.join(ORIGEM, "sons")
    if not os.path.isdir(pasta):
        return
    loops = set()
    lista = os.path.join(pasta, "loops.txt")
    if os.path.exists(lista):
        loops = set(l.strip() for l in open(lista, encoding="utf-8") if l.strip())
    novos = 0
    for arq in sorted(os.listdir(pasta)):
        if not arq.lower().endswith(".wav"):
            continue
        nome = arq[:-4]
        caminho = BASE + "/Sons/" + nome
        if not eal.does_asset_exist(caminho):
            importar_arquivo(os.path.join(pasta, arq), BASE + "/Sons", nome)
            novos += 1
        if eal.does_asset_exist(caminho):
            som = eal.load_asset(caminho)
            quer = nome in loops
            if som.get_editor_property("looping") != quer:
                som.set_editor_property("looping", quer)
                eal.save_asset(caminho)
    if novos:
        log("sons importados: %d" % novos)


def rodar_etapas():
    # Cada etapa do jogo pode ter Content/Python/etapa_<nome>.py com preparar(kit): cria materiais e
    # assets proprios sem mexer neste arquivo. O kit traz os mesmos utilitarios usados aqui.
    import glob
    import importlib.util
    import types
    kit = types.SimpleNamespace(
        unreal=unreal, eal=eal, MEL=MEL, ferramentas=ferramentas, BASE=BASE, ORIGEM=ORIGEM, USOS=USOS,
        log=log, expr=expr, escalar=escalar, vetor=vetor, constante=constante, mascara=mascara, operar=operar,
        material=material, instancia=instancia, textura=textura, importar_arquivo=importar_arquivo)
    pasta = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "Python")
    for arq in sorted(glob.glob(os.path.join(pasta, "etapa_*.py"))):
        nome = os.path.basename(arq)[:-3]
        try:
            spec = importlib.util.spec_from_file_location(nome, arq)
            mod = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(mod)
            mod.preparar(kit)
        except Exception as e:
            unreal.log_error("Floricultura: falha na %s: %s" % (nome, e))


def montar():
    try:
        mats = criar_materiais()
        importar_plantas(mats)
        importar_hastes(mats)
        importar_sons()
        rodar_etapas()
        log("pronto. Aperte Play (Alt+P) para andar pela floricultura.")
    except Exception as e:
        unreal.log_error("Floricultura: falha ao preparar o projeto: %s" % e)


_id = None


def _uma_vez(dt):
    # Espera o Asset Registry terminar a varredura inicial (senao does_asset_exist mente).
    global _id
    if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
        return
    unreal.unregister_slate_post_tick_callback(_id)
    _id = None
    montar()


_id = unreal.register_slate_post_tick_callback(_uma_vez)
