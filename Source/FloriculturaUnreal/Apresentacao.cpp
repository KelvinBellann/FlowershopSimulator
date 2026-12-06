// Apresentacao do jogo (agente ONBOARDING): intro cinematografica do jogo novo, revista pela Ajuda (I e depois U).
// A camera e o proprio ator: cada cena e um movimento curto (curva quadratica + easing suave, giro por quaternion) num
// espaco so; entre as cenas, fade preto e corte seco (nunca atravessa parede). Durante a intro o relogio do jogo fica
// parado (M->CustomTimeDilation = 0: sem minutos, sem clientes novos), o jogador nao anda nem usa nada e o HUD normal
// some. Sol "amanhecendo" so no visual (a hora do jogo nao muda). Legendas e pergunta final com FlorUI.
// Design: /home/claude/ue/TUTORIAL_DESIGN.md. Contrato: /home/claude/ue/API_TUTORIAL.md.
#include "Apresentacao.h"
#include "MundoFlor.h"
#include "JogadorFP.h"
#include "Assistente.h"
#include "Doca.h"
#include "Loja.h"
#include "Lixeira.h"
#include "Precos.h"
#include "FlorUI.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/Canvas.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	// ---------- ritmo (s) ----------
	constexpr float APR_FADE_PRIMEIRO = 1.6f;      // a primeira cena nasce do preto mais devagar
	constexpr float APR_FADE_ENTRA = 0.6f;
	constexpr float APR_FADE_SAI = 0.55f;
	constexpr float APR_LEGENDA_ENTRA = 0.8f;      // a legenda aparece depois do fade
	constexpr float APR_LEGENDA_FADE = 0.45f;
	constexpr float APR_LEGENDA_SAI = 0.75f;       // some antes do fim da cena
	constexpr float APR_TITULO_ENTRA = 1.0f, APR_SUBTITULO_ENTRA = 1.9f;
	constexpr float APR_PULO_FADE = 0.3f;          // preto rapido ao pular
	constexpr float APR_PULO_TRAVA = 0.35f;        // s no comeco em que nada pula (tecla que ja vinha apertada)
	constexpr float APR_CLIQUE_TRAVA = 1.5f;       // s antes do clique pular (o 1o clique no PIE so foca a janela)
	constexpr float APR_LETTERBOX = 0.1f;          // altura de cada faixa preta (fracao da tela)
	constexpr float APR_LETTERBOX_VEL = 1.4f;      // fracao por s
	constexpr float APR_SAIDA_BLEND = 0.7f;        // s de blend da camera para o olho do jogador
	constexpr float APR_SAIDA_CORTE = 0.35f;       // s de preto antes do corte (jogador longe da camera)
	constexpr float APR_SAIDA_CLAREIA = 0.45f;     // s clareando depois do corte
	constexpr float APR_PERTO_CM = 150.f;          // camera final perto do olho do jogador: blend em vez de corte
	constexpr float APR_PERGUNTA_ESCURO = 0.45f;   // escurece a cena atras da pergunta
	constexpr float APR_PERGUNTA_TRAVA = 0.4f;     // s antes de aceitar resposta (o Espaco do pulo nao responde)
	constexpr float APR_PERGUNTA_CLAREIA = 0.5f;   // s para o preto do pulo sumir atras da pergunta

	// ---------- sol (so a rotacao; mesma conta do AMundoFlor::PosicionarSol) ----------
	constexpr float APR_HORA_AMANHECER = 6.35f;
	constexpr float APR_HORA_DIA_MAX = 17.5f;      // fora de 6h20..17h30 o sol nao e mexido
	constexpr float APR_SOL_ELEVACAO = 62.f, APR_SOL_AZIMUTE = 100.f, APR_SOL_GIRO = 90.f;

	// ---------- som ----------
	constexpr float APR_VOL_AMBIENTE = 0.45f;
	constexpr float APR_SOM_FADE = 1.5f, APR_SOM_SAI = 1.2f;
	constexpr float APR_VOL_SINO = 0.5f;
	constexpr float APR_SINO_EM = 1.2f;            // s depois do comeco da ultima cena

	// ---------- caminhao da cena da doca (metros Unity; mesma faixa do patio que os caminhoes da Doca usam) ----------
	constexpr int32 APR_CAMINHAO_TIPO = 1, APR_CAMINHAO_EMPRESA = 0, APR_CAMINHAO_SEMENTE = 2026;
	constexpr float APR_CAMINHAO_Z = -2.f;                             // DOCA_PATIO_FAIXA_Z
	constexpr float APR_CAMINHAO_X0 = 11.f, APR_CAMINHAO_X1 = 27.f;    // eixo traseiro: entra e para
	constexpr float APR_CAMINHAO_CHEGA = 0.82f;                        // fracao da cena em que ele para

	// ---------- jogo novo: o jogador nasce na porta da loja, de frente para dentro ----------
	constexpr float APR_PORTA_X = 0.6f, APR_PORTA_Y = 1.0f, APR_PORTA_Z = 16.4f, APR_PORTA_YAW = 180.f;
	constexpr float APR_OLHO_Y = 1.62f, APR_OLHO_PITCH = -6.f;         // olho do jogador parado na porta (rever)
	constexpr float APR_FOV_JOGADOR = 80.f;                            // = AJogadorFP::Camera

	// ---------- HUD (px a 1080p, x Escala) ----------
	constexpr float APR_TAM_TITULO = 112.f, APR_TAM_SUBTITULO = 34.f, APR_TAM_LEGENDA = 46.f;
	constexpr float APR_TAM_ICONE_LEGENDA = 54.f, APR_TAM_ICONE_TITULO = 76.f;
	constexpr float APR_TAM_RODAPE = 17.f;
	constexpr float APR_PONTO = 4.f, APR_PONTO_PASSO = 18.f;
	constexpr float APR_PERGUNTA_W = 640.f, APR_PERGUNTA_H = 318.f;
	constexpr float APR_BOTAO_SIM_W = 250.f, APR_BOTAO_NAO_W = 190.f, APR_BOTAO_H = 66.f;

	/** Uma cena do roteiro (metros Unity x, y, z): camera de PA a PB, mirando de AA a AB. */
	struct FAprRoteiro
	{
		float PA[3];
		float PB[3];
		float AA[3];
		float AB[3];
		float FovA, FovB, Dur;
		float Arco;              // curva do caminho: fracao da distancia para o lado (+ direita do movimento); 0 = reta
		const TCHAR* Legenda;
		EFlorIcone Icone;
		bool bCaminhao;
	};

	// Pontos escolhidos pelos mapas dos contratos (BRIEF_AGENTES, API_DEPOSITO, Doca.cpp, Estufas.cpp): cada cena fica
	// num espaco so (rua, salao, deposito, patio da doca, corredor da estufa, ceu) e passa longe de paredes e postes.
	const FAprRoteiro APR_ROTEIRO[] = {
		// 0 fachada ao amanhecer, da calcada do outro lado da rua (z 27,6), deslizando para o meio
		{ { -6.5f, 2.6f, 27.4f }, { -1.5f, 2.1f, 27.0f }, { 0.6f, 2.2f, 14.f }, { 0.f, 2.4f, 14.f }, 62.f, 58.f, 8.5f, -0.08f, nullptr, EFlorIcone::Flor, false },
		// 1 salao: das vitrines (esquerda) para o caixa com a ajudante (direita)
		{ { 1.6f, 1.75f, 12.9f }, { 0.4f, 1.65f, 11.4f }, { -3.8f, 0.9f, 10.2f }, { 3.6f, 1.1f, 8.2f }, 72.f, 70.f, 7.5f, 0.f,
			TEXT("Defina precos e atenda clientes"), EFlorIcone::Carrinho, false },
		// 2 bancada de buques (mesa x 3,2 z 4,5) e quadro de post-its (x 5,3)
		{ { 1.0f, 1.7f, 6.9f }, { 2.0f, 1.45f, 5.9f }, { 3.2f, 0.95f, 4.5f }, { 3.9f, 1.1f, 4.4f }, 62.f, 56.f, 6.5f, 0.f,
			TEXT("Monte buques sob encomenda"), EFlorIcone::Buque, false },
		// 3 deposito: corredor livre (x -1,3..2), da porta da camara fria para o mural digital (x 5,9)
		{ { 0.7f, 2.05f, 3.3f }, { 1.4f, 1.75f, 2.2f }, { -1.6f, 1.2f, -0.9f }, { 5.9f, 1.5f, 1.75f }, 74.f, 70.f, 7.f, 0.f,
			TEXT("Encomende flores no mural digital"), EFlorIcone::Lista, false },
		// 4 doca: alto no canto do patio (acima dos caminhoes), olhando a plataforma; o caminhao entra pela faixa z -2
		{ { 43.5f, 6.2f, 7.f }, { 39.f, 5.2f, 2.f }, { 28.f, 1.f, -12.f }, { 27.f, 1.4f, -6.f }, 66.f, 64.f, 7.5f, 0.f,
			TEXT("Receba flores e venda no atacado"), EFlorIcone::Caminhao, true },
		// 5 Estufa 1 por dentro: corredor da porta (x 4), baixo para nao bater nos varais (2,4 m)
		{ { 4.f, 1.6f, -25.5f }, { 4.f, 1.5f, -31.5f }, { 2.8f, 0.9f, -38.f }, { 5.f, 1.0f, -44.f }, 72.f, 68.f, 7.f, 0.f,
			TEXT("Cultive nas estufas"), EFlorIcone::Estufa, false },
		// 6 voo alto (acima das estufas e das arvores) ate os lotes VENDE-SE (z -125)
		{ { 26.f, 18.f, -16.f }, { 20.f, 16.f, -100.f }, { 18.f, 0.f, -70.f }, { 0.f, 0.f, -140.f }, 64.f, 60.f, 7.f, 0.1f,
			TEXT("Cresca: compre novas estufas"), EFlorIcone::Muda, false },
		// 7 da calcada ate a porta da loja: termina no olho do jogador (jogo novo) ou na porta (rever)
		{ { 3.2f, 2.6f, 20.f }, { APR_PORTA_X, APR_OLHO_Y, APR_PORTA_Z }, { 0.f, 1.6f, 14.f }, { APR_PORTA_X, APR_OLHO_Y, 10.f }, 66.f, APR_FOV_JOGADOR, 6.5f, 0.f,
			TEXT("A floricultura e sua!"), EFlorIcone::Coracao, false },
	};
	constexpr int32 APR_N_CENAS = static_cast<int32>(UE_ARRAY_COUNT(APR_ROTEIRO));
	constexpr int32 APR_CENA_ESTUFA = 5;

	FVector APR_U(const float P[3]) { return AMundoFlor::U(P[0], P[1], P[2]); }

	/** Giro que olha de A para B. */
	FRotator APR_Olhar(const FVector& De, const FVector& Para)
	{
		const FVector D = Para - De;
		return D.IsNearlyZero() ? FRotator::ZeroRotator : D.Rotation();
	}

	/** Suave nas duas pontas (smootherstep): comeca e para sem tranco. */
	float APR_Suave(float U)
	{
		const float T = FMath::Clamp(U, 0.f, 1.f);
		return T * T * T * (T * (T * 6.f - 15.f) + 10.f);
	}

	/** Ponto da curva quadratica A -> B com controle C. */
	FVector APR_Curva(const FVector& A, const FVector& C, const FVector& B, float T)
	{
		const float U = 1.f - T;
		return A * (U * U) + C * (2.f * U * T) + B * (T * T);
	}

	bool APR_Dentro(float MX, float MY, const FVector2D& Pos, const FVector2D& Tam)
	{
		return MX >= Pos.X && MX <= Pos.X + Tam.X && MY >= Pos.Y && MY <= Pos.Y + Tam.Y;
	}
}

// ======================= montagem =======================

AApresentacao::AApresentacao()
{
	PrimaryActorTick.bCanEverTick = true;
	// Depois do AMundoFlor (TG_PrePhysics): o sol visual vence o PosicionarSol do quadro e a entrada ja foi lida.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetFieldOfView(APR_FOV_JOGADOR);
	RootComponent = Camera;
}

void AApresentacao::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	if (M->bJogoNovo) Tocar(true);
}

void AApresentacao::EndPlay(const EEndPlayReason::Type Motivo)
{
	// Ator destruido no meio da intro: nao deixa o jogador travado nem o relogio parado (no fim do mundo nao importa).
	if (Fase != EApresFase::Parada && Motivo == EEndPlayReason::Destroyed)
	{
		APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
		Destravar(PC, PC ? Cast<AJogadorFP>(PC->GetPawn()) : nullptr);
	}
	Super::EndPlay(Motivo);
}

void AApresentacao::MontarCenas()
{
	Cenas.Reset();
	DuracaoTotal = 0.f;
	for (int32 i = 0; i < APR_N_CENAS; i++)
	{
		const FAprRoteiro& R = APR_ROTEIRO[i];
		FApresCena C;
		C.PosA = APR_U(R.PA);
		C.PosB = APR_U(R.PB);
		C.GiroA = APR_Olhar(C.PosA, APR_U(R.AA));
		C.GiroB = APR_Olhar(C.PosB, APR_U(R.AB));
		C.FovA = R.FovA;
		C.FovB = R.FovB;
		C.Duracao = R.Dur;
		C.Legenda = R.Legenda ? FString(R.Legenda) : FString();
		C.Icone = R.Icone;
		C.bCaminhao = R.bCaminhao;
		C.Arco = R.Arco;
		Cenas.Add(C);
	}
	// Estufa 1 de verdade (a primeira publicada pela etapa das estufas): corredor da porta, de fora para o fundo.
	if (M->EstufasInfo.Num() > 0 && Cenas.IsValidIndex(APR_CENA_ESTUFA))
	{
		const FEstufaInfo& E = M->EstufasInfo[0];
		const FAprRoteiro& R = APR_ROTEIRO[APR_CENA_ESTUFA];
		const float DX = E.PortaX - R.PA[0], DZ = E.FrenteZ - (R.PA[2] + 1.5f);   // roteiro feito para porta x 4, frente z -24
		FApresCena& C = Cenas[APR_CENA_ESTUFA];
		C.PosA = AMundoFlor::U(R.PA[0] + DX, R.PA[1], R.PA[2] + DZ);
		C.PosB = AMundoFlor::U(R.PB[0] + DX, R.PB[1], R.PB[2] + DZ);
		C.GiroA = APR_Olhar(C.PosA, AMundoFlor::U(R.AA[0] + DX, R.AA[1], R.AA[2] + DZ));
		C.GiroB = APR_Olhar(C.PosB, AMundoFlor::U(R.AB[0] + DX, R.AB[1], R.AB[2] + DZ));
	}
	for (FApresCena& C : Cenas)
	{
		// Curva: o controle sai para o lado do movimento (dolly em arco); Arco 0 = reta. O lado de cada cena foi
		// escolhido para nao chegar perto de parede (a fachada arqueia para o lado da rua, longe das casas).
		const FVector Meio = (C.PosA + C.PosB) * 0.5f;
		const FVector Lado = FVector::CrossProduct(C.PosB - C.PosA, FVector::UpVector).GetSafeNormal();
		C.Meio = Meio + Lado * static_cast<float>(FVector::Dist(C.PosA, C.PosB)) * C.Arco;
		DuracaoTotal += C.Duracao;
	}
	DuracaoTotal = FMath::Max(DuracaoTotal, 1.f);
}

// ======================= tocar e parar =======================

void AApresentacao::Tocar(bool bJogoNovo)
{
	if (!M || Fase != EApresFase::Parada || !GetWorld()) return;
	bNovo = bJogoNovo;
	bPerguntar = bJogoNovo && M->Assistente && M->Assistente->PassoAPassoNaoPerguntado();
	MontarCenas();
	Fase = EApresFase::Tocando;
	Cena = 0;
	TCena = 0.f;
	TTotal = 0.f;
	Relogio = 0.f;
	FaseT = 0.f;
	Preto = 1.f;
	Letterbox = bJogoNovo ? 1.f : 0.f;
	bPulando = false;
	bFreou = false;
	bSino = false;
	bJogadorLevado = false;
	bTrocouVista = false;
	HoraReal = M->HoraDoDia();
	// Relogio do jogo parado ja (mesmo antes do jogador nascer): nada de minutos, clientes ou contas.
	if (!bRelogioParado)
	{
		DilatacaoAntes = M->CustomTimeDilation > 0.f ? M->CustomTimeDilation : 1.f;
		M->CustomTimeDilation = 0.f;
		bRelogioParado = true;
	}
	// Caminhao da cena da doca (o mesmo modelo dos da Doca, sem a agenda dela). Fica guardado embaixo do chao.
	if (!Caminhao)
	{
		FActorSpawnParameters P;
		P.Owner = this;
		Caminhao = GetWorld()->SpawnActor<ACaminhao>(ACaminhao::StaticClass(), FTransform::Identity, P);
		if (Caminhao)
		{
			Caminhao->Montar(M, APR_CAMINHAO_TIPO, APR_CAMINHAO_EMPRESA, APR_CAMINHAO_SEMENTE);
			Caminhao->Ativar(false);
		}
	}
	TocarAmbiente();
	IniciarCena(0);
	PosicionarCamera();
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AJogadorFP* J = PC ? Cast<AJogadorFP>(PC->GetPawn()) : nullptr;
	if (PC && J) Travar(PC, J);
}

void AApresentacao::Travar(APlayerController* PC, AJogadorFP* J)
{
	if (bTravado || !PC || !J) return;
	bTravado = true;
	// So as teclas de pular valem: o Pawn sai da pilha de entrada (E, R, T, V, H, 1-4, F5...) e nao anda nem olha.
	J->DisableInput(PC);
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	if (J->GetCharacterMovement()) J->GetCharacterMovement()->StopMovementImmediately();
	// Cursor "ligado" mas invisivel: as ferramentas da mao (Manuseaveis) ignoram o clique com o cursor ligado,
	// entao o clique so pula a apresentacao.
	PC->bShowMouseCursor = true;
	PC->CurrentMouseCursor = EMouseCursor::None;
	// Teclas lidas no Tick de outros modulos (C precos, X lixeira) ficam paradas ate o fim (so etiquetas e tampas).
	bPrecosParado = M && M->Precos && M->Precos->IsActorTickEnabled();
	if (bPrecosParado) M->Precos->SetActorTickEnabled(false);
	bLixeiraParada = M && M->Lixeira && M->Lixeira->IsActorTickEnabled();
	if (bLixeiraParada) M->Lixeira->SetActorTickEnabled(false);
	PC->SetViewTarget(this);
}

void AApresentacao::Destravar(APlayerController* PC, AJogadorFP* J)
{
	if (bTravado && PC)
	{
		if (J) J->EnableInput(PC);
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		PC->bShowMouseCursor = false;
		PC->CurrentMouseCursor = PC->DefaultMouseCursor;
		PC->SetInputMode(FInputModeGameOnly());
		if (J && !bTrocouVista && PC->GetViewTarget() != J) PC->SetViewTarget(J);
	}
	bTravado = false;
	if (bPrecosParado && M && M->Precos) M->Precos->SetActorTickEnabled(true);
	if (bLixeiraParada && M && M->Lixeira) M->Lixeira->SetActorTickEnabled(true);
	bPrecosParado = false;
	bLixeiraParada = false;
	if (bRelogioParado && M)
	{
		M->CustomTimeDilation = DilatacaoAntes;
		M->PosicionarSol();
	}
	bRelogioParado = false;
	EsconderCaminhao();
	if (Caminhao)
	{
		Caminhao->Destroy();
		Caminhao = nullptr;
	}
	PararAmbiente();
	Fase = EApresFase::Parada;
	Preto = 0.f;
	Letterbox = 0.f;
}

// ======================= quadro a quadro =======================

void AApresentacao::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M || Fase == EApresFase::Parada) return;
	Relogio += Dt;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AJogadorFP* J = PC ? Cast<AJogadorFP>(PC->GetPawn()) : nullptr;
	if (!PC || !J) return;   // espera o jogador nascer (o relogio do jogo ja esta parado)
	if (!bTravado) Travar(PC, J);
	// Jogo novo: o jogador nasce na porta da loja (o AMundoFlor ja o pos na estufa neste mesmo quadro, antes de nos).
	if (bNovo && !bJogadorLevado)
	{
		J->IrPara(AMundoFlor::U(APR_PORTA_X, APR_PORTA_Y, APR_PORTA_Z), APR_PORTA_YAW);
		bJogadorLevado = true;
	}
	// O controlador pode trocar a vista sozinho (posse do Pawn): a camera da apresentacao manda ate a saida.
	if (Fase != EApresFase::Saindo && PC->GetViewTarget() != this) PC->SetViewTarget(this);
	switch (Fase)
	{
	case EApresFase::Tocando: AvancarCenas(Dt, PC, J); break;
	case EApresFase::Pergunta: LerPergunta(Dt, PC, J); break;
	case EApresFase::Saindo: AvancarSaida(Dt, PC, J); break;
	default: break;
	}
	if (Fase == EApresFase::Parada) return;
	const float AlvoFaixa = Fase == EApresFase::Saindo ? 0.f : 1.f;
	Letterbox = FMath::FInterpConstantTo(Letterbox, AlvoFaixa, Dt, APR_LETTERBOX_VEL);
	AplicarSol();
}

bool AApresentacao::TeclaPular(APlayerController* PC) const
{
	if (!PC || Relogio < APR_PULO_TRAVA) return false;
	return PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Enter)
		|| PC->WasInputKeyJustPressed(EKeys::Escape) || (Relogio >= APR_CLIQUE_TRAVA && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton));
}

void AApresentacao::AvancarCenas(float Dt, APlayerController* PC, AJogadorFP* J)
{
	if (bPulando)
	{
		PuloT += Dt;
		Preto = FMath::Max(PretoPulo, FMath::Clamp(PuloT / APR_PULO_FADE, 0.f, 1.f));
		if (PuloT >= APR_PULO_FADE)
		{
			IrParaFim(J);
			Fim(PC, J);
		}
		return;
	}
	if (TeclaPular(PC))
	{
		bPulando = true;
		PuloT = 0.f;
		PretoPulo = Preto;
		return;
	}
	TCena += Dt;
	TTotal += Dt;
	if (TCena >= Cenas[Cena].Duracao)
	{
		if (Cena + 1 >= Cenas.Num())
		{
			TCena = Cenas[Cena].Duracao;
			PosicionarCamera();
			Preto = 0.f;
			Fim(PC, J);
			return;
		}
		TCena -= Cenas[Cena].Duracao;
		IniciarCena(Cena + 1);
	}
	PosicionarCamera();
	AtualizarCaminhao(Dt);
	Preto = PretoDaCena();
	// Sino da porta na ultima cena (a loja "abre" para o jogador).
	if (!bSino && Cena == Cenas.Num() - 1 && TCena >= APR_SINO_EM)
	{
		bSino = true;
		if (USoundBase* Sino = M->CarregarSom(TEXT("sino_porta"))) UGameplayStatics::PlaySound2D(this, Sino, APR_VOL_SINO);
	}
}

void AApresentacao::IniciarCena(int32 Indice)
{
	Cena = FMath::Clamp(Indice, 0, Cenas.Num() - 1);
	if (!Cenas.IsValidIndex(Cena)) return;
	FApresCena& C = Cenas[Cena];
	// Ultima cena do jogo novo: termina exatamente no olho do jogador (a camera "entra" nele).
	if (Cena == Cenas.Num() - 1 && bNovo)
	{
		APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
		FVector Olho;
		FRotator Giro;
		if (OlhoDoJogador(PC ? Cast<AJogadorFP>(PC->GetPawn()) : nullptr, Olho, Giro))
		{
			C.PosB = Olho;
			C.GiroB = Giro;
			C.Meio = (C.PosA + C.PosB) * 0.5f;
		}
	}
	else if (Cena == Cenas.Num() - 1)
		C.GiroB = FRotator(APR_OLHO_PITCH, APR_PORTA_YAW, 0.f);
	if (C.bCaminhao && Caminhao)
	{
		bFreou = false;
		Caminhao->Ativar(true);
		Caminhao->Pousar(FVector2f(APR_CAMINHAO_X0, APR_CAMINHAO_Z), FVector2f(1.f, 0.f));
	}
	else EsconderCaminhao();
}

void AApresentacao::PosicionarCamera()
{
	if (!Cenas.IsValidIndex(Cena) || !Camera) return;
	const FApresCena& C = Cenas[Cena];
	const float T = APR_Suave(TCena / FMath::Max(C.Duracao, 0.01f));
	const FVector Pos = APR_Curva(C.PosA, C.Meio, C.PosB, T);
	const FQuat Giro = FQuat::Slerp(C.GiroA.Quaternion(), C.GiroB.Quaternion(), T);
	SetActorLocationAndRotation(Pos, Giro.Rotator());
	Camera->SetFieldOfView(FMath::Lerp(C.FovA, C.FovB, T));
}

float AApresentacao::PretoDaCena() const
{
	if (!Cenas.IsValidIndex(Cena)) return 0.f;
	const float Dur = Cenas[Cena].Duracao;
	const float Entra = Cena == 0 ? APR_FADE_PRIMEIRO : APR_FADE_ENTRA;
	const float AEntra = 1.f - FMath::Clamp(TCena / Entra, 0.f, 1.f);
	const bool bUltima = Cena == Cenas.Num() - 1;
	const float ASai = bUltima ? 0.f : FMath::Clamp((TCena - (Dur - APR_FADE_SAI)) / APR_FADE_SAI, 0.f, 1.f);
	return FMath::Max(AEntra, ASai);
}

float AApresentacao::AlfaLegenda() const
{
	if (!Cenas.IsValidIndex(Cena) || bPulando) return 0.f;
	const float Dur = Cenas[Cena].Duracao;
	const float Entra = FMath::Clamp((TCena - APR_LEGENDA_ENTRA) / APR_LEGENDA_FADE, 0.f, 1.f);
	const bool bUltima = Cena == Cenas.Num() - 1;
	const float Sai = bUltima ? 1.f : FMath::Clamp((Dur - APR_LEGENDA_SAI - TCena) / APR_LEGENDA_FADE, 0.f, 1.f);
	return Entra * Sai;
}

void AApresentacao::IrParaFim(AJogadorFP* J)
{
	(void)J;
	IniciarCena(Cenas.Num() - 1);
	TCena = Cenas.IsValidIndex(Cena) ? Cenas[Cena].Duracao : 0.f;
	TTotal = DuracaoTotal;
	PosicionarCamera();
	EsconderCaminhao();
	bPulando = false;
}

void AApresentacao::Fim(APlayerController* PC, AJogadorFP* J)
{
	if (bPerguntar)
	{
		Fase = EApresFase::Pergunta;
		FaseT = 0.f;
		PretoPulo = Preto;
		Escolha = 0;
		bMouseAntes = PC && PC->IsInputKeyDown(EKeys::LeftMouseButton);
		if (PC)
		{
			// Cursor visivel para clicar Sim/Nao (como as telas do mural e do painel).
			PC->bShowMouseCursor = true;
			PC->CurrentMouseCursor = PC->DefaultMouseCursor;
			FInputModeGameAndUI Modo;
			Modo.SetHideCursorDuringCapture(false);
			Modo.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
			PC->SetInputMode(Modo);
		}
		return;
	}
	Sair(PC, J);
}

// ======================= pergunta do fim (jogo novo) =======================

void AApresentacao::LerPergunta(float Dt, APlayerController* PC, AJogadorFP* J)
{
	FaseT += Dt;
	Preto = PretoPulo * (1.f - FMath::Clamp(FaseT / APR_PERGUNTA_CLAREIA, 0.f, 1.f));
	float MX = -1.f, MY = -1.f;
	if (PC) PC->GetMousePosition(MX, MY);
	Escolha = APR_Dentro(MX, MY, BotaoSimPos, BotaoSimTam) ? 0 : (APR_Dentro(MX, MY, BotaoNaoPos, BotaoNaoTam) ? 1 : -1);
	const bool bBotao = PC && PC->IsInputKeyDown(EKeys::LeftMouseButton);
	const bool bClique = bBotao && !bMouseAntes;
	bMouseAntes = bBotao;
	if (!PC || FaseT < APR_PERGUNTA_TRAVA) return;
	if (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::S) || (bClique && Escolha == 0))
		Responder(true, PC, J);
	else if (PC->WasInputKeyJustPressed(EKeys::N) || PC->WasInputKeyJustPressed(EKeys::Escape) || (bClique && Escolha == 1))
		Responder(false, PC, J);
}

void AApresentacao::Responder(bool bSim, APlayerController* PC, AJogadorFP* J)
{
	bPerguntar = false;
	if (M && M->Assistente) M->Assistente->ComecarPassoAPasso(bSim);
	Sair(PC, J);
}

// ======================= saida (volta para o jogador) =======================

void AApresentacao::Sair(APlayerController* PC, AJogadorFP* J)
{
	Fase = EApresFase::Saindo;
	FaseT = 0.f;
	bTrocouVista = false;
	PararAmbiente();
	if (PC)
	{
		// Cursor de novo invisivel (continua "ligado" ate o Destravar: o clique nao vaza para as ferramentas).
		PC->CurrentMouseCursor = EMouseCursor::None;
		PC->SetInputMode(FInputModeGameOnly());
	}
	FVector Olho;
	FRotator Giro;
	bCorte = !OlhoDoJogador(J, Olho, Giro) || FVector::Dist(Olho, GetActorLocation()) > APR_PERTO_CM;
	if (!bCorte && PC && J)
	{
		// A camera ja esta no olho do jogador: blend curto e o jogador nem percebe a troca.
		PC->SetViewTargetWithBlend(J, APR_SAIDA_BLEND, VTBlend_Cubic);
		bTrocouVista = true;
	}
	PretoPulo = Preto;
}

void AApresentacao::AvancarSaida(float Dt, APlayerController* PC, AJogadorFP* J)
{
	FaseT += Dt;
	if (bCorte)
	{
		// Jogador longe (rever no meio do jogo): escurece, troca a vista no preto e clareia.
		if (!bTrocouVista)
		{
			Preto = FMath::Max(PretoPulo, FMath::Clamp(FaseT / APR_SAIDA_CORTE, 0.f, 1.f));
			if (FaseT >= APR_SAIDA_CORTE && PC && J)
			{
				PC->SetViewTarget(J);
				bTrocouVista = true;
				FaseT = 0.f;
			}
			return;
		}
		Preto = 1.f - FMath::Clamp(FaseT / APR_SAIDA_CLAREIA, 0.f, 1.f);
		if (FaseT < APR_SAIDA_CLAREIA) return;
	}
	else
	{
		Preto = PretoPulo * (1.f - FMath::Clamp(FaseT / APR_SAIDA_BLEND, 0.f, 1.f));
		if (FaseT < APR_SAIDA_BLEND) return;
	}
	// Pronto: volta tudo, marca como vista e (jogo novo) grava o save ja com o passo a passo escolhido.
	const bool bGravar = bNovo;
	Destravar(PC, J);
	if (!M) return;
	M->bIntroVista = true;
	if (bGravar) M->Salvar(false);
}

bool AApresentacao::OlhoDoJogador(AJogadorFP* J, FVector& Pos, FRotator& Giro) const
{
	if (!J || !J->Camera) return false;
	Pos = J->Camera->GetComponentLocation();
	const AController* C = J->GetController();
	Giro = C ? C->GetControlRotation() : J->GetActorRotation();
	return true;
}

// ======================= mundo: caminhao, sol e som =======================

void AApresentacao::AtualizarCaminhao(float Dt)
{
	if (!Caminhao || !Cenas.IsValidIndex(Cena) || !Cenas[Cena].bCaminhao) return;
	// Entra devagar pela faixa do patio e para (desaceleracao constante): x = x0 + D (1 - (1 - u)^2).
	const float TChega = FMath::Max(Cenas[Cena].Duracao * APR_CAMINHAO_CHEGA, 0.1f);
	const float U = FMath::Clamp(TCena / TChega, 0.f, 1.f);
	const float Dist = APR_CAMINHAO_X1 - APR_CAMINHAO_X0;
	const float X = APR_CAMINHAO_X0 + Dist * (1.f - FMath::Square(1.f - U));
	const float Vel = U < 1.f ? 2.f * Dist * (1.f - U) / TChega : 0.f;
	const float Acel = U < 1.f ? -2.f * Dist / FMath::Square(TChega) : 0.f;
	Caminhao->Pousar(FVector2f(X, APR_CAMINHAO_Z), FVector2f(1.f, 0.f));
	Caminhao->Animar(Dt, Vel, 0.f, Acel, false, 0, false);
	if (U >= 1.f && !bFreou)
	{
		bFreou = true;
		Caminhao->FreioAr();
	}
}

void AApresentacao::EsconderCaminhao()
{
	if (Caminhao) Caminhao->Ativar(false);
}

void AApresentacao::AplicarSol() const
{
	// Amanhecer so no visual: gira o sol de 6h20 ate a hora real ao longo da intro (a hora do jogo nao muda).
	if (!M || !M->Sol || HoraReal < APR_HORA_AMANHECER || HoraReal > APR_HORA_DIA_MAX) return;
	const float Hora = FMath::Lerp(APR_HORA_AMANHECER, HoraReal, APR_Suave(TTotal / DuracaoTotal));
	const float T = (Hora - 6.f) / 12.f;
	const float Elev = FMath::Sin(T * UE_PI) * APR_SOL_ELEVACAO;
	const float Azim = FMath::Lerp(-APR_SOL_AZIMUTE, APR_SOL_AZIMUTE, T) + APR_SOL_GIRO;
	M->Sol->SetActorRotation(FRotator(-Elev, Azim, 0.f));
}

void AApresentacao::TocarAmbiente()
{
	if (Ambiente || !M) return;
	USoundBase* Som = M->CarregarSom(TEXT("passaros"));
	if (!Som) return;
	Ambiente = UGameplayStatics::CreateSound2D(this, Som, APR_VOL_AMBIENTE, 1.f, 0.f, nullptr, false, true);
	if (Ambiente) Ambiente->FadeIn(APR_SOM_FADE, 1.f);
}

void AApresentacao::PararAmbiente()
{
	if (!Ambiente) return;
	Ambiente->FadeOut(APR_SOM_SAI, 0.f);   // para e se destroi sozinho no fim do fade
	Ambiente = nullptr;
}

// ======================= desenho (FlorHUD chama no lugar do HUD) =======================

void AApresentacao::DesenharHUD(AHUD* Hud, UCanvas* Canvas)
{
	if (!Canvas || Fase == EApresFase::Parada) return;
	UCanvas* C = Canvas;
	const float W = C->ClipX, H = C->ClipY;
	const float S = FlorUI::Escala(C);
	const float Faixa = H * APR_LETTERBOX * Letterbox;
	if (Preto > 0.002f) FlorUI::Retangulo(C, 0.f, 0.f, W, H, FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(Preto, 0.f, 1.f)));
	if (Faixa > 0.5f)
	{
		FlorUI::Retangulo(C, 0.f, 0.f, W, Faixa, FLinearColor::Black);
		FlorUI::Retangulo(C, 0.f, H - Faixa, W, Faixa, FLinearColor::Black);
	}
	if (Fase == EApresFase::Tocando)
	{
		DesenharLegenda(C, W, H, S, Faixa);
		DesenharRodape(C, W, H, S, Faixa);
	}
	else if (Fase == EApresFase::Pergunta) DesenharPergunta(Hud, C, W, H, S);
}

void AApresentacao::DesenharLegenda(UCanvas* C, float W, float H, float S, float Faixa) const
{
	if (!Cenas.IsValidIndex(Cena)) return;
	const FApresCena& Ce = Cenas[Cena];
	if (Ce.Legenda.IsEmpty())
	{
		// Titulo do jogo (cena 0): flor, "Floricultura" grande e o subtitulo.
		const float AT = bPulando ? 0.f : FMath::Clamp((TCena - APR_TITULO_ENTRA) / APR_LEGENDA_FADE, 0.f, 1.f)
			* FMath::Clamp((Ce.Duracao - APR_LEGENDA_SAI - TCena) / APR_LEGENDA_FADE, 0.f, 1.f);
		const float AS = bPulando ? 0.f : FMath::Clamp((TCena - APR_SUBTITULO_ENTRA) / APR_LEGENDA_FADE, 0.f, 1.f)
			* FMath::Clamp((Ce.Duracao - APR_LEGENDA_SAI - TCena) / APR_LEGENDA_FADE, 0.f, 1.f);
		if (AT <= 0.f) return;
		const float TamT = APR_TAM_TITULO * S, TamS = APR_TAM_SUBTITULO * S;
		const float Y = H * 0.30f;
		const float Sobe = (1.f - AT) * 18.f * S;   // sobe um pouquinho enquanto aparece
		FlorUI::Icone(C, EFlorIcone::Flor, W * 0.5f, Y - APR_TAM_ICONE_TITULO * S * 0.6f + Sobe, APR_TAM_ICONE_TITULO * S, FLinearColor(1.f, 1.f, 1.f, AT));
		FlorUI::Texto(C, TEXT("Floricultura"), W * 0.5f, Y + Sobe, TamT, FlorUI::ComAlfa(FlorUI::Creme, AT), EFlorAlinha::Centro, true);
		const float WL = FlorUI::Largura(C, TEXT("Floricultura"), TamT) * 0.35f;
		FlorUI::RetanguloRedondo(C, W * 0.5f - WL * 0.5f, Y + TamT * 1.12f + Sobe, WL, 5.f * S, 2.5f * S, FlorUI::ComAlfa(FlorUI::Coral, AT));
		if (AS > 0.f)
			FlorUI::Texto(C, TEXT("Sua loja de flores no bairro"), W * 0.5f, Y + TamT * 1.3f + Sobe, TamS, FlorUI::ComAlfa(FlorUI::VerdeClaro, AS), EFlorAlinha::Centro, true);
		return;
	}
	const float A = AlfaLegenda();
	if (A <= 0.f) return;
	// Uma frase grande no terco de baixo (acima da faixa preta), com o icone da cena na frente.
	const float Tam = APR_TAM_LEGENDA * S, TamI = APR_TAM_ICONE_LEGENDA * S;
	const float WT = FlorUI::Largura(C, Ce.Legenda, Tam);
	const float Gap = 16.f * S;
	const float WTot = TamI + Gap + WT;
	const float X0 = W * 0.5f - WTot * 0.5f;
	const float Y = H - Faixa - Tam * 3.1f + (1.f - A) * 12.f * S;
	FlorUI::Circulo(C, X0 + TamI * 0.5f, Y + Tam * 0.55f, TamI * 0.62f, FlorUI::ComAlfa(FlorUI::Painel, 0.8f * A));
	FlorUI::Icone(C, Ce.Icone, X0 + TamI * 0.5f, Y + Tam * 0.55f, TamI * 0.8f, FLinearColor(1.f, 1.f, 1.f, A));
	FlorUI::Texto(C, Ce.Legenda, X0 + TamI + Gap, Y, Tam, FlorUI::ComAlfa(FlorUI::Branco, A), EFlorAlinha::Esquerda, true);
	FlorUI::RetanguloRedondo(C, X0 + TamI + Gap, Y + Tam * 1.15f, FMath::Min(WT, 90.f * S) * A, 4.f * S, 2.f * S, FlorUI::ComAlfa(FlorUI::Verde, A));
}

void AApresentacao::DesenharRodape(UCanvas* C, float W, float H, float S, float Faixa) const
{
	// "Espaco Pular" no canto de baixo e um ponto por cena no meio (dentro da faixa preta).
	const float Tam = APR_TAM_RODAPE * S;
	const float AltT = Tam * 1.5f;
	const float YT = Faixa > AltT + 8.f * S ? H - Faixa * 0.5f - AltT * 0.5f : H - AltT - 18.f * S;
	const TCHAR* Tecla = TEXT("Espaco");
	const TCHAR* Verbo = TEXT("Pular");
	const float WT = FMath::Max(AltT, FlorUI::Largura(C, Tecla, Tam) + Tam * 0.9f) + Tam * 0.4f + FlorUI::Largura(C, Verbo, Tam);
	FlorUI::Acao(C, Tecla, Verbo, W - 28.f * S - WT, YT, Tam, FlorUI::ComAlfa(FlorUI::Creme, 0.9f));
	const float R = APR_PONTO * S, Passo = APR_PONTO_PASSO * S;
	const float X0 = W * 0.5f - Passo * (Cenas.Num() - 1) * 0.5f;
	for (int32 i = 0; i < Cenas.Num(); i++)
	{
		const bool bAgora = i == Cena;
		const FLinearColor Cor = bAgora ? FlorUI::Verde : FlorUI::ComAlfa(FlorUI::Creme, i < Cena ? 0.8f : 0.3f);
		FlorUI::Circulo(C, X0 + Passo * i, YT + AltT * 0.5f, bAgora ? R * 1.35f : R, Cor);
	}
}

void AApresentacao::DesenharPergunta(AHUD* Hud, UCanvas* C, float W, float H, float S)
{
	(void)Hud;
	const float A = FMath::Clamp(FaseT / APR_PERGUNTA_CLAREIA, 0.f, 1.f);
	FlorUI::Retangulo(C, 0.f, 0.f, W, H, FLinearColor(0.f, 0.f, 0.f, APR_PERGUNTA_ESCURO * A));
	const float PW = APR_PERGUNTA_W * S, PH = APR_PERGUNTA_H * S;
	const float X = (W - PW) * 0.5f, Y = (H - PH) * 0.5f;
	FlorUI::Cartao(C, X, Y, PW, PH, FlorUI::Painel, FlorUI::ComAlfa(FlorUI::VerdeClaro, 0.5f), 18.f);
	const float TamT = 34.f * S, Tam = FlorUI::TAM_TEXTO * S, TamP = FlorUI::TAM_PEQUENO * S;
	float YY = Y + 28.f * S;
	FlorUI::Icone(C, EFlorIcone::Lista, W * 0.5f, YY + 22.f * S, 46.f * S);
	YY += 56.f * S;
	FlorUI::Texto(C, TEXT("Quer um passo a passo?"), W * 0.5f, YY, TamT, FlorUI::Creme, EFlorAlinha::Centro, true);
	YY += TamT * 1.45f;
	FlorUI::Texto(C, TEXT("11 passos curtos. Uma seta mostra onde ir."), W * 0.5f, YY, Tam, FlorUI::Hex(TEXT("#cfe3d6")), EFlorAlinha::Centro, false);
	YY += Tam * 1.4f;
	FlorUI::Texto(C, TEXT("Da para parar quando quiser."), W * 0.5f, YY, TamP, FlorUI::Cinza, EFlorAlinha::Centro, false);
	// Botoes: Sim (recomendado, grande e verde) e Nao. Mouse ou teclado (Enter/S e N).
	const float BH = APR_BOTAO_H * S, BWS = APR_BOTAO_SIM_W * S, BWN = APR_BOTAO_NAO_W * S, Gap = 22.f * S;
	const float BY = Y + PH - BH - 26.f * S;
	const float BX = W * 0.5f - (BWS + Gap + BWN) * 0.5f;
	BotaoSimPos = FVector2D(BX, BY);
	BotaoSimTam = FVector2D(BWS, BH);
	BotaoNaoPos = FVector2D(BX + BWS + Gap, BY);
	BotaoNaoTam = FVector2D(BWN, BH);
	auto Botao = [C, S, BH, Tam, TamP](const FVector2D& Pos, const FVector2D& Tamanho, const TCHAR* Texto, const TCHAR* Tecla,
		const FLinearColor& Fundo, bool bSobre)
	{
		const float BX0 = static_cast<float>(Pos.X), BY0 = static_cast<float>(Pos.Y), BW = static_cast<float>(Tamanho.X);
		if (bSobre) FlorUI::RetanguloRedondo(C, BX0 - 4.f * S, BY0 - 4.f * S, BW + 8.f * S, BH + 8.f * S, BH * 0.5f + 4.f * S, FlorUI::ComAlfa(FlorUI::Branco, 0.35f));
		FlorUI::RetanguloRedondo(C, BX0, BY0, BW, BH, BH * 0.5f, Fundo);
		const float TamB = Tam * 1.35f;
		const float WTx = FlorUI::Largura(C, Texto, TamB);
		const float WTc = FMath::Max(TamP * 1.5f, FlorUI::Largura(C, Tecla, TamP) + TamP * 0.9f);
		const float XT = BX0 + (BW - WTx - 12.f * S - WTc) * 0.5f;
		FlorUI::Texto(C, Texto, XT, BY0 + (BH - TamB) * 0.5f - TamB * 0.05f, TamB, FlorUI::Branco, EFlorAlinha::Esquerda, false);
		FlorUI::Tecla(C, Tecla, XT + WTx + 12.f * S, BY0 + (BH - TamP * 1.5f) * 0.5f, TamP);
	};
	Botao(BotaoSimPos, BotaoSimTam, TEXT("Sim"), TEXT("Enter"), FlorUI::Verde, Escolha == 0);
	Botao(BotaoNaoPos, BotaoNaoTam, TEXT("Nao"), TEXT("N"), FlorUI::Hex(TEXT("#4a5650")), Escolha == 1);
}
