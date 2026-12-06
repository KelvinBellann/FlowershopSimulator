#pragma once

#include "CoreMinimal.h"
#include "HastesCorte.h"

class AMundoFlor;
class FBuqueGeo;
class UMaterialInterface;

/**
 * Baldes e macos de exposicao de flores de corte (loja, calcada, carrinho, geladeira, bancada e camara fria):
 * uma fonte so para todos ficarem com cara de floricultura de verdade.
 *  - Balde de florista: parede conica (boca mais larga), borda enrolada ou aba de plastico, frisos, alcas (orelhas com
 *    alca de arame, ou pegas moldadas no plastico), fundo com aro e agua translucida alguns cm abaixo da borda.
 *    Tres estilos coerentes: zinco galvanizado (com aro de desgaste mais escuro), plastico de floricultura
 *    (preto, verde ou branco) e esmaltado creme com borda verde.
 *  - Maco: 7 a 30 hastes reais (HastesCorte) por balde, com o pe no fundo do lado oposto (cruzam no meio, como no
 *    balde de verdade), apoiadas na borda, abertas em leque e com as do meio mais altas (copa em cupula).
 *  - Etiqueta: plaquinha de lousa com moldura de madeira presa na borda por um pregador, com faixa na cor da flor;
 *    o texto (preco grande e "por haste") e texto 3D de quem chama, no lugar devolvido.
 * A geometria entra num FBuqueGeo (uma malha procedural por ator, uma secao por material); as hastes sao instancias
 * (quem chama poe em HISM). Unidades em cm; espaco do balde: base (centro do fundo) na origem, Z para cima, frente +X
 * (etiqueta), alcas em Y.
 */
enum class EBaldeExpo : uint8 { Zinco, Plastico, Esmaltado };

namespace BaldesExpo
{
	/** Medidas do balde (cm). NivelAgua = fracao da altura. */
	struct FForma
	{
		EBaldeExpo Estilo = EBaldeExpo::Zinco;
		float RaioBaixo = 10.5f;
		float RaioTopo = 14.f;
		float Altura = 34.f;
		float NivelAgua = 0.8f;
		bool bAlca = true;     // alca de arame deitada para tras (zinco e esmaltado)
	};
	/** Forma padrao de cada estilo, em escala (1 = balde de 34-36 cm para hastes de 50-75 cm). */
	FForma FormaPadrao(EBaldeExpo Estilo, float Escala = 1.f);
	/** Raio da parede de fora na altura Z (cm). */
	float RaioEm(const FForma& F, float Z);

	/** Materiais de um balde (Agua vem de quem chama: M_AguaSuperficie ou M->Filme). */
	struct FMats
	{
		UMaterialInterface* Corpo = nullptr;
		UMaterialInterface* Borda = nullptr;    // borda, aro do fundo e frisos (esmaltado: verde)
		UMaterialInterface* Detalhe = nullptr;  // alca de arame, orelhas, rebites
		UMaterialInterface* Desgaste = nullptr; // aro de baixo mais escuro (zinco)
		UMaterialInterface* Agua = nullptr;
	};
	/**
	 * Paleta coerente: Tom escolhe a variante (zinco: 3 tons de galvanizado; plastico: 0 preto, 1 verde, 2 branco;
	 * esmaltado: 0 creme com borda verde, 1 branco com borda azul-petroleo, 2 verde salvia com borda creme).
	 */
	FMats Materiais(AMundoFlor* M, EBaldeExpo Estilo, int32 Tom, UMaterialInterface* Agua);

	/** Balde inteiro (corpo, borda, frisos, alcas e agua) posto por T (rotacao e posicao; frente = +X de T). */
	void Balde(FBuqueGeo& G, const FMats& Mats, const FTransform& T, const FForma& F);

	/** Como as hastes de uma especie ficam no balde. */
	struct FMacoTipo
	{
		int32 Hastes = 18;
		float Abertura = 28.f;    // graus das hastes de fora (as do meio ficam quase em pe)
		float Botoes = 0.15f;     // fracao de botoes (variante c)
	};
	/** Padrao por Forma do catalogo (rosa, gerbera, girassol, lirio, gipsofila, lavanda, tulipa...). */
	FMacoTipo TipoPorForma(const FString& Forma);

	/**
	 * Maco de hastes reais (malha Id do HastesCorte) no balde posto por T. N = quantas (<= 0: o padrao do tipo).
	 * AlturaMax = cm acima da base do balde que as cabecas nao passam (prateleira, geladeira; <= 0 sem limite).
	 * FolgaTras (> 0) = cm livres atras do balde (-X de T: parede, fundo da geladeira): as hastes que iam passar disso
	 * ficam mais em pe. Saida no mesmo espaco de T. false se a malha nao existe (quem chama desenha o antigo).
	 */
	bool Maco(const FString& Id, const FTransform& T, const FForma& F, const FMacoTipo& Tipo, int32 N, float AlturaMax, int32 Semente,
		TArray<HastesCorte::FHastePosta>& Saida, float FolgaTras = 0.f);

	/** Materiais da etiqueta de preco. */
	struct FMatsEtiqueta
	{
		UMaterialInterface* Lousa = nullptr;
		UMaterialInterface* Moldura = nullptr;
		UMaterialInterface* Pregador = nullptr;
		UMaterialInterface* Mola = nullptr;
		UMaterialInterface* Faixa = nullptr;    // cor da flor
		UMaterialInterface* Icone = nullptr;    // florzinha da faixa (creme)
	};
	FMatsEtiqueta MateriaisEtiqueta(AMundoFlor* M, const FLinearColor& CorFlor);
	/** Lugares do texto 3D da etiqueta (mundo do T; +X da rotacao = para quem le). */
	struct FLugarEtiqueta
	{
		FTransform Preco;
		FTransform PorHaste;
		float AlturaPreco = 4.f;       // tamanho do texto (cm)
		float AlturaPorHaste = 1.5f;
	};
	/**
	 * Plaquinha (Larg x Alt cm) pendurada na frente do balde por um pregador de madeira na borda, acompanhando a
	 * parede conica. Devolve onde vai o texto.
	 */
	FLugarEtiqueta Etiqueta(FBuqueGeo& G, const FMatsEtiqueta& Mats, const FTransform& T, const FForma& F, float Larg = 12.f, float Alt = 8.5f);
}
