// Mural digital de gestao do deposito (agente GESTAO): tela da parede (render target) e menu em tela cheia com as
// abas Encomendar, Financeiro, Desperdicios e Estoque. Todo o desenho usa o FlorUI (API_UI.md); as medidas sao px
// numa tela de 1080 linhas (x Escala) e batem com o preview em PIL (/tmp/gestao/scripts/mural.py).
#include "GestaoTela.h"
#include "Deposito.h"
#include "MundoFlor.h"
#include "Gestao.h"
#include "FlorUI.h"
#include "BuqueCatalogo.h"
#include "PartesMoveis.h"
#include "Assistente.h"
#include "Precos.h"
#include "PrecosTela.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Components/TextRenderComponent.h"

/** Estado de um quadro do menu: canvas, escala, mouse e canto do painel. */
struct FGesTela::FCtx
{
	UCanvas* C = nullptr;
	float S = 1.f;
	float MX = -1.f, MY = -1.f;
	bool bClique = false;
	float X0 = 0.f, Y0 = 0.f;

	bool Sobre(float X, float Y, float W, float H) const { return MX >= X && MX <= X + W && MY >= Y && MY <= Y + H; }
	bool Clicou(float X, float Y, float W, float H) const { return bClique && Sobre(X, Y, W, H); }
};

namespace
{
	// ---------- medidas do menu (px a 1080p) ----------
	constexpr float GESTEL_PW = 1560.f, GESTEL_PH = 900.f;        // painel (tablet)
	constexpr float GESTEL_MOLDURA = 14.f, GESTEL_TOPO = 76.f;
	constexpr float GESTEL_ABAS_Y = 92.f, GESTEL_ABAS_H = 58.f, GESTEL_ABA_W = 236.f, GESTEL_ABA_GAP = 14.f;
	constexpr float GESTEL_CONT_Y = 170.f, GESTEL_MARGEM = 24.f, GESTEL_GAP = 16.f;
	constexpr int32 GESTEL_MAX_PACOTES = 99;                     // mesmo limite do quadro antigo
	constexpr int32 GESTEL_DIAS = 7;
	constexpr float GESTEL_POT_MAX_W = 8000.f;                   // fundo de escala do medidor de potencia

	// ---------- tela da parede (px do render target 1024 x 640) ----------
	constexpr float GESTEL_PAREDE_H = 640.f;

	// Tons escuros do tablet (derivados da paleta: Painel opaco e verde escuro apagado).
	FLinearColor GestelFundo() { return FlorUI::Hex(TEXT("#16231d")); }
	FLinearColor GestelApagado() { return FlorUI::Hex(TEXT("#243a30")); }
	FLinearColor GestelTextoApagado() { return FlorUI::Hex(TEXT("#b9c9bf")); }
	FLinearColor GestelBorda() { return FlorUI::Hex(TEXT("#0b100d")); }
	FLinearColor GestelVerdeFraco() { return FlorUI::Hex(TEXT("#e6f4ea")); }

	FLinearColor GestelEscuro(const FLinearColor& Cor, float K) { return FLinearColor(Cor.R * K, Cor.G * K, Cor.B * K, Cor.A); }

	EFlorIcone GestelIconeCat(ECatFin Cat)
	{
		switch (Cat)
		{
		case ECatFin::VendaVasos: return EFlorIcone::Vaso;
		case ECatFin::Buques: return EFlorIcone::Buque;
		case ECatFin::Macos: return EFlorIcone::Flor;
		case ECatFin::Atacado: return EFlorIcone::Caminhao;
		case ECatFin::Encomendas: return EFlorIcone::Caixa;
		case ECatFin::Mudas: return EFlorIcone::Muda;
		case ECatFin::Agua: return EFlorIcone::Gota;
		case ECatFin::Energia: return EFlorIcone::Raio;
		case ECatFin::Salario: return EFlorIcone::Pessoa;
		case ECatFin::Frete: return EFlorIcone::Caminhao;
		case ECatFin::Construcao: return EFlorIcone::Estufa;
		case ECatFin::Aluguel: return EFlorIcone::Porta;
		case ECatFin::Impostos: return EFlorIcone::Nota;
		case ECatFin::Acessorios: return EFlorIcone::Regador;
		default: return EFlorIcone::Info;
		}
	}

	EFlorIcone GestelIconeDesp(EDesp Tipo)
	{
		switch (Tipo)
		{
		case EDesp::Flores: return EFlorIcone::Flor;
		case EDesp::Plantas: return EFlorIcone::Muda;
		case EDesp::Vasos: return EFlorIcone::Vaso;
		case EDesp::Agua: return EFlorIcone::Gota;
		default: return EFlorIcone::Raio;
		}
	}

	FLinearColor GestelCorDesp(EDesp Tipo)
	{
		switch (Tipo)
		{
		case EDesp::Flores: return FlorUI::Rosa;
		case EDesp::Plantas: return FlorUI::Verde;
		case EDesp::Vasos: return FlorUI::CorIcone(EFlorIcone::Vaso);
		case EDesp::Agua: return FlorUI::Azul;
		default: return FlorUI::Amarelo;
		}
	}

	/** "2.460" (inteiro com ponto de milhar). */
	FString GestelMilhar(float Valor)
	{
		const int32 N = FMath::RoundToInt(FMath::Abs(Valor));
		FString Dig = FString::FromInt(N);
		FString Saida;
		for (int32 i = 0; i < Dig.Len(); i++)
		{
			if (i > 0 && (Dig.Len() - i) % 3 == 0) Saida.AppendChar(TEXT('.'));
			Saida.AppendChar(Dig[i]);
		}
		return Valor < -0.5f ? TEXT("-") + Saida : Saida;
	}

	FString GestelDecimal(float Valor)
	{
		return FString::Printf(TEXT("%.1f"), Valor).Replace(TEXT("."), TEXT(","));
	}

	/** Quantidade de desperdicio no formato da unidade (kWh com decimal). */
	FString GestelQtd(EDesp Tipo, float Valor)
	{
		return Tipo == EDesp::Luz ? GestelDecimal(Valor) : GestelMilhar(Valor);
	}

	/** Largura do texto em px (float). */
	float GestelLargura(UCanvas* C, const FString& T, float Tam)
	{
		return static_cast<float>(FlorUI::Medir(C, T, Tam).X);
	}

	/** Texto sem sombra (cartao claro) ou com sombra (fundo escuro). */
	float GestelTxt(UCanvas* C, const FString& T, float X, float Y, float Tam, const FLinearColor& Cor, EFlorAlinha Alinha = EFlorAlinha::Esquerda, bool bSombra = false)
	{
		return FlorUI::Texto(C, T, X, Y, Tam, Cor, Alinha, bSombra);
	}

	/** Icone + texto na mesma linha (Y = topo, altura Tam * 1,3), sem sombra; devolve a largura. */
	float GestelIconeTexto(UCanvas* C, EFlorIcone I, const FString& T, float X, float Y, float Tam, const FLinearColor& Cor)
	{
		const float H = Tam * 1.3f;
		FlorUI::Icone(C, I, X + H * 0.5f, Y + H * 0.5f, H);
		return H + Tam * 0.3f + GestelTxt(C, T, X + H + Tam * 0.3f, Y + (H - Tam) * 0.5f, Tam, Cor);
	}

	/** Arco de anel de A0 a A1 (radianos; 0 = direita, cresce no sentido horario da tela). */
	void GestelArco(UCanvas* C, float CX, float CY, float R0, float R1, float A0, float A1, const FLinearColor& Cor)
	{
		const int32 N = FMath::Max(2, FMath::CeilToInt(FMath::Abs(A1 - A0) / (2.f * UE_PI) * 72.f));
		for (int32 i = 0; i < N; i++)
		{
			const float B0 = A0 + (A1 - A0) * i / N, B1 = A0 + (A1 - A0) * (i + 1) / N;
			const FVector2D D0(FMath::Cos(B0), FMath::Sin(B0)), D1(FMath::Cos(B1), FMath::Sin(B1));
			const FVector2D Cen(CX, CY);
			FlorUI::Triangulo(C, Cen + D0 * R0, Cen + D0 * R1, Cen + D1 * R1, Cor);
			FlorUI::Triangulo(C, Cen + D0 * R0, Cen + D1 * R1, Cen + D1 * R0, Cor);
		}
	}

	/** Desenho do item do catalogo na cor dele: flor (petalas), folhagem (raminho), papel (folha dobrada) ou fita (laco). */
	void GestelGlifo(UCanvas* C, const FItemBuque& It, float CX, float CY, float T)
	{
		const FLinearColor Cor = FlorUI::Hex(It.CorHex);
		const FLinearColor Borda = GestelEscuro(Cor, 0.7f);
		const float R = T * 0.5f;
		switch (It.Cat)
		{
		case ECatBuque::Flor:
		{
			const FString Forma(It.Forma);
			const int32 N = (Forma == TEXT("crisantemo") || Forma == TEXT("gerbera") || Forma == TEXT("girassol")) ? 6 : 5;
			for (int32 k = 0; k < N; k++)
			{
				const float A = -0.5f * UE_PI + k * 2.f * UE_PI / N;
				const float PX = CX + FMath::Cos(A) * R * 0.48f, PY = CY + FMath::Sin(A) * R * 0.48f;
				FlorUI::Circulo(C, PX, PY, R * 0.44f, Borda, 14);
				FlorUI::Circulo(C, PX, PY, R * 0.38f, Cor, 14);
			}
			FlorUI::Circulo(C, CX, CY, R * 0.28f, Forma == TEXT("girassol") ? FlorUI::Hex(TEXT("#5a3a12")) : FlorUI::Amarelo, 12);
			return;
		}
		case ECatBuque::Folhagem:
		{
			FlorUI::Linha(C, FVector2D(CX, CY + R * 0.95f), FVector2D(CX, CY - R * 0.8f), FMath::Max(2.f, R * 0.08f), GestelEscuro(Cor, 0.6f));
			for (int32 k = 0; k < 3; k++)
			{
				const float YY = CY - R * 0.55f + k * R * 0.5f;
				FlorUI::Circulo(C, CX - R * 0.36f, YY, R * 0.3f, Cor, 12);
				FlorUI::Circulo(C, CX + R * 0.36f, YY - R * 0.15f, R * 0.3f, Cor, 12);
			}
			return;
		}
		case ECatBuque::Embrulho:
		{
			FlorUI::RetanguloRedondo(C, CX - R * 0.8f, CY - R * 0.85f, R * 1.6f, R * 1.7f, R * 0.12f, Borda);
			FlorUI::RetanguloRedondo(C, CX - R * 0.72f, CY - R * 0.77f, R * 1.44f, R * 1.54f, R * 0.1f, Cor);
			FlorUI::Triangulo(C, FVector2D(CX + R * 0.72f, CY + R * 0.25f), FVector2D(CX + R * 0.72f, CY + R * 0.77f), FVector2D(CX + R * 0.2f, CY + R * 0.77f), GestelEscuro(Cor, 0.8f));
			return;
		}
		default:
		{
			FlorUI::Triangulo(C, FVector2D(CX, CY), FVector2D(CX - R * 0.95f, CY - R * 0.6f), FVector2D(CX - R * 0.95f, CY + R * 0.6f), Cor);
			FlorUI::Triangulo(C, FVector2D(CX, CY), FVector2D(CX + R * 0.95f, CY - R * 0.6f), FVector2D(CX + R * 0.95f, CY + R * 0.6f), Cor);
			FlorUI::Linha(C, FVector2D(CX - R * 0.1f, CY + R * 0.1f), FVector2D(CX - R * 0.5f, CY + R * 0.95f), FMath::Max(2.f, R * 0.22f), Cor);
			FlorUI::Linha(C, FVector2D(CX + R * 0.1f, CY + R * 0.1f), FVector2D(CX + R * 0.5f, CY + R * 0.95f), FMath::Max(2.f, R * 0.22f), Cor);
			FlorUI::Circulo(C, CX, CY, R * 0.22f, Borda, 10);
			return;
		}
		}
	}

	/** Botao com sombra 3D; devolve true no clique. */
	bool GestelBotao(const FGesTela::FCtx& X, float BX, float BY, float BW, float BH, const FString& T, const FLinearColor& Cor, EFlorIcone I, bool bAtivo, float Tam)
	{
		const bool bSobre = bAtivo && X.Sobre(BX, BY, BW, BH);
		const FLinearColor Fundo = !bAtivo ? FlorUI::Hex(TEXT("#3a463f")) : (bSobre ? GestelEscuro(Cor, 1.15f) : Cor);
		const float R = BH * 0.3f;
		FlorUI::RetanguloRedondo(X.C, BX, BY + 4.f * X.S, BW, BH, R, GestelEscuro(Fundo, 0.65f));
		FlorUI::RetanguloRedondo(X.C, BX, BY + (bSobre ? 1.f : 0.f) * X.S, BW, BH, R, Fundo);
		const float WT = GestelLargura(X.C, T, Tam) + (I != EFlorIcone::Nenhum ? Tam * 1.5f : 0.f);
		float XX = BX + (BW - WT) * 0.5f;
		if (I != EFlorIcone::Nenhum)
		{
			FlorUI::Icone(X.C, I, XX + Tam * 0.6f, BY + BH * 0.5f, Tam * 1.25f);
			XX += Tam * 1.5f;
		}
		GestelTxt(X.C, T, XX, BY + (BH - Tam) * 0.5f - Tam * 0.05f, Tam, bAtivo ? FlorUI::Branco : FlorUI::Cinza, EFlorAlinha::Esquerda, bAtivo);
		return bAtivo && X.bClique && X.Sobre(BX, BY, BW, BH);
	}

	/** Botao redondo (- / +); devolve true no clique. */
	bool GestelRedondo(const FGesTela::FCtx& X, float CX, float CY, float R, const FString& T, const FLinearColor& Cor, bool bAtivo)
	{
		const bool bSobre = bAtivo && FVector2D::Distance(FVector2D(X.MX, X.MY), FVector2D(CX, CY)) <= R;
		const FLinearColor Fundo = bAtivo ? (bSobre ? GestelEscuro(Cor, 1.15f) : Cor) : FlorUI::Hex(TEXT("#d9cfb9"));
		FlorUI::Circulo(X.C, CX, CY + 3.f * X.S, R, GestelEscuro(Fundo, 0.7f), 20);
		FlorUI::Circulo(X.C, CX, CY, R, Fundo, 20);
		GestelTxt(X.C, T, CX, CY - R * 0.62f, R * 1.25f, FlorUI::Branco, EFlorAlinha::Centro);
		return bSobre && X.bClique;
	}

	/** Pilula de filtro (categoria, periodo); devolve true no clique. */
	bool GestelPilula(const FGesTela::FCtx& X, float PX, float PY, const FString& T, EFlorIcone I, bool bSel, float& Largura)
	{
		const float Tam = FlorUI::TAM_TEXTO * X.S, H = 42.f * X.S;
		Largura = GestelLargura(X.C, T, Tam) + (I != EFlorIcone::Nenhum ? 70.f : 40.f) * X.S;
		const bool bSobre = X.Sobre(PX, PY, Largura, H);
		FlorUI::RetanguloRedondo(X.C, PX, PY, Largura, H, H * 0.5f, bSel ? FlorUI::Creme : (bSobre ? GestelEscuro(GestelApagado(), 1.3f) : GestelApagado()));
		float XT = PX + 20.f * X.S;
		if (I != EFlorIcone::Nenhum)
		{
			FlorUI::Icone(X.C, I, PX + 26.f * X.S, PY + H * 0.5f, 28.f * X.S);
			XT = PX + 46.f * X.S;
		}
		GestelTxt(X.C, T, XT, PY + (H - Tam) * 0.5f, Tam, bSel ? FlorUI::Tinta : GestelTextoApagado());
		return X.bClique && bSobre;
	}

	/** Titulo de cartao: icone + texto. */
	void GestelTitulo(UCanvas* C, EFlorIcone I, const FString& T, float X, float Y, float S)
	{
		FlorUI::Icone(C, I, X + 34.f * S, Y + 30.f * S, 36.f * S);
		GestelTxt(C, T, X + 62.f * S, Y + 16.f * S, FlorUI::TAM_TITULO * S, FlorUI::Tinta);
	}
}

// ======================= ADeposito: mural (ligacao) =======================

void ADeposito::DesenharQuadro(AHUD* Hud, UCanvas* Canvas)
{
	FGesTela::DesenharMenu(*this, Hud, Canvas);
}

void ADeposito::AbrirMural(int32 AbaDoMural)
{
	AbaMural = FMath::Clamp(AbaDoMural, 0, 4);   // 4 = Precos (agente PRECOS)
	AbrirQuadro(-1);
}

bool ADeposito::CamaraAberta() const
{
	return PartesDep && PortaCamara != INDEX_NONE && PartesDep->EstaAberta(PortaCamara);
}

void ADeposito::AtualizarTextoQuadro()
{
	if (!M) return;
	// So redesenha a tela (ou troca o texto 3D) quando o que ela mostra muda; o relogio da tela anda de 5 em 5 minutos.
	const UGestao* G = M->Gestao;
	const float Fat = G ? UGestao::Entradas(G->Hoje()) : 0.f;
	const int32 NAlertas = G ? G->Alertas() : 0;
	const FString Chave = FString::Printf(TEXT("%d|%d|%d|%d|%d"), FMath::RoundToInt(M->SaldoAtual()), FMath::RoundToInt(Fat), NAlertas,
		Pendentes.Num(), M->MinutoAbsoluto() / 5);
	if (Chave == ChaveMural) return;
	ChaveMural = Chave;
	if (TelaMural)
	{
		TelaMural->Redesenhar();
		return;
	}
	if (TextoQuadro) TextoQuadro->SetText(FText::FromString(FlorUI::ReaisCurto(M->SaldoAtual())));
	if (TextoQuadro2) TextoQuadro2->SetText(FText::FromString(TEXT("+") + FlorUI::ReaisCurto(Fat)));
	if (TextoQuadro3) TextoQuadro3->SetText(FText::FromString(FString::FromInt(NAlertas)));
}

// ======================= tela da parede =======================

void FGesTela::DesenharParede(ADeposito& D, UCanvas* Canvas, float W, float H)
{
	if (!Canvas || !D.M) return;
	AMundoFlor* M = D.M;
	const UGestao* G = M->Gestao;
	const float S = H / GESTEL_PAREDE_H;
	FlorUI::Retangulo(Canvas, 0.f, 0.f, W, H, GestelFundo());
	// Cabecalho: marca e relogio.
	FlorUI::Retangulo(Canvas, 0.f, 0.f, W, 86.f * S, FlorUI::VerdeEscuro);
	FlorUI::Circulo(Canvas, 52.f * S, 43.f * S, 30.f * S, FlorUI::Creme);
	FlorUI::Icone(Canvas, EFlorIcone::Grafico, 52.f * S, 43.f * S, 42.f * S);
	FlorUI::Texto(Canvas, TEXT("GESTAO"), 96.f * S, 22.f * S, 42.f * S, FlorUI::Creme);
	const FString Hora = FlorUI::Hora(M->MinutoAbsoluto() % 1440);
	const float WH = GestelLargura(Canvas, Hora, 40.f * S);
	FlorUI::Texto(Canvas, Hora, W - 28.f * S, 22.f * S, 40.f * S, FlorUI::Creme, EFlorAlinha::Direita);
	FlorUI::Icone(Canvas, EFlorIcone::Relogio, W - 28.f * S - WH - 30.f * S, 43.f * S, 40.f * S);

	// Tres numeros grandes: saldo, faturamento de hoje e alertas.
	const float Saldo = M->SaldoAtual();
	const float Fat = G ? UGestao::Entradas(G->Hoje()) : 0.f;
	const int32 NAlertas = G ? G->Alertas() : 0;
	const float Gap = 28.f * S, TY = 112.f * S, TH = 392.f * S;
	const float TW = (W - 4.f * Gap) / 3.f;
	struct FGestelBloco { EFlorIcone Icone; FLinearColor Cor; FString Numero; FLinearColor CorNumero; const TCHAR* Rotulo; };
	const FGestelBloco Blocos[3] = {
		{ EFlorIcone::Moeda, FlorUI::Amarelo, FlorUI::ReaisCurto(Saldo), Saldo < 0.f ? FlorUI::Vermelho : FlorUI::Tinta, TEXT("Saldo") },
		{ EFlorIcone::Faturamento, FlorUI::Verde, TEXT("+") + FlorUI::ReaisCurto(Fat), FlorUI::Verde, TEXT("Hoje") },
		{ NAlertas > 0 ? EFlorIcone::Alerta : EFlorIcone::Check, NAlertas > 0 ? FlorUI::Coral : FlorUI::Verde, FString::FromInt(NAlertas),
			NAlertas > 0 ? FlorUI::Coral : FlorUI::Verde, TEXT("Alertas") },
	};
	for (int32 k = 0; k < 3; k++)
	{
		const FGestelBloco& B = Blocos[k];
		const float BX = Gap + k * (TW + Gap);
		FlorUI::RetanguloRedondo(Canvas, BX, TY, TW, TH, 22.f * S, FlorUI::Creme);
		FlorUI::Circulo(Canvas, BX + TW * 0.5f, TY + 104.f * S, 66.f * S, FlorUI::ComAlfa(B.Cor, 0.22f), 32);
		FlorUI::Icone(Canvas, B.Icone, BX + TW * 0.5f, TY + 104.f * S, 92.f * S);
		const float TamNum = FMath::Min(76.f * S, 76.f * S * (TW - 24.f * S) / FMath::Max(1.f, GestelLargura(Canvas, B.Numero, 76.f * S)));
		FlorUI::Texto(Canvas, B.Numero, BX + TW * 0.5f, TY + 238.f * S - TamNum * 0.5f, TamNum, B.CorNumero, EFlorAlinha::Centro, false);
		FlorUI::Texto(Canvas, B.Rotulo, BX + TW * 0.5f, TY + 312.f * S, 36.f * S, FlorUI::Cinza, EFlorAlinha::Centro, false);
	}
	// Rodape: encomendas a caminho e a tecla.
	const int32 NCaminho = D.Pendentes.Num();
	const FString Caminho = NCaminho > 0 ? FString::Printf(TEXT("%d a caminho"), NCaminho) : FString(TEXT("Nada a caminho"));
	FlorUI::Icone(Canvas, EFlorIcone::Caminhao, Gap + 26.f * S, 572.f * S, 48.f * S);
	FlorUI::Texto(Canvas, Caminho, Gap + 62.f * S, 552.f * S, 38.f * S, FlorUI::Creme);
	const float WA = GestelLargura(Canvas, TEXT("Abrir"), 36.f * S) + 36.f * S * 2.f;
	FlorUI::Acao(Canvas, TEXT("E"), TEXT("Abrir"), W - Gap - WA - 12.f * S, 546.f * S, 36.f * S, FlorUI::Creme);
}

FString FGesTela::Dica(const ADeposito& D)
{
	if (!D.M) return FString();
	const UGestao* G = D.M->Gestao;
	const int32 NAlertas = G ? G->Alertas() : 0;
	FFlorCartao Cartao;
	Cartao.Titulo(EFlorIcone::Grafico, TEXT("Mural de gestao"))
		.Valor(EFlorIcone::Moeda, FlorUI::Reais(D.M->SaldoAtual()))
		.Valor(EFlorIcone::Faturamento, FlorUI::Reais(G ? UGestao::Entradas(G->Hoje()) : 0.f, true), FlorUI::Verde);
	if (NAlertas > 0) Cartao.Selo(FString::Printf(TEXT("%d alertas"), NAlertas), FlorUI::Coral, EFlorIcone::Alerta);
	if (D.Pendentes.Num() > 0) Cartao.Valor(EFlorIcone::Caminhao, FString::Printf(TEXT("%d a caminho"), D.Pendentes.Num()));
	Cartao.Tecla(TEXT("E"), TEXT("Abrir"));
	return Cartao.ToString();
}

// ======================= menu em tela cheia =======================

void FGesTela::DesenharMenu(ADeposito& D, AHUD* Hud, UCanvas* Canvas)
{
	if (!Hud || !Canvas || !D.M) return;
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	if (D.Carrinho.Num() != Catalogo.Num()) D.Carrinho.Init(0, Catalogo.Num());

	// Mouse: posicao e clique (borda de subida do botao esquerdo).
	FCtx X;
	X.C = Canvas;
	X.S = FlorUI::Escala(Canvas);
	if (APlayerController* PC = Hud->GetOwningPlayerController())
	{
		PC->GetMousePosition(X.MX, X.MY);
		const bool bBotao = PC->IsInputKeyDown(EKeys::LeftMouseButton);
		X.bClique = bBotao && !D.bMouseAntes;
		D.bMouseAntes = bBotao;
	}
	const float S = X.S;
	const float CW = Canvas->ClipX, CH = Canvas->ClipY;
	// Em telas estreitas (4:3) o painel encolhe para caber.
	const float Encaixe = FMath::Min(1.f, (CW - 40.f) / ((GESTEL_PW + 2.f * GESTEL_MOLDURA) * S));
	X.S = S * Encaixe;
	X.X0 = (CW - GESTEL_PW * X.S) * 0.5f;
	X.Y0 = (CH - GESTEL_PH * X.S) * 0.5f;

	if (Moldura(D, X)) return;   // fechou
	switch (D.AbaMural)
	{
	case 1: AbaFinanceiro(D, X); break;
	case 2: AbaDesperdicio(D, X); break;
	case 3: AbaEstoque(D, X); break;
	case 4:   // tabela de precos do jogador (PrecosTela.cpp, agente PRECOS)
		FPrecosTela::Desenhar(D.M, X.C, X.S, X.X0 + GESTEL_MARGEM * X.S, X.Y0 + GESTEL_CONT_Y * X.S, (GESTEL_PW - 2.f * GESTEL_MARGEM) * X.S,
			(GESTEL_PH - GESTEL_CONT_Y - GESTEL_MARGEM) * X.S, X.MX, X.MY, X.bClique);
		break;
	default: AbaEncomendar(D, X); break;
	}
	// Aviso da tela (pedido feito, saldo insuficiente...).
	UWorld* Mundo = D.GetWorld();
	if (!D.Mensagem.IsEmpty() && Mundo && Mundo->GetTimeSeconds() < D.MensagemAte)
	{
		const float Tam = FlorUI::TAM_TEXTO * X.S;
		const float WM = FlorUI::LarguraSelo(Canvas, D.Mensagem, Tam, EFlorIcone::Info);
		FlorUI::Selo(Canvas, D.Mensagem, (CW - WM) * 0.5f, X.Y0 + (GESTEL_PH - 54.f) * X.S, Tam, FlorUI::Tinta, FlorUI::Creme, EFlorIcone::Info);
	}
	// Cursor desenhado por cima (o do sistema pode nao aparecer em tela cheia).
	if (X.MX >= 0.f && X.MY >= 0.f)
	{
		FlorUI::Triangulo(Canvas, FVector2D(X.MX, X.MY), FVector2D(X.MX, X.MY + 24.f * S), FVector2D(X.MX + 17.f * S, X.MY + 17.f * S), FlorUI::Tinta);
		FlorUI::Triangulo(Canvas, FVector2D(X.MX + 2.f * S, X.MY + 5.f * S), FVector2D(X.MX + 2.f * S, X.MY + 19.f * S), FVector2D(X.MX + 13.f * S, X.MY + 15.f * S), FlorUI::Branco);
	}
}

bool FGesTela::Moldura(ADeposito& D, const FCtx& X)
{
	UCanvas* C = X.C;
	const float S = X.S, X0 = X.X0, Y0 = X.Y0;
	AMundoFlor* M = D.M;
	FlorUI::Retangulo(C, 0.f, 0.f, C->ClipX, C->ClipY, FLinearColor(0.f, 0.f, 0.f, 0.55f));
	FlorUI::RetanguloRedondo(C, X0 - GESTEL_MOLDURA * S, Y0 - GESTEL_MOLDURA * S, (GESTEL_PW + 2.f * GESTEL_MOLDURA) * S, (GESTEL_PH + 2.f * GESTEL_MOLDURA) * S, 34.f * S, GestelBorda());
	FlorUI::RetanguloRedondo(C, X0, Y0, GESTEL_PW * S, GESTEL_PH * S, 24.f * S, GestelFundo());
	// Cabecalho: marca, saldo, dia e hora, fechar.
	FlorUI::RetanguloRedondo(C, X0, Y0, GESTEL_PW * S, GESTEL_TOPO * S, 24.f * S, FlorUI::VerdeEscuro);
	FlorUI::Retangulo(C, X0, Y0 + (GESTEL_TOPO - 24.f) * S, GESTEL_PW * S, 24.f * S, FlorUI::VerdeEscuro);
	FlorUI::Circulo(C, X0 + 52.f * S, Y0 + 38.f * S, 26.f * S, FlorUI::Creme);
	FlorUI::Icone(C, EFlorIcone::Grafico, X0 + 52.f * S, Y0 + 38.f * S, 34.f * S);
	FlorUI::Texto(C, TEXT("GESTAO"), X0 + 92.f * S, Y0 + 20.f * S, FlorUI::TAM_TITULO * 1.4f * S, FlorUI::Creme);
	const int32 Min = M->MinutoAbsoluto();
	const FString Quando = FString::Printf(TEXT("Dia %d  %s"), Min / 1440 + 1, *FlorUI::Hora(Min % 1440));
	const float XS = X0 + (GESTEL_PW - 90.f) * S;
	const float WQ = FlorUI::LarguraSelo(C, Quando, FlorUI::TAM_TEXTO * S, EFlorIcone::Relogio);
	FlorUI::Selo(C, Quando, XS - WQ, Y0 + 22.f * S, FlorUI::TAM_TEXTO * S, GestelFundo(), FlorUI::Creme, EFlorIcone::Relogio);
	const FString Saldo = FlorUI::Reais(M->SaldoAtual());
	const float WS = FlorUI::LarguraSelo(C, Saldo, FlorUI::TAM_TITULO * S, EFlorIcone::Moeda);
	FlorUI::Selo(C, Saldo, XS - WQ - 16.f * S - WS, Y0 + 15.f * S, FlorUI::TAM_TITULO * S, GestelFundo(), M->SaldoAtual() < 0.f ? FlorUI::Coral : FlorUI::Amarelo, EFlorIcone::Moeda);
	if (GestelRedondo(X, X0 + (GESTEL_PW - 44.f) * S, Y0 + 38.f * S, 22.f * S, TEXT("x"), FlorUI::Coral, true))
	{
		D.FecharQuadro();
		return true;
	}

	// Abas com selo: pacotes no carrinho (Encomendar) e alertas (Estoque).
	int32 NoCarrinho = 0;
	for (int32 Q : D.Carrinho) NoCarrinho += Q;
	const UGestao* G = M->Gestao;
	const int32 NAlertas = G ? G->Alertas() : 0;
	struct FGestelAba { EFlorIcone Icone; const TCHAR* Nome; int32 Selo; };
	const FGestelAba Abas[5] = {
		{ EFlorIcone::Carrinho, TEXT("Encomendar"), NoCarrinho }, { EFlorIcone::Grafico, TEXT("Financeiro"), 0 },
		{ EFlorIcone::Lixeira, TEXT("Desperdicio"), 0 }, { EFlorIcone::Caixa, TEXT("Estoque"), NAlertas },
		{ EFlorIcone::Moeda, TEXT("Precos"), M->Precos ? M->Precos->Problemas() : 0 },   // agente PRECOS
	};
	for (int32 i = 0; i < 5; i++)
	{
		const float AX = X0 + (GESTEL_MARGEM + i * (GESTEL_ABA_W + GESTEL_ABA_GAP)) * S, AY = Y0 + GESTEL_ABAS_Y * S;
		const float AW = GESTEL_ABA_W * S, AH = GESTEL_ABAS_H * S;
		const bool bAtiva = D.AbaMural == i;
		const bool bSobre = X.Sobre(AX, AY, AW, AH);
		FlorUI::RetanguloRedondo(C, AX, AY, AW, AH, 16.f * S, bAtiva ? FlorUI::Verde : (bSobre ? GestelEscuro(GestelApagado(), 1.3f) : GestelApagado()));
		if (bAtiva) FlorUI::Retangulo(C, AX + 20.f * S, AY + AH - 5.f * S, AW - 40.f * S, 5.f * S, FlorUI::Amarelo);
		FlorUI::Icone(C, Abas[i].Icone, AX + 36.f * S, AY + AH * 0.5f, 34.f * S);
		FlorUI::Texto(C, Abas[i].Nome, AX + 62.f * S, AY + (AH - FlorUI::TAM_TITULO * S) * 0.5f, FlorUI::TAM_TITULO * S, bAtiva ? FlorUI::Branco : GestelTextoApagado(), EFlorAlinha::Esquerda, bAtiva);
		if (Abas[i].Selo > 0)
		{
			FlorUI::Circulo(C, AX + AW - 10.f * S, AY + 6.f * S, 15.f * S, i >= 3 ? FlorUI::Coral : FlorUI::Amarelo, 20);
			GestelTxt(C, FString::FromInt(Abas[i].Selo), AX + AW - 10.f * S, AY - 4.f * S, FlorUI::TAM_PEQUENO * 1.2f * S, i >= 3 ? FlorUI::Branco : FlorUI::Tinta, EFlorAlinha::Centro);
		}
		if (X.bClique && bSobre) D.AbaMural = i;
	}
	return false;
}

// ======================= aba Encomendar =======================

void FGesTela::AbaEncomendar(ADeposito& D, const FCtx& X)
{
	UCanvas* C = X.C;
	const float S = X.S;
	AMundoFlor* M = D.M;
	const UGestao* G = M->Gestao;
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	const float CX = X.X0 + GESTEL_MARGEM * S, CY = X.Y0 + GESTEL_CONT_Y * S;
	const float CWid = (GESTEL_PW - 2.f * GESTEL_MARGEM) * S, CHei = (GESTEL_PH - GESTEL_CONT_Y - GESTEL_MARGEM) * S;
	const float RW = 440.f * S, GW = CWid - RW - 20.f * S;

	// Categorias do catalogo.
	struct FGestelCat { EFlorIcone Icone; const TCHAR* Nome; };
	const FGestelCat Cats[4] = { { EFlorIcone::Flor, TEXT("Flores") }, { EFlorIcone::Folha, TEXT("Folhagens") }, { EFlorIcone::Caixa, TEXT("Embrulho") }, { EFlorIcone::Buque, TEXT("Fitas") } };
	float PX = CX;
	for (int32 a = 0; a < 4; a++)
	{
		float WP = 0.f;
		if (GestelPilula(X, PX, CY, Cats[a].Nome, Cats[a].Icone, D.Aba == a, WP)) D.Aba = a;
		PX += WP + 10.f * S;
	}

	// Grade de cartoes do catalogo (5 x 3).
	const int32 Cols = 5, Linhas = 3;
	const float GY = CY + 58.f * S, Esp = 12.f * S;
	const float CartW = (GW - (Cols - 1) * Esp) / Cols, CartH = (CHei - 58.f * S - (Linhas - 1) * Esp) / Linhas;
	int32 N = 0;
	for (int32 i = 0; i < Catalogo.Num() && i < D.Carrinho.Num(); i++)
	{
		const FItemBuque& It = Catalogo[i];
		if (static_cast<int32>(It.Cat) != D.Aba || N >= Cols * Linhas) continue;
		const float KX = CX + (N % Cols) * (CartW + Esp), KY = GY + (N / Cols) * (CartH + Esp);
		N++;
		const int32 Q = D.Carrinho[i];
		FlorUI::Cartao(C, KX, KY, CartW, CartH, FlorUI::Creme, Q > 0 ? FlorUI::Verde : FLinearColor::Transparent, 14.f);
		GestelGlifo(C, It, KX + CartW * 0.5f, KY + 52.f * S, 66.f * S);
		const int32 Est = M->Estoque(It.Id);
		const FLinearColor CorEst = Est <= 0 ? FlorUI::Vermelho : (Est < It.Pacote ? FlorUI::Laranja : FlorUI::VerdeEscuro);
		FlorUI::Selo(C, FString::FromInt(Est), KX + 8.f * S, KY + 8.f * S, FlorUI::TAM_PEQUENO * S, CorEst, FlorUI::Branco, EFlorIcone::Caixa);
		if (It.bRefrigerado && Est > 0 && G)
		{
			const float Fr = G->Frescor(It.Id);
			FlorUI::Barra(C, KX + CartW - 46.f * S, KY + 14.f * S, 36.f * S, 9.f * S, Fr, FlorUI::CorNivel(Fr), FlorUI::CremeEscuro);
		}
		GestelTxt(C, FlorUI::Caber(C, It.Nome, FlorUI::TAM_PEQUENO * S, CartW - 16.f * S), KX + CartW * 0.5f, KY + 92.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Tinta, EFlorAlinha::Centro);
		const FString Preco = FString::Printf(TEXT("%s / %d"), *FlorUI::Reais(It.Custo * It.Pacote), It.Pacote);
		const float WPr = GestelLargura(C, Preco, FlorUI::TAM_PEQUENO * S) + FlorUI::TAM_PEQUENO * 1.6f * S;
		GestelIconeTexto(C, EFlorIcone::Moeda, Preco, KX + (CartW - WPr) * 0.5f, KY + 114.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza);
		const float BY = KY + CartH - 30.f * S;
		if (GestelRedondo(X, KX + 30.f * S, BY, 18.f * S, TEXT("-"), FlorUI::Coral, Q > 0)) D.Carrinho[i] = FMath::Max(0, Q - 1);
		GestelTxt(C, FString::FromInt(D.Carrinho[i]), KX + CartW * 0.5f, BY - FlorUI::TAM_TITULO * 0.55f * S, FlorUI::TAM_TITULO * 1.1f * S, Q > 0 ? FlorUI::Tinta : FlorUI::Cinza, EFlorAlinha::Centro);
		if (GestelRedondo(X, KX + CartW - 30.f * S, BY, 18.f * S, TEXT("+"), FlorUI::Verde, D.Carrinho[i] < GESTEL_MAX_PACOTES)) D.Carrinho[i]++;
	}

	// Pedido: mercadoria, entrega normal ou expressa, total e PEDIR.
	int32 Pacotes = 0;
	const float Mercadoria = D.ValorCarrinho(&Pacotes);
	const float RX = CX + GW + 20.f * S;
	FlorUI::Cartao(C, RX, CY, RW, 430.f * S, FlorUI::Creme);
	GestelTitulo(C, EFlorIcone::Carrinho, TEXT("Pedido"), RX, CY, S);
	const FString TPac = FString::Printf(TEXT("%d pacotes"), Pacotes);
	FlorUI::Selo(C, TPac, RX + RW - 16.f * S - FlorUI::LarguraSelo(C, TPac, FlorUI::TAM_PEQUENO * S, EFlorIcone::Caixa), CY + 18.f * S, FlorUI::TAM_PEQUENO * S,
		Pacotes > 0 ? FlorUI::Verde : FlorUI::Cinza, FlorUI::Branco, EFlorIcone::Caixa);
	GestelTxt(C, TEXT("Mercadoria"), RX + 20.f * S, CY + 66.f * S, FlorUI::TAM_TEXTO * S, FlorUI::Cinza);
	GestelTxt(C, FlorUI::Reais(Mercadoria), RX + RW - 20.f * S, CY + 66.f * S, FlorUI::TAM_TEXTO * S, FlorUI::Tinta, EFlorAlinha::Direita);
	const float OW = (RW - 52.f * S) * 0.5f, OY = CY + 100.f * S, OH = 120.f * S;
	for (int32 k = 0; k < 2; k++)
	{
		const bool bExp = k == 1;
		const float OX = RX + 20.f * S + k * (OW + 12.f * S);
		const bool bSel = D.bExpressaSel == bExp;
		FlorUI::RetanguloRedondo(C, OX, OY, OW, OH, 14.f * S, bSel ? FlorUI::Verde : (X.Sobre(OX, OY, OW, OH) ? FlorUI::Cinza : FlorUI::CremeEscuro));
		FlorUI::RetanguloRedondo(C, OX + 3.f * S, OY + 3.f * S, OW - 6.f * S, OH - 6.f * S, 12.f * S, bSel ? GestelVerdeFraco() : FlorUI::Creme);
		FlorUI::Icone(C, bExp ? EFlorIcone::Velocidade : EFlorIcone::Caminhao, OX + 30.f * S, OY + 30.f * S, 34.f * S);
		GestelTxt(C, bExp ? TEXT("Expressa") : TEXT("Normal"), OX + 54.f * S, OY + 18.f * S, FlorUI::TAM_TEXTO * S, FlorUI::Tinta);
		GestelTxt(C, FlorUI::Reais(D.FreteDe(bExp, Mercadoria), true), OX + 16.f * S, OY + 56.f * S, FlorUI::TAM_TEXTO * S, bExp ? FlorUI::Coral : FlorUI::Tinta);
		GestelIconeTexto(C, EFlorIcone::Relogio, D.TextoChegada(D.MinutoDeChegada(bExp)), OX + 12.f * S, OY + 84.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza);
		if (bSel) FlorUI::Icone(C, EFlorIcone::Check, OX + OW - 18.f * S, OY + 18.f * S, 22.f * S);
		if (X.Clicou(OX, OY, OW, OH)) D.bExpressaSel = bExp;
	}
	const float Total = Mercadoria + D.FreteDe(D.bExpressaSel, Mercadoria);
	GestelTxt(C, TEXT("Total"), RX + 20.f * S, CY + 244.f * S, FlorUI::TAM_TEXTO * S, FlorUI::Cinza);
	GestelTxt(C, FlorUI::Reais(Pacotes > 0 ? Total : 0.f), RX + RW - 20.f * S, CY + 236.f * S, FlorUI::TAM_NUMERO * 1.3f * S,
		Total > M->SaldoAtual() ? FlorUI::Vermelho : FlorUI::VerdeEscuro, EFlorAlinha::Direita);
	if (GestelBotao(X, RX + 20.f * S, CY + 296.f * S, RW - 40.f * S, 64.f * S, TEXT("PEDIR"), FlorUI::Verde, EFlorIcone::Check, Pacotes > 0, FlorUI::TAM_TITULO * 1.1f * S))
		D.Confirmar(D.bExpressaSel);
	if (GestelBotao(X, RX + 20.f * S, CY + 372.f * S, 150.f * S, 40.f * S, TEXT("Limpar"), FlorUI::Cinza, EFlorIcone::Lixeira, Pacotes > 0, FlorUI::TAM_PEQUENO * S))
		for (int32& Qt : D.Carrinho) Qt = 0;
	// Um clique (agente FACILITACAO, Assistente.cpp): enche o carrinho com o recomendado (fila de buques, consumo, a caminho).
	if (M->Assistente && GestelBotao(X, RX + 182.f * S, CY + 372.f * S, RW - 202.f * S, 40.f * S, TEXT("Recomendado"), FlorUI::Laranja, EFlorIcone::Estrela, true, FlorUI::TAM_PEQUENO * S))
	{
		TArray<int32> Rec;
		if (M->Assistente->PacotesRecomendados(Rec) > 0)
		{
			D.Carrinho = Rec;
			D.AvisoTela(TEXT("Carrinho com o recomendado: confira e clique PEDIR."));
		}
		else D.AvisoTela(TEXT("Estoque em dia: nada a pedir agora."));
	}

	// A caminho: ate 4 encomendas, a mais proxima primeiro.
	const float AY = CY + 446.f * S, AH = CHei - 446.f * S;
	FlorUI::Cartao(C, RX, AY, RW, AH, FlorUI::Creme);
	GestelTitulo(C, EFlorIcone::Caminhao, TEXT("A caminho"), RX, AY, S);
	TArray<const FEncomendaSalva*> Lista;
	for (const FEncomendaSalva& Enc : D.Pendentes) Lista.Add(&Enc);
	Lista.Sort([](const FEncomendaSalva& A, const FEncomendaSalva& B) { return A.MinutoChegada < B.MinutoChegada; });
	if (Lista.Num() == 0)
		GestelIconeTexto(C, EFlorIcone::Check, TEXT("Nada a caminho"), RX + 20.f * S, AY + 70.f * S, FlorUI::TAM_TEXTO * S, FlorUI::Cinza);
	const int32 Agora = M->MinutoAbsoluto();
	for (int32 k = 0; k < Lista.Num() && k < 4; k++)
	{
		const FEncomendaSalva& Enc = *Lista[k];
		const float LY = AY + 62.f * S + k * 50.f * S;
		if (LY + 42.f * S > AY + AH) break;
		int32 NP = 0;
		for (int32 Q : Enc.Pacotes) NP += Q;
		FlorUI::RetanguloRedondo(C, RX + 14.f * S, LY, RW - 28.f * S, 42.f * S, 10.f * S, FlorUI::CremeEscuro);
		GestelTxt(C, FString::Printf(TEXT("#%d"), Enc.Id), RX + 26.f * S, LY + 10.f * S, FlorUI::TAM_TEXTO * S, FlorUI::VerdeEscuro);
		GestelIconeTexto(C, EFlorIcone::Caixa, FString::FromInt(NP), RX + 80.f * S, LY + 8.f * S, FlorUI::TAM_TEXTO * S, FlorUI::Tinta);
		const FString QuandoChega = Enc.MinutoChegada <= Agora ? FString(TEXT("esperando")) : D.TextoChegada(Enc.MinutoChegada);
		GestelIconeTexto(C, Enc.bExpressa ? EFlorIcone::Velocidade : EFlorIcone::Relogio, QuandoChega, RX + 170.f * S, LY + 8.f * S, FlorUI::TAM_TEXTO * S,
			Enc.bExpressa ? FlorUI::Coral : FlorUI::Tinta);
	}
}

// ======================= aba Financeiro =======================

void FGesTela::AbaFinanceiro(ADeposito& D, const FCtx& X)
{
	UCanvas* C = X.C;
	const float S = X.S;
	const UGestao* G = D.M->Gestao;
	if (!G) return;
	const float CX = X.X0 + GESTEL_MARGEM * S, CY = X.Y0 + GESTEL_CONT_Y * S;
	const float CWid = (GESTEL_PW - 2.f * GESTEL_MARGEM) * S, CHei = (GESTEL_PH - GESTEL_CONT_Y - GESTEL_MARGEM) * S;

	// Quatro numeros do dia (com o de ontem embaixo, para comparar).
	const FDiaGestao& Hoje = G->Hoje();
	const FDiaGestao* Ontem = G->DiaAtras(1);
	const float FatHoje = UGestao::Entradas(Hoje), GasHoje = UGestao::Saidas(Hoje);
	struct FGestelKpi { EFlorIcone Icone; FLinearColor Cor; const TCHAR* Rotulo; FString Valor; FString Antes; FLinearColor CorValor; };
	const FGestelKpi Kpis[4] = {
		{ EFlorIcone::Faturamento, FlorUI::Verde, TEXT("Faturamento hoje"), FlorUI::Reais(FatHoje), Ontem ? FlorUI::Reais(UGestao::Entradas(*Ontem)) : FString(), FlorUI::Tinta },
		{ EFlorIcone::Gasto, FlorUI::Vermelho, TEXT("Gastos hoje"), FlorUI::Reais(GasHoje), Ontem ? FlorUI::Reais(UGestao::Saidas(*Ontem)) : FString(), FlorUI::Tinta },
		{ EFlorIcone::Moeda, FlorUI::Amarelo, TEXT("Lucro hoje"), FlorUI::Reais(FatHoje - GasHoje), Ontem ? FlorUI::Reais(UGestao::Lucro(*Ontem)) : FString(),
			FatHoje - GasHoje < 0.f ? FlorUI::Vermelho : FlorUI::VerdeEscuro },
		{ EFlorIcone::Pessoa, FlorUI::Azul, TEXT("Clientes hoje"), FString::FromInt(Hoje.Clientes), Ontem ? FString::FromInt(Ontem->Clientes) : FString(), FlorUI::Tinta },
	};
	const float KW = (CWid - 3.f * GESTEL_GAP * S) / 4.f, KH = 128.f * S;
	for (int32 k = 0; k < 4; k++)
	{
		const FGestelKpi& K = Kpis[k];
		const float KX = CX + k * (KW + GESTEL_GAP * S);
		FlorUI::Cartao(C, KX, CY, KW, KH, FlorUI::Creme);
		FlorUI::Circulo(C, KX + 52.f * S, CY + KH * 0.5f, 34.f * S, FlorUI::ComAlfa(K.Cor, 0.22f), 24);
		FlorUI::Icone(C, K.Icone, KX + 52.f * S, CY + KH * 0.5f, 44.f * S);
		GestelTxt(C, K.Rotulo, KX + 100.f * S, CY + 18.f * S, FlorUI::TAM_TEXTO * S, FlorUI::Cinza);
		const float TamV = FMath::Min(FlorUI::TAM_NUMERO * 1.25f * S, FlorUI::TAM_NUMERO * 1.25f * S * (KW - 116.f * S) / FMath::Max(1.f, GestelLargura(C, K.Valor, FlorUI::TAM_NUMERO * 1.25f * S)));
		GestelTxt(C, K.Valor, KX + 100.f * S, CY + 46.f * S, TamV, K.CorValor);
		if (!K.Antes.IsEmpty()) GestelTxt(C, FString::Printf(TEXT("ontem %s"), *K.Antes), KX + 100.f * S, CY + 92.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza);
	}

	// Barras de 7 dias: faturamento (verde) x gastos (coral), ponto do lucro.
	const float GY = CY + KH + GESTEL_GAP * S, GH = CHei - KH - GESTEL_GAP * S, GW = 900.f * S;
	FlorUI::Cartao(C, CX, GY, GW, GH, FlorUI::Creme);
	GestelTitulo(C, EFlorIcone::Grafico, TEXT("7 dias"), CX, GY, S);
	float LX = CX + GW - 20.f * S;
	const TCHAR* NomesLegenda[2] = { TEXT("Gastos"), TEXT("Faturamento") };
	const FLinearColor CoresLegenda[2] = { FlorUI::Coral, FlorUI::Verde };
	for (int32 k = 0; k < 2; k++)
	{
		const float WL = GestelLargura(C, NomesLegenda[k], FlorUI::TAM_PEQUENO * S);
		GestelTxt(C, NomesLegenda[k], LX - WL, GY + 22.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Tinta);
		FlorUI::RetanguloRedondo(C, LX - WL - 22.f * S, GY + 24.f * S, 14.f * S, 14.f * S, 4.f * S, CoresLegenda[k]);
		LX -= WL + 40.f * S;
	}
	float Fat[GESTEL_DIAS] = {}, Gas[GESTEL_DIAS] = {};
	int32 DiaNum[GESTEL_DIAS] = {};
	bool bTem[GESTEL_DIAS] = {};
	float VMax = 100.f;
	for (int32 d = 0; d < GESTEL_DIAS; d++)
		if (const FDiaGestao* Dia = G->DiaAtras(GESTEL_DIAS - 1 - d))
		{
			Fat[d] = UGestao::Entradas(*Dia);
			Gas[d] = UGestao::Saidas(*Dia);
			DiaNum[d] = Dia->Dia;
			bTem[d] = true;
			VMax = FMath::Max(VMax, FMath::Max(Fat[d], Gas[d]));
		}
	VMax *= 1.1f;
	const float PX0 = CX + 84.f * S, PX1 = CX + GW - 24.f * S, PY0 = GY + 70.f * S, PY1 = GY + GH - 150.f * S;
	for (int32 g = 0; g <= 4; g++)
	{
		const float YY = PY1 - (PY1 - PY0) * g / 4.f;
		FlorUI::Retangulo(C, PX0, YY, PX1 - PX0, 1.5f * S, FlorUI::ComAlfa(FlorUI::Cinza, 0.35f));
		GestelTxt(C, FlorUI::ReaisCurto(VMax * g / 4.f), PX0 - 10.f * S, YY - 9.f * S, FlorUI::TAM_PEQUENO * 0.9f * S, FlorUI::Cinza, EFlorAlinha::Direita);
	}
	const float GrW = (PX1 - PX0) / GESTEL_DIAS;
	for (int32 d = 0; d < GESTEL_DIAS; d++)
	{
		const float GX = PX0 + d * GrW;
		const bool bHoje = d == GESTEL_DIAS - 1;
		GestelTxt(C, bHoje ? FString(TEXT("Hoje")) : (bTem[d] ? FString::Printf(TEXT("D%d"), DiaNum[d]) : FString(TEXT("-"))), GX + GrW * 0.5f, PY1 + 8.f * S,
			FlorUI::TAM_PEQUENO * S, bHoje ? FlorUI::VerdeEscuro : FlorUI::Cinza, EFlorAlinha::Centro);
		if (!bTem[d]) continue;
		const float BW = GrW * 0.3f;
		const float Valores[2] = { Fat[d], Gas[d] };
		for (int32 k = 0; k < 2; k++)
		{
			const float BH = (PY1 - PY0) * Valores[k] / VMax;
			if (BH < 1.f) continue;
			FlorUI::RetanguloRedondo(C, GX + GrW * 0.18f + k * (BW + GrW * 0.04f), PY1 - BH, BW, BH, FMath::Min(6.f * S, BW * 0.5f), CoresLegenda[1 - k]);
		}
		const float Luc = Fat[d] - Gas[d];
		const float YL = PY1 - (PY1 - PY0) * FMath::Max(0.f, Luc) / VMax;
		FlorUI::Circulo(C, GX + GrW * 0.5f, YL, 7.f * S, FlorUI::Branco, 14);
		FlorUI::Circulo(C, GX + GrW * 0.5f, YL, 5.f * S, Luc >= 0.f ? FlorUI::VerdeEscuro : FlorUI::Vermelho, 14);
	}
	// Receitas da semana por categoria (barra empilhada com icones).
	const FDiaGestao Semana = G->SomaDias(GESTEL_DIAS);
	const float RY = GY + GH - 96.f * S, BX = CX + 20.f * S, BWid = GW - 40.f * S;
	GestelTxt(C, TEXT("Receitas 7 dias"), BX, RY, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza);
	FlorUI::RetanguloRedondo(C, BX, RY + 24.f * S, BWid, 18.f * S, 9.f * S, FlorUI::CremeEscuro);
	const float Rec = UGestao::Entradas(Semana);
	float XX = BX;
	for (int32 c = 0; c < static_cast<int32>(ECatFin::Num); c++)
	{
		const float V = Semana.Valor(static_cast<ECatFin>(c));
		if (!UGestao::EhReceita(static_cast<ECatFin>(c)) || Rec <= 0.f || V <= 0.f) continue;
		const float WSeg = BWid * V / Rec;
		FlorUI::Retangulo(C, XX, RY + 24.f * S, WSeg, 18.f * S, UGestao::CorCat(static_cast<ECatFin>(c)));
		XX += WSeg;
	}
	XX = BX;
	for (int32 c = 0; c < static_cast<int32>(ECatFin::Num); c++)
		if (UGestao::EhReceita(static_cast<ECatFin>(c)))   // receitas (com Acessorios, agente PRECOS)
			XX += GestelIconeTexto(C, GestelIconeCat(static_cast<ECatFin>(c)), FlorUI::ReaisCurto(Semana.Valor(static_cast<ECatFin>(c))), XX, RY + 52.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Tinta) + 26.f * S;

	// Rosca dos gastos da semana por categoria + legenda.
	const float DX = CX + GW + GESTEL_GAP * S, DW = CWid - GW - GESTEL_GAP * S;
	FlorUI::Cartao(C, DX, GY, DW, GH, FlorUI::Creme);
	GestelTitulo(C, EFlorIcone::Gasto, TEXT("Gastos 7 dias"), DX, GY, S);
	TArray<TPair<int32, float>> Gastos;
	for (int32 c = static_cast<int32>(ECatFin::Encomendas); c < static_cast<int32>(ECatFin::Num); c++)
	{
		const float V = Semana.Valor(static_cast<ECatFin>(c));
		if (V > 0.f && !UGestao::EhReceita(static_cast<ECatFin>(c))) Gastos.Add(TPair<int32, float>(c, V));
	}
	Gastos.Sort([](const TPair<int32, float>& A, const TPair<int32, float>& B) { return A.Value > B.Value; });
	const float TotGas = UGestao::Saidas(Semana);
	const float R = 124.f * S, DCX = DX + DW * 0.5f, DCY = GY + 70.f * S + R;
	if (TotGas <= 0.f) GestelArco(C, DCX, DCY, R - 44.f * S, R, 0.f, 2.f * UE_PI, FlorUI::CremeEscuro);
	float A = -0.5f * UE_PI;
	for (const TPair<int32, float>& P : Gastos)
	{
		const float DA = 2.f * UE_PI * P.Value / FMath::Max(0.01f, TotGas);
		GestelArco(C, DCX, DCY, R - 44.f * S, R, A, A + DA - FMath::Min(0.012f, DA * 0.3f), UGestao::CorCat(static_cast<ECatFin>(P.Key)));
		A += DA;
	}
	GestelTxt(C, FlorUI::ReaisCurto(TotGas), DCX, DCY - 22.f * S, FlorUI::TAM_NUMERO * S, FlorUI::Tinta, EFlorAlinha::Centro);
	GestelTxt(C, TEXT("7 dias"), DCX, DCY + 12.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza, EFlorAlinha::Centro);
	const float LY0 = DCY + R + 22.f * S, LW = (DW - 40.f * S) * 0.5f;
	for (int32 k = 0; k < Gastos.Num() && k < 8; k++)
	{
		const ECatFin Cat = static_cast<ECatFin>(Gastos[k].Key);
		const float LXk = DX + 20.f * S + (k % 2) * LW, LYk = LY0 + (k / 2) * 38.f * S;
		if (LYk + 30.f * S > GY + GH) break;
		FlorUI::RetanguloRedondo(C, LXk, LYk + 4.f * S, 8.f * S, 24.f * S, 4.f * S, UGestao::CorCat(Cat));
		FlorUI::Icone(C, GestelIconeCat(Cat), LXk + 28.f * S, LYk + 16.f * S, 24.f * S);
		GestelTxt(C, FlorUI::Caber(C, UGestao::NomeCat(Cat), FlorUI::TAM_PEQUENO * S, LW - 110.f * S), LXk + 46.f * S, LYk + 6.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Tinta);
		GestelTxt(C, FString::Printf(TEXT("%d%%"), FMath::RoundToInt(100.f * Gastos[k].Value / FMath::Max(0.01f, TotGas))), LXk + LW - 16.f * S, LYk + 6.f * S,
			FlorUI::TAM_PEQUENO * S, FlorUI::Cinza, EFlorAlinha::Direita);
	}
}

// ======================= aba Desperdicio =======================

void FGesTela::AbaDesperdicio(ADeposito& D, const FCtx& X)
{
	UCanvas* C = X.C;
	const float S = X.S;
	const UGestao* G = D.M->Gestao;
	if (!G) return;
	const float CX = X.X0 + GESTEL_MARGEM * S, CY = X.Y0 + GESTEL_CONT_Y * S;
	const float CWid = (GESTEL_PW - 2.f * GESTEL_MARGEM) * S, CHei = (GESTEL_PH - GESTEL_CONT_Y - GESTEL_MARGEM) * S;

	// Periodo: hoje, 7 dias (com tendencia contra os 7 anteriores) ou total.
	const TCHAR* Periodos[3] = { TEXT("Hoje"), TEXT("7 dias"), TEXT("Total") };
	float PX = CX;
	for (int32 p = 0; p < 3; p++)
	{
		float WP = 0.f;
		if (GestelPilula(X, PX, CY, Periodos[p], EFlorIcone::Nenhum, D.PeriodoDesp == p, WP)) D.PeriodoDesp = p;
		PX += WP + 10.f * S;
	}
	const FDiaGestao Atual = D.PeriodoDesp == 0 ? G->Hoje() : (D.PeriodoDesp == 1 ? G->SomaDias(GESTEL_DIAS) : G->Acumulado());
	const bool bTendencia = D.PeriodoDesp == 1 && G->NumDias() > GESTEL_DIAS;
	const FDiaGestao Antes = bTendencia ? G->SomaDias(GESTEL_DIAS, GESTEL_DIAS) : FDiaGestao();
	float TotalPerdido = 0.f;
	for (int32 t = 0; t < static_cast<int32>(EDesp::Num); t++) TotalPerdido += Atual.DespValor(static_cast<EDesp>(t));
	const FString TPerdido = FlorUI::Reais(-TotalPerdido);
	const float TamP = FlorUI::TAM_NUMERO * 1.2f * S;
	FlorUI::Texto(C, TPerdido, CX + CWid, CY - 2.f * S, TamP, FlorUI::Coral, EFlorAlinha::Direita);
	FlorUI::Icone(C, EFlorIcone::Lixeira, CX + CWid - GestelLargura(C, TPerdido, TamP) - 30.f * S, CY + 18.f * S, 38.f * S);

	// Cinco cartoes: flores, plantas, vasos, agua e luz.
	const float KW = (CWid - 4.f * GESTEL_GAP * S) / 5.f, KH = 330.f * S, KY = CY + 60.f * S;
	for (int32 t = 0; t < static_cast<int32>(EDesp::Num); t++)
	{
		const EDesp Tipo = static_cast<EDesp>(t);
		const FLinearColor Cor = GestelCorDesp(Tipo);
		const float KX = CX + t * (KW + GESTEL_GAP * S);
		FlorUI::Cartao(C, KX, KY, KW, KH, FlorUI::Creme);
		FlorUI::RetanguloRedondo(C, KX, KY, KW, 96.f * S, 12.f * S, FlorUI::ComAlfa(Cor, 0.9f));
		FlorUI::Retangulo(C, KX, KY + 70.f * S, KW, 26.f * S, FlorUI::ComAlfa(Cor, 0.9f));
		FlorUI::Circulo(C, KX + KW * 0.5f, KY + 96.f * S, 44.f * S, FlorUI::Creme, 28);
		FlorUI::Icone(C, GestelIconeDesp(Tipo), KX + KW * 0.5f, KY + 96.f * S, 56.f * S);
		FlorUI::Texto(C, Tipo == EDesp::Flores ? TEXT("Flores") : UGestao::NomeDesp(Tipo), KX + 16.f * S, KY + 14.f * S, FlorUI::TAM_TITULO * S, FlorUI::Branco);
		GestelTxt(C, GestelQtd(Tipo, Atual.DespQtd(Tipo)), KX + KW * 0.5f, KY + 150.f * S, FlorUI::TAM_NUMERO * 1.5f * S, FlorUI::Tinta, EFlorAlinha::Centro);
		GestelTxt(C, UGestao::UnidadeDesp(Tipo), KX + KW * 0.5f, KY + 198.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza, EFlorAlinha::Centro);
		GestelTxt(C, FlorUI::Reais(-Atual.DespValor(Tipo)), KX + KW * 0.5f, KY + 222.f * S, FlorUI::TAM_TITULO * S, FlorUI::Coral, EFlorAlinha::Centro);
		// Tendencia: mais desperdicio que na semana anterior e ruim (vermelho).
		const float Prev = Antes.DespValor(Tipo), Cur = Atual.DespValor(Tipo);
		if (bTendencia && Prev > 0.01f)
		{
			const int32 Pct = FMath::RoundToInt((Cur - Prev) / Prev * 100.f);
			if (Pct != 0)
			{
				const FString TT = FString::Printf(TEXT("%s%d%%"), Pct > 0 ? TEXT("+") : TEXT(""), Pct);
				const float WT = FlorUI::LarguraSelo(C, TT, FlorUI::TAM_PEQUENO * S);
				FlorUI::Selo(C, TT, KX + KW - 12.f * S - WT, KY + 16.f * S, FlorUI::TAM_PEQUENO * S, Pct > 0 ? FlorUI::Vermelho : FlorUI::Verde);
			}
		}
		// Mini barras dos ultimos 7 dias (R$), hoje mais forte.
		float Vals[GESTEL_DIAS] = {};
		float VM = 0.01f;
		for (int32 d = 0; d < GESTEL_DIAS; d++)
			if (const FDiaGestao* Dia = G->DiaAtras(GESTEL_DIAS - 1 - d))
			{
				Vals[d] = Dia->DespValor(Tipo);
				VM = FMath::Max(VM, Vals[d]);
			}
		const float BX0 = KX + 20.f * S, BY1 = KY + KH - 18.f * S, BW = (KW - 40.f * S) / GESTEL_DIAS;
		for (int32 d = 0; d < GESTEL_DIAS; d++)
		{
			const float BH = FMath::Max(3.f * S, 46.f * S * Vals[d] / VM);
			FlorUI::RetanguloRedondo(C, BX0 + d * BW + 3.f * S, BY1 - BH, BW - 6.f * S, BH, 3.f * S, FlorUI::ComAlfa(Cor, d < GESTEL_DIAS - 1 ? 0.5f : 1.f));
		}
	}

	// Agua e luz de hoje: total, custo, quanto foi a toa, 7 dias e a potencia ligada agora.
	const FDiaGestao& Hoje = G->Hoje();
	const float BY = KY + KH + GESTEL_GAP * S, BH = CY + CHei - BY, W2 = (CWid - GESTEL_GAP * S) * 0.5f;
	for (int32 k = 0; k < 2; k++)
	{
		const bool bLuz = k == 1;
		const float BX = CX + k * (W2 + GESTEL_GAP * S);
		const FLinearColor Cor = bLuz ? FlorUI::Amarelo : FlorUI::Azul;
		const FLinearColor CorNumero = bLuz ? FlorUI::Hex(TEXT("#c8941a")) : FlorUI::Azul;
		const float Gasto = bLuz ? Hoje.KWh : Hoje.Litros;
		const float Toa = bLuz ? Hoje.KWhDesp : Hoje.LitrosDesp;
		const float Custo = bLuz ? G->CustoLuzDia() : G->CustoAguaDia();
		const float FracToa = Gasto > 0.f ? FMath::Clamp(Toa / Gasto, 0.f, 1.f) : 0.f;
		const float LarguraUtil = bLuz ? W2 - 240.f * S : W2 - 40.f * S;
		FlorUI::Cartao(C, BX, BY, W2, BH, FlorUI::Creme);
		GestelTitulo(C, bLuz ? EFlorIcone::Raio : EFlorIcone::Gota, bLuz ? TEXT("Luz hoje") : TEXT("Agua hoje"), BX, BY, S);
		const FString Tarifa = bLuz ? FString::Printf(TEXT("%s/kWh"), *FlorUI::Reais(UGestao::TarifaKWh())) : FString::Printf(TEXT("%s/m3"), *FlorUI::Reais(UGestao::TarifaM3()));
		GestelTxt(C, Tarifa, BX + 20.f * S + LarguraUtil, BY + 22.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza, EFlorAlinha::Direita);
		GestelTxt(C, bLuz ? GestelDecimal(Gasto) + TEXT(" kWh") : GestelMilhar(Gasto) + TEXT(" L"), BX + 20.f * S, BY + 62.f * S, FlorUI::TAM_NUMERO * 1.3f * S, CorNumero);
		GestelTxt(C, FlorUI::Reais(Custo), BX + 20.f * S + LarguraUtil, BY + 70.f * S, FlorUI::TAM_TITULO * S, FlorUI::Tinta, EFlorAlinha::Direita);
		FlorUI::Barra(C, BX + 20.f * S, BY + 124.f * S, LarguraUtil, 22.f * S, 1.f - FracToa, Cor, FlorUI::Coral);
		GestelIconeTexto(C, EFlorIcone::Check, FString::Printf(TEXT("Aproveitada %d%%"), FMath::RoundToInt(100.f * (1.f - FracToa))), BX + 20.f * S, BY + 158.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Tinta);
		GestelIconeTexto(C, EFlorIcone::Lixeira, FString::Printf(TEXT("A toa %d%%"), FMath::RoundToInt(100.f * FracToa)), BX + 20.f * S + LarguraUtil * 0.5f, BY + 158.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Coral);
		// Ultimos 7 dias: usada (cor) e a toa (coral) empilhadas.
		float Usos[GESTEL_DIAS] = {}, Toas[GESTEL_DIAS] = {};
		float VM = 0.01f;
		for (int32 d = 0; d < GESTEL_DIAS; d++)
			if (const FDiaGestao* Dia = G->DiaAtras(GESTEL_DIAS - 1 - d))
			{
				Usos[d] = bLuz ? Dia->KWh : Dia->Litros;
				Toas[d] = bLuz ? Dia->KWhDesp : Dia->LitrosDesp;
				VM = FMath::Max(VM, Usos[d]);
			}
		const float SX0 = BX + 20.f * S, SY1 = BY + BH - 56.f * S, SW = LarguraUtil / GESTEL_DIAS, SH = FMath::Max(10.f * S, BH - 56.f * S - 196.f * S);
		for (int32 d = 0; d < GESTEL_DIAS; d++)
		{
			const float HU = SH * Usos[d] / VM, HT = SH * FMath::Min(Toas[d], Usos[d]) / VM;
			if (HU < 1.f) continue;
			FlorUI::RetanguloRedondo(C, SX0 + d * SW + 4.f * S, SY1 - HU, SW - 8.f * S, HU, 3.f * S, FlorUI::ComAlfa(Cor, d < GESTEL_DIAS - 1 ? 0.6f : 1.f));
			if (HT >= 1.f) FlorUI::Retangulo(C, SX0 + d * SW + 4.f * S, SY1 - HT, SW - 8.f * S, HT, FlorUI::ComAlfa(FlorUI::Coral, d < GESTEL_DIAS - 1 ? 0.6f : 1.f));
		}
		GestelIconeTexto(C, EFlorIcone::Info, bLuz ? TEXT("Porta da camara aberta e estufa vazia gastam a toa") : TEXT("Bico sem planta e vaso encharcado escorrem"),
			BX + 20.f * S, BY + BH - 40.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza);
		if (bLuz)
		{
			// Medidor: potencia ligada agora.
			const float GX = BX + W2 - 100.f * S, GYc = BY + 120.f * S;
			FlorUI::Anel(C, GX, GYc, 66.f * S, 14.f * S, FlorUI::CremeEscuro, 1.f, 40);
			FlorUI::Anel(C, GX, GYc, 66.f * S, 14.f * S, FlorUI::Amarelo, FMath::Clamp(G->PotenciaAgoraW() / GESTEL_POT_MAX_W, 0.f, 1.f), 40);
			GestelTxt(C, GestelDecimal(G->PotenciaAgoraW() / 1000.f), GX, GYc - 24.f * S, FlorUI::TAM_NUMERO * S, FlorUI::Tinta, EFlorAlinha::Centro);
			GestelTxt(C, TEXT("kW agora"), GX, GYc + 10.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza, EFlorAlinha::Centro);
		}
	}
}

// ======================= aba Estoque =======================

void FGesTela::AbaEstoque(ADeposito& D, const FCtx& X)
{
	UCanvas* C = X.C;
	const float S = X.S;
	AMundoFlor* M = D.M;
	const UGestao* G = M->Gestao;
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	const float CX = X.X0 + GESTEL_MARGEM * S, CY = X.Y0 + GESTEL_CONT_Y * S;
	const float CWid = (GESTEL_PW - 2.f * GESTEL_MARGEM) * S, CHei = (GESTEL_PH - GESTEL_CONT_Y - GESTEL_MARGEM) * S;

	// Grade com todo o catalogo (7 x 4): quantidade, frescor e falta. Clique leva para Encomendar com +1 pacote.
	const float GW = 1000.f * S, Esp = 10.f * S;
	const int32 Cols = 7;
	const int32 Linhas = FMath::Max(1, (Catalogo.Num() + Cols - 1) / Cols);
	const float TW = (GW - (Cols - 1) * Esp) / Cols, TH = (CHei - (Linhas - 1) * Esp) / Linhas;
	for (int32 i = 0; i < Catalogo.Num(); i++)
	{
		const FItemBuque& It = Catalogo[i];
		const float TX = CX + (i % Cols) * (TW + Esp), TY = CY + (i / Cols) * (TH + Esp);
		const int32 Est = M->Estoque(It.Id);
		const bool bSobre = X.Sobre(TX, TY, TW, TH);
		const FLinearColor Borda = Est <= 0 ? FlorUI::Vermelho : (Est * 2 < It.Pacote ? FlorUI::Laranja : (bSobre ? FlorUI::Verde : FLinearColor::Transparent));
		FlorUI::Cartao(C, TX, TY, TW, TH, FlorUI::Creme, Borda, 12.f);
		const float Glifo = FMath::Min(54.f * S, TH * 0.34f);
		GestelGlifo(C, It, TX + TW * 0.5f, TY + Glifo * 0.75f, Glifo);
		GestelTxt(C, FString::FromInt(Est), TX + TW * 0.5f, TY + Glifo * 1.35f, FlorUI::TAM_NUMERO * S, Est <= 0 ? FlorUI::Vermelho : FlorUI::Tinta, EFlorAlinha::Centro);
		GestelTxt(C, FlorUI::Caber(C, It.Nome, FlorUI::TAM_PEQUENO * 0.9f * S, TW - 12.f * S), TX + TW * 0.5f, TY + Glifo * 1.35f + 36.f * S, FlorUI::TAM_PEQUENO * 0.9f * S, FlorUI::Cinza, EFlorAlinha::Centro);
		if (Est <= 0)
		{
			const float WF = FlorUI::LarguraSelo(C, TEXT("FALTA"), FlorUI::TAM_PEQUENO * 0.8f * S);
			FlorUI::Selo(C, TEXT("FALTA"), TX + (TW - WF) * 0.5f, TY + TH - 30.f * S, FlorUI::TAM_PEQUENO * 0.8f * S, FlorUI::Vermelho);
		}
		else if (It.bRefrigerado && G)
		{
			const float Fr = G->Frescor(It.Id);
			FlorUI::Barra(C, TX + 14.f * S, TY + TH - 24.f * S, TW - 28.f * S, 10.f * S, Fr, FlorUI::CorNivel(Fr), FlorUI::CremeEscuro);
		}
		if (X.bClique && bSobre)
		{
			D.Aba = static_cast<int32>(It.Cat);
			D.AbaMural = 0;
			if (D.Carrinho.IsValidIndex(i) && D.Carrinho[i] == 0) D.Carrinho[i] = 1;
		}
	}

	// Vencendo: lotes mais velhos da camara fria.
	const float RX = CX + GW + GESTEL_GAP * S, RW = CWid - GW - GESTEL_GAP * S, VH = 380.f * S;
	FlorUI::Cartao(C, RX, CY, RW, VH, FlorUI::Creme);
	GestelTitulo(C, EFlorIcone::Relogio, TEXT("Vencendo"), RX, CY, S);
	TArray<FVencendo> Vence;
	if (G) G->ItensVencendo(Vence);
	if (Vence.Num() == 0) GestelIconeTexto(C, EFlorIcone::Check, TEXT("Tudo fresco"), RX + 20.f * S, CY + 70.f * S, FlorUI::TAM_TEXTO * S, FlorUI::VerdeEscuro);
	for (int32 k = 0; k < Vence.Num() && k < 5; k++)
	{
		const FVencendo& V = Vence[k];
		if (!Catalogo.IsValidIndex(V.Item)) continue;
		const FItemBuque& It = Catalogo[V.Item];
		const float LY = CY + 60.f * S + k * 62.f * S;
		FlorUI::RetanguloRedondo(C, RX + 14.f * S, LY, RW - 28.f * S, 54.f * S, 12.f * S, FlorUI::CremeEscuro);
		GestelGlifo(C, It, RX + 44.f * S, LY + 27.f * S, 38.f * S);
		GestelTxt(C, FlorUI::Caber(C, It.Nome, FlorUI::TAM_TEXTO * S, RW - 250.f * S), RX + 74.f * S, LY + 8.f * S, FlorUI::TAM_TEXTO * S, FlorUI::Tinta);
		GestelTxt(C, FString::Printf(TEXT("x%d hastes"), V.Qtd), RX + 74.f * S, LY + 30.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza);
		const FString Prazo = V.Dias <= 0 ? FString(TEXT("murchando")) : (V.Dias == 1 ? FString(TEXT("1 dia")) : FString::Printf(TEXT("%d dias"), V.Dias));
		const float WP = FlorUI::LarguraSelo(C, Prazo, FlorUI::TAM_PEQUENO * S, EFlorIcone::Relogio);
		FlorUI::Selo(C, Prazo, RX + RW - 26.f * S - WP, LY + 13.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::CorNivel(V.Frescor),
			V.Frescor >= 0.35f ? FlorUI::Tinta : FlorUI::Branco, EFlorIcone::Relogio);
	}

	// Plantas: prontas na estufa, vitrine, com sede e mortas.
	const float PY = CY + VH + GESTEL_GAP * S, PH = CHei - VH - GESTEL_GAP * S;
	FlorUI::Cartao(C, RX, PY, RW, PH, FlorUI::Creme);
	GestelTitulo(C, EFlorIcone::Estufa, TEXT("Plantas"), RX, PY, S);
	int32 Prontas = 0, Vitrine = 0, Sede = 0, Mortas = 0;
	if (G) G->ContarPlantas(Prontas, Vitrine, Sede, Mortas);
	struct FGestelStat { EFlorIcone Icone; const TCHAR* Nome; int32 Valor; FLinearColor Cor; };
	const FGestelStat Stats[4] = {
		{ EFlorIcone::Flor, TEXT("Prontas"), Prontas, FlorUI::Verde }, { EFlorIcone::Vaso, TEXT("Vitrine"), Vitrine, FlorUI::CorIcone(EFlorIcone::Vaso) },
		{ EFlorIcone::Gota, TEXT("Com sede"), Sede, FlorUI::Azul }, { EFlorIcone::Lixeira, TEXT("Mortas"), Mortas, FlorUI::Coral },
	};
	const float SW = (RW - 38.f * S) * 0.5f, SH = (PH - 86.f * S) * 0.5f;
	for (int32 k = 0; k < 4; k++)
	{
		const float SX = RX + 14.f * S + (k % 2) * (SW + 10.f * S), SY = PY + 58.f * S + (k / 2) * (SH + 10.f * S);
		FlorUI::RetanguloRedondo(C, SX, SY, SW, SH, 12.f * S, FlorUI::ComAlfa(Stats[k].Cor, 0.18f));
		FlorUI::Icone(C, Stats[k].Icone, SX + 34.f * S, SY + SH * 0.5f, 40.f * S);
		GestelTxt(C, FString::FromInt(Stats[k].Valor), SX + 66.f * S, SY + SH * 0.5f - 26.f * S, FlorUI::TAM_NUMERO * 1.2f * S, FlorUI::Tinta);
		GestelTxt(C, Stats[k].Nome, SX + 66.f * S, SY + SH * 0.5f + 12.f * S, FlorUI::TAM_PEQUENO * S, FlorUI::Cinza);
	}
}
