// Objetos de gaveta e armario modelados por codigo (agente MANUSEAVEIS). Mesmo padrao do BuqueGeo: cm, Z para cima.
#include "ManuseaveisGeo.h"
#include "MundoFlor.h"

namespace
{
	constexpr float MANG_DOIS_PI = 2.f * UE_PI;
	constexpr float MANG_TUBO_ROLO = 2.3f;       // raio de fora do tubo de papelao dos rolos de papel (cm)
	constexpr float MANG_DISCO_CARRETEL = 0.18f; // espessura dos discos do carretel (igual ao ObjCarretel)
	constexpr float MANG_FURO_CARRETEL = 0.55f;

	/** Retangulo de cantos arredondados (anti-horario visto de +Z), centrado em C. */
	void MANG_RetRedondo(TArray<FVector2D>& Saida, float L, float W, float Raio, const FVector2D& C, int32 NCanto = 4)
	{
		Saida.Reset();
		const float Rc = FMath::Min(Raio, FMath::Min(L, W) * 0.49f);
		const float HX = L * 0.5f - Rc, HY = W * 0.5f - Rc;
		const FVector2D Cantos[4] = { FVector2D(HX, -HY), FVector2D(HX, HY), FVector2D(-HX, HY), FVector2D(-HX, -HY) };
		for (int32 c = 0; c < 4; c++)
			for (int32 i = 0; i <= NCanto; i++)
			{
				const float A = (-0.5f + c * 0.5f) * UE_PI + 0.5f * UE_PI * i / NCanto;
				Saida.Add(C + Cantos[c] + FVector2D(Rc * FMath::Cos(A), Rc * FMath::Sin(A)));
			}
	}

	/** Poligono regular (anti-horario) para discos pequenos. */
	void MANG_Disco(TArray<FVector2D>& Saida, const FVector2D& C, float Raio, int32 Lados)
	{
		Saida.Reset();
		for (int32 i = 0; i < Lados; i++)
		{
			const float A = MANG_DOIS_PI * i / Lados;
			Saida.Add(C + FVector2D(Raio * FMath::Cos(A), Raio * FMath::Sin(A)));
		}
	}

	/** Giro que leva o eixo Z local (eixo do torno) para +X. */
	FQuat MANG_EixoX() { return GeoGiro(FVector(0.f, 0.f, 1.f), FVector(0.f, -1.f, 0.f)); }
	/**
	 * Perfil lateral: X local = X, Y local = altura (Z), Z local = -Y. Um contorno (x, altura) da Placa vira um
	 * perfil extrudado na largura; um Torno fica com o eixo deitado ao longo de Y.
	 */
	FQuat MANG_Perfil() { return GeoGiro(FVector(1.f, 0.f, 0.f), FVector(0.f, 0.f, 1.f)); }

	void MANG_Por(FBuqueGeo& G, const FQuat& Q, const FVector& P, const FTransform& T)
	{
		G.Xf = FTransform(Q, P) * T;
	}

	/** Laco circular fechado (pontos) no plano dado por dois eixos. */
	void MANG_Circulo(TArray<FVector>& Saida, const FVector& C, const FVector& A, const FVector& B, float Raio, int32 N)
	{
		Saida.Reset();
		for (int32 i = 0; i <= N; i++)
		{
			const float Ang = MANG_DOIS_PI * i / N;
			Saida.Add(C + A * (Raio * FMath::Cos(Ang)) + B * (Raio * FMath::Sin(Ang)));
		}
	}
}

void ManPrepararMats(FManMats& Mt, AMundoFlor* M)
{
	if (!M) return;
	Mt.Inox = M->Cor(TEXT("#d3d8db"), 0.22f, 0.95f);
	Mt.AcoEscuro = M->Cor(TEXT("#55595c"), 0.4f, 0.8f);
	Mt.Latao = M->Cor(TEXT("#b08d57"), 0.35f, 0.8f);
	Mt.Preto = M->Cor(TEXT("#232526"), 0.55f);
	Mt.Borracha = M->Cor(TEXT("#2c2c2c"), 0.9f);
	Mt.CaboVerde = M->Cor(TEXT("#3f8f5a"), 0.4f);
	Mt.CaboVermelho = M->Cor(TEXT("#c62828"), 0.45f);
	Mt.CaboPreto = M->Cor(TEXT("#1e1e1e"), 0.4f);
	Mt.CaboAmarelo = M->Cor(TEXT("#f2c230"), 0.45f);
	Mt.MadeiraCabo = M->Cor(TEXT("#8a5a36"), 0.55f);
	Mt.PapelBranco = M->Cor(TEXT("#fbfbf7"), 0.85f);
	Mt.PapelPauta = M->Cor(TEXT("#8fb3d9"), 0.8f);
	Mt.PapelMargem = M->Cor(TEXT("#e07a7a"), 0.8f);
	Mt.Creme = M->Cor(TEXT("#fffdf6"), 0.8f);
	Mt.Kraft = M->Cor(TEXT("#c79a66"), 0.9f);
	Mt.KraftEscuro = M->Cor(TEXT("#a77c4e"), 0.9f);
	Mt.Papelao = M->Cor(TEXT("#a8835a"), 0.95f);
	Mt.Rosa = M->Cor(TEXT("#f6c6d6"), 0.75f);
	Mt.Menta = M->Cor(TEXT("#cdeedb"), 0.75f);
	Mt.Terracota = M->Cor(TEXT("#c8693e"), 0.9f);
	Mt.TerracotaClara = M->Cor(TEXT("#d98a5f"), 0.9f);
	Mt.Espuma = M->Cor(TEXT("#4c8f3f"), 0.97f);
	Mt.EspumaFuro = M->Cor(TEXT("#24461f"), 1.f);
	Mt.Elastico = M->Cor(TEXT("#d9a64a"), 0.6f);
	Mt.LuvaTecido = M->Cor(TEXT("#9cc59a"), 0.95f);
	Mt.LuvaPalma = M->Cor(TEXT("#3f6e3a"), 0.7f);
	Mt.LuvaPunho = M->Cor(TEXT("#f28c8c"), 0.95f);
	Mt.Vidro = M->Filme(TEXT("#e4f3f8"), 0.18f);
	Mt.Agua = M->Filme(TEXT("#cfe8ef"), 0.28f);
	Mt.Durex = M->Filme(TEXT("#eef4ea"), 0.45f);
	Mt.FitaMarrom = M->Cor(TEXT("#b07a3c"), 0.35f);
	Mt.Tela = M->Cor(TEXT("#a9b8a0"), 0.6f);
	Mt.Solar = M->Cor(TEXT("#3b2a35"), 0.3f, 0.2f);
	Mt.TeclaClara = M->Cor(TEXT("#e8e6df"), 0.6f);
	Mt.TeclaEscura = M->Cor(TEXT("#4a4f54"), 0.6f);
	Mt.TeclaLaranja = M->Cor(TEXT("#f08a3c"), 0.55f);
	Mt.CorpoCalc = M->Cor(TEXT("#33373b"), 0.6f);
	Mt.CapaBloco = M->Cor(TEXT("#2e8b57"), 0.7f);
	Mt.CanetaAzul = M->Cor(TEXT("#1d4f91"), 0.35f);
	Mt.Juta = M->Cor(TEXT("#b8925f"), 1.f);
	Mt.ArameVerde = M->Cor(TEXT("#3f6b3a"), 0.5f, 0.4f);
	Mt.PistolaCorpo = M->Cor(TEXT("#2f7fc1"), 0.45f);
	Mt.BastaoCola = M->Filme(TEXT("#f4f1e4"), 0.7f);
	Mt.SacoSubstrato = M->Cor(TEXT("#2f5d3a"), 0.55f);
	Mt.SacoAdubo = M->Cor(TEXT("#e8a53a"), 0.5f);
	Mt.RotuloClaro = M->Cor(TEXT("#f4ecd8"), 0.7f);
	Mt.RotuloAmarelo = M->Cor(TEXT("#f2c230"), 0.6f);
	Mt.Terra = M->Cor(TEXT("#4a3423"), 1.f);
	Mt.GrampoCorpo = M->Cor(TEXT("#c62828"), 0.4f);
	Mt.PresenteRosa = M->Cor(TEXT("#f6c6d6"), 0.7f);
	Mt.PresenteMenta = M->Cor(TEXT("#cdeedb"), 0.7f);
	Mt.PresenteCreme = M->Cor(TEXT("#fbeaa6"), 0.7f);
	Mt.FitaPresente = M->Cor(TEXT("#e2477e"), 0.3f);
	Mt.FitaDourada = M->Cor(TEXT("#d4a64a"), 0.3f, 0.4f);
	Mt.DiscoCarretel = M->Filme(TEXT("#eef4f6"), 0.3f);
	Mt.Marca = M->Cor(TEXT("#35584a"), 0.95f);
	Mt.MarcaAcesa = M->Emissivo(TEXT("#8fe3a0"), 0.8f);
}

// ======================= ferramentas =======================

void ManFacaFloral(FBuqueGeo& G, const FManMats& Mt, const FTransform& T)
{
	// Cabo de madeira (eixo X) com virola de latao; centro do cabo a 1 cm do tampo.
	const float ZC = 1.f;
	MANG_Por(G, MANG_EixoX(), FVector(0.f, 0.f, ZC), T);
	G.Torno(Mt.MadeiraCabo, { FVector2D(0.f, -10.6f), FVector2D(0.7f, -10.5f), FVector2D(0.95f, -10.1f), FVector2D(1.02f, -9.4f), FVector2D(1.05f, -4.f),
		FVector2D(0.98f, -1.2f), FVector2D(0.92f, -0.6f), FVector2D(0.f, -0.6f) }, 16, 35.f);
	G.Torno(Mt.Latao, { FVector2D(0.f, -0.6f), FVector2D(0.93f, -0.6f), FVector2D(0.93f, 0.3f), FVector2D(0.f, 0.3f) }, 16, 30.f);
	// Rebites de latao dos dois lados do cabo.
	for (float X : { -2.2f, -8.4f })
		for (float S : { -1.f, 1.f })
		{
			G.Xf = T;
			G.Elipsoide(Mt.Latao, FVector(X, S * 1.0f, ZC), FQuat::Identity, FVector(0.28f, 0.06f, 0.28f), 8, 4);
		}
	// Lamina curva (bico de papagaio) deitada: duas placas (a base reta e a ponta que desce), fio do lado -Y.
	G.Xf = T;
	const float Z0 = ZC - 0.07f, Z1 = ZC + 0.07f;
	G.Placa(Mt.Inox, { FVector2D(0.3f, -0.85f), FVector2D(2.2f, -0.8f), FVector2D(4.4f, -0.9f), FVector2D(4.4f, 0.72f), FVector2D(2.5f, 0.9f),
		FVector2D(0.3f, 0.85f) }, Z0, Z1);
	G.Placa(Mt.Inox, { FVector2D(4.3f, -0.9f), FVector2D(5.f, -1.f), FVector2D(6.3f, -1.25f), FVector2D(7.2f, -1.45f), FVector2D(7.45f, -1.5f),
		FVector2D(7.3f, -1.15f), FVector2D(6.6f, -0.4f), FVector2D(5.6f, 0.3f), FVector2D(4.3f, 0.7f) }, Z0, Z1);
	G.Xf = FTransform::Identity;
}

void ManGrampeador(FBuqueGeo& G, const FManMats& Mt, UMaterialInterface* Corpo, const FTransform& T)
{
	TArray<FVector2D> C;
	G.Xf = T;
	// Base de plastico preto com a bigorna de metal na frente.
	MANG_RetRedondo(C, 14.f, 3.8f, 1.3f, FVector2D(0.f, 0.f));
	G.Placa(Mt.Preto, C, 0.f, 0.5f);
	G.Caixa(Mt.Inox, FVector(5.5f, 0.f, 0.53f), FVector(0.9f, 1.15f, 0.04f));
	// Carregador de metal (aparece entre a base e a tampa).
	G.Caixa(Mt.Inox, FVector(-0.4f, 0.f, 1.25f), FVector(6.2f, 1.05f, 0.5f));
	G.Caixa(Mt.Preto, FVector(-6.2f, 0.f, 1.1f), FVector(0.7f, 1.5f, 0.6f));
	// Tampa (perfil lateral arredondado) extrudada na largura.
	MANG_Por(G, MANG_Perfil(), FVector::ZeroVector, T);
	G.Placa(Corpo, { FVector2D(-7.f, 1.6f), FVector2D(6.2f, 1.6f), FVector2D(6.9f, 1.85f), FVector2D(7.15f, 2.4f), FVector2D(6.95f, 3.f),
		FVector2D(6.f, 3.35f), FVector2D(2.f, 3.6f), FVector2D(-3.f, 3.65f), FVector2D(-6.2f, 3.5f), FVector2D(-7.f, 3.05f), FVector2D(-7.25f, 2.3f) },
		-1.75f, 1.75f);
	// Pino da dobradica atras e plaquinha de metal na tampa.
	MANG_Por(G, MANG_Perfil(), FVector(-6.4f, 0.f, 1.6f), T);
	G.Torno(Mt.Inox, { FVector2D(0.f, -1.85f), FVector2D(0.32f, -1.85f), FVector2D(0.32f, 1.85f), FVector2D(0.f, 1.85f) }, 10, 30.f);
	G.Xf = T;
	G.Caixa(Mt.Inox, FVector(1.5f, 0.f, 3.64f), FVector(1.1f, 0.55f, 0.03f), FRotator(-1.f, 0.f, 0.f).Quaternion());
	G.Xf = FTransform::Identity;
}

void ManCalculadora(FBuqueGeo& G, const FManMats& Mt, const FTransform& T)
{
	TArray<FVector2D> C;
	G.Xf = T;
	// Corpo com chanfro (duas placas), visor com moldura, celula solar e 20 teclas.
	MANG_RetRedondo(C, 12.5f, 8.f, 0.9f, FVector2D(0.f, 0.f));
	G.Placa(Mt.CorpoCalc, C, 0.f, 1.f);
	MANG_RetRedondo(C, 12.1f, 7.6f, 0.75f, FVector2D(0.f, 0.f));
	G.Placa(Mt.CorpoCalc, C, 1.f, 1.22f);
	MANG_RetRedondo(C, 2.9f, 6.6f, 0.35f, FVector2D(4.4f, 0.f));
	G.Placa(Mt.Preto, C, 1.22f, 1.27f);
	MANG_RetRedondo(C, 2.1f, 5.8f, 0.15f, FVector2D(4.4f, 0.f));
	G.Placa(Mt.Tela, C, 1.27f, 1.3f);
	// Digitos do visor (tres tracos escuros a direita: "0.").
	G.Caixa(Mt.TeclaEscura, FVector(4.4f, 2.3f, 1.305f), FVector(0.55f, 0.06f, 0.004f));
	G.Caixa(Mt.TeclaEscura, FVector(4.4f, 2.85f, 1.305f), FVector(0.55f, 0.06f, 0.004f));
	G.Caixa(Mt.TeclaEscura, FVector(3.85f, 2.58f, 1.305f), FVector(0.06f, 0.28f, 0.004f));
	G.Caixa(Mt.TeclaEscura, FVector(4.95f, 2.58f, 1.305f), FVector(0.06f, 0.28f, 0.004f));
	G.Caixa(Mt.Solar, FVector(2.45f, 1.9f, 1.235f), FVector(0.45f, 1.5f, 0.02f));
	for (int32 Lin = 0; Lin < 5; Lin++)
		for (int32 Col = 0; Col < 4; Col++)
		{
			const float X = 1.3f - Lin * 1.55f, Y = -2.7f + Col * 1.8f;
			UMaterialInterface* Mat = Mt.TeclaClara;
			if (Lin == 0 || Col == 3) Mat = Mt.TeclaEscura;
			if (Lin == 4 && Col == 3) Mat = Mt.TeclaLaranja;
			MANG_RetRedondo(C, 1.15f, 1.45f, 0.3f, FVector2D(X, Y), 3);
			G.Placa(Mat, C, 1.22f, 1.5f);
		}
	G.Xf = FTransform::Identity;
}

void ManBlocoNotas(FBuqueGeo& G, const FManMats& Mt, const FTransform& T)
{
	G.Xf = T;
	// Costas de papelao, folhas, pauta azul e margem vermelha; espiral em cima (+X).
	G.Caixa(Mt.Kraft, FVector(0.f, 0.f, 0.08f), FVector(7.f, 5.f, 0.08f));
	G.Caixa(Mt.PapelBranco, FVector(-0.15f, 0.f, 0.45f), FVector(6.75f, 4.85f, 0.3f));
	for (int32 k = 0; k < 15; k++)
	{
		const float X = 5.2f - k * 0.78f;
		G.Caixa(Mt.PapelPauta, FVector(X, 0.25f, 0.752f), FVector(0.02f, 4.45f, 0.003f));
	}
	G.Caixa(Mt.PapelMargem, FVector(-0.5f, -3.5f, 0.753f), FVector(6.2f, 0.022f, 0.003f));
	// Anotacao a lapis (rabiscos curtos) nas duas primeiras linhas.
	FRandomStream R(41);
	for (int32 k = 0; k < 7; k++)
	{
		const float X = 4.95f - (k / 4) * 0.78f, Y = -3.f + (k % 4) * 1.6f + R.FRandRange(-0.2f, 0.2f);
		G.Caixa(Mt.CanetaAzul, FVector(X, Y, 0.754f), FVector(0.05f, R.FRandRange(0.35f, 0.7f), 0.003f));
	}
	TArray<FVector> Anel;
	for (int32 k = 0; k < 15; k++)
	{
		const float Y = -4.4f + k * 0.63f;
		MANG_Circulo(Anel, FVector(6.65f, Y, 0.45f), FVector(1.f, 0.f, 0.f), FVector(0.f, 0.f, 1.f), 0.52f, 12);
		G.Tubo(Mt.AcoEscuro, Anel, 0.055f, 0.055f, 4);
	}
	G.Xf = FTransform::Identity;
}

void ManCaneta(FBuqueGeo& G, const FManMats& Mt, UMaterialInterface* Corpo, const FTransform& T)
{
	const float R = 0.48f;
	MANG_Por(G, MANG_EixoX(), FVector(0.f, 0.f, R), T);
	G.Torno(Corpo, { FVector2D(0.f, -7.1f), FVector2D(0.4f, -7.05f), FVector2D(R, -6.8f), FVector2D(R, 3.2f), FVector2D(0.f, 3.2f) }, 14, 35.f);
	G.Torno(Mt.Preto, { FVector2D(0.f, 3.2f), FVector2D(R + 0.03f, 3.2f), FVector2D(R + 0.03f, 5.4f), FVector2D(0.f, 5.4f) }, 14, 30.f);
	G.Torno(Corpo, { FVector2D(0.f, 5.4f), FVector2D(R, 5.4f), FVector2D(0.22f, 6.6f), FVector2D(0.f, 6.6f) }, 14, 30.f);
	G.Torno(Mt.Inox, { FVector2D(0.f, 6.6f), FVector2D(0.2f, 6.6f), FVector2D(0.06f, 7.1f), FVector2D(0.f, 7.15f) }, 10, 30.f);
	// Clipe em cima, perto do fim.
	G.Xf = T;
	G.Caixa(Mt.Inox, FVector(-4.2f, 0.f, 2.f * R + 0.12f), FVector(2.3f, 0.17f, 0.06f));
	G.Caixa(Mt.Inox, FVector(-6.4f, 0.f, 2.f * R + 0.02f), FVector(0.2f, 0.17f, 0.12f));
	G.Xf = FTransform::Identity;
}

void ManFitaAdesiva(FBuqueGeo& G, const FManMats& Mt, const FTransform& T)
{
	// Suporte de mesa: duas laterais em caracol, base pesada e nariz com a serrinha; o rolo transparente no meio.
	MANG_Por(G, MANG_Perfil(), FVector::ZeroVector, T);
	const TArray<FVector2D> Lateral = { FVector2D(-6.f, 0.f), FVector2D(5.6f, 0.f), FVector2D(6.5f, 0.8f), FVector2D(6.6f, 2.6f), FVector2D(5.8f, 3.4f),
		FVector2D(3.6f, 3.7f), FVector2D(1.8f, 5.9f), FVector2D(-1.4f, 6.8f), FVector2D(-4.6f, 5.7f), FVector2D(-6.2f, 3.4f), FVector2D(-6.5f, 1.2f) };
	G.Placa(Mt.Preto, Lateral, -2.45f, -2.05f);
	G.Placa(Mt.Preto, Lateral, 2.05f, 2.45f);
	G.Xf = T;
	G.Caixa(Mt.Preto, FVector(0.f, 0.f, 0.8f), FVector(6.f, 2.06f, 0.8f));
	G.Caixa(Mt.Preto, FVector(5.2f, 0.f, 2.5f), FVector(1.3f, 2.06f, 0.95f));
	G.Caixa(Mt.Inox, FVector(6.45f, 0.f, 3.45f), FVector(0.1f, 1.15f, 0.28f));
	// Rolo (eixo ao longo de Y) com miolo branco.
	const float CX = -1.f, CZ = 3.4f, RF = 3.3f;
	MANG_Por(G, MANG_Perfil(), FVector(CX, 0.f, CZ), T);
	G.Torno(Mt.Durex, { FVector2D(2.6f, -0.95f), FVector2D(RF, -0.95f), FVector2D(RF, 0.95f), FVector2D(2.6f, 0.95f), FVector2D(2.6f, -0.95f) }, 24, 30.f);
	G.Torno(Mt.PapelBranco, { FVector2D(2.2f, -0.97f), FVector2D(2.6f, -0.97f), FVector2D(2.6f, 0.97f), FVector2D(2.2f, 0.97f), FVector2D(2.2f, -0.97f) }, 20, 30.f);
	// Fita que sai do alto do rolo e vai ate a serrinha.
	G.Xf = T;
	const float Ang = FMath::DegreesToRadians(64.f);
	const FVector Tangente(CX + RF * FMath::Cos(Ang), 0.f, CZ + RF * FMath::Sin(Ang));
	G.FitaLarga(Mt.Durex, { Tangente, FMath::Lerp(Tangente, FVector(6.45f, 0.f, 3.72f), 0.5f), FVector(6.45f, 0.f, 3.72f) },
		{ FVector(0.f, 1.f, 0.f), FVector(0.f, 1.f, 0.f), FVector(0.f, 1.f, 0.f) }, { 1.9f, 1.9f, 1.9f });
	G.Xf = FTransform::Identity;
}

void ManFitaEmpacotar(FBuqueGeo& G, const FManMats& Mt, const FTransform& T)
{
	G.Xf = T;
	G.Torno(Mt.Papelao, { FVector2D(3.4f, 0.f), FVector2D(3.8f, 0.f), FVector2D(3.8f, 4.9f), FVector2D(3.4f, 4.9f), FVector2D(3.4f, 0.f) }, 22, 30.f);
	G.Torno(Mt.FitaMarrom, { FVector2D(3.8f, 0.05f), FVector2D(5.1f, 0.05f), FVector2D(5.1f, 4.85f), FVector2D(3.8f, 4.85f) }, 28, 30.f);
	// Ponta solta descolando.
	G.FitaLarga(Mt.FitaMarrom, { FVector(5.12f, 0.f, 2.45f), FVector(5.4f, -1.2f, 2.45f), FVector(5.9f, -2.1f, 2.45f) },
		{ FVector(0.f, 0.f, 1.f), FVector(0.f, 0.f, 1.f), FVector(0.f, 0.f, 1.f) }, { 4.8f, 4.8f, 4.8f }, 0.05f);
	G.Xf = FTransform::Identity;
}

void ManPistolaCola(FBuqueGeo& G, const FManMats& Mt, const FTransform& T)
{
	// Deitada de lado: cano em X a 1,8 cm do tampo, cabo saindo para -Y, gatilho na frente do cabo.
	const float ZC = 1.8f;
	MANG_Por(G, MANG_EixoX(), FVector(0.f, 0.f, ZC), T);
	G.Torno(Mt.PistolaCorpo, { FVector2D(0.f, -6.f), FVector2D(1.4f, -6.f), FVector2D(1.8f, -5.4f), FVector2D(1.9f, -1.f), FVector2D(1.7f, 3.5f),
		FVector2D(1.2f, 4.6f), FVector2D(0.f, 4.6f) }, 20, 35.f);
	G.Torno(Mt.Latao, { FVector2D(0.f, 4.6f), FVector2D(0.9f, 4.6f), FVector2D(0.45f, 6.6f), FVector2D(0.18f, 7.2f), FVector2D(0.f, 7.2f) }, 14, 35.f);
	G.Torno(Mt.BastaoCola, { FVector2D(0.f, -9.f), FVector2D(0.5f, -9.f), FVector2D(0.56f, -8.8f), FVector2D(0.56f, -5.8f), FVector2D(0.f, -5.8f) }, 12, 35.f);
	G.Xf = T;
	G.Placa(Mt.PistolaCorpo, { FVector2D(-4.4f, -0.6f), FVector2D(-4.2f, -3.2f), FVector2D(-4.7f, -6.6f), FVector2D(-4.2f, -7.9f), FVector2D(-2.4f, -8.3f),
		FVector2D(-1.1f, -7.3f), FVector2D(-0.7f, -3.2f), FVector2D(-0.9f, -0.6f) }, ZC - 1.3f, ZC + 1.3f);
	G.Placa(Mt.Preto, { FVector2D(-0.5f, -1.6f), FVector2D(-0.3f, -3.9f), FVector2D(0.5f, -3.6f), FVector2D(0.6f, -1.6f) }, ZC - 0.6f, ZC + 0.6f);
	// Fio saindo do pe do cabo.
	G.Tubo(Mt.Preto, { FVector(-2.4f, -8.4f, ZC), FVector(-2.f, -11.f, 0.9f), FVector(0.f, -13.5f, 0.4f), FVector(4.f, -14.6f, 0.35f), FVector(9.f, -13.6f, 0.35f) },
		0.3f, 0.3f, 6);
	G.Xf = FTransform::Identity;
}

void ManBastoesCola(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N)
{
	for (int32 k = 0; k < N; k++)
	{
		MANG_Por(G, MANG_EixoX(), FVector((k % 2) * 0.6f, (k - (N - 1) * 0.5f) * 1.16f, 0.56f), T);
		G.Torno(Mt.BastaoCola, { FVector2D(0.f, -5.f), FVector2D(0.5f, -5.f), FVector2D(0.56f, -4.8f), FVector2D(0.56f, 4.8f), FVector2D(0.5f, 5.f),
			FVector2D(0.f, 5.f) }, 12, 35.f);
	}
	G.Xf = FTransform::Identity;
}

namespace
{
	/** Uma luva deitada (dorso para cima). Lado = +1 polegar para +Y, -1 para -Y. */
	void MANG_Luva(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, float Lado)
	{
		G.Xf = T;
		G.Elipsoide(Mt.LuvaTecido, FVector(0.f, 0.f, 1.f), FQuat::Identity, FVector(5.f, 4.2f, 1.f), 14, 8);
		G.Elipsoide(Mt.LuvaPunho, FVector(-6.f, 0.f, 1.f), FQuat::Identity, FVector(2.6f, 4.5f, 1.05f), 14, 8);
		// Quatro dedos: tecido na base, ponta emborrachada.
		const float Ys[] = { -2.9f, -1.f, 1.f, 2.9f };
		const float Comps[] = { 5.6f, 7.2f, 7.6f, 6.2f };
		const float Angs[] = { -9.f, -3.f, 3.f, 9.f };
		for (int32 d = 0; d < 4; d++)
		{
			const int32 i = Lado > 0.f ? d : 3 - d;
			const FVector Dir = FRotator(0.f, Angs[i] * Lado, 0.f).Vector();
			const FVector Base(4.f, Ys[i] * Lado, 0.85f);
			const FVector Meio = Base + Dir * (Comps[i] * 0.6f);
			const FVector Ponta = Base + Dir * Comps[i];
			G.Tubo(Mt.LuvaTecido, { Base, Meio }, 0.86f, 0.8f, 10);
			G.Tubo(Mt.LuvaPalma, { Meio, Ponta }, 0.81f, 0.74f, 10);
			G.Elipsoide(Mt.LuvaPalma, Ponta, FQuat::Identity, FVector(0.74f, 0.74f, 0.74f), 8, 5);
		}
		// Polegar saindo do lado.
		const FVector BaseP(1.2f, 3.6f * Lado, 0.85f);
		const FVector DirP = FVector(0.55f, 0.83f * Lado, 0.f).GetSafeNormal();
		const FVector PontaP = BaseP + DirP * 5.2f;
		G.Tubo(Mt.LuvaTecido, { BaseP, BaseP + DirP * 3.f }, 0.95f, 0.85f, 10);
		G.Tubo(Mt.LuvaPalma, { BaseP + DirP * 3.f, PontaP }, 0.86f, 0.78f, 10);
		G.Elipsoide(Mt.LuvaPalma, PontaP, FQuat::Identity, FVector(0.78f, 0.78f, 0.78f), 8, 5);
		G.Xf = FTransform::Identity;
	}
}

void ManLuvas(FBuqueGeo& G, const FManMats& Mt, const FTransform& T)
{
	MANG_Luva(G, Mt, FTransform(FRotator(0.f, 6.f, 0.f), FVector(0.f, -2.8f, 0.f)) * T, 1.f);
	MANG_Luva(G, Mt, FTransform(FRotator(0.f, -10.f, 0.f), FVector(1.5f, 3.2f, 1.9f)) * T, -1.f);
}

// ======================= material de florista =======================

void ManEspuma(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 Semente)
{
	TArray<FVector2D> C;
	G.Xf = T;
	const float L = 23.f, W = 11.f, H = 7.5f;
	MANG_RetRedondo(C, L, W, 0.6f, FVector2D(0.f, 0.f));
	G.Placa(Mt.Espuma, C, 0.f, H);
	// Linhas de corte pre-marcadas e furos de hastes ja usadas.
	for (int32 k = 1; k < 4; k++)
		G.Caixa(Mt.EspumaFuro, FVector(-L * 0.5f + k * L / 4.f, 0.f, H + 0.005f), FVector(0.04f, W * 0.5f - 0.4f, 0.006f));
	G.Caixa(Mt.EspumaFuro, FVector(0.f, 0.f, H + 0.005f), FVector(L * 0.5f - 0.4f, 0.04f, 0.006f));
	FRandomStream R(Semente);
	for (int32 k = 0; k < 7; k++)
	{
		MANG_Disco(C, FVector2D(R.FRandRange(-9.f, 9.f), R.FRandRange(-4.f, 4.f)), R.FRandRange(0.18f, 0.35f), 8);
		G.Placa(Mt.EspumaFuro, C, H, H + 0.012f);
	}
	G.Xf = FTransform::Identity;
}

void ManVasinhos(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N, float Raio)
{
	// Vaso de barro com borda; encaixados de 3,2 cm em 3,2 cm (o de baixo segura o de cima pela parede).
	const float Hp = Raio * 1.8f, Rb = Raio * 0.72f, Borda = Raio * 0.28f, Parede = 0.45f;
	const TArray<FVector2D> Perfil = { FVector2D(0.f, 0.f), FVector2D(Rb, 0.f), FVector2D(Raio - 0.15f, Hp - Borda), FVector2D(Raio + 0.25f, Hp - Borda),
		FVector2D(Raio + 0.3f, Hp), FVector2D(Raio - 0.2f, Hp), FVector2D(Raio - 0.2f - Parede * 0.8f, Hp - Borda), FVector2D(Rb - Parede, 0.6f),
		FVector2D(0.f, 0.6f) };
	const float Passo = Raio * 0.64f;
	for (int32 k = 0; k < N; k++)
	{
		G.Xf = FTransform(FRotator(0.f, k * 37.f, 0.f), FVector(0.f, 0.f, k * Passo)) * T;
		G.Torno(k % 2 ? Mt.TerracotaClara : Mt.Terracota, Perfil, 24, 35.f);
	}
	G.Xf = FTransform::Identity;
}

void ManElasticos(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N, int32 Semente)
{
	FRandomStream R(Semente);
	G.Xf = T;
	TArray<FVector> Laco;
	for (int32 k = 0; k < N; k++)
	{
		const FVector C(R.FRandRange(-2.5f, 2.5f), R.FRandRange(-1.5f, 1.5f), 0.1f + 0.1f * k);
		const float RA = R.FRandRange(1.6f, 2.4f), RB = RA * R.FRandRange(0.55f, 0.95f), Giro = R.FRandRange(0.f, UE_PI);
		const float Onda = R.FRandRange(0.05f, 0.2f);
		Laco.Reset();
		for (int32 i = 0; i <= 24; i++)
		{
			const float A = MANG_DOIS_PI * i / 24;
			const float Ex = RA * FMath::Cos(A) * (1.f + Onda * FMath::Sin(3.f * A)), Ey = RB * FMath::Sin(A);
			Laco.Add(C + FVector(Ex * FMath::Cos(Giro) - Ey * FMath::Sin(Giro), Ex * FMath::Sin(Giro) + Ey * FMath::Cos(Giro), 0.04f * FMath::Sin(2.f * A)));
		}
		G.Tubo(Mt.Elastico, Laco, 0.085f, 0.085f, 4);
	}
	G.Xf = FTransform::Identity;
}

void ManArame(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, float Comp, int32 Semente)
{
	FRandomStream R(Semente);
	const float ZC = 0.55f;
	G.Xf = T;
	for (int32 k = 0; k < 22; k++)
	{
		const float A = R.FRandRange(0.f, MANG_DOIS_PI), D = 0.45f * FMath::Sqrt(R.FRand());
		const FVector Off(R.FRandRange(-0.6f, 0.6f), D * FMath::Cos(A), ZC + D * FMath::Sin(A) * 0.8f);
		G.Tubo(Mt.ArameVerde, { Off + FVector(-Comp * 0.5f, 0.f, 0.f), Off + FVector(Comp * 0.5f, 0.f, 0.f) }, 0.05f, 0.05f, 3);
	}
	MANG_Por(G, MANG_EixoX(), FVector(0.f, 0.f, ZC), T);
	G.Torno(Mt.Kraft, { FVector2D(0.55f, -1.5f), FVector2D(0.62f, -1.5f), FVector2D(0.62f, 1.5f), FVector2D(0.55f, 1.5f) }, 14, 30.f);
	G.Xf = FTransform::Identity;
}

void ManSaco(FBuqueGeo& G, UMaterialInterface* Corpo, UMaterialInterface* Rotulo, UMaterialInterface* Faixa, const FTransform& T, float L, float W, float H)
{
	G.Xf = T;
	// Almofada: secao arredondada (fundo mais chato), afinando nas pontas costuradas; leves rugas.
	auto Ponto = [L, W, H](float U, float V, float Fora) -> FVector
	{
		const float A = MANG_DOIS_PI * U;
		const float Ca = FMath::Cos(A), Sa = FMath::Sin(A);
		const float Esp = FMath::Pow(FMath::Max(0.f, FMath::Sin(UE_PI * V)), 0.35f);
		const float Larg = 1.f - 0.05f * (1.f - FMath::Sin(UE_PI * V));
		const float Y = 0.5f * W * Larg * FMath::Sign(Ca) * FMath::Pow(FMath::Abs(Ca), 0.45f);
		float Z = 0.5f * H * Esp * FMath::Sign(Sa) * FMath::Pow(FMath::Abs(Sa), 0.7f);
		if (Z < 0.f) Z *= 0.55f;
		Z += 0.5f * H * 0.55f * Esp + 0.05f;
		const float Ruga = 0.1f * FMath::Sin(V * 9.f + U * 7.f) * Esp;
		return FVector(-0.5f * L + L * V, Y, Z + Ruga + Fora);
	};
	G.Grade(Corpo, 32, 24, [&Ponto](float U, float V) { return Ponto(U, V, 0.f); }, true);
	// Rotulo claro em cima e faixa colorida.
	G.Grade(Rotulo, 8, 12, [&Ponto](float U, float V) { return Ponto(0.17f + 0.16f * U, 0.22f + 0.5f * V, 0.12f); });
	G.Grade(Faixa, 8, 2, [&Ponto](float U, float V) { return Ponto(0.17f + 0.16f * U, 0.76f + 0.07f * V, 0.12f); });
	// Costuras das pontas.
	for (float S : { -1.f, 1.f })
		G.Caixa(Corpo, FVector(S * (0.5f * L - 0.6f), 0.f, 0.05f * H + 0.35f), FVector(0.9f, 0.5f * W * 0.95f, 0.18f));
	G.Xf = FTransform::Identity;
}

void ManRolo(FBuqueGeo& G, UMaterialInterface* Papel, UMaterialInterface* Lateral, UMaterialInterface* Tubo, const FTransform& T, float Comp, float Raio,
	int32 Semente)
{
	const float H = Comp * 0.5f;
	const float RR = FMath::Max(Raio, MANG_TUBO_ROLO);
	MANG_Por(G, MANG_EixoX(), FVector(0.f, 0.f, RR), T);
	// Tubo de papelao (sobra 0,3 cm de cada lado) e, se ainda tem papel, o rolo com as laterais em camadas.
	G.Torno(Tubo, { FVector2D(1.9f, -H - 0.3f), FVector2D(MANG_TUBO_ROLO, -H - 0.3f), FVector2D(MANG_TUBO_ROLO, H + 0.3f), FVector2D(1.9f, H + 0.3f),
		FVector2D(1.9f, -H - 0.3f) }, 18, 30.f);
	if (Raio > MANG_TUBO_ROLO + 0.1f)
	{
		G.Torno(Papel, { FVector2D(MANG_TUBO_ROLO, -H), FVector2D(Raio, -H), FVector2D(Raio, H), FVector2D(MANG_TUBO_ROLO, H) }, 28, 30.f);
		for (int32 k = 1; k <= 3; k++)
		{
			const float Ra = FMath::Lerp(MANG_TUBO_ROLO, Raio, k / 4.f);
			for (float S : { -1.f, 1.f })
				G.Torno(Lateral, { FVector2D(Ra - 0.06f, S * (H + 0.01f)), FVector2D(Ra + 0.06f, S * (H + 0.01f)) }, 28, 30.f);
		}
		// Ponta da folha levantando um pouco em cima, na frente.
		FRandomStream R(Semente);
		const float A0 = FMath::DegreesToRadians(R.FRandRange(55.f, 80.f));
		const FVector2D P0(Raio * FMath::Cos(A0), Raio * FMath::Sin(A0));
		const FVector2D Tg(-FMath::Sin(A0), FMath::Cos(A0));
		G.Grade(Papel, 3, 4, [&](float U, float V)
		{
			const float S = U * 2.8f;
			const FVector2D P = P0 + Tg * S + FVector2D(P0.X, P0.Y).GetSafeNormal() * (0.35f * U * U);
			return FVector(P.X, P.Y, -H + Comp * V);
		});
	}
	G.Xf = FTransform::Identity;
}

void ManCarretel(FBuqueGeo& G, UMaterialInterface* Disco, UMaterialInterface* Fita, const FTransform& T, float RaioDisco, float Largura, float RaioFita,
	int32 Semente)
{
	const float RF = FMath::Clamp(RaioFita, MANG_FURO_CARRETEL + 0.12f, RaioDisco - 0.15f);
	ObjCarretel(G, Disco, Fita, FTransform(FVector(0.f, 0.f, Largura * 0.5f + MANG_DISCO_CARRETEL)) * T, RaioDisco, Largura, RF, 0.f, Semente);
}

// ======================= papelaria e presente =======================

void ManCartoes(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N, int32 Semente)
{
	FRandomStream R(Semente);
	G.Xf = T;
	float Z = 0.f;
	FRotator Topo = FRotator::ZeroRotator;
	for (int32 k = 0; k < N; k++)
	{
		Topo = FRotator(0.f, R.FRandRange(-6.f, 6.f), 0.f);
		G.Caixa(k % 3 == 1 ? Mt.Rosa : Mt.Creme, FVector(R.FRandRange(-0.3f, 0.3f), R.FRandRange(-0.3f, 0.3f), Z + 0.03f), FVector(4.5f, 3.f, 0.03f),
			Topo.Quaternion());
		Z += 0.065f;
	}
	// Florzinha impressa no cartao de cima: cinco petalas, miolo e duas folhas.
	const FVector C = Topo.RotateVector(FVector(2.4f, 1.4f, 0.f)) + FVector(0.f, 0.f, Z + 0.004f);
	for (int32 p = 0; p < 5; p++)
	{
		const FVector D = FRotator(0.f, p * 72.f, 0.f).Vector();
		G.Petala(Mt.FitaPresente, C, D, FVector::CrossProduct(FVector::UpVector, D), 0.55f, 0.42f, 0.8f, 0.f, 0.f, 3);
	}
	G.Elipsoide(Mt.CaboAmarelo, C, FQuat::Identity, FVector(0.14f, 0.14f, 0.01f), 8, 3);
	for (float S : { -1.f, 1.f })
	{
		const FVector D = FRotator(0.f, 200.f + S * 30.f, 0.f).Vector();
		G.Petala(Mt.CaboVerde, C + D * 0.4f, D, FVector::CrossProduct(FVector::UpVector, D), 0.6f, 0.3f, 0.2f, 0.f, 0.f, 3);
	}
	G.Xf = FTransform::Identity;
}

void ManEnvelopes(FBuqueGeo& G, UMaterialInterface* Mat, UMaterialInterface* Aba, const FTransform& T, int32 N, int32 Semente)
{
	FRandomStream R(Semente);
	for (int32 k = 0; k < N; k++)
	{
		const float Z = 0.14f * k;
		G.Xf = FTransform(FRotator(0.f, R.FRandRange(-8.f, 8.f), 0.f), FVector(R.FRandRange(-0.6f, 0.6f), R.FRandRange(-0.4f, 0.4f), Z)) * T;
		G.Caixa(Mat, FVector(0.f, 0.f, 0.06f), FVector(8.1f, 5.7f, 0.06f));
		G.Placa(Aba, { FVector2D(-8.f, 5.65f), FVector2D(0.f, 1.3f), FVector2D(8.f, 5.65f) }, 0.12f, 0.135f);
	}
	G.Xf = FTransform::Identity;
}

void ManEtiquetas(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N, int32 Semente)
{
	FRandomStream R(Semente);
	for (int32 k = 0; k < N; k++)
	{
		G.Xf = FTransform(FRotator(0.f, R.FRandRange(-40.f, 40.f), 0.f), FVector(R.FRandRange(-2.f, 2.f), R.FRandRange(-1.5f, 1.5f), 0.05f * k)) * T;
		G.Placa(Mt.Kraft, { FVector2D(-2.05f, -1.4f), FVector2D(2.75f, -1.4f), FVector2D(2.75f, 1.4f), FVector2D(-2.05f, 1.4f), FVector2D(-2.75f, 0.7f),
			FVector2D(-2.75f, -0.7f) }, 0.f, 0.04f);
		G.Xf = FTransform(FVector(-1.95f, 0.f, 0.f)) * G.Xf;
		G.Torno(Mt.Latao, { FVector2D(0.24f, 0.04f), FVector2D(0.42f, 0.04f), FVector2D(0.42f, 0.08f), FVector2D(0.24f, 0.08f), FVector2D(0.24f, 0.04f) }, 10, 30.f);
		if (k == N - 1)
		{
			TArray<FVector> Fio;
			for (int32 i = 0; i <= 12; i++)
			{
				const float U = i / 12.f;
				Fio.Add(FVector(-3.f * FMath::Sin(UE_PI * U) - 1.2f * U, 1.6f * FMath::Sin(2.f * UE_PI * U) + 2.f * U, 0.12f));
			}
			G.Tubo(Mt.Juta, Fio, 0.07f, 0.07f, 4);
		}
	}
	G.Xf = FTransform::Identity;
}

void ManNotasFiscais(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 Semente)
{
	FRandomStream R(Semente);
	G.Xf = T;
	for (int32 k = 0; k < 8; k++)
		G.Caixa(Mt.PapelBranco, FVector(R.FRandRange(-0.15f, 0.15f), R.FRandRange(-0.15f, 0.15f), 0.015f + 0.03f * k), FVector(7.5f, 5.5f, 0.012f),
			FRotator(0.f, R.FRandRange(-2.f, 2.f), 0.f).Quaternion());
	// Linhas impressas e o grampo no canto.
	for (int32 k = 0; k < 9; k++)
		G.Caixa(Mt.PapelPauta, FVector(5.5f - k * 1.25f, 0.4f, 0.255f), FVector(0.02f, 4.4f, 0.003f));
	G.Caixa(Mt.PapelMargem, FVector(6.6f, 0.f, 0.256f), FVector(0.25f, 4.8f, 0.003f));
	G.Caixa(Mt.Inox, FVector(6.2f, -4.6f, 0.27f), FVector(0.5f, 0.06f, 0.02f), FRotator(0.f, 45.f, 0.f).Quaternion());
	G.Xf = FTransform::Identity;
}

void ManCaixaPresente(FBuqueGeo& G, UMaterialInterface* Caixa, UMaterialInterface* Fita, const FTransform& T, float L, float P, float A)
{
	G.Xf = T;
	const float AltTampa = FMath::Min(2.6f, A * 0.3f);
	G.Caixa(Caixa, FVector(0.f, 0.f, (A - AltTampa * 0.6f) * 0.5f), FVector(L * 0.5f, P * 0.5f, (A - AltTampa * 0.6f) * 0.5f));
	G.Caixa(Caixa, FVector(0.f, 0.f, A - AltTampa * 0.5f), FVector(L * 0.5f + 0.3f, P * 0.5f + 0.3f, AltTampa * 0.5f));
	// Fita cruzada por cima e descendo pelos lados.
	const float FL = 1.f;
	G.Caixa(Fita, FVector(0.f, 0.f, A + 0.02f), FVector(L * 0.5f + 0.33f, FL, 0.03f));
	G.Caixa(Fita, FVector(0.f, 0.f, A + 0.025f), FVector(FL, P * 0.5f + 0.33f, 0.03f));
	for (float S : { -1.f, 1.f })
	{
		G.Caixa(Fita, FVector(S * (L * 0.5f + 0.32f), 0.f, A * 0.5f), FVector(0.03f, FL, A * 0.5f));
		G.Caixa(Fita, FVector(0.f, S * (P * 0.5f + 0.32f), A * 0.5f), FVector(FL, 0.03f, A * 0.5f));
	}
	// Laco: duas alcas, duas pontas e o no.
	const FVector No(0.f, 0.f, A + 0.4f);
	const float Tam = FMath::Clamp(FMath::Min(L, P) * 0.22f, 2.f, 5.f);
	for (float S : { -1.f, 1.f })
	{
		const FVector Dir = FVector(S * FMath::Cos(0.35f), FMath::Sin(0.35f), 0.f);
		const FVector Lado(-Dir.Y, Dir.X, 0.f);
		TArray<FVector> Pts, Lados;
		TArray<float> Largs;
		for (int32 i = 0; i <= 16; i++)
		{
			const float Ang = MANG_DOIS_PI * i / 16;
			Pts.Add(No + Dir * (Tam * 0.5f * (1.f - FMath::Cos(Ang))) + FVector(0.f, 0.f, Tam * 0.42f * FMath::Sin(Ang) + 0.3f * (1.f - FMath::Cos(Ang))));
			Lados.Add(Lado);
			Largs.Add(FL * 1.8f);
		}
		G.FitaLarga(Fita, Pts, Lados, Largs, 0.12f);
		const FVector DirP = FVector(S * 0.5f, -0.86f, 0.f);
		G.FitaLarga(Fita, { No, No + DirP * (Tam * 0.6f) + FVector(0.f, 0.f, -0.25f), No + DirP * (Tam * 1.1f) + FVector(0.f, 0.f, -0.35f) },
			{ FVector(-DirP.Y, DirP.X, 0.f), FVector(-DirP.Y, DirP.X, 0.f), FVector(-DirP.Y, DirP.X, 0.f) }, { FL * 1.8f, FL * 1.8f, FL * 1.8f }, 0.05f, 0.6f);
	}
	G.Elipsoide(Fita, No, FQuat::Identity, FVector(0.7f, 0.6f, 0.5f), 10, 6);
	G.Xf = FTransform::Identity;
}

void ManSacolas(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N, int32 Semente)
{
	FRandomStream R(Semente);
	for (int32 k = 0; k < N; k++)
	{
		const float Z = 0.42f * k;
		G.Xf = FTransform(FRotator(0.f, R.FRandRange(-5.f, 5.f), 0.f), FVector(R.FRandRange(-0.6f, 0.6f), R.FRandRange(-0.6f, 0.6f), Z)) * T;
		G.Caixa(Mt.Kraft, FVector(0.f, 0.f, 0.2f), FVector(16.f, 12.5f, 0.2f));
		// Dobras do fole (laterais) e do fundo.
		for (float S : { -1.f, 1.f }) G.Caixa(Mt.KraftEscuro, FVector(-0.5f, S * 9.6f, 0.405f), FVector(15.f, 0.05f, 0.004f));
		G.Caixa(Mt.KraftEscuro, FVector(-11.f, 0.f, 0.405f), FVector(0.05f, 12.f, 0.004f));
		// Alca de papel torcido deitada para fora da boca.
		TArray<FVector> Alca;
		for (int32 i = 0; i <= 12; i++)
		{
			const float A = UE_PI * i / 12;
			Alca.Add(FVector(15.4f + 4.6f * FMath::Sin(A), -4.f * FMath::Cos(A), 0.45f));
		}
		G.Tubo(Mt.KraftEscuro, Alca, 0.3f, 0.3f, 6);
	}
	G.Xf = FTransform::Identity;
}

void ManFeltro(FBuqueGeo& G, UMaterialInterface* Mat, const FTransform& T, float L, float W)
{
	TArray<FVector2D> C;
	G.Xf = T;
	MANG_RetRedondo(C, L, W, 1.6f, FVector2D(0.f, 0.f));
	G.Placa(Mat, C, 0.f, 0.25f);
	G.Xf = FTransform::Identity;
}
