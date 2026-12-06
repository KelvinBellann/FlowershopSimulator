#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlorSave.h"
#include "Deposito.generated.h"

class AMundoFlor;
class ALojaFlor;
class AJogadorFP;
class AHUD;
class UCanvas;
class UFont;
class UPartesMoveis;
class USceneComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UTextRenderComponent;
class UPointLightComponent;
class URectLightComponent;
class UAudioComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UFlorTela;
class UProceduralMeshComponent;
class FBuqueGeo;
struct FGesTela;

/** Caixote de entrega no recebimento (so visual: o estoque ja subiu quando a encomenda chegou). */
USTRUCT()
struct FCaixoteEntrega
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<USceneComponent> Pivo = nullptr;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Corpo = nullptr;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Tampa = nullptr;
	UPROPERTY()
	TObjectPtr<UTextRenderComponent> Rotulo = nullptr;

	int32 Item = INDEX_NONE;   // indice no CatalogoBuque (INDEX_NONE = livre)
};

/** Balde da camara fria ou lugar da estante seca que mostra o estoque de um item do CatalogoBuque. */
USTRUCT()
struct FMostraEstoque
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> Numero = nullptr;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Alvo = nullptr;   // peca mirada (balde ou etiqueta): dica com o estoque

	int32 Item = INDEX_NONE;
	FVector Base = FVector::ZeroVector;   // cm: fundo de dentro do balde ou canto da prateleira
	int32 Desenhado = -1;                 // estoque que esta desenhado agora
};

/**
 * Deposito atras da loja (agente LOJA): camara fria com os baldes do estoque de flores e folhagens, estoque seco
 * de papeis e fitas, quadro de encomendas (tela em Canvas) e recebimento com porta de enrolar e caixotes.
 * Criado e montado pelo ALojaFlor (Loja->Deposito()). Contrato em /home/claude/ue/API_DEPOSITO.md.
 */
UCLASS()
class FLORICULTURAUNREAL_API ADeposito : public AActor
{
	GENERATED_BODY()
	// Menu e tela do mural digital de gestao (GestaoTela.cpp, agente GESTAO).
	friend struct FGesTela;

public:
	ADeposito();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo, ALojaFlor* LojaDona);

	// ---------- mira e tecla E (pelo ALojaFlor) ----------
	FString DicaDe(const UPrimitiveComponent* Comp) const;
	bool Usar(const UPrimitiveComponent* Comp, AJogadorFP* Jogador);
	UPartesMoveis* Partes() const { return PartesDep; }

	// ---------- quadro de encomendas (tela) ----------
	bool QuadroAberto() const { return bQuadro; }
	void AbrirQuadro(int32 AbaInicial = -1);
	void FecharQuadro();
	void DesenharQuadro(AHUD* Hud, UCanvas* Canvas);
	/** Abre o mural de gestao direto numa aba (0 Encomendar, 1 Financeiro, 2 Desperdicios, 3 Estoque, 4 Precos). */
	void AbrirMural(int32 AbaDoMural);
	/** Assistente (Assistente.cpp): poe no carrinho do Encomendar estes pacotes (um por item do CatalogoBuque). */
	void PreencherCarrinho(const TArray<int32>& Pacotes) { Carrinho = Pacotes; }
	/** Porta da camara fria aberta agora (a gestao soma o compressor trabalhando a toa). */
	bool CamaraAberta() const;

	// ---------- save ----------
	void SalvarEm(UFlorSave* Save) const;
	void CarregarDe(const UFlorSave* Save);

	// ---------- entrega (para a doca no futuro) ----------
	/** true: encomendas vencidas esperam o caminhao da doca (EntregarEncomenda); false (padrao): chegam sozinhas. */
	void UsarCaminhaoDaDoca(bool bSim) { bPelaDoca = bSim; }
	/** Ids das encomendas cuja hora de chegada ja passou e que ainda nao foram entregues. */
	TArray<int32> EncomendasParaEntregar() const;
	/** Descarrega: estoque sobe (M->MudarEstoque), caixotes aparecem no recebimento, aviso. false se o Id nao existe. */
	bool EntregarEncomenda(int32 Id);
	FString ResumoEncomenda(int32 Id) const;
	const TArray<FEncomendaSalva>& Encomendas() const { return Pendentes; }
	/** Chao do lado de fora da porta de enrolar (onde o caminhao encosta), cm. */
	FVector PortaRecebimento() const;
	/** Centro da area dos caixotes que chegam, cm. */
	FVector AreaCaixotes() const;

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;
	UPROPERTY()
	ALojaFlor* LojaDono = nullptr;
	UPROPERTY()
	UPartesMoveis* PartesDep = nullptr;
	UPROPERTY()
	UStaticMeshComponent* PainelQuadro = nullptr;
	UPROPERTY()
	UTextRenderComponent* TextoQuadro = nullptr;
	UPROPERTY()
	UTextRenderComponent* TextoQuadro2 = nullptr;
	UPROPERTY()
	UTextRenderComponent* Termometro = nullptr;
	UPROPERTY()
	UTextRenderComponent* Higrometro = nullptr;          // UR no controlador de fora
	UPROPERTY()
	UTextRenderComponent* TermometroDentro = nullptr;    // termo-higrometro de parede, dentro da camara
	UPROPERTY()
	UTextRenderComponent* HigrometroDentro = nullptr;
	UPROPERTY()
	UStaticMeshComponent* Controlador = nullptr;         // visor do controlador (miravel: dica com temperatura e UR)
	UPROPERTY()
	USceneComponent* PonteiroHora = nullptr;             // relogio de parede do deposito (hora do jogo)
	UPROPERTY()
	USceneComponent* PonteiroMinuto = nullptr;
	UPROPERTY()
	UMaterialInstanceDynamic* MatNevoaPorta = nullptr;   // nevoa da porta aberta (Opacidade anda com a porta)
	UPROPERTY()
	TArray<UStaticMeshComponent*> NevoaPorta;
	UPROPERTY()
	UMaterialInterface* MatTela = nullptr;               // prateleira aramada (M_EstTela) ou inox liso
	UPROPERTY()
	UMaterialInterface* MatTira = nullptr;               // tira de PVC (M_EstFilme) ou filme simples
	UPROPERTY()
	UMaterialInterface* MatNevoa = nullptr;              // M_CamaraNevoa (nullptr: sem nevoa)
	UPROPERTY()
	TArray<USceneComponent*> Ventoinhas;
	UPROPERTY()
	TArray<USceneComponent*> Tiras;
	UPROPERTY()
	TArray<FCaixoteEntrega> Caixotes;
	UPROPERTY()
	TArray<FMostraEstoque> Mostras;
	UPROPERTY()
	TMap<FString, UInstancedStaticMeshComponent*> GruposEstoque;
	/** Baldes de florista da camara e do deposito (BaldesExpo): estante, carrinho e pilhas, numa malha so. */
	UPROPERTY()
	UProceduralMeshComponent* MalhaBaldes = nullptr;
	/** Agua dos baldes (M_AguaSuperficie translucida ou M_Filme). */
	UPROPERTY()
	UMaterialInterface* AguaBaldes = nullptr;
	/** Geometria dos baldes sendo montada (so durante Montar; aponta para uma variavel local). */
	FBuqueGeo* GeoBaldes = nullptr;
	UPROPERTY()
	UPointLightComponent* LuzFora = nullptr;
	UPROPERTY()
	UAudioComponent* SomEvaporador = nullptr;
	UPROPERTY()
	TArray<FEncomendaSalva> Pendentes;

	int32 ProximoId = 1;
	bool bPelaDoca = false;
	int32 PortaCamara = INDEX_NONE;     // indice em PartesDep
	int32 PortaEnrolar = INDEX_NONE;
	float TempCamara = 4.f;             // graus C mostrados no termometro
	float ProximaLeitura = 0.f;         // s de jogo: proxima atualizacao do termometro
	float ProximaChecagem = 0.f;        // s de jogo: proxima comparacao do estoque
	float AberturaTiras = 0.f;          // 0..1 cortina de PVC empurrada
	float LadoTiras = -1.f;             // -1 empurrada para dentro da camara, +1 para fora
	int32 EstadoNoite = -1;
	float UmidadeCamara = 90.f;         // % UR mostrada no higrometro
	float NevoaAtual = 0.f;             // 0..1 nevoa da porta (desenhada)
	float NevoaMeta = 0.f;

	// ---------- tela do quadro ----------
	bool bQuadro = false;
	int32 Aba = 0;                      // ECatBuque como int
	TArray<int32> Carrinho;             // pacotes por indice do CatalogoBuque
	FString Mensagem;
	float MensagemAte = 0.f;
	bool bMouseAntes = false;

	// ---------- mural digital de gestao (agente GESTAO, GestaoTela.cpp) ----------
	UPROPERTY()
	UFlorTela* TelaMural = nullptr;                      // render target da tela na parede (nullptr: plano B em texto 3D)
	UPROPERTY()
	UTextRenderComponent* TextoQuadro3 = nullptr;        // plano B: numero de alertas
	int32 AbaMural = 0;                 // 0 Encomendar, 1 Financeiro, 2 Desperdicios, 3 Estoque, 4 Precos (PrecosTela.cpp)
	bool bExpressaSel = false;          // entrega escolhida no pedido
	int32 PeriodoDesp = 1;              // desperdicio: 0 hoje, 1 sete dias, 2 total
	FString ChaveMural;                 // o que esta desenhado na tela (redesenha so quando muda)

	// ---------- montagem ----------
	void Predio();
	void CamaraFria();
	void EstoqueSeco();
	void Recebimento();
	void QuadroDeEncomendas();
	void Detalhes();
	void Iluminacao();
	void Acabamento();
	void Evaporador();
	void Estantes();
	void Instrumentos();
	void Nevoa();

	// ---------- estoque visivel ----------
	void AtualizarEstoque(bool bForcar);
	void DesenharMostra(const FMostraEstoque& Mo);
	UInstancedStaticMeshComponent* GrupoEstoque(int32 Forma, UMaterialInterface* Mat);
	void HastesNoBalde(const FVector& Base, int32 Item, int32 N);
	FString DicaMostra(int32 Indice) const;

	// ---------- encomendas ----------
	int32 MinutoDeChegada(bool bExpressa) const;
	FString TextoChegada(int32 Minuto) const;
	float ValorCarrinho(int32* OutPacotes = nullptr) const;
	/** Frete (normal) ou taxa da expressa para uma mercadoria desse valor (regras do quadro). */
	float FreteDe(bool bExpressa, float Mercadoria) const;
	void Confirmar(bool bExpressa);
	void AvisoTela(const FString& Texto);
	void OcuparCaixote(int32 Item);
	void AtualizarTextoQuadro();
	void AtualizarTiras(float Dt);
	void AtualizarTermometro(float Dt, float Agora);
	void AtualizarNevoaPorta(float Dt);
	void AtualizarRelogio();
	/** Instancia dinamica de um material das etapas (/Game/Floricultura/Materiais), ou nullptr se nao existe. */
	UMaterialInstanceDynamic* MidDaEtapa(const TCHAR* Nome);
	UStaticMeshComponent* PlanoNevoa(const FVector& PosCm, const FRotator& Giro, float CompCm, float LargCm, UMaterialInterface* Mat);

	// ---------- kit local (metros Unity, como o kit do AMundoFlor) ----------
	UMaterialInterface* Tinta(const TCHAR* CodigoCor, float Rug = 0.85f, float Metal = 0.f) const;
	void Inst(int32 Forma, UMaterialInterface* Mat, const FTransform& T, bool bColisao = false, bool bSombra = true) const;
	void Cubo(float CX, float CY, float CZ, float SX, float SY, float SZ, UMaterialInterface* Mat, bool bSombra = true) const;
	void Solido(float CX, float CY, float CZ, float SX, float SY, float SZ, UMaterialInterface* Mat) const;
	void Cilindro(float CX, float CY, float CZ, float Diam, float Alt, UMaterialInterface* Mat, bool bColisao = false, bool bSombra = true) const;
	void Haste(const FVector& A, const FVector& B, float RaioCm, UMaterialInterface* Mat, bool bSombra = false) const;
	UStaticMeshComponent* Peca(USceneComponent* Pai, int32 Forma, const FVector& PosCm, const FRotator& Giro, const FVector& Escala, UMaterialInterface* Mat);
	USceneComponent* Pivo(USceneComponent* Pai, const FVector& PosCm, const FRotator& Giro = FRotator::ZeroRotator);
	UTextRenderComponent* Escrever(const FString& Txt, const FVector& Pos, const FRotator& Giro, float Tamanho, const FColor& CorTexto, int32 Alinhamento = 1, USceneComponent* Pai = nullptr);
	UPointLightComponent* NovaLuz(const FVector& PosCm, float Candelas, float RaioCm, const FLinearColor& CorLuz, bool bSombra, float Kelvin = 0.f);
};
