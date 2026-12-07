#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CorpoPessoa.generated.h"

struct FReferenceSkeleton;

/**
 * Ossos que a animacao procedural mexe nas pessoas realistas (rig "game_engine" do MPFB/MakeHuman, com os mesmos
 * nomes do manequim da Unreal: pelvis, spine_01..03, neck_01, head, clavicle_l, upperarm_l, lowerarm_l, hand_l,
 * thigh_l, calf_l, foot_l...). Indice 0 = lado esquerdo da pessoa (-Y do ator), como no corpo procedural.
 */
enum class EOssoPessoa : uint8
{
	Pelve, Coluna1, Coluna2, Coluna3, Pescoco, Cabeca,
	ClaviculaE, ClaviculaD, BracoE, BracoD, AntebracoE, AntebracoD, MaoE, MaoD,
	CoxaE, CoxaD, CanelaE, CanelaD, PeE, PeD,
	Num
};

/**
 * Pose de um quadro. Cada rotacao esta no referencial do ator (X frente, Y direita, Z cima) e e relativa a pose
 * neutra (bracos caidos ao lado do corpo, pernas retas): exatamente a convencao dos pivos do corpo procedural
 * (Ombro, Cotovelo, Coxa...), entao o Cliente.cpp calcula os mesmos angulos para os dois corpos.
 */
struct FPosePessoa
{
	FRotator Osso[static_cast<int32>(EOssoPessoa::Num)];
	/** Deslocamento da pelve (cm, referencial do ator): sobe-desce da marcha, balanco lateral, pulinho. */
	FVector PelveDesl = FVector::ZeroVector;
	/** Dedos: 0 abertos .. 1 fechados (segurando), por mao. */
	float Dedos[2] = { 0.2f, 0.2f };

	FPosePessoa()
	{
		for (FRotator& R : Osso) R = FRotator::ZeroRotator;
	}
};

/** Dados fixos do esqueleto de uma malha (calculados uma vez a partir da pose de referencia). */
struct FRigPessoa
{
	struct FItem
	{
		int32 Indice = INDEX_NONE;              // indice do osso na malha (FMeshPoseBoneIndex)
		FQuat PaiNeutro = FQuat::Identity;      // rotacao do pai na pose neutra, no referencial do ator
		FQuat LocalNeutro = FQuat::Identity;    // rotacao local do osso na pose neutra
		FTransform PaiComp = FTransform::Identity;   // transformacao do pai (pose neutra, espaco do componente)
		FVector RefTranslacao = FVector::ZeroVector;
	};
	FItem Itens[static_cast<int32>(EOssoPessoa::Num)];
	/** Falanges dos quatro dedos (01..03) de cada mao e quanto cada uma dobra. */
	TArray<FItem> Dedos[2];
	TArray<float> PesoDedo[2];
	FVector EixoDedos[2] = { FVector::RightVector, FVector::RightVector };
	/** Rotacao neutra de cada osso controlado no referencial do ator e posicao (cm), para prender objetos. */
	FQuat NeutroAtor[static_cast<int32>(EOssoPessoa::Num)];
	FVector PosNeutra[static_cast<int32>(EOssoPessoa::Num)];
	FQuat CompParaAtor = FQuat::Identity;
	float Escala = 1.f;
	bool bPronto = false;
	int32 Versao = 0;   // muda a cada Preparar (o proxy so copia o rig quando muda)
	// Medidas da pose neutra (cm, referencial do ator, chao em Z = 0).
	float LCoxa = 41.f;
	float LCanela = 42.f;
	float AltTornozelo = 7.f;
	float AltQuadril = 90.f;
	float LarguraOmbro = 19.f;

	/** Monta a partir do esqueleto da malha. CompParaAtor/Escala: rotacao e escala do componente no ator. */
	bool Preparar(const FReferenceSkeleton& Ref, const FQuat& InCompParaAtor, float InEscala);
	/** Nome do osso de um EOssoPessoa (indice). */
	static FName NomeOsso(int32 K);
	/** Frente do personagem no espaco do componente (dos tornozelos para as pontas dos pes). */
	static FVector FrenteNoComponente(const FReferenceSkeleton& Ref);
};

/** Proxy da UAnimPessoa (copia pose e rig no PreUpdate e escreve os ossos no Evaluate). */
USTRUCT()
struct FAnimPessoaProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FAnimPessoaProxy() {}
	explicit FAnimPessoaProxy(UAnimInstance* Instancia) : FAnimInstanceProxy(Instancia) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	FPosePessoa PoseCopia;
	FRigPessoa RigCopia;
};

/**
 * AnimInstance so em C++ (sem Blueprint): o Cliente escreve a FPosePessoa no game thread; o proxy copia em PreUpdate
 * e aplica nos ossos em Evaluate (pode rodar em outra thread). Funciona com as otimizacoes da engine
 * (URO por distancia e "so anima se estiver sendo desenhado").
 */
UCLASS(Transient, NotBlueprintable)
class FLORICULTURAUNREAL_API UAnimPessoa : public UAnimInstance
{
	GENERATED_BODY()

public:
	FPosePessoa Pose;
	FRigPessoa Rig;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
