#include "JogadorFP.h"
#include "MundoFlor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AJogadorFP::AJogadorFP()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(32.f, 88.f);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, 72.f));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(80.f);
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->MaxWalkSpeed = 320.f;
	GetCharacterMovement()->JumpZVelocity = 420.f;
	GetCharacterMovement()->MaxStepHeight = 35.f;
	GetCharacterMovement()->SetWalkableFloorAngle(50.f);
	// Vaso carregado: aparece na frente da camera, embaixo e a direita.
	NaMao = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NaMao"));
	NaMao->SetupAttachment(Camera);
	NaMao->SetRelativeLocation(FVector(55.f, 20.f, -42.f));
	NaMao->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NaMao->SetCastShadow(false);
	NaMao->SetVisibility(false);
}

void AJogadorFP::Segurar(UStaticMesh* Malha, float Escala)
{
	NaMao->SetStaticMesh(Malha);
	NaMao->SetRelativeScale3D(FVector(Escala));
	NaMao->SetVisibility(Malha != nullptr);
}

void AJogadorFP::SetupPlayerInputComponent(UInputComponent* Entrada)
{
	Super::SetupPlayerInputComponent(Entrada);
	Entrada->BindAxis("Frente", this, &AJogadorFP::Frente);
	Entrada->BindAxis("Lado", this, &AJogadorFP::Lado);
	Entrada->BindAxis("OlharLado", this, &AJogadorFP::OlharLado);
	Entrada->BindAxis("OlharCima", this, &AJogadorFP::OlharCima);
	Entrada->BindAction("Pular", IE_Pressed, this, &ACharacter::Jump);
	Entrada->BindAction("Pular", IE_Released, this, &ACharacter::StopJumping);
	Entrada->BindAction("Correr", IE_Pressed, this, &AJogadorFP::CorrerInicio);
	Entrada->BindAction("Correr", IE_Released, this, &AJogadorFP::CorrerFim);
	Entrada->BindAction("Usar", IE_Pressed, this, &AJogadorFP::Usar);
	Entrada->BindAction("Vista1", IE_Pressed, this, &AJogadorFP::Vista1);
	Entrada->BindAction("Vista2", IE_Pressed, this, &AJogadorFP::Vista2);
	Entrada->BindAction("Vista3", IE_Pressed, this, &AJogadorFP::Vista3);
	Entrada->BindAction("Vista4", IE_Pressed, this, &AJogadorFP::Vista4);
	Entrada->BindAction("Hora", IE_Pressed, this, &AJogadorFP::AvancarHora);
	Entrada->BindAction("Regar", IE_Pressed, this, &AJogadorFP::Regar);
	Entrada->BindAction("Velocidade", IE_Pressed, this, &AJogadorFP::Velocidade);
	Entrada->BindAction("Atendente", IE_Pressed, this, &AJogadorFP::Atendente);
	Entrada->BindAction("Salvar", IE_Pressed, this, &AJogadorFP::Salvar);
}

void AJogadorFP::Frente(float V)
{
	if (V != 0.f) AddMovementInput(FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::X), V);
}

void AJogadorFP::Lado(float V)
{
	if (V != 0.f) AddMovementInput(FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y), V);
}

void AJogadorFP::OlharLado(float V) { AddControllerYawInput(V); }
void AJogadorFP::OlharCima(float V) { AddControllerPitchInput(V); }
void AJogadorFP::CorrerInicio() { GetCharacterMovement()->MaxWalkSpeed = 600.f; }
void AJogadorFP::CorrerFim() { GetCharacterMovement()->MaxWalkSpeed = 320.f; }

void AJogadorFP::ModoMontagem(bool bLigar)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return;
	GetCharacterMovement()->StopMovementImmediately();
	// Contadores da engine: cada true precisa de um false.
	PC->SetIgnoreMoveInput(bLigar);
	PC->SetIgnoreLookInput(bLigar);
	PC->bShowMouseCursor = bLigar;
	if (bLigar)
	{
		FInputModeGameAndUI Modo;
		Modo.SetHideCursorDuringCapture(false);
		Modo.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		PC->SetInputMode(Modo);
	}
	else PC->SetInputMode(FInputModeGameOnly());
}

void AJogadorFP::IrPara(const FVector& Pos, float Yaw)
{
	SetActorLocation(Pos, false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* C = GetController()) C->SetControlRotation(FRotator(-6.f, Yaw, 0.f));
}

static AMundoFlor* AcharMundo(UWorld* W)
{
	TActorIterator<AMundoFlor> It(W);
	return It ? *It : nullptr;
}

void AJogadorFP::Vista1() { if (AMundoFlor* M = AcharMundo(GetWorld())) M->Vista(this, 1); }
void AJogadorFP::Vista2() { if (AMundoFlor* M = AcharMundo(GetWorld())) M->Vista(this, 2); }
void AJogadorFP::Vista3() { if (AMundoFlor* M = AcharMundo(GetWorld())) M->Vista(this, 3); }
void AJogadorFP::Vista4() { if (AMundoFlor* M = AcharMundo(GetWorld())) M->Vista(this, 4); }
void AJogadorFP::AvancarHora() { if (AMundoFlor* M = AcharMundo(GetWorld())) M->AvancarHora(1.f); }

void AJogadorFP::Velocidade() { if (AMundoFlor* M = AcharMundo(GetWorld())) M->TrocarVelocidade(); }
void AJogadorFP::Atendente() { if (AMundoFlor* M = AcharMundo(GetWorld())) M->TrocarAtendente(); }
void AJogadorFP::Salvar() { if (AMundoFlor* M = AcharMundo(GetWorld())) M->Salvar(true); }

bool AJogadorFP::Mirar(FVector& Ini, FVector& Dir, FHitResult& Hit) const
{
	Ini = Camera->GetComponentLocation();
	Dir = Camera->GetForwardVector();
	FCollisionQueryParams Q(TEXT("Mira"), true, this);
	return GetWorld()->LineTraceSingleByChannel(Hit, Ini, Ini + Dir * 350.f, ECC_Visibility, Q);
}

void AJogadorFP::Usar()
{
	if (AMundoFlor* M = AcharMundo(GetWorld()))
	{
		FVector Ini, Dir;
		FHitResult Hit;
		const bool bHit = Mirar(Ini, Dir, Hit);
		M->Usar(this, Ini, Dir, bHit ? &Hit : nullptr);
	}
}

void AJogadorFP::Regar()
{
	if (AMundoFlor* M = AcharMundo(GetWorld()))
	{
		FVector Ini, Dir;
		FHitResult Hit;
		const bool bHit = Mirar(Ini, Dir, Hit);
		M->Regar(this, Ini, Dir, bHit ? &Hit : nullptr);
	}
}

void AJogadorFP::Tick(float Dt)
{
	Super::Tick(Dt);
	Dica.Reset();
	if (AMundoFlor* M = AcharMundo(GetWorld()))
	{
		FVector Ini, Dir;
		FHitResult Hit;
		const bool bHit = Mirar(Ini, Dir, Hit);
		Dica = M->DicaMira(Ini, Dir, bHit ? &Hit : nullptr);
	}
	if (GetActorLocation().Z < -1000.f) IrPara(FVector(-1500.f, 0.f, 120.f), 180.f);
}
