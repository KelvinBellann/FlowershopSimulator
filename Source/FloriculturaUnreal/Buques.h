#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuqueGeo.h"   // FHasteBuque
#include "Buques.generated.h"

class AMundoFlor;
class AJogadorFP;
class ACliente;
class AHUD;
class UCanvas;
class UFont;
class UCameraComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UBoxComponent;
class UMaterialInterface;
class UStaticMesh;
class USoundBase;
struct FBuquesSalvos;

/** Situacao de um pedido de buque. */
enum class EEstadoPedido : uint8 { NaFila, Pronto, Retirado, Cancelado };

/** Pedido de buque (contrato em /home/claude/ue/API_BUQUE.md). */
struct FPedidoBuque
{
	int32 Id = INDEX_NONE;
	FString Cliente;
	int32 SementeCliente = 0;
	TWeakObjectPtr<ACliente> Quem;       // dono do pedido quando esta na loja
	FString Ocasiao;
	TArray<FString> Flores;              // Ids obrigatorios do CatalogoBuque (0..2)
	TArray<FString> Cores;               // vermelho, branco, rosa, amarelo, laranja, roxo
	int32 Hastes = 7;                    // flores aproximadas (sem folhagem)
	FString Embrulho;                    // Id preferido ou vazio
	FString Fita;
	float PrecoMin = 40.f;
	float PrecoMax = 90.f;
	int32 Tamanho = INDEX_NONE;          // (PRECOS) 0 P, 1 M, 2 G (APrecos::FaixaHastes); INDEX_NONE = pedido antigo
	float PrecoTabela = 0.f;             // (PRECOS) preco da tabela do jogador para o tamanho, no dia do pedido; 0 = antigo
	int32 Prazo = 0;                     // MinutoAbsoluto da retirada
	int32 Criado = 0;
	bool bEsperaNaLoja = false;
	bool bTelefone = false;              // encomenda por telefone (sem NPC)
	bool bNoQuadro = true;               // post-it colado
	EEstadoPedido Estado = EEstadoPedido::NaFila;
	// ---- depois do "Entregar" ----
	int32 ProntoEm = INDEX_NONE;
	float Nota = 0.f;                    // 0..100
	float Preco = 0.f;                   // ja ajustado pela nota, sem gorjeta
	float Gorjeta = 0.f;
	FString Mensagem;
	FString Comentario;
	int32 Reacao = 0;                    // -1 triste, 0 neutro, 1 feliz, 2 encantado
	bool bAutoRetirada = false;          // ninguem vem buscar: sai sozinho no prazo e o BUQUE cobra
	FLinearColor CorPapel = FLinearColor::White;
	TArray<FLinearColor> CoresFlores;
	TArray<FHasteBuque> Montado;
	int32 EmbrulhoUsado = INDEX_NONE;    // indice no CatalogoBuque()
	int32 FitaUsada = INDEX_NONE;
};

/** Um criterio da avaliacao (Valor 0..1, Peso em pontos de 100). */
struct FCriterioBuque
{
	FString Nome;
	float Valor = 0.f;
	float Peso = 0.f;
};

/** Avaliacao do cliente e pagamento. */
struct FResultadoBuque
{
	int32 Pedido = INDEX_NONE;
	FString Cliente;
	TWeakObjectPtr<ACliente> Quem;
	float Nota = 0.f;
	float Preco = 0.f;
	float Gorjeta = 0.f;
	float Reputacao = 0.f;
	FString Mensagem;
	FString Comentario;
	int32 Reacao = 0;
	bool bTelefone = false;
	TArray<FCriterioBuque> Criterios;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FBuqueProntoEvento, int32);
DECLARE_MULTICAST_DELEGATE_OneParam(FBuqueRetiradoEvento, const FResultadoBuque&);

/** Acao de um retangulo clicavel do HUD da montagem. */
enum class EBuqueAcao : uint8 { Nada, Aba, Item, Desfazer, Entregar, Sair, Proximo, Continuar, Espiral, Pedido };

struct FBuqueBotao
{
	FVector2D Min = FVector2D::ZeroVector;
	FVector2D Max = FVector2D::ZeroVector;
	EBuqueAcao Acao = EBuqueAcao::Nada;
	int32 Valor = 0;
};

/** Linha da lista "o que falta" do post-it na montagem. */
struct FBuqueFalta
{
	FString Texto;
	bool bOk = false;
};

/**
 * Etapa 9: pedidos de buque (fila com prioridade, post-its 3D no quadro de cortica, prateleira de prontos) e a
 * montagem 3D num estudio isolado (camera propria, painel lateral com abas, hastes procedurais em espiral, papel,
 * fita, avaliacao do cliente). O jogo chama Entrar() com E na mesa/quadro; enquanto EmMontagem() o FlorHUD chama
 * DesenharHUD(). Contrato com a Clientela (NPC) e a loja: /home/claude/ue/API_BUQUE.md.
 */
UCLASS()
class FLORICULTURAUNREAL_API ABuques : public AActor
{
	GENERATED_BODY()

public:
	ABuques();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);
	void Entrar(AJogadorFP* Quem);
	void Sair();
	bool EmMontagem() const { return bAtivo; }
	void DesenharHUD(AHUD* Hud, UCanvas* Canvas);
	/** Linha curta para o HUD normal ("Buques: 3 pedidos, proximo Ana 16:00"); vazio sem pedidos. */
	FString TextoResumo() const;

	// ---------- save (chamados pelo AMundoFlor::Salvar / Carregar) ----------
	void Salvar(FBuquesSalvos& S) const;
	void Carregar(const FBuquesSalvos& S);

	// ---------- pedidos (API_BUQUE.md) ----------
	int32 NovoPedido(ACliente* C, int32 MinutoRetirada, bool bEsperaNaLoja, bool bColarJa = true);
	int32 NovoPedidoDados(const FString& Nome, int32 Semente, float Orcamento, const FString& OcasiaoPedida, const FString& Cor,
		int32 MinutoRetirada, bool bEsperaNaLoja, ACliente* C = nullptr, bool bColarJa = true);
	void ColarPostIt(int32 Id);
	FString ResumoPedido(int32 Id) const;
	bool PedidoExiste(int32 Id) const;
	bool PedidoPronto(int32 Id) const;
	const FPedidoBuque* Pedido(int32 Id) const;
	const TArray<FPedidoBuque>& Pedidos() const { return Lista; }
	TArray<int32> FilaPrioridade() const;
	void ClienteNaLoja(int32 Id, ACliente* C);
	bool RetirarPedido(int32 Id, float& Preco, float& Nota, FLinearColor& CorPapel, TArray<FLinearColor>& CoresFlores);
	bool ResultadoDoPedido(int32 Id, FResultadoBuque& Saida) const;
	void CancelarPedido(int32 Id);
	FVector PontoQuadro() const;
	FVector PontoPrateleira() const;
	FVector PosPrateleira() const;
	/**
	 * Material deixado na mesa de montagem (Manuseaveis.h): papel (Embrulho) e fita (Fita), indices do CatalogoBuque ou
	 * INDEX_NONE, entram ja escolhidos se a montagem ainda nao tem papel/fita e ha estoque. Chamado ao Entrar.
	 */
	void PreSelecionar(int32 Embrulho, int32 Fita);

	/** O jogador entregou o buque do pedido (esta na prateleira de retirada). */
	FBuqueProntoEvento AoPronto;
	/** O cliente recebeu o buque (RetirarPedido ou retirada automatica). */
	FBuqueRetiradoEvento AoRetirar;

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;
	UPROPERTY()
	AJogadorFP* JogadorAtivo = nullptr;
	UPROPERTY()
	USceneComponent* Raiz = nullptr;
	UPROPERTY()
	USceneComponent* Estudio = nullptr;
	UPROPERTY()
	USceneComponent* Pivo = nullptr;
	UPROPERTY()
	UProceduralMeshComponent* MalhaBuque = nullptr;
	UPROPERTY()
	UProceduralMeshComponent* MalhaFantasma = nullptr;
	UPROPERTY()
	UStaticMeshComponent* Mira = nullptr;
	UPROPERTY()
	UCameraComponent* Camera = nullptr;
	UPROPERTY()
	TArray<UStaticMeshComponent*> PostItPapel;
	UPROPERTY()
	TArray<UStaticMeshComponent*> PostItPino;
	UPROPERTY()
	TArray<UTextRenderComponent*> PostItTexto;
	UPROPERTY()
	TArray<UProceduralMeshComponent*> ProntoMalha;
	UPROPERTY()
	TArray<UBoxComponent*> ProntoToque;
	UPROPERTY()
	TArray<UTextRenderComponent*> ProntoEtiqueta;
	/** Etiqueta de kraft e o barbante dela em cada balde (aparecem so com buque). */
	UPROPERTY()
	TArray<UStaticMeshComponent*> ProntoCartao;
	UPROPERTY()
	TArray<UStaticMeshComponent*> ProntoFio;
	UPROPERTY()
	USoundBase* SomTesoura = nullptr;
	UPROPERTY()
	USoundBase* SomPapel = nullptr;
	UPROPERTY()
	USoundBase* SomCaixa = nullptr;

	// ---------- pedidos ----------
	TArray<FPedidoBuque> Lista;
	int32 ProximoId = 1;
	TArray<int32> PostItPedido;          // pedido mostrado em cada post-it (INDEX_NONE = escondido)
	TArray<FString> PostItCache;         // texto atual de cada post-it (so troca se mudou)
	TArray<int32> ProntoPedido;          // pedido de cada lugar da prateleira
	float Relogio = 0.f;
	int32 UltimoMinutoQuadro = INDEX_NONE;

	// ---------- montagem ----------
	bool bAtivo = false;
	bool bResultado = false;
	bool bTeclasLigadas = false;
	int32 PedidoAtual = INDEX_NONE;
	TArray<FHasteBuque> Bancada;
	int32 EmbrulhoSel = INDEX_NONE;
	int32 FitaSel = INDEX_NONE;
	int32 Aba = 0;
	int32 ItemSel = INDEX_NONE;
	bool bMira = false;
	float MiraTheta = 0.f;
	float MiraPhi = 0.f;
	float FantasmaTheta = -1000.f;
	float FantasmaPhi = -1000.f;
	int32 FantasmaItem = INDEX_NONE;
	bool bArrastando = false;
	bool bGirando = false;
	FVector2D MouseAnterior = FVector2D::ZeroVector;
	float GiroTecla = 0.f;
	float Giro = 0.f;
	float CamPitch = -16.f;
	float CamDist = 120.f;
	float CamDistAlvo = 120.f;
	bool bConfirmarEntrega = false;
	FResultadoBuque Resultado;
	TArray<FHasteBuque> ResultadoHastes;
	int32 ResultadoPapel = INDEX_NONE;
	int32 ResultadoFita = INDEX_NONE;
	TArray<FBuqueFalta> Faltas;
	float ValorAtual = 0.f;
	float Equilibrio = 0.f;
	TArray<FBuqueBotao> Botoes;
	int32 BotaoSobre = INDEX_NONE;

	// ---------- construcao ----------
	UStaticMeshComponent* Peca(USceneComponent* Pai, int32 Forma, const FVector& Pos, const FRotator& Rot, const FVector& Escala, UMaterialInterface* Mat, bool bSombra = true);
	void ConstruirEstudio();
	void ConstruirQuadro();
	void ConstruirPrateleira();
	/** Malha procedural parada (quadro, prateleira, objetos do estudio) presa em Pai. */
	UProceduralMeshComponent* NovaMalhaDecor(const FBuqueGeo& G, USceneComponent* Pai, bool bSombra);
	void AtualizarQuadro(bool bForcar);
	void AtualizarPrateleira();
	void ReconstruirBuque();
	void AtualizarFantasma();
	void AtualizarCamera(float Dt);
	void LigarTeclas();

	// ---------- entrada ----------
	void CliqueIni();
	void CliqueFim();
	void DireitoIni();
	void DireitoFim();
	void RodaCima();
	void RodaBaixo();
	void TeclaDesfazer();
	void TeclaEntregar();
	void TeclaSair();
	void TeclaProximo();
	void TeclaEspiral();
	void TeclaAba1();
	void TeclaAba2();
	void TeclaAba3();
	void TeclaAba4();
	void GiroEsqIni();
	void GiroEsqFim();
	void GiroDirIni();
	void GiroDirFim();
	bool PosMouse(FVector2D& Pos) const;
	int32 BotaoEm(const FVector2D& Pos) const;
	bool PontoNoDomo(float& Theta, float& Phi) const;
	void ExecutarBotao(const FBuqueBotao& B);

	// ---------- acoes da montagem ----------
	void EscolherItem(int32 Item);
	bool ColocarHaste(int32 Item, float Theta, float Phi);
	void Desfazer();
	void PosicaoEspiral(int32 Item, float& Theta, float& Phi) const;
	void Entregar();
	void Continuar();
	void ProximoPedido();
	void AtualizarFaltas();

	// ---------- regras ----------
	FPedidoBuque* AcharPedido(int32 Id);
	int32 PedidoTelefone();
	void Manutencao();
	void FinalizarRetirada(int32 Id, bool bCobrar);
	void Avaliar(const FPedidoBuque& P, const TArray<FHasteBuque>& Hastes, int32 Papel, int32 Laco, int32 Agora, FResultadoBuque& R, float* EquilibrioSaida = nullptr) const;
	float ValorDosItens(const TArray<FHasteBuque>& Hastes, int32 Papel, int32 Laco) const;
	FString TextoPrazo(int32 Minuto) const;
	FString TextoPostIt(const FPedidoBuque& P, int32 Ordem) const;
	FString TextoDica(const FPedidoBuque& P) const;
	FString TextoProntoDica(const FPedidoBuque& P) const;
	int32 SementeHaste(int32 Item) const;
	FString NomeOcasiao(const FString& Ocasiao) const;
	void Tocar(USoundBase* Som, float Volume) const;

	// ---------- HUD (BuqueHUD.cpp) ----------
	void HudPainel(AHUD* Hud, UCanvas* Canvas, float S, UFont* Fonte, UFont* Pequena, UFont* Grande);
	void HudPostIt(AHUD* Hud, UCanvas* Canvas, float S, UFont* Fonte, UFont* Pequena, UFont* Grande);
	void HudResultado(AHUD* Hud, UCanvas* Canvas, float S, UFont* Fonte, UFont* Pequena, UFont* Grande);
	void HudBotao(AHUD* Hud, UCanvas* Canvas, float X, float Y, float W, float H, const FString& Texto, const FLinearColor& Fundo, UFont* Fonte, float Escala, EBuqueAcao Acao, int32 Valor);
};
