#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Caixa.generated.h"

class AMundoFlor;
class ALojaFlor;
class UCanvas;
class UFlorTela;
class UProceduralMeshComponent;
class UTextRenderComponent;

/** O que a tela do PDV mostra agora (comparado a cada 0,25 s: so redesenha quando muda). */
struct FCaixaTelaEstado
{
	int32 Modo = 0;               // 0 caixa livre, 1 cliente no caixa, 2 pago (agradecimento)
	FString Nome;                 // cliente da vez
	FString Item;                 // o que leva ("Vaso de Rosa", "6 x Girassol", "Encomenda de buque")
	uint8 IconeItem = 0;          // EFlorIcone
	float Total = -1.f;           // R$ (< 0: ainda sem valor)
	bool bCartao = true;
	FString Tecla;                // verbo do E para o jogador ("Cobrar", "Anotar pedido"...); vazio sem acao
	bool bAjudante = false;       // o ajudante cuida do caixa
	float VendasHoje = 0.f;
	int32 Minuto = 0;             // relogio do topo
	FString Chave() const;
};

/**
 * Balcao do caixa da loja (agente CAIXA): o movel inteiro (tampo de madeira com borda, frente com nichos e ripado,
 * lado da atendente com gavetas e prateleiras), o ponto de venda (monitor do PDV e visor do cliente desenhados com o
 * FlorUI num render target, gaveta do dinheiro, maquininha, leitor de codigo de barras, impressora de cupom),
 * embalagens (sacolas kraft com alca de papel torcido e logo, rolos de papel de presente, fitas, papel de seda,
 * porta-cartoes), produtos de impulso, flores, placas (CAIXA pendurada, PIX/cartao, quadro de avisos), luminarias
 * pendentes e os tapetes (cliente: "PAGUE AQUI"; atendente).
 * Criado por ALojaFlor::BalcaoDoCaixa. A geometria e uma malha procedural so (CaixaBalcaoGeo, compilada tambem no
 * teste de render fora da engine); colisao e dica "Caixa" em duas caixas invisiveis. As gavetas que abrem (inclusive
 * a do dinheiro, que pula em cada venda) continuam no ALojaFlor (PartesMoveis), nas mesmas posicoes.
 */
UCLASS()
class FLORICULTURAUNREAL_API ACaixaLoja : public AActor
{
	GENERATED_BODY()

public:
	ACaixaLoja();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo, ALojaFlor* Loja);
	/** Venda feita (ALojaFlor::AoVender): a tela mostra "PAGO" com o valor por alguns segundos. */
	void AoVender();

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;
	UPROPERTY()
	ALojaFlor* LojaDona = nullptr;
	UPROPERTY()
	UProceduralMeshComponent* Malha = nullptr;
	UPROPERTY()
	UFlorTela* Tela = nullptr;
	/** Plano B sem o material M_UI_Tela: textos 3D nas duas telas. */
	UPROPERTY()
	TArray<UTextRenderComponent*> TextosTela;

	FCaixaTelaEstado Estado;
	FString ChaveDesenhada;
	float PagoAte = -1.f;          // s de jogo ate quando a tela mostra "PAGO"
	float ValorPago = 0.f;
	float EntradasAntes = -1.f;    // faturamento bruto do dia no ultimo poll (valor da venda = diferenca)

	void Colisoes(const FString& Dica);
	void Textos();
	void Plantas();
	void Telas(const FString& Dica);
	UTextRenderComponent* Escrever(const FString& Txt, const FVector& PosCm, const FRotator& Giro, float Tamanho, const FColor& CorTexto);
	FCaixaTelaEstado Coletar() const;
	float EntradasHoje() const;
	void DesenharTela(UCanvas* C, float W, float H) const;
	void AtualizarTextosTela();
};
