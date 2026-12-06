// UFlorTela (agente UI): render target desenhado com FlorUI e quad com UV certo para murais e paineis 3D.
#include "FlorTela.h"
#include "FlorUI.h"
#include "Engine/Canvas.h"
#include "Engine/CanvasRenderTarget2D.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"

// ======================= tela em render target =======================

UFlorTela* UFlorTela::Criar(UObject* Dono, int32 Largura, int32 Altura, TFunction<void(UCanvas*, float, float)> Funcao, float Brilho)
{
	if (!Dono) return nullptr;
	UFlorTela* T = NewObject<UFlorTela>(Dono);
	T->Desenho = MoveTemp(Funcao);
	T->Alvo = UCanvasRenderTarget2D::CreateCanvasRenderTarget2D(Dono, UCanvasRenderTarget2D::StaticClass(), FMath::Max(64, Largura), FMath::Max(64, Altura));
	if (T->Alvo)
	{
		T->Alvo->ClearColor = FlorUI::VerdeEscuro;
		T->Alvo->OnCanvasRenderTargetUpdate.AddDynamic(T, &UFlorTela::AoDesenhar);
	}
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Floricultura/Materiais/M_UI_Tela.M_UI_Tela"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Base && T->Alvo)
	{
		T->Mat = UMaterialInstanceDynamic::Create(Base, T);
		if (T->Mat)
		{
			T->Mat->SetTextureParameterValue(TEXT("Tex"), T->Alvo);
			T->Mat->SetScalarParameterValue(TEXT("Brilho"), Brilho);
		}
	}
	T->Redesenhar();
	return T;
}

UMaterialInterface* UFlorTela::Material() const
{
	return Mat;
}

void UFlorTela::Redesenhar()
{
	if (Alvo) Alvo->UpdateResource();
}

void UFlorTela::DefinirBrilho(float Brilho)
{
	if (Mat) Mat->SetScalarParameterValue(TEXT("Brilho"), Brilho);
}

void UFlorTela::AoDesenhar(UCanvas* Canvas, int32 Largura, int32 Altura)
{
	if (!Canvas) return;
	FlorUI::Retangulo(Canvas, 0.f, 0.f, static_cast<float>(Largura), static_cast<float>(Altura), FlorUI::VerdeEscuro);
	if (Desenho) Desenho(Canvas, static_cast<float>(Largura), static_cast<float>(Altura));
}

UProceduralMeshComponent* UFlorTela::Quadro(AActor* Dono, USceneComponent* Pai, const FTransform& Centro, float LarguraCm, float AlturaCm, UMaterialInterface* MatQuadro, bool bMiravel)
{
	if (!Dono) return nullptr;
	UProceduralMeshComponent* Q = NewObject<UProceduralMeshComponent>(Dono);
	if (!Q) return nullptr;
	if (Pai) Q->SetupAttachment(Pai);
	Q->SetRelativeTransform(Centro);
	// Face para +X local; quem olha de frente ve a largura crescendo para -Y (direita dele) e a altura em +Z.
	// Triangulos no sentido horario vistos de frente (face da frente na Unreal).
	const float MW = LarguraCm * 0.5f, MH = AlturaCm * 0.5f;
	const TArray<FVector> V = { FVector(0.f, MW, MH), FVector(0.f, -MW, MH), FVector(0.f, -MW, -MH), FVector(0.f, MW, -MH) };
	const TArray<int32> Tri = { 0, 1, 2, 0, 2, 3 };
	const TArray<FVector> N = { FVector(1.f, 0.f, 0.f), FVector(1.f, 0.f, 0.f), FVector(1.f, 0.f, 0.f), FVector(1.f, 0.f, 0.f) };
	const TArray<FVector2D> UV = { FVector2D(0.f, 0.f), FVector2D(1.f, 0.f), FVector2D(1.f, 1.f), FVector2D(0.f, 1.f) };
	const TArray<FLinearColor> Cores = { FLinearColor::White, FLinearColor::White, FLinearColor::White, FLinearColor::White };
	const FProcMeshTangent Tg(0.f, -1.f, 0.f);
	const TArray<FProcMeshTangent> Tangentes = { Tg, Tg, Tg, Tg };
	Q->CreateMeshSection_LinearColor(0, V, Tri, N, UV, Cores, Tangentes, bMiravel);
	if (MatQuadro) Q->SetMaterial(0, MatQuadro);
	Q->SetCastShadow(false);
	if (bMiravel)
	{
		Q->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Q->SetCollisionResponseToAllChannels(ECR_Ignore);
		Q->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
	else Q->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Q->RegisterComponent();
	return Q;
}
