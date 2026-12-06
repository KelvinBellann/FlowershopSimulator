#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "JogadorFP.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UStaticMesh;

/** Jogador em primeira pessoa: WASD, mouse, Shift corre, Espaco pula, E usa, R rega, 1-4 vistas, T +1 hora, V velocidade, H atendente, F5 salva. */
UCLASS()
class FLORICULTURAUNREAL_API AJogadorFP : public ACharacter
{
	GENERATED_BODY()

public:
	AJogadorFP();
	virtual void Tick(float Dt) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Entrada) override;

	UPROPERTY(VisibleAnywhere)
	UCameraComponent* Camera;

	/** Texto do que esta na mira (desenhado pelo HUD). */
	FString Dica;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* NaMao;

	void IrPara(const FVector& Pos, float Yaw);
	void Segurar(UStaticMesh* Malha, float Escala);
	/** Montagem de buques (ABuques): mostra o cursor, para e trava o movimento e o olhar; false restaura. */
	void ModoMontagem(bool bLigar);

private:
	void Frente(float V);
	void Lado(float V);
	void OlharLado(float V);
	void OlharCima(float V);
	void CorrerInicio();
	void CorrerFim();
	void Usar();
	void Vista1();
	void Vista2();
	void Vista3();
	void Vista4();
	void AvancarHora();
	void Regar();
	void Velocidade();
	void Atendente();
	void Salvar();
	bool Mirar(FVector& Ini, FVector& Dir, FHitResult& Hit) const;
};
