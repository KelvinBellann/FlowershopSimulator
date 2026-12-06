#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Paisagem.generated.h"

class AMundoFlor;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UAudioComponent;
class USceneComponent;
class UStaticMesh;

/** Passaro animado: fica pousado (fio, telhado, copa) e de tempos em tempos sai voando com o seu bando. */
struct FPaisPassaro
{
	int32 Grupo = 0;                        // cor: indice em CorposPassaro / AsasPassaro
	int32 Bando = 0;                        // indice em Bandos
	int32 Corpo = INDEX_NONE;               // instancias no grupo do corpo (esfera)
	int32 Cabeca = INDEX_NONE;
	int32 AsaE = INDEX_NONE;                // instancias no grupo das asas (caixa fina)
	int32 AsaD = INDEX_NONE;
	int32 Cauda = INDEX_NONE;
	FVector Pouso = FVector::ZeroVector;    // cm
	float GiroPouso = 0.f;                  // yaw pousado (graus)
	FVector Lugar = FVector::ZeroVector;    // posicao dentro do bando em voo (cm, relativa ao rumo)
	float Fase = 0.f;
	float Atraso = 0.f;                     // s: decolagem e pouso escalonados dentro do bando
};

/** Bando: voa em laco largo em volta de Centro; Periodo e o ciclo inteiro, Voo e quanto dele passa no ar. */
struct FPaisBando
{
	FVector Centro = FVector::ZeroVector;   // cm
	float Raio = 3000.f;                    // cm
	float Vel = 0.3f;                       // rad/s no laco
	float Periodo = 80.f;                   // s
	float Voo = 30.f;                       // s
	float Fase = 0.f;
};

/** Carro de passagem (so visual): anda numa faixa de x -200 a 200 e some ate a proxima vez. */
struct FPaisCarro
{
	int32 Faixa = 0;      // 0: z 22 indo para +x (mao direita); 1: z 25 indo para -x
	float X = 0.f;        // metros (Unity)
	float Vel = 10.f;     // m/s
	float Espera = 0.f;   // s escondido antes de entrar de novo
	bool bAtivo = false;
};

/** Pato do laguinho: nada em elipse devagar (instancia i de cada grupo em PartesPato). */
struct FPaisPato
{
	FVector Centro = FVector::ZeroVector;   // cm
	float Raio = 300.f;                     // cm
	float Vel = 0.1f;                       // rad/s (negativo: sentido horario)
	float Fase = 0.f;
};

/**
 * Etapa 2: paisagem ao redor da floricultura. Um bairro do interior do RS: rua com calcadas dos dois lados,
 * casas coloridas (algumas em enxaimel), padaria, mercadinho, fruteira, pracinha em frente a loja, postes com
 * fiacao, arvores (araucarias, ipes, jerivas, bergamoteiras), coxilhas ao fundo e um laguinho com patos.
 * Vida: passaros que pousam nos fios e voam em bando, carros passando, luzes que acendem a noite e sons.
 */
UCLASS()
class FLORICULTURAUNREAL_API APaisagem : public AActor
{
	GENERATED_BODY()

public:
	APaisagem();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

private:
	UPROPERTY()
	AMundoFlor* M;

	/** Emissivo das luminarias, arandelas e farois: apagado de dia, aceso a noite. */
	UPROPERTY()
	UMaterialInstanceDynamic* MatLampada;

	/** Vidro das janelas e vitrines que acendem a noite (luz amarelada dentro de casa). */
	UPROPERTY()
	UMaterialInstanceDynamic* MatJanela;

	/** Poucas luzes de verdade (perto da loja e na praca), ligadas so a noite. */
	UPROPERTY()
	TArray<UPointLightComponent*> LuzesRua;

	UPROPERTY()
	TArray<UInstancedStaticMeshComponent*> CorposPassaro;

	UPROPERTY()
	TArray<UInstancedStaticMeshComponent*> AsasPassaro;

	/** 0 corpo, 1 cabeca, 2 bico. */
	UPROPERTY()
	TArray<UInstancedStaticMeshComponent*> PartesPato;

	UPROPERTY()
	TArray<USceneComponent*> CarrosRaiz;

	UPROPERTY()
	TArray<UAudioComponent*> CarrosSom;

	UPROPERTY()
	TArray<UAudioComponent*> SonsPassaros;

	UPROPERTY()
	UAudioComponent* SomVento;

	TArray<float> ForcaLuzes;               // candelas de cada luz de LuzesRua
	TArray<FPaisPassaro> Passaros;
	TArray<FPaisBando> Bandos;
	TArray<FPaisCarro> Carros;
	TArray<FPaisPato> Patos;
	TArray<FVector> PousosFioLoja;          // cabo baixo em frente a loja (cm)
	TArray<FVector> PousosFioPraca;         // cabo baixo do outro lado, em frente a praca (cm)
	TArray<FVector> PousosTelhado;          // cumeeiras das casas (cm)
	TArray<FVector> PousosCopa;             // topo das copas da mata (cm)
	FRandomStream Sorte;
	float NoiteAplicada = -1.f;
	bool bSonsDeDia = false;

	// ---------- montagem ----------
	void Terreno();
	void Postes();
	void Vizinhanca();
	void Mobiliario();
	void Arvores();
	void Natureza();
	void Morros();
	void Jardins();
	void LuzDeRua(const FVector& Pos, float Candelas, float Raio);

	// ---------- vida ----------
	void CriarPassaros();
	void NovoPassaro(int32 Cor, int32 Bando, const FVector& Pouso, float Giro, FRandomStream& R);
	void CriarCarros();
	USceneComponent* NovoCarro(const FString& Pintura);
	void CriarSons();
	UInstancedStaticMeshComponent* GrupoAnimado(UStaticMesh* Malha, UMaterialInterface* Mat);
	void AtualizarNoite(bool bForcar);
	void AnimarPassaros(float T);
	void AnimarPatos(float T);
	void AnimarCarros(float Dt);
	void AtualizarSons();
};
