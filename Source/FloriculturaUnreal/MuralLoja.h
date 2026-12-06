#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlorUI.h"
#include "MuralLoja.generated.h"

class AMundoFlor;
class UCanvas;
class UFlorTela;
class UProceduralMeshComponent;
class UTextRenderComponent;
class USceneComponent;

/** Linha de estoque do mural (item do CatalogoBuque). */
struct FMuralItem
{
	int32 Item = INDEX_NONE;    // indice no CatalogoBuque
	int32 Qtd = 0;              // unidades (hastes, folhas, rolos)
	int32 Minimo = 0;           // abaixo disso falta (1 pacote)
};

/** Encomenda a caminho (Deposito). */
struct FMuralEncomenda
{
	int32 Id = 0;
	int32 Chegada = 0;          // minuto absoluto
	int32 Itens = 0;            // linhas
	int32 Pacotes = 0;
	bool bExpressa = false;
	bool bChegou = false;       // hora passou e espera o caminhao da doca
};

/** Pedido de buque na fila (Buques). */
struct FMuralBuque
{
	FString Cliente;
	int32 Prazo = 0;
	bool bEsperando = false;
	bool bTelefone = false;
};

/** Tudo que o mural mostra (coletado a cada segundo; o mural so redesenha quando muda). */
struct FMuralDados
{
	int32 Dia = 1;
	int32 AgoraMin = 0;
	TArray<TPair<int32, int32>> Vitrine;   // especie (catalogo) -> vasos, do maior para o menor
	int32 LugaresVitrine = 0;
	int32 LivresVitrine = 0;
	int32 SedeVitrine = 0;
	TArray<FMuralItem> Camara;             // flores e folhagens (camara fria)
	TArray<FMuralItem> Falta;              // tudo abaixo do minimo (camara e estoque seco)
	TArray<FMuralEncomenda> Encomendas;
	int32 BuquesFila = 0;
	int32 BuquesProntos = 0;
	TArray<FMuralBuque> ProximosBuques;
	bool bGestao = false;
	float Entradas = 0.f;
	float Saidas = 0.f;
	float SaldoCaixa = 0.f;
	int32 Alertas = 0;
	// O que fazer agora (faixa semaforo no topo do mural e na dica): a tarefa mais importante da loja.
	FString Acao;
	EFlorSemaforo CorAcao = EFlorSemaforo::Bom;
	EFlorIcone IconeAcao = EFlorIcone::Check;
	/** Numeros que mudam o desenho (comparados a cada segundo). */
	TArray<int32> Chave() const;
};

/**
 * Mural da loja (agente UI): quadro na parede direita da loja (acima da lixeira do caixa) com visual de lousa e
 * cartoes de papel presos por alfinetes: o que tem nas vitrines, o estoque da camara fria, o que falta, as encomendas
 * a caminho, os pedidos de buque e o resumo do dia (UGestao). Desenhado com FlorUI num render target (UFlorTela) que
 * so redesenha quando os dados mudam. Mirando + E abre a mesma tela em tela cheia no HUD (E fecha; andar longe fecha).
 */
UCLASS()
class FLORICULTURAUNREAL_API AMuralLoja : public AActor
{
	GENERATED_BODY()

public:
	AMuralLoja();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

	bool TelaAberta() const { return bTela; }
	void AbrirTela();
	void FecharTela();
	/** Tela cheia (FlorHUD chama no lugar do HUD enquanto TelaAberta()). */
	void DesenharTela(UCanvas* Canvas);
	/** Conteudo do mural num retangulo (mesmo desenho no quadro 3D e na tela cheia). */
	void DesenharConteudo(UCanvas* Canvas, float X, float Y, float W, float H) const;

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;
	UPROPERTY()
	USceneComponent* Raiz = nullptr;
	UPROPERTY()
	UFlorTela* Tela = nullptr;
	UPROPERTY()
	UProceduralMeshComponent* Quadro = nullptr;
	/** Plano B sem o material M_UI_Tela: linhas de texto 3D. */
	UPROPERTY()
	TArray<UTextRenderComponent*> Reserva;

	FMuralDados Dados;
	TArray<int32> ChaveAtual;
	bool bTela = false;
	FVector Centro = FVector::ZeroVector;   // centro do quadro (cm), para fechar a tela cheia quando o jogador se afasta

	void Coletar(FMuralDados& D) const;
	void Atualizar(bool bForcar);
	void AtualizarDica();
	void AtualizarReserva();
};
