#pragma once

#include "CoreMinimal.h"
#include "MundoFlor.h"

/**
 * Etapa 7: catalogo das especies que o jogo simula (crescimento, agua, precos). A ordem e o indice salvo no
 * save (FVasoSalvo::Esp): especies novas entram NO FIM da lista. O Id e o nome base das malhas
 * /Game/Floricultura/Plantas/<Id>_a e <Id>_b.
 */
const TArray<FEspecieFlor>& CatalogoEspecies();
