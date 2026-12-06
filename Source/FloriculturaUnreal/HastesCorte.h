#pragma once

#include "CoreMinimal.h"

class AActor;
class UStaticMesh;
class USceneComponent;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;

/**
 * Hastes de corte realistas: uma fonte so de geometria para todas as flores de corte do jogo (baldes da loja e da
 * vitrine, camara fria, buque 3D, buques prontos, maco e buque na mao dos clientes).
 *
 * As malhas vem do gerador C# (gerador/Hastes.cs, mesmas cabecas das plantas em vaso) exportadas em
 * Importar/hastes e importadas pelo init_unreal.py em /Game/Floricultura/Hastes (materiais MI_Folha, MI_Petala e
 * M_Solido, como as plantas; cor da flor gravada por vertice, uma malha por cor):
 *   haste_<id>_<a|b|c>   haste inteira em tamanho real (cm), base do talo na origem, talo subindo em +Z;
 *   cabeca_<id>_<a|b|c>  so o alto (pescoco curto + cabeca, ou o ramo de cima nas folhagens), para o buque 3D.
 * <id> = Id do CatalogoBuque (flores e folhagens) ou um extra da loja (rosa_coral, gerbera_amarela, lirio_rosa,
 * lavanda). Variantes: a = aberta, b = abrindo, c = botao (folhagens: outro ramo).
 * Sem as malhas (projeto ainda nao importou) as funcoes devolvem nullptr/false e quem chama desenha o antigo.
 */
namespace HastesCorte
{
	constexpr int32 VARIANTES = 3;

	/** Malha (Id) mais parecida para uma Forma do catalogo e uma cor: mesma forma, cor mais perto. Vazio se nao ha. */
	FString IdPorForma(const FString& Forma, const FLinearColor& Cor);
	/** Indice do CatalogoBuque da flor (Cat Flor) de cor mais parecida (INDEX_NONE se o catalogo nao tem flor). */
	int32 ItemFlorPorCor(const FLinearColor& Cor);

	/** Haste inteira (Variante 0..2) ou nullptr. Variante que falta cai para outra que exista. */
	UStaticMesh* Haste(const FString& Id, int32 Variante);
	/** So o alto da haste (buque 3D) ou nullptr. */
	UStaticMesh* Cabeca(const FString& Id, int32 Variante);
	/** Altura da malha em cm (topo da caixa envolvente; a base fica em 0). */
	float Altura(const UStaticMesh* Malha);
	/** Sorteia a variante: Botoes = chance de botao (c), o resto se divide entre aberta (a) e abrindo (b). */
	int32 SortearVariante(FRandomStream& R, float Botoes);

	/** Uma haste posta: malha e transformacao (cm). */
	struct FHastePosta
	{
		UStaticMesh* Malha = nullptr;
		FTransform Xf;
	};

	/**
	 * Recipiente redondo das hastes (balde, vaso de vidro, vasinho), no mesmo espaco das hastes (cm): Centro = centro
	 * do fundo; a parede de DENTRO vai de RaioFundo (no fundo) a RaioBoca (na borda, Altura acima do Centro).
	 * Altura <= 0 = sem recipiente.
	 */
	struct FRecipienteHaste
	{
		FVector Centro = FVector::ZeroVector;
		float RaioFundo = 0.f, RaioBoca = 0.f, Altura = 0.f;
	};

	/** Quanto (cm) a haste posta (folhas, talo e flor) passa da parede de dentro abaixo da borda; <= 0 = nao passa. */
	float InvasaoNoRecipiente(const UStaticMesh* Malha, const FTransform& Xf, const FRecipienteHaste& Rec);

	/**
	 * Haste com o pe em Pe, o talo na direcao Eixo, girada Giro (rad) em volta do talo: devolve a transformacao que
	 * nao deixa folha nem talo atravessar a parede abaixo da borda (por cima pode passar e cair para fora). Mexe o
	 * minimo, nesta ordem: gira no proprio eixo, deixa mais em pe, puxa o pe para o meio e sobe o pe (escondido no
	 * balde, sem a cabeca passar de TopoMax acima do Centro; 0 = sem limite). Sem recipiente/envelope: a original.
	 */
	FTransform EncaixarNoRecipiente(const UStaticMesh* Malha, const FVector& Pe, const FVector& Eixo, float Giro, float Escala,
		const FRecipienteHaste& Rec, float TopoMax = 0.f);

	/**
	 * Maco em leque dentro de um balde ou vaso: N hastes com o pe no fundo (Fundo, cm, centro do fundo), cada uma
	 * inclinada para fora (ate Abertura graus, as de fora mais), giradas e com alturas variadas; as cabecas ficam
	 * abaixo de AlturaMax (cm acima do Fundo, a haste e encolhida se precisar). O pe fica do lado oposto da
	 * inclinacao (cruzam no meio do balde, como no balde real). Saida no mesmo espaco do Fundo. false sem malha.
	 * Com Recipiente, cada haste passa por EncaixarNoRecipiente (folhas nao atravessam a parede do vaso).
	 */
	bool Leque(const FString& Id, const FVector& Fundo, float AlturaMax, float RaioBalde, int32 N, int32 Semente,
		float Abertura, float Botoes, TArray<FHastePosta>& Saida, const FRecipienteHaste* Recipiente = nullptr);

	/** Grupo de instancias de uma malha de haste (sem colisao). bMovel para o que e limpo/redesenhado ou anda. */
	UInstancedStaticMeshComponent* NovoGrupo(AActor* Dono, USceneComponent* Pai, UStaticMesh* Malha, bool bMovel, bool bSombra, bool bHier);

	/**
	 * Maco na mao do cliente: troca as pecas (esferas antigas) por hastes reais do item, em leque, com o pe abaixo
	 * da mao (espaco do grupo do maco). false se nao ha malha (as pecas ficam como estavam).
	 */
	bool MacoNaMao(const TArray<UStaticMeshComponent*>& Pecas, const FString& ItemId, const FLinearColor& Cor, int32 Semente);
	/** Buque na mao do cliente: troca as pecas pelas cabecas das flores (achadas pelas cores do pedido). */
	bool BuqueNaMao(const TArray<UStaticMeshComponent*>& Pecas, const TArray<FLinearColor>& Cores, int32 Semente);
	/** Ramo de folhagem (ruscus/eucalipto) no lugar de uma folha oval do buque na mao, virado para Angulo (rad). */
	bool FolhagemNaMao(UStaticMeshComponent* Peca, float Angulo, int32 Semente);
	/** true se as malhas das hastes foram importadas (para nao criar pecas antigas a toa). */
	bool Disponivel();
}
