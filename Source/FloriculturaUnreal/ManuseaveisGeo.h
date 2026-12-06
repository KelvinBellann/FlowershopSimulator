#pragma once

#include "CoreMinimal.h"
#include "BuqueGeo.h"

class AMundoFlor;
class UMaterialInterface;

/**
 * Objetos de gaveta e armario modelados por codigo (agente MANUSEAVEIS), no mesmo padrao do BuqueGeo: tudo em cm,
 * Z para cima, apoiado em Z 0 (deitado como fica numa gaveta ou na mesa), comprimento principal em X.
 * Cada funcao emite no FBuqueGeo passando por T (rotacao e posicao, sem escala) e respeita G.Base.
 * Contrato e lista de objetos: /home/claude/ue/API_MANUSEAVEIS.md.
 */

/** Materiais dos objetos (pegos do kit do AMundoFlor uma vez so: M->Cor / M->Filme, ja cacheados). */
struct FManMats
{
	UMaterialInterface* Inox = nullptr;
	UMaterialInterface* AcoEscuro = nullptr;
	UMaterialInterface* Latao = nullptr;
	UMaterialInterface* Preto = nullptr;          // plastico preto fosco
	UMaterialInterface* Borracha = nullptr;       // pes de borracha, empunhadura
	UMaterialInterface* CaboVerde = nullptr;
	UMaterialInterface* CaboVermelho = nullptr;
	UMaterialInterface* CaboPreto = nullptr;
	UMaterialInterface* CaboAmarelo = nullptr;
	UMaterialInterface* MadeiraCabo = nullptr;
	UMaterialInterface* PapelBranco = nullptr;
	UMaterialInterface* PapelPauta = nullptr;     // linhas azuis do bloco
	UMaterialInterface* PapelMargem = nullptr;    // linha vermelha da margem
	UMaterialInterface* Creme = nullptr;          // cartoes
	UMaterialInterface* Kraft = nullptr;
	UMaterialInterface* KraftEscuro = nullptr;
	UMaterialInterface* Papelao = nullptr;
	UMaterialInterface* Rosa = nullptr;           // cartao rosa, estampa
	UMaterialInterface* Menta = nullptr;
	UMaterialInterface* Terracota = nullptr;
	UMaterialInterface* TerracotaClara = nullptr;
	UMaterialInterface* Espuma = nullptr;         // espuma floral (oasis)
	UMaterialInterface* EspumaFuro = nullptr;
	UMaterialInterface* Elastico = nullptr;
	UMaterialInterface* LuvaTecido = nullptr;
	UMaterialInterface* LuvaPalma = nullptr;
	UMaterialInterface* LuvaPunho = nullptr;
	UMaterialInterface* Vidro = nullptr;
	UMaterialInterface* Agua = nullptr;
	UMaterialInterface* Durex = nullptr;          // fita adesiva transparente
	UMaterialInterface* FitaMarrom = nullptr;     // fita de empacotar
	UMaterialInterface* Tela = nullptr;           // visor da calculadora
	UMaterialInterface* Solar = nullptr;
	UMaterialInterface* TeclaClara = nullptr;
	UMaterialInterface* TeclaEscura = nullptr;
	UMaterialInterface* TeclaLaranja = nullptr;
	UMaterialInterface* CorpoCalc = nullptr;
	UMaterialInterface* CapaBloco = nullptr;
	UMaterialInterface* CanetaAzul = nullptr;
	UMaterialInterface* Juta = nullptr;
	UMaterialInterface* ArameVerde = nullptr;
	UMaterialInterface* PistolaCorpo = nullptr;
	UMaterialInterface* BastaoCola = nullptr;
	UMaterialInterface* SacoSubstrato = nullptr;
	UMaterialInterface* SacoAdubo = nullptr;
	UMaterialInterface* RotuloClaro = nullptr;
	UMaterialInterface* RotuloAmarelo = nullptr;
	UMaterialInterface* Terra = nullptr;
	UMaterialInterface* GrampoCorpo = nullptr;    // tampa do grampeador
	UMaterialInterface* PresenteRosa = nullptr;
	UMaterialInterface* PresenteMenta = nullptr;
	UMaterialInterface* PresenteCreme = nullptr;
	UMaterialInterface* FitaPresente = nullptr;
	UMaterialInterface* FitaDourada = nullptr;
	UMaterialInterface* DiscoCarretel = nullptr;
	UMaterialInterface* Marca = nullptr;          // feltro dos lugares da mesa
	UMaterialInterface* MarcaAcesa = nullptr;     // feltro com destaque (mirando com algo na mao)
};

/** Preenche os materiais a partir do kit (chame uma vez na montagem). */
void ManPrepararMats(FManMats& Mt, AMundoFlor* M);

// ---------- ferramentas ----------
/** Faca floral aberta, deitada: cabo de madeira em -X, lamina curva (bico de papagaio) em +X; pino na origem. */
void ManFacaFloral(FBuqueGeo& G, const FManMats& Mt, const FTransform& T);
/** Grampeador fechado (14 cm em X, frente/boca em +X). Corpo = material da tampa. */
void ManGrampeador(FBuqueGeo& G, const FManMats& Mt, UMaterialInterface* Corpo, const FTransform& T);
/** Calculadora de mesa (12,5 x 8 cm, visor para +X). */
void ManCalculadora(FBuqueGeo& G, const FManMats& Mt, const FTransform& T);
/** Bloco de anotacoes com espiral em cima (+X), pautado. */
void ManBlocoNotas(FBuqueGeo& G, const FManMats& Mt, const FTransform& T);
/** Caneta esferografica deitada (ponta em +X). */
void ManCaneta(FBuqueGeo& G, const FManMats& Mt, UMaterialInterface* Corpo, const FTransform& T);
/** Fita adesiva transparente no suporte de mesa (serrinha em +X). */
void ManFitaAdesiva(FBuqueGeo& G, const FManMats& Mt, const FTransform& T);
/** Rolo de fita de empacotar marrom deitado (eixo Z). */
void ManFitaEmpacotar(FBuqueGeo& G, const FManMats& Mt, const FTransform& T);
/** Pistola de cola quente deitada de lado, bico em +X, com um bastao saindo atras. */
void ManPistolaCola(FBuqueGeo& G, const FManMats& Mt, const FTransform& T);
/** N bastoes de cola lado a lado (ao longo de X). */
void ManBastoesCola(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N);
/** Par de luvas de jardinagem deitadas, dedos para +X. */
void ManLuvas(FBuqueGeo& G, const FManMats& Mt, const FTransform& T);

// ---------- material de florista ----------
/** Tijolo de espuma floral (23 x 11 x 7,5 cm) com furos de haste em cima. */
void ManEspuma(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 Semente);
/** N vasinhos de barro encaixados (pilha), boca para cima; Raio = raio da boca. */
void ManVasinhos(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N, float Raio);
/** Elasticos de borracha soltos. */
void ManElasticos(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N, int32 Semente);
/** Maco de arame floral (hastes retas) com cinta de papel, ao longo de X. */
void ManArame(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, float Comp, int32 Semente);
/** Saco deitado (terra, substrato, adubo): almofadado, costuras nas pontas e rotulo em cima. L em X, W em Y, H altura. */
void ManSaco(FBuqueGeo& G, UMaterialInterface* Corpo, UMaterialInterface* Rotulo, UMaterialInterface* Faixa, const FTransform& T, float L, float W, float H);
/** Rolo de papel guardado deitado (eixo X). Raio <= tubo: so o tubo de papelao (acabou). */
void ManRolo(FBuqueGeo& G, UMaterialInterface* Papel, UMaterialInterface* Lateral, UMaterialInterface* Tubo, const FTransform& T, float Comp, float Raio,
	int32 Semente);
/** Carretel de fita deitado (eixo Z para cima), apoiado em Z 0; RaioFita = quanto de fita resta. */
void ManCarretel(FBuqueGeo& G, UMaterialInterface* Disco, UMaterialInterface* Fita, const FTransform& T, float RaioDisco, float Largura, float RaioFita,
	int32 Semente);

// ---------- papelaria e presente ----------
/** Pilha de cartoes de mensagem (9 x 6 cm); o de cima com uma florzinha impressa. */
void ManCartoes(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N, int32 Semente);
/** Envelopes deitados com a aba triangular. */
void ManEnvelopes(FBuqueGeo& G, UMaterialInterface* Mat, UMaterialInterface* Aba, const FTransform& T, int32 N, int32 Semente);
/** Etiquetas de kraft (tags) com ilhos e barbante. */
void ManEtiquetas(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N, int32 Semente);
/** Bloco de notas fiscais / pedidos (folhas soltas presas por grampo). */
void ManNotasFiscais(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 Semente);
/** Caixa de presente com tampa, fita cruzada e laco. L em X, P em Y, A altura. */
void ManCaixaPresente(FBuqueGeo& G, UMaterialInterface* Caixa, UMaterialInterface* Fita, const FTransform& T, float L, float P, float A);
/** Sacolas de papel kraft dobradas, empilhadas, com alca de papel torcido. */
void ManSacolas(FBuqueGeo& G, const FManMats& Mt, const FTransform& T, int32 N, int32 Semente);
/** Feltro de apoio da mesa (lugar marcado): placa arredondada fina. */
void ManFeltro(FBuqueGeo& G, UMaterialInterface* Mat, const FTransform& T, float L, float W);
