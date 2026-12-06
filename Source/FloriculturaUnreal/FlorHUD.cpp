// HUD principal (agente UI): tudo desenhado com o FlorUI (icones, cartoes, barras, selos). Menos texto, mais icone:
// dinheiro com moeda e deltas animados, relogio, selos de status, cartao da mira, toasts, vaso na mao, buques e teclas.
#include "FlorHUD.h"
#include "FlorUI.h"
#include "JogadorFP.h"
#include "MundoFlor.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Buques.h"
#include "Loja.h"
#include "PainelEstufas.h"
#include "MuralLoja.h"
#include "Assistente.h"
#include "Manuseaveis.h"
#include "Apresentacao.h"
#include "Crescimento.h"
#include "Carrinho.h"

namespace
{
	constexpr float HUD_MARGEM = 20.f;            // distancia das bordas da tela
	constexpr float HUD_PILULA = 52.f;            // altura da pilula do dinheiro e do relogio
	constexpr float HUD_SELO = 34.f;              // altura dos selos de status
	constexpr float HUD_DELTA_VIDA = 1.8f;        // s que o "+R$" fica subindo
	constexpr float HUD_DELTA_JUNTA = 0.4f;       // s: mudancas seguidas do mesmo sinal viram um numero so
	constexpr float HUD_DELTA_SOBE = 46.f;        // px que o delta sobe
	constexpr float HUD_TOAST_LARG = 400.f;       // largura maxima de um toast
	constexpr float HUD_TOAST_ENTRA = 0.25f;      // s deslizando para dentro
	constexpr float HUD_TOAST_SAI = 0.6f;         // s sumindo no fim
	constexpr float HUD_TOAST_VIDA = 6.f;         // igual ao AMundoFlor::Avisar
	constexpr int32 HUD_TOAST_MAX = 4;
	constexpr float HUD_TECLAS_TUDO = 45.f;       // s de jogo mostrando todas as teclas; depois so as globais

	/** Pilula escura com icone e texto; devolve a largura. Y e o topo. */
	float HUD_Pilula(UCanvas* C, float X, float Y, float Alt, EFlorIcone I, const FString& T, float Tam, const FLinearColor& CorTexto, const FLinearColor& Fundo)
	{
		const float S = FlorUI::Escala(C);
		const float WI = I != EFlorIcone::Nenhum ? Alt * 0.78f : 0.f;
		const float WT = FlorUI::Largura(C, T, Tam);
		const float W = Alt * 0.35f + WI + (WI > 0.f ? 6.f * S : 0.f) + WT + Alt * 0.45f;
		FlorUI::Cartao(C, X, Y, W, Alt, Fundo, FLinearColor(1.f, 1.f, 1.f, 0.07f), Alt * 0.5f / S);
		float XT = X + Alt * 0.35f;
		if (I != EFlorIcone::Nenhum)
		{
			FlorUI::Icone(C, I, XT + WI * 0.5f, Y + Alt * 0.5f, WI);
			XT += WI + 6.f * S;
		}
		FlorUI::Texto(C, T, XT, Y + (Alt - Tam) * 0.5f - Tam * 0.05f, Tam, CorTexto);
		return W;
	}

	FString HUD_Prazo(int32 Prazo, int32 Agora)
	{
		const int32 DiaP = Prazo / 1440, DiaA = Agora / 1440;
		if (DiaP == DiaA) return FlorUI::Hora(Prazo);
		if (DiaP == DiaA + 1) return TEXT("amanha ") + FlorUI::Hora(Prazo);
		return FString::Printf(TEXT("dia %d %s"), DiaP + 1, *FlorUI::Hora(Prazo));
	}
}

void AFlorHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;
	UCanvas* C = Canvas;
	const float W = C->ClipX, H = C->ClipY;
	const float S = FlorUI::Escala(C);
	UWorld* Mundo0 = GetWorld();
	const float Agora = Mundo0 ? Mundo0->GetRealTimeSeconds() : 0.f;
	const float Dt = Mundo0 ? Mundo0->GetDeltaSeconds() : 0.016f;
	AMundoFlor* Mundo = nullptr;
	for (TActorIterator<AMundoFlor> It(Mundo0); It; ++It) Mundo = *It;
	// Apresentacao (agente ONBOARDING): legendas, faixas e pergunta no lugar de todo o HUD enquanto toca.
	if (Mundo && Mundo->Apresentacao && Mundo->Apresentacao->Ativa())
	{
		Mundo->Apresentacao->DesenharHUD(this, C);
		return;
	}
	// Telas cheias de outros modulos (cada uma desenha so a sua).
	if (Mundo && Mundo->Buques && Mundo->Buques->EmMontagem())
	{
		Mundo->Buques->DesenharHUD(this, C);
		return;
	}
	if (Mundo && Mundo->Loja && Mundo->Loja->QuadroAberto())
	{
		Mundo->Loja->DesenharQuadro(this, C);
		return;
	}
	// Tela de detalhe do painel das estufas (agente ESTUFAS-PAINEL): tela propria com o mouse.
	if (Mundo && Mundo->PainelEstufas && Mundo->PainelEstufas->TelaAberta())
	{
		Mundo->PainelEstufas->DesenharTela(this, C);
		return;
	}
	// Mural da loja em tela cheia (agente UI).
	if (Mundo && Mundo->Mural && Mundo->Mural->TelaAberta())
	{
		Mundo->Mural->DesenharTela(C);
		return;
	}
	// Carrinho de flores (agente LOGISTICA): tela de carregar/descarregar com o mouse.
	if (Mundo && Mundo->Carrinhos && Mundo->Carrinhos->TelaAberta())
	{
		Mundo->Carrinhos->DesenharTela(this, C);
		return;
	}

	AJogadorFP* J = Cast<AJogadorFP>(GetOwningPawn());
	float LimiteBaixo = H - 60.f * S;   // o cartao da mira nao desce abaixo disto (nem cobre o cartao do vaso na mao)
	const bool bAlvo = J && !J->Dica.IsEmpty();
	// Temporizador das plantas (agente CULTIVO/UI): aneis com o tempo sobre os vasos perto, embaixo da mira e dos cartoes.
	if (Mundo && Mundo->Crescimento) Mundo->Crescimento->DesenharHUD(this, C);
	DesenharMira(bAlvo);
	if (Mundo)
	{
		const FFlorStatus St = Mundo->Status();
		AtualizarSaldo(St.Saldo, Agora, Dt);
		DesenharStatus(St, Agora);
		DesenharAvisos(Mundo, Agora);
		DesenharBuques(Mundo);
		// Assistente (agente FACILITACAO): cartao "Proximo passo"/tutorial embaixo dos selos e seta na borda da tela.
		if (Mundo->Assistente) Mundo->Assistente->DesenharHUD(this, C);
		// Carrinho de flores (agente LOGISTICA): com muitos vasos prontos, destaca um carrinho vazio (ate a primeira vez).
		if (Mundo->Carrinhos) Mundo->Carrinhos->DesenharHUD(this, C);
		// Proximo passo do assistente/onboarding (FlorUI::ProximoPasso): cartao embaixo do status e destaque no mundo.
		if (const FFlorPasso* Passo = FlorUI::PassoAtual(this))
		{
			FlorUI::DesenharPasso(C, *Passo, HUD_MARGEM * S, (18.f + HUD_PILULA + 8.f + HUD_SELO + 16.f) * S, Agora);
			if (Passo->bTemAlvo)
				FlorUI::DestacarNoMundo(C, GetOwningPlayerController(), Passo->Alvo, Passo->RotuloAlvo, FlorUI::CorSemaforo(Passo->Cor), Agora);
		}
		// Vaso na mao: cartao pequeno embaixo, no meio.
		FString Mao = Mundo->TextoMao();
		// Sem vaso na mao: ferramenta, papel ou fita pegos de uma gaveta (Manuseaveis.h).
		if (Mao.IsEmpty() && Mundo->Loja && Mundo->Loja->Manuseaveis()) Mao = Mundo->Loja->Manuseaveis()->TextoMao();
		if (!Mao.IsEmpty())
		{
			const FFlorCartao CM = FFlorCartao::Ler(Mao);
			const FVector2D Tam = CM.Medir(C, S);
			const float TopoMao = H - static_cast<float>(Tam.Y) - 70.f * S;
			CM.Desenhar(C, W * 0.5f - static_cast<float>(Tam.X) * 0.5f, TopoMao, S);
			LimiteBaixo = TopoMao - 10.f * S;
		}
	}
	DesenharTeclas(Agora);
	// Cartao do que esta na mira: ao lado da mira (nao cobre o alvo), sem sair da tela.
	if (bAlvo)
	{
		if (J->Dica != DicaLida || EscalaDica != S)
		{
			DicaLida = J->Dica;
			EscalaDica = S;
			CartaoDica = FFlorCartao::Ler(J->Dica);
			TamDica = CartaoDica.Medir(C, S);
		}
		const FFlorCartao& CD = CartaoDica;
		const float TW = static_cast<float>(TamDica.X), TH = static_cast<float>(TamDica.Y);
		float X = W * 0.5f + 34.f * S;
		float Y = H * 0.5f - 14.f * S;
		if (X + TW > W - HUD_MARGEM * S) X = W * 0.5f - 34.f * S - TW;
		if (Y + TH > LimiteBaixo) Y = FMath::Max(HUD_MARGEM * S, LimiteBaixo - TH);
		CD.Desenhar(C, X, Y, S);
	}
}

void AFlorHUD::AtualizarSaldo(float Saldo, float Agora, float Dt)
{
	if (!bSaldoIniciado)
	{
		bSaldoIniciado = true;
		SaldoVisto = Saldo;
		SaldoMostrado = Saldo;
		return;
	}
	const float Dif = Saldo - SaldoVisto;
	if (FMath::Abs(Dif) >= 0.005f)
	{
		SaldoVisto = Saldo;
		PulsoSaldo = Agora;
		// Mesmo sinal e logo em seguida: soma no ultimo numero (uma venda com imposto vira um "+" so).
		if (Deltas.Num() > 0 && Agora - Deltas.Last().Inicio < HUD_DELTA_JUNTA && (Deltas.Last().Valor > 0.f) == (Dif > 0.f))
		{
			Deltas.Last().Valor += Dif;
			Deltas.Last().Inicio = Agora;
		}
		else
		{
			FFlorDeltaSaldo D;
			D.Valor = Dif;
			D.Inicio = Agora;
			Deltas.Add(D);
		}
	}
	for (int32 i = Deltas.Num() - 1; i >= 0; i--)
		if (Agora - Deltas[i].Inicio > HUD_DELTA_VIDA) Deltas.RemoveAt(i);
	// O numero "corre" ate o saldo real (contador de jogo).
	SaldoMostrado = FMath::FInterpTo(SaldoMostrado, Saldo, Dt, 9.f);
	if (FMath::Abs(SaldoMostrado - Saldo) < 0.01f) SaldoMostrado = Saldo;
}

void AFlorHUD::DesenharStatus(const FFlorStatus& St, float Agora)
{
	UCanvas* C = Canvas;
	const float S = FlorUI::Escala(C);
	const float X0 = HUD_MARGEM * S, Y0 = 18.f * S;
	const float Alt = HUD_PILULA * S;

	// ---- Dinheiro: moeda grande + saldo (vermelho se negativo); a moeda pula quando muda ----
	const float Pulo = FMath::Clamp(1.f - (Agora - PulsoSaldo) / 0.35f, 0.f, 1.f);
	const float TamMoeda = Alt * (0.86f + 0.18f * FMath::Sin(Pulo * UE_PI));
	const FString TxtSaldo = FlorUI::Reais(SaldoMostrado);
	const float TamNum = FlorUI::TAM_NUMERO * S;
	const float WS = FlorUI::Largura(C, TxtSaldo, TamNum);
	const float WD = Alt + 8.f * S + WS + Alt * 0.5f;
	FlorUI::Cartao(C, X0, Y0, WD, Alt, FlorUI::Painel, FLinearColor(1.f, 0.85f, 0.3f, 0.25f * (0.4f + Pulo)), HUD_PILULA * 0.5f);
	FlorUI::Icone(C, EFlorIcone::Moeda, X0 + Alt * 0.55f, Y0 + Alt * 0.5f, TamMoeda);
	FlorUI::Texto(C, TxtSaldo, X0 + Alt + 8.f * S, Y0 + (Alt - TamNum) * 0.5f - TamNum * 0.05f, TamNum, St.Saldo < 0.f ? FlorUI::Coral : FlorUI::Creme);
	// Deltas subindo ao lado do saldo.
	for (int32 i = 0; i < Deltas.Num(); i++)
	{
		const float T = FMath::Clamp((Agora - Deltas[i].Inicio) / HUD_DELTA_VIDA, 0.f, 1.f);
		const float Alfa = T < 0.7f ? 1.f : 1.f - (T - 0.7f) / 0.3f;
		const bool bMais = Deltas[i].Valor > 0.f;
		const FLinearColor Cor = FlorUI::ComAlfa(bMais ? FlorUI::VerdeClaro : FlorUI::Coral, Alfa);
		const float Tam = FlorUI::TAM_TITULO * S * (T < 0.12f ? 0.8f + T / 0.12f * 0.25f : 1.05f - FMath::Min(0.05f, T * 0.1f));
		const float YD = Y0 + Alt * 0.5f - Tam * 0.5f - T * HUD_DELTA_SOBE * S + (i - (Deltas.Num() - 1)) * Tam * 1.1f;
		FlorUI::Texto(C, FlorUI::Reais(Deltas[i].Valor, true), X0 + WD + 10.f * S, YD, Tam, Cor);
	}

	// ---- Relogio: sol/lua + hora grande, dia e estacao embaixo, velocidade ----
	float XR = X0 + WD + 12.f * S;
	if (Deltas.Num() > 0) XR += 150.f * S;   // abre espaco para o delta
	const bool bDia = St.MinutoDoDia >= 6 * 60 && St.MinutoDoDia < 18 * 60;
	const FString TxtHora = FlorUI::Hora(St.MinutoDoDia);
	const FString TxtDia = FString::Printf(TEXT("Dia %d  %s"), St.Dia, *St.Estacao);
	const float TamHora = FlorUI::TAM_NUMERO * S * 0.92f, TamDia = FlorUI::TAM_PEQUENO * S;
	const float WH = FMath::Max(FlorUI::Largura(C, TxtHora, TamHora), FlorUI::Largura(C, TxtDia, TamDia));
	const float WR = Alt + 6.f * S + WH + Alt * 0.4f;
	FlorUI::Cartao(C, XR, Y0, WR, Alt, FlorUI::Painel, FLinearColor(1.f, 1.f, 1.f, 0.07f), HUD_PILULA * 0.5f);
	FlorUI::Icone(C, bDia ? EFlorIcone::Sol : EFlorIcone::Lua, XR + Alt * 0.55f, Y0 + Alt * 0.5f, Alt * 0.78f);
	FlorUI::Texto(C, TxtHora, XR + Alt + 6.f * S, Y0 + 3.f * S, TamHora, FlorUI::Creme);
	FlorUI::Texto(C, TxtDia, XR + Alt + 6.f * S, Y0 + Alt - TamDia - 5.f * S, TamDia, FlorUI::Hex(TEXT("#b9c9bf")));
	if (St.Velocidade > 1)
		HUD_Pilula(C, XR + WR + 8.f * S, Y0 + (Alt - HUD_SELO * S) * 0.5f, HUD_SELO * S, EFlorIcone::Velocidade,
			FString::Printf(TEXT("%dx"), St.Velocidade), FlorUI::TAM_TEXTO * S, FlorUI::Amarelo, FlorUI::Painel);

	// ---- Selos de status (icone + numero) ----
	const float YS = Y0 + Alt + 8.f * S;
	const float AS = HUD_SELO * S, TS = FlorUI::TAM_TEXTO * S, G = 6.f * S;
	float XS = X0;
	XS += HUD_Pilula(C, XS, YS, AS, EFlorIcone::Estrela, FString::Printf(TEXT("%d"), FMath::RoundToInt(St.Reputacao)), TS, FlorUI::Creme, FlorUI::Painel) + G;
	XS += HUD_Pilula(C, XS, YS, AS, EFlorIcone::Carrinho, FlorUI::ReaisCurto(St.VendasHoje), TS, FlorUI::Creme, FlorUI::Painel) + G;
	{
		// Irrigacao: AUTO verde / MANUAL laranja; pisca azul enquanto rega.
		const float Onda = St.bRegando ? 0.5f + 0.5f * FMath::Sin(Agora * 6.f) : 0.f;
		const FLinearColor Fundo = St.bRegando ? FLinearColor::LerpUsingHSV(FlorUI::Painel, FlorUI::ComAlfa(FlorUI::Azul, 0.9f), Onda * 0.6f) : FlorUI::Painel;
		XS += HUD_Pilula(C, XS, YS, AS, St.bRegando ? EFlorIcone::Gota : (St.bIrrigacaoAuto ? EFlorIcone::Relogio : EFlorIcone::Regador),
			St.bRegando ? FString(TEXT("Regando")) : FString(St.bIrrigacaoAuto ? TEXT("Auto") : TEXT("Manual")), TS,
			St.bIrrigacaoAuto ? FlorUI::VerdeClaro : FlorUI::Laranja, Fundo) + G;
	}
	XS += HUD_Pilula(C, XS, YS, AS, EFlorIcone::Pessoa, St.bAjudante ? St.Ajudante : FString(TEXT("[H]")), TS,
		St.bAjudante ? FlorUI::Creme : FlorUI::Cinza, FlorUI::Painel) + G;
	XS += HUD_Pilula(C, XS, YS, AS, EFlorIcone::Estufa, FString::Printf(TEXT("%d"), St.ProntosEstufa), TS, FlorUI::Creme, FlorUI::Painel) + G;
	XS += HUD_Pilula(C, XS, YS, AS, EFlorIcone::Vaso, FString::Printf(TEXT("%d/%d"), St.NaVitrine, St.LugaresVitrine), TS,
		St.NaVitrine == 0 ? FlorUI::Coral : FlorUI::Creme, FlorUI::Painel) + G;
	if (St.ComSede > 0)
		XS += HUD_Pilula(C, XS, YS, AS, EFlorIcone::Gota, FString::Printf(TEXT("%d"), St.ComSede), TS, FlorUI::Branco, FlorUI::ComAlfa(FlorUI::Vermelho, 0.85f)) + G;
	if (St.Clientes > 0)
		HUD_Pilula(C, XS, YS, AS, EFlorIcone::Pessoa, FString::Printf(TEXT("%d"), St.Clientes), TS, FlorUI::Creme, FlorUI::ComAlfa(FlorUI::VerdeEscuro, 0.9f));
}

void AFlorHUD::DesenharAvisos(AMundoFlor* Mundo, float Agora)
{
	// Toasts no canto de cima a direita, do mais novo (em cima) para o mais velho; entram deslizando e somem.
	UCanvas* C = Canvas;
	const float S = FlorUI::Escala(C);
	const float W = C->ClipX;
	const float Tam = FlorUI::TAM_TEXTO * S;
	const float Ic = 30.f * S, Pad = 10.f * S;
	const float AgoraMundo = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	const TArray<TPair<FString, float>>& Avisos = Mundo->ListaAvisos();
	float Y = 18.f * S;
	int32 Mostrados = 0;
	for (int32 i = Avisos.Num() - 1; i >= 0 && Mostrados < HUD_TOAST_MAX; i--, Mostrados++)
	{
		FString Texto;
		const EFlorIcone I = FlorUI::LerAviso(Avisos[i].Key, Texto);
		const float Resta = Avisos[i].Value - AgoraMundo;
		const float Idade = HUD_TOAST_VIDA - Resta;
		const float Entra = FMath::Clamp(Idade / HUD_TOAST_ENTRA, 0.f, 1.f);
		const float Alfa = FMath::Clamp(Resta / HUD_TOAST_SAI, 0.f, 1.f);
		if (Alfa <= 0.f) continue;
		const float LargTexto = HUD_TOAST_LARG * S - Ic - 3.f * Pad;
		TArray<FString> Linhas = FlorUI::Quebrar(C, Texto, Tam, LargTexto);
		if (Linhas.Num() > 2)
		{
			Linhas[1] = FlorUI::Caber(C, Linhas[1] + TEXT(" ") + Linhas[2], Tam, LargTexto);
			Linhas.SetNum(2);
		}
		float WT = 0.f;
		for (const FString& L : Linhas) WT = FMath::Max(WT, FlorUI::Largura(C, L, Tam));
		const float WC = Ic + 3.f * Pad + WT;
		const float HC = FMath::Max(Ic + 2.f * Pad, Linhas.Num() * Tam * 1.2f + 2.f * Pad);
		const float Suave = 1.f - FMath::Square(1.f - Entra);
		const float X = W - HUD_MARGEM * S - WC + (1.f - Suave) * (WC + HUD_MARGEM * S);
		const FLinearColor CorI = FlorUI::CorIcone(I);
		FlorUI::Cartao(C, X, Y, WC, HC, FlorUI::ComAlfa(FlorUI::Painel, FlorUI::Painel.A * Alfa), FlorUI::ComAlfa(CorI, 0.35f * Alfa));
		FlorUI::Icone(C, I, X + Pad + Ic * 0.5f, Y + HC * 0.5f, Ic, FLinearColor(1.f, 1.f, 1.f, Alfa));
		for (int32 k = 0; k < Linhas.Num(); k++)
			FlorUI::Texto(C, Linhas[k], X + Ic + 2.f * Pad, Y + (HC - Linhas.Num() * Tam * 1.2f) * 0.5f + k * Tam * 1.2f, Tam, FlorUI::ComAlfa(FlorUI::Creme, Alfa));
		Y += (HC + 8.f * S) * FMath::Min(1.f, Alfa * 2.f);
	}
	(void)Agora;
}

void AFlorHUD::DesenharMira(bool bAlvo)
{
	UCanvas* C = Canvas;
	const float S = FlorUI::Escala(C);
	const float CX = C->ClipX * 0.5f, CY = C->ClipY * 0.5f;
	if (bAlvo)
	{
		FlorUI::Anel(C, CX, CY, 9.f * S, 2.5f * S, FlorUI::ComAlfa(FlorUI::VerdeClaro, 0.95f));
		FlorUI::Circulo(C, CX, CY, 2.5f * S, FlorUI::Branco, 10);
	}
	else
	{
		FlorUI::Circulo(C, CX, CY, 3.5f * S, FLinearColor(0.f, 0.f, 0.f, 0.45f), 10);
		FlorUI::Circulo(C, CX, CY, 2.f * S, FLinearColor(1.f, 1.f, 1.f, 0.85f), 10);
	}
}

void AFlorHUD::DesenharTeclas(float Agora)
{
	// Teclas desenhadas no canto de baixo: no comeco todas; depois so as que nao aparecem nos cartoes da mira.
	UCanvas* C = Canvas;
	const float S = FlorUI::Escala(C);
	const float Tam = FlorUI::TAM_PEQUENO * S;
	struct FHudTecla { const TCHAR* Tecla; const TCHAR* Verbo; bool bSempre; };
	static const FHudTecla Teclas[] = {
		{ TEXT("WASD"), TEXT("Andar"), false }, { TEXT("Shift"), TEXT("Correr"), false }, { TEXT("E"), TEXT("Usar"), false },
		{ TEXT("R"), TEXT("Regar"), false }, { TEXT("X"), TEXT("Jogar fora"), false }, { TEXT("T"), TEXT("+1h"), true }, { TEXT("V"), TEXT("Tempo"), true },
		{ TEXT("H"), TEXT("Ajudante"), true }, { TEXT("F5"), TEXT("Salvar"), true }, { TEXT("1-4"), TEXT("Lugares"), true },
	};
	const bool bTudo = Agora < HUD_TECLAS_TUDO;
	const float Gap = 14.f * S;
	// Faixa escura atras (legivel sobre o ceu e o piso claro): mesma conta de largura do FlorUI::Acao.
	float WTotal = 0.f;
	for (const FHudTecla& T : Teclas)
		if (bTudo || T.bSempre)
			WTotal += FMath::Max(Tam * 1.5f, FlorUI::Largura(C, T.Tecla, Tam) + Tam * 0.9f) + Tam * 0.4f + FlorUI::Largura(C, T.Verbo, Tam) + Gap;
	float X = HUD_MARGEM * S;
	const float Y = C->ClipY - Tam * 1.5f - 14.f * S;
	FlorUI::RetanguloRedondo(C, X - 8.f * S, Y - 6.f * S, WTotal - Gap + 16.f * S, Tam * 1.5f + 14.f * S, 10.f * S, FlorUI::ComAlfa(FlorUI::Painel, 0.55f));
	for (const FHudTecla& T : Teclas)
	{
		if (!bTudo && !T.bSempre) continue;
		X += FlorUI::Acao(C, T.Tecla, T.Verbo, X, Y, Tam, FlorUI::ComAlfa(FlorUI::Creme, 0.9f)) + Gap;
	}
}

void AFlorHUD::DesenharBuques(AMundoFlor* Mundo)
{
	// Pedidos de buque: cartao pequeno embaixo a esquerda (na fila, prontos e o proximo).
	if (!Mundo || !Mundo->Buques) return;
	int32 NaFila = 0, Prontos = 0;
	for (const FPedidoBuque& P : Mundo->Buques->Pedidos())
	{
		if (P.Estado == EEstadoPedido::NaFila) NaFila++;
		else if (P.Estado == EEstadoPedido::Pronto) Prontos++;
	}
	if (NaFila + Prontos == 0) return;
	UCanvas* C = Canvas;
	const float S = FlorUI::Escala(C);
	FFlorCartao Cart;
	Cart.Titulo(EFlorIcone::Buque, TEXT("Buques"));
	Cart.Valor(EFlorIcone::Lista, FString::Printf(TEXT("%d na fila"), NaFila));
	if (Prontos > 0) Cart.Valor(EFlorIcone::Check, FString::Printf(TEXT("%d %s"), Prontos, Prontos == 1 ? TEXT("pronto") : TEXT("prontos")), FlorUI::VerdeClaro);
	const TArray<int32> Fila = Mundo->Buques->FilaPrioridade();
	if (Fila.Num() > 0)
		if (const FPedidoBuque* P = Mundo->Buques->Pedido(Fila[0]))
		{
			const int32 AgoraMin = Mundo->MinutoAbsoluto();
			const bool bAtraso = !P->Quem.IsValid() && AgoraMin > P->Prazo;
			Cart.Linha(P->Quem.IsValid() ? EFlorIcone::Pessoa : EFlorIcone::Relogio,
				FString::Printf(TEXT("%s  %s"), *P->Cliente, P->Quem.IsValid() ? TEXT("esperando") : *HUD_Prazo(P->Prazo, AgoraMin)),
				bAtraso || P->Quem.IsValid() ? FlorUI::Coral : FlorUI::Creme);
		}
	const FVector2D Tam = Cart.Medir(C, S, 300.f * S);
	Cart.Desenhar(C, HUD_MARGEM * S, C->ClipY - static_cast<float>(Tam.Y) - 60.f * S, S, 300.f * S);
}
