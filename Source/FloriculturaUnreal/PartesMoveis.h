#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PartesMoveis.generated.h"

class USceneComponent;
class UPrimitiveComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;

/** Como a parte se mexe e como a dica fala dela. */
enum class ETipoParte : uint8
{
	Gaveta,     // desliza (Curso)
	Porta,      // gira no pivo da dobradica (Giro)
	Tampa,      // gira no pivo da dobradica de cima (Giro)
	Enrolar     // porta de enrolar: o pivo (em cima) encolhe na altura (EscalaAberta)
};

/**
 * Uma parte que abre e fecha: o pivo (USceneComponent) leva as pecas e o conteudo junto.
 * Fechada = transformacao relativa do pivo quando foi registrada; aberta = + Curso, * Giro, * EscalaAberta.
 */
USTRUCT()
struct FParteMovel
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<USceneComponent> Pivo = nullptr;
	UPROPERTY()
	TObjectPtr<USoundBase> SomAbrir = nullptr;
	UPROPERTY()
	TObjectPtr<USoundBase> SomFechar = nullptr;

	FString Nome;                                   // "Gaveta do balcao" (sem acentos; nao precisa evitar "Caixa")
	FString Conteudo;                               // o que se ve dentro (aparece na dica com ela aberta)
	ETipoParte Tipo = ETipoParte::Gaveta;
	FVector PosFechada = FVector::ZeroVector;       // cm, relativo ao pai do pivo
	FRotator GiroFechado = FRotator::ZeroRotator;
	FVector EscalaFechada = FVector::OneVector;
	FVector Curso = FVector::ZeroVector;            // cm (espaco do pai) quando aberta
	FRotator Giro = FRotator::ZeroRotator;          // giro local extra quando aberta
	FVector EscalaAberta = FVector::OneVector;      // multiplica a escala fechada quando aberta
	float Segundos = 0.45f;                         // tempo de abrir (ou fechar)
	float Abertura = 0.f;                           // 0 fechada .. 1 aberta (anda no Tick)
	bool bAberta = false;                           // para onde esta indo
	float FecharEm = -1.f;                          // fecha sozinha nesse tempo de jogo (s); -1 nao
	float Volume = 0.6f;
	float RaioAuto = 0.f;                           // > 0: porta automatica (abre com o jogador perto)
	FVector CentroAuto = FVector::ZeroVector;       // cm, mundo
	FVector Medidas = FVector::ZeroVector;          // gaveta pronta (NovaGaveta): L, A, P em cm; zero nas outras
};

/**
 * Sistema reutilizavel de partes moveis (gavetas, portas de armario, tampas, porta de camara fria, porta de enrolar).
 * O dono cria as pecas presas a um pivo, chama Adicionar(...) e Alvo(...) para cada peca que o jogador pode mirar.
 * O AMundoFlor pergunta Dica(C) / Usar(C) pelo ALojaFlor (DicaInterativa / UsarInterativo).
 * So anima as partes que estao se mexendo (nada de custo com tudo parado).
 */
UCLASS()
class FLORICULTURAUNREAL_API UPartesMoveis : public UActorComponent
{
	GENERATED_BODY()

public:
	UPartesMoveis();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Registra uma parte (o pivo ja deve estar na posicao fechada). Devolve o indice. */
	int32 Adicionar(const FString& Nome, ETipoParte Tipo, USceneComponent* Pivo, const FVector& Curso, const FRotator& Giro, float Segundos = 0.45f);
	/** Peca que o jogador mira para usar a parte (precisa de colisao de consulta no canal Visibility). */
	void Alvo(int32 Indice, UPrimitiveComponent* Peca);
	void DefinirSons(int32 Indice, USoundBase* Abrir, USoundBase* Fechar, float Volume = 0.6f);
	void DefinirEscalaAberta(int32 Indice, const FVector& Escala);
	void DefinirConteudo(int32 Indice, const FString& Texto);
	/** Porta automatica: abre enquanto o jogador estiver a menos de RaioCm de CentroCm (no plano). */
	void DefinirAutomatica(int32 Indice, const FVector& CentroCm, float RaioCm);

	/** Indice da parte dona da peca mirada, ou INDEX_NONE. */
	int32 ParteDe(const UPrimitiveComponent* Peca) const;
	/** Texto da dica ("Gaveta do balcao: E abrir"); vazio se a peca nao e de nenhuma parte. */
	FString DicaDe(const UPrimitiveComponent* Peca) const;
	/** Abre/fecha a parte dona da peca. true se a peca era de uma parte. */
	bool UsarPeca(const UPrimitiveComponent* Peca);

	void AbrirParte(int32 Indice, bool bAbrir);
	void AlternarParte(int32 Indice);
	bool EstaAberta(int32 Indice) const;
	/** 0 fechada .. 1 aberta (posicao atual da animacao). */
	float AberturaDe(int32 Indice) const;
	/** Fecha sozinha depois de Segundos (ex.: gaveta da registradora depois da venda). */
	void FecharDepois(int32 Indice, float Segundos);
	int32 Quantas() const { return Lista.Num(); }
	USceneComponent* PivoDe(int32 Indice) const;
	/** Nome registrado da parte ("Gaveta do balcao"); vazio se o indice nao existe. */
	FString NomeDe(int32 Indice) const;
	/** Medidas de uma gaveta feita por NovaGaveta (L, A, P em cm). false se a parte nao e gaveta pronta. */
	bool MedidasGaveta(int32 Indice, FVector& LAP) const;
	/**
	 * Tira o recheio antigo de uma gaveta pronta: destroi as pecas de malha presas ao pivo que nao sao da estrutura
	 * (a estrutura feita por NovaGaveta tem a tag TagEstrutura()). Usado pelos objetos manuseaveis (Manuseaveis.h).
	 */
	void LimparRecheio(int32 Indice);
	/** Tag das pecas da estrutura de uma gaveta pronta (frente, fundo, laterais, traseira, puxador). */
	static FName TagEstrutura() { return FName(TEXT("PM_Estrutura")); }

	// ---------- montagem (pecas criadas no ator dono, presas a raiz dele) ----------
	/** Pivo novo na raiz do dono (cm e giro relativos a raiz). */
	USceneComponent* NovoPivo(const FVector& PosCm, const FRotator& Giro);
	/** Peca de malha presa a um pivo (sem colisao e sem sombra; use Miravel para a peca que o jogador mira). */
	UStaticMeshComponent* NovaPeca(USceneComponent* Pai, UStaticMesh* Malha, const FVector& PosCm, const FRotator& Giro, const FVector& Escala, UMaterialInterface* Mat);
	/**
	 * Gaveta pronta: frente, fundo, laterais, traseira e puxador num pivo no centro da frente (X local = Direcao).
	 * L x A x P em cm (largura, altura da frente, profundidade). O conteudo vai no pivo: X de -P+3 a -3,
	 * Y de -L/2+3 a L/2-3, fundo em Z = -A/2 + 1,5. Devolve o indice da parte (a frente ja e o alvo).
	 */
	int32 NovaGaveta(const FString& Nome, const FString& Conteudo, UStaticMesh* MalhaCubo, const FVector& FrenteCm, const FVector& Direcao,
		float L, float A, float P, float CursoCm, UMaterialInterface* MatFrente, UMaterialInterface* MatCaixa, UMaterialInterface* MatPuxador);
	/** Torna a peca miravel (bloqueia o canal Visibility) e, se bSolida, tambem barra o jogador. */
	static void Miravel(UPrimitiveComponent* Peca, bool bSolida);

private:
	UPROPERTY()
	TArray<FParteMovel> Lista;

	TMap<const UPrimitiveComponent*, int32> Alvos;

	void MudarAlvo(int32 Indice, bool bAbrir);
	void Aplicar(FParteMovel& P) const;
};
