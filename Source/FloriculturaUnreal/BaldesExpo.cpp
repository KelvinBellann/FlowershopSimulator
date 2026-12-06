// Baldes e macos de exposicao de flores de corte (balde de florista, agua, leque de hastes reais e etiqueta de
// preco). Ver BaldesExpo.h.
#include "BaldesExpo.h"
#include "BuqueGeo.h"
#include "MundoFlor.h"
#include "Engine/StaticMesh.h"

namespace
{
	constexpr float BE_DOIS_PI = 2.f * UE_PI;
	constexpr float BE_AUREO = 2.39996323f;          // angulo de ouro (rad): espalha as hastes sem repetir
	constexpr int32 BE_LADOS = 32;                   // lados do torno (balde e agua)
	constexpr float BE_FUNDO = 1.2f;                 // altura do fundo de dentro (cm)
	constexpr float BE_PAREDE = 0.25f;               // espessura da parede (cm)
	constexpr float BE_ESCALA_MIN = 0.78f;           // haste nunca encolhe mais que isso (cabeca pequena fica feia)
	constexpr float BE_PE_RAIO = 0.6f;               // fracao do raio do fundo onde ficam os pes das hastes de fora
	constexpr float BE_BOCA_LIVRE = 0.9f;            // fracao do raio da boca onde a haste encosta na borda
	constexpr float BE_ALCA_DEITADA = 108.f;         // graus que a alca de arame deita para tras
	constexpr float BE_ETIQ_FOLGA = 0.9f;            // cm entre a parede e a etiqueta (o pregador segura)
	constexpr float BE_ETIQ_DESCE = 2.6f;            // cm da borda ate o alto da etiqueta

	/** Perfil (raio, z) da parede conica com um deslocamento para fora (frisos). */
	FVector2D BE_P(const BaldesExpo::FForma& F, float Z, float Fora = 0.f)
	{
		return FVector2D(BaldesExpo::RaioEm(F, Z) + Fora, Z);
	}

	/** Friso em relevo na parede (4 pontos) na fracao Frac da altura. */
	void BE_Friso(TArray<FVector2D>& P, const BaldesExpo::FForma& F, float Frac, float Meia, float Relevo)
	{
		const float Z = F.Altura * Frac;
		P.Add(BE_P(F, Z - Meia - 0.4f));
		P.Add(BE_P(F, Z - Meia * 0.4f, Relevo));
		P.Add(BE_P(F, Z + Meia * 0.4f, Relevo));
		P.Add(BE_P(F, Z + Meia + 0.4f));
	}

	/** Parede de dentro (da borda ate o fundo) e o fundo de dentro, no material do corpo. */
	void BE_Dentro(FBuqueGeo& G, UMaterialInterface* Mat, const BaldesExpo::FForma& F, const FVector2D& Inicio)
	{
		G.Torno(Mat, { Inicio, BE_P(F, F.Altura - 1.5f, -BE_PAREDE), BE_P(F, BE_FUNDO, -BE_PAREDE), FVector2D(0.f, BE_FUNDO) }, BE_LADOS, 35.f);
	}

	/** Orelhas rebitadas dos lados (Y) e alca de arame deitada para tras (-X), com pega opcional no meio. */
	void BE_Alca(FBuqueGeo& G, const BaldesExpo::FForma& F, UMaterialInterface* Orelha, UMaterialInterface* Arame, UMaterialInterface* Pega)
	{
		const float ZO = F.Altura - 3.f, RO = BaldesExpo::RaioEm(F, ZO);
		for (float S : { -1.f, 1.f })
		{
			G.Caixa(Orelha, FVector(0.f, S * (RO + 0.15f), ZO), FVector(1.3f, 0.2f, 1.5f));
			G.Elipsoide(Arame, FVector(0.f, S * (RO + 0.45f), ZO + 0.3f), FQuat::Identity, FVector(0.35f, 0.25f, 0.35f), 6, 4);
		}
		if (!F.bAlca) return;
		const float Deita = FMath::DegreesToRadians(BE_ALCA_DEITADA);
		const FVector Dd(-FMath::Sin(Deita), 0.f, FMath::Cos(Deita));
		const float Fundo = F.RaioTopo * 1.12f;
		TArray<FVector> Arco;
		for (int32 i = 0; i <= 20; i++)
		{
			const float A = UE_PI * i / 20.f;
			Arco.Add(FVector(0.f, -(RO + 0.55f) * FMath::Cos(A), ZO + 0.3f) + Dd * (Fundo * FMath::Sin(A)));
		}
		G.Tubo(Arame, Arco, 0.2f, 0.2f, 6);
		if (Pega)
		{
			// Pega de madeira no meio do arame (esmaltado).
			const FVector Meio = FVector(0.f, 0.f, ZO + 0.3f) + Dd * Fundo;
			G.Tubo(Pega, { Meio + FVector(0.f, -3.2f, 0.f), Meio + FVector(0.f, 3.2f, 0.f) }, 0.75f, 0.75f, 10);
		}
	}

	/** Nervuras verticais moldadas no plastico (da base ate o anel de empilhar). */
	void BE_Nervuras(FBuqueGeo& G, UMaterialInterface* Mat, const BaldesExpo::FForma& F, int32 N)
	{
		const float Z0 = 3.f, Z1 = F.Altura - 7.f;
		const FVector2D A = BE_P(F, Z0), B = BE_P(F, Z1);
		const float Comp = static_cast<float>((B - A).Size());
		for (int32 i = 0; i < N; i++)
		{
			const float Ang = BE_DOIS_PI * (i + 0.5f) / N;
			const FVector Radial(FMath::Cos(Ang), FMath::Sin(Ang), 0.f);
			const FVector Tang(-Radial.Y, Radial.X, 0.f);
			const FVector PA = Radial * A.X + FVector(0.f, 0.f, A.Y), PB = Radial * B.X + FVector(0.f, 0.f, B.Y);
			const FVector Sobe = (PB - PA).GetSafeNormal();
			G.Caixa(Mat, (PA + PB) * 0.5f + FVector::CrossProduct(Sobe, Tang).GetSafeNormal() * -0.05f, FVector(Comp * 0.5f, 0.45f, 0.3f), GeoGiro(Sobe, Tang));
		}
	}
}

BaldesExpo::FForma BaldesExpo::FormaPadrao(EBaldeExpo Estilo, float Escala)
{
	FForma F;
	F.Estilo = Estilo;
	switch (Estilo)
	{
	case EBaldeExpo::Plastico:   // balde de florista de plastico: mais alto e mais aberto, aba grossa
		F.RaioBaixo = 9.5f; F.RaioTopo = 13.5f; F.Altura = 36.f; F.NivelAgua = 0.78f; F.bAlca = false;
		break;
	case EBaldeExpo::Esmaltado:  // esmaltado: um pouco mais baixo, alca com pega de madeira
		F.RaioBaixo = 10.5f; F.RaioTopo = 13.5f; F.Altura = 31.f; F.NivelAgua = 0.8f; F.bAlca = true;
		break;
	default:                     // zinco galvanizado com frisos e alca de arame
		F.RaioBaixo = 10.5f; F.RaioTopo = 14.f; F.Altura = 34.f; F.NivelAgua = 0.8f; F.bAlca = true;
		break;
	}
	F.RaioBaixo *= Escala;
	F.RaioTopo *= Escala;
	F.Altura *= Escala;
	return F;
}

float BaldesExpo::RaioEm(const FForma& F, float Z)
{
	return FMath::Lerp(F.RaioBaixo, F.RaioTopo, FMath::Clamp(Z / FMath::Max(F.Altura, 1.f), 0.f, 1.f));
}

BaldesExpo::FMats BaldesExpo::Materiais(AMundoFlor* M, EBaldeExpo Estilo, int32 Tom, UMaterialInterface* Agua)
{
	FMats R;
	R.Agua = Agua;
	if (!M) return R;
	const int32 T = FMath::Abs(Tom) % 3;
	switch (Estilo)
	{
	case EBaldeExpo::Plastico:
	{
		const TCHAR* Corpos[] = { TEXT("#1d2023"), TEXT("#2d6047"), TEXT("#eceeea") };
		const TCHAR* Bordas[] = { TEXT("#131517"), TEXT("#224b37"), TEXT("#d3d7d2") };
		R.Corpo = M->Cor(Corpos[T], 0.5f);
		R.Borda = M->Cor(Bordas[T], 0.45f);
		R.Detalhe = R.Borda;
		R.Desgaste = R.Borda;
		break;
	}
	case EBaldeExpo::Esmaltado:
	{
		const TCHAR* Corpos[] = { TEXT("#f3eee2"), TEXT("#fbfaf6"), TEXT("#a9c7b0") };
		const TCHAR* Bordas[] = { TEXT("#2f5d4a"), TEXT("#24546a"), TEXT("#f3eee2") };
		R.Corpo = M->Cor(Corpos[T], 0.22f);
		R.Borda = M->Cor(Bordas[T], 0.25f);
		R.Detalhe = M->Cor(TEXT("#3b3f42"), 0.35f, 0.7f);
		R.Desgaste = M->Cor(TEXT("#8a5a35"), 0.6f);   // pega de madeira da alca
		break;
	}
	default:
	{
		const TCHAR* Corpos[] = { TEXT("#aeb6b9"), TEXT("#a2acb0"), TEXT("#b8bfc1") };
		R.Corpo = M->Cor(Corpos[T], 0.4f, 0.8f);
		R.Borda = M->Cor(TEXT("#98a2a6"), 0.34f, 0.85f);
		R.Detalhe = M->Cor(TEXT("#7f888c"), 0.32f, 0.9f);
		R.Desgaste = M->Cor(TEXT("#7c8682"), 0.62f, 0.5f);   // aro de baixo, gasto de arrastar no chao
		break;
	}
	}
	return R;
}

void BaldesExpo::Balde(FBuqueGeo& G, const FMats& Mats, const FTransform& T, const FForma& F)
{
	if (!Mats.Corpo) return;
	G.Xf = T;
	const float H = F.Altura, Rb = F.RaioBaixo, Rt = F.RaioTopo;
	UMaterialInterface* Borda = Mats.Borda ? Mats.Borda : Mats.Corpo;
	UMaterialInterface* Detalhe = Mats.Detalhe ? Mats.Detalhe : Borda;
	UMaterialInterface* Desgaste = Mats.Desgaste ? Mats.Desgaste : Borda;
	switch (F.Estilo)
	{
	case EBaldeExpo::Plastico:
	{
		// Pe rebaixado, parede lisa ate o anel de empilhar, faixa de cima mais grossa e aba larga com saia.
		G.Torno(Mats.Corpo, { FVector2D(0.f, 0.f), FVector2D(Rb - 0.6f, 0.f), FVector2D(Rb - 0.1f, 0.5f), BE_P(F, 2.2f), BE_P(F, H - 6.6f),
			BE_P(F, H - 6.f, 0.55f), BE_P(F, H - 2.6f, 0.55f) }, BE_LADOS, 40.f);
		const FVector2D Dentro0(Rt - 0.45f, H - 0.5f);
		G.Torno(Borda, { BE_P(F, H - 2.6f, 0.55f), FVector2D(Rt + 1.15f, H - 2.4f), FVector2D(Rt + 1.25f, H - 0.3f), FVector2D(Rt + 0.95f, H),
			FVector2D(Rt - 0.3f, H), Dentro0 }, BE_LADOS, 40.f);
		BE_Dentro(G, Mats.Corpo, F, Dentro0);
		BE_Nervuras(G, Mats.Corpo, F, 8);
		// Pegas moldadas embaixo da aba, dos lados.
		for (float S : { -1.f, 1.f })
		{
			G.Caixa(Borda, FVector(0.f, S * (Rt + 0.9f), H - 3.6f), FVector(3.4f, 0.7f, 1.1f));
			G.Caixa(Borda, FVector(0.f, S * (Rt + 1.45f), H - 2.6f), FVector(3.4f, 0.25f, 1.6f));
		}
		break;
	}
	case EBaldeExpo::Esmaltado:
	{
		// Aro do fundo e borda enrolada na cor do esmalte, corpo liso com um friso, alca com pega de madeira.
		G.Torno(Borda, { FVector2D(0.f, 0.f), FVector2D(Rb - 0.3f, 0.f), FVector2D(Rb + 0.25f, 0.35f), FVector2D(Rb + 0.25f, 1.5f), BE_P(F, 1.9f) }, BE_LADOS, 40.f);
		TArray<FVector2D> P = { BE_P(F, 1.9f) };
		BE_Friso(P, F, 0.3f, 0.5f, 0.3f);
		P.Add(BE_P(F, H - 1.3f));
		G.Torno(Mats.Corpo, P, BE_LADOS, 35.f);
		const FVector2D Dentro0(Rt - 0.3f, H - 0.3f);
		G.Torno(Borda, { BE_P(F, H - 1.3f), FVector2D(Rt + 0.4f, H - 0.95f), FVector2D(Rt + 0.7f, H - 0.4f), FVector2D(Rt + 0.62f, H + 0.15f),
			FVector2D(Rt + 0.25f, H + 0.4f), FVector2D(Rt - 0.15f, H + 0.15f), Dentro0 }, BE_LADOS, 50.f);
		BE_Dentro(G, Mats.Corpo, F, Dentro0);
		BE_Alca(G, F, Mats.Corpo, Detalhe, Desgaste);
		break;
	}
	default:
	{
		// Zinco: aro de baixo gasto, tres frisos, borda enrolada, orelhas rebitadas e alca de arame.
		G.Torno(Desgaste, { FVector2D(0.f, 0.f), FVector2D(Rb - 0.3f, 0.f), FVector2D(Rb + 0.3f, 0.35f), FVector2D(Rb + 0.3f, 1.8f), BE_P(F, 2.2f) }, BE_LADOS, 40.f);
		TArray<FVector2D> P = { BE_P(F, 2.2f) };
		for (float Frac : { 0.24f, 0.5f, 0.76f }) BE_Friso(P, F, Frac, 0.55f, 0.38f);
		P.Add(BE_P(F, H - 1.3f));
		G.Torno(Mats.Corpo, P, BE_LADOS, 35.f);
		const FVector2D Dentro0(Rt - 0.3f, H - 0.3f);
		G.Torno(Borda, { BE_P(F, H - 1.3f), FVector2D(Rt + 0.35f, H - 0.9f), FVector2D(Rt + 0.62f, H - 0.4f), FVector2D(Rt + 0.55f, H + 0.1f),
			FVector2D(Rt + 0.22f, H + 0.35f), FVector2D(Rt - 0.12f, H + 0.12f), Dentro0 }, BE_LADOS, 50.f);
		BE_Dentro(G, Mats.Corpo, F, Dentro0);
		BE_Alca(G, F, Detalhe, Detalhe, nullptr);
		break;
	}
	}
	// Agua: disco translucido alguns cm abaixo da borda (os talos entram nela; nunca um disco escuro chapado).
	if (Mats.Agua && F.NivelAgua > 0.05f)
	{
		const float ZA = H * F.NivelAgua;
		G.Torno(Mats.Agua, { BE_P(F, ZA, -BE_PAREDE - 0.05f), FVector2D(0.f, ZA) }, BE_LADOS);
	}
	G.Xf = FTransform::Identity;
}

BaldesExpo::FMacoTipo BaldesExpo::TipoPorForma(const FString& Forma)
{
	struct FBETipo { const TCHAR* Forma; int32 Hastes; float Abertura; float Botoes; };
	static const FBETipo Tipos[] = {
		{ TEXT("rosa"), 20, 28.f, 0.2f },
		{ TEXT("gerbera"), 14, 30.f, 0.05f },
		{ TEXT("girassol"), 9, 27.f, 0.1f },
		{ TEXT("lirio"), 7, 22.f, 0.35f },
		{ TEXT("gipsofila"), 7, 30.f, 0.f },
		{ TEXT("mosquitinho"), 7, 30.f, 0.f },
		{ TEXT("lavanda"), 30, 20.f, 0.f },
		{ TEXT("tulipa"), 15, 22.f, 0.25f },
		{ TEXT("lisianthus"), 12, 26.f, 0.2f },
		{ TEXT("alstroemeria"), 12, 26.f, 0.1f },
		{ TEXT("crisantemo"), 12, 28.f, 0.1f },
		{ TEXT("cravo"), 18, 24.f, 0.2f },
		{ TEXT("eucalipto"), 10, 30.f, 0.f },
		{ TEXT("aspargo"), 10, 32.f, 0.f },
		{ TEXT("ruscus"), 12, 30.f, 0.f },
		{ TEXT("solidago"), 10, 26.f, 0.f },
	};
	for (const FBETipo& T : Tipos)
		if (Forma.Equals(T.Forma, ESearchCase::IgnoreCase))
		{
			FMacoTipo R;
			R.Hastes = T.Hastes;
			R.Abertura = T.Abertura;
			R.Botoes = T.Botoes;
			return R;
		}
	return FMacoTipo();
}

bool BaldesExpo::Maco(const FString& Id, const FTransform& T, const FForma& F, const FMacoTipo& Tipo, int32 N, float AlturaMax, int32 Semente,
	TArray<HastesCorte::FHastePosta>& Saida, float FolgaTras)
{
	if (N <= 0) N = Tipo.Hastes;
	if (N <= 0 || !HastesCorte::Haste(Id, 0)) return false;
	FRandomStream R(Semente);
	const float Giro0 = R.FRandRange(0.f, BE_DOIS_PI);
	const float ZBorda = F.Altura - 0.5f;
	// Parede de dentro do balde: as folhas e o talo nao atravessam abaixo da borda (HastesCorte::EncaixarNoRecipiente).
	HastesCorte::FRecipienteHaste Boca;
	Boca.RaioFundo = F.RaioBaixo - BE_PAREDE;
	Boca.RaioBoca = F.RaioTopo - BE_PAREDE;
	Boca.Altura = F.Altura;
	for (int32 i = 0; i < N; i++)
	{
		UStaticMesh* Malha = HastesCorte::Haste(Id, HastesCorte::SortearVariante(R, Tipo.Botoes));
		if (!Malha) continue;
		// K: 0 no meio do maco, 1 na beira (raiz da fracao: espalha as cabecas por area, como num maco de verdade).
		const float K = N > 1 ? FMath::Sqrt((i + 0.5f) / N) : 0.f;
		const float A = Giro0 + i * BE_AUREO + R.FRandRange(-0.3f, 0.3f);
		const FVector Radial(FMath::Cos(A), FMath::Sin(A), 0.f);
		const FVector Tang(-Radial.Y, Radial.X, 0.f);
		// Pe no fundo, do lado oposto ao que a haste inclina (as hastes cruzam no meio do balde).
		const float PeR = -F.RaioBaixo * BE_PE_RAIO * K;
		const float ZPe = BE_FUNDO + R.FRandRange(0.2f, 2.f);
		const FVector Pe = Radial * PeR + Tang * R.FRandRange(-1.2f, 1.2f) + FVector(0.f, 0.f, ZPe);
		// Inclinacao: as do meio quase em pe, as de fora ate a Abertura; nunca mais que encostar na borda.
		float Inc = FMath::DegreesToRadians(FMath::Max(0.f, Tipo.Abertura * (0.1f + 0.9f * K) + R.FRandRange(-3.f, 3.f)));
		const float IncBorda = FMath::Atan((F.RaioTopo * BE_BOCA_LIVRE - PeR) / FMath::Max(ZBorda - ZPe, 1.f));
		Inc = FMath::Min(Inc, IncBorda);
		const float Comp = HastesCorte::Altura(Malha);
		// Parede atras: a cabeca nao passa da folga (a haste fica mais em pe, como encostada na parede).
		const float ParaTras = -static_cast<float>(Radial.X);
		if (FolgaTras > 0.f && ParaTras > 0.05f)
		{
			const float PeTras = -static_cast<float>(Pe.X);
			const float SinMax = (FolgaTras - PeTras) / (Comp * ParaTras);
			if (SinMax < FMath::Sin(Inc)) Inc = FMath::Asin(FMath::Clamp(SinMax, 0.f, 1.f));
		}
		const FVector Eixo = (FVector::UpVector * FMath::Cos(Inc) + Radial * FMath::Sin(Inc)).GetSafeNormal();
		// Tamanho: as do meio um pouco maiores (copa em cupula); encolhe pouco se nao cabe (prateleira, geladeira).
		float Escala = FMath::Lerp(1.06f, 0.95f, K) * R.FRandRange(0.97f, 1.03f);
		if (AlturaMax > 0.f)
		{
			const float Limite = AlturaMax * R.FRandRange(0.92f, 1.f);
			const float Topo = ZPe + Comp * Escala * FMath::Cos(Inc);
			if (Topo > Limite) Escala = FMath::Max(BE_ESCALA_MIN, (Limite - ZPe) / FMath::Max(Comp * FMath::Cos(Inc), 1.f));
		}
		const float Giro = R.FRandRange(0.f, BE_DOIS_PI);
		HastesCorte::FHastePosta P;
		P.Malha = Malha;
		// Gira no talo, endireita ou sobe o pe (escondido no balde) se alguma folha fosse passar pela parede.
		P.Xf = HastesCorte::EncaixarNoRecipiente(Malha, Pe, Eixo, Giro, Escala, Boca, AlturaMax) * T;
		Saida.Add(P);
	}
	return Saida.Num() > 0;
}

BaldesExpo::FMatsEtiqueta BaldesExpo::MateriaisEtiqueta(AMundoFlor* M, const FLinearColor& CorFlor)
{
	FMatsEtiqueta R;
	if (!M) return R;
	R.Lousa = M->Cor(TEXT("#24332c"), 0.93f);
	R.Moldura = M->Cor(TEXT("#b8885a"), 0.7f);
	R.Pregador = M->Cor(TEXT("#dcbd90"), 0.75f);
	R.Mola = M->Cor(TEXT("#9aa3a7"), 0.3f, 0.9f);
	// Flor branca/creme na faixa sumiria no icone creme: escurece um pouco as cores muito claras.
	const FLinearColor Faixa = CorFlor.GetLuminance() > 0.7f ? CorFlor * 0.78f : CorFlor;
	R.Faixa = M->CorL(FLinearColor(Faixa.R, Faixa.G, Faixa.B, 1.f), 0.6f);
	R.Icone = M->Cor(TEXT("#fff6e3"), 0.7f);
	return R;
}

BaldesExpo::FLugarEtiqueta BaldesExpo::Etiqueta(FBuqueGeo& G, const FMatsEtiqueta& Mats, const FTransform& T, const FForma& F, float Larg, float Alt)
{
	FLugarEtiqueta L;
	if (!Mats.Lousa) return L;
	G.Xf = T;
	const float H = F.Altura;
	// Plano da plaquinha: paralelo a parede da frente (+X), afastado pela folga do pregador.
	const float Inclina = FMath::Atan((F.RaioTopo - F.RaioBaixo) / FMath::Max(H, 1.f));
	const FVector Normal(FMath::Cos(Inclina), 0.f, -FMath::Sin(Inclina));
	const FVector Sobe(FMath::Sin(Inclina), 0.f, FMath::Cos(Inclina));
	const FVector Lado(0.f, 1.f, 0.f);
	const FQuat Giro = GeoGiro(Normal, Lado);   // X = normal, Y = largura, Z = sobe pela parede
	const float ZTopo = H - BE_ETIQ_DESCE;
	const float ZC = ZTopo - Alt * 0.5f * FMath::Cos(Inclina);
	const FVector C = FVector(RaioEm(F, ZC) + BE_ETIQ_FOLGA, 0.f, ZC);
	auto Ponto = [&](float Y, float Z, float X) { return C + Lado * Y + Sobe * Z + Normal * X; };
	// Lousa com moldura de madeira.
	G.Caixa(Mats.Lousa, C, FVector(0.18f, Larg * 0.5f, Alt * 0.5f), Giro);
	const float Mo = 0.45f;
	G.Caixa(Mats.Moldura, Ponto(0.f, Alt * 0.5f - Mo * 0.5f, 0.12f), FVector(0.32f, Larg * 0.5f, Mo * 0.5f), Giro);
	G.Caixa(Mats.Moldura, Ponto(0.f, -Alt * 0.5f + Mo * 0.5f, 0.12f), FVector(0.32f, Larg * 0.5f, Mo * 0.5f), Giro);
	for (float S : { -1.f, 1.f })
		G.Caixa(Mats.Moldura, Ponto(S * (Larg * 0.5f - Mo * 0.5f), 0.f, 0.12f), FVector(0.32f, Mo * 0.5f, Alt * 0.5f), Giro);
	// Faixa na cor da flor no alto, com uma florzinha creme no meio (icone: "isto e a flor deste balde").
	const float FaixaAlt = 1.5f;
	const float ZFaixa = Alt * 0.5f - Mo - FaixaAlt * 0.5f;
	G.Caixa(Mats.Faixa, Ponto(0.f, ZFaixa, 0.2f), FVector(0.05f, Larg * 0.5f - Mo, FaixaAlt * 0.5f), Giro);
	if (Mats.Icone)
	{
		const FVector Miolo = Ponto(0.f, ZFaixa, 0.27f);
		for (int32 p = 0; p < 5; p++)
		{
			const float A = BE_DOIS_PI * p / 5.f + UE_PI * 0.5f;
			const FVector Dir = Lado * FMath::Cos(A) + Sobe * FMath::Sin(A);
			G.Elipsoide(Mats.Icone, Miolo + Dir * 0.36f, Giro, FVector(0.06f, 0.26f, 0.26f), 6, 4);
		}
		G.Elipsoide(Mats.Moldura, Miolo + Normal * 0.04f, Giro, FVector(0.06f, 0.2f, 0.2f), 6, 4);
	}
	// Pregador de madeira montado na borda: perna de fora segura a plaquinha, perna de dentro, mola no alto.
	const float ZPreg0 = ZTopo - 1.4f, ZPreg1 = H + 1.6f;
	const float ZPM = (ZPreg0 + ZPreg1) * 0.5f, MeiaPreg = (ZPreg1 - ZPreg0) * 0.5f;
	const float XFora = RaioEm(F, ZPM) + BE_ETIQ_FOLGA - 0.05f;
	G.Caixa(Mats.Pregador, FVector(XFora + 0.1f, 0.f, ZPM), FVector(0.3f, 0.55f, MeiaPreg), GeoGiro(Normal, Lado));
	G.Caixa(Mats.Pregador, FVector(F.RaioTopo - 0.75f, 0.f, H - 0.6f), FVector(0.3f, 0.55f, 2.1f), GeoGiro(Normal, Lado));
	G.Tubo(Mats.Mola, { FVector(F.RaioTopo - 0.9f, 0.f, H + 0.9f), FVector(XFora + 0.3f, 0.f, H + 0.9f) }, 0.28f, 0.28f, 8);
	G.Xf = FTransform::Identity;
	// Texto: preco grande no meio da lousa, "por haste" embaixo (+X = para quem le, Z = sobe pela parede).
	const FQuat GiroTexto = T.GetRotation() * Giro;
	const float ZBaixo = -Alt * 0.5f + Mo;                       // borda de baixo da lousa
	const float ZPreco = ZFaixa - FaixaAlt * 0.5f - Alt * 0.25f;  // logo abaixo da faixa
	L.Preco = FTransform(GiroTexto, T.TransformPosition(Ponto(0.f, ZPreco, 0.26f)));
	L.PorHaste = FTransform(GiroTexto, T.TransformPosition(Ponto(0.f, ZBaixo + Alt * 0.12f, 0.26f)));
	L.AlturaPreco = Alt * 0.4f;
	L.AlturaPorHaste = Alt * 0.17f;
	return L;
}
