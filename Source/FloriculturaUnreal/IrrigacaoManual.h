#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IrrigacaoManual.generated.h"

class AMundoFlor;
class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UTextRenderComponent;
class UAudioComponent;
class UPrimitiveComponent;
class UMaterialInterface;

/** Uma fileira (linha de bancada de uma estufa) com o registro de gotejo na cabeceira. */
struct FIrmFileira
{
	int32 Estufa = INDEX_NONE;          // indice em M->EstufasInfo
	FString Nome;                       // especie da linha ("Rosa")
	float X = 0.f;                      // m (Unity): eixo da linha
	float Topo = 0.8f;                  // m: tampo onde os vasos apoiam
	float ZFundo = 0.f, ZCabeca = 0.f;  // m: pontas das bancadas (ZCabeca do lado da porta, onde fica o registro)
	TArray<int32> Modulos;              // modulos da linha, da cabeceira para o fundo
	TArray<float> Laterais;             // m: x das mangueiras de gotejo
	FVector Registro = FVector::ZeroVector;   // cm: centro do registro (alvo do assistente)
	FVector Pivo = FVector::ZeroVector;       // cm: ponta da haste da alavanca
	int32 InstAlavanca = INDEX_NONE;    // instancia em Alavancas[Estufa]
	TArray<FVector> Saidas;             // cm: topo da estaca gotejadora de cada furo (onde o microtubo chega)
	TArray<FVector> Pontas;             // cm: ponta da estaca, dentro da terra do vaso
	TArray<int32> SaidaModulo;          // posicao do modulo em Modulos (a agua chega nele na ordem)

	// contagem (refeita a cada segundo)
	int32 Vasos = 0, Sede = 0, Precisam = 0;

	// rega em andamento
	float Espera = -1.f;                // s ate abrir (rega da estufa toda em cascata); < 0 sem espera
	float T = -1.f;                     // s desde que o registro abriu; < 0 parado
	int32 ProxModulo = 0;               // proximo modulo que a agua alcanca
	int32 Regados = 0;
	float Litros = 0.f;                 // L uteis (entraram nos vasos)
	float LitrosDesp = 0.f;             // L que escorreram (furo vazio, planta morta, vaso cheio)
	bool bDaEstufa = false;             // parte de um "REGAR TUDO"
	float Alavanca = 0.f;               // 0 fechada .. 1 aberta (o que esta desenhado)

	bool Ocupada() const { return T >= 0.f || Espera >= 0.f; }
};

/** Botoeira (quadro de comando) do lado de fora da porta de uma estufa. */
struct FIrmQuadro
{
	bool bMontado = false;
	TArray<int32> Fileiras;             // indices em Fileiras, da porta para as pontas
	FVector Centro = FVector::ZeroVector;     // cm: frente do quadro
	FVector BotaoBase = FVector::ZeroVector;  // cm: botao solto (ele afunda ao apertar)
	int32 Sede = 0, Precisam = 0, Vasos = 0;
	int32 UltimaRega = -1;              // minuto absoluto da ultima rega (gotejo ou pulso); -1 nao sabe
	bool bRodando = false;
	int32 Pendentes = 0;                // fileiras da rega geral que ainda nao terminaram
	int32 Regados = 0;
	bool bPeloJogador = true;
	float BotaoT = -1.f;                // s desde que apertou (animacao)
	float ChaveAng = 0.f;               // graus desenhados do seletor AUTO/DESL
	int32 Lampada = -1;                 // estado desenhado da lampada
	FString TxtSedeAtual, TxtHoraAtual;
	int32 AutoDesenhado = -1;
	int32 RegaDesenhada = -1;           // estado de rega do ultimo texto do visor
};

/** Gota que escorre pela grade da bancada ate o chao (efeito). */
struct FIrmGota
{
	FVector Pos = FVector::ZeroVector;  // cm
	float Vel = 0.f;                    // cm/s para baixo
	float Chao = 0.f;                   // cm: z onde some
	bool bViva = false;
};

/**
 * Irrigacao manual das estufas (agente IRRIGACAO MANUAL). Pedido do dono: "um sistema que regue toda a fileira, e um
 * fora da estufa (pode ser um botao, que regue toda estufa)".
 * - Em cada fileira, na cabeceira do corredor: subida de PVC azul, registro de esfera com alavanca vermelha e plaquinha
 *   "REGAR FILEIRA"; mangueiras pretas de gotejo deitadas na bancada entre as colunas de vasos e um microtubo com estaca
 *   gotejadora em cada vaso. E (ou R) no registro: a alavanca gira, a agua corre pelas mangueiras (brilho azul), pinga
 *   nos vasos e embaixo da bancada por ~4 s, e cada vaso da fileira recebe agua ate o ponto ideal (como o pulso: nunca
 *   passa do maximo; quem ja esta cheio nao recebe).
 * - Do lado de fora, a esquerda da porta de cada estufa: quadro de comando com botao verde grande "REGAR TUDO",
 *   lampada de estado, visor ("18 com sede", "Regada 14:30") e seletor AUTO/DESL da irrigacao automatica da estufa.
 *   E no quadro rega todas as fileiras em cascata; E no seletor liga/desliga a automatica (DefinirIrrigacaoEstufa).
 * Agua: Gestao->AoGotejar (mesma tarifa), M->LitrosHoje; conta como rega do jogador (M->RegasDoJogador, 1 por acao).
 * Estufas novas (lotes comprados ou do save) ganham registros e quadro sozinhas (Tick compara M->EstufasInfo.Num()).
 * Contrato: /home/claude/ue/API_IRRIGACAO_MANUAL.md.
 */
UCLASS()
class FLORICULTURAUNREAL_API AIrrigacaoManual : public AActor
{
	GENERATED_BODY()

public:
	AIrrigacaoManual();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

	/** Cartao da mira (FFlorCartao) para registro, quadro ou seletor; vazio se o alvo nao e daqui. */
	FString DicaInterativa(const UPrimitiveComponent* Alvo) const;
	/** E ou R no registro/quadro/seletor. true = tratou. */
	bool UsarInterativo(const UPrimitiveComponent* Alvo);

	/** Abre o registro da fileira (indice interno). false se nao ha o que regar ou ja esta regando. */
	bool RegarFileira(int32 Fileira, bool bPeloJogador = true);
	/** Rega a estufa toda (indice em M->EstufasInfo), fileira por fileira. false se nao ha o que regar ou ja esta regando. */
	bool RegarEstufa(int32 Estufa, bool bPeloJogador = true);
	bool EstufaRegando(int32 Estufa) const;
	/** Vasos com sede (agua abaixo do minimo) / que ainda cabem agua (receberiam no gotejo) na estufa. Contados a cada 1 s. */
	int32 SedeEstufa(int32 Estufa) const;
	int32 PrecisamEstufa(int32 Estufa) const;
	/** Frente do quadro de comando da estufa (cm); zero se nao tem. */
	FVector PosQuadro(int32 Estufa) const;
	/**
	 * Para o assistente: com MinSede ou mais vasos com sede numa estufa, aponta o registro da fileira com mais sede (com o
	 * jogador dentro dela) ou o quadro da porta (de fora). Texto curto para o cartao. false se nao vale.
	 */
	bool SugestaoSede(const FVector& Jogador, int32 MinSede, FVector& AlvoCm, FString& Texto) const;

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;

	TArray<FIrmFileira> Fileiras;
	TArray<FIrmQuadro> Quadros;         // um por estufa (mesmo indice de M->EstufasInfo)
	int32 EstufasMontadas = 0;
	TMap<const UPrimitiveComponent*, int32> Alvos;   // componente da mira -> codigo (IRM_ALVO_*)

	// ---------- componentes ----------
	UPROPERTY()
	TArray<UBoxComponent*> CaixasMira;
	UPROPERTY()
	TMap<FString, UInstancedStaticMeshComponent*> Grupos;   // pecas fixas (por estufa, malha e material)
	UPROPERTY()
	TArray<UInstancedStaticMeshComponent*> Alavancas;       // uma ISM por estufa (instancia = fileira)
	UPROPERTY()
	TArray<UStaticMeshComponent*> Botoes;                   // por estufa (nullptr sem quadro)
	UPROPERTY()
	TArray<UStaticMeshComponent*> Lampadas;
	UPROPERTY()
	TArray<UStaticMeshComponent*> Ponteiros;                // seletor AUTO/DESL
	UPROPERTY()
	TArray<UTextRenderComponent*> TxtSede;
	UPROPERTY()
	TArray<UTextRenderComponent*> TxtHora;
	UPROPERTY()
	TArray<UTextRenderComponent*> TxtAuto;
	UPROPERTY()
	TArray<UTextRenderComponent*> TxtDesl;

	// ---------- agua (efeitos so com rega acontecendo) ----------
	UPROPERTY()
	UInstancedStaticMeshComponent* FxCano = nullptr;       // agua correndo na mangueira (brilho azul piscando)
	UPROPERTY()
	UInstancedStaticMeshComponent* FxFio = nullptr;        // filete do gotejador ate a terra
	UPROPERTY()
	UInstancedStaticMeshComponent* FxGota = nullptr;       // gotas que escorrem pela grade ate o chao
	UPROPERTY()
	TArray<UAudioComponent*> SonsAgua;
	UPROPERTY()
	TArray<UMaterialInterface*> MatLampada;                 // 0 verde, 1 laranja, 2 azul, 3 apagada
	TArray<FTransform> BufCano, BufFio, BufGota;            // reaproveitados a cada quadro (sem alocar no Tick)
	TArray<FIrmGota> Gotas;
	int32 FioUsados = 0, CanoUsados = 0, GotaUsadas = 0;
	bool bFxVisivel = false;
	bool bPlantasSujas = false;         // vasos mudaram de agua neste quadro (marca os grupos das plantas uma vez)
	bool bSomTocando = false;
	float GotasAcum = 0.f;
	float Relogio = 0.f;                // s reais (piscar e filetes)
	float ProxContagem = 0.f;
	FRandomStream Sorteio;

	// ---------- montagem ----------
	void MontarEstufa(int32 Estufa);
	void MontarFileira(int32 Estufa, FIrmFileira& F, int32 IndiceFileira);
	void MontarQuadro(int32 Estufa);
	UInstancedStaticMeshComponent* GrupoDe(int32 Estufa, int32 Malha, UMaterialInterface* Mat, bool bSombra, float CorteCm = 0.f);
	void Peca(int32 Estufa, int32 Malha, UMaterialInterface* Mat, const FVector& CentroM, const FVector& TamanhoM, const FRotator& Giro = FRotator::ZeroRotator, bool bSombra = false, float CorteCm = 0.f);
	void Cano(int32 Estufa, const FVector& AM, const FVector& BM, float RaioM, UMaterialInterface* Mat, float CorteCm = 0.f);
	UBoxComponent* NovaMira(const FVector& CentroM, const FVector& MeiaM, int32 Codigo);
	UStaticMeshComponent* NovaPeca(int32 Malha, UMaterialInterface* Mat, const FTransform& T);
	UTextRenderComponent* NovoTexto(const FString& Texto, const FVector& PosM, float TamanhoCm, const FColor& Cor, float CorteCm);

	// ---------- jogo ----------
	void Contar();
	void ContarFileira(FIrmFileira& F) const;
	void Abrir(FIrmFileira& F);
	void Avancar(FIrmFileira& F, float Dt);
	void Concluir(FIrmFileira& F);
	void RegarModulo(FIrmFileira& F, int32 Modulo);
	int32 FileiraDoAlvo(const UPrimitiveComponent* Alvo, int32& Tipo) const;
	void TrocarAutomatica(int32 Estufa);

	// ---------- desenho ----------
	void DesenharAlavanca(FIrmFileira& F, float Valor);
	void AtualizarQuadros(float Dt, bool bTextos);
	void AtualizarAgua(float Dt, const FVector& Jogador);
	void TocarSons(const FVector& Jogador);
};
