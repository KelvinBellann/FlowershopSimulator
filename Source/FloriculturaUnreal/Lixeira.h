#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Lixeira.generated.h"

class AMundoFlor;
class AJogadorFP;
class USceneComponent;
class UPrimitiveComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UAudioComponent;
class UTextRenderComponent;
struct FFlorCartao;
struct FVaso;

/** Modelo da lixeira: pedal (loja), tambor de compostagem (deposito) e cacamba de jardinagem (saida das estufas). */
enum class ELixModelo : uint8 { Pedal, Tambor, Cacamba };

/** Uma lixeira/composteira montada no mundo (cm, coordenadas da Unreal). */
struct FLixPonto
{
	FString Nome;                       // "loja", "deposito", "estufas" (aviso e rotulo do assistente)
	ELixModelo Modelo = ELixModelo::Pedal;
	FVector Base = FVector::ZeroVector; // centro no chao
	float Yaw = 0.f;                    // frente (pedal, placa) = +X local
	FVector Boca = FVector::ZeroVector; // onde o vaso cai (centro da boca, um pouco acima)
	float AnguloMax = 80.f;             // graus da tampa toda aberta
	float Abertura = 0.f;               // 0 fechada .. 1 aberta (animada)
	bool bAbrindo = false;              // alvo da animacao (para tocar o som so na troca)
	float AbertaAte = 0.f;              // s: fica aberta ate aqui depois de usar
};

/** Vaso voando para a lixeira (ou sumindo no lugar). */
struct FLixVoo
{
	UInstancedStaticMeshComponent* Grupo = nullptr;   // vivo pelo ALixeira::GruposVoo
	int32 Inst = INDEX_NONE;
	FTransform Ini;
	FVector Fim = FVector::ZeroVector;
	float T = 0.f, Dur = 0.5f;
	int32 Lixeira = INDEX_NONE;    // INDEX_NONE: some no lugar (lixeira longe)
	float Giro = 0.f;
};

/** Pedacinho de folha seca ou terra que espirra quando o vaso cai. */
struct FLixPedaco
{
	int32 Tipo = 0;                // indice em ALixeira::Pedacos
	int32 Inst = INDEX_NONE;
	FVector Pos = FVector::ZeroVector, Vel = FVector::ZeroVector;
	float Vida = 0.f, Dur = 0.6f, Tam = 1.f;
	FRotator Giro = FRotator::ZeroRotator;
};

/**
 * Lixeiras de compostagem (agente DESCARTE): tres lixeiras modeladas (pedal na loja ao lado do caixa, tambor de
 * compostagem no deposito ao lado da porta do patio e cacamba com placa DESCARTE / COMPOSTO na saida das estufas,
 * perto do painel). A tampa abre quando o jogador chega perto com um vaso na mao, quando mira nela e ao jogar algo.
 *
 * Interacao (jogador leigo):
 * - Com um vaso na mao, mirar a lixeira mostra "Descartar: especie (perde R$ X)" e E joga fora.
 * - Sem vaso, E na lixeira tira todas as plantas mortas das bancadas e vitrines.
 * - Tecla X (atalho, sem carregar): mirando um vaso da bancada/vitrine (ou com um vaso na mao) manda direto para a
 *   lixeira mais proxima (voa ate ela se estiver perto; longe, some no lugar com um punhado de folhas).
 * - Planta viva pede confirmacao: apertar de novo em 3 s.
 * O descarte registra o desperdicio na Gestao (planta viva: valor de venda ou da muda; sempre: vaso + substrato,
 * pelo AoDescartarVaso; a planta morta ja foi contada no AoMorrer). Cada 5 plantas viram 1 saco de adubo, que
 * desconta R$ 6 na proxima compra de mudas do dia (devolve no saldo e abate do gasto com mudas na Gestao).
 *
 * Integracao: o AMundoFlor cria e chama Montar() no IniciarJogo (M->Lixeira); DicaMira/Usar chamam
 * DicaInterativa/UsarInterativo antes dos outros testes; E no vaso morto chama Descartar.
 */
UCLASS()
class FLORICULTURAUNREAL_API ALixeira : public AActor
{
	GENERATED_BODY()

public:
	ALixeira();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

	/** Cartao da mira quando o alvo e uma das lixeiras; vazio se nao e. */
	FString DicaInterativa(const UPrimitiveComponent* Alvo) const;
	/** E numa lixeira: joga fora o vaso da mao ou, sem vaso, tira as plantas mortas. true = era uma lixeira. */
	bool UsarInterativo(const UPrimitiveComponent* Alvo, AJogadorFP* J);
	/**
	 * Joga o vaso fora (bancada, vitrine ou mao) na lixeira mais proxima, com animacao, desperdicio na Gestao e
	 * composto. Planta viva so sai na segunda chamada em 3 s (a primeira avisa). Tecla: letra citada no aviso.
	 * true = o vaso saiu do jogo.
	 */
	bool Descartar(int32 VasoId, const TCHAR* Tecla = TEXT("E"));
	/** Tira todas as plantas mortas das bancadas e vitrines (compostagem, gratis). Devolve quantas. */
	int32 RecolherMortas();
	/** Centro da boca da lixeira mais perto do ponto (cm); Nome recebe "loja"/"deposito"/"estufas". */
	FVector MaisProxima(const FVector& PosCm, FString* Nome = nullptr) const;
	/** Quanto se perde jogando o vaso fora (R$): planta viva (venda ou muda) + vaso e substrato. */
	float PerdaDe(int32 VasoId) const;
	/** Acrescenta ao cartao de um vaso (mira ou mao) a tecla X e o pedido de confirmacao, quando cabem. */
	void CompletarCartaoVaso(int32 VasoId, FFlorCartao& C) const;
	/** Plantas mortas agora nas bancadas e vitrines (recontado 1 vez por segundo). */
	int32 MortasAgora() const { return NMortas; }
	int32 SacosAdubo() const { return Sacos; }

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;

	// ---------- pecas ----------
	/** Pecas fixas de cada lixeira (uma ISM por lixeira, malha e material: a mira sabe qual lixeira e). */
	UPROPERTY()
	TMap<FString, UInstancedStaticMeshComponent*> Grupos;
	/** Dobradica da tampa e eixo do pedal de cada lixeira (giram no Tick). */
	UPROPERTY()
	TArray<USceneComponent*> Tampas;
	UPROPERTY()
	TArray<USceneComponent*> Pedais;
	UPROPERTY()
	TArray<UAudioComponent*> SonsTampa;
	UPROPERTY()
	TArray<UAudioComponent*> SonsQueda;
	/** Vasos voando para a lixeira (uma ISM por malha de planta, com o dado de murcha) e o punhado de folhas/terra. */
	UPROPERTY()
	TMap<UStaticMesh*, UInstancedStaticMeshComponent*> GruposVoo;
	UPROPERTY()
	TArray<UInstancedStaticMeshComponent*> Pedacos;   // [0] folhas secas, [1] terra
	/** Componente da mira -> indice da lixeira. */
	TMap<const UPrimitiveComponent*, int32> CompLixeira;

	TArray<FLixPonto> Pontos;
	/** s: ate quando cada lixeira conta como mirada (escrito pela DicaInterativa, que e const). */
	mutable TArray<float> MiradaAte;

	// ---------- animacoes ----------
	TArray<FLixVoo> Voos;
	TArray<FLixPedaco> PedacosVivos;
	TMap<UInstancedStaticMeshComponent*, TArray<int32>> InstLivres;

	// ---------- estado ----------
	int32 PendenteVaso = INDEX_NONE;   // planta viva esperando a confirmacao
	float PendenteAte = 0.f;
	int32 NMortas = 0;
	int32 Composto = 0;                // plantas na compostagem desde o ultimo saco
	int32 Sacos = 0;                   // sacos de adubo esperando uma compra de mudas
	float ProximaConta = 0.f;

	// ---------- montagem ----------
	UInstancedStaticMeshComponent* NovaIsm(UStaticMesh* Malha, UMaterialInterface* Mat, bool bColisao, bool bSombra);
	void Peca(int32 L, int32 Malha, UMaterialInterface* Mat, const FVector& PosLocal, const FRotator& Giro, const FVector& Escala, bool bColisao = true);
	UStaticMeshComponent* PecaMovel(int32 L, USceneComponent* Pivo, int32 Malha, UMaterialInterface* Mat, const FVector& PosLocal, const FRotator& Giro, const FVector& Escala, bool bMira);
	USceneComponent* NovoPivo(int32 L, const FVector& PosLocal);
	void Rotulo(int32 L, const FString& Texto, const FVector& PosLocal, float Tamanho, const FColor& Cor);
	void MontarPedal(int32 L);
	void MontarTambor(int32 L);
	void MontarCacamba(int32 L);
	FTransform Quadro(int32 L) const;

	// ---------- jogo ----------
	int32 LixeiraDe(const UPrimitiveComponent* Alvo) const;
	int32 IndiceMaisProxima(const FVector& PosCm) const;
	bool TelaCheia() const;
	void LerTecla();
	float Agora() const;
	/** Valor da planta viva que vai fora: preco de venda se ja vende, senao o que custou a muda. */
	float ValorPlanta(const FVaso& V) const;
	void AbrirPorUm(int32 L, float Segundos);
	void AnimarTampas(float Dt);
	void AnimarVoos(float Dt);
	void SoltarFolhas(const FVector& Pos, int32 N);
	int32 PegarInstancia(UInstancedStaticMeshComponent* G, const FTransform& T);
	void LargarInstancia(UInstancedStaticMeshComponent* G, int32 Inst);
	void AnimarSaida(UStaticMesh* Malha, const FTransform& Ini, float Murcha, int32 Lixeira);
	void Compostar(int32 Plantas);
	void Contar();
	void Tocar(UAudioComponent* Som, float Volume);
};
