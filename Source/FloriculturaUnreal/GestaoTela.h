#pragma once

#include "CoreMinimal.h"

class ADeposito;
class AHUD;
class UCanvas;

/**
 * Mural digital de gestao do deposito (agente GESTAO): a tela da parede (render target) e o menu em tela cheia
 * (abas Encomendar, Financeiro, Desperdicios, Estoque), tudo desenhado com o FlorUI. Amigo do ADeposito.
 * As funcoes membro do ADeposito ligadas ao mural (DesenharQuadro, AtualizarTextoQuadro, AbrirMural) ficam em GestaoTela.cpp.
 */
struct FGesTela
{
	/** Tela da parede: saldo, faturamento de hoje e alertas em numeros grandes. */
	static void DesenharParede(ADeposito& D, UCanvas* Canvas, float W, float H);
	/** Cartao de mira do mural. */
	static FString Dica(const ADeposito& D);
	/** Menu em tela cheia (chamado pelo ADeposito::DesenharQuadro). */
	static void DesenharMenu(ADeposito& D, AHUD* Hud, UCanvas* Canvas);

	/** Canvas, escala, mouse e canto do painel de um quadro do menu (definido em GestaoTela.cpp). */
	struct FCtx;
	/** Moldura, cabecalho e abas; true se o jogador fechou o menu. */
	static bool Moldura(ADeposito& D, const FCtx& X);
	static void AbaEncomendar(ADeposito& D, const FCtx& X);
	static void AbaFinanceiro(ADeposito& D, const FCtx& X);
	static void AbaDesperdicio(ADeposito& D, const FCtx& X);
	static void AbaEstoque(ADeposito& D, const FCtx& X);
};
