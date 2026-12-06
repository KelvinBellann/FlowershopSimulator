#pragma once

// Assistente do jogador (agente FACILITACAO): cartao "Proximo passo" no HUD com UMA acao recomendada por vez,
// seta 3D flutuante e contorno no lugar certo do mundo, tutorial do primeiro dia (pulavel e reativavel), metas do dia
// com estrelas e moedas, atalhos de um clique (repor vitrines, regar tudo, pedir o recomendado, limpar mortas,
// plantar mudas) e o modo facil (avisa antes de gastar a reserva, camara fria vazia, lembrete de rega).
// Desenho 100% FlorUI. Contrato: /home/claude/ue/API_ASSISTENTE.md.

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "Templates/Function.h"
#include "FlorUI.h"
#include "Assistente.generated.h"

class AMundoFlor;
class AHUD;
class UCanvas;
class USceneComponent;
class UStaticMeshComponent;
class UMaterialInterface;

/** Preferencias e progresso do assistente (slot proprio "floricultura_assistente": nao mexe no save do jogo). */
UCLASS()
class FLORICULTURAUNREAL_API UAssistenteSalvo : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 Versao = 1;
	UPROPERTY()
	bool bTutorialFeito = false;
	UPROPERTY()
	bool bModoFacil = true;
	UPROPERTY()
	bool bOculto = false;
	UPROPERTY()
	int32 Estrelas = 0;
	/** Dia de jogo das metas guardadas e quais ja foram cumpridas (bit 0..2). */
	UPROPERTY()
	int32 DiaMetas = 0;
	UPROPERTY()
	int32 MetasFeitas = 0;
};

/** Cor/urgencia do passo: vermelho agir, amarelo atencao, verde tudo bem (semaforo). */
enum class EAssNivel : uint8 { Agir, Atencao, Ok };

/** Atalho de um clique (tecla G) oferecido junto com o passo. AbrirEncomendas: mural do deposito no Encomendar. */
enum class EAssAtalho : uint8 { Nenhum, ReporVitrines, RegarTudo, PedirRecomendado, JogarMortos, PlantarMudas, AbrirEncomendas };

/** Um passo recomendado (o melhor vira o cartao; a lista inteira serve para saber se o anterior foi resolvido). */
struct FAssPasso
{
	FString Chave;                         // identidade do passo ("caixa", "sede", "atraso:12"...)
	FString Texto;                         // 1 frase curta, sem jargao
	EFlorIcone Icone = EFlorIcone::Info;
	EAssNivel Nivel = EAssNivel::Ok;
	EAssAtalho Atalho = EAssAtalho::Nenhum;
	FString Verbo;                         // texto do atalho ("Repor 6 (R$ 10)") ou, no tutorial, da tecla do passo
	FString Tecla;                         // tutorial: tecla da acao do passo ("R", "X", "E", "WASD"...)
	bool bAlvo = false;                    // tem lugar no mundo (seta 3D + seta na borda da tela)
	FVector Alvo = FVector::ZeroVector;    // cm: base do lugar (contorno no chao/tampo)
	FVector2D Disco = FVector2D::ZeroVector; // cm: tamanho do contorno (0 = sem contorno)
	float Altura = 110.f;                  // cm: altura da seta acima do Alvo
	TWeakObjectPtr<AActor> Ator;           // segue uma pessoa (cliente) se valido
};

/** Meta do dia (gamificacao leve). */
struct FAssMeta
{
	int32 Tipo = 0;        // 0 vender vasos, 1 buques prontos, 2 faturar
	int32 Alvo = 1;        // quantidade (vasos, buques) ou reais
	int32 Feito = 0;       // progresso atual
	bool bCumprida = false;
};

/**
 * Assistente do jogador (criado no AMundoFlor::IniciarJogo, em M->Assistente). Avalia o estado do jogo 1 vez por
 * segundo (nao por quadro), escolhe a acao mais importante e desenha o cartao no HUD (FlorHUD chama DesenharHUD).
 * Teclas (lidas direto do PlayerController, sem mapeamento no DefaultInput.ini): G faz o atalho do passo,
 * I abre a ajuda, P pula/recomeca o tutorial, M liga/desliga o modo facil, O esconde/mostra o cartao (com a ajuda aberta).
 */
UCLASS()
class FLORICULTURAUNREAL_API AAssistente : public AActor
{
	GENERATED_BODY()

public:
	AAssistente();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

	/** Cartao, tutorial, ajuda e setas na borda da tela (FlorHUD::DrawHUD, depois dos cartoes do HUD). */
	void DesenharHUD(AHUD* Hud, UCanvas* Canvas);

	/**
	 * Modo facil (AMundoFlor::PodeCobrar chama antes de cobrar): se o gasto deixa o caixa abaixo da reserva para as
	 * contas de amanha, avisa e devolve false; repetir o mesmo gasto em ate 10 s confirma. Fora do modo facil: true.
	 */
	bool ConfirmarGasto(float Valor, const FString& Motivo);

	/**
	 * Pacotes recomendados por item do CatalogoBuque (Pacotes.Num() == CatalogoBuque().Num()): fila de buques, consumo
	 * dos ultimos dias e o que ja esta a caminho. No modo facil corta o que passaria da reserva. Devolve o total.
	 */
	int32 PacotesRecomendados(TArray<int32>& Pacotes) const;

	bool ModoFacil() const { return bModoFacil; }
	bool TutorialAtivo() const { return PassoTut >= 0; }

	// ---------- passo a passo (tutorial guiado; estado no save do jogo: M->TutorialEstado/TutorialPasso) ----------
	/** Jogo novo que ainda nao respondeu se quer o passo a passo (a apresentacao pergunta no fim). */
	bool PassoAPassoNaoPerguntado() const;
	/** Resposta da apresentacao: Sim arruma o 1o dia e comeca no passo 1; Nao deixa pausado (Ajuda I + P continua). */
	void ComecarPassoAPasso(bool bSim);
	/** Continua de onde parou (pausado) ou recomeca do passo 1 (terminado/nunca feito). */
	void ContinuarTutorial();

	// ---------- atalhos de um clique (G no cartao; outros modulos podem chamar) ----------
	/** Entregador (ou o ajudante) leva vasos prontos das estufas para as vitrines vazias. Devolve quantos vao. */
	int32 ReporVitrines();
	/** Pulso da irrigacao nas estufas ligadas + regador nos modulos com sede que sobrarem (vitrines, estufas desligadas). */
	int32 RegarTudoComSede();
	/** Abre o mural do deposito em Encomendar com o carrinho cheio do recomendado (o jogador confere e clica PEDIR). */
	bool PedirRecomendado();
	/** Joga fora as plantas mortas (bancadas e vitrines). */
	int32 JogarMortos();
	/** Compra e planta mudas em todos os furos vazios das estufas (cobra pelo PodeCobrar, com o aviso do modo facil). */
	int32 PlantarMudas();

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;
	UPROPERTY()
	USceneComponent* Raiz = nullptr;
	/** Seta 3D (cone de ponta para baixo) que flutua sobre o alvo. */
	UPROPERTY()
	UStaticMeshComponent* Seta = nullptr;
	/** Contorno translucido no lugar (disco achatado do tamanho do vaso, da bancada ou da pessoa). */
	UPROPERTY()
	UStaticMeshComponent* Disco = nullptr;
	UPROPERTY()
	TArray<UMaterialInterface*> MatSeta;    // por EAssNivel
	UPROPERTY()
	TArray<UMaterialInterface*> MatDisco;

	// ---------- preferencias e progresso (UAssistenteSalvo) ----------
	bool bModoFacil = true;
	bool bOculto = false;
	bool bTutorialFeito = false;
	int32 Estrelas = 0;

	// ---------- estado ----------
	float Relogio = 0.f;                    // s desde o Montar (animacoes e janelas de confirmacao)
	float ProximaAvaliacao = 0.f;
	FAssPasso Atual;                        // passo mostrado (ou o do tutorial)
	FString ChaveAnterior;
	float TrocouEm = -100.f;                // s: o cartao desliza quando o passo muda
	float FeitoAte = -100.f;                // s: selo "Feito!" quando o passo anterior foi resolvido
	bool bAjuda = false;                    // cartao de ajuda (I) aberto
	EAssNivel NivelMarca = EAssNivel::Ok;   // material atual da seta

	// ---------- tutorial (passo a passo; roteiro em /home/claude/ue/TUTORIAL_DESIGN.md) ----------
	int32 PassoTut = -1;                    // -1 desligado; 1..ASS_TUT_PASSOS passos; ASS_TUT_FIM tela "Pronto!"
	int32 TutFase = 0;                      // parte do passo (estufas: painel/lote; vitrine: pegar/por)
	float TutInicio = 0.f;                  // s: quando o passo (ou a fase) comecou
	float TutMarca = -1.f;                  // s: entrega vista no recebimento (passo da entrega)
	int32 TutRegas = 0;                     // M->RegasDoJogador no comeco do passo de regar
	int32 TutMortas = 0;                    // plantas mortas no comeco do passo de descartar
	float TutVendas = 0.f;                  // vendas do dia no comeco do passo do caixa
	int32 TutVaso = INDEX_NONE;             // vaso pegado na estufa (vai para a vitrine)
	int32 TutVersaoPreco = 0;               // APrecos::Versao() no comeco do passo do preco
	bool bTutPrecoAberto = false;           // a tela de precos abriu neste passo
	bool bTutBuque = false;                 // AoPronto neste passo
	int32 TutMaiorEncomenda = 0;            // maior Id de encomenda no comeco do passo de encomendar
	int32 TutEncomenda = INDEX_NONE;        // encomenda feita no tutorial (a 1a entrega chega na hora)
	bool bTutPremio = true;                 // premio do fim (so na primeira vez neste save)
	bool bRelogioLento = false;             // o assistente pos o relogio do jogo a meia velocidade (tutorial)

	// ---------- metas do dia ----------
	int32 DiaMetas = 0;
	FAssMeta Metas[3];
	int32 BuquesHoje = 0;                   // buques prontos hoje (AoPronto do ABuques)
	int32 DiaSalvoMetas = 0;                // metas cumpridas guardadas (dia e bits) para reabrir no mesmo dia
	int32 BitsSalvosMetas = 0;

	// ---------- consumo do estoque de buques (pedido recomendado) ----------
	TArray<int32> EstoqueVisto;             // por item do CatalogoBuque (ultima leitura)
	TArray<float> Consumo[3];               // hastes/folhas/rolos usados hoje [0], ontem [1], anteontem [2]
	int32 DiasConsumo = 0;                  // dias com consumo observado (ate 3)
	int32 DiaConsumo = 0;

	// ---------- entrega para as vitrines ----------
	int32 EntregaFim = INDEX_NONE;          // MinutoAbsoluto da chegada (INDEX_NONE: nenhuma)
	int32 EntregaQtd = 0;
	float EntregaCusto = 0.f;
	bool bEntregaAjudante = false;

	// ---------- modo facil ----------
	FString GastoPendente;                  // "valor|motivo" avisado; repetir dentro da janela confirma
	float GastoAvisadoEm = -100.f;
	bool bPagandoAtalho = false;            // cobranca do proprio assistente (ja mostrou o preco no cartao)
	int32 UltimoLembreteHora = -1;          // hora de jogo do ultimo lembrete (rega/irrigacao)
	int32 DiaCamaraAvisada = -1;


	// ---------- logica ----------
	bool TelaCheia() const;
	void LerTeclas();
	void Avaliar();
	/** Todos os passos possiveis agora, do mais importante para o menos (o ultimo e sempre "tudo em dia"). */
	void Candidatos(TArray<FAssPasso>& Saida, int32& SedeTotal) const;
	void AoBuquePronto(int32 PedidoId);
	void AvaliarTutorial();
	/** Proximo passo (pula os que nao tem o modulo). bConcluiu: estrela e "Feito!" (N pula sem estrela). */
	void AvancarTutorial(bool bConcluiu);
	void IniciarTutorial(int32 Passo);
	void PausarTutorial();
	void TerminarTutorial();
	void GravarTutorial();
	void ResetarBasesTutorial();
	bool PassoDisponivel(int32 Passo) const;
	/** Jogo novo, 1o dia, uma vez: vaso com sede e planta morta nas vitrines e um pedido de buque para amanha. */
	void PrepararPrimeiroDia();
	int32 ContarMortas() const;
	int32 MaiorEncomenda() const;
	/** Placa do lote a venda (sem estufa) mais perto do ponto (cm); false se todos ja foram comprados. */
	bool LoteMaisPerto(const FVector& De, FVector& Placa) const;
	bool AbrirEncomendas();
	bool PassoDoTutorial(FAssPasso& Saida) const;
	void AtualizarConsumo();
	void AtualizarMetas();
	void NovasMetas(int32 Dia);
	FString TextoMeta(const FAssMeta& Meta) const;
	void AtualizarEntrega();
	void LembretesModoFacil(int32 SedeTotal);
	void FazerAtalho();
	void Premiar(int32 NovasEstrelas, float Moedas, const FString& Motivo);
	float ReservaContas() const;
	int32 VitrinesLivres() const;
	int32 ProntosParados() const;
	void CustoEntrega(int32 Qtd, float& Custo, int32& Minutos) const;
	int32 MoverParaVitrines(int32 Max);
	void Salvar() const;
	void Carregar();

	// ---------- mundo ----------
	void AtualizarMarca();
	FVector PosMarca() const;
	FVector PosJogador() const;

	// ---------- desenho (cartao = FlorUI::DesenharPasso; destaque = FlorUI::DestacarNoMundo) ----------
	FFlorPasso PassoParaUI() const;
	void DesenharAjuda(UCanvas* Canvas, float X, float Y);
	void DesenharMetas(UCanvas* Canvas, float X, float Y, float W) const;
	/** Tutorial: pilula com N (pular passo) e P (parar) embaixo do cartao. */
	void DesenharTeclasTutorial(UCanvas* Canvas, float X, float Y, float W) const;
	/** Tela "Pronto! Agora a loja e sua" no meio da tela (fim do tutorial). */
	void DesenharFimTutorial(UCanvas* Canvas) const;
};
