#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Agua.generated.h"

class AMundoFlor;
class UInstancedStaticMeshComponent;
class UAudioComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;

/** Uma gota (ou um floco de nevoa) das particulas de agua. Dados puros: nada de UObject aqui. */
struct FAguaGota
{
	FVector P = FVector::ZeroVector;          // posicao (cm)
	FVector V = FVector::ZeroVector;          // velocidade (cm/s)
	float Vida = 0.f;                         // segundos que faltam (<= 0: vaga livre)
	float VidaMax = 1.f;
	float Tam = 1.f;                          // largura da gota ou diametro da nevoa (cm)
	float Arrasto = 1.f;                      // freio do ar (1/s): gotinha de nevoa freia muito, jato pouco
	FVector2D Ref = FVector2D::ZeroVector;    // centro da plataforma onde a gota para (bancada, taca)
	FVector2D Meia = FVector2D::ZeroVector;   // meia-medida da plataforma (cm); com bCirculo, X e o raio
	float ChaoAlto = 0.f;                     // altura da plataforma
	float ChaoBaixo = 0.f;                    // altura onde para fora dela (chao, espelho d'agua)
	bool bCirculo = false;
	bool bRespinga = false;                   // ao cair solta respingos
	bool bSom = false;                        // ao cair toca agua_gota (se perto do jogador)
};

/** Conjunto fixo de gotas desenhado por um ISM: instancias reaproveitadas em anel, nada alocado no Tick. */
USTRUCT()
struct FAguaPool
{
	GENERATED_BODY()

	UPROPERTY()
	UInstancedStaticMeshComponent* Ism = nullptr;

	TArray<FAguaGota> Gotas;
	TArray<FTransform> Buffer;   // transformacoes enviadas de uma vez ao ISM
	int32 Cursor = 0;
	int32 Vivas = 0;
	int32 Soltas = 0;            // gotas soltas desde a ultima atualizacao
	bool bNevoa = false;         // floco de nevoa: virado para a camera, cresce e some (alfa no dado 0)
	bool bVisivel = false;
};

/** Rega manual em andamento (chuveiro do regador varrendo o modulo). */
struct FAguaRega
{
	FVector Centro = FVector::ZeroVector;
	FVector Meia = FVector::ZeroVector;
	FVector2D Plataforma = FVector2D::ZeroVector;
	float T0 = 0.f;
	float Topo = 0.f;            // altura de onde a agua sai
	float ChaoAlto = 0.f;        // altura dos vasos/tampo
	bool bEixoX = true;          // varre ao longo de X (senao Y)
	bool bAtiva = false;
};

/** Lugar que fica pingando depois de molhado (bancada, varal). */
struct FAguaPingador
{
	FVector Centro = FVector::ZeroVector;
	FVector2D Meia = FVector2D::ZeroVector;
	float Alto = 0.f;
	float Chao = 0.f;
	float T0 = 0.f;
	float Duracao = 0.f;
	bool bAtivo = false;
};

/** Mancha molhada deixada pelo regador (ou poca fixa): seca sozinha. */
struct FAguaMancha
{
	FTransform Base = FTransform::Identity;
	FVector Centro = FVector::ZeroVector;
	float T0 = 0.f;
	float Ultimo = -1.f;
	bool bAtiva = false;
	bool bPermanente = false;
};

/**
 * Etapa 3: agua em todo o jogo (visual, movimento e som). Gotas e nevoa dos microaspersores durante os pulsos,
 * chao e bancadas molhados que secam aos poucos, pingos, chuveiro do regador, visor de nivel das caixas d'agua,
 * bomba e adutora, chafariz no patio e torneira com mangueira na frente da estufa.
 * O AMundoFlor chama Montar() depois de montar a irrigacao (M->Bicos, M->Reservatorios, M->PosBomba) e Regar()
 * quando o jogador rega um modulo. O pulso da irrigacao e lido de M->Irrigando() a cada quadro.
 */
UCLASS()
class FLORICULTURAUNREAL_API AAguaFlor : public AActor
{
	GENERATED_BODY()

public:
	AAguaFlor();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);
	/** Rega manual de uma bancada/vitrine/varal: centro e meia-medida do modulo, em cm. */
	void Regar(const FVector& Centro, const FVector& Meia);
	/** Estufa construida durante o jogo: le os bicos novos em M->Bicos (manchas, apoio, escolha perto do jogador). */
	void RecarregarBicos();
	/** Nivel das caixas d'agua da central (0 a 1 da altura; desce nos pulsos e a boia enche). Para paineis. */
	float NivelReservatorio() const { return Nivel; }

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;

	// ---------- materiais (instancias dinamicas dos materiais de etapa_agua.py, ou do M_Filme) ----------
	UPROPERTY()
	UMaterialInstanceDynamic* MatGota = nullptr;
	UPROPERTY()
	UMaterialInstanceDynamic* MatNevoa = nullptr;
	UPROPERTY()
	UMaterialInstanceDynamic* MatMolhadoEstufa = nullptr;
	UPROPERTY()
	UMaterialInstanceDynamic* MatMolhadoRega = nullptr;
	UPROPERTY()
	UMaterialInstanceDynamic* MatNivel = nullptr;
	UPROPERTY()
	UMaterialInstanceDynamic* MatFonte = nullptr;
	UPROPERTY()
	UMaterialInstanceDynamic* MatTaca = nullptr;
	UPROPERTY()
	UMaterialInstanceDynamic* MatVeu = nullptr;

	// ---------- particulas ----------
	UPROPERTY()
	FAguaPool PoolBicos;
	UPROPERTY()
	FAguaPool PoolNevoa;
	UPROPERTY()
	FAguaPool PoolRega;
	UPROPERTY()
	FAguaPool PoolFonte;
	UPROPERTY()
	FAguaPool PoolPingos;

	// ---------- chao molhado e visor das caixas ----------
	UPROPERTY()
	UInstancedStaticMeshComponent* MolhadoEstufa = nullptr;
	UPROPERTY()
	UInstancedStaticMeshComponent* MolhadoRega = nullptr;
	UPROPERTY()
	UInstancedStaticMeshComponent* NivelAgua = nullptr;
	UPROPERTY()
	UInstancedStaticMeshComponent* NivelAr = nullptr;
	UPROPERTY()
	UInstancedStaticMeshComponent* NivelLinha = nullptr;
	UPROPERTY()
	UInstancedStaticMeshComponent* NivelBoia = nullptr;

	// ---------- sons ----------
	UPROPERTY()
	UAudioComponent* SomAspersorPerto = nullptr;
	UPROPERTY()
	UAudioComponent* SomAspersorGeral = nullptr;
	UPROPERTY()
	UAudioComponent* SomBomba = nullptr;
	UPROPERTY()
	UAudioComponent* SomAdutora = nullptr;
	UPROPERTY()
	UAudioComponent* SomEnchendo = nullptr;
	UPROPERTY()
	UAudioComponent* SomFonte = nullptr;
	UPROPERTY()
	TArray<UAudioComponent*> SonsRega;
	UPROPERTY()
	TArray<UAudioComponent*> SonsGota;

	// ---------- estado ----------
	TArray<FAguaRega> Regas;
	TArray<FAguaPingador> Pingadores;
	TArray<FAguaMancha> Manchas;
	TArray<TPair<float, int32>> Candidatos;   // bicos perto do jogador (distancia ao quadrado, indice)
	float MedirTopo(const FVector& Bico) const;
	TArray<float> TopoBico;                   // altura (cm) do que esta embaixo de cada bico: bancada ou chao
	TArray<int32> BicosGotas;                 // bicos que soltam gotas agora (os mais perto)
	TArray<int32> BicosNevoa;                 // bicos que soltam nevoa agora
	TArray<FVector> Adutora;                  // trechos de cano com agua (pares inicio/fim, cm), para o som de agua correndo
	FBox CaixaBicos = FBox(ForceInit);
	FVector FonteCentro = FVector::ZeroVector;
	FVector FonteBico = FVector::ZeroVector;
	FVector TorneiraBico = FVector::ZeroVector;
	FVector Jogador = FVector::ZeroVector;
	FVector PosCamera = FVector::ZeroVector;
	bool bTemJogador = false;
	float TempoAtual = 0.f;

	bool bPulso = false;
	float ForcaPulso = 0.f;        // pressao nos bicos (0 a 1), sobe e desce suave
	float GiroBicos = 0.f;
	float ProxBicos = 0.f;
	float Umidade = 0.f;           // estufa molhada (1) ate seca (0)
	bool bMolhadoVisivel = false;
	bool bManchasVisiveis = false;
	bool bMolhadoProprio = false;  // M_AguaMolhado existe (senao plano B com M_Filme)
	bool bNevoaPropria = false;
	float ProxManchas = 0.f;
	float ProxSomGota = 0.f;
	int32 CursorSomGota = 0;
	int32 CursorSomRega = 0;
	float Nivel = 0.8f;            // nivel das caixas d'agua (0 a 1)
	float NivelDesenhado = -1.f;
	float OndasNivel = -1.f;
	bool bEnchendo = false;
	float ProxPingoTorneira = 0.f;
	float ProxBrilho = 0.f;

	// ---------- montagem ----------
	UInstancedStaticMeshComponent* NovaIsm(UStaticMesh* Malha, UMaterialInterface* Mat, int32 Dados);
	UMaterialInstanceDynamic* NovoMaterial(const TCHAR* Nome, const TCHAR* CorHex, float Opacidade, bool* bProprio);
	void PrepararPool(FAguaPool& Pool, UStaticMesh* Malha, UMaterialInterface* Mat, int32 Quantas, const FVector& Casa, bool bFlocos);
	void MontarMolhado();
	void MontarReservatorios();
	void MontarFonte();
	void MontarTorneira();
	void MontarSons();

	// ---------- por quadro ----------
	void EscolherBicos();
	void TickAspersores(float Dt);
	void TickRegas(float Dt);
	void TickPingos(float Dt);
	void TickFonte(float Dt);
	void TickMolhado(float Dt);
	void TickReservatorios(float Dt);
	void TickSons();
	void TickBrilho(float Dt);
	void AtualizarPool(FAguaPool& Pool, float Dt);
	void DesenharNivel();
	void NovaMancha(const FVector& Onde, const FVector2D& MeiaMancha, bool bFixa);
	void NovoPingador(const FVector& Onde, const FVector2D& MeiaPingo, float Alto, float Chao);
	void TocarGota(const FVector& Onde);
};
