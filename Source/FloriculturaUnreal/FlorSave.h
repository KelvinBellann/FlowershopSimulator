#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BuqueSalvo.h"
#include "GestaoSalvo.h"
#include "FlorSave.generated.h"

USTRUCT()
struct FVasoSalvo
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Slot = INDEX_NONE;   // INDEX_NONE = na mao do jogador
	UPROPERTY()
	int32 Esp = 0;
	UPROPERTY()
	float Progresso = 0.f;
	UPROPERTY()
	float Agua = 0.6f;
	UPROPERTY()
	float Saude = 1.f;
	UPROPERTY()
	float QualSoma = 0.f;
	UPROPERTY()
	int32 QualN = 0;
	UPROPERTY()
	int32 HorasFlorida = 0;
	UPROPERTY()
	bool bMorta = false;
};

/**
 * Carrinho de flores empurravel (Carrinho.cpp, agente LOGISTICA): onde ficou e os vasos reais nas prateleiras.
 * Mesmos campos de vaso do FVasoSalvo (Slot fica INDEX_NONE); Lugares[k] = casa do vaso k (0..23).
 */
USTRUCT()
struct FCarrinhoSalvo
{
	GENERATED_BODY()

	UPROPERTY()
	FVector Pos = FVector::ZeroVector;   // cm, centro no chao (zero = fica no lugar de sempre)
	UPROPERTY()
	float Yaw = 0.f;
	UPROPERTY()
	TArray<FVasoSalvo> Vasos;
	UPROPERTY()
	TArray<int32> Lugares;
};

/** Encomenda de material de buques feita no quadro do deposito (agente LOJA, Deposito.cpp). */
USTRUCT()
struct FEncomendaSalva
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Id = 0;
	UPROPERTY()
	int32 MinutoChegada = 0;          // minuto absoluto de jogo (AMundoFlor::MinutoAbsoluto) em que chega
	UPROPERTY()
	bool bExpressa = false;
	UPROPERTY()
	float Valor = 0.f;                // pago na hora do pedido (R$, com frete)
	UPROPERTY()
	TArray<FString> Itens;            // Id do CatalogoBuque
	UPROPERTY()
	TArray<int32> Pacotes;            // pacotes de cada item (mesmo indice de Itens)
};

/** Save do jogo (versao 1): relogio, dinheiro, irrigacao, atendente e todos os vasos por lugar. */
UCLASS()
class FLORICULTURAUNREAL_API UFlorSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 Versao = 2;   // 2: ajudante de atendimento contratado por padrao
	UPROPERTY()
	int32 NumSlots = 0;
	UPROPERTY()
	int32 MinutoTotal = 0;
	UPROPERTY()
	float Saldo = 0.f;
	UPROPERTY()
	float Reputacao = 60.f;
	UPROPERTY()
	float Xp = 0.f;
	UPROPERTY()
	bool bIrrigacaoAuto = true;
	/** Irrigacao ligada por estufa (indice em EstufasInfo; agente ESTUFAS-PAINEL). Vazio = save antigo: todas ligadas. */
	UPROPERTY()
	TArray<bool> IrrigacaoEstufas;
	UPROPERTY()
	bool bAtendente = false;
	UPROPERTY()
	TArray<FVasoSalvo> Vasos;
	UPROPERTY()
	TArray<int32> Lotes;        // estufas construidas pelo jogador (indice do lote), em ordem
	UPROPERTY()
	TArray<int32> TiposLotes;   // tipo de estufa de cada lote construido
	UPROPERTY()
	TMap<FString, int32> EstoqueBuque;   // material de buques (Id do catalogo -> unidades)
	UPROPERTY()
	TArray<FEncomendaSalva> Encomendas;  // encomendas do deposito ainda nao entregues
	UPROPERTY()
	int32 ProximaEncomenda = 1;
	UPROPERTY()
	FBuquesSalvos PedidosBuque;          // pedidos de buque, prateleira de prontos e buque na bancada (Buques.cpp)
	UPROPERTY()
	FGestaoSalva Gestao;                 // livro caixa, desperdicios e validade das flores de corte (Gestao.cpp)
	UPROPERTY()
	TMap<FString, float> Precos;         // tabela de precos do jogador (Precos.cpp): chave do produto -> R$; sem chave = sugerido
	UPROPERTY()
	TArray<FString> ManuseaveisNaMesa;   // objetos deixados na mesa de montagem ("Id=Lugar", Manuseaveis.cpp); o resto volta ao lugar
	/** Carrinhos de flores (Carrinho.cpp, agente LOGISTICA), na ordem do ACarrinhos. Vazio (save antigo) = vazios nos lugares. */
	UPROPERTY()
	TArray<FCarrinhoSalvo> Carrinhos;

	// Apresentacao e passo a passo (Apresentacao.cpp / Assistente.cpp, agente ONBOARDING). Os padroes valem "ja visto"
	// de proposito: o save grava so o que difere do padrao, entao um save antigo (sem estes campos) volta como visto.
	// Por isso a Versao nao mudou (mudar o padrao dela faria saves antigos lerem o numero novo).
	UPROPERTY()
	bool bIntroVista = true;
	UPROPERTY()
	int32 TutorialEstado = 3;            // 0 nunca perguntado, 1 andando, 2 pausado, 3 feito
	UPROPERTY()
	int32 TutorialPasso = 0;             // passo atual (andando) ou onde parou (pausado), 1..11
	UPROPERTY()
	bool bTutorialPreparado = true;      // primeiro dia ja arrumado (vaso com sede, planta morta, pedido de buque)
};
