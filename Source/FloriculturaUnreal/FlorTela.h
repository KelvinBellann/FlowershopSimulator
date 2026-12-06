#pragma once

// Tela em render target (agente UI): murais e paineis 3D desenhados com o FlorUI. Contrato: /home/claude/ue/API_UI.md.

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "FlorTela.generated.h"

class UCanvas;
class UCanvasRenderTarget2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class USceneComponent;
class AActor;

/**
 * Tela em render target para murais/paineis 3D: voce desenha com FlorUI num UCanvas (mesmo codigo do HUD)
 * e ela aparece num quadro na parede. So redesenha quando voce chama Redesenhar() (barato: nada por quadro).
 * Uso: Tela = UFlorTela::Criar(this, 1024, 640, [this](UCanvas* C, float W, float H){ ... });
 *      UFlorTela::Quadro(this, Raiz, Transform, 160.f, 100.f, Tela->Material());
 *      ... quando os dados mudam: Tela->Redesenhar();
 * Material /Game/Floricultura/Materiais/M_UI_Tela (Content/Python/etapa_ui.py, parametros Tex e Brilho).
 * Sem o material: Material() devolve nullptr (use um plano B, ex.: textos 3D).
 */
UCLASS()
class FLORICULTURAUNREAL_API UFlorTela : public UObject
{
	GENERATED_BODY()

public:
	static UFlorTela* Criar(UObject* Dono, int32 Largura, int32 Altura, TFunction<void(UCanvas*, float, float)> Funcao, float Brilho = 0.2f);
	UMaterialInterface* Material() const;
	/** Pede um redesenho (vale no proximo quadro). */
	void Redesenhar();
	/** Brilho emissivo (0 = so luz da cena; 1 = tela digital acesa). */
	void DefinirBrilho(float Brilho);
	/**
	 * Quad (malha procedural) com UV certo: centro no Transform (cm, relativo ao Pai), face para +X local,
	 * largura em Y local e altura em Z local. Sem colisao de fisica; bloqueia so a mira (Visibility) se bMiravel.
	 */
	static UProceduralMeshComponent* Quadro(AActor* Dono, USceneComponent* Pai, const FTransform& Centro, float LarguraCm, float AlturaCm, UMaterialInterface* MatQuadro, bool bMiravel = true);

	UPROPERTY()
	UCanvasRenderTarget2D* Alvo = nullptr;
	UPROPERTY()
	UMaterialInstanceDynamic* Mat = nullptr;

private:
	UFUNCTION()
	void AoDesenhar(UCanvas* Canvas, int32 Largura, int32 Altura);

	TFunction<void(UCanvas*, float, float)> Desenho;
};
