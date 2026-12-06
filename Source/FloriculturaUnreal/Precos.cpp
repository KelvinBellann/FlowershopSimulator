// Tabela de precos do jogador (agente PRECOS): precos por haste, vaso, buque P/M/G e acessorios; etiquetas 3D,
// painel de acessorios da loja, tecla C (mirando um produto abre a aba Precos do mural do deposito) e a elasticidade
// simples das compras. Contrato: /home/claude/ue/API_PRECOS.md.
//
// Precos sugeridos (= preco justo de mercado, referencia da elasticidade):
// - Haste: o ValorBuque do catalogo (rosa R$ 9). Procon Goias, Finados out/2025: rosa avulsa R$ 7 a R$ 15 a unidade.
// - Vaso: o PrecoBase da especie (crisantemo R$ 30, violeta R$ 17). Procon Goias out/2025: crisantemo vaso 11 R$ 14 a 30,
//   violeta vaso 11 R$ 8,90 a 18, begonia R$ 30 a 75; Cobasi (dez/2025) orquidea phalaenopsis 2 hastes R$ 39,90 a 74,90.
// - Buque: P R$ 79, M R$ 129, G R$ 199. Procon-SP Dia das Maes (abr/2026): 6 rosas nacionais media R$ 96,34 e 12 rosas
//   nacionais media R$ 149,67 (lojas online); buque pequeno de flores mistas fica abaixo do de rosas.
// - Acessorios: regador plastico 1,5 L R$ 29,90 (Cobasi: R$ 27,50 a 34,90); o resto e estimativa de varejo.
// Custo (quanto o jogador paga): haste = Custo do CatalogoBuque (atacado); vaso = muda + vaso e substrato; buque = flores
// medias da faixa + folhagem + papel + fita; acessorio = preco de atacado estimado (cerca de metade do varejo).
#include "Precos.h"
#include "MundoFlor.h"
#include "FlorEspecies.h"
#include "BuqueCatalogo.h"
#include "FlorUI.h"
#include "FlorSave.h"
#include "Cliente.h"
#include "Loja.h"
#include "Deposito.h"
#include "Buques.h"
#include "PainelEstufas.h"
#include "MuralLoja.h"
#include "Gestao.h"
#include "Components/TextRenderComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "InputCoreTypes.h"

namespace
{
	// ---------- elasticidade (r = preco / preco justo) ----------
	constexpr float PRC_R_LIVRE = 1.05f;          // ate 5% acima do justo ninguem liga
	constexpr float PRC_R_QUEDA = 2.f;            // chance perdida por ponto de r acima disso (r 1,3 -> 50%)
	constexpr float PRC_CHANCE_MIN = 0.05f;
	constexpr float PRC_BARATO = 0.85f, PRC_CARO = 1.15f, PRC_MUITO_CARO = 1.35f;
	constexpr float PRC_MOV_K = 0.8f, PRC_MOV_MIN = 0.6f, PRC_MOV_MAX = 1.3f;
	constexpr float PRC_HUMOR_BARATO = 0.08f;     // satisfacao ganha com preco barato
	constexpr float PRC_HUMOR_CARO = 0.25f;       // satisfacao perdida por ponto de r acima de 1 (quando compra caro)
	constexpr float PRC_ORCAMENTO_FOLGA = 1.25f;  // o cliente aceita passar 25% do orcamento (o "ate R$" antigo do pedido)
	constexpr float PRC_ORCAMENTO_PADRAO = 110.f; // encomenda por telefone sem orcamento
	constexpr float PRC_BUQUE_ENCAIXE = 2.5f;     // queda da chance quando o buque passa do orcamento
	constexpr int32 PRC_GOSTO_P = 35, PRC_GOSTO_M = 80;   // % acumulado: 35% querem P, 45% M, 20% G
	constexpr float PRC_IMPOSTO = 0.06f, PRC_CARTAO = 0.03f;   // iguais aos da venda de vasos
	constexpr float PRC_VASO_SUBSTRATO = 3.5f;    // vaso plastico + substrato (mesmo valor da gestao)
	constexpr float PRC_PRECO_MIN = 0.5f, PRC_PRECO_MAX = 9999.f;
	constexpr float PRC_FOLHAGEM_POR_FLOR = 0.4f; // custo do buque: folhagem media por flor

	// ---------- buques por tamanho ----------
	constexpr int32 PRC_HASTES_MIN[3] = { 5, 9, 15 };
	constexpr int32 PRC_HASTES_MAX[3] = { 7, 12, 20 };
	constexpr float PRC_BUQUE_SUGERIDO[3] = { 79.f, 129.f, 199.f };

	// ---------- tecla, mira e etiquetas ----------
	constexpr float PRC_ALCANCE = 600.f;          // cm
	constexpr float PRC_INTERVALO = 0.5f;         // s reais entre as conferencias das etiquetas das vitrines
	constexpr float PRC_DESTAQUE_S = 6.f;         // s que a linha fica piscando na tela

	// ---------- lugares (metros Unity; mesmas medidas da Loja.cpp, face interna da parede esquerda em x -5,9) ----------
	constexpr float PRC_PAREDE_X = -5.9f;
	constexpr float PRC_PAINEL_Z0 = 5.85f, PRC_PAINEL_Z1 = 7.15f, PRC_PAINEL_Y0 = 0.78f, PRC_PAINEL_Y1 = 1.22f;
	constexpr int32 PRC_FUROS_Z = 16, PRC_FUROS_Y = 5;
	constexpr float PRC_CAIXOTE_FRENTE_X = PRC_PAREDE_X + 0.52f;   // caixote de feira dos regadores
	constexpr float PRC_REGADOR_Z[3] = { 6.08f, 6.5f, 6.92f };
	constexpr float PRC_PRATELEIRA_Y = 1.36f, PRC_PRATELEIRA_FRENTE_X = PRC_PAREDE_X + 0.283f;
	constexpr float PRC_CACHEPO_Z[2] = { 6.15f, 6.85f };            // vasinhos vazios da prateleira de baixo
	constexpr float PRC_GIZ_X = PRC_PAREDE_X + 0.038f, PRC_GIZ_YC = 2.35f, PRC_GIZ_Z = 9.55f;   // quadro "PRECOS DO DIA"
	constexpr float PRC_GIZ_LINHA0 = 0.17f, PRC_GIZ_PASSO = 0.085f;
	constexpr float PRC_VIT_FRENTE = 0.188f;      // do centro do vaso ate a face da etiqueta na beira do degrau (m)
	constexpr float PRC_VIT_DESCE = 0.055f;       // etiqueta abaixo do pe do vaso (m)
	constexpr float PRC_VIT_TEXTO = 2.1f;         // cm

	const FColor PRC_TINTA(35, 48, 42);
	const FColor PRC_GIZ_AMARELO(255, 214, 102);
	const FColor PRC_VERDE_ESCURO(31, 94, 66);

	/** Objetos do mundo ligados a produtos (tecla C). Fraco: componentes de partidas anteriores nao valem. */
	TMap<TWeakObjectPtr<const UPrimitiveComponent>, TMap<int32, FString>>& PRC_Registro()
	{
		static TMap<TWeakObjectPtr<const UPrimitiveComponent>, TMap<int32, FString>> Registro;
		return Registro;
	}

	float PRC_Media(const TArray<float>& V)
	{
		float Soma = 0.f;
		for (float X : V) Soma += X;
		return V.Num() > 0 ? Soma / V.Num() : 0.f;
	}

	float PRC_Arredondar(float V)
	{
		const float Passo = APrecos::Degrau(V);
		return FMath::Clamp(FMath::RoundToFloat(V / Passo) * Passo, PRC_PRECO_MIN, PRC_PRECO_MAX);
	}

	EFlorIcone PRC_IconeAcessorio(const FString& Id)
	{
		if (Id.StartsWith(TEXT("regador"))) return EFlorIcone::Regador;
		if (Id == TEXT("vaso_vazio")) return EFlorIcone::Vaso;
		if (Id == TEXT("adubo")) return EFlorIcone::Muda;
		if (Id == TEXT("cartao")) return EFlorIcone::Coracao;
		return EFlorIcone::Caixa;
	}
}

// ======================= catalogo de acessorios =======================

const TArray<FAcessorioLoja>& CatalogoAcessorios()
{
	static const TArray<FAcessorioLoja> Catalogo = {
		{ TEXT("regador_plastico"), TEXT("Regador de plastico"), TEXT("um regador"), 13.f, 29.9f, TEXT("#5aa469") },
		{ TEXT("regador_metal"), TEXT("Regador de metal"), TEXT("um regador de metal"), 42.f, 89.9f, TEXT("#aab4b9") },
		{ TEXT("vaso_vazio"), TEXT("Cachepo de ceramica"), TEXT("um cachepo"), 12.f, 29.9f, TEXT("#f8cddc") },
		{ TEXT("adubo"), TEXT("Adubo para flores"), TEXT("um adubo"), 6.f, 14.9f, TEXT("#3f9b4a") },
		{ TEXT("cartao"), TEXT("Cartao de mensagem"), TEXT("um cartao"), 1.5f, 5.f, TEXT("#f19bb5") },
		{ TEXT("sacola_presente"), TEXT("Sacola de presente"), TEXT("uma sacola de presente"), 2.5f, 7.f, TEXT("#c79a66") },
	};
	return Catalogo;
}

// ======================= ator =======================

APrecos::APrecos()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
}

void APrecos::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	MontarLista();
	if (!M) return;
	// Ligacoes de componentes que ja morreram (partida anterior no editor) saem do registro.
	for (auto It = PRC_Registro().CreateIterator(); It; ++It)
		if (!It.Key().IsValid()) It.RemoveCurrent();
	MontarEtiquetasVitrine();
	MontarAcessorios();
	MontarQuadroGiz();
	// Caixote dos regadores da Loja.cpp (dica "Regadores a venda"): cartao com os dois precos e a tecla C.
	for (const auto& Par : M->Grupos)
		if (Par.Key.StartsWith(TEXT("caixa:Regadores a venda|")) && Par.Value)
		{
			CaixoteRegadores = Par.Value;
			Associar(Par.Value, ChaveAcessorio(TEXT("regador_plastico")));
			break;
		}
	AtualizarEtiquetas(true);
}

void APrecos::MontarLista()
{
	Lista.Reset();
	IndicePorChave.Reset();
	auto Novo = [this](const FProdutoPreco& Produto)
	{
		IndicePorChave.Add(Produto.Chave, Lista.Num());
		Lista.Add(Produto);
	};
	// Flores e folhagens de corte (por haste). Medias para o custo dos buques.
	TArray<float> CFlor, CFolha, CPapel, CFita;
	for (const FItemBuque& It : CatalogoBuque())
	{
		switch (It.Cat)
		{
		case ECatBuque::Flor: CFlor.Add(It.Custo); break;
		case ECatBuque::Folhagem: CFolha.Add(It.Custo); break;
		case ECatBuque::Embrulho: CPapel.Add(It.Custo); break;
		default: CFita.Add(It.Custo); break;
		}
		if (It.Cat != ECatBuque::Flor && It.Cat != ECatBuque::Folhagem) continue;
		FProdutoPreco Pr;
		Pr.Chave = ChaveHaste(It.Id);
		Pr.Nome = It.Nome;
		Pr.Sub = TEXT("por haste");
		Pr.Tipo = ETipoProduto::Haste;
		Pr.Aba = It.Cat == ECatBuque::Flor ? 0 : 1;
		Pr.Custo = It.Custo;
		Pr.Sugerido = PRC_Arredondar(It.ValorBuque);
		Pr.Icone = It.Cat == ECatBuque::Flor ? EFlorIcone::Flor : EFlorIcone::Folha;
		Pr.Cor = AMundoFlor::HexCor(It.CorHex);
		Novo(Pr);
	}
	// Vasos: preco base (florida e boa); o jogo aplica estagio e qualidade.
	const TArray<FEspecieFlor>& Esp = CatalogoEspecies();
	for (int32 i = 0; i < Esp.Num(); i++)
	{
		FProdutoPreco Pr;
		Pr.Chave = ChaveVaso(i);
		Pr.Nome = Esp[i].Nome;
		Pr.Sub = Esp[i].bFolhagem ? TEXT("planta pronta e bonita") : TEXT("florida e bonita (botao: 70%)");
		Pr.Tipo = ETipoProduto::Vaso;
		Pr.Aba = 2;
		Pr.Custo = Esp[i].PrecoMuda + PRC_VASO_SUBSTRATO;
		Pr.Sugerido = Esp[i].PrecoBase;
		Pr.Icone = Esp[i].bFolhagem ? EFlorIcone::Folha : EFlorIcone::Vaso;
		Pr.Cor = Esp[i].bFolhagem ? FlorUI::Verde : FlorUI::Rosa;
		Novo(Pr);
	}
	// Buques por tamanho: custo = flores medias da faixa + folhagem + papel + fita.
	const float MFlor = PRC_Media(CFlor), MFolha = PRC_Media(CFolha), MPapel = PRC_Media(CPapel), MFita = PRC_Media(CFita);
	for (int32 t = 0; t < 3; t++)
	{
		const float Meio = (PRC_HASTES_MIN[t] + PRC_HASTES_MAX[t]) * 0.5f;
		FProdutoPreco Pr;
		Pr.Chave = ChaveBuque(t);
		Pr.Nome = FString(TEXT("Buque ")) + FString(NomeTamanho(t)).ToLower();
		Pr.Sub = FString::Printf(TEXT("%d a %d flores + embrulho"), PRC_HASTES_MIN[t], PRC_HASTES_MAX[t]);
		Pr.Tipo = ETipoProduto::Buque;
		Pr.Aba = 3;
		Pr.Custo = FMath::RoundToFloat((Meio * MFlor + FMath::RoundToFloat(Meio * PRC_FOLHAGEM_POR_FLOR) * MFolha + MPapel + MFita) * 100.f) / 100.f;
		Pr.Sugerido = PRC_BUQUE_SUGERIDO[t];
		Pr.Icone = EFlorIcone::Buque;
		Pr.Cor = FlorUI::Rosa;
		Novo(Pr);
	}
	// Acessorios da loja.
	for (const FAcessorioLoja& A : CatalogoAcessorios())
	{
		FProdutoPreco Pr;
		Pr.Chave = ChaveAcessorio(A.Id);
		Pr.Nome = A.Nome;
		Pr.Sub = TEXT("o cliente leva junto");
		Pr.Tipo = ETipoProduto::Acessorio;
		Pr.Aba = 4;
		Pr.Custo = A.Custo;
		Pr.Sugerido = A.Sugerido;
		Pr.Icone = PRC_IconeAcessorio(A.Id);
		Pr.Cor = AMundoFlor::HexCor(A.CorHex);
		Novo(Pr);
	}
}

// ======================= consultas =======================

FString APrecos::ChaveVaso(int32 Especie)
{
	const TArray<FEspecieFlor>& Esp = CatalogoEspecies();
	return Esp.IsValidIndex(Especie) ? TEXT("v:") + FString(Esp[Especie].Id) : FString(TEXT("v:?"));
}

int32 APrecos::IndiceProduto(const FString& Chave) const
{
	const int32* I = IndicePorChave.Find(Chave);
	return I ? *I : INDEX_NONE;
}

float APrecos::Sugerido(const FString& Chave) const
{
	const int32 I = IndiceProduto(Chave);
	return Lista.IsValidIndex(I) ? Lista[I].Sugerido : 0.f;
}

float APrecos::Custo(const FString& Chave) const
{
	const int32 I = IndiceProduto(Chave);
	return Lista.IsValidIndex(I) ? Lista[I].Custo : 0.f;
}

float APrecos::Preco(const FString& Chave) const
{
	if (const float* V = Tabela.Find(Chave)) return *V;
	return Sugerido(Chave);
}

float APrecos::Indice(const FString& Chave) const
{
	const float Su = Sugerido(Chave);
	return Su > 0.f ? Preco(Chave) / Su : 1.f;
}

float APrecos::FatorMercadoVaso(int32 Especie) const
{
	const FString K = ChaveVaso(Especie);
	const float Pr = Preco(K);
	return Pr > 0.f ? Sugerido(K) / Pr : 1.f;
}

int32 APrecos::Problemas() const
{
	int32 N = 0;
	for (const FProdutoPreco& Pr : Lista)
		if (Lucro(Pr.Chave) < 0.f || Aceitacao(Pr.Chave) == EAceitacao::MuitoCaro) N++;
	return N;
}

// ======================= mudar precos =======================

void APrecos::Mudou()
{
	VersaoTabela++;
}

void APrecos::Definir(const FString& Chave, float Valor)
{
	if (IndiceProduto(Chave) == INDEX_NONE) return;
	const float Novo = FMath::Clamp(FMath::RoundToFloat(Valor * 100.f) / 100.f, PRC_PRECO_MIN, PRC_PRECO_MAX);
	if (FMath::IsNearlyEqual(Novo, Preco(Chave), 0.004f)) return;
	Tabela.Add(Chave, Novo);
	Mudou();
}

float APrecos::Degrau(float Valor)
{
	if (Valor < 10.f) return 0.5f;
	if (Valor < 50.f) return 1.f;
	if (Valor < 200.f) return 5.f;
	return 10.f;
}

float APrecos::Redondo(float Valor)
{
	return PRC_Arredondar(Valor);
}

void APrecos::Mexer(const FString& Chave, int32 Sentido)
{
	const float Atual = Preco(Chave);
	if (Sentido > 0)
	{
		const float Passo = Degrau(Atual);
		Definir(Chave, FMath::FloorToFloat(Atual / Passo + 0.001f) * Passo + Passo);
	}
	else
	{
		// Descendo, o degrau e o da faixa de baixo (de R$ 10 vai para R$ 9,50).
		const float Passo = Degrau(Atual - 0.01f);
		Definir(Chave, FMath::Max(PRC_PRECO_MIN, FMath::CeilToFloat(Atual / Passo - 0.001f) * Passo - Passo));
	}
}

int32 APrecos::AplicarMargem(float Pct, int32 Aba)
{
	Copia = Tabela;
	bTemCopia = true;
	int32 N = 0;
	for (const FProdutoPreco& Pr : Lista)
	{
		if (Aba >= 0 && Pr.Aba != Aba) continue;
		const float Novo = PRC_Arredondar(Pr.Custo * (1.f + Pct / 100.f));
		if (!FMath::IsNearlyEqual(Novo, Preco(Pr.Chave), 0.004f)) N++;
		Tabela.Add(Pr.Chave, Novo);
	}
	MargemPct = Pct;
	Mudou();
	return N;
}

int32 APrecos::TudoSugerido(int32 Aba)
{
	Copia = Tabela;
	bTemCopia = true;
	int32 N = 0;
	for (const FProdutoPreco& Pr : Lista)
	{
		if (Aba >= 0 && Pr.Aba != Aba) continue;
		if (!FMath::IsNearlyEqual(Preco(Pr.Chave), Pr.Sugerido, 0.004f)) N++;
		Tabela.Remove(Pr.Chave);
	}
	Mudou();
	return N;
}

void APrecos::Desfazer()
{
	if (!bTemCopia) return;
	Tabela = Copia;
	bTemCopia = false;
	Mudou();
}

void APrecos::Avisar(const FString& Texto, float Segundos)
{
	Mensagem = Texto;
	MensagemAte = (GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f) + Segundos;
}

// ======================= clientes =======================

float APrecos::ChanceCompra(float R)
{
	return FMath::Clamp(1.f - PRC_R_QUEDA * FMath::Max(0.f, R - PRC_R_LIVRE), PRC_CHANCE_MIN, 1.f);
}

EAceitacao APrecos::AceitacaoDe(float R)
{
	if (R < PRC_BARATO) return EAceitacao::Barato;
	if (R <= PRC_CARO) return EAceitacao::Justo;
	if (R <= PRC_MUITO_CARO) return EAceitacao::Caro;
	return EAceitacao::MuitoCaro;
}

float APrecos::FatorMovimento() const
{
	if (VersaoMovimento == VersaoTabela) return CacheMovimento;
	// Media do indice por tipo, com o peso de cada tipo nas vendas da loja.
	const float Pesos[4] = { 0.25f, 0.45f, 0.25f, 0.05f };   // haste, vaso, buque, acessorio
	float Soma[4] = { 0.f, 0.f, 0.f, 0.f };
	int32 Qtd[4] = { 0, 0, 0, 0 };
	for (const FProdutoPreco& Pr : Lista)
	{
		const int32 T = static_cast<int32>(Pr.Tipo);
		Soma[T] += Indice(Pr.Chave);
		Qtd[T]++;
	}
	float R = 0.f, PesoTotal = 0.f;
	for (int32 t = 0; t < 4; t++)
		if (Qtd[t] > 0)
		{
			R += Pesos[t] * Soma[t] / Qtd[t];
			PesoTotal += Pesos[t];
		}
	R = PesoTotal > 0.f ? R / PesoTotal : 1.f;
	CacheMovimento = FMath::Clamp(1.f + PRC_MOV_K * (1.f - R), PRC_MOV_MIN, PRC_MOV_MAX);
	VersaoMovimento = VersaoTabela;
	return CacheMovimento;
}

bool APrecos::ClienteAceita(ACliente* C) const
{
	if (!C || !M) return true;
	float R = 1.f;
	if (C->Desejo == EDesejo::Vaso && M->Vasos.IsValidIndex(C->Vaso)) R = Indice(ChaveVaso(M->Vasos[C->Vaso].Esp));
	else if (C->Desejo == EDesejo::Maco && !C->ItemMaco.IsEmpty()) R = Indice(ChaveHaste(C->ItemMaco));
	else return true;
	if (FMath::FRand() >= ChanceCompra(R)) return false;
	// Comprou: barato alegra um pouco, caro tira humor (e o humor vira reputacao na saida).
	if (R < PRC_BARATO) C->Satisfacao = FMath::Min(1.f, C->Satisfacao + PRC_HUMOR_BARATO);
	else if (R > PRC_CARO) C->Satisfacao = FMath::Max(0.f, C->Satisfacao - PRC_HUMOR_CARO * (R - 1.f));
	return true;
}

FString APrecos::FalaCaro(const ACliente* C) const
{
	if (C && M && C->Desejo == EDesejo::Vaso && M->Vasos.IsValidIndex(C->Vaso))
		return FString::Printf(TEXT("%s neste vaso? Achei caro."), *FlorUI::Reais(M->Preco(M->Vasos[C->Vaso])));
	if (C && C->Desejo == EDesejo::Maco && !C->ItemMaco.IsEmpty())
		return FString::Printf(TEXT("%s a haste? Caro demais."), *FlorUI::Reais(PrecoHaste(C->ItemMaco)));
	return TEXT("Achei caro, fica para outro dia.");
}

int32 APrecos::TamanhoDoCliente(float Orcamento, int32 Semente) const
{
	// Gosto fixo pela semente (a mesma pessoa pede sempre o mesmo tamanho); desce se passa do orcamento.
	const uint32 H = static_cast<uint32>(Semente) * 2654435761u;
	const int32 Gosto = static_cast<int32>((H >> 7) % 100u);
	int32 T = Gosto < PRC_GOSTO_P ? 0 : (Gosto < PRC_GOSTO_M ? 1 : 2);
	const float Limite = (Orcamento > 1.f ? Orcamento : PRC_ORCAMENTO_PADRAO) * PRC_ORCAMENTO_FOLGA;
	while (T > 0 && PrecoBuque(T) > Limite) T--;
	return T;
}

float APrecos::ChanceBuque(float Orcamento, int32 Semente) const
{
	const int32 T = TamanhoDoCliente(Orcamento, Semente);
	const float Limite = (Orcamento > 1.f ? Orcamento : PRC_ORCAMENTO_PADRAO) * PRC_ORCAMENTO_FOLGA;
	const float Pr = PrecoBuque(T);
	const float Cabe = Pr <= Limite ? 1.f : FMath::Clamp(1.f - (Pr / Limite - 1.f) * PRC_BUQUE_ENCAIXE, 0.f, 1.f);
	return Cabe * ChanceCompra(Indice(ChaveBuque(T)));
}

FString APrecos::FalaCaroBuque(float Orcamento, int32 Semente) const
{
	const int32 T = TamanhoDoCliente(Orcamento, Semente);
	return FString::Printf(TEXT("Buque %s por %s? Fica para a proxima."), *FString(NomeTamanho(T)).ToLower(), *FlorUI::Reais(PrecoBuque(T)));
}

void APrecos::VendaCasada(ACliente* C, bool bPeloAjudante)
{
	if (!M || !C) return;
	// O que combina com o que ele levou (chance base; o preco da tabela mexe nela).
	struct FPrcOferta { const TCHAR* Id; float Chance; };
	static const FPrcOferta ComVaso[] = { { TEXT("adubo"), 0.18f }, { TEXT("vaso_vazio"), 0.12f }, { TEXT("regador_plastico"), 0.08f }, { TEXT("regador_metal"), 0.03f } };
	static const FPrcOferta ComFlores[] = { { TEXT("sacola_presente"), 0.2f }, { TEXT("cartao"), 0.15f } };
	static const FPrcOferta ComBuque[] = { { TEXT("cartao"), 0.25f }, { TEXT("sacola_presente"), 0.1f } };
	const FPrcOferta* Ofertas = ComBuque;
	int32 NOfertas = static_cast<int32>(UE_ARRAY_COUNT(ComBuque));
	if (C->Desejo == EDesejo::Vaso)
	{
		Ofertas = ComVaso;
		NOfertas = static_cast<int32>(UE_ARRAY_COUNT(ComVaso));
	}
	else if (C->Desejo == EDesejo::Maco)
	{
		Ofertas = ComFlores;
		NOfertas = static_cast<int32>(UE_ARRAY_COUNT(ComFlores));
	}
	for (int32 i = 0; i < NOfertas; i++)
	{
		const FString K = ChaveAcessorio(Ofertas[i].Id);
		if (FMath::FRand() >= Ofertas[i].Chance * ChanceCompra(Indice(K))) continue;
		const int32 I = IndiceProduto(K);
		const FAcessorioLoja* Ac = nullptr;
		for (const FAcessorioLoja& A : CatalogoAcessorios())
			if (K == ChaveAcessorio(A.Id)) Ac = &A;
		if (!Lista.IsValidIndex(I) || !Ac) continue;
		// Consignado: a prateleira e reposta sozinha; o custo de reposicao sai junto com a venda.
		const float Bruto = Preco(K);
		float Liquido = Bruto * (1.f - PRC_IMPOSTO);
		if (C->bCartao) Liquido -= Bruto * PRC_CARTAO;
		const float Reposicao = Custo(K);
		M->Saldo += Liquido - Reposicao;
		M->VendasHoje += Bruto;
		M->Xp += Bruto;
		if (UGestao* G = M->Gestao)
		{
			// Gasto() so soma na categoria: Acessorios e receita (EhReceita), sem contar outro cliente no dia.
			G->Gasto(ECatFin::Acessorios, Bruto);
			G->Gasto(ECatFin::Impostos, Bruto - Liquido);
			G->Gasto(ECatFin::Encomendas, Reposicao);
		}
		if (C->Desejo != EDesejo::Retirar) C->Falar(FString::Printf(TEXT("Vou levar tambem %s!"), Ac->Artigo), 2.5f);
		C->LevarAcessorio(Ac->Id, AMundoFlor::HexCor(Ac->CorHex));   // agente NPC: o acessorio vai na mao esquerda ate a saida
		M->Avisar(FlorUI::Aviso(EFlorIcone::Carrinho, FString::Printf(TEXT("%sVenda extra: %s  +%s"),
			bPeloAjudante ? TEXT("Ajudante: ") : TEXT(""), Ac->Nome, *FlorUI::Reais(Bruto))));
		return;
	}
}

// ======================= buques por tamanho =======================

void APrecos::FaixaHastes(int32 Tamanho, int32& Min, int32& Max)
{
	const int32 T = FMath::Clamp(Tamanho, 0, 2);
	Min = PRC_HASTES_MIN[T];
	Max = PRC_HASTES_MAX[T];
}

const TCHAR* APrecos::NomeTamanho(int32 Tamanho)
{
	switch (Tamanho)
	{
	case 0: return TEXT("Pequeno");
	case 2: return TEXT("Grande");
	default: return TEXT("Medio");
	}
}

const TCHAR* APrecos::LetraTamanho(int32 Tamanho)
{
	switch (Tamanho)
	{
	case 0: return TEXT("P");
	case 2: return TEXT("G");
	default: return TEXT("M");
	}
}

// ======================= texto =======================

FString APrecos::TextoEtiqueta(float Valor)
{
	const int32 Centavos = FMath::RoundToInt(FMath::Abs(Valor) * 100.f);
	if (Valor >= 100.f || Centavos % 100 == 0) return FString::Printf(TEXT("R$ %d"), FMath::RoundToInt(Valor));
	return FString::Printf(TEXT("R$ %d,%02d"), Centavos / 100, Centavos % 100);
}

const TCHAR* APrecos::NomeAceitacao(EAceitacao A)
{
	switch (A)
	{
	case EAceitacao::Barato: return TEXT("BARATO");
	case EAceitacao::Caro: return TEXT("CARO");
	case EAceitacao::MuitoCaro: return TEXT("CARO DEMAIS");
	default: return TEXT("JUSTO");
	}
}

FLinearColor APrecos::CorAceitacao(EAceitacao A)
{
	switch (A)
	{
	case EAceitacao::Barato: return FlorUI::VerdeClaro;
	case EAceitacao::Caro: return FlorUI::Amarelo;
	case EAceitacao::MuitoCaro: return FlorUI::Vermelho;
	default: return FlorUI::Verde;
	}
}

FString APrecos::CartaoProduto(const FString& Chave) const
{
	const int32 I = IndiceProduto(Chave);
	if (!Lista.IsValidIndex(I)) return FString();
	const FProdutoPreco& Pr = Lista[I];
	const float Lu = Lucro(Chave);
	const EAceitacao A = Aceitacao(Chave);
	FFlorCartao Cart;
	Cart.Titulo(Pr.Icone, Pr.Nome);
	if (Lu < 0.f) Cart.Passo(EFlorSemaforo::Urgente, TEXT("Abaixo do custo: aumente o preco"), EFlorIcone::Alerta);
	else if (A == EAceitacao::MuitoCaro) Cart.Passo(EFlorSemaforo::Urgente, TEXT("Caro demais: clientes desistem"), EFlorIcone::RostoTriste);
	else if (A == EAceitacao::Caro) Cart.Passo(EFlorSemaforo::Atencao, TEXT("Um pouco caro: vende menos"), EFlorIcone::RostoNeutro);
	else if (A == EAceitacao::Barato) Cart.Passo(EFlorSemaforo::Bom, TEXT("Barato: vende bem, lucra pouco"), EFlorIcone::RostoFeliz);
	else Cart.Passo(EFlorSemaforo::Bom, TEXT("Preco justo"), EFlorIcone::Check);
	Cart.Valor(EFlorIcone::Moeda, FlorUI::Reais(Preco(Chave)), FlorUI::Amarelo);
	Cart.Valor(EFlorIcone::Faturamento, FlorUI::Reais(Lu, true), Lu >= 0.f ? FlorUI::VerdeClaro : FlorUI::Coral);
	Cart.Tecla(TEXT("C"), TEXT("Preco"));
	return Cart.ToString();
}

// ======================= tela e tecla C =======================

void APrecos::AbrirTela(const FString& Chave)
{
	if (!M || !M->Loja) return;
	ADeposito* D = M->Loja->Deposito();
	if (!D) return;
	const int32 I = IndiceProduto(Chave);
	if (Lista.IsValidIndex(I))
	{
		AbaTela = Lista[I].Aba;
		int32 Pos = 0;
		for (int32 k = 0; k < I; k++)
			if (Lista[k].Aba == AbaTela) Pos++;
		PaginaTela = Pos / LinhasPorPagina;
		Destaque = Chave;
		DestaqueAte = (GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f) + PRC_DESTAQUE_S;
	}
	D->AbrirMural(4);
}

void APrecos::Associar(const UPrimitiveComponent* Comp, const FString& Chave, int32 Instancia)
{
	if (!Comp || Chave.IsEmpty()) return;
	PRC_Registro().FindOrAdd(TWeakObjectPtr<const UPrimitiveComponent>(Comp)).Add(Instancia, Chave);
}

FString APrecos::ProdutoDe(const UPrimitiveComponent* Comp, int32 Instancia)
{
	if (!Comp) return FString();
	const TMap<int32, FString>* PorInst = PRC_Registro().Find(TWeakObjectPtr<const UPrimitiveComponent>(Comp));
	if (!PorInst) return FString();
	if (const FString* K = PorInst->Find(Instancia)) return *K;
	if (const FString* K = PorInst->Find(INDEX_NONE)) return *K;
	return FString();
}

bool APrecos::TelaCheiaAberta() const
{
	return (M->Loja && M->Loja->QuadroAberto()) || (M->Buques && M->Buques->EmMontagem())
		|| (M->PainelEstufas && M->PainelEstufas->TelaAberta()) || (M->Mural && M->Mural->TelaAberta());
}

void APrecos::TeclaPreco()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	UWorld* Mundo = GetWorld();
	if (!PC || !Mundo) return;
	FVector Ini;
	FRotator Giro;
	PC->GetPlayerViewPoint(Ini, Giro);
	const FVector Dir = Giro.Vector();
	FHitResult Hit;
	FCollisionQueryParams Q(TEXT("PrecoMira"), true, PC->GetPawn());
	const bool bAcertou = Mundo->LineTraceSingleByChannel(Hit, Ini, Ini + Dir * PRC_ALCANCE, ECC_Visibility, Q);
	FString Chave;
	// Vaso na mira (as plantas nao tem colisao: o jogo mede pela distancia ao raio), depois objetos ligados, depois a mao.
	const int32 S = M->SlotNaMira(Ini, Dir, bAcertou ? &Hit : nullptr, true, PRC_ALCANCE);
	if (M->Slots.IsValidIndex(S) && M->Vasos.IsValidIndex(M->Slots[S].Vaso)) Chave = ChaveVaso(M->Vasos[M->Slots[S].Vaso].Esp);
	if (Chave.IsEmpty() && bAcertou) Chave = ProdutoDe(Hit.GetComponent(), Hit.Item);
	if (Chave.IsEmpty() && M->Vasos.IsValidIndex(M->VasoNaMao)) Chave = ChaveVaso(M->Vasos[M->VasoNaMao].Esp);
	AbrirTela(Chave);
}

void APrecos::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M || !GetWorld()) return;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		if (PC->WasInputKeyJustPressed(EKeys::C) && !TelaCheiaAberta()) TeclaPreco();
	const float Agora = GetWorld()->GetRealTimeSeconds();
	if (Agora < ProximaEtiqueta) return;
	ProximaEtiqueta = Agora + PRC_INTERVALO;
	AtualizarEtiquetas(false);
}

// ======================= etiquetas 3D =======================

void APrecos::AtualizarEtiquetas(bool bForcar)
{
	// Vitrines: o preco real do vaso que esta no lugar (tabela x estagio x qualidade); vazio sem vaso pronto.
	for (FPrcEtiquetaVitrine& E : EtiqVitrine)
	{
		FString T;
		const int32 Id = M->Slots.IsValidIndex(E.Slot) ? M->Slots[E.Slot].Vaso : INDEX_NONE;
		if (M->Vasos.IsValidIndex(Id) && M->Vasos[Id].Onde == EOndeVaso::Vitrine && !M->Vasos[Id].bMorta && M->Vendavel(M->Vasos[Id]))
			T = TextoEtiqueta(M->Preco(M->Vasos[Id]));
		if (E.Texto && (bForcar || T != E.Atual))
		{
			E.Atual = T;
			E.Texto->SetText(FText::FromString(T));
		}
	}
	if (!bForcar && VersaoDesenhada == VersaoTabela) return;
	VersaoDesenhada = VersaoTabela;
	for (const FPrcEtiquetaFixa& E : EtiqFixas)
		if (E.Texto) E.Texto->SetText(FText::FromString(TextoEtiqueta(Preco(E.Chave))));
	AtualizarDicas();
}

void APrecos::AtualizarDicas()
{
	for (const TPair<FString, TArray<UPrimitiveComponent*>>& Par : Miraveis)
	{
		const FString Cart = CartaoProduto(Par.Key);
		for (UPrimitiveComponent* Comp : Par.Value)
			if (Comp) M->AdicionarDica(Comp, Cart);
	}
	if (CaixoteRegadores)
	{
		FFlorCartao Cart;
		Cart.Titulo(EFlorIcone::Regador, TEXT("Regadores a venda"));
		Cart.Valor(EFlorIcone::Regador, TEXT("Plastico ") + FlorUI::Reais(PrecoAcessorio(TEXT("regador_plastico"))), FlorUI::Amarelo);
		Cart.Valor(EFlorIcone::Regador, TEXT("Metal ") + FlorUI::Reais(PrecoAcessorio(TEXT("regador_metal"))), FlorUI::Amarelo);
		Cart.Sub(TEXT("O cliente leva junto com o vaso"));
		Cart.Tecla(TEXT("C"), TEXT("Preco"));
		M->AdicionarDica(CaixoteRegadores, Cart.ToString());
	}
}

void APrecos::MontarEtiquetasVitrine()
{
	// Cada vitrine em degraus: a frente e o lado dos degraus baixos. A etiqueta fica na beira do degrau, na frente do vaso
	// (mesmo lugar da plaquinha branca da Loja.cpp), virada para a frente.
	for (int32 m = 0; m < M->Modulos.Num(); m++)
	{
		const FModulo& Mod = M->Modulos[m];
		if (!Mod.bVitrine || Mod.Slots.Num() == 0) continue;
		float ZMin = 1e9f, ZMax = -1e9f;
		for (int32 s : Mod.Slots)
			if (M->Slots.IsValidIndex(s))
			{
				ZMin = FMath::Min(ZMin, static_cast<float>(M->Slots[s].Pos.Z));
				ZMax = FMath::Max(ZMax, static_cast<float>(M->Slots[s].Pos.Z));
			}
		FVector Baixo = FVector::ZeroVector, Alto = FVector::ZeroVector;
		int32 NB = 0, NA = 0;
		for (int32 s : Mod.Slots)
		{
			if (!M->Slots.IsValidIndex(s)) continue;
			const FVector& P = M->Slots[s].Pos;
			if (P.Z < ZMin + 5.f) { Baixo += P; NB++; }
			if (P.Z > ZMax - 5.f) { Alto += P; NA++; }
		}
		if (NB == 0 || NA == 0 || ZMax - ZMin < 5.f) continue;
		FVector Frente = Baixo / NB - Alto / NA;
		Frente.Z = 0.f;
		if (!Frente.Normalize()) continue;
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Frente.Y), static_cast<float>(Frente.X)));
		for (int32 s : Mod.Slots)
		{
			if (!M->Slots.IsValidIndex(s)) continue;
			const FVector Pos = M->Slots[s].Pos + Frente * (PRC_VIT_FRENTE * 100.f) - FVector(0.f, 0.f, PRC_VIT_DESCE * 100.f);
			FPrcEtiquetaVitrine E;
			E.Slot = s;
			E.Texto = Escrever(FString(), Pos, Yaw, PRC_VIT_TEXTO, PRC_TINTA, 1);
			EtiqVitrine.Add(E);
		}
	}
}

void APrecos::MontarQuadroGiz()
{
	// Quadro "PRECOS DO DIA" da Loja.cpp (parede esquerda, em cima da vitrine): a Loja escreve os nomes e o PRECOS a coluna
	// de valores, que acompanha a tabela. Mesmas medidas da Loja.cpp (linha i em y = 2,35 + 0,17 - i x 0,085).
	const FString Chaves[6] = { ChaveHaste(TEXT("rosa_vermelha")), ChaveHaste(TEXT("girassol")), ChaveHaste(TEXT("gerbera_laranja")),
		ChaveBuque(0), ChaveBuque(1), ChaveBuque(2) };
	for (int32 i = 0; i < 6; i++)
	{
		FPrcEtiquetaFixa E;
		E.Chave = Chaves[i];
		E.Texto = Escrever(FString(), AMundoFlor::U(PRC_GIZ_X, PRC_GIZ_YC + PRC_GIZ_LINHA0 - i * PRC_GIZ_PASSO, PRC_GIZ_Z), 90.f, 5.f, PRC_GIZ_AMARELO, 2);
		EtiqFixas.Add(E);
	}
}

void APrecos::MontarAcessorios()
{
	// Painel perfurado na parede esquerda, entre o caixote dos regadores (topo y 0,4) e a prateleira de vasinhos (y 1,4):
	// adubo, cartoes de mensagem e sacolas de presente, cada um com etiqueta de preco. Mais as etiquetas dos regadores
	// (frente do caixote) e dos cachepos vazios (beira da prateleira). Tudo pequeno: sem sombra.
	const float X0 = PRC_PAREDE_X;
	const float ZC = (PRC_PAINEL_Z0 + PRC_PAINEL_Z1) * 0.5f, YC = (PRC_PAINEL_Y0 + PRC_PAINEL_Y1) * 0.5f;
	const float LargP = PRC_PAINEL_Z1 - PRC_PAINEL_Z0, AltP = PRC_PAINEL_Y1 - PRC_PAINEL_Y0;
	const FRotator Reto = FRotator::ZeroRotator;
	const float YawParede = 90.f;   // de frente para +x Unity (para dentro da loja)
	const FString Adubo = ChaveAcessorio(TEXT("adubo")), Cartao = ChaveAcessorio(TEXT("cartao")), Sacola = ChaveAcessorio(TEXT("sacola_presente"));
	auto PU = [](float X, float Y, float Z) { return AMundoFlor::U(X, Y, Z); };
	auto Vareta = [this](const FVector& A, const FVector& B, float RaioCm, const TCHAR* Hex)
	{
		const FVector D = B - A;
		const float L = static_cast<float>(D.Size());
		if (L < 0.1f) return;
		Peca(1, Hex, FString(), (A + B) * 0.5f, FRotationMatrix::MakeFromZ(D / L).Rotator(), FVector(RaioCm * 0.02f, RaioCm * 0.02f, L / 100.f), false);
	};

	// Painel, moldura e furos.
	Peca(0, TEXT("#efe4cc"), FString(), PU(X0 + 0.01f, YC, ZC), Reto, AMundoFlor::UT(0.02f, AltP, LargP), false);
	const TCHAR* Moldura = TEXT("#c99a6b");
	Peca(0, Moldura, FString(), PU(X0 + 0.015f, PRC_PAINEL_Y1, ZC), Reto, AMundoFlor::UT(0.03f, 0.025f, LargP + 0.025f), false);
	Peca(0, Moldura, FString(), PU(X0 + 0.015f, PRC_PAINEL_Y0, ZC), Reto, AMundoFlor::UT(0.03f, 0.025f, LargP + 0.025f), false);
	Peca(0, Moldura, FString(), PU(X0 + 0.015f, YC, PRC_PAINEL_Z0), Reto, AMundoFlor::UT(0.03f, AltP, 0.025f), false);
	Peca(0, Moldura, FString(), PU(X0 + 0.015f, YC, PRC_PAINEL_Z1), Reto, AMundoFlor::UT(0.03f, AltP, 0.025f), false);
	for (int32 i = 0; i < PRC_FUROS_Z; i++)
		for (int32 j = 0; j < PRC_FUROS_Y; j++)
			Peca(1, TEXT("#8c7b5a"), FString(), PU(X0 + 0.0205f, PRC_PAINEL_Y0 + 0.04f + j * 0.09f, PRC_PAINEL_Z0 + 0.05f + i * 0.08f),
				FRotator(0.f, 0.f, 90.f), FVector(0.008f, 0.008f, 0.002f), false);
	Escrever(TEXT("PRESENTE E CUIDADO"), PU(X0 + 0.022f, PRC_PAINEL_Y1 - 0.03f, ZC), YawParede, 2.6f, PRC_VERDE_ESCURO, 1);

	// Adubo: dois saches pendurados em ganchos (corpo verde, solda escura em cima, faixa amarela e florzinha).
	for (float Z : { 6.02f, 6.18f })
	{
		Vareta(PU(X0 + 0.02f, 1.135f, Z), PU(X0 + 0.1f, 1.148f, Z), 0.25f, TEXT("#b8bec2"));
		const float XS = X0 + 0.075f;
		Peca(0, TEXT("#3f9b4a"), Adubo, PU(XS, 1.06f, Z), Reto, AMundoFlor::UT(0.015f, 0.13f, 0.09f), true);
		Peca(0, TEXT("#2f6a2a"), Adubo, PU(XS, 1.118f, Z), Reto, AMundoFlor::UT(0.017f, 0.016f, 0.092f), true);
		Peca(0, TEXT("#ffd23f"), Adubo, PU(XS + 0.0085f, 1.045f, Z), Reto, AMundoFlor::UT(0.002f, 0.045f, 0.082f), true);
		Peca(2, TEXT("#f78fb3"), Adubo, PU(XS + 0.009f, 1.08f, Z), Reto, FVector(0.022f), true);
	}
	Escrever(TEXT("ADUBO"), PU(X0 + 0.022f, 0.905f, 6.1f), YawParede, 1.8f, PRC_TINTA, 1);
	Etiqueta(Adubo, PU(X0 + 0.024f, 0.855f, 6.1f), YawParede, 10.5f, 4.5f, false);

	// Cartoes de mensagem: prateleirinha com borda e cinco cartoes coloridos em pe.
	Peca(0, Moldura, Cartao, PU(X0 + 0.05f, 0.975f, ZC), Reto, AMundoFlor::UT(0.06f, 0.012f, 0.3f), true);
	Peca(0, Moldura, Cartao, PU(X0 + 0.081f, 0.99f, ZC), Reto, AMundoFlor::UT(0.004f, 0.035f, 0.3f), true);
	const TCHAR* CoresCartao[] = { TEXT("#fff4e6"), TEXT("#f8cddc"), TEXT("#cdeedb"), TEXT("#fbeaa6"), TEXT("#d9d2f2") };
	for (int32 k = 0; k < 5; k++)
		Peca(0, CoresCartao[k], Cartao, PU(X0 + 0.05f, 1.035f, 6.38f + k * 0.06f), FRotator(0.f, 0.f, -10.f), AMundoFlor::UT(0.003f, 0.1f, 0.055f), true);
	Escrever(TEXT("CARTOES"), PU(X0 + 0.022f, 0.905f, ZC), YawParede, 1.8f, PRC_TINTA, 1);
	Etiqueta(Cartao, PU(X0 + 0.024f, 0.855f, ZC), YawParede, 10.5f, 4.5f, false);

	// Sacolas de presente: kraft e rosa, penduradas pelas alcas.
	const TCHAR* CoresSacola[2][2] = { { TEXT("#c79a66"), TEXT("#a97f50") }, { TEXT("#f4c4cf"), TEXT("#e7a3b4") } };
	const float ZSacola[2] = { 6.81f, 6.99f };
	for (int32 k = 0; k < 2; k++)
	{
		const float Z = ZSacola[k];
		const float XS = X0 + 0.065f;
		Vareta(PU(X0 + 0.02f, 1.18f, Z), PU(X0 + 0.095f, 1.192f, Z), 0.25f, TEXT("#b8bec2"));
		Peca(0, CoresSacola[k][0], Sacola, PU(XS, 1.045f, Z), Reto, AMundoFlor::UT(0.07f, 0.15f, 0.12f), true);
		Peca(0, CoresSacola[k][1], Sacola, PU(XS, 1.114f, Z), Reto, AMundoFlor::UT(0.072f, 0.012f, 0.122f), true);
		Vareta(PU(XS, 1.12f, Z - 0.035f), PU(X0 + 0.085f, 1.188f, Z), 0.2f, TEXT("#7a5a3a"));
		Vareta(PU(XS, 1.12f, Z + 0.035f), PU(X0 + 0.085f, 1.188f, Z), 0.2f, TEXT("#7a5a3a"));
	}
	Escrever(TEXT("SACOLAS"), PU(X0 + 0.022f, 0.905f, 6.9f), YawParede, 1.8f, PRC_TINTA, 1);
	Etiqueta(Sacola, PU(X0 + 0.024f, 0.855f, 6.9f), YawParede, 10.5f, 4.5f, false);

	// Regadores do caixote (verde e rosa de plastico, o do meio de metal): etiqueta na frente do caixote, embaixo de cada um.
	const FString ChavesRegador[3] = { ChaveAcessorio(TEXT("regador_plastico")), ChaveAcessorio(TEXT("regador_metal")), ChaveAcessorio(TEXT("regador_plastico")) };
	for (int32 k = 0; k < 3; k++)
		Etiqueta(ChavesRegador[k], PU(PRC_CAIXOTE_FRENTE_X + 0.012f, 0.375f, PRC_REGADOR_Z[k]), YawParede, 10.5f, 4.5f, false);

	// Cachepos vazios da prateleira de baixo: etiqueta pendurada na beira da prateleira.
	for (float Z : PRC_CACHEPO_Z)
		Etiqueta(ChaveAcessorio(TEXT("vaso_vazio")), PU(PRC_PRATELEIRA_FRENTE_X, PRC_PRATELEIRA_Y, Z), YawParede, 9.f, 3.6f, false);
}

// ======================= kit local =======================

UInstancedStaticMeshComponent* APrecos::Peca(int32 Forma, const TCHAR* Hex, const FString& Chave, const FVector& PosCm, const FRotator& Giro, const FVector& EscalaCubo, bool bColisao)
{
	// Um ISM por produto e cor (o cartao de mira e por componente); pecas sem produto ficam no grupo comum, sem colisao.
	const bool bMiravel = bColisao && !Chave.IsEmpty();
	UInstancedStaticMeshComponent* G = M->Grupo(M->MalhaBasica(Forma), M->Cor(Hex, 0.7f), bMiravel ? TEXT("prc:") + Chave : FString(TEXT("prc")), bMiravel, false);
	if (!G) return nullptr;
	G->AddInstance(FTransform(Giro, PosCm, EscalaCubo));
	if (bMiravel) Ligar(G, Chave);
	return G;
}

UTextRenderComponent* APrecos::Escrever(const FString& T, const FVector& PosCm, float Yaw, float TamanhoCm, const FColor& Cor, int32 Alinhamento)
{
	UTextRenderComponent* R = NewObject<UTextRenderComponent>(this);
	R->SetupAttachment(RootComponent);
	R->SetText(FText::FromString(T));
	R->SetWorldSize(TamanhoCm);
	R->SetHorizontalAlignment(Alinhamento == 0 ? EHTA_Left : (Alinhamento == 2 ? EHTA_Right : EHTA_Center));
	R->SetVerticalAlignment(EVRTA_TextCenter);
	R->SetTextRenderColor(Cor);
	R->SetRelativeLocationAndRotation(PosCm, FRotator(0.f, Yaw, 0.f));
	R->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	R->SetCastShadow(false);
	R->RegisterComponent();
	Textos.Add(R);
	return R;
}

void APrecos::Etiqueta(const FString& Chave, const FVector& CentroCm, float Yaw, float LargCm, float AltCm, bool bComNome)
{
	// Plaquinha creme (miravel: mostra o cartao do produto) e o preco escrito na frente.
	const FRotator Giro(0.f, Yaw, 0.f);
	const FVector Frente = Giro.Vector();
	Peca(0, TEXT("#fffdf5"), Chave, CentroCm, Giro, FVector(0.004f, LargCm / 100.f, AltCm / 100.f), true);
	FPrcEtiquetaFixa E;
	E.Chave = Chave;
	E.Texto = Escrever(FString(), CentroCm + Frente * 0.35f, Yaw, AltCm * 0.5f, PRC_TINTA, 1);
	EtiqFixas.Add(E);
	if (bComNome)
	{
		const int32 I = IndiceProduto(Chave);
		if (Lista.IsValidIndex(I))
			Escrever(Lista[I].Nome.ToUpper(), CentroCm + Frente * 0.35f + FVector(0.f, 0.f, AltCm * 0.5f + 1.2f), Yaw, 1.4f, PRC_TINTA, 1);
	}
}

void APrecos::Ligar(UPrimitiveComponent* Comp, const FString& Chave)
{
	if (!Comp) return;
	Miraveis.FindOrAdd(Chave).AddUnique(Comp);
	Associar(Comp, Chave);
}

// ======================= save =======================

void APrecos::SalvarEm(UFlorSave& S) const
{
	S.Precos = Tabela;
	S.Precos.Add(TEXT("_margem"), MargemPct);
}

void APrecos::CarregarDe(const UFlorSave& S)
{
	Tabela = S.Precos;
	if (const float* Mg = Tabela.Find(TEXT("_margem"))) MargemPct = *Mg;
	Tabela.Remove(TEXT("_margem"));
	bTemCopia = false;
	Mudou();
}
