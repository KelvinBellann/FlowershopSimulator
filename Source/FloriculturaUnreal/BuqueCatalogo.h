#pragma once

#include "CoreMinimal.h"

/**
 * Catalogo do material de buques (flores de corte, folhagens de corte, papeis e fitas).
 * E compartilhado: o quadro de encomendas do deposito compra daqui, a camara fria mostra o estoque,
 * a montagem 3D usa os itens e os clientes pedem buques com eles.
 * Estoque fica no AMundoFlor: Estoque(Id), MudarEstoque(Id, Delta) (salvo no save).
 */
enum class ECatBuque : uint8 { Flor, Folhagem, Embrulho, Fita };

struct FItemBuque
{
	const TCHAR* Id;          // chave do estoque e do save (nunca mude um Id existente)
	const TCHAR* Nome;        // texto do jogo (sem acentos)
	ECatBuque Cat;
	const TCHAR* Forma;       // dica de geometria: rosa, girassol, gerbera, lirio, lisianthus, alstroemeria, tulipa,
	                          // crisantemo, cravo, eucalipto, gipsofila, aspargo, ruscus, solidago, papel, fita
	const TCHAR* CorHex;      // cor principal (petala, folha, papel ou fita)
	float Custo;              // preco de compra por unidade (R$), atacado de flores
	int32 Pacote;             // unidades por pacote no quadro de encomendas (maco de hastes, folhas, rolos)
	float ValorBuque;         // quanto a unidade agrega ao preco do buque pronto (R$)
	bool bRefrigerado;        // vai para a camara fria (flores e folhagens) ou para o deposito seco
};

/** Lista fixa; acrescente itens novos so no fim. */
const TArray<FItemBuque>& CatalogoBuque();
/** Indice do item ou INDEX_NONE. */
int32 IndiceItemBuque(const FString& Id);
