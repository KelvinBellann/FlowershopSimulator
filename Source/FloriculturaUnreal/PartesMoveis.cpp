// Sistema reutilizavel de partes que abrem e fecham (agente LOJA): gavetas, portas, tampas e porta de enrolar.
#include "PartesMoveis.h"
#include "FlorUI.h"
#include "Components/SceneComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float PM_TEMPO_MIN = 0.05f;      // s: nada abre mais rapido que isso
	constexpr float PM_TABUA = 1.2f;           // cm: espessura das tabuas da gaveta
	constexpr float PM_FRENTE = 1.8f;          // cm: espessura da frente da gaveta
}

UPartesMoveis::UPartesMoveis()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

int32 UPartesMoveis::Adicionar(const FString& Nome, ETipoParte Tipo, USceneComponent* Pivo, const FVector& Curso, const FRotator& Giro, float Segundos)
{
	FParteMovel P;
	P.Nome = Nome;
	P.Tipo = Tipo;
	P.Pivo = Pivo;
	P.Curso = Curso;
	P.Giro = Giro;
	P.Segundos = FMath::Max(PM_TEMPO_MIN, Segundos);
	if (Pivo)
	{
		P.PosFechada = Pivo->GetRelativeLocation();
		P.GiroFechado = Pivo->GetRelativeRotation();
		P.EscalaFechada = Pivo->GetRelativeScale3D();
	}
	return Lista.Add(P);
}

void UPartesMoveis::Alvo(int32 Indice, UPrimitiveComponent* Peca)
{
	if (Peca && Lista.IsValidIndex(Indice)) Alvos.Add(Peca, Indice);
}

void UPartesMoveis::DefinirSons(int32 Indice, USoundBase* Abrir, USoundBase* Fechar, float Volume)
{
	if (!Lista.IsValidIndex(Indice)) return;
	Lista[Indice].SomAbrir = Abrir;
	Lista[Indice].SomFechar = Fechar;
	Lista[Indice].Volume = Volume;
}

void UPartesMoveis::DefinirEscalaAberta(int32 Indice, const FVector& Escala)
{
	if (Lista.IsValidIndex(Indice)) Lista[Indice].EscalaAberta = Escala;
}

void UPartesMoveis::DefinirConteudo(int32 Indice, const FString& Texto)
{
	if (Lista.IsValidIndex(Indice)) Lista[Indice].Conteudo = Texto;
}

void UPartesMoveis::DefinirAutomatica(int32 Indice, const FVector& CentroCm, float RaioCm)
{
	if (!Lista.IsValidIndex(Indice)) return;
	Lista[Indice].CentroAuto = CentroCm;
	Lista[Indice].RaioAuto = RaioCm;
}

int32 UPartesMoveis::ParteDe(const UPrimitiveComponent* Peca) const
{
	if (!Peca) return INDEX_NONE;
	const int32* I = Alvos.Find(Peca);
	return I ? *I : INDEX_NONE;
}

FString UPartesMoveis::DicaDe(const UPrimitiveComponent* Peca) const
{
	const int32 I = ParteDe(Peca);
	if (!Lista.IsValidIndex(I)) return FString();
	const FParteMovel& P = Lista[I];
	// Cartao (FlorUI, agente UI): nome com icone, o que tem dentro (aberta) e a tecla com um verbo.
	FFlorCartao Cart;
	Cart.Titulo(P.Tipo == ETipoParte::Gaveta ? EFlorIcone::Caixa : EFlorIcone::Porta, P.Nome);
	if (P.RaioAuto > 0.f) return Cart.Sub(TEXT("Abre sozinha")).ToString();   // porta automatica
	if (P.bAberta && P.Abertura > 0.5f && !P.Conteudo.IsEmpty()) Cart.Linha(EFlorIcone::Info, P.Conteudo);
	Cart.Tecla(TEXT("E"), P.bAberta ? TEXT("Fechar") : TEXT("Abrir"));
	return Cart.ToString();
}

bool UPartesMoveis::UsarPeca(const UPrimitiveComponent* Peca)
{
	const int32 I = ParteDe(Peca);
	if (!Lista.IsValidIndex(I)) return false;
	if (Lista[I].RaioAuto <= 0.f) AlternarParte(I);
	return true;
}

void UPartesMoveis::AbrirParte(int32 Indice, bool bAbrir)
{
	if (!Lista.IsValidIndex(Indice)) return;
	Lista[Indice].FecharEm = -1.f;
	MudarAlvo(Indice, bAbrir);
}

void UPartesMoveis::AlternarParte(int32 Indice)
{
	if (Lista.IsValidIndex(Indice)) AbrirParte(Indice, !Lista[Indice].bAberta);
}

bool UPartesMoveis::EstaAberta(int32 Indice) const
{
	return Lista.IsValidIndex(Indice) && Lista[Indice].bAberta;
}

float UPartesMoveis::AberturaDe(int32 Indice) const
{
	return Lista.IsValidIndex(Indice) ? Lista[Indice].Abertura : 0.f;
}

void UPartesMoveis::FecharDepois(int32 Indice, float Segundos)
{
	const UWorld* W = GetWorld();
	if (!Lista.IsValidIndex(Indice) || !W) return;
	Lista[Indice].FecharEm = W->GetTimeSeconds() + Segundos;
}

void UPartesMoveis::MudarAlvo(int32 Indice, bool bAbrir)
{
	FParteMovel& P = Lista[Indice];
	if (P.bAberta == bAbrir) return;
	P.bAberta = bAbrir;
	USoundBase* S = bAbrir ? P.SomAbrir.Get() : P.SomFechar.Get();
	if (S && P.Pivo) UGameplayStatics::PlaySoundAtLocation(this, S, P.Pivo->GetComponentLocation(), P.Volume);
}

void UPartesMoveis::Aplicar(FParteMovel& P) const
{
	if (!P.Pivo) return;
	// Suave nas pontas (comeca e para devagar), como gaveta em corredica e porta com amortecedor.
	const float E = FMath::SmoothStep(0.f, 1.f, P.Abertura);
	const FQuat Q = P.GiroFechado.Quaternion() * (P.Giro * E).Quaternion();
	P.Pivo->SetRelativeLocationAndRotation(P.PosFechada + P.Curso * E, Q);
	if (!P.EscalaAberta.Equals(FVector::OneVector))
		P.Pivo->SetRelativeScale3D(P.EscalaFechada * FMath::Lerp(FVector::OneVector, P.EscalaAberta, E));
}

void UPartesMoveis::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const UWorld* W = GetWorld();
	if (!W) return;
	const float Agora = W->GetTimeSeconds();
	const APawn* Jogador = UGameplayStatics::GetPlayerPawn(this, 0);
	for (int32 i = 0; i < Lista.Num(); i++)
	{
		FParteMovel& P = Lista[i];
		if (!P.Pivo) continue;
		if (P.RaioAuto > 0.f)
		{
			const bool bPerto = Jogador && FVector::DistSquared2D(Jogador->GetActorLocation(), P.CentroAuto) < FMath::Square(P.RaioAuto);
			MudarAlvo(i, bPerto);
		}
		if (P.FecharEm > 0.f && Agora >= P.FecharEm)
		{
			P.FecharEm = -1.f;
			MudarAlvo(i, false);
		}
		const float Meta = P.bAberta ? 1.f : 0.f;
		if (P.Abertura == Meta) continue;
		P.Abertura = FMath::FInterpConstantTo(P.Abertura, Meta, DeltaTime, 1.f / P.Segundos);
		Aplicar(P);
	}
}

// ======================= montagem =======================

USceneComponent* UPartesMoveis::PivoDe(int32 Indice) const
{
	return Lista.IsValidIndex(Indice) ? Lista[Indice].Pivo.Get() : nullptr;
}

FString UPartesMoveis::NomeDe(int32 Indice) const
{
	return Lista.IsValidIndex(Indice) ? Lista[Indice].Nome : FString();
}

bool UPartesMoveis::MedidasGaveta(int32 Indice, FVector& LAP) const
{
	if (!Lista.IsValidIndex(Indice) || Lista[Indice].Medidas.IsNearlyZero()) return false;
	LAP = Lista[Indice].Medidas;
	return true;
}

void UPartesMoveis::LimparRecheio(int32 Indice)
{
	USceneComponent* Piv = PivoDe(Indice);
	if (!Piv) return;
	// Copia: destruir mexe na lista de filhos do pivo.
	TArray<USceneComponent*> Filhos;
	Piv->GetChildrenComponents(false, Filhos);
	for (USceneComponent* Filho : Filhos)
	{
		UStaticMeshComponent* Malha = Cast<UStaticMeshComponent>(Filho);
		if (Malha && !Malha->ComponentHasTag(TagEstrutura())) Malha->DestroyComponent();
	}
}

void UPartesMoveis::Miravel(UPrimitiveComponent* Peca, bool bSolida)
{
	if (!Peca) return;
	Peca->SetCollisionEnabled(bSolida ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::QueryOnly);
	if (bSolida) Peca->SetCollisionResponseToAllChannels(ECR_Block);
	else
	{
		Peca->SetCollisionResponseToAllChannels(ECR_Ignore);
		Peca->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
}

USceneComponent* UPartesMoveis::NovoPivo(const FVector& PosCm, const FRotator& Giro)
{
	AActor* Dono = GetOwner();
	if (!Dono) return nullptr;
	USceneComponent* Novo = NewObject<USceneComponent>(Dono);
	Novo->SetMobility(EComponentMobility::Movable);
	Novo->SetupAttachment(Dono->GetRootComponent());
	Novo->SetRelativeLocationAndRotation(PosCm, Giro);
	Novo->RegisterComponent();
	return Novo;
}

UStaticMeshComponent* UPartesMoveis::NovaPeca(USceneComponent* Pai, UStaticMesh* Malha, const FVector& PosCm, const FRotator& Giro, const FVector& Escala, UMaterialInterface* Mat)
{
	AActor* Dono = GetOwner();
	if (!Dono || !Pai) return nullptr;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Dono);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(Pai);
	C->SetStaticMesh(Malha);
	C->SetRelativeLocationAndRotation(PosCm, Giro);
	C->SetRelativeScale3D(Escala);
	if (Mat) C->SetMaterial(0, Mat);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->RegisterComponent();
	return C;
}

int32 UPartesMoveis::NovaGaveta(const FString& Nome, const FString& Conteudo, UStaticMesh* MalhaCubo, const FVector& FrenteCm, const FVector& Direcao,
	float L, float A, float P, float CursoCm, UMaterialInterface* MatFrente, UMaterialInterface* MatCaixa, UMaterialInterface* MatPuxador)
{
	const FVector Dir = FVector(Direcao.X, Direcao.Y, 0.f).GetSafeNormal();
	USceneComponent* G = NovoPivo(FrenteCm, FRotator(0.f, Dir.Rotation().Yaw, 0.f));
	if (!G) return INDEX_NONE;
	// Malha basica = cubo de 100 cm: escala = medida em cm / 100.
	const float AltCaixa = A * 0.75f;
	const float ZCaixa = -A * 0.5f + AltCaixa * 0.5f;
	UStaticMeshComponent* Frente = NovaPeca(G, MalhaCubo, FVector(-PM_FRENTE * 0.5f, 0.f, 0.f), FRotator::ZeroRotator, FVector(PM_FRENTE, L, A) / 100.f, MatFrente);
	NovaPeca(G, MalhaCubo, FVector(-P * 0.5f, 0.f, -A * 0.5f + PM_TABUA * 0.5f), FRotator::ZeroRotator, FVector(P - PM_FRENTE, L - 2.f * PM_TABUA, PM_TABUA) / 100.f, MatCaixa);
	for (float S : { -1.f, 1.f })
		NovaPeca(G, MalhaCubo, FVector(-P * 0.5f, S * (L * 0.5f - PM_TABUA * 0.5f - 0.5f), ZCaixa), FRotator::ZeroRotator, FVector(P - PM_FRENTE, PM_TABUA, AltCaixa) / 100.f, MatCaixa);
	NovaPeca(G, MalhaCubo, FVector(-P + PM_TABUA * 0.5f, 0.f, ZCaixa), FRotator::ZeroRotator, FVector(PM_TABUA, L - 2.f * PM_TABUA, AltCaixa) / 100.f, MatCaixa);
	// Puxador: barrinha deitada na frente.
	NovaPeca(G, MalhaCubo, FVector(1.2f, 0.f, 0.f), FRotator::ZeroRotator, FVector(1.2f, FMath::Min(14.f, L * 0.3f), 1.2f) / 100.f, MatPuxador);
	Miravel(Frente, false);
	// Marca a estrutura (o recheio pode ser trocado depois sem mexer nela: LimparRecheio).
	TArray<USceneComponent*> Estrutura;
	G->GetChildrenComponents(false, Estrutura);
	for (USceneComponent* Peca : Estrutura)
		if (Peca) Peca->ComponentTags.AddUnique(TagEstrutura());
	const int32 I = Adicionar(Nome, ETipoParte::Gaveta, G, Dir * CursoCm, FRotator::ZeroRotator, 0.35f);
	Lista[I].Medidas = FVector(L, A, P);
	Alvo(I, Frente);
	DefinirConteudo(I, Conteudo);
	return I;
}
