#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Animais.generated.h"

class AMundoFlor;
class UInstancedStaticMeshComponent;

/** Borboleta decorativa: voa em laco em volta de um ponto batendo as asas (duas instancias). */
struct FBorboleta
{
	UInstancedStaticMeshComponent* Grupo = nullptr;
	int32 AsaE = INDEX_NONE;
	int32 AsaD = INDEX_NONE;
	FVector Centro;
	float Raio = 80.f;
	float Fase = 0.f;
	float Vel = 0.5f;
};

/** Etapa 8: animais de enfeite (borboletas, abelhas...) voando pelas flores, estufas e canteiros. */
UCLASS()
class FLORICULTURAUNREAL_API AAnimais : public AActor
{
	GENERATED_BODY()

public:
	AAnimais();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

private:
	UPROPERTY()
	AMundoFlor* M;

	TArray<FBorboleta> Borboletas;

	void CriarBorboletas();
	void AnimarBorboletas(float T);
};
