// Geometria procedural do buque (hastes, papel em camadas, laco) e dos objetos da bancada de florista.
// Medidas de flores de corte reais (cm): rosa 7-8, girassol 15-18, gerbera 10-12, lirio 14-16, lisianthus 6-7,
// tulipa 5 x 7, crisantemo pompom 6-7, cravo 6. Buque em espiral: as hastes cruzam no amarrio e abrem embaixo.
#include "BuqueGeo.h"
#include "BuqueCatalogo.h"
#include "MundoFlor.h"
#include "HastesCorte.h"
#include "HastesPontos.h"
#include "ProceduralMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr float BQG_ABAIXO = 22.f;            // cm de talo abaixo do amarrio
	constexpr float BQG_ABRE_ABAIXO = 0.25f;      // fracao da inclinacao que o talo mantem abaixo do amarrio
	constexpr float BQG_ESPIRAL = 25.f;           // graus que o talo gira abaixo do amarrio (espiral)
	constexpr float BQG_CURVA_TALO = 0.45f;       // fracao da inclinacao com que o talo sai do amarrio para cima
	constexpr int32 BQG_PASSOS_TALO = 6;          // segmentos da curva do talo acima do amarrio
	constexpr float BQG_CINTURA = 3.4f;           // raio do papel no amarrio (cm)
	constexpr float BQG_PAPEL_BAIXO = -18.f;      // onde o papel termina embaixo (cm)
	constexpr float BQG_PAPEL_RAIO_BAIXO = 6.5f;  // raio do papel embaixo (cm)
	constexpr float BQG_DOIS_PI = 2.f * UE_PI;
	const TCHAR* BQG_VERDE_TALO = TEXT("#5d8a3c");
	const TCHAR* BQG_VERDE_FOLHA = TEXT("#3f7a34");

	// ---------- papel do embrulho (BuquePapel) ----------
	constexpr float BQG_PAPEL_CAMADA = 0.045f;
	constexpr float BQG_ENV_FOLGA = 1.12f;        // papel 12% mais largo que a haste mais aberta naquela altura (cobre as dobras)
	constexpr float BQG_ENV_MARGEM = 1.2f;        // e mais 1,2 cm
	constexpr float BQG_ENV_Z0 = 4.f;             // abaixo disso (cm acima do amarrio) so ha talos juntos: o papel fica justo
	constexpr int32 BQG_PAPEL_NU = 28, BQG_PAPEL_NV = 16;   // resolucao de cada folha
	constexpr float BQG_DOBRAS_AMARRIO = 6.f;     // meias-ondas de dobra numa folha perto do amarrio (franzido)
	constexpr float BQG_DOBRAS_TOPO = 2.5f;       // e la em cima (dobras largas)
	constexpr float BQG_TOM_FOLHA_B = 1.12f;      // folhas alternadas um pouco mais claras (camadas aparecem)
	constexpr float BQG_PAPEL_PONTA = 0.4f;       // quanto os cantos ficam abaixo da ponta numa folha dobrada na diagonal
	constexpr float BQG_CELOFANE_OPACO = 0.35f;
	// ---------- laco (BuqueLaco) ----------
	constexpr float BQG_FITA_LARG = 2.2f;         // largura da fita de cetim (cm)
	constexpr float BQG_LACO_COMP = 5.6f;         // comprimento de cada alca
	constexpr float BQG_LACO_FUNDO = 1.5f;        // distancia entre a camada da frente e a de tras da alca
	constexpr float BQG_LACO_INCLINA = 20.f;      // graus que as alcas sobem
	constexpr float BQG_PONTA_COMP = 11.f;        // pontas que caem do no
	// ---------- objetos da bancada ----------
	constexpr float BQG_UV_CM = 0.02f;            // 1 unidade de UV a cada 50 cm
	constexpr float BQG_CARRETEL_DISCO = 0.18f, BQG_CARRETEL_FURO = 0.55f;
	constexpr float BQG_ROLO_TUBO = 2.2f;         // raio do tubo de papelao do rolo
	constexpr float BQG_ROLO_CURL = 95.f;         // graus que a ponta da folha enrola para a frente
	constexpr int32 BQG_ROLO_DENTES = 24;         // dentes da ponta serrilhada
	constexpr float BQG_ROLO_DENTE = 0.5f;        // cm
	constexpr float BQG_BALDE_ALCA = 100.f;       // graus que a alca do balde deita para a frente

	/** Acabamento de cada tipo de papel (parametros do M_PapelBuque / M_Celofane). */
	struct FBQGTipoPapel
	{
		const TCHAR* Prefixo;
		float Rugosidade;
		float Brilho;        // especular
		float Transmissao;   // luz que atravessa (folhas finas brilham contra a luz)
		bool bCelofane;
	};
	const FBQGTipoPapel BQG_TIPOS_PAPEL[] = {
		{ TEXT("papel_kraft"), 0.92f, 0.3f, 0.18f, false },
		{ TEXT("papel_seda"), 0.75f, 0.35f, 0.85f, false },
		{ TEXT("papel_coreano"), 0.55f, 0.45f, 0.45f, false },
		{ TEXT("celofane"), 0.08f, 0.9f, 1.f, true },
	};

	const FBQGTipoPapel& BQG_TipoPapel(const TCHAR* Id)
	{
		const FString S(Id);
		for (const FBQGTipoPapel& Tp : BQG_TIPOS_PAPEL)
			if (S.StartsWith(Tp.Prefixo)) return Tp;
		return BQG_TIPOS_PAPEL[0];
	}

	/**
	 * Medidas por Forma: distancia do amarrio a base da cabeca, raio aparente da cabeca, raio do talo e o pescoco
	 * (cm de talo que a malha "cabeca_" do gerador ja traz: compCabeca de gerador/Hastes.cs x 100).
	 */
	struct FBQGForma
	{
		const TCHAR* Nome;
		float Comp;
		float Raio;
		float RaioTalo;
		float Pescoco;
	};
	const FBQGForma BQG_FORMAS[] = {
		{ TEXT("rosa"), 30.f, 4.2f, 0.38f, 6.f },
		{ TEXT("girassol"), 31.f, 8.5f, 0.6f, 8.f },
		{ TEXT("gerbera"), 30.f, 6.f, 0.4f, 6.f },
		{ TEXT("lirio"), 28.f, 7.f, 0.45f, 12.f },
		{ TEXT("lisianthus"), 31.f, 3.8f, 0.3f, 11.f },
		{ TEXT("alstroemeria"), 29.f, 5.f, 0.35f, 9.f },
		{ TEXT("tulipa"), 29.f, 3.2f, 0.45f, 6.f },
		{ TEXT("crisantemo"), 30.f, 4.2f, 0.35f, 11.f },
		{ TEXT("cravo"), 30.f, 3.5f, 0.3f, 6.f },
		{ TEXT("eucalipto"), 24.f, 4.f, 0.25f, 27.f },
		{ TEXT("gipsofila"), 30.f, 5.f, 0.18f, 22.f },
		{ TEXT("aspargo"), 24.f, 5.f, 0.2f, 26.f },
		{ TEXT("ruscus"), 24.f, 4.f, 0.22f, 27.f },
		{ TEXT("solidago"), 28.f, 4.f, 0.22f, 25.f },
	};
	/** Marca dos componentes de instancias criados por FBuqueGeo::Aplicar (para achar e reaproveitar). */
	const TCHAR* BQG_TAG_HASTES = TEXT("BuqueHastes");
	constexpr int32 BQG_PTS_ABAIXO = 2;           // pontos do talo abaixo do amarrio (o terceiro e o amarrio)
	constexpr float BQG_PESCOCO_MIN = 1.f;        // a malha da folhagem comeca pelo menos 1 cm acima do amarrio

	const FBQGForma& BQG_Forma(const TCHAR* Nome)
	{
		for (const FBQGForma& F : BQG_FORMAS)
			if (Nome && FCString::Strcmp(F.Nome, Nome) == 0) return F;
		return BQG_FORMAS[0];
	}

	/** Base ortonormal (E1, E2) perpendicular ao eixo, com E1 x E2 = Eixo. */
	void BQG_Base(const FVector& Eixo, FVector& E1, FVector& E2)
	{
		const FVector Ref = FMath::Abs(Eixo.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector;
		E1 = FVector::CrossProduct(Ref, Eixo).GetSafeNormal();
		E2 = FVector::CrossProduct(Eixo, E1);
	}

	/** Material de cor do kit, mais claro/escuro (cores quantizadas para nao criar material demais). */
	UMaterialInterface* BQG_Tom(AMundoFlor* M, const FString& CorBase, float Fator, float Rug = 0.8f)
	{
		FLinearColor C = AMundoFlor::HexCor(CorBase) * Fator;
		C.R = FMath::Clamp(FMath::RoundToFloat(C.R * 48.f) / 48.f, 0.f, 1.f);
		C.G = FMath::Clamp(FMath::RoundToFloat(C.G * 48.f) / 48.f, 0.f, 1.f);
		C.B = FMath::Clamp(FMath::RoundToFloat(C.B * 48.f) / 48.f, 0.f, 1.f);
		C.A = 1.f;
		return M->CorL(C, Rug);
	}

	/** Anel de N petalas em volta de um eixo (Inclin em graus a partir do eixo). */
	void BQG_Anel(FBuqueGeo& G, UMaterialInterface* Mat, const FVector& Centro, const FVector& Eixo, int32 N, float RaioBase,
		float Inclin, float Comp, float Larg, float Arred, float Curva, float Concha, float Fase, FRandomStream& R, float Jitter, int32 NU = 4)
	{
		FVector E1, E2;
		BQG_Base(Eixo, E1, E2);
		for (int32 i = 0; i < N; i++)
		{
			const float A = Fase + (i + R.FRandRange(-Jitter, Jitter) * 0.5f) * BQG_DOIS_PI / N;
			const FVector Rad = E1 * FMath::Cos(A) + E2 * FMath::Sin(A);
			const FVector Tan = FVector::CrossProduct(Eixo, Rad);
			const float B = FMath::DegreesToRadians(Inclin + R.FRandRange(-Jitter, Jitter) * 15.f);
			const FVector Dir = Eixo * FMath::Cos(B) + Rad * FMath::Sin(B);
			const float K = 1.f + R.FRandRange(-Jitter, Jitter) * 0.25f;
			G.Petala(Mat, Centro + Rad * RaioBase, Dir, Tan, Comp * K, Larg * K, Arred, Curva, Concha, NU);
		}
	}

	/** Folha presa no talo (eixo +Z), virada para Ang (radianos). */
	void BQG_Folha(FBuqueGeo& G, UMaterialInterface* Mat, const FVector& Ponto, float Ang, float Inclin, float Comp, float Larg)
	{
		const FVector Rad(FMath::Cos(Ang), FMath::Sin(Ang), 0.f);
		const float B = FMath::DegreesToRadians(Inclin);
		const FVector Dir = FVector::UpVector * FMath::Cos(B) + Rad * FMath::Sin(B);
		G.Petala(Mat, Ponto + Rad * 0.3f, Dir, FVector::CrossProduct(FVector::UpVector, Rad), Comp, Larg, 0.35f, -0.1f, 0.3f);
	}

	/** Botao fechado num raminho lateral (lirio, lisianthus). */
	void BQG_Botao(FBuqueGeo& G, UMaterialInterface* Talo, UMaterialInterface* Mat, const FVector& De, const FVector& Ate, const FVector& Raios)
	{
		G.Tubo(Talo, { De, Ate }, 0.2f, 0.18f, 5);
		const FVector Eixo = (Ate - De).GetSafeNormal();
		G.Elipsoide(Mat, Ate + Eixo * Raios.Z * 0.8f, FQuat::FindBetweenNormals(FVector::UpVector, Eixo), Raios, 7, 5);
	}

	// ---------- cabecas (espaco canonico: talo no eixo +Z, base da cabeca em Cab) ----------

	void BQG_Rosa(FBuqueGeo& G, AMundoFlor* M, const FString& C, const FVector& Cab, FRandomStream& R)
	{
		const FVector Z = FVector::UpVector;
		UMaterialInterface* Verde = BQG_Tom(M, BQG_VERDE_FOLHA, 1.f);
		BQG_Anel(G, Verde, Cab + Z * 0.2f, Z, 5, 0.6f, 115.f, 2.2f, 0.7f, 0.f, -0.1f, 0.2f, 0.f, R, 0.3f, 3);
		G.Elipsoide(BQG_Tom(M, C, 0.75f), Cab + Z * 2.6f, FQuat::Identity, FVector(1.5f, 1.5f, 2.3f));
		BQG_Anel(G, BQG_Tom(M, C, 0.85f), Cab + Z * 1.0f, Z, 4, 1.0f, 14.f, 3.6f, 3.0f, 1.f, 0.25f, 0.7f, R.FRand() * BQG_DOIS_PI, R, 0.3f);
		BQG_Anel(G, BQG_Tom(M, C, 1.f), Cab + Z * 0.6f, Z, 5, 1.4f, 32.f, 4.0f, 3.6f, 1.f, 0.05f, 0.6f, R.FRand() * BQG_DOIS_PI, R, 0.3f);
		BQG_Anel(G, BQG_Tom(M, C, 1.05f), Cab + Z * 0.3f, Z, 6, 1.8f, 58.f, 4.0f, 3.8f, 1.f, -0.25f, 0.45f, R.FRand() * BQG_DOIS_PI, R, 0.3f);
		BQG_Folha(G, Verde, FVector(0.f, 0.f, Cab.Z - 9.f), R.FRand() * BQG_DOIS_PI, 40.f, 4.2f, 2.4f);
	}

	void BQG_Girassol(FBuqueGeo& G, AMundoFlor* M, const FString& C, const FVector& Cab, FRandomStream& R)
	{
		const FVector Z = FVector::UpVector;
		UMaterialInterface* Verde = BQG_Tom(M, BQG_VERDE_FOLHA, 1.f);
		G.Elipsoide(BQG_Tom(M, TEXT("#3b2412"), 1.f, 0.95f), Cab + Z * 0.9f, FQuat::Identity, FVector(4.0f, 4.0f, 1.1f), 12, 6);
		BQG_Anel(G, BQG_Tom(M, C, 1.f), Cab + Z * 0.7f, Z, 14, 3.6f, 84.f, 5.2f, 1.8f, 0.25f, 0.06f, 0.25f, 0.f, R, 0.25f);
		BQG_Anel(G, BQG_Tom(M, C, 0.92f), Cab + Z * 0.5f, Z, 14, 3.4f, 74.f, 4.8f, 1.7f, 0.25f, 0.1f, 0.25f, UE_PI / 14.f, R, 0.25f);
		BQG_Anel(G, Verde, Cab + Z * 0.1f, Z, 12, 2.6f, 105.f, 2.6f, 1.2f, 0.f, -0.1f, 0.2f, 0.f, R, 0.3f, 3);
		BQG_Folha(G, Verde, FVector(0.f, 0.f, Cab.Z - 12.f), R.FRand() * BQG_DOIS_PI, 50.f, 7.f, 5.5f);
	}

	void BQG_Gerbera(FBuqueGeo& G, AMundoFlor* M, const FString& C, const FVector& Cab, FRandomStream& R)
	{
		const FVector Z = FVector::UpVector;
		G.Elipsoide(BQG_Tom(M, BQG_VERDE_FOLHA, 1.f), Cab, FQuat::Identity, FVector(1.5f, 1.5f, 0.8f));
		G.Elipsoide(BQG_Tom(M, TEXT("#4b3a16"), 1.f, 0.95f), Cab + Z * 0.6f, FQuat::Identity, FVector(1.6f, 1.6f, 0.6f), 10, 5);
		BQG_Anel(G, BQG_Tom(M, C, 0.8f), Cab + Z * 0.7f, Z, 16, 1.4f, 50.f, 1.0f, 0.45f, 0.5f, 0.f, 0.1f, 0.f, R, 0.2f, 2);
		BQG_Anel(G, BQG_Tom(M, C, 1.f), Cab + Z * 0.5f, Z, 22, 1.6f, 85.f, 4.4f, 1.05f, 0.4f, 0.03f, 0.15f, 0.f, R, 0.2f);
		BQG_Anel(G, BQG_Tom(M, C, 0.9f), Cab + Z * 0.35f, Z, 18, 1.5f, 72.f, 3.6f, 0.95f, 0.4f, 0.06f, 0.15f, UE_PI / 18.f, R, 0.2f);
	}

	void BQG_Lirio(FBuqueGeo& G, AMundoFlor* M, const FString& C, const FVector& Cab, FRandomStream& R)
	{
		const FVector Z = FVector::UpVector;
		UMaterialInterface* Verde = BQG_Tom(M, BQG_VERDE_TALO, 1.f);
		G.Elipsoide(Verde, Cab + Z * 0.8f, FQuat::Identity, FVector(0.9f, 0.9f, 1.6f));
		BQG_Anel(G, BQG_Tom(M, C, 1.f), Cab + Z * 1.2f, Z, 3, 0.6f, 40.f, 8.0f, 3.0f, 0.05f, -0.4f, 0.4f, 0.f, R, 0.15f);
		BQG_Anel(G, BQG_Tom(M, C, 0.95f), Cab + Z * 1.0f, Z, 3, 0.5f, 34.f, 7.6f, 2.6f, 0.05f, -0.35f, 0.45f, UE_PI / 3.f, R, 0.15f);
		UMaterialInterface* Filete = BQG_Tom(M, TEXT("#c9dc8c"), 1.f);
		UMaterialInterface* Polen = BQG_Tom(M, TEXT("#a8461b"), 1.f, 0.95f);
		for (int32 i = 0; i < 6; i++)
		{
			const float A = i * BQG_DOIS_PI / 6.f + 0.3f;
			const FVector Ponta = Cab + FVector(FMath::Cos(A) * 2.4f, FMath::Sin(A) * 2.4f, 6.0f);
			G.Tubo(Filete, { Cab + Z * 1.2f, Ponta }, 0.08f, 0.07f, 4);
			G.Elipsoide(Polen, Ponta, FQuat::Identity, FVector(0.22f, 0.22f, 0.55f), 5, 3);
		}
		G.Tubo(Verde, { Cab + Z * 1.2f, Cab + Z * 6.8f }, 0.12f, 0.1f, 4);
		BQG_Botao(G, Verde, BQG_Tom(M, C, 0.8f), FVector(0.f, 0.f, Cab.Z - 6.f), FVector(2.5f, 0.f, Cab.Z - 1.f), FVector(0.9f, 0.9f, 3.0f));
	}

	void BQG_Lisianthus(FBuqueGeo& G, AMundoFlor* M, const FString& C, const FVector& Cab, FRandomStream& R)
	{
		const FVector Z = FVector::UpVector;
		UMaterialInterface* Verde = BQG_Tom(M, BQG_VERDE_TALO, 1.f);
		G.Elipsoide(Verde, Cab + Z * 0.4f, FQuat::Identity, FVector(0.8f, 0.8f, 1.0f));
		BQG_Anel(G, BQG_Tom(M, C, 1.f), Cab + Z * 0.6f, Z, 5, 0.5f, 30.f, 4.4f, 3.6f, 1.f, 0.12f, 0.65f, R.FRand() * BQG_DOIS_PI, R, 0.2f);
		BQG_Anel(G, BQG_Tom(M, C, 0.88f), Cab + Z * 0.8f, Z, 5, 0.3f, 14.f, 3.2f, 2.8f, 1.f, 0.3f, 0.6f, R.FRand() * BQG_DOIS_PI, R, 0.2f);
		BQG_Botao(G, Verde, BQG_Tom(M, C, 0.8f), FVector(0.f, 0.f, Cab.Z - 7.f), FVector(2.2f, 0.6f, Cab.Z - 2.f), FVector(0.7f, 0.7f, 1.6f));
	}

	void BQG_Alstroemeria(FBuqueGeo& G, AMundoFlor* M, const FString& C, const FVector& Cab, FRandomStream& R)
	{
		const FVector Z = FVector::UpVector;
		UMaterialInterface* Verde = BQG_Tom(M, BQG_VERDE_TALO, 1.f);
		UMaterialInterface* Petala = BQG_Tom(M, C, 1.f);
		UMaterialInterface* Miolo = BQG_Tom(M, TEXT("#f2d14b"), 1.f);
		const FVector Raiz = Cab - Z * 1.f;
		const float Fase = R.FRand() * BQG_DOIS_PI;
		for (int32 k = 0; k < 4; k++)
		{
			const float A = Fase + k * UE_PI * 0.5f + R.FRandRange(-0.3f, 0.3f);
			const FVector Ponta = Cab + FVector(FMath::Cos(A) * 2.6f, FMath::Sin(A) * 2.6f, 2.0f + R.FRandRange(-0.6f, 0.6f));
			G.Tubo(Verde, { Raiz, Ponta }, 0.12f, 0.1f, 4);
			const FVector Eixo = (Ponta - Raiz).GetSafeNormal();
			BQG_Anel(G, Petala, Ponta, Eixo, 6, 0.25f, 38.f, 3.0f, 1.4f, 0.5f, -0.12f, 0.4f, R.FRand() * BQG_DOIS_PI, R, 0.2f, 3);
			G.Elipsoide(Miolo, Ponta + Eixo * 0.6f, FQuat::Identity, FVector(0.35f), 5, 3);
		}
	}

	void BQG_Tulipa(FBuqueGeo& G, AMundoFlor* M, const FString& C, const FVector& Cab, FRandomStream& R)
	{
		const FVector Z = FVector::UpVector;
		const float Fase = R.FRand() * BQG_DOIS_PI;
		BQG_Anel(G, BQG_Tom(M, C, 1.f), Cab + Z * 0.2f, Z, 3, 0.5f, 10.f, 5.6f, 3.6f, 0.75f, 0.24f, 0.85f, Fase, R, 0.1f);
		BQG_Anel(G, BQG_Tom(M, C, 0.88f), Cab + Z * 0.3f, Z, 3, 0.3f, 6.f, 5.3f, 3.3f, 0.75f, 0.26f, 0.85f, Fase + UE_PI / 3.f, R, 0.1f);
		BQG_Folha(G, BQG_Tom(M, TEXT("#6c9a5a"), 1.f), FVector(0.f, 0.f, Cab.Z - 16.f), R.FRand() * BQG_DOIS_PI, 18.f, 15.f, 3.2f);
	}

	void BQG_Crisantemo(FBuqueGeo& G, AMundoFlor* M, const FString& C, const FVector& Cab, FRandomStream& R)
	{
		const FVector Z = FVector::UpVector;
		UMaterialInterface* Petala = BQG_Tom(M, C, 1.f);
		UMaterialInterface* Dentro = BQG_Tom(M, C, 0.85f);
		G.Elipsoide(BQG_Tom(M, BQG_VERDE_FOLHA, 1.f), Cab, FQuat::Identity, FVector(1.3f, 1.3f, 0.7f));
		G.Elipsoide(Dentro, Cab + Z * 1.5f, FQuat::Identity, FVector(2.0f, 2.0f, 1.5f), 10, 6);
		BQG_Anel(G, Dentro, Cab + Z * 1.6f, Z, 10, 0.8f, 18.f, 2.3f, 0.9f, 0.6f, 0.15f, 0.5f, 0.f, R, 0.3f, 3);
		BQG_Anel(G, Petala, Cab + Z * 1.2f, Z, 14, 1.5f, 42.f, 2.6f, 0.9f, 0.6f, 0.15f, 0.5f, 0.2f, R, 0.3f, 3);
		BQG_Anel(G, Petala, Cab + Z * 0.8f, Z, 18, 2.0f, 68.f, 2.8f, 0.9f, 0.6f, 0.15f, 0.5f, 0.4f, R, 0.3f, 3);
		BQG_Anel(G, Petala, Cab + Z * 0.5f, Z, 18, 2.2f, 95.f, 2.6f, 0.85f, 0.6f, 0.15f, 0.5f, 0.6f, R, 0.3f, 3);
	}

	void BQG_Cravo(FBuqueGeo& G, AMundoFlor* M, const FString& C, const FVector& Cab, FRandomStream& R)
	{
		const FVector Z = FVector::UpVector;
		UMaterialInterface* Petala = BQG_Tom(M, C, 1.f);
		G.Elipsoide(BQG_Tom(M, TEXT("#6d9a6a"), 1.f), Cab - Z * 0.6f, FQuat::Identity, FVector(0.75f, 0.75f, 1.9f));
		G.Elipsoide(BQG_Tom(M, C, 0.85f), Cab + Z * 1.4f, FQuat::Identity, FVector(1.4f, 1.4f, 1.2f));
		BQG_Anel(G, Petala, Cab + Z * 1.4f, Z, 7, 0.7f, 22.f, 2.2f, 2.1f, 1.f, 0.05f, 0.35f, 0.f, R, 0.6f, 3);
		BQG_Anel(G, Petala, Cab + Z * 1.1f, Z, 9, 1.1f, 52.f, 2.6f, 2.4f, 1.f, 0.05f, 0.35f, 0.3f, R, 0.6f, 3);
		BQG_Anel(G, BQG_Tom(M, C, 1.05f), Cab + Z * 0.8f, Z, 10, 1.4f, 82.f, 2.5f, 2.2f, 1.f, 0.05f, 0.35f, 0.6f, R, 0.6f, 3);
	}

	// ---------- folhagens (o talo continua acima de Comp) ----------

	void BQG_Eucalipto(FBuqueGeo& G, AMundoFlor* M, const FString& C, float Comp, FRandomStream& R)
	{
		UMaterialInterface* Talo = BQG_Tom(M, TEXT("#7c8f6f"), 1.f);
		G.Tubo(Talo, { FVector(0.f, 0.f, Comp), FVector(0.6f, 0.f, Comp + 10.f) }, 0.25f, 0.12f, 5);
		UMaterialInterface* Folhas[] = { BQG_Tom(M, C, 0.92f, 0.6f), BQG_Tom(M, C, 1.f, 0.6f), BQG_Tom(M, C, 1.08f, 0.6f) };
		float A = R.FRand() * BQG_DOIS_PI;
		int32 n = 0;
		for (float Zf = Comp - 12.f; Zf <= Comp + 9.f; Zf += 3.f, n++)
		{
			const float Escala = FMath::Lerp(1.15f, 0.6f, (Zf - (Comp - 12.f)) / 21.f);
			const float Desvio = FMath::Max(0.f, Zf - Comp) * 0.06f;
			for (int32 s = 0; s < 2; s++)
			{
				const float As = A + s * UE_PI;
				const FVector Rad(FMath::Cos(As), FMath::Sin(As), 0.f);
				const FVector Dir = (Rad * 0.9f + FVector::UpVector * 0.45f).GetSafeNormal();
				G.Petala(Folhas[(n + s) % 3], FVector(Desvio, 0.f, Zf) + Rad * 0.2f, Dir, FVector::CrossProduct(FVector::UpVector, Rad),
					3.0f * Escala, 2.8f * Escala, 0.9f, 0.05f, 0.15f, 3);
			}
			A += UE_PI * 0.5f + R.FRandRange(-0.2f, 0.2f);
		}
	}

	void BQG_Gipsofila(FBuqueGeo& G, AMundoFlor* M, const FString& C, float Comp, FRandomStream& R)
	{
		UMaterialInterface* Talo = BQG_Tom(M, TEXT("#7b9a5e"), 1.f);
		UMaterialInterface* Flor = BQG_Tom(M, C, 1.f, 0.9f);
		const FVector Raiz(0.f, 0.f, Comp - 6.f);
		for (int32 k = 0; k < 6; k++)
		{
			const float A = k * BQG_DOIS_PI / 6.f + R.FRandRange(-0.4f, 0.4f);
			const float B = FMath::DegreesToRadians(R.FRandRange(10.f, 40.f));
			const FVector Dir(FMath::Sin(B) * FMath::Cos(A), FMath::Sin(B) * FMath::Sin(A), FMath::Cos(B));
			const FVector Ponta = Raiz + Dir * R.FRandRange(7.f, 10.f);
			G.Tubo(Talo, { Raiz, Raiz + Dir * 3.f + FVector(0.f, 0.f, 0.5f), Ponta }, 0.1f, 0.07f, 3);
			for (int32 b = 0; b < 8; b++)
			{
				const FVector P = Ponta + FVector(R.FRandRange(-1.4f, 1.4f), R.FRandRange(-1.4f, 1.4f), R.FRandRange(-0.8f, 1.0f));
				G.Elipsoide(Flor, P, FQuat::Identity, FVector(0.42f), 5, 3);
			}
			const FVector Meio = Raiz + Dir * 5.f;
			for (int32 b = 0; b < 2; b++)
				G.Elipsoide(Flor, Meio + FVector(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f), R.FRandRange(0.f, 1.f)), FQuat::Identity, FVector(0.38f), 5, 3);
		}
	}

	void BQG_Aspargo(FBuqueGeo& G, AMundoFlor* M, const FString& C, float Comp, FRandomStream& R)
	{
		UMaterialInterface* Verde = BQG_Tom(M, C, 1.f, 0.7f);
		UMaterialInterface* Claro = BQG_Tom(M, C, 1.12f, 0.7f);
		G.Tubo(Verde, { FVector(0.f, 0.f, Comp), FVector(0.4f, 0.f, Comp + 5.f), FVector(1.4f, 0.f, Comp + 10.f) }, 0.18f, 0.08f, 4);
		float A = R.FRand() * BQG_DOIS_PI;
		for (int32 f = 0; f < 9; f++)
		{
			const float Zf = Comp - 8.f + f * 2.0f;
			const float Curva = FMath::Max(0.f, Zf - Comp) * 0.1f;
			const FVector Rad(FMath::Cos(A), FMath::Sin(A), 0.f);
			const FVector Espinha = (Rad + FVector::UpVector * 0.35f).GetSafeNormal();
			const FVector Lado = FVector::CrossProduct(FVector::UpVector, Rad);
			const FVector Ini(Curva, 0.f, Zf);
			const float Tam = FMath::Lerp(4.5f, 2.2f, f / 8.f);
			for (int32 a = 0; a < 7; a++)
			{
				const float T = (a + 0.5f) / 7.f;
				const FVector P = Ini + Espinha * (T * Tam);
				const float S = (a % 2 == 0) ? 1.f : -1.f;
				G.Petala((a % 3 == 0) ? Claro : Verde, P, (Espinha * 0.5f + Lado * S).GetSafeNormal(), Espinha, 1.4f * (1.1f - T * 0.5f), 0.22f, 0.f, 0.f, 0.f, 2);
			}
			A += 2.4f + R.FRandRange(-0.2f, 0.2f);
		}
	}

	void BQG_Ruscus(FBuqueGeo& G, AMundoFlor* M, const FString& C, float Comp, FRandomStream& R)
	{
		UMaterialInterface* Verde = BQG_Tom(M, C, 1.f, 0.45f);
		UMaterialInterface* Escuro = BQG_Tom(M, C, 0.85f, 0.45f);
		G.Tubo(Verde, { FVector(0.f, 0.f, Comp), FVector(0.f, 0.f, Comp + 10.f) }, 0.22f, 0.12f, 4);
		float A = R.FRand() * BQG_DOIS_PI;
		for (int32 f = 0; f < 9; f++)
		{
			const float Zf = Comp - 10.f + f * 2.3f;
			const FVector Rad(FMath::Cos(A), FMath::Sin(A), 0.f);
			const FVector Dir = (Rad + FVector::UpVector * 0.9f).GetSafeNormal();
			G.Petala((f % 2) ? Escuro : Verde, FVector(0.f, 0.f, Zf) + Rad * 0.15f, Dir, FVector::CrossProduct(FVector::UpVector, Rad),
				4.6f, 1.7f, 0.15f, -0.06f, 0.12f);
			A += UE_PI + R.FRandRange(-0.5f, 0.5f);
		}
		G.Petala(Verde, FVector(0.f, 0.f, Comp + 9.5f), FVector::UpVector, FVector::RightVector, 4.f, 1.5f, 0.15f, 0.f, 0.12f);
	}

	void BQG_Solidago(FBuqueGeo& G, AMundoFlor* M, const FString& C, float Comp, FRandomStream& R)
	{
		UMaterialInterface* Talo = BQG_Tom(M, TEXT("#6f8f45"), 1.f);
		UMaterialInterface* Flor = BQG_Tom(M, C, 1.f, 0.9f);
		UMaterialInterface* Flor2 = BQG_Tom(M, C, 0.88f, 0.9f);
		G.Tubo(Talo, { FVector(0.f, 0.f, Comp), FVector(0.f, 0.f, Comp + 3.f) }, 0.22f, 0.15f, 4);
		for (int32 k = 0; k < 6; k++)
		{
			const float A = k * 2.4f + R.FRandRange(-0.3f, 0.3f);
			const FVector Rad(FMath::Cos(A), FMath::Sin(A), 0.f);
			const FVector Ini(0.f, 0.f, Comp - 6.f + k * 1.6f);
			const FVector Meio = Ini + Rad * 3.f + FVector(0.f, 0.f, 2.6f);
			const FVector Fim = Ini + Rad * 6.f + FVector(0.f, 0.f, 3.2f);
			G.Tubo(Talo, { Ini, Meio, Fim }, 0.09f, 0.05f, 3);
			for (int32 b = 0; b < 7; b++)
			{
				const float T = 0.3f + 0.7f * b / 6.f;
				const FVector P = (T < 0.5f) ? FMath::Lerp(Ini, Meio, T * 2.f) : FMath::Lerp(Meio, Fim, (T - 0.5f) * 2.f);
				G.Elipsoide((b % 2) ? Flor : Flor2, P + FVector(0.f, 0.f, 0.45f), FQuat::Identity, FVector(0.45f, 0.45f, 0.38f), 5, 3);
			}
		}
	}
}

// ======================= construtor de malha =======================

void FBuqueGeo::Limpar()
{
	SecoesGeo.Reset();
	InstGeo.Reset();
	IndicePorMat.Reset();
	Xf = FTransform::Identity;
	Base = FTransform::Identity;
}

FBuqueGeo::FSecaoGeo& FBuqueGeo::SecaoDe(UMaterialInterface* Mat)
{
	if (const int32* Achado = IndicePorMat.Find(Mat)) return SecoesGeo[*Achado];
	const int32 Novo = SecoesGeo.AddDefaulted();
	SecoesGeo[Novo].Mat = Mat;
	IndicePorMat.Add(Mat, Novo);
	return SecoesGeo[Novo];
}

void FBuqueGeo::Triangulos(FSecaoGeo& S, int32 Inicio, int32 NU, int32 NV)
{
	// Na Unreal a face da frente tem (B - A) x (C - A) contra a normal; por isso A, C, B.
	const int32 CU = NU + 1;
	for (int32 j = 0; j < NV; j++)
		for (int32 i = 0; i < NU; i++)
		{
			const int32 A = Inicio + j * CU + i, B = A + 1, C = A + CU, D = C + 1;
			S.T.Append({ A, C, B, B, C, D });
		}
}

void FBuqueGeo::Grade(UMaterialInterface* Mat, int32 NU, int32 NV, TFunctionRef<FVector(float, float)> Pos, bool bFecharU, const FVector2D& EscalaUV)
{
	if (NU < 1 || NV < 1) return;
	FSecaoGeo& S = SecaoDe(Mat);
	const FTransform Tt = Total();
	const int32 CU = NU + 1, CV = NV + 1;
	const int32 Inicio = S.V.Num();
	TArray<FVector> P;
	P.SetNumUninitialized(CU * CV);
	for (int32 j = 0; j < CV; j++)
		for (int32 i = 0; i < CU; i++)
			P[j * CU + i] = Pos(static_cast<float>(i) / NU, static_cast<float>(j) / NV);
	S.V.Reserve(S.V.Num() + CU * CV);
	S.N.Reserve(S.N.Num() + CU * CV);
	S.UV.Reserve(S.UV.Num() + CU * CV);
	for (int32 j = 0; j < CV; j++)
		for (int32 i = 0; i < CU; i++)
		{
			int32 I0 = i - 1, I1 = i + 1;
			if (bFecharU)
			{
				if (I0 < 0) I0 = NU - 1;
				if (I1 > NU) I1 = 1;
			}
			else
			{
				I0 = FMath::Max(I0, 0);
				I1 = FMath::Min(I1, NU);
			}
			const int32 J0 = FMath::Max(j - 1, 0), J1 = FMath::Min(j + 1, NV);
			const FVector Du = P[j * CU + I1] - P[j * CU + I0];
			const FVector Dv = P[J1 * CU + i] - P[J0 * CU + i];
			FVector Nn = FVector::CrossProduct(Du, Dv);
			if (!Nn.Normalize()) Nn = FVector::UpVector;
			S.V.Add(Tt.TransformPosition(P[j * CU + i]));
			S.N.Add(Tt.TransformVectorNoScale(Nn));
			S.UV.Add(FVector2D(EscalaUV.X * i / NU, EscalaUV.Y * j / NV));
		}
	Triangulos(S, Inicio, NU, NV);
}

void FBuqueGeo::Elipsoide(UMaterialInterface* Mat, const FVector& Centro, const FQuat& Giro, const FVector& Raios, int32 NU, int32 NV)
{
	if (NU < 3 || NV < 2) return;
	FSecaoGeo& S = SecaoDe(Mat);
	const FTransform Tt = Total();
	const int32 Inicio = S.V.Num();
	const float RX = FMath::Max(static_cast<float>(Raios.X), 0.01f);
	const float RY = FMath::Max(static_cast<float>(Raios.Y), 0.01f);
	const float RZ = FMath::Max(static_cast<float>(Raios.Z), 0.01f);
	for (int32 j = 0; j <= NV; j++)
	{
		const float Lat = -0.5f * UE_PI + UE_PI * j / NV;
		for (int32 i = 0; i <= NU; i++)
		{
			const float Lon = BQG_DOIS_PI * i / NU;
			const float CX = FMath::Cos(Lat) * FMath::Cos(Lon), CY = FMath::Cos(Lat) * FMath::Sin(Lon), CZ = FMath::Sin(Lat);
			const FVector Local(CX * RX, CY * RY, CZ * RZ);
			const FVector Nl = FVector(CX / RX, CY / RY, CZ / RZ).GetSafeNormal();
			S.V.Add(Tt.TransformPosition(Centro + Giro.RotateVector(Local)));
			S.N.Add(Tt.TransformVectorNoScale(Giro.RotateVector(Nl)));
			S.UV.Add(FVector2D(static_cast<float>(i) / NU, static_cast<float>(j) / NV));
		}
	}
	Triangulos(S, Inicio, NU, NV);
}

void FBuqueGeo::Tubo(UMaterialInterface* Mat, const TArray<FVector>& Pts, float R0, float R1, int32 Lados)
{
	const int32 N = Pts.Num();
	if (N < 2 || Lados < 3) return;
	TArray<FVector> E1s, E2s;
	E1s.SetNum(N);
	E2s.SetNum(N);
	FVector Anterior = FVector::ZeroVector;
	for (int32 k = 0; k < N; k++)
	{
		const FVector Tg = (Pts[FMath::Min(k + 1, N - 1)] - Pts[FMath::Max(k - 1, 0)]).GetSafeNormal();
		FVector A, B;
		BQG_Base(Tg, A, B);
		if (k > 0)
		{
			// Transporte paralelo simples: aproveita o E1 anterior para o tubo nao torcer nas curvas.
			const FVector Proj = (Anterior - Tg * FVector::DotProduct(Anterior, Tg)).GetSafeNormal();
			if (!Proj.IsNearlyZero())
			{
				A = Proj;
				B = FVector::CrossProduct(Tg, A);
			}
		}
		E1s[k] = A;
		E2s[k] = B;
		Anterior = A;
	}
	Grade(Mat, Lados, N - 1, [&](float Su, float Sv)
	{
		const int32 k = FMath::Clamp(FMath::RoundToInt(Sv * (N - 1)), 0, N - 1);
		const float Ang = Su * BQG_DOIS_PI;
		const float Rr = FMath::Lerp(R0, R1, static_cast<float>(k) / (N - 1));
		return Pts[k] + (E1s[k] * FMath::Cos(Ang) + E2s[k] * FMath::Sin(Ang)) * Rr;
	}, true);
}

void FBuqueGeo::Petala(UMaterialInterface* Mat, const FVector& Inicio0, const FVector& Dir, const FVector& Lado, float Comp, float Larg,
	float Arred, float Curva, float Concha, int32 NU)
{
	const FVector Di = Dir.GetSafeNormal();
	const FVector La = (Lado - Di * FVector::DotProduct(Lado, Di)).GetSafeNormal();
	if (La.IsNearlyZero()) return;
	const FVector Nf = FVector::CrossProduct(Di, La);
	const float Fim = FMath::Lerp(0.94f, 0.58f, FMath::Clamp(Arred, 0.f, 1.f));
	Grade(Mat, FMath::Max(2, NU), 2, [&](float Su, float Sv)
	{
		const float W = 0.5f * Larg * FMath::Pow(FMath::Max(0.f, FMath::Sin(UE_PI * FMath::Lerp(0.06f, Fim, Su))), 0.8f);
		const float Tl = Sv * 2.f - 1.f;
		return Inicio0 + Di * (Su * Comp) + La * (Tl * W) + Nf * (Curva * Comp * Su * Su + Concha * W * Tl * Tl);
	});
}

void FBuqueGeo::Faixa(UMaterialInterface* Mat, const TArray<FVector>& Pts, const TArray<FVector>& Lados, float Larg)
{
	const int32 N = FMath::Min(Pts.Num(), Lados.Num());
	if (N < 2) return;
	Grade(Mat, N - 1, 1, [&](float Su, float Sv)
	{
		const int32 k = FMath::Clamp(FMath::RoundToInt(Su * (N - 1)), 0, N - 1);
		return Pts[k] + Lados[k].GetSafeNormal() * ((Sv - 0.5f) * Larg);
	});
}

void FBuqueGeo::FitaLarga(UMaterialInterface* Mat, const TArray<FVector>& Pts, const TArray<FVector>& Lados, const TArray<float>& Larguras,
	float Bojo, float CorteV)
{
	const int32 N = FMath::Min3(Pts.Num(), Lados.Num(), Larguras.Num());
	if (N < 2) return;
	// Tangente e normal da fita em cada ponto (a largura fica perpendicular a tangente).
	TArray<FVector> Tg, Ld, Nr;
	Tg.SetNum(N);
	Ld.SetNum(N);
	Nr.SetNum(N);
	for (int32 k = 0; k < N; k++)
	{
		Tg[k] = (Pts[FMath::Min(k + 1, N - 1)] - Pts[FMath::Max(k - 1, 0)]).GetSafeNormal();
		Ld[k] = (Lados[k] - Tg[k] * FVector::DotProduct(Lados[k], Tg[k])).GetSafeNormal();
		if (Ld[k].IsNearlyZero()) Ld[k] = Lados[k].GetSafeNormal();
		Nr[k] = FVector::CrossProduct(Tg[k], Ld[k]);
	}
	Grade(Mat, N - 1, 4, [&](float Su, float Sv)
	{
		const int32 k = FMath::Clamp(FMath::RoundToInt(Su * (N - 1)), 0, N - 1);
		const float Tl = Sv * 2.f - 1.f;
		FVector P = Pts[k] + Ld[k] * (Tl * 0.5f * Larguras[k]) + Nr[k] * (Bojo * (1.f - Tl * Tl));
		if (k == N - 1) P -= Tg[k] * (CorteV * (1.f - FMath::Abs(Tl)));
		return P;
	});
}

void FBuqueGeo::Torno(UMaterialInterface* Mat, const TArray<FVector2D>& Perfil, int32 Lados, float Quebra)
{
	const int32 NP = Perfil.Num();
	if (NP < 2 || Lados < 3) return;
	FSecaoGeo& S = SecaoDe(Mat);
	const FTransform Tt = Total();
	const float CosQuebra = FMath::Cos(FMath::DegreesToRadians(Quebra));
	// Normal (raio, z) de cada trecho do perfil: (dz, -dr) aponta para fora quando o perfil sobe por fora.
	TArray<FVector2D> NTrecho;
	NTrecho.SetNum(NP - 1);
	for (int32 k = 0; k + 1 < NP; k++)
	{
		const FVector2D D = Perfil[k + 1] - Perfil[k];
		NTrecho[k] = FVector2D(D.Y, -D.X).GetSafeNormal();
	}
	float Percorrido = 0.f;
	for (int32 k = 0; k + 1 < NP; k++)
	{
		const float Comp = static_cast<float>((Perfil[k + 1] - Perfil[k]).Size());
		if (Comp < 1.e-4f) continue;
		// Quina suave: a normal da ponta e a media com o trecho vizinho; quina viva: a do proprio trecho.
		FVector2D NA = NTrecho[k], NB = NTrecho[k];
		if (k > 0 && FVector2D::DotProduct(NTrecho[k - 1], NTrecho[k]) > CosQuebra) NA = (NTrecho[k - 1] + NTrecho[k]).GetSafeNormal();
		if (k + 2 < NP && FVector2D::DotProduct(NTrecho[k], NTrecho[k + 1]) > CosQuebra) NB = (NTrecho[k] + NTrecho[k + 1]).GetSafeNormal();
		const int32 Inicio = S.V.Num();
		for (int32 j = 0; j < 2; j++)
		{
			const FVector2D& P = Perfil[k + j];
			const FVector2D& N2 = j == 0 ? NA : NB;
			for (int32 i = 0; i <= Lados; i++)
			{
				const float A = BQG_DOIS_PI * i / Lados;
				const float Ca = FMath::Cos(A), Sa = FMath::Sin(A);
				S.V.Add(Tt.TransformPosition(FVector(P.X * Ca, P.X * Sa, P.Y)));
				S.N.Add(Tt.TransformVectorNoScale(FVector(N2.X * Ca, N2.X * Sa, N2.Y)));
				S.UV.Add(FVector2D(static_cast<float>(i) / Lados, (Percorrido + j * Comp) * BQG_UV_CM));
			}
		}
		Triangulos(S, Inicio, Lados, 1);
		Percorrido += Comp;
	}
}

void FBuqueGeo::Caixa(UMaterialInterface* Mat, const FVector& Centro, const FVector& Meia, const FQuat& Giro)
{
	FSecaoGeo& S = SecaoDe(Mat);
	const FTransform Tt = Total();
	// Cada face: normal N e eixos A, B com A x B = N (mesma convencao da Grade).
	struct FBQGFace { FVector N, A, B; };
	const FBQGFace Faces[] = {
		{ FVector(1, 0, 0), FVector(0, 1, 0), FVector(0, 0, 1) },
		{ FVector(-1, 0, 0), FVector(0, 0, 1), FVector(0, 1, 0) },
		{ FVector(0, 1, 0), FVector(0, 0, 1), FVector(1, 0, 0) },
		{ FVector(0, -1, 0), FVector(1, 0, 0), FVector(0, 0, 1) },
		{ FVector(0, 0, 1), FVector(1, 0, 0), FVector(0, 1, 0) },
		{ FVector(0, 0, -1), FVector(0, 1, 0), FVector(1, 0, 0) },
	};
	for (const FBQGFace& F : Faces)
	{
		const int32 Inicio = S.V.Num();
		const FVector Nn = Tt.TransformVectorNoScale(Giro.RotateVector(F.N));
		for (int32 j = 0; j < 2; j++)
			for (int32 i = 0; i < 2; i++)
			{
				const FVector L = F.N * Meia + F.A * Meia * (2.f * i - 1.f) + F.B * Meia * (2.f * j - 1.f);
				S.V.Add(Tt.TransformPosition(Centro + Giro.RotateVector(L)));
				S.N.Add(Nn);
				S.UV.Add(FVector2D(static_cast<float>(i), static_cast<float>(j)));
			}
		Triangulos(S, Inicio, 1, 1);
	}
}

void FBuqueGeo::Placa(UMaterialInterface* Mat, const TArray<FVector2D>& Contorno, float Z0, float Z1)
{
	const int32 N = Contorno.Num();
	if (N < 3) return;
	FSecaoGeo& S = SecaoDe(Mat);
	const FTransform Tt = Total();
	FVector2D Meio(0.f, 0.f);
	for (const FVector2D& P : Contorno) Meio = Meio + P;
	Meio = Meio * (1.f / N);
	// Tampa de cima (+Z) e de baixo (-Z) em leque a partir do centro.
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		const float Zp = Lado == 0 ? Z1 : Z0;
		const FVector Nn = Tt.TransformVectorNoScale(FVector(0.f, 0.f, Lado == 0 ? 1.f : -1.f));
		const int32 Inicio = S.V.Num();
		S.V.Add(Tt.TransformPosition(FVector(Meio.X, Meio.Y, Zp)));
		S.N.Add(Nn);
		S.UV.Add(FVector2D(Meio.X * BQG_UV_CM, Meio.Y * BQG_UV_CM));
		for (const FVector2D& P : Contorno)
		{
			S.V.Add(Tt.TransformPosition(FVector(P.X, P.Y, Zp)));
			S.N.Add(Nn);
			S.UV.Add(FVector2D(P.X * BQG_UV_CM, P.Y * BQG_UV_CM));
		}
		for (int32 i = 0; i < N; i++)
		{
			const int32 A = Inicio + 1 + i, B = Inicio + 1 + (i + 1) % N;
			if (Lado == 0) S.T.Append({ Inicio, B, A });
			else S.T.Append({ Inicio, A, B });
		}
	}
	// Laterais com normal chapada (para fora: a direita de quem anda no sentido anti-horario).
	for (int32 i = 0; i < N; i++)
	{
		const FVector2D& P0 = Contorno[i];
		const FVector2D& P1 = Contorno[(i + 1) % N];
		const FVector2D D = P1 - P0;
		const FVector Nn = Tt.TransformVectorNoScale(FVector(D.Y, -D.X, 0.f).GetSafeNormal());
		const int32 Inicio = S.V.Num();
		const FVector Cantos[] = { FVector(P0.X, P0.Y, Z0), FVector(P1.X, P1.Y, Z0), FVector(P0.X, P0.Y, Z1), FVector(P1.X, P1.Y, Z1) };
		for (int32 c = 0; c < 4; c++)
		{
			S.V.Add(Tt.TransformPosition(Cantos[c]));
			S.N.Add(Nn);
			S.UV.Add(FVector2D(static_cast<float>(c % 2), static_cast<float>(c / 2)));
		}
		Triangulos(S, Inicio, 1, 1);
	}
}

void FBuqueGeo::Instancia(UStaticMesh* Malha, const FTransform& T)
{
	if (!Malha) return;
	FInstGeo In;
	In.Malha = Malha;
	In.Xf = T * Total();
	InstGeo.Add(In);
}

void FBuqueGeo::Juntar(const FBuqueGeo& Outra, const FTransform& T)
{
	for (const FSecaoGeo& O : Outra.SecoesGeo)
	{
		FSecaoGeo& S = SecaoDe(O.Mat);
		const int32 Inicio = S.V.Num();
		for (int32 i = 0; i < O.V.Num(); i++)
		{
			S.V.Add(T.TransformPosition(O.V[i]));
			S.N.Add(T.TransformVectorNoScale(O.N[i]));
			S.UV.Add(O.UV[i]);
		}
		for (int32 Indice : O.T) S.T.Add(Inicio + Indice);
	}
	for (const FInstGeo& O : Outra.InstGeo)
	{
		FInstGeo In;
		In.Malha = O.Malha;
		In.Xf = O.Xf * T;
		InstGeo.Add(In);
	}
}

float FBuqueGeo::MinimoNaDirecao(const FVector& Dir, float Folga, float ZMin, float ZMax) const
{
	float Menor = 1.e9f;
	for (const FSecaoGeo& S : SecoesGeo)
		for (const FVector& P : S.V)
			if (P.Z >= ZMin && P.Z <= ZMax) Menor = FMath::Min(Menor, static_cast<float>(FVector::DotProduct(P, Dir)));
	for (const FInstGeo& In : InstGeo)
	{
		const FVector P = In.Xf.GetLocation();
		if (P.Z >= ZMin && P.Z <= ZMax) Menor = FMath::Min(Menor, static_cast<float>(FVector::DotProduct(P, Dir)) - Folga);
	}
	return Menor;
}

void FBuqueGeo::Aplicar(UProceduralMeshComponent* P) const
{
	if (!P) return;
	P->ClearAllMeshSections();
	const TArray<FLinearColor> SemCor;
	const TArray<FProcMeshTangent> SemTangente;
	for (int32 i = 0; i < SecoesGeo.Num(); i++)
	{
		const FSecaoGeo& S = SecoesGeo[i];
		P->CreateMeshSection_LinearColor(i, S.V, S.T, S.N, S.UV, SemCor, SemTangente, false);
		P->SetMaterial(i, S.Mat);
	}
	// Hastes realistas: um componente de instancias por malha, filho de P (mesmo espaco), reaproveitado entre
	// recriacoes; os que ja existem sao esvaziados antes.
	const FName Marca(BQG_TAG_HASTES);
	TMap<UStaticMesh*, UInstancedStaticMeshComponent*> PorMalha;
	TArray<USceneComponent*> Filhos;
	P->GetChildrenComponents(false, Filhos);
	for (USceneComponent* Filho : Filhos)
	{
		UInstancedStaticMeshComponent* Ism = Cast<UInstancedStaticMeshComponent>(Filho);
		if (!Ism || !Ism->ComponentHasTag(Marca)) continue;
		Ism->ClearInstances();
		if (UStaticMesh* Malha = Ism->GetStaticMesh()) PorMalha.Add(Malha, Ism);
	}
	AActor* Dono = P->GetOwner();
	for (const FInstGeo& In : InstGeo)
	{
		if (!In.Malha) continue;
		UInstancedStaticMeshComponent* Ism = PorMalha.FindRef(In.Malha);
		if (!Ism && Dono)
		{
			Ism = HastesCorte::NovoGrupo(Dono, P, In.Malha, true, P->CastShadow != 0, false);
			if (!Ism) continue;
			Ism->ComponentTags.Add(Marca);
			// Nasce com a visibilidade do buque (o estudio pode estar escondido).
			Ism->SetVisibility(P->IsVisible());
			PorMalha.Add(In.Malha, Ism);
		}
		if (Ism) Ism->AddInstance(In.Xf);
	}
}

// ======================= partes do buque =======================

float BuqueComprimento(const FItemBuque& It) { return BQG_Forma(It.Forma).Comp; }
float BuqueRaioCabeca(const FItemBuque& It) { return BQG_Forma(It.Forma).Raio; }

void BuqueHaste(FBuqueGeo& G, AMundoFlor* M, const FItemBuque& It, float Theta, float Phi, int32 Semente)
{
	if (!M) return;
	FRandomStream R(Semente);
	const FBQGForma& F = BQG_Forma(It.Forma);
	const FString CorItem = It.CorHex;
	const float Th = FMath::DegreesToRadians(Theta), Ph = FMath::DegreesToRadians(Phi);
	const FVector Dir(FMath::Sin(Ph) * FMath::Cos(Th), FMath::Sin(Ph) * FMath::Sin(Th), FMath::Cos(Ph));
	const FQuat Q = FQuat::FindBetweenNormals(FVector::UpVector, Dir) * FQuat(FVector::UpVector, R.FRandRange(0.f, BQG_DOIS_PI));
	// Abaixo do amarrio o talo vai para o lado oposto, abrindo pouco e girando (espiral).
	const float PhB = Ph * BQG_ABRE_ABAIXO;
	const float ThB = Th + UE_PI + FMath::DegreesToRadians(BQG_ESPIRAL);
	const FVector Baixo = FVector(FMath::Sin(PhB) * FMath::Cos(ThB), FMath::Sin(PhB) * FMath::Sin(ThB), -FMath::Cos(PhB)) * BQG_ABAIXO;
	G.Xf = FTransform(Q);
	const FQuat QInv = Q.Inverse();
	const FVector BaixoLocal = QInv.RotateVector(Baixo);
	// Acima do amarrio o talo sobe mais em pe e curva para fora (Bezier cubica), chegando na cabeca na direcao Dir:
	// assim o buque fica alto e o papel pode ser um cone de verdade sem atravessar os talos.
	const float PhC = Ph * BQG_CURVA_TALO;
	const FVector DirC(FMath::Sin(PhC) * FMath::Cos(Th), FMath::Sin(PhC) * FMath::Sin(Th), FMath::Cos(PhC));
	const FVector P1 = DirC * (F.Comp * 0.4f), P2 = Dir * (F.Comp * 0.62f), P3 = Dir * F.Comp;
	TArray<FVector> Pts = { BaixoLocal, BaixoLocal * 0.5f };
	for (int32 i = 0; i <= BQG_PASSOS_TALO; i++)
	{
		const float T = static_cast<float>(i) / BQG_PASSOS_TALO;
		const float U1 = 1.f - T;
		const FVector B = P1 * (3.f * T * U1 * U1) + P2 * (3.f * T * T * U1) + P3 * (T * T * T);
		Pts.Add(QInv.RotateVector(B));
	}
	UMaterialInterface* Talo = BQG_Tom(M, BQG_VERDE_TALO, 1.f, 0.7f);
	// Cabeca realista (malha "cabeca_" do gerador, HastesCorte.h): o talo procedural vai ate onde a malha comeca
	// (Pescoco cm antes da ponta; nas folhagens, logo acima do amarrio) e a malha segue a corda ate a ponta.
	// Sem a malha (projeto sem importar), o desenho antigo abaixo.
	FRandomStream RV(Semente ^ 0x2F6B3D1);
	UStaticMesh* MalhaCab = HastesCorte::Cabeca(HastesCorte::IdPorForma(It.Forma, AMundoFlor::HexCor(It.CorHex)), HastesCorte::SortearVariante(RV, 0.12f));
	if (MalhaCab)
	{
		float Acima = 0.f;
		for (int32 k = BQG_PTS_ABAIXO; k + 1 < Pts.Num(); k++) Acima += static_cast<float>(FVector::Dist(Pts[k], Pts[k + 1]));
		float Falta = FMath::Max(0.f, FMath::Min(F.Pescoco, Acima - BQG_PESCOCO_MIN));
		int32 j = Pts.Num() - 1;
		FVector Inicio = Pts[j];
		while (j > BQG_PTS_ABAIXO)
		{
			const float Trecho = static_cast<float>(FVector::Dist(Pts[j], Pts[j - 1]));
			if (Trecho >= Falta)
			{
				Inicio = Pts[j] + (Pts[j - 1] - Pts[j]) * (Falta / FMath::Max(Trecho, KINDA_SMALL_NUMBER));
				break;
			}
			Falta -= Trecho;
			j--;
			Inicio = Pts[j];
		}
		TArray<FVector> TaloPts;
		for (int32 k = 0; k < j; k++) TaloPts.Add(Pts[k]);
		TaloPts.Add(Inicio);
		G.Tubo(Talo, TaloPts, F.RaioTalo * 0.9f, F.RaioTalo, 6);
		const FVector Ponta = Pts.Last();
		const float Corda = static_cast<float>(FVector::Dist(Inicio, Ponta));
		const FVector Eixo = Corda > KINDA_SMALL_NUMBER ? (Ponta - Inicio) / Corda : FVector::UpVector;
		const float Esc = FMath::Clamp(Corda / F.Pescoco, 0.8f, 1.15f);
		const FQuat QCab = FQuat::FindBetweenNormals(FVector::UpVector, Eixo) * FQuat(FVector::UpVector, RV.FRandRange(0.f, BQG_DOIS_PI));
		G.Instancia(MalhaCab, FTransform(QCab, Inicio, FVector(Esc)));
		G.Xf = FTransform::Identity;
		return;
	}
	G.Tubo(Talo, Pts, F.RaioTalo * 0.9f, F.RaioTalo, 6);
	const FVector Cab(0.f, 0.f, F.Comp);
	const FString Forma = It.Forma;
	if (Forma == TEXT("girassol")) BQG_Girassol(G, M, CorItem, Cab, R);
	else if (Forma == TEXT("gerbera")) BQG_Gerbera(G, M, CorItem, Cab, R);
	else if (Forma == TEXT("lirio")) BQG_Lirio(G, M, CorItem, Cab, R);
	else if (Forma == TEXT("lisianthus")) BQG_Lisianthus(G, M, CorItem, Cab, R);
	else if (Forma == TEXT("alstroemeria")) BQG_Alstroemeria(G, M, CorItem, Cab, R);
	else if (Forma == TEXT("tulipa")) BQG_Tulipa(G, M, CorItem, Cab, R);
	else if (Forma == TEXT("crisantemo")) BQG_Crisantemo(G, M, CorItem, Cab, R);
	else if (Forma == TEXT("cravo")) BQG_Cravo(G, M, CorItem, Cab, R);
	else if (Forma == TEXT("eucalipto")) BQG_Eucalipto(G, M, CorItem, F.Comp, R);
	else if (Forma == TEXT("gipsofila")) BQG_Gipsofila(G, M, CorItem, F.Comp, R);
	else if (Forma == TEXT("aspargo")) BQG_Aspargo(G, M, CorItem, F.Comp, R);
	else if (Forma == TEXT("ruscus")) BQG_Ruscus(G, M, CorItem, F.Comp, R);
	else if (Forma == TEXT("solidago")) BQG_Solidago(G, M, CorItem, F.Comp, R);
	else BQG_Rosa(G, M, CorItem, Cab, R);
	G.Xf = FTransform::Identity;
}

void BuquePapel(FBuqueGeo& G, UMaterialInterface* Mat, UMaterialInterface* MatB, float RaioTopo, float AlturaTopo, int32 Semente,
	const TArray<float>* Envelope)
{
	FRandomStream R(Semente);
	G.Xf = FTransform::Identity;
	if (!MatB) MatB = Mat;
	// O raio depende so da altura (o mesmo perfil para todas as folhas, cada camada um pouco mais larga): a saia da
	// frente fica justa nos talos e as folhas de tras abrem em leque atras da cupula de flores.
	const float AlturaRef = FMath::Max(AlturaTopo + 4.f, 6.f);
	const float H = AlturaTopo;
	struct FBQGFolhaPapel
	{
		float Centro;     // angulo do meio da folha (rad; 0 = atras, pi = frente)
		float Meia;       // metade do angulo que a folha cobre (rad)
		float Topo;       // altura da ponta de cima (cm)
		float Ponta;      // 0 borda reta .. 1 folha dobrada na diagonal (ponta no meio)
		int32 Camada;     // 0 = por dentro
		bool bTomB;
	};
	const FBQGFolhaPapel Folhas[] = {
		{ 0.f, 1.1f, H + 10.f, 1.f, 0, false },
		{ 1.05f, 0.95f, H + 7.f, 0.85f, 1, true },
		{ -1.05f, 0.95f, H + 6.f, 0.85f, 1, true },
		{ 2.05f, 0.9f, H + 3.f, 0.55f, 2, false },
		{ -2.05f, 0.9f, H + 2.5f, 0.55f, 2, false },
		{ UE_PI, 1.f, H * 0.85f, 0.35f, 3, true },
	};
	for (const FBQGFolhaPapel& F : Folhas)
	{
		const float Fase = R.FRandRange(0.f, BQG_DOIS_PI);
		const float Centro = F.Centro + R.FRandRange(-0.12f, 0.12f);
		const float Topo = FMath::Max(F.Topo + R.FRandRange(-1.5f, 1.5f), 5.f);
		const float Baixo = BQG_PAPEL_BAIXO + R.FRandRange(-1.5f, 1.f);
		const float KCamada = 1.f + BQG_PAPEL_CAMADA * F.Camada;
		const float KCintura = 1.f + BQG_PAPEL_CAMADA * 0.4f * F.Camada;
		const FVector2D EscalaUV(F.Meia * RaioTopo / 15.f, (Topo - Baixo) / 30.f);
		G.Grade(F.bTomB ? MatB : Mat, BQG_PAPEL_NU, BQG_PAPEL_NV, [&](float Su, float Sv)
		{
			const float S = Su * 2.f - 1.f;
			const float A = Centro + S * F.Meia;
			// Borda de cima: ponta no meio (folha dobrada na diagonal), cantos mais baixos e uma ondinha.
			const float Borda = FMath::Max(Topo * (1.f - F.Ponta * BQG_PAPEL_PONTA * FMath::Sqrt(S * S + 0.01f)) * (1.f - 0.1f * FMath::Pow(FMath::Abs(S), 4.f))
				+ 0.7f * FMath::Sin(3.1f * S + Fase), 4.f);
			const float Zp = FMath::Lerp(Baixo, Borda, Sv);
			// Perfil: fecha no amarrio (cintura), abre embaixo um pouco e em cima como um funil que continua abrindo.
			float R0 = BQG_CINTURA;
			if (Zp < 0.f) R0 = FMath::Lerp(BQG_CINTURA, BQG_PAPEL_RAIO_BAIXO, Zp / BQG_PAPEL_BAIXO);
			else
			{
				const float X = Zp / AlturaRef;
				R0 = X <= 1.f ? BQG_CINTURA + (RaioTopo - BQG_CINTURA) * FMath::Pow(X, 1.5f)
					: RaioTopo + (RaioTopo - BQG_CINTURA) * 1.2f * (X - 1.f);
			}
			// Nunca por dentro das hastes: o papel abre o quanto for preciso para cobrir talos e folhagens daquela altura.
			if (Envelope && Envelope->Num() > 0 && Zp > 0.f)
			{
				const int32 Faixa = FMath::Clamp(FMath::FloorToInt32(Zp), 0, Envelope->Num() - 1);
				R0 = FMath::Max(R0, (*Envelope)[Faixa] * BQG_ENV_FOLGA + BQG_ENV_MARGEM);
			}
			// Camadas: cada folha por fora da anterior; no amarrio a fita aperta todas juntas.
			const float Aperto = FMath::SmoothStep(1.5f, 7.f, FMath::Abs(Zp));
			float Rr = R0 * FMath::Lerp(KCintura, KCamada, Aperto);
			// Dobras: muitas e miudas perto do amarrio (o papel franzido), poucas e largas em cima.
			const float Sobe = FMath::SmoothStep(0.f, 14.f, Zp);
			const float Ondas = FMath::Lerp(BQG_DOBRAS_AMARRIO, BQG_DOBRAS_TOPO, Sobe);
			const float Amp = Zp >= 0.f ? FMath::Lerp(0.35f, 0.1f * R0, Sobe) : 0.3f;
			Rr += Amp * FMath::Sin(Ondas * UE_PI * S + Fase) * Aperto;
			// Bordas da folha viram para fora e a borda de cima abre (aba).
			const float Lateral = FMath::Max(0.f, (FMath::Abs(S) - 0.75f) / 0.25f);
			Rr += 0.16f * R0 * Lateral * Lateral * Sobe;
			Rr += 0.12f * R0 * FMath::Pow(Sv, 4.f) * Sobe;
			return FVector(Rr * FMath::Cos(A), Rr * FMath::Sin(A), Zp);
		}, false, EscalaUV);
	}
}

void BuqueLaco(FBuqueGeo& G, UMaterialInterface* Mat)
{
	G.Xf = FTransform::Identity;
	// Raio da fita: por fora das folhas apertadas no amarrio.
	const float Rb = BQG_CINTURA * (1.f + BQG_PAPEL_CAMADA * 0.4f * 3.f) + 0.45f;
	const FVector Cima = FVector::UpVector;
	const FVector Lado = FVector::RightVector;
	const FVector Frente(-1.f, 0.f, 0.f);
	TArray<FVector> Pts, Lados;
	TArray<float> Largs;
	// Duas voltas em espiral no amarrio.
	for (int32 i = 0; i <= 48; i++)
	{
		const float T = i / 48.f;
		const float A = UE_PI + BQG_DOIS_PI * 2.f * T;
		Pts.Add(FVector(Rb * FMath::Cos(A), Rb * FMath::Sin(A), -0.7f + 1.4f * T));
		Lados.Add(Cima);
		Largs.Add(BQG_FITA_LARG * 0.85f);
	}
	G.FitaLarga(Mat, Pts, Lados, Largs, 0.1f);
	// No: uma volta curta em pe, na frente, apertando o meio das alcas.
	const FVector K = Frente * (Rb + 0.75f) + Cima * 0.2f;
	Pts.Reset();
	Lados.Reset();
	Largs.Reset();
	for (int32 i = 0; i <= 16; i++)
	{
		const float A = BQG_DOIS_PI * i / 16.f;
		Pts.Add(K + Frente * (0.75f * FMath::Cos(A)) + Cima * (0.95f * FMath::Sin(A)));
		Lados.Add(Lado);
		Largs.Add(BQG_FITA_LARG * 0.62f);
	}
	G.FitaLarga(Mat, Pts, Lados, Largs, 0.f);
	for (float S : { -1.f, 1.f })
	{
		// Alca: a fita sai do no para o lado, vira na ponta e volta por tras (a face larga olha para a frente).
		const float Incl = FMath::DegreesToRadians(BQG_LACO_INCLINA);
		const FVector Eixo = Lado * (S * FMath::Cos(Incl)) + Cima * FMath::Sin(Incl);
		const FVector Larg = (Cima * FMath::Cos(Incl) - Lado * (S * FMath::Sin(Incl))).GetSafeNormal();
		Pts.Reset();
		Lados.Reset();
		Largs.Reset();
		const int32 NA = 28;
		for (int32 i = 0; i <= NA; i++)
		{
			const float T = static_cast<float>(i) / NA;
			const float A = BQG_DOIS_PI * T;
			const float Ao = 0.5f * BQG_LACO_COMP * (1.f - FMath::Cos(A));
			// A camada da frente fica mais perto de quem olha; a alca cai um pouco na ponta.
			const FVector P = K + Eixo * Ao + Frente * (0.5f * BQG_LACO_FUNDO * FMath::Sin(A)) - Cima * (0.5f * FMath::Sin(UE_PI * Ao / BQG_LACO_COMP));
			Pts.Add(P);
			Lados.Add(Larg);
			const float Aperto = FMath::Min(1.f, Ao / (0.3f * BQG_LACO_COMP));
			Largs.Add(BQG_FITA_LARG * (0.35f + 0.65f * FMath::Sin(0.5f * UE_PI * Aperto)));
		}
		G.FitaLarga(Mat, Pts, Lados, Largs, 0.3f);
		// Ponta: cai do no em leve S, girando um pouco, com corte em V.
		Pts.Reset();
		Lados.Reset();
		Largs.Reset();
		const float Comp = S > 0.f ? BQG_PONTA_COMP : BQG_PONTA_COMP * 0.82f;
		const int32 NP = 14;
		for (int32 i = 0; i <= NP; i++)
		{
			const float T = static_cast<float>(i) / NP;
			const FVector P = K + Lado * (S * (0.3f + 2.2f * T + 0.7f * FMath::Sin(UE_PI * T))) - Cima * (Comp * T + 0.4f)
				+ Frente * (0.4f + 0.7f * FMath::Sin(UE_PI * T * 1.2f));
			const float Torce = S * 0.6f * T;
			Pts.Add(P);
			Lados.Add(Lado * FMath::Cos(Torce) + Frente * FMath::Sin(Torce));
			Largs.Add(BQG_FITA_LARG);
		}
		G.FitaLarga(Mat, Pts, Lados, Largs, 0.12f, BQG_FITA_LARG * 0.5f);
	}
}

void BuqueAmarrio(FBuqueGeo& G, UMaterialInterface* Mat)
{
	G.Xf = FTransform::Identity;
	TArray<FVector> Pts;
	// Tres voltas de barbante em espiral no amarrio.
	for (int32 i = 0; i <= 48; i++)
	{
		const float A = BQG_DOIS_PI * 3.f * i / 48.f;
		Pts.Add(FVector(2.3f * FMath::Cos(A), 2.3f * FMath::Sin(A), -0.6f + 1.2f * i / 48.f));
	}
	G.Tubo(Mat, Pts, 0.22f, 0.22f, 4);
}

namespace
{
	// As 6 folhas do embrulho (mesma tabela de BuquePapel, sem o sorteio): angulo do meio, meia abertura, altura extra
	// sobre H (ou fracao de H na saia da frente) e quanto a borda desce para os cantos.
	struct FBQGFolhaRef { float Centro, Meia, TopoExtra, TopoFracao, Ponta; };
	const FBQGFolhaRef BQG_FOLHAS_REF[] = {
		{ 0.f, 1.1f, 10.f, 1.f, 1.f }, { 1.05f, 0.95f, 7.f, 1.f, 0.85f }, { -1.05f, 0.95f, 6.f, 1.f, 0.85f },
		{ 2.05f, 0.9f, 3.f, 1.f, 0.55f }, { -2.05f, 0.9f, 2.5f, 1.f, 0.55f }, { UE_PI, 1.f, 0.f, 0.85f, 0.35f },
	};

	/** Altura da borda do papel (cm acima do amarrio) no angulo A: a maior entre as folhas que cobrem esse angulo. */
	float BQG_TopoPapel(float A, float H)
	{
		float Topo = 0.f;
		for (const FBQGFolhaRef& F : BQG_FOLHAS_REF)
		{
			const float D = FMath::UnwindRadians(A - F.Centro);
			const float S = D / F.Meia;
			if (FMath::Abs(S) > 1.f) continue;
			const float T = (H * F.TopoFracao + F.TopoExtra) * (1.f - F.Ponta * BQG_PAPEL_PONTA * FMath::Sqrt(S * S + 0.01f)) * (1.f - 0.1f * FMath::Pow(FMath::Abs(S), 4.f));
			Topo = FMath::Max(Topo, T);
		}
		return Topo;
	}

	/** Raio livre por dentro do papel na altura Z (folha de dentro, ja descontando as dobras). */
	float BQG_RaioDentroPapel(float Z, float RaioTopo, float AlturaTopo)
	{
		const float AlturaRef = FMath::Max(AlturaTopo + 4.f, 6.f);
		const float X = FMath::Max(Z, 0.f) / AlturaRef;
		const float R0 = X <= 1.f ? BQG_CINTURA + (RaioTopo - BQG_CINTURA) * FMath::Pow(X, 1.5f) : RaioTopo + (RaioTopo - BQG_CINTURA) * 1.2f * (X - 1.f);
		return R0 * 0.88f - 0.6f;
	}

	/** Algum ponto da malha (pontos extremos de HastesPontos.h) fica por fora do papel, abaixo da borda? */
	bool BQG_Vaza(const TArray<FVector3f>& Pts, const FTransform& Xf, float RaioTopo, float AlturaTopo)
	{
		for (const FVector3f& Q : Pts)
			for (int32 Lado = 0; Lado < 2; Lado++)
			{
				const FVector P = Xf.TransformPosition(FVector(Q.X, Lado ? -Q.Y : Q.Y, Q.Z));
				if (P.Z < BQG_ENV_Z0) continue;
				const float Ang = FMath::Atan2(static_cast<float>(P.Y), static_cast<float>(P.X));
				if (static_cast<float>(P.Z) > BQG_TopoPapel(Ang, AlturaTopo) - 1.f) continue;   // acima da borda: aparece por cima, ok
				if (static_cast<float>(FVector2D(P.X, P.Y).Size()) > BQG_RaioDentroPapel(static_cast<float>(P.Z), RaioTopo, AlturaTopo)) return true;
			}
		return false;
	}

	/**
	 * Florista de verdade arruma as hastes por dentro do embrulho: cada cabeca/ramo que atravessaria o papel abaixo da
	 * borda fica mais em pe (gira em volta da propria base, entao continua ligado ao talo) e, se ainda precisar,
	 * mais fechado no proprio eixo (folhas e petalas mais juntas, mesmo comprimento).
	 */
	void BQG_EncaixarNoPapel(FBuqueGeo& G, float RaioTopo, float AlturaTopo)
	{
		static const float Giros[] = { 0.f, 8.f, 16.f, 24.f, 32.f, 42.f, 54.f, 70.f, 90.f };
		static const float Apertos[] = { 1.f, 0.85f, 0.72f, 0.6f, 0.5f };
		for (FBuqueGeo::FInstGeo& In : G.InstanciasEditaveis())
		{
			if (!In.Malha) continue;
			const TArray<FVector3f>* Pts = HastesPontos(In.Malha->GetName());
			if (!Pts || !BQG_Vaza(*Pts, In.Xf, RaioTopo, AlturaTopo)) continue;
			const FTransform Original = In.Xf;
			const FVector Base = Original.GetLocation();
			const FVector EixoHaste = Original.GetRotation().GetUpVector();
			FVector EixoGiro = FVector::CrossProduct(EixoHaste, FVector::UpVector);
			const float MaxGiro = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(EixoHaste.Z), -1.f, 1.f)));
			const bool bPodeGirar = EixoGiro.Normalize();
			bool bCabe = false;
			for (const float GiroGraus : Giros)
			{
				const float Giro = bPodeGirar ? FMath::Min(GiroGraus, MaxGiro) : 0.f;
				const FTransform EmPe = FTransform(-Base) * FTransform(FQuat(EixoGiro, FMath::DegreesToRadians(Giro))) * FTransform(Base);
				for (const float K : Apertos)
				{
					In.Xf = FTransform(FQuat::Identity, FVector::ZeroVector, FVector(K, K, 1.f)) * Original * EmPe;
					if (!BQG_Vaza(*Pts, In.Xf, RaioTopo, AlturaTopo)) { bCabe = true; break; }
				}
				if (bCabe || Giro >= MaxGiro) break;
			}
		}
	}
}

void BuqueMontarGeo(FBuqueGeo& G, AMundoFlor* M, const TArray<FHasteBuque>& Hastes, int32 Papel, int32 Laco, int32 Semente)
{
	if (!M) return;
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	float MaxLat = 0.f, SomaZ = 0.f;
	int32 NFora = 0;
	for (const FHasteBuque& H : Hastes)
	{
		if (!Cat.IsValidIndex(H.Item)) continue;
		const FItemBuque& It = Cat[H.Item];
		const float L = BuqueComprimento(It);
		const float Ph = FMath::DegreesToRadians(H.Phi);
		MaxLat = FMath::Max(MaxLat, L * FMath::Sin(Ph));
		if (H.Phi > 25.f)
		{
			SomaZ += L * FMath::Cos(Ph);
			NFora++;
		}
		BuqueHaste(G, M, It, H.Theta, H.Phi, H.Semente);
	}
	if (Cat.IsValidIndex(Papel))
	{
		const FItemBuque& Pp = Cat[Papel];
		const float RaioTopo = FMath::Clamp(MaxLat + 3.5f, 14.f, 36.f);
		const float Altura = NFora > 0 ? FMath::Clamp(SomaZ / NFora + 1.f, 10.f, 26.f) : 14.f;
		BQG_EncaixarNoPapel(G, RaioTopo, Altura);
		BuquePapel(G, BuqueMatPapel(M, Pp), BuqueMatPapel(M, Pp, BQG_TOM_FOLHA_B), RaioTopo, Altura, Semente);
	}
	if (Cat.IsValidIndex(Laco))
	{
		const FItemBuque& Fi = Cat[Laco];
		const bool bJuta = FCString::Strcmp(Fi.Id, TEXT("fita_juta")) == 0;
		BuqueLaco(G, M->Cor(Fi.CorHex, bJuta ? 1.f : 0.3f));
	}
	else if (Hastes.Num() > 0)
	{
		BuqueAmarrio(G, M->Cor(TEXT("#b8925f"), 1.f));
	}
	G.Xf = FTransform::Identity;
}

void BuqueHastesEnfeite(TArray<FHasteBuque>& Saida, const TArray<FString>& Flores, const TArray<FString>& Folhagens, int32 NFlores, int32 Semente,
	float PhiMax)
{
	// Mesma filotaxia da montagem (ABuques::PosicaoEspiral): cada flor 137,5 graus da anterior e um pouco mais para
	// fora, a primeira no centro; folhagem na borda, intercalada.
	FRandomStream R(Semente);
	Saida.Reset();
	for (int32 k = 0; k < NFlores && Flores.Num() > 0; k++)
	{
		FHasteBuque H;
		H.Item = IndiceItemBuque(k == 0 ? Flores[0] : Flores[R.RandHelper(Flores.Num())]);
		H.Theta = FMath::Fmod(180.f + k * 137.508f + R.FRandRange(-8.f, 8.f), 360.f);
		H.Phi = PhiMax * FMath::Sqrt((k + 0.35f) / (NFlores + 0.35f));
		H.Semente = Semente * 31 + k * 7;
		if (H.Item != INDEX_NONE) Saida.Add(H);
	}
	const int32 NFolhas = Folhagens.Num() > 0 ? FMath::Max(3, NFlores / 2 + 1) : 0;
	for (int32 j = 0; j < NFolhas; j++)
	{
		FHasteBuque H;
		H.Item = IndiceItemBuque(Folhagens[j % Folhagens.Num()]);
		H.Theta = FMath::Fmod(180.f + 68.75f + j * 137.508f, 360.f);
		H.Phi = PhiMax + 6.f + 5.f * FMath::Sin(j * 1.7f);
		H.Semente = Semente * 17 + j * 5 + 3;
		if (H.Item != INDEX_NONE) Saida.Add(H);
	}
}

UMaterialInterface* BuqueMatPapel(AMundoFlor* M, const FItemBuque& Papel, float Tom)
{
	if (!M) return nullptr;
	const FBQGTipoPapel& Tp = BQG_TipoPapel(Papel.Id);
	FLinearColor C = AMundoFlor::HexCor(Papel.CorHex) * Tom;
	C.R = FMath::Clamp(C.R, 0.f, 1.f);
	C.G = FMath::Clamp(C.G, 0.f, 1.f);
	C.B = FMath::Clamp(C.B, 0.f, 1.f);
	C.A = 1.f;
	// Cache fraco: o material dinamico vive enquanto algum componente usa; o dono (Outer) e o mundo desta partida.
	static TMap<FString, TWeakObjectPtr<UMaterialInstanceDynamic>> Cache;
	const FString Chave = FString::Printf(TEXT("%s|%.3f"), Papel.Id, Tom);
	if (const TWeakObjectPtr<UMaterialInstanceDynamic>* Achado = Cache.Find(Chave))
		if (Achado->IsValid() && Achado->Get()->GetOuter() == M) return Achado->Get();
	UMaterialInterface* Pai = M->MaterialPorNome(Tp.bCelofane ? TEXT("M_Celofane") : TEXT("M_PapelBuque"));
	if (!Pai) return Tp.bCelofane ? M->Filme(Papel.CorHex, BQG_CELOFANE_OPACO) : M->CorL(C, Tp.Rugosidade);
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Pai, M);
	if (!D) return M->CorL(C, Tp.Rugosidade);
	D->SetVectorParameterValue(TEXT("Cor"), C);
	D->SetScalarParameterValue(TEXT("Rugosidade"), Tp.Rugosidade);
	D->SetScalarParameterValue(TEXT("Brilho"), Tp.Brilho);
	if (Tp.bCelofane) D->SetScalarParameterValue(TEXT("Opacidade"), BQG_CELOFANE_OPACO * 0.6f);
	else D->SetScalarParameterValue(TEXT("Transmissao"), Tp.Transmissao);
	Cache.Add(Chave, D);
	return D;
}

// ======================= objetos da bancada de florista =======================

FQuat GeoGiro(const FVector& EixoX, const FVector& EixoY)
{
	const FVector X = EixoX.GetSafeNormal();
	const FVector Z = FVector::CrossProduct(X, EixoY).GetSafeNormal();
	const FVector Y = FVector::CrossProduct(Z, X);
	return FMatrix(X, Y, Z, FVector::ZeroVector).ToQuat();
}

void ObjCarretel(FBuqueGeo& G, UMaterialInterface* Disco, UMaterialInterface* Fita, const FTransform& T, float RaioDisco, float Largura,
	float RaioFita, float Ponta, int32 Semente)
{
	FRandomStream R(Semente);
	G.Xf = T;
	const float H = Largura * 0.5f, E = BQG_CARRETEL_DISCO, Furo = BQG_CARRETEL_FURO;
	// Discos com borda (um de cada lado) e a fita enrolada entre eles.
	G.Torno(Disco, { FVector2D(Furo, -H - E), FVector2D(RaioDisco, -H - E), FVector2D(RaioDisco, -H), FVector2D(Furo, -H), FVector2D(Furo, -H - E) }, 20, 30.f);
	G.Torno(Disco, { FVector2D(Furo, H), FVector2D(RaioDisco, H), FVector2D(RaioDisco, H + E), FVector2D(Furo, H + E), FVector2D(Furo, H) }, 20, 30.f);
	G.Torno(Fita, { FVector2D(RaioFita, -H), FVector2D(RaioFita, H) }, 20);
	// Ponta: sai da frente do rolo (um pouco abaixo do meio), desce com leve barriga e a ponta vira para a frente.
	if (Ponta < 0.5f)
	{
		G.Xf = FTransform::Identity;
		return;
	}
	TArray<FVector> Pts, Lados;
	TArray<float> Largs;
	const float A0 = FMath::DegreesToRadians(-12.f);
	const FVector Saida(RaioFita * FMath::Cos(A0), RaioFita * FMath::Sin(A0), 0.f);
	const float Barriga = R.FRandRange(0.3f, 0.9f), Vira = R.FRandRange(0.6f, 1.6f);
	const int32 N = 10;
	for (int32 i = 0; i <= N; i++)
	{
		const float U = static_cast<float>(i) / N;
		Pts.Add(Saida + FVector(Barriga * FMath::Sin(UE_PI * U) + Vira * U * U * U, -Ponta * U, R.FRandRange(-0.05f, 0.05f)));
		Lados.Add(FVector(0.f, 0.f, 1.f));
		Largs.Add(Largura * 0.95f);
	}
	G.FitaLarga(Fita, Pts, Lados, Largs, 0.08f, Largura * 0.35f);
	G.Xf = FTransform::Identity;
}

void ObjRoloPapel(FBuqueGeo& G, UMaterialInterface* Papel, UMaterialInterface* Lateral, UMaterialInterface* Tubo, UMaterialInterface* Serra,
	const FTransform& T, float Largura, float Raio, float Caimento, int32 Semente)
{
	FRandomStream R(Semente);
	G.Xf = T;
	const float H = Largura * 0.5f;
	const float RTubo = BQG_ROLO_TUBO;
	// Rolo: superficie de papel e laterais em aneis (as camadas enroladas aparecem de lado).
	G.Torno(Papel, { FVector2D(Raio, -H), FVector2D(Raio, H) }, 28);
	const int32 Aneis = 4;
	for (int32 k = 0; k < Aneis; k++)
	{
		const float R0 = FMath::Lerp(RTubo, Raio, static_cast<float>(k) / Aneis);
		const float R1 = FMath::Lerp(RTubo, Raio, static_cast<float>(k + 1) / Aneis);
		UMaterialInterface* Mat = (k % 2) ? Papel : Lateral;
		G.Torno(Mat, { FVector2D(R1, H), FVector2D(R0, H) }, 28);
		G.Torno(Mat, { FVector2D(R0, -H), FVector2D(R1, -H) }, 28);
	}
	// Tubo de papelao passando um pouco de cada lado.
	const float Sobra = 0.6f, RIn = RTubo - 0.35f;
	G.Torno(Tubo, { FVector2D(RIn, -H - Sobra), FVector2D(RTubo, -H - Sobra), FVector2D(RTubo, H + Sobra), FVector2D(RIn, H + Sobra), FVector2D(RIn, -H - Sobra) }, 16, 30.f);
	// Serrinha de corte na frente, um pouco abaixo do rolo.
	const FVector2D Serrinha(Raio + 1.4f, -Raio - 0.9f);
	G.Caixa(Serra, FVector(Serrinha.X + 0.2f, Serrinha.Y - 0.5f, 0.f), FVector(0.12f, 0.8f, H + 1.2f));
	// Caminho da folha no plano XY: desenrola por baixo do rolo, passa pela serrinha e cai.
	TArray<FVector2D> Cam;
	const FVector2D P0(0.f, -Raio);
	const FVector2D Ctrl(Raio * 0.9f, -Raio - 0.1f);
	const FVector2D P1 = Serrinha + FVector2D(0.15f, 0.25f);
	for (int32 i = 0; i <= 5; i++)
	{
		const float U = i / 5.f;
		const float Um = 1.f - U;
		Cam.Add(P0 * (Um * Um) + Ctrl * (2.f * U * Um) + P1 * (U * U));
	}
	// Cai com a rigidez do papel (sai um pouco para a frente e vai ficando a prumo) e a ponta enrola para a frente
	// (memoria do rolo).
	const int32 NQ = 18;
	const float Passo = Caimento / NQ;
	const float Curl = R.FRandRange(BQG_ROLO_CURL * 0.75f, BQG_ROLO_CURL);
	FVector2D P = P1;
	for (int32 i = 1; i <= NQ; i++)
	{
		const float U = static_cast<float>(i) / NQ;
		const float Ang = FMath::DegreesToRadians(-62.f - 28.f * FMath::SmoothStep(0.f, 0.45f, U) + Curl * FMath::Pow(FMath::SmoothStep(0.55f, 1.f, U), 1.4f));
		P = P + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Passo;
		Cam.Add(P);
	}
	const int32 NC = Cam.Num();
	const int32 NL = BQG_ROLO_DENTES * 2;
	const float Fase = R.FRandRange(0.f, BQG_DOIS_PI);
	const float Wf = Largura * 0.985f;
	G.Grade(Papel, NC - 1, NL, [&](float Su, float Sv)
	{
		const int32 k = FMath::Clamp(FMath::RoundToInt(Su * (NC - 1)), 0, NC - 1);
		const int32 j = FMath::RoundToInt(Sv * NL);
		const float Zl = (Sv - 0.5f) * Wf;
		// Abaixo da serrinha a folha ondula de leve na largura (mais na ponta).
		const float Desce = FMath::Clamp(static_cast<float>(P1.Y - Cam[k].Y) / FMath::Max(Caimento, 1.f), 0.f, 1.f);
		FVector2D Q = Cam[k];
		Q.X += 0.8f * Desce * FMath::Sin(Zl * 0.19f + Fase) + 0.3f * Desce * FMath::Sin(Zl * 0.47f + 2.f * Fase);
		// O meio da folha estufa para a frente e um dos lados cai um pouco mais (papel nunca pende reto).
		const float Meio = Sv * 2.f - 1.f;
		Q.X += 1.4f * Desce * (1.f - Meio * Meio);
		Q.Y -= 0.9f * Desce * Meio;
		// Ponta serrilhada: a ultima linha sobe e desce em dentes (corte na serrinha).
		if (k == NC - 1 && (j % 2) == 1)
		{
			const FVector2D Volta = (Cam[NC - 2] - Cam[NC - 1]).GetSafeNormal();
			Q = Q + Volta * BQG_ROLO_DENTE;
		}
		return FVector(Q.X, Q.Y, Zl);
	}, false, FVector2D(Caimento / 40.f, Largura / 40.f));
	G.Xf = FTransform::Identity;
}

namespace
{
	/** Lamina chata: fio reto em Y 0 (de X0 a Comp), costas curvas (Larg na base) e ponta com Pontudo (0 redonda). */
	void BQG_Lamina(TArray<FVector2D>& Saida, float X0, float Comp, float Larg, float Curva, float Pontudo)
	{
		Saida.Reset();
		const int32 N = 8;
		for (int32 i = 0; i <= N; i++)
		{
			const float U = static_cast<float>(i) / N;
			Saida.Add(FVector2D(FMath::Lerp(X0, Comp, U), -Curva * FMath::Sin(UE_PI * U) * 0.5f));
		}
		for (int32 i = N; i >= 0; i--)
		{
			const float U = static_cast<float>(i) / N;
			const float W = Larg * (1.f - FMath::Pow(U, 1.6f + 2.f * Pontudo)) + 0.12f;
			Saida.Add(FVector2D(FMath::Lerp(X0, Comp, U), W - Curva * FMath::Sin(UE_PI * U) * 0.5f));
		}
	}

	/** Espelha um contorno em Y (inverte a ordem para continuar anti-horario). */
	void BQG_Espelhar(TArray<FVector2D>& C)
	{
		TArray<FVector2D> Novo;
		for (int32 i = C.Num() - 1; i >= 0; i--) Novo.Add(FVector2D(C[i].X, -C[i].Y));
		C = Novo;
	}

	/** Gira um contorno em volta da origem (rad). */
	void BQG_Girar(TArray<FVector2D>& C, float Ang)
	{
		const float Ca = FMath::Cos(Ang), Sa = FMath::Sin(Ang);
		for (FVector2D& P : C) P = FVector2D(P.X * Ca - P.Y * Sa, P.X * Sa + P.Y * Ca);
	}

	/** Pontos de uma elipse no plano XY (fechada: o ultimo repete o primeiro), girada de Ang em volta do centro. */
	void BQG_Elipse(TArray<FVector>& Saida, const FVector& Centro, float RA, float RB, float Ang, int32 N)
	{
		Saida.Reset();
		const float Ca = FMath::Cos(Ang), Sa = FMath::Sin(Ang);
		for (int32 i = 0; i <= N; i++)
		{
			const float A = BQG_DOIS_PI * i / N;
			const float Ex = RA * FMath::Cos(A), Ey = RB * FMath::Sin(A);
			Saida.Add(Centro + FVector(Ex * Ca - Ey * Sa, Ex * Sa + Ey * Ca, 0.f));
		}
	}

	FVector BQG_Rot2(const FVector& V, float Ang)
	{
		const float Ca = FMath::Cos(Ang), Sa = FMath::Sin(Ang);
		return FVector(V.X * Ca - V.Y * Sa, V.X * Sa + V.Y * Ca, V.Z);
	}
}

void ObjTesoura(FBuqueGeo& G, UMaterialInterface* Lamina, UMaterialInterface* Cabo, const FTransform& T, float Abertura, bool bFlorista)
{
	G.Xf = T;
	const float Meio = FMath::DegreesToRadians(Abertura) * 0.5f;
	const float Comp = bFlorista ? 6.f : 10.f, Larg = bFlorista ? 1.5f : 0.95f;
	const float Esp = 0.18f;
	const float ZCabo = bFlorista ? 0.5f : 0.4f, RCabo = bFlorista ? 0.5f : 0.32f;
	const float Z0 = ZCabo - 0.2f;
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		// Lamina de cima abre para +Y, a de baixo e espelhada e abre para -Y.
		const float Sinal = Lado == 0 ? 1.f : -1.f;
		TArray<FVector2D> C;
		BQG_Lamina(C, -1.2f, Comp, Larg, bFlorista ? 0.f : 0.15f, bFlorista ? 0.2f : 0.6f);
		if (Lado == 1) BQG_Espelhar(C);
		BQG_Girar(C, Sinal * Meio);
		const float Zb = Z0 + (Lado == 0 ? Esp + 0.02f : 0.f);
		G.Placa(Lamina, C, Zb, Zb + Esp);
		// Cabo: haste do pino ate a argola, do lado oposto da lamina (as duas se cruzam no pino).
		const FVector CentroArgola = BQG_Rot2(FVector(bFlorista ? -5.2f : -5.6f, -Sinal * (bFlorista ? 2.4f : 1.9f), ZCabo), Sinal * Meio);
		const FVector Raiz = BQG_Rot2(FVector(-1.f, -Sinal * 0.3f, ZCabo), Sinal * Meio);
		const float RA = bFlorista ? 2.3f : 1.5f, RB = bFlorista ? 1.5f : 1.05f;
		const FVector Borda = CentroArgola + BQG_Rot2(FVector(RA * 0.55f, Sinal * RB * 0.75f, 0.f), Sinal * Meio);
		G.Tubo(bFlorista ? Cabo : Lamina, { Raiz, FMath::Lerp(Raiz, Borda, 0.5f) + FVector(0.f, 0.f, 0.05f), Borda }, RCabo * 0.8f, RCabo, 8);
		TArray<FVector> Argola;
		BQG_Elipse(Argola, CentroArgola, RA, RB, Sinal * Meio - Sinal * 0.25f, 20);
		G.Tubo(Cabo, Argola, RCabo, RCabo, 8);
	}
	// Pino.
	G.Xf = FTransform(FVector(0.f, 0.f, Z0 + 2.f * Esp + 0.02f)) * T;
	G.Torno(Lamina, { FVector2D(0.f, 0.f), FVector2D(0.42f, 0.f), FVector2D(0.42f, 0.12f), FVector2D(0.25f, 0.2f), FVector2D(0.f, 0.2f) }, 12, 30.f);
	G.Xf = FTransform::Identity;
}

void ObjAlicatePoda(FBuqueGeo& G, UMaterialInterface* Lamina, UMaterialInterface* Cabo, UMaterialInterface* Mola, const FTransform& T, float Abertura)
{
	G.Xf = T;
	const float Meio = FMath::DegreesToRadians(Abertura) * 0.5f;
	const float ZC = 0.85f;
	// Lamina curva de cima (afiada) e contra-lamina em gancho embaixo.
	TArray<FVector2D> C;
	BQG_Lamina(C, -1.4f, 5.6f, 1.7f, 0.9f, 0.5f);
	BQG_Girar(C, Meio);
	G.Placa(Lamina, C, ZC, ZC + 0.22f);
	BQG_Lamina(C, -1.4f, 4.4f, 1.6f, 0.6f, 0.1f);
	BQG_Espelhar(C);
	BQG_Girar(C, -Meio);
	G.Placa(Lamina, C, ZC - 0.24f, ZC - 0.02f);
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		const float S = Lado == 0 ? 1.f : -1.f;
		// Cabo: comeco em metal e o resto com a empunhadura emborrachada, abrindo para tras.
		TArray<FVector> Metal, Pega;
		for (int32 i = 0; i <= 4; i++)
		{
			const float U = i / 4.f;
			Metal.Add(BQG_Rot2(FVector(-1.f - 3.f * U, -S * (0.4f + 0.5f * U), ZC), -S * Meio));
		}
		for (int32 i = 0; i <= 8; i++)
		{
			const float U = i / 8.f;
			Pega.Add(BQG_Rot2(FVector(-4.f - 10.f * U, -S * (0.9f + 1.1f * U - 0.5f * U * U), ZC), -S * Meio));
		}
		G.Tubo(Lamina, Metal, 0.42f, 0.5f, 8);
		G.Tubo(Cabo, Pega, 0.75f, 0.85f, 10);
	}
	// Mola entre os cabos e o pino.
	TArray<FVector> Espiral;
	const FVector A0 = BQG_Rot2(FVector(-3.f, -0.9f, ZC), Meio), A1 = BQG_Rot2(FVector(-3.f, 0.9f, ZC), -Meio);
	for (int32 i = 0; i <= 40; i++)
	{
		const float U = i / 40.f;
		const float A = BQG_DOIS_PI * 5.f * U;
		Espiral.Add(FMath::Lerp(A0, A1, U) + FVector(0.32f * FMath::Cos(A), 0.f, 0.32f * FMath::Sin(A)));
	}
	G.Tubo(Mola, Espiral, 0.07f, 0.07f, 4);
	G.Xf = FTransform(FVector(0.f, 0.f, ZC + 0.22f)) * T;
	G.Torno(Mola, { FVector2D(0.f, 0.f), FVector2D(0.55f, 0.f), FVector2D(0.55f, 0.18f), FVector2D(0.3f, 0.28f), FVector2D(0.f, 0.28f) }, 12, 30.f);
	G.Xf = FTransform::Identity;
}

void ObjEstilete(FBuqueGeo& G, UMaterialInterface* Corpo, UMaterialInterface* Lamina, UMaterialInterface* Trava, const FTransform& T)
{
	G.Xf = T;
	G.Caixa(Corpo, FVector(0.f, 0.f, 0.6f), FVector(7.f, 1.05f, 0.6f));
	G.Caixa(Trava, FVector(-0.5f, 0.f, 0.6f), FVector(5.5f, 1.1f, 0.35f));
	G.Caixa(Trava, FVector(1.2f, 0.f, 1.25f), FVector(0.9f, 0.35f, 0.12f));
	G.Placa(Lamina, { FVector2D(6.9f, -0.45f), FVector2D(9.4f, -0.45f), FVector2D(8.5f, 0.45f), FVector2D(6.9f, 0.45f) }, 0.55f, 0.65f);
	G.Xf = FTransform::Identity;
}

void ObjBorrifador(FBuqueGeo& G, UMaterialInterface* Frasco, UMaterialInterface* Agua, UMaterialInterface* Gatilho, const FTransform& T)
{
	G.Xf = T;
	G.Torno(Frasco, { FVector2D(0.f, 0.f), FVector2D(3.1f, 0.f), FVector2D(3.5f, 0.5f), FVector2D(3.5f, 12.5f), FVector2D(3.0f, 14.3f),
		FVector2D(1.4f, 15.6f), FVector2D(1.4f, 16.8f), FVector2D(0.f, 16.8f) }, 20, 30.f);
	G.Torno(Agua, { FVector2D(0.f, 0.3f), FVector2D(3.25f, 0.3f), FVector2D(3.25f, 8.f), FVector2D(0.f, 8.f) }, 20, 30.f);
	G.Torno(Gatilho, { FVector2D(0.f, 16.4f), FVector2D(1.7f, 16.4f), FVector2D(1.75f, 18.6f), FVector2D(0.f, 18.6f) }, 16, 30.f);
	G.Caixa(Gatilho, FVector(1.1f, 0.f, 20.2f), FVector(2.9f, 1.15f, 1.6f));
	G.Caixa(Gatilho, FVector(4.3f, 0.f, 20.6f), FVector(0.7f, 0.75f, 0.75f));
	G.Tubo(Gatilho, { FVector(2.2f, 0.f, 18.7f), FVector(3.2f, 0.f, 17.2f), FVector(3.3f, 0.f, 15.4f) }, 0.5f, 0.42f, 8);
	G.Tubo(Frasco, { FVector(0.f, 0.f, 17.5f), FVector(0.6f, 0.f, 0.6f) }, 0.15f, 0.15f, 5);
	G.Xf = FTransform::Identity;
}

void ObjFitaFloral(FBuqueGeo& G, UMaterialInterface* Fita, UMaterialInterface* Miolo, const FTransform& T)
{
	G.Xf = T;
	G.Torno(Fita, { FVector2D(1.45f, -0.65f), FVector2D(2.3f, -0.65f), FVector2D(2.3f, 0.65f), FVector2D(1.45f, 0.65f) }, 18, 30.f);
	G.Torno(Miolo, { FVector2D(1.2f, -0.68f), FVector2D(1.45f, -0.68f), FVector2D(1.45f, 0.68f), FVector2D(1.2f, 0.68f), FVector2D(1.2f, -0.68f) }, 14, 30.f);
	TArray<FVector> Pts, Lados;
	TArray<float> Largs;
	for (int32 i = 0; i <= 5; i++)
	{
		const float U = i / 5.f;
		Pts.Add(FVector(2.32f + 0.4f * U * U, -3.2f * U, 0.f));
		Lados.Add(FVector(0.f, 0.f, 1.f));
		Largs.Add(1.25f);
	}
	G.FitaLarga(Fita, Pts, Lados, Largs);
	G.Xf = FTransform::Identity;
}

void ObjBarbante(FBuqueGeo& G, UMaterialInterface* Juta, const FTransform& T)
{
	G.Xf = T;
	G.Torno(Juta, { FVector2D(0.7f, -3.f), FVector2D(2.6f, -3.f), FVector2D(3.3f, -1.8f), FVector2D(3.55f, 0.f), FVector2D(3.3f, 1.8f),
		FVector2D(2.6f, 3.f), FVector2D(0.7f, 3.f), FVector2D(0.7f, -3.f) }, 20, 50.f);
	TArray<FVector> Volta;
	for (int32 i = 0; i <= 20; i++)
	{
		const float U = i / 20.f;
		const float A = UE_PI * U;
		Volta.Add(FVector(3.5f * FMath::Cos(-0.4f) + 1.2f * FMath::Sin(A), -3.6f * FMath::Sin(A) - 0.5f, 1.2f - 2.4f * U));
	}
	G.Tubo(Juta, Volta, 0.13f, 0.13f, 4);
	G.Xf = FTransform::Identity;
}

void ObjBalde(FBuqueGeo& G, UMaterialInterface* Metal, UMaterialInterface* Agua, const FTransform& T, float RaioBaixo, float RaioTopo,
	float Altura, float NivelAgua, bool bAlca)
{
	G.Xf = T;
	auto Rz = [RaioBaixo, RaioTopo, Altura](float Z) { return FMath::Lerp(RaioBaixo, RaioTopo, Z / Altura); };
	const float H = Altura;
	TArray<FVector2D> Perfil = { FVector2D(0.f, 0.f), FVector2D(RaioBaixo - 0.5f, 0.f), FVector2D(RaioBaixo, 0.5f) };
	// Dois frisos em relevo na parede.
	for (float F : { 0.3f, 0.64f })
	{
		Perfil.Add(FVector2D(Rz(H * (F - 0.03f)), H * (F - 0.03f)));
		Perfil.Add(FVector2D(Rz(H * (F - 0.01f)) + 0.3f, H * (F - 0.01f)));
		Perfil.Add(FVector2D(Rz(H * (F + 0.01f)) + 0.3f, H * (F + 0.01f)));
		Perfil.Add(FVector2D(Rz(H * (F + 0.03f)), H * (F + 0.03f)));
	}
	// Borda enrolada e a parede de dentro descendo ate o fundo.
	Perfil.Append({ FVector2D(Rz(H - 0.8f), H - 0.8f), FVector2D(RaioTopo + 0.3f, H - 0.45f), FVector2D(RaioTopo + 0.42f, H),
		FVector2D(RaioTopo + 0.15f, H + 0.3f), FVector2D(RaioTopo - 0.2f, H + 0.05f), FVector2D(Rz(1.f) - 0.2f, 1.f), FVector2D(0.f, 1.f) });
	G.Torno(Metal, Perfil, 28, 35.f);
	if (NivelAgua > 1.f) G.Torno(Agua, { FVector2D(Rz(NivelAgua) - 0.15f, NivelAgua), FVector2D(0.f, NivelAgua) }, 28);
	if (bAlca)
	{
		// Orelhas dos lados e alca de arame deitada para a frente (+X).
		const float ZO = H - 2.2f, RO = Rz(ZO);
		for (float S : { -1.f, 1.f })
			G.Caixa(Metal, FVector(0.f, S * (RO + 0.2f), ZO), FVector(0.9f, 0.25f, 1.1f));
		TArray<FVector> Alca;
		const float Deita = FMath::DegreesToRadians(BQG_BALDE_ALCA);
		const FVector Dd(FMath::Sin(Deita), 0.f, FMath::Cos(Deita));
		for (int32 i = 0; i <= 16; i++)
		{
			const float A = UE_PI * i / 16.f;
			Alca.Add(FVector(0.f, -(RO + 0.5f) * FMath::Cos(A), ZO) + Dd * (RaioTopo * 0.95f * FMath::Sin(A)));
		}
		G.Tubo(Metal, Alca, 0.18f, 0.18f, 6);
	}
	G.Xf = FTransform::Identity;
}

void ObjVasoVidro(FBuqueGeo& G, UMaterialInterface* Vidro, UMaterialInterface* Agua, const FTransform& T, float Raio, float Altura, float NivelAgua)
{
	G.Xf = T;
	const float Parede = 0.35f, Fundo = 1.1f;
	G.Torno(Vidro, { FVector2D(0.f, 0.f), FVector2D(Raio - 0.4f, 0.f), FVector2D(Raio, 0.4f), FVector2D(Raio, Altura), FVector2D(Raio - Parede, Altura),
		FVector2D(Raio - Parede, Fundo), FVector2D(0.f, Fundo) }, 24, 30.f);
	if (NivelAgua > Fundo)
		G.Torno(Agua, { FVector2D(Raio - Parede - 0.03f, Fundo), FVector2D(Raio - Parede - 0.03f, NivelAgua), FVector2D(0.f, NivelAgua) }, 24, 30.f);
	G.Xf = FTransform::Identity;
}

void ObjFolhaPapel(FBuqueGeo& G, UMaterialInterface* Mat, const FTransform& T, float Larg, float Comp, float Curva, int32 Semente)
{
	FRandomStream R(Semente);
	G.Xf = T;
	const float Fa = R.FRandRange(0.f, BQG_DOIS_PI), Fb = R.FRandRange(0.f, BQG_DOIS_PI);
	const float CantoA = R.FRandRange(0.4f, 1.f), CantoB = R.FRandRange(0.4f, 1.f);
	G.Grade(Mat, 16, 12, [&](float Su, float Sv)
	{
		const float X = (Su - 0.5f) * Larg, Y = (Sv - 0.5f) * Comp;
		const float Bu = FMath::Abs(Su * 2.f - 1.f), Bv = FMath::Abs(Sv * 2.f - 1.f);
		// Cantos levantando (dois mais que os outros) e ondinhas de papel que ja foi enrolado.
		const float Canto = Su + Sv > 1.f ? CantoA : CantoB;
		float Z = Curva * Canto * FMath::Pow(Bu, 3.f) * FMath::Pow(Bv, 3.f) * 2.f + Curva * 0.35f * FMath::Pow(Bv, 4.f);
		Z += 0.12f * FMath::Sin(X * 0.15f + Fa) * FMath::Sin(Y * 0.11f + Fb) + 0.12f;
		return FVector(X, Y, Z);
	}, false, FVector2D(Larg / 40.f, Comp / 40.f));
	G.Xf = FTransform::Identity;
}

void ObjCelofane(FBuqueGeo& G, UMaterialInterface* Mat, const FTransform& T, float Larg, float Comp, int32 Semente)
{
	FRandomStream R(Semente);
	G.Xf = T;
	FVector Ondas[4];
	for (FVector& O : Ondas) O = FVector(R.FRandRange(-0.5f, 0.5f), R.FRandRange(-0.5f, 0.5f), R.FRandRange(0.f, BQG_DOIS_PI));
	G.Grade(Mat, 22, 18, [&](float Su, float Sv)
	{
		const float X = (Su - 0.5f) * Larg, Y = (Sv - 0.5f) * Comp;
		float Z = 0.25f;
		for (const FVector& O : Ondas) Z += 0.45f * FMath::Abs(FMath::Sin(static_cast<float>(O.X * X + O.Y * Y + O.Z)));
		// Dobra no meio (o celofane vem dobrado do rolo) e a borda solta levantando.
		Z += 1.4f * FMath::Pow(FMath::Abs(Sv * 2.f - 1.f), 3.f) + 0.6f * FMath::Max(0.f, 1.f - FMath::Abs(Su - 0.5f) * 8.f);
		return FVector(X, Y, Z);
	}, false, FVector2D(Larg / 30.f, Comp / 30.f));
	G.Xf = FTransform::Identity;
}

void ObjLuminaria(FBuqueGeo& G, UMaterialInterface* Cupula, UMaterialInterface* Dentro, UMaterialInterface* Lampada, UMaterialInterface* Metal,
	const FTransform& T, float Raio)
{
	G.Xf = T;
	// Cupula em sino: por fora de baixo para cima (normal para fora); por dentro de cima para baixo (normal para a lampada).
	G.Torno(Cupula, { FVector2D(Raio - 0.2f, -14.f), FVector2D(Raio + 0.35f, -13.7f), FVector2D(Raio, -13.f), FVector2D(Raio * 0.86f, -9.f),
		FVector2D(Raio * 0.58f, -4.5f), FVector2D(2.6f, -1.2f), FVector2D(1.2f, 0.f), FVector2D(0.f, 0.f) }, 28, 30.f);
	G.Torno(Dentro, { FVector2D(0.f, -0.6f), FVector2D(1.1f, -0.6f), FVector2D(2.4f, -1.6f), FVector2D(Raio * 0.55f, -4.9f), FVector2D(Raio * 0.83f, -9.3f),
		FVector2D(Raio - 0.3f, -13.4f), FVector2D(Raio - 0.2f, -14.f) }, 28, 30.f);
	G.Torno(Metal, { FVector2D(0.f, 0.f), FVector2D(1.4f, 0.f), FVector2D(1.4f, 2.4f), FVector2D(0.6f, 2.9f), FVector2D(0.f, 2.9f) }, 14, 30.f);
	G.Torno(Metal, { FVector2D(0.f, -3.5f), FVector2D(1.5f, -3.5f), FVector2D(1.5f, -0.6f), FVector2D(0.f, -0.6f) }, 12, 30.f);
	G.Elipsoide(Lampada, FVector(0.f, 0.f, -6.8f), FQuat::Identity, FVector(3.f, 3.f, 3.6f), 12, 8);
	G.Xf = FTransform::Identity;
}

void ObjPercevejo(FBuqueGeo& G, UMaterialInterface* Mat, const FTransform& T)
{
	G.Xf = T;
	G.Torno(Mat, { FVector2D(0.f, -0.5f), FVector2D(0.06f, -0.45f), FVector2D(0.06f, 0.1f), FVector2D(0.42f, 0.1f), FVector2D(0.48f, 0.25f),
		FVector2D(0.28f, 0.4f), FVector2D(0.26f, 0.85f), FVector2D(0.45f, 0.95f), FVector2D(0.45f, 1.1f), FVector2D(0.f, 1.15f) }, 10, 35.f);
	G.Xf = FTransform::Identity;
}
