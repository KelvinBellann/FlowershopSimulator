#include "FlorGameMode.h"
#include "JogadorFP.h"
#include "FlorHUD.h"
#include "MundoFlor.h"
#include "Engine/World.h"

AFlorGameMode::AFlorGameMode()
{
	DefaultPawnClass = AJogadorFP::StaticClass();
	HUDClass = AFlorHUD::StaticClass();
}

void AFlorGameMode::StartPlay()
{
	// O mundo vem antes do jogador nascer, para ele cair no chao certo.
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GetWorld()->SpawnActor<AMundoFlor>(AMundoFlor::StaticClass(), FTransform::Identity, P);
	Super::StartPlay();
}
