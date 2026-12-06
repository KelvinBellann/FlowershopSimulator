// Balcao do caixa da loja (agente CAIXA): movel, ponto de venda, embalagens, impulso, placas, tapetes e a tela do PDV.
#include "Caixa.h"
#include "BuqueGeo.h"
#include "BuqueCatalogo.h"
#include "HastesCorte.h"
#include "MundoFlor.h"
#include "Loja.h"
#include "Cliente.h"
#include "Clientela.h"
#include "Buques.h"
#include "Gestao.h"
#include "FlorUI.h"
#include "FlorTela.h"
#include "ProceduralMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

// >>> CAIXA_GEO (trecho compilado tambem fora da engine pelo teste de render: so usa FBuqueGeo, HastesCorte e o kit de cores)
namespace
{
	// ---------- medidas do balcao (metros Unity: x direita, y cima, z frente/rua; mesmas do LOJA_CAIXA_* do Loja.cpp) ----------
	constexpr float CAIXA_X0 = 2.0f, CAIXA_X1 = 5.2f;             // ponta a ponta (centro x 3,6; 3,2 m)
	constexpr float CAIXA_ZA = 8.2f, CAIXA_ZC = 9.0f;             // face da atendente / face do cliente
	constexpr float CAIXA_ALT = 0.95f, CAIXA_TOPO = 1.0f;         // corpo e tampo de 5 cm (onde as coisas apoiam)
	constexpr float CAIXA_BEIRAL_C = 0.06f, CAIXA_BEIRAL_A = 0.04f, CAIXA_BEIRAL_L = 0.03f;   // tampo passando do corpo
	constexpr float CAIXA_RODAPE = 0.1f;                           // rodape recuado
	constexpr float CAIXA_VASO_RAIO = 5.5f, CAIXA_VASO_ALT = 19.f;  // vaso de vidro das flores do balcao (cm)
	constexpr float CAIXA_VASO_PAREDE = 0.35f;                     // parede do vidro (a mesma do ObjVasoVidro)
	constexpr float CAIXA_FRISO = 0.93f;                           // topo da frente: 2 cm de sombra embaixo do tampo
	constexpr float CAIXA_NICHO_FUNDO = 8.78f;                     // fundo dos nichos do lado do cliente
	constexpr float CAIXA_PRAT_FUNDO = 8.6f;                       // fundo das prateleiras abertas do lado da atendente
	// Frente do cliente em tres vaos: nicho da esquerda, ripado com a placa CAIXA, nicho da direita.
	constexpr float CAIXA_E0 = 2.06f, CAIXA_E1 = 2.95f, CAIXA_R0 = 3.01f, CAIXA_R1 = 4.39f, CAIXA_D0 = 4.45f, CAIXA_D1 = 5.14f;
	constexpr float CAIXA_NICHO_PISO = 0.18f, CAIXA_NICHO_PRAT = 0.52f, CAIXA_NICHO_TETO = 0.86f, CAIXA_BORDA = 0.18f;   // piso do nicho = topo do trilho
	constexpr float CAIXA_RIPA_PASSO = 0.062f, CAIXA_RIPA_LARG = 0.045f;
	// Lado da atendente: gavetas do ALojaFlor (GavetasDoBalcao: 4 x 0,74 m em x 2,4/3,2/4,0/4,8, y 0,72..0,88) e prateleiras.
	constexpr float CAIXA_GAV_Y0 = 0.72f, CAIXA_GAV_Y1 = 0.88f, CAIXA_GAV_FUNDO = 8.74f;
	const float CAIXA_MONTANTES[][2] = { { 2.0f, 2.03f }, { 2.77f, 2.83f }, { 3.57f, 3.63f }, { 4.37f, 4.43f }, { 5.17f, 5.2f } };
	constexpr float CAIXA_PRAT_Y = 0.4f;                           // prateleira do meio (embaixo das gavetas)
	// Ponto de venda: carcaca da gaveta do dinheiro (a gaveta e do ALojaFlor: x 4,04..4,46, z 8,3..8,7, y 1,0..1,1).
	constexpr float CAIXA_PDV_X = 4.25f, CAIXA_PDV_Z0 = 8.3f, CAIXA_PDV_Z1 = 8.7f, CAIXA_PDV_MEIA = 0.21f, CAIXA_PDV_ALT = 0.1f;
	// Telas (cm): monitor do PDV virado para a atendente e visor do cliente (mesmo render target 16:10).
	constexpr float CAIXA_MON_L = 34.f, CAIXA_MON_A = 21.25f, CAIXA_MON_INCL = 12.f, CAIXA_MON_Y = 1.36f, CAIXA_MON_Z = 8.5f;
	constexpr float CAIXA_VIS_L = 17.6f, CAIXA_VIS_A = 11.f, CAIXA_VIS_INCL = 15.f, CAIXA_VIS_Y = 1.27f, CAIXA_VIS_Z = 8.78f;
	constexpr float CAIXA_HASTE_Z = 8.565f;                        // haste do monitor
	constexpr float CAIXA_TELA_FRENTE = 0.25f;                     // cm: o quad da tela fica na frente da moldura
	// Placa CAIXA pendurada, pendentes e forro.
	constexpr float CAIXA_TETO = 3.6f;
	constexpr float CAIXA_PLACA_X = 3.6f, CAIXA_PLACA_Y = 2.78f, CAIXA_PLACA_Z = 8.6f, CAIXA_PLACA_L = 0.74f, CAIXA_PLACA_A = 0.3f, CAIXA_PLACA_E = 0.03f;
	const float CAIXA_PENDENTES_X[] = { 2.72f, 4.48f };
	constexpr float CAIXA_PENDENTE_Y = 2.34f, CAIXA_PENDENTE_Z = 8.6f, CAIXA_PENDENTE_RAIO = 16.f;
	// Tapetes: o do cliente marca onde se paga (primeiro lugar da fila em z 9,75); a esteira e da atendente.
	constexpr float CAIXA_PISO_Y = 0.037f;                         // em cima do ladrilho
	constexpr float CAIXA_TAPETE_X = 3.6f, CAIXA_TAPETE_Z = 9.86f, CAIXA_TAPETE_L = 1.1f, CAIXA_TAPETE_P = 0.74f;
	constexpr float CAIXA_ESTEIRA_X = 3.6f, CAIXA_ESTEIRA_Z = 7.65f, CAIXA_ESTEIRA_L = 1.7f, CAIXA_ESTEIRA_P = 0.55f;
	// Quadro de avisos na lateral esquerda do balcao (virado para quem vem da porta).
	constexpr float CAIXA_AVISOS_X = 1.958f, CAIXA_AVISOS_Y = 0.6f, CAIXA_AVISOS_Z = 8.52f, CAIXA_AVISOS_L = 46.f, CAIXA_AVISOS_A = 34.f;
	// Plaquinha do PIX (de frente para o cliente, inclinada 10 graus para tras) e vitrine de mimos.
	constexpr float CAIXA_PIX_X = 4.64f, CAIXA_PIX_Z = 8.93f, CAIXA_PIX_INCL = 10.f, CAIXA_PIX_L = 11.f, CAIXA_PIX_A = 15.f;
	constexpr float CAIXA_MIMOS_X = 2.37f, CAIXA_MIMOS_Z = 8.85f;
	// Lugar livre no tampo (lado do cliente) onde o NPC pousa o item comprado: U(3,72; 1,0; 8,84). Nada de enfeite num raio
	// de ~17 cm dali (campainha em x 3,22, maquininha em x 4,01).
	constexpr int32 CAIXA_QR = 21;                                 // modulos do codigo QR da plaquinha

	FVector CaixaU(float X, float Y, float Z) { return AMundoFlor::U(X, Y, Z); }

	/** Bloco pelos limites (metros Unity), no espaco da Base atual. */
	void CaixaBloco(FBuqueGeo& G, UMaterialInterface* Mat, float X0, float X1, float Y0, float Y1, float Z0, float Z1)
	{
		G.Caixa(Mat, CaixaU((X0 + X1) * 0.5f, (Y0 + Y1) * 0.5f, (Z0 + Z1) * 0.5f), FVector((Z1 - Z0) * 50.f, (X1 - X0) * 50.f, (Y1 - Y0) * 50.f));
	}

	/** Caixa em cm no espaco local do objeto (Base): centro e medidas inteiras. */
	void CaixaCm(FBuqueGeo& G, UMaterialInterface* Mat, float CX, float CY, float CZ, float SX, float SY, float SZ, const FQuat& Giro = FQuat::Identity)
	{
		G.Caixa(Mat, FVector(CX, CY, CZ), FVector(SX * 0.5f, SY * 0.5f, SZ * 0.5f), Giro);
	}

	/** Contorno de retangulo de cantos redondos no plano XY (anti-horario, para FBuqueGeo::Placa). */
	TArray<FVector2D> CaixaRetRedondo(float X0, float X1, float Y0, float Y1, float Raio, int32 Passos = 3)
	{
		TArray<FVector2D> C;
		const FVector2D Cantos[] = { FVector2D(X1 - Raio, Y0 + Raio), FVector2D(X1 - Raio, Y1 - Raio), FVector2D(X0 + Raio, Y1 - Raio), FVector2D(X0 + Raio, Y0 + Raio) };
		for (int32 k = 0; k < 4; k++)
			for (int32 i = 0; i <= Passos; i++)
			{
				const float A = FMath::DegreesToRadians(-90.f + 90.f * k + 90.f * i / Passos);
				C.Add(Cantos[k] + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Raio);
			}
		return C;
	}

	/** Elipse (anti-horaria) no plano XY. */
	TArray<FVector2D> CaixaElipse(float CX, float CY, float RX, float RY, int32 Lados = 16)
	{
		TArray<FVector2D> C;
		for (int32 i = 0; i < Lados; i++)
		{
			const float A = 2.f * UE_PI * i / Lados;
			C.Add(FVector2D(CX + FMath::Cos(A) * RX, CY + FMath::Sin(A) * RY));
		}
		return C;
	}

	/** Cilindro fechado de eixo qualquer (local), centrado em Centro. */
	void CaixaCilindro(FBuqueGeo& G, UMaterialInterface* Mat, const FVector& Centro, const FVector& Eixo, float Raio, float Comp, int32 Lados = 16)
	{
		G.Xf = FTransform(FQuat::FindBetweenNormals(FVector::UpVector, Eixo.GetSafeNormal()), Centro);
		G.Torno(Mat, { FVector2D(0.f, -Comp * 0.5f), FVector2D(Raio, -Comp * 0.5f), FVector2D(Raio, Comp * 0.5f), FVector2D(0.f, Comp * 0.5f) }, Lados);
		G.Xf = FTransform::Identity;
	}

	/** Poe a Base num lugar da loja (metros Unity) com giro em graus; CaixaSolta volta para o espaco do mundo. */
	void CaixaLugar(FBuqueGeo& G, float X, float Y, float Z, float Yaw, float Pitch = 0.f)
	{
		G.Base = FTransform(FRotator(Pitch, Yaw, 0.f), CaixaU(X, Y, Z));
	}
	void CaixaSolta(FBuqueGeo& G) { G.Base = FTransform::Identity; }

	/** Onde ficam as telas (cm do mundo; X local = para onde a tela olha). */
	FTransform CaixaMonitorXf() { return FTransform(FRotator(CAIXA_MON_INCL, 180.f, 0.f), CaixaU(CAIXA_PDV_X, CAIXA_MON_Y, CAIXA_MON_Z)); }
	FTransform CaixaVisorXf() { return FTransform(FRotator(CAIXA_VIS_INCL, 0.f, 0.f), CaixaU(CAIXA_PDV_X, CAIXA_VIS_Y, CAIXA_VIS_Z)); }
	FTransform CaixaPixXf() { return FTransform(FRotator(CAIXA_PIX_INCL, 0.f, 0.f), CaixaU(CAIXA_PIX_X, CAIXA_TOPO + 0.008f, CAIXA_PIX_Z)); }
	FTransform CaixaAvisosXf() { return FTransform(FRotator(0.f, -90.f, 0.f), CaixaU(CAIXA_AVISOS_X, CAIXA_AVISOS_Y, CAIXA_AVISOS_Z)); }

	/** Bilhetes do quadro de avisos (cm no quadro: Y de lado, Z para cima): centro, medidas, giro, cor. */
	struct FCaixaBilhete { float Y, Z, L, A, Giro; const TCHAR* Cor; };
	const FCaixaBilhete CAIXA_BILHETES[] = {
		{ -11.f, 6.5f, 16.f, 11.f, -4.f, TEXT("#fff3b0") },    // "ENTREGAMOS"
		{ 9.5f, 5.5f, 15.f, 12.f, 3.f, TEXT("#f8cddc") },      // "BUQUES SOB ENCOMENDA"
		{ -10.f, -8.f, 13.f, 9.f, 2.f, TEXT("#cdeedb") },
		{ 10.f, -8.5f, 12.f, 10.f, -5.f, TEXT("#ffffff") },
	};

	// ======================= movel =======================

	void CaixaCorpo(FBuqueGeo& G, AMundoFlor* M)
	{
		UMaterialInterface* Tampo = M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#d9ae7e")));
		UMaterialInterface* Verde = M->Cor(TEXT("#2e6b4f"), 0.5f);
		UMaterialInterface* VerdeEscuro = M->Cor(TEXT("#1f3d30"), 0.6f);
		UMaterialInterface* FundoRipa = M->Cor(TEXT("#3a2a1e"), 0.9f);
		UMaterialInterface* Ripas[] = { M->Cor(TEXT("#c8955f"), 0.7f), M->Cor(TEXT("#bb8752"), 0.7f), M->Cor(TEXT("#d2a06a"), 0.7f) };
		UMaterialInterface* Creme = M->Cor(TEXT("#f7f3ea"), 0.7f);
		UMaterialInterface* Interior = M->Cor(TEXT("#efe6d6"), 0.85f);
		UMaterialInterface* Escuro = M->Cor(TEXT("#4a3b2e"), 0.9f);
		UMaterialInterface* Dourado = M->Cor(TEXT("#d4a64a"), 0.3f, 0.7f);
		UMaterialInterface* Prateleira = M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#e8c9a0")));
		const float ZF = CAIXA_ZC;

		// Tampo de madeira macica de 5 cm com cantos arredondados, passando do corpo dos quatro lados.
		G.Placa(Tampo, CaixaRetRedondo((CAIXA_ZA - CAIXA_BEIRAL_A) * 100.f, (CAIXA_ZC + CAIXA_BEIRAL_C) * 100.f,
			(CAIXA_X0 - CAIXA_BEIRAL_L) * 100.f, (CAIXA_X1 + CAIXA_BEIRAL_L) * 100.f, 3.f), CAIXA_ALT * 100.f, CAIXA_TOPO * 100.f);
		// Miolo (atras de tudo) e rodape verde-escuro recuado.
		CaixaBloco(G, Escuro, CAIXA_X0 + 0.03f, CAIXA_X1 - 0.03f, CAIXA_RODAPE, CAIXA_GAV_Y0 - 0.03f, CAIXA_PRAT_FUNDO, CAIXA_NICHO_FUNDO);
		CaixaBloco(G, Escuro, CAIXA_X0 + 0.03f, CAIXA_X1 - 0.03f, CAIXA_GAV_Y0 - 0.03f, CAIXA_ALT, CAIXA_GAV_FUNDO, CAIXA_NICHO_FUNDO);
		CaixaBloco(G, VerdeEscuro, CAIXA_X0 + 0.03f, CAIXA_X1 - 0.03f, 0.f, CAIXA_RODAPE, CAIXA_ZA + 0.05f, ZF - 0.03f);

		// ---- Frente do cliente: postes e travessas verdes, dois nichos e o ripado de madeira no meio ----
		const float Postes[][2] = { { CAIXA_X0, CAIXA_E0 }, { CAIXA_E1, CAIXA_R0 }, { CAIXA_R1, CAIXA_D0 }, { CAIXA_D1, CAIXA_X1 } };
		// (pecas encostadas, sem sobrepor: faces coplanares sobrepostas piscam)
		for (const auto& P : Postes) CaixaBloco(G, Verde, P[0], P[1], CAIXA_BORDA, CAIXA_NICHO_TETO, CAIXA_NICHO_FUNDO, ZF);
		CaixaBloco(G, Verde, CAIXA_X0, CAIXA_X1, CAIXA_NICHO_TETO, CAIXA_FRISO, CAIXA_NICHO_FUNDO, ZF);
		CaixaBloco(G, Verde, CAIXA_X0, CAIXA_X1, CAIXA_RODAPE, CAIXA_BORDA, CAIXA_NICHO_FUNDO, ZF);
		const float Nichos[][2] = { { CAIXA_E0, CAIXA_E1 }, { CAIXA_D0, CAIXA_D1 } };
		for (const auto& N : Nichos)
		{
			CaixaBloco(G, Interior, N[0], N[1], CAIXA_BORDA, CAIXA_NICHO_TETO, CAIXA_NICHO_FUNDO, CAIXA_NICHO_FUNDO + 0.02f);      // fundo
			CaixaBloco(G, Prateleira, N[0], N[1], CAIXA_NICHO_PRAT - 0.02f, CAIXA_NICHO_PRAT, CAIXA_NICHO_FUNDO + 0.02f, ZF - 0.012f);
			CaixaBloco(G, Dourado, N[0], N[1], CAIXA_NICHO_PRAT - 0.018f, CAIXA_NICHO_PRAT - 0.004f, ZF - 0.012f, ZF - 0.006f);   // filete de latao
		}
		// Ripado: fundo escuro e ripas verticais com tons alternados (as frestas fazem sombra).
		CaixaBloco(G, FundoRipa, CAIXA_R0, CAIXA_R1, CAIXA_BORDA, CAIXA_NICHO_TETO, ZF - 0.05f, ZF - 0.025f);
		{
			const int32 N = FMath::FloorToInt((CAIXA_R1 - CAIXA_R0) / CAIXA_RIPA_PASSO);
			const float Inicio = CAIXA_R0 + (CAIXA_R1 - CAIXA_R0 - N * CAIXA_RIPA_PASSO) * 0.5f + (CAIXA_RIPA_PASSO - CAIXA_RIPA_LARG) * 0.5f;
			for (int32 i = 0; i < N; i++)
			{
				const float X = Inicio + i * CAIXA_RIPA_PASSO;
				CaixaBloco(G, Ripas[(i * 7) % 3], X, X + CAIXA_RIPA_LARG, CAIXA_BORDA, CAIXA_NICHO_TETO, ZF - 0.025f, ZF);
			}
		}
		// Placa "CAIXA" no ripado (o texto e do ator): verde com moldura dourada.
		{
			const float XP = (CAIXA_R0 + CAIXA_R1) * 0.5f;
			CaixaBloco(G, Dourado, XP - 0.34f, XP + 0.34f, 0.565f, 0.775f, ZF, ZF + 0.012f);
			CaixaBloco(G, Verde, XP - 0.32f, XP + 0.32f, 0.582f, 0.758f, ZF + 0.012f, ZF + 0.018f);
		}

		// ---- Laterais: fundo verde, ripas de madeira e poste verde no canto da atendente ----
		for (int32 Lado = 0; Lado < 2; Lado++)
		{
			const float XF = Lado == 0 ? CAIXA_X0 : CAIXA_X1;
			const float Fora = Lado == 0 ? -1.f : 1.f;
			const float XIn = XF - Fora * 0.02f;
			CaixaBloco(G, Verde, FMath::Min(XF, XIn), FMath::Max(XF, XIn), CAIXA_BORDA, CAIXA_NICHO_TETO, CAIXA_ZA + 0.06f, CAIXA_NICHO_FUNDO);
			CaixaBloco(G, Verde, FMath::Min(XF, XF - Fora * 0.05f), FMath::Max(XF, XF - Fora * 0.05f), CAIXA_RODAPE, CAIXA_FRISO, CAIXA_ZA, CAIXA_ZA + 0.06f);
			const float XOut = XF + Fora * 0.022f;
			const int32 N = FMath::FloorToInt((CAIXA_NICHO_FUNDO - CAIXA_ZA - 0.06f) / CAIXA_RIPA_PASSO);
			const float Inicio = CAIXA_ZA + 0.06f + (CAIXA_NICHO_FUNDO - CAIXA_ZA - 0.06f - N * CAIXA_RIPA_PASSO) * 0.5f + (CAIXA_RIPA_PASSO - CAIXA_RIPA_LARG) * 0.5f;
			for (int32 i = 0; i < N; i++)
			{
				const float Z = Inicio + i * CAIXA_RIPA_PASSO;
				CaixaBloco(G, Ripas[(i * 5 + Lado) % 3], FMath::Min(XF, XOut), FMath::Max(XF, XOut), CAIXA_BORDA, CAIXA_NICHO_TETO, Z, Z + CAIXA_RIPA_LARG);
			}
			CaixaBloco(G, Verde, FMath::Min(XF, XOut), FMath::Max(XF, XOut), CAIXA_NICHO_TETO, CAIXA_FRISO, CAIXA_ZA + 0.06f, CAIXA_NICHO_FUNDO);
			CaixaBloco(G, Verde, FMath::Min(XF, XOut), FMath::Max(XF, XOut), CAIXA_RODAPE, CAIXA_BORDA, CAIXA_ZA + 0.06f, CAIXA_NICHO_FUNDO);
		}

		// ---- Lado da atendente (creme, como as frentes das gavetas): travessa, montantes, vao das gavetas e prateleiras ----
		const float ZA = CAIXA_ZA;
		CaixaBloco(G, Creme, CAIXA_X0, CAIXA_X1, CAIXA_GAV_Y1, CAIXA_FRISO, ZA, ZA + 0.04f);
		CaixaBloco(G, Creme, CAIXA_X0, CAIXA_X1, CAIXA_GAV_Y0 - 0.03f, CAIXA_GAV_Y0, ZA, CAIXA_GAV_FUNDO);
		CaixaBloco(G, Escuro, CAIXA_X0, CAIXA_X1, CAIXA_GAV_Y0, CAIXA_GAV_Y1, CAIXA_GAV_FUNDO - 0.02f, CAIXA_GAV_FUNDO);
		CaixaBloco(G, Creme, CAIXA_X0, CAIXA_X1, CAIXA_RODAPE, CAIXA_RODAPE + 0.03f, ZA, CAIXA_PRAT_FUNDO);
		CaixaBloco(G, Interior, CAIXA_X0, CAIXA_X1, CAIXA_RODAPE, CAIXA_GAV_Y0 - 0.03f, CAIXA_PRAT_FUNDO - 0.015f, CAIXA_PRAT_FUNDO);
		CaixaBloco(G, Creme, CAIXA_X0, CAIXA_X1, CAIXA_PRAT_Y - 0.02f, CAIXA_PRAT_Y, ZA + 0.01f, CAIXA_PRAT_FUNDO);
		for (const auto& Mt : CAIXA_MONTANTES)
		{
			CaixaBloco(G, Creme, Mt[0], Mt[1], CAIXA_GAV_Y0, CAIXA_GAV_Y1, ZA, ZA + 0.04f);
			CaixaBloco(G, Escuro, Mt[0], Mt[1], CAIXA_GAV_Y0, CAIXA_GAV_Y1, ZA + 0.04f, CAIXA_GAV_FUNDO);
			CaixaBloco(G, Creme, Mt[0], Mt[1], CAIXA_RODAPE, CAIXA_GAV_Y0 - 0.03f, ZA, CAIXA_PRAT_FUNDO);
		}
	}

	// ======================= prateleiras da atendente e nichos do cliente =======================

	/** Pilha de folhas (sacolas dobradas, papel de seda), cm do mundo a partir de Base (metros Unity). */
	void CaixaPilha(FBuqueGeo& G, const TArray<UMaterialInterface*>& Mats, float X, float Y, float Z, int32 N, float L, float P, float Esp, int32 Semente)
	{
		FRandomStream R(Semente);
		for (int32 k = 0; k < N; k++)
		{
			CaixaLugar(G, X + R.FRandRange(-0.006f, 0.006f), Y + Esp * 0.01f * (k + 0.5f), Z + R.FRandRange(-0.006f, 0.006f), R.FRandRange(-3.f, 3.f));
			CaixaCm(G, Mats[k % Mats.Num()], 0.f, 0.f, 0.f, P, L, Esp);
		}
		CaixaSolta(G);
	}

	/** Cesto de palha (Torno) com borda. Base no fundo. */
	void CaixaCesto(FBuqueGeo& G, UMaterialInterface* Palha, UMaterialInterface* Dentro, float RBaixo, float RTopo, float Alt)
	{
		G.Torno(Palha, { FVector2D(0.f, 0.f), FVector2D(RBaixo, 0.f), FVector2D(RTopo, Alt), FVector2D(RTopo + 0.8f, Alt + 0.6f), FVector2D(RTopo - 0.6f, Alt + 0.6f) }, 20, 30.f);
		for (int32 k = 1; k < 5; k++)
		{
			const float Z = Alt * k / 5.f, Rr = FMath::Lerp(RBaixo, RTopo, k / 5.f) + 0.15f;
			G.Torno(Dentro, { FVector2D(Rr, Z - 0.3f), FVector2D(Rr, Z + 0.3f) }, 20);
		}
		G.Torno(Dentro, { FVector2D(RTopo - 0.6f, Alt + 0.5f), FVector2D(RBaixo - 0.5f, 1.f), FVector2D(0.f, 1.f) }, 20, 30.f);
	}

	void CaixaRecheio(FBuqueGeo& G, AMundoFlor* M)
	{
		UMaterialInterface* Kraft = M->Cor(TEXT("#c49a6c"), 0.95f);
		UMaterialInterface* KraftEscuro = M->Cor(TEXT("#a97c50"), 0.95f);
		UMaterialInterface* Branco = M->Cor(TEXT("#fbf8f1"), 0.85f);
		UMaterialInterface* Verde = M->Cor(TEXT("#2e6b4f"), 0.5f);
		UMaterialInterface* Palha = M->Cor(TEXT("#c9a46a"), 0.95f);
		UMaterialInterface* PalhaEscura = M->Cor(TEXT("#9c7a45"), 0.95f);
		UMaterialInterface* Dourado = M->Cor(TEXT("#d4a64a"), 0.3f, 0.7f);
		const TArray<UMaterialInterface*> Seda = { M->Cor(TEXT("#f6b8c8"), 0.9f), M->Cor(TEXT("#fbfaf4"), 0.9f), M->Cor(TEXT("#c9b6e4"), 0.9f),
			M->Cor(TEXT("#bfe0c4"), 0.9f), M->Cor(TEXT("#ffe08a"), 0.9f) };
		const TArray<UMaterialInterface*> Fitas = { M->Cor(TEXT("#e2477e"), 0.5f), M->Cor(TEXT("#c4161c"), 0.5f), M->Cor(TEXT("#d4a64a"), 0.4f, 0.4f),
			M->Cor(TEXT("#3f8f5a"), 0.5f), M->Cor(TEXT("#8ec5e8"), 0.5f), M->Cor(TEXT("#b39ddb"), 0.5f) };
		const float YB = CAIXA_RODAPE + 0.03f;     // piso das prateleiras da atendente
		const float YM = CAIXA_PRAT_Y;              // prateleira do meio
		const float ZM = (CAIXA_ZA + CAIXA_PRAT_FUNDO) * 0.5f;

		// ---- Vao 1 (x 2,03..2,77): sacolas kraft e brancas dobradas; papel de seda colorido em cima ----
		CaixaPilha(G, { Kraft, Kraft, KraftEscuro }, 2.24f, YB, ZM, 12, 26.f, 30.f, 0.7f, 11);
		CaixaPilha(G, { Branco }, 2.58f, YB, ZM, 9, 24.f, 28.f, 0.7f, 12);
		CaixaLugar(G, 2.58f, YB + 0.065f, ZM, 2.f);
		CaixaCilindro(G, Verde, FVector(0.f, 0.f, 0.f), FVector::UpVector, 3.6f, 0.12f, 18);
		CaixaPilha(G, Seda, 2.4f, YM, ZM, 15, 30.f, 28.f, 0.45f, 13);

		// ---- Vao 2 (x 2,83..3,57): rolos de papel de presente deitados; caixa de bobinas de cupom em cima ----
		{
			UMaterialInterface* Rolos[] = { Kraft, M->Cor(TEXT("#f6b8c8"), 0.8f), M->Cor(TEXT("#f4f1ea"), 0.8f) };
			const FVector Pos[] = { CaixaU(3.2f, YB + 0.046f, 8.29f), CaixaU(3.2f, YB + 0.046f, 8.39f), CaixaU(3.2f, YB + 0.125f, 8.34f) };
			for (int32 k = 0; k < 3; k++)
			{
				CaixaCilindro(G, Rolos[k], Pos[k], FVector(0.f, 1.f, 0.f), 4.6f, 66.f, 18);
				CaixaCilindro(G, KraftEscuro, Pos[k], FVector(0.f, 1.f, 0.f), 2.2f, 67.f, 10);
			}
			CaixaSolta(G);
			CaixaBloco(G, Kraft, 3.0f, 3.36f, YM, YM + 0.12f, 8.26f, 8.5f);
			CaixaBloco(G, KraftEscuro, 3.01f, 3.35f, YM + 0.119f, YM + 0.121f, 8.27f, 8.49f);
			for (int32 i = 0; i < 6; i++)
				for (int32 j = 0; j < 4; j++)
				{
					CaixaLugar(G, 3.04f + i * 0.056f, YM + 0.121f, 8.29f + j * 0.058f, 0.f);
					G.Torno(Branco, { FVector2D(0.f, 0.f), FVector2D(2.7f, 0.f), FVector2D(2.7f, 0.8f), FVector2D(0.9f, 0.8f), FVector2D(0.9f, 0.6f), FVector2D(0.f, 0.6f) }, 12, 30.f);
				}
			CaixaSolta(G);
		}

		// ---- Vao 3 (x 3,63..4,37): cesto de palha com carreteis de fita; pastas de arquivo em cima ----
		CaixaLugar(G, 4.0f, YB, ZM, 0.f);
		CaixaCesto(G, Palha, PalhaEscura, 12.f, 15.f, 12.f);
		for (int32 k = 0; k < 5; k++)
		{
			const float A = 2.f * UE_PI * k / 5.f + 0.3f;
			const FVector C(FMath::Cos(A) * 7.f, FMath::Sin(A) * 7.f, 12.f);
			ObjCarretel(G, Branco, Fitas[k], FTransform(FQuat::FindBetweenNormals(FVector::UpVector, FVector(FMath::Cos(A), FMath::Sin(A), 1.4f).GetSafeNormal()), C),
				3.4f, 2.2f, 2.9f, 0.f, 20 + k);
		}
		CaixaSolta(G);
		{
			UMaterialInterface* Pastas[] = { Verde, M->Cor(TEXT("#ff6f61"), 0.6f), M->Cor(TEXT("#efe0c2"), 0.7f), Verde };
			for (int32 k = 0; k < 4; k++)
			{
				CaixaLugar(G, 3.72f + k * 0.065f, YM, ZM, 0.f, 0.f);
				CaixaCm(G, Pastas[k], 0.f, 0.f, 13.5f, 28.f, 5.f, 27.f);
				CaixaCm(G, Branco, -14.05f, 0.f, 20.f, 0.2f, 3.2f, 6.f);            // etiqueta na lombada
			}
			CaixaSolta(G);
			CaixaPilha(G, { Branco }, 4.18f, YM, ZM, 6, 21.f, 29.7f, 0.5f, 14);   // folhas A4
		}

		// ---- Vao 4 (x 4,43..5,17): engradado verde com celofane; caixinhas de presente em cima ----
		{
			UMaterialInterface* Plastico = M->Cor(TEXT("#9cbfa6"), 0.55f);
			const float X0 = 4.5f, X1 = 5.1f, Z0 = 8.25f, Z1 = 8.57f, Y1 = YB + 0.2f;
			CaixaBloco(G, Plastico, X0, X1, YB, YB + 0.015f, Z0, Z1);
			CaixaBloco(G, Plastico, X0, X1, YB, Y1, Z0, Z0 + 0.012f);
			CaixaBloco(G, Plastico, X0, X1, YB, Y1, Z1 - 0.012f, Z1);
			CaixaBloco(G, Plastico, X0, X0 + 0.012f, YB, Y1, Z0, Z1);
			CaixaBloco(G, Plastico, X1 - 0.012f, X1, YB, Y1, Z0, Z1);
			UMaterialInterface* Celofane = M->MaterialPorNome(TEXT("M_Celofane"));
			if (!Celofane) Celofane = M->Filme(TEXT("#e8f6ff"), 0.3f);
			for (int32 k = 0; k < 3; k++)
				ObjCelofane(G, Celofane, FTransform(FRotator(0.f, k * 4.f, 0.f), CaixaU(4.8f, YB + 0.02f + k * 0.03f, 8.41f)), 27.f, 54.f, 30 + k);
			UMaterialInterface* Caixinhas[] = { Kraft, M->Cor(TEXT("#f8cddc"), 0.8f), Branco };
			for (int32 k = 0; k < 3; k++)
			{
				const float S = 1.f - k * 0.2f;
				CaixaLugar(G, 4.8f, YM + (k == 0 ? 0.f : (k == 1 ? 0.12f : 0.216f)), ZM, k * 9.f);
				CaixaCm(G, Caixinhas[k], 0.f, 0.f, 6.f * S, 22.f * S, 22.f * S, 12.f * S);
				CaixaCm(G, Fitas[k * 2], 0.f, 0.f, 6.f * S, 22.4f * S, 2.2f, 12.3f * S);
				CaixaCm(G, Fitas[k * 2], 0.f, 0.f, 6.f * S, 2.2f, 22.4f * S, 12.3f * S);
			}
			CaixaSolta(G);
		}

		// ---- Nicho esquerdo do cliente: carreteis de fita embaixo; cartoes de mensagem e envelopes em cima ----
		{
			const FQuat ParaCliente = GeoGiro(FVector(0.f, 1.f, 0.f), FVector(0.f, 0.f, 1.f));   // eixo do carretel para o cliente
			for (int32 k = 0; k < 6; k++)
			{
				const FVector C = CaixaU(2.15f + k * 0.14f, CAIXA_NICHO_PISO + 0.048f, 8.87f);
				ObjCarretel(G, Branco, Fitas[k], FTransform(ParaCliente, C), 4.6f, 2.6f, 3.9f, 0.f, 40 + k);
			}
			UMaterialInterface* Cartoes[] = { M->Cor(TEXT("#fbfbf7"), 0.8f), M->Cor(TEXT("#f8cddc"), 0.8f), M->Cor(TEXT("#cdeedb"), 0.8f), M->Cor(TEXT("#c79a66"), 0.8f) };
			UMaterialInterface* Estampas[] = { M->Cor(TEXT("#e2477e"), 0.6f), Verde, M->Cor(TEXT("#ffc93c"), 0.6f), M->Cor(TEXT("#c4161c"), 0.6f) };
			UMaterialInterface* Madeira = M->Cor(TEXT("#b9875a"), 0.75f);
			// Suporte de madeira com dois degraus e quatro cartoes em pe (com uma estampinha) + pilha de envelopes.
			CaixaBloco(G, Madeira, 2.12f, 2.68f, CAIXA_NICHO_PRAT, CAIXA_NICHO_PRAT + 0.02f, 8.82f, 8.94f);
			CaixaBloco(G, Madeira, 2.12f, 2.68f, CAIXA_NICHO_PRAT + 0.02f, CAIXA_NICHO_PRAT + 0.045f, 8.82f, 8.87f);
			for (int32 k = 0; k < 4; k++)
			{
				const bool bTras = k % 2 == 1;
				CaixaLugar(G, 2.19f + k * 0.13f, CAIXA_NICHO_PRAT + (bTras ? 0.045f : 0.02f), bTras ? 8.845f : 8.905f, 0.f, -12.f);
				CaixaCm(G, Cartoes[k], 0.f, 0.f, 7.f, 0.25f, 10.f, 14.f);
				CaixaCm(G, Estampas[k], 0.16f, 0.f, 8.5f, 0.1f, 4.f, 4.f);
			}
			CaixaPilha(G, { Kraft, Cartoes[0], Cartoes[1] }, 2.82f, CAIXA_NICHO_PRAT, 8.875f, 8, 15.f, 11.f, 0.35f, 15);
		}

		// ---- Nicho direito: caixas de bombom (coracao vermelho, douradas) e cestinha com cartoes ----
		{
			UMaterialInterface* Vermelho = M->Cor(TEXT("#c0392b"), 0.4f);
			UMaterialInterface* Chocolate = M->Cor(TEXT("#5a3a22"), 0.6f);
			// Coracao em pe virado para o cliente (contorno no plano XY local, extrudado em Z).
			TArray<FVector2D> Coracao;
			for (int32 i = 0; i < 28; i++)
			{
				const float T = 2.f * UE_PI * (1.f - static_cast<float>(i) / 28.f);
				const float S3 = FMath::Pow(FMath::Sin(T), 3.f);
				Coracao.Add(FVector2D(16.f * S3, 13.f * FMath::Cos(T) - 5.f * FMath::Cos(2.f * T) - 2.f * FMath::Cos(3.f * T) - FMath::Cos(4.f * T)) * 0.55f);
			}
			// Local: X do contorno = lado (Y do mundo), Y do contorno = altura, Z = profundidade (para o cliente).
			G.Base = FTransform(GeoGiro(FVector(0.f, 1.f, 0.f), FVector(0.f, 0.f, 1.f)), CaixaU(4.62f, CAIXA_NICHO_PISO + 0.1f, 8.84f));
			G.Placa(Vermelho, Coracao, 0.f, 4.f);
			G.Placa(Dourado, CaixaRetRedondo(-0.6f, 0.6f, -9.5f, 7.5f, 0.2f, 1), 4.f, 4.3f);
			CaixaSolta(G);
			for (int32 k = 0; k < 3; k++)
			{
				CaixaLugar(G, 4.84f, CAIXA_NICHO_PISO + k * 0.035f, 8.87f, k * 5.f - 4.f);
				CaixaCm(G, k == 1 ? Chocolate : Dourado, 0.f, 0.f, 1.75f, 10.f, 18.f, 3.5f);
				CaixaCm(G, Vermelho, 0.f, 0.f, 1.75f, 10.2f, 1.4f, 3.6f);
			}
			CaixaLugar(G, 5.04f, CAIXA_NICHO_PISO, 8.87f, 0.f);
			CaixaCesto(G, Palha, PalhaEscura, 5.f, 6.f, 7.f);
			for (int32 k = 0; k < 4; k++)
				CaixaCm(G, k % 2 ? Branco : M->Cor(TEXT("#f8cddc"), 0.8f), -1.5f + k * 1.f, 0.f, 8.5f, 0.2f, 7.f, 5.f, FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(-8.f + k * 5.f)));
			CaixaSolta(G);
		}
	}

	// ======================= ponto de venda =======================

	/** Moldura de tela (face +X local; a tela em si e o quad do UFlorTela, CAIXA_TELA_FRENTE na frente). */
	void CaixaMoldura(FBuqueGeo& G, UMaterialInterface* Moldura, UMaterialInterface* Costas, UMaterialInterface* Vidro, float L, float A, float Borda, float Esp)
	{
		CaixaCm(G, Moldura, -Esp * 0.5f, 0.f, 0.f, Esp, L + 2.f * Borda, A + 2.f * Borda);
		CaixaCm(G, Costas, -Esp - 1.f, 0.f, -A * 0.08f, 2.f, L * 0.55f, A * 0.55f);
		CaixaCm(G, Vidro, 0.05f, 0.f, 0.f, 0.1f, L, A);
	}

	void CaixaPdv(FBuqueGeo& G, AMundoFlor* M)
	{
		UMaterialInterface* Grafite = M->Cor(TEXT("#2f3a40"), 0.45f);
		UMaterialInterface* Preto = M->Cor(TEXT("#1b1f22"), 0.35f);
		UMaterialInterface* Moldura = M->Cor(TEXT("#15191c"), 0.25f);
		UMaterialInterface* Metal = M->Cor(TEXT("#aeb4b8"), 0.35f, 0.8f);
		UMaterialInterface* VidroEscuro = M->Cor(TEXT("#0d1a14"), 0.15f);
		UMaterialInterface* Gelo = M->Cor(TEXT("#e8e5de"), 0.6f);
		UMaterialInterface* Papel = M->Cor(TEXT("#fbfbf7"), 0.85f);
		UMaterialInterface* LedVerde = M->Emissivo(TEXT("#5cff8a"), 4.f);
		UMaterialInterface* LedVermelho = M->Emissivo(TEXT("#ff3b30"), 3.f);
		UMaterialInterface* TelaAzul = M->Emissivo(TEXT("#9fd3ff"), 1.6f);
		UMaterialInterface* Amarelo = M->Cor(TEXT("#f2c12e"), 0.5f);
		UMaterialInterface* Tecla = M->Cor(TEXT("#d9dcdf"), 0.5f);
		const float T = CAIXA_TOPO;

		// ---- Gaveta do dinheiro (so a carcaca; a frente que abre na venda e do ALojaFlor) com o monitor na haste ----
		CaixaBloco(G, Grafite, CAIXA_PDV_X - CAIXA_PDV_MEIA, CAIXA_PDV_X + CAIXA_PDV_MEIA, T, T + CAIXA_PDV_ALT, CAIXA_PDV_Z0 + 0.008f, CAIXA_PDV_Z1);
		CaixaBloco(G, Preto, CAIXA_PDV_X - CAIXA_PDV_MEIA + 0.01f, CAIXA_PDV_X + CAIXA_PDV_MEIA - 0.01f, T, T + 0.008f, CAIXA_PDV_Z0 + 0.01f, CAIXA_PDV_Z1 - 0.01f);
		CaixaBloco(G, Metal, CAIXA_PDV_X - CAIXA_PDV_MEIA, CAIXA_PDV_X + CAIXA_PDV_MEIA, T + CAIXA_PDV_ALT - 0.004f, T + CAIXA_PDV_ALT, CAIXA_PDV_Z0 + 0.008f, CAIXA_PDV_Z0 + 0.014f);
		CaixaLugar(G, CAIXA_PDV_X, T + CAIXA_PDV_ALT, CAIXA_HASTE_Z, 0.f);
		G.Torno(Grafite, { FVector2D(0.f, 0.f), FVector2D(7.f, 0.f), FVector2D(6.6f, 0.9f), FVector2D(1.8f, 1.2f), FVector2D(1.6f, 19.f), FVector2D(0.f, 19.f) }, 18, 30.f);
		CaixaCm(G, Preto, -1.f, 0.f, 20.f, 4.f, 5.f, 4.f);
		G.Base = CaixaMonitorXf();
		CaixaMoldura(G, Moldura, Preto, VidroEscuro, CAIXA_MON_L, CAIXA_MON_A, 1.3f, 1.8f);
		CaixaCm(G, LedVerde, 0.05f, CAIXA_MON_L * 0.5f - 1.f, -CAIXA_MON_A * 0.5f - 0.65f, 0.1f, 0.4f, 0.4f);
		// Visor do cliente na haste curta, atras da gaveta.
		CaixaLugar(G, CAIXA_PDV_X, T, CAIXA_VIS_Z - 0.02f, 0.f);
		G.Torno(Grafite, { FVector2D(0.f, 0.f), FVector2D(5.f, 0.f), FVector2D(4.7f, 0.8f), FVector2D(1.3f, 1.f), FVector2D(1.2f, 22.f), FVector2D(0.f, 22.f) }, 16, 30.f);
		G.Base = CaixaVisorXf();
		CaixaMoldura(G, Moldura, Preto, VidroEscuro, CAIXA_VIS_L, CAIXA_VIS_A, 0.9f, 1.4f);
		CaixaSolta(G);

		// ---- Leitor de codigo de barras no berco (lado da atendente), com o cabo enrolado ate a gaveta ----
		CaixaLugar(G, 3.74f, T, 8.4f, 200.f);
		G.Placa(Preto, CaixaElipse(0.f, 0.f, 5.5f, 4.5f, 18), 0.f, 1.2f);
		CaixaCm(G, Preto, -3.f, 0.f, 4.f, 2.f, 5.f, 6.f, FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(-15.f)));
		{
			const FQuat Inclina(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(-25.f));
			CaixaCm(G, Preto, -0.5f, 0.f, 6.5f, 3.4f, 3.f, 10.f, Inclina);                 // cabo
			CaixaCm(G, Amarelo, 1.3f, 0.f, 8.5f, 1.4f, 3.1f, 2.f, Inclina);                // gatilho
			const float CabX = 2.2f, CabZ = 13.f;
			const FQuat GiroCab(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(-8.f));
			CaixaCm(G, Preto, CabX, 0.f, CabZ, 9.f, 6.5f, 5.f, GiroCab);
			CaixaCm(G, LedVermelho, CabX + 4.55f, 0.f, CabZ + 0.6f, 0.1f, 4.6f, 2.6f, GiroCab);
			CaixaCm(G, Amarelo, CabX - 1.f, 0.f, CabZ + 2.55f, 4.f, 6.6f, 0.15f, GiroCab);
		}
		CaixaSolta(G);
		{
			TArray<FVector> Cabo;
			const FVector A = CaixaU(3.77f, T + 0.006f, 8.42f), B = CaixaU(CAIXA_PDV_X - CAIXA_PDV_MEIA, T + 0.03f, 8.62f);
			for (int32 i = 0; i <= 24; i++)
			{
				const float U = i / 24.f;
				const float Mola = (U > 0.2f && U < 0.75f) ? 1.f : 0.f;   // trecho espiralado no meio
				FVector P = FMath::Lerp(A, B, U) + FVector(0.f, 0.f, 0.5f);
				P += FVector(FMath::Sin(U * 40.f) * 0.9f, 0.f, FMath::Cos(U * 40.f) * 0.9f + 0.9f) * Mola;
				Cabo.Add(P);
			}
			G.Tubo(Preto, Cabo, 0.3f, 0.3f, 6);
		}

		// ---- Impressora de cupom (frente para a atendente) com o cupom saindo e caindo para a frente ----
		CaixaLugar(G, 4.69f, T, 8.39f, 180.f);
		CaixaCm(G, Gelo, 0.f, 0.f, 5.f, 15.f, 13.f, 10.f);
		G.Torno(Grafite, { FVector2D(0.f, 10.f), FVector2D(6.2f, 10.f), FVector2D(6.f, 11.2f), FVector2D(0.f, 11.6f) }, 20, 30.f);
		CaixaCm(G, Preto, 6.4f, 0.f, 9.6f, 1.6f, 9.2f, 0.5f);
		CaixaCm(G, LedVerde, 7.55f, -4.6f, 3.5f, 0.1f, 0.6f, 0.6f);
		CaixaCm(G, Grafite, 7.55f, -2.8f, 3.5f, 0.3f, 1.4f, 0.9f);
		G.Grade(Papel, 1, 14, [](float Su, float Sv)
		{
			// Curva de Bezier: sai da fenda, sobe, faz a barriga e cai por cima da frente.
			const FVector P0(6.6f, 0.f, 9.8f), P1(7.6f, 0.f, 17.f), P2(14.f, 0.f, 15.f), P3(15.f, 0.f, 6.f);
			const float V = Sv, W = 1.f - Sv;
			const FVector C = P0 * (W * W * W) + P1 * (3.f * W * W * V) + P2 * (3.f * W * V * V) + P3 * (V * V * V);
			return C + FVector(0.f, (Su - 0.5f) * 7.8f, 0.f);
		});
		for (int32 k = 0; k < 4; k++)
			CaixaCm(G, Grafite, 11.8f + k * 0.4f, -2.f + k * 0.6f, 16.2f - k * 1.5f, 0.05f, 2.5f - k * 0.4f, 0.25f, FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(-35.f - k * 12.f)));
		CaixaSolta(G);

		// ---- Maquininha de cartao deitada no tampo, teclado para o cliente ----
		CaixaLugar(G, 4.01f, T, 8.84f, 14.f);   // fora do ponto onde o cliente pousa a compra (x 3,72, z 8,84)
		G.Placa(Grafite, CaixaRetRedondo(-9.f, 9.f, -4.2f, 4.2f, 1.6f), 0.f, 2.3f);
		G.Placa(Grafite, CaixaRetRedondo(-9.f, -3.2f, -4.2f, 4.2f, 1.6f), 2.3f, 4.1f);
		CaixaCm(G, Preto, -6.0f, 0.f, 4.12f, 0.5f, 6.6f, 0.06f);                       // fenda do papel
		CaixaCm(G, Papel, -6.5f, 0.f, 4.6f, 0.08f, 5.8f, 1.f, FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(-20.f)));
		CaixaCm(G, Preto, -0.5f, 0.f, 2.34f, 5.4f, 7.f, 0.1f);
		CaixaCm(G, TelaAzul, -0.5f, 0.f, 2.4f, 4.4f, 6.f, 0.06f);
		{
			UMaterialInterface* Cores[] = { M->Cor(TEXT("#e5484d"), 0.5f), Amarelo, M->Cor(TEXT("#2e9d5b"), 0.5f) };
			for (int32 Linha = 0; Linha < 5; Linha++)
				for (int32 Col = 0; Col < 3; Col++)
				{
					UMaterialInterface* Mt = Linha == 4 ? Cores[Col] : Tecla;
					CaixaCm(G, Mt, 3.f + Linha * 1.4f, (Col - 1) * 2.25f, 2.45f, 1.05f, 1.75f, 0.35f);
				}
		}
		CaixaCm(G, Preto, 9.02f, 0.f, 1.2f, 0.1f, 6.f, 0.35f);                          // leitor de chip
		CaixaSolta(G);
	}

	// ======================= embalagens =======================

	/** Alca de papel torcido: dois fios enrolados ao longo de um arco (cm locais da sacola). */
	void CaixaAlca(FBuqueGeo& G, UMaterialInterface* Mat, float X, float Y0, float Y1, float Z0, float Altura)
	{
		for (int32 Fio = 0; Fio < 2; Fio++)
		{
			TArray<FVector> Pts;
			const int32 N = 30;
			for (int32 i = 0; i <= N; i++)
			{
				const float U = static_cast<float>(i) / N;
				const FVector Meio(X, FMath::Lerp(Y0, Y1, U), Z0 + Altura * FMath::Sin(UE_PI * U));
				// Tangente no plano YZ e a perpendicular nesse plano: o fio gira em volta do eixo do arco.
				const FVector Tg = FVector(0.f, Y1 - Y0, Altura * UE_PI * FMath::Cos(UE_PI * U)).GetSafeNormal();
				const FVector Nn(0.f, -Tg.Z, Tg.Y);
				const float Fase = U * 9.f * UE_PI + Fio * UE_PI;
				Pts.Add(Meio + (FVector(1.f, 0.f, 0.f) * FMath::Cos(Fase) + Nn * FMath::Sin(Fase)) * 0.22f);
			}
			G.Tubo(Mat, Pts, 0.24f, 0.24f, 5);
		}
	}

	/** Logo da floricultura (disco verde com flor creme), na face +X local em (Y, Z). */
	void CaixaLogo(FBuqueGeo& G, AMundoFlor* M, float X, float Y, float Z, float Raio, float Sinal)
	{
		UMaterialInterface* Verde = M->Cor(TEXT("#2e6b4f"), 0.6f);
		UMaterialInterface* Creme = M->Cor(TEXT("#fff6e3"), 0.7f);
		UMaterialInterface* Miolo = M->Cor(TEXT("#ffc93c"), 0.6f);
		const FVector Fora(Sinal, 0.f, 0.f);
		CaixaCilindro(G, Verde, FVector(X + Sinal * 0.05f, Y, Z), Fora, Raio, 0.1f, 20);
		for (int32 k = 0; k < 5; k++)
		{
			const float A = 2.f * UE_PI * k / 5.f + UE_PI * 0.5f;
			const FVector P(X + Sinal * 0.12f, Y + FMath::Cos(A) * Raio * 0.38f, Z + FMath::Sin(A) * Raio * 0.38f);
			G.Elipsoide(Creme, P, FQuat(FVector(1.f, 0.f, 0.f), A), FVector(0.05f, Raio * 0.32f, Raio * 0.2f), 8, 4);
		}
		G.Elipsoide(Miolo, FVector(X + Sinal * 0.16f, Y, Z), FQuat::Identity, FVector(0.06f, Raio * 0.18f, Raio * 0.18f), 8, 4);
	}

	/** Sacola kraft em pe (base no Z 0, frente +X): paredes finas abertas em cima, sanfona dos lados, alcas e logo. */
	void CaixaSacola(FBuqueGeo& G, AMundoFlor* M, float L, float P, float A, bool bSeda)
	{
		UMaterialInterface* Kraft = M->Cor(TEXT("#c49a6c"), 0.95f);
		UMaterialInterface* Dentro = M->Cor(TEXT("#a97c50"), 0.95f);
		UMaterialInterface* Corda = M->Cor(TEXT("#b8875a"), 0.9f);
		const float E = 0.25f;
		CaixaCm(G, Kraft, 0.f, 0.f, 0.15f, P, L, 0.3f);
		for (float S : { -1.f, 1.f })
		{
			CaixaCm(G, Kraft, S * (P * 0.5f - E * 0.5f), 0.f, A * 0.5f, E, L, A);
			CaixaCm(G, Kraft, 0.f, S * (L * 0.5f - E * 0.5f), A * 0.5f, P, E, A);
			// Dobra da sanfona (vinco no meio do lado) e faixa dobrada para dentro na boca.
			CaixaCm(G, Dentro, 0.f, S * (L * 0.5f + 0.02f), A * 0.45f, 0.3f, 0.06f, A * 0.8f);
			CaixaCm(G, Dentro, S * (P * 0.5f - E - 0.1f), 0.f, A - 2.f, 0.2f, L - 2.f * E, 4.f);
			CaixaAlca(G, Corda, S * (P * 0.5f - E - 0.35f), -L * 0.22f, L * 0.22f, A - 2.5f, 9.f);
			CaixaLogo(G, M, S * P * 0.5f, 0.f, A * 0.48f, 4.f, S);
		}
		if (bSeda)
		{
			// Papel de seda rosa saindo pela boca.
			UMaterialInterface* Seda = M->Cor(TEXT("#f6b8c8"), 0.9f);
			FRandomStream R(77);
			for (int32 k = 0; k < 5; k++)
				G.Elipsoide(Seda, FVector(R.FRandRange(-2.f, 2.f), -L * 0.3f + k * L * 0.15f, A + R.FRandRange(-0.5f, 2.f)),
					FQuat(FVector(1.f, 0.f, 0.f), R.FRandRange(-0.6f, 0.6f)) * FQuat(FVector(0.f, 1.f, 0.f), R.FRandRange(-0.4f, 0.4f)),
					FVector(P * 0.3f, L * 0.13f, 5.f), 8, 5);
		}
	}

	void CaixaEmbalagens(FBuqueGeo& G, AMundoFlor* M)
	{
		const float T = CAIXA_TOPO;
		UMaterialInterface* Madeira = M->Cor(TEXT("#b9875a"), 0.75f);
		UMaterialInterface* MadeiraEscura = M->Cor(TEXT("#8a5a36"), 0.6f);
		UMaterialInterface* Kraft = M->Cor(TEXT("#c49a6c"), 0.95f);
		UMaterialInterface* Rosa = M->Cor(TEXT("#f3a6bd"), 0.8f);
		UMaterialInterface* Lateral = M->Cor(TEXT("#e9dcc3"), 0.9f);
		UMaterialInterface* Tubo = M->Cor(TEXT("#8a6a48"), 0.9f);
		UMaterialInterface* Serra = M->Cor(TEXT("#cfd5d8"), 0.3f, 0.8f);
		UMaterialInterface* Branco = M->Cor(TEXT("#fbf8f1"), 0.85f);

		// ---- Suporte de rolos (ponta esquerda, lado da atendente): kraft embaixo, rosa em cima e varal de fitas ----
		const float XA = 2.13f, XB = 2.95f;
		{
			// Laterais de compensado em trapezio (base larga, topo estreito e arredondado), 2 cm de espessura.
			TArray<FVector2D> Perfil;
			Perfil.Add(FVector2D(-13.5f, 0.f));
			Perfil.Add(FVector2D(13.5f, 0.f));
			for (int32 i = 0; i <= 6; i++)
			{
				const float A = UE_PI * i / 6.f;
				Perfil.Add(FVector2D(FMath::Cos(A) * 6.5f + 1.5f, 37.f + FMath::Sin(A) * 6.5f));
			}
			for (float X : { XA, XB })
			{
				// Contorno: X local = profundidade (z Unity), Y local = altura; extrudado na largura (x Unity).
				G.Base = FTransform(GeoGiro(FVector(1.f, 0.f, 0.f), FVector(0.f, 0.f, 1.f)), CaixaU(X + 0.01f, T, 8.305f));
				G.Placa(Madeira, Perfil, 0.f, 2.f);
				G.Placa(MadeiraEscura, CaixaElipse(1.5f, 37.f, 1.2f, 1.2f, 10), -0.2f, 2.2f);   // bucha do eixo das fitas
			}
			CaixaSolta(G);
		}
		CaixaBloco(G, Madeira, XA, XB, T, T + 0.015f, 8.3f, 8.44f);
		const FQuat GiroRolo = GeoGiro(FVector(-1.f, 0.f, 0.f), FVector(0.f, 0.f, 1.f));   // folha cai para a atendente
		ObjRoloPapel(G, Kraft, Lateral, Tubo, Serra, FTransform(GiroRolo, CaixaU((XA + XB) * 0.5f, T + 0.13f, 8.235f)), 76.f, 5.6f, 15.f, 5);
		ObjRoloPapel(G, Rosa, Lateral, Tubo, Serra, FTransform(GiroRolo, CaixaU((XA + XB) * 0.5f, T + 0.27f, 8.37f)), 76.f, 4.6f, 3.f, 6);
		CaixaCilindro(G, Serra, CaixaU((XA + XB) * 0.5f, T + 0.37f, 8.32f), FVector(0.f, 1.f, 0.f), 0.5f, (XB - XA) * 100.f, 8);
		{
			const TCHAR* CoresFita[] = { TEXT("#e2477e"), TEXT("#c4161c"), TEXT("#fbf8f1"), TEXT("#d4a64a"), TEXT("#b39ddb"), TEXT("#3f8f5a"), TEXT("#8ec5e8"), TEXT("#f4a582") };
			for (int32 k = 0; k < 8; k++)
				ObjCarretel(G, Branco, M->Cor(CoresFita[k], 0.5f), FTransform(GiroRolo, CaixaU(XA + 0.08f + k * 0.094f, T + 0.37f, 8.32f)), 3.8f, 2.4f, 3.2f, 7.f + (k % 3) * 2.f, 60 + k);
		}

		// ---- Papel de seda dobrado e fita adesiva (onde se embrulha, ao lado do leitor) ----
		{
			const TArray<UMaterialInterface*> Seda = { M->Cor(TEXT("#f6b8c8"), 0.9f), Branco, M->Cor(TEXT("#c9b6e4"), 0.9f), M->Cor(TEXT("#bfe0c4"), 0.9f) };
			CaixaPilha(G, Seda, 3.2f, T, 8.36f, 10, 24.f, 20.f, 0.35f, 16);
			CaixaLugar(G, 3.43f, T, 8.3f, 75.f);
			CaixaCm(G, M->Cor(TEXT("#2b2b2b"), 0.4f), 0.f, 0.f, 2.f, 13.f, 5.5f, 4.f);
			CaixaCilindro(G, M->Filme(TEXT("#e8f0f2"), 0.45f), FVector(1.f, 0.f, 5.6f), FVector(0.f, 1.f, 0.f), 3.4f, 1.9f, 16);
			CaixaSolta(G);
		}

		// ---- Sacolas kraft com alca e logo na ponta direita (uma com papel de seda) ----
		CaixaLugar(G, 4.93f, T, 8.36f, 172.f);
		CaixaSacola(G, M, 20.f, 11.f, 26.f, false);
		CaixaLugar(G, 5.11f, T, 8.48f, 186.f);
		CaixaSacola(G, M, 18.f, 10.f, 24.f, true);
		CaixaSolta(G);
	}

	// ======================= impulso, flores e placas do tampo =======================

	void CaixaMimos(FBuqueGeo& G, AMundoFlor* M)
	{
		const float T = CAIXA_TOPO;
		UMaterialInterface* Madeira = M->Cor(TEXT("#b9875a"), 0.75f);
		UMaterialInterface* Vidro = M->Filme(TEXT("#d6eef7"), 0.16f);
		UMaterialInterface* Latao = M->Cor(TEXT("#d4a64a"), 0.3f, 0.8f);
		UMaterialInterface* Terracota = M->Cor(TEXT("#c46a42"), 0.8f);
		UMaterialInterface* Terra = M->Cor(TEXT("#4a3426"), 0.95f);
		UMaterialInterface* Suculenta[] = { M->Cor(TEXT("#7fae8a"), 0.6f), M->Cor(TEXT("#9cc29a"), 0.6f), M->Cor(TEXT("#b5a7c9"), 0.6f) };
		UMaterialInterface* Preto = M->Cor(TEXT("#1b1f22"), 0.35f);
		UMaterialInterface* Cromado = M->Cor(TEXT("#e4e7ea"), 0.12f, 1.f);
		UMaterialInterface* Branco = M->Cor(TEXT("#ffffff"), 0.6f);
		UMaterialInterface* Verde = M->Cor(TEXT("#2e8b57"), 0.5f);

		// ---- Vitrine de mimos (cliente): base de madeira, vidro, prateleira; bombons e mini suculentas ----
		CaixaLugar(G, CAIXA_MIMOS_X, T, CAIXA_MIMOS_Z, 0.f);
		{
			const float P = 30.f, L = 46.f, A = 26.f;
			CaixaCm(G, Madeira, 0.f, 0.f, 1.5f, P, L, 3.f);
			CaixaCm(G, Madeira, 0.f, 0.f, A + 0.6f, P, L, 1.2f);
			for (float SX : { -1.f, 1.f })
				for (float SY : { -1.f, 1.f })
					CaixaCm(G, Latao, SX * (P * 0.5f - 0.5f), SY * (L * 0.5f - 0.5f), (A + 3.f) * 0.5f, 1.f, 1.f, A - 3.f);
			CaixaCm(G, Vidro, P * 0.5f - 0.3f, 0.f, (A + 3.f) * 0.5f, 0.3f, L - 1.f, A - 3.f);
			CaixaCm(G, Vidro, -P * 0.5f + 0.3f, 0.f, (A + 3.f) * 0.5f, 0.3f, L - 1.f, A - 3.f);
			CaixaCm(G, Vidro, 0.f, L * 0.5f - 0.3f, (A + 3.f) * 0.5f, P - 1.f, 0.3f, A - 3.f);
			CaixaCm(G, Vidro, 0.f, -L * 0.5f + 0.3f, (A + 3.f) * 0.5f, P - 1.f, 0.3f, A - 3.f);
			CaixaCm(G, Vidro, 0.f, 0.f, 14.f, P - 1.6f, L - 1.6f, 0.6f);
			// Embaixo: barras de chocolate embrulhadas (com cinta) e trufas douradas numa bandejinha.
			const TCHAR* Embrulhos[] = { TEXT("#c0392b"), TEXT("#6b3fa0"), TEXT("#5a3a22"), TEXT("#1f5e43") };
			for (int32 k = 0; k < 4; k++)
			{
				const FQuat Giro(FVector(0.f, 0.f, 1.f), FMath::DegreesToRadians(-6.f + k * 4.f));
				CaixaCm(G, M->Cor(Embrulhos[k], 0.45f), 4.f, -16.f + k * 7.5f, 3.6f + (k % 2) * 0.1f, 15.f, 6.5f, 1.2f, Giro);
				CaixaCm(G, Latao, 4.f, -16.f + k * 7.5f, 3.65f + (k % 2) * 0.1f, 4.f, 6.7f, 1.25f, Giro);
			}
			CaixaCm(G, Branco, -8.f, 8.f, 3.3f, 9.f, 14.f, 0.6f);
			for (int32 k = 0; k < 6; k++)
				G.Elipsoide(Latao, FVector(-10.f + (k / 3) * 4.f, 3.5f + (k % 3) * 4.5f, 5.f), FQuat::Identity, FVector(1.7f), 10, 6);
			// Prateleira: tres mini suculentas em vasinho de barro.
			for (int32 k = 0; k < 3; k++)
			{
				const FVector Pe(2.f, -14.f + k * 14.f, 14.3f);
				G.Xf = FTransform(Pe);
				G.Torno(Terracota, { FVector2D(0.f, 0.f), FVector2D(2.2f, 0.f), FVector2D(2.9f, 4.f), FVector2D(3.3f, 4.2f), FVector2D(3.3f, 5.f), FVector2D(2.6f, 5.f), FVector2D(2.6f, 4.4f), FVector2D(0.f, 4.4f) }, 16, 30.f);
				G.Xf = FTransform::Identity;
				G.Torno(Terra, { FVector2D(0.f, 4.6f), FVector2D(2.6f, 4.6f) }, 12);
				for (int32 f = 0; f < 9; f++)
				{
					const float Ang = 2.f * UE_PI * f / 9.f + k;
					const float Rr = f < 6 ? 1.6f : 0.6f;
					const FVector Dir(FMath::Cos(Ang), FMath::Sin(Ang), f < 6 ? 0.6f : 1.6f);
					G.Elipsoide(Suculenta[k], Pe + FVector(0.f, 0.f, 5.6f) + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * Rr, FQuat::FindBetweenNormals(FVector(1.f, 0.f, 0.f), Dir.GetSafeNormal()),
						FVector(1.6f, 0.9f, 0.55f), 8, 5);
				}
			}
		}
		CaixaSolta(G);

		// ---- Porta-cartoes de madeira com mini cartoes e envelopes ----
		CaixaLugar(G, 2.84f, T, 8.86f, 0.f);
		{
			CaixaCm(G, Madeira, 0.f, 0.f, 1.f, 9.f, 17.f, 2.f);
			CaixaCm(G, Madeira, -2.6f, 0.f, 2.6f, 3.8f, 17.f, 1.6f);
			UMaterialInterface* Cartoes[] = { M->Cor(TEXT("#f8cddc"), 0.8f), M->Cor(TEXT("#fbfbf7"), 0.8f), M->Cor(TEXT("#cdeedb"), 0.8f), M->Cor(TEXT("#c79a66"), 0.8f) };
			UMaterialInterface* Estampas[] = { M->Cor(TEXT("#e2477e"), 0.6f), Verde, M->Cor(TEXT("#ffc93c"), 0.6f), M->Cor(TEXT("#c4161c"), 0.6f) };
			for (int32 k = 0; k < 4; k++)
			{
				const bool bTras = k >= 2;
				const float Y = (k % 2 ? 4.f : -4.f), XC = bTras ? -2.6f : 1.5f, ZB = bTras ? 3.4f : 2.f;
				const FQuat Giro(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(-14.f));
				CaixaCm(G, Cartoes[k], XC, Y, ZB + 3.f, 0.2f, 7.4f, 6.f, Giro);
				CaixaCm(G, Estampas[k], XC + 0.2f, Y, ZB + 3.4f, 0.08f, 2.4f, 2.4f, Giro);
			}
		}
		CaixaSolta(G);

		// ---- Campainha de balcao (perto de onde o cliente para) ----
		CaixaLugar(G, 3.22f, T, 8.92f, 0.f);
		G.Torno(Preto, { FVector2D(0.f, 0.f), FVector2D(4.3f, 0.f), FVector2D(4.3f, 1.f), FVector2D(4.f, 1.3f), FVector2D(0.f, 1.3f) }, 24, 30.f);
		G.Torno(Cromado, { FVector2D(0.f, 1.3f), FVector2D(3.8f, 1.3f), FVector2D(3.6f, 2.4f), FVector2D(2.8f, 3.6f), FVector2D(1.4f, 4.3f), FVector2D(0.f, 4.45f) }, 24, 35.f);
		G.Torno(Cromado, { FVector2D(0.f, 4.3f), FVector2D(0.35f, 4.3f), FVector2D(0.35f, 5.1f), FVector2D(0.9f, 5.2f), FVector2D(0.9f, 5.7f), FVector2D(0.f, 5.8f) }, 12, 35.f);
		CaixaSolta(G);

		// ---- Plaquinha PIX/cartao em acrilico, virada para o cliente (textos e do ator) ----
		{
			UMaterialInterface* Acrilico = M->Filme(TEXT("#eef6f8"), 0.35f);
			CaixaLugar(G, CAIXA_PIX_X, T, CAIXA_PIX_Z, 0.f);
			CaixaCm(G, Acrilico, -0.6f, 0.f, 0.4f, 5.f, CAIXA_PIX_L + 1.f, 0.8f);
			G.Base = CaixaPixXf();
			const float L = CAIXA_PIX_L, A = CAIXA_PIX_A, ZC = A * 0.5f;
			CaixaCm(G, Acrilico, -0.4f, 0.f, ZC, 0.4f, L + 1.f, A + 1.f);
			CaixaCm(G, Branco, 0.f, 0.f, ZC, 0.2f, L, A);
			CaixaCm(G, M->Cor(TEXT("#32bcad"), 0.5f), 0.15f, 0.f, A - 1.6f, 0.1f, L, 3.2f);   // faixa do PIX (verde-agua)
			// Codigo QR: 21 x 21 modulos com os tres quadros de canto; modulos vizinhos da mesma linha viram uma caixa so.
			const int32 NQ = CAIXA_QR;
			const float Mod = 0.33f, Q0Y = -NQ * Mod * 0.5f, Q0Z = ZC + 0.4f - NQ * Mod * 0.5f;
			FRandomStream R(2026);
			auto Canto = [](int32 I, int32 J) -> int32
			{
				// 1 preto, 0 branco, -1 fora dos quadros de canto.
				const int32 Cantos[3][2] = { { 0, 0 }, { CAIXA_QR - 7, 0 }, { 0, CAIXA_QR - 7 } };
				for (const auto& C : Cantos)
				{
					const int32 Di = I - C[0], Dj = J - C[1];
					if (Di >= -1 && Di <= 7 && Dj >= -1 && Dj <= 7)
					{
						if (Di < 0 || Di > 6 || Dj < 0 || Dj > 6) return 0;
						const int32 Borda = FMath::Min(FMath::Min(Di, 6 - Di), FMath::Min(Dj, 6 - Dj));
						return Borda == 1 ? 0 : 1;
					}
				}
				return -1;
			};
			for (int32 J = 0; J < NQ; J++)
			{
				int32 Inicio = -1;
				for (int32 I = 0; I <= NQ; I++)
				{
					bool bPreto = false;
					if (I < NQ)
					{
						const int32 C = Canto(I, J);
						bPreto = C >= 0 ? C == 1 : R.FRand() < 0.48f;
					}
					if (bPreto && Inicio < 0) Inicio = I;
					if (!bPreto && Inicio >= 0)
					{
						const float Y0 = Q0Y + Inicio * Mod, Y1 = Q0Y + I * Mod;
						CaixaCm(G, Preto, 0.13f, -(Y0 + Y1) * 0.5f, Q0Z + (NQ - 1 - J + 0.5f) * Mod, 0.06f, Y1 - Y0, Mod);
						Inicio = -1;
					}
				}
			}
		}
		CaixaSolta(G);

		// ---- Vaso de vidro com flores frescas na ponta direita (lado do cliente) ----
		{
			UMaterialInterface* Agua = M->Filme(TEXT("#bfe3ee"), 0.3f);
			const FVector Fundo = CaixaU(5.0f, T, 8.84f);
			ObjVasoVidro(G, Vidro, Agua, FTransform(Fundo), CAIXA_VASO_RAIO, CAIXA_VASO_ALT, 12.f);
			// Parede de dentro do vidro: folha e talo nao atravessam o vidro abaixo da boca (HastesCorte).
			HastesCorte::FRecipienteHaste Boca;
			Boca.Centro = Fundo;
			Boca.RaioFundo = Boca.RaioBoca = CAIXA_VASO_RAIO - CAIXA_VASO_PAREDE;
			Boca.Altura = CAIXA_VASO_ALT;
			struct FCaixaMaco { const TCHAR* Id; int32 N; float Alt; float Abre; };
			const FCaixaMaco Macos[] = { { TEXT("rosa_rosa"), 5, 46.f, 18.f }, { TEXT("lisianthus_branco"), 3, 50.f, 24.f }, { TEXT("gipsofila"), 3, 48.f, 28.f }, { TEXT("eucalipto"), 3, 52.f, 30.f } };
			int32 Semente = 90;
			for (const FCaixaMaco& Mc : Macos)
			{
				TArray<HastesCorte::FHastePosta> Postas;
				if (HastesCorte::Leque(Mc.Id, Fundo + FVector(0.f, 0.f, 1.2f), Mc.Alt, 4.f, Mc.N, Semente++, Mc.Abre, 0.15f, Postas, &Boca))
					for (const HastesCorte::FHastePosta& Pp : Postas) G.Instancia(Pp.Malha, Pp.Xf);
			}
		}
	}

	// ======================= no alto: placa CAIXA e pendentes =======================

	void CaixaAlto(FBuqueGeo& G, AMundoFlor* M)
	{
		UMaterialInterface* Verde = M->Cor(TEXT("#1f5e42"), 0.55f);
		UMaterialInterface* Dourado = M->Cor(TEXT("#d4a64a"), 0.3f, 0.7f);
		UMaterialInterface* Metal = M->Cor(TEXT("#3b3b3b"), 0.4f, 0.6f);
		UMaterialInterface* Cupula = M->Cor(TEXT("#2e6b4f"), 0.3f, 0.2f);
		UMaterialInterface* Dentro = M->Cor(TEXT("#fbfaf6"), 0.4f);
		UMaterialInterface* Lampada = M->Emissivo(TEXT("#fff1d6"), 6.f);
		UMaterialInterface* Latao = M->Cor(TEXT("#b08d57"), 0.35f, 0.7f);
		UMaterialInterface* Forro = M->Cor(TEXT("#fbfaf6"), 0.6f);

		// Placa "CAIXA" de duas faces (texto e do ator): tabua verde, moldura dourada dos dois lados, argolas.
		const float L = CAIXA_PLACA_L * 100.f, A = CAIXA_PLACA_A * 100.f, E = CAIXA_PLACA_E * 100.f;
		CaixaLugar(G, CAIXA_PLACA_X, CAIXA_PLACA_Y, CAIXA_PLACA_Z, 0.f);
		CaixaCm(G, Verde, 0.f, 0.f, 0.f, E, L, A);
		for (float S : { -1.f, 1.f })
		{
			const float X = S * (E * 0.5f + 0.2f);
			CaixaCm(G, Dourado, X, 0.f, A * 0.5f - 1.6f, 0.4f, L - 2.f, 1.f);
			CaixaCm(G, Dourado, X, 0.f, -A * 0.5f + 1.6f, 0.4f, L - 2.f, 1.f);
			CaixaCm(G, Dourado, X, L * 0.5f - 1.6f, 0.f, 0.4f, 1.f, A - 2.f);
			CaixaCm(G, Dourado, X, -L * 0.5f + 1.6f, 0.f, 0.4f, 1.f, A - 2.f);
		}
		for (float S : { -1.f, 1.f })
		{
			G.Xf = FTransform(FQuat(FVector(1.f, 0.f, 0.f), UE_PI * 0.5f), FVector(0.f, S * (L * 0.5f - 8.f), A * 0.5f + 1.2f));
			G.Torno(Latao, { FVector2D(0.8f, -0.2f), FVector2D(1.3f, -0.2f), FVector2D(1.3f, 0.2f), FVector2D(0.8f, 0.2f), FVector2D(0.8f, -0.2f) }, 10, 30.f);
			G.Xf = FTransform::Identity;
		}
		CaixaSolta(G);
		for (float S : { -1.f, 1.f })
		{
			const float X = CAIXA_PLACA_X + S * (CAIXA_PLACA_L * 0.5f - 0.08f);
			G.Tubo(Metal, { CaixaU(X, CAIXA_PLACA_Y + CAIXA_PLACA_A * 0.5f + 0.022f, CAIXA_PLACA_Z), CaixaU(X, CAIXA_TETO - 0.01f, CAIXA_PLACA_Z) }, 0.22f, 0.22f, 6);
			CaixaCilindro(G, Forro, CaixaU(X, CAIXA_TETO - 0.006f, CAIXA_PLACA_Z), FVector::UpVector, 1.6f, 1.2f, 12);
		}
		// Pendentes em cupula verde sobre o tampo, com fio e canopla no forro.
		for (float X : CAIXA_PENDENTES_X)
		{
			ObjLuminaria(G, Cupula, Dentro, Lampada, Latao, FTransform(CaixaU(X, CAIXA_PENDENTE_Y, CAIXA_PENDENTE_Z)), CAIXA_PENDENTE_RAIO);
			G.Tubo(Metal, { CaixaU(X, CAIXA_PENDENTE_Y + 0.028f, CAIXA_PENDENTE_Z), CaixaU(X, CAIXA_TETO - 0.02f, CAIXA_PENDENTE_Z) }, 0.3f, 0.3f, 6);
			CaixaCilindro(G, Latao, CaixaU(X, CAIXA_TETO - 0.013f, CAIXA_PENDENTE_Z), FVector::UpVector, 4.5f, 2.4f, 16);
		}
	}

	// ======================= chao e lateral =======================

	void CaixaChaoELado(FBuqueGeo& G, AMundoFlor* M)
	{
		UMaterialInterface* VerdeTapete = M->Cor(TEXT("#2e6b4f"), 0.95f);
		UMaterialInterface* Fibra = M->Cor(TEXT("#b08452"), 0.98f);
		UMaterialInterface* Creme = M->Cor(TEXT("#fff6e3"), 0.9f);
		UMaterialInterface* Borracha = M->Cor(TEXT("#2b2f2c"), 0.85f);
		const float Y0 = CAIXA_PISO_Y * 100.f;

		// Tapete do cliente: borda verde, miolo de fibra e duas pegadas creme apontando para o balcao ("fique aqui").
		{
			const float X0 = (CAIXA_TAPETE_Z - CAIXA_TAPETE_P * 0.5f) * 100.f, X1 = (CAIXA_TAPETE_Z + CAIXA_TAPETE_P * 0.5f) * 100.f;
			const float YA = (CAIXA_TAPETE_X - CAIXA_TAPETE_L * 0.5f) * 100.f, YB = (CAIXA_TAPETE_X + CAIXA_TAPETE_L * 0.5f) * 100.f;
			G.Placa(VerdeTapete, CaixaRetRedondo(X0, X1, YA, YB, 8.f), Y0, Y0 + 1.f);
			G.Placa(Fibra, CaixaRetRedondo(X0 + 6.f, X1 - 6.f, YA + 6.f, YB - 6.f, 4.f), Y0, Y0 + 1.12f);
			for (float S : { -1.f, 1.f })
			{
				const float PX = (CAIXA_TAPETE_Z - 0.17f) * 100.f, PY = (CAIXA_TAPETE_X + S * 0.09f) * 100.f;
				G.Placa(Creme, CaixaElipse(PX - 3.f, PY, 7.f, 4.2f, 16), Y0 + 1.12f, Y0 + 1.22f);   // planta do pe (dedos para o balcao)
				G.Placa(Creme, CaixaElipse(PX + 6.5f, PY, 3.6f, 3.2f, 12), Y0 + 1.12f, Y0 + 1.22f); // calcanhar
			}
		}
		// Esteira de borracha da atendente com frisos.
		{
			const float X0 = (CAIXA_ESTEIRA_Z - CAIXA_ESTEIRA_P * 0.5f) * 100.f, X1 = (CAIXA_ESTEIRA_Z + CAIXA_ESTEIRA_P * 0.5f) * 100.f;
			const float YA = (CAIXA_ESTEIRA_X - CAIXA_ESTEIRA_L * 0.5f) * 100.f, YB = (CAIXA_ESTEIRA_X + CAIXA_ESTEIRA_L * 0.5f) * 100.f;
			G.Placa(Borracha, CaixaRetRedondo(X0, X1, YA, YB, 3.f), Y0, Y0 + 1.2f);
			for (float X = X0 + 5.f; X < X1 - 4.f; X += 5.f)
				G.Caixa(Borracha, FVector(X, (YA + YB) * 0.5f, Y0 + 1.35f), FVector(0.9f, (YB - YA) * 0.5f - 4.f, 0.2f));
		}
		// Quadro de avisos de cortica na lateral esquerda (para quem vem da porta), com bilhetes e percevejos.
		{
			UMaterialInterface* Cortica = M->Cor(TEXT("#c8a27a"), 0.95f);
			UMaterialInterface* Moldura = M->Cor(TEXT("#8a5a36"), 0.6f);
			UMaterialInterface* Pinos[] = { M->Cor(TEXT("#e5484d"), 0.4f), M->Cor(TEXT("#3fa9f5"), 0.4f), M->Cor(TEXT("#ffc93c"), 0.4f), M->Cor(TEXT("#2e8b57"), 0.4f) };
			G.Base = CaixaAvisosXf();
			const float L = CAIXA_AVISOS_L, A = CAIXA_AVISOS_A;
			CaixaCm(G, Cortica, -1.1f, 0.f, 0.f, 1.6f, L, A);
			CaixaCm(G, Moldura, -1.f, 0.f, A * 0.5f + 1.f, 2.2f, L + 4.f, 2.f);
			CaixaCm(G, Moldura, -1.f, 0.f, -A * 0.5f - 1.f, 2.2f, L + 4.f, 2.f);
			CaixaCm(G, Moldura, -1.f, L * 0.5f + 1.f, 0.f, 2.2f, 2.f, A);
			CaixaCm(G, Moldura, -1.f, -L * 0.5f - 1.f, 0.f, 2.2f, 2.f, A);
			int32 k = 0;
			for (const FCaixaBilhete& B : CAIXA_BILHETES)
			{
				const FQuat Giro(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(B.Giro));
				CaixaCm(G, M->Cor(B.Cor, 0.9f), -0.25f + k * 0.02f, B.Y, B.Z, 0.1f, B.L, B.A, Giro);
				ObjPercevejo(G, Pinos[k % 4], FTransform(FQuat::FindBetweenNormals(FVector::UpVector, FVector(1.f, 0.f, 0.f)), FVector(-0.1f, B.Y, B.Z + B.A * 0.5f - 1.5f)));
				k++;
			}
			CaixaSolta(G);
		}
	}

	/** Balcao inteiro numa geometria so (cm do mundo; o ator fica na origem). */
	void CaixaBalcaoGeo(FBuqueGeo& G, AMundoFlor* M)
	{
		CaixaCorpo(G, M);
		CaixaRecheio(G, M);
		CaixaPdv(G, M);
		CaixaEmbalagens(G, M);
		CaixaMimos(G, M);
		CaixaAlto(G, M);
		CaixaChaoELado(G, M);
		G.Base = FTransform::Identity;
		G.Xf = FTransform::Identity;
	}
}
// <<< CAIXA_GEO

namespace
{
	// ---------- ator: tela, colisao e textos ----------
	constexpr int32 CAIXA_RT_W = 640, CAIXA_RT_H = 400;            // render target das telas (16:10, como os quadros)
	constexpr float CAIXA_BRILHO = 1.f;                            // tela digital acesa
	constexpr float CAIXA_TICK = 0.25f;                            // s entre conferencias da fila (a tela so redesenha se mudou)
	constexpr float CAIXA_PAGO_SEGUNDOS = 3.5f;                    // "PAGO" na tela depois da venda
	constexpr float CAIXA_PERTO_CM = 90.f;                         // cliente da vez a menos disso do lugar 0 da fila = no caixa
	constexpr float CAIXA_MIRA_ALT = 0.18f;                        // caixa de mira em cima do tampo (pega os objetos do PDV)
	const FColor CAIXA_CREME(255, 246, 222);
	const FColor CAIXA_OURO(242, 205, 110);
	const FColor CAIXA_TINTA(35, 48, 42);

	/** "vaso de Rosa (R$ 12,50)" na dica do caixa (AClientela::DicaCaixa): especie e preco. false se nao achou. */
	bool CaixaLerVaso(const FString& Dica, FString& Especie, float& Preco)
	{
		const int32 Ini = Dica.Find(TEXT("vaso de "), ESearchCase::IgnoreCase);
		if (Ini == INDEX_NONE) return false;
		const int32 Abre = Dica.Find(TEXT(" (R$ "), ESearchCase::CaseSensitive, ESearchDir::FromStart, Ini);
		if (Abre == INDEX_NONE) return false;
		const int32 Fecha = Dica.Find(TEXT(")"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Abre);
		if (Fecha == INDEX_NONE) return false;
		Especie = Dica.Mid(Ini + 8, Abre - Ini - 8);
		FString Num = Dica.Mid(Abre + 5, Fecha - Abre - 5);
		Num.ReplaceInline(TEXT("."), TEXT(""));
		Num.ReplaceInline(TEXT(","), TEXT("."));
		Preco = FCString::Atof(*Num);
		return Preco > 0.f;
	}
}

FString FCaixaTelaEstado::Chave() const
{
	return FString::Printf(TEXT("%d|%s|%s|%d|%.2f|%d|%s|%d|%.2f|%d"), Modo, *Nome, *Item, IconeItem, Total, bCartao ? 1 : 0, *Tecla, bAjudante ? 1 : 0, VendasHoje, Minuto);
}

ACaixaLoja::ACaixaLoja()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = CAIXA_TICK;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
}

void ACaixaLoja::Montar(AMundoFlor* Mundo, ALojaFlor* Loja)
{
	M = Mundo;
	LojaDona = Loja;
	if (!M) return;
	// Cartao com tag de acao (FlorUI): mirar em qualquer parte do balcao e apertar E cobra (Acao Caixa).
	const FString Dica = FFlorCartao().Titulo(EFlorIcone::Carrinho, TEXT("Caixa")).Acao(EFlorAcao::Caixa).ToString();

	// O movel e tudo em cima dele numa malha procedural so (uma secao por material) + hastes instanciadas.
	FBuqueGeo G;
	CaixaBalcaoGeo(G, M);
	Malha = NewObject<UProceduralMeshComponent>(this, TEXT("BalcaoCaixa"));
	Malha->SetupAttachment(RootComponent);
	Malha->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Malha->SetCastShadow(true);
	Malha->RegisterComponent();
	G.Aplicar(Malha);

	Colisoes(Dica);
	Telas(Dica);
	Textos();
	Plantas();
	EntradasAntes = EntradasHoje();
	Estado = Coletar();
	ChaveDesenhada = Estado.Chave();
	if (Tela) Tela->Redesenhar();
	AtualizarTextosTela();
}

void ACaixaLoja::Colisoes(const FString& Dica)
{
	// Corpo (bloqueia tudo) e uma faixa so de mira em cima do tampo (monitor, maquininha, sacolas...), que comeca atras
	// da frente da gaveta do dinheiro para a gaveta continuar miravel.
	struct FCaixaVolume { float X0, X1, Y0, Y1, Z0, Z1; bool bSolido; };
	const FCaixaVolume Volumes[] = {
		{ CAIXA_X0 - CAIXA_BEIRAL_L, CAIXA_X1 + CAIXA_BEIRAL_L, 0.f, CAIXA_TOPO, CAIXA_ZA, CAIXA_ZC + CAIXA_BEIRAL_C, true },
		{ CAIXA_X0, CAIXA_X1, CAIXA_TOPO, CAIXA_TOPO + CAIXA_MIRA_ALT, CAIXA_PDV_Z0 + 0.01f, CAIXA_ZC + CAIXA_BEIRAL_C, false },
	};
	for (const FCaixaVolume& V : Volumes)
	{
		UBoxComponent* B = NewObject<UBoxComponent>(this);
		B->SetupAttachment(RootComponent);
		B->SetRelativeLocation(CaixaU((V.X0 + V.X1) * 0.5f, (V.Y0 + V.Y1) * 0.5f, (V.Z0 + V.Z1) * 0.5f));
		B->SetBoxExtent(FVector((V.Z1 - V.Z0) * 50.f, (V.X1 - V.X0) * 50.f, (V.Y1 - V.Y0) * 50.f));
		B->SetCollisionObjectType(ECC_WorldStatic);
		B->SetCollisionEnabled(V.bSolido ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::QueryOnly);
		B->SetCollisionResponseToAllChannels(V.bSolido ? ECR_Block : ECR_Ignore);
		if (!V.bSolido) B->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		B->SetHiddenInGame(true);
		B->RegisterComponent();
		M->AdicionarDica(B, Dica);
	}
}

void ACaixaLoja::Telas(const FString& Dica)
{
	// Um render target so para o monitor (atendente) e o visor (cliente): desenhado com o FlorUI quando muda.
	Tela = UFlorTela::Criar(this, CAIXA_RT_W, CAIXA_RT_H, [this](UCanvas* TC, float TW, float TH) { DesenharTela(TC, TW, TH); }, CAIXA_BRILHO);
	UMaterialInterface* MatTela = Tela ? Tela->Material() : nullptr;
	// Plano B (M_UI_Tela ainda nao existe): vidro verde-escuro aceso com texto 3D por cima.
	UMaterialInterface* MatQuad = MatTela ? MatTela : M->Emissivo(TEXT("#1f5e43"), 0.6f);
	const FTransform Lugares[] = { CaixaMonitorXf(), CaixaVisorXf() };
	const float Larguras[] = { CAIXA_MON_L, CAIXA_VIS_L };
	const float Alturas[] = { CAIXA_MON_A, CAIXA_VIS_A };
	for (int32 i = 0; i < 2; i++)
	{
		const FTransform& L = Lugares[i];
		const FTransform Centro(L.GetRotation(), L.TransformPosition(FVector(CAIXA_TELA_FRENTE, 0.f, 0.f)));
		if (UProceduralMeshComponent* Q = UFlorTela::Quadro(this, RootComponent, Centro, Larguras[i], Alturas[i], MatQuad, true))
			M->AdicionarDica(Q, Dica);
		if (!MatTela)
			TextosTela.Add(Escrever(TEXT(""), L.TransformPosition(FVector(CAIXA_TELA_FRENTE + 0.3f, 0.f, 0.f)), L.Rotator(), i == 0 ? 3.2f : 1.9f, CAIXA_CREME));
	}
}

UTextRenderComponent* ACaixaLoja::Escrever(const FString& Txt, const FVector& PosCm, const FRotator& Giro, float Tamanho, const FColor& CorTexto)
{
	UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
	T->SetupAttachment(RootComponent);
	T->SetText(FText::FromString(Txt));
	T->SetWorldSize(Tamanho);
	T->SetHorizontalAlignment(EHTA_Center);
	T->SetVerticalAlignment(EVRTA_TextCenter);
	T->SetTextRenderColor(CorTexto);
	T->SetRelativeLocationAndRotation(PosCm, Giro);
	T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	T->SetCastShadow(false);
	T->RegisterComponent();
	return T;
}

void ACaixaLoja::Textos()
{
	// Placa pendurada: CAIXA dos dois lados (quem entra pela porta ve de longe) e "PAGUE AQUI" embaixo.
	const float FaceCm = CAIXA_PLACA_E * 50.f + 0.5f;
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		const float S = Lado == 0 ? 1.f : -1.f;
		const FRotator Giro(0.f, Lado == 0 ? 0.f : 180.f, 0.f);
		Escrever(TEXT("CAIXA"), CaixaU(CAIXA_PLACA_X, CAIXA_PLACA_Y + 0.035f, CAIXA_PLACA_Z) + FVector(S * FaceCm, 0.f, 0.f), Giro, 15.f, CAIXA_CREME);
		Escrever(TEXT("PAGUE AQUI"), CaixaU(CAIXA_PLACA_X, CAIXA_PLACA_Y - 0.085f, CAIXA_PLACA_Z) + FVector(S * FaceCm, 0.f, 0.f), Giro, 4.5f, CAIXA_OURO);
	}
	// Placa da frente do balcao e o tapete do cliente (deitado, lido por quem chega ao balcao).
	Escrever(TEXT("CAIXA"), CaixaU((CAIXA_R0 + CAIXA_R1) * 0.5f, 0.67f, CAIXA_ZC + 0.021f), FRotator::ZeroRotator, 11.f, CAIXA_CREME);
	Escrever(TEXT("PAGUE AQUI"), CaixaU(CAIXA_TAPETE_X, CAIXA_PISO_Y + 0.014f, CAIXA_TAPETE_Z + 0.16f), FRotator(90.f, 0.f, 0.f), 8.f, CAIXA_CREME);
	// Plaquinha PIX/cartao (segue a inclinacao da placa).
	const FTransform Pix = CaixaPixXf();
	Escrever(TEXT("PIX"), Pix.TransformPosition(FVector(0.25f, 0.f, CAIXA_PIX_A - 1.6f)), Pix.Rotator(), 2.4f, FColor::White);
	Escrever(TEXT("CARTAO E DINHEIRO"), Pix.TransformPosition(FVector(0.15f, 0.f, 2.2f)), Pix.Rotator(), 1.05f, CAIXA_TINTA);
	// Faixa da vitrine de mimos.
	Escrever(TEXT("MIMOS"), CaixaU(CAIXA_MIMOS_X, CAIXA_TOPO + 0.015f, CAIXA_MIMOS_Z + 0.153f), FRotator::ZeroRotator, 2.2f, CAIXA_CREME);
	// Bilhetes do quadro de avisos.
	const FTransform Avisos = CaixaAvisosXf();
	const TCHAR* Bilhetes[][2] = { { TEXT("ENTREGAMOS"), TEXT("NO BAIRRO") }, { TEXT("BUQUES SOB"), TEXT("ENCOMENDA") } };
	for (int32 k = 0; k < 2; k++)
	{
		const FCaixaBilhete& B = CAIXA_BILHETES[k];
		const FTransform Bilhete(FQuat(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(B.Giro)), FVector(-0.15f, B.Y, B.Z));
		const FTransform Mundo = Bilhete * Avisos;
		for (int32 Linha = 0; Linha < 2; Linha++)
			Escrever(Bilhetes[k][Linha], Mundo.TransformPosition(FVector(0.f, 0.f, 1.3f - Linha * 2.6f)), Mundo.Rotator(), 1.9f, CAIXA_TINTA);
	}
}

void ACaixaLoja::Plantas()
{
	// Plantinhas de verdade (mesmas malhas dos vasos) no nicho direito do cliente.
	struct FCaixaPlanta { const TCHAR* Especie; float X; float Escala; };
	const FCaixaPlanta Lista[] = { { TEXT("suculenta"), 4.58f, 0.85f }, { TEXT("violeta"), 4.8f, 0.62f }, { TEXT("kalanchoe"), 5.02f, 0.5f } };
	int32 Semente = 310;
	for (const FCaixaPlanta& P : Lista)
		M->Enfeitar(P.Especie, CaixaU(P.X, CAIXA_NICHO_PRAT, 8.875f), Semente * 37.f, P.Escala, Semente++);
}

float ACaixaLoja::EntradasHoje() const
{
	if (!M) return 0.f;
	// Faturamento bruto do dia (livro caixa); sem ele, o saldo (a diferenca da venda vira o liquido).
	return M->Gestao ? UGestao::Entradas(M->Gestao->Hoje()) : M->SaldoAtual();
}

FCaixaTelaEstado ACaixaLoja::Coletar() const
{
	FCaixaTelaEstado E;
	if (!M) return E;
	E.Minuto = ((M->MinutoAbsoluto() % 1440) + 1440) % 1440;
	E.VendasHoje = M->Gestao ? UGestao::Entradas(M->Gestao->Hoje()) : -1.f;
	AClientela* Cl = M->Clientela;
	E.bAjudante = Cl && Cl->AjudanteAtivo();
	const UWorld* W = GetWorld();
	if (PagoAte > 0.f && W && W->GetTimeSeconds() < PagoAte)
	{
		E.Modo = 2;
		E.Total = ValorPago;
		return E;
	}
	const ACliente* C = Cl ? Cl->CabecaDaFila() : nullptr;
	if (!C || C->Estado != EEstadoCliente::NaFila) return E;
	if (LojaDona && FVector::DistSquared2D(C->GetActorLocation(), LojaDona->PosFila(0)) > FMath::Square(CAIXA_PERTO_CM)) return E;
	E.Modo = 1;
	E.Nome = C->Nome;
	E.bCartao = C->bCartao;
	switch (C->Desejo)
	{
	case EDesejo::Vaso:
	{
		E.IconeItem = static_cast<uint8>(EFlorIcone::Vaso);
		E.Item = TEXT("Vaso florido");
		E.Tecla = TEXT("Cobrar");
		// O preco do vaso so aparece na dica do caixa (o AMundoFlor nao expoe Preco): le de la.
		FString Especie;
		float Preco = 0.f;
		if (Cl && CaixaLerVaso(Cl->DicaCaixa(), Especie, Preco))
		{
			E.Item = TEXT("Vaso de ") + Especie;
			E.Total = Preco;
		}
		break;
	}
	case EDesejo::Maco:
	{
		E.IconeItem = static_cast<uint8>(EFlorIcone::Flor);
		const int32 I = IndiceItemBuque(C->ItemMaco);
		E.Item = FString::Printf(TEXT("%d x %s"), C->HastesMaco, I != INDEX_NONE ? CatalogoBuque()[I].Nome : TEXT("flor"));
		E.Total = C->PrecoItem;
		E.Tecla = TEXT("Cobrar");
		break;
	}
	case EDesejo::Buque:
		E.IconeItem = static_cast<uint8>(EFlorIcone::Buque);
		E.Item = C->Ocasiao.IsEmpty() ? FString(TEXT("Encomenda de buque")) : TEXT("Buque: ") + C->Ocasiao;
		E.Tecla = TEXT("Anotar pedido");
		break;
	case EDesejo::Retirar:
	default:
	{
		E.IconeItem = static_cast<uint8>(EFlorIcone::Buque);
		E.Item = TEXT("Retirar buque");
		const FPedidoBuque* P = M->Buques ? M->Buques->Pedido(C->PedidoBuque) : nullptr;
		if (P && M->Buques->PedidoPronto(C->PedidoBuque))
		{
			E.Total = P->Preco;
			E.Tecla = TEXT("Entregar e cobrar");
		}
		else
		{
			E.Item = TEXT("Buque ainda nao ficou pronto");
			E.Tecla = TEXT("Pedir para aguardar");
		}
		break;
	}
	}
	return E;
}

void ACaixaLoja::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M || !GetWorld()) return;
	if (PagoAte > 0.f && GetWorld()->GetTimeSeconds() >= PagoAte) PagoAte = -1.f;
	// Base para o valor da proxima venda (a venda registra a receita e chama AoVender no mesmo quadro).
	EntradasAntes = EntradasHoje();
	Estado = Coletar();
	const FString K = Estado.Chave();
	if (K == ChaveDesenhada) return;
	ChaveDesenhada = K;
	if (Tela) Tela->Redesenhar();
	AtualizarTextosTela();
}

void ACaixaLoja::AoVender()
{
	if (!M || !GetWorld()) return;
	const float Agora = EntradasHoje();
	ValorPago = EntradasAntes >= 0.f ? FMath::Max(0.f, Agora - EntradasAntes) : 0.f;
	EntradasAntes = Agora;
	PagoAte = GetWorld()->GetTimeSeconds() + CAIXA_PAGO_SEGUNDOS;
	Estado = Coletar();
	ChaveDesenhada = Estado.Chave();
	if (Tela) Tela->Redesenhar();
	AtualizarTextosTela();
}

void ACaixaLoja::AtualizarTextosTela()
{
	if (TextosTela.Num() == 0) return;
	FString Txt;
	switch (Estado.Modo)
	{
	case 2: Txt = Estado.Total > 0.f ? TEXT("PAGO\n") + FlorUI::Reais(Estado.Total) : FString(TEXT("PAGO")); break;
	case 1: Txt = Estado.Total >= 0.f ? Estado.Nome + TEXT("\n") + FlorUI::Reais(Estado.Total) : Estado.Nome; break;
	default: Txt = TEXT("CAIXA LIVRE"); break;
	}
	for (UTextRenderComponent* T : TextosTela)
		if (T) T->SetText(FText::FromString(Txt));
}

void ACaixaLoja::DesenharTela(UCanvas* C, float W, float H) const
{
	if (!C) return;
	const float S = H / CAIXA_RT_H;
	const FCaixaTelaEstado& E = Estado;
	// Fundo e barra de cima com o logo da loja e o relogio.
	FlorUI::Retangulo(C, 0.f, 0.f, W, H, E.Modo == 2 ? FlorUI::Verde : FlorUI::VerdeEscuro);
	FlorUI::Retangulo(C, 0.f, 0.f, W, 64.f * S, E.Modo == 2 ? FlorUI::VerdeEscuro : FlorUI::Verde);
	FlorUI::Circulo(C, 36.f * S, 32.f * S, 23.f * S, FlorUI::Creme);
	FlorUI::Icone(C, EFlorIcone::Flor, 36.f * S, 32.f * S, 34.f * S);
	FlorUI::Texto(C, TEXT("FLORICULTURA"), 70.f * S, 15.f * S, 32.f * S, FlorUI::Creme);
	FlorUI::Texto(C, FlorUI::Hora(E.Minuto), W - 20.f * S, 16.f * S, 30.f * S, FlorUI::Creme, EFlorAlinha::Direita);

	if (E.Modo == 2)
	{
		// Pago: check grande, valor e agradecimento.
		FlorUI::Circulo(C, W * 0.5f, 140.f * S, 50.f * S, FlorUI::Creme);
		FlorUI::Icone(C, EFlorIcone::Check, W * 0.5f, 140.f * S, 70.f * S);
		FlorUI::Texto(C, TEXT("PAGO!"), W * 0.5f, 196.f * S, 56.f * S, FlorUI::Creme, EFlorAlinha::Centro);
		if (E.Total > 0.f) FlorUI::Texto(C, FlorUI::Reais(E.Total), W * 0.5f, 262.f * S, 46.f * S, FlorUI::Amarelo, EFlorAlinha::Centro);
		FlorUI::Texto(C, TEXT("Obrigado, volte sempre!"), W * 0.5f, 330.f * S, 26.f * S, FlorUI::Creme, EFlorAlinha::Centro);
		return;
	}
	if (E.Modo == 1)
	{
		// Cliente no caixa: cartao claro com quem e, o que leva, como paga e o total grande.
		const float X0 = 20.f * S, Y0 = 80.f * S, CW = W - 40.f * S, CH = 220.f * S;
		FlorUI::Cartao(C, X0, Y0, CW, CH, FlorUI::Creme, FlorUI::CremeEscuro, 16.f * S, false);
		FlorUI::Icone(C, EFlorIcone::Pessoa, X0 + 34.f * S, Y0 + 34.f * S, 36.f * S);
		const FString Pag = E.bCartao ? TEXT("CARTAO") : TEXT("DINHEIRO");
		const EFlorIcone IPag = E.bCartao ? EFlorIcone::Cartao : EFlorIcone::Nota;
		const float WSelo = FlorUI::LarguraSelo(C, Pag, 20.f * S, IPag);
		FlorUI::Texto(C, FlorUI::Caber(C, E.Nome, 32.f * S, CW - WSelo - 90.f * S), X0 + 62.f * S, Y0 + 16.f * S, 32.f * S, FlorUI::Tinta, EFlorAlinha::Esquerda, false);
		FlorUI::Selo(C, Pag, X0 + CW - WSelo - 16.f * S, Y0 + 18.f * S, 20.f * S, E.bCartao ? FlorUI::Azul : FlorUI::Verde, FlorUI::Branco, IPag);
		FlorUI::Icone(C, static_cast<EFlorIcone>(E.IconeItem), X0 + 34.f * S, Y0 + 88.f * S, 34.f * S);
		FlorUI::Texto(C, FlorUI::Caber(C, E.Item, 28.f * S, CW - 90.f * S), X0 + 62.f * S, Y0 + 72.f * S, 28.f * S, FlorUI::Tinta, EFlorAlinha::Esquerda, false);
		FlorUI::Retangulo(C, X0 + 20.f * S, Y0 + 124.f * S, CW - 40.f * S, 2.f * S, FlorUI::CremeEscuro);
		FlorUI::Texto(C, TEXT("TOTAL"), X0 + 24.f * S, Y0 + 158.f * S, 24.f * S, FlorUI::Cinza, EFlorAlinha::Esquerda, false);
		const FString Total = E.Total >= 0.f ? FlorUI::Reais(E.Total) : FString(TEXT("a combinar"));
		FlorUI::Texto(C, Total, X0 + CW - 24.f * S, Y0 + 138.f * S, (E.Total >= 0.f ? 60.f : 34.f) * S, E.Total >= 0.f ? FlorUI::Verde : FlorUI::Cinza, EFlorAlinha::Direita, false);
		// Faixa de acao do jogador: "[E] Cobrar" em amarelo (o que fazer agora).
		if (!E.Tecla.IsEmpty())
		{
			FlorUI::RetanguloRedondo(C, X0, 318.f * S, CW, 64.f * S, 14.f * S, FlorUI::Amarelo);
			FlorUI::Acao(C, TEXT("E"), E.Tecla, X0 + 22.f * S, 330.f * S, 26.f * S, FlorUI::Tinta);
			if (E.bAjudante) FlorUI::Texto(C, TEXT("ou o ajudante atende"), X0 + CW - 20.f * S, 338.f * S, 20.f * S, FlorUI::Tinta, EFlorAlinha::Direita, false);
		}
		return;
	}
	// Caixa livre: check, recado e o faturamento do dia.
	FlorUI::Circulo(C, W * 0.5f, 140.f * S, 46.f * S, FlorUI::Verde);
	FlorUI::Icone(C, EFlorIcone::Check, W * 0.5f, 140.f * S, 62.f * S);
	FlorUI::Texto(C, TEXT("CAIXA LIVRE"), W * 0.5f, 196.f * S, 50.f * S, FlorUI::Creme, EFlorAlinha::Centro);
	FlorUI::Texto(C, E.bAjudante ? TEXT("O ajudante cuida do caixa") : TEXT("Proximo cliente, por favor"), W * 0.5f, 258.f * S, 24.f * S, FlorUI::VerdeClaro, EFlorAlinha::Centro);
	if (E.VendasHoje >= 0.f)
		FlorUI::Valor(C, EFlorIcone::Faturamento, TEXT("Vendas de hoje  ") + FlorUI::Reais(E.VendasHoje), 40.f * S, 330.f * S, 26.f * S, FlorUI::Creme);
}
