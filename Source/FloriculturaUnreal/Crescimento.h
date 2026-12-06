#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlorUI.h"
#include "Crescimento.generated.h"

class AMundoFlor;
class AHUD;
class UCanvas;
struct FVaso;

/** Estagio da planta (mesmos limites do AMundoFlor::Estagio: muda < 0,25, vegetativo < 0,7, botao < 1, florida). */
enum class ECresEstagio : uint8 { Muda, Vegetativo, Botao, Florida, Passada, Morta };

/**
 * Previsao de crescimento de um vaso (minutos de jogo a partir de agora). "Pronta" = vendavel pelas regras do jogo
 * (flor em botao, florida ou passada; folhagem crescida), o mesmo "pronto" do painel, do HUD e do caminhao.
 */
struct FCresPrevisao
{
	ECresEstagio Estagio = ECresEstagio::Muda;
	bool bFolhagem = false;
	bool bPronta = false;          // vendavel agora
	bool bSede = false;            // agua abaixo do minimo da especie agora
	bool bParada = false;          // com sede e crescendo a menos da metade: "parada, precisa de agua"
	bool bPrevisaoIdeal = false;   // com a agua atual nao chega la: os tempos supoem que o jogador vai regar
	bool bMorreSemAgua = false;    // seguindo assim (sem regar) ela morre antes de ficar pronta
	float FracaoEstagio = 0.f;     // 0..1 dentro do estagio atual (florida: quanto do tempo florida ja passou)
	float FracaoPronta = 0.f;      // 0..1 do plantio ate ficar pronta (anel do indicador)
	int32 MinProximo = -1;         // ate o proximo estagio (-1: nao se aplica)
	int32 MinPronta = -1;          // ate ficar pronta (0 = ja esta; -1 = morta)
	int32 MinFlorida = -1;         // ate a flor abrir (preco cheio); folhagem = MinPronta
	int32 MinPassada = -1;         // florida: ate passar do ponto (vale bem menos)
	int32 MinSede = -1;            // ate ficar com sede (0 = ja esta; -1 = nao fica antes de ficar pronta)
};

/** Cache interno da previsao de um vaso (passos de SimularHora, 1 por hora cheia, ate cada marca; -1 = nao chega). */
struct FCresCache
{
	int32 HoraAbs = -1, Slot = INDEX_NONE, Esp = -1, HorasFlorida = -1;
	float Agua = -1.f, Progresso = -1.f, Saude = -1.f;
	uint8 Onde = 255;
	bool bMorta = false, bIrrigado = false;
	int32 KProximo = -1, KPronta = -1, KFlorida = -1, KSede = -1;
	int32 KIdealProximo = -1, KIdealPronta = -1, KIdealFlorida = -1;
	bool bMorre = false;
};

/** Um indicador sobre um vaso perto do jogador (montado a cada 0,5 s, desenhado a cada quadro pelo FlorHUD). */
struct FCresMarcador
{
	FVector Pos = FVector::ZeroVector;   // cm, logo acima da planta
	int32 Vaso = INDEX_NONE;
	float Fracao = 0.f;                  // anel 0..1
	FLinearColor Cor = FLinearColor::White;
	EFlorIcone Icone = EFlorIcone::Flor;
	FString Texto;                       // "2h 30", "Pronta!", "Regue!"...
	uint8 Tipo = 0;                      // 0 crescendo, 1 pronta (brilho), 2 agir (pilula vermelha), 3 morta, 4 passada
	bool bTexto = false;                 // so os mais perto/olhados mostram o texto
	bool bGota = false;                  // vai precisar de agua logo (gotinha ao lado do tempo)
};

/**
 * Temporizador de crescimento das plantas (agente CULTIVO/UI). Calcula pelas regras reais do jogo (SimularHora,
 * pulsos de irrigacao, temperatura do dia, agua da especie) quanto falta para o proximo estagio, para ficar pronta e
 * para florir; desenha um anel pequeno com icone e tempo sobre os vasos perto do jogador dentro da estufa; completa o
 * cartao do vaso na mira; avisa (agrupado) quando um lote fica pronto. Nada vai no save: tudo sai do estado dos vasos.
 * Contrato: /home/claude/ue/API_CRESCIMENTO.md.
 */
UCLASS()
class FLORICULTURAUNREAL_API ACrescimento : public AActor
{
	GENERATED_BODY()

public:
	ACrescimento();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

	/** Previsao do vaso (cache por hora de jogo e estado do vaso). false se o vaso esta fora do jogo. */
	bool Prever(const FVaso& V, FCresPrevisao& Saida) const;
	/** Tempo de jogo curto: "45 min", "2h 30", "1 dia 3h", "12 dias"; 0 = "agora". */
	static FString TextoTempo(int32 Minutos);
	/** Equivalente aproximado em tempo real com a velocidade e a dilatacao atuais: "~6 min reais" (vazio se parado). */
	FString TextoTempoReal(int32 Minutos) const;
	/** Indicadores sobre os vasos (chamado pelo FlorHUD no DrawHUD, antes da mira e dos cartoes). */
	void DesenharHUD(AHUD* Hud, UCanvas* Canvas);

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;

	/** Cache da previsao por indice de vaso (refeita quando muda a hora de jogo ou o estado do vaso). */
	mutable TArray<FCresCache> Cache;

	// ---------- indicadores ----------
	TArray<FCresMarcador> Marcadores;
	TArray<TPair<int32, float>> Candidatos;   // (vaso, pontuacao) reaproveitado a cada montagem
	float AlfaGlobal = 0.f;
	bool bMostrar = false;
	float ProximaMontagem = 0.f;

	// ---------- aviso de lote pronto ----------
	TArray<uint8> UltEstado;     // por vaso: 0 nao conta, 1 crescendo, 2 pronta
	TArray<int32> UltChave;      // lugar * 64 + especie (vaso reaproveitado em outro lugar nao avisa)
	int32 HoraVista = -1;
	TMap<int32, int32> Pendentes;   // (estufa * 64 + especie) -> quantos ficaram prontos
	float PendentesDesde = -1.f;

	void MontarMarcadores();
	void VerificarProntas(bool bAvisar);
	void SoltarAvisos();
	float TopoDaPlanta(const FVaso& V) const;
};
