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
 * Pose de um quadro. Cada osso guarda um giro D no referencial do ator (X frente, Y direita, Z cima), relativo a pose
 * neutra (bracos caidos ao lado do corpo, pernas retas). Os giros se compoem pela hierarquia: giro acumulado do filho
 * = acumulado do pai * D do filho (ver FCinePessoa). Quaternions (nada de Euler no meio: sem gimbal, mistura suave).
 */
struct FPosePessoa
{
	FQuat Osso[static_cast<int32>(EOssoPessoa::Num)];
	/** Deslocamento da pelve (cm, referencial do ator) em relacao a pose neutra. */
	FVector PelveDesl = FVector::ZeroVector;
	/** Dedos: 0 abertos .. 1 fechados (segurando), por mao. */
	float Dedos[2] = { 0.35f, 0.35f };
	/** Polegar: 0 aberto .. 1 dobrado sobre a palma. */
	float Polegar[2] = { 0.25f, 0.25f };

	FPosePessoa()
	{
		for (FQuat& Q : Osso) Q = FQuat::Identity;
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
	/** Osso controlado mais proximo acima de cada um (INDEX_NONE na pelve). */
	int32 PaiCtrl[static_cast<int32>(EOssoPessoa::Num)];
	/** Falanges dos quatro dedos (01..03) de cada mao e quanto cada uma dobra. */
	TArray<FItem> Dedos[2];
	TArray<float> PesoDedo[2];
	FVector EixoDedos[2] = { FVector::RightVector, FVector::RightVector };
	/** Falanges do polegar (02, 03) e o eixo em que ele dobra para a palma. */
	TArray<FItem> Polegar[2];
	TArray<float> PesoPolegar[2];
	FVector EixoPolegar[2] = { FVector::ForwardVector, FVector::ForwardVector };
	/** Rotacao neutra de cada osso controlado no referencial do ator e posicao (cm), para prender objetos. */
	FQuat NeutroAtor[static_cast<int32>(EOssoPessoa::Num)];
	FVector PosNeutra[static_cast<int32>(EOssoPessoa::Num)];
	/**
	 * Bases neutras dos membros (inversas, ator): X = direcao do osso, Y = eixo de dobra (cotovelo/joelho) levado da
	 * pose de referencia; na mao, X = dedos e Y = normal da palma. O IK monta a base alvo e multiplica por esta.
	 */
	FQuat BaseNeutraInv[static_cast<int32>(EOssoPessoa::Num)];
	FVector DirNeutra[static_cast<int32>(EOssoPessoa::Num)];
	/** Mao neutra (ator): direcao dos dedos, normal da palma (para onde a palma "olha") e lado do indicador. */
	FVector DedosNeutro[2] = { FVector(0.f, 0.f, -1.f), FVector(0.f, 0.f, -1.f) };
	FVector PalmaNeutra[2] = { FVector(0.f, 1.f, 0.f), FVector(0.f, -1.f, 0.f) };
	/** Indicador = SinalIndicador * (Palma x Dedos): o sinal muda entre as maos (espelhadas). */
	float SinalIndicador[2] = { 1.f, -1.f };
	FQuat CompParaAtor = FQuat::Identity;
	float Escala = 1.f;
	bool bPronto = false;
	int32 Versao = 0;   // muda a cada Preparar (o proxy so copia o rig quando muda)
	// Medidas da pose neutra (cm, referencial do ator, chao em Z = 0).
	float LCoxa = 41.f;
	float LCanela = 42.f;
	float LBraco = 28.f;
	float LAntebraco = 25.f;
	float DistPalma = 7.f;        // pulso -> centro da palma
	float AltTornozelo = 7.f;
	float AltQuadril = 90.f;
	float LarguraOmbro = 19.f;
	float LarguraQuadril = 10.f;  // meia distancia entre as juntas do quadril
	float PeBola = 11.f;          // cm do tornozelo ate a bola do pe (no chao, para a frente)
	float PeCalcanhar = 5.f;      // cm do tornozelo ate o apoio do calcanhar (para tras)

	/** Monta a partir do esqueleto da malha. CompParaAtor/Escala: rotacao e escala do componente no ator. */
	bool Preparar(const FReferenceSkeleton& Ref, const FQuat& InCompParaAtor, float InEscala);
	/** Nome do osso de um EOssoPessoa (indice). */
	static FName NomeOsso(int32 K);
	/** Frente do personagem no espaco do componente (dos tornozelos para as pontas dos pes). */
	static FVector FrenteNoComponente(const FReferenceSkeleton& Ref);
	/** Base ortonormal (X = A, Y = B tirada a parte paralela a A) como rotacao. */
	static FQuat Base(const FVector& A, const FVector& B);
};

/** Mola criticamente amortecida, solucao exata (estavel com qualquer Dt). "Spring-It-On", D. Holden (theorangeduck.com). */
struct FMolaPessoa
{
	static void Escalar(float& X, float& V, float Alvo, float MeiaVida, float Dt);
	static void Vetor(FVector& X, FVector& V, const FVector& Alvo, float MeiaVida, float Dt);
	static void Rotacao(FQuat& X, FVector& V, const FQuat& Alvo, float MeiaVida, float Dt);
};

/** Alvo de uma mao (referencial do ator, cm). */
struct FAlvoMao
{
	FVector Palma = FVector::ZeroVector;      // centro da palma
	FQuat Mao = FQuat::Identity;              // base da mao: X = dedos (esticados), Y = normal da palma
	FVector Polo = FVector(-1.f, 0.f, 0.f);   // para onde o cotovelo aponta
	float Fecha = 0.35f;
	float Polegar = 0.25f;

	static FAlvoMao Misturar(const FAlvoMao& A, const FAlvoMao& B, float T);
};

/** O que o Cliente pede ao motor a cada quadro de animacao. */
struct FEntradaMotor
{
	FTransform Ator = FTransform::Identity;   // mundo (o chao e o Z do ator)
	FVector Vel = FVector::ZeroVector;        // cm/s real no chao (mundo)
	float VelNormal = 120.f;                  // cm/s do passeio dessa pessoa
	float Altura = 170.f;
	float Idade01 = 0.f;                      // 0 jovem .. 1 idoso
	float Energia = 1.f;                      // apressado > 1, calmo < 1 (balanco dos bracos)
	float Curvatura = 0.f;                    // graus de tronco curvado (idosos)
	float Agacha = 0.f;                       // 0..1
	float Salto = 0.f;                        // cm (pulinho de alegria)
	float TroncoP = 0.f, TroncoY = 0.f, TroncoR = 0.f;   // graus a mais no tronco (gestos); P negativo = para a frente
	float OmbroSobe = 0.f;                    // cm (dar de ombros)
	float OlharYaw = 0.f, OlharPitch = 0.f;   // para onde a cabeca vai (parte que o tronco acompanha)
	float BalancoBraco[2] = { 1.f, 1.f };     // 0..1: quanto cada braco livre balanca andando
	bool bGirando = false;                    // virando parado: passinhos
	bool bFeminino = false;
};

/** Um pe do motor de passos (posicoes no mundo: o pe de apoio fica preso no chao, nada desliza). */
struct FPeMotor
{
	FVector Pos = FVector::ZeroVector;   // ponto do chao sob o tornozelo (pe chato)
	float Yaw = 0.f;                     // graus, mundo
	bool bAr = false;
	bool bMarcha = false;                // passo da marcha (curva de pe da marcha) ou passinho parado
	FVector De = FVector::ZeroVector, Para = FVector::ZeroVector;
	float YawDe = 0.f, YawPara = 0.f;
	float S = 0.f;                       // 0..1 do passo no ar
	float Dur = 0.35f;                   // s (passinho)
	float Alt = 3.f;                     // cm que o pe levanta
	float Pitch = 0.f, PitchV = 0.f;     // graus (+ ponta para cima)
};

/**
 * Motor de movimento de uma pessoa (so no game thread, mora na UAnimPessoa). Pes presos ao chao no mundo
 * (foot locking) com passos de marcha ligados a distancia andada (walk ratio) e passinhos quando parado/virando;
 * pelve pela perna de apoio (IK macio, sem estalo de joelho); tronco em contrafase; bracos por IK de dois ossos
 * para alvos de palma (balanco livre, pegadas, gestos); cabeca com estabilizacao do olhar. Tudo suavizado por molas
 * criticamente amortecidas e quaternions. Ordem por quadro: Corpo -> Braco (cada lado) -> Cabeca.
 */
struct FMotorPessoa
{
	// ---------- estado ----------
	bool bIniciado = false;
	FPeMotor Pe[2];
	float Fase = 0.f;                     // 0..1 da passada (pe esquerdo toca o chao em 0)
	bool bAndando = false;
	float Vel = 0.f, VelV = 0.f;          // cm/s suavizada
	float Acel = 0.f;                     // cm/s2 suavizada (inclina o tronco)
	float GiroVel = 0.f, GiroVelV = 0.f;  // graus/s
	float YawAnterior = 0.f;
	FVector OrigemAnterior = FVector::ZeroVector;
	float Peso = 0.f, PesoV = 0.f;        // troca de apoio parado (-1 esquerda .. 1 direita)
	float PesoAlvo = 1.f;
	float ProxTroca = 3.f;
	FVector RestoPe[2] = { FVector::ZeroVector, FVector::ZeroVector };   // x frente, y abre, z bico para fora (graus)
	float PelveZ = 0.f, PelveZV = 0.f;
	float BracoAng[2] = { 0.f, 0.f }, BracoAngV[2] = { 0.f, 0.f };
	FAlvoMao Suave[2];
	FVector SuavePosV[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector SuaveRotV[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector SuavePoloV[2] = { FVector::ZeroVector, FVector::ZeroVector };
	bool bSuave[2] = { false, false };
	float Tempo = 0.f;
	float UltimoPasso = 0.f;
	float Intensidade = 0.f;              // 0 parado .. 1 andando no ritmo normal
	float Duty = 0.6f;                    // fracao da passada com o pe no chao
	float RuidoFase[3] = { 0.f, 1.3f, 2.7f };

	// ---------- saida (referencial do ator) ----------
	FVector Pos[static_cast<int32>(EOssoPessoa::Num)];
	FQuat Acc[static_cast<int32>(EOssoPessoa::Num)];
	FVector Palma[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FQuat MaoAcc[2] = { FQuat::Identity, FQuat::Identity };
	bool bPalmaPronta = false;

	FMotorPessoa();
	/** Pernas, pelve, tronco e clavicula (antes dos bracos). Dt pode ser grande (LOD): tudo e estavel. */
	void Corpo(const FRigPessoa& Rig, FPosePessoa& P, const FEntradaMotor& E, float Dt);
	/** Alvo do braco solto: pendurado relaxado (mao fora do quadril) ou balancando em contrafase com as pernas. */
	FAlvoMao BracoLivre(const FRigPessoa& Rig, int32 Lado, const FEntradaMotor& E, float Dt);
	/** Suaviza o alvo final de uma mao (troca de gesto/pegada sem salto). */
	FAlvoMao Suavizar(int32 Lado, const FAlvoMao& Alvo, float MeiaVida, float Dt);
	/** IK do braco ate o alvo (clavicula acompanha um pouco); guarda a palma para prender objetos. */
	void Braco(const FRigPessoa& Rig, FPosePessoa& P, int32 Lado, const FAlvoMao& Alvo);
	/** Pescoco e cabeca para a direcao pedida (graus, relativo ao ator), descontando o que o tronco ja girou. */
	void Cabeca(const FRigPessoa& Rig, FPosePessoa& P, float Yaw, float Pitch, float Roll);

	/** Pegada de bastao (cabo, hastes, alca): o eixo passa pelo meio da mao fechada; Indicador = lado do indicador. */
	FAlvoMao PegaBastao(const FRigPessoa& Rig, int32 Lado, const FVector& Centro, const FVector& Indicador, float Raio) const;
	/** Pegada de superficie: palma em Palma, dedos para Dedos, palma virada para Normal. */
	static FAlvoMao PegaSuperficie(const FVector& Palma, const FVector& Dedos, const FVector& Normal, const FVector& Polo, float Fecha, float Polegar);
	/** Normal da palma / direcao dos dedos atuais (ator). */
	FVector NormalPalma(const FRigPessoa& Rig, int32 Lado) const { return MaoAcc[Lado].RotateVector(Rig.PalmaNeutra[Lado]); }
	FVector DirDedos(const FRigPessoa& Rig, int32 Lado) const { return MaoAcc[Lado].RotateVector(Rig.DedosNeutro[Lado]); }

private:
	/** Posicao e giro acumulado do osso K a partir do pai (cinematica direta). */
	void Cinematica(const FRigPessoa& Rig, const FPosePessoa& P, int32 K);
	FVector Tornozelo(const FRigPessoa& Rig, const FPeMotor& F, const FVector& Chao, float Elev) const;
	void Perna(const FRigPessoa& Rig, FPosePessoa& P, int32 Lado, const FVector& AlvoTornozelo, const FQuat& GiroPe, const FVector& Polo);
	void Levantar(FPeMotor& F, bool bMarcha) const;
	void Pousar(FPeMotor& F);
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
 * AnimInstance so em C++ (sem Blueprint): o Cliente roda o Motor e escreve a FPosePessoa no game thread; o proxy copia
 * em PreUpdate e aplica nos ossos em Evaluate (pode rodar em outra thread). Funciona com as otimizacoes da engine
 * (URO por distancia e "so anima se estiver sendo desenhado").
 */
UCLASS(Transient, NotBlueprintable)
class FLORICULTURAUNREAL_API UAnimPessoa : public UAnimInstance
{
	GENERATED_BODY()

public:
	FPosePessoa Pose;
	FRigPessoa Rig;
	FMotorPessoa Motor;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
