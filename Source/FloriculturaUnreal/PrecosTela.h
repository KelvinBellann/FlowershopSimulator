#pragma once

#include "CoreMinimal.h"

class AMundoFlor;
class UCanvas;

/**
 * Aba "Precos" do mural digital do deposito (agente PRECOS): a tabela de precos do jogador desenhada com o FlorUI dentro
 * da moldura do GestaoTela.cpp (que chama Desenhar na aba 4). Cada linha: icone, nome, quanto o jogador paga, preco com
 * - / +, quanto ganha por item, o que o cliente acha (barato / justo / caro, cores semaforo) e o botao do preco sugerido.
 * Embaixo: margem para todos (+100% sobre o custo, com Desfazer) e "Sugerido em tudo". Estado em APrecos (AbaTela...).
 */
struct FPrecosTela
{
	/** Area do conteudo em px (X, Y, W, H ja na escala S); MX/MY mouse; bClique = borda de subida do botao esquerdo. */
	static void Desenhar(AMundoFlor* M, UCanvas* C, float S, float X, float Y, float W, float H, float MX, float MY, bool bClique);
};
