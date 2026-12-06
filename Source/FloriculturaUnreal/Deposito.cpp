// Deposito atras da loja (agente LOJA): camara fria com o estoque de flores e folhagens em baldes, estoque seco
// de papeis e fitas, recebimento com porta de enrolar e caixotes de entrega. O mural digital de gestao na parede
// leste (tela e menu: encomendas, financeiro, desperdicios, estoque) e do agente GESTAO (GestaoTela.cpp).
#include "Deposito.h"
#include "MundoFlor.h"
#include "Loja.h"
#include "JogadorFP.h"
#include "PartesMoveis.h"
#include "BuqueCatalogo.h"
#include "HastesCorte.h"
#include "BaldesExpo.h"
#include "BuqueGeo.h"
#include "ProceduralMeshComponent.h"
#include "FlorUI.h"
#include "Gestao.h"
#include "GestaoTela.h"
#include "Banheiro.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace
{
	// ---------- predio (metros, coordenadas Unity: x direita, y cima, z frente/rua) ----------
	constexpr float DEP_X0 = -6.f, DEP_X1 = 6.f;            // eixo das paredes laterais (continuam as da loja)
	constexpr float DEP_Z0 = -4.f, DEP_Z1 = 4.f;            // eixo da parede do fundo e da parede comum com a loja
	constexpr float DEP_ALTURA = 3.1f;                       // pe-direito (mais baixo que a loja)
	constexpr float DEP_PAREDE = 0.2f, DEP_MEIA = 0.1f;
	constexpr float DEP_XI0 = DEP_X0 + DEP_MEIA, DEP_XI1 = DEP_X1 - DEP_MEIA;   // faces de dentro
	constexpr float DEP_ZI0 = DEP_Z0 + DEP_MEIA, DEP_ZI1 = DEP_Z1 - DEP_MEIA;
	constexpr float DEP_SERV_X0 = 0.25f, DEP_SERV_X1 = 1.25f, DEP_SERV_ALT = 2.2f;   // porta de servico para o patio
	constexpr float DEP_SERV_RAIO = 220.f;                   // cm: o jogador mais perto que isso abre a porta
	constexpr float DEP_SERV_GIRO = 100.f;
	constexpr float DEP_ENR_Z0 = -3.3f, DEP_ENR_Z1 = -1.1f, DEP_ENR_ALT = 2.5f;     // porta de enrolar (parede leste)
	constexpr float DEP_BARRA = 1.2f;                        // altura da tinta lavavel por dentro

	// ---------- camara fria ----------
	constexpr float DEPCAM_X1 = -1.4f, DEPCAM_Z1 = 0.8f;           // eixo do painel leste e do painel norte
	constexpr float DEPCAM_PAINEL = 0.1f, DEPCAM_FORRO = 2.6f;
	constexpr float DEPCAM_PORTA_Z0 = -1.45f, DEPCAM_PORTA_Z1 = -0.35f, DEPCAM_PORTA_ALT = 2.05f;
	constexpr float DEP_CAM_GIRO = 95.f, DEP_CAM_SEGUNDOS = 1.1f;   // porta pesada: abre devagar
	constexpr int32 DEP_TIRAS = 11;                          // cortina de tiras de PVC (200 mm, ~50% de sobreposicao)
	constexpr float DEP_TIRAS_GRAUS = 70.f;
	constexpr int32 DEP_DEGRAUS = 3, DEP_BALDES_DEGRAU = 7;  // estante em degraus da camara (21 baldes)
	constexpr float DEP_RACK_Z0 = -3.5f, DEP_RACK_PASSO = 0.58f;
	constexpr float DEP_BALDE_DIAM = 0.28f, DEP_BALDE_ALT = 0.3f;
	constexpr int32 DEP_HASTES_MAX = 20;                     // hastes desenhadas num balde cheio
	constexpr float DEP_HASTES_POR_PACOTE = 10.f;            // hastes desenhadas por pacote em estoque (2 pacotes = cheio)
	constexpr float DEP_BALDE_ESCALA = DEP_BALDE_ALT * 100.f / 36.f;   // balde de plastico de florista (BaldesExpo) com 30 cm
	constexpr float DEP_BALDE_YAW = 90.f;                    // frente dos baldes da estante (etiqueta) para o corredor
	constexpr float DEP_AGUA_ABAIXO = 6.f;                   // cm da borda ate a agua (FMostraEstoque::Base fica nela)
	constexpr float DEP_PILHA_PASSO = 5.f;                   // cm entre baldes vazios encaixados
	const TCHAR* DEP_AGUA_BALDE = TEXT("#7fa6ad");
	constexpr float DEP_AGUA_OPACIDADE = 0.42f, DEP_AGUA_ONDAS = 0.03f;
	constexpr float DEP_VENT_GRAUS = 900.f;                  // graus por segundo das ventoinhas do evaporador
	constexpr float DEP_TEMP_ALVO = 4.f, DEP_TEMP_OSC = 0.3f, DEP_TEMP_PORTA = 9.f;
	constexpr float DEP_UR_ALVO = 90.f, DEP_UR_OSC = 2.f, DEP_UR_PORTA = 78.f;   // % UR: flor de corte pede 85 a 95%
	constexpr float DEPCAM_XI0 = DEP_XI0 + 0.0155f, DEPCAM_ZI0 = DEP_ZI0 + 0.0155f;   // faces de dentro (oeste e sul)
	constexpr float DEPCAM_PISO_Y = 0.045f;                  // topo do piso epoxi da camara
	constexpr float DEPCAM_PAINEL_LARG = 1.15f;              // largura util do painel isotermico (juntas)
	constexpr float DEPCAM_MEIACANA = 0.07f;                 // lado do chanfro da cantoneira sanitaria
	constexpr float DEPCAM_RALO_X = -3.0f, DEPCAM_RALO_Z = -1.9f;
	constexpr float DEPCAM_TIRA_LARG = 0.2f, DEPCAM_TIRA_DESVIO = 0.006f;   // tiras alternadas frente/tras (sem z-fighting)
	// Evaporador de dupla descarga no forro (ar sai devagar pelos dois lados: bom para flores, nao resseca).
	constexpr float DEPEVA_X = -3.4f, DEPEVA_Z = -3.25f, DEPEVA_COMPR = 1.3f, DEPEVA_PROF = 0.7f, DEPEVA_ALT = 0.3f;
	constexpr float DEPEVA_FOLGA = 0.06f, DEPEVA_ALETA_PASSO = 0.012f;
	// Estantes aramadas da parede sul, embaixo do evaporador.
	const float DEPEST_UNIDADES[] = { -3.85f, -2.35f };
	const float DEPEST_NIVEIS[] = { 0.15f, 0.55f, 0.95f, 1.35f };
	constexpr float DEPEST_LARG = 1.4f, DEPEST_PROF = 0.45f, DEPEST_TOPO = 1.75f;
	constexpr float DEPCAR_X = -2.2f, DEPCAR_Z = -2.7f;      // carrinho de baldes
	// Luminarias estanques: 2 linhas x 2 (x, z do centro), 1,25 m cada, e a fonte de area que as representa.
	const FVector2f DEPCAM_LUMINARIAS[] = { FVector2f(-4.05f, -2.2f), FVector2f(-4.05f, -0.55f), FVector2f(-2.75f, -2.2f), FVector2f(-2.75f, -0.55f) };
	constexpr float DEPCAM_LUM_COMPR = 1.25f;
	// Nevoa (M_CamaraNevoa): opacidade do ar do evaporador e da porta aberta; velocidade de subir/desfazer (1/s).
	constexpr float DEP_NEVOA_EVAP = 0.12f, DEP_NEVOA_PORTA = 0.22f, DEP_NEVOA_SOBE = 0.8f, DEP_NEVOA_DESCE = 0.25f;

	// ---------- estoque seco, recebimento e quadro ----------
	constexpr float DEP_EST_Z = 3.65f, DEP_EST_FUNDO = 0.45f, DEP_EST_LARG = 1.6f;
	const float DEP_EST_X[] = { 3.0f, 4.7f };                // centro das duas estantes de aco
	const float DEP_EST_NIVEIS[] = { 0.12f, 0.55f, 1.0f, 1.45f, 1.9f };
	constexpr int32 DEP_FOLHAS_MAX = 14, DEP_ROLOS_MAX = 8;
	const float DEP_PALETE_X[] = { 3.45f, 4.85f };
	constexpr float DEP_PALETE_Z = -2.4f, DEP_PALETE_ALT = 0.14f;
	constexpr float DEP_CAIXOTE_X = 0.52f, DEP_CAIXOTE_Y = 0.32f, DEP_CAIXOTE_Z = 0.42f;
	constexpr int32 DEP_CAIXOTES_PALETE = 8;                 // 2 x 2 em duas camadas
	constexpr float DEP_QUADRO_Z = 1.75f, DEP_QUADRO_Y = 1.55f, DEP_QUADRO_LARG = 1.4f, DEP_QUADRO_ALT = 0.875f;   // tela 16:10
	constexpr float DEP_MURAL_BORDA = 0.035f, DEP_MURAL_FUNDO = 0.045f;  // moldura da tela e profundidade da caixa
	constexpr int32 DEP_MURAL_PX = 1024, DEP_MURAL_PY = 640;             // render target (mesma proporcao da tela)
	constexpr float DEP_MURAL_BRILHO = 1.f;                              // tela digital acesa

	// ---------- encomendas (regras do quadro) ----------
	constexpr int32 DEP_CORTE_MIN = 18 * 60;                 // pedido ate 18:00 chega no dia seguinte
	constexpr int32 DEP_CHEGADA_MIN = 7 * 60;                // as 07:00
	constexpr int32 DEP_EXPRESSA_MIN = 120;                  // expressa: 2 horas de jogo
	constexpr float DEP_FRETE = 15.f, DEP_EXPRESSA_FIXO = 60.f, DEP_EXPRESSA_PCT = 0.1f;
	constexpr float DEP_PORTA_RECEBE = 6.f;                  // s que a porta de enrolar fica aberta na entrega

	// ---------- luz (unidades fisicas: 1 cd da 1 lux a 1 m; E = I / d^2) ----------
	// Escala do projeto: sol de 10 lux e exposicao automatica presa entre EV100 2,5 e 5,5 (MundoFlor.cpp); a loja usa
	// 70 cd por luminaria (~11 lux no balcao). Deposito (estoque) um pouco abaixo da loja; camara mais clara que a loja.
	constexpr float DEP_LUZ_CD = 46.f, DEP_LUZ_RAIO = 600.f;                // com sombra: nao vaza pela parede
	constexpr float DEP_LUZ_FILL_CD = 30.f, DEP_LUZ_FILL_RAIO = 330.f;      // sem sombra: raio curto, longe da camara
	constexpr float DEP_LUZ_K = 3800.f;                                     // branco quente (deposito)
	constexpr float DEPCAM_LUZ_CD = 70.f, DEPCAM_LUZ_RAIO = 480.f;          // fonte de area da camara, com sombra
	constexpr float DEPCAM_LUZ_K = 6500.f;                                  // LED branco frio (camara)
	constexpr float DEPCAM_LUZ_X = -3.4f, DEPCAM_LUZ_Z = -1.375f, DEPCAM_LUZ_LARG = 1.3f, DEPCAM_LUZ_COMPR = 2.95f;
	constexpr float DEP_EMIS_DIFUSOR = 30.f;                                // luminancia do difusor (~8x a parede)
	constexpr float DEP_RODAPE = 0.1f;
	constexpr float DEP_RELOGIO_X = 3.6f, DEP_RELOGIO_Y = 2.35f;            // relogio na parede sul, por dentro
	constexpr float DEP_NOITE_INI = 17.75f, DEP_NOITE_FIM = 6.25f;

	/** Forma de desenho de cada item do catalogo (BuqueCatalogo.h, campo Forma). */
	enum EDepForma : int32 { DepRosa, DepGirassol, DepGerbera, DepLirio, DepLisianthus, DepAlstroemeria, DepTulipa, DepCrisantemo,
		DepCravo, DepEucalipto, DepGipsofila, DepAspargo, DepRuscus, DepSolidago, DepOutra };

	FVector DepU(float X, float Y, float Z) { return AMundoFlor::U(X, Y, Z); }
	FVector DepUT(float SX, float SY, float SZ) { return AMundoFlor::UT(SX, SY, SZ); }

	int32 DepFormaDe(const TCHAR* Forma)
	{
		const TCHAR* Nomes[] = { TEXT("rosa"), TEXT("girassol"), TEXT("gerbera"), TEXT("lirio"), TEXT("lisianthus"), TEXT("alstroemeria"), TEXT("tulipa"),
			TEXT("crisantemo"), TEXT("cravo"), TEXT("eucalipto"), TEXT("gipsofila"), TEXT("aspargo"), TEXT("ruscus"), TEXT("solidago") };
		for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Nomes)); i++)
			if (FCString::Stricmp(Forma, Nomes[i]) == 0) return i;
		return DepOutra;
	}

	const TCHAR* DepUnidade(ECatBuque Cat)
	{
		switch (Cat)
		{
		case ECatBuque::Flor:
		case ECatBuque::Folhagem: return TEXT("hastes");
		case ECatBuque::Embrulho: return TEXT("folhas");
		default: return TEXT("lacos");
		}
	}

	FString DepReais(float Valor)
	{
		const FString T = FString::Printf(TEXT("R$ %.2f"), FMath::Abs(Valor)).Replace(TEXT("."), TEXT(","));
		return Valor < 0.f ? TEXT("-") + T : T;
	}

	/** Cilindro fino entre dois pontos (haste de flor) num grupo instanciado. */
	void DepLinha(UInstancedStaticMeshComponent* G, const FVector& PA, const FVector& PB, float RaioCm)
	{
		const FVector D = PB - PA;
		const float Comp = static_cast<float>(D.Size());
		if (!G || Comp < 0.5f) return;
		const float S = RaioCm * 2.f / 100.f;
		G->AddInstance(FTransform(FRotationMatrix::MakeFromZ(D / Comp).Rotator(), (PA + PB) * 0.5f, FVector(S, S, Comp / 100.f)));
	}

	/** Balde de plastico de florista da camara (BaldesExpo), com DEP_BALDE_ALT de altura. */
	BaldesExpo::FForma DepFormaBalde()
	{
		return BaldesExpo::FormaPadrao(EBaldeExpo::Plastico, DEP_BALDE_ESCALA);
	}

	/**
	 * Baldes de plastico (Cor 0 preto, 1 verde, 2 branco) na malha dos baldes: Quantos encaixados
	 * um dentro do outro (reserva, so as abas aparecem), o de cima com agua se Agua != nullptr. Base = centro do fundo (cm).
	 */
	void DepPilhaBaldes(FBuqueGeo* Geo, AMundoFlor* Mundo, UMaterialInterface* Agua, const FVector& Base, int32 Cor0, int32 Quantos, bool bAlterna)
	{
		if (!Geo || !Mundo) return;
		const BaldesExpo::FForma Forma = DepFormaBalde();
		for (int32 k = 0; k < Quantos; k++)
		{
			const bool bTopo = k == Quantos - 1;
			BaldesExpo::Balde(*Geo, BaldesExpo::Materiais(Mundo, EBaldeExpo::Plastico, bAlterna ? Cor0 + k : Cor0, bTopo ? Agua : nullptr),
				FTransform(FRotator(0.f, DEP_BALDE_YAW + k * 23.f, 0.f), Base + FVector(0.f, 0.f, k * DEP_PILHA_PASSO)), Forma);
		}
	}

	/** Cor do balde pela posicao na estante (mistura como na camara real); flor clara nunca vai no balde branco. */
	int32 DepCorDoBalde(int32 Item, int32 Posicao)
	{
		int32 Cor = Posicao % 3;
		const TArray<FItemBuque>& Catalogo = CatalogoBuque();
		if (Cor == 2 && Catalogo.IsValidIndex(Item) && AMundoFlor::HexCor(Catalogo[Item].CorHex).GetLuminance() > 0.6f) Cor = 0;
		return Cor;
	}
}

ADeposito::ADeposito()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	PartesDep = CreateDefaultSubobject<UPartesMoveis>(TEXT("Partes"));
}

void ADeposito::Montar(AMundoFlor* Mundo, ALojaFlor* LojaDona)
{
	M = Mundo;
	LojaDono = LojaDona;
	if (!M) return;
	Carrinho.Init(0, CatalogoBuque().Num());
	// Materiais das etapas (criados no editor pelos etapa_*.py). Sem eles, materiais simples do kit (plano B).
	if (UMaterialInstanceDynamic* MidTela = MidDaEtapa(TEXT("M_EstTela")))
	{
		// Tela soldada cromada das prateleiras aramadas (fio a cada 2,5 cm).
		MidTela->SetVectorParameterValue(TEXT("Cor"), FLinearColor(0.72f, 0.75f, 0.77f));
		MidTela->SetScalarParameterValue(TEXT("Rugosidade"), 0.25f);
		MidTela->SetScalarParameterValue(TEXT("Metalico"), 0.9f);
		MidTela->SetScalarParameterValue(TEXT("Passo"), 2.5f);
		MidTela->SetScalarParameterValue(TEXT("Fio"), 0.16f);
		MidTela->SetScalarParameterValue(TEXT("Longe"), 600.f);
		MatTela = MidTela;
	}
	if (UMaterialInstanceDynamic* MidTira = MidDaEtapa(TEXT("M_EstFilme")))
	{
		// PVC cristal das tiras: transparente com tom azulado, brilho especular e mais opaco de lado (fresnel).
		MidTira->SetVectorParameterValue(TEXT("Cor"), FLinearColor(0.62f, 0.8f, 0.9f));
		MidTira->SetScalarParameterValue(TEXT("Opacidade"), 0.16f);
		MidTira->SetScalarParameterValue(TEXT("Brilho"), 0.8f);
		MidTira->SetScalarParameterValue(TEXT("Rugosidade"), 0.12f);
		MidTira->SetScalarParameterValue(TEXT("Difusao"), 0.02f);
		MatTira = MidTira;
	}
	if (UMaterialInstanceDynamic* MidNevoa = MidDaEtapa(TEXT("M_CamaraNevoa")))
	{
		MidNevoa->SetScalarParameterValue(TEXT("Opacidade"), DEP_NEVOA_EVAP);
		MatNevoa = MidNevoa;
	}
	// Baldes de florista: a geometria de todos vai numa malha so (MalhaBaldes), criada no fim da montagem.
	FBuqueGeo GeoLocal;
	GeoBaldes = &GeoLocal;
	if (UMaterialInstanceDynamic* MidAgua = MidDaEtapa(TEXT("M_AguaSuperficie")))
	{
		MidAgua->SetVectorParameterValue(TEXT("Cor"), AMundoFlor::HexCor(DEP_AGUA_BALDE));
		MidAgua->SetScalarParameterValue(TEXT("Opacidade"), DEP_AGUA_OPACIDADE);
		MidAgua->SetScalarParameterValue(TEXT("Ondas"), DEP_AGUA_ONDAS);
		AguaBaldes = MidAgua;
	}
	else AguaBaldes = M->Filme(DEP_AGUA_BALDE, DEP_AGUA_OPACIDADE);
	Predio();
	CamaraFria();
	Estantes();
	Evaporador();
	Instrumentos();
	EstoqueSeco();
	Recebimento();
	QuadroDeEncomendas();
	Detalhes();
	Acabamento();
	Iluminacao();
	Nevoa();
	MalhaBaldes = NewObject<UProceduralMeshComponent>(this, TEXT("BaldesCamara"));
	MalhaBaldes->SetupAttachment(RootComponent);
	MalhaBaldes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MalhaBaldes->SetCastShadow(true);
	MalhaBaldes->RegisterComponent();
	GeoLocal.Aplicar(MalhaBaldes);
	GeoBaldes = nullptr;
	AtualizarTextoQuadro();
	AtualizarRelogio();
}

// ======================= kit local =======================

UMaterialInterface* ADeposito::Tinta(const TCHAR* CodigoCor, float Rug, float Metal) const
{
	return M->Cor(CodigoCor, Rug, Metal);
}

void ADeposito::Inst(int32 Forma, UMaterialInterface* Mat, const FTransform& T, bool bColisao, bool bSombra) const
{
	if (UInstancedStaticMeshComponent* G = M->Grupo(M->MalhaBasica(Forma), Mat, FString::Printf(TEXT("dep_%d%d"), bColisao ? 1 : 0, bSombra ? 1 : 0), bColisao, bSombra))
		G->AddInstance(T);
}

void ADeposito::Cubo(float CX, float CY, float CZ, float SX, float SY, float SZ, UMaterialInterface* Mat, bool bSombra) const
{
	Inst(0, Mat, FTransform(FRotator::ZeroRotator, DepU(CX, CY, CZ), DepUT(SX, SY, SZ)), false, bSombra);
}

void ADeposito::Solido(float CX, float CY, float CZ, float SX, float SY, float SZ, UMaterialInterface* Mat) const
{
	Inst(0, Mat, FTransform(FRotator::ZeroRotator, DepU(CX, CY, CZ), DepUT(SX, SY, SZ)), true, true);
}

void ADeposito::Cilindro(float CX, float CY, float CZ, float Diam, float Alt, UMaterialInterface* Mat, bool bColisao, bool bSombra) const
{
	Inst(1, Mat, FTransform(FRotator::ZeroRotator, DepU(CX, CY, CZ), FVector(Diam, Diam, Alt)), bColisao, bSombra);
}

void ADeposito::Haste(const FVector& A, const FVector& B, float RaioCm, UMaterialInterface* Mat, bool bSombra) const
{
	const FVector D = B - A;
	const float Comp = static_cast<float>(D.Size());
	if (Comp < 0.5f) return;
	const float S = RaioCm * 2.f / 100.f;
	Inst(1, Mat, FTransform(FRotationMatrix::MakeFromZ(D / Comp).Rotator(), (A + B) * 0.5f, FVector(S, S, Comp / 100.f)), false, bSombra);
}

UStaticMeshComponent* ADeposito::Peca(USceneComponent* Pai, int32 Forma, const FVector& PosCm, const FRotator& Giro, const FVector& Escala, UMaterialInterface* Mat)
{
	return PartesDep->NovaPeca(Pai ? Pai : RootComponent.Get(), M->MalhaBasica(Forma), PosCm, Giro, Escala, Mat);
}

USceneComponent* ADeposito::Pivo(USceneComponent* Pai, const FVector& PosCm, const FRotator& Giro)
{
	USceneComponent* P = NewObject<USceneComponent>(this);
	P->SetMobility(EComponentMobility::Movable);
	P->SetupAttachment(Pai ? Pai : RootComponent.Get());
	P->SetRelativeLocationAndRotation(PosCm, Giro);
	P->RegisterComponent();
	return P;
}

UTextRenderComponent* ADeposito::Escrever(const FString& Txt, const FVector& Pos, const FRotator& Giro, float Tamanho, const FColor& CorTexto, int32 Alinhamento, USceneComponent* Pai)
{
	UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
	T->SetupAttachment(Pai ? Pai : RootComponent.Get());
	T->SetText(FText::FromString(Txt));
	T->SetWorldSize(Tamanho);
	T->SetHorizontalAlignment(Alinhamento == 0 ? EHTA_Left : (Alinhamento == 2 ? EHTA_Right : EHTA_Center));
	T->SetVerticalAlignment(EVRTA_TextCenter);
	T->SetTextRenderColor(CorTexto);
	T->SetRelativeLocationAndRotation(Pos, Giro);
	T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	T->SetCastShadow(false);
	T->RegisterComponent();
	return T;
}

UPointLightComponent* ADeposito::NovaLuz(const FVector& PosCm, float Candelas, float RaioCm, const FLinearColor& CorLuz, bool bSombra, float Kelvin)
{
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(RootComponent);
	L->SetMobility(EComponentMobility::Movable);
	L->SetRelativeLocation(PosCm);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Candelas);
	L->SetAttenuationRadius(RaioCm);
	L->SetSourceRadius(8.f);
	L->SetLightColor(CorLuz);
	if (Kelvin > 0.f)
	{
		// Temperatura de cor da lampada (a camera do jogo e balanceada em 6100 K no pos-processo).
		L->SetUseTemperature(true);
		L->SetTemperature(Kelvin);
	}
	L->SetCastShadows(bSombra);
	L->RegisterComponent();
	return L;
}

UMaterialInstanceDynamic* ADeposito::MidDaEtapa(const TCHAR* Nome)
{
	UMaterialInterface* Base = M ? M->MaterialPorNome(Nome) : nullptr;
	return Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
}

UStaticMeshComponent* ADeposito::PlanoNevoa(const FVector& PosCm, const FRotator& Giro, float CompCm, float LargCm, UMaterialInterface* Mat)
{
	// Plano basico (100 x 100 cm, normal +Z): CompCm no X local, LargCm no Y local. Sem sombra e sem colisao.
	UStaticMeshComponent* Plano = Peca(nullptr, 4, PosCm, Giro, FVector(CompCm / 100.f, LargCm / 100.f, 1.f), Mat);
	if (Plano)
	{
		Plano->SetCastShadow(false);
		Plano->SetTranslucentSortPriority(1);   // desenha depois das tiras de PVC
	}
	return Plano;
}

// ======================= predio: piso, paredes, teto e porta de servico =======================

void ADeposito::Predio()
{
	const float H = DEP_ALTURA;
	UMaterialInterface* Externa = Tinta(TEXT("#f8f0e2"), 0.9f);
	UMaterialInterface* Interna = Tinta(TEXT("#eeebe4"), 0.9f);
	UMaterialInterface* Lavavel = Tinta(TEXT("#9cbfa6"), 0.55f);
	UMaterialInterface* Embasamento = Tinta(TEXT("#b9b3a8"), 0.9f);
	UMaterialInterface* Laje = Tinta(TEXT("#cfc9bf"), 0.9f);
	UMaterialInterface* Forro = Tinta(TEXT("#fbfaf6"), 0.9f);
	UMaterialInterface* Granito = Tinta(TEXT("#d9d3c9"), 0.4f);
	UMaterialInterface* Verde = Tinta(TEXT("#2f5d46"), 0.45f, 0.35f);
	UMaterialInterface* VerdeClaro = Tinta(TEXT("#3d7259"), 0.5f, 0.3f);
	UMaterialInterface* Inox = Tinta(TEXT("#cfd5d8"), 0.3f, 0.8f);
	UMaterialInterface* Escuro = Tinta(TEXT("#2b2b2b"), 0.6f);
	UMaterialInterface* Rodape = Tinta(TEXT("#7d8380"), 0.6f);

	// Piso de concreto liso (epoxi cinza) com colisao, um pouco acima do patio.
	M->Piso(0.f, (DEP_ZI0 + DEP_ZI1) / 2.f, DEP_XI1 - DEP_XI0, DEP_ZI1 - DEP_ZI0, M->Chao(TEXT("concreto_cor"), 1.5f, AMundoFlor::HexCor(TEXT("#c9cdd0"))), 0.035f, true);

	// Paredes (cor de fora); a do norte e a parede do fundo da loja (ja existe).
	const float ZA = DEP_Z0 - DEP_MEIA, ZB = DEP_ZI1;           // -4,1 .. 3,9
	const float XA = DEP_X0 - DEP_MEIA, XB = DEP_X1 + DEP_MEIA;
	M->Caixa(DEP_X0, H / 2.f, (ZA + ZB) / 2.f, DEP_PAREDE, H, ZB - ZA, Externa);
	M->Caixa(DEP_X1, H / 2.f, (ZA + DEP_ENR_Z0) / 2.f, DEP_PAREDE, H, DEP_ENR_Z0 - ZA, Externa);
	M->Caixa(DEP_X1, H / 2.f, (DEP_ENR_Z1 + ZB) / 2.f, DEP_PAREDE, H, ZB - DEP_ENR_Z1, Externa);
	M->Caixa(DEP_X1, (H + DEP_ENR_ALT) / 2.f, (DEP_ENR_Z0 + DEP_ENR_Z1) / 2.f, DEP_PAREDE, H - DEP_ENR_ALT, DEP_ENR_Z1 - DEP_ENR_Z0, Externa);
	// Parede sul com o vao da porta do banheiro (Banheiro.h, agente ARQUITETURA: o anexo fica atras desta parede).
	M->Caixa((XA + BanheiroPlanta::PortaX0) / 2.f, H / 2.f, DEP_Z0, BanheiroPlanta::PortaX0 - XA, H, DEP_PAREDE, Externa);
	M->Caixa((BanheiroPlanta::PortaX1 + DEP_SERV_X0) / 2.f, H / 2.f, DEP_Z0, DEP_SERV_X0 - BanheiroPlanta::PortaX1, H, DEP_PAREDE, Externa);
	M->Caixa((BanheiroPlanta::PortaX0 + BanheiroPlanta::PortaX1) / 2.f, (H + BanheiroPlanta::PortaAltura) / 2.f, DEP_Z0,
		BanheiroPlanta::PortaX1 - BanheiroPlanta::PortaX0, H - BanheiroPlanta::PortaAltura, DEP_PAREDE, Externa);
	M->Caixa((DEP_SERV_X1 + XB) / 2.f, H / 2.f, DEP_Z0, XB - DEP_SERV_X1, H, DEP_PAREDE, Externa);
	M->Caixa((DEP_SERV_X0 + DEP_SERV_X1) / 2.f, (H + DEP_SERV_ALT) / 2.f, DEP_Z0, DEP_SERV_X1 - DEP_SERV_X0, H - DEP_SERV_ALT, DEP_PAREDE, Externa);

	// Embasamento cinza por fora (0,35 m) e laje com beiral; rufo no encontro com a loja.
	Cubo(XA - 0.01f, 0.175f, (ZA + ZB) / 2.f, 0.02f, 0.35f, ZB - ZA, Embasamento, false);
	Cubo(XB + 0.01f, 0.175f, (ZA + DEP_ENR_Z0) / 2.f, 0.02f, 0.35f, DEP_ENR_Z0 - ZA, Embasamento, false);
	Cubo(XB + 0.01f, 0.175f, (DEP_ENR_Z1 + ZB) / 2.f, 0.02f, 0.35f, ZB - DEP_ENR_Z1, Embasamento, false);
	// Embasamento da parede sul, menos o trecho coberto pelo lavabo (x BanheiroPlanta::X0..X1, Banheiro.h).
	Cubo((XA + BanheiroPlanta::X0) / 2.f, 0.175f, ZA - 0.01f, BanheiroPlanta::X0 - XA, 0.35f, 0.02f, Embasamento, false);
	Cubo((BanheiroPlanta::X1 + DEP_SERV_X0) / 2.f, 0.175f, ZA - 0.01f, DEP_SERV_X0 - BanheiroPlanta::X1, 0.35f, 0.02f, Embasamento, false);
	Cubo((DEP_SERV_X1 + XB) / 2.f, 0.175f, ZA - 0.01f, XB - DEP_SERV_X1, 0.35f, 0.02f, Embasamento, false);
	M->Caixa(0.f, H + 0.1f, (ZA - 0.35f + ZB) / 2.f, XB - XA + 0.5f, 0.2f, ZB - ZA + 0.35f, Laje);
	Cubo(0.f, H + 0.23f, ZA - 0.34f, XB - XA + 0.54f, 0.06f, 0.06f, Tinta(TEXT("#fffaf0"), 0.8f));
	Cubo(0.f, H + 0.21f, ZB - 0.02f, XB - XA + 0.5f, 0.02f, 0.06f, Inox, false);
	Cubo(0.f, H - 0.005f, (DEP_ZI0 + DEP_ZI1) / 2.f, DEP_XI1 - DEP_XI0, 0.01f, DEP_ZI1 - DEP_ZI0, Forro, false);

	// Pintura de dentro (placa fina) com a barra de tinta lavavel ate 1,2 m. A camara fria tem paineis proprios.
	auto Forrar = [this, Interna, Lavavel, Rodape](float FX, float FZ, float FSX, float FSZ, float FY0, float FY1)
	{
		Cubo(FX, (FY0 + FY1) / 2.f, FZ, FSX, FY1 - FY0, FSZ, Interna, false);
		if (FY0 < DEP_BARRA)
		{
			const float Topo = FMath::Min(FY1, DEP_BARRA);
			Cubo(FX, (FY0 + Topo) / 2.f, FZ, FSX + (FSX < 0.05f ? 0.004f : 0.f), Topo - FY0, FSZ + (FSZ < 0.05f ? 0.004f : 0.f), Lavavel, false);
		}
		// Rodape cinza de 10 cm (protege a barra da vassoura, do rodo e do carrinho).
		if (FY0 <= 0.f)
			Cubo(FX, 0.035f + DEP_RODAPE / 2.f, FZ, FSX + (FSX < 0.05f ? 0.012f : 0.f), DEP_RODAPE, FSZ + (FSZ < 0.05f ? 0.012f : 0.f), Rodape, false);
	};
	const float CamFora = DEPCAM_X1 + DEPCAM_PAINEL / 2.f;               // face de fora do painel leste da camara
	Forrar(DEP_XI0 + 0.005f, (DEPCAM_Z1 + DEP_ZI1) / 2.f, 0.01f, DEP_ZI1 - DEPCAM_Z1, 0.f, H);           // oeste, ao norte da camara
	Forrar(DEP_XI1 - 0.005f, (DEP_ZI0 + DEP_ENR_Z0) / 2.f, 0.01f, DEP_ENR_Z0 - DEP_ZI0, 0.f, H);    // leste
	Forrar(DEP_XI1 - 0.005f, (DEP_ENR_Z1 + DEP_ZI1) / 2.f, 0.01f, DEP_ZI1 - DEP_ENR_Z1, 0.f, H);
	Forrar(DEP_XI1 - 0.005f, (DEP_ENR_Z0 + DEP_ENR_Z1) / 2.f, 0.01f, DEP_ENR_Z1 - DEP_ENR_Z0, DEP_ENR_ALT, H);
	Forrar((CamFora + BanheiroPlanta::PortaX0) / 2.f, DEP_ZI0 + 0.005f, BanheiroPlanta::PortaX0 - CamFora, 0.01f, 0.f, H);   // fundo (desvia da porta do banheiro)
	Forrar((BanheiroPlanta::PortaX1 + DEP_SERV_X0) / 2.f, DEP_ZI0 + 0.005f, DEP_SERV_X0 - BanheiroPlanta::PortaX1, 0.01f, 0.f, H);
	Forrar((BanheiroPlanta::PortaX0 + BanheiroPlanta::PortaX1) / 2.f, DEP_ZI0 + 0.005f, BanheiroPlanta::PortaX1 - BanheiroPlanta::PortaX0, 0.01f, BanheiroPlanta::PortaAltura, H);
	Forrar((DEP_SERV_X1 + DEP_XI1) / 2.f, DEP_ZI0 + 0.005f, DEP_XI1 - DEP_SERV_X1, 0.01f, 0.f, H);
	Forrar((DEP_SERV_X0 + DEP_SERV_X1) / 2.f, DEP_ZI0 + 0.005f, DEP_SERV_X1 - DEP_SERV_X0, 0.01f, DEP_SERV_ALT, H);
	// Parede comum com a loja (lado do deposito), desviando da porta dos fundos da loja (x 0,25..1,25 + guarnicao).
	Forrar((DEP_XI0 + 0.18f) / 2.f, DEP_ZI1 - 0.005f, 0.18f - DEP_XI0, 0.01f, 0.f, H);
	Forrar((1.32f + DEP_XI1) / 2.f, DEP_ZI1 - 0.005f, DEP_XI1 - 1.32f, 0.01f, 0.f, H);
	Forrar(0.75f, DEP_ZI1 - 0.005f, 1.14f, 0.01f, 2.27f, H);

	// ---- Porta de servico para o patio (abre sozinha para fora, como a dos fundos da loja) ----
	const float XC = (DEP_SERV_X0 + DEP_SERV_X1) / 2.f, AltV = DEP_SERV_ALT;
	const float ZFora = DEP_Z0 - DEP_MEIA, ZDentro = DEP_Z0 + DEP_MEIA;
	M->Caixa(XC, 0.02f, DEP_Z0, DEP_SERV_X1 - DEP_SERV_X0, 0.04f, DEP_PAREDE + 0.02f, Granito);
	UMaterialInterface* Guarnicao = Tinta(TEXT("#ffffff"), 0.6f);
	for (float Z : { ZDentro + 0.025f, ZFora - 0.025f })
	{
		for (float S : { -1.f, 1.f })
			Cubo(XC + S * ((DEP_SERV_X1 - DEP_SERV_X0) / 2.f + 0.035f), (AltV + 0.07f) / 2.f, Z, 0.07f, AltV + 0.07f, 0.05f, Guarnicao, false);
		Cubo(XC, AltV + 0.035f, Z, DEP_SERV_X1 - DEP_SERV_X0 + 0.14f, 0.07f, 0.05f, Guarnicao, false);
	}
	{
		const float W = DEP_SERV_X1 - DEP_SERV_X0 - 0.03f, HF = AltV - 0.04f;
		USceneComponent* Dob = Pivo(nullptr, DepU(DEP_SERV_X0 + 0.015f, 0.f, ZFora + 0.03f));
		const float YC = W / 2.f * 100.f, ZC = (HF / 2.f + 0.02f) * 100.f;
		UStaticMeshComponent* Folha = Peca(Dob, 0, FVector(0.f, YC, ZC), FRotator::ZeroRotator, FVector(0.04f, W, HF), Verde);
		UPartesMoveis::Miravel(Folha, true);
		Folha->SetCastShadow(true);
		for (float L : { -1.f, 1.f })
		{
			const float X = L * 2.2f;
			Peca(Dob, 0, FVector(X, YC, 55.f), FRotator::ZeroRotator, FVector(0.005f, W - 0.24f, 0.62f), VerdeClaro);
			Peca(Dob, 0, FVector(X, YC, 162.f), FRotator::ZeroRotator, FVector(0.005f, W - 0.24f, 0.62f), M->Filme(TEXT("#cfe6ee"), 0.35f));
			Peca(Dob, 0, FVector(X, YC, 14.f), FRotator::ZeroRotator, FVector(0.004f, W - 0.06f, 0.22f), Inox);
			const float YM = (W - 0.09f) * 100.f;
			Peca(Dob, 1, FVector(L * 3.f, YM, 100.f), FRotator(90.f, 0.f, 0.f), FVector(0.05f, 0.05f, 0.03f), Inox);
			Peca(Dob, 0, FVector(L * 4.6f, YM - 6.f, 100.f), FRotator::ZeroRotator, FVector(0.02f, 0.14f, 0.02f), Inox);
		}
		const int32 Indice = PartesDep->Adicionar(TEXT("Porta de servico (patio)"), ETipoParte::Porta, Dob, FVector::ZeroVector, FRotator(0.f, DEP_SERV_GIRO, 0.f), 0.7f);
		PartesDep->Alvo(Indice, Folha);
		PartesDep->DefinirAutomatica(Indice, DepU(XC, 0.f, DEP_Z0), DEP_SERV_RAIO);
	}
	// Fora: marquise com maos-francesas, placa DEPOSITO e arandela (a luz acende a noite).
	const float Proj = 0.95f, YMarq = AltV + 0.42f;
	M->Caixa(XC, YMarq, ZFora - Proj / 2.f, 1.9f, 0.07f, Proj, Verde, TEXT(""), false);
	Cubo(XC, YMarq - 0.045f, ZFora - Proj / 2.f, 1.82f, 0.02f, Proj - 0.06f, Guarnicao, false);
	for (float S : { -1.f, 1.f })
		Inst(0, Escuro, FTransform(FRotator(-38.f, 0.f, 0.f), DepU(XC + S * 0.85f, YMarq - 0.28f, ZFora - 0.28f), DepUT(0.05f, 0.05f, 0.72f)), false, true);
	Cubo(XC, AltV + 0.2f, ZFora - 0.01f, 0.95f, 0.16f, 0.015f, Verde, false);
	Escrever(TEXT("DEPOSITO"), DepU(XC, AltV + 0.2f, ZFora - 0.02f), FRotator(0.f, 180.f, 0.f), 6.f, FColor::White);
	Cubo(XC, AltV + 0.2f, ZDentro + 0.01f, 0.95f, 0.16f, 0.015f, Verde, false);
	Escrever(TEXT("PATIO  -  ESTUFAS  -  DOCA"), DepU(XC, AltV + 0.2f, ZDentro + 0.02f), FRotator::ZeroRotator, 4.f, FColor::White);
	{
		const float LX = DEP_SERV_X1 + 0.35f, LY = 2.05f;
		Cubo(LX, LY, ZFora - 0.04f, 0.12f, 0.2f, 0.08f, Escuro, false);
		Inst(2, M->Emissivo(TEXT("#ffe2b0"), 6.f), FTransform(FRotator::ZeroRotator, DepU(LX, LY - 0.02f, ZFora - 0.09f), FVector(0.08f)), false, false);
		LuzFora = NovaLuz(DepU(LX, LY - 0.05f, ZFora - 0.3f), 13.f, 520.f, FLinearColor(1.f, 0.88f, 0.7f), false);
	}
	// Tapete de borracha na entrada.
	Cubo(XC, 0.045f, ZDentro + 0.4f, 0.9f, 0.008f, 0.55f, Tinta(TEXT("#3a3a3a"), 0.98f), false);
}

// ======================= camara fria: paineis, piso, cantoneiras, porta e cortina =======================

void ADeposito::CamaraFria()
{
	UMaterialInterface* Painel = Tinta(TEXT("#f4f6f7"), 0.4f, 0.1f);       // chapa pre-pintada branca dos paineis
	UMaterialInterface* Junta = Tinta(TEXT("#cdd3d6"), 0.5f, 0.2f);
	UMaterialInterface* Inox = Tinta(TEXT("#cfd5d8"), 0.28f, 0.85f);
	UMaterialInterface* Aluminio = Tinta(TEXT("#b9c0c4"), 0.4f, 0.7f);
	UMaterialInterface* Preto = Tinta(TEXT("#1c1f21"), 0.5f);
	UMaterialInterface* Borracha = Tinta(TEXT("#141617"), 0.8f);
	UMaterialInterface* Epoxi = Tinta(TEXT("#c6cfd3"), 0.32f);                // epoxi claro, acetinado
	UMaterialInterface* PvcCinza = Tinta(TEXT("#b4bbbf"), 0.5f);
	UMaterialInterface* Amarelo = Tinta(TEXT("#f2c12e"), 0.6f);
	const float XE = DEPCAM_X1, ZN = DEPCAM_Z1, E = DEPCAM_PAINEL, HF = DEPCAM_FORRO;
	const float PZ0 = DEPCAM_PORTA_Z0, PZ1 = DEPCAM_PORTA_Z1, PAlt = DEPCAM_PORTA_ALT;
	const float XFora = XE + E / 2.f;                 // face do painel leste no corredor
	const float XDentro = XE - E / 2.f;               // face de dentro do painel leste
	const float ZDentro = ZN - E / 2.f;               // face de dentro do painel norte
	const float XOeste = DEPCAM_XI0, ZSul = DEPCAM_ZI0;   // faces de dentro do revestimento (paredes do predio)
	const float YP = DEPCAM_PISO_Y;

	// Paineis isotermicos de 10 cm (leste com o vao da porta, norte e forro) e revestimento das paredes do predio.
	// 10 cm tambem e o minimo que o Lumen pede para a luz nao vazar pela parede.
	Solido(XE, HF / 2.f, (DEP_ZI0 + PZ0) / 2.f, E, HF, PZ0 - DEP_ZI0, Painel);
	Solido(XE, HF / 2.f, (PZ1 + ZN + E / 2.f) / 2.f, E, HF, ZN + E / 2.f - PZ1, Painel);
	Solido(XE, (HF + PAlt) / 2.f, (PZ0 + PZ1) / 2.f, E, HF - PAlt, PZ1 - PZ0, Painel);
	Solido((DEP_XI0 + XDentro) / 2.f, HF / 2.f, ZN, XDentro - DEP_XI0, HF, E, Painel);
	Solido((DEP_XI0 + XFora) / 2.f, HF + 0.05f, (DEP_ZI0 + ZN + E / 2.f) / 2.f, XFora - DEP_XI0, 0.1f, ZN + E / 2.f - DEP_ZI0, Painel);
	Cubo(DEP_XI0 + 0.008f, HF / 2.f, (DEP_ZI0 + ZN) / 2.f, 0.015f, HF, ZN - DEP_ZI0, Painel, false);
	Cubo((DEP_XI0 + XDentro) / 2.f, HF / 2.f, DEP_ZI0 + 0.008f, XDentro - DEP_XI0, HF, 0.015f, Painel, false);

	// Piso epoxi claro e lavavel com ralo sifonado de inox (grelha com fendas).
	Cubo((XOeste + XDentro) / 2.f, YP - 0.005f, (ZSul + ZDentro) / 2.f, XDentro - XOeste, 0.01f, ZDentro - ZSul, Epoxi, false);
	Cubo(DEPCAM_RALO_X, YP + 0.001f, DEPCAM_RALO_Z, 0.17f, 0.004f, 0.17f, Inox, false);
	for (int32 k = 0; k < 6; k++)
		Cubo(DEPCAM_RALO_X, YP + 0.0032f, DEPCAM_RALO_Z - 0.055f + k * 0.022f, 0.12f, 0.0015f, 0.009f, Preto, false);

	// Juntas dos paineis (largura util de 1,15 m): por fora e por dentro, no forro e nas paredes revestidas.
	for (float Z = DEP_ZI0 + DEPCAM_PAINEL_LARG; Z < ZN; Z += DEPCAM_PAINEL_LARG)
	{
		if (Z < PZ0 - 0.1f || Z > PZ1 + 0.1f)
			for (float XJ : { XFora + 0.003f, XDentro - 0.003f })
				Cubo(XJ, HF / 2.f, Z, 0.006f, HF, 0.012f, Junta, false);
		Cubo(XOeste + 0.003f, HF / 2.f, Z, 0.006f, HF, 0.012f, Junta, false);
		Cubo((XOeste + XDentro) / 2.f, HF - 0.003f, Z, XDentro - XOeste, 0.006f, 0.012f, Junta, false);
	}
	for (float X = DEP_XI0 + DEPCAM_PAINEL_LARG; X < XDentro; X += DEPCAM_PAINEL_LARG)
	{
		for (float ZJ : { ZN + E / 2.f + 0.003f, ZDentro - 0.003f, ZSul + 0.003f })
			Cubo(X, HF / 2.f, ZJ, 0.012f, HF, 0.006f, Junta, false);
	}
	// Cantoneiras de aluminio nas arestas de cima, por fora.
	Cubo(XFora + 0.02f, HF + 0.1f, (DEP_ZI0 + ZN) / 2.f, 0.04f, 0.04f, ZN - DEP_ZI0 + 0.1f, Aluminio, false);
	Cubo((DEP_XI0 + XFora) / 2.f, HF + 0.1f, ZN + E / 2.f + 0.02f, XFora - DEP_XI0, 0.04f, 0.04f, Aluminio, false);

	// Cantoneiras sanitarias (meia-cana) em todos os cantos de dentro: sem quina para juntar sujeira e agua
	// (exigencia sanitaria de camara). Chanfro de 45 graus: um cubo girado com o centro na quina.
	auto MeiaCana = [this, Painel](float MX, float MY, float MZ, int32 MEixo, float MCompr)
	{
		const float ML = DEPCAM_MEIACANA;
		// Eixo 0: ao longo de x da Unity (Y da Unreal); 1: vertical; 2: ao longo de z da Unity (X da Unreal).
		const FRotator MGiro = MEixo == 0 ? FRotator(45.f, 0.f, 0.f) : (MEixo == 1 ? FRotator(0.f, 45.f, 0.f) : FRotator(0.f, 0.f, 45.f));
		const FVector MEscala = MEixo == 0 ? DepUT(MCompr, ML, ML) : (MEixo == 1 ? DepUT(ML, MCompr, ML) : DepUT(ML, ML, MCompr));
		Inst(0, Painel, FTransform(MGiro, DepU(MX, MY, MZ), MEscala), false, false);
	};
	const float XMeio = (XOeste + XDentro) / 2.f, ZMeio = (ZSul + ZDentro) / 2.f;
	for (float YC : { YP, HF })
	{
		MeiaCana(XMeio, YC, ZSul, 0, XDentro - XOeste);
		MeiaCana(XMeio, YC, ZDentro, 0, XDentro - XOeste);
		MeiaCana(XOeste, YC, ZMeio, 2, ZDentro - ZSul);
	}
	MeiaCana(XDentro, HF, ZMeio, 2, ZDentro - ZSul);
	MeiaCana(XDentro, YP, (ZSul + PZ0) / 2.f, 2, PZ0 - ZSul);
	MeiaCana(XDentro, YP, (PZ1 + ZDentro) / 2.f, 2, ZDentro - PZ1);
	for (float XC : { XOeste, XDentro })
		for (float ZC : { ZSul, ZDentro })
			MeiaCana(XC, (YP + HF) / 2.f, ZC, 1, HF - YP);

	// Protetores: bate-maca de PVC por dentro (altura do carrinho), barra de inox e cantoneira de canto por fora.
	Cubo(XDentro - 0.0125f, 0.32f, (ZSul + PZ0 - 0.1f) / 2.f, 0.025f, 0.12f, PZ0 - 0.1f - ZSul, PvcCinza, false);
	Cubo(XDentro - 0.0125f, 0.32f, (PZ1 + 0.1f + ZDentro) / 2.f, 0.025f, 0.12f, ZDentro - PZ1 - 0.1f, PvcCinza, false);
	for (const FVector2f& Trecho : { FVector2f(DEP_ZI0 + 0.15f, PZ0 - 0.15f), FVector2f(PZ1 + 0.15f, ZN + E / 2.f - 0.12f) })
	{
		Haste(DepU(XFora + 0.035f, 0.35f, Trecho.X), DepU(XFora + 0.035f, 0.35f, Trecho.Y), 1.6f, Inox, true);
		for (float ZS : { Trecho.X + 0.05f, Trecho.Y - 0.05f })
			Cubo(XFora + 0.017f, 0.35f, ZS, 0.034f, 0.03f, 0.03f, Inox, false);
	}
	Cubo(XFora + 0.0015f, 0.65f, ZN + E / 2.f - 0.04f, 0.003f, 1.2f, 0.08f, Inox, false);
	Cubo(XFora - 0.04f, 0.65f, ZN + E / 2.f + 0.0015f, 0.08f, 1.2f, 0.003f, Inox, false);

	// Batente de inox (aquecido por dentro, como nas portas de camara: a borracha nao gruda de gelo), soleira e fecho.
	for (float ZB : { PZ0 - 0.04f, PZ1 + 0.04f })
		Cubo(XFora + 0.01f, PAlt / 2.f, ZB, 0.02f, PAlt, 0.08f, Inox, false);
	Cubo(XFora + 0.01f, PAlt + 0.04f, (PZ0 + PZ1) / 2.f, 0.02f, 0.08f, PZ1 - PZ0 + 0.16f, Inox, false);
	Cubo(XE, 0.045f, (PZ0 + PZ1) / 2.f, E + 0.06f, 0.01f, PZ1 - PZ0, Inox, false);
	Cubo(XFora + 0.045f, 1.16f, PZ0 - 0.065f, 0.05f, 0.12f, 0.04f, Inox, false);
	// Placa da porta.
	const float ZPorta = (PZ0 + PZ1) / 2.f;
	const FRotator ParaCorredor(0.f, 90.f, 0.f);
	Cubo(XFora + 0.01f, 2.36f, ZPorta, 0.02f, 0.26f, 1.05f, Tinta(TEXT("#1d4f91"), 0.4f), false);
	Escrever(TEXT("CAMARA FRIA"), DepU(XFora + 0.022f, 2.425f, ZPorta), ParaCorredor, 7.f, FColor::White);
	Escrever(TEXT("2 a 6 C"), DepU(XFora + 0.022f, 2.35f, ZPorta), ParaCorredor, 5.f, FColor(190, 225, 255));
	Escrever(TEXT("MANTENHA A PORTA FECHADA"), DepU(XFora + 0.022f, 2.28f, ZPorta), ParaCorredor, 2.6f, FColor(220, 235, 255));

	// ---- Porta pesada (dobradica em z = PZ1, abre para o corredor) ----
	{
		USceneComponent* Dob = Pivo(nullptr, DepU(XFora, 0.f, PZ1 + 0.03f));
		const float WL = (PZ1 - PZ0) + 0.06f, HL = PAlt + 0.04f;
		UStaticMeshComponent* Folha = Peca(Dob, 0, FVector(-WL * 50.f, 5.5f, HL * 50.f + 1.f), FRotator::ZeroRotator, FVector(WL, 0.09f, HL), Painel);
		UPartesMoveis::Miravel(Folha, true);
		Folha->SetCastShadow(true);
		// Borda de inox, chapa de chute, puxador de alavanca com trinco e dobradicas.
		for (float V : { 1.5f, HL * 100.f - 1.5f })
			Peca(Dob, 0, FVector(-WL * 50.f, 10.2f, V + 1.f), FRotator::ZeroRotator, FVector(WL, 0.006f, 0.03f), Inox);
		for (float Borda : { -1.5f, -WL * 100.f + 1.5f })
			Peca(Dob, 0, FVector(Borda, 10.2f, HL * 50.f + 1.f), FRotator::ZeroRotator, FVector(0.03f, 0.006f, HL), Inox);
		Peca(Dob, 0, FVector(-WL * 50.f, 10.3f, 16.f), FRotator::ZeroRotator, FVector(WL - 0.06f, 0.004f, 0.25f), Inox);
		const float XP = -WL * 100.f + 13.f;
		Peca(Dob, 0, FVector(XP, 12.5f, 108.f), FRotator::ZeroRotator, FVector(0.06f, 0.04f, 0.3f), Inox);
		Peca(Dob, 0, FVector(XP + 9.f, 16.f, 116.f), FRotator::ZeroRotator, FVector(0.24f, 0.035f, 0.035f), Inox);
		Peca(Dob, 2, FVector(XP + 21.f, 16.f, 116.f), FRotator::ZeroRotator, FVector(0.05f), Preto);
		for (float ZD : { 35.f, 175.f })
			Peca(Dob, 1, FVector(1.5f, 7.f, ZD), FRotator::ZeroRotator, FVector(0.045f, 0.045f, 0.2f), Inox);
		// Borracha de vedacao (perfil magnetico) no contorno de dentro da folha: encosta no batente aquecido.
		for (float V : { 3.f, HL * 100.f - 1.f })
			Peca(Dob, 0, FVector(-WL * 50.f, 0.5f, V), FRotator::ZeroRotator, FVector(WL - 0.05f, 0.012f, 0.025f), Borracha);
		for (float Borda : { -2.5f, -WL * 100.f + 2.5f })
			Peca(Dob, 0, FVector(Borda, 0.5f, HL * 50.f + 1.f), FRotator::ZeroRotator, FVector(0.025f, 0.012f, HL - 0.03f), Borracha);
		// Trava de seguranca interna: botao cogumelo vermelho com haste que atravessa a folha (abre por dentro
		// mesmo trancada) e placa amarela.
		Peca(Dob, 2, FVector(XP, -4.f, 108.f), FRotator::ZeroRotator, FVector(0.065f, 0.065f, 0.05f), Tinta(TEXT("#d62828"), 0.4f));
		Peca(Dob, 1, FVector(XP, -1.5f, 108.f), FRotator(0.f, 0.f, 90.f), FVector(0.02f, 0.02f, 0.05f), Inox);
		Peca(Dob, 0, FVector(XP, 0.7f, 101.f), FRotator::ZeroRotator, FVector(0.15f, 0.004f, 0.18f), Amarelo);
		Escrever(TEXT("EMERGENCIA"), FVector(XP, 0.2f, 100.f), FRotator(0.f, -90.f, 0.f), 2.f, FColor(170, 20, 20), 1, Dob);
		Escrever(TEXT("EMPURRE"), FVector(XP, 0.2f, 96.f), FRotator(0.f, -90.f, 0.f), 1.8f, FColor(60, 40, 10), 1, Dob);
		PortaCamara = PartesDep->Adicionar(TEXT("Porta da camara fria"), ETipoParte::Porta, Dob, FVector::ZeroVector, FRotator(0.f, -DEP_CAM_GIRO, 0.f), DEP_CAM_SEGUNDOS);
		PartesDep->Alvo(PortaCamara, Folha);
		PartesDep->DefinirConteudo(PortaCamara, TEXT("Dentro: 2 a 6 graus e 85 a 95% de umidade. Flores e folhagens de corte em baldes."));
		USoundBase* SomPorta = M->CarregarSom(TEXT("porta_camara"));
		PartesDep->DefinirSons(PortaCamara, SomPorta, SomPorta, 0.7f);
	}

	// ---- Cortina de tiras de PVC no vao, por dentro (empurrada quando o jogador passa) ----
	// Tiras de 200 mm com ~50% de sobreposicao, alternadas meio centimetro para frente e para tras.
	{
		UMaterialInterface* Tira = MatTira ? MatTira : M->Filme(TEXT("#cfe8f2"), 0.25f);
		const float XT = XDentro - 0.03f;
		Cubo(XT, PAlt - 0.005f, (PZ0 + PZ1) / 2.f, 0.04f, 0.04f, PZ1 - PZ0 + 0.12f, Inox, false);
		for (int32 i = 0; i < DEP_TIRAS; i++)
		{
			const float Z = FMath::Lerp(PZ0 + DEPCAM_TIRA_LARG / 2.f - 0.02f, PZ1 - DEPCAM_TIRA_LARG / 2.f + 0.02f, static_cast<float>(i) / (DEP_TIRAS - 1));
			const float Desvio = (i % 2 == 0 ? -1.f : 1.f) * DEPCAM_TIRA_DESVIO;
			USceneComponent* T = Pivo(nullptr, DepU(XT + Desvio, PAlt - 0.03f, Z));
			Peca(T, 0, FVector(0.f, 0.f, -(PAlt - 0.08f) * 50.f), FRotator::ZeroRotator, FVector(DEPCAM_TIRA_LARG, 0.002f, PAlt - 0.08f), Tira);
			Peca(T, 0, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.04f, 0.012f, 0.03f), Inox);   // grampo no trilho
			Tiras.Add(T);
		}
	}
}

// ======================= camara fria: estantes, baldes do estoque e carrinho =======================

void ADeposito::Estantes()
{
	UMaterialInterface* Inox = Tinta(TEXT("#cfd5d8"), 0.28f, 0.85f);
	UMaterialInterface* Cromado = Tinta(TEXT("#d9dee0"), 0.2f, 0.95f);
	UMaterialInterface* Tela = MatTela ? MatTela : Inox;
	UMaterialInterface* Etiqueta = Tinta(TEXT("#fbfbf7"), 0.8f);
	UMaterialInterface* Isopor = Tinta(TEXT("#f7f7f2"), 0.95f);
	UMaterialInterface* Kraft = Tinta(TEXT("#c49a6c"), 0.95f);
	UMaterialInterface* Borracha = Tinta(TEXT("#202224"), 0.8f);
	const float YP = DEPCAM_PISO_Y;

	// Balde de flores de plastico (BaldesExpo: aba, nervuras, pegas e agua) sem peca miravel: carrinho.
	auto BaldeSimples = [this](float BX, float BY, float BZ, int32 BCor, bool bAgua)
	{
		DepPilhaBaldes(GeoBaldes, M, bAgua ? AguaBaldes : nullptr, DepU(BX, BY, BZ), BCor, 1, false);
	};

	// ---- Estante em degraus de inox com tampos aramados e os baldes do estoque (parede oeste) ----
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	TArray<int32> Frios;
	for (int32 i = 0; i < Catalogo.Num(); i++)
		if (Catalogo[i].bRefrigerado) Frios.Add(i);
	const float RackCompr = DEP_RACK_PASSO * DEP_BALDES_DEGRAU + 0.3f;
	const float RackZC = DEP_RACK_Z0 + DEP_RACK_PASSO * (DEP_BALDES_DEGRAU - 1) / 2.f + 0.15f;
	const float RackZ0 = RackZC - RackCompr / 2.f + 0.04f, RackZ1 = RackZC + RackCompr / 2.f - 0.04f;
	int32 Usados = 0;
	for (int32 d = 0; d < DEP_DEGRAUS; d++)
	{
		const float YD = 0.25f + 0.3f * d;                   // tampo do degrau
		const float XD = -4.85f - 0.4f * d;                  // degrau da frente (baixo) ao de tras (alto)
		// Tampo aramado (a agua escorre e o ar frio passa), aba de inox na frente, pes de tubo e travessas.
		Solido(XD, YD - 0.0125f, RackZC, 0.4f, 0.025f, RackCompr, Tela);
		Cubo(XD + 0.195f, YD - 0.02f, RackZC, 0.02f, 0.05f, RackCompr, Inox);
		Cubo(XD + 0.18f, 0.12f, RackZC, 0.025f, 0.025f, RackCompr - 0.08f, Inox, false);
		for (int32 k = 0; k < 4; k++)
		{
			const float ZL = FMath::Lerp(RackZ0, RackZ1, k / 3.f);
			Cilindro(XD + 0.18f, (YP + YD - 0.025f) / 2.f, ZL, 0.03f, YD - 0.025f - YP, Inox, false, true);
			if (d == DEP_DEGRAUS - 1)
				Cilindro(XD - 0.18f, (YP + YD - 0.025f) / 2.f, ZL, 0.03f, YD - 0.025f - YP, Inox, false, true);
			Cubo(XD, YD - 0.04f, ZL, 0.38f, 0.025f, 0.025f, Inox, false);
		}
		for (int32 i = 0; i < DEP_BALDES_DEGRAU; i++)
		{
			// Degraus desencontrados meio passo: as etiquetas de tras aparecem entre os baldes da frente.
			const float Z = DEP_RACK_Z0 + i * DEP_RACK_PASSO + (d % 2) * DEP_RACK_PASSO * 0.5f;
			const int32 Item = Usados < Frios.Num() ? Frios[Usados] : INDEX_NONE;
			const FVector Fundo = DepU(XD, YD, Z);
			const float AltCm = DEP_BALDE_ALT * 100.f;
			// Balde de plastico de florista (aba, nervuras, pegas dos lados) com agua translucida 6 cm abaixo da borda.
			DepPilhaBaldes(GeoBaldes, M, AguaBaldes, Fundo, DepCorDoBalde(Item, i + 2 * d), 1, false);
			// Peca invisivel do tamanho do balde: e nela que o jogador mira (dica com o estoque).
			UStaticMeshComponent* Corpo = Peca(nullptr, 1, Fundo + FVector(0.f, 0.f, AltCm * 0.5f), FRotator::ZeroRotator, FVector(DEP_BALDE_DIAM, DEP_BALDE_DIAM, DEP_BALDE_ALT), nullptr);
			Corpo->SetHiddenInGame(true);
			if (Item == INDEX_NONE) continue;
			Usados++;
			// Etiqueta branca na frente do balde (nome e quantas hastes tem), com a faixa da categoria em cima
			// (rosa = flor, verde = folhagem).
			UPartesMoveis::Miravel(Corpo, false);
			const float XEt = XD + (BaldesExpo::RaioEm(DepFormaBalde(), 17.f) + 0.7f) / 100.f;   // encostada na parede conica
			Cubo(XEt, YD + 0.17f, Z, 0.008f, 0.09f, 0.2f, Etiqueta, false);
			Cubo(XEt + 0.001f, YD + 0.209f, Z, 0.008f, 0.012f, 0.2f, Tinta(Catalogo[Item].Cat == ECatBuque::Folhagem ? TEXT("#3fae6a") : TEXT("#e2477e"), 0.6f), false);
			Escrever(Catalogo[Item].Nome, DepU(XEt + 0.006f, YD + 0.19f, Z), FRotator(0.f, 90.f, 0.f), 2.2f, FColor(30, 50, 40));
			FMostraEstoque Mo;
			Mo.Item = Item;
			Mo.Base = Fundo + FVector(0.f, 0.f, AltCm - DEP_AGUA_ABAIXO);
			Mo.Alvo = Corpo;
			Mo.Numero = Escrever(TEXT("0"), DepU(XEt + 0.006f, YD + 0.15f, Z), FRotator(0.f, 90.f, 0.f), 3.2f, FColor(181, 18, 43));
			Mostras.Add(Mo);
		}
	}
	// Embaixo do degrau alto: caixas compridas de flores do atacado, desmontadas e guardadas.
	for (int32 k = 0; k < 2; k++)
		Cubo(-5.64f, YP + 0.06f + k * 0.125f, -2.95f, 0.3f, 0.12f, 0.9f, Kraft);
	Cubo(-5.64f, YP + 0.06f, 0.f, 0.3f, 0.12f, 0.9f, Kraft);
	Cubo(-5.64f + 0.151f, YP + 0.07f, 0.f, 0.004f, 0.04f, 0.6f, Tinta(TEXT("#2f6a2a"), 0.8f), false);

	// ---- Prateleira aramada na parede norte: caixas de isopor e baldes reserva encaixados ----
	{
		const float X0P = -4.55f, X1P = -1.9f, ZP = DEPCAM_Z1 - DEPCAM_PAINEL / 2.f - 0.2f;
		for (float Y : { 0.5f, 1.05f, 1.6f })
			Solido((X0P + X1P) / 2.f, Y, ZP, X1P - X0P, 0.02f, 0.4f, Tela);
		for (float X : { X0P + 0.02f, X1P - 0.02f })
			for (float DZ : { -0.18f, 0.18f })
				Cilindro(X, (YP + 1.7f) / 2.f, ZP + DZ, 0.025f, 1.7f - YP, Cromado, true, true);
		for (int32 i = 0; i < 3; i++)
			Cubo(X0P + 0.45f + i * 0.85f, 1.05f + 0.13f, ZP, 0.6f, 0.24f, 0.36f, Isopor);
		for (int32 i = 0; i < 3; i++)
			DepPilhaBaldes(GeoBaldes, M, nullptr, DepU(X0P + 0.5f + i * 1.0f, 0.51f, ZP), i, 3, true);
		Cubo(X0P + 1.2f, 1.6f + 0.1f, ZP, 0.5f, 0.18f, 0.34f, Isopor);
	}

	// ---- Estantes aramadas cromadas na parede sul (embaixo do evaporador): reservas e insumos ----
	{
		const float ZC = DEPCAM_ZI0 + DEPEST_PROF / 2.f + 0.02f;
		UMaterialInterface* Galao = Tinta(TEXT("#f4f4ee"), 0.5f);
		UMaterialInterface* TampaVerde = Tinta(TEXT("#2f8a4a"), 0.5f);
		UMaterialInterface* Espuma = Tinta(TEXT("#3f7a3a"), 0.95f);
		for (int32 u = 0; u < static_cast<int32>(UE_ARRAY_COUNT(DEPEST_UNIDADES)); u++)
		{
			const float UX = DEPEST_UNIDADES[u];
			for (float SX : { -1.f, 1.f })
				for (float SZ : { -1.f, 1.f })
					Cilindro(UX + SX * (DEPEST_LARG / 2.f - 0.015f), (YP + DEPEST_TOPO) / 2.f, ZC + SZ * (DEPEST_PROF / 2.f - 0.015f), 0.025f, DEPEST_TOPO - YP, Cromado, true, true);
			for (float Y : DEPEST_NIVEIS)
				Solido(UX, Y, ZC, DEPEST_LARG, 0.02f, DEPEST_PROF, Tela);
			// Embaixo: caixas de isopor (transporte das flores).
			for (float SX : { -0.35f, 0.35f })
				Cubo(UX + SX, DEPEST_NIVEIS[0] + 0.15f, ZC, 0.6f, 0.28f, 0.4f, Isopor);
			// Segundo nivel: baldes encaixados (reserva), um de cada cor.
			for (int32 k = 0; k < 3; k++)
				DepPilhaBaldes(GeoBaldes, M, nullptr, DepU(UX - 0.42f + k * 0.42f, DEPEST_NIVEIS[1] + 0.01f, ZC), (k + u) % 3, 2, false);
			// Terceiro nivel: galoes de conservante floral e espuma floral (unidade 0) ou borrifadores (unidade 1).
			const float Y3 = DEPEST_NIVEIS[2] + 0.01f;
			if (u == 0)
			{
				for (int32 j = 0; j < 3; j++)
				{
					const float GX = UX - 0.45f + j * 0.16f;
					Cubo(GX, Y3 + 0.13f, ZC, 0.12f, 0.26f, 0.1f, Galao);
					Cilindro(GX + 0.03f, Y3 + 0.275f, ZC, 0.04f, 0.03f, TampaVerde, false, false);
					Cubo(GX, Y3 + 0.12f, ZC - 0.051f, 0.1f, 0.08f, 0.002f, TampaVerde, false);
				}
				for (int32 j = 0; j < 6; j++)
					Cubo(UX + 0.15f + (j % 3) * 0.13f, Y3 + 0.04f + (j / 3) * 0.08f, ZC, 0.12f, 0.075f, 0.23f, Espuma);
			}
			else
			{
				for (int32 j = 0; j < 4; j++)
				{
					const float GX = UX - 0.45f + j * 0.12f;
					Cilindro(GX, Y3 + 0.1f, ZC, 0.07f, 0.2f, Galao, false, true);
					Cubo(GX, Y3 + 0.23f, ZC - 0.01f, 0.035f, 0.06f, 0.06f, TampaVerde, false);
				}
				Inst(1, Tinta(TEXT("#d9d2c0"), 0.6f), FTransform(FRotator(0.f, 0.f, 90.f), DepU(UX + 0.35f, Y3 + 0.1f, ZC), FVector(0.2f, 0.2f, 0.3f)), false, true);
			}
			// Topo: caixas compridas de papelao (como as flores chegam do atacado).
			Cubo(UX, DEPEST_NIVEIS[3] + 0.07f, ZC, 1.1f, 0.12f, 0.36f, Kraft);
			Cubo(UX + 0.05f, DEPEST_NIVEIS[3] + 0.195f, ZC + 0.02f, 1.0f, 0.12f, 0.34f, Kraft);
		}
	}

	// ---- Carrinho de inox de dois andares com baldes de agua limpa (prontos para o recebimento) ----
	{
		const float CX = DEPCAR_X, CZ = DEPCAR_Z, CL = 0.8f, CP = 0.62f;
		for (float Y : { 0.2f, 0.62f })
			Solido(CX, Y, CZ, CL, 0.03f, CP, Inox);
		for (float SX : { -1.f, 1.f })
			for (float SZ : { -1.f, 1.f })
			{
				const float RX = CX + SX * (CL / 2.f - 0.02f), RZ = CZ + SZ * (CP / 2.f - 0.02f);
				Cilindro(RX, 0.41f, RZ, 0.025f, 0.46f, Inox, false, true);
				Cubo(RX, 0.15f, RZ, 0.04f, 0.04f, 0.04f, Inox, false);
				Inst(1, Borracha, FTransform(FRotator(0.f, 0.f, 90.f), DepU(RX, YP + 0.05f, RZ), FVector(0.1f, 0.1f, 0.035f)), false, true);
			}
		// Alca do lado da porta.
		for (float SZ : { -1.f, 1.f })
			Haste(DepU(CX + CL / 2.f - 0.02f, 0.62f, CZ + SZ * 0.22f), DepU(CX + CL / 2.f + 0.06f, 0.95f, CZ + SZ * 0.22f), 1.2f, Inox, true);
		Haste(DepU(CX + CL / 2.f + 0.06f, 0.95f, CZ - 0.24f), DepU(CX + CL / 2.f + 0.06f, 0.95f, CZ + 0.24f), 1.4f, Inox, true);
		for (int32 k = 0; k < 4; k++)
			BaldeSimples(CX + ((k % 2) - 0.5f) * 0.36f, 0.635f, CZ + ((k / 2) - 0.5f) * 0.3f, (k + 1) % 3, true);
		DepPilhaBaldes(GeoBaldes, M, nullptr, DepU(CX, 0.215f, CZ), 0, 2, false);
	}
}

// ======================= camara fria: evaporador de dupla descarga =======================

void ADeposito::Evaporador()
{
	UMaterialInterface* Branco = Tinta(TEXT("#eef1f2"), 0.45f, 0.15f);
	UMaterialInterface* Inox = Tinta(TEXT("#cfd5d8"), 0.28f, 0.85f);
	UMaterialInterface* Aleta = Tinta(TEXT("#c3ccd1"), 0.35f, 0.75f);        // aluminio das aletas
	UMaterialInterface* Serpentina = Tinta(TEXT("#4f585e"), 0.6f, 0.3f);     // tubos escuros atras das aletas
	UMaterialInterface* Cobre = Tinta(TEXT("#c87533"), 0.35f, 0.85f);
	UMaterialInterface* Isolante = Tinta(TEXT("#1b1d1e"), 0.9f);
	UMaterialInterface* Pvc = Tinta(TEXT("#f4f4f0"), 0.5f);
	UMaterialInterface* Cabo = Tinta(TEXT("#8a8f92"), 0.6f);
	UMaterialInterface* Pa = Tinta(TEXT("#3a4045"), 0.5f, 0.2f);
	UMaterialInterface* Grade = Tinta(TEXT("#2a2f33"), 0.45f, 0.6f);
	const float EX = DEPEVA_X, EZ = DEPEVA_Z, EL = DEPEVA_COMPR, EP = DEPEVA_PROF, EH = DEPEVA_ALT;
	const float YT = DEPCAM_FORRO - DEPEVA_FOLGA, YB = YT - EH;        // topo e fundo do gabinete
	const float YMeio = (YT - 0.04f + YB + 0.03f) / 2.f, HBloco = YT - YB - 0.07f;

	// Gabinete branco: tampa, cabeceiras e faixa central de baixo (onde ficam os ventiladores); tirantes no forro.
	Cubo(EX, YT - 0.02f, EZ, EL, 0.04f, EP, Branco);
	for (float S : { -1.f, 1.f })
		Cubo(EX + S * (EL / 2.f - 0.02f), (YT + YB) / 2.f, EZ, 0.04f, EH, EP, Branco);
	Cubo(EX, YB + 0.015f, EZ, EL - 0.08f, 0.03f, 0.36f, Branco);
	for (float SX : { -1.f, 1.f })
		for (float SZ : { -1.f, 1.f })
			Haste(DepU(EX + SX * (EL / 2.f - 0.1f), YT, EZ + SZ * (EP / 2.f - 0.1f)), DepU(EX + SX * (EL / 2.f - 0.1f), DEPCAM_FORRO, EZ + SZ * (EP / 2.f - 0.1f)), 0.6f, Inox);

	// Serpentina nos dois lados compridos: bloco escuro com aletas de aluminio na face por onde o ar sai,
	// bandeja de inox embaixo (recolhe a agua do degelo) e curvas de cobre aparecendo nas cabeceiras.
	const float ZBloco = EP / 2.f - 0.09f;
	const float LAletas = EL - 0.1f;
	const int32 NAletas = FMath::FloorToInt(LAletas / DEPEVA_ALETA_PASSO);
	for (float S : { -1.f, 1.f })
	{
		const float ZS = EZ + S * ZBloco;
		Cubo(EX, YMeio, ZS, EL - 0.08f, HBloco, 0.16f, Serpentina, false);
		const float ZFace = EZ + S * (EP / 2.f - 0.015f);
		for (int32 k = 0; k < NAletas; k++)
			Cubo(EX - LAletas / 2.f + (k + 0.5f) * DEPEVA_ALETA_PASSO, YMeio, ZFace, 0.0015f, HBloco - 0.01f, 0.03f, Aleta, false);
		Cubo(EX, YB - 0.01f, ZS, EL, 0.02f, 0.2f, Inox, false);
		for (int32 r = 0; r < 3; r++)
			for (float C : { -1.f, 1.f })
				for (float DZ : { -0.04f, 0.04f })
					Inst(1, Cobre, FTransform(FRotator(0.f, 0.f, 90.f), DepU(EX + C * (EL / 2.f + 0.012f), YB + 0.08f + r * 0.06f, ZS + DZ), FVector(0.016f, 0.016f, 0.03f)), false, false);
	}

	// Dois ventiladores embaixo (sugam o ar da sala para cima), com bocal, grade e pas girando.
	for (float FX : { -0.32f, 0.32f })
	{
		Cilindro(EX + FX, YB - 0.005f, EZ, 0.34f, 0.01f, Serpentina, false, false);
		// Pivo com o X local para cima: o giro (roll) do Tick vira giro em volta da vertical.
		USceneComponent* V = Pivo(nullptr, DepU(EX + FX, YB - 0.03f, EZ), FRotator(90.f, 0.f, 0.f));
		Peca(V, 1, FVector::ZeroVector, FRotator(90.f, 0.f, 0.f), FVector(0.06f, 0.06f, 0.03f), Pa);
		for (int32 k = 0; k < 5; k++)
		{
			const FRotator R(0.f, 0.f, 72.f * k);
			Peca(V, 0, R.RotateVector(FVector(0.6f, 0.f, 8.f)), FRotator(0.f, 0.f, 72.f * k), FVector(0.006f, 0.055f, 0.13f), Pa);
		}
		Ventoinhas.Add(V);
		Inst(1, M->Filme(TEXT("#2a2f33"), 0.22f), FTransform(FRotator::ZeroRotator, DepU(EX + FX, YB - 0.06f, EZ), FVector(0.34f, 0.34f, 0.004f)), false, false);
		for (int32 k = 0; k < 4; k++)
			Inst(0, Grade, FTransform(FRotator(0.f, 45.f * k, 0.f), DepU(EX + FX, YB - 0.057f, EZ), FVector(0.34f, 0.004f, 0.004f)), false, false);
	}

	// Plaqueta na cabeceira, dreno de PVC das bandejas (sai pela parede sul) e linhas frigorificas ate a parede oeste
	// (a unidade condensadora fica la fora): succao com isolante preto, linha de liquido de cobre e cabo.
	Cubo(EX + EL / 2.f + 0.002f, YB + 0.17f, EZ, 0.004f, 0.06f, 0.12f, Tinta(TEXT("#9aa3a8"), 0.4f, 0.6f), false);
	{
		const float XDr = EX + EL / 2.f - 0.06f, YDr = YB - 0.035f;
		for (float S : { -1.f, 1.f })
			Haste(DepU(XDr, YB - 0.01f, EZ + S * ZBloco), DepU(XDr, YDr, EZ + S * ZBloco), 1.2f, Pvc);
		Haste(DepU(XDr, YDr, EZ + ZBloco), DepU(XDr, YDr, EZ - ZBloco), 1.2f, Pvc);
		Haste(DepU(XDr, YDr, EZ - ZBloco), DepU(XDr, YDr, DEPCAM_ZI0), 1.2f, Pvc);
	}
	{
		const float YL = YT - 0.08f, ZL = EZ - 0.12f, XCab = EX - EL / 2.f;
		Haste(DepU(XCab, YL, ZL), DepU(DEPCAM_XI0, YL, ZL), 1.8f, Isolante);
		Haste(DepU(XCab, YL - 0.05f, ZL + 0.06f), DepU(DEPCAM_XI0, YL - 0.05f, ZL + 0.06f), 0.5f, Cobre);
		Haste(DepU(XCab, YL + 0.03f, EZ + 0.15f), DepU(DEPCAM_XI0, YL + 0.03f, EZ + 0.15f), 0.6f, Cabo);
	}
	SomEvaporador = M->Som(TEXT("exaustor"), DepU(EX, YB, EZ), 0.16f, 800.f, true);
}

// ======================= camara fria: controlador, termo-higrometro, luz de emergencia e alarme =======================

void ADeposito::Instrumentos()
{
	UMaterialInterface* Preto = Tinta(TEXT("#1c1f21"), 0.5f);
	UMaterialInterface* Cinza = Tinta(TEXT("#6b7276"), 0.5f);
	UMaterialInterface* Plastico = Tinta(TEXT("#f2f2ee"), 0.5f);
	const float XFora = DEPCAM_X1 + DEPCAM_PAINEL / 2.f, XDentro = DEPCAM_X1 - DEPCAM_PAINEL / 2.f;
	const float PZ0 = DEPCAM_PORTA_Z0, PZ1 = DEPCAM_PORTA_Z1;
	const FRotator ParaCorredor(0.f, 90.f, 0.f), ParaDentro(0.f, -90.f, 0.f);

	// ---- Controlador digital do lado de fora da porta: temperatura (vermelho) e umidade relativa (verde) ----
	{
		const float ZT = PZ0 - 0.42f, YC = 1.5f;
		Cubo(XFora + 0.025f, YC, ZT, 0.04f, 0.2f, 0.24f, Preto, false);
		Controlador = Peca(nullptr, 0, DepU(XFora + 0.046f, YC + 0.022f, ZT), FRotator::ZeroRotator, DepUT(0.003f, 0.11f, 0.19f), Tinta(TEXT("#1a0707"), 0.3f));
		UPartesMoveis::Miravel(Controlador, false);
		Termometro = Escrever(TEXT("4,0 C"), DepU(XFora + 0.05f, YC + 0.042f, ZT), ParaCorredor, 5.5f, FColor(255, 70, 50));
		Higrometro = Escrever(TEXT("UR 90%"), DepU(XFora + 0.05f, YC - 0.006f, ZT), ParaCorredor, 2.8f, FColor(90, 230, 120));
		Escrever(TEXT("CAMARA 1"), DepU(XFora + 0.05f, YC + 0.085f, ZT), ParaCorredor, 1.6f, FColor(200, 200, 200));
		for (int32 k = 0; k < 3; k++)
			Cubo(XFora + 0.047f, YC - 0.07f, ZT - 0.05f + k * 0.05f, 0.004f, 0.018f, 0.03f, Cinza, false);
		Haste(DepU(XFora + 0.02f, YC + 0.1f, ZT + 0.08f), DepU(XFora + 0.02f, DEPCAM_FORRO + 0.12f, ZT + 0.08f), 0.8f, Cinza);
	}
	// ---- Termo-higrometro de parede por dentro (visor LCD), ao lado da porta ----
	{
		const float XI = XDentro - 0.0125f, ZI = 0.3f, YI = 1.55f;
		Cubo(XI, YI, ZI, 0.025f, 0.16f, 0.12f, Plastico, false);
		Cubo(XI - 0.0135f, YI + 0.015f, ZI, 0.002f, 0.09f, 0.1f, Tinta(TEXT("#b9c4a5"), 0.4f), false);
		TermometroDentro = Escrever(TEXT("4,0 C"), DepU(XI - 0.016f, YI + 0.035f, ZI), ParaDentro, 3.f, FColor(30, 40, 30));
		HigrometroDentro = Escrever(TEXT("UR 90%"), DepU(XI - 0.016f, YI - 0.005f, ZI), ParaDentro, 2.2f, FColor(30, 40, 30));
		Escrever(TEXT("TERMO-HIGROMETRO"), DepU(XI - 0.016f, YI - 0.058f, ZI), ParaDentro, 1.2f, FColor(80, 80, 80));
	}
	// ---- Luz de emergencia (autonoma, apagada; so o LED verde de carga aceso) em cima da porta, por dentro ----
	{
		const float XI = XDentro - 0.035f, ZM = (PZ0 + PZ1) / 2.f, YE = 2.32f;
		Cubo(XI, YE, ZM, 0.06f, 0.09f, 0.32f, Plastico, false);
		for (float S : { -1.f, 1.f })
			Cubo(XI - 0.031f, YE - 0.01f, ZM + S * 0.08f, 0.004f, 0.04f, 0.1f, Tinta(TEXT("#dfe6ea"), 0.2f), false);
		Cubo(XI - 0.031f, YE + 0.03f, ZM, 0.004f, 0.008f, 0.008f, M->Emissivo(TEXT("#35e06a"), 20.f), false);
	}
	// ---- Botao de alarme de pessoa presa (amarelo e vermelho), ao lado da porta por dentro ----
	{
		const float ZA = PZ0 - 0.28f;
		Cubo(XDentro - 0.006f, 1.25f, ZA, 0.01f, 0.16f, 0.12f, Tinta(TEXT("#f2c12e"), 0.6f), false);
		Inst(1, Tinta(TEXT("#d62828"), 0.4f), FTransform(FRotator(0.f, 0.f, 90.f), DepU(XDentro - 0.02f, 1.27f, ZA), FVector(0.045f, 0.045f, 0.03f)), false, false);
		Escrever(TEXT("ALARME"), DepU(XDentro - 0.012f, 1.205f, ZA), ParaDentro, 1.6f, FColor(60, 40, 10));
	}
}

// ======================= camara fria: nevoa fria (barata: planos com material animado, sem Tick) =======================

void ADeposito::Nevoa()
{
	// Sem o M_CamaraNevoa (projeto ainda nao rodou o etapa_camara.py) nao ha nevoa: plano liso ficaria feio.
	if (!MatNevoa) return;
	const float YB = DEPCAM_FORRO - DEPEVA_FOLGA - DEPEVA_ALT;
	const float ZNorte = DEPEVA_Z + DEPEVA_PROF / 2.f, ZSul = DEPEVA_Z - DEPEVA_PROF / 2.f;
	// Ar frio saindo pelos lados do evaporador: um lencol inclinado para a porta e cortinas caindo.
	PlanoNevoa(DepU(DEPEVA_X, YB - 0.12f, ZNorte + 0.45f), FRotator(-22.f, 0.f, 0.f), 100.f, 125.f, MatNevoa);
	PlanoNevoa(DepU(DEPEVA_X, YB - 0.35f, ZNorte + 0.25f), FRotator(90.f, 0.f, 0.f), 70.f, 120.f, MatNevoa);
	PlanoNevoa(DepU(DEPEVA_X, YB - 0.3f, ZSul - 0.12f), FRotator(90.f, 0.f, 0.f), 60.f, 120.f, MatNevoa);

	// Porta aberta: o ar frio escorre rente ao chao para o corredor e condensa no vao (aparece so com a porta aberta).
	MatNevoaPorta = MidDaEtapa(TEXT("M_CamaraNevoa"));
	if (!MatNevoaPorta) return;
	MatNevoaPorta->SetScalarParameterValue(TEXT("Opacidade"), 0.f);
	MatNevoaPorta->SetScalarParameterValue(TEXT("Velocidade"), 1.6f);
	const float ZM = (DEPCAM_PORTA_Z0 + DEPCAM_PORTA_Z1) / 2.f, XF = DEPCAM_X1 + DEPCAM_PAINEL / 2.f;
	NevoaPorta.Add(PlanoNevoa(DepU(XF + 0.35f, 0.1f, ZM), FRotator::ZeroRotator, 150.f, 170.f, MatNevoaPorta));
	NevoaPorta.Add(PlanoNevoa(DepU(XF + 0.12f, 0.55f, ZM), FRotator(0.f, 0.f, 90.f), 120.f, 100.f, MatNevoaPorta));
	for (UStaticMeshComponent* Plano : NevoaPorta)
		if (Plano) Plano->SetVisibility(false);
}

// ======================= estoque seco: estantes de aco com papeis e fitas =======================

void ADeposito::EstoqueSeco()
{
	UMaterialInterface* Aco = Tinta(TEXT("#9aa3a8"), 0.5f, 0.6f);
	UMaterialInterface* Chapa = Tinta(TEXT("#c3c9cc"), 0.45f, 0.5f);
	UMaterialInterface* Etiqueta = Tinta(TEXT("#fbfbf7"), 0.8f);
	UMaterialInterface* Papelao = Tinta(TEXT("#c49a6c"), 0.95f);
	const float ZC = DEP_EST_Z, Fundo = DEP_EST_FUNDO, Larg = DEP_EST_LARG;
	for (float XU : DEP_EST_X)
	{
		for (float SX : { -1.f, 1.f })
			for (float SZ : { -1.f, 1.f })
				Solido(XU + SX * (Larg / 2.f - 0.02f), 1.0f, ZC + SZ * (Fundo / 2.f - 0.02f), 0.04f, 2.0f, 0.04f, Aco);
		for (float Y : DEP_EST_NIVEIS)
		{
			Solido(XU, Y, ZC, Larg, 0.03f, Fundo, Chapa);
			Cubo(XU, Y - 0.025f, ZC - Fundo / 2.f + 0.005f, Larg, 0.05f, 0.01f, Aco, false);
		}
		// Embaixo: caixas de papelao; em cima: caixas e vasos de reserva.
		for (int32 i = 0; i < 3; i++)
		{
			Cubo(XU - 0.5f + i * 0.5f, 0.135f + 0.16f, ZC, 0.44f, 0.32f, 0.38f, Papelao);
			Cubo(XU - 0.5f + i * 0.5f, 1.915f + 0.12f, ZC + 0.02f, 0.4f, 0.24f, 0.34f, Papelao);
		}
	}
	// Lugares: papeis nas prateleiras de 1,0 e 0,55 m; fitas na de 1,45 m (mais a vista).
	struct FDepLugar { float X; float Y; };
	TArray<FDepLugar> LugaresPapel, LugaresFita;
	for (float Y : { 1.0f, 0.55f })
		for (float XU : DEP_EST_X)
			for (float SX : { -0.4f, 0.4f })
				LugaresPapel.Add({ XU + SX, Y });
	for (float Y : { 1.45f, 0.55f })
		for (float XU : DEP_EST_X)
			for (float SX : { -0.4f, 0.4f })
				LugaresFita.Add({ XU + SX, Y });
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	int32 NPapel = 0, NFita = 0;
	TArray<FVector2f> Ocupados;
	for (int32 i = 0; i < Catalogo.Num(); i++)
	{
		if (Catalogo[i].bRefrigerado) continue;
		const bool bFita = Catalogo[i].Cat == ECatBuque::Fita;
		TArray<FDepLugar>& Lista = bFita ? LugaresFita : LugaresPapel;
		int32& Prox = bFita ? NFita : NPapel;
		// Pula lugar ja usado pela outra categoria (a prateleira de 0,55 m e dividida).
		while (Lista.IsValidIndex(Prox) && Ocupados.Contains(FVector2f(Lista[Prox].X, Lista[Prox].Y))) Prox++;
		if (!Lista.IsValidIndex(Prox)) continue;
		const FDepLugar Lugar = Lista[Prox++];
		Ocupados.Add(FVector2f(Lugar.X, Lugar.Y));
		const float ZFrente = ZC - Fundo / 2.f - 0.006f;
		UStaticMeshComponent* Placa = Peca(nullptr, 0, DepU(Lugar.X, Lugar.Y - 0.045f, ZFrente), FRotator::ZeroRotator, DepUT(0.34f, 0.07f, 0.008f), Etiqueta);
		UPartesMoveis::Miravel(Placa, false);
		Escrever(Catalogo[i].Nome, DepU(Lugar.X, Lugar.Y - 0.033f, ZFrente - 0.006f), FRotator(0.f, 180.f, 0.f), 2.3f, FColor(30, 50, 40));
		FMostraEstoque Mo;
		Mo.Item = i;
		Mo.Base = DepU(Lugar.X, Lugar.Y + 0.015f, ZC);
		Mo.Alvo = Placa;
		Mo.Numero = Escrever(TEXT("0"), DepU(Lugar.X, Lugar.Y - 0.062f, ZFrente - 0.006f), FRotator(0.f, 180.f, 0.f), 2.8f, FColor(181, 18, 43));
		Mostras.Add(Mo);
	}
	// Placa na parede de cima das estantes.
	Cubo(3.85f, 2.4f, DEP_ZI1 - 0.02f, 1.6f, 0.26f, 0.02f, Tinta(TEXT("#efdcbc"), 0.8f), false);
	Escrever(TEXT("PAPEIS  E  FITAS"), DepU(3.85f, 2.4f, DEP_ZI1 - 0.035f), FRotator(0.f, 180.f, 0.f), 9.f, FColor(31, 94, 66));
}

// ======================= recebimento: porta de enrolar, paletes e caixotes de entrega =======================

void ADeposito::Recebimento()
{
	UMaterialInterface* Aco = Tinta(TEXT("#aab2b6"), 0.45f, 0.6f);
	UMaterialInterface* AcoEscuro = Tinta(TEXT("#7d868b"), 0.5f, 0.6f);
	UMaterialInterface* Amarelo = Tinta(TEXT("#f2c12e"), 0.6f);
	UMaterialInterface* Preto = Tinta(TEXT("#1c1c1c"), 0.8f);
	UMaterialInterface* Pinus = Tinta(TEXT("#d8b98a"), 0.9f);
	UMaterialInterface* Kraft = Tinta(TEXT("#c49a6c"), 0.95f);
	UMaterialInterface* KraftEscuro = Tinta(TEXT("#a87e52"), 0.95f);
	const float ZC = (DEP_ENR_Z0 + DEP_ENR_Z1) / 2.f, W = DEP_ENR_Z1 - DEP_ENR_Z0, HA = DEP_ENR_ALT;

	// ---- Porta de enrolar (E abre/fecha): a folha enrola para dentro da caixa do rolo ----
	Cubo(DEP_XI1 - 0.2f, HA + 0.2f, ZC, 0.4f, 0.42f, W + 0.2f, AcoEscuro);
	for (float S : { -1.f, 1.f })
		Cubo(DEP_XI1 - 0.04f, HA / 2.f, ZC + S * (W / 2.f + 0.03f), 0.08f, HA, 0.06f, AcoEscuro, false);
	{
		USceneComponent* Rolo = Pivo(nullptr, DepU(DEP_X1, HA, ZC));
		UStaticMeshComponent* Folha = Peca(Rolo, 0, FVector(0.f, 0.f, -HA * 50.f), FRotator::ZeroRotator, FVector(W, 0.03f, HA), Aco);
		UPartesMoveis::Miravel(Folha, true);
		Folha->SetCastShadow(true);
		for (int32 k = 1; k < 10; k++)
			for (float Lado : { -1.f, 1.f })
				Peca(Rolo, 0, FVector(0.f, Lado * 1.8f, -HA * 100.f * k / 10.f), FRotator::ZeroRotator, FVector(W, 0.006f, 0.012f), AcoEscuro);
		Peca(Rolo, 0, FVector(0.f, -2.f, -HA * 100.f + 4.f), FRotator::ZeroRotator, FVector(W, 0.02f, 0.06f), AcoEscuro);
		Peca(Rolo, 0, FVector(0.f, -4.f, -HA * 100.f + 18.f), FRotator::ZeroRotator, FVector(0.3f, 0.03f, 0.03f), Preto);
		PortaEnrolar = PartesDep->Adicionar(TEXT("Porta de enrolar do recebimento"), ETipoParte::Enrolar, Rolo, FVector::ZeroVector, FRotator::ZeroRotator, 1.6f);
		PartesDep->DefinirEscalaAberta(PortaEnrolar, FVector(1.f, 1.f, 0.05f));
		PartesDep->Alvo(PortaEnrolar, Folha);
		USoundBase* SomRolo = M->CarregarSom(TEXT("porta_enrolar"));
		PartesDep->DefinirSons(PortaEnrolar, SomRolo, SomRolo, 0.6f);
	}
	// Faixa zebrada no chao, para-choques de borracha e placa RECEBIMENTO por fora.
	for (int32 k = 0; k < 9; k++)
		Cubo(DEP_XI1 - 0.25f, 0.042f, DEP_ENR_Z0 + 0.12f + k * 0.245f, 0.3f, 0.006f, 0.12f, k % 2 ? Preto : Amarelo, false);
	for (float Z : { DEP_ENR_Z0 - 0.15f, DEP_ENR_Z1 + 0.15f })
		Cubo(DEP_X1 + DEP_MEIA + 0.06f, 0.45f, Z, 0.12f, 0.25f, 0.18f, Preto);
	Cubo(DEP_X1 + DEP_MEIA + 0.01f, HA + 0.3f, ZC, 0.02f, 0.26f, 1.6f, Tinta(TEXT("#2f5d46"), 0.45f, 0.35f), false);
	Escrever(TEXT("RECEBIMENTO"), DepU(DEP_X1 + DEP_MEIA + 0.025f, HA + 0.3f, ZC), FRotator(0.f, 90.f, 0.f), 10.f, FColor::White);

	// ---- Dois paletes de pinus no chao ----
	for (float PX : DEP_PALETE_X)
	{
		for (float DZ : { -0.45f, 0.f, 0.45f })
			Solido(PX, 0.05f, DEP_PALETE_Z + DZ, 1.2f, 0.09f, 0.1f, Pinus);
		for (int32 k = 0; k < 7; k++)
			Cubo(PX - 0.54f + k * 0.18f, DEP_PALETE_ALT - 0.02f, DEP_PALETE_Z, 0.12f, 0.022f, 1.0f, Pinus);
	}

	// ---- Caixotes de entrega (escondidos ate chegar encomenda): 2 x 2 por camada, duas camadas por palete ----
	for (int32 p = 0; p < static_cast<int32>(UE_ARRAY_COUNT(DEP_PALETE_X)); p++)
		for (int32 Camada = 0; Camada < 2; Camada++)
			for (int32 j = 0; j < 4; j++)
			{
				const float X = DEP_PALETE_X[p] + ((j % 2) - 0.5f) * (DEP_CAIXOTE_X + 0.04f);
				const float Z = DEP_PALETE_Z + ((j / 2) - 0.5f) * (DEP_CAIXOTE_Z + 0.04f);
				const float Y = DEP_PALETE_ALT + Camada * (DEP_CAIXOTE_Y + 0.025f);
				FCaixoteEntrega C;
				C.Pivo = Pivo(nullptr, DepU(X, Y, Z));
				C.Corpo = Peca(C.Pivo.Get(), 0, FVector(0.f, 0.f, DEP_CAIXOTE_Y * 50.f), FRotator::ZeroRotator, DepUT(DEP_CAIXOTE_X, DEP_CAIXOTE_Y, DEP_CAIXOTE_Z), Kraft);
				C.Tampa = Peca(C.Pivo.Get(), 0, FVector(0.f, 0.f, DEP_CAIXOTE_Y * 100.f + 1.f), FRotator::ZeroRotator, DepUT(DEP_CAIXOTE_X + 0.02f, 0.02f, DEP_CAIXOTE_Z + 0.02f), KraftEscuro);
				C.Rotulo = Escrever(TEXT(""), FVector(DEP_CAIXOTE_Z * 50.f + 0.6f, 0.f, DEP_CAIXOTE_Y * 50.f), FRotator::ZeroRotator, 4.f, FColor(40, 30, 20), 1, C.Pivo.Get());
				C.Pivo->SetVisibility(false, true);
				Caixotes.Add(C);
			}
}

// ======================= mural digital de gestao (parede leste, agente GESTAO) =======================

void ADeposito::QuadroDeEncomendas()
{
	// Tela digital de 1,4 x 0,875 m (16:10) presa na parede: caixa preta, moldura de aluminio, LED de ligado e a tela
	// em render target (UFlorTela, desenhada em GestaoTela.cpp). Sem o material da tela: painel emissivo e texto 3D.
	const float XQ = DEP_XI1, ZQ = DEP_QUADRO_Z, YQ = DEP_QUADRO_Y;
	const float LT = DEP_QUADRO_LARG + 2.f * DEP_MURAL_BORDA, AT = DEP_QUADRO_ALT + 2.f * DEP_MURAL_BORDA;
	UMaterialInterface* Caixa = Tinta(TEXT("#15181a"), 0.35f, 0.2f);
	UMaterialInterface* Aluminio = Tinta(TEXT("#a9b1b6"), 0.3f, 0.9f);
	PainelQuadro = Peca(nullptr, 0, DepU(XQ - DEP_MURAL_FUNDO / 2.f, YQ, ZQ), FRotator::ZeroRotator, DepUT(DEP_MURAL_FUNDO, AT, LT), Caixa);
	UPartesMoveis::Miravel(PainelQuadro, false);
	for (float S : { -1.f, 1.f })
	{
		Cubo(XQ - DEP_MURAL_FUNDO - 0.004f, YQ + S * (AT / 2.f - 0.006f), ZQ, 0.012f, 0.012f, LT, Aluminio, false);
		Cubo(XQ - DEP_MURAL_FUNDO - 0.004f, YQ, ZQ + S * (LT / 2.f - 0.006f), 0.012f, AT, 0.012f, Aluminio, false);
	}
	// LED verde de ligado embaixo, no meio, e o suporte de parede (aparece um pouco por cima).
	Cubo(XQ - DEP_MURAL_FUNDO - 0.006f, YQ - AT / 2.f + 0.014f, ZQ, 0.004f, 0.008f, 0.03f, M->Emissivo(TEXT("#35e07a"), 8.f), false);
	Cubo(XQ - 0.012f, YQ + AT / 2.f + 0.02f, ZQ, 0.02f, 0.04f, 0.3f, Tinta(TEXT("#2a2e31"), 0.5f, 0.6f), false);

	// Tela: face para -x da Unity (para dentro do deposito), 1 cm na frente da caixa.
	const FVector Centro = DepU(XQ - DEP_MURAL_FUNDO - 0.008f, YQ, ZQ);
	TelaMural = UFlorTela::Criar(this, DEP_MURAL_PX, DEP_MURAL_PY, [this](UCanvas* C, float W, float H) { FGesTela::DesenharParede(*this, C, W, H); }, DEP_MURAL_BRILHO);
	UMaterialInterface* MatTelaMural = TelaMural ? TelaMural->Material() : nullptr;
	if (MatTelaMural)
	{
		UFlorTela::Quadro(this, RootComponent.Get(), FTransform(FRotator(0.f, -90.f, 0.f), Centro), DEP_QUADRO_LARG * 100.f, DEP_QUADRO_ALT * 100.f, MatTelaMural, false);
		TelaMural->DefinirBrilho(DEP_MURAL_BRILHO);
	}
	else
	{
		// Plano B: tela escura levemente acesa com os 3 numeros em texto 3D (saldo, faturamento de hoje, alertas).
		TelaMural = nullptr;
		Cubo(XQ - DEP_MURAL_FUNDO - 0.003f, YQ, ZQ, 0.004f, DEP_QUADRO_ALT, DEP_QUADRO_LARG, M->Emissivo(TEXT("#0f2a1f"), 0.6f), false);
		const FRotator ParaSala(0.f, -90.f, 0.f);
		const float XT = XQ - DEP_MURAL_FUNDO - 0.01f;
		const float Colunas[] = { ZQ + 0.45f, ZQ, ZQ - 0.45f };
		const TCHAR* Rotulos[] = { TEXT("SALDO"), TEXT("HOJE"), TEXT("ALERTAS") };
		for (int32 k = 0; k < 3; k++)
			Escrever(Rotulos[k], DepU(XT, YQ - 0.2f, Colunas[k]), ParaSala, 4.f, FColor(150, 190, 170));
		Escrever(TEXT("GESTAO"), DepU(XT, YQ + 0.33f, ZQ), ParaSala, 5.f, FColor(255, 246, 227));
		TextoQuadro = Escrever(TEXT(""), DepU(XT, YQ, Colunas[0]), ParaSala, 9.f, FColor(255, 201, 60));
		TextoQuadro2 = Escrever(TEXT(""), DepU(XT, YQ, Colunas[1]), ParaSala, 9.f, FColor(143, 209, 158));
		TextoQuadro3 = Escrever(TEXT(""), DepU(XT, YQ, Colunas[2]), ParaSala, 9.f, FColor(255, 111, 97));
	}
	// Telefone de parede ao lado (o pedido "vai" por ele).
	Cubo(XQ - 0.04f, 1.45f, ZQ - DEP_QUADRO_LARG / 2.f - 0.25f, 0.06f, 0.22f, 0.12f, Tinta(TEXT("#f2efe6"), 0.5f));
	Cubo(XQ - 0.08f, 1.47f, ZQ - DEP_QUADRO_LARG / 2.f - 0.25f, 0.04f, 0.2f, 0.05f, Tinta(TEXT("#2b2b2b"), 0.5f));
}

// ======================= mesa, engradados, bancada de preparo, extintor e condensadora =======================

void ADeposito::Detalhes()
{
	UMaterialInterface* Madeira = Tinta(TEXT("#b9875a"), 0.75f);
	UMaterialInterface* MadeiraTopo = M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#e8c9a0")));
	UMaterialInterface* Metal = Tinta(TEXT("#5b6266"), 0.5f, 0.6f);
	UMaterialInterface* Inox = Tinta(TEXT("#cfd5d8"), 0.3f, 0.8f);
	UMaterialInterface* Escuro = Tinta(TEXT("#2b2b2b"), 0.6f);
	UMaterialInterface* Latao = Tinta(TEXT("#b08d57"), 0.35f, 0.7f);

	// ---- Mesa de trabalho com gaveta (lado norte), radio antigo, prancheta e balanca ----
	{
		const float MX = 3.6f, MZ = 0.6f, ML = 1.8f, MP = 0.8f, MH = 0.9f;
		Solido(MX, MH - 0.02f, MZ, ML, 0.04f, MP, MadeiraTopo);
		for (float SX : { -1.f, 1.f })
			for (float SZ : { -1.f, 1.f })
				Solido(MX + SX * (ML / 2.f - 0.04f), (MH - 0.04f) / 2.f, MZ + SZ * (MP / 2.f - 0.04f), 0.05f, MH - 0.04f, 0.05f, Metal);
		Cubo(MX, 0.15f, MZ, ML - 0.1f, 0.025f, MP - 0.1f, Madeira);
		const int32 G = PartesDep->NovaGaveta(TEXT("Gaveta da mesa do deposito"), TEXT("Estilete, fita adesiva e notas de entrega"), M->MalhaBasica(0),
			DepU(MX - 0.4f, MH - 0.105f, MZ + MP / 2.f - 0.02f), FVector(1.f, 0.f, 0.f), 60.f, 11.f, 60.f, 40.f, Madeira, Tinta(TEXT("#d9c3a0"), 0.85f), Latao);
		PartesDep->DefinirSons(G, M->CarregarSom(TEXT("gaveta")), M->CarregarSom(TEXT("gaveta")), 0.45f);
		if (USceneComponent* GP = PartesDep->PivoDe(G))
		{
			Peca(GP, 0, FVector(-30.f, -12.f, -3.f), FRotator(0.f, 10.f, 0.f), FVector(0.21f, 0.15f, 0.01f), Tinta(TEXT("#fbfbf7"), 0.9f));
			Peca(GP, 0, FVector(-18.f, 14.f, -3.5f), FRotator(0.f, 70.f, 0.f), FVector(0.14f, 0.02f, 0.015f), Tinta(TEXT("#f2c12e"), 0.5f));
			Peca(GP, 1, FVector(-40.f, 12.f, -2.5f), FRotator::ZeroRotator, FVector(0.08f, 0.08f, 0.04f), Tinta(TEXT("#c8a77a"), 0.6f));
		}
		// Em cima: radio (veio da loja), prancheta com notas, balanca de flores e um vaso de lapis.
		Cubo(MX + 0.6f, MH + 0.09f, MZ - 0.15f, 0.32f, 0.18f, 0.18f, Tinta(TEXT("#e8a87c"), 0.6f));
		Inst(1, Tinta(TEXT("#5b4636"), 0.8f), FTransform(FRotator(90.f, 0.f, 0.f), DepU(MX + 0.52f, MH + 0.09f, MZ - 0.055f), FVector(0.11f, 0.11f, 0.01f)), false, false);
		Cubo(MX + 0.7f, MH + 0.1f, MZ - 0.058f, 0.08f, 0.05f, 0.004f, M->Emissivo(TEXT("#ffd28a"), 1.5f), false);
		Haste(DepU(MX + 0.72f, MH + 0.18f, MZ - 0.2f), DepU(MX + 0.8f, MH + 0.45f, MZ - 0.25f), 0.3f, Inox);
		Cubo(MX - 0.35f, MH + 0.006f, MZ + 0.05f, 0.24f, 0.01f, 0.32f, Tinta(TEXT("#8a6040"), 0.8f), false);
		Cubo(MX - 0.35f, MH + 0.012f, MZ + 0.03f, 0.21f, 0.004f, 0.27f, Tinta(TEXT("#fbfbf7"), 0.9f), false);
		Cubo(MX - 0.35f, MH + 0.02f, MZ + 0.17f, 0.08f, 0.015f, 0.02f, Inox, false);
		Cubo(MX + 0.1f, MH + 0.04f, MZ + 0.15f, 0.26f, 0.06f, 0.26f, Inox);
		Cubo(MX + 0.1f, MH + 0.08f, MZ + 0.15f, 0.3f, 0.01f, 0.3f, Inox, false);
		Cubo(MX + 0.1f, MH + 0.04f, MZ + 0.282f, 0.1f, 0.035f, 0.004f, M->Emissivo(TEXT("#9fe7b0"), 1.5f), false);
		Cilindro(MX - 0.75f, MH + 0.05f, MZ - 0.2f, 0.07f, 0.1f, Tinta(TEXT("#e2477e"), 0.5f));
	}

	// ---- Dois engradados de madeira com tampa (parede leste, entre o quadro e a porta de enrolar) ----
	{
		struct FDepEngradado { float Z; const TCHAR* Conteudo; bool bVasos; };
		const FDepEngradado Lista[] = {
			{ -0.3f, TEXT("Vasos de barro e cachepos"), true },
			{ 0.4f, TEXT("Espuma floral e rolos de arame"), false },
		};
		const float XE = DEP_XI1 - 0.33f, Lado = 0.6f, Alt = 0.45f;
		UMaterialInterface* Ripa = Tinta(TEXT("#c79a66"), 0.85f);
		UMaterialInterface* RipaEscura = Tinta(TEXT("#a77c4e"), 0.85f);
		for (const FDepEngradado& En : Lista)
		{
			Solido(XE, 0.03f, En.Z, Lado, 0.06f, Lado, RipaEscura);
			for (float S : { -1.f, 1.f })
			{
				Solido(XE + S * (Lado / 2.f - 0.01f), Alt / 2.f, En.Z, 0.02f, Alt, Lado, Ripa);
				Solido(XE, Alt / 2.f, En.Z + S * (Lado / 2.f - 0.01f), Lado, Alt, 0.02f, Ripa);
			}
			for (float Y : { 0.12f, 0.3f })
				for (float S : { -1.f, 1.f })
				{
					Cubo(XE + S * (Lado / 2.f + 0.004f), Y, En.Z, 0.008f, 0.05f, Lado, RipaEscura, false);
					Cubo(XE, Y, En.Z + S * (Lado / 2.f + 0.004f), Lado, 0.05f, 0.008f, RipaEscura, false);
				}
			// Conteudo (vasinhos de barro, espuma floral e arame): modelado pelo AManuseaveis (Manuseaveis.cpp).
			// Tampa: dobradica do lado da parede; abre levantando a borda da frente.
			USceneComponent* Dob = Pivo(nullptr, DepU(XE + Lado / 2.f, Alt + 0.012f, En.Z));
			UStaticMeshComponent* Tampa = Peca(Dob, 0, FVector(0.f, -Lado * 50.f, 0.f), FRotator::ZeroRotator, FVector(Lado + 0.02f, Lado, 0.025f), Ripa);
			UPartesMoveis::Miravel(Tampa, false);
			for (float DY : { -Lado * 25.f, -Lado * 75.f })
				Peca(Dob, 0, FVector(0.f, DY, 1.6f), FRotator::ZeroRotator, FVector(Lado + 0.02f, 0.05f, 0.008f), RipaEscura);
			const int32 Indice = PartesDep->Adicionar(TEXT("Engradado"), ETipoParte::Tampa, Dob, FVector::ZeroVector, FRotator(0.f, 0.f, 95.f), 0.5f);
			PartesDep->Alvo(Indice, Tampa);
			PartesDep->DefinirConteudo(Indice, En.Conteudo);
			PartesDep->DefinirSons(Indice, M->CarregarSom(TEXT("porta_armario")), nullptr, 0.4f);
		}
	}

	// ---- Bancada de preparo das flores (norte da camara): onde o florista limpa e corta as hastes que chegam do
	//      atacado antes de hidratar e guardar na camara. Sem cuba nem torneira (o lavabo e outro), com painel de
	//      ferramentas, papel kraft, sobras de folhas no tampo, baldes vazios, vassoura e mangueira ----
	{
		const float PX = -4.6f, PZ = DEP_ZI1 - 0.3f, PL = 2.0f;
		UMaterialInterface* Estrutura = Tinta(TEXT("#4f5b52"), 0.55f, 0.3f);
		UMaterialInterface* Placa = Tinta(TEXT("#c9a77a"), 0.8f);
		UMaterialInterface* Furo = Tinta(TEXT("#5e4a33"), 0.9f);
		UMaterialInterface* Tapete = Tinta(TEXT("#2f7d4f"), 0.7f);
		UMaterialInterface* Caule = Tinta(TEXT("#5c8f3e"), 0.8f);
		UMaterialInterface* Folha = Tinta(TEXT("#3f7a33"), 0.75f);
		UMaterialInterface* Kraft = Tinta(TEXT("#b98a55"), 0.85f);
		UMaterialInterface* Vermelho = Tinta(TEXT("#c62828"), 0.5f);
		// Estrutura de metal com prateleira baixa (caixas de elastico e fita) e tampo grosso de madeira (tabua de corte).
		Solido(PX, 0.45f, PZ, PL, 0.86f, 0.6f, Estrutura);
		Cubo(PX, 0.905f, PZ, PL + 0.04f, 0.05f, 0.66f, MadeiraTopo);
		Cubo(PX, 0.18f, PZ - 0.31f, PL - 0.1f, 0.03f, 0.02f, Madeira, false);
		for (int32 k = 0; k < 3; k++)
			Cubo(PX - 0.6f + k * 0.55f, 0.27f, PZ - 0.12f, 0.36f, 0.16f, 0.26f, k == 1 ? Kraft : Tinta(TEXT("#e9e4d6"), 0.8f), false);
		// Tampo: manta verde de corte, maco de hastes sendo limpo (deitado), folhas e talos cortados, tesoura de poda.
		Cubo(PX - 0.3f, 0.932f, PZ, 1.0f, 0.004f, 0.48f, Tapete, false);
		for (int32 k = 0; k < 9; k++)
		{
			const float Dz = -0.12f + k * 0.03f, Dx = (k % 3) * 0.04f;
			Haste(DepU(PX - 0.72f + Dx, 0.945f, PZ + Dz), DepU(PX + 0.02f + Dx, 0.95f, PZ + Dz * 0.6f), 0.35f, Caule);
		}
		for (int32 k = 0; k < 7; k++)
		{
			const float Ang = 23.f + k * 41.f;
			Inst(0, Folha, FTransform(FRotator(0.f, Ang, 0.f), DepU(PX + 0.18f + (k % 4) * 0.07f, 0.936f, PZ - 0.14f + (k / 4) * 0.12f), DepUT(0.07f, 0.003f, 0.03f)), false, false);
		}
		for (int32 k = 0; k < 6; k++)
			Haste(DepU(PX + 0.4f + k * 0.025f, 0.94f, PZ + 0.1f - k * 0.02f), DepU(PX + 0.47f + k * 0.025f, 0.94f, PZ + 0.13f - k * 0.02f), 0.3f, Caule);
		Haste(DepU(PX - 0.05f, 0.945f, PZ - 0.2f), DepU(PX + 0.1f, 0.945f, PZ - 0.16f), 0.6f, Vermelho);
		Haste(DepU(PX - 0.05f, 0.945f, PZ - 0.16f), DepU(PX + 0.1f, 0.945f, PZ - 0.2f), 0.6f, Vermelho);
		Haste(DepU(PX + 0.1f, 0.945f, PZ - 0.18f), DepU(PX + 0.2f, 0.945f, PZ - 0.18f), 0.4f, Inox);
		// Painel perfurado de ferramentas na parede, com tesouras, faca, rolo de barbante e suporte de papel kraft.
		Cubo(PX, 1.45f, DEP_ZI1 - 0.012f, PL, 0.7f, 0.02f, Placa, false);
		for (int32 Lin = 0; Lin < 6; Lin++)
			for (int32 Col = 0; Col < 18; Col++)
				Inst(1, Furo, FTransform(FRotator(90.f, 0.f, 0.f), DepU(PX - 0.93f + Col * 0.11f, 1.17f + Lin * 0.11f, DEP_ZI1 - 0.024f), FVector(0.008f, 0.008f, 0.002f)), false, false);
		for (int32 k = 0; k < 3; k++)
		{
			const float TX = PX - 0.75f + k * 0.16f;
			Haste(DepU(TX, 1.55f, DEP_ZI1 - 0.035f), DepU(TX - 0.03f, 1.38f, DEP_ZI1 - 0.035f), 0.5f, k == 1 ? Vermelho : Inox);
			Haste(DepU(TX, 1.55f, DEP_ZI1 - 0.035f), DepU(TX + 0.03f, 1.38f, DEP_ZI1 - 0.035f), 0.5f, k == 1 ? Vermelho : Inox);
		}
		Haste(DepU(PX - 0.2f, 1.6f, DEP_ZI1 - 0.035f), DepU(PX - 0.2f, 1.36f, DEP_ZI1 - 0.035f), 0.7f, Madeira);
		Cilindro(PX + 0.05f, 1.45f, DEP_ZI1 - 0.07f, 0.1f, 0.08f, Tinta(TEXT("#d8c9a8"), 0.9f), false, false);
		// Papel kraft em rolo, deitado no suporte, com a ponta caindo sobre o tampo.
		Haste(DepU(PX + 0.3f, 1.3f, DEP_ZI1 - 0.1f), DepU(PX + 0.95f, 1.3f, DEP_ZI1 - 0.1f), 6.f, Kraft, true);
		Cubo(PX + 0.62f, 1.1f, DEP_ZI1 - 0.17f, 0.6f, 0.38f, 0.004f, Kraft, false);
		Haste(DepU(PX + 0.27f, 1.3f, DEP_ZI1 - 0.02f), DepU(PX + 0.27f, 1.3f, DEP_ZI1 - 0.12f), 0.6f, Metal);
		Haste(DepU(PX + 0.98f, 1.3f, DEP_ZI1 - 0.02f), DepU(PX + 0.98f, 1.3f, DEP_ZI1 - 0.12f), 0.6f, Metal);
		// Placa: deixa claro para que serve o canto (jogador leigo).
		Cubo(PX, 1.95f, DEP_ZI1 - 0.015f, 1.1f, 0.24f, 0.015f, Tinta(TEXT("#2f6b45"), 0.6f), false);
		Escrever(TEXT("PREPARO DAS FLORES"), DepU(PX, 2.0f, DEP_ZI1 - 0.03f), FRotator(0.f, 180.f, 0.f), 6.f, FColor::White);
		Escrever(TEXT("limpar  -  cortar  -  hidratar  -  camara"), DepU(PX, 1.89f, DEP_ZI1 - 0.03f), FRotator(0.f, 180.f, 0.f), 2.6f, FColor(232, 240, 226));
		// Baldes vazios lavados, empilhados por cor (preto, verde e branco, como os da camara).
		for (int32 Pilha = 0; Pilha < 3; Pilha++)
		{
			DepPilhaBaldes(GeoBaldes, M, nullptr, DepU(-3.2f + Pilha * 0.4f, 0.04f, 2.6f), Pilha, 5, false);
			// Pilha solida para o jogador (a malha dos baldes nao tem colisao): cilindro invisivel do tamanho dela.
			UStaticMeshComponent* Solida = Peca(nullptr, 1, DepU(-3.2f + Pilha * 0.4f, 0.04f + (DEP_BALDE_ALT + 4.f * DEP_PILHA_PASSO / 100.f) / 2.f, 2.6f), FRotator::ZeroRotator,
				FVector(DEP_BALDE_DIAM, DEP_BALDE_DIAM, DEP_BALDE_ALT + 4.f * DEP_PILHA_PASSO / 100.f), nullptr);
			UPartesMoveis::Miravel(Solida, true);
			Solida->SetHiddenInGame(true);
		}
		Haste(DepU(-1.75f, 0.05f, 3.6f), DepU(-1.62f, 1.35f, 3.82f), 1.2f, Tinta(TEXT("#c8a77a"), 0.8f));
		Inst(0, Tinta(TEXT("#e53935"), 0.7f), FTransform(FRotator(0.f, 0.f, 0.f), DepU(-1.76f, 0.07f, 3.58f), DepUT(0.3f, 0.1f, 0.06f)), false, true);
		Inst(1, Tinta(TEXT("#3fae6a"), 0.5f), FTransform(FRotator(90.f, 0.f, 0.f), DepU(-2.3f, 1.1f, DEP_ZI1 - 0.07f), FVector(0.36f, 0.36f, 0.1f)), false, true);
	}

	// ---- Extintor (obrigatorio) e placa de saida ----
	// Entre a porta do banheiro (x -1,32..-0,52) e a porta de servico.
	const float ExtX = (BanheiroPlanta::PortaX1 + DEP_SERV_X0) / 2.f - 0.03f;
	Cilindro(ExtX, 0.5f, DEP_ZI0 + 0.15f, 0.16f, 0.55f, Tinta(TEXT("#d62828"), 0.4f), false, true);
	Cubo(ExtX, 0.85f, DEP_ZI0 + 0.15f, 0.05f, 0.12f, 0.05f, Escuro, false);
	Cubo(ExtX, 1.3f, DEP_ZI0 + 0.01f, 0.25f, 0.25f, 0.01f, Tinta(TEXT("#d62828"), 0.5f), false);
	Cubo((DEP_SERV_X0 + DEP_SERV_X1) / 2.f, DEP_SERV_ALT + 0.45f, DEP_ZI0 + 0.012f, 0.4f, 0.14f, 0.01f, M->Emissivo(TEXT("#29a35a"), 3.f), false);
	Escrever(TEXT("SAIDA"), DepU((DEP_SERV_X0 + DEP_SERV_X1) / 2.f, DEP_SERV_ALT + 0.45f, DEP_ZI0 + 0.02f), FRotator::ZeroRotator, 6.f, FColor::White);

	// ---- Unidade condensadora da camara (parede oeste, por fora), com a ventoinha girando ----
	{
		const float CX = DEP_X0 - DEP_MEIA - 0.3f, CY = 1.35f, CZ = -3.0f;
		Cubo(CX, CY, CZ, 0.5f, 0.6f, 0.9f, Tinta(TEXT("#e9ecee"), 0.5f, 0.2f));
		for (float DZ : { -0.35f, 0.35f })
			Inst(0, Metal, FTransform(FRotator::ZeroRotator, DepU(CX + 0.05f, CY - 0.33f, CZ + DZ), DepUT(0.6f, 0.04f, 0.04f)), false, true);
		Inst(1, M->Filme(TEXT("#2a2f33"), 0.35f), FTransform(FRotator(0.f, 0.f, 90.f), DepU(CX - 0.3f, CY, CZ), FVector(0.48f, 0.48f, 0.01f)), false, false);
		USceneComponent* V = Pivo(nullptr, DepU(CX - 0.27f, CY, CZ), FRotator(0.f, -90.f, 0.f));
		Peca(V, 1, FVector::ZeroVector, FRotator(90.f, 0.f, 0.f), FVector(0.08f, 0.08f, 0.04f), Escuro);
		for (int32 k = 0; k < 3; k++)
		{
			const FRotator R(0.f, 0.f, 120.f * k);
			Peca(V, 0, R.RotateVector(FVector(0.f, 0.f, 10.f)), R, FVector(0.006f, 0.09f, 0.18f), Escuro);
		}
		Ventoinhas.Add(V);
		Haste(DepU(CX + 0.25f, CY + 0.1f, CZ + 0.3f), DepU(DEP_X0 - DEP_MEIA, CY + 0.1f, CZ + 0.3f), 1.2f, Tinta(TEXT("#c87533"), 0.4f, 0.8f));
		Haste(DepU(CX + 0.25f, CY - 0.1f, CZ + 0.35f), DepU(DEP_X0 - DEP_MEIA, CY - 0.1f, CZ + 0.35f), 1.6f, Escuro);
	}
}

// ======================= acabamento do deposito: piso demarcado, relogio, eletrica e emergencia =======================

void ADeposito::Acabamento()
{
	UMaterialInterface* Amarelo = Tinta(TEXT("#f2c12e"), 0.55f);
	UMaterialInterface* Escuro = Tinta(TEXT("#2b2b2b"), 0.6f);
	UMaterialInterface* Branco = Tinta(TEXT("#f4f4ef"), 0.5f);
	UMaterialInterface* Eletroduto = Tinta(TEXT("#9a9f9c"), 0.5f, 0.4f);
	const float YPiso = 0.037f;

	// ---- Faixa amarela no piso: area de abertura da porta da camara (nao deixar nada ali), com zebrado ----
	{
		const float XF = DEPCAM_X1 + DEPCAM_PAINEL / 2.f, Folha = (DEPCAM_PORTA_Z1 - DEPCAM_PORTA_Z0) + 0.06f;
		const float ZA = DEPCAM_PORTA_Z1 + 0.03f - Folha - 0.05f, ZB = DEPCAM_PORTA_Z1 + 0.08f, XB = XF + Folha + 0.05f;
		Cubo((XF + XB) / 2.f, YPiso, ZA, XB - XF, 0.004f, 0.05f, Amarelo, false);
		Cubo((XF + XB) / 2.f, YPiso, ZB, XB - XF, 0.004f, 0.05f, Amarelo, false);
		Cubo(XB, YPiso, (ZA + ZB) / 2.f, 0.05f, 0.004f, ZB - ZA + 0.05f, Amarelo, false);
		for (int32 k = 0; k < 5; k++)
			Inst(0, Amarelo, FTransform(FRotator(0.f, 45.f, 0.f), DepU(XF + 0.2f + k * 0.22f, YPiso, (ZA + ZB) / 2.f), DepUT(0.04f, 0.004f, 0.42f)), false, false);
	}

	// ---- Relogio de parede (parede sul, por dentro): os ponteiros seguem a hora do jogo (AtualizarRelogio) ----
	{
		const float RX = DEP_RELOGIO_X, RY = DEP_RELOGIO_Y, RZ = DEP_ZI0 + 0.01f;
		Inst(1, Escuro, FTransform(FRotator(90.f, 0.f, 0.f), DepU(RX, RY, RZ + 0.02f), FVector(0.32f, 0.32f, 0.04f)), false, true);
		Inst(1, Branco, FTransform(FRotator(90.f, 0.f, 0.f), DepU(RX, RY, RZ + 0.041f), FVector(0.28f, 0.28f, 0.002f)), false, false);
		for (int32 k = 0; k < 12; k++)
		{
			// Marca das horas: roll negativo = sentido horario para quem olha o mostrador (de frente para o sul).
			const float Graus = k * 30.f, Rad = FMath::DegreesToRadians(Graus);
			const float Marca = k % 3 == 0 ? 0.03f : 0.015f;
			Inst(0, Escuro, FTransform(FRotator(0.f, 0.f, -Graus), DepU(RX - 0.115f * FMath::Sin(Rad), RY + 0.115f * FMath::Cos(Rad), RZ + 0.043f), FVector(0.003f, 0.006f, Marca)), false, false);
		}
		PonteiroHora = Pivo(nullptr, DepU(RX, RY, RZ + 0.046f));
		Peca(PonteiroHora, 0, FVector(0.f, 0.f, 3.5f), FRotator::ZeroRotator, FVector(0.003f, 0.012f, 0.08f), Escuro);
		PonteiroMinuto = Pivo(nullptr, DepU(RX, RY, RZ + 0.05f));
		Peca(PonteiroMinuto, 0, FVector(0.f, 0.f, 5.f), FRotator::ZeroRotator, FVector(0.003f, 0.008f, 0.115f), Escuro);
		Inst(1, Escuro, FTransform(FRotator(90.f, 0.f, 0.f), DepU(RX, RY, RZ + 0.054f), FVector(0.015f, 0.015f, 0.008f)), false, false);
	}

	// ---- Quadro de luz com eletroduto e interruptor (parede norte, lado do deposito) ----
	{
		const float ZP = DEP_ZI1 - 0.01f;          // face do revestimento da parede comum com a loja
		const FRotator ParaSul(0.f, 180.f, 0.f);
		Cubo(-2.0f, 1.75f, ZP - 0.035f, 0.4f, 0.5f, 0.07f, Tinta(TEXT("#dcdfdc"), 0.45f, 0.3f));
		Cubo(-2.0f, 1.75f, ZP - 0.071f, 0.36f, 0.46f, 0.002f, Tinta(TEXT("#e8eae8"), 0.4f, 0.3f), false);
		Cubo(-1.84f, 1.75f, ZP - 0.074f, 0.015f, 0.06f, 0.006f, Escuro, false);
		Cubo(-2.0f, 1.9f, ZP - 0.073f, 0.1f, 0.1f, 0.002f, Amarelo, false);
		Escrever(TEXT("ENERGIA"), DepU(-2.0f, 1.62f, ZP - 0.074f), ParaSul, 2.4f, FColor(60, 60, 60));
		Haste(DepU(-2.0f, 2.0f, ZP - 0.03f), DepU(-2.0f, DEP_ALTURA - 0.01f, ZP - 0.03f), 1.2f, Eletroduto, false);
		Cubo(1.5f, 1.1f, ZP - 0.006f, 0.08f, 0.12f, 0.012f, Branco, false);
		Cubo(1.5f, 1.1f, ZP - 0.013f, 0.03f, 0.05f, 0.004f, Tinta(TEXT("#e6e6e0"), 0.4f), false);
		Haste(DepU(1.5f, 1.16f, ZP - 0.012f), DepU(1.5f, DEP_ALTURA - 0.01f, ZP - 0.012f), 1.f, Eletroduto, false);
	}

	// ---- Luz de emergencia autonoma ao lado da placa SAIDA (apagada; LED verde de carga aceso) ----
	{
		const float LX = DEP_SERV_X1 + 0.45f, LY = DEP_SERV_ALT + 0.42f, LZ = DEP_ZI0 + 0.04f;
		Cubo(LX, LY, LZ, 0.32f, 0.09f, 0.06f, Branco, false);
		for (float S : { -1.f, 1.f })
			Cubo(LX + S * 0.08f, LY - 0.01f, LZ + 0.031f, 0.1f, 0.04f, 0.004f, Tinta(TEXT("#dfe6ea"), 0.2f), false);
		Cubo(LX, LY + 0.03f, LZ + 0.031f, 0.008f, 0.008f, 0.004f, M->Emissivo(TEXT("#35e06a"), 20.f), false);
	}
}

// ======================= luzes =======================

void ADeposito::Iluminacao()
{
	// ---- Deposito: luminarias de sobrepor 2 x T8 em branco quente ----
	// Duas luzes com sombra (as que ficam perto das paredes que nao podem vazar: camara fria e loja) e tres de
	// preenchimento sem sombra, de raio curto e longe da camara (luz sem sombra atravessa parede).
	struct FDepLuz { float X; float Z; float Cd; float Raio; bool bSombra; };
	const FDepLuz Luzes[] = {
		{ -3.0f, 2.4f, DEP_LUZ_CD * 0.9f, DEP_LUZ_RAIO, true },          // bancada de preparo e baldes vazios (norte da camara)
		{ 0.6f, -1.2f, DEP_LUZ_CD, DEP_LUZ_RAIO, true },                 // corredor: porta da camara e porta de servico
		{ 0.6f, 2.6f, DEP_LUZ_FILL_CD, DEP_LUZ_FILL_RAIO, false },       // corredor perto da loja
		{ 3.9f, 1.6f, DEP_LUZ_FILL_CD, DEP_LUZ_FILL_RAIO, false },       // estoque seco, mesa e quadro de encomendas
		{ 3.9f, -2.2f, DEP_LUZ_FILL_CD, DEP_LUZ_FILL_RAIO, false },      // recebimento
	};
	UMaterialInterface* Calha = Tinta(TEXT("#f2f2ee"), 0.5f);
	UMaterialInterface* Difusor = M->Emissivo(TEXT("#ffe9cf"), DEP_EMIS_DIFUSOR);
	for (const FDepLuz& L : Luzes)
	{
		NovaLuz(DepU(L.X, DEP_ALTURA - 0.25f, L.Z), L.Cd, L.Raio, FLinearColor::White, L.bSombra, DEP_LUZ_K);
		Cubo(L.X, DEP_ALTURA - 0.035f, L.Z, 0.3f, 0.06f, 1.25f, Calha, false);
		Cubo(L.X, DEP_ALTURA - 0.068f, L.Z, 0.24f, 0.006f, 1.2f, Difusor, false);
	}

	// ---- Camara fria: 4 luminarias estanques de LED (corpo de policarbonato, difusor leitoso, presilhas de inox) ----
	// Luz de verdade: uma so fonte de area (rect light) do tamanho do conjunto, com sombra (nao vaza pelos paineis,
	// so pelo vao da porta aberta), em vez de 4 luzes. As paredes brancas devolvem muita luz (GI do Lumen).
	UMaterialInterface* Corpo = Tinta(TEXT("#d9dee1"), 0.4f, 0.05f);
	UMaterialInterface* DifusorFrio = M->Emissivo(TEXT("#eef6ff"), DEP_EMIS_DIFUSOR);
	UMaterialInterface* Inox = Tinta(TEXT("#cfd5d8"), 0.28f, 0.85f);
	for (const FVector2f& P : DEPCAM_LUMINARIAS)
	{
		Cubo(P.X, DEPCAM_FORRO - 0.045f, P.Y, 0.12f, 0.08f, DEPCAM_LUM_COMPR, Corpo, false);
		Cubo(P.X, DEPCAM_FORRO - 0.087f, P.Y, 0.1f, 0.006f, DEPCAM_LUM_COMPR - 0.05f, DifusorFrio, false);
		for (float DZ : { -0.42f, 0.f, 0.42f })
			Cubo(P.X, DEPCAM_FORRO - 0.05f, P.Y + DZ, 0.13f, 0.09f, 0.015f, Inox, false);
	}
	URectLightComponent* Area = NewObject<URectLightComponent>(this);
	Area->SetupAttachment(RootComponent);
	Area->SetMobility(EComponentMobility::Movable);
	// Pitch -90: a luz (X local) aponta para baixo; largura no Y local (x da Unity), altura no Z local (z da Unity).
	// Plano da fonte logo abaixo dos difusores (as luminarias ficam atras dele e nao fazem sombra).
	Area->SetRelativeLocationAndRotation(DepU(DEPCAM_LUZ_X, DEPCAM_FORRO - 0.11f, DEPCAM_LUZ_Z), FRotator(-90.f, 0.f, 0.f));
	Area->SetIntensityUnits(ELightUnits::Candelas);
	Area->SetIntensity(DEPCAM_LUZ_CD);
	Area->SetAttenuationRadius(DEPCAM_LUZ_RAIO);
	Area->SetSourceWidth(DEPCAM_LUZ_LARG * 100.f);
	Area->SetSourceHeight(DEPCAM_LUZ_COMPR * 100.f);
	Area->SetUseTemperature(true);
	Area->SetTemperature(DEPCAM_LUZ_K);
	Area->SetCastShadows(true);
	Area->RegisterComponent();
}

namespace
{
	/** Caixote de entrega com a cara do conteudo: isopor branco (flores e folhagens) ou papelao (papeis e fitas). */
	void DepVestirCaixote(AMundoFlor* Mundo, FCaixoteEntrega& C)
	{
		const TArray<FItemBuque>& Catalogo = CatalogoBuque();
		if (!Mundo || !Catalogo.IsValidIndex(C.Item)) return;
		const FItemBuque& It = Catalogo[C.Item];
		if (C.Corpo) C.Corpo->SetMaterial(0, It.bRefrigerado ? Mundo->Cor(TEXT("#f4f4ef"), 0.95f) : Mundo->Cor(TEXT("#c49a6c"), 0.95f));
		if (C.Tampa) C.Tampa->SetMaterial(0, It.bRefrigerado ? Mundo->Cor(TEXT("#e6e6df"), 0.95f) : Mundo->Cor(TEXT("#a87e52"), 0.95f));
		if (C.Rotulo) C.Rotulo->SetText(FText::FromString(FString(It.Nome).ToUpper()));
	}
}

// ======================= tick =======================

void ADeposito::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M || !GetWorld()) return;
	const float TempoReal = GetWorld()->GetTimeSeconds();

	// Encomendas que chegaram (sem caminhao da doca: descarregam sozinhas na hora marcada).
	if (!bPelaDoca && Pendentes.Num() > 0)
	{
		const int32 MinutoAgora = M->MinutoAbsoluto();
		TArray<int32> Chegaram;
		for (const FEncomendaSalva& Enc : Pendentes)
			if (Enc.MinutoChegada <= MinutoAgora) Chegaram.Add(Enc.Id);
		for (int32 Id : Chegaram) EntregarEncomenda(Id);
	}
	// Estoque visivel (baldes, folhas, rolos) e o papel do quadro: compara duas vezes por segundo.
	if (TempoReal >= ProximaChecagem)
	{
		ProximaChecagem = TempoReal + 0.5f;
		AtualizarEstoque(false);
		AtualizarTextoQuadro();
	}
	for (USceneComponent* V : Ventoinhas)
		if (V) V->AddLocalRotation(FRotator(0.f, 0.f, DEP_VENT_GRAUS * Dt));
	AtualizarTiras(Dt);
	AtualizarTermometro(Dt, TempoReal);
	AtualizarNevoaPorta(Dt);
	// Luz de fora da porta de servico so a noite.
	const float HoraAgora = M->HoraDoDia();
	const int32 Noite = (HoraAgora >= DEP_NOITE_INI || HoraAgora < DEP_NOITE_FIM) ? 1 : 0;
	if (Noite != EstadoNoite)
	{
		EstadoNoite = Noite;
		if (LuzFora) LuzFora->SetVisibility(Noite == 1);
	}
	// Tela do quadro: Esc ou Tab tambem fecham.
	if (bQuadro)
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
			if (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::Tab)) FecharQuadro();
}

void ADeposito::AtualizarTiras(float Dt)
{
	if (Tiras.Num() == 0) return;
	// A cortina abre empurrada para o lado oposto de onde o jogador vem e volta sozinha.
	const APawn* Jog = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Vao = DepU(DEPCAM_X1, 0.f, (DEPCAM_PORTA_Z0 + DEPCAM_PORTA_Z1) / 2.f);
	bool bPerto = false;
	if (Jog)
	{
		const FVector P = Jog->GetActorLocation();
		const float DX = static_cast<float>(P.Y - Vao.Y), DZ = static_cast<float>(P.X - Vao.X);
		bPerto = FMath::Abs(DX) < 75.f && FMath::Abs(DZ) < 70.f;
		if (bPerto && AberturaTiras < 0.05f) LadoTiras = DX > 0.f ? -1.f : 1.f;
	}
	const float Antes = AberturaTiras;
	AberturaTiras = FMath::FInterpConstantTo(AberturaTiras, bPerto ? 1.f : 0.f, Dt, bPerto ? 3.f : 1.2f);
	if (Antes == AberturaTiras) return;
	const float E = FMath::SmoothStep(0.f, 1.f, AberturaTiras);
	for (int32 i = 0; i < Tiras.Num(); i++)
	{
		if (!Tiras[i]) continue;
		const float Ang = FMath::DegreesToRadians(DEP_TIRAS_GRAUS * E * (0.85f + 0.03f * ((i * 37) % 10)));
		// A ponta de baixo vai para o lado empurrado: eixo Z da tira = cima*cos - lado*sen.
		const FVector Cima = FVector::UpVector * FMath::Cos(Ang) - FVector(0.f, LadoTiras, 0.f) * FMath::Sin(Ang);
		Tiras[i]->SetRelativeRotation(FRotationMatrix::MakeFromZX(Cima, FVector::ForwardVector).Rotator());
	}
}

void ADeposito::AtualizarTermometro(float Dt, float Agora)
{
	if (!PartesDep) return;
	// 4 graus e 90% de UR com uma oscilacao lenta (ciclo do compressor). Com a porta aberta entra ar do deposito:
	// a temperatura sobe e a umidade relativa cai devagar; fechada, tudo volta.
	const bool bAberta = PartesDep->AberturaDe(PortaCamara) > 0.05f;
	const float Meta = bAberta ? DEP_TEMP_PORTA : DEP_TEMP_ALVO + DEP_TEMP_OSC * FMath::Sin(Agora * 0.05f);
	const float MetaUR = bAberta ? DEP_UR_PORTA : DEP_UR_ALVO + DEP_UR_OSC * FMath::Sin(Agora * 0.037f + 1.f);
	TempCamara = FMath::FInterpTo(TempCamara, Meta, Dt, bAberta ? 0.06f : 0.025f);
	UmidadeCamara = FMath::FInterpTo(UmidadeCamara, MetaUR, Dt, bAberta ? 0.08f : 0.03f);
	if (Agora < ProximaLeitura) return;
	ProximaLeitura = Agora + 0.5f;
	const FText TextoTemp = FText::FromString(FString::Printf(TEXT("%.1f C"), TempCamara).Replace(TEXT("."), TEXT(",")));
	const FText TextoUR = FText::FromString(FString::Printf(TEXT("UR %.0f%%"), UmidadeCamara));
	if (Termometro) Termometro->SetText(TextoTemp);
	if (TermometroDentro) TermometroDentro->SetText(TextoTemp);
	if (Higrometro) Higrometro->SetText(TextoUR);
	if (HigrometroDentro) HigrometroDentro->SetText(TextoUR);
	AtualizarRelogio();
}

void ADeposito::AtualizarNevoaPorta(float Dt)
{
	if (!MatNevoaPorta || !PartesDep) return;
	// Porta abrindo: o bafo frio aparece depressa; fechada, se desfaz devagar. So mexe no material quando muda.
	NevoaMeta = PartesDep->AberturaDe(PortaCamara);
	const float Antes = NevoaAtual;
	NevoaAtual = FMath::FInterpConstantTo(NevoaAtual, NevoaMeta, Dt, NevoaMeta > NevoaAtual ? DEP_NEVOA_SOBE : DEP_NEVOA_DESCE);
	if (FMath::IsNearlyEqual(Antes, NevoaAtual)) return;
	MatNevoaPorta->SetScalarParameterValue(TEXT("Opacidade"), DEP_NEVOA_PORTA * NevoaAtual);
	const bool bVisivel = NevoaAtual > 0.005f;
	for (UStaticMeshComponent* Plano : NevoaPorta)
		if (Plano && Plano->IsVisible() != bVisivel) Plano->SetVisibility(bVisivel);
}

void ADeposito::AtualizarRelogio()
{
	if (!M || !PonteiroHora || !PonteiroMinuto) return;
	// Roll negativo = sentido horario para quem olha o mostrador (relogio virado para o norte, na parede sul).
	const float HoraAgora = M->HoraDoDia();
	PonteiroHora->SetRelativeRotation(FRotator(0.f, 0.f, -FMath::Fmod(HoraAgora, 12.f) / 12.f * 360.f));
	PonteiroMinuto->SetRelativeRotation(FRotator(0.f, 0.f, -FMath::Frac(HoraAgora) * 360.f));
}

// ======================= estoque visivel =======================

UInstancedStaticMeshComponent* ADeposito::GrupoEstoque(int32 Forma, UMaterialInterface* Mat)
{
	const FString K = FString::Printf(TEXT("%d|%p"), Forma, Mat);
	if (UInstancedStaticMeshComponent** Achado = GruposEstoque.Find(K)) return *Achado;
	// Grupo proprio do deposito (limpo e redesenhado quando o estoque muda); sem colisao e sem sombra.
	UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
	G->SetupAttachment(RootComponent);
	G->SetMobility(EComponentMobility::Movable);
	G->SetStaticMesh(M->MalhaBasica(Forma));
	if (Mat) G->SetMaterial(0, Mat);
	G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	G->SetCastShadow(false);
	G->RegisterComponent();
	GruposEstoque.Add(K, G);
	return G;
}

void ADeposito::AtualizarEstoque(bool bForcar)
{
	if (!M) return;
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	bool bMudou = bForcar;
	for (const FMostraEstoque& Mo : Mostras)
		if (Catalogo.IsValidIndex(Mo.Item) && M->Estoque(Catalogo[Mo.Item].Id) != Mo.Desenhado) bMudou = true;
	if (!bMudou) return;
	// Muda pouco (montagem, venda, entrega): redesenha tudo de uma vez, sao poucas centenas de instancias.
	for (auto& Par : GruposEstoque)
		if (Par.Value) Par.Value->ClearInstances();
	for (FMostraEstoque& Mo : Mostras)
	{
		if (!Catalogo.IsValidIndex(Mo.Item)) continue;
		Mo.Desenhado = M->Estoque(Catalogo[Mo.Item].Id);
		if (Mo.Numero)
			Mo.Numero->SetText(FText::FromString(FString::Printf(TEXT("%d %s"), Mo.Desenhado, DepUnidade(Catalogo[Mo.Item].Cat))));
		DesenharMostra(Mo);
	}
}

void ADeposito::DesenharMostra(const FMostraEstoque& Mo)
{
	const FItemBuque& It = CatalogoBuque()[Mo.Item];
	const int32 Est = FMath::Max(0, Mo.Desenhado);
	const int32 Pacote = FMath::Max(1, It.Pacote);
	if (It.bRefrigerado)
	{
		// Meio balde com um pacote, cheio com dois ou mais; vazio com zero.
		const int32 N = Est <= 0 ? 0 : FMath::Clamp(FMath::CeilToInt(Est * DEP_HASTES_POR_PACOTE / Pacote), 1, DEP_HASTES_MAX);
		HastesNoBalde(Mo.Base, Mo.Item, N);
		return;
	}
	FRandomStream R(500 + Mo.Item * 13);
	UMaterialInterface* Mat = Tinta(It.CorHex, It.Cat == ECatBuque::Fita ? 0.45f : 0.85f);
	if (It.Cat == ECatBuque::Fita)
	{
		// Rolos de fita em pe de lado, em duas fileiras; a fita do primeiro cai pela beira da prateleira.
		const int32 N = Est <= 0 ? 0 : FMath::Clamp(FMath::CeilToInt(Est * 3.f / Pacote), 1, DEP_ROLOS_MAX);
		UInstancedStaticMeshComponent* G = GrupoEstoque(1, Mat);
		for (int32 k = 0; k < N; k++)
		{
			const FVector Pos = Mo.Base + FVector((k / 4) * 13.f - 8.f, (k % 4) * 12.f - 18.f, 5.f);
			G->AddInstance(FTransform(FRotator(90.f, 0.f, 0.f), Pos, FVector(0.1f, 0.1f, 0.035f)));
		}
		if (N > 0)
			GrupoEstoque(0, Mat)->AddInstance(FTransform(FRotator::ZeroRotator, Mo.Base + FVector(-23.5f, -18.f, -4.f), FVector(0.003f, 0.025f, 0.12f)));
		return;
	}
	// Papeis: pilha de folhas dobradas, mais alta quanto mais estoque.
	const int32 N = Est <= 0 ? 0 : FMath::Clamp(FMath::CeilToInt(Est * 5.f / Pacote), 1, DEP_FOLHAS_MAX);
	UInstancedStaticMeshComponent* G = GrupoEstoque(0, Mat);
	for (int32 k = 0; k < N; k++)
	{
		const FVector Pos = Mo.Base + FVector(R.FRandRange(-1.5f, 1.5f), R.FRandRange(-1.5f, 1.5f), 0.5f + k * 0.9f);
		G->AddInstance(FTransform(FRotator(0.f, R.FRandRange(-4.f, 4.f), 0.f), Pos, FVector(0.34f, 0.52f, 0.008f)));
	}
}

void ADeposito::HastesNoBalde(const FVector& Base, int32 Item, int32 N)
{
	if (N <= 0) return;
	const FItemBuque& It = CatalogoBuque()[Item];
	// Hastes de corte realistas (HastesCorte: malhas do gerador, as mesmas da loja e do buque), em leque, com o pe
	// no fundo do balde; mais botoes que na loja (chegam fechadas do atacado). Sem as malhas, o desenho antigo.
	{
		// Mesmo balde e mesmo maco da loja (BaldesExpo); com pouco estoque o leque abre menos. Base fica na agua.
		const FTransform TBalde(FRotator(0.f, DEP_BALDE_YAW, 0.f), Base - FVector(0.f, 0.f, DEP_BALDE_ALT * 100.f - DEP_AGUA_ABAIXO));
		BaldesExpo::FMacoTipo Tipo = BaldesExpo::TipoPorForma(It.Forma);
		Tipo.Botoes = FMath::Max(Tipo.Botoes, 0.3f);
		Tipo.Abertura *= 0.7f + 0.3f * N / DEP_HASTES_MAX;
		const float FolgaParede = static_cast<float>(Base.Y) - DEPCAM_XI0 * 100.f - 3.f;   // parede oeste atras da estante
		TArray<HastesCorte::FHastePosta> Postas;
		if (BaldesExpo::Maco(HastesCorte::IdPorForma(It.Forma, AMundoFlor::HexCor(It.CorHex)), TBalde, DepFormaBalde(), Tipo, N, 0.f, 1000 + Item * 37, Postas,
			FolgaParede))
		{
			for (const HastesCorte::FHastePosta& Posta : Postas)
			{
				// Um grupo por malha, no mesmo mapa dos outros (AtualizarEstoque limpa todos antes de redesenhar).
				const FString Chave = TEXT("haste|") + Posta.Malha->GetPathName();
				UInstancedStaticMeshComponent* Grupo = nullptr;
				if (UInstancedStaticMeshComponent** Achado = GruposEstoque.Find(Chave)) Grupo = *Achado;
				else
				{
					Grupo = HastesCorte::NovoGrupo(this, RootComponent, Posta.Malha, true, false, false);
					if (Grupo) GruposEstoque.Add(Chave, Grupo);
				}
				if (Grupo) Grupo->AddInstance(Posta.Xf);
			}
			return;
		}
	}
	const int32 Forma = DepFormaDe(It.Forma);
	FRandomStream R(1000 + Item * 37);
	UMaterialInterface* MatCaule = Tinta(TEXT("#4e8a3a"), 0.8f);
	UMaterialInterface* MatFolha = Tinta(TEXT("#3c7a30"), 0.75f);
	UMaterialInterface* MatFlor = Tinta(It.CorHex, 0.6f);
	UMaterialInterface* MatMiolo = Tinta(Forma == DepGirassol ? TEXT("#4a2c14") : TEXT("#3b2a1a"), 0.9f);
	UInstancedStaticMeshComponent* Caules = GrupoEstoque(1, MatCaule);
	UInstancedStaticMeshComponent* Folhas = GrupoEstoque(2, MatFolha);
	UInstancedStaticMeshComponent* Esferas = GrupoEstoque(2, MatFlor);
	UInstancedStaticMeshComponent* Discos = GrupoEstoque(1, MatFlor);
	const float Altura = (Forma == DepGirassol || Forma == DepLirio) ? 68.f : (Forma == DepGipsofila || Forma == DepAspargo ? 52.f : 60.f);
	for (int32 i = 0; i < N; i++)
	{
		const float A = R.FRandRange(0.f, 2.f * UE_PI);
		const float Abre = R.FRandRange(3.f, 10.f) * (0.6f + 0.4f * N / DEP_HASTES_MAX);
		const FVector Radial(FMath::Cos(A), FMath::Sin(A), 0.f);
		const FVector Pe = Base + Radial * 2.f;
		const FVector Topo = Base + Radial * Abre + FVector(0.f, 0.f, Altura * R.FRandRange(0.85f, 1.05f));
		const FVector Eixo = (Topo - Pe).GetSafeNormal();
		DepLinha(Caules, Pe, Topo, 0.45f);
		// A flor olha para fora e para cima.
		const FVector Face = (Radial * 0.6f + FVector(0.f, 0.f, 0.8f)).GetSafeNormal();
		const FRotator GiroFace = FRotationMatrix::MakeFromZ(Face).Rotator();
		if (It.Cat == ECatBuque::Flor)
			for (int32 f = 0; f < 2; f++)
			{
				const FRotator GF(R.FRandRange(15.f, 45.f), FMath::RadiansToDegrees(A) + f * 160.f + R.FRandRange(-30.f, 30.f), 0.f);
				Folhas->AddInstance(FTransform(GF, FMath::Lerp(Pe, Topo, 0.45f + 0.2f * f) + GF.Vector() * 3.5f, FVector(0.075f, 0.03f, 0.01f)));
			}
		switch (Forma)
		{
		case DepGirassol:
			Discos->AddInstance(FTransform(GiroFace, Topo, FVector(0.16f, 0.16f, 0.012f)));
			GrupoEstoque(1, MatMiolo)->AddInstance(FTransform(GiroFace, Topo + Face * 0.9f, FVector(0.07f, 0.07f, 0.014f)));
			break;
		case DepGerbera:
			Discos->AddInstance(FTransform(GiroFace, Topo, FVector(0.1f, 0.1f, 0.01f)));
			GrupoEstoque(1, MatMiolo)->AddInstance(FTransform(GiroFace, Topo + Face * 0.7f, FVector(0.03f, 0.03f, 0.012f)));
			break;
		case DepLirio:
			GrupoEstoque(3, MatFlor)->AddInstance(FTransform(FRotationMatrix::MakeFromZ(-Face).Rotator(), Topo + Face * 4.f, FVector(0.1f, 0.1f, 0.09f)));
			Esferas->AddInstance(FTransform(FRotator::ZeroRotator, Topo - Eixo * 8.f + Radial * 3.f, FVector(0.025f, 0.025f, 0.05f)));
			break;
		case DepLisianthus:
			Esferas->AddInstance(FTransform(FRotator::ZeroRotator, Topo + FVector(0.f, 0.f, 2.f), FVector(0.055f, 0.055f, 0.05f)));
			Esferas->AddInstance(FTransform(FRotator::ZeroRotator, Topo - Eixo * 7.f + Radial * 4.f, FVector(0.03f, 0.03f, 0.04f)));
			break;
		case DepAlstroemeria:
			for (int32 k = 0; k < 3; k++)
				Esferas->AddInstance(FTransform(FRotator::ZeroRotator, Topo + FVector(R.FRandRange(-4.f, 4.f), R.FRandRange(-4.f, 4.f), R.FRandRange(0.f, 3.f)), FVector(0.035f)));
			break;
		case DepTulipa:
			Esferas->AddInstance(FTransform(FRotator::ZeroRotator, Topo + FVector(0.f, 0.f, 3.f), FVector(0.045f, 0.045f, 0.065f)));
			break;
		case DepCrisantemo:
			Esferas->AddInstance(FTransform(FRotator::ZeroRotator, Topo + FVector(0.f, 0.f, 2.f), FVector(0.07f, 0.07f, 0.05f)));
			break;
		case DepCravo:
			Esferas->AddInstance(FTransform(FRotator::ZeroRotator, Topo + FVector(0.f, 0.f, 2.f), FVector(0.05f, 0.05f, 0.04f)));
			break;
		case DepEucalipto:
			// Folhas redondas (discos) ao longo da metade de cima da haste.
			for (int32 k = 0; k < 6; k++)
			{
				const FRotator GD(R.FRandRange(-60.f, 60.f), R.FRandRange(0.f, 360.f), 0.f);
				Discos->AddInstance(FTransform(GD, FMath::Lerp(Pe, Topo, 0.5f + 0.09f * k), FVector(0.045f, 0.045f, 0.006f)));
			}
			break;
		case DepGipsofila:
			for (int32 k = 0; k < 8; k++)
				Esferas->AddInstance(FTransform(FRotator::ZeroRotator, Topo + FVector(R.FRandRange(-6.f, 6.f), R.FRandRange(-6.f, 6.f), R.FRandRange(-4.f, 3.f)), FVector(0.02f)));
			break;
		case DepAspargo:
		case DepRuscus:
			// Folhagem: folhas finas (aspargo) ou largas (ruscus) subindo pela haste.
			for (int32 k = 0; k < 6; k++)
			{
				const FRotator GL(R.FRandRange(10.f, 50.f), FMath::RadiansToDegrees(A) + R.FRandRange(-90.f, 90.f), 0.f);
				const FVector Escala = Forma == DepAspargo ? FVector(0.09f, 0.02f, 0.006f) : FVector(0.06f, 0.028f, 0.008f);
				Esferas->AddInstance(FTransform(GL, FMath::Lerp(Pe, Topo, 0.35f + 0.11f * k) + GL.Vector() * 3.f, Escala));
			}
			break;
		case DepSolidago:
			for (int32 k = 0; k < 6; k++)
				Esferas->AddInstance(FTransform(FRotator::ZeroRotator, Topo - Eixo * (k * 2.f) + FVector(R.FRandRange(-3.f, 3.f), R.FRandRange(-3.f, 3.f), 0.f), FVector(0.025f)));
			Folhas->AddInstance(FTransform(FRotator(30.f, FMath::RadiansToDegrees(A), 0.f), FMath::Lerp(Pe, Topo, 0.5f), FVector(0.07f, 0.02f, 0.008f)));
			break;
		default:   // rosa e o que nao tiver forma propria: botao cheio
			Esferas->AddInstance(FTransform(FRotator::ZeroRotator, Topo + FVector(0.f, 0.f, 2.5f), FVector(0.065f, 0.065f, 0.058f)));
			break;
		}
	}
}

FString ADeposito::DicaMostra(int32 Indice) const
{
	if (!Mostras.IsValidIndex(Indice) || !M) return FString();
	const FMostraEstoque& Mo = Mostras[Indice];
	const FItemBuque& It = CatalogoBuque()[Mo.Item];
	const int32 Est = M->Estoque(It.Id);
	// Cartao (FlorUI, agente UI): estoque em numeros, falta em vermelho e o frescor do lote mais velho.
	FFlorCartao Cart;
	Cart.Titulo(It.Cat == ECatBuque::Flor ? EFlorIcone::Flor : (It.Cat == ECatBuque::Folhagem ? EFlorIcone::Folha : EFlorIcone::Caixa), It.Nome);
	const float FrescorItem = (M->Gestao && It.bRefrigerado && Est > 0) ? M->Gestao->Frescor(It.Id) : 1.f;
	if (Est <= 0) Cart.Passo(EFlorSemaforo::Urgente, TEXT("Acabou: encomende"), EFlorIcone::Caminhao);
	else if (Est < It.Pacote) Cart.Passo(EFlorSemaforo::Atencao, TEXT("Acabando: encomende"), EFlorIcone::Caminhao);
	else if (FrescorItem < 0.4f) Cart.Passo(EFlorSemaforo::Atencao, TEXT("Use logo: vai murchar"), EFlorIcone::Buque);
	else Cart.Passo(EFlorSemaforo::Bom, TEXT("Estoque bom"));
	Cart.Valor(EFlorIcone::Caixa, FString::Printf(TEXT("%d %s"), Est, DepUnidade(It.Cat)));
	// Primeira camada sem "pacotes" (jogador leigo): so quantas unidades tem.
	if (M->Gestao && It.bRefrigerado && Est > 0)
	{
		Cart.Barra(EFlorIcone::Neve, TEXT("Frescor"), M->Gestao->Frescor(It.Id));
		const int32 Dias = M->Gestao->DiasRestantes(It.Id);
		if (Dias < 99) Cart.Valor(EFlorIcone::Relogio, FString::Printf(TEXT("%d %s"), Dias, Dias == 1 ? TEXT("dia") : TEXT("dias")), Dias <= 1 ? FlorUI::Coral : FlorUI::Creme);
	}
	Cart.Tecla(TEXT("E"), TEXT("Encomendar"));
	return Cart.ToString();
}

// ======================= mira e tecla E =======================

FString ADeposito::DicaDe(const UPrimitiveComponent* Comp) const
{
	if (!Comp) return FString();
	if (PartesDep)
	{
		const FString DaParte = PartesDep->DicaDe(Comp);
		if (!DaParte.IsEmpty()) return DaParte;
	}
	if (Comp == PainelQuadro) return FGesTela::Dica(*this);
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	for (const FCaixoteEntrega& C : Caixotes)
		if (C.Item != INDEX_NONE && (Comp == C.Corpo.Get() || Comp == C.Tampa.Get()) && Catalogo.IsValidIndex(C.Item))
		{
			const FItemBuque& It = Catalogo[C.Item];
			return FFlorCartao().Titulo(EFlorIcone::Caixa, It.Nome).Selo(TEXT("JA NO ESTOQUE"), FlorUI::Verde, EFlorIcone::Check)
				.Valor(EFlorIcone::Caixa, FString::Printf(TEXT("%d %s"), It.Pacote, DepUnidade(It.Cat))).Tecla(TEXT("E"), TEXT("Desembalar")).ToString();
		}
	for (int32 i = 0; i < Mostras.Num(); i++)
		if (Comp == Mostras[i].Alvo.Get()) return DicaMostra(i);
	if (Comp == Controlador)
	{
		const bool bIdeal = TempCamara >= 2.f && TempCamara <= 6.f && UmidadeCamara >= 85.f && UmidadeCamara <= 95.f;
		return FFlorCartao().Titulo(EFlorIcone::Termometro, TEXT("Camara fria"))
			.Selo(bIdeal ? TEXT("IDEAL") : TEXT("FORA DO IDEAL"), bIdeal ? FlorUI::Verde : FlorUI::Laranja, bIdeal ? EFlorIcone::Check : EFlorIcone::Alerta)
			.Valor(EFlorIcone::Termometro, FString::Printf(TEXT("%.1f C"), TempCamara).Replace(TEXT("."), TEXT(",")))
			.Valor(EFlorIcone::Gota, FString::Printf(TEXT("%.0f%%"), UmidadeCamara))
			.Sub(TEXT("Ideal: 2 a 6 C e 85 a 95% de umidade")).ToString();
	}
	return FString();
}

bool ADeposito::Usar(const UPrimitiveComponent* Comp, AJogadorFP* Jogador)
{
	if (!Comp) return false;
	if (PartesDep && PartesDep->UsarPeca(Comp)) return true;
	if (Comp == PainelQuadro)
	{
		AbrirQuadro();
		return true;
	}
	if (Comp == Controlador) return true;   // so leitura (a dica mostra temperatura e umidade)
	for (int32 k = 0; k < Caixotes.Num(); k++)
	{
		FCaixoteEntrega& C = Caixotes[k];
		if (C.Item == INDEX_NONE || (Comp != C.Corpo.Get() && Comp != C.Tampa.Get())) continue;
		// Desembalar: se tem caixote em cima, ele desce para este lugar (nada fica flutuando).
		const int32 DeCima = (k % DEP_CAIXOTES_PALETE) < 4 ? k + 4 : INDEX_NONE;
		const int32 Some = (Caixotes.IsValidIndex(DeCima) && Caixotes[DeCima].Item != INDEX_NONE) ? DeCima : k;
		if (Some != k)
		{
			C.Item = Caixotes[Some].Item;
			DepVestirCaixote(M, C);
		}
		FCaixoteEntrega& Fora = Caixotes[Some];
		Fora.Item = INDEX_NONE;
		if (Fora.Pivo) Fora.Pivo->SetVisibility(false, true);
		if (Fora.Corpo) Fora.Corpo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Fora.Tampa) Fora.Tampa->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (USoundBase* S = M->CarregarSom(TEXT("papel_buque")))
			UGameplayStatics::PlaySoundAtLocation(this, S, C.Pivo ? C.Pivo->GetComponentLocation() : GetActorLocation(), 0.6f);
		return true;
	}
	for (const FMostraEstoque& Mo : Mostras)
		if (Comp == Mo.Alvo.Get())
		{
			AbrirQuadro(static_cast<int32>(CatalogoBuque()[Mo.Item].Cat));
			return true;
		}
	return false;
}

// ======================= encomendas: regras, entrega e save =======================

int32 ADeposito::MinutoDeChegada(bool bExpressa) const
{
	const int32 Agora = M->MinutoAbsoluto();
	if (bExpressa) return Agora + DEP_EXPRESSA_MIN;
	// Ate 18:00 chega amanha as 07:00; depois disso, depois de amanha as 07:00.
	const int32 Dias = (Agora % 1440) < DEP_CORTE_MIN ? 1 : 2;
	return (Agora / 1440 + Dias) * 1440 + DEP_CHEGADA_MIN;
}

FString ADeposito::TextoChegada(int32 Minuto) const
{
	const int32 Agora = M ? M->MinutoAbsoluto() : 0;
	const int32 Dif = Minuto / 1440 - Agora / 1440;
	const FString Quando = Dif <= 0 ? FString(TEXT("hoje")) : (Dif == 1 ? FString(TEXT("amanha")) : (Dif == 2 ? FString(TEXT("depois de amanha")) : FString::Printf(TEXT("em %d dias"), Dif)));
	return FString::Printf(TEXT("%s %02d:%02d"), *Quando, (Minuto % 1440) / 60, Minuto % 60);
}

float ADeposito::ValorCarrinho(int32* OutPacotes) const
{
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	float Soma = 0.f;
	int32 Pacotes = 0;
	for (int32 i = 0; i < Carrinho.Num() && i < Catalogo.Num(); i++)
	{
		Soma += Carrinho[i] * Catalogo[i].Custo * Catalogo[i].Pacote;
		Pacotes += Carrinho[i];
	}
	if (OutPacotes) *OutPacotes = Pacotes;
	return Soma;
}

float ADeposito::FreteDe(bool bExpressa, float Mercadoria) const
{
	return bExpressa ? DEP_EXPRESSA_FIXO + Mercadoria * DEP_EXPRESSA_PCT : DEP_FRETE;
}

void ADeposito::AvisoTela(const FString& Texto)
{
	Mensagem = Texto;
	MensagemAte = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) + 6.f : 0.f;
}

void ADeposito::Confirmar(bool bExpressa)
{
	if (!M) return;
	int32 Pacotes = 0;
	const float Mercadoria = ValorCarrinho(&Pacotes);
	if (Pacotes <= 0)
	{
		AvisoTela(TEXT("Escolha pelo menos um pacote (+)."));
		return;
	}
	const float Frete = bExpressa ? DEP_EXPRESSA_FIXO + Mercadoria * DEP_EXPRESSA_PCT : DEP_FRETE;
	const float Total = Mercadoria + Frete;
	if (M->Gestao) M->Gestao->ProximoComo(ECatFin::Encomendas, ECatFin::Frete, Frete);   // livro caixa (agente GESTAO)
	if (!M->Pagar(Total, TEXT("a encomenda")))
	{
		// Com saldo e recusado: foi o aviso do modo facil (Assistente.cpp); clicar de novo confirma.
		AvisoTela(Total <= M->SaldoAtual() ? FString(TEXT("Cuidado com as contas de amanha: clique PEDIR de novo para confirmar."))
			: FString::Printf(TEXT("Saldo insuficiente: o pedido custa %s."), *DepReais(Total)));
		return;
	}
	FEncomendaSalva Enc;
	Enc.Id = ProximoId++;
	Enc.bExpressa = bExpressa;
	Enc.Valor = Total;
	Enc.MinutoChegada = MinutoDeChegada(bExpressa);
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	for (int32 i = 0; i < Carrinho.Num() && i < Catalogo.Num(); i++)
		if (Carrinho[i] > 0)
		{
			Enc.Itens.Add(Catalogo[i].Id);
			Enc.Pacotes.Add(Carrinho[i]);
		}
	Pendentes.Add(Enc);
	for (int32& Q : Carrinho) Q = 0;
	const FString Chega = TextoChegada(Enc.MinutoChegada);
	AvisoTela(FString::Printf(TEXT("Encomenda #%d feita (%s): chega %s."), Enc.Id, *DepReais(Total), *Chega));
	M->Avisar(FString::Printf(TEXT("Encomenda #%d: %d pacotes, %s. Chega %s."), Enc.Id, Pacotes, *DepReais(Total), *Chega));
	AtualizarTextoQuadro();
}

TArray<int32> ADeposito::EncomendasParaEntregar() const
{
	TArray<int32> Ids;
	const int32 Agora = M ? M->MinutoAbsoluto() : 0;
	for (const FEncomendaSalva& Enc : Pendentes)
		if (Enc.MinutoChegada <= Agora) Ids.Add(Enc.Id);
	return Ids;
}

FString ADeposito::ResumoEncomenda(int32 Id) const
{
	const FEncomendaSalva* Enc = Pendentes.FindByPredicate([Id](const FEncomendaSalva& E) { return E.Id == Id; });
	if (!Enc) return FString();
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	FString T = FString::Printf(TEXT("#%d (%s):"), Enc->Id, Enc->bExpressa ? TEXT("expressa") : TEXT("normal"));
	for (int32 k = 0; k < Enc->Itens.Num() && k < Enc->Pacotes.Num(); k++)
	{
		const int32 Item = IndiceItemBuque(Enc->Itens[k]);
		T += FString::Printf(TEXT(" %dx %s"), Enc->Pacotes[k], Catalogo.IsValidIndex(Item) ? Catalogo[Item].Nome : *Enc->Itens[k]);
		if (k + 1 < Enc->Itens.Num()) T += TEXT(",");
	}
	return T;
}

bool ADeposito::EntregarEncomenda(int32 Id)
{
	if (!M) return false;
	const int32 Indice = Pendentes.IndexOfByPredicate([Id](const FEncomendaSalva& E) { return E.Id == Id; });
	if (Indice == INDEX_NONE) return false;
	const FEncomendaSalva Enc = Pendentes[Indice];   // copia: a lista muda logo abaixo
	Pendentes.RemoveAt(Indice);
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	int32 Total = 0;
	for (int32 k = 0; k < Enc.Itens.Num() && k < Enc.Pacotes.Num(); k++)
	{
		const int32 Item = IndiceItemBuque(Enc.Itens[k]);
		if (!Catalogo.IsValidIndex(Item) || Enc.Pacotes[k] <= 0) continue;
		M->MudarEstoque(Enc.Itens[k], Enc.Pacotes[k] * Catalogo[Item].Pacote);
		for (int32 p = 0; p < Enc.Pacotes[k]; p++) OcuparCaixote(Item);
		Total += Enc.Pacotes[k];
	}
	M->Avisar(FString::Printf(TEXT("Encomenda #%d chegou: %d pacotes no deposito (estoque atualizado)."), Enc.Id, Total));
	// O caminhao do atacado encosta na porta de enrolar: freio a ar e a porta abre um pouco.
	if (!bPelaDoca)
		if (USoundBase* S = M->CarregarSom(TEXT("caminhao_freio_ar")))
			UGameplayStatics::PlaySoundAtLocation(this, S, PortaRecebimento(), 0.8f);
	if (PartesDep && PortaEnrolar != INDEX_NONE && !PartesDep->EstaAberta(PortaEnrolar))
	{
		PartesDep->AbrirParte(PortaEnrolar, true);
		PartesDep->FecharDepois(PortaEnrolar, DEP_PORTA_RECEBE);
	}
	AtualizarEstoque(false);
	AtualizarTextoQuadro();
	return true;
}

void ADeposito::OcuparCaixote(int32 Item)
{
	// Enche a camada de baixo dos dois paletes primeiro, depois a de cima.
	for (int32 Camada = 0; Camada < 2; Camada++)
		for (int32 k = 0; k < Caixotes.Num(); k++)
		{
			if (((k % DEP_CAIXOTES_PALETE) / 4) != Camada || Caixotes[k].Item != INDEX_NONE) continue;
			FCaixoteEntrega& C = Caixotes[k];
			C.Item = Item;
			DepVestirCaixote(M, C);
			if (C.Pivo) C.Pivo->SetVisibility(true, true);
			UPartesMoveis::Miravel(C.Corpo.Get(), true);
			UPartesMoveis::Miravel(C.Tampa.Get(), false);
			return;
		}
	// Recebimento cheio: o estoque sobe do mesmo jeito, so nao aparece mais caixote.
}

FVector ADeposito::PortaRecebimento() const
{
	return DepU(DEP_X1 + 2.5f, 0.02f, (DEP_ENR_Z0 + DEP_ENR_Z1) / 2.f);
}

FVector ADeposito::AreaCaixotes() const
{
	return DepU((DEP_PALETE_X[0] + DEP_PALETE_X[1]) / 2.f, DEP_PALETE_ALT, DEP_PALETE_Z);
}

void ADeposito::SalvarEm(UFlorSave* Save) const
{
	if (!Save) return;
	Save->Encomendas = Pendentes;
	Save->ProximaEncomenda = ProximoId;
}

void ADeposito::CarregarDe(const UFlorSave* Save)
{
	if (!Save) return;
	Pendentes = Save->Encomendas;
	ProximoId = FMath::Max(1, Save->ProximaEncomenda);
	for (const FEncomendaSalva& Enc : Pendentes) ProximoId = FMath::Max(ProximoId, Enc.Id + 1);
	AtualizarTextoQuadro();
}

// ======================= tela do quadro (Canvas) =======================

void ADeposito::AbrirQuadro(int32 AbaInicial)
{
	if (bQuadro) return;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC) return;
	bQuadro = true;
	bMouseAntes = true;     // o clique que ja estiver apertado nao conta
	if (AbaInicial >= 0 && AbaInicial <= static_cast<int32>(ECatBuque::Fita))
	{
		Aba = AbaInicial;
		AbaMural = 0;       // veio de um balde/prateleira: abre o mural em Encomendar, na categoria do item
	}
	if (Carrinho.Num() != CatalogoBuque().Num()) Carrinho.Init(0, CatalogoBuque().Num());
	if (M && M->Gestao) M->Gestao->Sincronizar();   // validade das flores de corte em dia para a aba Estoque
	// Mouse solto e visivel; a camera e o andar ficam parados enquanto a tela esta aberta.
	PC->bShowMouseCursor = true;
	FInputModeGameAndUI Modo;
	Modo.SetHideCursorDuringCapture(false);
	Modo.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Modo);
	PC->SetIgnoreLookInput(true);
	PC->SetIgnoreMoveInput(true);
	int32 VX = 0, VY = 0;
	PC->GetViewportSize(VX, VY);
	PC->SetMouseLocation(VX / 2, VY / 2);
}

void ADeposito::FecharQuadro()
{
	if (!bQuadro) return;
	bQuadro = false;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetIgnoreLookInput(false);
		PC->SetIgnoreMoveInput(false);
	}
}

// DesenharQuadro, AtualizarTextoQuadro, AbrirMural e a tela da parede: GestaoTela.cpp (agente GESTAO).
