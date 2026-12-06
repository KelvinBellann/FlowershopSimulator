// Etapa 2: paisagem ao redor da floricultura. Um bairro do interior do RS (perto de Sapiranga): rua com calcadas
// dos dois lados, casas coloridas (algumas em enxaimel, como nas colonias alemas do Vale do Sinos), padaria,
// mercadinho, fruteira, pracinha em frente a loja, postes com fiacao, arvores (araucarias, ipes, jerivas,
// bergamoteiras), coxilhas ao fundo, laguinho com patos e vida: passaros que pousam nos fios e voam em bando,
// carros passando, luzes que acendem a noite e sons de passaros e vento.
#include "Paisagem.h"
#include "MundoFlor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// ======================= medidas (metros, coordenadas Unity: x direita, y cima, z frente/rua) =======================
	constexpr float PAIS_FAIXA_IDA_Z = 22.f;           // carros indo para +x (mao direita)
	constexpr float PAIS_FAIXA_VOLTA_Z = 25.f;         // carros indo para -x
	constexpr float PAIS_MEIO_FIO_LONGE_Z = 26.9f;     // meio-fio do outro lado da rua
	constexpr float PAIS_CALCADA_LONGE_Z = 29.05f;     // centro da calcada do outro lado (z 27 a 31,1)
	constexpr float PAIS_LOTE_LONGE_Z = 31.2f;         // frente dos lotes do outro lado (fachadas olham para -z)
	constexpr float PAIS_LOTE_PERTO_Z = 14.8f;         // frente dos lotes do lado da loja (fachadas olham para +z)
	constexpr float PAIS_FUNDO_LONGE_Z = 46.5f;        // cerca dos fundos dos lotes do outro lado
	constexpr float PAIS_FUNDO_PERTO_Z = 0.9f;         // cerca viva dos fundos dos lotes do lado da loja
	constexpr float PAIS_LOTE = 13.f;                  // largura de um lote
	constexpr int32 PAIS_LOTES_LADO = 8;               // lotes de cada lado da praca, do outro lado da rua
	constexpr float PAIS_PRACA_MEIA = 7.f;             // a praca vai de x -7 a 7, bem em frente a loja
	constexpr float PAIS_RECUO = 3.3f;                 // jardim da frente das casas
	// Cerca de madeira do terreno da floricultura: patio, estufas, doca e estufas futuras ficam dentro.
	constexpr float PAIS_CERCA_X0 = -42.f, PAIS_CERCA_X1 = 48.f, PAIS_CERCA_Z0 = -230.f, PAIS_CERCA_Z1 = 0.8f;

	// ======================= casas =======================
	constexpr float PAIS_BEIRAL = 0.5f;                // beiral do telhado
	constexpr float PAIS_TELHA_ESP = 0.14f;            // espessura da agua do telhado
	constexpr float PAIS_RAIZ2 = 1.41421356f;          // telhados a 45 graus (estilo colonial alemao)
	constexpr float PAIS_MEIO_RAIZ2 = 0.70710678f;
	constexpr float PAIS_JANELA_Y = 1.55f, PAIS_JANELA_L = 1.1f, PAIS_JANELA_A = 1.1f;
	constexpr float PAIS_PORTA_L = 0.95f, PAIS_PORTA_A = 2.1f;

	// ======================= postes e fios =======================
	constexpr float PAIS_POSTE_ALT = 9.f;
	constexpr float PAIS_FIO_Y = 8.7f;                 // fios de energia na cruzeta
	constexpr float PAIS_CABO_Y = 6.4f;                // cabo de telefone/TV (onde os passaros pousam)
	constexpr float PAIS_FLECHA = 0.45f;               // barriga dos fios no meio do vao
	constexpr float PAIS_POSTE_PERTO_Z = 19.95f, PAIS_POSTE_LONGE_Z = 27.3f;
	constexpr int32 PAIS_SEGMENTOS_FIO = 8;
	constexpr int32 PAIS_POSTES = 8;
	constexpr float PAIS_FIOS_DZ[] = { -0.8f, -0.25f, 0.8f };

	// ======================= dia e noite =======================
	constexpr float PAIS_ANOITECER = 17.6f, PAIS_NOITE = 18.4f, PAIS_MADRUGADA = 5.6f, PAIS_AMANHECER = 6.4f;
	constexpr float PAIS_LAMPADA_NOITE = 22.f;         // forca do emissivo das luminarias a noite
	constexpr float PAIS_JANELA_NOITE = 2.6f;          // forca do emissivo das janelas acesas
	constexpr float PAIS_LUZ_RUA_CD = 600.f;           // candelas de cada luz de poste de verdade
	constexpr float PAIS_LUZ_RUA_RAIO = 1800.f;        // cm
	constexpr float PAIS_LUZ_PRACA_CD = 260.f;
	constexpr float PAIS_LUZ_PRACA_RAIO = 1100.f;
	constexpr float PAIS_PASSO_NOITE = 0.01f;          // so mexe nos materiais quando a noite muda mais que isso

	// ======================= vida =======================
	constexpr float PAIS_CARRO_LIMITE = 200.f;         // os carros andam de x -200 a 200
	constexpr float PAIS_CARRO_VEL_MIN = 8.f, PAIS_CARRO_VEL_MAX = 13.f;   // m/s (30 a 47 km/h)
	constexpr float PAIS_CARRO_ESPERA_MIN = 4.f, PAIS_CARRO_ESPERA_MAX = 22.f;
	constexpr float PAIS_CARRO_FOLGA = 45.f;           // metros livres na faixa para outro carro entrar
	constexpr int32 PAIS_CARROS = 4;
	constexpr float PAIS_DECOLAGEM = 3.f, PAIS_POUSO = 4.f;   // s
	constexpr float PAIS_ARCO_VOO = 350.f;             // cm: sobem em arco ao sair do poleiro
	constexpr float PAIS_PASSAROS_ACORDAM = 5.5f, PAIS_PASSAROS_DORMEM = 18.8f;
	constexpr float PAIS_VOL_VENTO = 0.22f, PAIS_ALCANCE_VENTO = 3000.f;
	constexpr float PAIS_VOL_PASSAROS = 0.6f, PAIS_ALCANCE_PASSAROS = 6000.f;
	constexpr float PAIS_VOL_MOTOR = 0.45f, PAIS_ALCANCE_MOTOR = 3500.f;
	constexpr float PAIS_LAGO_X = -78.f, PAIS_LAGO_Z = -48.f, PAIS_LAGO_RX = 7.5f, PAIS_LAGO_RZ = 6.25f;

	// ======================= coxilhas (morros baixos ao fundo) =======================
	constexpr float PAIS_MORRO_X0 = -1400.f, PAIS_MORRO_X1 = 1400.f, PAIS_MORRO_Z0 = -1600.f, PAIS_MORRO_Z1 = 1300.f;
	constexpr float PAIS_MORRO_PASSO = 50.f;
	constexpr float PAIS_MORRO_INICIO = 230.f, PAIS_MORRO_CHEIO = 520.f, PAIS_MORRO_ALTURA = 60.f;
	constexpr float PAIS_MORRO_CENTRO_Z = -20.f;

	// ======================= densidade dos detalhes =======================
	constexpr int32 PAIS_TUFOS = 1500, PAIS_TUFOS_CERCA = 320, PAIS_MOITAS_FLORES = 95, PAIS_MANCHAS = 150, PAIS_PEDRAS = 45;
	constexpr int32 PAIS_SEMENTE = 2024;

	// ======================= paletas =======================
	const TCHAR* PAIS_PAREDES[] = { TEXT("#f4d58d"), TEXT("#f6b8a8"), TEXT("#a8d5e2"), TEXT("#c9e4a6"), TEXT("#f7f1e3"), TEXT("#e8a87c"), TEXT("#d4c5f9"), TEXT("#b8e0d2"), TEXT("#fbe3c0") };
	const TCHAR* PAIS_TELHADOS[] = { TEXT("#b5532f"), TEXT("#a0442a"), TEXT("#8b3a2b"), TEXT("#c0623a"), TEXT("#6b6b6b") };
	const TCHAR* PAIS_DETALHES[] = { TEXT("#2e7d5b"), TEXT("#1f5f8b"), TEXT("#7a4a2a"), TEXT("#c0392b"), TEXT("#f4f2ec"), TEXT("#5b8c3a") };
	const TCHAR* PAIS_VERDES[] = { TEXT("#3f7d2c"), TEXT("#5a9a34"), TEXT("#6fae3f"), TEXT("#2f6b2a"), TEXT("#4c8c38") };
	const TCHAR* PAIS_PINTURAS[] = { TEXT("#e74c3c"), TEXT("#3498db"), TEXT("#f1c40f"), TEXT("#2ecc71"), TEXT("#ecf0f1"), TEXT("#9b59b6"), TEXT("#e67e22"), TEXT("#1abc9c"), TEXT("#34495e") };
	const TCHAR* PAIS_ROUPAS[] = { TEXT("#e74c3c"), TEXT("#f1c40f"), TEXT("#3498db"), TEXT("#ffffff"), TEXT("#e86fa6"), TEXT("#2ecc71") };
	constexpr int32 PAIS_N_VERDES = UE_ARRAY_COUNT(PAIS_VERDES);
	constexpr int32 PAIS_N_PINTURAS = UE_ARRAY_COUNT(PAIS_PINTURAS);

	/** Areas onde a paisagem nao pode por arvore, capim nem flor (metros, x0 x1 z0 z1). */
	struct FPaisRet { float X0, X1, Z0, Z1; };
	const FPaisRet PAIS_OCUPADO[] = {
		{ -43.f, 49.f, -231.f, 1.5f },       // terreno da floricultura: patio, estufas, irrigacao, doca e lotes de estufas novas
		{ -16.5f, 51.f, 0.f, 15.f },         // loja, corredores dos lados e frente da doca (manobra dos caminhoes)
		{ -2000.f, 2000.f, 14.f, 31.6f },    // calcadas e rua
		{ -112.f, 112.f, 31.f, 47.f },       // lotes do outro lado da rua e a praca
		{ -80.f, -16.f, 0.f, 15.f },         // lotes do lado da loja (oeste)
		{ 51.f, 92.f, 0.f, 15.f },           // lotes do lado da loja (leste)
		{ -91.f, -65.f, -61.f, -35.f },      // laguinho
	};

	enum class EPaisArvore : uint8 { Folhosa, Ipe, Araucaria, Pinheiro, Jeriva, Bergamoteira, Reseda };

	// ======================= utilitarios =======================

	FVector PaisU(float X, float Y, float Z) { return AMundoFlor::U(X, Y, Z); }

	float PaisSuave(float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / (B - A), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	/** 0 de dia, 1 de noite, com rampa no anoitecer e no amanhecer. */
	float PaisFatorNoite(float Hora)
	{
		if (Hora >= PAIS_NOITE || Hora <= PAIS_MADRUGADA) return 1.f;
		if (Hora > PAIS_ANOITECER) return (Hora - PAIS_ANOITECER) / (PAIS_NOITE - PAIS_ANOITECER);
		if (Hora < PAIS_AMANHECER) return 1.f - (Hora - PAIS_MADRUGADA) / (PAIS_AMANHECER - PAIS_MADRUGADA);
		return 0.f;
	}

	bool PaisLivre(float X, float Z, float Folga)
	{
		for (const FPaisRet& Q : PAIS_OCUPADO)
			if (X > Q.X0 - Folga && X < Q.X1 + Folga && Z > Q.Z0 - Folga && Z < Q.Z1 + Folga) return false;
		return true;
	}

	/** Altura das coxilhas: comecam a 230 m do centro, sobem devagar e somem perto do eixo da rua. */
	float PaisAlturaMorro(float X, float Z)
	{
		const float Dist = FMath::Sqrt(X * X + (Z - PAIS_MORRO_CENTRO_Z) * (Z - PAIS_MORRO_CENTRO_Z));
		const float Anel = PaisSuave(PAIS_MORRO_INICIO, PAIS_MORRO_CHEIO, Dist);
		const float LongeDaRua = PaisSuave(45.f, 170.f, FMath::Abs(Z - 23.5f));
		const float Ondas = FMath::Max(0.08f, 0.55f + 0.25f * FMath::Sin(X * 0.006f + 1.3f) * FMath::Cos(Z * 0.005f)
			+ 0.2f * FMath::Sin(X * 0.013f - Z * 0.011f) + 0.12f * FMath::Sin(X * 0.031f + Z * 0.027f));
		const float Mascara = Anel * LongeDaRua;
		// Fora dos morros a malha fica 1,5 m abaixo da grama (escondida).
		return Mascara * Ondas * PAIS_MORRO_ALTURA - 1.5f * (1.f - Mascara);
	}

	/** Peca decorativa sem colisao, com sombra. Pos e Tam em metros (x, y, z da Unity). */
	void PaisPeca(AMundoFlor* M, int32 Malha, UMaterialInterface* Mat, const FVector& Pos, const FVector& Tam)
	{
		M->Grupo(M->MalhaBasica(Malha), Mat, TEXT("pais"), false, true)
			->AddInstance(FTransform(FRotator::ZeroRotator, PaisU(Pos.X, Pos.Y, Pos.Z), AMundoFlor::UT(Tam.X, Tam.Y, Tam.Z)));
	}

	/** Detalhe pequeno: sem colisao e sem sombra. */
	void PaisDetalhe(AMundoFlor* M, int32 Malha, UMaterialInterface* Mat, const FVector& Pos, const FVector& Tam)
	{
		M->Grupo(M->MalhaBasica(Malha), Mat, TEXT("pais-ss"), false, false)
			->AddInstance(FTransform(FRotator::ZeroRotator, PaisU(Pos.X, Pos.Y, Pos.Z), AMundoFlor::UT(Tam.X, Tam.Y, Tam.Z)));
	}

	/** Peca girada (giro nos eixos da Unreal: pitch gira em volta do x da Unity, roll em volta do z da Unity). */
	void PaisPecaGirada(AMundoFlor* M, int32 Malha, UMaterialInterface* Mat, const FVector& Pos, const FVector& Tam, const FRotator& Giro, bool bSombra)
	{
		M->Grupo(M->MalhaBasica(Malha), Mat, bSombra ? TEXT("pais") : TEXT("pais-ss"), false, bSombra)
			->AddInstance(FTransform(Giro, PaisU(Pos.X, Pos.Y, Pos.Z), AMundoFlor::UT(Tam.X, Tam.Y, Tam.Z)));
	}

	/** Parte de um bicho ou objeto montado em volta de uma base (cm), girada junto com ela. Escala da Unreal. */
	void PaisParte(AMundoFlor* M, int32 Malha, UMaterialInterface* Mat, const FVector& BaseCm, const FQuat& Giro, const FVector& LocalCm, const FVector& Escala, const FRotator& GiroLocal)
	{
		M->Grupo(M->MalhaBasica(Malha), Mat, TEXT("pais-ss"), false, false)
			->AddInstance(FTransform(Giro * FQuat(GiroLocal), BaseCm + Giro.RotateVector(LocalCm), Escala));
	}

	/** Cilindro entre dois pontos em cm (raio em metros). */
	void PaisHasteCm(AMundoFlor* M, UMaterialInterface* Mat, const FVector& A, const FVector& B, float Raio, bool bSombra)
	{
		const FVector D = B - A;
		const float L = D.Size();
		if (L < 0.5f) return;
		const FRotator Giro = FRotationMatrix::MakeFromZ(D / L).Rotator();
		M->Grupo(M->MalhaBasica(1), Mat, bSombra ? TEXT("pais-haste") : TEXT("pais-haste-ss"), false, bSombra)
			->AddInstance(FTransform(Giro, (A + B) * 0.5f, FVector(Raio * 2.f, Raio * 2.f, L / 100.f)));
	}

	/** Cilindro entre dois pontos em metros (Unity). */
	void PaisHaste(AMundoFlor* M, UMaterialInterface* Mat, const FVector& A, const FVector& B, float Raio, bool bSombra)
	{
		PaisHasteCm(M, Mat, PaisU(A.X, A.Y, A.Z), PaisU(B.X, B.Y, B.Z), Raio, bSombra);
	}

	/** Viga de secao quadrada (Lado em metros) entre dois pontos em cm. */
	void PaisVigaCm(AMundoFlor* M, UMaterialInterface* Mat, const FVector& A, const FVector& B, float Lado, bool bSombra)
	{
		const FVector D = B - A;
		const float L = D.Size();
		if (L < 0.5f) return;
		const FRotator Giro = FRotationMatrix::MakeFromX(D / L).Rotator();
		M->Grupo(M->MalhaBasica(0), Mat, bSombra ? TEXT("pais") : TEXT("pais-ss"), false, bSombra)
			->AddInstance(FTransform(Giro, (A + B) * 0.5f, FVector(L / 100.f, Lado, Lado)));
	}

	/** Ponto de um fio com barriga (parabola) entre A e B, em cm. */
	FVector PaisPontoFio(const FVector& A, const FVector& B, float Flecha, float Frac)
	{
		return FMath::Lerp(A, B, Frac) - FVector(0.f, 0.f, Flecha * 100.f * 4.f * Frac * (1.f - Frac));
	}

	/** Fio fino sem sombra entre dois pontos (cm), em segmentos retos. */
	void PaisFio(AMundoFlor* M, UMaterialInterface* Mat, const FVector& A, const FVector& B, float Flecha, float Raio, int32 Segmentos)
	{
		FVector Ant = A;
		for (int32 i = 1; i <= Segmentos; i++)
		{
			const FVector P = PaisPontoFio(A, B, Flecha, static_cast<float>(i) / Segmentos);
			PaisHasteCm(M, Mat, Ant, P, Raio, false);
			Ant = P;
		}
	}

	/** Copa de uma esfera (sombra ligada, sem colisao). Pos e Tam em metros. */
	void PaisBola(AMundoFlor* M, const TCHAR* Tom, const FVector& Pos, const FVector& Tam)
	{
		M->Grupo(M->MalhaBasica(2), M->Cor(Tom, 0.95f), TEXT("pais-copa"), false, true)
			->AddInstance(FTransform(FRotator::ZeroRotator, PaisU(Pos.X, Pos.Y, Pos.Z), AMundoFlor::UT(Tam.X, Tam.Y, Tam.Z)));
	}

	TArray<FString> PaisFloresCanteiro(int32 Qual)
	{
		switch (Qual % 5)
		{
		case 0: return { TEXT("hortensia"), TEXT("azaleia"), TEXT("hortensia") };
		case 1: return { TEXT("geranio"), TEXT("petunia"), TEXT("amor_perfeito") };
		case 2: return { TEXT("margarida"), TEXT("lavanda"), TEXT("onze_horas") };
		case 3: return { TEXT("begonia"), TEXT("kalanchoe"), TEXT("gerbera") };
		default: return { TEXT("rosa"), TEXT("lantana"), TEXT("cravina") };
		}
	}

	// ======================= arvores =======================

	/** Planta uma arvore com tronco (colisao), galhos e copa; devolve o topo da copa (cm) para os passaros. */
	FVector PaisArvore(AMundoFlor* M, FRandomStream& R, float X, float Z, EPaisArvore Tipo, float Escala)
	{
		UMaterialInterface* Casca = M->Cor(TEXT("#5a4632"), 0.95f);

		if (Tipo == EPaisArvore::Ipe)
		{
			// Ipe florido (amarelo, rosa, roxo ou branco), tronco torto, copa rala e tapete de flores no chao.
			const TCHAR* Floridas[] = { TEXT("#f2c12e"), TEXT("#e86fa6"), TEXT("#9a5cc6"), TEXT("#f7f3f0"), TEXT("#f2c12e") };
			const TCHAR* Flor = Floridas[R.RandHelper(UE_ARRAY_COUNT(Floridas))];
			UMaterialInterface* CascaIpe = M->Cor(TEXT("#6b5d50"), 0.95f);
			const float H = R.FRandRange(7.f, 11.f) * Escala;
			const FVector Garfo(X + R.FRandRange(-0.5f, 0.5f), H * 0.5f, Z + R.FRandRange(-0.5f, 0.5f));
			M->Tubo(PaisU(X, 0.f, Z), PaisU(Garfo.X, Garfo.Y, Garfo.Z), 0.16f * Escala, CascaIpe, true);
			const float A0 = R.FRandRange(0.f, 2.f * UE_PI);
			for (int32 g = 0; g < 4; g++)
			{
				const float Ang = A0 + g * 0.5f * UE_PI + R.FRandRange(-0.3f, 0.3f);
				const float Alc = H * R.FRandRange(0.25f, 0.33f);
				const FVector Ponta(Garfo.X + FMath::Cos(Ang) * Alc, H * R.FRandRange(0.72f, 0.82f), Garfo.Z + FMath::Sin(Ang) * Alc);
				PaisHaste(M, CascaIpe, Garfo, Ponta, 0.06f * Escala, true);
				const float D = H * R.FRandRange(0.28f, 0.36f);
				PaisBola(M, Flor, Ponta + FVector(0.f, D * 0.1f, 0.f), FVector(D, D * 0.7f, D));
			}
			PaisBola(M, Flor, Garfo + FVector(0.f, H * 0.32f, 0.f), FVector(H * 0.38f, H * 0.28f, H * 0.38f));
			UInstancedStaticMeshComponent* Petalas = M->Grupo(M->MalhaBasica(0), M->Cor(Flor, 0.9f), TEXT("pais-ss"), false, false);
			for (int32 p = 0; p < 40; p++)
			{
				const float Ang = R.FRandRange(0.f, 2.f * UE_PI), Dist = FMath::Sqrt(R.FRand()) * H * 0.4f;
				Petalas->AddInstance(FTransform(FRotator(0.f, R.FRandRange(0.f, 90.f), 0.f), PaisU(X + FMath::Cos(Ang) * Dist, 0.003f, Z + FMath::Sin(Ang) * Dist), FVector(0.1f, 0.12f, 0.004f)));
			}
			return PaisU(Garfo.X, H * 0.96f, Garfo.Z);
		}

		if (Tipo == EPaisArvore::Araucaria)
		{
			// Araucaria: tronco reto e alto, galhos que saem quase na horizontal e levantam na ponta (taca).
			UMaterialInterface* CascaA = M->Cor(TEXT("#5e4a3a"), 0.95f);
			const float H = R.FRandRange(13.f, 19.f) * Escala;
			M->Tubo(PaisU(X, 0.f, Z), PaisU(X, H, Z), 0.22f * Escala + 0.06f, CascaA, true);
			const int32 NG = 9;
			for (int32 g = 0; g < NG; g++)
			{
				const float Ang = g * 2.f * UE_PI / NG + R.FRandRange(-0.2f, 0.2f);
				const float Alc = R.FRandRange(3.f, 4.4f) * Escala;
				const float YBase = H - R.FRandRange(1.2f, 3.2f) * Escala;
				const FVector Ponta(X + FMath::Cos(Ang) * Alc, H - R.FRandRange(-0.2f, 0.5f) * Escala, Z + FMath::Sin(Ang) * Alc);
				const FVector Meio(X + FMath::Cos(Ang) * Alc * 0.6f, YBase + (Ponta.Y - YBase) * 0.3f, Z + FMath::Sin(Ang) * Alc * 0.6f);
				PaisHaste(M, CascaA, FVector(X, YBase, Z), Meio, 0.07f * Escala, true);
				PaisHaste(M, CascaA, Meio, Ponta, 0.05f * Escala, true);
				PaisBola(M, (g % 2) ? TEXT("#2e5b2a") : TEXT("#3a6b30"), Ponta + FVector(0.f, 0.15f, 0.f), FVector(2.3f, 0.75f, 2.3f) * Escala);
			}
			PaisBola(M, TEXT("#355f2c"), FVector(X, H + 0.25f, Z), FVector(3.f, 0.9f, 3.f) * Escala);
			return PaisU(X, H + 0.75f, Z);
		}

		if (Tipo == EPaisArvore::Pinheiro)
		{
			// Pinus: cones empilhados.
			const float H = R.FRandRange(9.f, 15.f) * Escala;
			M->Tubo(PaisU(X, 0.f, Z), PaisU(X, H * 0.9f, Z), 0.17f * Escala, Casca, true);
			for (int32 k = 0; k < 4; k++)
			{
				const float Hc = H * 0.36f, Y0 = H * (0.24f + 0.17f * k), Dc = H * (0.42f - 0.08f * k);
				M->Grupo(M->MalhaBasica(3), M->Cor(k % 2 ? TEXT("#2d5a35") : TEXT("#36643a"), 0.95f), TEXT("pais-copa"), false, true)
					->AddInstance(FTransform(FRotator(0.f, R.FRandRange(0.f, 90.f), 0.f), PaisU(X, Y0 + Hc * 0.5f, Z), AMundoFlor::UT(Dc, Hc, Dc)));
			}
			return PaisU(X, H * 1.1f, Z);
		}

		if (Tipo == EPaisArvore::Jeriva)
		{
			// Jeriva (palmeira tipica do RS): tronco cinza e folhas compridas que arqueiam para baixo.
			const float H = R.FRandRange(6.f, 9.f) * Escala;
			const FVector Topo(X + R.FRandRange(-0.4f, 0.4f), H, Z + R.FRandRange(-0.4f, 0.4f));
			M->Tubo(PaisU(X, 0.f, Z), PaisU(Topo.X, Topo.Y, Topo.Z), 0.15f, M->Cor(TEXT("#8d8a80"), 0.9f), true);
			const FVector TopoCm = PaisU(Topo.X, Topo.Y, Topo.Z);
			const int32 NF = 11;
			const float L1 = 150.f * Escala, L2 = 190.f * Escala;
			for (int32 f = 0; f < NF; f++)
			{
				const float Rumo = f * 360.f / NF + R.FRandRange(-12.f, 12.f);
				const FRotator G1(R.FRandRange(15.f, 40.f), Rumo, 0.f), G2(-R.FRandRange(25.f, 55.f), Rumo, 0.f);
				const FVector P1 = TopoCm + G1.Vector() * L1;
				UInstancedStaticMeshComponent* G = M->Grupo(M->MalhaBasica(0), M->Cor(f % 2 ? TEXT("#4f8a3a") : TEXT("#5c9a42"), 0.9f), TEXT("pais-copa"), false, true);
				G->AddInstance(FTransform(G1, TopoCm + G1.Vector() * L1 * 0.5f, FVector(L1 / 100.f, 0.45f, 0.03f)));
				G->AddInstance(FTransform(G2, P1 + G2.Vector() * L2 * 0.5f, FVector(L2 / 100.f, 0.4f, 0.025f)));
			}
			UInstancedStaticMeshComponent* Coquinhos = M->Grupo(M->MalhaBasica(2), M->Cor(TEXT("#f0a020"), 0.6f), TEXT("pais-ss"), false, false);
			for (int32 c = 0; c < 6; c++)
				Coquinhos->AddInstance(FTransform(FRotator::ZeroRotator, TopoCm + FVector(R.FRandRange(-25.f, 25.f), R.FRandRange(-25.f, 25.f), -R.FRandRange(30.f, 60.f)), FVector(0.14f)));
			return TopoCm + FVector(0.f, 0.f, 120.f);
		}

		if (Tipo == EPaisArvore::Bergamoteira)
		{
			// Bergamoteira de quintal: copa redonda e escura cheia de bergamotas.
			const float H = R.FRandRange(3.f, 4.2f) * Escala;
			M->Tubo(PaisU(X, 0.f, Z), PaisU(X, H * 0.35f, Z), 0.09f, Casca, true);
			const FVector Centro(X, H * 0.6f, Z);
			const FVector Raios(H * 0.4f, H * 0.33f, H * 0.4f);
			PaisBola(M, TEXT("#2f6b2a"), Centro, Raios * 2.f);
			PaisBola(M, TEXT("#3d7a32"), Centro + FVector(H * 0.22f, H * 0.12f, 0.1f), Raios * 1.3f);
			PaisBola(M, TEXT("#3d7a32"), Centro + FVector(-H * 0.18f, H * 0.08f, -H * 0.15f), Raios * 1.2f);
			UInstancedStaticMeshComponent* Frutas = M->Grupo(M->MalhaBasica(2), M->Cor(TEXT("#f28c18"), 0.6f), TEXT("pais-ss"), false, false);
			for (int32 f = 0; f < 18; f++)
			{
				const float Ang = R.FRandRange(0.f, 2.f * UE_PI), Vert = R.FRandRange(-0.5f, 0.8f);
				const float Hor = FMath::Sqrt(FMath::Max(0.f, 1.f - Vert * Vert));
				const FVector P(Centro.X + FMath::Cos(Ang) * Hor * Raios.X * 1.02f, Centro.Y + Vert * Raios.Y * 1.02f, Centro.Z + FMath::Sin(Ang) * Hor * Raios.Z * 1.02f);
				Frutas->AddInstance(FTransform(FRotator::ZeroRotator, PaisU(P.X, P.Y, P.Z), FVector(0.1f)));
			}
			return PaisU(X, Centro.Y + Raios.Y + 0.05f, Z);
		}

		if (Tipo == EPaisArvore::Reseda)
		{
			// Reseda (extremosa) de calcada: varios troncos finos e copa rosa/lilas.
			const TCHAR* Tons[] = { TEXT("#e27fb8"), TEXT("#b07fd6"), TEXT("#f4a6c8") };
			const TCHAR* Tom = Tons[R.RandHelper(UE_ARRAY_COUNT(Tons))];
			UMaterialInterface* CascaR = M->Cor(TEXT("#8a7a6a"), 0.9f);
			const float H = R.FRandRange(4.f, 5.5f) * Escala;
			M->Tubo(PaisU(X, 0.f, Z), PaisU(X, H * 0.5f, Z), 0.07f, CascaR, true);
			for (int32 t = 0; t < 3; t++)
			{
				const float Ang = t * 2.1f + R.FRand();
				PaisHaste(M, CascaR, FVector(X, 0.3f, Z), FVector(X + FMath::Cos(Ang) * 0.5f * Escala, H * 0.58f, Z + FMath::Sin(Ang) * 0.5f * Escala), 0.045f, true);
			}
			for (int32 b = 0; b < 4; b++)
			{
				const float Ang = b * 0.5f * UE_PI + R.FRandRange(-0.3f, 0.3f);
				const float D = H * R.FRandRange(0.32f, 0.42f);
				PaisBola(M, b == 3 ? TEXT("#5a9a34") : Tom, FVector(X + FMath::Cos(Ang) * H * 0.13f, H * R.FRandRange(0.66f, 0.8f), Z + FMath::Sin(Ang) * H * 0.13f), FVector(D, D * 0.75f, D));
			}
			return PaisU(X, H * 0.95f, Z);
		}

		// Folhosa (arvore comum): tronco, 3 ou 4 galhos e copa de varias bolas em tons de verde.
		const float H = R.FRandRange(6.f, 10.f) * Escala;
		const float Rt = 0.11f + H * 0.012f;
		M->Tubo(PaisU(X, 0.f, Z), PaisU(X, H * 0.45f, Z), Rt, Casca, true);
		PaisBola(M, PAIS_VERDES[R.RandHelper(PAIS_N_VERDES)], FVector(X, H * 0.74f, Z), FVector(H * 0.55f, H * 0.46f, H * 0.55f));
		const int32 NG = 3 + R.RandHelper(2);
		const float A0 = R.FRandRange(0.f, 2.f * UE_PI);
		for (int32 g = 0; g < NG; g++)
		{
			const float Ang = A0 + g * 2.f * UE_PI / NG + R.FRandRange(-0.35f, 0.35f);
			const float Alc = H * R.FRandRange(0.2f, 0.27f);
			const FVector Ponta(X + FMath::Cos(Ang) * Alc, H * R.FRandRange(0.62f, 0.72f), Z + FMath::Sin(Ang) * Alc);
			PaisHaste(M, Casca, FVector(X, H * 0.4f, Z), Ponta, Rt * 0.45f, true);
			const float D = H * R.FRandRange(0.32f, 0.42f);
			PaisBola(M, PAIS_VERDES[R.RandHelper(PAIS_N_VERDES)], Ponta + FVector(0.f, D * 0.15f, 0.f), FVector(D, D * 0.82f, D));
		}
		PaisBola(M, PAIS_VERDES[R.RandHelper(PAIS_N_VERDES)], FVector(X + R.FRandRange(-0.4f, 0.4f), H * 0.9f, Z + R.FRandRange(-0.4f, 0.4f)), FVector(H * 0.34f, H * 0.28f, H * 0.34f));
		return PaisU(X, H * 1.05f, Z);
	}

	/** Araucaria distante (nas coxilhas): so silhueta, sem sombra, barata. Y0 = chao do morro. */
	void PaisAraucariaLonge(AMundoFlor* M, FRandomStream& R, float X, float Y0, float Z)
	{
		const float H = R.FRandRange(13.f, 20.f), D = R.FRandRange(7.f, 10.f);
		UMaterialInterface* Copa = M->Cor(R.FRand() < 0.5f ? TEXT("#2f5a2b") : TEXT("#3a6630"), 0.95f);
		PaisPecaGirada(M, 1, M->Cor(TEXT("#4e3f33"), 0.95f), FVector(X, Y0 + H * 0.5f, Z), FVector(0.5f, H, 0.5f), FRotator::ZeroRotator, false);
		// Taca de galhos (cone de ponta para baixo) e dois pratos de folhagem no alto.
		PaisPecaGirada(M, 3, Copa, FVector(X, Y0 + H - 1.2f, Z), FVector(D, 2.4f, D), FRotator(180.f, 0.f, 0.f), false);
		PaisPecaGirada(M, 1, Copa, FVector(X, Y0 + H + 0.2f, Z), FVector(D * 1.05f, 0.9f, D * 1.05f), FRotator::ZeroRotator, false);
		PaisPecaGirada(M, 1, Copa, FVector(X, Y0 + H + 0.8f, Z), FVector(D * 0.7f, 0.7f, D * 0.7f), FRotator::ZeroRotator, false);
	}

	// ======================= bichos e objetos de rua =======================

	/** Vira-lata caramelo deitado (Pos = chao, cm). */
	void PaisCachorro(AMundoFlor* M, const FVector& Pos, float Yaw)
	{
		const FQuat Q(FRotator(0.f, Yaw, 0.f));
		const FRotator Reto = FRotator::ZeroRotator;
		UMaterialInterface* Pelo = M->Cor(TEXT("#c68642"), 0.95f);
		UMaterialInterface* Escuro = M->Cor(TEXT("#7a4a24"), 0.95f);
		UMaterialInterface* Preto = M->Cor(TEXT("#1a1a1a"), 0.5f);
		PaisParte(M, 2, Pelo, Pos, Q, FVector(0.f, 0.f, 16.f), FVector(0.72f, 0.34f, 0.3f), Reto);
		PaisParte(M, 2, Pelo, Pos, Q, FVector(38.f, 0.f, 26.f), FVector(0.24f, 0.22f, 0.22f), Reto);
		PaisParte(M, 2, Pelo, Pos, Q, FVector(52.f, 0.f, 22.f), FVector(0.14f, 0.1f, 0.09f), Reto);
		PaisParte(M, 2, Preto, Pos, Q, FVector(59.f, 0.f, 24.f), FVector(0.04f, 0.04f, 0.035f), Reto);
		for (float Lado : { -1.f, 1.f })
		{
			PaisParte(M, 2, Escuro, Pos, Q, FVector(34.f, Lado * 10.f, 34.f), FVector(0.06f, 0.1f, 0.15f), FRotator(0.f, 0.f, Lado * 25.f));
			PaisParte(M, 2, Pelo, Pos, Q, FVector(30.f, Lado * 9.f, 5.f), FVector(0.3f, 0.08f, 0.08f), Reto);
			PaisParte(M, 2, Preto, Pos, Q, FVector(46.f, Lado * 6.f, 31.f), FVector(0.03f, 0.03f, 0.03f), Reto);
		}
		PaisParte(M, 1, Pelo, Pos, Q, FVector(-42.f, 6.f, 12.f), FVector(0.05f, 0.05f, 0.3f), FRotator(70.f, 20.f, 0.f));
	}

	/** Gato deitado em "pao" (Pos = onde ele apoia, cm). */
	void PaisGato(AMundoFlor* M, const FVector& Pos, float Yaw, const TCHAR* Tom)
	{
		const FQuat Q(FRotator(0.f, Yaw, 0.f));
		const FRotator Reto = FRotator::ZeroRotator;
		UMaterialInterface* Pelo = M->Cor(Tom, 0.95f);
		UMaterialInterface* Olho = M->Cor(TEXT("#7cb342"), 0.3f);
		PaisParte(M, 2, Pelo, Pos, Q, FVector(0.f, 0.f, 10.f), FVector(0.38f, 0.2f, 0.2f), Reto);
		PaisParte(M, 2, Pelo, Pos, Q, FVector(17.f, 0.f, 20.f), FVector(0.15f, 0.15f, 0.14f), Reto);
		for (float Lado : { -1.f, 1.f })
		{
			PaisParte(M, 3, Pelo, Pos, Q, FVector(17.f, Lado * 4.5f, 28.5f), FVector(0.05f, 0.05f, 0.07f), Reto);
			PaisParte(M, 2, Olho, Pos, Q, FVector(23.5f, Lado * 3.f, 22.f), FVector(0.025f, 0.025f, 0.02f), Reto);
		}
		PaisParte(M, 1, Pelo, Pos, Q, FVector(-4.f, 10.f, 4.f), FVector(0.035f, 0.035f, 0.3f), FRotator(90.f, 0.f, 0.f));
	}

	/** Quero-quero (simbolo do RS) parado no campo. */
	void PaisQueroQuero(AMundoFlor* M, const FVector& Pos, float Yaw)
	{
		const FQuat Q(FRotator(0.f, Yaw, 0.f));
		const FRotator Reto = FRotator::ZeroRotator;
		UMaterialInterface* Cinza = M->Cor(TEXT("#8d877a"), 0.9f);
		UMaterialInterface* Preto = M->Cor(TEXT("#1e1e1e"), 0.6f);
		UMaterialInterface* Branco = M->Cor(TEXT("#f2f2ee"), 0.9f);
		UMaterialInterface* Perna = M->Cor(TEXT("#c0505a"), 0.6f);
		PaisParte(M, 2, Cinza, Pos, Q, FVector(0.f, 0.f, 30.f), FVector(0.26f, 0.11f, 0.12f), Reto);
		PaisParte(M, 2, Branco, Pos, Q, FVector(1.f, 0.f, 26.f), FVector(0.18f, 0.1f, 0.07f), Reto);
		PaisParte(M, 2, Preto, Pos, Q, FVector(10.f, 0.f, 32.f), FVector(0.08f, 0.08f, 0.07f), Reto);
		PaisParte(M, 2, Cinza, Pos, Q, FVector(13.f, 0.f, 39.f), FVector(0.08f, 0.07f, 0.07f), Reto);
		PaisParte(M, 0, Perna, Pos, Q, FVector(19.f, 0.f, 38.5f), FVector(0.05f, 0.012f, 0.012f), Reto);
		PaisParte(M, 1, Preto, Pos, Q, FVector(9.f, 0.f, 44.f), FVector(0.012f, 0.012f, 0.09f), FRotator(55.f, 0.f, 0.f));
		for (float Lado : { -1.f, 1.f })
			PaisParte(M, 1, Perna, Pos, Q, FVector(0.f, Lado * 3.f, 12.f), FVector(0.012f, 0.012f, 0.24f), Reto);
	}

	/** Bicicleta encostada (Inclina em graus, para o lado de +y local). */
	void PaisBicicleta(AMundoFlor* M, const FVector& BaseCm, float Yaw, float Inclina, const TCHAR* Tom)
	{
		const FQuat Q = FQuat(FRotator(0.f, Yaw, 0.f)) * FQuat(FRotator(0.f, 0.f, Inclina));
		const FRotator Roda(0.f, 0.f, 90.f);
		const FRotator Reto = FRotator::ZeroRotator;
		UMaterialInterface* Quadro = M->Cor(Tom, 0.4f, 0.3f);
		UMaterialInterface* Pneu = M->Cor(TEXT("#1b1b1b"), 0.9f);
		UMaterialInterface* Metal = M->Cor(TEXT("#c8c8c8"), 0.3f, 0.9f);
		for (float Fx : { -52.f, 52.f })
		{
			PaisParte(M, 1, Pneu, BaseCm, Q, FVector(Fx, 0.f, 33.f), FVector(0.66f, 0.66f, 0.04f), Roda);
			PaisParte(M, 1, Metal, BaseCm, Q, FVector(Fx, 0.f, 33.f), FVector(0.54f, 0.54f, 0.045f), Roda);
		}
		const FVector Movimento(0.f, 0.f, 30.f), Selim(-12.f, 0.f, 82.f), Guidao(40.f, 0.f, 82.f), Garfo(44.f, 0.f, 62.f), Tras(-52.f, 0.f, 33.f), Frente(52.f, 0.f, 33.f);
		const FVector Ligacoes[][2] = {
			{ Movimento, Selim }, { Selim, Guidao }, { Movimento, Garfo }, { Garfo, Frente }, { Guidao, Garfo },
			{ Movimento, Tras }, { Selim, Tras }, { Guidao, FVector(36.f, 0.f, 100.f) }, { FVector(36.f, -26.f, 100.f), FVector(36.f, 26.f, 100.f) },
		};
		for (const auto& Par : Ligacoes)
			PaisHasteCm(M, Quadro, BaseCm + Q.RotateVector(Par[0]), BaseCm + Q.RotateVector(Par[1]), 0.016f, false);
		PaisParte(M, 0, Pneu, BaseCm, Q, FVector(-14.f, 0.f, 88.f), FVector(0.26f, 0.13f, 0.06f), Reto);
		// Cestinha de vime na frente.
		PaisParte(M, 0, M->Cor(TEXT("#c8a46a"), 0.9f), BaseCm, Q, FVector(58.f, 0.f, 92.f), FVector(0.26f, 0.34f, 0.2f), Reto);
	}

	/** Banco de praca (Frente: +1 quem senta olha para +z; ou para +x se o banco corre em z). */
	void PaisBanco(AMundoFlor* M, float X, float Z, bool bAoLongoDeX, float Frente)
	{
		UMaterialInterface* Madeira = M->Cor(TEXT("#a0703c"), 0.8f);
		UMaterialInterface* Ferro = M->Cor(TEXT("#2f3336"), 0.5f, 0.6f);
		const float L = 1.8f;
		if (bAoLongoDeX)
		{
			M->Caixa(X, 0.45f, Z, L, 0.06f, 0.45f, Madeira, TEXT("Banco"));
			PaisPeca(M, 0, Madeira, FVector(X, 0.78f, Z - Frente * 0.22f), FVector(L, 0.32f, 0.05f));
			for (float Lado : { -0.75f, 0.75f }) PaisPeca(M, 0, Ferro, FVector(X + Lado, 0.4f, Z - Frente * 0.05f), FVector(0.06f, 0.8f, 0.5f));
		}
		else
		{
			M->Caixa(X, 0.45f, Z, 0.45f, 0.06f, L, Madeira, TEXT("Banco"));
			PaisPeca(M, 0, Madeira, FVector(X - Frente * 0.22f, 0.78f, Z), FVector(0.05f, 0.32f, L));
			for (float Lado : { -0.75f, 0.75f }) PaisPeca(M, 0, Ferro, FVector(X - Frente * 0.05f, 0.4f, Z + Lado), FVector(0.5f, 0.8f, 0.06f));
		}
	}

	void PaisLixeira(AMundoFlor* M, float X, float Z)
	{
		M->Tubo(PaisU(X, 0.f, Z), PaisU(X, 1.05f, Z), 0.03f, M->Cor(TEXT("#3b3f42"), 0.5f, 0.5f), true);
		PaisPeca(M, 1, M->Cor(TEXT("#e67e22"), 0.6f), FVector(X + 0.24f, 0.82f, Z), FVector(0.42f, 0.5f, 0.42f));
	}

	/** Placa de velocidade maxima: Olha = +1 a placa olha para +x (para quem vem de +x), -1 para -x. */
	void PaisPlacaVelocidade(AMundoFlor* M, float X, float Z, float Olha)
	{
		M->Tubo(PaisU(X, 0.f, Z), PaisU(X, 2.5f, Z), 0.035f, M->Cor(TEXT("#8a8d90"), 0.5f, 0.6f), true);
		const FRotator Disco(0.f, 0.f, 90.f);   // cilindro deitado: eixo ao longo do x da Unity
		M->Grupo(M->MalhaBasica(1), M->Cor(TEXT("#d0312d"), 0.6f), TEXT("pais-ss"), false, false)
			->AddInstance(FTransform(Disco, PaisU(X + Olha * 0.05f, 2.3f, Z), FVector(0.62f, 0.62f, 0.03f)));
		M->Grupo(M->MalhaBasica(1), M->Cor(TEXT("#fafafa"), 0.6f), TEXT("pais-ss"), false, false)
			->AddInstance(FTransform(Disco, PaisU(X + Olha * 0.07f, 2.3f, Z), FVector(0.48f, 0.48f, 0.03f)));
		M->Texto(TEXT("40"), PaisU(X + Olha * 0.09f, 2.3f, Z), Olha > 0.f ? 90.f : -90.f, 26.f, FColor(20, 20, 20));
	}

	/** Abrigo de onibus no fundo da calcada do lado da loja (ZFundo = z do vidro de tras). */
	void PaisPontoOnibus(AMundoFlor* M, float X, float ZFundo)
	{
		UMaterialInterface* Verde = M->Cor(TEXT("#2e7d5b"), 0.5f, 0.4f);
		for (float Lado : { -1.75f, 1.75f }) M->Caixa(X + Lado, 1.25f, ZFundo, 0.1f, 2.5f, 0.1f, Verde, TEXT("Ponto de onibus"));
		PaisPeca(M, 0, Verde, FVector(X, 2.52f, ZFundo + 0.8f), FVector(3.9f, 0.08f, 1.9f));
		M->Grupo(M->MalhaBasica(0), M->Filme(TEXT("#cfe8f0"), 0.3f), TEXT("pais-vidro"), true, false)
			->AddInstance(FTransform(FRotator::ZeroRotator, PaisU(X, 1.25f, ZFundo), AMundoFlor::UT(3.4f, 1.8f, 0.03f)));
		// Painel lateral com cartaz de flores e banco.
		PaisPeca(M, 0, M->Cor(TEXT("#fdf2f6"), 0.6f), FVector(X + 1.75f, 1.3f, ZFundo + 0.65f), FVector(0.06f, 1.7f, 1.2f));
		M->Texto(TEXT("FLORES FRESCAS"), PaisU(X + 1.79f, 1.5f, ZFundo + 0.65f), 90.f, 11.f, FColor(226, 71, 126));
		M->Texto(TEXT("FLORES FRESCAS"), PaisU(X + 1.71f, 1.5f, ZFundo + 0.65f), -90.f, 11.f, FColor(226, 71, 126));
		M->Caixa(X, 0.45f, ZFundo + 0.35f, 2.6f, 0.06f, 0.4f, M->Cor(TEXT("#a0703c"), 0.8f), TEXT("Banco do ponto de onibus"));
		// Placa do ponto na beira da calcada.
		const float XP = X + 2.4f, ZP = 19.85f;
		M->Tubo(PaisU(XP, 0.f, ZP), PaisU(XP, 2.6f, ZP), 0.03f, M->Cor(TEXT("#8a8d90"), 0.5f, 0.6f), true);
		PaisPeca(M, 0, M->Cor(TEXT("#1f5f9e"), 0.6f), FVector(XP, 2.42f, ZP), FVector(0.55f, 0.42f, 0.04f));
		M->Texto(TEXT("ONIBUS"), PaisU(XP, 2.42f, ZP + 0.03f), 0.f, 10.f, FColor::White);
		M->Texto(TEXT("ONIBUS"), PaisU(XP, 2.42f, ZP - 0.03f), 180.f, 10.f, FColor::White);
	}

	/** Cerca de madeira de postes e duas travessas (linha reta em x ou em z), com colisao. */
	void PaisCerca(AMundoFlor* M, float X0, float Z0, float X1, float Z1)
	{
		UMaterialInterface* Madeira = M->Cor(TEXT("#8a6544"), 0.9f);
		const bool bEmX = FMath::Abs(X1 - X0) > FMath::Abs(Z1 - Z0);
		const float L = bEmX ? FMath::Abs(X1 - X0) : FMath::Abs(Z1 - Z0);
		const int32 N = FMath::Max(1, FMath::RoundToInt(L / 2.4f));
		for (int32 i = 0; i <= N; i++)
		{
			const float F = static_cast<float>(i) / N;
			M->Caixa(FMath::Lerp(X0, X1, F), 0.62f, FMath::Lerp(Z0, Z1, F), 0.12f, 1.24f, 0.12f, Madeira);
		}
		for (float Y : { 0.45f, 1.0f })
			M->Caixa((X0 + X1) * 0.5f, Y, (Z0 + Z1) * 0.5f, bEmX ? L : 0.05f, 0.11f, bEmX ? 0.05f : L, Madeira);
	}

	/** Cerca viva (com colisao) em linha reta, com bolinhas por cima para nao parecer uma caixa. */
	void PaisCercaViva(AMundoFlor* M, float X0, float Z0, float X1, float Z1, float Alt)
	{
		const bool bEmX = FMath::Abs(X1 - X0) > FMath::Abs(Z1 - Z0);
		const float L = bEmX ? FMath::Abs(X1 - X0) : FMath::Abs(Z1 - Z0);
		if (L < 0.3f) return;
		M->Caixa((X0 + X1) * 0.5f, Alt * 0.5f, (Z0 + Z1) * 0.5f, bEmX ? L : 0.6f, Alt, bEmX ? 0.6f : L, M->Cor(TEXT("#3f7a33"), 0.95f));
		const int32 N = FMath::Max(1, FMath::FloorToInt(L / 1.1f));
		for (int32 i = 0; i < N; i++)
		{
			const float F = (i + 0.5f) / N;
			PaisPeca(M, 2, M->Cor(i % 2 ? TEXT("#4a8a3a") : TEXT("#3f7a33"), 0.95f), FVector(FMath::Lerp(X0, X1, F), Alt - 0.02f, FMath::Lerp(Z0, Z1, F)), FVector(bEmX ? 1.1f : 0.66f, 0.36f, bEmX ? 0.66f : 1.1f));
		}
	}

	// ======================= carros =======================

	/** Peca de carro em cm e escala da Unreal (frente em +X). Mat: 0 pintura, 1 vidro, 2 pneu, 3 farol, 4 lanterna, 5 metal. */
	struct FPaisPecaCarro
	{
		int32 Malha;
		int32 Mat;
		FVector Pos;
		FRotator Giro;
		FVector Tam;
		bool bSombra;
	};

	/** Carrinho arredondado de brinquedo: carroceria e capota de esferas achatadas, rodas de cilindro. */
	void PaisPecasCarro(TArray<FPaisPecaCarro>& P)
	{
		const FRotator Reto = FRotator::ZeroRotator;
		const FRotator Roda(0.f, 0.f, 90.f);
		P.Add({ 2, 0, FVector(0.f, 0.f, 62.f), Reto, FVector(4.0f, 1.72f, 0.9f), true });
		P.Add({ 2, 1, FVector(-25.f, 0.f, 110.f), Reto, FVector(2.3f, 1.5f, 0.95f), true });
		P.Add({ 2, 0, FVector(-30.f, 0.f, 140.f), Reto, FVector(1.9f, 1.46f, 0.5f), true });
		for (float Fx : { 125.f, -125.f })
			for (float Fy : { 78.f, -78.f })
			{
				P.Add({ 1, 2, FVector(Fx, Fy, 31.f), Roda, FVector(0.62f, 0.62f, 0.24f), false });
				P.Add({ 1, 5, FVector(Fx, Fy * 1.16f, 31.f), Roda, FVector(0.32f, 0.32f, 0.02f), false });
			}
		for (float Fy : { 50.f, -50.f })
		{
			P.Add({ 2, 3, FVector(158.f, Fy, 72.f), Reto, FVector(0.14f, 0.24f, 0.14f), false });
			P.Add({ 2, 4, FVector(-160.f, Fy, 76.f), Reto, FVector(0.08f, 0.24f, 0.1f), false });
		}
		for (float Fx : { 176.f, -176.f }) P.Add({ 0, 5, FVector(Fx, 0.f, 40.f), Reto, FVector(0.14f, 1.55f, 0.14f), false });
	}

	// ======================= casas e lotes =======================

	/** O que as funcoes do bairro compartilham. */
	struct FPaisKit
	{
		AMundoFlor* M = nullptr;
		UMaterialInterface* Vidro = nullptr;          // janelas que acendem a noite
		UMaterialInterface* VidroApagado = nullptr;   // janelas sempre apagadas
		UMaterialInterface* Lampada = nullptr;        // arandelas (acendem a noite)
		TArray<FVector> Cumeeiras;                    // pontos de pouso nos telhados (cm)
		int32 Cachorros = 0;
		int32 Gatos = 0;
	};

	struct FPaisCasa
	{
		float CX = 0.f;            // centro da casa em x
		float Frente = 0.f;        // z da fachada
		float Dir = 1.f;           // +1: fachada olha para +z (lado da loja); -1: olha para -z (outro lado da rua)
		float Larg = 8.5f, Prof = 7.5f, Alt = 3.f;
		FString Parede, Telhado, Detalhe;
		bool bEnxaimel = false;
		bool bOitaoNaFrente = false;   // empena virada para a rua (cumeeira ao longo de z)
		bool bVaranda = false;
		bool bChamine = false;
		int32 PortaVao = 1;

		int32 Vaos() const { return Larg > 9.2f ? 4 : 3; }
		float PortaX() const { return -Larg * 0.5f + (PortaVao + 0.5f) * Larg / Vaos(); }
	};

	void PaisJanela(AMundoFlor* M, UMaterialInterface* Vidro, UMaterialInterface* Moldura, UMaterialInterface* Veneziana, float X, float Y, float ZParede, float S, float L, float A)
	{
		PaisDetalhe(M, 0, Moldura, FVector(X, Y, ZParede + S * 0.03f), FVector(L + 0.16f, A + 0.16f, 0.06f));
		PaisDetalhe(M, 0, Vidro, FVector(X, Y, ZParede + S * 0.045f), FVector(L, A, 0.06f));
		// Caixilho em cruz e peitoril.
		PaisDetalhe(M, 0, Moldura, FVector(X, Y, ZParede + S * 0.08f), FVector(0.05f, A, 0.02f));
		PaisDetalhe(M, 0, Moldura, FVector(X, Y + A * 0.12f, ZParede + S * 0.08f), FVector(L, 0.05f, 0.02f));
		PaisDetalhe(M, 0, Moldura, FVector(X, Y - A * 0.5f - 0.1f, ZParede + S * 0.09f), FVector(L + 0.3f, 0.05f, 0.18f));
		if (Veneziana)
			for (float Lado : { -1.f, 1.f })
				PaisDetalhe(M, 0, Veneziana, FVector(X + Lado * (L * 0.75f + 0.1f), Y, ZParede + S * 0.035f), FVector(L * 0.5f, A + 0.1f, 0.05f));
	}

	void PaisPorta(AMundoFlor* M, UMaterialInterface* Porta, UMaterialInterface* Moldura, UMaterialInterface* Vidro, UMaterialInterface* Lampada, float X, float ZParede, float S, bool bDegrau)
	{
		PaisDetalhe(M, 0, Moldura, FVector(X, PAIS_PORTA_A * 0.5f + 0.04f, ZParede + S * 0.03f), FVector(PAIS_PORTA_L + 0.16f, PAIS_PORTA_A + 0.08f, 0.06f));
		PaisDetalhe(M, 0, Porta, FVector(X, PAIS_PORTA_A * 0.5f, ZParede + S * 0.045f), FVector(PAIS_PORTA_L, PAIS_PORTA_A, 0.06f));
		PaisDetalhe(M, 0, Vidro, FVector(X, 1.6f, ZParede + S * 0.08f), FVector(0.42f, 0.5f, 0.02f));
		PaisDetalhe(M, 2, M->Cor(TEXT("#d4af37"), 0.3f, 1.f), FVector(X + PAIS_PORTA_L * 0.36f, 1.0f, ZParede + S * 0.09f), FVector(0.06f, 0.06f, 0.06f));
		// Arandela ao lado da porta (acende a noite).
		if (Lampada) PaisDetalhe(M, 0, Lampada, FVector(X + PAIS_PORTA_L * 0.5f + 0.35f, 2.2f, ZParede + S * 0.08f), FVector(0.14f, 0.22f, 0.12f));
		if (bDegrau) M->Caixa(X, 0.08f, ZParede + S * 0.3f, 1.5f, 0.16f, 0.5f, M->Cor(TEXT("#bdb9b0"), 0.9f));
	}

	/** Casa com telhado de duas aguas a 45 graus (o sotao e um cubo girado; as aguas sao caixas inclinadas). */
	void PaisCasa(FPaisKit& K, const FPaisCasa& C, FRandomStream& R)
	{
		AMundoFlor* M = K.M;
		const float S = C.Dir;
		const float ZC = C.Frente - S * C.Prof * 0.5f;
		const float Q = PAIS_MEIO_RAIZ2;
		const FLinearColor CorParede = AMundoFlor::HexCor(C.Parede);
		FLinearColor CorBarrado = CorParede * 0.78f;
		CorBarrado.A = 1.f;
		FLinearColor CorCumeeira = AMundoFlor::HexCor(C.Telhado) * 0.7f;
		CorCumeeira.A = 1.f;
		UMaterialInterface* Parede = M->CorL(CorParede, 0.9f);
		UMaterialInterface* Telha = M->Cor(C.Telhado, 0.75f);
		UMaterialInterface* Cumeeira = M->CorL(CorCumeeira, 0.75f);
		UMaterialInterface* Detalhe = M->Cor(C.Detalhe, 0.7f);
		UMaterialInterface* Moldura = M->Cor(TEXT("#f4f2ec"), 0.7f);
		UMaterialInterface* Vidro = (K.Vidro && R.FRand() < 0.75f) ? K.Vidro : K.VidroApagado;

		// Paredes (com colisao) e barrado mais escuro embaixo.
		M->Caixa(C.CX, C.Alt * 0.5f, ZC, C.Larg, C.Alt, C.Prof, Parede, TEXT("Casa do vizinho"));
		PaisPeca(M, 0, M->CorL(CorBarrado, 0.9f), FVector(C.CX, 0.2f, ZC), FVector(C.Larg + 0.04f, 0.4f, C.Prof + 0.04f));

		// Telhado: B e o meio vao; a 45 graus a altura da cumeeira tambem e B.
		const float B = (C.bOitaoNaFrente ? C.Larg : C.Prof) * 0.5f;
		const float L = B * PAIS_RAIZ2 + PAIS_BEIRAL;
		const float Sobe = C.Alt + B * 0.5f + Q * PAIS_TELHA_ESP * 0.5f - Q * PAIS_BEIRAL * 0.5f;
		const float Sai = B * 0.5f + Q * PAIS_TELHA_ESP * 0.5f + Q * PAIS_BEIRAL * 0.5f;
		const float Ponta = PAIS_BEIRAL * 0.7f;   // beiral nas empenas
		if (!C.bOitaoNaFrente)
		{
			// Cumeeira ao longo de x: as aguas descem para a rua e para os fundos.
			PaisPecaGirada(M, 0, Parede, FVector(C.CX, C.Alt, ZC), FVector(C.Larg, B * PAIS_RAIZ2, B * PAIS_RAIZ2), FRotator(45.f, 0.f, 0.f), true);
			for (float Agua : { 1.f, -1.f })
				PaisPecaGirada(M, 0, Telha, FVector(C.CX, Sobe, ZC + Agua * Sai), FVector(C.Larg + 2.f * Ponta, PAIS_TELHA_ESP, L), FRotator(-45.f * Agua, 0.f, 0.f), true);
			PaisPecaGirada(M, 0, Cumeeira, FVector(C.CX, C.Alt + B + Q * PAIS_TELHA_ESP, ZC), FVector(C.Larg + 2.f * Ponta + 0.1f, 0.24f, 0.24f), FRotator(45.f, 0.f, 0.f), true);
			for (int32 i = 0; i < 4; i++) K.Cumeeiras.Add(PaisU(C.CX + (i - 1.5f) * C.Larg * 0.22f, C.Alt + B + 0.42f, ZC));
		}
		else
		{
			// Cumeeira ao longo de z: a empena (triangulo) fica virada para a rua.
			PaisPecaGirada(M, 0, Parede, FVector(C.CX, C.Alt, ZC), FVector(B * PAIS_RAIZ2, B * PAIS_RAIZ2, C.Prof), FRotator(0.f, 0.f, 45.f), true);
			for (float Agua : { 1.f, -1.f })
				PaisPecaGirada(M, 0, Telha, FVector(C.CX + Agua * Sai, Sobe, ZC), FVector(L, PAIS_TELHA_ESP, C.Prof + 2.f * Ponta), FRotator(0.f, 0.f, 45.f * Agua), true);
			PaisPecaGirada(M, 0, Cumeeira, FVector(C.CX, C.Alt + B + Q * PAIS_TELHA_ESP, ZC), FVector(0.24f, 0.24f, C.Prof + 2.f * Ponta + 0.1f), FRotator(0.f, 0.f, 45.f), true);
			for (int32 i = 0; i < 4; i++) K.Cumeeiras.Add(PaisU(C.CX, C.Alt + B + 0.42f, ZC + (i - 1.5f) * C.Prof * 0.22f));
		}
		if (C.bChamine)
		{
			// Chamine do fogao a lenha, numa das aguas, passando da cumeeira.
			const float XCh = C.bOitaoNaFrente ? C.CX + B * 0.4f : C.CX + C.Larg * 0.3f;
			const float ZCh = C.bOitaoNaFrente ? ZC - S * C.Prof * 0.25f : ZC - S * B * 0.4f;
			const float Y0 = C.Alt + 0.2f, Y1 = C.Alt + B + 0.8f;
			PaisPeca(M, 0, M->Cor(TEXT("#9c4a2f"), 0.9f), FVector(XCh, (Y0 + Y1) * 0.5f, ZCh), FVector(0.6f, Y1 - Y0, 0.6f));
			PaisPeca(M, 0, M->Cor(TEXT("#bdb9b0"), 0.9f), FVector(XCh, Y1 + 0.04f, ZCh), FVector(0.76f, 0.08f, 0.76f));
		}

		// Fachada: vaos iguais, um com a porta e os outros com janelas (com ou sem venezianas).
		const int32 NV = C.Vaos();
		const float Passo = C.Larg / NV;
		for (int32 i = 0; i < NV; i++)
		{
			const float Xv = C.CX - C.Larg * 0.5f + (i + 0.5f) * Passo;
			if (i == C.PortaVao)
				PaisPorta(M, Detalhe, Moldura, Vidro, K.Lampada, Xv, C.Frente, S, !C.bVaranda);
			else
				PaisJanela(M, Vidro, Moldura, (C.bEnxaimel || R.FRand() < 0.7f) ? Detalhe : nullptr, Xv, PAIS_JANELA_Y, C.Frente, S, PAIS_JANELA_L, PAIS_JANELA_A);
		}
		if (C.bOitaoNaFrente && !C.bEnxaimel)
			PaisJanela(M, Vidro, Moldura, nullptr, C.CX, C.Alt + B * 0.42f, C.Frente, S, 0.6f, 0.6f);
		if (!C.bEnxaimel)
			for (float Lado : { -1.f, 1.f })
			{
				// Uma janela em cada parede lateral.
				const float Xl = C.CX + Lado * C.Larg * 0.5f;
				PaisDetalhe(M, 0, Moldura, FVector(Xl + Lado * 0.03f, PAIS_JANELA_Y, ZC), FVector(0.06f, PAIS_JANELA_A + 0.16f, 1.06f));
				PaisDetalhe(M, 0, Vidro, FVector(Xl + Lado * 0.045f, PAIS_JANELA_Y, ZC), FVector(0.06f, PAIS_JANELA_A, 0.9f));
			}

		if (C.bVaranda)
		{
			// Varanda na frente da porta: piso de lajota, cobertura e dois pilares de madeira.
			const float Xp = C.CX + C.PortaX();
			const float FundoV = 2.0f, LargV = 3.6f;
			UMaterialInterface* Madeira = M->Cor(TEXT("#6e4528"), 0.8f);
			M->Caixa(Xp, 0.06f, C.Frente + S * FundoV * 0.5f, LargV, 0.12f, FundoV, M->Cor(TEXT("#a5513a"), 0.8f));
			PaisPecaGirada(M, 0, Telha, FVector(Xp, 2.48f, C.Frente + S * (FundoV * 0.5f + 0.1f)), FVector(LargV + 0.4f, 0.09f, FundoV + 0.3f), FRotator(-8.f * S, 0.f, 0.f), true);
			for (float Lado : { -1.f, 1.f })
				M->Caixa(Xp + Lado * (LargV * 0.5f - 0.12f), 1.22f, C.Frente + S * (FundoV - 0.14f), 0.12f, 2.2f, 0.12f, Madeira);
			M->Enfeitar(R.FRand() < 0.5f ? TEXT("samambaia") : TEXT("costela_de_adao"), PaisU(Xp - LargV * 0.5f + 0.4f, 0.12f, C.Frente + S * 0.45f), R.FRandRange(0.f, 360.f), 1.f, R.RandRange(1, 9999));
		}

		if (C.bEnxaimel)
		{
			// Enxaimel: madeiramento escuro aparente sobre a parede branca.
			UMaterialInterface* Viga = M->Cor(TEXT("#4a2f1f"), 0.85f);
			const float Zv = C.Frente + S * 0.02f;
			const float Xe = C.CX - C.Larg * 0.5f, Xd = C.CX + C.Larg * 0.5f;
			for (int32 i = 0; i <= NV; i++)
			{
				const float Xm = FMath::Clamp(Xe + i * Passo, Xe + 0.07f, Xd - 0.07f);
				PaisDetalhe(M, 0, Viga, FVector(Xm, (0.4f + C.Alt) * 0.5f, Zv), FVector(0.13f, C.Alt - 0.4f, 0.1f));
			}
			for (float Yt : { C.Alt - 0.07f, 2.3f })
				PaisDetalhe(M, 0, Viga, FVector(C.CX, Yt, Zv), FVector(C.Larg, 0.12f, 0.1f));
			const float Xporta = C.CX + C.PortaX();
			for (const FVector2D& Tr : { FVector2D(Xe, Xporta - 0.62f), FVector2D(Xporta + 0.62f, Xd) })
				if (Tr.Y - Tr.X > 0.2f)
					PaisDetalhe(M, 0, Viga, FVector((Tr.X + Tr.Y) * 0.5f, 0.66f, Zv), FVector(Tr.Y - Tr.X, 0.12f, 0.1f));
			for (float Lado : { -1.f, 1.f })
			{
				// Paredes laterais sem janelas: travessas, montantes e maos-francesas em diagonal.
				const float Xs = C.CX + Lado * (C.Larg * 0.5f + 0.02f);
				const float ZA = ZC - C.Prof * 0.5f, ZB = ZC + C.Prof * 0.5f;
				for (float Yt : { 0.42f, C.Alt * 0.5f, C.Alt - 0.07f })
					PaisDetalhe(M, 0, Viga, FVector(Xs, Yt, ZC), FVector(0.1f, 0.12f, C.Prof));
				for (float Zt : { ZA + 0.07f, ZC, ZB - 0.07f })
					PaisDetalhe(M, 0, Viga, FVector(Xs, (0.42f + C.Alt) * 0.5f, Zt), FVector(0.1f, C.Alt - 0.42f, 0.13f));
				PaisVigaCm(M, Viga, PaisU(Xs, 0.42f, ZA + 0.1f), PaisU(Xs, C.Alt - 0.07f, ZC - 0.1f), 0.12f, false);
				PaisVigaCm(M, Viga, PaisU(Xs, 0.42f, ZB - 0.1f), PaisU(Xs, C.Alt - 0.07f, ZC + 0.1f), 0.12f, false);
				if (!C.bOitaoNaFrente)
					PaisDetalhe(M, 0, Viga, FVector(Xs, C.Alt + B * 0.45f, ZC), FVector(0.1f, B * 0.9f, 0.13f));
			}
			if (C.bOitaoNaFrente)
			{
				PaisDetalhe(M, 0, Viga, FVector(C.CX, C.Alt + B * 0.45f, Zv), FVector(0.13f, B * 0.9f, 0.1f));
				PaisVigaCm(M, Viga, PaisU(C.CX - B * 0.6f, C.Alt + 0.05f, Zv), PaisU(C.CX, C.Alt + B * 0.55f, Zv), 0.12f, false);
				PaisVigaCm(M, Viga, PaisU(C.CX + B * 0.6f, C.Alt + 0.05f, Zv), PaisU(C.CX, C.Alt + B * 0.55f, Zv), 0.12f, false);
			}
		}
	}

	/** Trecho de muro da frente do lote: 0 muro baixo com grade, 1 cerquinha branca, 2 cerca viva. */
	void PaisMuro(FPaisKit& K, FRandomStream& R, int32 Tipo, float A, float B, float Z, float S, UMaterialInterface* Muro, UMaterialInterface* Grade)
	{
		AMundoFlor* M = K.M;
		const float L = B - A;
		if (L < 0.25f) return;
		const float CX = (A + B) * 0.5f;
		if (Tipo == 0)
		{
			M->Caixa(CX, 0.35f, Z, L, 0.7f, 0.2f, Muro);
			PaisPeca(M, 0, M->Cor(TEXT("#e9e5dc"), 0.8f), FVector(CX, 0.725f, Z), FVector(L + 0.04f, 0.05f, 0.26f));
			UInstancedStaticMeshComponent* Barras = M->Grupo(M->MalhaBasica(0), Grade, TEXT("pais-ss"), false, false);
			for (float X = A + 0.07f; X < B - 0.03f; X += 0.13f)
				Barras->AddInstance(FTransform(FRotator::ZeroRotator, PaisU(X, 1.12f, Z), AMundoFlor::UT(0.025f, 0.75f, 0.025f)));
			PaisDetalhe(M, 0, Grade, FVector(CX, 1.5f, Z), FVector(L, 0.04f, 0.04f));
			for (float Xp : { A + 0.15f, B - 0.15f }) M->Caixa(Xp, 0.8f, Z, 0.3f, 1.6f, 0.3f, Muro);
			// Gato tomando sol em cima do muro.
			if (K.Gatos < 3 && L > 3.f && R.FRand() < 0.35f)
			{
				const TCHAR* Pelos[] = { TEXT("#e08a3c"), TEXT("#2b2b2b"), TEXT("#f2f0ea"), TEXT("#8a8a8a") };
				const float Giro = R.FRand() < 0.5f ? (S > 0.f ? 0.f : 180.f) : (R.FRand() < 0.5f ? 90.f : -90.f);
				PaisGato(M, PaisU(CX + R.FRandRange(-L * 0.3f, L * 0.3f), 0.75f, Z), Giro, Pelos[R.RandHelper(UE_ARRAY_COUNT(Pelos))]);
				K.Gatos++;
			}
		}
		else if (Tipo == 1)
		{
			UMaterialInterface* Branco = M->Cor(TEXT("#f6f4ee"), 0.7f);
			UInstancedStaticMeshComponent* Ripas = M->Grupo(M->MalhaBasica(0), Branco, TEXT("pais-ss"), false, false);
			for (float X = A + 0.06f; X < B - 0.03f; X += 0.16f)
				Ripas->AddInstance(FTransform(FRotator::ZeroRotator, PaisU(X, 0.47f, Z), AMundoFlor::UT(0.09f, 0.94f, 0.025f)));
			for (float Y : { 0.3f, 0.72f }) M->Caixa(CX, Y, Z - S * 0.025f, L, 0.08f, 0.025f, Branco);
			for (float Xp : { A + 0.05f, B - 0.05f }) M->Caixa(Xp, 0.55f, Z, 0.1f, 1.1f, 0.1f, Branco);
		}
		else
			PaisCercaViva(M, A, Z, B, Z, 1.1f);
	}

	/** Portaozinho fechado no vao do muro (grade ou ripas); a cerca viva fica so com a passagem. */
	void PaisPortao(AMundoFlor* M, int32 Tipo, float X, float Larg, float Z, UMaterialInterface* Grade)
	{
		if (Tipo == 2) return;
		const bool bGrade = Tipo == 0;
		UMaterialInterface* Mat = bGrade ? Grade : M->Cor(TEXT("#f6f4ee"), 0.7f);
		UInstancedStaticMeshComponent* G = M->Grupo(M->MalhaBasica(0), Mat, TEXT("pais-ss"), false, false);
		const float Passo = bGrade ? 0.11f : 0.15f;
		const float Alt = bGrade ? 1.4f : 0.9f;
		for (float Xb = X - Larg * 0.5f + Passo * 0.5f; Xb < X + Larg * 0.5f; Xb += Passo)
			G->AddInstance(FTransform(FRotator::ZeroRotator, PaisU(Xb, 0.08f + Alt * 0.5f, Z), AMundoFlor::UT(bGrade ? 0.025f : 0.09f, Alt, 0.025f)));
		for (float Y : { 0.2f, 0.08f + Alt - 0.05f })
			PaisDetalhe(M, 0, Mat, FVector(X, Y, Z), FVector(Larg, 0.05f, 0.04f));
	}

	void PaisCaixaCorreio(AMundoFlor* M, float X, float Y, float Z, float S, UMaterialInterface* Tom, bool bPoste)
	{
		if (bPoste) PaisDetalhe(M, 0, M->Cor(TEXT("#6e4528"), 0.8f), FVector(X, Y * 0.5f, Z), FVector(0.07f, Y, 0.07f));
		PaisDetalhe(M, 0, Tom, FVector(X, Y + 0.13f, Z), FVector(0.34f, 0.26f, 0.2f));
		PaisDetalhe(M, 0, M->Cor(TEXT("#1e1e1e"), 0.6f), FVector(X, Y + 0.18f, Z + S * 0.105f), FVector(0.2f, 0.025f, 0.01f));
	}

	/** Varal de roupa no quintal. */
	void PaisVaral(AMundoFlor* M, FRandomStream& R, float X, float Z)
	{
		UMaterialInterface* Ferro = M->Cor(TEXT("#7d8287"), 0.5f, 0.5f);
		for (float Lado : { -2.2f, 2.2f }) M->Tubo(PaisU(X + Lado, 0.f, Z), PaisU(X + Lado, 1.9f, Z), 0.03f, Ferro, true);
		PaisHaste(M, Ferro, FVector(X - 2.2f, 1.86f, Z), FVector(X + 2.2f, 1.86f, Z), 0.005f, false);
		for (int32 r = 0; r < 6; r++)
		{
			const float A = R.FRandRange(0.35f, 0.6f);
			PaisDetalhe(M, 0, M->Cor(PAIS_ROUPAS[R.RandHelper(UE_ARRAY_COUNT(PAIS_ROUPAS))], 0.9f), FVector(X - 1.8f + r * 0.7f + R.FRandRange(-0.1f, 0.1f), 1.86f - A * 0.5f, Z), FVector(R.FRandRange(0.3f, 0.5f), A, 0.02f));
		}
	}

	void PaisCarroParado(FPaisKit& K, const FVector& BaseCm, float Yaw, const TCHAR* Pintura)
	{
		AMundoFlor* M = K.M;
		TArray<FPaisPecaCarro> Pecas;
		PaisPecasCarro(Pecas);
		// Parado: farol e lanterna apagados.
		UMaterialInterface* Mats[] = { M->Cor(Pintura, 0.35f, 0.1f), M->Cor(TEXT("#2c3e50"), 0.1f, 0.2f), M->Cor(TEXT("#1b1b1b"), 0.9f),
			M->Cor(TEXT("#f4f1e0"), 0.2f), M->Cor(TEXT("#8e1b1b"), 0.4f), M->Cor(TEXT("#c8c8c8"), 0.3f, 0.9f) };
		const FQuat Q(FRotator(0.f, Yaw, 0.f));
		for (const FPaisPecaCarro& P : Pecas)
			M->Grupo(M->MalhaBasica(P.Malha), Mats[P.Mat], TEXT("pais-carro"), P.Mat == 0, P.bSombra)
				->AddInstance(FTransform(Q * FQuat(P.Giro), BaseCm + Q.RotateVector(P.Pos), P.Tam));
	}

	/** Lote de 13 m: casa, muro com portao, caixa de correio, caminho, canteiro, garagem com carro, arvores, varal e bichos. */
	void PaisLote(FPaisKit& K, FRandomStream& R, float X0, float X1, float FrenteLote, float S, float FundoLote)
	{
		AMundoFlor* M = K.M;
		FPaisCasa C;
		C.Dir = S;
		C.Frente = FrenteLote - S * PAIS_RECUO;
		C.Prof = R.FRandRange(7.f, 7.8f);
		C.Alt = R.FRandRange(2.9f, 3.1f);
		const bool bGaragem = R.FRand() < 0.5f;
		const float LadoGaragem = R.FRand() < 0.5f ? -1.f : 1.f;
		C.Larg = bGaragem ? R.FRandRange(7.6f, 8.4f) : R.FRandRange(8.2f, 9.8f);
		if (bGaragem)
			C.CX = LadoGaragem > 0.f ? X0 + 0.6f + C.Larg * 0.5f : X1 - 0.6f - C.Larg * 0.5f;
		else
			C.CX = (X0 + X1) * 0.5f + R.FRandRange(-0.5f, 0.5f);
		const float GX = LadoGaragem > 0.f ? (X0 + 0.8f + C.Larg + X1 - 0.4f) * 0.5f : (X0 + 0.4f + X1 - 0.8f - C.Larg) * 0.5f;
		C.bEnxaimel = R.FRand() < 0.25f;
		C.bOitaoNaFrente = R.FRand() < (C.bEnxaimel ? 0.6f : 0.35f);
		C.bVaranda = !C.bEnxaimel && R.FRand() < 0.5f;
		C.bChamine = R.FRand() < 0.5f;
		C.Parede = C.bEnxaimel ? TEXT("#f6f1e4") : PAIS_PAREDES[R.RandHelper(UE_ARRAY_COUNT(PAIS_PAREDES))];
		C.Telhado = C.bEnxaimel ? TEXT("#a8432c") : PAIS_TELHADOS[R.RandHelper(UE_ARRAY_COUNT(PAIS_TELHADOS))];
		C.Detalhe = PAIS_DETALHES[R.RandHelper(UE_ARRAY_COUNT(PAIS_DETALHES))];
		C.PortaVao = R.RandHelper(C.Vaos());
		PaisCasa(K, C, R);

		// Muro da frente com o portao alinhado a porta (e o portao da garagem).
		const float PortaX = C.CX + C.PortaX();
		const float Zm = FrenteLote - S * 0.12f;
		UMaterialInterface* Detalhe = M->Cor(C.Detalhe, 0.7f);
		UMaterialInterface* Grade = M->Cor(TEXT("#2f3336"), 0.5f, 0.6f);
		UMaterialInterface* Muro = R.FRand() < 0.5f ? M->Cor(C.Parede, 0.9f) : M->Cor(TEXT("#f1ede4"), 0.9f);
		const int32 TipoMuro = R.RandHelper(3);
		TArray<FVector2D> Aberturas;
		Aberturas.Add(FVector2D(PortaX, 1.3f));
		if (bGaragem) Aberturas.Add(FVector2D(GX, 3.2f));
		Aberturas.Sort([](const FVector2D& Ea, const FVector2D& Eb) { return Ea.X < Eb.X; });
		float Ini = X0 + 0.15f;
		for (const FVector2D& Ab : Aberturas)
		{
			PaisMuro(K, R, TipoMuro, Ini, Ab.X - Ab.Y * 0.5f, Zm, S, Muro, Grade);
			Ini = Ab.X + Ab.Y * 0.5f;
		}
		PaisMuro(K, R, TipoMuro, Ini, X1 - 0.15f, Zm, S, Muro, Grade);
		PaisPortao(M, TipoMuro, PortaX, 1.2f, Zm, Grade);
		if (bGaragem && TipoMuro == 0) PaisPortao(M, 0, GX, 3.1f, Zm, Grade);
		PaisCaixaCorreio(M, PortaX + 0.95f, TipoMuro == 0 ? 0.95f : 1.0f, Zm + S * (TipoMuro == 2 ? 0.45f : 0.16f), S, Detalhe, TipoMuro != 0);

		// Caminho de pedras do portao ate a porta (ou a varanda).
		const float ZFim = C.bVaranda ? C.Frente + S * 2.1f : C.Frente + S * 0.6f;
		const float Dist = S * (Zm - ZFim);
		UInstancedStaticMeshComponent* Pedras = M->Grupo(M->MalhaBasica(1), M->Cor(TEXT("#b9b6ae"), 0.9f), TEXT("pais-ss"), false, false);
		for (float Dz = 0.45f; Dz < Dist - 0.2f; Dz += 0.62f)
			Pedras->AddInstance(FTransform(FRotator(0.f, R.FRandRange(0.f, 90.f), 0.f), PaisU(PortaX + R.FRandRange(-0.06f, 0.06f), -0.005f, Zm - S * Dz), FVector(0.48f, 0.42f, 0.03f)));

		// Canteiro de tijolo junto da fachada, do lado mais largo da porta.
		const float Meia = C.Larg * 0.5f;
		const float Folga = C.bVaranda ? 2.0f : 0.85f;
		const float EspE = (PortaX - Folga) - (C.CX - Meia + 0.25f);
		const float EspD = (C.CX + Meia - 0.25f) - (PortaX + Folga);
		const float EspMax = FMath::Max(EspE, EspD);
		if (EspMax > 1.2f)
		{
			const float W = FMath::Min(EspMax, 3.6f);
			const float Xc = EspE > EspD ? PortaX - Folga - W * 0.5f : PortaX + Folga + W * 0.5f;
			M->Canteiro(Xc, C.Frente + S * 0.42f, W, 0.56f, PaisFloresCanteiro(R.RandHelper(5)), R.RandRange(1000, 99999));
		}

		// Garagem coberta (cobertura de policarbonato) com o carro de nariz para a rua.
		if (bGaragem)
		{
			const float ZG0 = C.Frente - S * 0.2f, ZG1 = C.Frente - S * 5.4f;
			M->Piso(GX, (FrenteLote + ZG1) * 0.5f, 2.9f, FMath::Abs(FrenteLote - ZG1), M->Chao(TEXT("concreto_cor"), 2.f, AMundoFlor::HexCor(TEXT("#dedad2"))), 0.012f);
			UMaterialInterface* Branco = M->Cor(TEXT("#eeeeea"), 0.5f, 0.3f);
			for (float Lx : { -1.55f, 1.55f })
				for (float Zp : { ZG0, ZG1 }) M->Caixa(GX + Lx, 1.2f, Zp, 0.1f, 2.4f, 0.1f, Branco);
			PaisPeca(M, 0, M->Cor(TEXT("#cfd8dc"), 0.4f), FVector(GX, 2.45f, (ZG0 + ZG1) * 0.5f), FVector(3.5f, 0.07f, 5.6f));
			if (R.FRand() < 0.8f)
				PaisCarroParado(K, PaisU(GX, 0.f, (ZG0 + ZG1) * 0.5f), S > 0.f ? 0.f : 180.f, PAIS_PINTURAS[R.RandHelper(PAIS_N_PINTURAS)]);
		}

		// Arvorezinha no jardim da frente (fora da frente da garagem).
		if (R.FRand() < 0.55f)
		{
			const float Xa = R.FRand() < 0.5f ? X0 + 1.3f : X1 - 1.3f;
			if (!bGaragem || FMath::Abs(Xa - GX) > 2.5f)
				PaisArvore(M, R, Xa, FrenteLote - S * 1.6f, R.FRand() < 0.6f ? EPaisArvore::Reseda : EPaisArvore::Bergamoteira, R.FRandRange(0.7f, 0.9f));
		}

		// Quintal: varal de roupa ou bergamoteira.
		const float ZFundoCasa = C.Frente - S * C.Prof;
		const float Quintal = FMath::Abs(FundoLote - ZFundoCasa);
		if (Quintal > 2.5f)
		{
			if (R.FRand() < 0.45f)
				PaisVaral(M, R, C.CX + R.FRandRange(-1.f, 1.f), ZFundoCasa - S * Quintal * 0.45f);
			else if (R.FRand() < 0.6f)
				PaisArvore(M, R, C.CX + R.FRandRange(-2.5f, 2.5f), ZFundoCasa - S * Quintal * 0.55f, EPaisArvore::Bergamoteira, R.FRandRange(0.8f, 1.f));
		}

		// Cachorro deitado na varanda.
		if (C.bVaranda && K.Cachorros < 2)
		{
			PaisCachorro(M, PaisU(PortaX + 1.0f, 0.12f, C.Frente + S * 1.0f), (S > 0.f ? 0.f : 180.f) + R.FRandRange(-35.f, 35.f));
			K.Cachorros++;
		}
	}

	/** Comercio de bairro (frente na calcada): platibanda com letreiro, vitrines, porta de vidro e toldo listrado. */
	void PaisComercio(FPaisKit& K, float CX, float Frente, float S, float Larg, float Prof, float Alt, const TCHAR* Parede, const TCHAR* ToldoA, const TCHAR* ToldoB, const TCHAR* Faixa, const FString& Nome, const FString& Dica)
	{
		AMundoFlor* M = K.M;
		const float ZC = Frente - S * Prof * 0.5f;
		UMaterialInterface* Alum = M->Cor(TEXT("#5f6b73"), 0.4f, 0.6f);
		M->Caixa(CX, Alt * 0.5f, ZC, Larg, Alt, Prof, M->Cor(Parede, 0.9f), Dica);
		PaisPeca(M, 0, M->Cor(TEXT("#a9a49a"), 0.9f), FVector(CX, Alt + 0.075f, ZC), FVector(Larg, 0.15f, Prof));
		PaisPeca(M, 0, M->Cor(Faixa, 0.7f), FVector(CX, Alt + 0.55f, Frente + S * 0.02f), FVector(Larg + 0.1f, 1.1f, 0.25f));
		M->Texto(Nome, PaisU(CX, Alt + 0.55f, Frente + S * 0.16f), S > 0.f ? 0.f : 180.f, 70.f, FColor(255, 248, 230));
		// Vitrines e porta de vidro (acendem a noite).
		const float LargV = Larg * 0.3f;
		for (float Lado : { -1.f, 1.f })
		{
			const float Xv = CX + Lado * Larg * 0.27f;
			PaisDetalhe(M, 0, Alum, FVector(Xv, 1.55f, Frente + S * 0.03f), FVector(LargV + 0.14f, 1.94f, 0.06f));
			PaisDetalhe(M, 0, K.Vidro, FVector(Xv, 1.55f, Frente + S * 0.045f), FVector(LargV, 1.8f, 0.06f));
			PaisDetalhe(M, 0, M->Cor(TEXT("#8a8a86"), 0.9f), FVector(Xv, 0.33f, Frente + S * 0.05f), FVector(LargV + 0.14f, 0.66f, 0.1f));
		}
		PaisDetalhe(M, 0, Alum, FVector(CX, 1.175f, Frente + S * 0.03f), FVector(1.75f, 2.35f, 0.06f));
		PaisDetalhe(M, 0, K.Vidro, FVector(CX, 1.15f, Frente + S * 0.045f), FVector(1.6f, 2.25f, 0.06f));
		PaisDetalhe(M, 0, Alum, FVector(CX, 1.15f, Frente + S * 0.08f), FVector(0.05f, 2.25f, 0.02f));
		// Toldo listrado inclinado para a rua.
		const int32 N = FMath::FloorToInt(Larg / 0.5f);
		for (int32 i = 0; i < N; i++)
		{
			const float Xt = CX - N * 0.25f + 0.25f + i * 0.5f;
			PaisPecaGirada(M, 0, M->Cor(i % 2 ? ToldoB : ToldoA, 0.9f), FVector(Xt, Alt - 0.45f, Frente + S * 0.6f), FVector(0.5f, 0.03f, 1.3f), FRotator(-22.f * S, 0.f, 0.f), true);
		}
	}

	/** Banca de frutas na calcada da fruteira. */
	void PaisBanca(AMundoFlor* M, FRandomStream& R, float X, float Z)
	{
		UMaterialInterface* Madeira = M->Cor(TEXT("#b08254"), 0.85f);
		M->Caixa(X, 0.35f, Z, 2.2f, 0.7f, 0.8f, Madeira, TEXT("Banca de frutas"));
		const TCHAR* Frutas[] = { TEXT("#f28c18"), TEXT("#c0392b"), TEXT("#8bc34a"), TEXT("#f4d03f") };   // laranja, maca, limao, banana
		for (int32 c = 0; c < 3; c++)
		{
			const float Xc = X - 0.72f + c * 0.72f;
			PaisPeca(M, 0, Madeira, FVector(Xc, 0.81f, Z), FVector(0.62f, 0.22f, 0.5f));
			const int32 Tipo = R.RandHelper(UE_ARRAY_COUNT(Frutas));
			const FVector Tam = Tipo == 3 ? FVector(0.18f, 0.05f, 0.05f) : FVector(0.1f);
			UInstancedStaticMeshComponent* G = M->Grupo(M->MalhaBasica(2), M->Cor(Frutas[Tipo], 0.55f), TEXT("pais-ss"), false, false);
			for (int32 i = 0; i < 4; i++)
				for (int32 j = 0; j < 3; j++)
					G->AddInstance(FTransform(FRotator(0.f, R.FRandRange(0.f, 180.f), 0.f), PaisU(Xc - 0.21f + i * 0.14f, 0.95f, Z - 0.15f + j * 0.15f), Tam));
		}
	}

	/** Mesinha de padaria com duas cadeiras. */
	void PaisMesinha(AMundoFlor* M, float X, float Z)
	{
		UMaterialInterface* Ferro = M->Cor(TEXT("#2f3336"), 0.5f, 0.6f);
		UMaterialInterface* Tampo = M->Cor(TEXT("#f4f1ea"), 0.5f);
		M->Tubo(PaisU(X, 0.f, Z), PaisU(X, 0.74f, Z), 0.03f, Ferro, true);
		PaisPeca(M, 1, Tampo, FVector(X, 0.75f, Z), FVector(0.7f, 0.03f, 0.7f));
		for (float Lado : { -1.f, 1.f })
		{
			const float Xc = X + Lado * 0.6f;
			M->Tubo(PaisU(Xc, 0.f, Z), PaisU(Xc, 0.45f, Z), 0.02f, Ferro, false);
			PaisPeca(M, 0, M->Cor(TEXT("#c0392b"), 0.6f), FVector(Xc, 0.46f, Z), FVector(0.42f, 0.04f, 0.42f));
			PaisPeca(M, 0, M->Cor(TEXT("#c0392b"), 0.6f), FVector(Xc + Lado * 0.2f, 0.68f, Z), FVector(0.04f, 0.42f, 0.42f));
		}
	}

	/** Engradados de bebida empilhados (mercadinho). */
	void PaisEngradados(AMundoFlor* M, FRandomStream& R, float X, float Z)
	{
		const TCHAR* Cores[] = { TEXT("#c0392b"), TEXT("#f1c40f"), TEXT("#27ae60") };
		const int32 Altura = R.RandRange(3, 5);
		for (int32 i = 0; i < Altura; i++)
			M->Caixa(X + R.FRandRange(-0.03f, 0.03f), 0.16f + i * 0.32f, Z, 0.45f, 0.31f, 0.33f, M->Cor(Cores[R.RandHelper(UE_ARRAY_COUNT(Cores))], 0.6f));
	}

	/** Poste baixo de praca com lanterna; devolve onde vai a luz (cm). */
	FVector PaisPosteJardim(AMundoFlor* M, UMaterialInterface* Lampada, float X, float Z)
	{
		UMaterialInterface* Ferro = M->Cor(TEXT("#22262a"), 0.5f, 0.6f);
		M->Tubo(PaisU(X, 0.f, Z), PaisU(X, 3.3f, Z), 0.06f, Ferro, true);
		PaisPeca(M, 0, Ferro, FVector(X, 3.62f, Z), FVector(0.4f, 0.06f, 0.4f));
		PaisDetalhe(M, 0, Lampada, FVector(X, 3.45f, Z), FVector(0.28f, 0.3f, 0.28f));
		PaisPeca(M, 3, Ferro, FVector(X, 3.75f, Z), FVector(0.42f, 0.2f, 0.42f));
		return PaisU(X, 3.3f, Z);
	}

	/** Um tufo de capim: 3 a 5 laminas finas inclinadas. */
	void PaisTufo(FRandomStream& R, float X, float Z, TArray<FTransform>& Saida)
	{
		const int32 N = 3 + R.RandHelper(3);
		const float Alt = R.FRandRange(0.22f, 0.5f);
		for (int32 i = 0; i < N; i++)
		{
			const float H = Alt * R.FRandRange(0.7f, 1.1f);
			const FRotator Giro(R.FRandRange(-20.f, 20.f), R.FRandRange(0.f, 180.f), R.FRandRange(-20.f, 20.f));
			const FVector Base = PaisU(X + R.FRandRange(-0.07f, 0.07f), -0.02f, Z + R.FRandRange(-0.07f, 0.07f));
			// Pivo do cubo no centro: sobe meia lamina ao longo do eixo inclinado.
			Saida.Add(FTransform(Giro, Base + Giro.RotateVector(FVector(0.f, 0.f, H * 50.f)), FVector(0.012f, 0.045f, H)));
		}
	}
}

// ======================= ator =======================

APaisagem::APaisagem()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	M = nullptr;
	MatLampada = nullptr;
	MatJanela = nullptr;
	SomVento = nullptr;
}

void APaisagem::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	Sorte.Initialize(PAIS_SEMENTE + 99);

	// Materiais que mudam com a hora: criados aqui (nao no cache do mundo) para nao acender a loja junto.
	UMaterialInterface* BaseEmi = M->MaterialBase(3) ? M->MaterialBase(3) : M->MaterialBase(0);
	if (BaseEmi)
	{
		MatLampada = UMaterialInstanceDynamic::Create(BaseEmi, this);
		MatJanela = UMaterialInstanceDynamic::Create(BaseEmi, this);
		const FLinearColor Lamp = AMundoFlor::HexCor(TEXT("#fff1d0"));
		MatLampada->SetVectorParameterValue(TEXT("Cor"), Lamp);
		MatLampada->SetVectorParameterValue(TEXT("Color"), Lamp);
	}

	Terreno();
	Postes();
	Vizinhanca();
	Mobiliario();
	Arvores();
	Natureza();
	Morros();
	Jardins();
	CriarPassaros();
	CriarCarros();
	CriarSons();
	AtualizarNoite(true);
	AtualizarSons();
}

void APaisagem::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M) return;
	const float Agora = GetWorld()->GetTimeSeconds();
	AtualizarNoite(false);
	AnimarPassaros(Agora);
	AnimarPatos(Agora);
	AnimarCarros(Dt);
	AtualizarSons();
}

// ======================= chao, rua e calcadas =======================

void APaisagem::Terreno()
{
	const FLinearColor TomCalcada = AMundoFlor::HexCor(TEXT("#e8e4dc"));
	UMaterialInterface* Calcada = M->Chao(TEXT("concreto_cor"), 2.f, TomCalcada);
	UMaterialInterface* MeioFio = M->Cor(TEXT("#cfcac0"));
	UMaterialInterface* Pintura = M->Cor(TEXT("#f0f0e0"));
	// Grama (com colisao), rua, calcada da loja, estrada de cascalho e patio de concreto (mesmo desenho da Unity).
	M->Piso(-30.f, -150.f, 3000.f, 3000.f, M->Chao(TEXT("grama_cor"), 3.f, AMundoFlor::HexCor(TEXT("#a6dc6e"))), -0.01f, true);
	M->Piso(-30.f, 23.5f, 1400.f, 7.f, M->Chao(TEXT("asfalto_cor"), 4.f), 0.01f);
	M->Piso(-30.f, 17.7f, 344.f, 5.5f, Calcada, 0.02f);
	M->Caixa(-30.f, 0.06f, 20.32f, 1400.f, 0.12f, 0.25f, MeioFio);
	M->Piso(17.f, -3.f, 6.f, 46.f, M->Chao(TEXT("cascalho_cor"), 2.f), 0.015f);
	M->Piso(-13.f, -10.75f, 52.f, 22.5f, M->Chao(TEXT("concreto_cor"), 3.f), 0.02f);
	// Passeio de concreto em frente as estufas, de cerca a cerca do terreno.
	M->Piso((PAIS_CERCA_X0 + PAIS_CERCA_X1) * 0.5f, -22.4f, PAIS_CERCA_X1 - PAIS_CERCA_X0 - 1.f, 3.2f, M->Chao(TEXT("concreto_cor"), 3.f, AMundoFlor::HexCor(TEXT("#d8d4cc"))), 0.022f);
	// Calcada e meio-fio do outro lado da rua.
	M->Piso(-30.f, PAIS_CALCADA_LONGE_Z, 344.f, 4.1f, Calcada, 0.02f);
	M->Caixa(-30.f, 0.06f, PAIS_MEIO_FIO_LONGE_Z, 1400.f, 0.12f, 0.25f, MeioFio);
	// Faixa central tracejada (interrompida na faixa de pedestres) e faixa de pedestres em frente a porta da loja.
	for (float X = -300.f; X < 300.f; X += 6.f)
		if (FMath::Abs(X) > 3.5f) M->Piso(X, 23.5f, 2.5f, 0.15f, Pintura, 0.03f);
	for (float Z = 20.6f; Z < 26.5f; Z += 0.8f)
		M->Piso(0.f, Z + 0.2f, 3.2f, 0.4f, Pintura, 0.035f);
}

// ======================= postes, fios e luminarias =======================

void APaisagem::LuzDeRua(const FVector& Pos, float Candelas, float Raio)
{
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(RootComponent);
	L->SetMobility(EComponentMobility::Movable);
	L->SetRelativeLocation(Pos);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(0.f);
	L->SetAttenuationRadius(Raio);
	L->SetLightColor(FLinearColor(1.f, 0.84f, 0.62f));
	L->SetCastShadows(false);
	L->SetVisibility(false);
	L->RegisterComponent();
	LuzesRua.Add(L);
	ForcaLuzes.Add(Candelas);
}

void APaisagem::Postes()
{
	UMaterialInterface* Concreto = M->Cor(TEXT("#bdb8ae"), 0.9f);
	UMaterialInterface* Ferro = M->Cor(TEXT("#4a4d50"), 0.6f, 0.5f);
	UMaterialInterface* Fio = M->Cor(TEXT("#1c1c1c"), 0.7f);
	UMaterialInterface* Isolador = M->Cor(TEXT("#9fc7b5"), 0.3f);
	UMaterialInterface* Lampada = MatLampada ? static_cast<UMaterialInterface*>(MatLampada) : M->Emissivo(TEXT("#fff1d0"), 6.f);
	const float XsPerto[PAIS_POSTES] = { -84.f, -60.f, -36.f, -12.f, 12.f, 36.f, 60.f, 84.f };
	const float XsLonge[PAIS_POSTES] = { -78.f, -54.f, -30.f, -6.f, 18.f, 42.f, 66.f, 90.f };
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		const float Z = Lado == 0 ? PAIS_POSTE_PERTO_Z : PAIS_POSTE_LONGE_Z;
		const float S = Lado == 0 ? 1.f : -1.f;   // para que lado fica a rua
		const float* Xs = Lado == 0 ? XsPerto : XsLonge;
		for (int32 i = 0; i < PAIS_POSTES; i++)
		{
			const float X = Xs[i];
			// Poste de concreto, cruzeta com isoladores, braco e luminaria virada para a rua.
			M->Tubo(PaisU(X, 0.f, Z), PaisU(X, PAIS_POSTE_ALT, Z), 0.14f, Concreto, true);
			PaisPeca(M, 0, Concreto, FVector(X, PAIS_FIO_Y - 0.15f, Z), FVector(0.12f, 0.12f, 1.9f));
			for (float Dz : PAIS_FIOS_DZ)
				PaisDetalhe(M, 1, Isolador, FVector(X, PAIS_FIO_Y - 0.02f, Z + Dz), FVector(0.08f, 0.14f, 0.08f));
			PaisHaste(M, Ferro, FVector(X, 7.4f, Z), FVector(X, 7.75f, Z + S * 1.8f), 0.04f, false);
			PaisPeca(M, 0, Ferro, FVector(X, 7.8f, Z + S * 1.95f), FVector(0.32f, 0.14f, 0.7f));
			PaisDetalhe(M, 0, Lampada, FVector(X, 7.71f, Z + S * 1.95f), FVector(0.24f, 0.03f, 0.55f));
			// Luz de verdade so nos postes perto da loja (o resto fica no emissivo).
			if (FMath::Abs(X) < 20.f) LuzDeRua(PaisU(X, 7.4f, Z + S * 1.95f), PAIS_LUZ_RUA_CD, PAIS_LUZ_RUA_RAIO);
		}
		// Transformador num poste de cada lado.
		const float XT = Xs[2];
		PaisPeca(M, 1, M->Cor(TEXT("#8c9196"), 0.5f, 0.5f), FVector(XT, 7.0f, Z - S * 0.45f), FVector(0.65f, 1.0f, 0.65f));
		for (float Dx : { -0.18f, 0.f, 0.18f })
			PaisDetalhe(M, 1, Isolador, FVector(XT + Dx, 7.6f, Z - S * 0.45f), FVector(0.06f, 0.2f, 0.06f));
		// Fios: tres na cruzeta e um cabo mais baixo, mais grosso, onde os passaros pousam.
		for (int32 i = 0; i + 1 < PAIS_POSTES; i++)
		{
			for (float Dz : PAIS_FIOS_DZ)
				PaisFio(M, Fio, PaisU(Xs[i], PAIS_FIO_Y + 0.08f, Z + Dz), PaisU(Xs[i + 1], PAIS_FIO_Y + 0.08f, Z + Dz), PAIS_FLECHA, 0.008f, PAIS_SEGMENTOS_FIO);
			const FVector A = PaisU(Xs[i], PAIS_CABO_Y, Z - S * 0.2f), B = PaisU(Xs[i + 1], PAIS_CABO_Y, Z - S * 0.2f);
			PaisFio(M, Fio, A, B, PAIS_FLECHA * 1.4f, 0.018f, PAIS_SEGMENTOS_FIO);
			if (Xs[i] < 0.f && Xs[i + 1] > 0.f)
			{
				// Vao em frente a loja (deste lado) ou em frente a praca (do outro): pontos de pouso a cada 30 cm.
				TArray<FVector>& Alvo = Lado == 0 ? PousosFioLoja : PousosFioPraca;
				const float Passo = 0.3f / (Xs[i + 1] - Xs[i]);
				for (float F = 0.12f; F < 0.88f; F += Passo)
					Alvo.Add(PaisPontoFio(A, B, PAIS_FLECHA * 1.4f, F) + FVector(0.f, 0.f, 6.f));
			}
		}
	}
	// Ramais de entrada: do poste para a loja e para a fruteira.
	PaisFio(M, Fio, PaisU(12.f, PAIS_CABO_Y, PAIS_POSTE_PERTO_Z - 0.2f), PaisU(6.12f, 3.2f, 13.2f), 0.3f, 0.01f, 6);
	PaisFio(M, Fio, PaisU(-12.f, PAIS_CABO_Y, PAIS_POSTE_PERTO_Z - 0.2f), PaisU(-15.95f, 3.3f, 13.6f), 0.3f, 0.01f, 6);
	// Placa com o nome da rua no poste ao lado da loja (as duas faces), do lado de dentro: o acesso da
	// estrada de cascalho (x 14 a 20) fica livre para os caminhoes.
	PaisDetalhe(M, 0, Ferro, FVector(11.55f, 2.8f, PAIS_POSTE_PERTO_Z), FVector(0.3f, 0.04f, 0.04f));
	PaisPeca(M, 0, M->Cor(TEXT("#1f4e9e"), 0.6f), FVector(10.7f, 2.8f, PAIS_POSTE_PERTO_Z), FVector(1.5f, 0.28f, 0.04f));
	M->Texto(TEXT("R. DAS HORTENSIAS"), PaisU(10.7f, 2.8f, PAIS_POSTE_PERTO_Z + 0.03f), 0.f, 12.f, FColor::White);
	M->Texto(TEXT("R. DAS HORTENSIAS"), PaisU(10.7f, 2.8f, PAIS_POSTE_PERTO_Z - 0.03f), 180.f, 12.f, FColor::White);
}

// ======================= vizinhanca =======================

void APaisagem::Vizinhanca()
{
	FRandomStream R(PAIS_SEMENTE);
	FPaisKit K;
	K.M = M;
	K.Vidro = MatJanela ? static_cast<UMaterialInterface*>(MatJanela) : M->Cor(TEXT("#9fb8c8"), 0.15f);
	K.VidroApagado = M->Cor(TEXT("#8aa3b4"), 0.12f, 0.1f);
	K.Lampada = MatLampada ? static_cast<UMaterialInterface*>(MatLampada) : M->Emissivo(TEXT("#fff1d0"), 3.f);

	// Outro lado da rua: lotes de 13 m dos dois lados da praca; o primeiro de cada lado e comercio.
	for (int32 k = 1; k < PAIS_LOTES_LADO; k++)
		for (float Lado : { -1.f, 1.f })
		{
			const float X0 = Lado < 0.f ? -PAIS_PRACA_MEIA - PAIS_LOTE * (k + 1) : PAIS_PRACA_MEIA + PAIS_LOTE * k;
			PaisLote(K, R, X0, X0 + PAIS_LOTE, PAIS_LOTE_LONGE_Z, -1.f, PAIS_FUNDO_LONGE_Z);
		}
	PaisComercio(K, -13.5f, PAIS_LOTE_LONGE_Z, -1.f, 11.f, 9.f, 3.7f, TEXT("#f6d7b0"), TEXT("#c0392b"), TEXT("#fdf2e9"), TEXT("#8e3b2a"), TEXT("PADARIA"), TEXT("Padaria do bairro"));
	PaisMesinha(M, -10.4f, 30.3f);
	PaisMesinha(M, -16.6f, 30.3f);
	PaisComercio(K, 13.5f, PAIS_LOTE_LONGE_Z, -1.f, 11.5f, 10.f, 3.8f, TEXT("#d6eaf8"), TEXT("#1f618d"), TEXT("#f4f6f7"), TEXT("#1f618d"), TEXT("MERCADINHO"), TEXT("Mercadinho do bairro"));
	PaisEngradados(M, R, 8.5f, 30.6f);
	PaisEngradados(M, R, 9.0f, 30.6f);
	PaisEngradados(M, R, 18.6f, 30.6f);

	// Lado da loja: fruteira logo depois do corredor oeste, casas dos dois lados (longe da doca).
	PaisComercio(K, -21.f, PAIS_LOTE_PERTO_Z, 1.f, 10.f, 9.f, 3.6f, TEXT("#f9e79f"), TEXT("#3a9d5d"), TEXT("#f4d03f"), TEXT("#2e7d32"), TEXT("FRUTEIRA"), TEXT("Fruteira do bairro"));
	PaisBanca(M, R, -23.7f, 15.45f);
	PaisBanca(M, R, -18.3f, 15.45f);
	for (float X0 : { -40.f, -53.f, -66.f, -79.f, 52.f, 65.f, 78.f })
		PaisLote(K, R, X0, X0 + PAIS_LOTE, PAIS_LOTE_PERTO_Z, 1.f, PAIS_FUNDO_PERTO_Z);

	// Divisas: cerca viva entre os lotes e atras dos lotes do lado da loja; cerca de madeira atras do outro lado.
	for (int32 k = 1; k <= PAIS_LOTES_LADO; k++)
		for (float Lado : { -1.f, 1.f })
			PaisCercaViva(M, Lado * (PAIS_PRACA_MEIA + PAIS_LOTE * k), PAIS_LOTE_LONGE_Z + 0.25f, Lado * (PAIS_PRACA_MEIA + PAIS_LOTE * k), PAIS_FUNDO_LONGE_Z - 0.2f, 1.2f);
	PaisCerca(M, -PAIS_PRACA_MEIA - PAIS_LOTE * PAIS_LOTES_LADO, PAIS_FUNDO_LONGE_Z, PAIS_PRACA_MEIA + PAIS_LOTE * PAIS_LOTES_LADO, PAIS_FUNDO_LONGE_Z);
	for (float X : { -27.f, -40.f, -53.f, -66.f, -79.f, 52.f, 65.f, 78.f, 91.f })
		PaisCercaViva(M, X, PAIS_FUNDO_PERTO_Z + 0.15f, X, PAIS_LOTE_PERTO_Z - 0.25f, 1.2f);
	PaisCercaViva(M, -15.2f, PAIS_FUNDO_PERTO_Z, -15.2f, 5.6f, 1.2f);
	PaisCercaViva(M, -15.f, PAIS_FUNDO_PERTO_Z, -79.f, PAIS_FUNDO_PERTO_Z, 1.2f);
	PaisCercaViva(M, PAIS_CERCA_X1, PAIS_FUNDO_PERTO_Z, 91.f, PAIS_FUNDO_PERTO_Z, 1.2f);

	// Praca em frente a loja: caminho alinhado com a faixa de pedestres, largo com canteiro, bancos, arvores e luz.
	{
		const float Z0p = PAIS_LOTE_LONGE_Z, Z1p = PAIS_FUNDO_LONGE_Z - 0.4f, Zc = (Z0p + Z1p) * 0.5f;
		UMaterialInterface* Petit = M->Chao(TEXT("concreto_cor"), 1.5f, AMundoFlor::HexCor(TEXT("#efe3d3")));
		M->Piso(0.f, Zc, 2.4f, Z1p - Z0p, Petit, 0.018f);
		M->Piso(0.f, Zc, 2.f * PAIS_PRACA_MEIA, 2.f, Petit, 0.018f);
		M->Piso(0.f, Zc, 7.f, 7.f, Petit, 0.02f);
		const TArray<FString> FloresPraca = { TEXT("rosa"), TEXT("gerbera"), TEXT("girassol"), TEXT("margarida"), TEXT("petunia") };
		M->Canteiro(0.f, Zc, 3.f, 3.f, FloresPraca, 301);
		for (float Lx : { -2.3f, 2.3f })
		{
			PaisBanco(M, Lx, Zc + 2.7f, true, -1.f);
			PaisBanco(M, Lx, Zc - 2.7f, true, 1.f);
		}
		PaisArvore(M, R, -4.6f, 43.f, EPaisArvore::Ipe, 1.f);
		PaisArvore(M, R, 4.6f, 43.3f, EPaisArvore::Jeriva, 1.f);
		PaisArvore(M, R, -5.f, 33.6f, EPaisArvore::Jeriva, 0.9f);
		PaisArvore(M, R, 5.f, 33.6f, EPaisArvore::Reseda, 1.f);
		LuzDeRua(PaisPosteJardim(M, K.Lampada, -3.3f, Zc - 3.3f), PAIS_LUZ_PRACA_CD, PAIS_LUZ_PRACA_RAIO);
		LuzDeRua(PaisPosteJardim(M, K.Lampada, 3.3f, Zc + 3.3f), PAIS_LUZ_PRACA_CD, PAIS_LUZ_PRACA_RAIO);
		// Placa da praca, virada para a rua (para a loja).
		UMaterialInterface* Madeira = M->Cor(TEXT("#6e4528"), 0.8f);
		for (float Lx : { -5.2f, -2.8f }) M->Tubo(PaisU(Lx, 0.f, 31.9f), PaisU(Lx, 1.2f, 31.9f), 0.04f, Madeira, true);
		PaisPeca(M, 0, M->Cor(TEXT("#2e7d5b"), 0.6f), FVector(-4.f, 1.0f, 31.9f), FVector(2.6f, 0.5f, 0.06f));
		M->Texto(TEXT("PRACA DAS FLORES"), PaisU(-4.f, 1.0f, 31.86f), 180.f, 16.f, FColor(255, 248, 224));
	}
	PousosTelhado = MoveTemp(K.Cumeeiras);
}

// ======================= mobiliario urbano =======================

void APaisagem::Mobiliario()
{
	PaisPontoOnibus(M, -60.f, 15.3f);
	PaisLixeira(M, -9.5f, 19.6f);
	PaisLixeira(M, 9.5f, 19.6f);
	PaisLixeira(M, 2.6f, 31.7f);
	PaisLixeira(M, -22.f, 30.7f);
	PaisPlacaVelocidade(M, -104.f, 20.05f, -1.f);
	PaisPlacaVelocidade(M, 104.f, 27.25f, 1.f);
	// Bicicleta encostada no muro, ao lado da fruteira.
	PaisBicicleta(M, PaisU(-28.2f, 0.f, 15.2f), 90.f, 11.f, TEXT("#16a085"));
}

// ======================= arvores =======================

void APaisagem::Arvores()
{
	FRandomStream R(PAIS_SEMENTE + 7);
	// Arvores de calcada (resedas floridos e alguns ipes) em canteiros quadrados com flores baixas.
	const TArray<FString> FloresPe = { TEXT("onze_horas"), TEXT("begonia"), TEXT("amor_perfeito") };
	const float RuaPerto[] = { -30.f, -42.f, -66.f, -78.f, -90.f, 45.f, 57.f, 69.f, 81.f, 93.f };
	const float RuaLonge[] = { -98.f, -85.f, -72.f, -59.f, -46.f, -33.f, -20.f, 20.f, 33.f, 46.f, 59.f, 72.f, 85.f, 98.f };
	int32 Semente = 500;
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		const float Z = Lado == 0 ? 19.45f : 27.85f;
		const int32 N = static_cast<int32>(Lado == 0 ? UE_ARRAY_COUNT(RuaPerto) : UE_ARRAY_COUNT(RuaLonge));
		for (int32 i = 0; i < N; i++)
		{
			const float X = Lado == 0 ? RuaPerto[i] : RuaLonge[i];
			M->Canteiro(X, Z, 1.3f, 1.3f, FloresPe, Semente++);
			PaisArvore(M, R, X, Z, R.FRand() < 0.8f ? EPaisArvore::Reseda : EPaisArvore::Ipe, R.FRandRange(0.65f, 0.8f));
		}
	}

	// Mata e arvores soltas em volta, sem encostar nas areas ocupadas nem umas nas outras.
	struct FPaisRegiao { float X0, X1, Z0, Z1; int32 N; float PIpe, PAraucaria, PPinheiro, PJeriva; bool bPouso; };
	const FPaisRegiao Regioes[] = {
		{ -150.f, 150.f, 33.f, 95.f, 58, 0.12f, 0.15f, 0.12f, 0.08f, true },     // atras das casas do outro lado
		{ -140.f, 140.f, -272.f, -238.f, 36, 0.1f, 0.25f, 0.2f, 0.f, true },     // fundos, atras dos lotes das estufas
		{ -160.f, -46.f, -116.f, -4.f, 28, 0.15f, 0.15f, 0.05f, 0.12f, false },  // oeste do terreno
		{ 52.f, 160.f, -116.f, -4.f, 28, 0.15f, 0.15f, 0.05f, 0.12f, false },    // leste do terreno
		{ -160.f, -82.f, -4.f, 13.f, 6, 0.2f, 0.2f, 0.f, 0.2f, false },          // pontas da rua, lado da loja
		{ 94.f, 160.f, -4.f, 13.f, 6, 0.2f, 0.2f, 0.f, 0.2f, false },
	};
	TArray<FVector2D> Plantadas;
	for (const FPaisRegiao& Rg : Regioes)
	{
		int32 Feitas = 0;
		for (int32 t = 0; t < Rg.N * 15 && Feitas < Rg.N; t++)
		{
			const float X = R.FRandRange(Rg.X0, Rg.X1), Z = R.FRandRange(Rg.Z0, Rg.Z1);
			if (!PaisLivre(X, Z, 2.5f)) continue;
			bool bPerto = false;
			for (const FVector2D& P : Plantadas)
				if (FVector2D::DistSquared(P, FVector2D(X, Z)) < 36.f) { bPerto = true; break; }
			if (bPerto) continue;
			const float Sorteio = R.FRand();
			EPaisArvore Tipo = EPaisArvore::Folhosa;
			if (Sorteio < Rg.PIpe) Tipo = EPaisArvore::Ipe;
			else if (Sorteio < Rg.PIpe + Rg.PAraucaria) Tipo = EPaisArvore::Araucaria;
			else if (Sorteio < Rg.PIpe + Rg.PAraucaria + Rg.PPinheiro) Tipo = EPaisArvore::Pinheiro;
			else if (Sorteio < Rg.PIpe + Rg.PAraucaria + Rg.PPinheiro + Rg.PJeriva) Tipo = EPaisArvore::Jeriva;
			const FVector Topo = PaisArvore(M, R, X, Z, Tipo, R.FRandRange(0.85f, 1.2f));
			if (Rg.bPouso && Tipo != EPaisArvore::Jeriva) PousosCopa.Add(Topo);
			Plantadas.Add(FVector2D(X, Z));
			Feitas++;
		}
	}
}

// ======================= natureza: grama, capim, flores, pedras, cercas e laguinho =======================

void APaisagem::Natureza()
{
	FRandomStream R(PAIS_SEMENTE + 13);

	// Manchas de grama de outro tom (mesma textura projetada, tinta diferente): o gramado fica menos chapado.
	const TCHAR* TonsGrama[] = { TEXT("#93cc5e"), TEXT("#b9e07e"), TEXT("#86bd52"), TEXT("#a3d56a"), TEXT("#c2d987") };
	for (int32 n = 0, t = 0; n < PAIS_MANCHAS && t < PAIS_MANCHAS * 6; t++)
	{
		const float X = R.FRandRange(-170.f, 170.f), Z = R.FRandRange(-170.f, 100.f), Raio = R.FRandRange(2.5f, 7.f);
		if (!PaisLivre(X, Z, Raio)) continue;
		UMaterialInterface* Mat = M->Chao(TEXT("grama_cor"), 3.f, AMundoFlor::HexCor(TonsGrama[R.RandHelper(UE_ARRAY_COUNT(TonsGrama))]));
		PaisPecaGirada(M, 1, Mat, FVector(X, -0.004f, Z), FVector(Raio * 2.f, 0.01f, Raio * 2.f * R.FRandRange(0.6f, 1.f)), FRotator(0.f, R.FRandRange(0.f, 180.f), 0.f), false);
		n++;
	}

	// Tufos de capim (verdes e um pouco de capim seco), sem sombra, juntados num AddInstances por cor.
	const TCHAR* TonsCapim[] = { TEXT("#6f9f3a"), TEXT("#85b04a"), TEXT("#5e8f34"), TEXT("#b8b26a") };
	constexpr int32 NCapim = UE_ARRAY_COUNT(TonsCapim);
	TArray<FTransform> Laminas[NCapim];
	for (int32 n = 0, t = 0; n < PAIS_TUFOS && t < PAIS_TUFOS * 4; t++)
	{
		const float X = R.FRandRange(-160.f, 160.f), Z = R.FRandRange(-165.f, 95.f);
		if (!PaisLivre(X, Z, 0.3f)) continue;
		PaisTufo(R, X, Z, Laminas[R.RandHelper(NCapim)]);
		n++;
	}
	// Mais capim ao pe das cercas do terreno (por fora).
	for (int32 n = 0; n < PAIS_TUFOS_CERCA; n++)
	{
		const int32 Qual = n % 3;
		const float X = Qual == 0 ? PAIS_CERCA_X0 - R.FRandRange(0.1f, 0.6f) : (Qual == 1 ? PAIS_CERCA_X1 + R.FRandRange(0.1f, 0.6f) : R.FRandRange(PAIS_CERCA_X0, PAIS_CERCA_X1));
		const float Z = Qual == 2 ? PAIS_CERCA_Z0 - R.FRandRange(0.1f, 0.6f) : R.FRandRange(PAIS_CERCA_Z0, PAIS_CERCA_Z1 - 1.f);
		PaisTufo(R, X, Z, Laminas[R.RandHelper(NCapim)]);
	}
	for (int32 i = 0; i < NCapim; i++)
		M->Grupo(M->MalhaBasica(0), M->Cor(TonsCapim[i], 0.9f), TEXT("pais-capim"), false, false)->AddInstances(Laminas[i], false);

	// Florzinhas silvestres em moitas de uma cor (branca, amarela, lilas, rosa, azul): haste fina e estrela de 8 pontas.
	const TCHAR* TonsFlor[] = { TEXT("#fbfbf5"), TEXT("#f7d23e"), TEXT("#b98ce0"), TEXT("#f08cb8"), TEXT("#6f8fe8") };
	constexpr int32 NFlor = UE_ARRAY_COUNT(TonsFlor);
	TArray<FTransform> Hastes, Cabecas[NFlor];
	for (int32 n = 0, t = 0; n < PAIS_MOITAS_FLORES && t < PAIS_MOITAS_FLORES * 6; t++)
	{
		const float CX = R.FRandRange(-150.f, 150.f), CZ = R.FRandRange(-160.f, 90.f);
		if (!PaisLivre(CX, CZ, 1.6f)) continue;
		const int32 Tom = R.RandHelper(NFlor);
		const int32 Quantas = R.RandRange(6, 14);
		for (int32 f = 0; f < Quantas; f++)
		{
			const float X = CX + R.FRandRange(-1.5f, 1.5f), Z = CZ + R.FRandRange(-1.5f, 1.5f);
			const float H = R.FRandRange(0.12f, 0.3f);
			const FVector Base = PaisU(X, -0.02f, Z);
			Hastes.Add(FTransform(FRotator::ZeroRotator, Base + FVector(0.f, 0.f, H * 50.f), FVector(0.008f, 0.008f, H)));
			const float Giro = R.FRandRange(0.f, 90.f);
			for (float Extra : { 0.f, 45.f })
				Cabecas[Tom].Add(FTransform(FRotator(0.f, Giro + Extra, 0.f), Base + FVector(0.f, 0.f, H * 100.f), FVector(0.06f, 0.06f, 0.012f)));
		}
		n++;
	}
	M->Grupo(M->MalhaBasica(0), M->Cor(TEXT("#5e8f34"), 0.9f), TEXT("pais-capim"), false, false)->AddInstances(Hastes, false);
	for (int32 i = 0; i < NFlor; i++)
		M->Grupo(M->MalhaBasica(0), M->Cor(TonsFlor[i], 0.8f), TEXT("pais-flor"), false, false)->AddInstances(Cabecas[i], false);

	// Pedras soltas pelo campo.
	const TCHAR* TonsPedra[] = { TEXT("#9c9a94"), TEXT("#87857e"), TEXT("#b3b0a8") };
	for (int32 n = 0, t = 0; n < PAIS_PEDRAS && t < PAIS_PEDRAS * 6; t++)
	{
		const float X = R.FRandRange(-150.f, 150.f), Z = R.FRandRange(-160.f, 90.f);
		if (!PaisLivre(X, Z, 1.f)) continue;
		const float D = R.FRandRange(0.3f, 1.1f);
		PaisPecaGirada(M, 2, M->Cor(TonsPedra[R.RandHelper(UE_ARRAY_COUNT(TonsPedra))], 0.95f), FVector(X, D * 0.1f, Z), FVector(D, D * R.FRandRange(0.4f, 0.6f), D * R.FRandRange(0.7f, 1.f)), FRotator(0.f, R.FRandRange(0.f, 180.f), 0.f), D > 0.6f);
		n++;
	}

	// Cerca de madeira em volta do terreno da floricultura (a frente fica aberta para a rua).
	PaisCerca(M, PAIS_CERCA_X0, PAIS_CERCA_Z0, PAIS_CERCA_X0, PAIS_CERCA_Z1);
	PaisCerca(M, PAIS_CERCA_X0, PAIS_CERCA_Z0, PAIS_CERCA_X1, PAIS_CERCA_Z0);
	PaisCerca(M, PAIS_CERCA_X1, PAIS_CERCA_Z0, PAIS_CERCA_X1, PAIS_CERCA_Z1);

	// Laguinho decorativo a oeste: margem de barro, agua, vitorias-regias, taboas, pedras, trapiche e banco.
	const float LX = PAIS_LAGO_X, LZ = PAIS_LAGO_Z;
	PaisPecaGirada(M, 1, M->Cor(TEXT("#6f5f44"), 0.95f), FVector(LX, -0.003f, LZ), FVector(PAIS_LAGO_RX * 2.f + 2.f, 0.01f, PAIS_LAGO_RZ * 2.f + 2.f), FRotator::ZeroRotator, false);
	PaisPecaGirada(M, 1, M->Cor(TEXT("#3f7fa8"), 0.06f), FVector(LX, 0.006f, LZ), FVector(PAIS_LAGO_RX * 2.f, 0.01f, PAIS_LAGO_RZ * 2.f), FRotator::ZeroRotator, false);
	for (int32 i = 0; i < 10; i++)
	{
		const float Ang = R.FRandRange(0.f, 2.f * UE_PI), Dist = R.FRandRange(0.35f, 0.8f);
		const float X = LX + FMath::Cos(Ang) * PAIS_LAGO_RX * Dist, Z = LZ + FMath::Sin(Ang) * PAIS_LAGO_RZ * Dist;
		const float D = R.FRandRange(0.4f, 0.7f);
		PaisDetalhe(M, 1, M->Cor(TEXT("#4f9a3c"), 0.6f), FVector(X, 0.013f, Z), FVector(D, 0.01f, D));
		if (i % 3 == 0)
			for (float Giro : { 0.f, 45.f })
				PaisPecaGirada(M, 0, M->Cor(TEXT("#f4a6c8"), 0.6f), FVector(X, 0.04f, Z), FVector(0.1f, 0.04f, 0.1f), FRotator(0.f, Giro, 0.f), false);
	}
	for (int32 g = 0; g < 4; g++)
	{
		// Touceiras de taboa na beira da agua.
		const float Ang = g * 1.6f + 0.7f;
		const float BX = LX + FMath::Cos(Ang) * (PAIS_LAGO_RX - 0.2f), BZ = LZ + FMath::Sin(Ang) * (PAIS_LAGO_RZ - 0.2f);
		for (int32 h = 0; h < 7; h++)
		{
			const float X = BX + R.FRandRange(-0.5f, 0.5f), Z = BZ + R.FRandRange(-0.5f, 0.5f), H = R.FRandRange(1.3f, 1.9f);
			const FRotator Giro(R.FRandRange(-7.f, 7.f), R.FRandRange(0.f, 180.f), R.FRandRange(-7.f, 7.f));
			const FVector Base = PaisU(X, 0.f, Z);
			M->Grupo(M->MalhaBasica(0), M->Cor(TEXT("#5b8c3a"), 0.9f), TEXT("pais-capim"), false, false)
				->AddInstance(FTransform(Giro, Base + Giro.RotateVector(FVector(0.f, 0.f, H * 50.f)), FVector(0.03f, 0.05f, H)));
			if (h % 2 == 0)
				M->Grupo(M->MalhaBasica(1), M->Cor(TEXT("#6b4226"), 0.9f), TEXT("pais-ss"), false, false)
					->AddInstance(FTransform(Giro, Base + Giro.RotateVector(FVector(0.f, 0.f, H * 92.f)), FVector(0.07f, 0.07f, 0.26f)));
		}
	}
	for (int32 i = 0; i < 18; i++)
	{
		const float Ang = i * 2.f * UE_PI / 18.f + R.FRandRange(-0.1f, 0.1f);
		const float D = R.FRandRange(0.4f, 0.9f);
		const float X = LX + FMath::Cos(Ang) * (PAIS_LAGO_RX + 0.4f), Z = LZ + FMath::Sin(Ang) * (PAIS_LAGO_RZ + 0.4f);
		if (FMath::Abs(X - LX) < 1.2f && Z > LZ) continue;   // passagem do trapiche
		PaisPecaGirada(M, 2, M->Cor(TonsPedra[i % UE_ARRAY_COUNT(TonsPedra)], 0.95f), FVector(X, D * 0.12f, Z), FVector(D, D * 0.5f, D * 0.8f), FRotator(0.f, R.FRandRange(0.f, 180.f), 0.f), true);
	}
	UMaterialInterface* MadeiraLago = M->Cor(TEXT("#8a6544"), 0.9f);
	M->Caixa(LX, 0.32f, LZ + PAIS_LAGO_RZ - 0.25f, 1.4f, 0.1f, 3.2f, MadeiraLago, TEXT("Trapiche do laguinho"));
	for (float Dx : { -0.6f, 0.6f })
		for (float Dz : { -1.4f, 1.4f })
			PaisPeca(M, 1, MadeiraLago, FVector(LX + Dx, 0.15f, LZ + PAIS_LAGO_RZ - 0.25f + Dz), FVector(0.12f, 0.36f, 0.12f));
	PaisBanco(M, LX + 5.5f, LZ + PAIS_LAGO_RZ + 2.6f, true, -1.f);

	// Quero-queros no campo a oeste e dois cupinzeiros.
	PaisQueroQuero(M, PaisU(-58.f, 0.f, -16.f), 30.f);
	PaisQueroQuero(M, PaisU(-60.5f, 0.f, -18.5f), 200.f);
	PaisQueroQuero(M, PaisU(-56.5f, 0.f, -21.5f), 120.f);
	for (const FVector2D& Cp : { FVector2D(-120.f, -70.f), FVector2D(110.f, -95.f) })
	{
		PaisPeca(M, 3, M->Cor(TEXT("#9a6b45"), 0.95f), FVector(Cp.X, 0.45f, Cp.Y), FVector(1.1f, 0.9f, 1.1f));
		PaisPeca(M, 2, M->Cor(TEXT("#9a6b45"), 0.95f), FVector(Cp.X, 0.15f, Cp.Y), FVector(1.3f, 0.5f, 1.3f));
	}
}

// ======================= coxilhas ao fundo =======================

void APaisagem::Morros()
{
	const int32 NX = FMath::RoundToInt((PAIS_MORRO_X1 - PAIS_MORRO_X0) / PAIS_MORRO_PASSO) + 1;
	const int32 NZ = FMath::RoundToInt((PAIS_MORRO_Z1 - PAIS_MORRO_Z0) / PAIS_MORRO_PASSO) + 1;
	TArray<FVector> Vert, Norm;
	TArray<int32> Tri;
	Vert.Reserve(NX * NZ);
	Norm.Reserve(NX * NZ);
	Tri.Reserve((NX - 1) * (NZ - 1) * 6);
	const float E = PAIS_MORRO_PASSO * 0.5f;
	for (int32 iz = 0; iz < NZ; iz++)
		for (int32 ix = 0; ix < NX; ix++)
		{
			const float X = PAIS_MORRO_X0 + ix * PAIS_MORRO_PASSO, Z = PAIS_MORRO_Z0 + iz * PAIS_MORRO_PASSO;
			Vert.Add(PaisU(X, PaisAlturaMorro(X, Z), Z));
			const float Dx = (PaisAlturaMorro(X + E, Z) - PaisAlturaMorro(X - E, Z)) / (2.f * E);
			const float Dz = (PaisAlturaMorro(X, Z + E) - PaisAlturaMorro(X, Z - E)) / (2.f * E);
			// Normal da Unity (-dx, 1, -dz) levada para os eixos da Unreal (z, x, y).
			Norm.Add(FVector(-Dz, -Dx, 1.f).GetSafeNormal());
		}
	for (int32 iz = 0; iz + 1 < NZ; iz++)
		for (int32 ix = 0; ix + 1 < NX; ix++)
		{
			const int32 A = iz * NX + ix, B = A + 1, C = A + NX, D = C + 1;
			Tri.Append({ A, B, C, B, D, C });
		}
	// Material de cor (duas faces); com colisao para quem andar ate la, sem sombra (sao enormes e baixos).
	M->Procedural(Vert, Tri, Norm, M->Cor(TEXT("#86b65a"), 0.95f), true, false);

	// Capoes de mata nativa nas coxilhas: araucarias e massas de mato.
	FRandomStream R(PAIS_SEMENTE + 31);
	const TCHAR* TonsMata[] = { TEXT("#3d6b34"), TEXT("#4a7a3a"), TEXT("#355f2e") };
	for (int32 g = 0, t = 0; g < 26 && t < 500; t++)
	{
		const float Ang = R.FRandRange(0.f, 2.f * UE_PI), Dist = R.FRandRange(PAIS_MORRO_INICIO + 60.f, 900.f);
		const float CX = FMath::Cos(Ang) * Dist, CZ = FMath::Sin(Ang) * Dist + PAIS_MORRO_CENTRO_Z;
		if (PaisAlturaMorro(CX, CZ) < 6.f) continue;
		g++;
		const int32 Quantas = R.RandRange(4, 9);
		for (int32 k = 0; k < Quantas; k++)
		{
			const float X = CX + R.FRandRange(-30.f, 30.f), Z = CZ + R.FRandRange(-30.f, 30.f);
			const float Y0 = PaisAlturaMorro(X, Z) - 0.3f;
			if (Y0 < 2.f) continue;
			if (R.FRand() < 0.6f)
				PaisAraucariaLonge(M, R, X, Y0, Z);
			else
				PaisPecaGirada(M, 2, M->Cor(TonsMata[R.RandHelper(UE_ARRAY_COUNT(TonsMata))], 0.95f), FVector(X, Y0 + 2.5f, Z),
					FVector(R.FRandRange(10.f, 18.f), R.FRandRange(6.f, 10.f), R.FRandRange(10.f, 18.f)), FRotator::ZeroRotator, false);
		}
	}
}

// ======================= canteiros da loja e da estufa =======================

void APaisagem::Jardins()
{
	const TArray<FString> Floridas = { TEXT("rosa"), TEXT("gerbera"), TEXT("crisantemo"), TEXT("kalanchoe"), TEXT("begonia"), TEXT("girassol") };
	const TArray<FString> Baixas = { TEXT("kalanchoe"), TEXT("begonia"), TEXT("violeta"), TEXT("gerbera") };
	// Frente da loja, dos dois lados da porta, embaixo do toldo.
	M->Canteiro(-3.85f, 14.55f, 4.1f, 0.6f, Floridas, 101);
	M->Canteiro(3.85f, 14.55f, 4.1f, 0.6f, Floridas, 102);
	// Laterais da loja.
	M->Canteiro(-6.65f, 9.f, 0.7f, 8.f, Baixas, 103);
	M->Canteiro(6.65f, 9.f, 0.7f, 8.f, Baixas, 104);
	// Frente da estufa (fora da porta e da subida da adutora).
	M->Canteiro(-4.3f, -23.35f, 6.6f, 0.6f, Floridas, 105);
	M->Canteiro(10.3f, -23.35f, 3.4f, 0.6f, Floridas, 106);
}

// ======================= vida: passaros, patos, carros e sons =======================

UInstancedStaticMeshComponent* APaisagem::GrupoAnimado(UStaticMesh* Malha, UMaterialInterface* Mat)
{
	UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
	G->SetupAttachment(RootComponent);
	G->SetMobility(EComponentMobility::Movable);
	G->SetStaticMesh(Malha);
	if (Mat) G->SetMaterial(0, Mat);
	G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	G->SetCastShadow(false);
	G->RegisterComponent();
	return G;
}

void APaisagem::NovoPassaro(int32 Cor, int32 Bando, const FVector& Pouso, float Giro, FRandomStream& R)
{
	if (!CorposPassaro.IsValidIndex(Cor) || !AsasPassaro.IsValidIndex(Cor)) return;
	FPaisPassaro P;
	P.Grupo = Cor;
	P.Bando = Bando;
	P.Pouso = Pouso;
	P.GiroPouso = Giro;
	P.Lugar = FVector(R.FRandRange(-450.f, 450.f), R.FRandRange(-450.f, 450.f), R.FRandRange(-150.f, 150.f));
	P.Fase = R.FRandRange(0.f, 10.f);
	P.Atraso = R.FRandRange(0.f, 2.5f);
	const FTransform Inicio(Pouso);
	P.Corpo = CorposPassaro[Cor]->AddInstance(Inicio, true);
	P.Cabeca = CorposPassaro[Cor]->AddInstance(Inicio, true);
	P.AsaE = AsasPassaro[Cor]->AddInstance(Inicio, true);
	P.AsaD = AsasPassaro[Cor]->AddInstance(Inicio, true);
	P.Cauda = AsasPassaro[Cor]->AddInstance(Inicio, true);
	Passaros.Add(P);
}

void APaisagem::CriarPassaros()
{
	FRandomStream R(PAIS_SEMENTE + 57);
	// Cores: andorinha (azul-preta), sabia (marrom), pardal e tico-tico.
	const TCHAR* Cores[] = { TEXT("#2b3242"), TEXT("#8a6a4a"), TEXT("#a08a68"), TEXT("#6b5a3a") };
	for (const TCHAR* Tom : Cores)
	{
		UMaterialInterface* Mat = M->Cor(Tom, 0.8f);
		CorposPassaro.Add(GrupoAnimado(M->MalhaBasica(2), Mat));
		AsasPassaro.Add(GrupoAnimado(M->MalhaBasica(0), Mat));
	}
	// Bandos: centro do laco (cm), raio, velocidade angular, periodo e tempo de voo.
	auto Bando = [](const FVector& Centro, float Raio, float Vel, float Periodo, float Voo, float Fase)
	{
		FPaisBando B;
		B.Centro = Centro;
		B.Raio = Raio;
		B.Vel = Vel;
		B.Periodo = Periodo;
		B.Voo = Voo;
		B.Fase = Fase;
		return B;
	};
	Bandos.Add(Bando(PaisU(0.f, 16.f, 22.f), 2500.f, 0.38f, 70.f, 20.f, 0.f));      // 0: andorinhas no fio em frente a loja
	Bandos.Add(Bando(PaisU(10.f, 20.f, 40.f), 3500.f, 0.3f, 95.f, 28.f, 30.f));     // 1: pardais no fio da praca
	Bandos.Add(Bando(PaisU(-25.f, 24.f, 60.f), 4500.f, 0.25f, 120.f, 35.f, 55.f));  // 2: sabias nos telhados
	Bandos.Add(Bando(PaisU(20.f, 30.f, 40.f), 7000.f, 0.16f, 90.f, 70.f, 10.f));    // 3: bando grande, quase sempre no ceu

	// Andorinhas enfileiradas no cabo em frente a loja.
	for (int32 i = 0, Idx = R.RandRange(0, FMath::Max(0, PousosFioLoja.Num() / 3)); i < 10 && PousosFioLoja.IsValidIndex(Idx); i++, Idx += R.RandRange(1, 3))
		NovoPassaro(0, 0, PousosFioLoja[Idx], R.FRand() < 0.5f ? 0.f : 180.f, R);
	for (int32 i = 0, Idx = R.RandRange(0, FMath::Max(0, PousosFioPraca.Num() / 3)); i < 8 && PousosFioPraca.IsValidIndex(Idx); i++, Idx += R.RandRange(1, 4))
		NovoPassaro(2 + (i % 2), 1, PousosFioPraca[Idx], R.FRand() < 0.5f ? 0.f : 180.f, R);
	for (int32 i = 0; i < 7 && PousosTelhado.Num() > 0; i++)
		NovoPassaro(1, 2, PousosTelhado[R.RandHelper(PousosTelhado.Num())], R.FRandRange(0.f, 360.f), R);
	for (int32 i = 0; i < 12 && PousosCopa.Num() > 0; i++)
		NovoPassaro(i % 3 == 0 ? 0 : 1 + R.RandHelper(3), 3, PousosCopa[R.RandHelper(PousosCopa.Num())] + FVector(R.FRandRange(-60.f, 60.f), R.FRandRange(-60.f, 60.f), 0.f), R.FRandRange(0.f, 360.f), R);

	// Dois patos brancos no laguinho.
	PartesPato.Add(GrupoAnimado(M->MalhaBasica(2), M->Cor(TEXT("#f7f7f2"), 0.8f)));
	PartesPato.Add(GrupoAnimado(M->MalhaBasica(2), M->Cor(TEXT("#f7f7f2"), 0.8f)));
	PartesPato.Add(GrupoAnimado(M->MalhaBasica(0), M->Cor(TEXT("#f39c12"), 0.6f)));
	const FVector CentroLago = PaisU(PAIS_LAGO_X, 0.011f, PAIS_LAGO_Z);
	const float RaiosPato[] = { 350.f, 220.f }, VelPato[] = { 0.12f, -0.09f };
	for (int32 i = 0; i < 2; i++)
	{
		FPaisPato P;
		P.Centro = CentroLago;
		P.Raio = RaiosPato[i];
		P.Vel = VelPato[i];
		P.Fase = i * 2.5f;
		Patos.Add(P);
		for (UInstancedStaticMeshComponent* G : PartesPato) G->AddInstance(FTransform(CentroLago), true);
	}
	AnimarPassaros(0.f);
	AnimarPatos(0.f);
}

void APaisagem::AnimarPassaros(float T)
{
	// A noite todos ficam pousados.
	const float Calma = 1.f - FMath::Clamp(NoiteAplicada, 0.f, 1.f);
	for (const FPaisPassaro& P : Passaros)
	{
		if (!Bandos.IsValidIndex(P.Bando)) continue;
		const FPaisBando& B = Bandos[P.Bando];
		float Ciclo = FMath::Fmod(T + B.Fase - P.Atraso, B.Periodo);
		if (Ciclo < 0.f) Ciclo += B.Periodo;
		float W = 0.f;
		if (Ciclo < B.Voo) W = PaisSuave(0.f, PAIS_DECOLAGEM, Ciclo) * (1.f - PaisSuave(B.Voo - PAIS_POUSO, B.Voo, Ciclo));
		W *= Calma;

		// Onde o bando esta agora no laco, e para onde aponta.
		const float A = T * B.Vel + B.Fase;
		const FVector Rumo(-FMath::Sin(A), FMath::Cos(A) * 0.75f, 0.f);
		const FQuat QVoo(FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(Rumo.Y, Rumo.X)), 0.f));
		const FVector NoBando = B.Centro + FVector(FMath::Cos(A) * B.Raio, FMath::Sin(A) * B.Raio * 0.75f, FMath::Sin(A * 0.7f) * 300.f)
			+ QVoo.RotateVector(P.Lugar) + FVector(0.f, 0.f, FMath::Sin(T * 2.3f + P.Fase) * 25.f);
		const FVector Pos = FMath::Lerp(P.Pouso, NoBando, W) + FVector(0.f, 0.f, FMath::Sin(W * UE_PI) * PAIS_ARCO_VOO);
		const bool bVoando = W > 0.02f;
		// Pousado: vira a cabeca de vez em quando.
		const FQuat Corpo = bVoando ? QVoo : FQuat(FRotator(0.f, P.GiroPouso + FMath::Sin(T * 0.5f + P.Fase) * 20.f, 0.f));

		UInstancedStaticMeshComponent* GC = CorposPassaro[P.Grupo];
		UInstancedStaticMeshComponent* GA = AsasPassaro[P.Grupo];
		GC->UpdateInstanceTransform(P.Corpo, FTransform(Corpo, Pos, FVector(0.17f, 0.08f, 0.085f)), true, false, true);
		GC->UpdateInstanceTransform(P.Cabeca, FTransform(Corpo, Pos + Corpo.RotateVector(FVector(8.f, 0.f, 4.f)), FVector(0.075f)), true, false, true);
		const float Bate = bVoando ? 40.f * FMath::Sin(T * 16.f + P.Fase) - 5.f : 80.f;
		const float Desl = bVoando ? 10.f : 1.5f;
		const FVector TamAsa = bVoando ? FVector(0.1f, 0.13f, 0.008f) : FVector(0.12f, 0.07f, 0.008f);
		for (float Lado : { -1.f, 1.f })
		{
			const FQuat Asa = Corpo * FQuat(FRotator(0.f, 0.f, Lado * Bate));
			GA->UpdateInstanceTransform(Lado < 0.f ? P.AsaE : P.AsaD, FTransform(Asa, Pos + Asa.RotateVector(FVector(-1.f, Lado * Desl, 0.f)), TamAsa), true, false, true);
		}
		GA->UpdateInstanceTransform(P.Cauda, FTransform(Corpo * FQuat(FRotator(10.f, 0.f, 0.f)), Pos + Corpo.RotateVector(FVector(-11.f, 0.f, 1.5f)), FVector(0.08f, 0.045f, 0.008f)), true, false, true);
	}
	for (UInstancedStaticMeshComponent* G : CorposPassaro) if (G) G->MarkRenderStateDirty();
	for (UInstancedStaticMeshComponent* G : AsasPassaro) if (G) G->MarkRenderStateDirty();
}

void APaisagem::AnimarPatos(float T)
{
	if (PartesPato.Num() < 3) return;
	for (int32 i = 0; i < Patos.Num(); i++)
	{
		const FPaisPato& P = Patos[i];
		const float A = T * P.Vel + P.Fase;
		const FVector Pos = P.Centro + FVector(FMath::Cos(A) * P.Raio, FMath::Sin(A) * P.Raio * 0.8f, FMath::Sin(T * 1.7f + P.Fase) * 0.8f);
		const FVector Rumo(-FMath::Sin(A) * P.Vel, FMath::Cos(A) * P.Vel * 0.8f, 0.f);
		const FQuat Q(FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(Rumo.Y, Rumo.X)), 0.f));
		PartesPato[0]->UpdateInstanceTransform(i, FTransform(Q, Pos + FVector(0.f, 0.f, 7.f), FVector(0.42f, 0.26f, 0.2f)), true, false, true);
		PartesPato[1]->UpdateInstanceTransform(i, FTransform(Q, Pos + Q.RotateVector(FVector(17.f, 0.f, 22.f)), FVector(0.15f)), true, false, true);
		PartesPato[2]->UpdateInstanceTransform(i, FTransform(Q, Pos + Q.RotateVector(FVector(26.f, 0.f, 20.f)), FVector(0.09f, 0.05f, 0.025f)), true, false, true);
	}
	for (UInstancedStaticMeshComponent* G : PartesPato) if (G) G->MarkRenderStateDirty();
}

USceneComponent* APaisagem::NovoCarro(const FString& Pintura)
{
	USceneComponent* Chassi = NewObject<USceneComponent>(this);
	Chassi->SetupAttachment(RootComponent);
	Chassi->SetMobility(EComponentMobility::Movable);
	Chassi->RegisterComponent();
	TArray<FPaisPecaCarro> Pecas;
	PaisPecasCarro(Pecas);
	UMaterialInterface* Farol = MatLampada ? static_cast<UMaterialInterface*>(MatLampada) : M->Emissivo(TEXT("#fff4d6"), 2.f);
	UMaterialInterface* Mats[] = { M->Cor(Pintura, 0.35f, 0.1f), M->Cor(TEXT("#2c3e50"), 0.1f, 0.2f), M->Cor(TEXT("#1b1b1b"), 0.9f),
		Farol, M->Emissivo(TEXT("#ff2a2a"), 1.5f), M->Cor(TEXT("#c8c8c8"), 0.3f, 0.9f) };
	for (const FPaisPecaCarro& P : Pecas)
	{
		UStaticMeshComponent* Peca = NewObject<UStaticMeshComponent>(this);
		Peca->SetMobility(EComponentMobility::Movable);
		Peca->SetupAttachment(Chassi);
		Peca->SetStaticMesh(M->MalhaBasica(P.Malha));
		Peca->SetRelativeTransform(FTransform(P.Giro, P.Pos, P.Tam));
		Peca->SetMaterial(0, Mats[P.Mat]);
		Peca->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Peca->SetCastShadow(P.bSombra);
		Peca->RegisterComponent();
	}
	return Chassi;
}

void APaisagem::CriarCarros()
{
	for (int32 i = 0; i < PAIS_CARROS; i++)
	{
		FPaisCarro C;
		C.Faixa = i % 2;
		C.bAtivo = i < 2;
		// Os que comecam esperando ficam alem do fim da rua (o som do motor fica fora do alcance).
		const float Sentido = C.Faixa == 0 ? 1.f : -1.f;
		C.X = C.bAtivo ? (i == 0 ? -60.f : 70.f) : -Sentido * (PAIS_CARRO_LIMITE + 10.f);
		C.Vel = Sorte.FRandRange(PAIS_CARRO_VEL_MIN, PAIS_CARRO_VEL_MAX);
		C.Espera = 6.f + i * 5.f;
		USceneComponent* Chassi = NovoCarro(PAIS_PINTURAS[Sorte.RandHelper(PAIS_N_PINTURAS)]);
		Chassi->SetWorldRotation(FRotator(0.f, C.Faixa == 0 ? 90.f : -90.f, 0.f));
		Chassi->SetVisibility(C.bAtivo, true);
		CarrosRaiz.Add(Chassi);
		const float Z = C.Faixa == 0 ? PAIS_FAIXA_IDA_Z : PAIS_FAIXA_VOLTA_Z;
		CarrosSom.Add(M->Som(TEXT("motor_rodando"), PaisU(C.X, 0.6f, Z), PAIS_VOL_MOTOR, PAIS_ALCANCE_MOTOR, true));
		Carros.Add(C);
	}
	AnimarCarros(0.f);
}

void APaisagem::AnimarCarros(float Dt)
{
	for (int32 i = 0; i < Carros.Num(); i++)
	{
		FPaisCarro& C = Carros[i];
		USceneComponent* Chassi = CarrosRaiz.IsValidIndex(i) ? CarrosRaiz[i] : nullptr;
		if (!Chassi) continue;
		const float Sentido = C.Faixa == 0 ? 1.f : -1.f;
		const float Inicio = -Sentido * PAIS_CARRO_LIMITE;
		if (!C.bAtivo)
		{
			C.Espera -= Dt;
			if (C.Espera <= 0.f)
			{
				// So entra com a faixa livre perto do comeco, e nunca mais rapido que o carro da frente.
				bool bLivre = true;
				float VelMax = PAIS_CARRO_VEL_MAX;
				for (int32 j = 0; j < Carros.Num(); j++)
				{
					if (j == i || !Carros[j].bAtivo || Carros[j].Faixa != C.Faixa) continue;
					if (FMath::Abs(Carros[j].X - Inicio) < PAIS_CARRO_FOLGA) bLivre = false;
					VelMax = FMath::Min(VelMax, Carros[j].Vel);
				}
				if (!bLivre)
					C.Espera = 1.5f;
				else
				{
					C.bAtivo = true;
					C.X = Inicio;
					C.Vel = Sorte.FRandRange(PAIS_CARRO_VEL_MIN, FMath::Max(PAIS_CARRO_VEL_MIN, VelMax));
					Chassi->SetVisibility(true, true);
				}
			}
		}
		if (C.bAtivo)
		{
			C.X += Sentido * C.Vel * Dt;
			if (FMath::Abs(C.X) > PAIS_CARRO_LIMITE)
			{
				C.bAtivo = false;
				C.Espera = Sorte.FRandRange(PAIS_CARRO_ESPERA_MIN, PAIS_CARRO_ESPERA_MAX);
				Chassi->SetVisibility(false, true);
			}
		}
		const FVector Pos = PaisU(C.X, 0.f, C.Faixa == 0 ? PAIS_FAIXA_IDA_Z : PAIS_FAIXA_VOLTA_Z);
		Chassi->SetWorldLocation(Pos);
		// O som acompanha o carro; parado no fim da rua (200 m) fica fora do alcance.
		if (CarrosSom.IsValidIndex(i) && CarrosSom[i]) CarrosSom[i]->SetWorldLocation(Pos + FVector(0.f, 0.f, 60.f));
	}
}

void APaisagem::CriarSons()
{
	// Vento baixo sempre (segue o jogador) e passaros de dia, perto das matas.
	SomVento = M->Som(TEXT("vento"), PaisU(0.f, 2.f, 10.f), PAIS_VOL_VENTO, PAIS_ALCANCE_VENTO, true);
	const FVector Pontos[] = { PaisU(0.f, 8.f, 55.f), PaisU(-80.f, 6.f, -30.f), PaisU(40.f, 8.f, -128.f), PaisU(95.f, 6.f, -40.f) };
	for (const FVector& P : Pontos)
		if (UAudioComponent* A = M->Som(TEXT("passaros"), P, PAIS_VOL_PASSAROS, PAIS_ALCANCE_PASSAROS, false))
			SonsPassaros.Add(A);
	bSonsDeDia = false;
}

void APaisagem::AtualizarSons()
{
	if (SomVento)
		if (APawn* Jogador = UGameplayStatics::GetPlayerPawn(this, 0))
			SomVento->SetWorldLocation(Jogador->GetActorLocation() + FVector(0.f, 0.f, 150.f));
	const float Hora = M->HoraDoDia();
	const bool bDia = Hora > PAIS_PASSAROS_ACORDAM && Hora < PAIS_PASSAROS_DORMEM;
	if (bDia == bSonsDeDia) return;
	bSonsDeDia = bDia;
	for (UAudioComponent* A : SonsPassaros)
	{
		if (!A) continue;
		if (bDia) A->FadeIn(4.f, 1.f);
		else A->FadeOut(4.f, 0.f);
	}
}

void APaisagem::AtualizarNoite(bool bForcar)
{
	const float Noite = PaisFatorNoite(M->HoraDoDia());
	if (!bForcar && FMath::Abs(Noite - NoiteAplicada) < PAIS_PASSO_NOITE) return;
	NoiteAplicada = Noite;
	if (MatLampada) MatLampada->SetScalarParameterValue(TEXT("Forca"), Noite * PAIS_LAMPADA_NOITE);
	if (MatJanela)
	{
		// De dia vidro azulado refletindo o ceu; a noite luz amarelada de dentro de casa.
		const FLinearColor Dia = AMundoFlor::HexCor(TEXT("#9fb8c8"));
		const FLinearColor Acesa = AMundoFlor::HexCor(TEXT("#ffd9a0"));
		const FLinearColor Tom = Dia + (Acesa - Dia) * Noite;
		MatJanela->SetVectorParameterValue(TEXT("Cor"), Tom);
		MatJanela->SetVectorParameterValue(TEXT("Color"), Tom);
		MatJanela->SetScalarParameterValue(TEXT("Forca"), Noite * PAIS_JANELA_NOITE);
	}
	for (int32 i = 0; i < LuzesRua.Num(); i++)
		if (UPointLightComponent* L = LuzesRua[i])
		{
			L->SetIntensity(Noite * (ForcaLuzes.IsValidIndex(i) ? ForcaLuzes[i] : PAIS_LUZ_RUA_CD));
			L->SetVisibility(Noite > 0.01f);
		}
}
