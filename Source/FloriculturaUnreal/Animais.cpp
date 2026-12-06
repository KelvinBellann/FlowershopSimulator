// Etapa 8: animais de enfeite.
#include "Animais.h"
#include "MundoFlor.h"
#include "Components/InstancedStaticMeshComponent.h"

AAnimais::AAnimais()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
}

void AAnimais::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	CriarBorboletas();
}

void AAnimais::Tick(float Dt)
{
	Super::Tick(Dt);
	if (M) AnimarBorboletas(GetWorld()->GetTimeSeconds());
}

void AAnimais::CriarBorboletas()
{
	const TCHAR* Cores[] = { TEXT("#ff8c1a"), TEXT("#ffd23f"), TEXT("#3a7bff"), TEXT("#fdfdfd"), TEXT("#e2477e") };
	struct FZona { FVector C; FVector Meia; int32 N; };
	const FZona Zonas[] = {
		{ AMundoFlor::U(0.f, 1.45f, -42.f), FVector(1450.f, 600.f, 25.f), 22 },   // por cima das bancadas da estufa
		{ AMundoFlor::U(0.f, 0.95f, 14.6f), FVector(50.f, 520.f, 20.f), 8 },       // canteiros da frente da loja
		{ AMundoFlor::U(-4.3f, 0.95f, -23.3f), FVector(40.f, 300.f, 20.f), 5 },
		{ AMundoFlor::U(-6.7f, 0.85f, 9.f), FVector(380.f, 40.f, 15.f), 4 },
		{ AMundoFlor::U(6.7f, 0.85f, 9.f), FVector(380.f, 40.f, 15.f), 4 },
	};
	FRandomStream R(99);
	for (const FZona& Z : Zonas)
		for (int32 n = 0; n < Z.N; n++)
		{
			UInstancedStaticMeshComponent* G = M->Grupo(M->MalhaBasica(0), M->Cor(Cores[R.RandHelper(UE_ARRAY_COUNT(Cores))], 0.7f), TEXT("borboleta"), false, false);
			if (G->Mobility != EComponentMobility::Movable) G->SetMobility(EComponentMobility::Movable);
			FBorboleta B;
			B.Grupo = G;
			B.Centro = Z.C + FVector(R.FRandRange(-1.f, 1.f) * Z.Meia.X, R.FRandRange(-1.f, 1.f) * Z.Meia.Y, R.FRandRange(-1.f, 1.f) * Z.Meia.Z);
			B.Raio = R.FRandRange(35.f, 95.f);
			B.Fase = R.FRand() * 100.f;
			B.Vel = R.FRandRange(0.35f, 0.75f);
			B.AsaE = G->AddInstance(FTransform::Identity);
			B.AsaD = G->AddInstance(FTransform::Identity);
			Borboletas.Add(B);
		}
	AnimarBorboletas(0.f);
}

void AAnimais::AnimarBorboletas(float T)
{
	TSet<UInstancedStaticMeshComponent*> Sujos;
	for (const FBorboleta& B : Borboletas)
	{
		if (!B.Grupo) continue;
		// Voo em laco irregular, subindo e descendo, sempre virada para onde vai.
		const float A = T * B.Vel + B.Fase;
		const FVector P = B.Centro + FVector(FMath::Cos(A) * B.Raio, FMath::Sin(A * 1.37f) * B.Raio * 0.8f, FMath::Sin(A * 2.3f) * 16.f);
		const FVector V(-FMath::Sin(A) * B.Raio, FMath::Cos(A * 1.37f) * 1.37f * B.Raio * 0.8f, 0.f);
		const FQuat Corpo(FRotator(0.f, V.Rotation().Yaw, 0.f));
		const float Bate = 12.f + 62.f * FMath::Abs(FMath::Sin(T * 13.f + B.Fase * 3.f));
		for (int32 Lado : { -1, 1 })
		{
			const FQuat Asa = Corpo * FQuat(FRotator(0.f, 0.f, Lado * Bate));
			const FVector Pos = P + Asa.RotateVector(FVector(0.f, Lado * 3.1f, 0.f));
			B.Grupo->UpdateInstanceTransform(Lado < 0 ? B.AsaE : B.AsaD, FTransform(Asa, Pos, FVector(0.055f, 0.06f, 0.003f)), false, false, true);
		}
		Sujos.Add(B.Grupo);
	}
	for (UInstancedStaticMeshComponent* G : Sujos) G->MarkRenderStateDirty();
}
