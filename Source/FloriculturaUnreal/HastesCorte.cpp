// Hastes de corte realistas (malhas do gerador): busca da malha por forma e cor, leque do balde, grupos de
// instancias e as flores na mao dos clientes. Ver HastesCorte.h.
#include "HastesCorte.h"
#include "HastesEnvelope.h"
#include "BuqueCatalogo.h"
#include "MundoFlor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	const TCHAR* HC_PASTA = TEXT("/Game/Floricultura/Hastes/");
	const TCHAR* HC_SUFIXO[HastesCorte::VARIANTES] = { TEXT("_a"), TEXT("_b"), TEXT("_c") };
	constexpr float HC_AUREO = 2.39996323f;          // angulo de ouro (rad): espalha as hastes sem repetir
	constexpr float HC_DOIS_PI = 2.f * UE_PI;
	constexpr float HC_ESCALA_MIN = 0.45f;           // haste nunca encolhe mais que isso para caber
	constexpr float HC_INCLINACAO_MAX = 60.f;        // graus
	// Encaixe no recipiente (EncaixarNoRecipiente): folgas, tentativas e quanto o pe pode subir.
	constexpr float HC_REC_FOLGA = 0.2f;             // cm entre a folha e a parede de dentro
	constexpr float HC_REC_BORDA = 0.5f;             // cm: o que passa ao menos isso abaixo da borda conta
	constexpr int32 HC_REC_GIROS = 8;                // giros em volta do talo
	constexpr int32 HC_REC_PASSOS_INC = 8;           // a inclinacao cai ate 0 em tantos passos
	constexpr float HC_REC_PUXA = 0.3f;              // pe puxado para o meio: fica a esta fracao da distancia
	constexpr int32 HC_REC_SUBIDAS = 4;              // pe sobe ate tantas vezes HC_REC_SUBIDA...
	constexpr float HC_REC_SUBIDA = 3.f;             // ...cm
	constexpr float HC_REC_SUBIDA_MAX = 0.4f;        // fracao da altura do recipiente (o pe nunca aparece)
	constexpr float HC_REC_ESCALAS[] = { 1.f, 0.92f, 0.85f };   // por ultimo, haste um pouco menor (folhas menores)

	// Malhas que nao sao do catalogo (cores da vitrine e da loja, lavanda dos baldes da calcada).
	// Mesmos Ids/cores de gerador/Hastes.cs (ITENS_HASTE, extra = true).
	struct FHCExtra
	{
		const TCHAR* Id;
		const TCHAR* Forma;
		const TCHAR* Cor;
	};
	const FHCExtra HC_EXTRAS[] = {
		{ TEXT("rosa_coral"), TEXT("rosa"), TEXT("#ff7f50") },
		{ TEXT("gerbera_amarela"), TEXT("gerbera"), TEXT("#ffd83a") },
		{ TEXT("lirio_rosa"), TEXT("lirio"), TEXT("#f8bbd0") },
		{ TEXT("lavanda"), TEXT("lavanda"), TEXT("#8e6cc9") },
	};

	// Maco na mao: pe das hastes abaixo da mao e abertura do leque (cm, graus).
	constexpr float HC_MAO_PE = 24.f, HC_MAO_RAIO = 2.5f, HC_MAO_ABERTURA = 13.f, HC_MAO_ALTURA = 62.f;
	// Buque na mao: altura das cabecas sobre a mao (centro, anel de 5, anel de 6), raios dos aneis e inclinacoes.
	constexpr float HC_BQ_Z0 = 25.f, HC_BQ_Z1 = 22.f, HC_BQ_Z2 = 18.f, HC_BQ_R1 = 7.5f, HC_BQ_R2 = 13.5f;
	constexpr float HC_BQ_INC1 = 18.f, HC_BQ_INC2 = 34.f;
	// Ramos de folhagem do buque na mao: raio, altura do pe e inclinacao para fora (cm, graus).
	constexpr float HC_BQ_FOLHA_R = 6.f, HC_BQ_FOLHA_Z = 6.f, HC_BQ_FOLHA_INC = 40.f;
	const TCHAR* HC_FOLHAGENS_MAO[] = { TEXT("ruscus"), TEXT("eucalipto"), TEXT("ruscus") };

	/** Cache das malhas achadas (fraco: nao segura o asset; quem usa a malha num componente segura). */
	TMap<FString, TWeakObjectPtr<UStaticMesh>>& HC_Cache()
	{
		static TMap<FString, TWeakObjectPtr<UStaticMesh>> Cache;
		return Cache;
	}

	UStaticMesh* HC_Carregar(const FString& Nome)
	{
		if (const TWeakObjectPtr<UStaticMesh>* Achada = HC_Cache().Find(Nome))
			if (Achada->IsValid()) return Achada->Get();
		UStaticMesh* Malha = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s%s.%s"), HC_PASTA, *Nome, *Nome), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Malha) HC_Cache().Add(Nome, Malha);
		return Malha;
	}

	/** Variante pedida ou a primeira que existir. */
	UStaticMesh* HC_Variante(const FString& Prefixo, const FString& Id, int32 Variante)
	{
		if (Id.IsEmpty()) return nullptr;
		const int32 V0 = FMath::Clamp(Variante, 0, HastesCorte::VARIANTES - 1);
		for (int32 k = 0; k < HastesCorte::VARIANTES; k++)
			if (UStaticMesh* Malha = HC_Carregar(Prefixo + Id + HC_SUFIXO[(V0 + k) % HastesCorte::VARIANTES])) return Malha;
		return nullptr;
	}

	/** Nomes de forma usados na loja que sao outra forma do catalogo (mosquitinho = gipsofila). */
	FString HC_Forma(const FString& Forma)
	{
		return Forma.Equals(TEXT("mosquitinho"), ESearchCase::IgnoreCase) ? FString(TEXT("gipsofila")) : Forma.ToLower();
	}

	/** Distancia entre cores em sRGB 0..255 (mais perto do que o olho ve que em linear). */
	float HC_DistCor(const FLinearColor& A, const FLinearColor& B)
	{
		const FColor CA = A.ToFColor(true), CB = B.ToFColor(true);
		const float DR = static_cast<float>(CA.R) - CB.R, DG = static_cast<float>(CA.G) - CB.G, DB = static_cast<float>(CA.B) - CB.B;
		return DR * DR * 0.9f + DG * DG * 1.2f + DB * DB * 0.7f;
	}
}

FString HastesCorte::IdPorForma(const FString& Forma, const FLinearColor& Cor)
{
	const FString F = HC_Forma(Forma);
	FString Melhor;
	float MelhorDist = TNumericLimits<float>::Max();
	for (const FItemBuque& It : CatalogoBuque())
	{
		if ((It.Cat != ECatBuque::Flor && It.Cat != ECatBuque::Folhagem) || F != It.Forma) continue;
		const float D = HC_DistCor(Cor, AMundoFlor::HexCor(It.CorHex));
		if (D < MelhorDist) { MelhorDist = D; Melhor = It.Id; }
	}
	for (const FHCExtra& Ex : HC_EXTRAS)
	{
		if (F != Ex.Forma) continue;
		const float D = HC_DistCor(Cor, AMundoFlor::HexCor(Ex.Cor));
		if (D < MelhorDist) { MelhorDist = D; Melhor = Ex.Id; }
	}
	return Melhor;
}

int32 HastesCorte::ItemFlorPorCor(const FLinearColor& Cor)
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	int32 Melhor = INDEX_NONE;
	float MelhorDist = TNumericLimits<float>::Max();
	for (int32 i = 0; i < Cat.Num(); i++)
	{
		if (Cat[i].Cat != ECatBuque::Flor) continue;
		const float D = HC_DistCor(Cor, AMundoFlor::HexCor(Cat[i].CorHex));
		if (D < MelhorDist) { MelhorDist = D; Melhor = i; }
	}
	return Melhor;
}

UStaticMesh* HastesCorte::Haste(const FString& Id, int32 Variante) { return HC_Variante(TEXT("haste_"), Id, Variante); }

UStaticMesh* HastesCorte::Cabeca(const FString& Id, int32 Variante) { return HC_Variante(TEXT("cabeca_"), Id, Variante); }

float HastesCorte::Altura(const UStaticMesh* Malha)
{
	if (!Malha) return 0.f;
	const FBox Caixa = Malha->GetBoundingBox();
	return FMath::Max(1.f, static_cast<float>(Caixa.Max.Z));
}

int32 HastesCorte::SortearVariante(FRandomStream& R, float Botoes)
{
	const float U = R.FRand();
	if (U < Botoes) return 2;
	return U < Botoes + (1.f - Botoes) * 0.55f ? 0 : 1;
}

float HastesCorte::InvasaoNoRecipiente(const UStaticMesh* Malha, const FTransform& Xf, const FRecipienteHaste& Rec)
{
	const FHasteEnvelope* Env = (Malha && Rec.Altura > 0.f) ? HastesEnvelope::Achar(Malha->GetName()) : nullptr;
	if (!Env) return -1.f;
	const float Escala = static_cast<float>(Xf.GetScale3D().Z);
	const float Setor = 2.f * UE_PI / HastesEnvelope::NS;
	float Pior = -1.e6f;
	for (int32 b = 0; b < HastesEnvelope::NB; b++)
	{
		float RMax = 0.f;
		for (int32 k = 0; k < HastesEnvelope::NS; k++) RMax = FMath::Max(RMax, Env->R[b * HastesEnvelope::NS + k]);
		if (RMax <= 0.f) continue;
		// Faixa toda acima da borda: nada a checar.
		const FVector Meio = Xf.TransformPosition(FVector(0.f, 0.f, (b + 0.5f) * HastesEnvelope::PASSO));
		if (Meio.Z - Rec.Centro.Z - (RMax + HastesEnvelope::PASSO) * Escala >= Rec.Altura) continue;
		for (int32 k = 0; k < HastesEnvelope::NS; k++)
		{
			const float Raio = Env->R[b * HastesEnvelope::NS + k];
			if (Raio <= 0.f) continue;
			for (int32 a = 0; a < 3; a++)
				for (int32 Borda = 0; Borda < 2; Borda++)
				{
					const float Ang = (k + 0.5f * a) * Setor;
					const FVector P = Xf.TransformPosition(FVector(Raio * FMath::Cos(Ang), Raio * FMath::Sin(Ang), (b + Borda) * HastesEnvelope::PASSO));
					const float Dz = static_cast<float>(P.Z - Rec.Centro.Z);
					if (Dz >= Rec.Altura - HC_REC_BORDA) continue;
					const float Dentro = FMath::Lerp(Rec.RaioFundo, Rec.RaioBoca, FMath::Clamp(Dz / Rec.Altura, 0.f, 1.f)) - HC_REC_FOLGA;
					const float Dist = static_cast<float>(FVector2D(P.X - Rec.Centro.X, P.Y - Rec.Centro.Y).Size());
					Pior = FMath::Max(Pior, Dist - Dentro);
				}
		}
	}
	return Pior;
}

FTransform HastesCorte::EncaixarNoRecipiente(const UStaticMesh* Malha, const FVector& Pe, const FVector& Eixo, float Giro, float Escala,
	const FRecipienteHaste& Rec, float TopoMax)
{
	auto Montar = [](const FVector& P, const FVector& E, float G, float S)
	{
		return FTransform(FQuat::FindBetweenNormals(FVector::UpVector, E.GetSafeNormal()) * FQuat(FVector::UpVector, G), P, FVector(S));
	};
	const FTransform Original = Montar(Pe, Eixo, Giro, Escala);
	if (!Malha || Rec.Altura <= 0.f || !HastesEnvelope::Achar(Malha->GetName())) return Original;
	if (InvasaoNoRecipiente(Malha, Original, Rec) <= 0.f) return Original;
	const FVector EixoN = Eixo.GetSafeNormal();
	const float Inc0 = FMath::Acos(FMath::Clamp(static_cast<float>(EixoN.Z), -1.f, 1.f));
	const FVector Plano(EixoN.X, EixoN.Y, 0.f);
	const FVector Radial = Plano.IsNearlyZero() ? FVector(1.f, 0.f, 0.f) : Plano.GetSafeNormal();
	float Melhor = 1.e9f;
	FTransform MelhorXf = Original;
	for (const float Fator : HC_REC_ESCALAS)
		for (int32 Sobe = 0; Sobe <= HC_REC_SUBIDAS; Sobe++)
			for (int32 Meio = 0; Meio < 2; Meio++)
				for (int32 Passo = 0; Passo <= HC_REC_PASSOS_INC; Passo++)
				{
					const float Inc = Inc0 * (1.f - static_cast<float>(Passo) / HC_REC_PASSOS_INC);
					const FVector E = FVector::UpVector * FMath::Cos(Inc) + Radial * FMath::Sin(Inc);
					FVector P = Pe;
					if (Meio == 1)
					{
						P.X = Rec.Centro.X + (Pe.X - Rec.Centro.X) * HC_REC_PUXA;
						P.Y = Rec.Centro.Y + (Pe.Y - Rec.Centro.Y) * HC_REC_PUXA;
					}
					P.Z += Sobe * HC_REC_SUBIDA;
					if (Sobe > 0)
					{
						if (P.Z - Rec.Centro.Z > Rec.Altura * HC_REC_SUBIDA_MAX) continue;
						if (TopoMax > 0.f && P.Z - Rec.Centro.Z + Altura(Malha) * Escala * Fator * FMath::Cos(Inc) > TopoMax) continue;
					}
					for (int32 g = 0; g < HC_REC_GIROS; g++)
					{
						const FTransform Xf = Montar(P, E, Giro + g * HC_DOIS_PI / HC_REC_GIROS, Escala * Fator);
						const float Inv = InvasaoNoRecipiente(Malha, Xf, Rec);
						if (Inv <= 0.f) return Xf;
						if (Inv < Melhor)
						{
							Melhor = Inv;
							MelhorXf = Xf;
						}
					}
				}
	return MelhorXf;
}

bool HastesCorte::Leque(const FString& Id, const FVector& Fundo, float AlturaMax, float RaioBalde, int32 N, int32 Semente,
	float Abertura, float Botoes, TArray<FHastePosta>& Saida, const FRecipienteHaste* Recipiente)
{
	if (N <= 0 || !Haste(Id, 0)) return false;
	FRandomStream R(Semente);
	const float Giro0 = R.FRandRange(0.f, HC_DOIS_PI);
	for (int32 i = 0; i < N; i++)
	{
		UStaticMesh* Malha = Haste(Id, SortearVariante(R, Botoes));
		if (!Malha) continue;
		// As de dentro mais em pe, as de fora mais deitadas (raiz da fracao: espalha por area, como no balde).
		const float K = N > 1 ? FMath::Sqrt((i + 0.5f) / N) : 0.f;
		const float A = Giro0 + i * HC_AUREO + R.FRandRange(-0.35f, 0.35f);
		const FVector Radial(FMath::Cos(A), FMath::Sin(A), 0.f);
		const float Inclin = FMath::DegreesToRadians(FMath::Clamp(Abertura * (0.25f + 0.75f * K) + R.FRandRange(-3.f, 3.f), 0.f, HC_INCLINACAO_MAX));
		const FVector Eixo = FVector::UpVector * FMath::Cos(Inclin) + Radial * FMath::Sin(Inclin);
		// Tamanho real com pouca variacao; encolhe so se a cabeca passaria da altura que cabe (prateleira, geladeira).
		const float Alto = Altura(Malha) * FMath::Cos(Inclin);
		float Escala = R.FRandRange(0.93f, 1.03f);
		const float Limite = AlturaMax * R.FRandRange(0.88f, 1.f);
		if (Alto * Escala > Limite) Escala = Limite / Alto;
		Escala = FMath::Max(Escala, HC_ESCALA_MIN);
		const FVector Pe = Fundo - Radial * (RaioBalde * 0.55f * K) + FVector(0.f, 0.f, R.FRandRange(0.f, 2.f));
		const float Giro = R.FRandRange(0.f, HC_DOIS_PI);
		FHastePosta P;
		P.Malha = Malha;
		if (Recipiente) P.Xf = EncaixarNoRecipiente(Malha, Pe, Eixo, Giro, Escala, *Recipiente, AlturaMax);
		else P.Xf = FTransform(FQuat::FindBetweenNormals(FVector::UpVector, Eixo.GetSafeNormal()) * FQuat(FVector::UpVector, Giro), Pe, FVector(Escala));
		Saida.Add(P);
	}
	return Saida.Num() > 0;
}

UInstancedStaticMeshComponent* HastesCorte::NovoGrupo(AActor* Dono, USceneComponent* Pai, UStaticMesh* Malha, bool bMovel, bool bSombra, bool bHier)
{
	if (!Dono || !Malha) return nullptr;
	UInstancedStaticMeshComponent* G = bHier ? NewObject<UHierarchicalInstancedStaticMeshComponent>(Dono) : NewObject<UInstancedStaticMeshComponent>(Dono);
	if (Pai) G->SetupAttachment(Pai);
	G->SetMobility(bMovel ? EComponentMobility::Movable : EComponentMobility::Static);
	G->SetStaticMesh(Malha);   // materiais da propria malha (MI_Folha, MI_Petala, M_Solido)
	G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	G->SetCastShadow(bSombra);
	// Vento do material (WPO) so perto, como nas plantas.
	G->WorldPositionOffsetDisableDistance = 3000;
	G->RegisterComponent();
	return G;
}

bool HastesCorte::MacoNaMao(const TArray<UStaticMeshComponent*>& Pecas, const FString& ItemId, const FLinearColor& Cor, int32 Semente)
{
	const int32 Item = IndiceItemBuque(ItemId);
	const FString Id = Item != INDEX_NONE ? IdPorForma(CatalogoBuque()[Item].Forma, Cor) : FString();
	TArray<FHastePosta> Postas;
	if (!Leque(Id, FVector(0.f, 0.f, -HC_MAO_PE), HC_MAO_ALTURA, HC_MAO_RAIO, Pecas.Num(), Semente, HC_MAO_ABERTURA, 0.15f, Postas))
		return false;
	for (int32 i = 0; i < Pecas.Num(); i++)
	{
		UStaticMeshComponent* P = Pecas[i];
		if (!P || !Postas.IsValidIndex(i)) continue;
		P->SetStaticMesh(Postas[i].Malha);
		P->EmptyOverrideMaterials();
		P->SetRelativeTransform(Postas[i].Xf);
	}
	return true;
}

bool HastesCorte::BuqueNaMao(const TArray<UStaticMeshComponent*>& Pecas, const TArray<FLinearColor>& Cores, int32 Semente)
{
	static const FLinearColor Padrao[] = { FLinearColor(0.85f, 0.2f, 0.35f), FLinearColor(0.95f, 0.75f, 0.8f), FLinearColor(0.97f, 0.95f, 0.9f) };
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	FRandomStream R(Semente);
	bool bAlguma = false;
	for (int32 i = 0; i < Pecas.Num(); i++)
	{
		UStaticMeshComponent* P = Pecas[i];
		if (!P) continue;
		const FLinearColor C = Cores.Num() > 0 ? Cores[i % Cores.Num()] : Padrao[i % static_cast<int32>(UE_ARRAY_COUNT(Padrao))];
		const int32 Item = ItemFlorPorCor(C);
		UStaticMesh* Malha = Cat.IsValidIndex(Item) ? Cabeca(Cat[Item].Id, SortearVariante(R, 0.08f)) : nullptr;
		if (!Malha)
		{
			if (!bAlguma) return false;   // sem malhas: fica o desenho antigo inteiro
			continue;
		}
		// Cupula: uma no centro, anel de 5 e anel de 6 mais deitado (mesma arrumacao das pecas antigas).
		FVector Cabe(0.f, 0.f, HC_BQ_Z0);
		float Inc = 0.f, A = 0.f;
		if (i >= 1 && i <= 5)
		{
			A = (i - 1) * HC_DOIS_PI / 5.f;
			Cabe = FVector(FMath::Cos(A) * HC_BQ_R1, FMath::Sin(A) * HC_BQ_R1, HC_BQ_Z1);
			Inc = HC_BQ_INC1;
		}
		else if (i > 5)
		{
			A = (i - 6) * HC_DOIS_PI / 6.f + 0.5f;
			Cabe = FVector(FMath::Cos(A) * HC_BQ_R2, FMath::Sin(A) * HC_BQ_R2, HC_BQ_Z2);
			Inc = HC_BQ_INC2;
		}
		const float IncR = FMath::DegreesToRadians(Inc + R.FRandRange(-4.f, 4.f));
		const FVector Eixo = FVector::UpVector * FMath::Cos(IncR) + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * FMath::Sin(IncR);
		const FQuat Q = FQuat::FindBetweenNormals(FVector::UpVector, Eixo.GetSafeNormal()) * FQuat(FVector::UpVector, R.FRandRange(0.f, HC_DOIS_PI));
		P->SetStaticMesh(Malha);
		P->EmptyOverrideMaterials();
		// A origem da malha e o pe do pescoco: recua pela altura para a flor ficar onde ficava a peca antiga.
		P->SetRelativeTransform(FTransform(Q, Cabe - Eixo * Altura(Malha) * 0.55f, FVector::OneVector));
		bAlguma = true;
	}
	return bAlguma;
}

bool HastesCorte::FolhagemNaMao(UStaticMeshComponent* Peca, float Angulo, int32 Semente)
{
	if (!Peca) return false;
	FRandomStream R(Semente);
	const int32 NFolhagens = static_cast<int32>(UE_ARRAY_COUNT(HC_FOLHAGENS_MAO));
	UStaticMesh* Malha = Cabeca(HC_FOLHAGENS_MAO[R.RandHelper(NFolhagens)], R.RandHelper(VARIANTES));
	if (!Malha) return false;
	const FVector Radial(FMath::Cos(Angulo), FMath::Sin(Angulo), 0.f);
	const float Inc = FMath::DegreesToRadians(HC_BQ_FOLHA_INC + R.FRandRange(-8.f, 8.f));
	const FVector Eixo = FVector::UpVector * FMath::Cos(Inc) + Radial * FMath::Sin(Inc);
	Peca->SetStaticMesh(Malha);
	Peca->EmptyOverrideMaterials();
	Peca->SetRelativeTransform(FTransform(FQuat::FindBetweenNormals(FVector::UpVector, Eixo.GetSafeNormal()) * FQuat(FVector::UpVector, R.FRandRange(0.f, HC_DOIS_PI)),
		Radial * HC_BQ_FOLHA_R + FVector(0.f, 0.f, HC_BQ_FOLHA_Z), FVector(R.FRandRange(0.65f, 0.8f))));
	return true;
}

bool HastesCorte::Disponivel()
{
	return Haste(TEXT("rosa_vermelha"), 0) != nullptr;
}
