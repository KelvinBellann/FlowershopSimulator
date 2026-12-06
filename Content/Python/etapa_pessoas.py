# Etapa NPC: importa as pessoas realistas (Importar/pessoas/*.fbx, geradas por gerador/pessoas/gerar.py com o
# MakeHuman/MPFB, assets CC0) como Skeletal Mesh com morph targets (piscar, boca_aberta, sorriso, triste, bravo),
# importa as texturas e monta os materiais (pele com subsurface, roupa com tecido, cabelo em cards, olhos, cilios,
# cracha). Cada pessoa fica em /Game/Floricultura/Pessoas/<id>/SK_Pessoa_<id>; os slots de material recebem
# instancias MI_<id>_<slot>. O C++ (Cliente.cpp) carrega a malha e, se nao achar, usa o corpo procedural antigo.
# Versionado: so reimporta quando o FBX muda (md5 no metadado) ou VERSAO sobe.
import os
import json
import hashlib

VERSAO = "1"
# Versao propria de cada material (sobe so o material corrigido, sem reimportar as pessoas).
VERSAO_MAT = {"M_PessoaCabelo": "1.1"}
PASTA = "/Game/Floricultura/Pessoas"
PASTA_TEX = PASTA + "/Texturas"
PASTA_MAT = PASTA + "/Materiais"
USOS_PESSOA = ("used_with_skeletal_mesh", "used_with_morph_targets")


def _md5(arq):
    with open(arq, "rb") as f:
        return hashlib.md5(f.read()).hexdigest()


def preparar(kit):
    unreal, eal, MEL = kit.unreal, kit.eal, kit.MEL
    origem = os.path.join(kit.ORIGEM, "pessoas")
    if not os.path.isdir(origem):
        return
    jsons = sorted(f for f in os.listdir(origem) if f.endswith(".json"))
    if not jsons:
        return

    # ---------------- texturas ----------------
    def textura(nome):
        base = os.path.splitext(nome)[0]
        caminho = PASTA_TEX + "/" + base
        arq = os.path.join(origem, "texturas", nome)
        if not os.path.exists(arq):
            return eal.load_asset(caminho) if eal.does_asset_exist(caminho) else None
        ass = _md5(arq)
        if (not eal.does_asset_exist(caminho)) or eal.get_metadata_tag(eal.load_asset(caminho), "floricultura_arquivo") != ass:
            kit.importar_arquivo(arq, PASTA_TEX, base)
            if not eal.does_asset_exist(caminho):
                unreal.log_warning("Floricultura: textura de pessoa nao importou: " + nome)
                return None
            t = eal.load_asset(caminho)
            try:
                if base.endswith("_n"):
                    t.set_editor_property("srgb", False)
                    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                elif base.startswith("T_Pele_rug"):
                    t.set_editor_property("srgb", False)
                    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            except Exception as e:
                unreal.log_warning("Floricultura: ajuste da textura %s: %s" % (base, e))
            eal.set_metadata_tag(t, "floricultura_arquivo", ass)
            eal.save_asset(caminho)
        return eal.load_asset(caminho)

    # ---------------- materiais base ----------------
    def criar_material(nome, montar):
        caminho = PASTA_MAT + "/" + nome
        if eal.does_asset_exist(caminho):
            m = eal.load_asset(caminho)
            if eal.get_metadata_tag(m, "floricultura_versao") == VERSAO_MAT.get(nome, VERSAO):
                return m
            MEL.delete_all_material_expressions(m)
        else:
            m = kit.ferramentas.create_asset(nome, PASTA_MAT, unreal.Material, unreal.MaterialFactoryNew())
        for p in USOS_PESSOA:
            try:
                m.set_editor_property(p, True)
            except Exception as e:
                unreal.log_warning("Floricultura: %s sem %s (%s)" % (nome, p, e))
        montar(m)
        erros = MEL.recompile_material(m)
        if erros:
            unreal.log_error("Floricultura: %s: %s" % (nome, list(erros)))
        eal.set_metadata_tag(m, "floricultura_versao", VERSAO_MAT.get(nome, VERSAO))
        eal.save_asset(caminho)
        kit.log("material de pessoa: " + nome)
        return m

    def amostra(m, param, tex, tipo, x, y, uv=None):
        e = kit.expr(m, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
        e.set_editor_property("parameter_name", param)
        if tipo is not None:
            e.set_editor_property("sampler_type", tipo)
        if tex is not None:
            e.set_editor_property("texture", tex)
        if uv is not None:
            MEL.connect_material_expressions(uv, "", e, "UVs")
        return e

    def uv_escalado(m, x, y):
        tc = kit.expr(m, unreal.MaterialExpressionTextureCoordinate, x - 300, y)
        return kit.operar(m, unreal.MaterialExpressionMultiply, tc, kit.escalar(m, "Escala", 1.0, x - 300, y + 100), x - 150, y)

    NORMAL = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    MASCARA = unreal.MaterialSamplerType.SAMPLERTYPE_MASKS

    def m_pele(m):
        try:
            m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE_PROFILE)
        except Exception as e:
            unreal.log_warning("Floricultura: pele sem Subsurface Profile (%s)" % e)
        alb = amostra(m, "Albedo", textura("T_Pele_Ana.jpg"), None, -700, -200)
        nrm = amostra(m, "Normal", textura("T_Pele_normal_jovem.png"), NORMAL, -700, 100)
        rug = amostra(m, "Rugosidade", textura("T_Pele_rug_jovem.png"), MASCARA, -700, 400)
        MEL.connect_material_property(alb, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        MEL.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)
        r = kit.operar(m, unreal.MaterialExpressionMultiply, kit.mascara(m, rug, "r", -450, 400), kit.escalar(m, "AjusteRugosidade", 1.0, -450, 500), -250, 400)
        MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
        MEL.connect_material_property(kit.escalar(m, "Especular", 0.38, -250, 550), "", unreal.MaterialProperty.MP_SPECULAR)
        # No Subsurface Profile a opacidade e a forca do espalhamento.
        MEL.connect_material_property(kit.escalar(m, "Espalhamento", 0.85, -250, 650), "", unreal.MaterialProperty.MP_OPACITY)

    def m_roupa(m):
        m.set_editor_property("two_sided", True)
        uv = uv_escalado(m, -700, 300)
        det = amostra(m, "Detalhe", textura("T_Tecido_malha.png"), None, -500, -200, uv)
        nrm = amostra(m, "Normal", textura("T_Tecido_malha_n.png"), NORMAL, -500, 150, uv)
        cor = kit.vetor(m, "Cor", (0.5, 0.5, 0.5, 1), -500, -350)
        base = kit.operar(m, unreal.MaterialExpressionMultiply, cor, kit.mascara(m, det, "r", -300, -200), -150, -250)
        MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
        forca = kit.escalar(m, "ForcaNormal", 1.0, -300, 300)
        plano = kit.expr(m, unreal.MaterialExpressionConstant3Vector, -300, 380)
        plano.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
        nl = kit.expr(m, unreal.MaterialExpressionLinearInterpolate, -150, 200)
        MEL.connect_material_expressions(plano, "", nl, "A")
        MEL.connect_material_expressions(nrm, "RGB", nl, "B")
        MEL.connect_material_expressions(forca, "", nl, "Alpha")
        MEL.connect_material_property(nl, "", unreal.MaterialProperty.MP_NORMAL)
        MEL.connect_material_property(kit.escalar(m, "Rugosidade", 0.85, -150, 450), "", unreal.MaterialProperty.MP_ROUGHNESS)
        MEL.connect_material_property(kit.escalar(m, "Especular", 0.3, -150, 550), "", unreal.MaterialProperty.MP_SPECULAR)

    def m_cabelo(m):
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("two_sided", True)
        m.set_editor_property("opacity_mask_clip_value", 0.4)
        fios = amostra(m, "Fios", textura("T_cabelo_liso.png"), None, -700, -150)
        nrm = amostra(m, "Normal", textura("T_cabelo_liso_n.png"), NORMAL, -700, 250)
        cor = kit.vetor(m, "Cor", (0.05, 0.03, 0.02, 1), -700, -350)
        base = kit.operar(m, unreal.MaterialExpressionMultiply, cor, kit.mascara(m, fios, "r", -450, -150), -250, -250)
        MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
        MEL.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)
        vc = kit.expr(m, unreal.MaterialExpressionVertexColor, -700, 50)
        # Alfa da textura (saida A) vezes o alfa da cor por vertice (contorno suave da testa).
        alfa = kit.expr(m, unreal.MaterialExpressionMultiply, -300, 30)
        MEL.connect_material_expressions(fios, "A", alfa, "A")
        MEL.connect_material_expressions(vc, "A", alfa, "B")
        MEL.connect_material_property(alfa, "", unreal.MaterialProperty.MP_OPACITY_MASK)
        MEL.connect_material_property(kit.escalar(m, "Rugosidade", 0.5, -150, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
        MEL.connect_material_property(kit.escalar(m, "Especular", 0.35, -150, 400), "", unreal.MaterialProperty.MP_SPECULAR)

    def m_olho(m):
        alb = amostra(m, "Albedo", textura("T_Olho_castanho.png"), None, -500, 0)
        MEL.connect_material_property(alb, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        MEL.connect_material_property(kit.escalar(m, "Rugosidade", 0.1, -300, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
        MEL.connect_material_property(kit.escalar(m, "Especular", 0.6, -300, 300), "", unreal.MaterialProperty.MP_SPECULAR)

    def m_cilios(m):
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("two_sided", True)
        m.set_editor_property("opacity_mask_clip_value", 0.35)
        t = amostra(m, "Albedo", textura("T_Cilios.png"), None, -500, 0)
        MEL.connect_material_property(kit.vetor(m, "Cor", (0.012, 0.01, 0.008, 1), -300, -150), "", unreal.MaterialProperty.MP_BASE_COLOR)
        MEL.connect_material_property(t, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
        MEL.connect_material_property(kit.constante(m, 0.6, -300, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)

    def m_textura(m):
        t = amostra(m, "Albedo", textura("T_Cracha.png"), None, -500, 0)
        MEL.connect_material_property(t, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        MEL.connect_material_property(kit.escalar(m, "Rugosidade", 0.35, -300, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)

    def m_cor(m):
        MEL.connect_material_property(kit.vetor(m, "Cor", (0.5, 0.5, 0.5, 1), -400, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
        MEL.connect_material_property(kit.escalar(m, "Rugosidade", 0.5, -400, 150), "", unreal.MaterialProperty.MP_ROUGHNESS)

    try:
        bases = {"Pele": criar_material("M_PessoaPele", m_pele), "Roupa": criar_material("M_PessoaRoupa", m_roupa),
                 "Cabelo": criar_material("M_PessoaCabelo", m_cabelo), "Olho": criar_material("M_PessoaOlho", m_olho),
                 "Cilios": criar_material("M_PessoaCilios", m_cilios), "Cracha": criar_material("M_PessoaTextura", m_textura),
                 "Cor": criar_material("M_PessoaCor", m_cor)}
    except Exception as e:
        unreal.log_error("Floricultura: materiais das pessoas falharam: %s" % e)
        return

    # ---------------- instancias por pessoa ----------------
    def instancia(pasta, nome, pai, slot):
        caminho = pasta + "/" + nome
        if eal.does_asset_exist(caminho):
            eal.delete_asset(caminho)
        mi = kit.ferramentas.create_asset(nome, pasta, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(mi, pai)
        if "cor" in slot:
            c = slot["cor"]
            MEL.set_material_instance_vector_parameter_value(mi, "Cor", unreal.LinearColor(c[0], c[1], c[2], 1))
        if "rug" in slot and isinstance(slot["rug"], (int, float)):
            MEL.set_material_instance_scalar_parameter_value(mi, "Rugosidade", float(slot["rug"]))
        texs = {"Pele": {"Albedo": "albedo", "Normal": "normal", "Rugosidade": "rug"}, "Roupa": {"Detalhe": "albedo", "Normal": "normal"},
                "Cabelo": {"Fios": "albedo", "Normal": "normal"}, "Olho": {"Albedo": "albedo"}, "Cilios": {"Albedo": "albedo"},
                "Cracha": {"Albedo": "albedo"}}.get(slot["base"], {})
        for param, chave in texs.items():
            if slot.get(chave):
                t = textura(slot[chave])
                if t:
                    MEL.set_material_instance_texture_parameter_value(mi, param, t)
        MEL.update_material_instance(mi)
        eal.save_asset(caminho)
        return mi

    # ---------------- malhas ----------------
    tarefa_total = len(jsons)
    with unreal.ScopedSlowTask(tarefa_total, "Floricultura: importando as pessoas") as tarefa:
        tarefa.make_dialog(True)
        for j in jsons:
            tarefa.enter_progress_frame(1, "Pessoa " + j[:-5])
            try:
                with open(os.path.join(origem, j), encoding="utf-8") as f:
                    meta = json.load(f)
                importar_pessoa(kit, meta, origem, bases, instancia)
            except Exception as e:
                unreal.log_error("Floricultura: pessoa %s falhou: %s" % (j, e))


def importar_pessoa(kit, meta, origem, bases, instancia):
    unreal, eal = kit.unreal, kit.eal
    rid = meta["id"]
    pasta = PASTA + "/" + rid
    nome = "SK_Pessoa_" + rid
    caminho = pasta + "/" + nome
    fbx = os.path.join(origem, meta["arquivo"])
    if not os.path.exists(fbx):
        return
    assinatura = _md5(fbx) + "/" + VERSAO
    if eal.does_asset_exist(caminho) and eal.get_metadata_tag(eal.load_asset(caminho), "floricultura_pessoa") == assinatura:
        return
    if eal.does_directory_exist(pasta):
        eal.delete_directory(pasta)
    kit.importar_arquivo(fbx, pasta, nome)
    malha = None
    for c in eal.list_assets(pasta, recursive=True, include_folder=False):
        a = eal.load_asset(str(c).split(".")[0])
        if isinstance(a, unreal.SkeletalMesh):
            malha = a
            break
    if malha is None:
        unreal.log_warning("Floricultura: %s nao virou Skeletal Mesh" % fbx)
        return
    atual = malha.get_path_name().split(".")[0]
    if atual != caminho:
        eal.rename_asset(atual, caminho)
        malha = eal.load_asset(caminho)
    # Materiais: troca os importados pelas instancias dos materiais da floricultura (pelo nome do slot).
    slots = malha.get_editor_property("materials")
    lixo = set()
    for sm in slots:
        nome_slot = str(sm.get_editor_property("material_slot_name"))
        chave = nome_slot.split(".")[0]
        info = meta["slots"].get(chave)
        antigo = sm.get_editor_property("material_interface")
        if antigo is not None and antigo.get_path_name().startswith(pasta):
            lixo.add(antigo.get_path_name().split(".")[0])
        if info is None:
            continue
        mi = instancia(pasta, "MI_%s_%s" % (rid, chave), bases[info["base"]], info)
        sm.set_editor_property("material_interface", mi)
    malha.set_editor_property("materials", slots)
    # LODs automaticos (reducao de malha esqueletica da engine): 100%, 50%, 25%, 12%.
    try:
        sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        sub.regenerate_lod(malha, 4, False, False)
    except Exception as e:
        try:
            unreal.EditorSkeletalMeshLibrary.regenerate_lod(malha, 4, False, False)
        except Exception as e2:
            unreal.log_warning("Floricultura: LOD de %s nao gerado (%s / %s)" % (rid, e, e2))
    eal.set_metadata_tag(malha, "floricultura_pessoa", assinatura)
    eal.save_asset(caminho)
    for c in lixo:
        try:
            if eal.does_asset_exist(c):
                eal.delete_asset(c)
        except Exception:
            pass
    # Texturas que o importador do FBX tenha criado dentro da pasta da pessoa tambem saem.
    for c in eal.list_assets(pasta, recursive=True, include_folder=False):
        p = str(c).split(".")[0]
        try:
            a = eal.load_asset(p)
            if isinstance(a, (unreal.Texture2D, unreal.Material)) or (isinstance(a, unreal.MaterialInstanceConstant) and not a.get_name().startswith("MI_%s_" % rid)):
                eal.delete_asset(p)
        except Exception:
            pass
    eal.save_directory(pasta)
    kit.log("pessoa importada: %s (%s, %s)" % (rid, meta["genero"], meta["faixa"]))
