#pragma once

#include "CoreMinimal.h"

/**
 * Vaso de cada especie na escala 1 (as mesmas medidas da parte "vaso_*" das malhas <Id>_a/_b do gerador: boca, altura,
 * material). Usado pelo vaso cheio das mudas (PotesMuda.cpp, AMundoFlor::AtualizarPote) e pelos gotejadores da
 * irrigacao manual (IrrigacaoManual.cpp), que miram a borda do vaso.
 */
struct FFlorPote
{
	float Diam = 0.173f;   // m: diametro da boca
	float Alt = 0.145f;    // m: altura (a terra fica a ~91% dela)
	uint8 Cor = 0;         // 0 preto, 1 branco, 2 terracota, 3 cuia (fibra)
};

/** Vaso da especie (indice do CatalogoEspecies); especie sem medida conhecida = pote 17 preto. */
FFlorPote FlorPoteDaEspecie(int32 Esp);

/** Fracao da altura do vaso onde fica a terra (malhas do gerador: 0,132 / 0,145). */
constexpr float FLOR_POTE_TERRA = 0.91f;
