#pragma once

// Encaixe de plantas em recipientes (floreiras, jardineiras, canteiros elevados, cachepos, vasos decorativos...).
//
// Regra (vale para todo o jogo): nada da planta (folha, flor, haste) pode passar por dentro da parede do recipiente
// abaixo da borda. Por cima da borda a planta pode transbordar e cair para fora, como planta de verdade: o que fica
// alem da face de fora da parede pode descer abaixo da borda, desde que tenha passado POR CIMA dela (a faixa da
// parede, entre a face de dentro e a de fora, so pode ter folhagem acima da borda).
//
// Usa o envelope polar de cada malha (PlantasEnvelope.h, gerado de Importar/plantas/*.glb por
// gerador/plantas_envelope.py): menor altura da superficie em 16 setores x 16 faixas de raio. Para caber, na ordem:
// gira a planta (16 angulos), sobe o vaso ate ENC_MONTE acima da terra (monte de terra), sobe a terra ate
// ZTerraMax, achata no maximo 15% em X/Y e, por ultimo, reduz a escala (ate EscalaMinFrac da pedida).
#include "CoreMinimal.h"

class AMundoFlor;

/** Recipiente (cm e graus, espaco do mundo da Unreal, Z para cima). */
struct FEncaixeRecipiente
{
	FVector Centro = FVector::ZeroVector;   // centro da boca no plano (o Z nao e usado)
	float Yaw = 0.f;                        // giro do recipiente (graus): MeioX fica no X girado
	bool bRedondo = false;                  // boca redonda de raio interno MeioX (MeioY ignorado)
	float MeioX = 20.f, MeioY = 20.f;       // meias medidas INTERNAS (cm)
	float Parede = 2.f;                     // espessura da parede (cm)
	float ZBorda = 30.f;                    // topo da parede (cm)
	float ZTerra = 28.f;                    // topo da terra (enterrado) ou fundo onde o vaso apoia (cm)
	float ZTerraMax = 28.f;                 // ate onde a terra pode subir para caber (2 a 4 cm abaixo da borda)
	float ZChao = -1.e6f;                   // chao em volta: as pontas que caem por fora nao entram nele
	float ZTeto = 1.e6f;                    // limite de cima (prateleira de cima, teto do nicho)
	bool bEnterrado = true;                 // true: vaso da malha enterrado ate a boca; false: apoiado em ZTerra
	                                        // (apoiado: nada desce abaixo de ZTerra por dentro das paredes)
};
// Obstaculo (parede atras, prateleira de cima): um FEncaixeRecipiente com bEnterrado = false e ZTerra bem baixo
// (sem fundo); a parede tem a altura ZBorda e a espessura Parede; ZTeto limita por cima.

/** Como a planta ficou. */
struct FEncaixeResultado
{
	FTransform Xf;            // transformacao da instancia (mundo)
	FString Malha;            // malha usada (ex.: "samambaia_media_a")
	float Escala = 1.f;       // escala em Z
	float Achatar = 1.f;      // fator de X/Y sobre a escala (0,85 a 1)
	float ZTerra = 0.f;       // nivel de terra que esta planta precisa (>= ZTerra do recipiente)
	float Raio = 0.f;         // raio da copa no mundo (cm), para espacar as mudas
	float Invasao = 0.f;      // pior invasao da parede (cm) que sobrou; <= 0 = cabe
	bool bCabe = false;
};

namespace EncaixePlanta
{
	/** Malha da especie como o AMundoFlor::Enfeitar escolhe (_a ou _b pela Semente; sem _b, _a). Vazio se nao ha. */
	FString MalhaDaEspecie(AMundoFlor* M, const FString& Especie, int32 Semente);

	/**
	 * Escala, achatamento, altura e giro para a malha caber no recipiente com o centro em PosLocal (cm, no sistema do
	 * recipiente: X ao longo de MeioX). Yaw = giro pedido (graus, relativo ao recipiente). Devolve Saida.bCabe.
	 */
	bool Ajustar(const FEncaixeRecipiente& Rec, const FString& Malha, const FVector2D& PosLocal, float Yaw, float Escala,
		float EscalaMinFrac, FEncaixeResultado& Saida, const TArray<FEncaixeRecipiente>* Obstaculos = nullptr);

	/** Ajusta e planta (mesmo grupo de instancias do Enfeitar). Se nao couber nem na escala minima, nao planta. */
	bool Plantar(AMundoFlor* M, const FEncaixeRecipiente& Rec, const FString& Especie, const FVector2D& PosLocal, float Yaw,
		float Escala, int32 Semente, float EscalaMinFrac = 0.35f, FEncaixeResultado* Saida = nullptr,
		const TArray<FEncaixeRecipiente>* Obstaculos = nullptr);

	/**
	 * Enche o recipiente de mudas sem sobrepor: fileiras/aneis a partir das paredes (uma fileira so no meio se for
	 * estreito), espacadas pelo raio real de cada planta ja ajustada. bCentroLivre deixa o meio vazio (pe de arvore).
	 * Devolve quantas plantou.
	 */
	int32 Preencher(AMundoFlor* M, const FEncaixeRecipiente& Rec, const TArray<FString>& Especies, int32 Semente,
		float EscalaMin, float EscalaMax, bool bCentroLivre = false);

	/** Maior escala (<= Escala) que cabe; util para quem so precisa do numero (ex.: lugar de vaso numa prateleira). */
	float EscalaQueCabe(const FEncaixeRecipiente& Rec, const FString& Malha, const FVector2D& PosLocal, float Escala);
}
