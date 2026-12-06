// Lixeiras de compostagem (agente DESCARTE): tres lixeiras modeladas com tampa que abre (loja, deposito e saida das
// estufas), descarte de vasos com E (vaso na mao) ou X (mirando o vaso, sem carregar), confirmacao para planta viva,
// desperdicio na Gestao e um bonus pequeno de composto (adubo que desconta na compra de mudas).
// Desenho dos cartoes 100% FlorUI (API_UI.md). Por quadro: so a tampa perto do jogador, os vasos voando e a tecla X.
#include "Lixeira.h"
#include "MundoFlor.h"
#include "JogadorFP.h"
#include "FlorEspecies.h"
#include "FlorUI.h"
#include "Gestao.h"
#include "Loja.h"
#include "Buques.h"
#include "MuralLoja.h"
#include "PainelEstufas.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// ---------- onde ficam (metros "Unity": x lado, y altura do piso, z frente/rua; yaw da Unreal, frente = +X) ----------
	struct FLixLugar
	{
		const TCHAR* Nome;
		ELixModelo Modelo;
		float X, Y, Z;
		float Yaw;
	};
	// Loja: no vao entre a ponta do balcao do caixa (x 5,2) e a parede direita (x 5,9), embaixo do mural, no lugar
	//       da antiga lixeira enfeite (fora da fila, que fica em z > 9, do lado da atendente, z < 8,2, e das gavetas).
	// Deposito: canto sul, logo a direita de quem entra pela porta do patio (x 0,25..1,25); fora do corredor livre
	//       (x -1,3..2,0) e da area dos caixotes do recebimento (x 2,8..5,4).
	// Estufas: patio, entre a porta da Estufa 1 (x 4, z -24) e o totem do painel (x 8,4..12,2, z -20,5..-17,8), ao
	//       norte do passeio (z -24..-20,8), longe da estrada dos caminhoes (x 14..20). Frente virada para o oeste
	//       (o caminho de quem sai da estufa para o deposito); placa do lado norte.
	const FLixLugar LIX_LUGARES[] = {
		{ TEXT("loja"), ELixModelo::Pedal, 5.58f, 0.02f, 8.6f, 0.f },
		{ TEXT("deposito"), ELixModelo::Tambor, 2.4f, 0.035f, -3.52f, 0.f },
		{ TEXT("estufas"), ELixModelo::Cacamba, 6.5f, 0.02f, -20.f, -90.f },
	};

	// ---------- medidas dos modelos (cm) ----------
	constexpr float LIX_PED_D = 38.f, LIX_PED_H = 58.f;         // lixeira de pedal (corpo)
	constexpr float LIX_TAM_D = 56.f, LIX_TAM_H = 82.f;         // tambor de compostagem
	constexpr float LIX_CAC_FUNDO = 85.f, LIX_CAC_LARG = 130.f, LIX_CAC_ALT = 96.f;   // cacamba (fundo = X local)
	constexpr float LIX_CAC_PAREDE = 3.f, LIX_CAC_CHAO = 18.f, LIX_CAC_TERRA = 70.f;
	constexpr float LIX_ANG_PEDAL = 78.f, LIX_ANG_TAMBOR = 82.f, LIX_ANG_CACAMBA = 80.f;   // tampa toda aberta (graus)
	constexpr float LIX_PEDAL_GRAUS = 14.f;                     // pedal afundado com a tampa aberta
	constexpr float LIX_SOMBRA_MIN = 4.f;                       // cm: pecas mais finas nao fazem sombra

	// ---------- tampa e mira ----------
	constexpr float LIX_RAIO_ABRIR = 170.f;     // cm: jogador com vaso na mao mais perto que isso abre a tampa
	constexpr float LIX_DZ_ABRIR = 250.f;       // cm: diferenca de altura maxima (outro andar nao abre)
	constexpr float LIX_ABRE_S = 0.3f, LIX_FECHA_S = 0.55f;
	constexpr float LIX_MIRA_S = 0.3f;          // s que a lixeira conta como mirada depois da ultima dica
	constexpr float LIX_ABERTA_USO_S = 1.2f;    // s aberta depois de usar
	constexpr float LIX_ALCANCE = 350.f;        // cm: mesmo alcance da mira do jogador (JogadorFP)

	// ---------- descarte ----------
	constexpr float LIX_CONFIRMA_S = 3.f;       // planta viva: apertar de novo dentro disso
	constexpr float LIX_VASO_SUBSTRATO = 3.5f;  // R$ do vaso + substrato (mesmo valor do GES_VASO_SUBSTRATO da Gestao)
	constexpr float LIX_VOO_MAX = 1200.f;       // cm: lixeira mais longe que isso: o vaso some no lugar
	constexpr float LIX_VOO_VEL = 450.f;        // cm/s da viagem ate a lixeira
	constexpr float LIX_VOO_MIN_S = 0.45f, LIX_VOO_MAX_S = 0.9f;
	constexpr float LIX_SOME_S = 0.45f;
	constexpr float LIX_ESCALA_FIM = 0.55f;     // o vaso encolhe ate isso ao entrar na lixeira
	constexpr float LIX_EFEITO_RAIO = 1500.f;   // cm: recolher mortas mostra o efeito so nas que estao perto
	constexpr int32 LIX_EFEITOS_MAX = 12;
	constexpr int32 LIX_PEDACOS_MAX = 90;
	constexpr float LIX_GRAVIDADE = 980.f;

	// ---------- composto (bonus pequeno) ----------
	constexpr int32 LIX_PLANTAS_SACO = 5;       // plantas na compostagem para 1 saco de adubo
	constexpr float LIX_VALOR_SACO = 6.f;       // R$ de substrato que o saco economiza nas mudas
	constexpr float LIX_MUDAS_MIN = 2.f * LIX_VALOR_SACO;   // so desconta com pelo menos isso de mudas compradas hoje
	constexpr float LIX_CONTA_S = 1.f;          // s entre recontagens (mortas e adubo)

	// ---------- sons (o primeiro que existir; ver o relatorio para os novos) ----------
	const TCHAR* const LIX_SONS_TAMPA[] = { TEXT("lixeira_tampa"), TEXT("porta_armario") };
	const TCHAR* const LIX_SONS_QUEDA[] = { TEXT("lixeira_cair"), TEXT("papel_buque") };
	constexpr float LIX_SOM_ALCANCE = 1500.f;
	constexpr float LIX_VOL_ABRE = 0.5f, LIX_VOL_FECHA = 0.3f, LIX_VOL_QUEDA = 0.8f;

	// ---------- cores ----------
	const TCHAR* const LIX_VERDE = TEXT("#3f8f5a");
	const TCHAR* const LIX_VERDE_ESCURO = TEXT("#2f6d47");
	const TCHAR* const LIX_VERDE_TAMBOR = TEXT("#2e7d4f");
	const TCHAR* const LIX_VERDE_FRISO = TEXT("#1f5e43");
	const TCHAR* const LIX_VERDE_CACAMBA = TEXT("#2e7d32");
	const TCHAR* const LIX_VERDE_REFORCO = TEXT("#1b5e20");
	const TCHAR* const LIX_CREME = TEXT("#fff6e3");
	const TCHAR* const LIX_GRAFITE = TEXT("#2b2b2b");
	const TCHAR* const LIX_INOX = TEXT("#c4c8c6");
	const TCHAR* const LIX_TERRA = TEXT("#3b2a1e");
	const TCHAR* const LIX_FOLHA_SECA = TEXT("#8d6e3f");
	const TCHAR* const LIX_FOLHA_VERDE = TEXT("#8fd19e");
	const TCHAR* const LIX_MADEIRA = TEXT("#5d4037");
	const TCHAR* const LIX_BARRO = TEXT("#c1693c");
	const FColor LIX_TXT_VERDE(31, 94, 67);
	const FColor LIX_TXT_CORAL(226, 92, 80);

	/** Malhas basicas do kit (AMundoFlor::MalhaBasica). */
	constexpr int32 LIX_CUBO = 0, LIX_CILINDRO = 1, LIX_ESFERA = 2;

	/** Medidas em cm para a escala das malhas basicas (100 cm). */
	FVector LIX_Cm(float X, float Y, float Z) { return FVector(X, Y, Z) / 100.f; }

	const FEspecieFlor& LIX_Esp(int32 I)
	{
		const TArray<FEspecieFlor>& C = CatalogoEspecies();
		return C[FMath::Clamp(I, 0, C.Num() - 1)];
	}

	/** Lugar escondido para instancias soltas (como o AMundoFlor faz com os vasos). */
	FTransform LIX_Escondido() { return FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -5000.f), FVector(0.001f)); }

	float LIX_Suave(float A) { A = FMath::Clamp(A, 0.f, 1.f); return A * A * (3.f - 2.f * A); }
}

// ======================= ator =======================

ALixeira::ALixeira()
{
	// Tick por quadro: a tecla X (WasInputKeyJustPressed vale so no quadro) e a animacao da tampa. Tudo barato.
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

float ALixeira::Agora() const
{
	return GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.f;
}

FTransform ALixeira::Quadro(int32 L) const
{
	return FTransform(FRotator(0.f, Pontos[L].Yaw, 0.f), Pontos[L].Base);
}

void ALixeira::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	SetActorTransform(FTransform::Identity);   // pecas em coordenadas do mundo
	for (const FLixLugar& Lugar : LIX_LUGARES)
	{
		FLixPonto P;
		P.Nome = Lugar.Nome;
		P.Modelo = Lugar.Modelo;
		P.Base = AMundoFlor::U(Lugar.X, Lugar.Y, Lugar.Z);
		P.Yaw = Lugar.Yaw;
		const int32 L = Pontos.Add(P);
		MiradaAte.Add(0.f);
		Tampas.Add(nullptr);
		Pedais.Add(nullptr);
		switch (Lugar.Modelo)
		{
		case ELixModelo::Pedal: MontarPedal(L); break;
		case ELixModelo::Tambor: MontarTambor(L); break;
		default: MontarCacamba(L); break;
		}
		// Sons presos na boca (o primeiro nome que existir no pacote de sons).
		UAudioComponent* SomT = nullptr;
		for (const TCHAR* Nome : LIX_SONS_TAMPA)
			if (!SomT && M->CarregarSom(Nome)) SomT = M->Som(Nome, Pontos[L].Boca, LIX_VOL_ABRE, LIX_SOM_ALCANCE, false);
		UAudioComponent* SomQ = nullptr;
		for (const TCHAR* Nome : LIX_SONS_QUEDA)
			if (!SomQ && M->CarregarSom(Nome)) SomQ = M->Som(Nome, Pontos[L].Boca, LIX_VOL_QUEDA, LIX_SOM_ALCANCE, false);
		SonsTampa.Add(SomT);
		SonsQueda.Add(SomQ);
	}
	// Pedacinhos que espirram quando o vaso cai: folha seca achatada e torrao de terra (sem colisao, sem sombra).
	Pedacos.Add(NovaIsm(M->MalhaBasica(LIX_ESFERA), M->Cor(LIX_FOLHA_SECA, 0.9f), false, false));
	Pedacos.Add(NovaIsm(M->MalhaBasica(LIX_ESFERA), M->Cor(LIX_TERRA, 1.f), false, false));
	Contar();
}

// ======================= montagem =======================

UInstancedStaticMeshComponent* ALixeira::NovaIsm(UStaticMesh* Malha, UMaterialInterface* Mat, bool bColisao, bool bSombra)
{
	UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
	G->SetupAttachment(RootComponent);
	G->SetMobility(EComponentMobility::Movable);
	G->SetStaticMesh(Malha);
	if (Mat) G->SetMaterial(0, Mat);
	G->SetCollisionEnabled(bColisao ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	G->SetCastShadow(bSombra);
	G->RegisterComponent();
	return G;
}

void ALixeira::Peca(int32 L, int32 Malha, UMaterialInterface* Mat, const FVector& PosLocal, const FRotator& Giro, const FVector& Escala, bool bColisao)
{
	if (!M || !Mat || !Pontos.IsValidIndex(L)) return;
	// Uma ISM por lixeira (a mira descobre qual lixeira pelo componente), malha, material, colisao e sombra.
	const bool bSombra = Escala.GetMin() * 100.f >= LIX_SOMBRA_MIN;
	const FString Chave = FString::Printf(TEXT("%d|%d|%p|%d|%d"), L, Malha, Mat, bColisao ? 1 : 0, bSombra ? 1 : 0);
	UInstancedStaticMeshComponent* G = Grupos.FindRef(Chave);
	if (!G)
	{
		G = NovaIsm(M->MalhaBasica(Malha), Mat, bColisao, bSombra);
		Grupos.Add(Chave, G);
		CompLixeira.Add(G, L);
	}
	G->AddInstance(FTransform(Giro, PosLocal, Escala) * Quadro(L), true);
}

USceneComponent* ALixeira::NovoPivo(int32 L, const FVector& PosLocal)
{
	USceneComponent* P = NewObject<USceneComponent>(this);
	P->SetupAttachment(RootComponent);
	P->SetMobility(EComponentMobility::Movable);
	P->SetRelativeLocationAndRotation(Quadro(L).TransformPosition(PosLocal), FRotator(0.f, Pontos[L].Yaw, 0.f));
	P->RegisterComponent();
	return P;
}

UStaticMeshComponent* ALixeira::PecaMovel(int32 L, USceneComponent* Pivo, int32 Malha, UMaterialInterface* Mat, const FVector& PosLocal, const FRotator& Giro, const FVector& Escala, bool bMira)
{
	if (!M || !Pivo) return nullptr;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Pivo);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(M->MalhaBasica(Malha));
	if (Mat) C->SetMaterial(0, Mat);
	C->SetRelativeTransform(FTransform(Giro, PosLocal, Escala));
	if (bMira)
	{
		// A tampa so responde a mira (canal Visibility): nao empurra o jogador quando abre.
		C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		C->SetCollisionResponseToAllChannels(ECR_Ignore);
		C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		CompLixeira.Add(C, L);
	}
	else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(Escala.GetMin() * 100.f >= LIX_SOMBRA_MIN);
	C->RegisterComponent();
	return C;
}

void ALixeira::Rotulo(int32 L, const FString& Texto, const FVector& PosLocal, float Tamanho, const FColor& Cor)
{
	UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
	T->SetupAttachment(RootComponent);
	T->SetText(FText::FromString(Texto));
	T->SetWorldSize(Tamanho);
	T->SetHorizontalAlignment(EHTA_Center);
	T->SetVerticalAlignment(EVRTA_TextCenter);
	T->SetTextRenderColor(Cor);
	T->SetRelativeLocationAndRotation(Quadro(L).TransformPosition(PosLocal), FRotator(0.f, Pontos[L].Yaw, 0.f));
	T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	T->SetCastShadow(false);
	T->RegisterComponent();
}

void ALixeira::MontarPedal(int32 L)
{
	// Lixeira de pedal verde de loja (38 cm, ~60 cm com a tampa): base escura, corpo com faixa creme "COMPOSTO",
	// borda, terra escura por dentro (aparece com a tampa aberta), tampa com folhinha e pedal na frente.
	UMaterialInterface* Corpo = M->Cor(LIX_VERDE, 0.4f);
	UMaterialInterface* Escuro = M->Cor(LIX_VERDE_ESCURO, 0.45f);
	UMaterialInterface* Grafite = M->Cor(LIX_GRAFITE, 0.6f);
	UMaterialInterface* Inox = M->Cor(LIX_INOX, 0.3f, 0.9f);
	UMaterialInterface* Creme = M->Cor(LIX_CREME, 0.7f);
	UMaterialInterface* Terra = M->Cor(LIX_TERRA, 1.f);
	UMaterialInterface* Folha = M->Cor(LIX_FOLHA_VERDE, 0.6f);
	const float D = LIX_PED_D, H = LIX_PED_H, R = D * 0.5f;
	FLixPonto& P = Pontos[L];
	P.AnguloMax = LIX_ANG_PEDAL;
	P.Boca = Quadro(L).TransformPosition(FVector(0.f, 0.f, H + 12.f));

	Peca(L, LIX_CILINDRO, Grafite, FVector(0.f, 0.f, 2.f), FRotator::ZeroRotator, LIX_Cm(D + 1.f, D + 1.f, 4.f));
	Peca(L, LIX_CILINDRO, Corpo, FVector(0.f, 0.f, 4.f + (H - 4.f) * 0.5f), FRotator::ZeroRotator, LIX_Cm(D, D, H - 4.f));
	Peca(L, LIX_CILINDRO, Creme, FVector(0.f, 0.f, H * 0.66f), FRotator::ZeroRotator, LIX_Cm(D + 0.4f, D + 0.4f, 8.f), false);
	Peca(L, LIX_CILINDRO, Escuro, FVector(0.f, 0.f, H - 0.5f), FRotator::ZeroRotator, LIX_Cm(D + 1.4f, D + 1.4f, 3.f), false);
	Peca(L, LIX_CILINDRO, Terra, FVector(0.f, 0.f, H + 0.8f), FRotator::ZeroRotator, LIX_Cm(D - 3.f, D - 3.f, 0.6f), false);
	Peca(L, LIX_CUBO, Inox, FVector(-R - 0.8f, 0.f, H - 1.f), FRotator::ZeroRotator, LIX_Cm(2.f, 10.f, 3.f), false);   // dobradica
	Rotulo(L, TEXT("COMPOSTO"), FVector(R + 0.5f, 0.f, H * 0.66f), 2.6f, LIX_TXT_VERDE);

	// Tampa: dobradica atras, em cima; a tampa sai para a frente (+X do pivo) e abre com pitch positivo.
	USceneComponent* Tampa = NovoPivo(L, FVector(-R - 0.3f, 0.f, H + 1.1f));
	PecaMovel(L, Tampa, LIX_CILINDRO, Escuro, FVector(R + 0.3f, 0.f, 1.2f), FRotator::ZeroRotator, LIX_Cm(D + 1.6f, D + 1.6f, 2.4f), true);
	PecaMovel(L, Tampa, LIX_CUBO, Escuro, FVector(D + 1.4f, 0.f, 0.6f), FRotator::ZeroRotator, LIX_Cm(2.5f, 10.f, 3.2f), true);   // aba da frente
	PecaMovel(L, Tampa, LIX_ESFERA, Folha, FVector(R + 0.3f, -2.f, 2.6f), FRotator(0.f, 35.f, 0.f), LIX_Cm(10.f, 5.f, 0.8f), false);
	PecaMovel(L, Tampa, LIX_ESFERA, Folha, FVector(R + 3.f, 3.f, 2.6f), FRotator(0.f, -40.f, 0.f), LIX_Cm(7.f, 3.6f, 0.8f), false);
	Tampas[L] = Tampa;

	// Pedal: eixo embaixo na frente; afunda (pitch negativo) quando a tampa abre.
	USceneComponent* Pedal = NovoPivo(L, FVector(R - 2.f, 0.f, 4.f));
	PecaMovel(L, Pedal, LIX_CUBO, Grafite, FVector(5.f, 0.f, 0.f), FRotator::ZeroRotator, LIX_Cm(10.f, 13.f, 2.f), false);
	PecaMovel(L, Pedal, LIX_CUBO, Inox, FVector(6.5f, 0.f, 1.15f), FRotator::ZeroRotator, LIX_Cm(6.f, 10.f, 0.4f), false);
	Pedais[L] = Pedal;
}

void ALixeira::MontarTambor(int32 L)
{
	// Tambor de compostagem do deposito (56 cm, ~90 cm com a tampa): pes, frisos, faixa creme "COMPOSTO",
	// alcas laterais, terra por dentro, tampa abaulada com puxador e pedal largo.
	UMaterialInterface* Corpo = M->Cor(LIX_VERDE_TAMBOR, 0.45f);
	UMaterialInterface* Friso = M->Cor(LIX_VERDE_FRISO, 0.45f);
	UMaterialInterface* Grafite = M->Cor(LIX_GRAFITE, 0.6f);
	UMaterialInterface* Inox = M->Cor(LIX_INOX, 0.3f, 0.9f);
	UMaterialInterface* Creme = M->Cor(LIX_CREME, 0.7f);
	UMaterialInterface* Terra = M->Cor(LIX_TERRA, 1.f);
	UMaterialInterface* Folha = M->Cor(LIX_FOLHA_VERDE, 0.6f);
	const float D = LIX_TAM_D, H = LIX_TAM_H, R = D * 0.5f;
	FLixPonto& P = Pontos[L];
	P.AnguloMax = LIX_ANG_TAMBOR;
	P.Boca = Quadro(L).TransformPosition(FVector(0.f, 0.f, H + 14.f));

	Peca(L, LIX_CILINDRO, Grafite, FVector(0.f, 0.f, 2.f), FRotator::ZeroRotator, LIX_Cm(D - 4.f, D - 4.f, 4.f));
	Peca(L, LIX_CILINDRO, Corpo, FVector(0.f, 0.f, 4.f + (H - 4.f) * 0.5f), FRotator::ZeroRotator, LIX_Cm(D, D, H - 4.f));
	for (const float ZFriso : { 18.f, H - 14.f })
		Peca(L, LIX_CILINDRO, Friso, FVector(0.f, 0.f, ZFriso), FRotator::ZeroRotator, LIX_Cm(D + 1.6f, D + 1.6f, 2.5f), false);
	Peca(L, LIX_CILINDRO, Creme, FVector(0.f, 0.f, H * 0.55f), FRotator::ZeroRotator, LIX_Cm(D + 0.5f, D + 0.5f, 12.f), false);
	Peca(L, LIX_CILINDRO, Friso, FVector(0.f, 0.f, H - 0.5f), FRotator::ZeroRotator, LIX_Cm(D + 1.2f, D + 1.2f, 3.f), false);
	Peca(L, LIX_CILINDRO, Terra, FVector(0.f, 0.f, H + 1.3f), FRotator::ZeroRotator, LIX_Cm(D - 4.f, D - 4.f, 0.6f), false);
	// Alcas laterais (para virar o composto) e dobradicas.
	for (const float Lado : { -1.f, 1.f })
	{
		Peca(L, LIX_CUBO, Grafite, FVector(0.f, Lado * (R + 1.5f), H - 22.f), FRotator::ZeroRotator, LIX_Cm(14.f, 2.f, 2.5f), false);
		for (const float DX : { -6.f, 6.f })
			Peca(L, LIX_CUBO, Grafite, FVector(DX, Lado * (R + 0.8f), H - 22.f), FRotator::ZeroRotator, LIX_Cm(2.f, 2.f, 2.5f), false);
		Peca(L, LIX_CUBO, Inox, FVector(-R - 0.8f, Lado * 10.f, H - 1.f), FRotator::ZeroRotator, LIX_Cm(2.f, 8.f, 3.f), false);
	}
	Rotulo(L, TEXT("COMPOSTO"), FVector(R + 0.6f, 0.f, H * 0.55f + 1.5f), 4.f, LIX_TXT_VERDE);
	Rotulo(L, TEXT("restos de plantas"), FVector(R + 0.6f, 0.f, H * 0.55f - 3.2f), 2.2f, LIX_TXT_VERDE);

	USceneComponent* Tampa = NovoPivo(L, FVector(-R - 0.5f, 0.f, H + 1.6f));
	PecaMovel(L, Tampa, LIX_CILINDRO, Friso, FVector(R + 0.5f, 0.f, 1.5f), FRotator::ZeroRotator, LIX_Cm(D + 2.f, D + 2.f, 3.f), true);
	PecaMovel(L, Tampa, LIX_ESFERA, Friso, FVector(R + 0.5f, 0.f, 3.f), FRotator::ZeroRotator, LIX_Cm(D - 4.f, D - 4.f, 10.f), true);
	PecaMovel(L, Tampa, LIX_CUBO, Grafite, FVector(R + 0.5f, 0.f, 9.f), FRotator::ZeroRotator, LIX_Cm(3.f, 16.f, 2.5f), false);   // puxador
	for (const float Lado : { -1.f, 1.f })
		PecaMovel(L, Tampa, LIX_CUBO, Grafite, FVector(R + 0.5f, Lado * 7.f, 7.5f), FRotator::ZeroRotator, LIX_Cm(2.5f, 2.f, 3.f), false);
	PecaMovel(L, Tampa, LIX_CUBO, Friso, FVector(D + 1.5f, 0.f, 0.8f), FRotator::ZeroRotator, LIX_Cm(3.f, 12.f, 3.f), true);   // aba
	PecaMovel(L, Tampa, LIX_ESFERA, Folha, FVector(R * 0.55f, 9.f, 6.6f), FRotator(0.f, 30.f, -12.f), LIX_Cm(11.f, 5.5f, 0.8f), false);
	Tampas[L] = Tampa;

	USceneComponent* Pedal = NovoPivo(L, FVector(R - 3.f, 0.f, 5.f));
	PecaMovel(L, Pedal, LIX_CUBO, Grafite, FVector(7.f, 0.f, 0.f), FRotator::ZeroRotator, LIX_Cm(14.f, 18.f, 2.5f), false);
	PecaMovel(L, Pedal, LIX_CUBO, Inox, FVector(9.f, 0.f, 1.4f), FRotator::ZeroRotator, LIX_Cm(8.f, 14.f, 0.4f), false);
	Pedais[L] = Pedal;
}

void ALixeira::MontarCacamba(int32 L)
{
	// Cacamba de jardinagem (1,30 x 0,85 m, ~1 m de altura) em rodizios: caixa aberta (paredes) com terra, folhas e
	// cacos de vaso dentro, reforcos, placa "COMPOSTO" na frente, tampa com reforcos, barra de pedal, e uma placa
	// "DESCARTE / COMPOSTO" em dois postes do lado.
	UMaterialInterface* Corpo = M->Cor(LIX_VERDE_CACAMBA, 0.55f, 0.35f);
	UMaterialInterface* Reforco = M->Cor(LIX_VERDE_REFORCO, 0.5f, 0.35f);
	UMaterialInterface* Grafite = M->Cor(LIX_GRAFITE, 0.6f);
	UMaterialInterface* Inox = M->Cor(LIX_INOX, 0.3f, 0.9f);
	UMaterialInterface* Creme = M->Cor(LIX_CREME, 0.7f);
	UMaterialInterface* Terra = M->Cor(LIX_TERRA, 1.f);
	UMaterialInterface* Seca = M->Cor(LIX_FOLHA_SECA, 0.9f);
	UMaterialInterface* Folha = M->Cor(LIX_FOLHA_VERDE, 0.6f);
	UMaterialInterface* Madeira = M->Cor(LIX_MADEIRA, 0.8f);
	UMaterialInterface* Barro = M->Cor(LIX_BARRO, 0.8f);
	const float F = LIX_CAC_FUNDO, W = LIX_CAC_LARG, H = LIX_CAC_ALT, E = LIX_CAC_PAREDE, Z0 = LIX_CAC_CHAO;
	const float MF = F * 0.5f, MW = W * 0.5f, AltParede = H - Z0;
	FLixPonto& P = Pontos[L];
	P.AnguloMax = LIX_ANG_CACAMBA;
	P.Boca = Quadro(L).TransformPosition(FVector(0.f, 0.f, H + 10.f));

	// Rodizios e chassi.
	for (const float SX : { -1.f, 1.f })
		for (const float SY : { -1.f, 1.f })
		{
			const FVector Roda(SX * (MF - 12.f), SY * (MW - 12.f), 7.f);
			Peca(L, LIX_CILINDRO, Grafite, Roda, FRotator(0.f, 0.f, 90.f), LIX_Cm(13.f, 13.f, 4.f));
			Peca(L, LIX_CILINDRO, Inox, Roda, FRotator(0.f, 0.f, 90.f), LIX_Cm(5.f, 5.f, 4.6f), false);
			Peca(L, LIX_CUBO, Grafite, Roda + FVector(0.f, 0.f, 7.f), FRotator::ZeroRotator, LIX_Cm(5.f, 6.f, 6.f), false);
		}
	Peca(L, LIX_CUBO, Reforco, FVector(0.f, 0.f, Z0 - 2.f), FRotator::ZeroRotator, LIX_Cm(F, W, 4.f));
	// Caixa aberta: fundo e quatro paredes (a terra fica la dentro, aparece com a tampa aberta).
	Peca(L, LIX_CUBO, Corpo, FVector(0.f, 0.f, Z0 + 1.f), FRotator::ZeroRotator, LIX_Cm(F, W, 2.f));
	for (const float SX : { -1.f, 1.f })
		Peca(L, LIX_CUBO, Corpo, FVector(SX * (MF - E * 0.5f), 0.f, Z0 + AltParede * 0.5f), FRotator::ZeroRotator, LIX_Cm(E, W, AltParede));
	for (const float SY : { -1.f, 1.f })
		Peca(L, LIX_CUBO, Corpo, FVector(0.f, SY * (MW - E * 0.5f), Z0 + AltParede * 0.5f), FRotator::ZeroRotator, LIX_Cm(F - 2.f * E, E, AltParede));
	// Borda de cima e reforcos verticais (frente, fundo e lados).
	for (const float SX : { -1.f, 1.f })
		Peca(L, LIX_CUBO, Reforco, FVector(SX * (MF - E * 0.5f), 0.f, H - 1.5f), FRotator::ZeroRotator, LIX_Cm(E + 2.f, W + 2.f, 3.f), false);
	for (const float SY : { -1.f, 1.f })
		Peca(L, LIX_CUBO, Reforco, FVector(0.f, SY * (MW - E * 0.5f), H - 1.5f), FRotator::ZeroRotator, LIX_Cm(F, E + 2.f, 3.f), false);
	for (const float SX : { -1.f, 1.f })
		for (const float YR : { -52.f, 52.f })
			Peca(L, LIX_CUBO, Reforco, FVector(SX * (MF + 1.f), YR, Z0 + AltParede * 0.5f), FRotator::ZeroRotator, LIX_Cm(2.5f, 5.f, AltParede - 4.f), false);
	for (const float SY : { -1.f, 1.f })
		for (const float XR : { -20.f, 20.f })
			Peca(L, LIX_CUBO, Reforco, FVector(XR, SY * (MW + 1.f), Z0 + AltParede * 0.5f), FRotator::ZeroRotator, LIX_Cm(5.f, 2.5f, AltParede - 4.f), false);
	// Placa da frente.
	Peca(L, LIX_CUBO, Creme, FVector(MF + 0.8f, 0.f, Z0 + AltParede * 0.55f), FRotator::ZeroRotator, LIX_Cm(1.f, 80.f, 26.f), false);
	Rotulo(L, TEXT("COMPOSTO"), FVector(MF + 1.5f, 0.f, Z0 + AltParede * 0.55f + 4.f), 11.f, LIX_TXT_VERDE);
	Rotulo(L, TEXT("plantas, terra e folhas"), FVector(MF + 1.5f, 0.f, Z0 + AltParede * 0.55f - 7.f), 4.5f, LIX_TXT_VERDE);
	// Dentro: terra, folhas secas e verdes e dois cacos de vaso de barro.
	Peca(L, LIX_CUBO, Terra, FVector(0.f, 0.f, LIX_CAC_TERRA), FRotator::ZeroRotator, LIX_Cm(F - 2.f * E, W - 2.f * E, 2.f), false);
	FRandomStream Sorteio(77);
	for (int32 k = 0; k < 9; k++)
	{
		const FVector Pos(Sorteio.FRandRange(-MF + 12.f, MF - 12.f), Sorteio.FRandRange(-MW + 14.f, MW - 14.f), LIX_CAC_TERRA + 1.5f);
		Peca(L, LIX_ESFERA, k % 3 == 0 ? Folha : Seca, Pos, FRotator(0.f, Sorteio.FRandRange(0.f, 180.f), 0.f), LIX_Cm(Sorteio.FRandRange(9.f, 15.f), Sorteio.FRandRange(4.f, 7.f), 1.2f), false);
	}
	Peca(L, LIX_CILINDRO, Barro, FVector(-12.f, 24.f, LIX_CAC_TERRA + 5.f), FRotator(60.f, 20.f, 0.f), LIX_Cm(13.f, 13.f, 10.f), false);
	Peca(L, LIX_CILINDRO, Barro, FVector(16.f, -30.f, LIX_CAC_TERRA + 3.f), FRotator(80.f, -40.f, 0.f), LIX_Cm(11.f, 11.f, 4.f), false);
	// Dobradicas atras.
	for (const float YD : { -40.f, 40.f })
		Peca(L, LIX_CUBO, Inox, FVector(-MF - 1.f, YD, H - 1.f), FRotator::ZeroRotator, LIX_Cm(2.f, 10.f, 4.f), false);

	// Tampa: dobradica atras, em cima.
	USceneComponent* Tampa = NovoPivo(L, FVector(-MF - 1.f, 0.f, H + 0.2f));
	PecaMovel(L, Tampa, LIX_CUBO, Corpo, FVector(MF + 2.f, 0.f, 1.5f), FRotator::ZeroRotator, LIX_Cm(F + 4.f, W + 4.f, 3.f), true);
	for (const float YR : { -36.f, 0.f, 36.f })
		PecaMovel(L, Tampa, LIX_CUBO, Reforco, FVector(MF + 2.f, YR, 3.8f), FRotator::ZeroRotator, LIX_Cm(F - 4.f, 4.f, 1.8f), false);
	PecaMovel(L, Tampa, LIX_CUBO, Inox, FVector(F + 5.f, 0.f, 0.f), FRotator::ZeroRotator, LIX_Cm(3.f, 34.f, 3.f), true);   // puxador
	PecaMovel(L, Tampa, LIX_ESFERA, Folha, FVector(MF, -20.f, 3.6f), FRotator(0.f, 30.f, 0.f), LIX_Cm(16.f, 8.f, 1.f), false);
	PecaMovel(L, Tampa, LIX_ESFERA, Folha, FVector(MF + 5.f, -13.f, 3.6f), FRotator(0.f, -35.f, 0.f), LIX_Cm(12.f, 6.f, 1.f), false);
	Tampas[L] = Tampa;

	// Barra do pedal na frente, perto do chao.
	USceneComponent* Pedal = NovoPivo(L, FVector(MF, 0.f, 12.f));
	PecaMovel(L, Pedal, LIX_CUBO, Grafite, FVector(8.f, 0.f, 0.f), FRotator::ZeroRotator, LIX_Cm(16.f, 4.f, 3.f), false);
	PecaMovel(L, Pedal, LIX_CUBO, Inox, FVector(16.f, 0.f, 0.f), FRotator::ZeroRotator, LIX_Cm(5.f, 60.f, 3.f), false);
	Pedais[L] = Pedal;

	// Placa DESCARTE / COMPOSTO em dois postes de madeira, do lado da cacamba (+Y local), virada para a frente.
	const float PY = MW + 48.f, PX = -10.f, Baixo = 125.f, Alto = 175.f, MeiaLarg = 42.f;
	for (const float SY : { -1.f, 1.f })
		Peca(L, LIX_CUBO, Madeira, FVector(PX - 3.f, PY + SY * (MeiaLarg - 6.f), Alto * 0.5f), FRotator::ZeroRotator, LIX_Cm(6.f, 6.f, Alto));
	Peca(L, LIX_CUBO, Madeira, FVector(PX, PY, (Baixo + Alto) * 0.5f), FRotator::ZeroRotator, LIX_Cm(2.f, 2.f * MeiaLarg + 4.f, Alto - Baixo + 4.f), false);
	Peca(L, LIX_CUBO, Creme, FVector(PX + 1.2f, PY, (Baixo + Alto) * 0.5f), FRotator::ZeroRotator, LIX_Cm(0.6f, 2.f * MeiaLarg - 2.f, Alto - Baixo - 2.f), false);
	Peca(L, LIX_CUBO, M->Cor(TEXT("#2e8b57"), 0.6f), FVector(PX + 1.4f, PY, Alto - 9.f), FRotator::ZeroRotator, LIX_Cm(0.4f, 2.f * MeiaLarg - 6.f, 13.f), false);
	Rotulo(L, TEXT("DESCARTE"), FVector(PX + 2.f, PY, Alto - 9.f), 10.f, FColor::White);
	Rotulo(L, TEXT("COMPOSTO"), FVector(PX + 1.8f, PY, Baixo + 22.f), 9.f, LIX_TXT_VERDE);
	Rotulo(L, TEXT("plantas mortas aqui"), FVector(PX + 1.8f, PY, Baixo + 10.f), 4.6f, LIX_TXT_CORAL);
	Peca(L, LIX_ESFERA, Folha, FVector(PX + 1.6f, PY - MeiaLarg + 9.f, Baixo + 21.f), FRotator(0.f, 90.f, 40.f), LIX_Cm(1.f, 8.f, 4.f), false);
	Peca(L, LIX_ESFERA, Folha, FVector(PX + 1.6f, PY + MeiaLarg - 9.f, Baixo + 21.f), FRotator(0.f, 90.f, -40.f), LIX_Cm(1.f, 8.f, 4.f), false);
}

// ======================= tick =======================

void ALixeira::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M || !GetWorld()) return;
	LerTecla();
	AnimarTampas(Dt);
	AnimarVoos(Dt);
	if (Agora() >= ProximaConta)
	{
		ProximaConta = Agora() + LIX_CONTA_S;
		Contar();
	}
}

bool ALixeira::TelaCheia() const
{
	return (M->Buques && M->Buques->EmMontagem()) || (M->Loja && M->Loja->QuadroAberto())
		|| (M->PainelEstufas && M->PainelEstufas->TelaAberta()) || (M->Mural && M->Mural->TelaAberta());
}

void ALixeira::LerTecla()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->WasInputKeyJustPressed(EKeys::X) || TelaCheia()) return;
	AJogadorFP* J = Cast<AJogadorFP>(PC->GetPawn());
	if (!J || !J->Camera) return;
	// 1) Vaso na mao: vai direto para a lixeira (mirando ou nao).
	if (M->Vasos.IsValidIndex(M->VasoNaMao))
	{
		Descartar(M->VasoNaMao, TEXT("X"));
		return;
	}
	// 2) Vaso da bancada ou vitrine na mira (mesma mira do jogador).
	const FVector Ini = J->Camera->GetComponentLocation();
	const FVector Dir = J->Camera->GetForwardVector();
	FHitResult Hit;
	FCollisionQueryParams Q(TEXT("LixMira"), true, J);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Ini, Ini + Dir * LIX_ALCANCE, ECC_Visibility, Q);
	const int32 S = M->SlotNaMira(Ini, Dir, bHit ? &Hit : nullptr, true, LIX_ALCANCE);
	if (S != INDEX_NONE && M->Slots.IsValidIndex(S))
	{
		Descartar(M->Slots[S].Vaso, TEXT("X"));
		return;
	}
	if (bHit && LixeiraDe(Hit.GetComponent()) != INDEX_NONE)
	{
		UsarInterativo(Hit.GetComponent(), J);
		return;
	}
	M->Avisar(FlorUI::Aviso(EFlorIcone::Lixeira, TEXT("Mire num vaso e aperte X para jogar fora")));
}

void ALixeira::AbrirPorUm(int32 L, float Segundos)
{
	if (Pontos.IsValidIndex(L)) Pontos[L].AbertaAte = FMath::Max(Pontos[L].AbertaAte, Agora() + Segundos);
}

void ALixeira::Tocar(UAudioComponent* Som, float Volume)
{
	if (!Som) return;
	Som->SetVolumeMultiplier(Volume);
	Som->Play();
}

void ALixeira::AnimarTampas(float Dt)
{
	const APawn* Jog = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bComVaso = M->Vasos.IsValidIndex(M->VasoNaMao);
	const float T0 = Agora();
	for (int32 L = 0; L < Pontos.Num(); L++)
	{
		FLixPonto& P = Pontos[L];
		bool bPerto = false;
		if (Jog && bComVaso)
		{
			const FVector D = Jog->GetActorLocation() - P.Base;
			bPerto = D.SizeSquared2D() < FMath::Square(LIX_RAIO_ABRIR) && FMath::Abs(D.Z) < LIX_DZ_ABRIR;
		}
		const bool bQuer = bPerto || T0 < MiradaAte[L] || T0 < P.AbertaAte;
		if (bQuer && !P.bAbrindo) Tocar(SonsTampa.IsValidIndex(L) ? SonsTampa[L] : nullptr, LIX_VOL_ABRE);
		P.bAbrindo = bQuer;
		const float Antes = P.Abertura;
		P.Abertura = bQuer ? FMath::Min(1.f, P.Abertura + Dt / LIX_ABRE_S) : FMath::Max(0.f, P.Abertura - Dt / LIX_FECHA_S);
		if (P.Abertura == Antes) continue;
		if (P.Abertura <= 0.f) Tocar(SonsTampa.IsValidIndex(L) ? SonsTampa[L] : nullptr, LIX_VOL_FECHA);   // fechou: toque baixo
		const float A = LIX_Suave(P.Abertura);
		if (Tampas[L]) Tampas[L]->SetRelativeRotation(FRotator(P.AnguloMax * A, P.Yaw, 0.f));
		if (Pedais[L]) Pedais[L]->SetRelativeRotation(FRotator(-LIX_PEDAL_GRAUS * A, P.Yaw, 0.f));
	}
}

// ======================= mira e E =======================

int32 ALixeira::LixeiraDe(const UPrimitiveComponent* Alvo) const
{
	if (!Alvo || Alvo->GetOwner() != this) return INDEX_NONE;
	const int32* L = CompLixeira.Find(Alvo);
	return L ? *L : INDEX_NONE;
}

float ALixeira::ValorPlanta(const FVaso& V) const
{
	if (!M || V.bMorta) return 0.f;
	return M->Vendavel(V) ? M->Preco(V) : LIX_Esp(V.Esp).PrecoMuda;
}

float ALixeira::PerdaDe(int32 VasoId) const
{
	if (!M || !M->Vasos.IsValidIndex(VasoId)) return 0.f;
	return LIX_VASO_SUBSTRATO + ValorPlanta(M->Vasos[VasoId]);
}

FString ALixeira::DicaInterativa(const UPrimitiveComponent* Alvo) const
{
	const int32 L = LixeiraDe(Alvo);
	if (L == INDEX_NONE || !M) return FString();
	const float T0 = Agora();
	MiradaAte[L] = T0 + LIX_MIRA_S;   // mirada: a tampa abre
	FFlorCartao C;
	if (M->Vasos.IsValidIndex(M->VasoNaMao))
	{
		// Vaso na mao: o que sai e quanto custa, e a confirmacao quando a planta esta viva.
		const int32 Id = M->VasoNaMao;
		const FVaso& V = M->Vasos[Id];
		const bool bPendente = PendenteVaso == Id && T0 <= PendenteAte;
		C.Titulo(EFlorIcone::Lixeira, FString::Printf(TEXT("Descartar: %s (perde %s)"), LIX_Esp(V.Esp).Nome, *FlorUI::Reais(PerdaDe(Id))));
		if (bPendente) C.Passo(EFlorSemaforo::Urgente, TEXT("Aperte E de novo para confirmar"), EFlorIcone::Lixeira);
		else if (V.bMorta) C.Passo(EFlorSemaforo::Bom, TEXT("Planta morta: pode jogar fora"), EFlorIcone::Check);
		else if (M->Vendavel(V)) C.Passo(EFlorSemaforo::Atencao, TEXT("Ainda vende! Melhor na vitrine"), EFlorIcone::Carrinho);
		else C.Passo(EFlorSemaforo::Atencao, TEXT("Planta viva: ainda vai crescer"), EFlorIcone::Muda);
		C.Tecla(TEXT("E"), bPendente ? TEXT("Confirmar") : TEXT("Jogar fora"));
		return C.ToString();
	}
	// Sem vaso: plantas mortas para tirar e o composto.
	static const TCHAR* const TITULOS[] = { TEXT("Lixeira de compostagem"), TEXT("Tambor de compostagem"), TEXT("Cacamba de compostagem") };
	C.Titulo(EFlorIcone::Lixeira, TITULOS[FMath::Clamp(static_cast<int32>(Pontos[L].Modelo), 0, 2)]);
	if (NMortas > 0)
		C.Passo(EFlorSemaforo::Atencao, FString::Printf(TEXT("%d %s: aperte E"), NMortas, NMortas == 1 ? TEXT("planta morta") : TEXT("plantas mortas")), EFlorIcone::Lixeira);
	else C.Passo(EFlorSemaforo::Bom, TEXT("Nenhuma planta morta agora"), EFlorIcone::Check);
	C.Barra(EFlorIcone::Folha, TEXT("Composto"), static_cast<float>(Composto) / LIX_PLANTAS_SACO, FlorUI::VerdeClaro);
	if (Sacos > 0)
		C.Valor(EFlorIcone::Muda, FString::Printf(TEXT("%d adubo: -%s nas mudas"), Sacos, *FlorUI::Reais(LIX_VALOR_SACO)), FlorUI::Verde);
	C.Linha(EFlorIcone::Mao, TEXT("Vaso feio? Mire nele e aperte X"));
	if (NMortas > 0) C.Tecla(TEXT("E"), TEXT("Tirar mortas"));
	return C.ToString();
}

bool ALixeira::UsarInterativo(const UPrimitiveComponent* Alvo, AJogadorFP* /*J*/)
{
	const int32 L = LixeiraDe(Alvo);
	if (L == INDEX_NONE || !M) return false;
	AbrirPorUm(L, LIX_ABERTA_USO_S);
	if (M->Vasos.IsValidIndex(M->VasoNaMao))
	{
		Descartar(M->VasoNaMao, TEXT("E"));
		return true;
	}
	if (RecolherMortas() == 0) M->Avisar(FlorUI::Aviso(EFlorIcone::Check, TEXT("Nenhuma planta morta agora")));
	return true;
}

void ALixeira::CompletarCartaoVaso(int32 VasoId, FFlorCartao& C) const
{
	if (!M || !M->Vasos.IsValidIndex(VasoId)) return;
	const FVaso& V = M->Vasos[VasoId];
	if (V.Onde == EOndeVaso::Cliente || V.bReservado) return;
	if (PendenteVaso == VasoId && Agora() <= PendenteAte)
	{
		C.Linha(EFlorIcone::Alerta, FString::Printf(TEXT("X de novo: jogar fora (-%s)"), *FlorUI::Reais(PerdaDe(VasoId))), FlorUI::Coral);
		return;
	}
	// Morta na bancada ja tem "E Jogar fora"; na mao (ou feia: passada/murchando) ganha o atalho X.
	const bool bFeia = !V.bMorta && (M->Estagio(V) == TEXT("passada") || M->Murcha(V) > 0.4f);
	if ((V.bMorta && V.Onde == EOndeVaso::Jogador) || bFeia) C.Tecla(TEXT("X"), TEXT("Jogar fora"));
}

// ======================= descarte =======================

int32 ALixeira::IndiceMaisProxima(const FVector& PosCm) const
{
	int32 Melhor = INDEX_NONE;
	double MelhorD = TNumericLimits<double>::Max();
	for (int32 L = 0; L < Pontos.Num(); L++)
	{
		const double D = FVector::DistSquared(PosCm, Pontos[L].Boca);
		if (D < MelhorD)
		{
			MelhorD = D;
			Melhor = L;
		}
	}
	return Melhor;
}

FVector ALixeira::MaisProxima(const FVector& PosCm, FString* Nome) const
{
	const int32 L = IndiceMaisProxima(PosCm);
	if (L == INDEX_NONE) return PosCm;
	if (Nome) *Nome = Pontos[L].Nome;
	return Pontos[L].Boca;
}

bool ALixeira::Descartar(int32 VasoId, const TCHAR* Tecla)
{
	if (!M || !M->Vasos.IsValidIndex(VasoId)) return false;
	FVaso& V = M->Vasos[VasoId];
	if (V.Onde == EOndeVaso::Fora || V.Onde == EOndeVaso::Cliente) return false;
	if (V.bReservado)
	{
		M->Avisar(FlorUI::Aviso(EFlorIcone::Pessoa, TEXT("Reservado para um cliente")));
		return false;
	}
	const FString NomeEsp = LIX_Esp(V.Esp).Nome;
	const float Perda = PerdaDe(VasoId);
	const float T0 = Agora();
	// Planta viva: so na segunda vez (3 s) para nao jogar fora sem querer.
	if (!V.bMorta && !(PendenteVaso == VasoId && T0 <= PendenteAte))
	{
		PendenteVaso = VasoId;
		PendenteAte = T0 + LIX_CONFIRMA_S;
		M->Avisar(FlorUI::Aviso(EFlorIcone::Alerta, FString::Printf(TEXT("%s ainda viva: aperte %s de novo para jogar fora (-%s)"),
			*NomeEsp, Tecla ? Tecla : TEXT("E"), *FlorUI::Reais(Perda))));
		return false;
	}
	PendenteVaso = INDEX_NONE;

	// De onde sai (para a animacao): instancia da bancada/vitrine ou o vaso da mao do jogador.
	const bool bMao = V.Onde == EOndeVaso::Jogador;
	AJogadorFP* J = M->Jogador();
	FTransform Ini = FTransform::Identity;
	bool bTemIni = false;
	if (bMao && J && J->NaMao)
	{
		Ini = J->NaMao->GetComponentTransform();
		bTemIni = true;
	}
	else if (V.Grupo && V.Inst != INDEX_NONE)
		bTemIni = V.Grupo->GetInstanceTransform(V.Inst, Ini, true);
	UStaticMesh* Malha = V.Grupo ? V.Grupo->GetStaticMesh() : nullptr;
	const float Mu = M->Murcha(V);

	// Desperdicio: a planta morta ja foi contada quando morreu (Gestao::AoMorrer); viva conta agora. Vaso e substrato sempre.
	if (M->Gestao)
	{
		const float Planta = ValorPlanta(V);
		if (Planta > 0.f) M->Gestao->Desperdicio(EDesp::Plantas, 1.f, Planta);
		M->Gestao->AoDescartarVaso(VasoId);
	}
	const bool bMorta = V.bMorta;
	M->LiberarVaso(VasoId);   // o lugar fica livre; se estava na mao, a mao fica vazia
	if (bMao) M->AtualizarJogadorMao(J);

	if (bTemIni)
	{
		const FVector De = Ini.GetLocation();
		const int32 L = IndiceMaisProxima(De);
		const bool bVoa = L != INDEX_NONE && FVector::DistSquared(De, Pontos[L].Boca) < FMath::Square(LIX_VOO_MAX);
		AnimarSaida(Malha, Ini, Mu, bVoa ? L : INDEX_NONE);
	}
	Compostar(1);
	if (bMorta) M->Avisar(FlorUI::Aviso(EFlorIcone::Lixeira, FString::Printf(TEXT("%s morta: para a compostagem"), *NomeEsp)));
	else M->Avisar(FlorUI::Aviso(EFlorIcone::Lixeira, FString::Printf(TEXT("%s jogada fora (-%s)"), *NomeEsp, *FlorUI::Reais(Perda))));
	if (bMorta && NMortas > 0) NMortas--;
	return true;
}

int32 ALixeira::RecolherMortas()
{
	if (!M) return 0;
	const APawn* Jog = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector PJ = Jog ? Jog->GetActorLocation() : FVector::ZeroVector;
	int32 N = 0, Efeitos = 0;
	for (int32 i = 0; i < M->Vasos.Num(); i++)
	{
		const FVaso& V = M->Vasos[i];
		if (!V.bMorta || (V.Onde != EOndeVaso::Bancada && V.Onde != EOndeVaso::Vitrine)) continue;
		// Efeito (vaso encolhendo com folhas) so nas que o jogador pode ver.
		FTransform T;
		if (Jog && Efeitos < LIX_EFEITOS_MAX && V.Grupo && V.Inst != INDEX_NONE && V.Grupo->GetInstanceTransform(V.Inst, T, true)
			&& FVector::DistSquared(T.GetLocation(), PJ) < FMath::Square(LIX_EFEITO_RAIO))
		{
			AnimarSaida(V.Grupo->GetStaticMesh(), T, 1.f, INDEX_NONE);
			Efeitos++;
		}
		if (M->Gestao) M->Gestao->AoDescartarVaso(i);   // a planta ja contou no AoMorrer; aqui o vaso e o substrato
		M->LiberarVaso(i);
		N++;
	}
	if (N > 0)
	{
		Compostar(N);
		NMortas = 0;
		if (Jog) AbrirPorUm(IndiceMaisProxima(PJ), LIX_ABERTA_USO_S);
		M->Avisar(FlorUI::Aviso(EFlorIcone::Lixeira, FString::Printf(TEXT("%d %s para a compostagem"), N, N == 1 ? TEXT("planta morta") : TEXT("plantas mortas"))));
	}
	return N;
}

void ALixeira::Compostar(int32 Plantas)
{
	Composto += Plantas;
	while (Composto >= LIX_PLANTAS_SACO)
	{
		Composto -= LIX_PLANTAS_SACO;
		Sacos++;
		M->Avisar(FlorUI::Aviso(EFlorIcone::Muda, FString::Printf(TEXT("Composto pronto: adubo desconta %s nas mudas"), *FlorUI::Reais(LIX_VALOR_SACO))));
	}
}

void ALixeira::Contar()
{
	if (!M) return;
	int32 N = 0;
	for (const FVaso& V : M->Vasos)
		if (V.bMorta && (V.Onde == EOndeVaso::Bancada || V.Onde == EOndeVaso::Vitrine)) N++;
	NMortas = N;
	// Adubo do composto: abate o substrato da compra de mudas do dia (no maximo metade do que foi gasto com mudas).
	if (Sacos > 0 && M->Gestao && M->Gestao->NumDias() > 0 && M->Gestao->Hoje().Valor(ECatFin::Mudas) >= LIX_MUDAS_MIN)
	{
		Sacos--;
		M->Saldo += LIX_VALOR_SACO;
		M->Gestao->Gasto(ECatFin::Mudas, -LIX_VALOR_SACO);
		M->Avisar(FlorUI::Aviso(EFlorIcone::Muda, FString::Printf(TEXT("Adubo do composto: %s de volta nas mudas"), *FlorUI::Reais(LIX_VALOR_SACO))));
	}
}

// ======================= animacoes =======================

int32 ALixeira::PegarInstancia(UInstancedStaticMeshComponent* G, const FTransform& T)
{
	if (!G) return INDEX_NONE;
	TArray<int32>* Livres = InstLivres.Find(G);
	if (Livres && Livres->Num() > 0)
	{
		const int32 I = Livres->Pop();
		G->UpdateInstanceTransform(I, T, true, true, true);
		return I;
	}
	return G->AddInstance(T, true);
}

void ALixeira::LargarInstancia(UInstancedStaticMeshComponent* G, int32 Inst)
{
	if (!G || Inst == INDEX_NONE) return;
	G->UpdateInstanceTransform(Inst, LIX_Escondido(), true, true, true);
	InstLivres.FindOrAdd(G).Add(Inst);
}

void ALixeira::AnimarSaida(UStaticMesh* Malha, const FTransform& Ini, float Murcha, int32 Lixeira)
{
	if (!Malha)
	{
		SoltarFolhas(Ini.GetLocation(), 6);
		return;
	}
	// Uma ISM por malha de planta, com o dado de murcha (o material das plantas le PerInstanceCustomData 0).
	UInstancedStaticMeshComponent* G = GruposVoo.FindRef(Malha);
	if (!G)
	{
		G = NovaIsm(Malha, nullptr, false, true);
		G->SetNumCustomDataFloats(2);
		GruposVoo.Add(Malha, G);
	}
	FLixVoo Voo;
	Voo.Grupo = G;
	Voo.Inst = PegarInstancia(G, Ini);
	if (Voo.Inst == INDEX_NONE) return;
	G->SetCustomDataValue(Voo.Inst, 0, Murcha, true);
	Voo.Ini = Ini;
	Voo.Lixeira = Lixeira;
	Voo.Giro = FMath::FRandRange(140.f, 260.f) * (FMath::RandBool() ? 1.f : -1.f);
	if (Pontos.IsValidIndex(Lixeira))
	{
		Voo.Fim = Pontos[Lixeira].Boca;
		const float Dist = static_cast<float>(FVector::Dist(Ini.GetLocation(), Voo.Fim));
		Voo.Dur = FMath::Clamp(Dist / LIX_VOO_VEL, LIX_VOO_MIN_S, LIX_VOO_MAX_S);
		AbrirPorUm(Lixeira, Voo.Dur + LIX_ABERTA_USO_S);
	}
	else
	{
		Voo.Fim = Ini.GetLocation();
		Voo.Dur = LIX_SOME_S;
		SoltarFolhas(Ini.GetLocation(), 7);
	}
	Voos.Add(Voo);
}

void ALixeira::SoltarFolhas(const FVector& Pos, int32 N)
{
	for (int32 k = 0; k < N && PedacosVivos.Num() < LIX_PEDACOS_MAX; k++)
	{
		FLixPedaco Pd;
		Pd.Tipo = k % 3 == 2 ? 1 : 0;   // 2 folhas para cada torrao
		if (!Pedacos.IsValidIndex(Pd.Tipo) || !Pedacos[Pd.Tipo]) continue;
		Pd.Pos = Pos + FVector(FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(0.f, 8.f));
		Pd.Vel = FVector(FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(140.f, 260.f));
		Pd.Dur = FMath::FRandRange(0.5f, 0.85f);
		Pd.Tam = FMath::FRandRange(0.03f, 0.05f);
		Pd.Giro = FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f);
		Pd.Inst = PegarInstancia(Pedacos[Pd.Tipo], FTransform(Pd.Giro, Pd.Pos, FVector(Pd.Tam)));
		if (Pd.Inst != INDEX_NONE) PedacosVivos.Add(Pd);
	}
}

void ALixeira::AnimarVoos(float Dt)
{
	// Vasos: em arco ate a boca da lixeira (encolhendo e girando) ou afundando e sumindo no lugar.
	for (int32 i = Voos.Num() - 1; i >= 0; i--)
	{
		FLixVoo& Voo = Voos[i];
		Voo.T += Dt / FMath::Max(0.05f, Voo.Dur);
		const float A = FMath::Min(1.f, Voo.T);
		const FRotator R0 = Voo.Ini.Rotator();
		const FVector E0 = Voo.Ini.GetScale3D();
		FTransform T;
		if (Voo.Lixeira != INDEX_NONE)
		{
			const FVector De = Voo.Ini.GetLocation();
			const float Arco = FMath::Clamp(static_cast<float>(FVector::Dist(De, Voo.Fim)) * 0.3f, 40.f, 160.f);
			const FVector Pos = FMath::Lerp(De, Voo.Fim, A) + FVector(0.f, 0.f, Arco * 4.f * A * (1.f - A));
			T = FTransform(FRotator(R0.Pitch + 35.f * A, R0.Yaw + Voo.Giro * A, R0.Roll), Pos, E0 * FMath::Lerp(1.f, LIX_ESCALA_FIM, A));
		}
		else
			T = FTransform(FRotator(R0.Pitch, R0.Yaw + 360.f * A, R0.Roll), Voo.Ini.GetLocation() - FVector(0.f, 0.f, 20.f * A * A),
				E0 * FMath::Max(0.001f, 1.f - LIX_Suave(A)));
		if (A < 1.f)
		{
			if (Voo.Grupo) Voo.Grupo->UpdateInstanceTransform(Voo.Inst, T, true, true, true);
			continue;
		}
		LargarInstancia(Voo.Grupo, Voo.Inst);
		if (Pontos.IsValidIndex(Voo.Lixeira))
		{
			SoltarFolhas(Voo.Fim, 5);
			Tocar(SonsQueda.IsValidIndex(Voo.Lixeira) ? SonsQueda[Voo.Lixeira] : nullptr, LIX_VOL_QUEDA);
		}
		Voos.RemoveAtSwap(i);
	}
	// Pedacinhos de folha e terra: sobem, caem e somem.
	for (int32 i = PedacosVivos.Num() - 1; i >= 0; i--)
	{
		FLixPedaco& Pd = PedacosVivos[i];
		Pd.Vida += Dt;
		UInstancedStaticMeshComponent* G = Pedacos.IsValidIndex(Pd.Tipo) ? Pedacos[Pd.Tipo] : nullptr;
		if (Pd.Vida >= Pd.Dur || !G)
		{
			LargarInstancia(G, Pd.Inst);
			PedacosVivos.RemoveAtSwap(i);
			continue;
		}
		Pd.Vel.Z -= LIX_GRAVIDADE * Dt;
		Pd.Pos += Pd.Vel * Dt;
		Pd.Giro.Yaw += 400.f * Dt;
		Pd.Giro.Pitch += 250.f * Dt;
		const float Fim = 1.f - FMath::Square(Pd.Vida / Pd.Dur);
		const FVector Escala = Pd.Tipo == 0 ? FVector(Pd.Tam, Pd.Tam * 0.7f, Pd.Tam * 0.15f) : FVector(Pd.Tam * 0.8f);
		G->UpdateInstanceTransform(Pd.Inst, FTransform(Pd.Giro, Pd.Pos, Escala * FMath::Max(0.05f, Fim)), true, true, true);
	}
}
