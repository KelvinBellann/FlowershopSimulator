// HUD da montagem de buques (Canvas): painel de celular com abas e grade de itens a esquerda (como em Puni the
// Florist), post-it do pedido com a lista "o que falta" a direita, botoes, ajuda e a tela de avaliacao do cliente.
#include "Buques.h"
#include "BuqueCatalogo.h"
#include "MundoFlor.h"
#include "Precos.h"
#include "GameFramework/HUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"

namespace
{
	FLinearColor BQH_Cor(const TCHAR* CorTxt, float Alfa = 1.f)
	{
		FLinearColor C = AMundoFlor::HexCor(CorTxt);
		C.A = Alfa;
		return C;
	}

	void BQH_Circulo(UCanvas* Canvas, float CX, float CY, float RX, float RY, const FLinearColor& Cor, int32 Lados = 24)
	{
		FCanvasNGonItem Item(FVector2D(CX, CY), FVector2D(RX, RY), Lados, Cor);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}

	/** Retangulo de cantos redondos (use cores opacas: as partes se sobrepoem). */
	void BQH_Arred(AHUD* Hud, UCanvas* Canvas, float X, float Y, float W, float H, float R, const FLinearColor& Cor)
	{
		R = FMath::Min(R, FMath::Min(W, H) * 0.5f);
		Hud->DrawRect(Cor, X + R, Y, W - 2.f * R, H);
		Hud->DrawRect(Cor, X, Y + R, R, H - 2.f * R);
		Hud->DrawRect(Cor, X + W - R, Y + R, R, H - 2.f * R);
		BQH_Circulo(Canvas, X + R, Y + R, R, R, Cor, 12);
		BQH_Circulo(Canvas, X + W - R, Y + R, R, R, Cor, 12);
		BQH_Circulo(Canvas, X + R, Y + H - R, R, R, Cor, 12);
		BQH_Circulo(Canvas, X + W - R, Y + H - R, R, R, Cor, 12);
	}

	void BQH_Texto(AHUD* Hud, const FString& T, const FLinearColor& Cor, float X, float Y, UFont* Fonte, float Escala)
	{
		Hud->DrawText(T, Cor, X, Y, Fonte, Escala);
	}

	FVector2D BQH_Tam(AHUD* Hud, const FString& T, UFont* Fonte, float Escala)
	{
		float W = 0.f, H = 0.f;
		Hud->GetTextSize(T, W, H, Fonte, Escala);
		return FVector2D(W, H);
	}

	void BQH_Centro(AHUD* Hud, const FString& T, const FLinearColor& Cor, float CX, float Y, UFont* Fonte, float Escala)
	{
		const FVector2D Tm = BQH_Tam(Hud, T, Fonte, Escala);
		Hud->DrawText(T, Cor, CX - Tm.X * 0.5f, Y, Fonte, Escala);
	}

	/** Quebra o texto em linhas que cabem na largura. */
	TArray<FString> BQH_Quebrar(AHUD* Hud, const FString& T, UFont* Fonte, float Escala, float Largura)
	{
		TArray<FString> Palavras, Linhas;
		T.ParseIntoArray(Palavras, TEXT(" "), true);
		FString Atual;
		for (const FString& P : Palavras)
		{
			const FString Teste = Atual.IsEmpty() ? P : Atual + TEXT(" ") + P;
			if (!Atual.IsEmpty() && BQH_Tam(Hud, Teste, Fonte, Escala).X > Largura)
			{
				Linhas.Add(Atual);
				Atual = P;
			}
			else Atual = Teste;
		}
		if (!Atual.IsEmpty()) Linhas.Add(Atual);
		return Linhas;
	}

	/** Icone do item no cartao: flor (petalas), folhagem (folhas), papel (cone) ou fita (laco). */
	void BQH_Icone(AHUD* Hud, UCanvas* Canvas, const FItemBuque& It, float CX, float CY, float R)
	{
		const FLinearColor Cor = AMundoFlor::HexCor(It.CorHex);
		const FLinearColor Contorno = BQH_Cor(TEXT("#6d5a4a"), 0.55f);
		switch (It.Cat)
		{
		case ECatBuque::Flor:
		{
			const int32 N = FCString::Strcmp(It.Forma, TEXT("girassol")) == 0 || FCString::Strcmp(It.Forma, TEXT("gerbera")) == 0 ? 10 : 6;
			for (int32 i = 0; i < N; i++)
			{
				const float A = 2.f * UE_PI * i / N;
				BQH_Circulo(Canvas, CX + FMath::Cos(A) * R * 0.55f, CY + FMath::Sin(A) * R * 0.55f, R * 0.42f, R * 0.42f, Contorno, 12);
				BQH_Circulo(Canvas, CX + FMath::Cos(A) * R * 0.55f, CY + FMath::Sin(A) * R * 0.55f, R * 0.38f, R * 0.38f, Cor, 12);
			}
			const bool bMioloEscuro = FCString::Strcmp(It.Forma, TEXT("girassol")) == 0 || FCString::Strcmp(It.Forma, TEXT("gerbera")) == 0;
			BQH_Circulo(Canvas, CX, CY, R * 0.32f, R * 0.32f, bMioloEscuro ? BQH_Cor(TEXT("#4a2f17")) : BQH_Cor(TEXT("#f6d365")), 12);
			break;
		}
		case ECatBuque::Folhagem:
		{
			Hud->DrawLine(CX, CY + R, CX, CY - R, BQH_Cor(TEXT("#4f7a33")), 2.f);
			for (int32 i = 0; i < 3; i++)
			{
				const float Y = CY + R * 0.6f - i * R * 0.6f;
				BQH_Circulo(Canvas, CX - R * 0.38f, Y, R * 0.36f, R * 0.2f, Cor, 12);
				BQH_Circulo(Canvas, CX + R * 0.38f, Y - R * 0.2f, R * 0.36f, R * 0.2f, Cor, 12);
			}
			BQH_Circulo(Canvas, CX, CY - R * 0.95f, R * 0.18f, R * 0.3f, Cor, 12);
			break;
		}
		case ECatBuque::Embrulho:
		{
			// Cone de papel: faixas cada vez mais estreitas, com uma dobra mais clara.
			const int32 Faixas = 10;
			for (int32 i = 0; i < Faixas; i++)
			{
				const float T = static_cast<float>(i) / Faixas;
				const float Larg = FMath::Lerp(R * 1.7f, R * 0.25f, T);
				const float Y = CY - R + T * R * 2.f;
				Hud->DrawRect(Contorno, CX - Larg * 0.5f - 1.f, Y, Larg + 2.f, R * 0.2f + 1.f);
				Hud->DrawRect(Cor, CX - Larg * 0.5f, Y, Larg, R * 0.2f + 1.f);
			}
			Hud->DrawLine(CX - R * 0.5f, CY - R, CX, CY + R, BQH_Cor(TEXT("#ffffff"), 0.5f), 1.5f);
			break;
		}
		default:
		{
			// Laco: dois lacos, no e duas pontas.
			Hud->DrawLine(CX - R * 0.15f, CY, CX - R * 0.6f, CY + R * 0.95f, Cor, 3.f);
			Hud->DrawLine(CX + R * 0.15f, CY, CX + R * 0.6f, CY + R * 0.95f, Cor, 3.f);
			BQH_Circulo(Canvas, CX - R * 0.55f, CY - R * 0.15f, R * 0.5f, R * 0.36f, Contorno, 14);
			BQH_Circulo(Canvas, CX + R * 0.55f, CY - R * 0.15f, R * 0.5f, R * 0.36f, Contorno, 14);
			BQH_Circulo(Canvas, CX - R * 0.55f, CY - R * 0.15f, R * 0.45f, R * 0.31f, Cor, 14);
			BQH_Circulo(Canvas, CX + R * 0.55f, CY - R * 0.15f, R * 0.45f, R * 0.31f, Cor, 14);
			BQH_Circulo(Canvas, CX, CY - R * 0.1f, R * 0.2f, R * 0.2f, Contorno, 10);
			break;
		}
		}
	}

	/** Rosto do cliente: -1 triste, 0 neutro, 1 feliz, 2 encantado. */
	void BQH_Rosto(AHUD* Hud, UCanvas* Canvas, float CX, float CY, float R, int32 Reacao)
	{
		const FLinearColor Escuro = BQH_Cor(TEXT("#4a3426"));
		BQH_Circulo(Canvas, CX, CY, R + 3.f, R + 3.f, BQH_Cor(TEXT("#6b4a33")), 32);
		BQH_Circulo(Canvas, CX, CY, R, R, BQH_Cor(TEXT("#f3c99a")), 32);
		if (Reacao >= 1)
		{
			BQH_Circulo(Canvas, CX - R * 0.55f, CY + R * 0.2f, R * 0.16f, R * 0.11f, BQH_Cor(TEXT("#f28b8b"), 0.6f), 12);
			BQH_Circulo(Canvas, CX + R * 0.55f, CY + R * 0.2f, R * 0.16f, R * 0.11f, BQH_Cor(TEXT("#f28b8b"), 0.6f), 12);
		}
		if (Reacao == 2)
		{
			// Olhos fechados de alegria (arcos).
			for (float S : { -1.f, 1.f })
				for (int32 i = 0; i < 6; i++)
				{
					const float T0 = -1.f + i / 3.f, T1 = -1.f + (i + 1) / 3.f;
					const float EX = CX + S * R * 0.35f, EY = CY - R * 0.15f;
					Hud->DrawLine(EX + T0 * R * 0.14f, EY - (1.f - T0 * T0) * R * 0.1f, EX + T1 * R * 0.14f, EY - (1.f - T1 * T1) * R * 0.1f, Escuro, 2.5f);
				}
		}
		else
		{
			BQH_Circulo(Canvas, CX - R * 0.35f, CY - R * 0.15f, R * 0.09f, R * 0.12f, Escuro, 10);
			BQH_Circulo(Canvas, CX + R * 0.35f, CY - R * 0.15f, R * 0.09f, R * 0.12f, Escuro, 10);
		}
		if (Reacao < 0)
		{
			Hud->DrawLine(CX - R * 0.5f, CY - R * 0.42f, CX - R * 0.2f, CY - R * 0.34f, Escuro, 2.5f);
			Hud->DrawLine(CX + R * 0.5f, CY - R * 0.42f, CX + R * 0.2f, CY - R * 0.34f, Escuro, 2.5f);
		}
		// Boca: curva para baixo (sorriso), reta ou para cima (triste).
		const float Curva = Reacao == 2 ? 0.28f : (Reacao == 1 ? 0.16f : (Reacao == 0 ? 0.f : -0.14f));
		const float Larg = Reacao == 2 ? 0.42f : 0.32f;
		for (int32 i = 0; i < 8; i++)
		{
			const float T0 = -1.f + i / 4.f, T1 = -1.f + (i + 1) / 4.f;
			const float BY = CY + R * 0.38f;
			Hud->DrawLine(CX + T0 * R * Larg, BY + Curva * R * (1.f - T0 * T0), CX + T1 * R * Larg, BY + Curva * R * (1.f - T1 * T1), Escuro, 3.f);
		}
	}

	FLinearColor BQH_CorNota(float Nota)
	{
		if (Nota >= 90.f) return BQH_Cor(TEXT("#2e9e5b"));
		if (Nota >= 75.f) return BQH_Cor(TEXT("#7cb342"));
		if (Nota >= 55.f) return BQH_Cor(TEXT("#f39c32"));
		return BQH_Cor(TEXT("#e05545"));
	}

	const TCHAR* BQH_ABAS[] = { TEXT("Flores"), TEXT("Folhagens"), TEXT("Embrulho"), TEXT("Fita") };
	const TCHAR* BQH_CORES_ABAS[] = { TEXT("#f48fb1"), TEXT("#81c784"), TEXT("#d7a86e"), TEXT("#e57373") };
	const ECatBuque BQH_CATS[] = { ECatBuque::Flor, ECatBuque::Folhagem, ECatBuque::Embrulho, ECatBuque::Fita };
}

void ABuques::HudBotao(AHUD* Hud, UCanvas* Canvas, float X, float Y, float W, float H, const FString& Texto, const FLinearColor& Fundo,
	UFont* Fonte, float Escala, EBuqueAcao Acao, int32 Valor)
{
	FBuqueBotao B;
	B.Min = FVector2D(X, Y);
	B.Max = FVector2D(X + W, Y + H);
	B.Acao = Acao;
	B.Valor = Valor;
	const bool bSobre = Botoes.Num() == BotaoSobre;   // este botao vai entrar neste indice
	Botoes.Add(B);
	BQH_Arred(Hud, Canvas, X, Y + 3.f, W, H, H * 0.3f, BQH_Cor(TEXT("#000000"), 0.25f));
	BQH_Arred(Hud, Canvas, X, Y, W, H, H * 0.3f, bSobre ? Fundo * 1.15f : Fundo);
	const FVector2D Tm = BQH_Tam(Hud, Texto, Fonte, Escala);
	BQH_Texto(Hud, Texto, FLinearColor::White, X + (W - Tm.X) * 0.5f, Y + (H - Tm.Y) * 0.5f, Fonte, Escala);
}

void ABuques::DesenharHUD(AHUD* Hud, UCanvas* Canvas)
{
	if (!Hud || !Canvas || !M) return;
	Botoes.Reset();
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float S = FMath::Max(H / 1080.f, 0.55f);
	UFont* Fonte = GEngine ? GEngine->GetMediumFont() : nullptr;
	UFont* Pequena = GEngine ? GEngine->GetSmallFont() : nullptr;
	UFont* Grande = GEngine ? GEngine->GetLargeFont() : nullptr;

	if (bResultado) HudResultado(Hud, Canvas, S, Fonte, Pequena, Grande);
	else
	{
		HudPainel(Hud, Canvas, S, Fonte, Pequena, Grande);
		HudPostIt(Hud, Canvas, S, Fonte, Pequena, Grande);
	}

	// Topo: valor do buque, faixa do cliente, contagem e relogio.
	{
		const TArray<FItemBuque>& Cat = CatalogoBuque();
		int32 NFlores = 0, NFolhas = 0;
		for (const FHasteBuque& Hs : (bResultado ? ResultadoHastes : Bancada))
			if (Cat.IsValidIndex(Hs.Item)) (Cat[Hs.Item].Cat == ECatBuque::Flor ? NFlores : NFolhas)++;
		const int32 Mi = M->MinutoAbsoluto() % 1440;
		FString Topo = FString::Printf(TEXT("Dia %d  %02d:%02d   |   %d flores, %d folhagens   |   Valor do buque: R$ %.2f"),
			M->MinutoAbsoluto() / 1440 + 1, Mi / 60, Mi % 60, NFlores, NFolhas, bResultado ? Resultado.Preco : ValorAtual);
		if (const FPedidoBuque* P = Pedido(PedidoAtual))
			if (!bResultado)
			{
				if (P->PrecoTabela > 0.f) Topo += FString::Printf(TEXT("   (buque %s: R$ %.2f)"), *FString(APrecos::NomeTamanho(P->Tamanho)).ToLower(), P->PrecoTabela);
				else Topo += FString::Printf(TEXT("   (cliente: R$ %.0f a %.0f)"), P->PrecoMin, P->PrecoMax);
			}
		Topo = Topo.Replace(TEXT("."), TEXT(","));
		const FVector2D Tm = BQH_Tam(Hud, Topo, Fonte, S);
		BQH_Arred(Hud, Canvas, W * 0.5f - Tm.X * 0.5f - 16.f * S, 14.f * S, Tm.X + 32.f * S, Tm.Y + 14.f * S, 12.f * S, BQH_Cor(TEXT("#2b2420"), 0.75f));
		BQH_Texto(Hud, Topo, BQH_Cor(TEXT("#fff3dc")), W * 0.5f - Tm.X * 0.5f, 21.f * S, Fonte, S);
		// Avisos do jogo (estoque, confirmacoes), mais novos em cima.
		float Y = 24.f * S + Tm.Y + 18.f * S;
		const TArray<TPair<FString, float>>& Avisos = M->ListaAvisos();
		for (int32 i = Avisos.Num() - 1; i >= FMath::Max(0, Avisos.Num() - 3); i--)
		{
			const FVector2D Ta = BQH_Tam(Hud, Avisos[i].Key, Fonte, S * 0.9f);
			Hud->DrawRect(BQH_Cor(TEXT("#1d3b2a"), 0.7f), W * 0.5f - Ta.X * 0.5f - 10.f * S, Y - 3.f * S, Ta.X + 20.f * S, Ta.Y + 6.f * S);
			BQH_Texto(Hud, Avisos[i].Key, BQH_Cor(TEXT("#d8ffd8")), W * 0.5f - Ta.X * 0.5f, Y, Fonte, S * 0.9f);
			Y += Ta.Y + 10.f * S;
		}
	}

	// Rodape: ajuda.
	const FString Ajuda = bResultado
		? FString(TEXT("Enter ou clique: continuar   |   Q / Esc: sair da bancada"))
		: FString(TEXT("Clique num item e depois no buque (arraste para ajustar)  |  Espaco: espiral automatica  |  Botao direito ou A/D: girar  |  Roda: zoom  |  Z: desfazer  |  Tab: outro pedido  |  Enter: entregar  |  Q/Esc: sair"));
	const FVector2D Ta = BQH_Tam(Hud, Ajuda, Pequena, S * 1.05f);
	Hud->DrawRect(BQH_Cor(TEXT("#2b2420"), 0.6f), W * 0.5f - Ta.X * 0.5f - 12.f * S, H - Ta.Y - 22.f * S, Ta.X + 24.f * S, Ta.Y + 12.f * S);
	BQH_Texto(Hud, Ajuda, BQH_Cor(TEXT("#f4ead8")), W * 0.5f - Ta.X * 0.5f, H - Ta.Y - 16.f * S, Pequena, S * 1.05f);
}

void ABuques::HudPainel(AHUD* Hud, UCanvas* Canvas, float S, UFont* Fonte, UFont* Pequena, UFont* Grande)
{
	const float H = Canvas->ClipY;
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	// Celular: moldura laranja, tela creme, "camera" no alto.
	const float PX = 26.f * S, PY = 64.f * S, PW = 390.f * S, PH = FMath::Max(H - 130.f * S, 600.f * S);
	FBuqueBotao Area;
	Area.Min = FVector2D(PX, PY);
	Area.Max = FVector2D(PX + PW, PY + PH);
	Botoes.Add(Area);   // bloqueia o clique no buque atras do painel
	BQH_Arred(Hud, Canvas, PX + 4.f * S, PY + 8.f * S, PW, PH, 34.f * S, BQH_Cor(TEXT("#000000"), 0.22f));
	BQH_Arred(Hud, Canvas, PX, PY, PW, PH, 34.f * S, BQH_Cor(TEXT("#f39c32")));
	const float IX = PX + 14.f * S, IY = PY + 14.f * S, IW = PW - 28.f * S, IH = PH - 28.f * S;
	BQH_Arred(Hud, Canvas, IX, IY, IW, IH, 24.f * S, BQH_Cor(TEXT("#fff8ee")));
	BQH_Arred(Hud, Canvas, PX + PW * 0.5f - 40.f * S, IY + 8.f * S, 80.f * S, 12.f * S, 6.f * S, BQH_Cor(TEXT("#e8d9c4")));

	// Abas: quatro botoes redondos com icone e nome.
	const float AbaY = IY + 62.f * S, AbaR = 27.f * S;
	for (int32 a = 0; a < 4; a++)
	{
		const float CX = IX + IW * (a + 0.5f) / 4.f;
		FBuqueBotao B;
		B.Min = FVector2D(CX - AbaR - 6.f * S, AbaY - AbaR - 6.f * S);
		B.Max = FVector2D(CX + AbaR + 6.f * S, AbaY + AbaR + 26.f * S);
		B.Acao = EBuqueAcao::Aba;
		B.Valor = a;
		const bool bSobre = Botoes.Num() == BotaoSobre;
		Botoes.Add(B);
		if (a == Aba) BQH_Circulo(Canvas, CX, AbaY, AbaR + 5.f * S, AbaR + 5.f * S, BQH_Cor(TEXT("#5b7bd5")), 28);
		BQH_Circulo(Canvas, CX, AbaY, AbaR, AbaR, bSobre ? BQH_Cor(BQH_CORES_ABAS[a]) * 1.1f : BQH_Cor(BQH_CORES_ABAS[a]), 28);
		// Icone da aba: o primeiro item da categoria com cor branca.
		FItemBuque Icone = Cat[0];
		for (const FItemBuque& It : Cat)
			if (It.Cat == BQH_CATS[a])
			{
				Icone = It;
				break;
			}
		Icone.CorHex = TEXT("#ffffff");
		BQH_Icone(Hud, Canvas, Icone, CX, AbaY, AbaR * 0.6f);
		BQH_Centro(Hud, BQH_ABAS[a], BQH_Cor(a == Aba ? TEXT("#3d4f8f") : TEXT("#7a6a5c")), CX, AbaY + AbaR + 4.f * S, Pequena, S);
	}

	// Barra da categoria.
	const float BarY = AbaY + AbaR + 30.f * S;
	BQH_Arred(Hud, Canvas, IX + 10.f * S, BarY, IW - 20.f * S, 34.f * S, 12.f * S, BQH_Cor(TEXT("#5b7bd5")));
	BQH_Centro(Hud, FString(BQH_ABAS[Aba]).ToUpper(), FLinearColor::White, IX + IW * 0.5f, BarY + 7.f * S, Fonte, S);

	// Grade de itens da aba (3 colunas).
	TArray<int32> Itens;
	for (int32 i = 0; i < Cat.Num(); i++)
		if (Cat[i].Cat == BQH_CATS[FMath::Clamp(Aba, 0, 3)]) Itens.Add(i);
	const float Gap = 10.f * S;
	const float GX = IX + 10.f * S, GY = BarY + 46.f * S, GW = IW - 20.f * S;
	const float GH = IY + IH - 70.f * S - GY;
	const int32 Colunas = 3;
	const int32 Linhas = FMath::Max(1, (Itens.Num() + Colunas - 1) / Colunas);
	const float CW = (GW - Gap * (Colunas - 1)) / Colunas;
	const float CH = FMath::Min(CW * 1.25f, (GH - Gap * (Linhas - 1)) / Linhas);
	for (int32 n = 0; n < Itens.Num(); n++)
	{
		const int32 Item = Itens[n];
		const FItemBuque& It = Cat[Item];
		const float X = GX + (n % Colunas) * (CW + Gap), Y = GY + (n / Colunas) * (CH + Gap);
		FBuqueBotao B;
		B.Min = FVector2D(X, Y);
		B.Max = FVector2D(X + CW, Y + CH);
		B.Acao = EBuqueAcao::Item;
		B.Valor = Item;
		const bool bSobre = Botoes.Num() == BotaoSobre;
		Botoes.Add(B);
		const int32 Tem = M->Estoque(It.Id);
		const bool bEscolhido = Item == ItemSel || Item == EmbrulhoSel || Item == FitaSel;
		if (bEscolhido) BQH_Arred(Hud, Canvas, X - 4.f * S, Y - 4.f * S, CW + 8.f * S, CH + 8.f * S, 16.f * S, BQH_Cor(TEXT("#f39c32")));
		BQH_Arred(Hud, Canvas, X, Y, CW, CH, 13.f * S, Tem > 0 ? (bSobre ? BQH_Cor(TEXT("#fff3c4")) : BQH_Cor(TEXT("#ffffff"))) : BQH_Cor(TEXT("#ece7e1")));
		const float R = FMath::Min(CW, CH) * 0.2f;
		BQH_Icone(Hud, Canvas, It, X + CW * 0.5f, Y + R + 12.f * S, R);
		const TArray<FString> Nome = BQH_Quebrar(Hud, It.Nome, Pequena, S * 0.95f, CW - 10.f * S);
		float TY = Y + 2.f * R + 20.f * S;
		for (int32 l = 0; l < FMath::Min(2, Nome.Num()); l++)
		{
			BQH_Centro(Hud, Nome[l], BQH_Cor(Tem > 0 ? TEXT("#4a3b30") : TEXT("#a39a90")), X + CW * 0.5f, TY, Pequena, S * 0.95f);
			TY += 15.f * S;
		}
		const FString Qtd = Tem > 0 ? FString::Printf(TEXT("x%d"), Tem) : FString(TEXT("sem estoque"));
		const FVector2D Tq = BQH_Tam(Hud, Qtd, Pequena, S * 0.9f);
		BQH_Texto(Hud, Qtd, BQH_Cor(Tem > 0 ? TEXT("#2e7d4f") : TEXT("#c0392b")), X + CW - Tq.X - 7.f * S, Y + CH - Tq.Y - 5.f * S, Pequena, S * 0.9f);
		BQH_Texto(Hud, FString::Printf(TEXT("+R$%.0f"), It.ValorBuque), BQH_Cor(TEXT("#9b8573")), X + 7.f * S, Y + CH - Tq.Y - 5.f * S, Pequena, S * 0.9f);
	}

	// Rodape do celular: o que fazer agora.
	FString Dica;
	if (Cat.IsValidIndex(ItemSel) && (Aba == 0 || Aba == 1))
		Dica = FString::Printf(TEXT("%s: clique no buque (Espaco: espiral)"), Cat[ItemSel].Nome);
	else if (Aba == 2) Dica = TEXT("Clique num papel para embrulhar (de novo: tira)");
	else if (Aba == 3) Dica = TEXT("Clique numa fita para o laco (de novo: tira)");
	else Dica = TEXT("Escolha uma flor e clique no buque");
	const TArray<FString> LinhasDica = BQH_Quebrar(Hud, Dica, Pequena, S, IW - 24.f * S);
	float DY = IY + IH - 58.f * S;
	for (const FString& L : LinhasDica)
	{
		BQH_Centro(Hud, L, BQH_Cor(TEXT("#7a6a5c")), IX + IW * 0.5f, DY, Pequena, S);
		DY += 17.f * S;
	}
}

void ABuques::HudPostIt(AHUD* Hud, UCanvas* Canvas, float S, UFont* Fonte, UFont* Pequena, UFont* Grande)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float QW = 360.f * S, QX = W - QW - 30.f * S, QY = 70.f * S;
	const FPedidoBuque* P = Pedido(PedidoAtual);
	// Altura do post-it pelo conteudo.
	const float Linha = 24.f * S;
	const int32 NLinhas = P ? 6 + Faltas.Num() : 2;
	const float QH = 40.f * S + NLinhas * Linha;
	FBuqueBotao Area;
	Area.Min = FVector2D(QX, QY - 20.f * S);
	Area.Max = FVector2D(QX + QW, QY + QH);
	Botoes.Add(Area);
	Hud->DrawRect(BQH_Cor(TEXT("#000000"), 0.22f), QX + 6.f * S, QY + 8.f * S, QW, QH);
	const TCHAR* CorPapel = (P && P->Quem.IsValid()) ? TEXT("#ffc1d3") : ((P && P->bTelefone) ? TEXT("#cdeefc") : TEXT("#fff38a"));
	Hud->DrawRect(BQH_Cor(CorPapel), QX, QY, QW, QH);
	Hud->DrawRect(BQH_Cor(TEXT("#000000"), 0.06f), QX, QY, QW, 30.f * S);   // faixa da cola
	BQH_Circulo(Canvas, QX + QW * 0.5f, QY + 4.f * S, 9.f * S, 9.f * S, BQH_Cor(TEXT("#d32f2f")), 16);
	BQH_Circulo(Canvas, QX + QW * 0.5f - 2.f * S, QY + 2.f * S, 3.f * S, 3.f * S, BQH_Cor(TEXT("#ff8a80")), 10);
	const FLinearColor Tinta = BQH_Cor(TEXT("#2d2d5a"));
	const float X = QX + 18.f * S;
	float Y = QY + 22.f * S;
	if (!P)
	{
		BQH_Texto(Hud, TEXT("Nenhum pedido na fila."), Tinta, X, Y, Fonte, S);
		return;
	}
	const int32 Agora = M->MinutoAbsoluto();
	BQH_Texto(Hud, FString::Printf(TEXT("#%d  %s"), P->Id, *P->Cliente), Tinta, X, Y, Grande, S * 0.8f);
	Y += Linha * 1.4f;
	BQH_Texto(Hud, FString::Printf(TEXT("Ocasiao: %s"), *NomeOcasiao(P->Ocasiao)), Tinta, X, Y, Fonte, S);
	Y += Linha;
	const FString Quando = P->Quem.IsValid() ? FString(TEXT("Esperando na loja!")) : FString::Printf(TEXT("Retirada: %s%s"), *TextoPrazo(P->Prazo), Agora > P->Prazo ? TEXT(" (ATRASADO)") : TEXT(""));
	BQH_Texto(Hud, Quando, (P->Quem.IsValid() || Agora > P->Prazo) ? BQH_Cor(TEXT("#c62828")) : Tinta, X, Y, Fonte, S);
	Y += Linha;
	Hud->DrawLine(X, Y + 4.f * S, QX + QW - 18.f * S, Y + 4.f * S, BQH_Cor(TEXT("#2d2d5a"), 0.3f), 1.f);
	Y += 10.f * S;
	BQH_Texto(Hud, TEXT("O que falta:"), Tinta, X, Y, Fonte, S);
	Y += Linha;
	for (const FBuqueFalta& F : Faltas)
	{
		const float Q = 14.f * S;
		Hud->DrawRect(BQH_Cor(TEXT("#2d2d5a"), 0.6f), X, Y + 2.f * S, Q, Q);
		Hud->DrawRect(BQH_Cor(CorPapel), X + 2.f * S, Y + 4.f * S, Q - 4.f * S, Q - 4.f * S);
		if (F.bOk)
		{
			const FLinearColor Verde = BQH_Cor(TEXT("#2e9e5b"));
			Hud->DrawLine(X + 2.f * S, Y + 9.f * S, X + 6.f * S, Y + 14.f * S, Verde, 3.f);
			Hud->DrawLine(X + 6.f * S, Y + 14.f * S, X + 16.f * S, Y, Verde, 3.f);
		}
		BQH_Texto(Hud, F.Texto, F.bOk ? BQH_Cor(TEXT("#5c6b5c")) : Tinta, X + Q + 10.f * S, Y, Fonte, S * 0.95f);
		if (F.bOk)
		{
			const FVector2D Tm = BQH_Tam(Hud, F.Texto, Fonte, S * 0.95f);
			Hud->DrawLine(X + Q + 10.f * S, Y + Tm.Y * 0.55f, X + Q + 10.f * S + Tm.X, Y + Tm.Y * 0.55f, BQH_Cor(TEXT("#5c6b5c"), 0.7f), 1.5f);
		}
		Y += Linha;
	}

	// Fila de pedidos (clique para trocar).
	float FY = QY + QH + 22.f * S;
	const TArray<int32> Fila = FilaPrioridade();
	Hud->DrawRect(BQH_Cor(TEXT("#2b2420"), 0.7f), QX, FY - 2.f * S, QW, Linha - 2.f * S);
	BQH_Texto(Hud, FString::Printf(TEXT("Fila de pedidos (%d)  -  Tab troca"), Fila.Num()), BQH_Cor(TEXT("#ffe9b0")), QX + 10.f * S, FY, Fonte, S * 0.9f);
	FY += Linha;
	for (int32 i = 0; i < FMath::Min(Fila.Num(), 5); i++)
	{
		const FPedidoBuque* F = Pedido(Fila[i]);
		if (!F) continue;
		FBuqueBotao B;
		B.Min = FVector2D(QX, FY - 2.f * S);
		B.Max = FVector2D(QX + QW, FY + Linha - 4.f * S);
		B.Acao = EBuqueAcao::Pedido;
		B.Valor = F->Id;
		const bool bSobre = Botoes.Num() == BotaoSobre;
		Botoes.Add(B);
		const bool bAtual = F->Id == PedidoAtual;
		Hud->DrawRect(bAtual ? BQH_Cor(TEXT("#f39c32"), 0.85f) : BQH_Cor(TEXT("#2b2420"), bSobre ? 0.75f : 0.55f), QX, FY - 2.f * S, QW, Linha - 2.f * S);
		const FString T = FString::Printf(TEXT("%d. %s  -  %s"), i + 1, *F->Cliente, F->Quem.IsValid() ? TEXT("esperando") : *TextoPrazo(F->Prazo));
		BQH_Texto(Hud, T, FLinearColor::White, QX + 10.f * S, FY, Fonte, S * 0.9f);
		FY += Linha;
	}

	// Botoes.
	const float BH = 46.f * S, BW = (QW - 20.f * S) / 3.f;
	const float BY = FMath::Min(FY + 16.f * S, H - BH - 70.f * S);
	HudBotao(Hud, Canvas, QX, BY, BW, BH, TEXT("Desfazer (Z)"), BQH_Cor(TEXT("#8d7b6a")), Fonte, S, EBuqueAcao::Desfazer, 0);
	HudBotao(Hud, Canvas, QX + BW + 10.f * S, BY, BW, BH, bConfirmarEntrega ? TEXT("Confirmar!") : TEXT("Entregar"), BQH_Cor(TEXT("#2e9e5b")), Fonte, S, EBuqueAcao::Entregar, 0);
	HudBotao(Hud, Canvas, QX + 2.f * (BW + 10.f * S), BY, BW, BH, TEXT("Sair (Q)"), BQH_Cor(TEXT("#c0584a")), Fonte, S, EBuqueAcao::Sair, 0);
}

void ABuques::HudResultado(AHUD* Hud, UCanvas* Canvas, float S, UFont* Fonte, UFont* Pequena, UFont* Grande)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const FPedidoBuque* P = Pedido(Resultado.Pedido);
	const float CW = 520.f * S, CX = W - CW - 34.f * S, CY = 70.f * S;
	const float CH = FMath::Min(H - 150.f * S, 860.f * S);
	FBuqueBotao Area;
	Area.Min = FVector2D(CX, CY);
	Area.Max = FVector2D(CX + CW, CY + CH);
	Botoes.Add(Area);
	BQH_Arred(Hud, Canvas, CX + 6.f * S, CY + 10.f * S, CW, CH, 26.f * S, BQH_Cor(TEXT("#000000"), 0.25f));
	BQH_Arred(Hud, Canvas, CX, CY, CW, CH, 26.f * S, BQH_Cor(TEXT("#fffaf2")));
	const FLinearColor Tinta = BQH_Cor(TEXT("#3b2f28"));
	const FLinearColor Suave = BQH_Cor(TEXT("#8a7768"));
	float Y = CY + 22.f * S;
	const float X = CX + 26.f * S;
	BQH_Texto(Hud, Resultado.bTelefone ? TEXT("RECADO DO CLIENTE") : TEXT("AVALIACAO DO CLIENTE"), Suave, X, Y, Pequena, S * 1.1f);
	Y += 24.f * S;

	// Rosto, nome e a nota grande.
	const float R = 46.f * S;
	BQH_Rosto(Hud, Canvas, X + R, Y + R, R, Resultado.Reacao);
	BQH_Texto(Hud, Resultado.Cliente, Tinta, X + 2.f * R + 20.f * S, Y + 4.f * S, Grande, S * 0.85f);
	const FString Pct = FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Resultado.Nota));
	BQH_Texto(Hud, Pct, BQH_CorNota(Resultado.Nota), X + 2.f * R + 20.f * S, Y + 36.f * S, Grande, S * 1.9f);
	Y += 2.f * R + 16.f * S;
	// Barra da nota.
	const float BW = CW - 52.f * S;
	BQH_Arred(Hud, Canvas, X, Y, BW, 14.f * S, 7.f * S, BQH_Cor(TEXT("#eadfd2")));
	if (Resultado.Nota > 1.f) BQH_Arred(Hud, Canvas, X, Y, BW * Resultado.Nota / 100.f, 14.f * S, 7.f * S, BQH_CorNota(Resultado.Nota));
	Y += 28.f * S;

	// Balao de fala.
	TArray<FString> Fala = BQH_Quebrar(Hud, FString::Printf(TEXT("\"%s\""), *Resultado.Mensagem), Fonte, S * 1.05f, BW - 30.f * S);
	Fala.Append(BQH_Quebrar(Hud, Resultado.Comentario, Fonte, S * 0.95f, BW - 30.f * S));
	const float BalaoH = 18.f * S + Fala.Num() * 24.f * S;
	BQH_Arred(Hud, Canvas, X, Y, BW, BalaoH, 16.f * S, BQH_Cor(TEXT("#f1e6d8")));
	float FY = Y + 10.f * S;
	for (int32 i = 0; i < Fala.Num(); i++)
	{
		BQH_Texto(Hud, Fala[i], i == 0 ? Tinta : Suave, X + 15.f * S, FY, Fonte, S * (i == 0 ? 1.05f : 0.95f));
		FY += 24.f * S;
	}
	Y += BalaoH + 16.f * S;

	// Criterios.
	for (const FCriterioBuque& C : Resultado.Criterios)
	{
		BQH_Texto(Hud, C.Nome, Tinta, X, Y, Pequena, S * 1.05f);
		const float BX = X + 190.f * S, BL = BW - 190.f * S - 70.f * S;
		Hud->DrawRect(BQH_Cor(TEXT("#eadfd2")), BX, Y + 4.f * S, BL, 10.f * S);
		Hud->DrawRect(BQH_CorNota(C.Valor * 100.f), BX, Y + 4.f * S, BL * C.Valor, 10.f * S);
		BQH_Texto(Hud, FString::Printf(TEXT("%.0f/%.0f"), C.Valor * C.Peso, C.Peso), Suave, BX + BL + 10.f * S, Y, Pequena, S * 1.05f);
		Y += 22.f * S;
	}
	Y += 10.f * S;

	// Pagamento.
	FString Pagamento = FString::Printf(TEXT("Valor ajustado pela nota: %s"), *FString::Printf(TEXT("R$ %.2f"), Resultado.Preco).Replace(TEXT("."), TEXT(",")));
	BQH_Texto(Hud, Pagamento, Tinta, X, Y, Fonte, S);
	Y += 24.f * S;
	if (Resultado.Gorjeta > 0.f)
	{
		BQH_Texto(Hud, FString::Printf(TEXT("Gorjeta: %s"), *FString::Printf(TEXT("R$ %.2f"), Resultado.Gorjeta).Replace(TEXT("."), TEXT(","))), BQH_Cor(TEXT("#2e9e5b")), X, Y, Fonte, S);
		Y += 24.f * S;
	}
	BQH_Texto(Hud, FString::Printf(TEXT("Reputacao: %+.1f"), Resultado.Reputacao).Replace(TEXT("."), TEXT(",")),
		Resultado.Reputacao >= 0.f ? BQH_Cor(TEXT("#2e9e5b")) : BQH_Cor(TEXT("#c0392b")), X, Y, Fonte, S);
	Y += 24.f * S;
	FString Como;
	if (P && P->Quem.IsValid()) Como = FString::Printf(TEXT("%s esta na loja: recebe no balcao e paga la."), *P->Cliente);
	else if (P) Como = FString::Printf(TEXT("Na prateleira de retirada. Paga quando vier buscar (%s)."), *TextoPrazo(P->Prazo));
	for (const FString& L : BQH_Quebrar(Hud, Como, Pequena, S * 1.05f, BW))
	{
		BQH_Texto(Hud, L, Suave, X, Y, Pequena, S * 1.05f);
		Y += 18.f * S;
	}

	// Continuar.
	const bool bMais = FilaPrioridade().Num() > 0;
	const float BH = 50.f * S;
	HudBotao(Hud, Canvas, X, CY + CH - BH - 20.f * S, BW, BH, bMais ? TEXT("Proximo pedido (Enter)") : TEXT("Concluir (Enter)"),
		BQH_Cor(TEXT("#2e9e5b")), Fonte, S * 1.1f, EBuqueAcao::Continuar, 0);
}
