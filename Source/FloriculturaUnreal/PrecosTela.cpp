// Aba "Precos" do mural digital do deposito (agente PRECOS). Desenho com o FlorUI (API_UI.md), mesmo estilo do
// GestaoTela.cpp (tablet escuro, cartoes creme, botoes com sombra). Medidas em px numa tela de 1080 linhas (x S) e
// iguais ao preview em PIL (/tmp/precos/preview.py).
#include "PrecosTela.h"
#include "Precos.h"
#include "MundoFlor.h"
#include "FlorUI.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "InputCoreTypes.h"

namespace
{
	// ---------- medidas (px a 1080p, relativas ao canto da area de conteudo) ----------
	constexpr float PRCT_PILULA_H = 42.f;
	constexpr float PRCT_CAB_Y = 56.f;                 // cabecalho das colunas
	constexpr float PRCT_LIN_Y = 86.f, PRCT_LIN_H = 54.f, PRCT_CARTAO_H = 48.f;
	constexpr float PRCT_RODAPE_Y = 588.f;             // cartoes de baixo (margem e ajuda)
	constexpr float PRCT_MARGEM_W = 860.f;
	// colunas (centro, salvo o nome)
	constexpr float PRCT_COL_ICONE = 30.f, PRCT_COL_NOME = 62.f, PRCT_NOME_W = 400.f;
	constexpr float PRCT_COL_CUSTO = 590.f;
	constexpr float PRCT_COL_MENOS = 705.f, PRCT_COL_PRECO = 820.f, PRCT_COL_MAIS = 935.f, PRCT_BOTAO_R = 18.f;
	constexpr float PRCT_COL_LUCRO = 1060.f;
	constexpr float PRCT_COL_ACEITA = 1230.f;
	constexpr float PRCT_SUG_X = 1350.f, PRCT_SUG_W = 150.f;
	// margem para todos
	constexpr float PRCT_MARGEM_PASSO = 10.f, PRCT_MARGEM_MAX = 500.f;

	FLinearColor PrctApagado() { return FlorUI::Hex(TEXT("#243a30")); }
	FLinearColor PrctTextoApagado() { return FlorUI::Hex(TEXT("#b9c9bf")); }
	FLinearColor PrctLinhaPar() { return FlorUI::Hex(TEXT("#f6ecd6")); }
	FLinearColor PrctEscuro(const FLinearColor& Cor, float K) { return FLinearColor(Cor.R * K, Cor.G * K, Cor.B * K, Cor.A); }

	/** Canvas, escala e mouse do quadro. */
	struct FPrctCtx
	{
		UCanvas* C = nullptr;
		float S = 1.f;
		float MX = -1.f, MY = -1.f;
		bool bClique = false;
		bool Sobre(float X, float Y, float W, float H) const { return MX >= X && MX <= X + W && MY >= Y && MY <= Y + H; }
	};

	float PrctTxt(UCanvas* C, const FString& T, float X, float Y, float Tam, const FLinearColor& Cor, EFlorAlinha Alinha = EFlorAlinha::Esquerda, bool bSombra = false)
	{
		return FlorUI::Texto(C, T, X, Y, Tam, Cor, Alinha, bSombra);
	}

	/** Botao com sombra 3D (mesmo do mural); true no clique. */
	bool PrctBotao(const FPrctCtx& X, float BX, float BY, float BW, float BH, const FString& T, const FLinearColor& Cor, EFlorIcone I, bool bAtivo, float Tam)
	{
		const bool bSobre = bAtivo && X.Sobre(BX, BY, BW, BH);
		const FLinearColor Fundo = !bAtivo ? FlorUI::Hex(TEXT("#3a463f")) : (bSobre ? PrctEscuro(Cor, 1.15f) : Cor);
		const float R = BH * 0.3f;
		FlorUI::RetanguloRedondo(X.C, BX, BY + 4.f * X.S, BW, BH, R, PrctEscuro(Fundo, 0.65f));
		FlorUI::RetanguloRedondo(X.C, BX, BY + (bSobre ? 1.f : 0.f) * X.S, BW, BH, R, Fundo);
		const float WT = FlorUI::Largura(X.C, T, Tam) + (I != EFlorIcone::Nenhum ? Tam * 1.5f : 0.f);
		float XX = BX + (BW - WT) * 0.5f;
		if (I != EFlorIcone::Nenhum)
		{
			FlorUI::Icone(X.C, I, XX + Tam * 0.6f, BY + BH * 0.5f, Tam * 1.25f);
			XX += Tam * 1.5f;
		}
		PrctTxt(X.C, T, XX, BY + (BH - Tam) * 0.5f - Tam * 0.05f, Tam, bAtivo ? FlorUI::Branco : FlorUI::Cinza, EFlorAlinha::Esquerda, bAtivo);
		return bSobre && X.bClique;
	}

	/** Botao redondo (- / +); true no clique. */
	bool PrctRedondo(const FPrctCtx& X, float CX, float CY, float R, const FString& T, const FLinearColor& Cor, bool bAtivo)
	{
		const bool bSobre = bAtivo && FVector2D::Distance(FVector2D(X.MX, X.MY), FVector2D(CX, CY)) <= R;
		const FLinearColor Fundo = bAtivo ? (bSobre ? PrctEscuro(Cor, 1.15f) : Cor) : FlorUI::Hex(TEXT("#d9cfb9"));
		FlorUI::Circulo(X.C, CX, CY + 3.f * X.S, R, PrctEscuro(Fundo, 0.7f), 20);
		FlorUI::Circulo(X.C, CX, CY, R, Fundo, 20);
		PrctTxt(X.C, T, CX, CY - R * 0.62f, R * 1.25f, FlorUI::Branco, EFlorAlinha::Centro);
		return bSobre && X.bClique;
	}

	/** Pilula de categoria; true no clique. */
	bool PrctPilula(const FPrctCtx& X, float PX, float PY, const FString& T, EFlorIcone I, bool bSel, float& Largura)
	{
		const float Tam = FlorUI::TAM_TEXTO * X.S, H = PRCT_PILULA_H * X.S;
		Largura = FlorUI::Largura(X.C, T, Tam) + 70.f * X.S;
		const bool bSobre = X.Sobre(PX, PY, Largura, H);
		FlorUI::RetanguloRedondo(X.C, PX, PY, Largura, H, H * 0.5f, bSel ? FlorUI::Creme : (bSobre ? PrctEscuro(PrctApagado(), 1.3f) : PrctApagado()));
		FlorUI::Icone(X.C, I, PX + 26.f * X.S, PY + H * 0.5f, 28.f * X.S);
		PrctTxt(X.C, T, PX + 46.f * X.S, PY + (H - Tam) * 0.5f, Tam, bSel ? FlorUI::Tinta : PrctTextoApagado());
		return bSobre && X.bClique;
	}

	EFlorIcone PrctIconeAceitacao(EAceitacao A)
	{
		switch (A)
		{
		case EAceitacao::Barato: return EFlorIcone::RostoFeliz;
		case EAceitacao::Caro: return EFlorIcone::RostoNeutro;
		case EAceitacao::MuitoCaro: return EFlorIcone::RostoTriste;
		default: return EFlorIcone::Check;
		}
	}
}

void FPrecosTela::Desenhar(AMundoFlor* M, UCanvas* C, float S, float X0, float Y0, float W, float H, float MX, float MY, bool bClique)
{
	APrecos* P = M ? M->Precos : nullptr;
	if (!C) return;
	if (!P)
	{
		PrctTxt(C, TEXT("Tabela de precos indisponivel"), X0, Y0, FlorUI::TAM_TITULO * S, FlorUI::Creme);
		return;
	}
	FPrctCtx X;
	X.C = C;
	X.S = S;
	X.MX = MX;
	X.MY = MY;
	X.bClique = bClique;
	UWorld* Mundo = P->GetWorld();
	const float Agora = Mundo ? Mundo->GetRealTimeSeconds() : 0.f;
	const TArray<FProdutoPreco>& Todos = P->Produtos();

	// ---------- categorias ----------
	struct FPrctAba { EFlorIcone Icone; const TCHAR* Nome; };
	const FPrctAba Abas[5] = { { EFlorIcone::Flor, TEXT("Flores") }, { EFlorIcone::Folha, TEXT("Folhagens") }, { EFlorIcone::Vaso, TEXT("Vasos") },
		{ EFlorIcone::Buque, TEXT("Buques") }, { EFlorIcone::Regador, TEXT("Loja") } };
	float PX = X0;
	for (int32 a = 0; a < 5; a++)
	{
		float WP = 0.f;
		if (PrctPilula(X, PX, Y0, Abas[a].Nome, Abas[a].Icone, P->AbaTela == a, WP) && P->AbaTela != a)
		{
			P->AbaTela = a;
			P->PaginaTela = 0;
		}
		PX += WP + 10.f * S;
	}

	// ---------- o que fazer agora (semaforo) e movimento da loja ----------
	int32 NPrejuizo = 0, NCaros = 0;
	for (const FProdutoPreco& Pr : Todos)
	{
		if (P->Lucro(Pr.Chave) < 0.f) NPrejuizo++;
		else if (P->Aceitacao(Pr.Chave) == EAceitacao::MuitoCaro) NCaros++;
	}
	EFlorSemaforo Sem = EFlorSemaforo::Bom;
	FString Passo = TEXT("Precos bons: pode vender");
	if (NPrejuizo > 0)
	{
		Sem = EFlorSemaforo::Urgente;
		Passo = FString::Printf(TEXT("%d abaixo do custo: aumente"), NPrejuizo);
	}
	else if (NCaros > 0)
	{
		Sem = EFlorSemaforo::Atencao;
		Passo = FString::Printf(TEXT("%d caros demais: clientes desistem"), NCaros);
	}
	const float Mov = P->FatorMovimento();
	const int32 MovPct = FMath::RoundToInt((Mov - 1.f) * 100.f);
	const FString TxtMov = FString::Printf(TEXT("Clientes %s%d%%"), MovPct >= 0 ? TEXT("+") : TEXT(""), MovPct);
	const float TamSelo = FlorUI::TAM_TEXTO * S;
	const float WMov = FlorUI::LarguraSelo(C, TxtMov, TamSelo, EFlorIcone::Pessoa);
	const float SeloY = Y0 + (PRCT_PILULA_H * S - TamSelo * 1.6f) * 0.5f;
	FlorUI::Selo(C, TxtMov, X0 + W - WMov, SeloY, TamSelo, MovPct >= 0 ? FlorUI::Verde : FlorUI::Coral, FlorUI::Branco, EFlorIcone::Pessoa);
	const float WPasso = FlorUI::LarguraSelo(C, Passo, TamSelo, FlorUI::IconeSemaforo(Sem));
	const FLinearColor CorPasso = FlorUI::CorSemaforo(Sem);
	FlorUI::Selo(C, Passo, X0 + W - WMov - 12.f * S - WPasso, SeloY, TamSelo, CorPasso,
		Sem == EFlorSemaforo::Atencao ? FlorUI::Tinta : FlorUI::Branco, FlorUI::IconeSemaforo(Sem));

	// ---------- linhas da aba ----------
	TArray<int32> Itens;
	for (int32 i = 0; i < Todos.Num(); i++)
		if (Todos[i].Aba == P->AbaTela) Itens.Add(i);
	const int32 PorPagina = APrecos::LinhasPorPagina;
	const int32 Paginas = FMath::Max(1, (Itens.Num() + PorPagina - 1) / PorPagina);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(P, 0))
	{
		if (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)) P->PaginaTela++;
		if (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)) P->PaginaTela--;
	}
	P->PaginaTela = FMath::Clamp(P->PaginaTela, 0, Paginas - 1);

	// Cabecalho das colunas (palavras do dia a dia) e as paginas.
	const float CabY = Y0 + PRCT_CAB_Y * S, TamCab = FlorUI::TAM_PEQUENO * S;
	PrctTxt(C, TEXT("Produto"), X0 + PRCT_COL_NOME * S, CabY, TamCab, PrctTextoApagado());
	PrctTxt(C, TEXT("Voce paga"), X0 + PRCT_COL_CUSTO * S, CabY, TamCab, PrctTextoApagado(), EFlorAlinha::Centro);
	PrctTxt(C, TEXT("Cliente paga"), X0 + PRCT_COL_PRECO * S, CabY, TamCab, PrctTextoApagado(), EFlorAlinha::Centro);
	PrctTxt(C, TEXT("Voce ganha (cada)"), X0 + PRCT_COL_LUCRO * S, CabY, TamCab, PrctTextoApagado(), EFlorAlinha::Centro);
	PrctTxt(C, TEXT("Cliente acha"), X0 + PRCT_COL_ACEITA * S, CabY, TamCab, PrctTextoApagado(), EFlorAlinha::Centro);
	if (Paginas > 1)
	{
		const float PCY = CabY + TamCab * 0.55f;
		if (PrctRedondo(X, X0 + (PRCT_SUG_X + 14.f) * S, PCY, 14.f * S, TEXT("<"), FlorUI::Verde, P->PaginaTela > 0)) P->PaginaTela--;
		PrctTxt(C, FString::Printf(TEXT("%d / %d"), P->PaginaTela + 1, Paginas), X0 + (PRCT_SUG_X + PRCT_SUG_W * 0.5f) * S, CabY, TamCab, FlorUI::Creme, EFlorAlinha::Centro);
		if (PrctRedondo(X, X0 + (PRCT_SUG_X + PRCT_SUG_W - 14.f) * S, PCY, 14.f * S, TEXT(">"), FlorUI::Verde, P->PaginaTela < Paginas - 1)) P->PaginaTela++;
	}

	const bool bPisca = !P->Destaque.IsEmpty() && Agora < P->DestaqueAte;
	for (int32 k = 0; k < PorPagina; k++)
	{
		const int32 Ind = P->PaginaTela * PorPagina + k;
		if (!Itens.IsValidIndex(Ind)) break;
		const FProdutoPreco& Pr = Todos[Itens[Ind]];
		const float RY = Y0 + (PRCT_LIN_Y + k * PRCT_LIN_H) * S, RH = PRCT_CARTAO_H * S, MeioY = RY + RH * 0.5f;
		if (bPisca && Pr.Chave == P->Destaque)
		{
			const float Pulso = 0.55f + 0.45f * FMath::Sin(Agora * 7.f);
			FlorUI::RetanguloRedondo(C, X0 - 4.f * S, RY - 4.f * S, W + 8.f * S, RH + 8.f * S, 14.f * S, FlorUI::ComAlfa(FlorUI::Amarelo, Pulso));
		}
		FlorUI::RetanguloRedondo(C, X0, RY, W, RH, 12.f * S, k % 2 == 0 ? FlorUI::Creme : PrctLinhaPar());
		// Icone e nome.
		FlorUI::Circulo(C, X0 + PRCT_COL_ICONE * S, MeioY, 19.f * S, FlorUI::ComAlfa(Pr.Cor, 0.35f), 20);
		FlorUI::Icone(C, Pr.Icone, X0 + PRCT_COL_ICONE * S, MeioY, 28.f * S);
		PrctTxt(C, FlorUI::Caber(C, Pr.Nome, FlorUI::TAM_TEXTO * S, PRCT_NOME_W * S), X0 + PRCT_COL_NOME * S, RY + 4.f * S, FlorUI::TAM_TEXTO * S, FlorUI::Tinta);
		PrctTxt(C, FlorUI::Caber(C, Pr.Sub, FlorUI::TAM_PEQUENO * S, PRCT_NOME_W * S), X0 + PRCT_COL_NOME * S, RY + 27.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza);
		// Quanto paga, preco com - / +, quanto ganha.
		const float TamT = FlorUI::TAM_TEXTO * S;
		PrctTxt(C, FlorUI::Reais(Pr.Custo), X0 + PRCT_COL_CUSTO * S, MeioY - TamT * 0.55f, TamT, FlorUI::Cinza, EFlorAlinha::Centro);
		const float Preco = P->Preco(Pr.Chave);
		if (PrctRedondo(X, X0 + PRCT_COL_MENOS * S, MeioY, PRCT_BOTAO_R * S, TEXT("-"), FlorUI::Coral, Preco > 0.5f)) P->Mexer(Pr.Chave, -1);
		const float TamP = FlorUI::TAM_TITULO * S;
		PrctTxt(C, FlorUI::Reais(Preco), X0 + PRCT_COL_PRECO * S, MeioY - TamP * 0.58f, TamP, FlorUI::Tinta, EFlorAlinha::Centro);
		if (PrctRedondo(X, X0 + PRCT_COL_MAIS * S, MeioY, PRCT_BOTAO_R * S, TEXT("+"), FlorUI::Verde, true)) P->Mexer(Pr.Chave, 1);
		const float Lu = P->Lucro(Pr.Chave);
		PrctTxt(C, FlorUI::Reais(Lu, true), X0 + PRCT_COL_LUCRO * S, MeioY - TamT * 0.55f, TamT, Lu >= 0.f ? FlorUI::Verde : FlorUI::Vermelho, EFlorAlinha::Centro);
		// O que o cliente acha (semaforo).
		const EAceitacao A = P->Aceitacao(Pr.Chave);
		const FString NomeA = Lu < 0.f ? FString(TEXT("PREJUIZO")) : FString(APrecos::NomeAceitacao(A));
		const FLinearColor CorA = Lu < 0.f ? FlorUI::Vermelho : APrecos::CorAceitacao(A);
		const EFlorIcone IconeA = Lu < 0.f ? EFlorIcone::Alerta : PrctIconeAceitacao(A);
		const float TamS = FlorUI::TAM_PEQUENO * S;
		const float WS = FlorUI::LarguraSelo(C, NomeA, TamS, IconeA);
		const bool bTintaEscura = CorA.Equals(FlorUI::Amarelo) || CorA.Equals(FlorUI::VerdeClaro);
		FlorUI::Selo(C, NomeA, X0 + PRCT_COL_ACEITA * S - WS * 0.5f, MeioY - TamS * 0.8f, TamS, CorA, bTintaEscura ? FlorUI::Tinta : FlorUI::Branco, IconeA);
		// Preco sugerido (um clique).
		const bool bDiferente = !FMath::IsNearlyEqual(Preco, Pr.Sugerido, 0.004f);
		const FString TxtSug = bDiferente ? TEXT("Sugerido ") + APrecos::TextoEtiqueta(Pr.Sugerido) : FString(TEXT("No sugerido"));
		if (PrctBotao(X, X0 + PRCT_SUG_X * S, MeioY - 17.f * S, PRCT_SUG_W * S, 34.f * S, TxtSug, FlorUI::Laranja, EFlorIcone::Nenhum, bDiferente, TamS))
		{
			P->Definir(Pr.Chave, Pr.Sugerido);
			P->Avisar(FString::Printf(TEXT("%s: preco sugerido %s"), *Pr.Nome, *FlorUI::Reais(Pr.Sugerido)));
		}
	}

	// ---------- margem para todos ----------
	const float FY = Y0 + PRCT_RODAPE_Y * S, FH = H - PRCT_RODAPE_Y * S;
	const float FW = PRCT_MARGEM_W * S;
	FlorUI::Cartao(C, X0, FY, FW, FH, FlorUI::Creme);
	FlorUI::Icone(C, EFlorIcone::Grafico, X0 + 30.f * S, FY + 26.f * S, 30.f * S);
	PrctTxt(C, TEXT("Margem para todos"), X0 + 54.f * S, FY + 12.f * S, FlorUI::TAM_TITULO * S, FlorUI::Tinta);
	PrctTxt(C, TEXT("Preco = quanto voce paga + a margem"), X0 + 300.f * S, FY + 17.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza);
	const float CY = FY + FH - 34.f * S;
	if (PrctRedondo(X, X0 + 40.f * S, CY, 18.f * S, TEXT("-"), FlorUI::Coral, P->MargemPct > 0.f)) P->MargemPct = FMath::Max(0.f, P->MargemPct - PRCT_MARGEM_PASSO);
	PrctTxt(C, FString::Printf(TEXT("+%d%%"), FMath::RoundToInt(P->MargemPct)), X0 + 110.f * S, CY - FlorUI::TAM_TITULO * S * 0.58f, FlorUI::TAM_TITULO * S, FlorUI::Tinta, EFlorAlinha::Centro);
	if (PrctRedondo(X, X0 + 180.f * S, CY, 18.f * S, TEXT("+"), FlorUI::Verde, P->MargemPct < PRCT_MARGEM_MAX)) P->MargemPct = FMath::Min(PRCT_MARGEM_MAX, P->MargemPct + PRCT_MARGEM_PASSO);
	if (PrctBotao(X, X0 + 220.f * S, CY - 22.f * S, 250.f * S, 44.f * S, TEXT("Aplicar para todos"), FlorUI::Verde, EFlorIcone::Check, true, FlorUI::TAM_TEXTO * S))
	{
		const int32 N = P->AplicarMargem(P->MargemPct, -1);
		P->Avisar(FString::Printf(TEXT("Margem +%d%% em %d precos. Errou? Clique Desfazer."), FMath::RoundToInt(P->MargemPct), N), 6.f);
	}
	if (PrctBotao(X, X0 + 486.f * S, CY - 22.f * S, 150.f * S, 44.f * S, TEXT("Desfazer"), FlorUI::Coral, EFlorIcone::Nenhum, P->PodeDesfazer(), FlorUI::TAM_TEXTO * S))
	{
		P->Desfazer();
		P->Avisar(TEXT("Voltei os precos de antes."));
	}
	// Exemplo com o primeiro item da aba: o leigo ve o efeito antes de clicar.
	if (Itens.Num() > 0)
	{
		const FProdutoPreco& Ex = Todos[Itens[0]];
		const float Depois = APrecos::Redondo(Ex.Custo * (1.f + P->MargemPct / 100.f));
		PrctTxt(C, TEXT("Exemplo:"), X0 + 654.f * S, CY - 26.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza);
		PrctTxt(C, FlorUI::Caber(C, Ex.Nome, FlorUI::TAM_PEQUENO * S, 190.f * S), X0 + 654.f * S, CY - 8.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Tinta);
		PrctTxt(C, FlorUI::Reais(Ex.Custo) + TEXT(" > ") + APrecos::TextoEtiqueta(Depois), X0 + 654.f * S, CY + 10.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Verde);
	}

	// ---------- como o cliente reage + sugerido em tudo ----------
	const float AX = X0 + FW + 16.f * S, AW = W - FW - 16.f * S;
	FlorUI::Cartao(C, AX, FY, AW, FH, FlorUI::Creme);
	FlorUI::Icone(C, EFlorIcone::Info, AX + 30.f * S, FY + 26.f * S, 30.f * S);
	PrctTxt(C, TEXT("Como o cliente reage"), AX + 54.f * S, FY + 12.f * S, FlorUI::TAM_TITULO * S, FlorUI::Tinta);
	PrctTxt(C, TEXT("Justo = preco de mercado. Mais caro: menos gente"), AX + 20.f * S, FY + 46.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Tinta);
	PrctTxt(C, TEXT("compra e o humor cai. Mais barato: vende mais e"), AX + 20.f * S, FY + 66.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Tinta);
	PrctTxt(C, TEXT("ganha menos por item."), AX + 20.f * S, FY + 86.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Tinta);
	if (PrctBotao(X, AX + AW - 214.f * S, FY + FH - 56.f * S, 196.f * S, 44.f * S, TEXT("Sugerido em tudo"), FlorUI::Laranja, EFlorIcone::Estrela, true, FlorUI::TAM_TEXTO * S))
	{
		const int32 N = P->TudoSugerido(-1);
		P->Avisar(FString::Printf(TEXT("%d precos voltaram ao sugerido. Errou? Clique Desfazer."), N), 6.f);
	}

	// ---------- aviso da tela ----------
	if (!P->Mensagem.IsEmpty() && Agora < P->MensagemAte)
	{
		const float Tam = FlorUI::TAM_TEXTO * S;
		const float WM = FlorUI::LarguraSelo(C, P->Mensagem, Tam, EFlorIcone::Info);
		FlorUI::Selo(C, P->Mensagem, X0 + (W - WM) * 0.5f, FY - 46.f * S, Tam, FlorUI::Tinta, FlorUI::Creme, EFlorIcone::Info);
	}
}
