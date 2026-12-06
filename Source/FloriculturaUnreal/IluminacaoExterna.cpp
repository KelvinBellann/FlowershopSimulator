// Iluminacao externa (agente ILUMINACAO): postes de jardim, balizadores, refletores de parede, arandelas nas portas das
// estufas, luminarias de cultivo dentro delas e o poste da placa de cada lote a venda. Tudo acende sozinho a noite.
#include "IluminacaoExterna.h"
#include "MundoFlor.h"
#include "Estufas.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"
#include "UObject/UnrealType.h"

namespace
{
	// ======================= escala de luz (a mesma da Doca) =======================
	// O sol do jogo tem 10 lux e a exposicao automatica so anda 3 stops (AMundoFlor::CriarCeu). Como na Doca.cpp
	// (DOCA_LUX_JOGO), o fluxo real de cada luminaria entra multiplicado por IL_LUX_JOGO: as proporcoes entre as luzes
	// ficam as do mundo real e caminhos, rua e patio da doca ficam no mesmo nivel (2 a 4 lux de jogo embaixo da luz).
	constexpr float IL_LUX_JOGO = 0.05f;

	// ======================= poste de jardim (fuste grafite de 4,5 m, braco e cabeca LED achatada) =======================
	// Luminaria LED de 45 W (~6000 lm, 4000 K), lente de ~140 graus: ~3,4 lux de jogo embaixo, postes a 10-12 m
	// alternando os lados do caminho. Raio curto (11 m) e sem sombra (so os dois do patio perto da loja fazem sombra).
	constexpr float IL_POSTE_ALT = 4.5f;
	constexpr float IL_POSTE_LM_REAL = 6000.f;
	constexpr float IL_POSTE_CONE_INT = 40.f, IL_POSTE_CONE_EXT = 72.f;
	constexpr float IL_POSTE_RAIO = 1100.f;                  // cm
	constexpr float IL_SAPATA_ALT = 0.1f, IL_SAPATA_DIAM = 0.36f;
	constexpr float IL_EMENDA_Y = 1.1f;                      // troca de diametro do fuste (anel)
	constexpr float IL_FUSTE_R_BAIXO = 0.065f, IL_FUSTE_R_ALTO = 0.048f;
	constexpr float IL_BRACO = 0.85f, IL_BRACO_SOBE = 0.1f, IL_BRACO_R = 0.026f, IL_OMBRO_DY = 0.15f;
	constexpr float IL_CABECA_COMP = 0.55f, IL_CABECA_LARG = 0.24f, IL_CABECA_ALT = 0.075f, IL_CABECA_RECUO = 0.06f;
	constexpr float IL_LUZ_ABAIXO = 0.03f;                   // m: a luz fica logo abaixo da lente
	constexpr float IL_FONTE_RAIO = 8.f;                     // cm: tamanho da fonte (brilho especular)

	// ======================= balizador (0,8 m, anel difusor) =======================
	// LED de 7 W (~600 lm, 3000 K): marca a borda do caminho e ilumina o chao em volta (raio de 3,5 m, sem sombra).
	constexpr float IL_BALIZA_ALT = 0.8f, IL_BALIZA_R = 0.075f, IL_BALIZA_DIFUSOR = 0.1f;
	constexpr float IL_BALIZA_LM_REAL = 600.f, IL_BALIZA_RAIO = 350.f;

	// ======================= arandelas pescoco de ganso sobre a placa da porta das estufas =======================
	// Duas arandelas de 2000 lm (3000 K) em cima da placa "ESTUFA n"; uma luz so (no meio) ilumina placa, porta e calcada.
	constexpr float IL_GANSO_DX = 1.15f, IL_GANSO_Y = 4.05f, IL_GANSO_SAI = 0.62f, IL_GANSO_R = 0.015f;
	constexpr float IL_PORTA_LM_REAL = 4000.f;
	constexpr float IL_PORTA_CONE_INT = 45.f, IL_PORTA_CONE_EXT = 75.f, IL_PORTA_RAIO = 900.f;
	constexpr float IL_PORTA_INCLINACAO = 78.f;              // graus abaixo do horizontal (para fora da porta)

	// ======================= luminarias de cultivo (LED linear) dentro das estufas =======================
	// Uma fileira sobre cada linha de bancada, pendurada num cabo de aco logo abaixo dos tirantes: uma barra de 2,4 m
	// entre cada par de porticos (os pendurais da irrigacao descem nos porticos). Luz: uma retangular por vao de 8 m
	// (no lugar das fileiras), sem sombra, branco levemente rosado. IL_CULTIVO_LUX ja esta em lux de jogo (~120 reais).
	constexpr float IL_VAO = 8.f, IL_PORTICO = 3.f;
	constexpr float IL_PE_FIXAS = 6.f;                       // pe-direito das seis estufas fixas (Estufas.cpp EST_PE)
	constexpr float IL_PE_LOTES[] = { 5.f, 6.f, 7.f };       // estufas dos lotes com 1, 2 e 3 vaos (EST_TIPOS_LOTE)
	constexpr int32 IL_N_PE_LOTES = static_cast<int32>(UE_ARRAY_COUNT(IL_PE_LOTES));
	constexpr float IL_CULTIVO_DY = 1.1f;                    // barra 1,1 m abaixo da calha (4,9 m na estufa de 6 m)
	constexpr float IL_CABO_DY = 0.12f;                      // cabo de aco logo abaixo dos tirantes
	constexpr float IL_BARRA_COMP = 2.4f, IL_BARRA_LARG = 0.09f, IL_BARRA_ALT = 0.05f, IL_BARRA_PENDURAL = 1.f;
	constexpr float IL_CULTIVO_LUX = 6.f, IL_CULTIVO_UTIL = 0.7f, IL_CULTIVO_MARGEM = 0.5f;
	constexpr float IL_CULTIVO_FOLGA_RAIO = 200.f;           // cm alem do canto mais longe da fileira

	// ======================= refletores de parede (fundo da doca, sobre a rua de servico) =======================
	constexpr float IL_PAREDE_DOCA_Z = -28.f;                // face de fora da parede do fundo (Doca.cpp DOCA_FUNDO_Z - 0,2)
	constexpr float IL_REFLETOR_Y = 3.4f;
	constexpr float IL_REFLETOR_X[] = { 27.5f, 37.f };
	constexpr float IL_REFLETOR_LM_REAL = 3000.f;
	constexpr float IL_REFLETOR_CONE_INT = 50.f, IL_REFLETOR_CONE_EXT = 75.f, IL_REFLETOR_RAIO = 1000.f;
	constexpr float IL_REFLETOR_INCLINACAO = 55.f;

	// ======================= lotes (mesmas medidas de Estufas.cpp EST_LOTE_*) =======================
	constexpr int32 IL_LOTES_COLUNAS = 3, IL_LOTES_FILAS = 2, IL_N_LOTES = IL_LOTES_COLUNAS * IL_LOTES_FILAS;
	constexpr float IL_LOTE_X0 = -40.f, IL_LOTE_LARG = 28.f;
	constexpr float IL_LOTE_FRENTE_Z[] = { -125.f, -170.5f };
	static_assert(static_cast<int32>(UE_ARRAY_COUNT(IL_LOTE_FRENTE_Z)) == IL_LOTES_FILAS, "IL_LOTE_FRENTE_Z");
	constexpr float IL_LOTE_TOLERANCIA = 1.f;                // m: estufa com o centro e a frente do lote e do lote
	constexpr float IL_PLACA_DZ = 2.4f, IL_PLACA_Y = 1.6f;   // placa VENDE-SE (EST_PLACA_LOTE_DZ/_Y)
	// Poste com refletor ao lado da placa (a esquerda, fora das estacas), mirando a face da placa.
	constexpr float IL_PLACA_POSTE_DX = -1.8f, IL_PLACA_POSTE_DZ = 2.3f, IL_PLACA_POSTE_ALT = 2.9f;
	constexpr float IL_PLACA_CABECA_DX = 0.45f, IL_PLACA_CABECA_DZ = 0.85f;
	constexpr float IL_PLACA_LM_REAL = 1500.f, IL_PLACA_CONE_INT = 25.f, IL_PLACA_CONE_EXT = 45.f, IL_PLACA_RAIO = 600.f;
	// Balizadores nos dois lados do caminho de uma estufa construida num lote (o caminho vai ate a avenida).
	constexpr float IL_LOTE_BALIZA_DX = 1.45f, IL_LOTE_BALIZA_DZ = 3.f;
	// Postes das avenidas: do lado dos lotes (na faixa da frente, entre as estacas) e do outro lado.
	constexpr float IL_AV_SUL_DZ = 2.95f, IL_AV_NORTE_DZ = 7.45f;
	constexpr float IL_AV_SUL_X[] = { -33.55f, -14.7f, -5.55f, 9.55f, 22.45f, 41.3f };
	constexpr float IL_AV_NORTE_X[IL_LOTES_FILAS][5] = { { -38.5f, -24.f, 2.f, 16.f, 32.f }, { -38.5f, -24.f, 2.f, 13.f, 32.f } };   // a ligacao (x 16) chega no norte da 2a

	// ======================= postes fixos (metros; Dir = para onde o braco aponta) =======================
	struct FIlumPoste { float X, Z, DirX, DirZ; bool bSombra; };
	const FIlumPoste IL_POSTES[] = {
		// patio (porta de servico do deposito -> passeio): os dois perto da loja fazem sombra
		{ -1.6f, -9.3f, 1.f, 0.f, true }, { 5.8f, -15.f, -1.f, 0.f, true }, { -21.f, -8.5f, 1.f, 0.f, false },
		// passeio em frente as estufas (norte = lado do patio, sul = gramado; a Estufa 1 ocupa o sul de x -8 a 8)
		{ -36.5f, -20.45f, 0.f, -1.f, false }, { -26.1f, -24.55f, 0.f, 1.f, false }, { -20.f, -20.45f, 0.f, -1.f, false },
		{ -14.1f, -24.55f, 0.f, 1.f, false }, { -4.5f, -20.45f, 0.f, -1.f, false }, { 3.f, -20.45f, 0.f, -1.f, false },   // a cacamba de lixo fica em (6,5; -20)
		{ 13.4f, -20.5f, 0.f, -1.f, false },   // ponta leste do patio, antes da estrada de cascalho (x 14)
		// caminho dos lotes (x 9,3 a 10,7), alternando os lados
		{ 8.75f, -29.f, 1.f, 0.f, false }, { 11.25f, -40.f, -1.f, 0.f, false }, { 8.75f, -51.f, 1.f, 0.f, false },
		{ 11.25f, -62.f, -1.f, 0.f, false }, { 8.75f, -73.f, 1.f, 0.f, false }, { 11.25f, -84.f, -1.f, 0.f, false },
		{ 8.75f, -95.f, 1.f, 0.f, false }, { 11.25f, -106.f, -1.f, 0.f, false }, { 8.75f, -115.5f, 1.f, 0.f, false },
		// corredor de cascalho ate a Estufa 6 (x 22 a 23,5): lado oeste (o cano da Estufa 6 passa em x 20,8)
		{ 21.55f, -32.3f, 1.f, 0.f, false }, { 21.55f, -42.5f, 1.f, 0.f, false }, { 21.55f, -52.7f, 1.f, 0.f, false },
		{ 21.55f, -62.9f, 1.f, 0.f, false }, { 21.55f, -71.6f, 1.f, 0.f, false },
		// ligacao entre as avenidas dos lotes (x 15,3 a 16,7): na faixa entre as fitas dos lotes 2 e 3, longe das estacas
		{ 17.4f, -128.f, -1.f, 0.f, false }, { 14.6f, -136.05f, 1.f, 0.f, false }, { 17.4f, -144.2f, -1.f, 0.f, false },
		{ 14.6f, -152.35f, 1.f, 0.f, false }, { 17.4f, -160.4f, -1.f, 0.f, false },
	};

	// ======================= balizadores fixos (bordas dos caminhos das estufas fixas) =======================
	struct FIlumPonto { float X, Z; };
	const FIlumPonto IL_BALIZADORES[] = {
		{ 2.2f, -23.4f }, { 5.8f, -23.4f },                                                  // Estufa 1 (porta no passeio)
		{ -29.45f, -26.2f }, { -26.55f, -26.2f }, { -29.45f, -30.4f }, { -26.55f, -30.4f },   // Estufa 2
		{ -17.45f, -26.2f }, { -14.55f, -26.2f }, { -17.45f, -30.4f }, { -14.55f, -30.4f },   // Estufa 3
		{ 14.55f, -31.3f }, { 17.45f, -30.4f },                                              // Estufa 4
		{ 26.55f, -31.3f }, { 29.45f, -30.4f },                                              // Estufa 5
	};

	// ======================= noite =======================
	// Acende no fim da tarde e apaga de manha (rampa suave; a Doca acende as 17h45 e apaga as 6h15).
	constexpr float IL_ACENDE_INI = 17.5f, IL_ACENDE_FIM = 18.f, IL_APAGA_INI = 6.f, IL_APAGA_FIM = 6.5f;
	constexpr float IL_FADE_POR_S = 0.5f;                    // fracao por segundo real (o relogio pode pular horas)
	constexpr float IL_PASSO_FADE = 0.02f;                   // so reescreve as luzes quando o fator anda isso
	constexpr float IL_FATOR_MIN = 0.005f;                   // abaixo disso tudo invisivel (custo zero de dia)
	// Brilho das lentes (Forca do M_Emissivo, cd/m2): bem acima do chao iluminado para lerem como acesas.
	constexpr float IL_EMI_POSTE = 35.f, IL_EMI_BALIZA = 18.f, IL_EMI_ARANDELA = 25.f, IL_EMI_CULTIVO = 10.f;

	// ======================= desempenho (Lumen + VSM; a 3060 Ti ja caiu por GPU) =======================
	constexpr float IL_DISTANCIA = 6000.f;                   // cm: MaxDrawDistance dos postes, arandelas e refletores
	constexpr float IL_DISTANCIA_BALIZA = 3000.f;            // balizadores somem antes
	constexpr float IL_DISTANCIA_CULTIVO = 7000.f;           // luz de area de uma estufa inteira (centro a ate 18 m da ponta)
	constexpr float IL_FAIXA_FADE = 1000.f;                  // cm: MaxDistanceFadeRange (some sem estalo)
	constexpr int32 IL_MAX_ACESAS = 48;                      // teto de luzes acesas ao mesmo tempo (as mais perto da camera)
	constexpr float IL_DISTANCIA_TETO = 7500.f;              // cm: mais longe que isso nem entra na conta
	constexpr float IL_INTERVALO_TETO = 0.5f;                // s reais entre recontagens

	// ======================= cores =======================
	const FLinearColor IL_COR_4000K(1.f, 0.88f, 0.76f);
	const FLinearColor IL_COR_3000K(1.f, 0.79f, 0.6f);
	const FLinearColor IL_COR_CULTIVO(1.f, 0.82f, 0.93f);   // LED de espectro cheio: branco puxado para o rosa
	const TCHAR* const IL_GRAFITE = TEXT("#3b4046");
	const TCHAR* const IL_CARCACA = TEXT("#2b3035");

	FVector IlumU(float X, float Y, float Z) { return AMundoFlor::U(X, Y, Z); }

	/** Cilindro basico (1 m) esticado de A ate B (cm). */
	FTransform IlumCilindro(const FVector& A, const FVector& B, float RaioM)
	{
		const FVector D = B - A;
		const double Comp = D.Size();
		const FQuat Giro = Comp > KINDA_SMALL_NUMBER ? FRotationMatrix::MakeFromZ(D / Comp).ToQuat() : FQuat::Identity;
		return FTransform(Giro, (A + B) * 0.5, FVector(RaioM * 2.f, RaioM * 2.f, static_cast<float>(Comp / 100.0)));
	}

	/** 0 de dia, 1 de noite, com curva suave no anoitecer e no amanhecer. */
	float IlumFatorNoite(float Hora)
	{
		if (Hora >= IL_ACENDE_FIM || Hora <= IL_APAGA_INI) return 1.f;
		float T = 0.f;
		if (Hora > IL_ACENDE_INI) T = (Hora - IL_ACENDE_INI) / (IL_ACENDE_FIM - IL_ACENDE_INI);
		else if (Hora < IL_APAGA_FIM) T = 1.f - (Hora - IL_APAGA_INI) / (IL_APAGA_FIM - IL_APAGA_INI);
		else return 0.f;
		return T * T * (3.f - 2.f * T);
	}

	float IlumLoteCentroX(int32 Lote) { return IL_LOTE_X0 + IL_LOTE_LARG * (static_cast<float>(Lote % IL_LOTES_COLUNAS) + 0.5f); }
	float IlumLoteFrenteZ(int32 Lote) { return IL_LOTE_FRENTE_Z[FMath::Clamp(Lote / IL_LOTES_COLUNAS, 0, IL_LOTES_FILAS - 1)]; }

	/** Lote onde a estufa foi construida (INDEX_NONE nas estufas fixas). */
	int32 IlumLoteDe(const FEstufaInfo& E)
	{
		const float CX = (E.MinX + E.MaxX) * 0.5f;
		for (int32 L = 0; L < IL_N_LOTES; L++)
			if (FMath::Abs(CX - IlumLoteCentroX(L)) < IL_LOTE_TOLERANCIA && FMath::Abs(E.FrenteZ - IlumLoteFrenteZ(L)) < IL_LOTE_TOLERANCIA)
				return L;
		return INDEX_NONE;
	}

	int32 IlumVaos(const FEstufaInfo& E) { return FMath::Max(1, FMath::RoundToInt((E.MaxX - E.MinX) / IL_VAO)); }

	/** Pe-direito (altura da calha): 6 m nas fixas; nos lotes, 5, 6 ou 7 m pelo tipo (1, 2 ou 3 vaos). */
	float IlumPeDireito(const FEstufaInfo& E, int32 Lote)
	{
		if (Lote == INDEX_NONE) return IL_PE_FIXAS;
		return IL_PE_LOTES[FMath::Clamp(IlumVaos(E) - 1, 0, IL_N_PE_LOTES - 1)];
	}
}

// ======================= ator =======================

AIluminacaoExterna::AIluminacaoExterna()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	M = nullptr;
	LentePoste = nullptr;
	LenteBalizador = nullptr;
	LenteArandela = nullptr;
	LenteCultivo = nullptr;
}

void AIluminacaoExterna::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	// Distancia maxima de desenho por reflexao: funciona com a propriedade publica ou nao (muda entre versoes).
	PropDistancia = FindFProperty<FFloatProperty>(ULightComponent::StaticClass(), TEXT("MaxDrawDistance"));
	PropFaixaFade = FindFProperty<FFloatProperty>(ULightComponent::StaticClass(), TEXT("MaxDistanceFadeRange"));
	CriarMateriais();
	CriarPostes();
	CriarRefletoresDoca();
	CriarBalizadoresFixos();
	CriarPostesLotes();
	for (int32 i = 0; i < M->EstufasInfo.Num(); i++) IluminarEstufa(i);
	EstufasIluminadas = M->EstufasInfo.Num();
	// Comeca no ponto certo do dia (sem rampa na abertura do jogo).
	FatorSuave = IlumFatorNoite(M->HoraDoDia());
	bSujo = true;
	UE_LOG(LogTemp, Log, TEXT("IluminacaoExterna: %d luzes (no maximo %d acesas)"), Luzes.Num(), IL_MAX_ACESAS);
}

int32 AIluminacaoExterna::LuzesAcesas() const
{
	int32 N = 0;
	for (const uint8 V : LuzVisivel) N += V ? 1 : 0;
	return N;
}

// ======================= noite (fade e teto de luzes) =======================

void AIluminacaoExterna::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M) return;

	// Estufa nova (lote comprado agora ou reconstruido pelo save): ganha luz junto.
	const int32 NEstufas = M->EstufasInfo.Num();
	if (NEstufas > EstufasIluminadas)
	{
		for (int32 i = EstufasIluminadas; i < NEstufas; i++) IluminarEstufa(i);
		EstufasIluminadas = NEstufas;
		// Instancias novas nos grupos estaticos do mundo durante o jogo: redesenha (como AMundoFlor::AoConstruirEstufa).
		for (UInstancedStaticMeshComponent* G : GruposUsados)
			if (G) G->MarkRenderStateDirty();
	}
	// Lote comprado: o poste da placa VENDE-SE sai junto com a placa.
	if (M->Estufas)
	{
		const TArray<int32>& Comprados = M->Estufas->LotesConstruidos();
		if (Comprados.Num() != LotesVistos)
		{
			LotesVistos = Comprados.Num();
			for (const int32 L : Comprados) ApagarPosteLote(L);
		}
	}

	const float Alvo = IlumFatorNoite(M->HoraDoDia());
	FatorSuave = FMath::FInterpConstantTo(FatorSuave, Alvo, Dt, IL_FADE_POR_S);
	ProximoTeto -= Dt;
	bool bTeto = false;
	if (FatorSuave > IL_FATOR_MIN && (ProximoTeto <= 0.f || bSujo))
	{
		ProximoTeto = IL_INTERVALO_TETO;
		AtualizarPerto();
		bTeto = true;
	}
	const bool bForcar = bSujo;
	bSujo = false;
	if (bForcar || bTeto || FatorSuave != FatorAplicado) Aplicar(bForcar);
}

void AIluminacaoExterna::AtualizarPerto()
{
	// Teto de luzes acesas: so as IL_MAX_ACESAS mais perto da camera (a MaxDrawDistance de cada luz ja apaga as longe).
	FVector Olho = FVector::ZeroVector;
	bool bOlho = false;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Olho = Cam->GetCameraLocation();
		bOlho = true;
	}
	else if (const APawn* Jog = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Olho = Jog->GetActorLocation();
		bOlho = true;
	}
	FilaPerto.Reset();
	const double Limite2 = static_cast<double>(IL_DISTANCIA_TETO) * IL_DISTANCIA_TETO;
	for (int32 i = 0; i < Luzes.Num(); i++)
	{
		LuzPerto[i] = 0;
		if (!Luzes[i] || !LuzLiberada[i]) continue;
		const double D2 = bOlho ? FVector::DistSquared(LuzPos[i], Olho) : 0.0;
		if (D2 <= Limite2) FilaPerto.Add(TPair<double, int32>(D2, i));
	}
	if (FilaPerto.Num() > IL_MAX_ACESAS)
		FilaPerto.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	const int32 N = FMath::Min(FilaPerto.Num(), IL_MAX_ACESAS);
	for (int32 k = 0; k < N; k++) LuzPerto[FilaPerto[k].Value] = 1;
}

void AIluminacaoExterna::Aplicar(bool bForcar)
{
	// Intensidade e lentes: so quando o fator anda um passo (ou chega no fim da rampa).
	const bool bFim = (FatorSuave <= 0.f || FatorSuave >= 1.f) && FatorSuave != FatorAplicado;
	if (bForcar || bFim || FMath::Abs(FatorSuave - FatorAplicado) >= IL_PASSO_FADE)
	{
		FatorAplicado = FatorSuave;
		for (int32 i = 0; i < Luzes.Num(); i++)
			if (Luzes[i]) Luzes[i]->SetIntensity(LuzBase[i] * FatorAplicado);
		for (int32 j = 0; j < Lentes.Num(); j++)
			if (Lentes[j]) Lentes[j]->SetScalarParameterValue(TEXT("Forca"), LenteNits[j] * FatorAplicado);
	}
	// Visibilidade: de dia tudo invisivel; a noite so as liberadas e perto da camera.
	const bool bNoite = FatorAplicado > IL_FATOR_MIN;
	for (int32 i = 0; i < Luzes.Num(); i++)
	{
		const uint8 Ver = (bNoite && LuzLiberada[i] && LuzPerto[i]) ? static_cast<uint8>(1) : static_cast<uint8>(0);
		if (Ver != LuzVisivel[i] && Luzes[i])
		{
			Luzes[i]->SetVisibility(Ver != 0);
			LuzVisivel[i] = Ver;
		}
	}
}

// ======================= materiais e pecas =======================

void AIluminacaoExterna::CriarMateriais()
{
	LentePoste = Lente(TEXT("#fff3e2"), IL_EMI_POSTE);
	LenteBalizador = Lente(TEXT("#ffe6c4"), IL_EMI_BALIZA);
	LenteArandela = Lente(TEXT("#ffe2bc"), IL_EMI_ARANDELA);
	LenteCultivo = Lente(TEXT("#ffd2ea"), IL_EMI_CULTIVO);
}

UMaterialInterface* AIluminacaoExterna::Lente(const TCHAR* TomHex, float Nits)
{
	// Material proprio (nao o cache do mundo) para o brilho seguir a noite; apagada fica um difusor leitoso.
	UMaterialInterface* Base = M->MaterialBase(3);
	if (!Base) return M->Cor(TomHex, 0.3f);
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, this);
	if (!D) return M->Cor(TomHex, 0.3f);
	const FLinearColor Tom = AMundoFlor::HexCor(TomHex);
	D->SetVectorParameterValue(TEXT("Cor"), Tom);
	D->SetVectorParameterValue(TEXT("Color"), Tom);
	D->SetScalarParameterValue(TEXT("Forca"), 0.f);
	Lentes.Add(D);
	LenteNits.Add(Nits);
	return D;
}

void AIluminacaoExterna::Instancia(int32 Malha, UMaterialInterface* Mat, const TCHAR* Chave, const FTransform& T, bool bColisao, bool bSombra)
{
	UInstancedStaticMeshComponent* G = M->Grupo(M->MalhaBasica(Malha), Mat, Chave, bColisao, bSombra);
	if (!G) return;
	G->AddInstance(T);
	GruposUsados.AddUnique(G);
}

void AIluminacaoExterna::Haste(const FVector& A, const FVector& B, float RaioM, UMaterialInterface* Mat, const TCHAR* Chave, bool bColisao, bool bSombra)
{
	if (FVector::DistSquared(A, B) < 1.0) return;
	Instancia(1, Mat, Chave, IlumCilindro(A, B, RaioM), bColisao, bSombra);
}

UStaticMeshComponent* AIluminacaoExterna::PecaSolta(USceneComponent* Pai, int32 Malha, UMaterialInterface* Mat, const FTransform& T, bool bColisao)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(Pai ? Pai : RootComponent.Get());
	C->SetStaticMesh(M->MalhaBasica(Malha));
	C->SetMaterial(0, Mat);
	C->SetRelativeTransform(T);
	C->SetCollisionEnabled(bColisao ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	C->SetCastShadow(bColisao);
	C->RegisterComponent();
	return C;
}

// ======================= luzes =======================

ULocalLightComponent* AIluminacaoExterna::Spot(const FVector& PosCm, const FRotator& Giro, float Lumens, float ConeInt, float ConeExt, float RaioCm, const FLinearColor& CorLuz, bool bSombra)
{
	USpotLightComponent* L = NewObject<USpotLightComponent>(this);
	L->SetupAttachment(RootComponent.Get());
	L->SetRelativeLocationAndRotation(PosCm, Giro);
	L->SetInnerConeAngle(ConeInt);
	L->SetOuterConeAngle(ConeExt);
	L->SetAttenuationRadius(RaioCm);
	L->SetSourceRadius(IL_FONTE_RAIO);
	L->SetLightColor(CorLuz);
	L->SetCastShadows(bSombra);
	Registrar(L, PosCm, Lumens, IL_DISTANCIA);
	return L;
}

ULocalLightComponent* AIluminacaoExterna::Pontual(const FVector& PosCm, float Lumens, float RaioCm, const FLinearColor& CorLuz)
{
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(RootComponent.Get());
	L->SetRelativeLocation(PosCm);
	L->SetAttenuationRadius(RaioCm);
	L->SetSourceRadius(IL_BALIZA_R * 100.f);
	L->SetLightColor(CorLuz);
	L->SetCastShadows(false);
	Registrar(L, PosCm, Lumens, IL_DISTANCIA_BALIZA);
	return L;
}

ULocalLightComponent* AIluminacaoExterna::Retangular(const FVector& PosCm, const FRotator& Giro, float Lumens, float LarguraCm, float ComprimentoCm, float RaioCm, const FLinearColor& CorLuz)
{
	// Fonte de area: emite para o X local; com o giro (-90, 0, 0) a largura fica em x da Unity e o comprimento em z.
	URectLightComponent* L = NewObject<URectLightComponent>(this);
	L->SetupAttachment(RootComponent.Get());
	L->SetRelativeLocationAndRotation(PosCm, Giro);
	L->SetSourceWidth(LarguraCm);
	L->SetSourceHeight(ComprimentoCm);
	L->SetAttenuationRadius(RaioCm);
	L->SetLightColor(CorLuz);
	L->SetCastShadows(false);
	Registrar(L, PosCm, Lumens, IL_DISTANCIA_CULTIVO);
	return L;
}

void AIluminacaoExterna::Registrar(ULocalLightComponent* L, const FVector& PosCm, float Lumens, float DistanciaCm)
{
	// Lumens (fluxo de catalogo x IL_LUX_JOGO); nasce apagada e invisivel (o Tick acende a noite). Sem espalhar na
	// neblina volumetrica e com distancia maxima de desenho curta.
	L->SetMobility(EComponentMobility::Movable);
	L->SetIntensityUnits(ELightUnits::Lumens);
	L->SetIntensity(0.f);
	L->SetVolumetricScatteringIntensity(0.f);
	L->SetVisibility(false);
	if (PropDistancia) PropDistancia->SetPropertyValue_InContainer(L, DistanciaCm);
	if (PropFaixaFade) PropFaixaFade->SetPropertyValue_InContainer(L, IL_FAIXA_FADE);
	L->RegisterComponent();
	Luzes.Add(L);
	LuzBase.Add(Lumens);
	LuzPos.Add(PosCm);
	LuzLiberada.Add(1);
	LuzPerto.Add(1);
	LuzVisivel.Add(0);
	bSujo = true;
}

// ======================= postes, balizadores e refletores =======================

void AIluminacaoExterna::CriarPostes()
{
	for (const FIlumPoste& P : IL_POSTES) Poste(P.X, P.Z, P.DirX, P.DirZ, P.bSombra);
	// Avenidas dos lotes: do lado dos lotes (braco para a avenida) e do outro lado.
	for (int32 Fila = 0; Fila < IL_LOTES_FILAS; Fila++)
	{
		const float FZ = IL_LOTE_FRENTE_Z[Fila];
		for (const float X : IL_AV_SUL_X) Poste(X, FZ + IL_AV_SUL_DZ, 0.f, 1.f, false);
		for (const float X : IL_AV_NORTE_X[Fila]) Poste(X, FZ + IL_AV_NORTE_DZ, 0.f, -1.f, false);
	}
	UMaterialInterface* Grafite = M->Cor(IL_GRAFITE, 0.45f, 0.6f);
	M->AdicionarDica(M->Grupo(M->MalhaBasica(1), Grafite, TEXT("ilum-haste"), true, true), TEXT("Poste de jardim LED (acende sozinho ao anoitecer)"));
}

void AIluminacaoExterna::Poste(float X, float Z, float DirX, float DirZ, bool bSombra)
{
	UMaterialInterface* Grafite = M->Cor(IL_GRAFITE, 0.45f, 0.6f);
	UMaterialInterface* Carcaca = M->Cor(IL_CARCACA, 0.4f, 0.5f);
	UMaterialInterface* Concreto = M->Cor(TEXT("#bdb8ae"), 0.9f);
	const float Norma = FMath::Max(0.001f, FMath::Sqrt(DirX * DirX + DirZ * DirZ));
	const float DX = DirX / Norma, DZ = DirZ / Norma;
	const FRotator Giro(0.f, FMath::RadiansToDegrees(FMath::Atan2(DX, DZ)), 0.f);   // x local da Unreal = direcao do braco
	const float H = IL_POSTE_ALT;

	// Sapata de concreto, flange, fuste em dois diametros com anel na emenda e tampa.
	Instancia(1, Concreto, TEXT("ilum-sombra"), FTransform(FRotator::ZeroRotator, IlumU(X, IL_SAPATA_ALT * 0.5f, Z), FVector(IL_SAPATA_DIAM, IL_SAPATA_DIAM, IL_SAPATA_ALT)), false, true);
	Instancia(1, Grafite, TEXT("ilum-det"), FTransform(FRotator::ZeroRotator, IlumU(X, IL_SAPATA_ALT + 0.015f, Z), FVector(0.22f, 0.22f, 0.03f)));
	Haste(IlumU(X, IL_SAPATA_ALT, Z), IlumU(X, IL_EMENDA_Y, Z), IL_FUSTE_R_BAIXO, Grafite, TEXT("ilum-haste"), true, true);
	Haste(IlumU(X, IL_EMENDA_Y, Z), IlumU(X, H, Z), IL_FUSTE_R_ALTO, Grafite, TEXT("ilum-haste"), true, true);
	Instancia(1, Grafite, TEXT("ilum-det"), FTransform(FRotator::ZeroRotator, IlumU(X, IL_EMENDA_Y, Z), FVector(0.15f, 0.15f, 0.05f)));
	Instancia(2, Grafite, TEXT("ilum-det"), FTransform(FRotator::ZeroRotator, IlumU(X, H, Z), FVector(0.11f, 0.11f, 0.07f)));

	// Braco subindo um pouco ate a cabeca e mao-francesa fina.
	const float YOmbro = H - IL_OMBRO_DY, YCabeca = YOmbro + IL_BRACO_SOBE;
	Haste(IlumU(X, YOmbro, Z), IlumU(X + DX * IL_BRACO, YCabeca, Z + DZ * IL_BRACO), IL_BRACO_R, Grafite, TEXT("ilum-det"));
	Haste(IlumU(X, YOmbro - 0.45f, Z), IlumU(X + DX * IL_BRACO * 0.5f, YOmbro + IL_BRACO_SOBE * 0.5f, Z + DZ * IL_BRACO * 0.5f), IL_BRACO_R * 0.5f, Grafite, TEXT("ilum-det"));

	// Cabeca LED achatada (carcaca com tampa de aletas) e lente emissiva por baixo.
	const float Avanco = IL_BRACO + IL_CABECA_COMP * 0.5f - IL_CABECA_RECUO;
	const FVector Centro = IlumU(X + DX * Avanco, YCabeca, Z + DZ * Avanco);
	const FVector Cima(0.f, 0.f, 100.f);   // 1 m em cm
	Instancia(0, Carcaca, TEXT("ilum-sombra"), FTransform(Giro, Centro, FVector(IL_CABECA_COMP, IL_CABECA_LARG, IL_CABECA_ALT)), false, true);
	Instancia(0, Carcaca, TEXT("ilum-det"), FTransform(Giro, Centro + Cima * (IL_CABECA_ALT * 0.5f + 0.012f), FVector(IL_CABECA_COMP * 0.8f, IL_CABECA_LARG * 0.8f, 0.025f)));
	Instancia(0, LentePoste, TEXT("ilum-lente"), FTransform(Giro, Centro - Cima * (IL_CABECA_ALT * 0.5f + 0.004f), FVector(IL_CABECA_COMP * 0.8f, IL_CABECA_LARG * 0.72f, 0.01f)));

	// Luz logo abaixo da lente, apontando para o chao.
	Spot(Centro - Cima * (IL_CABECA_ALT * 0.5f + IL_LUZ_ABAIXO), FRotator(-90.f, 0.f, 0.f), IL_POSTE_LM_REAL * IL_LUX_JOGO,
		IL_POSTE_CONE_INT, IL_POSTE_CONE_EXT, IL_POSTE_RAIO, IL_COR_4000K, bSombra);
}

void AIluminacaoExterna::CriarBalizadoresFixos()
{
	for (const FIlumPonto& P : IL_BALIZADORES) Balizador(P.X, P.Z);
	UMaterialInterface* Grafite = M->Cor(IL_GRAFITE, 0.45f, 0.6f);
	M->AdicionarDica(M->Grupo(M->MalhaBasica(1), Grafite, TEXT("ilum-baliza"), true, false), TEXT("Balizador LED do caminho"));
}

void AIluminacaoExterna::Balizador(float X, float Z)
{
	// Corpo cilindrico grafite, anel difusor (lente) logo abaixo do chapeu, chapeu e base.
	UMaterialInterface* Grafite = M->Cor(IL_GRAFITE, 0.45f, 0.6f);
	const float Diam = IL_BALIZA_R * 2.f;
	const float YDifusor = IL_BALIZA_ALT - 0.03f - IL_BALIZA_DIFUSOR * 0.5f;
	Haste(IlumU(X, 0.f, Z), IlumU(X, YDifusor - IL_BALIZA_DIFUSOR * 0.5f, Z), IL_BALIZA_R, Grafite, TEXT("ilum-baliza"), true, false);
	Instancia(1, LenteBalizador, TEXT("ilum-lente"), FTransform(FRotator::ZeroRotator, IlumU(X, YDifusor, Z), FVector(Diam * 0.94f, Diam * 0.94f, IL_BALIZA_DIFUSOR)));
	Instancia(1, Grafite, TEXT("ilum-det"), FTransform(FRotator::ZeroRotator, IlumU(X, IL_BALIZA_ALT - 0.015f, Z), FVector(Diam + 0.04f, Diam + 0.04f, 0.03f)));
	Instancia(1, Grafite, TEXT("ilum-det"), FTransform(FRotator::ZeroRotator, IlumU(X, 0.012f, Z), FVector(Diam + 0.06f, Diam + 0.06f, 0.024f)));
	Pontual(IlumU(X, YDifusor, Z), IL_BALIZA_LM_REAL * IL_LUX_JOGO, IL_BALIZA_RAIO, IL_COR_3000K);
}

void AIluminacaoExterna::CriarRefletoresDoca()
{
	// Refletores de parede (wall pack) no fundo da doca, virados para a rua de servico e a frente das estufas 4 e 5.
	UMaterialInterface* Carcaca = M->Cor(IL_CARCACA, 0.4f, 0.5f);
	const float ZF = IL_PAREDE_DOCA_Z;
	for (const float X : IL_REFLETOR_X)
	{
		Instancia(0, Carcaca, TEXT("ilum-sombra"), FTransform(FRotator::ZeroRotator, IlumU(X, IL_REFLETOR_Y, ZF - 0.08f), AMundoFlor::UT(0.36f, 0.24f, 0.16f)), false, true);
		Instancia(0, Carcaca, TEXT("ilum-det"), FTransform(FRotator::ZeroRotator, IlumU(X, IL_REFLETOR_Y + 0.13f, ZF - 0.1f), AMundoFlor::UT(0.4f, 0.02f, 0.2f)));
		Instancia(0, LentePoste, TEXT("ilum-lente"), FTransform(FRotator::ZeroRotator, IlumU(X, IL_REFLETOR_Y - 0.125f, ZF - 0.09f), AMundoFlor::UT(0.3f, 0.01f, 0.12f)));
		Spot(IlumU(X, IL_REFLETOR_Y - 0.15f, ZF - 0.2f), FRotator(-IL_REFLETOR_INCLINACAO, 180.f, 0.f), IL_REFLETOR_LM_REAL * IL_LUX_JOGO,
			IL_REFLETOR_CONE_INT, IL_REFLETOR_CONE_EXT, IL_REFLETOR_RAIO, IL_COR_4000K, false);
	}
}

void AIluminacaoExterna::CriarPostesLotes()
{
	// Lote a venda: poste curto ao lado da placa VENDE-SE com um refletor mirando a placa (acha-se o lote de noite).
	// Pecas proprias embaixo de um pivo por lote, para sumirem quando o lote e comprado.
	UMaterialInterface* Grafite = M->Cor(IL_GRAFITE, 0.45f, 0.6f);
	UMaterialInterface* Carcaca = M->Cor(IL_CARCACA, 0.4f, 0.5f);
	UMaterialInterface* Concreto = M->Cor(TEXT("#bdb8ae"), 0.9f);
	PosteLote.Init(nullptr, IL_N_LOTES);
	HasteLote.Init(nullptr, IL_N_LOTES);
	LuzLote.Init(INDEX_NONE, IL_N_LOTES);
	for (int32 Lote = 0; Lote < IL_N_LOTES; Lote++)
	{
		const float CX = IlumLoteCentroX(Lote), FZ = IlumLoteFrenteZ(Lote);
		const float BX = CX + IL_PLACA_POSTE_DX, BZ = FZ + IL_PLACA_POSTE_DZ, H = IL_PLACA_POSTE_ALT;
		USceneComponent* Pivo = NewObject<USceneComponent>(this);
		Pivo->SetMobility(EComponentMobility::Movable);
		Pivo->SetupAttachment(RootComponent.Get());
		Pivo->RegisterComponent();
		PosteLote[Lote] = Pivo;

		PecaSolta(Pivo, 1, Concreto, FTransform(FRotator::ZeroRotator, IlumU(BX, 0.05f, BZ), FVector(0.26f, 0.26f, 0.1f)), false);
		UStaticMeshComponent* Fuste = PecaSolta(Pivo, 1, Grafite, IlumCilindro(IlumU(BX, 0.1f, BZ), IlumU(BX, H, BZ), 0.045f), true);
		HasteLote[Lote] = Fuste;
		M->AdicionarDica(Fuste, TEXT("Refletor da placa do lote (acende a noite)"));
		const FVector Cabeca = IlumU(BX + IL_PLACA_CABECA_DX, H - 0.05f, BZ + IL_PLACA_CABECA_DZ);
		PecaSolta(Pivo, 1, Grafite, IlumCilindro(IlumU(BX, H - 0.08f, BZ), Cabeca, 0.02f), false);
		// Refletor LED (caixa rasa) virado para o meio da placa, lente na face da frente.
		const FVector AlvoPlaca = IlumU(CX, IL_PLACA_Y, FZ + IL_PLACA_DZ);
		const FRotator Mira = (AlvoPlaca - Cabeca).Rotation();
		const FVector Frente = Mira.Vector();
		PecaSolta(Pivo, 0, Carcaca, FTransform(Mira, Cabeca, FVector(0.1f, 0.22f, 0.16f)), false);
		PecaSolta(Pivo, 0, LentePoste, FTransform(Mira, Cabeca + Frente * 5.5f, FVector(0.01f, 0.19f, 0.13f)), false);
		Spot(Cabeca + Frente * 8.f, Mira, IL_PLACA_LM_REAL * IL_LUX_JOGO, IL_PLACA_CONE_INT, IL_PLACA_CONE_EXT, IL_PLACA_RAIO, IL_COR_4000K, false);
		LuzLote[Lote] = Luzes.Num() - 1;
	}
}

void AIluminacaoExterna::ApagarPosteLote(int32 Lote)
{
	if (!PosteLote.IsValidIndex(Lote)) return;
	if (PosteLote[Lote]) PosteLote[Lote]->SetVisibility(false, true);
	if (HasteLote.IsValidIndex(Lote) && HasteLote[Lote]) HasteLote[Lote]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const int32 Idx = LuzLote.IsValidIndex(Lote) ? LuzLote[Lote] : INDEX_NONE;
	if (!Luzes.IsValidIndex(Idx)) return;
	LuzLiberada[Idx] = 0;
	LuzVisivel[Idx] = 0;
	if (Luzes[Idx]) Luzes[Idx]->SetVisibility(false);
}

// ======================= estufas =======================

void AIluminacaoExterna::IluminarEstufa(int32 Indice)
{
	if (!M || !M->EstufasInfo.IsValidIndex(Indice)) return;
	if (EstufaFeita.Num() <= Indice) EstufaFeita.SetNumZeroed(Indice + 1);
	if (EstufaFeita[Indice]) return;
	EstufaFeita[Indice] = 1;
	const FEstufaInfo& E = M->EstufasInfo[Indice];
	const int32 Lote = IlumLoteDe(E);
	Fachada(E);
	Cultivo(E, IlumPeDireito(E, Lote));
	// Estufa de lote: balizadores nos dois lados do caminho da porta ate a avenida.
	if (Lote != INDEX_NONE)
		for (const float S : { -1.f, 1.f }) Balizador(E.PortaX + S * IL_LOTE_BALIZA_DX, E.FrenteZ + IL_LOTE_BALIZA_DZ);
}

void AIluminacaoExterna::Fachada(const FEstufaInfo& E)
{
	// Duas arandelas pescoco de ganso em cima da placa "ESTUFA n" (placa a 3,16-3,88 m): espelho na parede, braco curvo
	// saindo 0,6 m, cupula e lente; uma luz so entre as duas, inclinada para fora, pega placa, porta e calcada.
	UMaterialInterface* Grafite = M->Cor(IL_GRAFITE, 0.45f, 0.6f);
	UMaterialInterface* Cupula = M->Cor(TEXT("#244c3b"), 0.45f, 0.4f);
	const float PX = E.PortaX, F = E.FrenteZ, Y = IL_GANSO_Y;
	for (const float S : { -1.f, 1.f })
	{
		const float X = PX + S * IL_GANSO_DX;
		Instancia(0, Grafite, TEXT("ilum-det"), FTransform(FRotator::ZeroRotator, IlumU(X, Y, F + 0.02f), AMundoFlor::UT(0.14f, 0.18f, 0.03f)));
		Haste(IlumU(X, Y, F + 0.03f), IlumU(X, Y + 0.16f, F + 0.36f), IL_GANSO_R, Grafite, TEXT("ilum-det"));
		Haste(IlumU(X, Y + 0.16f, F + 0.36f), IlumU(X, Y + 0.1f, F + IL_GANSO_SAI), IL_GANSO_R, Grafite, TEXT("ilum-det"));
		Instancia(3, Cupula, TEXT("ilum-det"), FTransform(FRotator::ZeroRotator, IlumU(X, Y + 0.01f, F + IL_GANSO_SAI), FVector(0.3f, 0.3f, 0.16f)));
		Instancia(1, LenteArandela, TEXT("ilum-lente"), FTransform(FRotator::ZeroRotator, IlumU(X, Y - 0.072f, F + IL_GANSO_SAI), FVector(0.26f, 0.26f, 0.01f)));
	}
	Spot(IlumU(PX, Y - 0.1f, F + IL_GANSO_SAI), FRotator(-IL_PORTA_INCLINACAO, 0.f, 0.f), IL_PORTA_LM_REAL * IL_LUX_JOGO,
		IL_PORTA_CONE_INT, IL_PORTA_CONE_EXT, IL_PORTA_RAIO, IL_COR_3000K, false);
}

void AIluminacaoExterna::Cultivo(const FEstufaInfo& E, float Pe)
{
	if (E.Linhas.Num() == 0) return;
	// Uma barra por vao de portico (3 m) cujo meio cai na faixa das bancadas (Z0 a Z1).
	const float MinZ = E.FrenteZ - E.Comprimento;
	TArray<float> Centros;
	for (float ZP = MinZ + IL_PORTICO * 0.5f; ZP < E.FrenteZ; ZP += IL_PORTICO)
		if (ZP > E.Z0 && ZP < E.Z1) Centros.Add(ZP);
	if (Centros.Num() == 0) return;
	UMaterialInterface* Aluminio = M->Cor(TEXT("#c9ced2"), 0.35f, 0.8f);
	UMaterialInterface* Cabo = M->Cor(TEXT("#9aa0a4"), 0.4f, 0.8f);
	const float YBarra = Pe - IL_CULTIVO_DY, YCabo = Pe - IL_CABO_DY;
	const float ZIni = Centros[0] - IL_BARRA_COMP * 0.5f, ZFim = Centros.Last() + IL_BARRA_COMP * 0.5f;
	for (const float LX : E.Linhas)
	{
		Haste(IlumU(LX, YCabo, ZIni), IlumU(LX, YCabo, ZFim), 0.004f, Cabo, TEXT("ilum-det"));
		for (const float ZC : Centros)
		{
			Instancia(0, Aluminio, TEXT("ilum-det"), FTransform(FRotator::ZeroRotator, IlumU(LX, YBarra, ZC), AMundoFlor::UT(IL_BARRA_LARG, IL_BARRA_ALT, IL_BARRA_COMP)));
			Instancia(0, LenteCultivo, TEXT("ilum-lente"), FTransform(FRotator::ZeroRotator, IlumU(LX, YBarra - IL_BARRA_ALT * 0.5f - 0.004f, ZC), AMundoFlor::UT(IL_BARRA_LARG * 0.75f, 0.01f, IL_BARRA_COMP - 0.06f)));
			for (const float S : { -1.f, 1.f })
				Haste(IlumU(LX, YBarra + IL_BARRA_ALT * 0.5f, ZC + S * IL_BARRA_PENDURAL), IlumU(LX, YCabo, ZC + S * IL_BARRA_PENDURAL), 0.002f, Cabo, TEXT("ilum-det"));
		}
	}
	// Luz de verdade: uma retangular por vao, logo abaixo das barras, do tamanho da area das fileiras.
	const float Comp = ZFim - ZIni;
	const float Larg = IL_VAO - 2.f * IL_CULTIVO_MARGEM;
	const float Lumens = Larg * Comp * IL_CULTIVO_LUX / IL_CULTIVO_UTIL;
	const float Raio = FMath::Sqrt(Comp * Comp * 0.25f + YBarra * YBarra) * 100.f + IL_CULTIVO_FOLGA_RAIO;
	const int32 Vaos = IlumVaos(E);
	for (int32 k = 0; k < Vaos; k++)
		Retangular(IlumU(E.MinX + IL_VAO * (static_cast<float>(k) + 0.5f), YBarra - IL_BARRA_ALT, (ZIni + ZFim) * 0.5f), FRotator(-90.f, 0.f, 0.f), Lumens,
			Larg * 100.f, Comp * 100.f, Raio, IL_COR_CULTIVO);
}
