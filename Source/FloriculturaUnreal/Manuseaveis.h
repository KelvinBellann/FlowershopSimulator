#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuqueGeo.h"
#include "ManuseaveisGeo.h"
#include "Manuseaveis.generated.h"

class AMundoFlor;
class ALojaFlor;
class AJogadorFP;
class ABuques;
class UPartesMoveis;
class UProceduralMeshComponent;
class UBoxComponent;
class UPrimitiveComponent;
class USceneComponent;
class USoundBase;
class UFlorSave;

/** O que o objeto e (geometria, icone e o que o clique faz). */
enum class EManTipo : uint8
{
	TesouraFlorista, TesouraFita, Alicate, Faca, Carretel, Rolo, Espuma, Borrifador, Luvas, Grampeador, Calculadora, Bloco, Caneta, Durex
};

/** Lugar da mesa de montagem onde o objeto encaixa sozinho. */
enum class EManEncaixe : uint8 { Papel, Fita, Pequeno };

/** Um objeto que o jogador pega: mora num lugar fixo (gaveta, armario) e pode ir para a mao e para a mesa. */
USTRUCT()
struct FManItem
{
	GENERATED_BODY()

	/** Malha do objeto (procedural, sem colisao). Outer = ator dono do movel (loja ou deposito). */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Malha = nullptr;
	/** Caixa de mira do objeto (so canal Visibility), presa a Malha. */
	UPROPERTY()
	TObjectPtr<UBoxComponent> Toque = nullptr;
	/** Onde mora: pivo da gaveta (anda junto) ou nulo (armario parado: CasaXf em coordenadas do mundo). */
	UPROPERTY()
	TObjectPtr<USceneComponent> Casa = nullptr;
	/** Dono da gaveta/porta da casa (para "Guardar" mirando a gaveta aberta). */
	UPROPERTY()
	TObjectPtr<UPartesMoveis> CasaPartes = nullptr;
	/** Lugar vazio na casa: mirando com o objeto fora, E traz o objeto de volta. */
	UPROPERTY()
	TObjectPtr<UBoxComponent> CasaToque = nullptr;

	FString Id;                                  // estavel (save): "tesoura_florista", "papel_kraft"...
	FString Nome;                                // texto do jogo (sem acentos)
	EManTipo Tipo = EManTipo::TesouraFlorista;
	EManEncaixe Encaixe = EManEncaixe::Pequeno;
	int32 ItemBuque = INDEX_NONE;                // indice no CatalogoBuque (papel e fita)
	int32 Variante = 0;                          // cor/semente
	FTransform CasaXf = FTransform::Identity;    // relativo a Casa (ou mundo)
	int32 CasaParte = INDEX_NONE;                // parte (gaveta/porta) da casa em CasaPartes
	int32 Lugar = -1;                            // -1 em casa, -2 na mao, >= 0 lugar da mesa
	int32 EstoqueVisto = -1;                     // estoque desenhado (papel/fita)
	FVector Centro = FVector::ZeroVector;        // caixa da geometria (cm, espaco do objeto)
	FVector Meia = FVector(2.f, 2.f, 2.f);
	// Voo (volta para casa ou pousa na mesa): de VooDe ate o destino em MAN_VOO segundos.
	float VooT = -1.f;
	FTransform VooDe = FTransform::Identity;
	FBuqueGeo Geo;                               // geometria no espaco do objeto (apoiado em Z 0)
};

/** Lugar marcado na mesa de montagem (feltro): encaixe automatico. */
USTRUCT()
struct FManLugarMesa
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Feltro = nullptr;
	FTransform Xf = FTransform::Identity;        // mundo (cm): onde o objeto apoia
	EManEncaixe Tipo = EManEncaixe::Pequeno;
	int32 Item = INDEX_NONE;
	bool bAceso = false;
};

/**
 * Objetos manuseaveis de gavetas e armarios (agente MANUSEAVEIS): troca o recheio de cubos das gavetas e armarios
 * da loja e do deposito por objetos modelados (BuqueGeo/ManuseaveisGeo) e deixa o jogador pegar ferramentas, papeis,
 * fitas e miudezas (E), levar na mao (malha real, canto de baixo a esquerda), pousar na mesa de montagem (lugares
 * marcados, encaixe automatico), guardar de volta e usar (clique). Papel e fita na mesa entram ja escolhidos na
 * montagem do buque (ABuques::PreSelecionar). Tudo volta para o lugar na virada do dia.
 * Criado pelo ALojaFlor::Montar (depois do deposito). Contrato: /home/claude/ue/API_MANUSEAVEIS.md.
 */
UCLASS()
class FLORICULTURAUNREAL_API AManuseaveis : public AActor
{
	GENERATED_BODY()

public:
	AManuseaveis();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo, ALojaFlor* LojaDona);
	/** O ator do mundo deste contexto (ou nulo). Barato: guarda o ultimo achado. */
	static AManuseaveis* Do(const UObject* Contexto);

	// ---------- chamados pelo ALojaFlor (DicaInterativa / UsarInterativo) e pelo HUD ----------
	/** Cartao da mira para objetos, lugares da mesa e casas vazias; vazio se a peca nao e daqui. */
	FString Dica(const UPrimitiveComponent* Comp) const;
	/** E do jogador. true se tratou (pegar, colocar, guardar, trocar, trazer de volta). */
	bool Usar(const UPrimitiveComponent* Comp, AJogadorFP* Jogador);
	/** Cartao do objeto na mao (o HUD desenha embaixo, no meio); vazio de mao vazia. */
	FString TextoMao() const;
	bool MaoOcupada() const { return NaMao != INDEX_NONE; }

	// ---------- montagem de buques ----------
	/** Indice no CatalogoBuque do papel (Embrulho) ou da fita (Fita) que esta na mesa; INDEX_NONE se nao tem. */
	int32 NaMesa(bool bFita) const;
	/** Ferramentas e espuma que estao na mesa (nomes, para o aviso). */
	TArray<FString> FerramentasNaMesa() const;
	/** ABuques::Entrar chama: papel e fita da mesa entram escolhidos (Buques->PreSelecionar). */
	void AoEntrarNaMontagem(ABuques* Buques);

	// ---------- arrumacao e save ----------
	/** Tudo volta para o lugar (fim do dia, carregar jogo). bAvisar: toast se algo estava fora. */
	void RecolherTudo(bool bAvisar);
	/** O que esta na mesa ("Id=Lugar"); o que esta na mao volta para casa ao carregar. */
	void SalvarEm(UFlorSave* Save) const;
	void CarregarDe(const UFlorSave* Save);

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;
	UPROPERTY()
	ALojaFlor* Loja = nullptr;
	UPROPERTY()
	USceneComponent* Raiz = nullptr;
	UPROPERTY()
	TArray<FManItem> Itens;
	UPROPERTY()
	TArray<FManLugarMesa> Lugares;
	/** Caixa sobre o tampo da mesa: miravel so com algo na mao ("Colocar na mesa"). */
	UPROPERTY()
	UBoxComponent* ZonaMesa = nullptr;
	/** Malha do objeto na mao: componente do jogador, preso na camera dele. */
	UPROPERTY()
	UProceduralMeshComponent* MaoMalha = nullptr;
	UPROPERTY()
	AJogadorFP* JogadorMao = nullptr;
	/** Recheios parados (gavetas, armarios, engradados): uma malha por movel. */
	UPROPERTY()
	TArray<UProceduralMeshComponent*> Decor;
	UPROPERTY()
	USoundBase* SomPegar = nullptr;
	UPROPERTY()
	USoundBase* SomTesoura = nullptr;
	UPROPERTY()
	USoundBase* SomPapel = nullptr;
	UPROPERTY()
	USoundBase* SomAgua = nullptr;

	FManMats Mt;
	int32 NaMao = INDEX_NONE;
	FTransform MaoBase = FTransform::Identity;   // pose do objeto na mao (relativa a camera)
	float MaoAnim = -1.f;                        // s do "usar" (tesoura abre e fecha, borrifador aperta)
	float Checagem = 0.f;                        // s ate conferir estoque e dia de novo
	int32 DiaVisto = -1;
	bool bEntradaLigada = false;
	bool bZonaAtiva = false;

	// ---------- montagem dos moveis ----------
	void Materiais();
	void LugaresDaMesa();
	void GavetasDaLoja(UPartesMoveis* Partes);
	void ArmarioDaLoja(UPartesMoveis* Partes);
	void Deposito();
	/** Parte pelo nome (n-esima com esse nome, na ordem em que foi registrada). */
	int32 AcharParte(const UPartesMoveis* Partes, const FString& Nome, int32 Ordem) const;
	/** Malha procedural parada presa em Pai (Outer = dono do Pai); Xf relativo ao Pai (ou mundo sem Pai). */
	UProceduralMeshComponent* NovaDecor(AActor* Dono, USceneComponent* Pai, const FBuqueGeo& G);
	/** Registra um objeto manuseavel morando em Casa (pivo ou nulo = mundo) na posicao CasaXf. */
	int32 NovoItem(AActor* Dono, USceneComponent* Casa, UPartesMoveis* Partes, int32 Parte, const FTransform& CasaXf, EManTipo Tipo, const FString& Id,
		const FString& Nome, int32 ItemBuque = INDEX_NONE, int32 Variante = 0);
	/** (Re)faz a geometria do objeto (papel e fita conforme o estoque) e a caixa de mira. */
	void ConstruirGeo(FManItem& It);

	// ---------- acoes ----------
	int32 ItemDoToque(const UPrimitiveComponent* Comp) const;
	int32 ItemDaCasa(const UPrimitiveComponent* Comp) const;
	int32 LugarDoFeltro(const UPrimitiveComponent* Comp) const;
	bool EhDaMesa(const UPrimitiveComponent* Comp) const;
	/** Lugar da mesa para o objeto: livre do tipo dele, ou o ocupado (troca). INDEX_NONE se nenhum. */
	int32 LugarPara(int32 Item) const;
	void Pegar(int32 Item, AJogadorFP* Jogador);
	void Colocar(int32 Item, int32 Lugar);
	void Guardar(int32 Item, bool bVoo);
	void Clique();
	void MostrarNaMao(AJogadorFP* Jogador);
	void EsconderMao();
	FTransform DestinoDe(const FManItem& It) const;
	void Pousar(FManItem& It);
	void AtualizarToques();
	void AtualizarDestaque();
	void ConferirEstoque();
	FString NomeQuantidade(const FManItem& It) const;
	void Tocar(USoundBase* Som, const FVector& Onde, float Volume) const;
	void LigarEntrada();
};
