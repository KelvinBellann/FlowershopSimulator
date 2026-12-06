#pragma once

// Apresentacao do jogo (agente ONBOARDING): intro cinematografica curta (~57 s) que toca sozinha no jogo novo e pode
// ser revista pela Ajuda (I e depois U). Camera propria passando pela fachada ao amanhecer, loja, bancada de buques,
// deposito, doca com caminhao chegando, estufas e lotes, e de volta a porta da loja (no olho do jogador). Legendas
// curtas com FlorUI, fade preto entre as cenas (corte seco: a camera nunca atravessa parede), letterbox, passaros.
// Enquanto toca: relogio do jogo parado, jogador travado, HUD normal escondido. Espaco/Enter/Esc/clique pulam.
// No fim do jogo novo pergunta "Quer um passo a passo?" (AAssistente::ComecarPassoAPasso).
// Design: /home/claude/ue/TUTORIAL_DESIGN.md. Contrato: /home/claude/ue/API_TUTORIAL.md.

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlorUI.h"
#include "Apresentacao.generated.h"

class AMundoFlor;
class AHUD;
class UCanvas;
class UCameraComponent;
class UAudioComponent;
class ACaminhao;
class APlayerController;
class AJogadorFP;

/** Fase da apresentacao. */
enum class EApresFase : uint8 { Parada, Tocando, Pergunta, Saindo };

/** Uma cena: a camera vai de PosA ate PosB (curva pelo ponto Meio) girando da mira A para a mira B. Tudo em cm. */
struct FApresCena
{
	FVector PosA = FVector::ZeroVector;
	FVector PosB = FVector::ZeroVector;
	FVector Meio = FVector::ZeroVector;     // ponto de controle da curva (o meio de A e B = reta)
	FRotator GiroA = FRotator::ZeroRotator;
	FRotator GiroB = FRotator::ZeroRotator;
	float FovA = 70.f, FovB = 70.f;
	float Duracao = 7.f;                    // s
	float Arco = 0.f;                       // curva para o lado (fracao da distancia A-B; 0 = reta)
	FString Legenda;                        // 1 frase curta; vazia na cena do titulo
	EFlorIcone Icone = EFlorIcone::Flor;
	bool bCaminhao = false;                 // o caminhao da doca entra e freia nesta cena
};

/**
 * Apresentacao (criada no fim do AMundoFlor::IniciarJogo, em M->Apresentacao). A camera e o proprio ator
 * (UCameraComponent na raiz, SetViewTarget). O FlorHUD chama DesenharHUD no lugar do HUD enquanto Ativa().
 */
UCLASS()
class FLORICULTURAUNREAL_API AApresentacao : public AActor
{
	GENERATED_BODY()

public:
	AApresentacao();
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Motivo) override;
	/** Guarda o mundo e, se o jogo e novo (M->bJogoNovo), ja comeca a tocar. */
	void Montar(AMundoFlor* Mundo);

	/**
	 * Toca a apresentacao do comeco. bJogoNovo: leva o jogador para a porta da loja (a ultima cena termina no olho dele),
	 * grava o save no fim e, se o passo a passo ainda nao foi perguntado, pergunta. Sem efeito se ja esta tocando.
	 */
	void Tocar(bool bJogoNovo);
	/** Apresentacao (ou a pergunta do fim) na tela: o HUD normal some, o jogador fica parado e o relogio do jogo para. */
	bool Ativa() const { return Fase != EApresFase::Parada; }
	/** FlorHUD::DrawHUD chama no lugar do HUD normal enquanto Ativa(). */
	void DesenharHUD(AHUD* Hud, UCanvas* Canvas);

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;
	UPROPERTY()
	UCameraComponent* Camera = nullptr;
	/** Passaros de fundo (2D, com fade); some sozinho no fim. */
	UPROPERTY()
	UAudioComponent* Ambiente = nullptr;
	/** Caminhao so da cena da doca (criado no Tocar, destruido no fim). */
	UPROPERTY()
	ACaminhao* Caminhao = nullptr;

	TArray<FApresCena> Cenas;
	EApresFase Fase = EApresFase::Parada;
	bool bNovo = false;                 // jogo novo (porta da loja, pergunta, save no fim)
	bool bPerguntar = false;            // mostrar "Quer um passo a passo?" no fim
	bool bTravado = false;              // entrada do jogador desligada (precisa ser religada uma vez)
	bool bRelogioParado = false;        // M->CustomTimeDilation = 0 (volta para DilatacaoAntes)
	bool bJogadorLevado = false;        // jogo novo: jogador ja foi posto na porta da loja
	bool bPrecosParado = false;         // Tick do APrecos (tecla C) parado durante a intro
	bool bLixeiraParada = false;        // Tick da ALixeira (tecla X) parado durante a intro
	bool bPulando = false;              // fade rapido para o fim
	bool bFreou = false;                // caminhao ja parou (freio a ar tocado)
	bool bSino = false;                 // sino da porta ja tocou na ultima cena
	bool bCorte = false;                // saida com corte em preto (jogador longe da camera)
	bool bTrocouVista = false;          // saida: a vista ja voltou para o jogador
	bool bMouseAntes = false;           // pergunta: botao do mouse no quadro anterior
	int32 Cena = 0;
	int32 Escolha = 0;                  // pergunta: botao sob o mouse (0 Sim, 1 Nao, -1 nenhum)
	float TCena = 0.f;                  // s dentro da cena
	float TTotal = 0.f;                 // s desde o comeco (para o sol)
	float DuracaoTotal = 1.f;
	float Relogio = 0.f;                // s reais desde o Tocar
	float PuloT = 0.f;
	float PretoPulo = 0.f;              // preto no momento em que o pulo comecou
	float FaseT = 0.f;                  // s na fase atual (pergunta, saida)
	float Preto = 1.f;                  // 0..1 fade preto desenhado por cima de tudo
	float Letterbox = 0.f;              // 0..1 faixas pretas
	float DilatacaoAntes = 1.f;
	float HoraReal = 9.f;               // hora do jogo no comeco (o sol visual termina nela)
	FVector2D BotaoSimPos = FVector2D::ZeroVector, BotaoSimTam = FVector2D::ZeroVector;
	FVector2D BotaoNaoPos = FVector2D::ZeroVector, BotaoNaoTam = FVector2D::ZeroVector;

	// ---------- roteiro ----------
	void MontarCenas();
	void IniciarCena(int32 Indice);
	void PosicionarCamera();
	float PretoDaCena() const;
	float AlfaLegenda() const;

	// ---------- fases ----------
	void Travar(APlayerController* PC, AJogadorFP* J);
	void Destravar(APlayerController* PC, AJogadorFP* J);
	void AvancarCenas(float Dt, APlayerController* PC, AJogadorFP* J);
	void IrParaFim(AJogadorFP* J);
	void Fim(APlayerController* PC, AJogadorFP* J);
	void LerPergunta(float Dt, APlayerController* PC, AJogadorFP* J);
	void Responder(bool bSim, APlayerController* PC, AJogadorFP* J);
	void Sair(APlayerController* PC, AJogadorFP* J);
	void AvancarSaida(float Dt, APlayerController* PC, AJogadorFP* J);
	bool TeclaPular(APlayerController* PC) const;

	// ---------- mundo ----------
	void AtualizarCaminhao(float Dt);
	void EsconderCaminhao();
	void AplicarSol() const;
	void TocarAmbiente();
	void PararAmbiente();
	/** Olho e giro do jogador (fim da ultima cena no jogo novo). */
	bool OlhoDoJogador(AJogadorFP* J, FVector& Pos, FRotator& Giro) const;

	// ---------- desenho ----------
	void DesenharLegenda(UCanvas* C, float W, float H, float S, float Faixa) const;
	void DesenharRodape(UCanvas* C, float W, float H, float S, float Faixa) const;
	void DesenharPergunta(AHUD* Hud, UCanvas* C, float W, float H, float S);
};
