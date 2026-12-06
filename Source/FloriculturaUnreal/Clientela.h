#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Clientela.generated.h"

class AMundoFlor;
class ACliente;
class UPrimitiveComponent;

/** O que o ajudante de atendimento esta fazendo. */
enum class ETarefaAjudante : uint8 { Caixa, Voltando, Atender, BuscarBuque, ColarPostIt, Regar, Arrumar, Varrer, Geladeira };

/**
 * Cerebro dos clientes e do ajudante de atendimento (agente NPC; contrato em /home/claude/ue/API_CLIENTES.md).
 * Cliente entra, passeia olhando vitrines, a geladeira e a estante de flores de corte, decide (vaso da vitrine,
 * maco de flores avulsas ou buque), pega, entra na fila do caixa e paga. Quem quer buque faz o pedido no balcao
 * (post-it pelo ABuques) e espera na loja ou volta na hora marcada para retirar e pagar.
 * O ajudante (tecla H) fica atras do balcao, cumprimenta, cobra, anota pedidos e cola o post-it, busca buques
 * prontos na prateleira e, sem fila, rega as vitrines com sede, arruma vitrines e a geladeira e varre o salao.
 * Sem Tick proprio: o AMundoFlor chama Atualizar(Dt) a cada quadro e AoMinuto() a cada minuto de jogo.
 */
UCLASS()
class FLORICULTURAUNREAL_API AClientela : public AActor
{
	GENERATED_BODY()

public:
	AClientela();
	void Montar(AMundoFlor* Mundo);
	void Atualizar(float Dt);
	void AoMinuto(int32 MinutoDoDia);
	void NovoCliente();
	void DefinirAjudante(bool bLigado);
	bool AjudanteAtivo() const;
	ACliente* CabecaDaFila() const;
	int32 TamanhoFila(const ACliente* Ignorar = nullptr) const;

	// ---------- mira e tecla E (chamados pelo AMundoFlor) ----------
	FString DicaCaixa() const;
	void CobrarNoCaixa();
	FString DicaPessoa(const UPrimitiveComponent* Comp) const;
	bool UsarPessoa(const UPrimitiveComponent* Comp);

	// ---------- buques (ABuques) ----------
	void AoBuquePronto(int32 PedidoId);
	ACliente* ClienteDoPedido(int32 PedidoId) const;

	/** Depois de pagar: agradece e vai embora com o que comprou. */
	void AposVenda(ACliente* C, bool bPeloAjudante, float Atraso = 1.2f, bool bAgradecer = true);
	/** Desiste (fila, falta de flor, atraso): devolve o que pegou, reclama e sai. */
	void Desistir(ACliente* C, const FString& Fala);
	/** Linha curta para o HUD ("Ajudante Bruna: varrendo o salao"); vazio sem ajudante. */
	FString TextoAjudante() const;

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;

	// ---------- ajudante ----------
	ETarefaAjudante Tarefa = ETarefaAjudante::Caixa;
	int32 Passo = 0;
	float TempoPasso = 0.f;
	float Ocioso = 0.f;
	TWeakObjectPtr<ACliente> Servindo;
	int32 PedidoAjudante = INDEX_NONE;
	int32 AlvoModulo = INDEX_NONE;
	FVector AlvoOlhar = FVector::ZeroVector;
	TArray<FVector> PontosVarrer;
	float UltimoCumprimento = -100.f;
	float Agora = 0.f;                 // segundos reais desde o inicio (cumprimentos, cooldowns)
	TSet<int32> Voltando;              // pedidos cujo dono ja foi chamado de volta

	// ---------- clientes ----------
	ACliente* Criar(int32 SementeCliente, const FVector& Inicio);
	void Entrar(ACliente* C, int32 Paradas);
	void PlanejarPasseio(ACliente* C, int32 Paradas);
	void DepoisDoPasseio(ACliente* C);
	bool IrParaItem(ACliente* C);
	void PegarItem(ACliente* C);
	bool EscolherMaco(ACliente* C);
	void IrParaFila(ACliente* C);
	void AndarFila();
	/** true se o cliente foi destruido. */
	bool AtualizarCliente(ACliente* C, float Dt);
	void Sair(ACliente* C, float Atraso);
	void EsperarBuque(ACliente* C);
	void ClienteAposPedido(ACliente* C);
	/** Desistiu com o item na mao: anda ate o lugar dele, poe de volta e so entao sai (Saindo, Etapa < 0). */
	void PassoDevolver(ACliente* C, float Dt);
	/** Devolve o item na hora: vaso volta a vitrine, hastes ao estoque; solta as maos. */
	void DevolverAgora(ACliente* C);

	// ---------- atendimento (jogador ou ajudante) ----------
	void Atender(ACliente* C, bool bPeloAjudante);
	void VenderMaco(ACliente* C, bool bPeloAjudante);
	int32 RegistrarPedido(ACliente* C, bool bPeloAjudante);
	bool EntregarBuque(ACliente* C, bool bPeloAjudante);
	FString TextoAtender(const ACliente* C) const;
	FString TextoQuer(const ACliente* C) const;

	// ---------- ajudante ----------
	void AtualizarAjudante(float Dt);
	void PassoAtender(ACliente* A, ACliente* C);
	void EscolherTarefa(ACliente* A);
	void VoltarAoCaixa(ACliente* A, bool bAvisar);
	FString TextoTarefa() const;
	bool AlguemNaFila() const;

	// ---------- caminhos dentro da loja ----------
	TArray<FVector> Rota(const FVector& De, const FVector& Para, bool bFuncionario) const;
	FVector PosCaixa() const;
	FVector FrenteVitrine(int32 Modulo) const;
	FString Saudacao() const;
	FString HoraTexto(int32 MinutoAbs) const;
	bool LojaAberta() const;
};
