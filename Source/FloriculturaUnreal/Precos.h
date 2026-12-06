#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Precos.generated.h"

class AMundoFlor;
class ACliente;
class UFlorSave;
class UPrimitiveComponent;
class UTextRenderComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
enum class EFlorIcone : uint8;

/** Tipo de produto da tabela de precos. */
enum class ETipoProduto : uint8 { Haste, Vaso, Buque, Acessorio };

/** Como o cliente ve o preco (r = preco / preco justo). */
enum class EAceitacao : uint8 { Barato, Justo, Caro, MuitoCaro };

/** Uma linha da tabela de precos (montada dos catalogos; o preco do jogador fica no mapa Tabela). */
struct FProdutoPreco
{
	FString Chave;               // "h:rosa_vermelha", "v:orquidea", "b:1", "a:adubo"
	FString Nome;                // texto do jogo (sem acentos)
	FString Sub;                 // linha curta embaixo do nome ("por haste", "5 a 7 flores + embrulho")
	ETipoProduto Tipo = ETipoProduto::Haste;
	int32 Aba = 0;               // 0 Flores, 1 Folhagens, 2 Vasos, 3 Buques, 4 Loja (acessorios)
	float Custo = 0.f;           // quanto o jogador paga (R$ por unidade)
	float Sugerido = 0.f;        // preco justo de mercado (R$)
	EFlorIcone Icone{};
	FLinearColor Cor = FLinearColor::White;
};

/** Acessorio vendido na loja (consignado: a prateleira e reposta sozinha e o custo sai na venda). */
struct FAcessorioLoja
{
	const TCHAR* Id;             // chave do save (nunca mude um Id existente)
	const TCHAR* Nome;
	const TCHAR* Artigo;         // "um regador", "uma sacola" (fala do cliente)
	float Custo;
	float Sugerido;
	const TCHAR* CorHex;
};

/** Etiqueta 3D de um lugar de vitrine (preco do vaso que estiver la). */
struct FPrcEtiquetaVitrine
{
	int32 Slot = INDEX_NONE;
	UTextRenderComponent* Texto = nullptr;
	FString Atual;
};

/** Etiqueta 3D fixa de um produto (acessorios, quadro de giz). */
struct FPrcEtiquetaFixa
{
	FString Chave;
	UTextRenderComponent* Texto = nullptr;
};

/** Lista fixa de acessorios; acrescente novos so no fim. */
const TArray<FAcessorioLoja>& CatalogoAcessorios();

/**
 * Tabela de precos do jogador (agente PRECOS; contrato em /home/claude/ue/API_PRECOS.md): preco por haste das flores e
 * folhagens de corte, preco base de cada especie de vaso, buques por tamanho (P/M/G) e acessorios da loja. Guarda no save,
 * desenha as etiquetas 3D (vitrines, regadores, painel de acessorios, quadro de giz), liga a tecla C (mirando um produto:
 * abre a aba Precos do mural do deposito) e aplica a elasticidade simples nas compras dos clientes.
 */
UCLASS()
class FLORICULTURAUNREAL_API APrecos : public AActor
{
	GENERATED_BODY()

public:
	APrecos();
	virtual void Tick(float Dt) override;
	/** Chamado pelo AMundoFlor no IniciarJogo (antes do Carregar): monta a tabela, as etiquetas e o painel de acessorios. */
	void Montar(AMundoFlor* Mundo);

	// ---------- chaves ----------
	static FString ChaveHaste(const FString& ItemId) { return TEXT("h:") + ItemId; }
	static FString ChaveVaso(int32 Especie);
	static FString ChaveBuque(int32 Tamanho) { return FString::Printf(TEXT("b:%d"), FMath::Clamp(Tamanho, 0, 2)); }
	static FString ChaveAcessorio(const FString& Id) { return TEXT("a:") + Id; }

	// ---------- consultas ----------
	float Preco(const FString& Chave) const;
	float Custo(const FString& Chave) const;
	float Sugerido(const FString& Chave) const;
	float Lucro(const FString& Chave) const { return Preco(Chave) - Custo(Chave); }
	/** Preco / preco justo (1 = justo). */
	float Indice(const FString& Chave) const;
	EAceitacao Aceitacao(const FString& Chave) const { return AceitacaoDe(Indice(Chave)); }
	float PrecoHaste(const FString& ItemId) const { return Preco(ChaveHaste(ItemId)); }
	float PrecoVaso(int32 Especie) const { return Preco(ChaveVaso(Especie)); }
	float PrecoBuque(int32 Tamanho) const { return Preco(ChaveBuque(Tamanho)); }
	float PrecoAcessorio(const FString& Id) const { return Preco(ChaveAcessorio(Id)); }
	/** Preco de mercado / preco da tabela do vaso (a doca paga pelo mercado, nao pela etiqueta do jogador). */
	float FatorMercadoVaso(int32 Especie) const;
	/** Sobe a cada mudanca de preco: quem desenha etiqueta so reescreve quando mudar. */
	int32 Versao() const { return VersaoTabela; }
	const TArray<FProdutoPreco>& Produtos() const { return Lista; }
	int32 IndiceProduto(const FString& Chave) const;
	/** Produtos com prejuizo (preco abaixo do custo) ou caros demais: selo da aba Precos no mural. */
	int32 Problemas() const;
	static constexpr int32 LinhasPorPagina = 9;

	// ---------- mudar precos (tela) ----------
	void Definir(const FString& Chave, float Valor);
	/** Um degrau de - / + (R$ 0,50 ate R$ 10; R$ 1 ate R$ 50; R$ 5 ate R$ 200; R$ 10 acima). */
	static float Degrau(float Valor);
	/** Valor arredondado no degrau da faixa (como a margem e o sugerido gravam). */
	static float Redondo(float Valor);
	void Mexer(const FString& Chave, int32 Sentido);
	/** Preco = custo x (1 + Pct/100) em todos os produtos da aba (ou de todas com Aba < 0). Devolve quantos mudaram. */
	int32 AplicarMargem(float Pct, int32 Aba);
	/** Volta todos (ou os da aba) ao preco sugerido. */
	int32 TudoSugerido(int32 Aba);
	bool PodeDesfazer() const { return bTemCopia; }
	void Desfazer();

	// ---------- clientes (elasticidade simples, ver API_PRECOS.md) ----------
	static float ChanceCompra(float R);
	static EAceitacao AceitacaoDe(float R);
	/** Multiplica a chegada de clientes (0,6 .. 1,3) pelo preco medio da loja. */
	float FatorMovimento() const;
	/** Vaso ou maco ja escolhido: rola a compra pelo preco e mexe no humor. false = o cliente desiste. */
	bool ClienteAceita(ACliente* C) const;
	FString FalaCaro(const ACliente* C) const;
	/** Tamanho de buque que o cliente pede (gosto pela semente, desce se passa do orcamento). */
	int32 TamanhoDoCliente(float Orcamento, int32 Semente) const;
	float ChanceBuque(float Orcamento, int32 Semente) const;
	FString FalaCaroBuque(float Orcamento, int32 Semente) const;
	/** No fim de uma venda: as vezes o cliente leva um acessorio junto (receita e reposicao no livro caixa). */
	void VendaCasada(ACliente* C, bool bPeloAjudante);

	// ---------- buques por tamanho ----------
	static void FaixaHastes(int32 Tamanho, int32& Min, int32& Max);
	static const TCHAR* NomeTamanho(int32 Tamanho);
	static const TCHAR* LetraTamanho(int32 Tamanho);

	// ---------- texto ----------
	static FString TextoEtiqueta(float Valor);
	static const TCHAR* NomeAceitacao(EAceitacao A);
	static FLinearColor CorAceitacao(EAceitacao A);
	/** Cartao de mira de um produto (preco, lucro, aceitacao, tecla C). */
	FString CartaoProduto(const FString& Chave) const;

	// ---------- tela ----------
	/** Abre o mural do deposito na aba Precos, com a linha do produto destacada (Chave vazia: so abre). */
	void AbrirTela(const FString& Chave = FString());
	/** Liga um componente miravel (ou uma instancia de um ISM) a um produto; estatico: vale antes do M->Precos existir. */
	static void Associar(const UPrimitiveComponent* Comp, const FString& Chave, int32 Instancia = INDEX_NONE);
	static FString ProdutoDe(const UPrimitiveComponent* Comp, int32 Instancia);

	// ---------- save ----------
	void SalvarEm(UFlorSave& S) const;
	void CarregarDe(const UFlorSave& S);

	// ---------- estado da tela (PrecosTela.cpp) ----------
	int32 AbaTela = 0;
	int32 PaginaTela = 0;
	FString Destaque;            // linha piscando (veio da tecla C)
	float DestaqueAte = 0.f;
	float MargemPct = 100.f;     // "Aplicar margem para todos"
	FString Mensagem;
	float MensagemAte = 0.f;
	void Avisar(const FString& Texto, float Segundos = 4.f);

	UPROPERTY()
	AMundoFlor* M = nullptr;

private:
	TArray<FProdutoPreco> Lista;
	TMap<FString, int32> IndicePorChave;
	TMap<FString, float> Tabela;           // preco do jogador por chave (sem a chave = sugerido)
	TMap<FString, float> Copia;            // antes da ultima mudanca em massa (Desfazer)
	bool bTemCopia = false;
	int32 VersaoTabela = 1;
	mutable int32 VersaoMovimento = -1;
	mutable float CacheMovimento = 1.f;

	// ---------- etiquetas 3D ----------
	TArray<FPrcEtiquetaVitrine> EtiqVitrine;
	TArray<FPrcEtiquetaFixa> EtiqFixas;
	/** Componentes miraveis de cada produto (para trocar o cartao de mira quando o preco muda). */
	TMap<FString, TArray<UPrimitiveComponent*>> Miraveis;
	UPROPERTY()
	TArray<UTextRenderComponent*> Textos;  // so para manter vivos os textos criados
	UPROPERTY()
	UPrimitiveComponent* CaixoteRegadores = nullptr;
	int32 VersaoDesenhada = -1;
	float ProximaEtiqueta = 0.f;

	void MontarLista();
	void MontarEtiquetasVitrine();
	void MontarAcessorios();
	void MontarQuadroGiz();
	void AtualizarEtiquetas(bool bForcar);
	void AtualizarDicas();
	void Mudou();
	bool TelaCheiaAberta() const;
	void TeclaPreco();

	// ---------- kit local (metros Unity) ----------
	UInstancedStaticMeshComponent* Peca(int32 Forma, const TCHAR* Hex, const FString& Chave, const FVector& PosCm, const FRotator& Giro, const FVector& EscalaCubo, bool bColisao);
	UTextRenderComponent* Escrever(const FString& T, const FVector& PosCm, float Yaw, float TamanhoCm, const FColor& Cor, int32 Alinhamento);
	void Etiqueta(const FString& Chave, const FVector& CentroCm, float Yaw, float LargCm, float AltCm, bool bComNome);
	void Ligar(UPrimitiveComponent* Comp, const FString& Chave);
};
