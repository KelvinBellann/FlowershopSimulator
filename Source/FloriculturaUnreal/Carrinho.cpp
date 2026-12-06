// Carrinhos de flores empurraveis (agente LOGISTICA). O jogador pega um carrinho (E), empurra em primeira pessoa (o
// carrinho vai na frente, segue o olhar com atraso, gira com raio de carrinho, varre a colisao e nao desce degrau),
// carrega vasos prontos das bancadas (F: tela com - e + por especie), leva para a loja (vitrines) ou deixa na plataforma
// da doca (o caminhao do atacado leva). Os vasos sao os reais do AMundoFlor (Onde = Carrinho) e vao no save.
#include "Carrinho.h"
#include "MundoFlor.h"
#include "JogadorFP.h"
#include "FlorSave.h"
#include "FlorUI.h"
#include "FlorEspecies.h"
#include "Gestao.h"
#include "Agua.h"
#include "Lixeira.h"
#include "Apresentacao.h"
#include "Components/SceneComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "InputCoreTypes.h"

namespace
{
	// ---------- carrinho (cm; X ao longo do comprimento, Y largura, Z para cima, origem no chao no centro) ----------
	constexpr float CARR_C = CarrinhoPlanta::Comprimento * 100.f;
	constexpr float CARR_L = CarrinhoPlanta::Largura * 100.f;
	constexpr int32 CARR_CAP = CarrinhoPlanta::Capacidade;
	constexpr int32 CARR_POR_PRAT = CarrinhoPlanta::PorPrateleira;
	// Quatro prateleiras (a de baixo apoiada no chassi). Mais baixo que o carrinho CC de 1,9 m para o jogador enxergar
	// por cima (o olho fica a 1,60 m): coluna de 1,45 m.
	constexpr float CARR_NIVEIS[] = { 16.f, 50.f, 84.f, 118.f };
	constexpr int32 CARR_N_NIVEIS = UE_ARRAY_COUNT(CARR_NIVEIS);
	static_assert(CARR_N_NIVEIS * CarrinhoPlanta::PorPrateleira == CarrinhoPlanta::Capacidade, "CARR_NIVEIS");
	constexpr float CARR_ALTURA = 145.f;                 // topo das colunas
	constexpr float CARR_BARRA = 100.f;                  // barra de empurrar nas duas pontas
	constexpr float CARR_CHASSI = 12.f;                  // chassi (embaixo da prateleira de baixo)
	constexpr float CARR_PLACA_Z = 128.f;                // placa "12/24"
	constexpr float CARR_RODA_R = 5.f;                   // rodizio de 100 mm
	constexpr float CARR_RODA_X = CARR_C * 0.5f - 10.f, CARR_RODA_Y = CARR_L * 0.5f - 7.f;
	constexpr float CARR_RODA_RASTRO = 3.f;              // cm do eixo do rodizio ate o eixo da roda (o rodizio arrasta)
	constexpr float CARR_PASSO_X = 42.f, CARR_PASSO_Y = 28.f;   // casas: 3 ao longo x 2 na largura
	constexpr float CARR_VASO_ALT = 31.f, CARR_VASO_ALT_TOPO = 40.f, CARR_VASO_LARG = 27.f;   // cm livres por casa

	// ---------- empurrar ----------
	constexpr float CARR_MAO = 55.f;                     // cm do centro do jogador ate a ponta do carrinho (bracos)
	constexpr float CARR_VEL_VAZIO = 190.f, CARR_VEL_CHEIO = 150.f;   // MaxWalkSpeed empurrando (cm/s)
	constexpr float CARR_VEL_ANDAR = 320.f;              // velocidade normal do jogador (JogadorFP)
	constexpr float CARR_GIRO_PARADO = 55.f;             // graus/s girando parado (4 rodizios giratorios)
	constexpr float CARR_RAIO_GIRO = 110.f;              // cm: raio minimo andando
	constexpr float CARR_ENGATE = 0.35f;                 // s para o carrinho encostar nas maos
	constexpr float CARR_FOLGA = 6.f;                    // cm que o jogador entra no carrinho travado antes de voltar
	constexpr float CARR_SOLTA_LONGE = 250.f;            // cm: jogador longe do puxador (teleporte) solta o carrinho
	constexpr float CARR_DEGRAU = 6.f;                   // cm que o rodizio vence (soleira); mais que isso trava
	constexpr float CARR_RAMPA_MAX = 0.14f;              // inclinacao maxima que o carrinho sobe (a rampa da doca tem 7,5%)
	constexpr float CARR_CAIXA_BAIXO = 22.f;             // cm: a caixa da varredura passa por cima das guias e da soleira
	constexpr float CARR_CANTO = 6.f;                    // cm para dentro dos cantos ao medir o piso
	constexpr float CARR_PISO_ACIMA = 50.f, CARR_PISO_ABAIXO = 120.f;
	constexpr float CARR_SOM_VEL = 150.f, CARR_SOM_VOLUME = 0.55f;

	// ---------- alcance e telas ----------
	constexpr float CARR_ALCANCE_BANCADA = 250.f;        // cm do centro do carrinho ate a borda da bancada
	constexpr float CARR_ALCANCE_VITRINE = 450.f;        // cm do centro do carrinho ate o centro da vitrine
	constexpr float CARR_ALCANCE_TELA = 450.f;           // jogador mais longe que isso do carrinho fecha a tela
	constexpr float CARR_MIRA_S = 0.3f;                  // s que o carrinho conta como mirado (tecla F)
	constexpr float CARR_CACHE_S = 0.25f;                // s do cache do cartao
	constexpr float CARR_RECALCULO_S = 0.5f;             // s entre recontagens com a tela aberta
	constexpr float CARR_MSG_S = 2.5f;
	constexpr int32 CARR_DICA_PRONTAS = 10;              // prontos na estufa para a seta apontar um carrinho vazio
	constexpr float CARR_DICA_RAIO = 3500.f;             // cm
	constexpr float CARR_REGA = 0.4f, CARR_REGA_LITROS = 0.8f;   // igual ao AMundoFlor::RegarModulo
	constexpr int32 CARR_LINHAS_MAX = 7;                 // especies por coluna na tela
	const TCHAR* CARR_SOM = TEXT("carrinho_rodinhas");

	// ---------- loja (metros Unity: x -6..6, z 4..14) ----------
	constexpr float CARR_LOJA_X0 = -6.f, CARR_LOJA_X1 = 6.f, CARR_LOJA_Z0 = 4.f, CARR_LOJA_Z1 = 14.f;

	// ---------- soleira da porta de servico do deposito (Deposito.cpp: granito de 4 cm, x 0,25..1,25, face z -4,11) ----------
	constexpr float CARR_SOLEIRA_X0 = 0.25f, CARR_SOLEIRA_X1 = 1.25f, CARR_SOLEIRA_Z = -4.11f, CARR_SOLEIRA_Y = 0.04f;
	constexpr float CARR_RAMPINHA = 0.3f;                // m: rampinha de borracha de 4 cm em 30 cm (13%)
	// Porta da frente da loja (Loja.cpp: vao x -1,5..1,5, parede z 13,9..14,1; folhas correm por dentro em z 13,84).
	constexpr float CARR_LOJA_PORTA = 1.45f, CARR_LOJA_VAO_Z0 = 13.88f, CARR_LOJA_VAO_Z1 = 14.12f, CARR_LOJA_SOLEIRA_Y = 0.035f;

	/** Carrinhos fora da plataforma: passeio das estufas (a leste da Estufa 1) e porta de servico do deposito. */
	struct FCarrCasa { float X, Z, Yaw; };               // metros Unity; yaw Unreal (90 = comprido em x)
	const FCarrCasa CARR_EXTRAS[] = { { 9.6f, -22.6f, 90.f }, { 3.4f, -5.1f, 90.f } };

	const FEspecieFlor& CARR_Esp(int32 I)
	{
		const TArray<FEspecieFlor>& Cat = CatalogoEspecies();
		return Cat[FMath::Clamp(I, 0, Cat.Num() - 1)];
	}

	/** Cor do icone de cada especie (mesmas cores das placas das estufas). */
	FLinearColor CARR_CorEspecie(int32 Esp)
	{
		struct FCarrCor { const TCHAR* Id; const TCHAR* Hex; };
		static const FCarrCor Cores[] = {
			{ TEXT("rosa"), TEXT("#d7263d") }, { TEXT("gerbera"), TEXT("#f46036") }, { TEXT("crisantemo"), TEXT("#f2c12e") },
			{ TEXT("orquidea"), TEXT("#8e44ad") }, { TEXT("kalanchoe"), TEXT("#e86fa6") }, { TEXT("violeta"), TEXT("#6a4c93") },
			{ TEXT("girassol"), TEXT("#e0a800") }, { TEXT("begonia"), TEXT("#d81b60") }, { TEXT("anturio"), TEXT("#c62828") },
			{ TEXT("suculenta"), TEXT("#00897b") }, { TEXT("fucsia"), TEXT("#c2185b") }, { TEXT("samambaia"), TEXT("#2e8b57") },
			{ TEXT("hera"), TEXT("#3b7d3b") }, { TEXT("renda"), TEXT("#4c9a4c") },
		};
		const FString Id = CARR_Esp(Esp).Id;
		for (const FCarrCor& Cor : Cores)
			if (Id.StartsWith(Cor.Id)) return FlorUI::Hex(Cor.Hex);
		return CARR_Esp(Esp).bFolhagem ? FlorUI::Verde : FlorUI::Rosa;
	}

	/** Vaso pronto candidato a ir para o carrinho (ordem do estagio e distancia). */
	struct FCarrCand { int32 Id; int32 Ordem; float Dist; };
	/** Linha "No carrinho" da tela: vasos de uma especie, com sede e mortos. */
	struct FCarrNoCarro { int32 Esp; int32 N; int32 Sede; int32 Mortas; };

	EFlorIcone CARR_IconeEspecie(int32 Esp) { return CARR_Esp(Esp).bFolhagem ? EFlorIcone::Folha : EFlorIcone::Flor; }

	/** Ordem de preferencia para levar (florida, botao, folhagem pronta, passada por ultimo): menor = antes. */
	int32 CARR_Ordem(const FString& Estagio)
	{
		if (Estagio == TEXT("florida")) return 0;
		if (Estagio == TEXT("botao")) return 1;
		if (Estagio == TEXT("passada")) return 3;
		return 2;
	}

	/** Distancia 2D (cm) do ponto ate a caixa do modulo (0 dentro). */
	float CARR_DistModulo(const FVector& P, const FModulo& Mod)
	{
		const float DX = FMath::Max(0.f, static_cast<float>(FMath::Abs(P.X - Mod.Centro.X) - Mod.Meia.X));
		const float DY = FMath::Max(0.f, static_cast<float>(FMath::Abs(P.Y - Mod.Centro.Y) - Mod.Meia.Y));
		return FMath::Sqrt(DX * DX + DY * DY);
	}

	/** Quadrilatero com a face para o lado Fora (mesma regra de triangulos do FBuqueGeo). */
	void CARR_Quad(TArray<FVector>& V, TArray<int32>& T, TArray<FVector>& N, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Fora)
	{
		FVector Nn = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
		const bool bContra = FVector::DotProduct(Nn, Fora) < 0.f;
		if (bContra) Nn = -Nn;
		const int32 I = V.Num();
		V.Append({ A, B, C, D });
		N.Append({ Nn, Nn, Nn, Nn });
		if (bContra) T.Append({ I, I + 1, I + 2, I, I + 2, I + 3 });
		else T.Append({ I, I + 2, I + 1, I, I + 3, I + 2 });
	}

	/** Bloco (metros Unity): x de X0 a X1, z de Z0 a Z1, topo Y0 em Z0 e Y1 em Z1, base YBase (lados, pontas e topo). */
	void CARR_Bloco(TArray<FVector>& V, TArray<int32>& T, TArray<FVector>& N, float X0, float X1, float Z0, float Z1, float Y0, float Y1, float YBase)
	{
		const FVector T00 = AMundoFlor::U(X0, Y0, Z0), T10 = AMundoFlor::U(X1, Y0, Z0), T01 = AMundoFlor::U(X0, Y1, Z1), T11 = AMundoFlor::U(X1, Y1, Z1);
		const FVector B00 = AMundoFlor::U(X0, YBase, Z0), B10 = AMundoFlor::U(X1, YBase, Z0), B01 = AMundoFlor::U(X0, YBase, Z1), B11 = AMundoFlor::U(X1, YBase, Z1);
		CARR_Quad(V, T, N, T00, T10, T11, T01, FVector::UpVector);
		CARR_Quad(V, T, N, B00, B01, T01, T00, FVector(0.f, -1.f, 0.f));
		CARR_Quad(V, T, N, B10, T10, T11, B11, FVector(0.f, 1.f, 0.f));
		if (Y0 > YBase + 0.001f) CARR_Quad(V, T, N, B00, T00, T10, B10, FVector(-1.f, 0.f, 0.f));
		if (Y1 > YBase + 0.001f) CARR_Quad(V, T, N, B01, B11, T11, T01, FVector(1.f, 0.f, 0.f));
	}

	/** Botao arredondado da tela (mesmo desenho do painel das estufas); true no clique. */
	bool CARR_Botao(UCanvas* Canvas, float BX, float BY, float BW, float BH, const FString& BT, const FLinearColor& BCor, bool bAtivo, EFlorIcone BI,
		float MX, float MY, bool bClique, float S)
	{
		const bool bSobre = MX >= BX && MX <= BX + BW && MY >= BY && MY <= BY + BH;
		const FLinearColor Fundo = !bAtivo ? FlorUI::CremeEscuro : (bSobre ? FlorUI::ComAlfa(BCor * 1.15f, 1.f) : BCor);
		FlorUI::RetanguloRedondo(Canvas, BX, BY, BW, BH, FMath::Min(BH * 0.5f, 12.f * S), Fundo);
		const float Tam = FMath::Min(FlorUI::TAM_TEXTO * S, BH * 0.5f);
		const float LT = FlorUI::Largura(Canvas, BT, Tam);
		const float LI = BI != EFlorIcone::Nenhum ? Tam * 1.4f : 0.f;
		const float X0 = BX + (BW - LT - LI) * 0.5f;
		if (BI != EFlorIcone::Nenhum) FlorUI::Icone(Canvas, BI, X0 + Tam * 0.55f, BY + BH * 0.5f, Tam * 1.15f);
		FlorUI::Texto(Canvas, BT, X0 + LI, BY + (BH - Tam) * 0.5f - Tam * 0.05f, Tam, bAtivo ? FlorUI::Branco : FlorUI::Cinza);
		return bAtivo && bSobre && bClique;
	}
}

// ======================= montagem =======================

ACarrinhos::ACarrinhos()
{
	PrimaryActorTick.bCanEverTick = true;
	// Depois do CharacterMovement do quadro: o carrinho vai para onde o jogador ja andou.
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void ACarrinhos::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	MatMetal = M->Cor(TEXT("#a3aab0"), 0.45f, 0.7f);          // mesmo aco dos racks da doca
	MatPrateleira = M->Cor(TEXT("#c4c8c6"), 0.4f, 0.8f);      // chapa galvanizada
	MatPreto = M->Cor(TEXT("#1e1f21"), 0.6f);
	MatBorracha = M->Cor(TEXT("#2a2a2a"), 0.95f);
	MatPlaca = M->Cor(TEXT("#2f7a3a"), 0.6f);
	const float ZPlat = CarrinhoPlanta::PlataformaZ;
	for (const float X : CarrinhoPlanta::PlataformaX) CriarCarro(AMundoFlor::U(X, 1.25f, ZPlat), 0.f);
	for (const FCarrCasa& Casa : CARR_EXTRAS) CriarCarro(AMundoFlor::U(Casa.X, 0.05f, Casa.Z), Casa.Yaw);
	CriarRampinhas();
	if (M->CarregarSom(CARR_SOM)) SomRodas = M->Som(CARR_SOM, FVector::ZeroVector, 0.f, 1500.f, false);
	HoraVista = M->MinutoAbsoluto() / 60;
}

USceneComponent* ACarrinhos::NovoPivo(USceneComponent* Pai, const FVector& PosCm, const FRotator& Giro)
{
	USceneComponent* P = NewObject<USceneComponent>(this);
	P->SetMobility(EComponentMobility::Movable);
	P->SetupAttachment(Pai ? Pai : RootComponent.Get());
	P->SetRelativeLocationAndRotation(PosCm, Giro);
	P->RegisterComponent();
	return P;
}

UStaticMeshComponent* ACarrinhos::NovaPeca(USceneComponent* Pai, int32 Malha, UMaterialInterface* Mat, const FVector& PosCm, const FVector& Escala, const FRotator& Giro)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(Pai ? Pai : RootComponent.Get());
	C->SetStaticMesh(M->MalhaBasica(Malha));
	C->SetMaterial(0, Mat);
	C->SetRelativeTransform(FTransform(Giro, PosCm, Escala));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->RegisterComponent();
	return C;
}

UInstancedStaticMeshComponent* ACarrinhos::NovoGrupo(USceneComponent* Pai, UStaticMesh* Malha, UMaterialInterface* Mat)
{
	UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
	G->SetMobility(EComponentMobility::Movable);
	G->SetupAttachment(Pai);
	G->SetStaticMesh(Malha);
	if (Mat) G->SetMaterial(0, Mat);
	G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	G->SetCastShadow(false);
	G->RegisterComponent();
	return G;
}

void ACarrinhos::CriarCarro(const FVector& PosCm, float YawGraus)
{
	FCarrinhoFlor C;
	C.Base = NovoPivo(RootComponent, PosCm, FRotator(0.f, YawGraus, 0.f));
	C.Corpo = NovoPivo(C.Base, FVector::ZeroVector);
	UStaticMesh* Cubo = M->MalhaBasica(0);
	const float MeioC = CARR_C * 0.5f, MeioL = CARR_L * 0.5f;

	// Armacao de aco: 4 colunas, chassi, 4 prateleiras galvanizadas com aba, corrimao em cima e barra de empurrar nas
	// duas pontas (com manopla preta). Uma malha instanciada por material, presa no Corpo.
	UInstancedStaticMeshComponent* Metal = NovoGrupo(C.Corpo, Cubo, MatMetal);
	UInstancedStaticMeshComponent* Chapa = NovoGrupo(C.Corpo, Cubo, MatPrateleira);
	UInstancedStaticMeshComponent* Escuro = NovoGrupo(C.Corpo, Cubo, MatPreto);
	Metal->SetCastShadow(true);
	Chapa->SetCastShadow(true);
	for (const float SX : { -1.f, 1.f })
	{
		for (const float SY : { -1.f, 1.f })
			Metal->AddInstance(FTransform(FRotator::ZeroRotator, FVector(SX * (MeioC - 1.5f), SY * (MeioL - 1.5f), (CARR_CHASSI + CARR_ALTURA) * 0.5f),
				FVector(0.03f, 0.03f, (CARR_ALTURA - CARR_CHASSI) / 100.f)));
		// Travessas das pontas (chassi e topo) e barra de empurrar com manopla.
		for (const float Z : { CARR_CHASSI, CARR_ALTURA })
			Metal->AddInstance(FTransform(FRotator::ZeroRotator, FVector(SX * (MeioC - 1.5f), 0.f, Z), FVector(0.03f, CARR_L / 100.f, 0.03f)));
		Metal->AddInstance(FTransform(FRotator::ZeroRotator, FVector(SX * (MeioC + 2.f), 0.f, CARR_BARRA), FVector(0.03f, CARR_L / 100.f, 0.03f)));
		for (const float SY : { -1.f, 1.f })
			Metal->AddInstance(FTransform(FRotator::ZeroRotator, FVector(SX * (MeioC + 0.5f), SY * (MeioL - 1.5f), CARR_BARRA), FVector(0.05f, 0.02f, 0.02f)));
		Escuro->AddInstance(FTransform(FRotator::ZeroRotator, FVector(SX * (MeioC + 2.f), 0.f, CARR_BARRA), FVector(0.04f, (CARR_L - 16.f) / 100.f, 0.04f)));
		// Placa verde com o "12/24" virada para fora (quem empurra le a de tras).
		Escuro->AddInstance(FTransform(FRotator::ZeroRotator, FVector(SX * (MeioC + 0.2f), 0.f, CARR_PLACA_Z), FVector(0.01f, 0.32f, 0.15f)));
		NovaPeca(C.Corpo, 0, MatPlaca, FVector(SX * (MeioC + 0.8f), 0.f, CARR_PLACA_Z), FVector(0.006f, 0.3f, 0.13f));
		UTextRenderComponent* Placa = NewObject<UTextRenderComponent>(this);
		Placa->SetMobility(EComponentMobility::Movable);
		Placa->SetupAttachment(C.Corpo);
		Placa->SetRelativeLocationAndRotation(FVector(SX * (MeioC + 1.4f), 0.f, CARR_PLACA_Z), FRotator(0.f, SX > 0.f ? 0.f : 180.f, 0.f));
		Placa->SetHorizontalAlignment(EHTA_Center);
		Placa->SetVerticalAlignment(EVRTA_TextCenter);
		Placa->SetWorldSize(9.f);
		Placa->SetTextRenderColor(FColor::White);
		Placa->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Placa->SetCastShadow(false);
		Placa->RegisterComponent();
		C.Placas.Add(Placa);
	}
	for (const float SY : { -1.f, 1.f })
	{
		Metal->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.f, SY * (MeioL - 1.5f), CARR_CHASSI), FVector(CARR_C / 100.f, 0.03f, 0.03f)));
		Metal->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.f, SY * (MeioL - 1.5f), CARR_ALTURA), FVector(CARR_C / 100.f, 0.025f, 0.025f)));
	}
	for (const float Topo : CARR_NIVEIS)
	{
		Chapa->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, Topo - 0.75f), FVector(CARR_C / 100.f, CARR_L / 100.f, 0.015f)));
		for (const float SY : { -1.f, 1.f })
			Chapa->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.f, SY * (MeioL - 0.5f), Topo + 1.5f), FVector(CARR_C / 100.f, 0.01f, 0.03f)));
	}

	// Rodizios: garfo (gira no eixo vertical, arrasta a roda 3 cm) e roda de borracha com cubo (rola).
	const FRotator Deitada(0.f, 0.f, 90.f);
	for (int32 k = 0; k < 4; k++)
	{
		const float SX = k < 2 ? 1.f : -1.f, SY = (k % 2 == 0) ? -1.f : 1.f;
		USceneComponent* Garfo = NovoPivo(C.Corpo, FVector(SX * CARR_RODA_X, SY * CARR_RODA_Y, CARR_CHASSI - 1.f));
		NovaPeca(Garfo, 0, MatPreto, FVector(0.f, 0.f, 0.f), FVector(0.07f, 0.06f, 0.012f));
		for (const float Lado : { -1.f, 1.f })
			NovaPeca(Garfo, 0, MatPreto, FVector(-CARR_RODA_RASTRO * 0.5f, Lado * 2.4f, -3.5f), FVector(0.05f, 0.005f, 0.07f));
		USceneComponent* Roda = NovoPivo(Garfo, FVector(-CARR_RODA_RASTRO, 0.f, CARR_RODA_R - (CARR_CHASSI - 1.f)));
		NovaPeca(Roda, 1, MatBorracha, FVector::ZeroVector, FVector(CARR_RODA_R * 0.02f, CARR_RODA_R * 0.02f, 0.035f), Deitada);
		NovaPeca(Roda, 0, MatMetal, FVector(2.6f, 0.f, 0.f), FVector(0.015f, 0.04f, 0.015f));   // marca no cubo: ve a roda girar
		C.Garfos.Add(Garfo);
		C.Rodas.Add(Roda);
	}

	// Caixa de mira e colisao: barra o jogador e os clientes com o carrinho parado (o jogador que empurra a ignora).
	C.Caixa = NewObject<UBoxComponent>(this);
	C.Caixa->SetMobility(EComponentMobility::Movable);
	C.Caixa->SetupAttachment(C.Corpo);
	C.Caixa->SetBoxExtent(FVector(MeioC + 2.f, MeioL, (CARR_ALTURA - CARR_CHASSI) * 0.5f + 2.f));
	C.Caixa->SetRelativeLocation(FVector(0.f, 0.f, (CARR_ALTURA + CARR_CHASSI) * 0.5f));
	C.Caixa->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	C.Caixa->SetCollisionObjectType(ECC_WorldDynamic);
	C.Caixa->SetCollisionResponseToAllChannels(ECR_Ignore);
	C.Caixa->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	C.Caixa->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	C.Caixa->SetHiddenInGame(true);
	C.Caixa->SetCanEverAffectNavigation(false);   // anda o tempo todo: nao refaz a navegacao
	C.Caixa->RegisterComponent();

	C.Pos = PosCm;
	C.Yaw = YawGraus;
	const int32 I = Carros.Add(C);
	Assentar(Carros[I]);
	AtualizarPlaca(Carros[I]);
}

void ACarrinhos::CriarRampinhas()
{
	// Soleiras com degrau no caminho estufas -> deposito -> loja (NBR 9050: desnivel acima de 2 cm e degrau; ate 5 mm nao
	// precisa de nada). Sem isto o rodizio bate (o CharacterMovement do jogador sobe ate 35 cm, o carrinho so 6 cm).
	// 1) Porta de servico do deposito (Deposito.cpp): soleira de granito de 4 cm com colisao e o patio no chao (-1 cm):
	//    rampinha de borracha do lado de fora, 4 cm -> 0 em 30 cm. Por dentro o piso epoxi ja esta a 3,5 cm.
	// 2) Porta da frente da loja (Loja.cpp): a soleira de granito so e desenho, entao no vao da parede (20 cm) o pe caia
	//    no chao (-1 cm) entre o piso da loja (2 cm) e a calcada: placa de 3,5 cm no vao e rampinha para fora.
	//    O piso da loja (2 cm) fica 1,5 cm abaixo da placa (ate 2 cm, sem tratamento).
	TArray<FVector> V, N, V2, N2;
	TArray<int32> T, T2;
	CARR_Bloco(V, T, N, CARR_SOLEIRA_X0, CARR_SOLEIRA_X1, CARR_SOLEIRA_Z - CARR_RAMPINHA, CARR_SOLEIRA_Z, -0.005f, CARR_SOLEIRA_Y, -0.02f);
	M->Procedural(V, T, N, MatBorracha, true, false);
	CARR_Bloco(V2, T2, N2, -CARR_LOJA_PORTA, CARR_LOJA_PORTA, CARR_LOJA_VAO_Z0, CARR_LOJA_VAO_Z1, CARR_LOJA_SOLEIRA_Y, CARR_LOJA_SOLEIRA_Y, -0.02f);
	CARR_Bloco(V2, T2, N2, -CARR_LOJA_PORTA, CARR_LOJA_PORTA, CARR_LOJA_VAO_Z1, CARR_LOJA_VAO_Z1 + CARR_RAMPINHA, CARR_LOJA_SOLEIRA_Y, -0.005f, -0.02f);
	M->Procedural(V2, T2, N2, M->Cor(TEXT("#d9d3c9"), 0.4f), true, false);
}

// ======================= piso e pose =======================

float ACarrinhos::Agora() const
{
	const UWorld* W = GetWorld();
	return W ? static_cast<float>(W->GetRealTimeSeconds()) : 0.f;
}

bool ACarrinhos::MedirPiso(const FVector& Pos, float YawGraus, float Alturas[4]) const
{
	UWorld* W = GetWorld();
	if (!W || !M) return false;
	const FRotator Giro(0.f, YawGraus, 0.f);
	const FVector Fx = Giro.Vector();
	const FVector Fy = FRotationMatrix(Giro).GetUnitAxis(EAxis::Y);
	// Canal Pawn: o que segura o jogador em pe. Ignora os carrinhos, o jogador e qualquer outra pessoa no caminho.
	FCollisionQueryParams Q(TEXT("CarrinhoPiso"), false, this);
	if (AJogadorFP* J = M->Jogador()) Q.AddIgnoredActor(J);
	for (int32 k = 0; k < 4; k++)
	{
		const float SX = k < 2 ? 1.f : -1.f, SY = (k % 2 == 0) ? -1.f : 1.f;
		const FVector P = Pos + Fx * (SX * (CARR_C * 0.5f - CARR_CANTO)) + Fy * (SY * (CARR_L * 0.5f - CARR_CANTO));
		const FVector Ini(P.X, P.Y, Pos.Z + CARR_PISO_ACIMA), Fim(P.X, P.Y, Pos.Z - CARR_PISO_ABAIXO);
		FHitResult H;
		bool bAchou = false;
		for (int32 Tentativa = 0; Tentativa < 3 && !bAchou; Tentativa++)
		{
			if (!W->LineTraceSingleByChannel(H, Ini, Fim, ECC_Pawn, Q)) break;
			if (APawn* Pessoa = Cast<APawn>(H.GetActor()))
			{
				Q.AddIgnoredActor(Pessoa);
				continue;
			}
			bAchou = true;
		}
		if (!bAchou) return false;
		Alturas[k] = static_cast<float>(H.ImpactPoint.Z);
	}
	return true;
}

void ACarrinhos::AplicarPiso(FCarrinhoFlor& C, const float Alturas[4])
{
	for (int32 k = 0; k < 4; k++) C.Alturas[k] = Alturas[k];
	const float Frente = (Alturas[0] + Alturas[1]) * 0.5f, Tras = (Alturas[2] + Alturas[3]) * 0.5f;
	const float Esq = (Alturas[0] + Alturas[2]) * 0.5f, Dir = (Alturas[1] + Alturas[3]) * 0.5f;
	C.Pos.Z = (Frente + Tras) * 0.5f;
	C.Pitch = FMath::RadiansToDegrees(FMath::Atan2(Frente - Tras, CARR_C - 2.f * CARR_CANTO));
	// Roll positivo baixa o lado +Y: lado direito mais alto -> roll negativo.
	C.Roll = -FMath::RadiansToDegrees(FMath::Atan2(Dir - Esq, CARR_L - 2.f * CARR_CANTO));
}

void ACarrinhos::AplicarPose(FCarrinhoFlor& C)
{
	if (!C.Base || !C.Corpo) return;
	C.Base->SetWorldLocationAndRotation(C.Pos, FRotator(0.f, C.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	C.Corpo->SetRelativeRotation(FRotator(C.Pitch, 0.f, C.Roll), false, nullptr, ETeleportType::TeleportPhysics);
}

void ACarrinhos::Assentar(FCarrinhoFlor& C)
{
	float Alt[4];
	if (MedirPiso(C.Pos, C.Yaw, Alt)) AplicarPiso(C, Alt);
	AplicarPose(C);
}

bool ACarrinhos::Mover(FCarrinhoFlor& C, const FVector& Alvo, float YawAlvo)
{
	UWorld* W = GetWorld();
	if (!W || !M) return false;
	AJogadorFP* J = M->Jogador();
	FCollisionQueryParams Q(TEXT("CarrinhoVarre"), false);
	Q.AddIgnoredComponent(C.Caixa);
	if (J) Q.AddIgnoredActor(J);
	// Caixa do carrinho acima das guias e da soleira; os degraus e as quedas sao barrados pela medida do piso.
	const FVector Meia(CARR_C * 0.5f - 1.f, CARR_L * 0.5f - 1.f, (CARR_ALTURA - CARR_CAIXA_BAIXO) * 0.5f);
	const FCollisionShape Forma = FCollisionShape::MakeBox(Meia);
	const FVector Subida(0.f, 0.f, CARR_CAIXA_BAIXO + Meia.Z);
	float YawUsado = YawAlvo;
	FQuat Giro = FRotator(C.Pitch, YawUsado, C.Roll).Quaternion();
	const FVector Ini = C.Pos + Giro.RotateVector(Subida);
	FVector Fim = FVector(Alvo.X, Alvo.Y, C.Pos.Z) + Giro.RotateVector(Subida);
	FHitResult H;
	bool bLivre = true;
	W->SweepSingleByChannel(H, Ini, Fim, Giro, ECC_Pawn, Forma, Q);
	if (H.bStartPenetrating)
	{
		// Girar encostaria em algo: tenta so andar, sem girar.
		YawUsado = C.Yaw;
		Giro = FRotator(C.Pitch, YawUsado, C.Roll).Quaternion();
		Fim = FVector(Alvo.X, Alvo.Y, C.Pos.Z) + Giro.RotateVector(Subida);
		const FVector IniReto = C.Pos + Giro.RotateVector(Subida);
		H = FHitResult();
		W->SweepSingleByChannel(H, IniReto, Fim, Giro, ECC_Pawn, Forma, Q);
		bLivre = false;
	}
	FVector Final = Fim;
	if (H.bStartPenetrating)
	{
		// Ja nasceu encostado (outro carrinho, porta fechando): deixa sair sem varrer para nao prender.
		Final = Fim;
	}
	else if (H.bBlockingHit)
	{
		bLivre = false;
		Final = FVector(H.Location);
		// Desliza ao longo da parede com o que sobrou do movimento.
		FVector Normal = H.ImpactNormal;
		Normal.Z = 0.f;
		Normal = Normal.GetSafeNormal();
		FVector Resto = Fim - H.Location;
		Resto.Z = 0.f;
		Resto -= Normal * FVector::DotProduct(Resto, Normal);
		if (Resto.SizeSquared() > 1.f)
		{
			FHitResult H2;
			W->SweepSingleByChannel(H2, H.Location, H.Location + Resto, Giro, ECC_Pawn, Forma, Q);
			Final = H2.bBlockingHit ? FVector(H2.bStartPenetrating ? FVector(H.Location) : FVector(H2.Location)) : FVector(H.Location) + Resto;
		}
	}
	FVector Pe = Final - Giro.RotateVector(Subida);
	Pe.Z = C.Pos.Z;
	// Piso embaixo dos 4 cantos na pose nova: sem piso, degrau maior que a soleira ou rampa ingreme demais = trava.
	float Alt[4];
	if (!MedirPiso(Pe, YawUsado, Alt)) return false;
	const FVector FxA = FRotator(0.f, C.Yaw, 0.f).Vector(), FyA = FRotationMatrix(FRotator(0.f, C.Yaw, 0.f)).GetUnitAxis(EAxis::Y);
	const FVector FxN = FRotator(0.f, YawUsado, 0.f).Vector(), FyN = FRotationMatrix(FRotator(0.f, YawUsado, 0.f)).GetUnitAxis(EAxis::Y);
	for (int32 k = 0; k < 4; k++)
	{
		const float SX = k < 2 ? 1.f : -1.f, SY = (k % 2 == 0) ? -1.f : 1.f;
		const FVector Canto = FVector(SX * (CARR_C * 0.5f - CARR_CANTO), SY * (CARR_L * 0.5f - CARR_CANTO), 0.f);
		const FVector PA = C.Pos + FxA * Canto.X + FyA * Canto.Y;
		const FVector PN = Pe + FxN * Canto.X + FyN * Canto.Y;
		const float Passo = static_cast<float>(FVector::Dist2D(PA, PN));
		if (FMath::Abs(Alt[k] - C.Alturas[k]) > CARR_DEGRAU + CARR_RAMPA_MAX * Passo) return false;
	}
	C.Pos = Pe;
	C.Yaw = FMath::UnwindDegrees(YawUsado);
	AplicarPiso(C, Alt);
	AplicarPose(C);
	return bLivre;
}

void ACarrinhos::Pegar(int32 I, AJogadorFP* J)
{
	if (!Carros.IsValidIndex(I) || !J) return;
	FCarrinhoFlor& C = Carros[I];
	// O carrinho e igual nas duas pontas: quem empurra fica na ponta mais perto.
	FVector Dif = J->GetActorLocation() - C.Pos;
	Dif.Z = 0.f;
	FVector Frente = FRotator(0.f, C.Yaw, 0.f).Vector();
	if (FVector::DotProduct(Dif, Frente) > 0.f)
	{
		C.Yaw = FMath::UnwindDegrees(C.Yaw + 180.f);
		Frente = -Frente;
		Assentar(C);
	}
	DistMao = FMath::Clamp(static_cast<float>(-FVector::DotProduct(Dif, Frente)) - CARR_C * 0.5f, 30.f, 120.f);
	Engate = 0.f;
	Empurrado = I;
	bJaEmpurrou = true;
	J->GetCapsuleComponent()->IgnoreComponentWhenMoving(C.Caixa, true);
}

void ACarrinhos::Soltar()
{
	if (!Carros.IsValidIndex(Empurrado))
	{
		Empurrado = INDEX_NONE;
		return;
	}
	FCarrinhoFlor& C = Carros[Empurrado];
	if (AJogadorFP* J = M ? M->Jogador() : nullptr)
	{
		J->GetCapsuleComponent()->IgnoreComponentWhenMoving(C.Caixa, false);
		J->GetCharacterMovement()->MaxWalkSpeed = CARR_VEL_ANDAR;
	}
	Empurrado = INDEX_NONE;
	if (SomRodas) SomRodas->Stop();
	AtualizarPlaca(C);
}

void ACarrinhos::Empurrar(float Dt)
{
	AJogadorFP* J = M->Jogador();
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!J || !PC || !Carros.IsValidIndex(Empurrado))
	{
		Soltar();
		return;
	}
	FCarrinhoFlor& C = Carros[Empurrado];
	// Mais devagar empurrando (vale tambem com Shift); cheio pesa mais.
	const float Cheio = static_cast<float>(C.Itens.Num()) / CARR_CAP;
	J->GetCharacterMovement()->MaxWalkSpeed = FMath::Lerp(CARR_VEL_VAZIO, CARR_VEL_CHEIO, Cheio);
	if (bTela)
	{
		if (SomRodas) SomRodas->Stop();
		return;
	}
	const FVector P = J->GetActorLocation();
	const float Olhar = static_cast<float>(PC->GetControlRotation().Yaw);
	const float Vel = static_cast<float>(J->GetVelocity().Size2D());
	Engate += Dt;
	// 1) O carrinho vira para onde o jogador olha, com atraso: parado gira devagar (4 rodizios); andando, no maximo o
	// que o raio minimo deixa.
	const float MaxGiro = FMath::Max(CARR_GIRO_PARADO, FMath::RadiansToDegrees(Vel / CARR_RAIO_GIRO)) * Dt;
	const float Falta = FMath::FindDeltaAngleDegrees(C.Yaw, Olhar);
	const float YawNovo = C.Yaw + FMath::Clamp(Falta, -MaxGiro, MaxGiro);
	// 2) Centro na frente das maos, ao longo do proprio carrinho (no engate ele encosta suave).
	DistMao = FMath::FInterpTo(DistMao, CARR_MAO, Dt, 4.f);
	FVector Alvo = P + FRotator(0.f, YawNovo, 0.f).Vector() * (DistMao + CARR_C * 0.5f);
	if (Engate < CARR_ENGATE) Alvo = FMath::VInterpTo(C.Pos, Alvo, Dt, 10.f);
	const FVector Antes = C.Pos;
	const bool bLivre = Mover(C, Alvo, YawNovo);
	// 3) Travou (parede, degrau, outro carrinho): o jogador nao atravessa, volta para o puxador.
	const FVector FrenteC = FRotator(0.f, C.Yaw, 0.f).Vector();
	FVector Dif = P - (C.Pos - FrenteC * (DistMao + CARR_C * 0.5f));
	Dif.Z = 0.f;
	if (Dif.Size() > CARR_SOLTA_LONGE)
	{
		Soltar();
		return;
	}
	const float Entrou = static_cast<float>(FVector::DotProduct(Dif, FrenteC));
	if (!bLivre && Entrou > CARR_FOLGA && Engate >= CARR_ENGATE)
	{
		J->SetActorLocation(P - FrenteC * (Entrou - CARR_FOLGA), true);
		UCharacterMovementComponent* CM = J->GetCharacterMovement();
		const float VF = static_cast<float>(FVector::DotProduct(CM->Velocity, FrenteC));
		if (VF > 0.f) CM->Velocity -= FrenteC * VF;
	}
	AnimarRodas(C, Antes, Dt);
}

void ACarrinhos::AnimarRodas(FCarrinhoFlor& C, const FVector& Antes, float Dt)
{
	FVector D = C.Pos - Antes;
	D.Z = 0.f;
	const float Dist = static_cast<float>(D.Size());
	const FVector Local = FRotator(0.f, C.Yaw, 0.f).UnrotateVector(D);
	// O rodizio arrasta: o garfo vira (rapido, mas nao na hora) ate a roda ficar atras do eixo, no rumo do movimento;
	// quando o carrinho inverte, o garfo da meia volta como no rodizio de verdade.
	if (Dist > 0.05f)
	{
		const float Rumo = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Local.Y), static_cast<float>(Local.X)));
		for (int32 k = 0; k < 4; k++)
		{
			C.GiroGarfo[k] = FMath::UnwindDegrees(C.GiroGarfo[k] + FMath::FindDeltaAngleDegrees(C.GiroGarfo[k], Rumo) * FMath::Min(1.f, Dt * 10.f));
			if (C.Garfos.IsValidIndex(k) && C.Garfos[k]) C.Garfos[k]->SetRelativeRotation(FRotator(0.f, C.GiroGarfo[k], 0.f));
		}
		C.GiroRodas = FMath::UnwindDegrees(C.GiroRodas - FMath::RadiansToDegrees(Dist / CARR_RODA_R));
		for (USceneComponent* Roda : C.Rodas)
			if (Roda) Roda->SetRelativeRotation(FRotator(C.GiroRodas, 0.f, 0.f));
	}
	if (SomRodas)
	{
		const float Rapidez = Dt > 0.f ? Dist / Dt : 0.f;
		SomRodas->SetWorldLocation(C.Pos);
		SomRodas->SetVolumeMultiplier(FMath::Clamp(Rapidez / CARR_SOM_VEL, 0.f, 1.f) * CARR_SOM_VOLUME);
		if (Rapidez > 10.f && !SomRodas->IsPlaying()) SomRodas->Play();
		else if (Rapidez < 3.f && SomRodas->IsPlaying()) SomRodas->Stop();
	}
}

// ======================= tick =======================

void ACarrinhos::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M) return;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	// F: abre/fecha a tela do carrinho empurrado ou do que esta na mira (nada com outra tela aberta).
	if (PC && PC->WasInputKeyJustPressed(EKeys::F))
	{
		if (bTela) FecharTela();
		else if (!PC->bShowMouseCursor && !(M->Apresentacao && M->Apresentacao->Ativa()))
		{
			const int32 Alvo = Empurrado != INDEX_NONE ? Empurrado : (Agora() <= MiradoAte ? Mirado : INDEX_NONE);
			if (Carros.IsValidIndex(Alvo)) AbrirTela(Alvo);
		}
	}
	if (bTela)
	{
		AJogadorFP* J = M->Jogador();
		if (!Carros.IsValidIndex(TelaCarro) || !J || FVector::Dist2D(J->GetActorLocation(), Carros[TelaCarro].Pos) > CARR_ALCANCE_TELA) FecharTela();
		else if (Agora() >= ProximoRecalculo) Recalcular();
	}
	if (Empurrado != INDEX_NONE) Empurrar(Dt);
	// Os vasos crescem e bebem de hora em hora (AMundoFlor::SimularHora): refaz o desenho deles nos carrinhos.
	const int32 Hora = M->MinutoAbsoluto() / 60;
	if (Hora != HoraVista)
	{
		HoraVista = Hora;
		for (FCarrinhoFlor& C : Carros)
			if (C.Itens.Num() > 0) RefazerVasos(C);
	}
}

// ======================= vasos no carrinho =======================

int32 ACarrinhos::CarroDe(const UPrimitiveComponent* Alvo) const
{
	if (!Alvo) return INDEX_NONE;
	for (int32 i = 0; i < Carros.Num(); i++)
		if (Carros[i].Caixa == Alvo) return i;
	return INDEX_NONE;
}

int32 ACarrinhos::LugarLivre(const FCarrinhoFlor& C) const
{
	// De baixo para cima (o peso fica embaixo).
	for (int32 L = 0; L < CARR_CAP; L++)
	{
		bool bOcupado = false;
		for (const FCarrVaso& It : C.Itens)
			if (It.Lugar == L)
			{
				bOcupado = true;
				break;
			}
		if (!bOcupado) return L;
	}
	return INDEX_NONE;
}

FTransform ACarrinhos::TransformDoLugar(const FCarrinhoFlor& C, int32 Lugar, int32 VasoId, UStaticMesh* Malha) const
{
	const int32 Nivel = FMath::Clamp(Lugar / CARR_POR_PRAT, 0, CARR_N_NIVEIS - 1);
	const int32 K = Lugar % CARR_POR_PRAT;
	const FVector Pos((K % 3 - 1) * CARR_PASSO_X, (K < 3 ? -0.5f : 0.5f) * CARR_PASSO_Y, CARR_NIVEIS[Nivel]);
	// Mesma malha e mesmo tamanho de estagio da bancada; so encolhe se nao couber na casa (as folhagens grandes).
	float Escala = 1.f;
	if (M && M->Vasos.IsValidIndex(VasoId)) Escala = M->EscalaEstagio(M->Vasos[VasoId]);
	if (Malha)
	{
		const FBoxSphereBounds B = Malha->GetBounds();
		const float Alt = FMath::Max(1.f, static_cast<float>(B.Origin.Z + B.BoxExtent.Z)) * Escala;
		const float Larg = FMath::Max(1.f, 2.f * static_cast<float>(FMath::Max(B.BoxExtent.X, B.BoxExtent.Y))) * Escala;
		const float AltMax = Nivel == CARR_N_NIVEIS - 1 ? CARR_VASO_ALT_TOPO : CARR_VASO_ALT;
		Escala *= FMath::Clamp(FMath::Min(AltMax / Alt, CARR_VASO_LARG / Larg), 0.25f, 1.f);
	}
	return FTransform(FRotator(0.f, static_cast<float>((VasoId * 53 + Lugar * 17) % 360), 0.f), Pos, FVector(Escala));
}

UInstancedStaticMeshComponent* ACarrinhos::GrupoVaso(FCarrinhoFlor& C, UStaticMesh* Malha)
{
	if (!Malha || !C.Corpo) return nullptr;
	if (UInstancedStaticMeshComponent** Achado = C.Grupos.Find(Malha)) return *Achado;
	// Material da propria malha (o mesmo da bancada): dado 0 = murcha, 1 = molhado.
	UInstancedStaticMeshComponent* G = NovoGrupo(C.Corpo, Malha, nullptr);
	G->SetNumCustomDataFloats(2);
	C.Grupos.Add(Malha, G);
	return G;
}

void ACarrinhos::RefazerVasos(FCarrinhoFlor& C)
{
	for (auto& Par : C.Grupos)
		if (Par.Value) Par.Value->ClearInstances();
	for (int32 i = C.Itens.Num() - 1; i >= 0; i--)
	{
		const int32 Id = C.Itens[i].Id;
		if (!M->Vasos.IsValidIndex(Id) || M->Vasos[Id].Onde != EOndeVaso::Carrinho)
		{
			C.Itens.RemoveAt(i);
			continue;
		}
		const FVaso& V = M->Vasos[Id];
		UStaticMesh* Malha = V.Grupo ? V.Grupo->GetStaticMesh() : nullptr;
		UInstancedStaticMeshComponent* G = GrupoVaso(C, Malha);
		if (!G) continue;
		const int32 Inst = G->AddInstance(TransformDoLugar(C, C.Itens[i].Lugar, Id, Malha));
		G->SetCustomDataValue(Inst, 0, M->Murcha(V), false);
		G->SetCustomDataValue(Inst, 1, V.Molhado, false);
	}
	for (auto& Par : C.Grupos)
		if (Par.Value) Par.Value->MarkRenderStateDirty();
	AtualizarPlaca(C);
}

void ACarrinhos::AtualizarPlaca(FCarrinhoFlor& C)
{
	const FString Texto = FString::Printf(TEXT("%d/%d"), C.Itens.Num(), CARR_CAP);
	if (Texto == C.TextoPlaca) return;
	C.TextoPlaca = Texto;
	for (UTextRenderComponent* Placa : C.Placas)
		if (Placa) Placa->SetText(FText::FromString(Texto));
}

bool ACarrinhos::PorNoCarrinho(int32 I, int32 VasoId)
{
	if (!Carros.IsValidIndex(I) || !M->Vasos.IsValidIndex(VasoId)) return false;
	FCarrinhoFlor& C = Carros[I];
	const int32 Lugar = LugarLivre(C);
	if (Lugar == INDEX_NONE) return false;
	FVaso& V = M->Vasos[VasoId];
	if (M->Slots.IsValidIndex(V.Slot) && M->Slots[V.Slot].Vaso == VasoId) M->Slots[V.Slot].Vaso = INDEX_NONE;
	if (M->VasoNaMao == VasoId) M->VasoNaMao = INDEX_NONE;
	V.Slot = INDEX_NONE;
	V.Onde = EOndeVaso::Carrinho;
	M->MostrarVaso(VasoId);   // sem lugar: a instancia da bancada some (o carrinho desenha o vaso)
	FCarrVaso Item;
	Item.Id = VasoId;
	Item.Lugar = Lugar;
	C.Itens.Add(Item);
	return true;
}

bool ACarrinhos::TirarDoCarrinho(int32 I, int32 VasoId)
{
	if (!Carros.IsValidIndex(I)) return false;
	FCarrinhoFlor& C = Carros[I];
	for (int32 k = 0; k < C.Itens.Num(); k++)
		if (C.Itens[k].Id == VasoId)
		{
			C.Itens.RemoveAt(k);
			return true;
		}
	return false;
}

void ACarrinhos::AoLiberarVaso(int32 VasoId)
{
	for (int32 i = 0; i < Carros.Num(); i++)
		if (TirarDoCarrinho(i, VasoId))
		{
			RefazerVasos(Carros[i]);
			return;
		}
}

bool ACarrinhos::NaDoca(const FCarrinhoFlor& C) const
{
	// Unreal X = z * 100, Y = x * 100, Z = y * 100 (AMundoFlor::U).
	const float X = static_cast<float>(C.Pos.Y) / 100.f, Z = static_cast<float>(C.Pos.X) / 100.f, Y = static_cast<float>(C.Pos.Z) / 100.f;
	return X >= CarrinhoPlanta::AtacadoX0 && X <= CarrinhoPlanta::AtacadoX1 && Z >= CarrinhoPlanta::AtacadoZ0 && Z <= CarrinhoPlanta::AtacadoZ1
		&& Y >= CarrinhoPlanta::AtacadoYMin;
}

bool ACarrinhos::NaLoja(const FCarrinhoFlor& C) const
{
	const float X = static_cast<float>(C.Pos.Y) / 100.f, Z = static_cast<float>(C.Pos.X) / 100.f;
	return X >= CARR_LOJA_X0 && X <= CARR_LOJA_X1 && Z >= CARR_LOJA_Z0 && Z <= CARR_LOJA_Z1;
}

void ACarrinhos::ProntasPerto(const FCarrinhoFlor& C, TArray<int32>& Ids) const
{
	Ids.Reset();
	TArray<FCarrCand> Cand;
	for (const FModulo& Mod : M->Modulos)
	{
		if (Mod.bVitrine || CARR_DistModulo(C.Pos, Mod) > CARR_ALCANCE_BANCADA) continue;
		for (const int32 s : Mod.Slots)
		{
			const int32 Id = M->Slots.IsValidIndex(s) ? M->Slots[s].Vaso : INDEX_NONE;
			if (!M->Vasos.IsValidIndex(Id)) continue;
			const FVaso& V = M->Vasos[Id];
			if (V.Onde != EOndeVaso::Bancada || V.bMorta || V.bReservado || !M->Vendavel(V)) continue;
			Cand.Add({ Id, CARR_Ordem(M->Estagio(V)), static_cast<float>(FVector::Dist2D(M->Slots[s].Pos, C.Pos)) });
		}
	}
	Cand.Sort([](const FCarrCand& A, const FCarrCand& B) { return A.Ordem != B.Ordem ? A.Ordem < B.Ordem : A.Dist < B.Dist; });
	for (const FCarrCand& Cd : Cand) Ids.Add(Cd.Id);
}

void ACarrinhos::LugaresLivresPerto(const FCarrinhoFlor& C, bool bVitrine, TArray<int32>& SlotsLivres) const
{
	SlotsLivres.Reset();
	const bool bLoja = NaLoja(C);
	TArray<TPair<float, int32>> Cand;
	for (const FModulo& Mod : M->Modulos)
	{
		if (Mod.bVitrine != bVitrine) continue;
		const bool bPerto = bVitrine ? (bLoja || FVector::Dist2D(Mod.Centro, C.Pos) <= CARR_ALCANCE_VITRINE) : CARR_DistModulo(C.Pos, Mod) <= CARR_ALCANCE_BANCADA;
		if (!bPerto) continue;
		for (const int32 s : Mod.Slots)
			if (M->Slots.IsValidIndex(s) && M->Slots[s].Vaso == INDEX_NONE)
				Cand.Add(TPair<float, int32>(static_cast<float>(FVector::Dist2D(M->Slots[s].Pos, C.Pos)), s));
	}
	Cand.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
	for (const TPair<float, int32>& Par : Cand) SlotsLivres.Add(Par.Value);
}

void ACarrinhos::PorDaMao(int32 I)
{
	const int32 Id = M->VasoNaMao;
	if (!Carros.IsValidIndex(I) || !M->Vasos.IsValidIndex(Id)) return;
	if (LugarLivre(Carros[I]) == INDEX_NONE)
	{
		Avisar(EFlorIcone::Alerta, TEXT("Carrinho cheio"));
		return;
	}
	PorNoCarrinho(I, Id);
	M->AtualizarJogadorMao(M->Jogador());
	RefazerVasos(Carros[I]);
}

bool ACarrinhos::UmNaMao(int32 I, int32 Esp)
{
	if (!Carros.IsValidIndex(I) || M->Vasos.IsValidIndex(M->VasoNaMao)) return false;
	FCarrinhoFlor& C = Carros[I];
	// O melhor da especie (vivo e vendavel antes).
	int32 Melhor = INDEX_NONE, MelhorOrdem = 99;
	for (const FCarrVaso& It : C.Itens)
	{
		if (!M->Vasos.IsValidIndex(It.Id) || M->Vasos[It.Id].Esp != Esp) continue;
		const FVaso& V = M->Vasos[It.Id];
		const int32 Ordem = V.bMorta ? 9 : (M->Vendavel(V) ? CARR_Ordem(M->Estagio(V)) : 5);
		if (Ordem < MelhorOrdem)
		{
			MelhorOrdem = Ordem;
			Melhor = It.Id;
		}
	}
	if (Melhor == INDEX_NONE || !TirarDoCarrinho(I, Melhor)) return false;
	FVaso& V = M->Vasos[Melhor];
	V.Onde = EOndeVaso::Jogador;
	V.Slot = INDEX_NONE;
	M->VasoNaMao = Melhor;
	M->MostrarVaso(Melhor);
	M->AtualizarJogadorMao(M->Jogador());
	RefazerVasos(C);
	return true;
}

int32 ACarrinhos::Carregar(int32 I)
{
	if (!Carros.IsValidIndex(I)) return 0;
	TArray<int32> Prontas;
	ProntasPerto(Carros[I], Prontas);
	int32 N = 0;
	for (const FCarrLinha& L : Linhas)
	{
		int32 Falta = L.Quer;
		for (const int32 Id : Prontas)
		{
			if (Falta <= 0) break;
			if (M->Vasos[Id].Esp != L.Esp || M->Vasos[Id].Onde != EOndeVaso::Bancada) continue;
			if (!PorNoCarrinho(I, Id)) break;
			Falta--;
			N++;
		}
	}
	RefazerVasos(Carros[I]);
	return N;
}

int32 ACarrinhos::Descarregar(int32 I, bool bVitrine)
{
	if (!Carros.IsValidIndex(I)) return 0;
	FCarrinhoFlor& C = Carros[I];
	TArray<int32> Livres;
	LugaresLivresPerto(C, bVitrine, Livres);
	// Vitrine: so o que esta bom de vender (florida, botao e folhagem pronta antes das passadas). Bancada: tudo que
	// esta vivo (voltar com o que sobrou).
	TArray<TPair<int32, int32>> Ordem;
	for (const FCarrVaso& It : C.Itens)
	{
		if (!M->Vasos.IsValidIndex(It.Id)) continue;
		const FVaso& V = M->Vasos[It.Id];
		if (V.bMorta || (bVitrine && !M->Vendavel(V))) continue;
		Ordem.Add(TPair<int32, int32>(M->Vendavel(V) ? CARR_Ordem(M->Estagio(V)) : 4, It.Id));
	}
	Ordem.Sort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Key < B.Key; });
	int32 N = 0;
	for (int32 k = 0; k < Ordem.Num() && k < Livres.Num(); k++)
	{
		const int32 Id = Ordem[k].Value, S = Livres[k];
		if (!TirarDoCarrinho(I, Id)) continue;
		FVaso& V = M->Vasos[Id];
		V.Slot = S;
		V.Onde = bVitrine ? EOndeVaso::Vitrine : EOndeVaso::Bancada;
		M->Slots[S].Vaso = Id;
		M->MostrarVaso(Id);
		N++;
	}
	RefazerVasos(C);
	return N;
}

int32 ACarrinhos::RegarCarro(int32 I)
{
	if (!Carros.IsValidIndex(I)) return 0;
	FCarrinhoFlor& C = Carros[I];
	int32 N = 0;
	for (const FCarrVaso& It : C.Itens)
	{
		if (!M->Vasos.IsValidIndex(It.Id) || M->Vasos[It.Id].bMorta) continue;
		if (M->Gestao) M->Gestao->AoRegarVaso(It.Id);   // antes de mudar a agua (conta o que escorre)
		FVaso& V = M->Vasos[It.Id];
		V.Agua = FMath::Min(1.f, V.Agua + CARR_REGA);
		V.Molhado = 1.f;
		M->LitrosHoje += CARR_REGA_LITROS;
		N++;
	}
	if (N == 0) return 0;
	M->RegasDoJogador++;   // passo "regar" do tutorial
	if (M->Agua) M->Agua->Regar(C.Pos + FVector(0.f, 0.f, CARR_NIVEIS[CARR_N_NIVEIS - 1]), FVector(CARR_C * 0.5f, CARR_L * 0.5f, CARR_NIVEIS[CARR_N_NIVEIS - 1] * 0.5f));
	RefazerVasos(C);
	return N;
}

int32 ACarrinhos::JogarForaMortas(int32 I)
{
	if (!Carros.IsValidIndex(I)) return 0;
	FCarrinhoFlor& C = Carros[I];
	TArray<int32> Mortas;
	for (const FCarrVaso& It : C.Itens)
		if (M->Vasos.IsValidIndex(It.Id) && M->Vasos[It.Id].bMorta) Mortas.Add(It.Id);
	for (const int32 Id : Mortas)
	{
		FVaso& V = M->Vasos[Id];
		if (M->Lixeira)
		{
			// A lixeira faz o vaso voar de onde ele esta: poe a instancia da bancada no lugar dele no carrinho antes.
			for (const FCarrVaso& It : C.Itens)
				if (It.Id == Id && V.Grupo && V.Inst != INDEX_NONE)
				{
					UStaticMesh* Malha = V.Grupo->GetStaticMesh();
					V.Grupo->UpdateInstanceTransform(V.Inst, TransformDoLugar(C, It.Lugar, Id, Malha) * C.Corpo->GetComponentTransform(), true, true, true);
					break;
				}
			M->Lixeira->Descartar(Id, TEXT("F"));   // morta: vai direto (LiberarVaso chama AoLiberarVaso)
		}
		else
		{
			if (M->Gestao) M->Gestao->AoDescartarVaso(Id);
			M->LiberarVaso(Id);
		}
	}
	RefazerVasos(C);
	return Mortas.Num();
}

// ======================= atacado e save =======================

void ACarrinhos::VasosParaAtacado(TArray<int32>& Saida, int32 Max) const
{
	for (int32 i = 0; i < Carros.Num() && Saida.Num() < Max; i++)
	{
		if (i == Empurrado || !NaDoca(Carros[i])) continue;
		for (const FCarrVaso& It : Carros[i].Itens)
		{
			if (Saida.Num() >= Max) break;
			if (!M->Vasos.IsValidIndex(It.Id)) continue;
			const FVaso& V = M->Vasos[It.Id];
			if (!V.bMorta && !V.bReservado && M->Vendavel(V)) Saida.Add(It.Id);
		}
	}
}

int32 ACarrinhos::ProntosParaAtacado() const
{
	TArray<int32> Ids;
	VasosParaAtacado(Ids, MAX_int32);
	return Ids.Num();
}

void ACarrinhos::SalvarEm(UFlorSave& S) const
{
	S.Carrinhos.Reset();
	for (const FCarrinhoFlor& C : Carros)
	{
		FCarrinhoSalvo CS;
		CS.Pos = C.Pos;
		CS.Yaw = C.Yaw;
		for (const FCarrVaso& It : C.Itens)
		{
			if (!M->Vasos.IsValidIndex(It.Id)) continue;
			const FVaso& V = M->Vasos[It.Id];
			FVasoSalvo VS;
			VS.Slot = INDEX_NONE;
			VS.Esp = V.Esp;
			VS.Progresso = V.Progresso;
			VS.Agua = V.Agua;
			VS.Saude = V.Saude;
			VS.QualSoma = V.QualSoma;
			VS.QualN = V.QualN;
			VS.HorasFlorida = V.HorasFlorida;
			VS.bMorta = V.bMorta;
			CS.Vasos.Add(VS);
			CS.Lugares.Add(It.Lugar);
		}
		S.Carrinhos.Add(CS);
	}
}

void ACarrinhos::CarregarDe(const UFlorSave& S)
{
	Soltar();
	for (int32 i = 0; i < S.Carrinhos.Num() && i < Carros.Num(); i++)
	{
		const FCarrinhoSalvo& CS = S.Carrinhos[i];
		FCarrinhoFlor& C = Carros[i];
		if (!CS.Pos.IsNearlyZero())
		{
			C.Pos = CS.Pos;
			C.Yaw = CS.Yaw;
			Assentar(C);
		}
		for (int32 k = 0; k < CS.Vasos.Num(); k++)
		{
			const FVasoSalvo& VS = CS.Vasos[k];
			int32 Lugar = CS.Lugares.IsValidIndex(k) ? CS.Lugares[k] : INDEX_NONE;
			bool bOcupado = Lugar < 0 || Lugar >= CARR_CAP;
			for (const FCarrVaso& It : C.Itens)
				if (It.Lugar == Lugar) bOcupado = true;
			if (bOcupado) Lugar = LugarLivre(C);
			if (Lugar == INDEX_NONE) break;
			// Vaso novo sem lugar (a instancia nasce escondida) com o estado salvo.
			const int32 Id = M->NovoVaso(VS.Esp, INDEX_NONE, VS.Progresso);
			FVaso& V = M->Vasos[Id];
			V.Agua = VS.Agua;
			V.Saude = VS.Saude;
			V.QualSoma = VS.QualSoma;
			V.QualN = VS.QualN;
			V.HorasFlorida = VS.HorasFlorida;
			V.bMorta = VS.bMorta;
			V.Onde = EOndeVaso::Carrinho;
			V.Slot = INDEX_NONE;
			M->AtualizarVisual(Id);
			FCarrVaso Item;
			Item.Id = Id;
			Item.Lugar = Lugar;
			C.Itens.Add(Item);
		}
		RefazerVasos(C);
	}
}

// ======================= ganchos do AMundoFlor =======================

FString ACarrinhos::Cartao(int32 I, bool bEmpurrando) const
{
	const FCarrinhoFlor& C = Carros[I];
	// Contagens perto (bancada e vitrine) com cache: o cartao e pedido todo quadro.
	const float T = Agora();
	if (CacheCarro != I || T > CacheAte)
	{
		TArray<int32> Ids;
		ProntasPerto(C, Ids);
		CacheProntas = Ids.Num();
		LugaresLivresPerto(C, true, Ids);
		CacheVitrine = Ids.Num();
		CacheCarro = I;
		CacheAte = T + CARR_CACHE_S;
	}
	int32 Vendaveis = 0, Sede = 0, Mortas = 0;
	for (const FCarrVaso& It : C.Itens)
	{
		if (!M->Vasos.IsValidIndex(It.Id)) continue;
		const FVaso& V = M->Vasos[It.Id];
		if (V.bMorta) Mortas++;
		else
		{
			if (M->Vendavel(V)) Vendaveis++;
			if (V.Agua < CARR_Esp(V.Esp).AguaMin) Sede++;
		}
	}
	const bool bMao = M->Vasos.IsValidIndex(M->VasoNaMao);
	const bool bCheio = C.Itens.Num() >= CARR_CAP;
	const bool bDoca = NaDoca(C);
	FFlorCartao K;
	K.Titulo(EFlorIcone::Carrinho, TEXT("Carrinho de flores"));
	if (bMao && !bEmpurrando) K.Passo(bCheio ? EFlorSemaforo::Atencao : EFlorSemaforo::Bom, bCheio ? TEXT("Carrinho cheio") : TEXT("Ponha o vaso no carrinho"), EFlorIcone::Mao);
	else if (CacheProntas > 0 && !bCheio) K.Passo(EFlorSemaforo::Bom, FString::Printf(TEXT("%d prontas aqui: carregue"), CacheProntas), EFlorIcone::Vaso);
	else if (CacheVitrine > 0 && Vendaveis > 0) K.Passo(EFlorSemaforo::Bom, TEXT("Vitrine com espaco: descarregue"), EFlorIcone::Vaso);
	else if (bDoca && Vendaveis > 0) K.Passo(EFlorSemaforo::Bom, TEXT("O caminhao do atacado leva"), EFlorIcone::Caminhao);
	else if (Sede > 0) K.Passo(EFlorSemaforo::Urgente, TEXT("Com sede: regue"), EFlorIcone::Gota);
	else if (C.Itens.Num() == 0) K.Passo(EFlorSemaforo::Atencao, TEXT("Leve a uma bancada com prontas"), EFlorIcone::Estufa);
	else K.Passo(EFlorSemaforo::Bom, TEXT("Leve a loja ou deixe na doca"), EFlorIcone::Caminhao);
	K.Valor(EFlorIcone::Vaso, FString::Printf(TEXT("%d/%d"), C.Itens.Num(), CARR_CAP), bCheio ? FlorUI::Amarelo : FlorUI::Branco);
	if (Sede > 0) K.Valor(EFlorIcone::Gota, FString::FromInt(Sede), FlorUI::Laranja);
	if (Mortas > 0) K.Valor(EFlorIcone::Lixeira, FString::FromInt(Mortas), FlorUI::Coral);
	if (bDoca) K.Selo(TEXT("ATACADO"), FlorUI::Laranja, EFlorIcone::Caminhao);
	if (bEmpurrando) K.Tecla(TEXT("E"), TEXT("Soltar"));
	else K.Tecla(TEXT("E"), bMao ? TEXT("Por") : TEXT("Empurrar"));
	K.Tecla(TEXT("F"), CacheProntas > 0 && !bCheio ? TEXT("Carregar") : (CacheVitrine > 0 && Vendaveis > 0 ? TEXT("Descarregar") : TEXT("Abrir")));
	if (Sede > 0) K.Tecla(TEXT("R"), TEXT("Regar"));
	return K.ToString();
}

FString ACarrinhos::DicaInterativa(const UPrimitiveComponent* Alvo) const
{
	if (!M || bTela) return FString();
	if (Carros.IsValidIndex(Empurrado)) return Cartao(Empurrado, true);
	const int32 I = CarroDe(Alvo);
	if (I == INDEX_NONE) return FString();
	Mirado = I;
	MiradoAte = Agora() + CARR_MIRA_S;
	return Cartao(I, false);
}

bool ACarrinhos::UsarInterativo(AJogadorFP* J, const UPrimitiveComponent* Alvo)
{
	if (!M) return false;
	if (bTela)
	{
		FecharTela();
		return true;
	}
	if (Empurrado != INDEX_NONE)
	{
		Soltar();
		return true;
	}
	const int32 I = CarroDe(Alvo);
	if (I == INDEX_NONE) return false;
	if (M->Vasos.IsValidIndex(M->VasoNaMao))
	{
		PorDaMao(I);
		return true;
	}
	Pegar(I, J);
	return true;
}

bool ACarrinhos::Regar(const UPrimitiveComponent* Alvo)
{
	if (!M || bTela) return false;
	// So com o carrinho na mira (empurrando, a mira costuma cair nele; olhando para a bancada, o R rega a bancada).
	const int32 I = CarroDe(Alvo);
	if (!Carros.IsValidIndex(I)) return false;
	const int32 N = RegarCarro(I);
	Avisar(EFlorIcone::Regador, N > 0 ? FString::Printf(TEXT("Carrinho: %d vasos regados"), N) : FString(TEXT("Carrinho vazio")));
	return true;
}

void ACarrinhos::Avisar(EFlorIcone Icone, const FString& Texto)
{
	if (M) M->Avisar(FlorUI::Aviso(Icone, Texto));
	Mensagem = Texto;
	MensagemAte = Agora() + CARR_MSG_S;
}

// ======================= tela =======================

void ACarrinhos::AbrirTela(int32 I)
{
	if (bTela || !Carros.IsValidIndex(I)) return;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC) return;
	bTela = true;
	bMouseAntes = true;   // o clique que ja estiver apertado nao conta
	TelaCarro = I;
	Mensagem.Reset();
	Recalcular();
	// Escolha inicial: o que cabe, repartido entre as especies (uma de cada por vez).
	int32 Cabe = CARR_CAP - Carros[I].Itens.Num();
	bool bAndou = true;
	while (Cabe > 0 && bAndou)
	{
		bAndou = false;
		for (FCarrLinha& L : Linhas)
			if (Cabe > 0 && L.Quer < L.Tem)
			{
				L.Quer++;
				Cabe--;
				bAndou = true;
			}
	}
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

void ACarrinhos::FecharTela()
{
	if (!bTela) return;
	bTela = false;
	TelaCarro = INDEX_NONE;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetIgnoreLookInput(false);
		PC->SetIgnoreMoveInput(false);
	}
}

void ACarrinhos::Recalcular()
{
	ProximoRecalculo = Agora() + CARR_RECALCULO_S;
	if (!Carros.IsValidIndex(TelaCarro)) return;
	const FCarrinhoFlor& C = Carros[TelaCarro];
	TArray<int32> Ids;
	ProntasPerto(C, Ids);
	// Linhas por especie (mantem o que o jogador ja escolheu, limitado ao que tem).
	TArray<FCarrLinha> Novas;
	for (const int32 Id : Ids)
	{
		const int32 Esp = M->Vasos[Id].Esp;
		FCarrLinha* L = Novas.FindByPredicate([Esp](const FCarrLinha& X) { return X.Esp == Esp; });
		if (!L)
		{
			FCarrLinha Nova;
			Nova.Esp = Esp;
			for (const FCarrLinha& Velha : Linhas)
				if (Velha.Esp == Esp) Nova.Quer = Velha.Quer;
			L = &Novas[Novas.Add(Nova)];
		}
		L->Tem++;
	}
	for (FCarrLinha& L : Novas) L.Quer = FMath::Clamp(L.Quer, 0, L.Tem);
	Novas.Sort([](const FCarrLinha& A, const FCarrLinha& B) { return A.Tem > B.Tem; });
	Linhas = Novas;
	LugaresLivresPerto(C, true, Ids);
	VitrineLivres = Ids.Num();
	LugaresLivresPerto(C, false, Ids);
	BancadaLivres = Ids.Num();
}

void ACarrinhos::DesenharTela(AHUD* Hud, UCanvas* Canvas)
{
	if (!Hud || !Canvas || !M || !Carros.IsValidIndex(TelaCarro)) return;
	APlayerController* PC = Hud->GetOwningPlayerController();
	if (PC && (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::Tab)))
	{
		FecharTela();
		return;
	}
	float MX = -1.f, MY = -1.f;
	if (PC) PC->GetMousePosition(MX, MY);
	const bool bBotao = PC && PC->IsInputKeyDown(EKeys::LeftMouseButton);
	const bool bClique = bBotao && !bMouseAntes;
	bMouseAntes = bBotao;

	const int32 I = TelaCarro;
	const FCarrinhoFlor& C = Carros[I];
	const float S = FlorUI::Escala(Canvas);
	const float CW = Canvas->ClipX, CH = Canvas->ClipY;
	const float PW = FMath::Min(1240.f * S, CW - 40.f), PH = FMath::Min(800.f * S, CH - 40.f);
	const float X0 = (CW - PW) * 0.5f, Y0 = (CH - PH) * 0.5f;
	const float TT = FlorUI::TAM_TEXTO * S, TP = FlorUI::TAM_PEQUENO * S, TTit = FlorUI::TAM_TITULO * S;
	auto Botao = [Canvas, MX, MY, bClique, S](float BX, float BY, float BW, float BH, const FString& BT, const FLinearColor& BCor, bool bAtivo, EFlorIcone BI)
	{
		return CARR_Botao(Canvas, BX, BY, BW, BH, BT, BCor, bAtivo, BI, MX, MY, bClique, S);
	};

	// Conteudo do carrinho por especie.
	TArray<FCarrNoCarro> NoCarro;
	int32 Vendaveis = 0, Sede = 0, Mortas = 0;
	float Valor = 0.f;
	for (const FCarrVaso& It : C.Itens)
	{
		if (!M->Vasos.IsValidIndex(It.Id)) continue;
		const FVaso& V = M->Vasos[It.Id];
		FCarrNoCarro* E = NoCarro.FindByPredicate([&V](const FCarrNoCarro& X) { return X.Esp == V.Esp; });
		if (!E) E = &NoCarro[NoCarro.Add({ V.Esp, 0, 0, 0 })];
		E->N++;
		if (V.bMorta)
		{
			E->Mortas++;
			Mortas++;
			continue;
		}
		if (V.Agua < CARR_Esp(V.Esp).AguaMin)
		{
			E->Sede++;
			Sede++;
		}
		if (M->Vendavel(V))
		{
			Vendaveis++;
			Valor += M->Preco(V) * 0.7f;   // o atacado paga 70% (AMundoFlor::CarregarAtacado)
		}
	}
	int32 Escolhidos = 0;
	for (const FCarrLinha& L : Linhas) Escolhidos += L.Quer;
	const int32 Cabe = CARR_CAP - C.Itens.Num();
	const bool bDoca = NaDoca(C);
	const bool bMaoLivre = !M->Vasos.IsValidIndex(M->VasoNaMao);

	// Fundo, folha creme e faixa verde com o titulo, o "12/24" e as 4 prateleiras.
	FlorUI::Retangulo(Canvas, 0.f, 0.f, CW, CH, FlorUI::ComAlfa(FlorUI::Tinta, 0.55f));
	FlorUI::Cartao(Canvas, X0, Y0, PW, PH, FlorUI::Creme, FlorUI::CremeEscuro, FlorUI::RAIO_CARTAO * S * 1.5f, true);
	const float HH = 78.f * S;
	FlorUI::RetanguloRedondo(Canvas, X0, Y0, PW, HH, FlorUI::RAIO_CARTAO * S * 1.5f, FlorUI::Verde);
	FlorUI::Retangulo(Canvas, X0, Y0 + HH * 0.5f, PW, HH * 0.5f, FlorUI::Verde);
	FlorUI::Icone(Canvas, EFlorIcone::Carrinho, X0 + 44.f * S, Y0 + HH * 0.5f, 46.f * S);
	FlorUI::Texto(Canvas, TEXT("Carrinho de flores"), X0 + 80.f * S, Y0 + (HH - TTit * 1.3f) * 0.5f, TTit * 1.3f, FlorUI::Creme);
	if (Botao(X0 + PW - 170.f * S, Y0 + 17.f * S, 150.f * S, 44.f * S, TEXT("Fechar"), FlorUI::Coral, true, EFlorIcone::Nenhum))
	{
		FecharTela();
		return;
	}
	const FString Cheio = FString::Printf(TEXT("%d/%d"), C.Itens.Num(), CARR_CAP);
	const float XCont = X0 + PW - 200.f * S;
	const float LCont = FlorUI::Largura(Canvas, Cheio, FlorUI::TAM_NUMERO * S);
	FlorUI::Texto(Canvas, Cheio, XCont - LCont, Y0 + (HH - FlorUI::TAM_NUMERO * S) * 0.5f - 6.f * S, FlorUI::TAM_NUMERO * S, FlorUI::Creme);
	for (int32 n = 0; n < CARR_N_NIVEIS; n++)
	{
		int32 NaPrat = 0;
		for (const FCarrVaso& It : C.Itens)
			if (It.Lugar / CARR_POR_PRAT == n) NaPrat++;
		const float BY = Y0 + HH - 14.f * S - n * 7.f * S;
		FlorUI::Barra(Canvas, XCont - LCont - 90.f * S, BY, 70.f * S, 5.f * S, static_cast<float>(NaPrat) / CARR_POR_PRAT, FlorUI::Amarelo, FlorUI::VerdeEscuro);
	}

	// Faixa "o que fazer agora".
	FString Faixa;
	EFlorSemaforo Cor = EFlorSemaforo::Bom;
	EFlorIcone IconeFaixa = EFlorIcone::Carrinho;
	if (Linhas.Num() > 0 && Cabe > 0) { Faixa = TEXT("Escolha quantas levar e aperte Carregar"); IconeFaixa = EFlorIcone::Vaso; }
	else if (VitrineLivres > 0 && Vendaveis > 0) { Faixa = TEXT("A vitrine tem espaco: ponha os vasos nela"); IconeFaixa = EFlorIcone::Vaso; }
	else if (bDoca && Vendaveis > 0) { Faixa = TEXT("Deixe aqui: o caminhao do atacado leva"); IconeFaixa = EFlorIcone::Caminhao; }
	else if (Sede > 0) { Faixa = TEXT("Tem vaso com sede: regue"); Cor = EFlorSemaforo::Urgente; IconeFaixa = EFlorIcone::Gota; }
	else if (C.Itens.Num() == 0) { Faixa = TEXT("Leve o carrinho ate uma bancada com vasos prontos"); Cor = EFlorSemaforo::Atencao; IconeFaixa = EFlorIcone::Estufa; }
	else { Faixa = TEXT("Leve para a loja (vitrine) ou deixe na plataforma da doca (atacado)"); IconeFaixa = EFlorIcone::Caminhao; }
	const float YF = Y0 + HH + 14.f * S, HF = 46.f * S;
	FlorUI::RetanguloRedondo(Canvas, X0 + 20.f * S, YF, PW - 40.f * S, HF, 12.f * S, FlorUI::CorSemaforo(Cor));
	FlorUI::Icone(Canvas, IconeFaixa, X0 + 48.f * S, YF + HF * 0.5f, 30.f * S);
	FlorUI::Texto(Canvas, Faixa, X0 + 74.f * S, YF + (HF - TT * 1.1f) * 0.5f, TT * 1.1f, FlorUI::Branco);

	// Duas colunas: Carregar (prontas perto) e No carrinho.
	const float YC = YF + HF + 18.f * S;
	const float ColW = (PW - 60.f * S) * 0.5f;
	const float XA = X0 + 20.f * S, XB = XA + ColW + 20.f * S;
	const float LinhaH = 52.f * S;
	FlorUI::Cartao(Canvas, XA, YC, ColW, PH - (YC - Y0) - 56.f * S, FlorUI::Branco, FlorUI::CremeEscuro, FlorUI::RAIO_CARTAO * S, false);
	FlorUI::Cartao(Canvas, XB, YC, ColW, PH - (YC - Y0) - 56.f * S, FlorUI::Branco, FlorUI::CremeEscuro, FlorUI::RAIO_CARTAO * S, false);
	FlorUI::Icone(Canvas, EFlorIcone::Estufa, XA + 26.f * S, YC + 26.f * S, 30.f * S);
	FlorUI::Texto(Canvas, TEXT("Prontas aqui perto"), XA + 48.f * S, YC + 12.f * S, TTit, FlorUI::Tinta);
	FlorUI::Icone(Canvas, EFlorIcone::Carrinho, XB + 26.f * S, YC + 26.f * S, 30.f * S);
	FlorUI::Texto(Canvas, TEXT("No carrinho"), XB + 48.f * S, YC + 12.f * S, TTit, FlorUI::Tinta);
	const float YL0 = YC + 56.f * S;

	// ---- coluna Carregar ----
	if (Linhas.Num() == 0)
	{
		FlorUI::Texto(Canvas, TEXT("Nenhum vaso pronto perto."), XA + 24.f * S, YL0 + 10.f * S, TT, FlorUI::Cinza);
		FlorUI::Texto(Canvas, TEXT("Encoste o carrinho numa bancada da estufa."), XA + 24.f * S, YL0 + 40.f * S, TP, FlorUI::Cinza);
	}
	for (int32 k = 0; k < Linhas.Num() && k < CARR_LINHAS_MAX; k++)
	{
		FCarrLinha& L = Linhas[k];
		const float Y = YL0 + k * LinhaH;
		FlorUI::Icone(Canvas, CARR_IconeEspecie(L.Esp), XA + 30.f * S, Y + LinhaH * 0.5f, 34.f * S, CARR_CorEspecie(L.Esp));
		FlorUI::Texto(Canvas, FlorUI::Caber(Canvas, CARR_Esp(L.Esp).Nome, TT, ColW * 0.42f), XA + 56.f * S, Y + 6.f * S, TT, FlorUI::Tinta);
		FlorUI::Texto(Canvas, FString::Printf(TEXT("tem %d"), L.Tem), XA + 56.f * S, Y + 6.f * S + TT * 1.1f, TP, FlorUI::Cinza);
		const float BW = 44.f * S, BH = 40.f * S, BY = Y + (LinhaH - BH) * 0.5f;
		const float XMais = XA + ColW - 16.f * S - BW, XMenos = XMais - BW - 64.f * S;
		if (Botao(XMenos, BY, BW, BH, TEXT("-"), FlorUI::Coral, L.Quer > 0, EFlorIcone::Nenhum)) L.Quer--;
		const FString Num = FString::FromInt(L.Quer);
		FlorUI::Texto(Canvas, Num, XMenos + BW + 32.f * S - FlorUI::Largura(Canvas, Num, TTit) * 0.5f, BY + (BH - TTit) * 0.5f, TTit, L.Quer > 0 ? FlorUI::Tinta : FlorUI::Cinza);
		if (Botao(XMais, BY, BW, BH, TEXT("+"), FlorUI::Verde, L.Quer < L.Tem && Escolhidos < Cabe, EFlorIcone::Nenhum))
		{
			L.Quer++;
			Escolhidos++;
		}
	}
	if (Linhas.Num() > CARR_LINHAS_MAX)
		FlorUI::Texto(Canvas, FString::Printf(TEXT("+ %d especies (carregue e abra de novo)"), Linhas.Num() - CARR_LINHAS_MAX), XA + 24.f * S, YL0 + CARR_LINHAS_MAX * LinhaH, TP, FlorUI::Cinza);
	const float YBot = Y0 + PH - 56.f * S - 66.f * S;
	if (Linhas.Num() > 0)
	{
		const bool bPode = Escolhidos > 0 && Cabe > 0;
		const FString TxtCarregar = Cabe > 0 ? FString::Printf(TEXT("Carregar %d"), FMath::Min(Escolhidos, Cabe)) : FString(TEXT("Carrinho cheio"));
		if (Botao(XA + 16.f * S, YBot, ColW * 0.56f, 52.f * S, TxtCarregar, FlorUI::Verde, bPode, EFlorIcone::Vaso))
		{
			const int32 N = Carregar(I);
			Avisar(EFlorIcone::Carrinho, FString::Printf(TEXT("%d vasos no carrinho"), N));
			for (FCarrLinha& L : Linhas) L.Quer = 0;
			Recalcular();
		}
		if (Botao(XA + ColW * 0.56f + 26.f * S, YBot, ColW * 0.2f, 52.f * S, TEXT("Tudo"), FlorUI::VerdeEscuro, Cabe > 0, EFlorIcone::Nenhum))
		{
			int32 Resta = Cabe;
			for (FCarrLinha& L : Linhas)
			{
				L.Quer = FMath::Min(L.Tem, Resta);
				Resta -= L.Quer;
			}
		}
		if (Botao(XA + ColW * 0.76f + 32.f * S, YBot, ColW * 0.24f - 48.f * S, 52.f * S, TEXT("Nada"), FlorUI::Cinza, Escolhidos > 0, EFlorIcone::Nenhum))
			for (FCarrLinha& L : Linhas) L.Quer = 0;
	}

	// ---- coluna No carrinho ----
	if (NoCarro.Num() == 0) FlorUI::Texto(Canvas, TEXT("Vazio."), XB + 24.f * S, YL0 + 10.f * S, TT, FlorUI::Cinza);
	for (int32 k = 0; k < NoCarro.Num() && k < CARR_LINHAS_MAX; k++)
	{
		const FCarrNoCarro& E = NoCarro[k];
		const float Y = YL0 + k * LinhaH;
		FlorUI::Icone(Canvas, CARR_IconeEspecie(E.Esp), XB + 30.f * S, Y + LinhaH * 0.5f, 34.f * S, CARR_CorEspecie(E.Esp));
		FlorUI::Texto(Canvas, FlorUI::Caber(Canvas, CARR_Esp(E.Esp).Nome, TT, ColW * 0.4f), XB + 56.f * S, Y + (LinhaH - TT) * 0.5f, TT, FlorUI::Tinta);
		float XS = XB + 56.f * S + ColW * 0.4f + 8.f * S;
		XS += FlorUI::Valor(Canvas, EFlorIcone::Vaso, FString::FromInt(E.N), XS, Y + (LinhaH - TT) * 0.5f, TT, FlorUI::Tinta) + 10.f * S;
		if (E.Sede > 0) XS += FlorUI::Valor(Canvas, EFlorIcone::Gota, FString::FromInt(E.Sede), XS, Y + (LinhaH - TT) * 0.5f, TT, FlorUI::Laranja) + 10.f * S;
		if (E.Mortas > 0) FlorUI::Valor(Canvas, EFlorIcone::Lixeira, FString::FromInt(E.Mortas), XS, Y + (LinhaH - TT) * 0.5f, TT, FlorUI::Coral);
		const float BW = 96.f * S, BH = 40.f * S;
		if (Botao(XB + ColW - 16.f * S - BW, Y + (LinhaH - BH) * 0.5f, BW, BH, TEXT("1 na mao"), FlorUI::VerdeEscuro, bMaoLivre, EFlorIcone::Mao) && UmNaMao(I, E.Esp))
		{
			FecharTela();
			return;
		}
	}
	if (NoCarro.Num() > CARR_LINHAS_MAX)
		FlorUI::Texto(Canvas, FString::Printf(TEXT("+ %d especies"), NoCarro.Num() - CARR_LINHAS_MAX), XB + 24.f * S, YL0 + CARR_LINHAS_MAX * LinhaH, TP, FlorUI::Cinza);
	// Botoes do carrinho: vitrine (principal na loja), bancada, regar, mortas; na doca, o selo do atacado.
	float XBot = XB + 16.f * S;
	const float BotH = 52.f * S, BotW = (ColW - 32.f * S - 30.f * S) / 4.f;
	if (Botao(XBot, YBot, BotW, BotH, FString::Printf(TEXT("Vitrine %d"), FMath::Min(VitrineLivres, Vendaveis)), FlorUI::Verde, VitrineLivres > 0 && Vendaveis > 0, EFlorIcone::Vaso))
	{
		const int32 N = Descarregar(I, true);
		Avisar(EFlorIcone::Vaso, FString::Printf(TEXT("%d vasos na vitrine"), N));
		Recalcular();
	}
	XBot += BotW + 10.f * S;
	if (Botao(XBot, YBot, BotW, BotH, FString::Printf(TEXT("Bancada %d"), FMath::Min(BancadaLivres, C.Itens.Num() - Mortas)), FlorUI::VerdeEscuro, BancadaLivres > 0 && C.Itens.Num() > Mortas, EFlorIcone::Estufa))
	{
		const int32 N = Descarregar(I, false);
		Avisar(EFlorIcone::Estufa, FString::Printf(TEXT("%d vasos na bancada"), N));
		Recalcular();
	}
	XBot += BotW + 10.f * S;
	if (Botao(XBot, YBot, BotW, BotH, TEXT("Regar"), FlorUI::Azul, C.Itens.Num() > Mortas, EFlorIcone::Gota))
	{
		const int32 N = RegarCarro(I);
		Avisar(EFlorIcone::Regador, FString::Printf(TEXT("Carrinho: %d vasos regados"), N));
	}
	XBot += BotW + 10.f * S;
	if (Botao(XBot, YBot, BotW, BotH, FString::Printf(TEXT("Lixo %d"), Mortas), FlorUI::Coral, Mortas > 0, EFlorIcone::Lixeira))
	{
		const int32 N = JogarForaMortas(I);
		Avisar(EFlorIcone::Lixeira, FString::Printf(TEXT("%d plantas mortas para a compostagem"), N));
		Recalcular();
	}
	if (bDoca && Vendaveis > 0)
	{
		const float YS = YBot - 40.f * S;
		const float LS = FlorUI::Selo(Canvas, TEXT("ATACADO"), XB + 16.f * S, YS, TP, FlorUI::Laranja, FlorUI::Branco, EFlorIcone::Caminhao);
		FlorUI::Texto(Canvas, FString::Printf(TEXT("o caminhao leva  ~%s"), *FlorUI::Reais(Valor)), XB + 26.f * S + LS, YS, TP, FlorUI::Tinta);
	}

	// Rodape: teclas e a ultima mensagem.
	const float YR = Y0 + PH - 40.f * S;
	float XR = X0 + 24.f * S;
	XR += FlorUI::Acao(Canvas, TEXT("F"), TEXT("Fechar"), XR, YR, TP, FlorUI::Tinta) + 18.f * S;
	XR += FlorUI::Acao(Canvas, TEXT("Esc"), TEXT("Fechar"), XR, YR, TP, FlorUI::Tinta) + 18.f * S;
	if (!Mensagem.IsEmpty() && Agora() < MensagemAte) FlorUI::Texto(Canvas, Mensagem, XR + 20.f * S, YR, TP, FlorUI::VerdeEscuro);
}

void ACarrinhos::DesenharHUD(AHUD* Hud, UCanvas* Canvas)
{
	// Dica para quem ainda nao usou o carrinho: com muitos vasos prontos, destaca o carrinho vazio mais perto.
	if (!Hud || !Canvas || !M || bJaEmpurrou || bTela || Empurrado != INDEX_NONE) return;
	const float T = Agora();
	AJogadorFP* J = M->Jogador();
	if (!J) return;
	if (T >= ProximaDica)
	{
		ProximaDica = T + 1.f;
		DicaCarro = INDEX_NONE;
		if (M->Status().ProntosEstufa >= CARR_DICA_PRONTAS && !M->Vasos.IsValidIndex(M->VasoNaMao))
		{
			float Melhor = CARR_DICA_RAIO;
			for (int32 i = 0; i < Carros.Num(); i++)
			{
				if (Carros[i].Itens.Num() > 0) continue;
				const float D = static_cast<float>(FVector::Dist(Carros[i].Pos, J->GetActorLocation()));
				if (D < Melhor)
				{
					Melhor = D;
					DicaCarro = i;
				}
			}
		}
	}
	if (!Carros.IsValidIndex(DicaCarro)) return;
	FlorUI::DestacarNoMundo(Canvas, Hud->GetOwningPlayerController(), Carros[DicaCarro].Pos + FVector(0.f, 0.f, CARR_ALTURA + 25.f),
		TEXT("Carrinho: leve varios vasos"), FlorUI::Verde, T);
}
