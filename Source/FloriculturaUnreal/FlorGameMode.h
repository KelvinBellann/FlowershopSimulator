#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FlorGameMode.generated.h"

/** Modo de jogo do prototipo: monta o mundo inteiro por codigo ao comecar (o mapa e vazio). */
UCLASS()
class FLORICULTURAUNREAL_API AFlorGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFlorGameMode();
	virtual void StartPlay() override;
};
