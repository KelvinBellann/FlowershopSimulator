// Etapa 1: loja da floricultura (predio, fachada, vitrines, caixa, decoracao, partes moveis e rotas dos clientes).
#include "Loja.h"
#include "FlorUI.h"
#include "MundoFlor.h"
#include "Cliente.h"
#include "PartesMoveis.h"
#include "Deposito.h"
#include "Manuseaveis.h"
#include "Caixa.h"
#include "JogadorFP.h"
#include "HastesCorte.h"
#include "BuqueGeo.h"
#include "BuqueCatalogo.h"
#include "BaldesExpo.h"
#include "Precos.h"
#include "ProceduralMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "EncaixePlanta.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// ---------- predio (metros, coordenadas Unity: x direita, y cima, z frente/rua) ----------
	constexpr float LOJA_X0 = -6.f, LOJA_X1 = 6.f;          // eixo das paredes laterais
	constexpr float LOJA_Z0 = 4.f, LOJA_Z1 = 14.f;          // eixo da parede do fundo e da fachada
	constexpr float LOJA_ALTURA = 3.6f;                      // pe-direito
	constexpr float LOJA_PAREDE = 0.2f;                      // espessura das paredes
	constexpr float LOJA_MEIA_PAREDE = 0.1f;
	constexpr float LOJA_PORTA_MEIA = 1.5f;                  // vao livre da porta: x -1,5 a 1,5
	constexpr float LOJA_PORTA_ALTURA = 2.45f;
	constexpr float LOJA_JANELA_BASE = 0.6f, LOJA_JANELA_TOPO = 2.68f;
	constexpr float LOJA_PLATIBANDA = 4.75f;                 // topo da fachada (esconde o telhado)
	constexpr float LOJA_LADRILHO = 0.5f;                    // ladrilho hidraulico 50 x 50 cm
	constexpr float LOJA_TOLDO_Y = 3.0f, LOJA_TOLDO_COMPR = 1.25f, LOJA_TOLDO_INCL = 22.f, LOJA_TOLDO_FAIXA = 0.4f;
	constexpr int32 LOJA_TOLDO_FAIXAS = 29;
	constexpr float LOJA_LETREIRO_Y = 4.15f;

	// ---------- vitrines (3 x 4 = 12 lugares cada: o save depende da quantidade e da ordem) ----------
	constexpr int32 LOJA_DEGRAUS = 3, LOJA_VASOS_DEGRAU = 4;
	constexpr float LOJA_DEGRAU_ALT0 = 0.4f, LOJA_DEGRAU_PASSO = 0.3f, LOJA_DEGRAU_FUNDO = 0.34f;
	constexpr float LOJA_VITRINE_LARG = 2.4f, LOJA_VASO_PASSO = 0.55f, LOJA_VASO_INI = -0.8f;
	constexpr float LOJA_VITRINE_ESCALA_MIN = 0.7f;   // vaso da vitrine nunca encolhe mais que isso para caber no degrau
	constexpr float LOJA_VITRINE_LONGE = 10.f;        // m: meia medida das caixas de encaixe "sem fim" (obstaculos)
	constexpr float LOJA_FRENTE_CLIENTE = 115.f;             // cm: o cliente para na frente da linha central da vitrine

	// ---------- balcao do caixa, fila e atendente ----------
	constexpr float LOJA_CAIXA_X = 3.6f, LOJA_CAIXA_Z = 8.6f;
	constexpr float LOJA_CAIXA_LARG = 3.2f, LOJA_CAIXA_FUNDO = 0.8f, LOJA_CAIXA_ALT = 0.95f;
	constexpr float LOJA_ATENDENTE_Z = 7.55f;
	constexpr float LOJA_FILA_Z0 = 9.75f, LOJA_FILA_PASSO = 0.75f;
	constexpr int32 LOJA_FILA_RETA = 4;                       // ate a 5a pessoa a fila e reta; depois dobra para a porta
	constexpr float LOJA_FILA_DOBRA_Z = LOJA_FILA_Z0 + LOJA_FILA_PASSO * LOJA_FILA_RETA;
	constexpr float LOJA_FILA_X_MIN = 0.6f;
	constexpr float LOJA_FILA_LADO_X = 2.7f;                  // o cliente chega pela esquerda da fila (nao atravessa ninguem)
	constexpr float LOJA_FILA_SAIDA_X = 2.4f;
	constexpr float LOJA_CHAO_Y = 0.02f;                      // altura dos pes dos clientes

	// ---------- mesa de montagem de buques (etapa 9) ----------
	constexpr float LOJA_MESA_X = 3.2f, LOJA_MESA_Z = 4.52f, LOJA_MESA_LARG = 3.0f, LOJA_MESA_FUNDO = 0.8f, LOJA_MESA_ALT = 0.92f;

	// ---------- geladeira expositora ----------
	constexpr float LOJA_GEL_X = -0.95f, LOJA_GEL_Z = 4.5f, LOJA_GEL_LARG = 1.6f, LOJA_GEL_FUNDO = 0.75f, LOJA_GEL_ALT = 2.05f;
	constexpr float LOJA_GEL_PISO = 0.245f, LOJA_GEL_DEGRAU = 0.14f, LOJA_GEL_PRATELEIRA = 1.08f, LOJA_GEL_TETO = 1.7f;
	constexpr float LOJA_GEL_Z_TRAS = 4.33f;                  // fila de tras dos baldes (no degrau)
	constexpr float LOJA_GEL_BALDE = 0.82f;                   // escala dos baldes de plastico da geladeira

	// ---------- relogio, ventilador e sininho ----------
	constexpr float LOJA_RELOGIO_X = -0.95f, LOJA_RELOGIO_Y = 2.62f;
	constexpr float LOJA_VENT_X = -2.3f, LOJA_VENT_Z = 9.0f, LOJA_VENT_Y = 3.04f;
	constexpr float LOJA_VENTILADOR_GRAUS = 140.f;           // graus por segundo
	constexpr int32 LOJA_VENT_PAS = 5;

	// ---------- horario, portas e placa ----------
	constexpr float LOJA_ABRE = 8.f, LOJA_FECHA = 18.f;
	constexpr float LOJA_NOITE_INI = 17.75f, LOJA_NOITE_FIM = 6.25f;
	constexpr float LOJA_PORTA_RAIO = 290.f;                 // cm: alguem mais perto que isso da porta abre as folhas
	constexpr float LOJA_PORTA_CURSO = 140.f;                // cm que cada folha corre
	constexpr float LOJA_PORTA_VEL = 1.7f;                   // aberturas completas por segundo
	constexpr float LOJA_PORTA_Z = 13.84f;                   // trilho das folhas (por dentro da fachada)
	constexpr float LOJA_FUNDOS_X0 = 0.25f, LOJA_FUNDOS_X1 = 1.25f;   // vao da porta dos fundos (entre a geladeira e a mesa de buques)
	constexpr float LOJA_FUNDOS_ALT = 2.2f;
	constexpr float LOJA_FUNDOS_RAIO = 220.f;                // cm: o jogador mais perto que isso abre a porta dos fundos
	constexpr float LOJA_FUNDOS_GIRO = 100.f;                // graus que a folha abre (para fora)
	constexpr float LOJA_FUNDOS_VEL = 1.4f;                  // aberturas completas por segundo
	constexpr float LOJA_FOLHA_LARG = 1.5f, LOJA_FOLHA_ALT = 2.39f, LOJA_FOLHA_Y = 1.225f;
	constexpr float LOJA_SINO_INTERVALO = 1.5f, LOJA_SINO_BALANCO = 2.2f;
	constexpr float LOJA_PLACA_VIRADA = 0.6f;                // segundos para a plaquinha virar
	constexpr float LOJA_PAPEL_ATRASO = 0.55f;               // embrulho depois da registradora

	// ---------- partes que abrem (gavetas, portas de armario, geladeira) ----------
	constexpr float LOJA_GAVETA_VENDA = 2.5f;                 // s que a gaveta da registradora fica aberta na venda
	constexpr float LOJA_ARMARIO_Z0 = 5.3f, LOJA_ARMARIO_Z1 = 7.7f;   // armario baixo (parede direita, encostado em x 5,9)
	constexpr float LOJA_ARMARIO_FUNDO = 0.5f, LOJA_ARMARIO_ALT = 0.9f;
	constexpr float LOJA_PORTA_ARMARIO_GIRO = 92.f;           // graus
	constexpr float LOJA_GEL_GIRO = 100.f;                    // graus que cada folha da geladeira abre
	// ---------- lugares reservados para o agente BUQUE ----------
	constexpr float LOJA_POSTIT_X = 5.3f, LOJA_POSTIT_Y = 1.6f;   // quadro de post-its na parede do fundo
	constexpr float LOJA_PRONTOS_Z = 6.5f, LOJA_PRONTOS_Y = 1.6f; // prateleira de prontos na parede direita

	// ---------- luz (poucas luzes fortes; o resto e emissivo) ----------
	constexpr float LOJA_LUZ_CD = 70.f, LOJA_LUZ_RAIO = 700.f;
	constexpr float LOJA_LUZ_FORA_CD = 28.f, LOJA_LUZ_FORA_RAIO = 600.f;
	const FLinearColor LOJA_LUZ_COR(1.f, 0.95f, 0.88f);       // branco neutro-quente (nada de laranja)
	const FLinearColor LOJA_LUZ_FORA_COR(1.f, 0.88f, 0.7f);

	// ---------- baldes de exposicao (BaldesExpo) ----------
	const TCHAR* LOJA_AGUA_BALDE = TEXT("#7fa6ad");          // agua limpa, leve tom verde-azulado
	constexpr float LOJA_AGUA_OPACIDADE = 0.42f, LOJA_AGUA_ONDAS = 0.03f;
	const FColor LOJA_COR_PRECO(255, 201, 60);               // amarelo moeda (FlorUI::Amarelo) na lousa
	const FColor LOJA_COR_GIZ(255, 246, 227);                // creme (FlorUI::Creme)
	constexpr float LOJA_ETIQUETA_CONFERE = 1.f;             // s entre conferencias da tabela de precos
	constexpr float LOJA_ESTANTE_LED = 2.5f;                  // fita de luz quente embaixo do bordo dos degraus
	constexpr float LOJA_MIRA_FLORES = 35.f;                  // cm de flores acima da borda que tambem contam como o balde
	constexpr float LOJA_MESA_FLORES = 60.f;                  // cm: as flores dos baldes da bancada nao passam dos rolos de papel

	// ---------- caminhos dos clientes (metros Unity, x e z) ----------
	const FVector2f LOJA_P_RUA(0.f, 16.5f);
	const FVector2f LOJA_P_PORTA_FORA(0.f, 14.6f);
	const FVector2f LOJA_P_PORTA_DENTRO(0.f, 12.7f);
	const FVector2f LOJA_P_FUNDO(-0.9f, 7.2f);               // corredor para a vitrine do fundo (passa longe da mesa redonda)
	const FVector2f LOJA_P_ESQ(-3.3f, 11.0f);                // curva para a vitrine da parede esquerda
	const FVector2f LOJA_P_MEIO(1.0f, 10.6f);                // meio da loja, antes da fila
	const FVector2f LOJA_P_SAIDA_FRENTE(-1.2f, 11.9f);
	const FVector2f LOJA_P_SAIDA_FUNDO(0.3f, 11.5f);
	const FVector2f LOJA_P_SAIDA_ESQ(-0.8f, 12.1f);
	const FVector2f LOJA_P_SAIDA_FILA(0.5f, 12.4f);
	constexpr float LOJA_ZONA_FILA_X = 2.2f, LOJA_ZONA_ESQ_X = -3.7f, LOJA_ZONA_FUNDO_Z = 7.3f, LOJA_ZONA_ESQ_Z1 = 10.6f;

	enum ELojaZona : int32 { LojaZonaFrente, LojaZonaFundo, LojaZonaEsquerda, LojaZonaFila };
	enum ELojaFlorCorte : int32 { LojaRosa, LojaGirassol, LojaGerbera, LojaLirio, LojaMosquitinho, LojaLavanda, LojaTulipa };
	/** Preco padrao por haste de cada tipo (R$; a tabela de precos do jogador manda quando existir). */
	constexpr float LOJA_PRECO_TIPO[] = { 8.f, 12.f, 7.f, 15.f, 10.f, 9.f, 14.f };
	/** O que vai dentro de cada gaveta (RecheioGaveta). */
	enum ELojaRecheio : int32 { LojaRecTesouras, LojaRecCartoes, LojaRecNotas, LojaRecEtiquetas, LojaRecDinheiro, LojaRecFerramentas, LojaRecFloral, LojaRecEnvelopes };

	FVector LojaU(float X, float Y, float Z) { return AMundoFlor::U(X, Y, Z); }
	FVector LojaUT(float SX, float SY, float SZ) { return AMundoFlor::UT(SX, SY, SZ); }

	/**
	 * Caixa de encaixe de planta (EncaixePlanta) em metros da Unity, alinhada aos eixos: centro (x, z), meias medidas
	 * em x e z, espessura da parede e altura da borda. bApoio: e o tampo onde o vaso apoia (em YBorda: nada desce por
	 * dentro dele); sem apoio e um obstaculo (parede, espelho de degrau).
	 */
	FEncaixeRecipiente LojaEncaixe(float CX, float CZ, float MeioX, float MeioZ, float Parede, float YBorda, bool bApoio)
	{
		FEncaixeRecipiente R;
		R.Centro = LojaU(CX, 0.f, CZ);
		R.MeioX = MeioZ * 100.f;   // X da Unreal = z da Unity
		R.MeioY = MeioX * 100.f;
		R.Parede = Parede * 100.f;
		R.ZBorda = YBorda * 100.f;
		R.ZTerra = R.ZTerraMax = bApoio ? YBorda * 100.f : -1.e6f;
		R.ZChao = 0.f;
		R.bEnterrado = false;
		return R;
	}

	/** Posicao (metros da Unity) no sistema da caixa de encaixe (cm). */
	FVector2D LojaNoEncaixe(const FEncaixeRecipiente& R, float X, float Z)
	{
		const FVector P = LojaU(X, 0.f, Z);
		return FVector2D(P.X - R.Centro.X, P.Y - R.Centro.Y);
	}
	FVector LojaChao(const FVector2f& P) { return AMundoFlor::U(P.X, LOJA_CHAO_Y, P.Y); }
	/** Direcao (cm da Unreal) de um angulo no plano horizontal da Unity, medido de +x para +z. */
	FVector LojaDirXZ(float X, float Z) { return FVector(Z, X, 0.f); }
}

ALojaFlor::ALojaFlor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	PartesLoja = CreateDefaultSubobject<UPartesMoveis>(TEXT("Partes"));
}

void ALojaFlor::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	// Baldes de exposicao: a geometria de todos (calcada, carrinho, geladeira, estante) vai numa malha so.
	FBuqueGeo GeoLocal;
	GeoBaldes = &GeoLocal;
	// Agua parada e limpa: translucida, um pouco esverdeada, quase sem ondas (M_AguaSuperficie da etapa da agua).
	UMaterialInterface* AguaBase = M->MaterialPorNome(TEXT("M_AguaSuperficie"));
	UMaterialInstanceDynamic* AguaMid = AguaBase ? UMaterialInstanceDynamic::Create(AguaBase, this) : nullptr;
	if (AguaMid)
	{
		AguaMid->SetVectorParameterValue(TEXT("Cor"), AMundoFlor::HexCor(LOJA_AGUA_BALDE));
		AguaMid->SetScalarParameterValue(TEXT("Opacidade"), LOJA_AGUA_OPACIDADE);
		AguaMid->SetScalarParameterValue(TEXT("Ondas"), LOJA_AGUA_ONDAS);
		AguaBaldes = AguaMid;
	}
	else AguaBaldes = M->Filme(LOJA_AGUA_BALDE, LOJA_AGUA_OPACIDADE);
	Predio();
	Fachada();
	ToldoELetreiro();
	Calcada();
	Vitrines();          // registra os 36 lugares de vaso (ordem fixa: o save depende dela)
	BalcaoDoCaixa();
	FundoDaLoja();
	EstanteDeBaldes();
	Decoracao();
	Iluminacao();
	PartesMoveis();
	PortaDosFundos();
	// Tudo que parece abrir abre de verdade (E mirando).
	GavetasDoBalcao();
	ArmarioBaixo();
	GavetasDaMesa();
	PortasDaGeladeira();
	MalhaBaldes = NewObject<UProceduralMeshComponent>(this, TEXT("BaldesExposicao"));
	MalhaBaldes->SetupAttachment(RootComponent);
	MalhaBaldes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MalhaBaldes->SetCastShadow(true);
	MalhaBaldes->RegisterComponent();
	GeoLocal.Aplicar(MalhaBaldes);
	GeoBaldes = nullptr;
	AtualizarEtiquetas();
	// Deposito com camara fria e quadro de encomendas, atras da loja.
	FActorSpawnParameters Params;
	Params.Owner = this;
	DepositoAtor = GetWorld()->SpawnActor<ADeposito>(ADeposito::StaticClass(), FTransform::Identity, Params);
	if (DepositoAtor) DepositoAtor->Montar(M, this);
	// Objetos de gaveta e armario que o jogador pega (depois do deposito: tambem recheia a gaveta e os engradados de la).
	ManuseaveisAtor = GetWorld()->SpawnActor<AManuseaveis>(AManuseaveis::StaticClass(), FTransform::Identity, Params);
	if (ManuseaveisAtor) ManuseaveisAtor->Montar(M, this);
}

// ======================= kit local =======================

UMaterialInterface* ALojaFlor::Tinta(const TCHAR* CodigoCor, float Rug, float Metal) const
{
	return M->Cor(CodigoCor, Rug, Metal);
}

UInstancedStaticMeshComponent* ALojaFlor::GrupoLoja(int32 Forma, UMaterialInterface* Mat, bool bColisao, bool bSombra) const
{
	return M->Grupo(M->MalhaBasica(Forma), Mat, FString::Printf(TEXT("loja_%d%d"), bColisao ? 1 : 0, bSombra ? 1 : 0), bColisao, bSombra);
}

void ALojaFlor::Inst(int32 Forma, UMaterialInterface* Mat, const FTransform& T, bool bColisao, bool bSombra) const
{
	if (UInstancedStaticMeshComponent* G = GrupoLoja(Forma, Mat, bColisao, bSombra)) G->AddInstance(T);
}

void ALojaFlor::InstDica(int32 Forma, UMaterialInterface* Mat, const FTransform& T, const FString& Dica, bool bSombra) const
{
	// Grupo so da loja com a dica: o jogador ve o texto quando mira (e "Caixa" faz cobrar).
	UInstancedStaticMeshComponent* G = M->Grupo(M->MalhaBasica(Forma), Mat, TEXT("loja_dica:") + Dica, true, bSombra);
	if (!G) return;
	G->AddInstance(T);
	M->AdicionarDica(G, Dica);
}

void ALojaFlor::Cubo(float CX, float CY, float CZ, float SX, float SY, float SZ, UMaterialInterface* Mat, bool bSombra) const
{
	Inst(0, Mat, FTransform(FRotator::ZeroRotator, LojaU(CX, CY, CZ), LojaUT(SX, SY, SZ)), false, bSombra);
}

void ALojaFlor::CuboGiro(float CX, float CY, float CZ, float SX, float SY, float SZ, const FRotator& Giro, UMaterialInterface* Mat, bool bSombra) const
{
	Inst(0, Mat, FTransform(Giro, LojaU(CX, CY, CZ), LojaUT(SX, SY, SZ)), false, bSombra);
}

void ALojaFlor::Cilindro(float CX, float CY, float CZ, float Diam, float Alt, UMaterialInterface* Mat, bool bColisao, bool bSombra) const
{
	Inst(1, Mat, FTransform(FRotator::ZeroRotator, LojaU(CX, CY, CZ), FVector(Diam, Diam, Alt)), bColisao, bSombra);
}

void ALojaFlor::Haste(const FVector& A, const FVector& B, float RaioCm, UMaterialInterface* Mat, bool bSombra) const
{
	const FVector D = B - A;
	const float L = static_cast<float>(D.Size());
	if (L < 0.5f) return;
	const float S = RaioCm * 2.f / 100.f;
	Inst(1, Mat, FTransform(FRotationMatrix::MakeFromZ(D / L).Rotator(), (A + B) * 0.5f, FVector(S, S, L / 100.f)), false, bSombra);
}

namespace
{
	// ---------- flores de corte realistas (HastesCorte: malhas do gerador em /Game/Floricultura/Hastes) ----------
	/** Por tipo de flor da loja (ELojaFlorCorte): forma do catalogo, hastes no balde, abertura do leque e botoes. */
	struct FLojaHasteTipo
	{
		const TCHAR* Forma;
		int32 Hastes;
		float Abertura;
		float Botoes;
	};
	const FLojaHasteTipo LOJA_HASTE_TIPOS[] = {
		{ TEXT("rosa"), 9, 20.f, 0.2f },          // LojaRosa
		{ TEXT("girassol"), 5, 24.f, 0.1f },      // LojaGirassol
		{ TEXT("gerbera"), 8, 22.f, 0.1f },       // LojaGerbera
		{ TEXT("lirio"), 5, 17.f, 0.3f },         // LojaLirio
		{ TEXT("gipsofila"), 4, 26.f, 0.f },      // LojaMosquitinho
		{ TEXT("lavanda"), 18, 14.f, 0.f },       // LojaLavanda
		{ TEXT("tulipa"), 9, 16.f, 0.25f },       // LojaTulipa
	};
	// Emblema da placa da fachada: gerbera de verdade ampliada (pescoco da malha "cabeca_" em cm, ver HastesCorte.h).
	constexpr float LOJA_EMBLEMA_ESCALA = 2.4f, LOJA_EMBLEMA_PESCOCO = 6.f, LOJA_EMBLEMA_FOLHA = 1.3f;

	/** Item do catalogo (flor ou folhagem) da mesma forma e de cor mais parecida; INDEX_NONE se nao tem (lavanda). */
	int32 LojaItemDoBalde(int32 Tipo, const TCHAR* CodigoCor)
	{
		if (Tipo < 0 || Tipo >= static_cast<int32>(UE_ARRAY_COUNT(LOJA_HASTE_TIPOS))) return INDEX_NONE;
		const FString Forma = LOJA_HASTE_TIPOS[Tipo].Forma;
		const FLinearColor Cor = AMundoFlor::HexCor(CodigoCor);
		const TArray<FItemBuque>& Cat = CatalogoBuque();
		int32 Melhor = INDEX_NONE;
		float MelhorDist = TNumericLimits<float>::Max();
		for (int32 i = 0; i < Cat.Num(); i++)
		{
			if ((Cat[i].Cat != ECatBuque::Flor && Cat[i].Cat != ECatBuque::Folhagem) || Forma != Cat[i].Forma) continue;
			const FLinearColor C = AMundoFlor::HexCor(Cat[i].CorHex);
			const float D = FMath::Square(C.R - Cor.R) + FMath::Square(C.G - Cor.G) + FMath::Square(C.B - Cor.B);
			if (D < MelhorDist) { MelhorDist = D; Melhor = i; }
		}
		return Melhor;
	}

	/** Preco por haste do item na tabela de precos do jogador; Padrao enquanto a tabela nao existe ou nao tem o item. */
	float LojaPrecoHaste(AMundoFlor* Mundo, const FString& ItemId, float Padrao)
	{
		if (!Mundo || !Mundo->Precos || ItemId.IsEmpty()) return Padrao;
		const float Tabela = Mundo->Precos->PrecoHaste(ItemId);
		return Tabela > 0.f ? Tabela : Padrao;
	}

	/** "R$ 8" ou "R$ 8,50" (mesmo texto das outras etiquetas da tabela de precos). */
	FString LojaTextoPreco(int32 Centavos)
	{
		return APrecos::TextoEtiqueta(Centavos / 100.f);
	}
}

void ALojaFlor::Maco(const FVector& Base, int32 Tipo, const TCHAR* CodigoCor, float Altura, int32 Semente) const
{
	// Desenho antigo (so quando as malhas das hastes ainda nao foram importadas; ver BaldeComFlores).
	// Maco de flores de corte: hastes que saem juntas do balde e abrem em leque, folhas e a flor de cada tipo.
	FRandomStream R(Semente);
	UMaterialInterface* Caule = Tinta(TEXT("#4e8a3a"), 0.8f);
	UMaterialInterface* Folha = Tinta(TEXT("#3c7a30"), 0.75f);
	UMaterialInterface* Flor = Tinta(CodigoCor, 0.6f);
	UMaterialInterface* Miolo = Tinta(Tipo == LojaGirassol ? TEXT("#4a2c14") : TEXT("#3b2a1a"), 0.9f);
	UMaterialInterface* Branco = Tinta(TEXT("#fbfaf4"), 0.7f);
	const int32 N = Tipo == LojaMosquitinho ? 9 : (Tipo == LojaGirassol ? 5 : 7);
	for (int32 i = 0; i < N; i++)
	{
		const float A = R.FRandRange(0.f, 2.f * UE_PI);
		const float Abre = R.FRandRange(3.f, 12.f);
		const FVector Pe = Base + FVector(FMath::Cos(A) * 1.5f, FMath::Sin(A) * 1.5f, 0.f);
		const FVector Topo = Base + FVector(FMath::Cos(A) * Abre, FMath::Sin(A) * Abre, Altura * 100.f * R.FRandRange(0.82f, 1.04f));
		Haste(Pe, Topo, 0.45f, Caule);
		for (int32 f = 0; f < 2; f++)
		{
			const FVector P = FMath::Lerp(Pe, Topo, 0.5f + 0.2f * f);
			const FRotator Giro(R.FRandRange(15.f, 45.f), FMath::RadiansToDegrees(A) + f * 160.f + R.FRandRange(-30.f, 30.f), 0.f);
			Inst(2, Folha, FTransform(Giro, P + Giro.Vector() * 3.5f, FVector(0.075f, 0.03f, 0.01f)), false, false);
		}
		// A flor olha para fora e para cima.
		const FVector Face = (FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * 0.65f + FVector(0.f, 0.f, 0.76f)).GetSafeNormal();
		const FRotator GiroFace = FRotationMatrix::MakeFromZ(Face).Rotator();
		switch (Tipo)
		{
		case LojaGirassol:
			Inst(1, Flor, FTransform(GiroFace, Topo, FVector(0.16f, 0.16f, 0.012f)), false, false);
			Inst(1, Miolo, FTransform(GiroFace, Topo + Face * 0.9f, FVector(0.075f, 0.075f, 0.014f)), false, false);
			break;
		case LojaGerbera:
			Inst(1, Flor, FTransform(GiroFace, Topo, FVector(0.11f, 0.11f, 0.01f)), false, false);
			Inst(1, Miolo, FTransform(GiroFace, Topo + Face * 0.7f, FVector(0.035f, 0.035f, 0.012f)), false, false);
			break;
		case LojaLirio:
			// Cone com a boca para fora (o apice do cone basico aponta para +Z).
			Inst(3, Flor, FTransform(FRotationMatrix::MakeFromZ(-Face).Rotator(), Topo + Face * 4.f, FVector(0.1f, 0.1f, 0.09f)), false, false);
			break;
		case LojaMosquitinho:
			for (int32 b = 0; b < 6; b++)
				Inst(2, Branco, FTransform(FRotator::ZeroRotator, Topo + FVector(R.FRandRange(-5.f, 5.f), R.FRandRange(-5.f, 5.f), R.FRandRange(-3.f, 3.f)), FVector(0.022f)), false, false);
			break;
		case LojaLavanda:
			for (int32 b = 0; b < 5; b++)
				Inst(2, Flor, FTransform(FRotator::ZeroRotator, Topo - (Topo - Pe).GetSafeNormal() * (b * 2.2f), FVector(0.024f, 0.024f, 0.03f)), false, false);
			break;
		case LojaTulipa:
			Inst(2, Flor, FTransform(FRotator::ZeroRotator, Topo + FVector(0.f, 0.f, 3.f), FVector(0.045f, 0.045f, 0.065f)), false, false);
			break;
		default:   // rosa: botao cheio, um pouco achatado
			Inst(2, Flor, FTransform(FRotator::ZeroRotator, Topo + FVector(0.f, 0.f, 2.5f), FVector(0.065f, 0.065f, 0.058f)), false, false);
			break;
		}
	}
}

void ALojaFlor::BaldeComFlores(const FVector& Base, int32 Tipo, const TCHAR* CodigoCor, int32 Semente, float Escala, float Yaw, int32 Estilo,
	float AlturaMax, float PrecoPadrao, float FolgaTras)
{
	// Balde de florista (zinco/esmaltado alternando, ou o estilo pedido) com agua translucida, na malha dos baldes.
	const EBaldeExpo Qual = Estilo >= 0 ? static_cast<EBaldeExpo>(FMath::Min(Estilo, 2))
		: (FMath::Abs(Semente) % 3 == 1 ? EBaldeExpo::Esmaltado : EBaldeExpo::Zinco);
	const BaldesExpo::FForma Forma = BaldesExpo::FormaPadrao(Qual, Escala);
	const FTransform T(FRotator(0.f, Yaw, 0.f), Base);
	if (GeoBaldes) BaldesExpo::Balde(*GeoBaldes, BaldesExpo::Materiais(M, Qual, Semente, AguaBaldes), T, Forma);
	// Maco cheio de hastes reais (HISM por malha, compartilhado com o resto da loja); sem as malhas, o desenho antigo.
	bool bReal = false;
	if (Tipo >= 0 && Tipo < static_cast<int32>(UE_ARRAY_COUNT(LOJA_HASTE_TIPOS)))
	{
		const FString FormaFlor = LOJA_HASTE_TIPOS[Tipo].Forma;
		TArray<HastesCorte::FHastePosta> Postas;
		if (BaldesExpo::Maco(HastesCorte::IdPorForma(FormaFlor, AMundoFlor::HexCor(CodigoCor)), T, Forma, BaldesExpo::TipoPorForma(FormaFlor), 0, AlturaMax,
			Semente, Postas, FolgaTras))
		{
			for (const HastesCorte::FHastePosta& P : Postas)
				if (UInstancedStaticMeshComponent* G = M->Grupo(P.Malha, nullptr, TEXT("loja_haste"), false, true, true))
					G->AddInstance(P.Xf);
			bReal = true;
		}
	}
	if (!bReal) Maco(Base + FVector(0.f, 0.f, Forma.Altura * 0.5f), Tipo, CodigoCor, 0.62f * Escala, Semente);
	if (PrecoPadrao <= 0.f || !GeoBaldes) return;
	// Etiqueta: lousa com moldura presa na borda por um pregador, faixa na cor da flor, preco grande e "por haste".
	const BaldesExpo::FLugarEtiqueta L = BaldesExpo::Etiqueta(*GeoBaldes, BaldesExpo::MateriaisEtiqueta(M, AMundoFlor::HexCor(CodigoCor)), T, Forma);
	const int32 Item = LojaItemDoBalde(Tipo, CodigoCor);
	const int32 Centavos = FMath::RoundToInt(PrecoPadrao * 100.f);
	UTextRenderComponent* Preco = Escrever(LojaTextoPreco(Centavos), L.Preco.GetLocation(), L.Preco.Rotator(), L.AlturaPreco, LOJA_COR_PRECO);
	Escrever(TEXT("por haste"), L.PorHaste.GetLocation(), L.PorHaste.Rotator(), L.AlturaPorHaste, LOJA_COR_GIZ);
	EtiquetaTextos.Add(Preco);
	EtiquetaItens.Add(Item != INDEX_NONE ? FString(CatalogoBuque()[Item].Id) : FString());
	EtiquetaPadrao.Add(PrecoPadrao);
	EtiquetaCentavos.Add(Centavos);
	if (Item == INDEX_NONE) return;
	// Alvo invisivel do balde (corpo + flores): mirando nele, C abre a tabela de precos nesta flor.
	if (!MiraBaldes)
	{
		MiraBaldes = NewObject<UInstancedStaticMeshComponent>(this, TEXT("MiraBaldes"));
		MiraBaldes->SetupAttachment(RootComponent);
		MiraBaldes->SetStaticMesh(M->MalhaBasica(1));
		MiraBaldes->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		MiraBaldes->SetCollisionResponseToAllChannels(ECR_Ignore);
		MiraBaldes->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		MiraBaldes->SetHiddenInGame(true);
		MiraBaldes->SetCastShadow(false);
		MiraBaldes->RegisterComponent();
		M->AdicionarDica(MiraBaldes, FFlorCartao().Titulo(EFlorIcone::Flor, TEXT("Flores de corte")).Sub(TEXT("Preco por haste na etiqueta"))
			.Tecla(TEXT("C"), TEXT("Preco")).ToString());
	}
	const float AltMira = Forma.Altura + LOJA_MIRA_FLORES;
	const int32 Indice = MiraBaldes->AddInstance(FTransform(T.GetRotation(), Base + FVector(0.f, 0.f, AltMira * 0.5f),
		FVector(Forma.RaioTopo * 0.02f, Forma.RaioTopo * 0.02f, AltMira / 100.f)));
	APrecos::Associar(MiraBaldes, APrecos::ChaveHaste(CatalogoBuque()[Item].Id), Indice);
}

void ALojaFlor::AtualizarEtiquetas()
{
	// Poucas dezenas de etiquetas: so quando a tabela de precos muda (Versao), e so o texto que mudou e reescrito.
	const int32 VersaoAgora = (M && M->Precos) ? M->Precos->Versao() : 0;
	if (VersaoAgora == EtiquetaVersao) return;
	EtiquetaVersao = VersaoAgora;
	for (int32 i = 0; i < EtiquetaTextos.Num(); i++)
	{
		if (!EtiquetaTextos[i] || !EtiquetaItens.IsValidIndex(i) || !EtiquetaPadrao.IsValidIndex(i) || !EtiquetaCentavos.IsValidIndex(i)) continue;
		const int32 Centavos = FMath::RoundToInt(LojaPrecoHaste(M, EtiquetaItens[i], EtiquetaPadrao[i]) * 100.f);
		if (Centavos == EtiquetaCentavos[i]) continue;
		EtiquetaCentavos[i] = Centavos;
		EtiquetaTextos[i]->SetText(FText::FromString(LojaTextoPreco(Centavos)));
	}
}

void ALojaFlor::Regador(const FVector& Base, float Yaw, UMaterialInterface* Mat) const
{
	// Regador classico (agente PRECOS): corpo oval que afina para cima (base com friso, cinta no meio, ombro arredondado e
	// boca), bico longo saindo de baixo que afina ate o crivo (chuveirinho em cone com a face furada), alca arqueada por
	// cima e pegador atras. O acabamento (metal galvanizado ou plastico) vem do material. Medidas em cm, X = lado do bico.
	const FRotator G(0.f, Yaw, 0.f);
	auto P = [&Base, &G](float X, float Y, float Z) { return Base + G.RotateVector(FVector(X, Y, Z)); };
	Inst(1, Mat, FTransform(G, P(0.f, 0.f, 0.6f), FVector(0.185f, 0.135f, 0.012f)), false, false);   // friso da base
	Inst(1, Mat, FTransform(G, P(0.f, 0.f, 6.f), FVector(0.18f, 0.13f, 0.12f)), false, true);        // corpo (baixo, oval)
	Inst(1, Mat, FTransform(G, P(0.f, 0.f, 12.f), FVector(0.168f, 0.122f, 0.008f)), false, false);   // cinta
	Inst(1, Mat, FTransform(G, P(-0.5f, 0.f, 15.5f), FVector(0.16f, 0.115f, 0.07f)), false, true);   // corpo (cima, mais estreito)
	Inst(2, Mat, FTransform(G, P(-0.5f, 0.f, 19.f), FVector(0.16f, 0.115f, 0.06f)), false, true);    // ombro
	Inst(1, Mat, FTransform(G, P(-3.f, 0.f, 22.f), FVector(0.07f, 0.07f, 0.025f)), false, false);    // boca
	// Bico: grosso na saida do corpo, fino na ponta.
	const FVector B0 = P(7.f, 0.f, 4.f), B1 = P(18.f, 0.f, 14.5f), B2 = P(29.f, 0.f, 25.f);
	Haste(B0, B1, 1.3f, Mat);
	Haste(B1, B2, 0.9f, Mat);
	const FVector Saida = (B2 - B1).GetSafeNormal();
	const FRotator GiroCrivo = FRotationMatrix::MakeFromZ(-Saida).Rotator();   // cone com a ponta para o bico e a boca larga para fora
	Inst(3, Mat, FTransform(GiroCrivo, B2 + Saida * 2.f, FVector(0.06f, 0.06f, 0.04f)), false, false);
	Inst(1, Mat, FTransform(GiroCrivo, B2 + Saida * 4.1f, FVector(0.062f, 0.062f, 0.006f)), false, false);
	// Alca em arco por cima (meia elipse) e pegador atras.
	constexpr int32 LOJA_REGADOR_ARCO = 6;
	FVector Antes = P(-8.5f, 0.f, 19.f);
	for (int32 k = 1; k <= LOJA_REGADOR_ARCO; k++)
	{
		const float A = UE_PI * (1.f - static_cast<float>(k) / LOJA_REGADOR_ARCO);
		const FVector Agora = P(-1.f + 7.5f * FMath::Cos(A), 0.f, 19.f + 12.f * FMath::Sin(A));
		Haste(Antes, Agora, 0.8f, Mat);
		Antes = Agora;
	}
	Haste(P(-8.5f, 0.f, 5.f), P(-12.5f, 0.f, 8.f), 0.75f, Mat);
	Haste(P(-12.5f, 0.f, 8.f), P(-12.5f, 0.f, 13.f), 0.75f, Mat);
	Haste(P(-12.5f, 0.f, 13.f), P(-8.f, 0.f, 16.f), 0.75f, Mat);
}

void ALojaFlor::PlantaPendurada(float X, float Z, float AltPote, const FString& Especie, float Escala, int32 Semente) const
{
	// Vaso de macrame: gancho no teto, argola, tres cordas ate a boca do vaso e a planta caindo.
	UMaterialInterface* Corda = Tinta(TEXT("#e9dcc3"), 0.95f);
	const FVector Gancho = LojaU(X, LOJA_ALTURA - 0.005f, Z);
	const FVector Argola = LojaU(X, AltPote + 0.75f, Z);
	Haste(Gancho, Argola, 0.4f, Corda);
	Inst(2, Corda, FTransform(FRotator::ZeroRotator, Argola, FVector(0.035f)), false, false);
	const float Raio = (Especie.StartsWith(TEXT("samambaia_media")) ? 9.f : 15.f) * Escala;
	for (int32 k = 0; k < 3; k++)
	{
		const float A = 2.f * UE_PI * k / 3.f + 0.4f;
		Haste(Argola, LojaU(X, AltPote + 0.2f * Escala, Z) + FVector(FMath::Cos(A) * Raio, FMath::Sin(A) * Raio, 0.f), 0.3f, Corda);
	}
	M->Enfeitar(Especie, LojaU(X, AltPote, Z), FMath::Fmod(Semente * 47.f, 360.f), Escala, Semente);
}

UTextRenderComponent* ALojaFlor::Escrever(const FString& Txt, const FVector& Pos, const FRotator& Giro, float Tamanho, const FColor& CorTexto, int32 Alinhamento, USceneComponent* Pai)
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

UStaticMeshComponent* ALojaFlor::Peca(USceneComponent* Pai, int32 Forma, const FVector& PosCm, const FRotator& Giro, const FVector& Escala, UMaterialInterface* Mat)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(Pai ? Pai : RootComponent.Get());
	C->SetStaticMesh(M->MalhaBasica(Forma));
	C->SetRelativeLocationAndRotation(PosCm, Giro);
	C->SetRelativeScale3D(Escala);
	if (Mat) C->SetMaterial(0, Mat);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->RegisterComponent();
	return C;
}

USceneComponent* ALojaFlor::Pivo(USceneComponent* Pai, const FVector& PosCm)
{
	USceneComponent* P = NewObject<USceneComponent>(this);
	P->SetMobility(EComponentMobility::Movable);
	P->SetupAttachment(Pai ? Pai : RootComponent.Get());
	P->SetRelativeLocation(PosCm);
	P->RegisterComponent();
	return P;
}

UPointLightComponent* ALojaFlor::NovaLuz(const FVector& PosCm, float Candelas, float RaioCm, const FLinearColor& CorLuz, bool bSombra)
{
	// Unidade explicita (candelas): sem isso a luz criada por codigo fica em "unitless" e quase nao ilumina.
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(RootComponent);
	L->SetMobility(EComponentMobility::Movable);
	L->SetRelativeLocation(PosCm);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Candelas);
	L->SetAttenuationRadius(RaioCm);
	L->SetSourceRadius(8.f);
	L->SetLightColor(CorLuz);
	L->SetCastShadows(bSombra);
	L->RegisterComponent();
	return L;
}

// ======================= predio: piso, paredes e teto =======================

void ALojaFlor::Predio()
{
	const float H = LOJA_ALTURA;
	const float CZ = (LOJA_Z0 + LOJA_Z1) / 2.f;
	const float XIn0 = LOJA_X0 + LOJA_MEIA_PAREDE, XIn1 = LOJA_X1 - LOJA_MEIA_PAREDE;   // faces internas
	const float ZIn0 = LOJA_Z0 + LOJA_MEIA_PAREDE, ZIn1 = LOJA_Z1 - LOJA_MEIA_PAREDE;
	const float LargIn = XIn1 - XIn0, FundoIn = ZIn1 - ZIn0;
	UMaterialInterface* Externa = Tinta(TEXT("#f8f0e2"), 0.9f);
	UMaterialInterface* Interna = Tinta(TEXT("#fbf8f1"), 0.9f);      // branco quente: devolve a luz
	UMaterialInterface* Menta = Tinta(TEXT("#cdebd9"), 0.9f);        // parede de destaque do fundo
	UMaterialInterface* Lambri = Tinta(TEXT("#ffffff"), 0.7f);
	UMaterialInterface* Friso = Tinta(TEXT("#e7e1d5"), 0.7f);
	UMaterialInterface* Rodape = Tinta(TEXT("#9b6a44"), 0.7f);
	UMaterialInterface* Viga = Tinta(TEXT("#dcb88c"), 0.8f);

	// Piso: rejunte (com colisao) e ladrilho hidraulico xadrez creme e salvia com barra verde junto das paredes.
	M->Piso(0.f, CZ, LargIn, FundoIn, Tinta(TEXT("#d6cdbd"), 0.9f), 0.02f, true);
	UMaterialInterface* LadA = Tinta(TEXT("#f4ecdc"), 0.45f);
	UMaterialInterface* LadB = Tinta(TEXT("#b5d1ad"), 0.45f);
	UMaterialInterface* LadBorda = Tinta(TEXT("#7fa88a"), 0.45f);
	const int32 NX = FMath::CeilToInt(LargIn / LOJA_LADRILHO), NZ = FMath::CeilToInt(FundoIn / LOJA_LADRILHO);
	const float XLad0 = XIn0 - (NX * LOJA_LADRILHO - LargIn) / 2.f, ZLad0 = ZIn0 - (NZ * LOJA_LADRILHO - FundoIn) / 2.f;
	for (int32 i = 0; i < NX; i++)
		for (int32 j = 0; j < NZ; j++)
		{
			const bool bBorda = i == 0 || j == 0 || i == NX - 1 || j == NZ - 1;
			UMaterialInterface* Mat = bBorda ? LadBorda : ((i + j) % 2 ? LadB : LadA);
			Cubo(XLad0 + LOJA_LADRILHO * (i + 0.5f), 0.03f, ZLad0 + LOJA_LADRILHO * (j + 0.5f), LOJA_LADRILHO - 0.015f, 0.012f, LOJA_LADRILHO - 0.015f, Mat, false);
		}

	// Paredes (cor de fora) e pintura de dentro em placas finas.
	{
		// Parede do fundo em tres pecas: o vao da porta dos fundos fica livre.
		const float XE = LOJA_X0 - LOJA_MEIA_PAREDE, XD = LOJA_X1 + LOJA_MEIA_PAREDE;
		M->Caixa((XE + LOJA_FUNDOS_X0) / 2.f, H / 2.f, LOJA_Z0, LOJA_FUNDOS_X0 - XE, H, LOJA_PAREDE, Externa);
		M->Caixa((LOJA_FUNDOS_X1 + XD) / 2.f, H / 2.f, LOJA_Z0, XD - LOJA_FUNDOS_X1, H, LOJA_PAREDE, Externa);
		M->Caixa((LOJA_FUNDOS_X0 + LOJA_FUNDOS_X1) / 2.f, (H + LOJA_FUNDOS_ALT) / 2.f, LOJA_Z0, LOJA_FUNDOS_X1 - LOJA_FUNDOS_X0, H - LOJA_FUNDOS_ALT, LOJA_PAREDE, Externa);
	}
	M->Caixa(LOJA_X0, H / 2.f, CZ, LOJA_PAREDE, H, LOJA_Z1 - LOJA_Z0, Externa);
	M->Caixa(LOJA_X1, H / 2.f, CZ, LOJA_PAREDE, H, LOJA_Z1 - LOJA_Z0, Externa);
	// Faixa horizontal na parede do fundo que desvia do vao da porta (Y0..Y1 e a altura que ela ocupa).
	auto FaixaFundo = [&](float FCY, float FSY, float FCZ, float FSZ, UMaterialInterface* FMat)
	{
		const float FY0 = FCY - FSY / 2.f, FY1 = FCY + FSY / 2.f;
		if (FY0 >= LOJA_FUNDOS_ALT) { Cubo(0.f, FCY, FCZ, LargIn, FSY, FSZ, FMat, false); return; }
		Cubo((XIn0 + LOJA_FUNDOS_X0) / 2.f, FCY, FCZ, LOJA_FUNDOS_X0 - XIn0, FSY, FSZ, FMat, false);
		Cubo((LOJA_FUNDOS_X1 + XIn1) / 2.f, FCY, FCZ, XIn1 - LOJA_FUNDOS_X1, FSY, FSZ, FMat, false);
		if (FY1 > LOJA_FUNDOS_ALT)
			Cubo((LOJA_FUNDOS_X0 + LOJA_FUNDOS_X1) / 2.f, (LOJA_FUNDOS_ALT + FY1) / 2.f, FCZ, LOJA_FUNDOS_X1 - LOJA_FUNDOS_X0, FY1 - LOJA_FUNDOS_ALT, FSZ, FMat, false);
	};
	FaixaFundo(H / 2.f, H, ZIn0 + 0.005f, 0.01f, Menta);
	Cubo(XIn0 + 0.005f, H / 2.f, CZ, 0.01f, H, FundoIn, Interna, false);
	Cubo(XIn1 - 0.005f, H / 2.f, CZ, 0.01f, H, FundoIn, Interna, false);

	// Lambri branco ate 1,05 m (laterais e fundo) com frisos verticais, meia-cana de madeira e rodape.
	for (float S : { -1.f, 1.f })
	{
		const float Face = S < 0.f ? XIn0 : XIn1;
		const float Dentro = -S;
		Cubo(Face + Dentro * 0.016f, 0.56f, CZ, 0.012f, 1.0f, FundoIn, Lambri, false);
		for (float Z = ZIn0 + 0.15f; Z < ZIn1 - 0.05f; Z += 0.15f)
			Cubo(Face + Dentro * 0.0235f, 0.56f, Z, 0.004f, 1.0f, 0.008f, Friso, false);
		Cubo(Face + Dentro * 0.03f, 1.075f, CZ, 0.04f, 0.05f, FundoIn, Rodape, false);
		Cubo(Face + Dentro * 0.03f, 0.08f, CZ, 0.04f, 0.1f, FundoIn, Rodape, false);
	}
	FaixaFundo(0.56f, 1.0f, ZIn0 + 0.016f, 0.012f, Lambri);
	for (float X = XIn0 + 0.15f; X < XIn1 - 0.05f; X += 0.15f)
		if (X < LOJA_FUNDOS_X0 - 0.1f || X > LOJA_FUNDOS_X1 + 0.1f)
			Cubo(X, 0.56f, ZIn0 + 0.0235f, 0.008f, 1.0f, 0.004f, Friso, false);
	FaixaFundo(1.075f, 0.05f, ZIn0 + 0.03f, 0.04f, Rodape);
	FaixaFundo(0.08f, 0.1f, ZIn0 + 0.03f, 0.04f, Rodape);

	// Laje/telhado, forro branco, vigas de madeira clara e sanca branca no encontro com as paredes.
	M->Caixa(0.f, H + 0.1f, CZ, LOJA_X1 - LOJA_X0 + 0.4f, 0.2f, LOJA_Z1 - LOJA_Z0 + 0.4f, Tinta(TEXT("#cfc9bf")));
	Cubo(0.f, H - 0.005f, CZ, LargIn, 0.01f, FundoIn, Tinta(TEXT("#fdfcf8"), 0.9f), false);
	for (float Z = ZIn0 + 1.15f; Z < ZIn1; Z += 1.5f)
		Cubo(0.f, H - 0.09f, Z, LargIn, 0.16f, 0.12f, Viga, true);
	Cubo(0.f, H - 0.04f, ZIn0 + 0.04f, LargIn, 0.08f, 0.08f, Friso, false);
	Cubo(0.f, H - 0.04f, ZIn1 - 0.04f, LargIn, 0.08f, 0.08f, Friso, false);
	Cubo(XIn0 + 0.04f, H - 0.04f, CZ, 0.08f, 0.08f, FundoIn, Friso, false);
	Cubo(XIn1 - 0.04f, H - 0.04f, CZ, 0.08f, 0.08f, FundoIn, Friso, false);
}

// ======================= fachada =======================

void ALojaFlor::Fachada()
{
	const float FZ = LOJA_Z1;
	const float P = LOJA_PORTA_MEIA;
	const float XCanto = LOJA_X1 + LOJA_MEIA_PAREDE;           // 6,1: quina externa
	const float LargCanto = 0.5f, LargBatente = 0.45f;         // pilar da quina e pilar ao lado da porta
	const float XJan0 = XCanto - LargCanto, XJan1 = P + LargBatente;
	const float JanC = (XJan0 + XJan1) / 2.f, JanL = XJan0 - XJan1;
	const float YJan = (LOJA_JANELA_BASE + LOJA_JANELA_TOPO) / 2.f, HJan = LOJA_JANELA_TOPO - LOJA_JANELA_BASE;
	UMaterialInterface* Externa = Tinta(TEXT("#f8f0e2"), 0.9f);
	UMaterialInterface* Interna = Tinta(TEXT("#fbf8f1"), 0.9f);
	UMaterialInterface* Barrado = Tinta(TEXT("#c86a45"), 0.85f);
	UMaterialInterface* Granito = Tinta(TEXT("#d9d3c9"), 0.4f);
	UMaterialInterface* Esquadria = Tinta(TEXT("#2f5d46"), 0.45f, 0.35f);
	UMaterialInterface* Friso = Tinta(TEXT("#fffaf0"), 0.8f);
	UMaterialInterface* Vidro = M->Filme(TEXT("#d6eef7"), 0.14f);
	UMaterialInterface* Preto = Tinta(TEXT("#24211f"), 0.5f, 0.4f);

	for (float S : { -1.f, 1.f })
	{
		// Pilares (quina e porta), barrado, peitoril de granito, vidro e caixilho verde com bandeira.
		M->Caixa(S * (XCanto - LargCanto / 2.f), LOJA_JANELA_TOPO / 2.f, FZ, LargCanto, LOJA_JANELA_TOPO, LOJA_PAREDE, Externa);
		M->Caixa(S * (P + LargBatente / 2.f), LOJA_JANELA_TOPO / 2.f, FZ, LargBatente, LOJA_JANELA_TOPO, LOJA_PAREDE, Externa);
		Cubo(S * (XCanto - LargCanto / 2.f), LOJA_JANELA_TOPO / 2.f, FZ - LOJA_MEIA_PAREDE - 0.005f, LargCanto, LOJA_JANELA_TOPO, 0.01f, Interna, false);
		Cubo(S * (P + LargBatente / 2.f), LOJA_JANELA_TOPO / 2.f, FZ - LOJA_MEIA_PAREDE - 0.005f, LargBatente, LOJA_JANELA_TOPO, 0.01f, Interna, false);
		M->Caixa(S * JanC, (LOJA_JANELA_BASE - 0.05f) / 2.f, FZ, JanL, LOJA_JANELA_BASE - 0.05f, LOJA_PAREDE, Barrado);
		M->Caixa(S * JanC, LOJA_JANELA_BASE - 0.025f, FZ + 0.04f, JanL + 0.1f, 0.05f, 0.3f, Granito);
		Inst(0, Vidro, FTransform(FRotator::ZeroRotator, LojaU(S * JanC, YJan, FZ), LojaUT(JanL, HJan, 0.02f)), true, false);
		Cubo(S * JanC, LOJA_JANELA_TOPO - 0.025f, FZ, JanL, 0.05f, 0.06f, Esquadria, false);
		Cubo(S * JanC, LOJA_JANELA_BASE + 0.025f, FZ, JanL, 0.05f, 0.06f, Esquadria, false);
		Cubo(S * (XJan0 - 0.025f), YJan, FZ, 0.05f, HJan, 0.06f, Esquadria, false);
		Cubo(S * (XJan1 + 0.025f), YJan, FZ, 0.05f, HJan, 0.06f, Esquadria, false);
		Cubo(S * JanC, YJan, FZ, 0.05f, HJan, 0.06f, Esquadria, false);
		Cubo(S * JanC, 2.2f, FZ, JanL, 0.04f, 0.06f, Esquadria, false);

		// Arandelas (lanternas) dos dois lados da porta.
		const float XL = S * (P + LargBatente / 2.f);
		Cubo(XL, 2.12f, FZ + 0.15f, 0.05f, 0.05f, 0.1f, Preto, false);
		Inst(3, Preto, FTransform(FRotator::ZeroRotator, LojaU(XL, 2.17f, FZ + 0.24f), FVector(0.2f, 0.2f, 0.09f)), false, false);
		Cubo(XL, 2.0f, FZ + 0.24f, 0.13f, 0.2f, 0.13f, M->Emissivo(TEXT("#ffe2a8"), 6.f), false);
		Cubo(XL, 1.885f, FZ + 0.24f, 0.17f, 0.03f, 0.17f, Preto, false);
		for (float CX : { -1.f, 1.f })
			for (float CZ : { -1.f, 1.f })
				Cubo(XL + CX * 0.07f, 2.0f, FZ + 0.24f + CZ * 0.07f, 0.015f, 0.2f, 0.015f, Preto, false);
	}

	// Faixa de cima + platibanda, verga da porta, cimalha e capa.
	M->Caixa(0.f, (LOJA_JANELA_TOPO + LOJA_PLATIBANDA) / 2.f, FZ, 2.f * XCanto, LOJA_PLATIBANDA - LOJA_JANELA_TOPO, LOJA_PAREDE, Externa);
	Cubo(0.f, (LOJA_JANELA_TOPO + LOJA_ALTURA) / 2.f, FZ - LOJA_MEIA_PAREDE - 0.005f, 2.f * (XCanto - LOJA_PAREDE), LOJA_ALTURA - LOJA_JANELA_TOPO, 0.01f, Interna, false);
	M->Caixa(0.f, (LOJA_PORTA_ALTURA + LOJA_JANELA_TOPO) / 2.f, FZ, 2.f * P, LOJA_JANELA_TOPO - LOJA_PORTA_ALTURA, LOJA_PAREDE, Externa);
	Cubo(0.f, LOJA_ALTURA + 0.04f, FZ + 0.14f, 2.f * XCanto + 0.1f, 0.08f, 0.08f, Friso);
	Cubo(0.f, LOJA_PLATIBANDA + 0.03f, FZ, 2.f * XCanto + 0.1f, 0.06f, 0.3f, Friso);

	// Batentes de aluminio, soleira de granito e calcada de pedra na entrada (vao x -1,5 a 1,5 livre).
	for (float S : { -1.f, 1.f })
		Cubo(S * (P - 0.02f), LOJA_PORTA_ALTURA / 2.f, FZ, 0.04f, LOJA_PORTA_ALTURA, LOJA_PAREDE, Esquadria, false);
	Cubo(0.f, LOJA_PORTA_ALTURA - 0.02f, FZ, 2.f * P, 0.04f, LOJA_PAREDE, Esquadria, false);
	Cubo(0.f, 0.02f, FZ, 2.f * P, 0.04f, 0.24f, Granito, false);
	Cubo(0.f, 0.015f, FZ + 0.53f, 3.5f, 0.03f, 0.86f, Tinta(TEXT("#d9d4ca"), 0.85f), false);
	// Caixa do motor da porta automatica (por dentro, em cima do vao).
	Cubo(0.f, 2.53f, LOJA_Z1 - LOJA_MEIA_PAREDE - 0.08f, 5.9f, 0.16f, 0.14f, Esquadria, false);

	// Numero da loja em placa esmaltada azul, no pilar direito da porta.
	const float XN = P + LargBatente / 2.f;
	Cubo(XN, 1.62f, FZ + 0.105f, 0.24f, 0.17f, 0.012f, Tinta(TEXT("#fdfcf7"), 0.4f), false);
	Cubo(XN, 1.62f, FZ + 0.11f, 0.21f, 0.14f, 0.012f, Tinta(TEXT("#1d4f91"), 0.35f), false);
	Escrever(TEXT("128"), LojaU(XN, 1.62f, FZ + 0.118f), FRotator::ZeroRotator, 9.f, FColor::White);

	// Adesivos nos vidros: horario e chamadas.
	const FColor Adesivo(255, 255, 255);
	Escrever(TEXT("HORARIO"), LojaU(JanC + JanL / 4.f, 1.13f, FZ + 0.015f), FRotator::ZeroRotator, 6.f, Adesivo);
	Escrever(TEXT("SEG A SAB  8H AS 18H"), LojaU(JanC + JanL / 4.f, 1.04f, FZ + 0.015f), FRotator::ZeroRotator, 4.5f, Adesivo);
	Escrever(TEXT("FLORES FRESCAS"), LojaU(-JanC - JanL / 4.f, 2.44f, FZ + 0.015f), FRotator::ZeroRotator, 8.f, Adesivo);
	Escrever(TEXT("TODOS OS DIAS"), LojaU(-JanC + JanL / 4.f, 2.44f, FZ + 0.015f), FRotator::ZeroRotator, 8.f, Adesivo);
	Escrever(TEXT("BUQUES"), LojaU(JanC - JanL / 4.f, 2.44f, FZ + 0.015f), FRotator::ZeroRotator, 8.f, Adesivo);
	Escrever(TEXT("PRESENTES"), LojaU(JanC + JanL / 4.f, 2.44f, FZ + 0.015f), FRotator::ZeroRotator, 8.f, Adesivo);

	// Condutor de agua da chuva na quina direita.
	M->Tubo(LojaU(XCanto + 0.06f, 0.f, FZ - 0.05f), LojaU(XCanto + 0.06f, LOJA_ALTURA + 0.15f, FZ - 0.05f), 0.045f, Tinta(TEXT("#9a9a96"), 0.5f, 0.3f));
}

// ======================= toldo e letreiro =======================

void ALojaFlor::ToldoELetreiro()
{
	// Toldo listrado rosa e branco inclinado, com babado ondulado na frente, barra e bracos.
	const float Incl = FMath::DegreesToRadians(LOJA_TOLDO_INCL);
	const float Dz = FMath::Cos(Incl) * LOJA_TOLDO_COMPR, Dy = FMath::Sin(Incl) * LOJA_TOLDO_COMPR;
	const float ZParede = LOJA_Z1 + LOJA_MEIA_PAREDE;
	const float ZF = ZParede + Dz, YF = LOJA_TOLDO_Y - Dy;   // borda da frente
	const float Larg = LOJA_TOLDO_FAIXA * LOJA_TOLDO_FAIXAS;
	UMaterialInterface* Rosa = Tinta(TEXT("#e2477e"), 0.9f);
	UMaterialInterface* Branco = Tinta(TEXT("#fff8ee"), 0.9f);
	for (int32 i = 0; i < LOJA_TOLDO_FAIXAS; i++)
	{
		const float X = -Larg / 2.f + LOJA_TOLDO_FAIXA * (i + 0.5f);
		UMaterialInterface* Mat = (i % 2) ? Branco : Rosa;
		CuboGiro(X, LOJA_TOLDO_Y - Dy / 2.f, ZParede + Dz / 2.f, LOJA_TOLDO_FAIXA, 0.025f, LOJA_TOLDO_COMPR, FRotator(-LOJA_TOLDO_INCL, 0.f, 0.f), Mat, true);
		Cubo(X, YF - 0.1f, ZF + 0.012f, LOJA_TOLDO_FAIXA, 0.2f, 0.02f, Mat, false);
		// Onda do babado: cilindro achatado deitado (eixo para a rua).
		Inst(1, Mat, FTransform(FRotator(90.f, 0.f, 0.f), LojaU(X, YF - 0.2f, ZF + 0.012f), FVector(0.22f, LOJA_TOLDO_FAIXA, 0.02f)), false, false);
	}
	UMaterialInterface* Metal = Tinta(TEXT("#f2f2ee"), 0.4f, 0.6f);
	Haste(LojaU(-Larg / 2.f, YF, ZF), LojaU(Larg / 2.f, YF, ZF), 1.6f, Metal);
	for (float X : { -5.6f, -1.9f, 1.9f, 5.6f })
		Haste(LojaU(X, 2.72f, ZParede), LojaU(X, YF + 0.02f, ZF - 0.03f), 1.f, Metal);

	// Letreiro: placa verde-escura com moldura dourada, letras creme, flores nas pontas e luminarias pescoco-de-ganso.
	const float YL = LOJA_LETREIRO_Y, ZL = ZParede + 0.03f;
	UMaterialInterface* Verde = Tinta(TEXT("#1f5e42"), 0.6f);
	UMaterialInterface* Dourado = Tinta(TEXT("#d4a64a"), 0.35f, 0.6f);
	Cubo(0.f, YL, ZL, 6.4f, 0.9f, 0.06f, Verde);
	Cubo(0.f, YL + 0.48f, ZL + 0.02f, 6.56f, 0.07f, 0.06f, Dourado);
	Cubo(0.f, YL - 0.48f, ZL + 0.02f, 6.56f, 0.07f, 0.06f, Dourado);
	for (float S : { -1.f, 1.f }) Cubo(S * 3.25f, YL, ZL + 0.02f, 0.07f, 1.03f, 0.06f, Dourado);
	Cubo(0.f, YL + 0.37f, ZL + 0.032f, 6.1f, 0.012f, 0.005f, Dourado, false);
	Cubo(0.f, YL - 0.37f, ZL + 0.032f, 6.1f, 0.012f, 0.005f, Dourado, false);
	M->Texto(TEXT("FLORICULTURA"), LojaU(0.f, YL + 0.07f, ZL + 0.035f), 0.f, 56.f, FColor(255, 246, 222));
	M->Texto(TEXT("FLORES  -  PLANTAS  -  PRESENTES"), LojaU(0.f, YL - 0.25f, ZL + 0.035f), 0.f, 12.f, FColor(242, 205, 110));
	UMaterialInterface* Petala = Tinta(TEXT("#f48fb1"), 0.6f);
	UMaterialInterface* Miolo = Tinta(TEXT("#ffd54f"), 0.6f);
	UMaterialInterface* Folha = Tinta(TEXT("#6fbf73"), 0.7f);
	// Emblema: gerbera e dois ramos de ruscus reais (malhas do gerador) presos na placa; sem elas, o desenho antigo.
	UStaticMesh* EmblemaFlor = HastesCorte::Cabeca(TEXT("gerbera_rosa"), 0);
	UStaticMesh* EmblemaFolha = HastesCorte::Cabeca(TEXT("ruscus"), 1);
	for (float S : { -1.f, 1.f })
	{
		const FVector C = LojaU(S * 2.75f, YL + 0.02f, ZL + 0.04f);
		if (EmblemaFlor)
		{
			// A placa olha para a rua (+X): o eixo da malha (+Z) vai para +X e o pescoco fica dentro da placa.
			const FVector Frente = FVector::ForwardVector;
			const FQuat QF = FQuat::FindBetweenNormals(FVector::UpVector, Frente) * FQuat(FVector::UpVector, S * 0.6f);
			if (UInstancedStaticMeshComponent* G = M->Grupo(EmblemaFlor, nullptr, TEXT("loja_haste"), false, false, true))
				G->AddInstance(FTransform(QF, C - Frente * (LOJA_EMBLEMA_PESCOCO * LOJA_EMBLEMA_ESCALA - 1.f), FVector(LOJA_EMBLEMA_ESCALA)));
			if (EmblemaFolha)
				for (float L : { -1.f, 1.f })
				{
					const FVector DirFolha = FVector(0.15f, L * 0.55f, -0.82f).GetSafeNormal();
					if (UInstancedStaticMeshComponent* G = M->Grupo(EmblemaFolha, nullptr, TEXT("loja_haste"), false, false, true))
						G->AddInstance(FTransform(FQuat::FindBetweenNormals(FVector::UpVector, DirFolha), C + FVector(1.f, 0.f, -6.f), FVector(LOJA_EMBLEMA_FOLHA)));
				}
			continue;
		}
		for (int32 k = 0; k < 5; k++)
		{
			// Petala alongada na direcao do raio: roll leva o eixo Z (comprido) para o angulo A no plano da placa.
			const float A = 90.f + 72.f * k;
			const FVector Off(0.f, FMath::Cos(FMath::DegreesToRadians(A)) * 9.f, FMath::Sin(FMath::DegreesToRadians(A)) * 9.f);
			Inst(2, Petala, FTransform(FRotator(0.f, 0.f, 90.f - A), C + Off, FVector(0.02f, 0.08f, 0.13f)), false, false);
		}
		Inst(2, Miolo, FTransform(FRotator::ZeroRotator, C + FVector(1.f, 0.f, 0.f), FVector(0.025f, 0.08f, 0.08f)), false, false);
		for (float L : { -1.f, 1.f })
			Inst(2, Folha, FTransform(FRotator(0.f, 0.f, L * 55.f), C + FVector(0.5f, L * 11.f, -22.f), FVector(0.02f, 0.05f, 0.14f)), false, false);
	}
	UMaterialInterface* Luminaria = Tinta(TEXT("#1f5e42"), 0.4f, 0.4f);
	UMaterialInterface* Lampada = M->Emissivo(TEXT("#fff0c8"), 8.f);
	for (float X : { -2.2f, 0.f, 2.2f })
	{
		Haste(LojaU(X, LOJA_PLATIBANDA + 0.03f, ZParede - 0.05f), LojaU(X, LOJA_PLATIBANDA + 0.25f, ZParede - 0.05f), 1.2f, Luminaria);
		Haste(LojaU(X, LOJA_PLATIBANDA + 0.25f, ZParede - 0.05f), LojaU(X, LOJA_PLATIBANDA + 0.25f, ZParede + 0.33f), 1.2f, Luminaria);
		const FVector Boca = FVector(-0.5f, 0.f, -1.f).GetSafeNormal();   // aponta para baixo e para a placa
		Inst(3, Luminaria, FTransform(FRotationMatrix::MakeFromZ(-Boca).Rotator(), LojaU(X, LOJA_PLATIBANDA + 0.19f, ZParede + 0.38f), FVector(0.2f, 0.2f, 0.14f)), false, false);
		Inst(2, Lampada, FTransform(FRotator::ZeroRotator, LojaU(X, LOJA_PLATIBANDA + 0.13f, ZParede + 0.36f), FVector(0.07f)), false, false);
	}
}

// ======================= calcada da frente =======================

void ALojaFlor::Calcada()
{
	// Tudo fica fora do caminho dos clientes (eles cruzam a calcada perto de z 16,5 a 18,6) e da porta (x -1,5 a 1,5).
	UMaterialInterface* Madeira = Tinta(TEXT("#b9875a"), 0.8f);
	UMaterialInterface* MadeiraTopo = M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#e8c9a0")));
	UMaterialInterface* Ferro = Tinta(TEXT("#2b2b2b"), 0.5f, 0.5f);

	// Direita da porta: degraus de madeira com baldes de flores.
	M->Caixa(2.55f, 0.1f, 15.45f, 1.1f, 0.2f, 0.3f, Madeira, TEXT("Flores do dia"));
	M->Caixa(2.55f, 0.225f, 15.15f, 1.1f, 0.45f, 0.3f, Madeira, TEXT("Flores do dia"));
	Cubo(2.55f, 0.205f, 15.45f, 1.12f, 0.012f, 0.31f, MadeiraTopo, false);
	Cubo(2.55f, 0.455f, 15.15f, 1.12f, 0.012f, 0.31f, MadeiraTopo, false);
	// Baldes de zinco virados para a rua (+X), com etiqueta de preco por haste.
	BaldeComFlores(LojaU(2.27f, 0.46f, 15.15f), LojaRosa, TEXT("#c8102e"), 301, 0.95f, 0.f, 0, 0.f, 8.f);
	BaldeComFlores(LojaU(2.83f, 0.46f, 15.15f), LojaGirassol, TEXT("#ffc107"), 302, 0.95f, 0.f, 0, 0.f, 12.f);
	BaldeComFlores(LojaU(2.27f, 0.21f, 15.47f), LojaGerbera, TEXT("#ff6f00"), 303, 0.95f, 0.f, 0, 0.f, 7.f);
	BaldeComFlores(LojaU(2.83f, 0.21f, 15.47f), LojaLavanda, TEXT("#9a7fd1"), 304, 0.85f, 0.f, 0, 0.f, 9.f);

	// Banco de ripas com pes de ferro, virado para a rua, e uma espada-de-sao-jorge grande do lado.
	for (float Z : { 15.25f, 15.4f, 15.55f }) M->Caixa(4.4f, 0.45f, Z, 1.6f, 0.04f, 0.12f, Madeira, TEXT("Banco"));
	for (float Y : { 0.65f, 0.8f }) CuboGiro(4.4f, Y, 15.15f - (Y - 0.65f) * 0.12f, 1.6f, 0.1f, 0.03f, FRotator(8.f, 0.f, 0.f), Madeira);
	for (float X : { 3.7f, 5.1f })
	{
		Cubo(X, 0.215f, 15.4f, 0.05f, 0.43f, 0.4f, Ferro);
		CuboGiro(X, 0.7f, 15.14f, 0.05f, 0.55f, 0.05f, FRotator(8.f, 0.f, 0.f), Ferro);
	}
	M->Enfeitar(TEXT("espada_sao_jorge"), LojaU(5.75f, 0.02f, 15.35f), 20.f, 1.5f, 11);

	// Esquerda: cavalete de giz, carrinho de flores e baldes no chao com um regador.
	const FRotator GF(12.f, 0.f, 0.f), GT(-12.f, 0.f, 0.f);
	UMaterialInterface* Lousa = Tinta(TEXT("#28332e"), 0.9f);
	const FVector CentroLousa = LojaU(-2.15f, 0.48f, 15.5f);
	Inst(0, Madeira, FTransform(GF, CentroLousa, LojaUT(0.6f, 0.9f, 0.03f)), true, true);
	Inst(0, Lousa, FTransform(GF, CentroLousa + GF.RotateVector(FVector(1.6f, 0.f, 0.f)), LojaUT(0.52f, 0.78f, 0.005f)), false, false);
	Inst(0, Madeira, FTransform(GT, LojaU(-2.15f, 0.48f, 15.3f), LojaUT(0.6f, 0.9f, 0.03f)), true, true);
	const FVector Normal = GF.RotateVector(FVector::ForwardVector), Cima = GF.RotateVector(FVector::UpVector);
	const FColor Giz(244, 240, 226);
	const TCHAR* Linhas[] = { TEXT("HOJE"), TEXT("BUQUES"), TEXT("A PARTIR DE"), TEXT("R$ 25") };
	const float Tamanhos[] = { 6.f, 8.f, 4.5f, 10.f };
	for (int32 i = 0; i < 4; i++)
		Escrever(Linhas[i], CentroLousa + Normal * 2.2f + Cima * (25.f - i * 15.f), GF, Tamanhos[i], i == 3 ? FColor(255, 214, 102) : Giz);

	UMaterialInterface* VerdeCarro = Tinta(TEXT("#2e6b4f"), 0.6f);
	M->Caixa(-3.4f, 0.62f, 15.45f, 1.3f, 0.36f, 0.56f, VerdeCarro, TEXT("Carrinho de flores"));
	Cubo(-3.4f, 0.805f, 15.45f, 1.34f, 0.012f, 0.6f, MadeiraTopo, false);
	M->Caixa(-3.4f, 0.87f, 15.3f, 1.2f, 0.12f, 0.25f, Madeira, TEXT("Carrinho de flores"));
	for (float S : { -1.f, 1.f })
	{
		Inst(1, Tinta(TEXT("#3a2a1e"), 0.7f), FTransform(FRotator(0.f, 0.f, 90.f), LojaU(-3.4f + S * 0.72f, 0.33f, 15.45f), FVector(0.66f, 0.66f, 0.05f)), false, true);
		Inst(1, Tinta(TEXT("#d4a64a"), 0.4f, 0.6f), FTransform(FRotator(0.f, 0.f, 90.f), LojaU(-3.4f + S * 0.75f, 0.33f, 15.45f), FVector(0.1f, 0.1f, 0.04f)), false, false);
	}
	Cubo(-3.4f, 0.62f, 15.735f, 0.6f, 0.16f, 0.012f, Tinta(TEXT("#fdf6e3"), 0.8f), false);
	Escrever(TEXT("FLORES DO DIA"), LojaU(-3.4f, 0.62f, 15.745f), FRotator::ZeroRotator, 5.f, FColor(31, 94, 66));
	// Carrinho: baldinhos esmaltados (creme com borda verde, da marca) na prateleira de cima e na de baixo.
	BaldeComFlores(LojaU(-3.85f, 0.93f, 15.3f), LojaTulipa, TEXT("#ff5a5f"), 311, 0.72f, 0.f, 2, 0.f, 14.f);
	BaldeComFlores(LojaU(-3.4f, 0.93f, 15.3f), LojaMosquitinho, TEXT("#ffffff"), 312, 0.72f, 0.f, 2, 0.f, 10.f);
	BaldeComFlores(LojaU(-2.95f, 0.93f, 15.3f), LojaRosa, TEXT("#f78fb3"), 313, 0.72f, 0.f, 2, 0.f, 8.f);
	BaldeComFlores(LojaU(-3.65f, 0.81f, 15.58f), LojaGerbera, TEXT("#ffe14d"), 314, 0.72f, 0.f, 2, 0.f, 7.f);
	BaldeComFlores(LojaU(-3.15f, 0.81f, 15.58f), LojaRosa, TEXT("#fff4e6"), 315, 0.72f, 0.f, 2, 0.f, 8.f);
	// No chao: baldes altos de zinco para as hastes compridas.
	BaldeComFlores(LojaU(-4.75f, 0.02f, 15.3f), LojaGirassol, TEXT("#ffc107"), 316, 1.1f, 0.f, 0, 0.f, 12.f);
	BaldeComFlores(LojaU(-5.15f, 0.02f, 15.3f), LojaLirio, TEXT("#fffaf0"), 317, 1.1f, 0.f, 0, 0.f, 15.f);
	Regador(LojaU(-5.55f, 0.02f, 15.4f), -60.f, Tinta(TEXT("#5aa469"), 0.5f));
}

// ======================= vitrines (vasos do jogo) =======================

void ALojaFlor::Vitrines()
{
	// Tres vitrines em degraus: atras do vidro da frente (virada para dentro), no fundo e na parede esquerda.
	// A ordem das vitrines, dos degraus e dos vasos e a mesma de antes (o save guarda o numero do lugar).
	struct FLojaVitrine { float X, Z, FX, FZ; const TCHAR* Titulo; };
	const FLojaVitrine Vits[] = {
		{ -3.4f, 13.0f, 0.f, -1.f, TEXT("NOVIDADES") },
		{ -3.4f, 4.6f, 0.f, 1.f, TEXT("FLORES EM VASO") },
		{ -5.35f, 8.9f, 1.f, 0.f, nullptr },   // em cima dela fica o quadro de precos
	};
	UMaterialInterface* Degraus[] = { Tinta(TEXT("#cdeedb"), 0.8f), Tinta(TEXT("#fbeaa6"), 0.8f), Tinta(TEXT("#f8cddc"), 0.8f) };
	UMaterialInterface* Madeira = M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#e8c9a0")));
	UMaterialInterface* Filete = Tinta(TEXT("#c99a6b"), 0.7f);
	UMaterialInterface* Lateral = Tinta(TEXT("#fbf8f2"), 0.8f);
	UMaterialInterface* Etiqueta = Tinta(TEXT("#fffdf5"), 0.8f);
	UMaterialInterface* Placa = Tinta(TEXT("#efdcbc"), 0.8f);
	UMaterialInterface* Corda = Tinta(TEXT("#e9dcc3"), 0.95f);
	// Por degrau, como na floricultura: as altas e largas no de cima (atras dele nao ha espelho de degrau), as baixas na
	// frente. Cada lugar ainda ganha a escala que cabe sem as folhas entrarem no degrau de tras (EncaixePlanta).
	const TCHAR* TiposDegrau[LOJA_DEGRAUS][LOJA_VASOS_DEGRAU] = {
		{ TEXT("violeta"), TEXT("suculenta"), TEXT("kalanchoe"), TEXT("begonia") },
		{ TEXT("kalanchoe"), TEXT("crisantemo"), TEXT("begonia"), TEXT("violeta") },
		{ TEXT("orquidea"), TEXT("anturio"), TEXT("samambaia_media"), TEXT("crisantemo") },
	};
	const FString DicaVitrine = TEXT("Vitrine de plantas");
	FRandomStream R(7);
	int32 NumVit = 0;
	for (const FLojaVitrine& V : Vits)
	{
		// L: direcao ao longo da vitrine (onde os vasos se enfileiram); F: para onde ela olha.
		const float LX = FMath::Abs(V.FZ), LZ = FMath::Abs(V.FX);
		auto Pt = [&V, LX, LZ](float Lat, float Prof) { return FVector2f(V.X + LX * Lat + V.FX * Prof, V.Z + LZ * Lat + V.FZ * Prof); };
		auto Medida = [LX, LZ](float AoLongo, float Fundo) { return FVector2f(LX * AoLongo + LZ * Fundo, LZ * AoLongo + LX * Fundo); };
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(V.FX, V.FZ));
		const int32 Mod = M->NovoModulo(FString::Printf(TEXT("Vitrine %d"), ++NumVit), LojaU(V.X, 0.7f, V.Z),
			LojaUT(LX * 1.4f + LZ * 0.7f, 0.9f, LZ * 1.4f + LX * 0.7f), true);
		VitCentro.Add(LojaU(V.X, 0.7f, V.Z));
		VitFrente.Add(LojaDirXZ(V.FX, V.FZ));
		for (int32 d = 0; d < LOJA_DEGRAUS; d++)
		{
			const float Alt = LOJA_DEGRAU_ALT0 + d * LOJA_DEGRAU_PASSO;
			const float Prof = LOJA_DEGRAU_PASSO * (1 - d);
			const FVector2f C = Pt(0.f, Prof);
			const FVector2f S = Medida(LOJA_VITRINE_LARG, LOJA_DEGRAU_FUNDO);
			M->Caixa(C.X, Alt / 2.f, C.Y, S.X, Alt, S.Y, Degraus[d], DicaVitrine);
			const FVector2f ST = Medida(LOJA_VITRINE_LARG + 0.02f, LOJA_DEGRAU_FUNDO + 0.02f);
			Cubo(C.X, Alt + 0.005f, C.Y, ST.X, 0.03f, ST.Y, Madeira, false);
			// Filete de madeira na frente do degrau e as etiquetas de preco de cada vaso.
			const FVector2f CF = Pt(0.f, Prof + LOJA_DEGRAU_FUNDO / 2.f + 0.006f);
			const FVector2f SF = Medida(LOJA_VITRINE_LARG, 0.012f);
			Cubo(CF.X, Alt - 0.035f, CF.Y, SF.X, 0.07f, SF.Y, Filete, false);
			// Laterais em degrau (brancas) nas duas pontas.
			for (float Ponta : { -1.f, 1.f })
			{
				const FVector2f CL = Pt(Ponta * (LOJA_VITRINE_LARG / 2.f + 0.02f), Prof);
				const FVector2f SL = Medida(0.04f, LOJA_DEGRAU_FUNDO);
				M->Caixa(CL.X, (Alt + 0.06f) / 2.f, CL.Y, SL.X, Alt + 0.06f, SL.Y, Lateral, DicaVitrine);
			}
			// Encaixe: tampo do degrau (apoio), laterais e os espelhos dos degraus de tras (obstaculos).
			const FEncaixeRecipiente Apoio = LojaEncaixe(C.X, C.Y, S.X / 2.f, S.Y / 2.f, 0.01f, Alt + 0.02f, true);
			TArray<FEncaixeRecipiente> Obstaculos;
			const FVector2f ML = Medida(LOJA_VITRINE_LARG / 2.f, LOJA_VITRINE_LONGE);
			Obstaculos.Add(LojaEncaixe(C.X, C.Y, ML.X, ML.Y, 0.04f, Alt + 0.06f, false));
			for (int32 dd = d + 1; dd < LOJA_DEGRAUS; dd++)
			{
				// Face da frente do degrau dd; a caixa fica toda na frente dela (o espelho e a parede de tras).
				const FVector2f CE = Pt(0.f, LOJA_DEGRAU_PASSO * (1 - dd) + LOJA_DEGRAU_FUNDO / 2.f + LOJA_VITRINE_LONGE);
				const FVector2f ME = Medida(LOJA_VITRINE_LONGE, LOJA_VITRINE_LONGE);
				Obstaculos.Add(LojaEncaixe(CE.X, CE.Y, ME.X, ME.Y, LOJA_DEGRAU_FUNDO, LOJA_DEGRAU_ALT0 + dd * LOJA_DEGRAU_PASSO + 0.02f, false));
			}
			for (int32 i = 0; i < LOJA_VASOS_DEGRAU; i++)
			{
				const float Lat = LOJA_VASO_INI + i * LOJA_VASO_PASSO;
				const FVector2f P = Pt(Lat, Prof);
				const FString Especie = TiposDegrau[d][(i + NumVit) % LOJA_VASOS_DEGRAU];
				float Giro = R.FRandRange(0.f, 360.f);
				// Escala do lugar: a que cabe (as duas variantes da malha), nunca menor que LOJA_VITRINE_ESCALA_MIN.
				float Escala = 1.f;
				for (const TCHAR* Variante : { TEXT("_a"), TEXT("_b") })
				{
					if (!M->MalhaPlanta(Especie + Variante)) continue;
					FEncaixeResultado Fit;
					EncaixePlanta::Ajustar(Apoio, Especie + Variante, LojaNoEncaixe(Apoio, P.X, P.Y), Giro, 1.f, LOJA_VITRINE_ESCALA_MIN, Fit, &Obstaculos);
					if (Fit.Escala * Fit.Achatar < Escala)
					{
						Escala = Fit.Escala * Fit.Achatar;
						Giro = static_cast<float>(Fit.Xf.Rotator().Yaw);
					}
				}
				M->Plantar(Especie, LojaU(P.X, Alt + 0.02f, P.Y), Giro, Escala, Mod);
				const FVector2f PosEtiqueta = Pt(Lat, Prof + LOJA_DEGRAU_FUNDO / 2.f + 0.014f);
				const FVector2f SE = Medida(0.07f, 0.004f);
				Cubo(PosEtiqueta.X, Alt - 0.035f, PosEtiqueta.Y, SE.X, 0.045f, SE.Y, Etiqueta, false);
			}
		}
		// Placa com o nome da vitrine: na parede do fundo ou pendurada no teto (a da frente, na beira do degrau).
		if (!V.Titulo) continue;
		const bool bParede = V.FZ > 0.5f || V.FX > 0.5f;
		FVector2f PP;
		float YP = 2.1f;
		if (bParede)
		{
			const float Recuo = V.FZ > 0.5f ? (V.Z - LOJA_Z0 - LOJA_MEIA_PAREDE - 0.035f) : (V.X - LOJA_X0 - LOJA_MEIA_PAREDE - 0.035f);
			PP = Pt(0.f, -Recuo);
		}
		else
		{
			PP = Pt(0.f, 0.25f);
			YP = 2.35f;
			for (float Ponta : { -0.6f, 0.6f })
			{
				const FVector2f PC = Pt(Ponta, 0.25f);
				Haste(LojaU(PC.X, LOJA_ALTURA - 0.005f, PC.Y), LojaU(PC.X, YP + 0.16f, PC.Y), 0.3f, Corda);
			}
		}
		const FVector2f SP = Medida(1.5f, 0.03f);
		Cubo(PP.X, YP, PP.Y, SP.X, 0.32f, SP.Y, Placa, false);
		const FVector2f SM = Medida(1.56f, 0.025f);
		Cubo(PP.X, YP + 0.17f, PP.Y, SM.X, 0.03f, SM.Y, Filete, false);
		Cubo(PP.X, YP - 0.17f, PP.Y, SM.X, 0.03f, SM.Y, Filete, false);
		const FVector Txt = LojaU(PP.X, YP, PP.Y) + LojaDirXZ(V.FX, V.FZ) * 1.8f;
		Escrever(V.Titulo, Txt, FRotator(0.f, Yaw, 0.f), 9.f, FColor(31, 94, 66));
	}
}

// ======================= balcao do caixa =======================

void ALojaFlor::BalcaoDoCaixa()
{
	// O balcao inteiro (movel, PDV com tela, embalagens, placas CAIXA, pendentes e tapetes) e o ACaixaLoja (Caixa.cpp,
	// agente CAIXA), com a dica "Caixa" (tag de acao) e a colisao. As gavetas que abrem continuam em GavetasDoBalcao.
	FActorSpawnParameters Params;
	Params.Owner = this;
	CaixaAtor = GetWorld()->SpawnActor<ACaixaLoja>(ACaixaLoja::StaticClass(), FTransform::Identity, Params);
	if (CaixaAtor) CaixaAtor->Montar(M, this);

	// O vao entre o balcao e a parede (x 5,2..5,9) e da lixeira de compostagem com pedal e tampa que abre (ALixeira,
	// Lixeira.cpp, agente DESCARTE): nao ponha nada aqui.
}

// ======================= bancada de montagem de buques (objetos) =======================

// >>> BANCADA_GEO (trecho compilado tambem fora da engine pelo teste de render: so usa FBuqueGeo, HastesCorte e o kit de cores)
namespace
{
	// ---------- bancada de montagem de buques (metros Unity, como o resto da loja) ----------
	constexpr float LOJA_ROLO_Y = 1.74f, LOJA_ROLO_PAREDE = 0.13f;          // eixo dos rolos de papel: altura e distancia da parede
	constexpr float LOJA_ROLO_X0 = 2.39f, LOJA_ROLO_X1 = 3.79f;             // ponta a ponta do eixo dos rolos
	constexpr float LOJA_FITAS_X0 = 3.86f, LOJA_FITAS_X1 = 4.68f;           // painel do porta-fitas
	constexpr float LOJA_FITAS_Y0 = 1.16f, LOJA_FITAS_Y1 = 1.98f;
	constexpr float LOJA_FITAS_LINHAS[] = { 1.86f, 1.58f };                 // alturas das duas varetas de carreteis
	constexpr int32 LOJA_CARRETEIS = 12;                                     // por vareta
	constexpr float LOJA_CARRETEL_PASSO = 0.064f, LOJA_CARRETEL_DISCO = 4.2f, LOJA_CARRETEL_LARG = 3.2f;   // m, cm, cm
	constexpr float LOJA_GANCHOS_Y = 1.40f;                                  // ganchos das ferramentas embaixo das fitas
	constexpr float LOJA_PENDENTE_Y = 2.12f, LOJA_PENDENTE_RAIO = 15.f;      // topo da cupula (m) e raio da boca (cm)
	const float LOJA_PENDENTES_X[] = { 2.75f, 3.95f };
	constexpr float LOJA_PENDENTE_Z = 4.62f;
	constexpr float LOJA_PRATELEIRA_Y = 1.98f;                               // prateleirinha de parede da esquerda
	// Spots quentes (2700 K) das pendentes sobre o tampo.
	constexpr float LOJA_PENDENTE_CD = 45.f, LOJA_PENDENTE_ALCANCE = 300.f;
	constexpr float LOJA_PENDENTE_LUZ = 0.125f;                              // m abaixo do topo da cupula (abaixo da lampada)
	constexpr float LOJA_PENDENTE_CONE_IN = 24.f, LOJA_PENDENTE_CONE_OUT = 52.f;
	const FLinearColor LOJA_PENDENTE_COR(1.f, 0.8f, 0.58f);
	const TCHAR* LOJA_CORES_FITA[] = { TEXT("#e2477e"), TEXT("#c4161c"), TEXT("#fbf8f1"), TEXT("#d4a64a"), TEXT("#b39ddb"), TEXT("#3f8f5a"),
		TEXT("#8ec5e8"), TEXT("#ffd23f"), TEXT("#f6b8c8"), TEXT("#b8925f"), TEXT("#7a1f3d"), TEXT("#f4a582") };

	/** Item do catalogo pelo Id (o primeiro se nao achar: nunca acontece com os Ids fixos daqui). */
	const FItemBuque& LojaItem(const TCHAR* Id)
	{
		return CatalogoBuque()[FMath::Max(0, IndiceItemBuque(Id))];
	}

	/** Maco de hastes reais (HastesCorte) num balde/vaso: as instancias entram na geometria da bancada. */
	void LojaMacoGeo(FBuqueGeo& G, const TCHAR* Id, const FVector& Fundo, float AlturaMax, float Raio, int32 N, int32 Semente, float Abertura)
	{
		TArray<HastesCorte::FHastePosta> Postas;
		if (!HastesCorte::Leque(Id, Fundo, AlturaMax, Raio, N, Semente, Abertura, 0.15f, Postas)) return;
		for (const HastesCorte::FHastePosta& Pp : Postas) G.Instancia(Pp.Malha, Pp.Xf);
	}

	/**
	 * Buque pronto deitado: frente (laco) para cima, flores para Dir. Procura a inclinacao em que o pe do buque e a
	 * borda do papel encostam juntos na mesa (como um buque de verdade deitado) e assenta em Ponto (cm).
	 */
	void LojaBuqueDeitado(FBuqueGeo& G, const FBuqueGeo& Bq, const FVector& Ponto, float Yaw)
	{
		const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
		const FVector Cima = FVector::UpVector;
		FQuat Melhor = FQuat::Identity;
		float MelhorErro = 1.e9f;
		for (int32 Grau = 0; Grau <= 22; Grau++)
		{
			const float Ang = FMath::DegreesToRadians(static_cast<float>(Grau));
			const FVector Eixo = Dir * FMath::Cos(Ang) + Cima * FMath::Sin(Ang);
			const FVector Baixo = -(Cima - Eixo * FVector::DotProduct(Cima, Eixo)).GetSafeNormal();
			const FQuat Q = GeoGiro(Baixo, FVector::CrossProduct(Eixo, Baixo));
			const FVector CimaLocal = Q.Inverse().RotateVector(Cima);
			const float Pe = Bq.MinimoNaDirecao(CimaLocal, 4.f, -1.e6f, -6.f);
			const float Copa = Bq.MinimoNaDirecao(CimaLocal, 4.f, 12.f, 1.e6f);
			const float Erro = FMath::Abs(Pe - Copa);
			if (Erro < MelhorErro)
			{
				MelhorErro = Erro;
				Melhor = Q;
			}
		}
		const float Fundo = Bq.MinimoNaDirecao(Melhor.Inverse().RotateVector(Cima));
		G.Juntar(Bq, FTransform(Melhor, Ponto + Cima * (0.15f - Fundo)));
	}

	/** Buque de enfeite completo (hastes em cupula, papel e laco) no espaco do amarrio. */
	void LojaBuqueEnfeite(FBuqueGeo& Bq, AMundoFlor* Mundo, const TArray<FString>& Flores, const TArray<FString>& Folhagens, int32 NFlores,
		const TCHAR* Papel, const TCHAR* Fita, int32 Semente)
	{
		TArray<FHasteBuque> Hastes;
		BuqueHastesEnfeite(Hastes, Flores, Folhagens, NFlores, Semente);
		BuqueMontarGeo(Bq, Mundo, Hastes, IndiceItemBuque(Papel), IndiceItemBuque(Fita), Semente);
	}

	/**
	 * Objetos da bancada de montagem de buques numa geometria so (uma malha procedural, uma secao por material):
	 * suporte de parede com tres rolos de papel, porta-fitas com carreteis e ferramentas penduradas, prateleirinha com
	 * vasinhos, luminarias pendentes, baldes de zinco com flores de corte, ferramentas e papeis no tampo, buques prontos
	 * e a prateleira de baixo arrumada. A estrutura da mesa (tampo com a dica, pes, gavetas) fica em FundoDaLoja.
	 */
	void LojaBancadaGeo(FBuqueGeo& G, AMundoFlor* Mundo)
	{
		const float MZ = LOJA_MESA_Z, MH = LOJA_MESA_ALT;
		const float ZW = LOJA_Z0 + LOJA_MEIA_PAREDE;                         // face da parede do fundo
		// Objetos de parede: X local para dentro da loja, Y para cima, Z ao longo da parede.
		const FQuat NaParede = GeoGiro(FVector(1.f, 0.f, 0.f), FVector(0.f, 0.f, 1.f));
		// Pendurado: X local para baixo, Y ao longo da parede, Z para dentro da loja.
		const FQuat Pendurado = GeoGiro(FVector(0.f, 0.f, -1.f), FVector(0.f, 1.f, 0.f));
		// Rolo encaixado num pino: eixo (Z local) saindo da parede.
		const FQuat NoPino = GeoGiro(FVector(0.f, 1.f, 0.f), FVector(0.f, 0.f, 1.f));
		auto NoTampo = [](float X, float Z, float Yaw) { return FTransform(FRotator(0.f, Yaw, 0.f), LojaU(X, LOJA_MESA_ALT, Z)); };

		UMaterialInterface* Ferro = Mundo->Cor(TEXT("#2d2f31"), 0.45f, 0.6f);
		UMaterialInterface* Inox = Mundo->Cor(TEXT("#d3d8db"), 0.22f, 0.95f);
		UMaterialInterface* Zinco = Mundo->Cor(TEXT("#a9b2b5"), 0.42f, 0.75f);
		UMaterialInterface* Latao = Mundo->Cor(TEXT("#b08d57"), 0.35f, 0.8f);
		UMaterialInterface* AguaBalde = Mundo->Filme(LOJA_AGUA_BALDE, LOJA_AGUA_OPACIDADE);
		UMaterialInterface* Vidro = Mundo->Filme(TEXT("#e4f3f8"), 0.18f);
		UMaterialInterface* AguaVaso = Mundo->Filme(TEXT("#cfe8ef"), 0.28f);
		UMaterialInterface* MadeiraClara = Mundo->Cor(TEXT("#dcbf98"), 0.7f);
		UMaterialInterface* MadeiraMedia = Mundo->Cor(TEXT("#a8754a"), 0.65f);
		UMaterialInterface* Papelao = Mundo->Cor(TEXT("#a8835a"), 0.95f);
		UMaterialInterface* PlasticoClaro = Mundo->Filme(TEXT("#eef4f6"), 0.3f);   // discos transparentes dos carreteis
		UMaterialInterface* VerdeTalo = Mundo->Cor(TEXT("#5d8a3c"), 0.7f);
		UMaterialInterface* VerdeFolha = Mundo->Cor(TEXT("#3f7a34"), 0.6f);

		// ---- Suporte de parede com tres rolos (kraft, coreano rosa, seda branca); a folha sai por cima e cai ----
		struct FLojaRolo { const TCHAR* Papel; float X; float Largura; float Raio; float Caimento; };
		const FLojaRolo Rolos[] = {
			{ TEXT("papel_kraft"), 2.73f, 55.f, 7.5f, 27.f },
			{ TEXT("papel_coreano_rosa"), 3.235f, 36.f, 5.6f, 19.f },
			{ TEXT("papel_seda_branco"), 3.585f, 30.f, 5.f, 14.f },
		};
		for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Rolos)); i++)
		{
			const FLojaRolo& Ro = Rolos[i];
			const FItemBuque& Pp = LojaItem(Ro.Papel);
			ObjRoloPapel(G, BuqueMatPapel(Mundo, Pp), BuqueMatPapel(Mundo, Pp, 0.8f), Papelao, Inox, FTransform(NaParede, LojaU(Ro.X, LOJA_ROLO_Y, ZW + LOJA_ROLO_PAREDE)),
				Ro.Largura, Ro.Raio, Ro.Caimento, 900 + i);
		}
		G.Tubo(Ferro, { LojaU(LOJA_ROLO_X0, LOJA_ROLO_Y, ZW + LOJA_ROLO_PAREDE), LojaU(LOJA_ROLO_X1, LOJA_ROLO_Y, ZW + LOJA_ROLO_PAREDE) }, 0.8f, 0.8f, 10);
		for (float X : { LOJA_ROLO_X0, 3.03f, LOJA_ROLO_X1 })
		{
			// Mao-francesa de chapa: placa na parede e braco ate o eixo.
			G.Caixa(Ferro, LojaU(X, LOJA_ROLO_Y - 0.02f, ZW + (LOJA_ROLO_PAREDE + 0.02f) * 0.5f), FVector((LOJA_ROLO_PAREDE + 0.02f) * 50.f, 0.35f, 2.2f));
			G.Caixa(Ferro, LojaU(X, LOJA_ROLO_Y - 0.03f, ZW + 0.004f), FVector(0.4f, 1.6f, 6.f));
			G.Caixa(Inox, LojaU(X, LOJA_ROLO_Y, ZW + LOJA_ROLO_PAREDE), FVector(1.1f, 0.5f, 1.1f));
		}

		// ---- Porta-fitas: painel de madeira com duas varetas de carreteis e ganchos de ferramentas embaixo ----
		const float FitasMeio = (LOJA_FITAS_X0 + LOJA_FITAS_X1) * 0.5f;
		const float FitasLarg = LOJA_FITAS_X1 - LOJA_FITAS_X0, FitasAlt = LOJA_FITAS_Y1 - LOJA_FITAS_Y0;
		G.Caixa(MadeiraClara, LojaU(FitasMeio, (LOJA_FITAS_Y0 + LOJA_FITAS_Y1) * 0.5f, ZW + 0.009f), FVector(0.9f, FitasLarg * 50.f, FitasAlt * 50.f));
		for (float Y : { LOJA_FITAS_Y0 + 0.012f, LOJA_FITAS_Y1 - 0.012f })
			G.Caixa(MadeiraMedia, LojaU(FitasMeio, Y, ZW + 0.02f), FVector(0.5f, FitasLarg * 50.f + 0.6f, 1.2f));
		for (int32 Linha = 0; Linha < 2; Linha++)
		{
			const float Y = LOJA_FITAS_LINHAS[Linha];
			const float ZE = ZW + 0.073f;    // eixo dos carreteis (7,3 cm da parede)
			G.Tubo(MadeiraMedia, { LojaU(LOJA_FITAS_X0 + 0.012f, Y, ZE), LojaU(LOJA_FITAS_X1 - 0.012f, Y, ZE) }, 0.55f, 0.55f, 8);
			for (float X : { LOJA_FITAS_X0 + 0.015f, LOJA_FITAS_X1 - 0.015f })
				G.Caixa(MadeiraMedia, LojaU(X, Y, ZW + 0.052f), FVector(3.4f, 0.9f, 1.8f));
			for (int32 i = 0; i < LOJA_CARRETEIS; i++)
			{
				const int32 n = Linha * LOJA_CARRETEIS + i;
				FRandomStream Rf(700 + n);
				const float RaioFita = Rf.FRandRange(2.9f, 3.95f);
				const float Ponta = Linha == 0 ? Rf.FRandRange(7.f, 11.f) : Rf.FRandRange(12.f, 22.f);
				UMaterialInterface* Fita = Mundo->Cor(LOJA_CORES_FITA[(n * 5 + Linha) % static_cast<int32>(UE_ARRAY_COUNT(LOJA_CORES_FITA))], n % 12 == 9 ? 1.f : 0.3f);
				const FVector Eixo = LojaU(LOJA_FITAS_X0 + 0.06f + i * LOJA_CARRETEL_PASSO, Y, ZE);
				ObjCarretel(G, PlasticoClaro, Fita, FTransform(NaParede, Eixo), LOJA_CARRETEL_DISCO, LOJA_CARRETEL_LARG, RaioFita, Ponta, 700 + n);
			}
		}
		// Ganchos e o que fica pendurado: tesoura de florista, tesoura de fita, tesoura de poda, fita floral e barbante.
		const float Ganchos[] = { 3.95f, 4.12f, 4.31f, 4.49f, 4.615f };
		for (float X : Ganchos)
			G.Tubo(Ferro, { LojaU(X, LOJA_GANCHOS_Y, ZW + 0.018f), LojaU(X, LOJA_GANCHOS_Y, ZW + 0.05f), LojaU(X, LOJA_GANCHOS_Y + 0.013f, ZW + 0.056f) }, 0.22f, 0.22f, 6);
		UMaterialInterface* CaboVerde = Mundo->Cor(TEXT("#3f8f5a"), 0.4f);
		UMaterialInterface* CaboPreto = Mundo->Cor(TEXT("#1e1e1e"), 0.4f);
		UMaterialInterface* CaboVermelho = Mundo->Cor(TEXT("#c62828"), 0.5f);
		// Pino na origem e argola de cima no gancho (a argola fica 5-6 cm atras do pino, um pouco de lado).
		ObjTesoura(G, Inox, CaboVerde, FTransform(Pendurado, LojaU(Ganchos[0] + 0.024f, LOJA_GANCHOS_Y - 0.071f, ZW + 0.02f)), 0.f, true);
		ObjTesoura(G, Inox, CaboPreto, FTransform(Pendurado, LojaU(Ganchos[1] + 0.019f, LOJA_GANCHOS_Y - 0.066f, ZW + 0.02f)), 0.f, false);
		ObjAlicatePoda(G, Inox, CaboVermelho, Inox, FTransform(Pendurado, LojaU(Ganchos[2], LOJA_GANCHOS_Y - 0.155f, ZW + 0.015f)), 0.f);
		G.Tubo(Mundo->Cor(TEXT("#2b2b2b"), 0.8f), { LojaU(Ganchos[2], LOJA_GANCHOS_Y + 0.006f, ZW + 0.045f), LojaU(Ganchos[2] - 0.01f, LOJA_GANCHOS_Y - 0.01f, ZW + 0.03f),
			LojaU(Ganchos[2], LOJA_GANCHOS_Y - 0.02f, ZW + 0.025f), LojaU(Ganchos[2] + 0.01f, LOJA_GANCHOS_Y - 0.01f, ZW + 0.03f), LojaU(Ganchos[2], LOJA_GANCHOS_Y + 0.006f, ZW + 0.045f) }, 0.12f, 0.12f, 4);
		ObjFitaFloral(G, Mundo->Cor(TEXT("#5b8c3e"), 0.6f), Papelao, FTransform(NoPino, LojaU(Ganchos[3], LOJA_GANCHOS_Y - 0.011f, ZW + 0.04f)));
		ObjBarbante(G, Mundo->Cor(TEXT("#b8925f"), 1.f), FTransform(NoPino, LojaU(Ganchos[4], LOJA_GANCHOS_Y - 0.004f, ZW + 0.05f)));

		// ---- Prateleirinha de parede (esquerda) com vasinhos de vidro de uma flor so ----
		G.Caixa(MadeiraMedia, LojaU(2.05f, LOJA_PRATELEIRA_Y, ZW + 0.08f), FVector(8.f, 31.f, 1.2f));
		for (float X : { 1.82f, 2.28f })
		{
			G.Caixa(Ferro, LojaU(X, LOJA_PRATELEIRA_Y - 0.06f, ZW + 0.004f), FVector(0.4f, 0.8f, 6.f));
			G.Tubo(Ferro, { LojaU(X, LOJA_PRATELEIRA_Y - 0.1f, ZW + 0.008f), LojaU(X, LOJA_PRATELEIRA_Y - 0.015f, ZW + 0.13f) }, 0.35f, 0.35f, 6);
		}
		struct FLojaVasinho { float X; float Raio; float Alt; const TCHAR* Flor; };
		const FLojaVasinho Vasinhos[] = { { 1.8f, 2.6f, 14.f, TEXT("rosa_rosa") }, { 1.93f, 2.2f, 18.f, TEXT("lisianthus_roxo") }, { 2.3f, 3.f, 12.f, TEXT("gerbera_laranja") } };
		for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Vasinhos)); i++)
		{
			const FLojaVasinho& V = Vasinhos[i];
			const FVector Pe = LojaU(V.X, LOJA_PRATELEIRA_Y + 0.012f, ZW + 0.09f);
			ObjVasoVidro(G, Vidro, AguaVaso, FTransform(Pe), V.Raio, V.Alt, V.Alt * 0.55f);
			LojaMacoGeo(G, V.Flor, Pe + FVector(0.f, 0.f, 1.2f), V.Alt + 16.f, 0.8f, 1, 820 + i, 8.f);
		}

		// ---- Luminarias pendentes sobre a mesa (as luzes de verdade sao spots em BancadaDeBuques) ----
		UMaterialInterface* Esmalte = Mundo->Cor(TEXT("#f2ede3"), 0.3f);
		for (float X : LOJA_PENDENTES_X)
		{
			const FVector Topo = LojaU(X, LOJA_PENDENTE_Y, LOJA_PENDENTE_Z);
			ObjLuminaria(G, Esmalte, Mundo->Emissivo(TEXT("#ffe3b8"), 1.6f), Mundo->Emissivo(TEXT("#fff1d6"), 14.f), Latao, FTransform(Topo), LOJA_PENDENTE_RAIO);
			G.Tubo(Ferro, { LojaU(X, LOJA_ALTURA - 0.03f, LOJA_PENDENTE_Z), Topo + FVector(0.f, 0.f, 2.9f) }, 0.3f, 0.3f, 6);
			G.Xf = FTransform(LojaU(X, LOJA_ALTURA - 0.035f, LOJA_PENDENTE_Z));
			G.Torno(Latao, { FVector2D(0.f, 0.f), FVector2D(4.5f, 0.f), FVector2D(5.f, 2.5f), FVector2D(0.f, 2.5f) }, 16, 30.f);
			G.Xf = FTransform::Identity;
		}

		// ---- Baldes de zinco de florista (BaldesExpo, os mesmos da loja) com o material do dia, no fundo do tampo ----
		struct FLojaBaldeMesa { float X, Z, Escala; const TCHAR* Flor; int32 N; const TCHAR* Extra; int32 NExtra; };
		const FLojaBaldeMesa Baldes[] = {
			{ 1.9f, 4.33f, 0.78f, TEXT("rosa_vermelha"), 16, nullptr, 0 },
			{ 2.2f, 4.3f, 0.68f, TEXT("eucalipto"), 8, TEXT("gipsofila"), 5 },
			{ 1.87f, 4.66f, 0.6f, TEXT("gerbera_rosa"), 10, nullptr, 0 },
		};
		for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Baldes)); i++)
		{
			const FLojaBaldeMesa& B = Baldes[i];
			const FTransform TB(FRotator(0.f, 40.f + 70.f * i, 0.f), LojaU(B.X, MH, B.Z));
			const BaldesExpo::FForma FB = BaldesExpo::FormaPadrao(EBaldeExpo::Zinco, B.Escala);
			BaldesExpo::FMats MB = BaldesExpo::Materiais(Mundo, EBaldeExpo::Zinco, i, AguaBalde);
			MB.Corpo = Zinco;
			BaldesExpo::Balde(G, MB, TB, FB);
			TArray<HastesCorte::FHastePosta> Postas;
			BaldesExpo::Maco(B.Flor, TB, FB, BaldesExpo::TipoPorForma(LojaItem(B.Flor).Forma), B.N, LOJA_MESA_FLORES, 840 + i, Postas);
			if (B.Extra) BaldesExpo::Maco(B.Extra, TB, FB, BaldesExpo::TipoPorForma(LojaItem(B.Extra).Forma), B.NExtra, LOJA_MESA_FLORES, 850 + i, Postas);
			for (const HastesCorte::FHastePosta& Pp : Postas) G.Instancia(Pp.Malha, Pp.Xf);
		}

		// ---- Tampo: folha de kraft cortada com um buque pronto deitado, outro em pe num vaso, ferramentas e miudezas ----
		ObjFolhaPapel(G, BuqueMatPapel(Mundo, LojaItem(TEXT("papel_kraft"))), NoTampo(3.02f, 4.6f, 6.f), 46.f, 58.f, 2.5f, 31);
		{
			FBuqueGeo Bq;
			LojaBuqueEnfeite(Bq, Mundo, { TEXT("rosa_rosa"), TEXT("lisianthus_branco"), TEXT("rosa_branca"), TEXT("alstroemeria") }, { TEXT("eucalipto"), TEXT("gipsofila") },
				15, TEXT("papel_coreano_rosa"), TEXT("fita_cetim_branca"), 61);
			LojaBuqueDeitado(G, Bq, LojaU(2.98f, MH, 4.62f), 78.f);
		}
		{
			// Em pe num vaso de vidro alto, com a frente (laco) para a loja.
			const FVector Pe = LojaU(4.42f, MH, 4.62f);
			ObjVasoVidro(G, Vidro, AguaVaso, FTransform(Pe), 6.5f, 24.f, 15.f);
			FBuqueGeo Bq;
			LojaBuqueEnfeite(Bq, Mundo, { TEXT("girassol"), TEXT("rosa_amarela"), TEXT("gerbera_laranja") }, { TEXT("eucalipto"), TEXT("solidago") },
				12, TEXT("papel_kraft"), TEXT("fita_juta"), 62);
			G.Juntar(Bq, FTransform(FRotator(0.f, 180.f, 0.f), Pe + FVector(0.f, 0.f, 27.f)));
		}
		// Tesouras e tesoura de poda agora sao objetos de verdade (gavetas da mesa, Manuseaveis.cpp); os lugares delas
		// no tampo viraram os feltros onde o jogador pousa o que pega.
		ObjEstilete(G, Mundo->Cor(TEXT("#f2c230"), 0.45f), Inox, Mundo->Cor(TEXT("#3a3a3a"), 0.6f), NoTampo(2.5f, 4.86f, -12.f));
		ObjBorrifador(G, Mundo->Filme(TEXT("#d8efe4"), 0.35f), AguaVaso, Mundo->Cor(TEXT("#3f8f5a"), 0.4f), NoTampo(4.0f, 4.27f, 200.f));
		ObjFitaFloral(G, Mundo->Cor(TEXT("#5b8c3e"), 0.6f), Papelao, FTransform(FRotator(0.f, 30.f, 0.f), LojaU(3.72f, MH, 4.45f) + FVector(0.f, 0.f, 0.68f)));
		// Cartoes de mensagem e envelopes de kraft.
		UMaterialInterface* Cartao = Mundo->Cor(TEXT("#fffdf6"), 0.8f);
		UMaterialInterface* Envelope = Mundo->Cor(TEXT("#cfa877"), 0.9f);
		for (int32 k = 0; k < 4; k++)
			G.Caixa(Cartao, LojaU(4.17f + 0.004f * k, MH, 4.84f) + FVector(0.f, 0.f, 0.05f + 0.08f * k), FVector(3.2f, 4.6f, 0.03f), FRotator(0.f, -12.f + 7.f * k, 0.f).Quaternion());
		for (int32 k = 0; k < 2; k++)
			G.Caixa(Envelope, LojaU(4.3f, MH, 4.86f) + FVector(0.f, 0.f, 0.05f + 0.1f * k), FVector(3.9f, 5.5f, 0.04f), FRotator(0.f, 14.f + 9.f * k, 0.f).Quaternion());
		// Sobras do trabalho: pontas de talo cortadas, folhas arrancadas e retalhos de fita.
		FRandomStream Rs(77);
		for (int32 k = 0; k < 6; k++)
		{
			const FVector C = LojaU(3.33f + Rs.FRandRange(-0.07f, 0.07f), MH, 4.84f + Rs.FRandRange(-0.04f, 0.04f)) + FVector(0.f, 0.f, 0.4f);
			const FVector D = FRotator(0.f, Rs.FRandRange(0.f, 360.f), 0.f).Vector() * Rs.FRandRange(2.f, 4.5f);
			G.Tubo(VerdeTalo, { C - D, C + D }, 0.38f, 0.34f, 6);
		}
		for (int32 k = 0; k < 4; k++)
		{
			const FVector C = LojaU(3.42f + Rs.FRandRange(-0.08f, 0.08f), MH, 4.8f + Rs.FRandRange(-0.05f, 0.05f)) + FVector(0.f, 0.f, 0.25f);
			const FVector D = FRotator(0.f, Rs.FRandRange(0.f, 360.f), 0.f).Vector();
			G.Petala(VerdeFolha, C, D, FVector::CrossProduct(FVector::UpVector, D), Rs.FRandRange(4.f, 6.f), Rs.FRandRange(2.f, 2.8f), 0.35f, 0.05f, -0.15f);
		}
		for (int32 k = 0; k < 2; k++)
		{
			TArray<FVector> Pts, Lados;
			TArray<float> Largs;
			const FVector C = LojaU(3.5f + 0.12f * k, MH, 4.56f + 0.05f * k);
			for (int32 i = 0; i <= 14; i++)
			{
				const float A = 0.45f * i + k;
				const FVector Tg(FMath::Cos(A), FMath::Sin(A), 0.f);
				Pts.Add(C + FVector(i * 0.9f * FMath::Cos(0.5f + k), i * 0.9f * FMath::Sin(0.5f + k), 0.15f) + Tg * 1.6f + FVector(0.f, 0.f, 0.9f * FMath::Max(0.f, FMath::Sin(A))));
				Lados.Add(FVector::CrossProduct(FVector::UpVector, Tg));
				Largs.Add(k == 0 ? 2.2f : 1.5f);
			}
			G.FitaLarga(Mundo->Cor(LOJA_CORES_FITA[k * 4], 0.3f), Pts, Lados, Largs, 0.f, 0.8f);
		}

		// ---- Prateleira de baixo arrumada: papeis em folha numa bandeja, vasos de vidro, caixas de presente, espuma ----
		const float YP = 0.215f;   // topo da prateleira de baixo
		G.Caixa(MadeiraMedia, LojaU(1.98f, YP, MZ) + FVector(0.f, 0.f, 1.f), FVector(20.f, 26.f, 1.f));
		const TCHAR* Folhas[] = { TEXT("papel_kraft"), TEXT("papel_coreano_preto"), TEXT("papel_coreano_rosa"), TEXT("papel_seda_branco"), TEXT("papel_kraft") };
		for (int32 k = 0; k < static_cast<int32>(UE_ARRAY_COUNT(Folhas)); k++)
			G.Caixa(BuqueMatPapel(Mundo, LojaItem(Folhas[k])), LojaU(1.98f, YP, MZ) + FVector(0.f, 0.f, 2.15f + 0.3f * k), FVector(18.5f, 24.5f, 0.14f),
				FRotator(0.f, -3.f + 1.7f * k, 0.f).Quaternion());
		struct FLojaVasoVazio { float X, Raio, Alt; };
		const FLojaVasoVazio Vazios[] = { { 2.4f, 5.5f, 22.f }, { 2.56f, 4.5f, 18.f }, { 2.71f, 6.5f, 15.f }, { 2.87f, 4.f, 24.f } };
		for (const FLojaVasoVazio& V : Vazios) ObjVasoVidro(G, Vidro, AguaVaso, FTransform(LojaU(V.X, YP, MZ + 0.05f)), V.Raio, V.Alt, 0.f);
		UMaterialInterface* Rosa = Mundo->Cor(TEXT("#f6c6d6"), 0.7f);
		UMaterialInterface* Menta = Mundo->Cor(TEXT("#cdeedb"), 0.7f);
		G.Caixa(Rosa, LojaU(3.25f, YP, MZ) + FVector(0.f, 0.f, 7.f), FVector(13.f, 13.f, 7.f));
		G.Caixa(Rosa, LojaU(3.25f, YP, MZ) + FVector(0.f, 0.f, 13.f), FVector(13.5f, 13.5f, 1.6f));
		G.Caixa(Mundo->Cor(TEXT("#e2477e"), 0.3f), LojaU(3.25f, YP, MZ) + FVector(0.f, 0.f, 8.f), FVector(13.7f, 1.2f, 7.f));
		G.Caixa(Mundo->Cor(TEXT("#e2477e"), 0.3f), LojaU(3.25f, YP, MZ) + FVector(0.f, 0.f, 13.f), FVector(1.2f, 13.7f, 1.7f));
		G.Caixa(Menta, LojaU(3.56f, YP, MZ + 0.04f) + FVector(0.f, 0.f, 5.f), FVector(11.f, 11.f, 5.f), FRotator(0.f, 12.f, 0.f).Quaternion());
		G.Caixa(Menta, LojaU(3.56f, YP, MZ + 0.04f) + FVector(0.f, 0.f, 9.8f), FVector(11.4f, 11.4f, 1.3f), FRotator(0.f, 12.f, 0.f).Quaternion());
		{
			// Caixote com tijolos de espuma floral.
			const FVector C = LojaU(4.18f, YP, MZ);
			G.Caixa(MadeiraMedia, C + FVector(0.f, 0.f, 0.6f), FVector(14.f, 18.f, 0.6f));
			for (float S : { -1.f, 1.f })
			{
				G.Caixa(MadeiraMedia, C + FVector(S * 13.4f, 0.f, 6.f), FVector(0.6f, 18.f, 6.f));
				G.Caixa(MadeiraMedia, C + FVector(0.f, S * 17.4f, 6.f), FVector(14.f, 0.6f, 6.f));
			}
			UMaterialInterface* Espuma = Mundo->Cor(TEXT("#4f8b47"), 0.95f);
			for (int32 a = 0; a < 2; a++)
				for (int32 b = 0; b < 3; b++)
					G.Caixa(Espuma, C + FVector(-6.f + 12.f * a, -11.f + 11.f * b, 5.2f), FVector(5.6f, 5.3f, 4.f));
		}
		G.Xf = FTransform(NaParede, LojaU(4.53f, YP + 0.047f, MZ + 0.12f));
		G.Torno(BuqueMatPapel(Mundo, LojaItem(TEXT("celofane"))), { FVector2D(1.8f, -15.f), FVector2D(4.5f, -15.f), FVector2D(4.5f, 15.f), FVector2D(1.8f, 15.f) }, 20, 30.f);
		G.Torno(Papelao, { FVector2D(1.4f, -15.5f), FVector2D(1.8f, -15.5f), FVector2D(1.8f, 15.5f), FVector2D(1.4f, 15.5f), FVector2D(1.4f, -15.5f) }, 12, 30.f);
		G.Xf = FTransform::Identity;
	}
}
// <<< BANCADA_GEO

// ======================= fundo: geladeira, deposito, mesa de buques, relogio, prateleiras =======================

void ALojaFlor::FundoDaLoja()
{
	const float ZW = LOJA_Z0 + LOJA_MEIA_PAREDE;   // face interna da parede do fundo
	UMaterialInterface* BrancoMetal = Tinta(TEXT("#f4f6f7"), 0.4f, 0.2f);
	UMaterialInterface* Escuro = Tinta(TEXT("#2b2b2b"), 0.6f);

	// ---- Geladeira expositora de flores (portas de vidro que abrem, em PortasDaGeladeira, e luz fria) ----
	{
		const float GX = LOJA_GEL_X, GZ = LOJA_GEL_Z, GL = LOJA_GEL_LARG, GP = LOJA_GEL_FUNDO, GH = LOJA_GEL_ALT;
		const float ZFrente = GZ + GP / 2.f;
		const FString DicaGel = TEXT("Geladeira de flores (5 graus)");
		for (float S : { -1.f, 1.f })
			M->Caixa(GX + S * (GL / 2.f - 0.03f), GH / 2.f, GZ, 0.06f, GH, GP, BrancoMetal, DicaGel);
		M->Caixa(GX, 0.12f, GZ, GL, 0.24f, GP, Tinta(TEXT("#5c6266"), 0.6f), DicaGel);
		M->Caixa(GX, GH - 0.15f, GZ, GL, 0.3f, GP, BrancoMetal, DicaGel);
		for (float GY = 0.04f; GY < 0.2f; GY += 0.04f) Cubo(GX, GY, ZFrente + 0.003f, GL - 0.2f, 0.012f, 0.006f, Escuro, false);
		Cubo(GX, 1.0f, ZW + 0.03f, GL - 0.12f, 1.5f, 0.02f, Tinta(TEXT("#e3eef3"), 0.5f), false);
		// Uma prateleira so (as hastes de 50-75 cm precisam de altura) e um degrau no fundo para a fila de tras.
		Cubo(GX, LOJA_GEL_PRATELEIRA, GZ - 0.02f, GL - 0.12f, 0.02f, GP - 0.1f, Tinta(TEXT("#e8eef0"), 0.3f, 0.5f), false);
		Cubo(GX, LOJA_GEL_PISO + LOJA_GEL_DEGRAU / 2.f, LOJA_GEL_Z_TRAS, GL - 0.14f, LOJA_GEL_DEGRAU, 0.3f, BrancoMetal, false);
		Cubo(GX, GH - 0.15f, ZFrente + 0.002f, GL - 0.2f, 0.2f, 0.005f, M->Emissivo(TEXT("#f3fff6"), 1.2f), false);
		Escrever(TEXT("FLORES FRESCAS"), LojaU(GX, GH - 0.15f, ZFrente + 0.01f), FRotator::ZeroRotator, 10.f, FColor(31, 94, 66));
		Cubo(GX, 1.72f, ZFrente - 0.09f, GL - 0.14f, 0.02f, 0.05f, M->Emissivo(TEXT("#dff0ff"), 10.f), false);
		// As duas folhas de vidro (abrem com E) ficam em PortasDaGeladeira.
		// Baldes de plastico de floricultura (preto e verde) la dentro: fila de tras no degrau, fila da frente no
		// piso e uma fila na prateleira, cada um com a etiqueta de preco por haste virada para o vidro.
		struct FLojaFila { float Y; float Z; float AltMax; };
		const FLojaFila Filas[] = {
			{ LOJA_GEL_PISO + LOJA_GEL_DEGRAU, LOJA_GEL_Z_TRAS, (LOJA_GEL_PRATELEIRA - LOJA_GEL_PISO - LOJA_GEL_DEGRAU) * 100.f - 3.f },
			{ LOJA_GEL_PISO, GZ + 0.16f, (LOJA_GEL_PRATELEIRA - LOJA_GEL_PISO) * 100.f + 6.f },
			{ LOJA_GEL_PRATELEIRA + 0.01f, GZ - 0.04f, (LOJA_GEL_TETO - LOJA_GEL_PRATELEIRA) * 100.f },
		};
		const float FundoGel = ZW + 0.05f;   // painel do fundo da geladeira
		const int32 Tipos[] = { LojaRosa, LojaTulipa, LojaRosa, LojaLirio, LojaGerbera, LojaRosa, LojaMosquitinho, LojaRosa, LojaLavanda, LojaRosa, LojaGerbera, LojaTulipa };
		const TCHAR* Cores[] = { TEXT("#c8102e"), TEXT("#ffd23f"), TEXT("#fff4e6"), TEXT("#fffaf0"), TEXT("#ff3d7f"), TEXT("#f78fb3"), TEXT("#ffffff"), TEXT("#ff7f50"), TEXT("#9a7fd1"), TEXT("#e8265a"), TEXT("#ffe14d"), TEXT("#ff5a5f") };
		int32 n = 0;
		for (int32 f = 0; f < static_cast<int32>(UE_ARRAY_COUNT(Filas)); f++)
			for (int32 i = 0; i < 4; i++, n++)
			{
				const float XB = GX - 0.55f + i * 0.367f + (f == 0 ? 0.06f : 0.f);   // fila de tras desencontrada
				BaldeComFlores(LojaU(XB, Filas[f].Y, Filas[f].Z), Tipos[n], Cores[n], 400 + n, LOJA_GEL_BALDE, 0.f, 1, Filas[f].AltMax, LOJA_PRECO_TIPO[Tipos[n]],
					(Filas[f].Z - FundoGel) * 100.f);
			}
	}

	// ---- Mesa de montagem de buques: estrutura, objetos da florista e luz quente (BancadaDeBuques) ----
	BancadaDeBuques();
	Regador(LojaU(1.45f, 0.02f, 4.45f), 200.f, Tinta(TEXT("#aab4b9"), 0.4f, 0.5f));

	// ---- Relogio de parede em cima da geladeira (os ponteiros andam no Tick) ----
	{
		const FVector C = LojaU(LOJA_RELOGIO_X, LOJA_RELOGIO_Y, ZW);
		Inst(1, Tinta(TEXT("#7a5236"), 0.6f), FTransform(FRotator(90.f, 0.f, 0.f), C + FVector(2.f, 0.f, 0.f), FVector(0.44f, 0.44f, 0.035f)), false, false);
		Inst(1, Tinta(TEXT("#fffaf0"), 0.7f), FTransform(FRotator(90.f, 0.f, 0.f), C + FVector(4.f, 0.f, 0.f), FVector(0.4f, 0.4f, 0.01f)), false, false);
		for (int32 h = 0; h < 12; h++)
		{
			// Sentido horario visto de dentro da loja: 3 horas fica em -x (Unity) = -Y (Unreal).
			const float A = FMath::DegreesToRadians(h * 30.f);
			const float Tam = (h % 3 == 0) ? 0.035f : 0.018f;
			Inst(0, Escuro, FTransform(FRotator(0.f, 0.f, -h * 30.f), C + FVector(4.7f, -FMath::Sin(A) * 16.f, FMath::Cos(A) * 16.f), FVector(0.004f, 0.012f, Tam)), false, false);
		}
	}

	// ---- Parede direita atras do balcao: armario baixo (ArmarioBaixo) e, em cima dele, o lugar reservado para a
	// prateleira de buques prontos do agente BUQUE (LugarProntos). O radio foi para a mesa do deposito. ----

	// ---- Plantas grandes nos cantos do fundo ----
	M->Enfeitar(TEXT("zamioculca"), LojaU(-5.45f, 0.04f, 4.6f), 15.f, 1.6f, 41);
	M->Enfeitar(TEXT("lirio_da_paz"), LojaU(5.45f, 0.04f, 4.5f), 70.f, 1.0f, 42);   // baixo: o quadro de post-its fica em cima
}

// ======================= mesa de montagem de buques =======================

void ALojaFlor::BancadaDeBuques()
{
	// >>> MESA_ISM (estrutura da mesa; o teste de render fora da engine usa este mesmo trecho)
	const float MX = LOJA_MESA_X, MZ = LOJA_MESA_Z, ML = LOJA_MESA_LARG, MP = LOJA_MESA_FUNDO, MH = LOJA_MESA_ALT;
	const float ZW = LOJA_Z0 + LOJA_MEIA_PAREDE;   // face interna da parede do fundo
	UMaterialInterface* Madeira = Tinta(TEXT("#b9875a"), 0.75f);
	UMaterialInterface* MadeiraEscura = Tinta(TEXT("#8a5a36"), 0.6f);
	UMaterialInterface* MadeiraTopo = M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#f0d7b4")));
	UMaterialInterface* Mancha = M->Filme(TEXT("#5a4026"), 0.07f);
	UMaterialInterface* Risco = M->Filme(TEXT("#6b4a2c"), 0.22f);
	const FString DicaMesa = FFlorCartao().Titulo(EFlorIcone::Buque, TEXT("Mesa de montagem")).Tecla(TEXT("E"), TEXT("Montar buques")).Acao(EFlorAcao::Buque).ToString();
	// Tampo grosso de madeira (com a dica que abre a montagem) e borda da frente mais escura.
	M->Caixa(MX, MH - 0.025f, MZ, ML, 0.05f, MP, MadeiraTopo, DicaMesa);
	Cubo(MX, MH - 0.025f, MZ + MP / 2.f + 0.005f, ML + 0.01f, 0.052f, 0.01f, MadeiraEscura, false);
	for (float SX : { -1.f, 1.f })
		for (float SZ : { -1.f, 1.f })
			M->Caixa(MX + SX * (ML / 2.f - 0.06f), (MH - 0.05f) / 2.f, MZ + SZ * (MP / 2.f - 0.06f), 0.07f, MH - 0.05f, 0.07f, Madeira, DicaMesa);
	// Avental da frente so entre as duas gavetas (GavetasDaMesa) e nas pontas; atras e dos lados inteiro.
	for (const FVector2f& Trecho : { FVector2f(1.7f, 2.08f), FVector2f(2.82f, 3.58f), FVector2f(4.32f, 4.7f) })
		Cubo((Trecho.X + Trecho.Y) / 2.f, MH - 0.1f, MZ + MP / 2.f - 0.01f, Trecho.Y - Trecho.X, 0.1f, 0.02f, Madeira);
	Cubo(MX, MH - 0.1f, MZ - MP / 2.f + 0.035f, ML - 0.16f, 0.1f, 0.02f, Madeira);
	for (float SX : { -1.f, 1.f })
	{
		Cubo(MX + SX * (ML / 2.f - 0.06f), MH - 0.1f, MZ, 0.02f, 0.1f, MP - 0.16f, Madeira);
		Cubo(MX + SX * (ML / 2.f - 0.06f), 0.165f, MZ, 0.05f, 0.04f, MP - 0.16f, Madeira);   // travessa do lado
	}
	for (float SZ : { -1.f, 1.f }) Cubo(MX, 0.165f, MZ + SZ * (MP / 2.f - 0.06f), ML - 0.16f, 0.04f, 0.04f, Madeira);
	// Prateleira de baixo em ripas (topo em 0,215 m) e espelho de madeira encostado na parede.
	for (int32 k = 0; k < 5; k++) Cubo(MX, 0.2f, MZ - 0.3f + 0.15f * k, ML - 0.16f, 0.03f, 0.125f, MadeiraTopo);
	Cubo(MX, MH + 0.05f, ZW + 0.02f, ML, 0.1f, 0.024f, MadeiraEscura);   // na frente dos frisos do lambri
	// Tampo usado: manchas de agua e riscos de estilete onde mais se trabalha.
	struct FLojaMarca { float X, Z, SX, SZ, Giro; int32 Tipo; };   // Tipo 1 mancha (disco), 2 risco (tira)
	const FLojaMarca Marcas[] = {
		{ 3.86f, 4.6f, 0.11f, 0.11f, 0.f, 1 }, { 2.38f, 4.72f, 0.09f, 0.09f, 0.f, 1 }, { 3.5f, 4.44f, 0.16f, 0.1f, 30.f, 1 },
		{ 3.2f, 4.76f, 0.22f, 0.002f, 14.f, 2 }, { 3.35f, 4.72f, 0.16f, 0.002f, -9.f, 2 }, { 2.9f, 4.8f, 0.19f, 0.002f, 4.f, 2 },
		{ 3.6f, 4.68f, 0.14f, 0.002f, 25.f, 2 }, { 2.6f, 4.7f, 0.12f, 0.002f, -18.f, 2 }, { 3.1f, 4.52f, 0.2f, 0.002f, -3.f, 2 },
	};
	for (const FLojaMarca& Mk : Marcas)
	{
		UMaterialInterface* Mat = Mk.Tipo == 1 ? Mancha : Risco;
		const FTransform Tm(FRotator(0.f, Mk.Giro, 0.f), LojaU(Mk.X, MH + 0.0006f, Mk.Z), LojaUT(Mk.SX, 0.0005f, Mk.SZ));
		Inst(Mk.Tipo == 2 ? 0 : 1, Mat, Tm, false, false);
	}
	// <<< MESA_ISM

	// Objetos da florista numa malha procedural so (LojaBancadaGeo, uma secao por material) com as hastes instanciadas.
	FBuqueGeo G;
	LojaBancadaGeo(G, M);
	MalhaBancada = NewObject<UProceduralMeshComponent>(this, TEXT("BancadaBuques"));
	MalhaBancada->SetupAttachment(RootComponent);
	MalhaBancada->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MalhaBancada->SetCastShadow(true);
	MalhaBancada->RegisterComponent();
	G.Aplicar(MalhaBancada);
	M->Enfeitar(TEXT("suculenta"), LojaU(2.13f, LOJA_PRATELEIRA_Y + 0.012f, ZW + 0.09f), 20.f, 0.7f, 44);

	// Luz quente das pendentes: um spot por luminaria, logo abaixo da lampada (a lampada e a cupula fazem sombra),
	// de cima para o tampo (com sombra: so estas duas na mesa).
	for (float X : LOJA_PENDENTES_X)
	{
		USpotLightComponent* L = NewObject<USpotLightComponent>(this);
		L->SetupAttachment(RootComponent);
		L->SetMobility(EComponentMobility::Movable);
		L->SetRelativeLocationAndRotation(LojaU(X, LOJA_PENDENTE_Y - LOJA_PENDENTE_LUZ, LOJA_PENDENTE_Z), FRotator(-90.f, 0.f, 0.f));
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(LOJA_PENDENTE_CD);
		L->SetAttenuationRadius(LOJA_PENDENTE_ALCANCE);
		L->SetInnerConeAngle(LOJA_PENDENTE_CONE_IN);
		L->SetOuterConeAngle(LOJA_PENDENTE_CONE_OUT);
		L->SetSourceRadius(4.f);
		L->SetLightColor(LOJA_PENDENTE_COR);
		L->SetCastShadows(true);
		L->RegisterComponent();
	}
}

// ======================= estante escalonada de baldes (flores de corte) =======================

void ALojaFlor::EstanteDeBaldes()
{
	// Na parede direita, de frente para a fila do caixa: tres degraus com cinco baldes cada (zinco e esmaltado
	// alternados), cada um com a lousinha do preco por haste presa na borda.
	const float XW = LOJA_X1 - LOJA_MEIA_PAREDE;
	const float Z0 = 9.55f, Z1 = 12.85f, ZC = (Z0 + Z1) / 2.f;
	const FString DicaEst = TEXT("Flores de corte (por haste)");
	UMaterialInterface* Branco = Tinta(TEXT("#fbf8f2"), 0.8f);
	UMaterialInterface* MadeiraTopo = M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#e8c9a0")));
	UMaterialInterface* MadeiraBorda = Tinta(TEXT("#a8754a"), 0.65f);
	UMaterialInterface* Fita = M->Emissivo(TEXT("#ffe2b0"), LOJA_ESTANTE_LED);
	struct FLojaBalde { int32 Tipo; const TCHAR* Cor; float Preco; };
	const FLojaBalde Baldes[3][5] = {
		{ { LojaRosa, TEXT("#c8102e"), 8.f }, { LojaRosa, TEXT("#f78fb3"), 8.f }, { LojaGerbera, TEXT("#ff6f00"), 7.f }, { LojaGerbera, TEXT("#ff3d7f"), 7.f }, { LojaTulipa, TEXT("#ff5a5f"), 14.f } },
		{ { LojaGirassol, TEXT("#ffc107"), 12.f }, { LojaRosa, TEXT("#fff4e6"), 8.f }, { LojaLavanda, TEXT("#9a7fd1"), 9.f }, { LojaRosa, TEXT("#ffd23f"), 8.f }, { LojaGerbera, TEXT("#ffe14d"), 7.f } },
		{ { LojaLirio, TEXT("#fffaf0"), 15.f }, { LojaGirassol, TEXT("#ffb300"), 12.f }, { LojaMosquitinho, TEXT("#ffffff"), 10.f }, { LojaRosa, TEXT("#ff7f50"), 8.f }, { LojaLirio, TEXT("#f8bbd0"), 15.f } },
	};
	for (int32 d = 0; d < 3; d++)
	{
		const float Alt = 0.3f + 0.3f * d;
		const float X = XW - 0.95f + 0.35f * d;       // degrau da frente (baixo) ao de tras (alto)
		M->Caixa(X, Alt / 2.f, ZC, 0.35f, Alt, Z1 - Z0, Branco, DicaEst);
		Cubo(X, Alt + 0.008f, ZC, 0.37f, 0.016f, Z1 - Z0 + 0.02f, MadeiraTopo, false);
		// Acabamento: bordo de madeira na frente do tampo, laterais de madeira e fita de luz quente embaixo do bordo.
		Cubo(X - 0.185f, Alt - 0.008f, ZC, 0.022f, 0.05f, Z1 - Z0 + 0.04f, MadeiraBorda);
		Cubo(X - 0.17f, Alt - 0.04f, ZC, 0.008f, 0.008f, Z1 - Z0 - 0.1f, Fita, false);
		for (float ZL : { Z0 - 0.012f, Z1 + 0.012f })
			Cubo(X, Alt / 2.f, ZL, 0.37f, Alt + 0.016f, 0.022f, MadeiraBorda);
		for (int32 i = 0; i < 5; i++)
		{
			const float Z = Z0 + 0.35f + i * 0.65f;
			const FLojaBalde& B = Baldes[d][i];
			BaldeComFlores(LojaU(X, Alt + 0.016f, Z), B.Tipo, B.Cor, 600 + d * 10 + i, 1.f, -90.f, -1, 0.f, B.Preco, (XW - X) * 100.f - 4.f);
		}
	}
	// Placa "FLORES DE CORTE" na parede, em cima da estante.
	Cubo(XW - 0.02f, 2.2f, ZC, 0.03f, 0.34f, 1.7f, Tinta(TEXT("#efdcbc"), 0.8f), false);
	Cubo(XW - 0.03f, 2.38f, ZC, 0.025f, 0.03f, 1.76f, Tinta(TEXT("#c99a6b"), 0.7f), false);
	Cubo(XW - 0.03f, 2.02f, ZC, 0.025f, 0.03f, 1.76f, Tinta(TEXT("#c99a6b"), 0.7f), false);
	Escrever(TEXT("FLORES DE CORTE"), LojaU(XW - 0.04f, 2.2f, ZC), FRotator(0.f, -90.f, 0.f), 10.f, FColor(31, 94, 66));
	Escrever(TEXT("preco por haste"), LojaU(XW - 0.04f, 2.085f, ZC), FRotator(0.f, -90.f, 0.f), 4.5f, FColor(168, 117, 74));
}

// ======================= decoracao do salao =======================

void ALojaFlor::Decoracao()
{
	const float XW0 = LOJA_X0 + LOJA_MEIA_PAREDE;   // face interna da parede esquerda
	UMaterialInterface* Madeira = Tinta(TEXT("#b9875a"), 0.75f);
	UMaterialInterface* MadeiraTopo = M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#e8c9a0")));
	UMaterialInterface* Escuro = Tinta(TEXT("#2b2b2b"), 0.6f);

	// ---- Tapete de fibra na entrada com borda verde ----
	Cubo(0.f, 0.042f, 13.15f, 1.9f, 0.012f, 1.1f, Tinta(TEXT("#2e6b4f"), 0.95f), false);
	Cubo(0.f, 0.045f, 13.15f, 1.72f, 0.012f, 0.92f, Tinta(TEXT("#b08452"), 0.98f), false);

	// ---- Mesa redonda de exposicao no meio do salao (embaixo do ventilador) ----
	{
		const float MX = LOJA_VENT_X, MZ = LOJA_VENT_Z;
		const FString DicaMesa = TEXT("Mesa de presentes");
		InstDica(1, MadeiraTopo, FTransform(FRotator::ZeroRotator, LojaU(MX, 0.75f, MZ), FVector(1.1f, 1.1f, 0.04f)), DicaMesa);
		InstDica(1, Madeira, FTransform(FRotator::ZeroRotator, LojaU(MX, 0.385f, MZ), FVector(0.12f, 0.12f, 0.73f)), DicaMesa);
		Cilindro(MX, 0.04f, MZ, 0.55f, 0.04f, Madeira);
		InstDica(1, MadeiraTopo, FTransform(FRotator::ZeroRotator, LojaU(MX, 1.05f, MZ), FVector(0.55f, 0.55f, 0.035f)), DicaMesa);
		Cilindro(MX, 0.9f, MZ, 0.07f, 0.3f, Madeira, false, true);
		const TCHAR* Anel[] = { TEXT("orquidea"), TEXT("kalanchoe"), TEXT("violeta"), TEXT("suculenta"), TEXT("begonia"), TEXT("ciclame"), TEXT("bromelia") };
		for (int32 i = 0; i < 7; i++)
		{
			const float A = 2.f * UE_PI * i / 7.f;
			M->Enfeitar(Anel[i], LojaU(MX + FMath::Cos(A) * 0.4f, 0.77f, MZ + FMath::Sin(A) * 0.4f), i * 51.f, 0.85f, 50 + i);
		}
		M->Enfeitar(TEXT("anturio"), LojaU(MX, 1.068f, MZ), 0.f, 0.75f, 57);
		// Plaquinha de lousa "PRESENTES".
		CuboGiro(MX + 0.18f, 1.14f, MZ + 0.18f, 0.2f, 0.12f, 0.01f, FRotator(0.f, 45.f, -10.f), Tinta(TEXT("#28332e"), 0.9f), false);
	}

	// ---- Quadro de precos de giz na parede esquerda, em cima da vitrine ----
	{
		const float ZC = 8.9f, YC = 2.35f, LargQ = 1.5f, AltQ = 0.85f;
		Cubo(XW0 + 0.02f, YC, ZC, 0.025f, AltQ, LargQ, Tinta(TEXT("#28332e"), 0.9f), false);
		Cubo(XW0 + 0.03f, YC + AltQ / 2.f, ZC, 0.04f, 0.05f, LargQ + 0.05f, Madeira, false);
		Cubo(XW0 + 0.03f, YC - AltQ / 2.f, ZC, 0.04f, 0.05f, LargQ + 0.05f, Madeira, false);
		Cubo(XW0 + 0.03f, YC, ZC - LargQ / 2.f, 0.04f, AltQ, 0.05f, Madeira, false);
		Cubo(XW0 + 0.03f, YC, ZC + LargQ / 2.f, 0.04f, AltQ, 0.05f, Madeira, false);
		const float XT = XW0 + 0.036f;
		const FRotator Giro(0.f, 90.f, 0.f);   // de frente para +x (para dentro da loja)
		const FColor Giz(244, 240, 226), GizRosa(248, 187, 208);
		Escrever(TEXT("PRECOS DO DIA"), LojaU(XT, YC + 0.3f, ZC), Giro, 8.f, GizRosa);
		// Os valores (coluna da direita, em amarelo) vem da tabela de precos do jogador: o APrecos (Precos.cpp) escreve e
		// atualiza nas mesmas linhas (y = YC + 0,17 - i x 0,085; z = ZC + LargQ/2 - 0,1). Mesma ordem dos nomes abaixo.
		const TCHAR* Itens[] = { TEXT("ROSA (HASTE)"), TEXT("GIRASSOL (HASTE)"), TEXT("GERBERA (HASTE)"), TEXT("BUQUE PEQUENO"), TEXT("BUQUE MEDIO"), TEXT("BUQUE GRANDE") };
		for (int32 i = 0; i < 6; i++)
			Escrever(Itens[i], LojaU(XT, YC + 0.17f - i * 0.085f, ZC - LargQ / 2.f + 0.1f), Giro, 5.f, Giz, 0);
	}

	// ---- Parede esquerda (entre o canto e a vitrine): prateleiras com vasinhos e caixote de regadores ----
	{
		const float ZC = 6.5f;
		for (int32 s = 0; s < 2; s++)
		{
			const float Y = 1.4f + s * 0.45f;
			Cubo(XW0 + 0.15f, Y, ZC, 0.26f, 0.03f, 1.8f, MadeiraTopo);
			for (float Z : { ZC - 0.75f, ZC + 0.75f }) Cubo(XW0 + 0.07f, Y - 0.08f, Z, 0.12f, 0.14f, 0.025f, Escuro, false);
			const TCHAR* Vasinhos[] = { TEXT("suculenta"), TEXT("cacto"), TEXT("peperomia"), TEXT("violeta"), TEXT("kalanchoe"), TEXT("ciclame"), TEXT("begonia"), TEXT("maranta"), TEXT("primula"), TEXT("amor_perfeito") };
			for (int32 i = 0; i < 5; i++)
			{
				const float Z = ZC - 0.7f + i * 0.35f;
				if (s == 0 && i % 2 == 1)
					Cilindro(XW0 + 0.15f, Y + 0.08f, Z, 0.13f, 0.13f, Tinta(i == 1 ? TEXT("#f8cddc") : TEXT("#9cbfa6"), 0.35f), false, true);
				else
					M->Enfeitar(Vasinhos[(s * 5 + i) % 10], LojaU(XW0 + 0.15f, Y + 0.015f, Z), i * 33.f, 0.85f, 60 + s * 10 + i);
			}
		}
		// Caixote de feira com regadores coloridos a venda.
		M->Caixa(XW0 + 0.27f, 0.2f, ZC, 0.5f, 0.4f, 1.3f, Madeira, TEXT("Regadores a venda"));
		for (float Y : { 0.12f, 0.27f }) Cubo(XW0 + 0.525f, Y, ZC, 0.006f, 0.02f, 1.3f, Tinta(TEXT("#8a6040"), 0.8f), false);
		Regador(LojaU(XW0 + 0.27f, 0.4f, ZC - 0.42f), 90.f, Tinta(TEXT("#5aa469"), 0.5f));
		Regador(LojaU(XW0 + 0.27f, 0.4f, ZC), 80.f, Tinta(TEXT("#b7c0c5"), 0.28f, 0.9f));   // galvanizado (a venda: regador de metal)
		Regador(LojaU(XW0 + 0.27f, 0.4f, ZC + 0.42f), 100.f, Tinta(TEXT("#f48fb1"), 0.5f));
		Cubo(XW0 + 0.53f, 0.3f, ZC, 0.006f, 0.09f, 0.4f, Tinta(TEXT("#fdf6e3"), 0.8f), false);
		Escrever(TEXT("REGADORES"), LojaU(XW0 + 0.535f, 0.3f, ZC), FRotator(0.f, 90.f, 0.f), 4.5f, FColor(31, 94, 66));
	}

	// ---- Estante-escada com folhagens (parede esquerda, perto da frente) ----
	{
		const float ZC = 11.3f, Comp = 1.5f;
		for (float S : { -1.f, 1.f })
			CuboGiro(XW0 + 0.32f, 0.8f, ZC + S * (Comp / 2.f + 0.02f), 0.04f, 1.63f, 0.05f, FRotator(0.f, 0.f, -10.6f), Madeira);
		const float Fundos[] = { 0.45f, 0.36f, 0.27f };
		for (int32 s = 0; s < 3; s++)
		{
			const float Y = 0.45f + s * 0.45f;
			M->Caixa(XW0 + Fundos[s] / 2.f, Y, ZC, Fundos[s], 0.03f, Comp, MadeiraTopo, TEXT("Estante de folhagens"));
		}
		// Vasos encaixados (EncaixePlanta): nada entra na parede, no tampo (o que cai, cai pela beira) nem na prateleira
		// de cima. A jiboia (pendente, caia por dentro da tabua) deu lugar a um filodendro.
		struct FLojaFolhagem { const TCHAR* Especie; float DX; int32 Prat; float DZ; float Escala; int32 Semente; };
		const FLojaFolhagem Folhagens[] = {
			{ TEXT("hortensia"), 0.23f, 0, -0.4f, 0.9f, 71 }, { TEXT("maranta"), 0.23f, 0, 0.4f, 1.f, 72 },
			{ TEXT("filodendro"), 0.18f, 1, -0.35f, 0.6f, 73 }, { TEXT("bromelia"), 0.18f, 1, 0.4f, 0.9f, 74 },
			{ TEXT("peperomia"), 0.14f, 2, -0.35f, 1.f, 75 }, { TEXT("samambaia_mini"), 0.14f, 2, 0.35f, 0.6f, 76 },
		};
		TArray<FEncaixeRecipiente> Parede;
		Parede.Add(LojaEncaixe(XW0 + LOJA_VITRINE_LONGE, ZC, LOJA_VITRINE_LONGE, LOJA_VITRINE_LONGE, 2.f * LOJA_MEIA_PAREDE, LOJA_ALTURA, false));
		for (const FLojaFolhagem& F : Folhagens)
		{
			const float Y = 0.45f + F.Prat * 0.45f + 0.015f;   // tampo da prateleira
			FEncaixeRecipiente Tampo = LojaEncaixe(XW0 + Fundos[F.Prat] / 2.f, ZC, Fundos[F.Prat] / 2.f, Comp / 2.f, 0.01f, Y, true);
			if (F.Prat < 2) Tampo.ZTeto = (Y + 0.45f - 0.03f) * 100.f - 1.f;   // embaixo da prateleira de cima
			EncaixePlanta::Plantar(M, Tampo, F.Especie, LojaNoEncaixe(Tampo, XW0 + F.DX, ZC + F.DZ), 0.f, F.Escala, F.Semente, 0.4f, nullptr, &Parede);
		}
	}

	// ---- Expositor baixo atras do vidro da direita (aparece da rua) ----
	{
		M->Caixa(4.4f, 0.18f, 13.5f, 2.7f, 0.36f, 0.5f, Madeira, TEXT("Expositor da vitrine"));
		M->Caixa(4.4f, 0.46f, 13.62f, 2.5f, 0.2f, 0.26f, Madeira, TEXT("Expositor da vitrine"));
		Cubo(4.4f, 0.365f, 13.5f, 2.72f, 0.012f, 0.52f, MadeiraTopo, false);
		Cubo(4.4f, 0.565f, 13.62f, 2.52f, 0.012f, 0.28f, MadeiraTopo, false);
		const TCHAR* Frente[] = { TEXT("tulipa"), TEXT("azaleia"), TEXT("margarida"), TEXT("petunia") };
		const TCHAR* Tras[] = { TEXT("hortensia"), TEXT("lavanda"), TEXT("anturio"), TEXT("bromelia") };
		for (int32 i = 0; i < 4; i++)
		{
			M->Enfeitar(Frente[i], LojaU(3.35f + i * 0.6f, 0.37f, 13.37f), i * 70.f, 0.95f, 80 + i);
			M->Enfeitar(Tras[i], LojaU(3.65f + i * 0.6f, 0.57f, 13.62f), i * 50.f, 0.85f, 90 + i);
		}
	}

	// ---- Plantas grandes no canto da frente e plantas penduradas (perto dos vidros) ----
	M->Enfeitar(TEXT("palmeira_rafia"), LojaU(-5.35f, 0.04f, 13.3f), 30.f, 1.2f, 43);
	PlantaPendurada(-4.2f, 13.45f, 2.3f, TEXT("samambaia"), 0.45f, 101);
	PlantaPendurada(-2.7f, 13.3f, 2.3f, TEXT("samambaia_media"), 0.6f, 102);
	PlantaPendurada(4.2f, 13.5f, 2.3f, TEXT("renda_portuguesa"), 0.55f, 103);
	PlantaPendurada(5.4f, 13.5f, 2.3f, TEXT("samambaia"), 0.5f, 104);
	PlantaPendurada(5.0f, 11.0f, 2.3f, TEXT("samambaia_media"), 0.75f, 105);

	// ---- Luminarias (so a peca; as luzes de verdade ficam em Iluminacao) ----
	UMaterialInterface* Quente = M->Emissivo(TEXT("#fff1d6"), 6.f);
	UMaterialInterface* BrancoEsmalte = Tinta(TEXT("#fbfaf6"), 0.35f);
	// Os pendentes do balcao do caixa e a placa CAIXA pendurada ficam no ACaixaLoja (Caixa.cpp); os da mesa de buques
	// em BancadaDeBuques.
	// Trilhos com spots apontados para as tres vitrines.
	struct FLojaTrilho { float XA, ZA, XB, ZB; float AlvoX, AlvoZ; bool bAoLongoDeX; };
	const FLojaTrilho Trilhos[] = { { -4.6f, 11.9f, -2.2f, 11.9f, 0.f, 13.0f, true }, { -4.6f, 5.9f, -2.2f, 5.9f, 0.f, 4.5f, true }, { -4.3f, 7.9f, -4.3f, 9.9f, -5.4f, 0.f, false } };
	for (const FLojaTrilho& T : Trilhos)
	{
		const float YT = LOJA_ALTURA - 0.22f;   // abaixo das vigas
		Haste(LojaU(T.XA, YT, T.ZA), LojaU(T.XB, YT, T.ZB), 1.5f, Escuro);
		Haste(LojaU(T.XA, LOJA_ALTURA - 0.005f, T.ZA), LojaU(T.XA, YT, T.ZA), 0.4f, Escuro);
		Haste(LojaU(T.XB, LOJA_ALTURA - 0.005f, T.ZB), LojaU(T.XB, YT, T.ZB), 0.4f, Escuro);
		for (int32 i = 0; i < 3; i++)
		{
			const float F = (i + 0.5f) / 3.f;
			const float X = FMath::Lerp(T.XA, T.XB, F), Z = FMath::Lerp(T.ZA, T.ZB, F);
			const FVector Base = LojaU(X, YT - 0.06f, Z);
			const FVector Alvo = T.bAoLongoDeX ? LojaU(X, 0.9f, T.AlvoZ) : LojaU(T.AlvoX, 0.9f, Z);
			const FVector Dir = (Alvo - Base).GetSafeNormal();
			const FRotator G = FRotationMatrix::MakeFromZ(Dir).Rotator();
			Haste(LojaU(X, YT, Z), Base, 0.8f, Escuro);
			Inst(1, Escuro, FTransform(G, Base + Dir * 7.f, FVector(0.07f, 0.07f, 0.14f)), false, false);
			Inst(1, Quente, FTransform(G, Base + Dir * 14.2f, FVector(0.055f, 0.055f, 0.005f)), false, false);
		}
	}
	// Plafons redondos no corredor da entrada e no meio da loja.
	for (const FVector2f& P : { FVector2f(0.f, 10.5f), FVector2f(0.4f, 6.0f) })
	{
		Cilindro(P.X, LOJA_ALTURA - 0.02f, P.Y, 0.46f, 0.03f, BrancoEsmalte, false, false);
		Cilindro(P.X, LOJA_ALTURA - 0.036f, P.Y, 0.4f, 0.01f, M->Emissivo(TEXT("#fffaf0"), 5.f), false, false);
	}
	// Ventilador de teto: haste, canopla, motor e a cupula de luz (as pas giram no Tick).
	{
		UMaterialInterface* Bronze = Tinta(TEXT("#8c6a43"), 0.4f, 0.6f);
		Haste(LojaU(LOJA_VENT_X, LOJA_ALTURA - 0.005f, LOJA_VENT_Z), LojaU(LOJA_VENT_X, LOJA_VENT_Y + 0.08f, LOJA_VENT_Z), 1.5f, Bronze);
		Cilindro(LOJA_VENT_X, LOJA_ALTURA - 0.04f, LOJA_VENT_Z, 0.14f, 0.06f, Bronze, false, false);
		Cilindro(LOJA_VENT_X, LOJA_VENT_Y + 0.045f, LOJA_VENT_Z, 0.24f, 0.13f, Bronze, false, false);
		Inst(2, M->Emissivo(TEXT("#fff3dc"), 3.f), FTransform(FRotator::ZeroRotator, LojaU(LOJA_VENT_X, LOJA_VENT_Y - 0.07f, LOJA_VENT_Z), FVector(0.22f, 0.22f, 0.12f)), false, false);
	}
}

// ======================= luzes =======================

void ALojaFlor::Iluminacao()
{
	// Seis luzes fortes por dentro (com sombra, para nao vazar pelas paredes) e duas na fachada so a noite.
	struct FLojaLuz { float X, Y, Z, Cd; };
	const FLojaLuz Internas[] = {
		{ LOJA_CAIXA_X, 2.5f, LOJA_CAIXA_Z, LOJA_LUZ_CD },          // balcao (embaixo dos pendentes)
		{ LOJA_VENT_X, 2.8f, LOJA_VENT_Z, LOJA_LUZ_CD },            // ventilador / mesa redonda
		{ -3.4f, 3.1f, 11.7f, LOJA_LUZ_CD * 0.85f },                // vitrine da frente
		{ -3.9f, 3.1f, 6.3f, LOJA_LUZ_CD * 0.9f },                  // vitrines do fundo e da esquerda
		{ 1.6f, 3.1f, 5.6f, LOJA_LUZ_CD * 0.9f },                   // geladeira e mesa de buques
		{ 3.9f, 3.1f, 11.8f, LOJA_LUZ_CD * 0.85f },                 // estante de baldes e fila
	};
	for (const FLojaLuz& L : Internas)
		NovaLuz(LojaU(L.X, L.Y, L.Z), L.Cd, LOJA_LUZ_RAIO, LOJA_LUZ_COR, true);
	LuzesNoite.Add(NovaLuz(LojaU(0.f, 2.3f, LOJA_Z1 + 0.75f), LOJA_LUZ_FORA_CD, LOJA_LUZ_FORA_RAIO, LOJA_LUZ_FORA_COR, false));
	LuzesNoite.Add(NovaLuz(LojaU(0.f, LOJA_PLATIBANDA + 0.2f, LOJA_Z1 + 0.75f), LOJA_LUZ_FORA_CD * 0.8f, LOJA_LUZ_FORA_RAIO * 0.75f, LOJA_LUZ_FORA_COR, false));
	AtualizarNoite();
}

// ======================= partes moveis =======================

// ======================= porta dos fundos (para o deposito; dali para o patio, as estufas e a doca) =======================

void ALojaFlor::PortaDosFundos()
{
	const float X0 = LOJA_FUNDOS_X0, X1 = LOJA_FUNDOS_X1, XC = (X0 + X1) / 2.f, AltV = LOJA_FUNDOS_ALT;
	const float ZDentro = LOJA_Z0 + LOJA_MEIA_PAREDE, ZFora = LOJA_Z0 - LOJA_MEIA_PAREDE;
	UMaterialInterface* Guarnicao = Tinta(TEXT("#ffffff"), 0.6f);
	UMaterialInterface* Verde = Tinta(TEXT("#2f5d46"), 0.45f, 0.35f);
	UMaterialInterface* VerdeClaro = Tinta(TEXT("#3d7259"), 0.5f, 0.3f);
	UMaterialInterface* Inox = Tinta(TEXT("#cfd5d8"), 0.3f, 0.8f);
	UMaterialInterface* Granito = Tinta(TEXT("#d9d3c9"), 0.4f);

	// Soleira de granito com colisao (liga o piso da loja ao piso do deposito) e guarnicoes dos dois lados.
	M->Caixa(XC, 0.015f, LOJA_Z0, X1 - X0, 0.03f, LOJA_PAREDE + 0.02f, Granito);
	for (float Z : { ZDentro + 0.025f, ZFora - 0.025f })
	{
		for (float S : { -1.f, 1.f })
			Cubo(XC + S * ((X1 - X0) / 2.f + 0.035f), (AltV + 0.07f) / 2.f, Z, 0.07f, AltV + 0.07f, 0.05f, Guarnicao, false);
		Cubo(XC, AltV + 0.035f, Z, X1 - X0 + 0.14f, 0.07f, 0.05f, Guarnicao, false);
	}

	// Folha de abrir (dobradica no lado da geladeira, junto da face de fora: abre para fora e encosta na parede).
	const float W = X1 - X0 - 0.03f, HF = AltV - 0.04f;
	PortaFundos = Pivo(nullptr, LojaU(X0 + 0.015f, 0.f, ZFora + 0.03f));
	const float YC = W / 2.f * 100.f, ZC = (HF / 2.f + 0.02f) * 100.f;
	UStaticMeshComponent* Folha = Peca(PortaFundos, 0, FVector(0.f, YC, ZC), FRotator::ZeroRotator, FVector(0.04f, W, HF), Verde);
	Folha->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Folha->SetCollisionResponseToAllChannels(ECR_Block);
	Folha->SetCastShadow(true);
	for (float L : { -1.f, 1.f })
	{
		// Almofadas (dois paineis rebaixados), visor de vidro, chapa de chute e macaneta de alavanca.
		const float X = L * 2.2f;
		Peca(PortaFundos, 0, FVector(X, YC, (0.55f) * 100.f), FRotator::ZeroRotator, FVector(0.005f, W - 0.24f, 0.62f), VerdeClaro);
		Peca(PortaFundos, 0, FVector(X, YC, (1.62f) * 100.f), FRotator::ZeroRotator, FVector(0.005f, W - 0.24f, 0.62f), M->Filme(TEXT("#cfe6ee"), 0.35f));
		Peca(PortaFundos, 0, FVector(X, YC, 0.14f * 100.f), FRotator::ZeroRotator, FVector(0.004f, W - 0.06f, 0.22f), Inox);
		const float YM = (W - 0.09f) * 100.f;
		Peca(PortaFundos, 1, FVector(L * 3.f, YM, 100.f), FRotator(90.f, 0.f, 0.f), FVector(0.05f, 0.05f, 0.03f), Inox);
		Peca(PortaFundos, 0, FVector(L * 4.6f, YM - 6.f, 100.f), FRotator::ZeroRotator, FVector(0.02f, 0.14f, 0.02f), Inox);
	}
	for (float ZD : { 0.25f, AltV - 0.3f })
		Peca(PortaFundos, 1, FVector(-1.f, 0.f, ZD * 100.f), FRotator::ZeroRotator, FVector(0.025f, 0.025f, 0.1f), Inox);

	// Dentro: tapete e plaquinha indicando o patio.
	Cubo(XC, 0.035f, ZDentro + 0.4f, 0.9f, 0.006f, 0.55f, Tinta(TEXT("#5a4a3a"), 0.98f), false);
	Cubo(XC, AltV + 0.2f, ZDentro + 0.01f, 0.85f, 0.13f, 0.01f, Guarnicao, false);
	Escrever(TEXT("DEPOSITO  -  CAMARA FRIA"), LojaU(XC, AltV + 0.2f, ZDentro + 0.018f), FRotator::ZeroRotator, 4.f, FColor(47, 93, 70));

	// Do lado do deposito: placa "LOJA" em cima do vao (a marquise e a luz de fora agora ficam na porta de servico
	// do deposito, em Deposito.cpp).
	Cubo(XC, AltV + 0.2f, ZFora - 0.01f, 0.95f, 0.16f, 0.015f, Verde, false);
	Escrever(TEXT("LOJA"), LojaU(XC, AltV + 0.2f, ZFora - 0.02f), FRotator(0.f, 180.f, 0.f), 6.f, FColor::White);
}

void ALojaFlor::PartesMoveis()
{
	UMaterialInterface* Vidro = M->Filme(TEXT("#d6eef7"), 0.14f);
	UMaterialInterface* Esquadria = Tinta(TEXT("#2f5d46"), 0.45f, 0.35f);
	UMaterialInterface* Inox = Tinta(TEXT("#cfd5d8"), 0.3f, 0.8f);
	UMaterialInterface* Branco = Tinta(TEXT("#ffffff"), 0.6f);
	UMaterialInterface* Escuro = Tinta(TEXT("#2b2b2b"), 0.6f);
	MatAberto = Tinta(TEXT("#2e9d5b"), 0.6f);
	MatFechado = Tinta(TEXT("#c0392b"), 0.6f);

	// ---- Porta de vidro automatica: duas folhas de correr por dentro da fachada ----
	const float W = LOJA_FOLHA_LARG, HF = LOJA_FOLHA_ALT;
	for (float S : { -1.f, 1.f })
	{
		USceneComponent* Folha = Pivo(nullptr, LojaU(S * (W / 2.f - 0.01f), LOJA_FOLHA_Y, LOJA_PORTA_Z));
		Peca(Folha, 0, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.012f, W - 0.1f, HF - 0.16f), Vidro);
		for (float L : { -1.f, 1.f })
			Peca(Folha, 0, FVector(0.f, L * (W / 2.f - 0.025f) * 100.f, 0.f), FRotator::ZeroRotator, FVector(0.05f, 0.05f, HF), Esquadria);
		Peca(Folha, 0, FVector(0.f, 0.f, (HF / 2.f - 0.04f) * 100.f), FRotator::ZeroRotator, FVector(0.05f, W, 0.08f), Esquadria);
		Peca(Folha, 0, FVector(0.f, 0.f, -(HF / 2.f - 0.06f) * 100.f), FRotator::ZeroRotator, FVector(0.05f, W, 0.12f), Esquadria);
		// Puxador vertical dos dois lados, junto do encontro das folhas.
		const float YP = -S * (W / 2.f - 0.12f) * 100.f;
		for (float Lado : { -1.f, 1.f })
			Peca(Folha, 1, FVector(Lado * 3.5f, YP, 5.f), FRotator::ZeroRotator, FVector(0.025f, 0.025f, 0.7f), Inox);
		if (S < 0.f) { FolhaPortaE = Folha; PortaBaseE = Folha->GetRelativeLocation(); }
		else { FolhaPortaD = Folha; PortaBaseD = Folha->GetRelativeLocation(); }
	}

	// ---- Plaquinha ABERTO / FECHADO pendurada na folha direita (vira com o horario) ----
	if (FolhaPortaD)
	{
		const float YPlaca = (1.58f - LOJA_FOLHA_Y) * 100.f;
		const float YVentosa = (1.8f - LOJA_FOLHA_Y) * 100.f;
		const float XFora = 4.5f;   // cm para fora do vidro (fica antes da face interna da fachada)
		PlacaPivo = Pivo(FolhaPortaD, FVector(XFora, 0.f, YPlaca));
		Peca(PlacaPivo, 0, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.008f, 0.36f, 0.15f), Branco);
		PlacaFrente = Peca(PlacaPivo, 0, FVector(0.3f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.006f, 0.34f, 0.13f), MatAberto);
		PlacaVerso = Peca(PlacaPivo, 0, FVector(-0.3f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.006f, 0.34f, 0.13f), MatFechado);
		PlacaTextoFora = Escrever(TEXT("ABERTO"), FVector(0.7f, 0.f, 0.f), FRotator::ZeroRotator, 7.f, FColor::White, 1, PlacaPivo);
		PlacaTextoDentro = Escrever(TEXT("FECHADO"), FVector(-0.7f, 0.f, 0.f), FRotator(0.f, 180.f, 0.f), 6.f, FColor::White, 1, PlacaPivo);
		// Ventosa e cordinha em V (presas na folha: nao amassam quando a placa vira).
		const FVector Ventosa(XFora, 0.f, YVentosa);
		Peca(FolhaPortaD, 2, Ventosa, FRotator::ZeroRotator, FVector(0.02f), Branco);
		for (float L : { -1.f, 1.f })
		{
			const FVector Ponta(XFora, L * 14.f, YPlaca + 7.f);
			const FVector D = Ponta - Ventosa;
			Peca(FolhaPortaD, 1, (Ponta + Ventosa) * 0.5f, FRotationMatrix::MakeFromZ(D.GetSafeNormal()).Rotator(), FVector(0.004f, 0.004f, D.Size() / 100.f), Escuro);
		}
		const float H0 = M->HoraDoDia();
		const bool bAbertaAgora = H0 >= LOJA_ABRE && H0 < LOJA_FECHA;
		MostrarPlaca(bAbertaAgora);
		bPlacaAlvo = bAbertaAgora;
	}

	// ---- Sininho de porta (balanca quando a porta abre) ----
	Sininho = Pivo(nullptr, LojaU(0.25f, 2.45f, LOJA_PORTA_Z - 0.16f));
	{
		UMaterialInterface* Latao = Tinta(TEXT("#d4a64a"), 0.3f, 0.8f);
		Peca(Sininho, 1, FVector(0.f, 0.f, -3.f), FRotator::ZeroRotator, FVector(0.008f, 0.008f, 0.06f), Latao);
		Peca(Sininho, 3, FVector(0.f, 0.f, -10.f), FRotator::ZeroRotator, FVector(0.09f, 0.09f, 0.09f), Latao);
		Peca(Sininho, 2, FVector(0.f, 0.f, -15.f), FRotator::ZeroRotator, FVector(0.025f), Latao);
	}

	// ---- Pas do ventilador de teto ----
	Ventilador = Pivo(nullptr, LojaU(LOJA_VENT_X, LOJA_VENT_Y, LOJA_VENT_Z));
	{
		UMaterialInterface* Pa = Tinta(TEXT("#a8754a"), 0.6f);
		for (int32 i = 0; i < LOJA_VENT_PAS; i++)
		{
			const float Graus = 360.f * i / LOJA_VENT_PAS;
			const FVector Dir = FRotator(0.f, Graus, 0.f).Vector();
			Peca(Ventilador, 0, Dir * 40.f, FRotator(0.f, Graus, 8.f), FVector(0.5f, 0.13f, 0.012f), Pa);
		}
	}

	// ---- Ponteiros do relogio ----
	const float ZRel = LOJA_Z0 + LOJA_MEIA_PAREDE;
	PonteiroHora = Pivo(nullptr, LojaU(LOJA_RELOGIO_X, LOJA_RELOGIO_Y, ZRel + 0.05f));
	Peca(PonteiroHora, 0, FVector(0.f, 0.f, 4.5f), FRotator::ZeroRotator, FVector(0.004f, 0.018f, 0.11f), Escuro);
	PonteiroMinuto = Pivo(nullptr, LojaU(LOJA_RELOGIO_X, LOJA_RELOGIO_Y, ZRel + 0.055f));
	Peca(PonteiroMinuto, 0, FVector(0.f, 0.f, 6.5f), FRotator::ZeroRotator, FVector(0.004f, 0.012f, 0.15f), Escuro);
	Peca(PonteiroMinuto, 2, FVector(0.3f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.02f), Escuro);
	AtualizarRelogio();

	// ---- Sons (componentes do mundo, tocados quando precisa) ----
	SomSino = M->Som(TEXT("sino_porta"), LojaU(0.25f, 2.4f, LOJA_PORTA_Z - 0.16f), 0.7f, 2000.f, false);
	SomCaixa = M->Som(TEXT("caixa_registradora"), Balcao(), 0.8f, 1500.f, false);
	SomPapel = M->Som(TEXT("papel_buque"), Balcao(), 0.5f, 1000.f, false);
}

// ======================= tick: o que se mexe =======================

void ALojaFlor::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M || !GetWorld()) return;
	const float Agora = GetWorld()->GetTimeSeconds();
	AtualizarPortas(Dt, Agora);
	AtualizarPortaFundos(Dt);
	AtualizarPlaca(Dt);
	AtualizarRelogio();
	AtualizarNoite();
	if (Ventilador) Ventilador->AddLocalRotation(FRotator(0.f, LOJA_VENTILADOR_GRAUS * Dt, 0.f));
	EtiquetaEspera -= Dt;
	if (EtiquetaEspera <= 0.f)
	{
		EtiquetaEspera = LOJA_ETIQUETA_CONFERE;
		AtualizarEtiquetas();
	}
	if (Sininho)
	{
		const float T = Agora - InicioSino;
		if (T >= 0.f && T < LOJA_SINO_BALANCO + 0.1f)
		{
			const float Balanco = T < LOJA_SINO_BALANCO ? 28.f * FMath::Sin(T * 17.f) * FMath::Exp(-2.2f * T) : 0.f;
			Sininho->SetRelativeRotation(FRotator(0.f, 0.f, Balanco));
		}
	}
	if (PapelEm > 0.f && Agora >= PapelEm)
	{
		PapelEm = -1.f;
		if (SomPapel) SomPapel->Play();
	}
}

void ALojaFlor::AtualizarPortas(float Dt, float Agora)
{
	if (!FolhaPortaE || !FolhaPortaD) return;
	// Abre quando o jogador ou algum cliente chega perto da porta (dos dois lados).
	const FVector Centro = LojaU(0.f, 0.f, LOJA_Z1);
	auto Perto = [&Centro](const AActor* A) { return A && FVector::DistSquared2D(A->GetActorLocation(), Centro) < FMath::Square(LOJA_PORTA_RAIO); };
	bool bAlguem = Perto(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!bAlguem)
		for (const ACliente* C : M->ListaClientes())
			if (IsValid(C) && Perto(C))
			{
				bAlguem = true;
				break;
			}
	if (bAlguem && Abertura < 0.05f && Agora - InicioSino > LOJA_SINO_INTERVALO)
	{
		InicioSino = Agora;
		if (SomSino) SomSino->Play();
	}
	const float Antes = Abertura;
	Abertura = FMath::FInterpConstantTo(Abertura, bAlguem ? 1.f : 0.f, Dt, LOJA_PORTA_VEL);
	if (Abertura != Antes)
	{
		const float Desloc = FMath::SmoothStep(0.f, 1.f, Abertura) * LOJA_PORTA_CURSO;
		FolhaPortaE->SetRelativeLocation(PortaBaseE - FVector(0.f, Desloc, 0.f));
		FolhaPortaD->SetRelativeLocation(PortaBaseD + FVector(0.f, Desloc, 0.f));
	}
}

void ALojaFlor::AtualizarPortaFundos(float Dt)
{
	if (!PortaFundos) return;
	// So o jogador usa a porta dos fundos (clientes entram pela frente); abre para fora, como porta de servico.
	const APawn* J = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Centro = LojaU((LOJA_FUNDOS_X0 + LOJA_FUNDOS_X1) / 2.f, 0.f, LOJA_Z0);
	const bool bPerto = J && FVector::DistSquared2D(J->GetActorLocation(), Centro) < FMath::Square(LOJA_FUNDOS_RAIO);
	const float Antes = AberturaFundos;
	AberturaFundos = FMath::FInterpConstantTo(AberturaFundos, bPerto ? 1.f : 0.f, Dt, LOJA_FUNDOS_VEL);
	if (AberturaFundos != Antes)
		PortaFundos->SetRelativeRotation(FRotator(0.f, FMath::SmoothStep(0.f, 1.f, AberturaFundos) * LOJA_FUNDOS_GIRO, 0.f));
}

void ALojaFlor::MostrarPlaca(bool bAberta)
{
	bPlacaAberta = bAberta;
	if (PlacaFrente) PlacaFrente->SetMaterial(0, bAberta ? MatAberto : MatFechado);
	if (PlacaVerso) PlacaVerso->SetMaterial(0, bAberta ? MatFechado : MatAberto);
	if (PlacaTextoFora) PlacaTextoFora->SetText(FText::FromString(bAberta ? TEXT("ABERTO") : TEXT("FECHADO")));
	if (PlacaTextoDentro) PlacaTextoDentro->SetText(FText::FromString(bAberta ? TEXT("FECHADO") : TEXT("ABERTO")));
}

void ALojaFlor::AtualizarPlaca(float Dt)
{
	if (!PlacaPivo) return;
	const float HoraAgora = M->HoraDoDia();
	const bool bDeveAbrir = HoraAgora >= LOJA_ABRE && HoraAgora < LOJA_FECHA;
	if (PlacaGiro >= 1.f)
	{
		if (bDeveAbrir == bPlacaAberta) return;
		bPlacaAlvo = bDeveAbrir;
		PlacaGiro = 0.f;
	}
	// Vira "de lado": a placa afina ate sumir, troca o lado e volta a abrir.
	PlacaGiro = FMath::Min(1.f, PlacaGiro + Dt / LOJA_PLACA_VIRADA);
	if (PlacaGiro >= 0.5f && bPlacaAberta != bPlacaAlvo) MostrarPlaca(bPlacaAlvo);
	const float Larg = FMath::Max(0.03f, FMath::Abs(FMath::Cos(PlacaGiro * UE_PI)));
	PlacaPivo->SetRelativeScale3D(FVector(1.f, Larg, 1.f));
}

void ALojaFlor::AtualizarRelogio()
{
	if (!PonteiroHora || !PonteiroMinuto || !M) return;
	const float HoraAgora = M->HoraDoDia();
	const int32 Minuto = FMath::FloorToInt(HoraAgora * 60.f);
	if (Minuto == MinutoRelogio) return;
	MinutoRelogio = Minuto;
	const float GrausHora = FMath::Fmod(HoraAgora, 12.f) / 12.f * 360.f;
	const float GrausMin = FMath::Fmod(HoraAgora * 60.f, 60.f) / 60.f * 360.f;
	// Roll positivo leva o ponteiro (+Z) para +Y; o sentido horario visto de dentro vai para -Y.
	PonteiroHora->SetRelativeRotation(FRotator(0.f, 0.f, -GrausHora));
	PonteiroMinuto->SetRelativeRotation(FRotator(0.f, 0.f, -GrausMin));
}

void ALojaFlor::AtualizarNoite()
{
	if (!M) return;
	const float HoraAgora = M->HoraDoDia();
	const int32 Noite = (HoraAgora >= LOJA_NOITE_INI || HoraAgora < LOJA_NOITE_FIM) ? 1 : 0;
	if (Noite == EstadoNoite) return;
	EstadoNoite = Noite;
	for (UPointLightComponent* L : LuzesNoite)
		if (L) L->SetVisibility(Noite == 1);
}

void ALojaFlor::AoVender(ACliente* Cliente, bool bPeloAtendente)
{
	// Registradora na hora (a gaveta do dinheiro pula para fora e fecha sozinha) e o papel do embrulho logo depois.
	if (SomCaixa) SomCaixa->Play();
	if (SomPapel && GetWorld()) PapelEm = GetWorld()->GetTimeSeconds() + LOJA_PAPEL_ATRASO;
	if (PartesLoja && GavetaRegistradora != INDEX_NONE)
	{
		PartesLoja->AbrirParte(GavetaRegistradora, true);
		PartesLoja->FecharDepois(GavetaRegistradora, LOJA_GAVETA_VENDA);
	}
	// Tela do PDV: "PAGO" com o valor da venda.
	if (CaixaAtor) CaixaAtor->AoVender();
}

// ======================= partes que abrem: gavetas, armario, geladeira =======================

USceneComponent* ALojaFlor::NovaGaveta(const FString& Nome, const FString& Conteudo, float X, float Y, float Z, const FVector& Frente, float L, float A, float P, float Curso,
	UMaterialInterface* MatFrente, UMaterialInterface* MatCaixa, UMaterialInterface* MatPuxador, int32* OutIndice)
{
	const int32 Indice = PartesLoja
		? PartesLoja->NovaGaveta(Nome, Conteudo, M->MalhaBasica(0), LojaU(X, Y, Z), Frente, L * 100.f, A * 100.f, P * 100.f, Curso * 100.f, MatFrente, MatCaixa, MatPuxador)
		: INDEX_NONE;
	if (OutIndice) *OutIndice = Indice;
	if (PartesLoja && Indice != INDEX_NONE)
		if (USoundBase* SomGaveta = M->CarregarSom(TEXT("gaveta"))) PartesLoja->DefinirSons(Indice, SomGaveta, SomGaveta, 0.45f);
	return PartesLoja ? PartesLoja->PivoDe(Indice) : nullptr;
}

void ALojaFlor::NaGaveta(USceneComponent* Gaveta, int32 Forma, const FVector& PosCm, const FRotator& Giro, const FVector& Escala, UMaterialInterface* Mat)
{
	if (Gaveta) Peca(Gaveta, Forma, PosCm, Giro, Escala, Mat);
}

void ALojaFlor::RecheioGaveta(USceneComponent* Gaveta, int32 Tipo, float L, float P, float A)
{
	if (!Gaveta) return;
	// Coordenadas no pivo da gaveta (cm): X para fora (0 = frente), Y de lado, Z para cima (0 = meio da frente).
	const float Z0 = -A * 0.5f + 1.5f;     // fundo de dentro
	const float XM = -P * 0.5f;             // meio da profundidade
	const float YL = L * 0.5f - 4.f;        // meia largura util
	auto Coisa = [this, Gaveta](int32 Forma, const FVector& Pos, const FRotator& Rot, const FVector& Esc, const TCHAR* CorCoisa, float RugCoisa, float MetalCoisa)
	{
		NaGaveta(Gaveta, Forma, Pos, Rot, Esc, Tinta(CorCoisa, RugCoisa, MetalCoisa));
	};
	// Tesoura (ou alicate) deitada: duas laminas cruzadas e dois aneis do cabo.
	auto Tesoura = [&Coisa](const FVector& Centro, float Yaw, const TCHAR* CorCabo)
	{
		for (float Lado : { -1.f, 1.f })
		{
			const FRotator Lamina(0.f, Yaw + Lado * 10.f, 0.f);
			Coisa(0, Centro + Lamina.RotateVector(FVector(4.f, 0.f, 0.f)), Lamina, FVector(0.13f, 0.012f, 0.004f), TEXT("#cfd5d8"), 0.3f, 0.8f);
			Coisa(1, Centro + Lamina.RotateVector(FVector(-5.5f, Lado * 1.6f, 0.f)), FRotator::ZeroRotator, FVector(0.035f, 0.035f, 0.006f), CorCabo, 0.5f, 0.f);
		}
	};
	switch (Tipo)
	{
	case LojaRecTesouras:
	{
		Tesoura(FVector(XM + 6.f, -YL * 0.45f, Z0 + 0.3f), 80.f, TEXT("#e53935"));
		Tesoura(FVector(XM - 8.f, -YL * 0.05f, Z0 + 0.3f), 100.f, TEXT("#1f5e42"));
		const TCHAR* Fitas[] = { TEXT("#e2477e"), TEXT("#c8102e"), TEXT("#d4a64a") };
		for (int32 k = 0; k < 3; k++)
			Coisa(1, FVector(XM + (k - 1) * 9.f, YL * 0.55f, Z0 + 1.2f), FRotator::ZeroRotator, FVector(0.07f, 0.07f, 0.024f), Fitas[k], 0.5f, 0.f);
		break;
	}
	case LojaRecCartoes:
	{
		const TCHAR* Cartoes[] = { TEXT("#fbfbf7"), TEXT("#f8cddc"), TEXT("#c79a66"), TEXT("#cdeedb") };
		for (int32 k = 0; k < 4; k++)
			Coisa(0, FVector(XM + 5.f, -YL * 0.45f, Z0 + 0.2f + k * 0.35f), FRotator(0.f, k * 7.f, 0.f), FVector(0.09f, 0.06f, 0.003f), Cartoes[k], 0.8f, 0.f);
		const TCHAR* Canetas[] = { TEXT("#1d4f91"), TEXT("#c0392b"), TEXT("#2b2b2b") };
		for (int32 k = 0; k < 3; k++)
			Coisa(1, FVector(XM, YL * 0.15f + k * 2.5f, Z0 + 0.6f), FRotator(90.f, 0.f, 0.f), FVector(0.01f, 0.01f, 0.14f), Canetas[k], 0.4f, 0.f);
		Coisa(0, FVector(XM - 2.f, YL * 0.65f, Z0 + 0.2f), FRotator(0.f, -8.f, 0.f), FVector(0.12f, 0.17f, 0.004f), TEXT("#f3e3c3"), 0.9f, 0.f);
		break;
	}
	case LojaRecNotas:
	{
		Coisa(0, FVector(XM + 3.f, -YL * 0.5f, Z0 + 1.f), FRotator(0.f, 5.f, 0.f), FVector(0.15f, 0.1f, 0.02f), TEXT("#fff3b0"), 0.9f, 0.f);
		for (int32 k = 0; k < 4; k++)
			Coisa(0, FVector(XM - 2.f + k, YL * 0.05f, Z0 + 0.15f + k * 0.2f), FRotator(0.f, -6.f + k * 4.f, 0.f), FVector(0.21f, 0.15f, 0.002f), TEXT("#fbfbf7"), 0.9f, 0.f);
		Coisa(0, FVector(XM, YL * 0.7f, Z0 + 2.f), FRotator(0.f, 90.f, 0.f), FVector(0.13f, 0.035f, 0.035f), TEXT("#2b2b2b"), 0.5f, 0.f);
		Coisa(0, FVector(XM, YL * 0.7f, Z0 + 4.f), FRotator(0.f, 90.f, 0.f), FVector(0.12f, 0.03f, 0.012f), TEXT("#c0392b"), 0.5f, 0.f);
		break;
	}
	case LojaRecEtiquetas:
	{
		Coisa(1, FVector(XM + 5.f, -YL * 0.5f, Z0 + 1.f), FRotator::ZeroRotator, FVector(0.07f, 0.07f, 0.02f), TEXT("#e8dcc0"), 0.3f, 0.f);
		Coisa(1, FVector(XM - 6.f, -YL * 0.1f, Z0 + 1.5f), FRotator::ZeroRotator, FVector(0.06f, 0.06f, 0.03f), TEXT("#ffffff"), 0.6f, 0.f);
		Coisa(1, FVector(XM, YL * 0.4f, Z0 + 3.5f), FRotator::ZeroRotator, FVector(0.06f, 0.06f, 0.07f), TEXT("#c8a77a"), 0.95f, 0.f);
		for (int32 k = 0; k < 3; k++)
			Coisa(0, FVector(XM + 8.f - k * 3.f, YL * 0.75f, Z0 + 0.2f + k * 0.2f), FRotator(0.f, k * 15.f, 0.f), FVector(0.07f, 0.04f, 0.003f), TEXT("#c79a66"), 0.9f, 0.f);
		break;
	}
	case LojaRecDinheiro:
	{
		// Cinco compartimentos de notas (R$ 2, 5, 10, 20, 50) e a bandeja de moedas na frente.
		const TCHAR* Notas[] = { TEXT("#7fa6c9"), TEXT("#a58bc7"), TEXT("#d77a6f"), TEXT("#e9b44c"), TEXT("#c98d4e") };
		for (int32 k = 0; k < 5; k++)
		{
			const float YN = -12.f + k * 6.f;
			Coisa(0, FVector(XM - 3.f, YN, Z0 + 0.6f), FRotator::ZeroRotator, FVector(0.15f, 0.052f, 0.012f), Notas[k], 0.85f, 0.f);
			if (k < 4) Coisa(0, FVector(XM - 3.f, YN + 3.f, Z0 + 1.5f), FRotator::ZeroRotator, FVector(0.2f, 0.003f, 0.03f), TEXT("#2f3a40"), 0.5f, 0.f);
		}
		for (int32 k = 0; k < 6; k++)
			Coisa(1, FVector(-6.5f, -11.f + k * 4.4f, Z0 + 0.4f), FRotator::ZeroRotator, FVector(0.022f, 0.022f, 0.006f), k % 2 ? TEXT("#d4a64a") : TEXT("#c0c4c8"), 0.3f, 0.8f);
		break;
	}
	case LojaRecFerramentas:
	{
		Tesoura(FVector(XM + 8.f, -YL * 0.5f, Z0 + 0.3f), 75.f, TEXT("#c0392b"));
		Coisa(1, FVector(XM - 8.f, YL * 0.55f, Z0 + 2.5f), FRotator::ZeroRotator, FVector(0.07f, 0.07f, 0.05f), TEXT("#3f7a3a"), 0.6f, 0.f);
		Coisa(0, FVector(XM + 6.f, YL * 0.1f, Z0 + 2.f), FRotator(0.f, 20.f, 0.f), FVector(0.14f, 0.03f, 0.04f), TEXT("#2b2b2b"), 0.5f, 0.f);
		Coisa(0, FVector(XM + 1.f, YL * 0.12f, Z0 + 1.5f), FRotator(0.f, 20.f, 0.f), FVector(0.03f, 0.08f, 0.03f), TEXT("#2b2b2b"), 0.5f, 0.f);
		for (int32 k = 0; k < 3; k++)
			Coisa(1, FVector(XM - 12.f, -YL * 0.1f + k * 1.6f, Z0 + 0.6f), FRotator(90.f, 0.f, 0.f), FVector(0.012f, 0.012f, 0.1f), TEXT("#f4f1e6"), 0.3f, 0.f);
		break;
	}
	case LojaRecFloral:
	{
		for (int32 k = 0; k < 2; k++)
			Coisa(1, FVector(XM + 8.f, -YL * 0.6f + k * 7.f, Z0 + 0.8f), FRotator::ZeroRotator, FVector(0.05f, 0.05f, 0.015f), TEXT("#5b8c3a"), 0.6f, 0.f);
		Coisa(0, FVector(XM - 6.f, -YL * 0.4f, Z0 + 1.f), FRotator(0.f, 12.f, 0.f), FVector(0.06f, 0.04f, 0.02f), TEXT("#d9d9d9"), 0.4f, 0.5f);
		for (int32 k = 0; k < 3; k++)
			Coisa(0, FVector(XM, YL * 0.2f, Z0 + 0.2f + k * 0.35f), FRotator(0.f, -5.f + k * 6.f, 0.f), FVector(0.09f, 0.06f, 0.003f), k == 1 ? TEXT("#f8cddc") : TEXT("#fbfbf7"), 0.8f, 0.f);
		Tesoura(FVector(XM - 8.f, YL * 0.65f, Z0 + 0.3f), 95.f, TEXT("#f2c12e"));
		break;
	}
	case LojaRecEnvelopes:
	default:
	{
		const TCHAR* Envelopes[] = { TEXT("#f3e3c3"), TEXT("#f8cddc"), TEXT("#fbfbf7"), TEXT("#c79a66") };
		for (int32 k = 0; k < 6; k++)
			Coisa(0, FVector(XM - 12.f + k * 4.f, -YL * 0.3f, Z0 + 5.5f), FRotator(0.f, 0.f, 0.f), FVector(0.004f, 0.16f, 0.11f), Envelopes[k % 4], 0.9f, 0.f);
		for (int32 k = 0; k < 4; k++)
			Coisa(0, FVector(XM + 2.f + k * 2.f, YL * 0.55f, Z0 + 0.2f + k * 0.2f), FRotator(0.f, k * 20.f, 0.f), FVector(0.04f, 0.07f, 0.003f), TEXT("#c79a66"), 0.9f, 0.f);
		Coisa(1, FVector(XM + 12.f, YL * 0.6f, Z0 + 3.f), FRotator::ZeroRotator, FVector(0.06f, 0.06f, 0.06f), TEXT("#c8a77a"), 0.95f, 0.f);
		break;
	}
	}
}

void ALojaFlor::GavetasDoBalcao()
{
	// Lado da atendente (z menor): quatro gavetas logo abaixo do tampo; a gaveta do dinheiro fica na registradora.
	const float ZFun = LOJA_CAIXA_Z - LOJA_CAIXA_FUNDO / 2.f;
	const FVector ParaAtendente(-1.f, 0.f, 0.f);    // -z da Unity
	UMaterialInterface* MatFrente = Tinta(TEXT("#f7f3ea"), 0.7f);
	UMaterialInterface* MatDentro = Tinta(TEXT("#d9c3a0"), 0.85f);
	UMaterialInterface* Latao = Tinta(TEXT("#b08d57"), 0.35f, 0.7f);
	struct FLojaGaveta { float X; const TCHAR* Conteudo; int32 Recheio; };
	const FLojaGaveta Gavetas[] = {
		{ 2.4f, TEXT("Tesouras e fitas de cetim"), LojaRecTesouras },
		{ 3.2f, TEXT("Cartoes de mensagem, canetas e envelopes"), LojaRecCartoes },
		{ 4.0f, TEXT("Notas fiscais, bloco de pedidos e grampeador"), LojaRecNotas },
		{ 4.8f, TEXT("Durex, etiquetas e barbante"), LojaRecEtiquetas },
	};
	for (const FLojaGaveta& Gav : Gavetas)
	{
		USceneComponent* Piv = NovaGaveta(TEXT("Gaveta do balcao"), Gav.Conteudo, Gav.X, 0.8f, ZFun - 0.012f, ParaAtendente,
			0.74f, 0.16f, 0.5f, 0.36f, MatFrente, MatDentro, Latao);
		RecheioGaveta(Piv, Gav.Recheio, 74.f, 50.f, 16.f);
	}
	// Gaveta do dinheiro: embaixo da base da registradora (base: x 4,04..4,46, z 8,3..8,7, y 1,0..1,1).
	const float Topo = LOJA_CAIXA_ALT + 0.05f;
	USceneComponent* Reg = NovaGaveta(TEXT("Gaveta da registradora"), TEXT("Notas e moedas do troco"), 4.25f, Topo + 0.04f, 8.296f, ParaAtendente,
		0.36f, 0.06f, 0.34f, 0.24f, Tinta(TEXT("#2f3a40"), 0.5f), Tinta(TEXT("#3b4850"), 0.6f), Tinta(TEXT("#1f2326"), 0.4f), &GavetaRegistradora);
	RecheioGaveta(Reg, LojaRecDinheiro, 36.f, 34.f, 6.f);
}

void ALojaFlor::ArmarioBaixo()
{
	// Armario baixo da parede direita: caixa oca com duas gavetas em cima e quatro portas embaixo.
	const float XW = LOJA_X1 - LOJA_MEIA_PAREDE;                  // face da parede
	const float XF = XW - LOJA_ARMARIO_FUNDO;                      // face da frente (5,4)
	const float XC = XW - LOJA_ARMARIO_FUNDO / 2.f;
	const float Z0 = LOJA_ARMARIO_Z0, Z1 = LOJA_ARMARIO_Z1, ZC = (Z0 + Z1) / 2.f, H = LOJA_ARMARIO_ALT;
	UMaterialInterface* Branco = Tinta(TEXT("#fbf8f2"), 0.8f);
	UMaterialInterface* Dentro = Tinta(TEXT("#efe9dd"), 0.85f);
	UMaterialInterface* MadeiraTopo = M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#f0d7b4")));
	UMaterialInterface* Inox = Tinta(TEXT("#cfd5d8"), 0.3f, 0.8f);
	UMaterialInterface* Latao = Tinta(TEXT("#b08d57"), 0.35f, 0.7f);
	const FString DicaArm = TEXT("Armario");
	M->Caixa(XW - 0.01f, H / 2.f, ZC, 0.02f, H, Z1 - Z0, Dentro, DicaArm);
	for (float Z : { Z0 + 0.01f, Z1 - 0.01f }) M->Caixa(XC, H / 2.f, Z, LOJA_ARMARIO_FUNDO, H, 0.02f, Branco, DicaArm);
	M->Caixa(XC, 0.04f, ZC, LOJA_ARMARIO_FUNDO, 0.08f, Z1 - Z0, Branco, DicaArm);
	M->Caixa(XC, 0.69f, ZC, LOJA_ARMARIO_FUNDO, 0.02f, Z1 - Z0, Branco, DicaArm);
	M->Caixa(XC, H + 0.015f, ZC, LOJA_ARMARIO_FUNDO + 0.02f, 0.03f, Z1 - Z0 + 0.02f, MadeiraTopo, DicaArm);
	Cubo(XC + 0.01f, 0.37f, ZC, LOJA_ARMARIO_FUNDO - 0.04f, 0.02f, Z1 - Z0 - 0.04f, Dentro, false);    // prateleira
	Cubo(XC + 0.01f, 0.385f, ZC, LOJA_ARMARIO_FUNDO - 0.04f, 0.59f, 0.02f, Branco, false);             // divisoria do meio

	// Dentro (aparece com a porta aberta): objetos modelados e manuseaveis do AManuseaveis (Manuseaveis.cpp).

	// Duas gavetas em cima (0,71..0,88).
	const FVector ParaSala(0.f, -1.f, 0.f);    // -x da Unity
	USceneComponent* G1 = NovaGaveta(TEXT("Gaveta do armario"), TEXT("Cartoes, envelopes e tags de presente"), XF - 0.012f, 0.795f, Z0 + 0.6f, ParaSala,
		1.17f, 0.17f, 0.44f, 0.34f, Branco, Dentro, Latao);
	RecheioGaveta(G1, LojaRecEnvelopes, 117.f, 44.f, 17.f);
	USceneComponent* G2 = NovaGaveta(TEXT("Gaveta do armario"), TEXT("Alicate, arame floral e pistola de cola quente"), XF - 0.012f, 0.795f, Z1 - 0.6f, ParaSala,
		1.17f, 0.17f, 0.44f, 0.34f, Branco, Dentro, Latao);
	RecheioGaveta(G2, LojaRecFerramentas, 117.f, 44.f, 17.f);

	// Quatro portas de abrir (0,09..0,67), duas a duas, com dobradica nas pontas de cada par.
	const float WP = (Z1 - Z0) / 4.f - 0.006f;
	struct FLojaPortaArm { float ZDobradica; float Lado; const TCHAR* Conteudo; };
	const FLojaPortaArm Portas[] = {
		{ Z0 + 0.003f, 1.f, TEXT("Vasos de vidro e caixas de presente") },
		{ ZC - 0.003f, -1.f, TEXT("Vasos de vidro e caixas de presente") },
		{ ZC + 0.003f, 1.f, TEXT("Rolos de celofane, sacolas e spray") },
		{ Z1 - 0.003f, -1.f, TEXT("Rolos de celofane, sacolas e spray") },
	};
	for (const FLojaPortaArm& Po : Portas)
	{
		// Lado +1: a folha vai para +z a partir da dobradica; abre girando para a sala (-x da Unity).
		USceneComponent* Piv = Pivo(nullptr, LojaU(XF - 0.002f, 0.38f, Po.ZDobradica));
		UStaticMeshComponent* Folha = Peca(Piv, 0, FVector(Po.Lado * WP * 50.f, -0.9f, 0.f), FRotator::ZeroRotator, FVector(WP, 0.018f, 0.58f), Branco);
		UPartesMoveis::Miravel(Folha, true);
		Peca(Piv, 0, FVector(Po.Lado * (WP * 100.f - 5.f), -2.4f, 14.f), FRotator::ZeroRotator, FVector(0.012f, 0.012f, 0.12f), Inox);
		const int32 Indice = PartesLoja->Adicionar(TEXT("Porta do armario"), ETipoParte::Porta, Piv, FVector::ZeroVector, FRotator(0.f, -Po.Lado * LOJA_PORTA_ARMARIO_GIRO, 0.f), 0.45f);
		PartesLoja->Alvo(Indice, Folha);
		PartesLoja->DefinirSons(Indice, M->CarregarSom(TEXT("porta_armario")), nullptr, 0.45f);
		PartesLoja->DefinirConteudo(Indice, Po.Conteudo);
	}
}

void ALojaFlor::GavetasDaMesa()
{
	// Duas gavetas embaixo do tampo da mesa de montagem, viradas para quem trabalha (+z).
	const float ZFrente = LOJA_MESA_Z + LOJA_MESA_FUNDO / 2.f + 0.005f;
	const float YG = LOJA_MESA_ALT - 0.05f - 0.065f;
	UMaterialInterface* Madeira = Tinta(TEXT("#b9875a"), 0.75f);
	UMaterialInterface* MatDentro = Tinta(TEXT("#d9c3a0"), 0.85f);
	UMaterialInterface* Latao = Tinta(TEXT("#b08d57"), 0.35f, 0.7f);
	const FVector ParaFrente(1.f, 0.f, 0.f);
	USceneComponent* G1 = NovaGaveta(TEXT("Gaveta da mesa de montagem"), TEXT("Tesoura de poda, alicate e arame floral"), 2.45f, YG, ZFrente, ParaFrente,
		0.7f, 0.11f, 0.6f, 0.42f, Madeira, MatDentro, Latao);
	RecheioGaveta(G1, LojaRecFerramentas, 70.f, 60.f, 11.f);
	USceneComponent* G2 = NovaGaveta(TEXT("Gaveta da mesa de montagem"), TEXT("Fita floral, cartoes e grampos"), 3.95f, YG, ZFrente, ParaFrente,
		0.7f, 0.11f, 0.6f, 0.42f, Madeira, MatDentro, Latao);
	RecheioGaveta(G2, LojaRecFloral, 70.f, 60.f, 11.f);
}

void ALojaFlor::PortasDaGeladeira()
{
	// Duas folhas de vidro com caixilho de inox; cada uma gira na dobradica da sua ponta e abre para a loja (+z).
	const float GX = LOJA_GEL_X, GL = LOJA_GEL_LARG, ZFrente = LOJA_GEL_Z + LOJA_GEL_FUNDO / 2.f;
	const float WF = (GL - 0.12f) / 2.f, HF = 1.51f, YC = 0.995f;
	UMaterialInterface* Vidro = M->Filme(TEXT("#e4f4ff"), 0.12f);
	UMaterialInterface* Inox = Tinta(TEXT("#cfd5d8"), 0.3f, 0.8f);
	for (float S : { -1.f, 1.f })
	{
		const float Para = -S;    // da dobradica para o puxador, em Y da Unreal (x da Unity)
		USceneComponent* Piv = Pivo(nullptr, LojaU(GX + S * (GL / 2.f - 0.06f), YC, ZFrente - 0.015f));
		UStaticMeshComponent* Folha = Peca(Piv, 0, FVector(0.f, Para * WF * 50.f, 0.f), FRotator::ZeroRotator, FVector(0.02f, WF - 0.04f, HF - 0.04f), Vidro);
		UPartesMoveis::Miravel(Folha, true);
		for (float Ponta : { 0.f, 1.f })
			Peca(Piv, 0, FVector(0.f, Para * (1.5f + Ponta * (WF * 100.f - 3.f)), 0.f), FRotator::ZeroRotator, FVector(0.04f, 0.03f, HF), Inox);
		for (float V : { -1.f, 1.f })
			Peca(Piv, 0, FVector(0.f, Para * WF * 50.f, V * (HF * 50.f - 1.5f)), FRotator::ZeroRotator, FVector(0.04f, WF, 0.03f), Inox);
		Peca(Piv, 0, FVector(3.f, Para * (WF * 100.f - 8.f), 5.f), FRotator::ZeroRotator, FVector(0.025f, 0.025f, 0.5f), Inox);
		const int32 Indice = PartesLoja->Adicionar(TEXT("Geladeira de flores (5 graus)"), ETipoParte::Porta, Piv, FVector::ZeroVector, FRotator(0.f, S * LOJA_GEL_GIRO, 0.f), 0.5f);
		PartesLoja->Alvo(Indice, Folha);
		PartesLoja->DefinirConteudo(Indice, TEXT("Baldes de rosas, tulipas, lirios e gerberas para venda avulsa"));
		PartesLoja->DefinirSons(Indice, M->CarregarSom(TEXT("porta_armario")), nullptr, 0.4f);
		PortasGeladeira.Add(Indice);
	}
	// Trava invisivel: com as portas abertas o jogador nao entra na geladeira (so barra pessoas; a mira passa).
	UStaticMeshComponent* Trava = Peca(nullptr, 0, LojaU(GX, 1.0f, LOJA_GEL_Z), FRotator::ZeroRotator, LojaUT(GL - 0.12f, 1.5f, LOJA_GEL_FUNDO - 0.1f), nullptr);
	Trava->SetVisibility(false);
	Trava->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Trava->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trava->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
}

void ALojaFlor::AbrirGeladeira(float Segundos)
{
	if (!PartesLoja) return;
	for (int32 Indice : PortasGeladeira)
	{
		PartesLoja->AbrirParte(Indice, true);
		PartesLoja->FecharDepois(Indice, Segundos);
	}
}

// ======================= mira, E, quadro e save (repasse para as partes e o deposito) =======================

FString ALojaFlor::DicaInterativa(const UPrimitiveComponent* Comp) const
{
	if (!Comp) return FString();
	// Objetos manuseaveis (pegar, colocar na mesa, guardar): antes das gavetas, para "Guardar" mirando a gaveta aberta.
	if (ManuseaveisAtor)
	{
		const FString DoObjeto = ManuseaveisAtor->Dica(Comp);
		if (!DoObjeto.IsEmpty()) return DoObjeto;
	}
	if (PartesLoja)
	{
		const FString DaLoja = PartesLoja->DicaDe(Comp);
		if (!DaLoja.IsEmpty()) return DaLoja;
	}
	return DepositoAtor ? DepositoAtor->DicaDe(Comp) : FString();
}

bool ALojaFlor::UsarInterativo(const UPrimitiveComponent* Comp, AJogadorFP* Jogador)
{
	// Com a tela do quadro aberta, o E so fecha a tela.
	if (DepositoAtor && DepositoAtor->QuadroAberto())
	{
		DepositoAtor->FecharQuadro();
		return true;
	}
	// Objetos manuseaveis: tambem com Comp nulo (E mirando o nada com algo na mao = guardar no lugar).
	if (ManuseaveisAtor && ManuseaveisAtor->Usar(Comp, Jogador)) return true;
	if (!Comp) return false;
	if (PartesLoja && PartesLoja->UsarPeca(Comp)) return true;
	return DepositoAtor && DepositoAtor->Usar(Comp, Jogador);
}

bool ALojaFlor::QuadroAberto() const
{
	return DepositoAtor && DepositoAtor->QuadroAberto();
}

void ALojaFlor::DesenharQuadro(AHUD* Hud, UCanvas* Canvas)
{
	if (DepositoAtor) DepositoAtor->DesenharQuadro(Hud, Canvas);
}

void ALojaFlor::SalvarDeposito(UFlorSave* Save) const
{
	if (DepositoAtor && Save) DepositoAtor->SalvarEm(Save);
	if (ManuseaveisAtor && Save) ManuseaveisAtor->SalvarEm(Save);
}

void ALojaFlor::CarregarDeposito(const UFlorSave* Save)
{
	if (DepositoAtor && Save) DepositoAtor->CarregarDe(Save);
	if (ManuseaveisAtor && Save) ManuseaveisAtor->CarregarDe(Save);
}

// ======================= lugares reservados para o agente BUQUE =======================

FTransform ALojaFlor::LugarQuadroPostits() const
{
	// Parede do fundo, face de dentro (z 4,1), virado para a loja (+z da Unity = +X da Unreal).
	return FTransform(FRotator::ZeroRotator, LojaU(LOJA_POSTIT_X, LOJA_POSTIT_Y, LOJA_Z0 + LOJA_MEIA_PAREDE));
}

FVector ALojaFlor::PontoQuadroPostits() const { return LojaChao(FVector2f(5.0f, 5.25f)); }

FTransform ALojaFlor::LugarProntos() const
{
	// Parede direita, face de dentro (x 5,9), virada para a loja (-x da Unity = -Y da Unreal).
	return FTransform(FRotator(0.f, -90.f, 0.f), LojaU(LOJA_X1 - LOJA_MEIA_PAREDE, LOJA_PRONTOS_Y, LOJA_PRONTOS_Z));
}

FVector ALojaFlor::PontoProntos() const { return LojaChao(FVector2f(4.95f, LOJA_PRONTOS_Z)); }

// ======================= caminhos dos clientes =======================

FVector ALojaFlor::PontoNaRua() const
{
	const float Lado = FMath::FRand() < 0.5f ? -1.f : 1.f;
	return AMundoFlor::U(Lado * FMath::FRandRange(16.f, 24.f), LOJA_CHAO_Y, 18.6f);
}

int32 ALojaFlor::ZonaDe(const FVector& P) const
{
	const float X = static_cast<float>(P.Y) / 100.f, Z = static_cast<float>(P.X) / 100.f;
	if (X > LOJA_ZONA_FILA_X) return LojaZonaFila;
	if (X < LOJA_ZONA_ESQ_X && Z > LOJA_ZONA_FUNDO_Z && Z < LOJA_ZONA_ESQ_Z1) return LojaZonaEsquerda;
	if (Z < LOJA_ZONA_FUNDO_Z) return LojaZonaFundo;
	return LojaZonaFrente;
}

FVector ALojaFlor::PontoNaFrente(const FVector& CentroVitrine, const FVector& PosVaso) const
{
	// Vitrine registrada mais perto: o cliente para 1,15 m na frente da linha central, alinhado com o vaso.
	FVector Frente(1.f, 0.f, 0.f);
	FVector Centro = CentroVitrine;
	double Melhor = TNumericLimits<double>::Max();
	for (int32 i = 0; i < VitCentro.Num() && i < VitFrente.Num(); i++)
	{
		const double D = FVector::DistSquared2D(VitCentro[i], CentroVitrine);
		if (D < Melhor)
		{
			Melhor = D;
			Frente = VitFrente[i];
			Centro = VitCentro[i];
		}
	}
	const FVector Rel = PosVaso - Centro;
	const FVector Lado = Rel - Frente * FVector::DotProduct(Rel, Frente);
	FVector P = Centro + FVector(Lado.X, Lado.Y, 0.f) + Frente * LOJA_FRENTE_CLIENTE;
	P.Z = LOJA_CHAO_Y * 100.f;
	return P;
}

TArray<FVector> ALojaFlor::RotaVitrine(const FVector& CentroVitrine, const FVector& PosVaso) const
{
	const FVector Destino = PontoNaFrente(CentroVitrine, PosVaso);
	TArray<FVector> R = { LojaChao(LOJA_P_RUA), LojaChao(LOJA_P_PORTA_FORA), LojaChao(LOJA_P_PORTA_DENTRO) };
	switch (ZonaDe(Destino))
	{
	case LojaZonaFundo: R.Add(LojaChao(LOJA_P_FUNDO)); break;
	case LojaZonaEsquerda: R.Add(LojaChao(LOJA_P_ESQ)); break;
	default: break;
	}
	R.Add(Destino);
	return R;
}

FVector ALojaFlor::PosFila(int32 Pos) const
{
	// Fila em frente ao balcao (lado da porta); da 6a pessoa em diante dobra para a esquerda junto da frente.
	const int32 P = FMath::Max(0, Pos);
	if (P <= LOJA_FILA_RETA) return LojaChao(FVector2f(LOJA_CAIXA_X, LOJA_FILA_Z0 + LOJA_FILA_PASSO * P));
	return LojaChao(FVector2f(FMath::Max(LOJA_CAIXA_X - LOJA_FILA_PASSO * (P - LOJA_FILA_RETA), LOJA_FILA_X_MIN), LOJA_FILA_DOBRA_Z));
}

TArray<FVector> ALojaFlor::RotaAteCaixa(int32 Pos, const FVector& De) const
{
	TArray<FVector> R;
	switch (ZonaDe(De))
	{
	case LojaZonaFundo:
		R.Add(LojaChao(LOJA_P_FUNDO));
		R.Add(LojaChao(LOJA_P_MEIO));
		break;
	case LojaZonaEsquerda:
		R.Add(LojaChao(LOJA_P_ESQ));
		R.Add(LojaChao(LOJA_P_MEIO));
		break;
	case LojaZonaFrente:
		R.Add(LojaChao(LOJA_P_MEIO));
		break;
	default:
		break;
	}
	// Chega pela esquerda da fila, para nao atravessar quem ja esta esperando.
	if (Pos <= LOJA_FILA_RETA) R.Add(LojaChao(FVector2f(LOJA_FILA_LADO_X, LOJA_FILA_Z0 + LOJA_FILA_PASSO * FMath::Max(0, Pos))));
	R.Add(PosFila(Pos));
	return R;
}

TArray<FVector> ALojaFlor::RotaSaida(const FVector& De) const
{
	TArray<FVector> R;
	switch (ZonaDe(De))
	{
	case LojaZonaFila:
		R.Add(LojaChao(FVector2f(LOJA_FILA_SAIDA_X, FMath::Clamp(static_cast<float>(De.X) / 100.f, LOJA_FILA_Z0, LOJA_FILA_DOBRA_Z))));
		R.Add(LojaChao(LOJA_P_SAIDA_FILA));
		break;
	case LojaZonaFundo:
		R.Add(LojaChao(LOJA_P_FUNDO));
		R.Add(LojaChao(LOJA_P_SAIDA_FUNDO));
		break;
	case LojaZonaEsquerda:
		R.Add(LojaChao(LOJA_P_ESQ));
		R.Add(LojaChao(LOJA_P_SAIDA_ESQ));
		break;
	default:
		R.Add(LojaChao(LOJA_P_SAIDA_FRENTE));
		break;
	}
	R.Add(LojaChao(LOJA_P_PORTA_DENTRO));
	R.Add(LojaChao(LOJA_P_PORTA_FORA));
	R.Add(LojaChao(LOJA_P_RUA));
	R.Add(AMundoFlor::U(FMath::FRand() < 0.5f ? -24.f : 24.f, LOJA_CHAO_Y, 18.6f));
	return R;
}

FVector ALojaFlor::Balcao() const { return LojaU(LOJA_CAIXA_X, 0.9f, LOJA_CAIXA_Z); }
FVector ALojaFlor::PosAtendente() const { return LojaU(LOJA_CAIXA_X, 0.03f, LOJA_ATENDENTE_Z); }
FRotator ALojaFlor::GiroAtendente() const { return FRotator::ZeroRotator; }
FVector ALojaFlor::MesaBuques() const { return LojaU(LOJA_MESA_X, LOJA_MESA_ALT, LOJA_MESA_Z + 0.05f); }
