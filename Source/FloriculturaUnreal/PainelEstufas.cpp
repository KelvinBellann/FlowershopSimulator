// Painel das estufas (agente ESTUFAS-PAINEL): totem de LED do lado de fora, com os numeros de cada estufa, e a tela
// cheia de detalhe no HUD. Contrato: /home/claude/ue/API_PAINEL_ESTUFAS.md.
#include "PainelEstufas.h"
#include "MundoFlor.h"
#include "FlorEspecies.h"
#include "FlorUI.h"
#include "Gestao.h"
#include "Agua.h"
#include "Crescimento.h"
#include "IrrigacaoManual.h"
#include "Components/SceneComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// ---------- onde fica (metros Unity) ----------
	// No patio de concreto, logo ao norte do passeio das estufas, a leste da Estufa 1 e na boca do caminho dos lotes
	// (x 10, z -24): fora do passeio (z -24 a -20,8), da estrada de cascalho dos caminhoes (x 14 a 20) e da adutora.
	// Virado para a porta de servico do deposito (x 0,75, z -4): quem sai da loja para as estufas ve de frente.
	constexpr float PEST_POS_X = 10.4f, PEST_POS_Z = -19.3f, PEST_YAW = -28.f;

	// ---------- medidas (cm, no espaco do painel: U para a direita de quem olha, V para cima, Frente = +X local) ----------
	constexpr float PEST_TELA_W = 300.f, PEST_TELA_H = 168.75f;    // 16:9, como o render target
	constexpr float PEST_TELA_BASE = 92.f;                          // borda de baixo da tela
	constexpr float PEST_TELA_FRENTE = 2.4f;                        // face da tela (na frente do gabinete)
	constexpr int32 PEST_RT_W = 1280, PEST_RT_H = 720;
	constexpr float PEST_GAB_MARGEM = 8.f, PEST_GAB_X0 = -12.f, PEST_GAB_X1 = 2.f;   // moldura e fundo do gabinete
	constexpr float PEST_POSTE_U = 170.f, PEST_POSTE_LADO = 10.f, PEST_POSTE_ALT = 306.f, PEST_POSTE_X = -5.f;
	constexpr float PEST_SAPATA = 36.f, PEST_SAPATA_ALT = 12.f;
	constexpr float PEST_SUPORTE_V[] = { 112.f, 238.f };            // maos-francesas gabinete-poste
	constexpr float PEST_TRAVESSA_V[] = { 76.f, 276.f };            // travessas atras do gabinete
	constexpr float PEST_TRAVESSA_LADO = 8.f;
	// Cobertura contra chuva: chapa inclinada para a frente, com testeira verde e fita de LED embaixo.
	constexpr float PEST_TETO_W = 380.f, PEST_TETO_X0 = -30.f, PEST_TETO_X1 = 72.f, PEST_TETO_V = 306.f;
	constexpr float PEST_TETO_ESP = 4.f, PEST_TETO_INCL = 6.f;      // graus (a agua escorre para a frente)
	constexpr float PEST_BRACO_LADO = 6.f;
	constexpr float PEST_TESTEIRA_ALT = 9.f;
	constexpr float PEST_FITA_W = 360.f, PEST_FITA_RECUO = 8.f, PEST_FITA_FORCA = 4.f;

	// ---------- luz e brilho ----------
	constexpr float PEST_LUZ_CD = 30.f, PEST_LUZ_RAIO = 700.f;
	constexpr float PEST_NOITE_INI = 18.f, PEST_NOITE_FIM = 6.f;
	constexpr float PEST_BRILHO_DIA = 1.f, PEST_BRILHO_NOITE = 0.7f;

	// ---------- atualizacao ----------
	constexpr float PEST_TICK = 0.25f;                   // s reais entre ticks do ator
	constexpr float PEST_INTERVALO = 2.f;                // recontagem com o jogador perto
	constexpr float PEST_INTERVALO_TELA = 0.5f;          // recontagem com a tela cheia aberta
	constexpr float PEST_INTERVALO_LONGE = 1.5f;         // so confere a distancia
	constexpr double PEST_RAIO_ATUALIZA = 6000.0;        // cm: mais longe que isso o painel nao reconta
	constexpr int32 PEST_MIN_RELOGIO = 10;               // o relogio da tela anda de 10 em 10 minutos de jogo
	constexpr float PEST_SAUDE_MURCHO = 0.5f;            // vivo com saude abaixo disso conta como murcho
	constexpr float PEST_MARGEM_ESTUFA = 0.5f;           // m: folga para achar o modulo dentro da estufa
	constexpr float PEST_Z_LOTES = -110.f;               // estufas com a frente atras disso sao dos lotes
	constexpr float PEST_MENSAGEM_S = 3.f;

	// ---------- tela digital (px no render target de 1280 x 720) ----------
	constexpr int32 PEST_MAX_UMA_COLUNA = 7;             // mais estufas que isso: duas colunas
	// Colunas de cada linha (fracao da largura da coluna): LED, numero, tipo, barra, vasos, prontos, crescendo, sede, murchos.
	constexpr float PEST_F_LED = 0.022f, PEST_F_NUM = 0.065f, PEST_F_TIPO = 0.1f, PEST_F_BARRA0 = 0.31f, PEST_F_BARRA1 = 0.40f;
	constexpr float PEST_F_PROXIMA = 0.477f, PEST_L_PROXIMA = 0.1f;   // coluna "proxima pronta em" (relogio), ACrescimento
	constexpr int32 PEST_MIN_DIA = 1440;                 // "prontas ate amanha": nas proximas 24 h de jogo
	constexpr float PEST_F_COL[] = { 0.555f, 0.685f, 0.785f, 0.875f, 0.96f };   // vasos, prontos, crescendo, sede, murchos
	constexpr int32 PEST_N_COL = static_cast<int32>(UE_ARRAY_COUNT(PEST_F_COL));

	// ---------- plano B (texto 3D, cm) ----------
	constexpr int32 PEST_CAMPOS = 6;                     // nome, vasos, prontos, crescendo, sede, murchos
	constexpr float PEST_B_FRAC[] = { 0.03f, 0.5f, 0.64f, 0.75f, 0.86f, 0.96f };
	static_assert(static_cast<int32>(UE_ARRAY_COUNT(PEST_B_FRAC)) == PEST_CAMPOS, "PEST_B_FRAC");
	const TCHAR* const PEST_B_TITULOS[] = { TEXT("ESTUFA"), TEXT("VASOS"), TEXT("PRONTOS"), TEXT("CRESC."), TEXT("SEDE"), TEXT("MURCHOS") };
	constexpr float PEST_B_FAIXA = 18.f, PEST_B_RESUMO_DV = 32.f, PEST_B_CAB_DV = 48.f, PEST_B_LINHA_MAX = 16.f, PEST_B_TAM_MAX = 9.5f;
	const FColor PEST_COR_CREME(255, 246, 227);
	const FColor PEST_COR_VERDE(143, 209, 158);
	const FColor PEST_COR_LARANJA(255, 159, 67);
	const FColor PEST_COR_CORAL(255, 111, 97);
	const FColor PEST_COR_CINZA(138, 148, 143);

	/** Ponto no espaco do painel (cm): U para a direita de quem olha de frente (-Y local), V para cima, Frente = +X. */
	FVector PEST_L(float U, float V, float Frente) { return FVector(Frente, -U, V); }

	/** Rotulo curto do tipo de estufa (os numeros 1 a 6 sao as fixas de Estufas.cpp). */
	FString PEST_Tipo(int32 Numero, const FEstufaInfo& Info)
	{
		static const TCHAR* const NOMES[] = { TEXT("MISTA"), TEXT("ROSAS"), TEXT("ORQUIDEAS"), TEXT("FOLHAGENS"), TEXT("CORTE"), TEXT("SUCULENTAS") };
		if (Numero >= 1 && Numero <= static_cast<int32>(UE_ARRAY_COUNT(NOMES))) return FString(NOMES[Numero - 1]);
		return Info.FrenteZ <= PEST_Z_LOTES ? FString(TEXT("LOTE")) : FString(TEXT("NOVA"));
	}

	bool PEST_MesmoResumo(const FPestResumo& A, const FPestResumo& B)
	{
		return FPestEstufa::BaldeMin(A.ProximaMin) == FPestEstufa::BaldeMin(B.ProximaMin) && A.Prontos == B.Prontos && A.Ligadas == B.Ligadas && A.NEstufas == B.NEstufas && A.Sede == B.Sede && A.Problemas == B.Problemas && A.bAutomatica == B.bAutomatica && A.bRegando == B.bRegando
			&& FMath::IsNearlyEqual(A.Valor, B.Valor, 0.5f) && FMath::IsNearlyEqual(A.LitrosHoje, B.LitrosHoje, 0.5f)
			&& FMath::IsNearlyEqual(A.Reservatorio, B.Reservatorio, 0.005f);
	}

	/** Dinheiro curto para numeros grandes da tela. */
	FString PEST_Reais(float Valor) { return Valor >= 10000.f ? FlorUI::ReaisCurto(Valor) : FlorUI::Reais(Valor); }

	/** Cor da irrigacao: 0 automatica (verde), 1 regando (azul), 2 desligada (vermelho), 3 parte das estufas (laranja). */
	FLinearColor PEST_CorIrrigacao(int32 Estado)
	{
		return Estado == 1 ? FlorUI::Azul : (Estado == 0 ? FlorUI::Verde : (Estado == 3 ? FlorUI::Laranja : FlorUI::Vermelho));
	}

	/** Texto que encolhe para caber em LarguraMax; Y e o centro da linha. Devolve a largura. */
	float PEST_TextoMeio(UCanvas* C, const FString& T, float X, float YMeio, float Tam, float LarguraMax, const FLinearColor& Cor, EFlorAlinha Alinha)
	{
		float TamFinal = Tam;
		FVector2D Medida = FlorUI::Medir(C, T, TamFinal);
		if (LarguraMax > 0.f && Medida.X > LarguraMax && Medida.X > 0.f)
		{
			TamFinal *= LarguraMax / Medida.X;
			Medida = FlorUI::Medir(C, T, TamFinal);
		}
		return FlorUI::Texto(C, T, X, YMeio - Medida.Y * 0.5f, TamFinal, Cor, Alinha);
	}

	/** Barra da composicao da estufa: prontos, crescendo e mortos sobre o total de lugares (o resto e vazio). */
	void PEST_BarraComposta(UCanvas* C, float X, float Y, float W, float H, const FPestEstufa& D, const FLinearColor& Trilho)
	{
		FlorUI::RetanguloRedondo(C, X, Y, W, H, H * 0.5f, Trilho);
		const float Total = static_cast<float>(FMath::Max(D.Total, 1));
		const int32 Partes[] = { D.Prontos, D.Crescendo, D.Mortos };
		const FLinearColor Cores[] = { FlorUI::VerdeClaro, FlorUI::Verde, FlorUI::Coral };
		float XA = X;
		for (int32 k = 0; k < 3; k++)
		{
			const float WP = W * FMath::Clamp(Partes[k] / Total, 0.f, 1.f);
			if (WP >= 0.5f) FlorUI::Retangulo(C, XA, Y, FMath::Min(WP, X + W - XA), H, Cores[k]);
			XA += WP;
		}
	}

	/**
	 * Cartao de uma estufa na tela cheia: numero, nome, botao da irrigacao, vasos, valor, barra e os cinco contadores.
	 * Devolve true quando o botao da irrigacao foi clicado (MX, MY: mouse; bClique: borda de subida do botao).
	 */
	/**
	 * Cartao de uma estufa na tela cheia. Rega: -1 sem o botao, 0 nada a regar, 1 pode regar, 2 regando (IrrigacaoManual).
	 * Devolve 0 nada clicado, 1 clicou no selo da irrigacao automatica, 2 clicou em REGAR (estufa toda).
	 */
	int32 PEST_CartaoEstufa(UCanvas* C, const FPestEstufa& D, float X, float Y, float W, float H, float S, float MX, float MY, bool bClique, int32 Rega)
	{
		FlorUI::Cartao(C, X, Y, W, H, FlorUI::Branco, FlorUI::CremeEscuro, FlorUI::RAIO_CARTAO * S, true);
		const float P = 16.f * S;
		const float TamNum = FlorUI::TAM_NUMERO * S, TamTit = FlorUI::TAM_TITULO * S, TamTxt = FlorUI::TAM_TEXTO * S, TamPeq = FlorUI::TAM_PEQUENO * S;
		const float BarraH = 16.f * S;
		// Sobra de altura vira espaco entre as linhas (o conteudo pede ~214 px a 1080p, com a linha do temporizador).
		const float Folga = FMath::Clamp((H - 214.f * S) / 5.f, 0.f, 28.f * S);

		// Linha 1: numero no circulo, "Estufa N", tipo; selo da irrigacao a direita.
		const float RB = 17.f * S;
		const float Y1 = Y + P + RB;
		FlorUI::Circulo(C, X + P + RB, Y1, RB, FlorUI::Verde);
		PEST_TextoMeio(C, FString::FromInt(D.Numero), X + P + RB, Y1, TamTxt, 2.f * RB - 4.f * S, FlorUI::Creme, EFlorAlinha::Centro);
		// Botao da irrigacao desta estufa: mostra o estado; com o mouse em cima mostra a acao (LIGAR / DESLIGAR).
		const float TamBotao = FlorUI::TAM_TEXTO * 0.9f * S;
		const FString TEstado = D.Irrig == 1 ? FString(TEXT("REGANDO")) : (D.Irrig == 0 ? FString(TEXT("AUTO")) : FString(TEXT("DESLIGADA")));
		const FString TAcao = D.Irrig == 2 ? FString(TEXT("LIGAR")) : FString(TEXT("DESLIGAR"));
		const float LSelo = FMath::Max(FlorUI::LarguraSelo(C, TEstado, TamBotao, EFlorIcone::Regador), FlorUI::LarguraSelo(C, TAcao, TamBotao, EFlorIcone::Regador));
		const float XSelo = X + W - P - LSelo, YSelo = Y1 - TamBotao * 0.75f, HSelo = TamBotao * 1.5f;
		const bool bSobre = MX >= XSelo && MX <= XSelo + LSelo && MY >= YSelo && MY <= YSelo + HSelo;
		if (bSobre) FlorUI::RetanguloRedondo(C, XSelo - 3.f * S, YSelo - 3.f * S, LSelo + 6.f * S, HSelo + 6.f * S, HSelo * 0.5f + 3.f * S, FlorUI::Tinta);
		const FString TSelo = bSobre ? TAcao : TEstado;
		const float LUsada = FlorUI::LarguraSelo(C, TSelo, TamBotao, EFlorIcone::Regador);
		FlorUI::RetanguloRedondo(C, XSelo, YSelo, LSelo, HSelo, HSelo * 0.5f, bSobre ? (D.Irrig == 2 ? FlorUI::Verde : FlorUI::Vermelho) : PEST_CorIrrigacao(D.Irrig));
		FlorUI::Selo(C, TSelo, XSelo + (LSelo - LUsada) * 0.5f, YSelo, TamBotao, bSobre ? (D.Irrig == 2 ? FlorUI::Verde : FlorUI::Vermelho) : PEST_CorIrrigacao(D.Irrig), FlorUI::Branco, EFlorIcone::Regador);
		// Botao REGAR (agente IRRIGACAO MANUAL): rega a estufa toda pelo gotejo, a esquerda do selo da automatica.
		float LRega = 0.f;
		bool bSobreRega = false;
		if (Rega >= 0)
		{
			const FString TRega = Rega == 2 ? FString(TEXT("REGANDO")) : FString(TEXT("REGAR"));
			LRega = FlorUI::LarguraSelo(C, TRega, TamBotao, EFlorIcone::Gota);
			const float XRega = XSelo - 8.f * S - LRega;
			bSobreRega = Rega == 1 && MX >= XRega && MX <= XRega + LRega && MY >= YSelo && MY <= YSelo + HSelo;
			if (bSobreRega) FlorUI::RetanguloRedondo(C, XRega - 3.f * S, YSelo - 3.f * S, LRega + 6.f * S, HSelo + 6.f * S, HSelo * 0.5f + 3.f * S, FlorUI::Tinta);
			const FLinearColor CorRega = Rega == 1 ? FlorUI::Azul : (Rega == 2 ? FlorUI::Verde : FlorUI::CremeEscuro);
			FlorUI::Selo(C, TRega, XRega, YSelo, TamBotao, CorRega, Rega == 0 ? FlorUI::Cinza : FlorUI::Branco, EFlorIcone::Gota);
			LRega += 8.f * S;
		}
		const float XT = X + P + 2.f * RB + 10.f * S;
		const float LT = PEST_TextoMeio(C, FString::Printf(TEXT("Estufa %d"), D.Numero), XT, Y1, TamTit, W * 0.45f, FlorUI::Tinta, EFlorAlinha::Esquerda);
		const float XTipo = XT + LT + 10.f * S;
		const float LTipo = X + W - P - LSelo - LRega - 8.f * S - XTipo;
		if (LTipo > 20.f * S) PEST_TextoMeio(C, FlorUI::Caber(C, D.Tipo, TamPeq, LTipo), XTipo, Y1, TamPeq, LTipo, FlorUI::Cinza, EFlorAlinha::Esquerda);

		// Linha 2: vasos ocupados/total (grande) e valor dos prontos.
		const float Y2 = Y1 + RB + 12.f * S + Folga;
		FlorUI::Valor(C, EFlorIcone::Vaso, FString::Printf(TEXT("%d/%d"), D.Ocupados, D.Total), X + P, Y2, TamNum, FlorUI::Tinta);
		const FString TValor = FlorUI::Reais(D.Valor);
		const float LValor = FlorUI::Medir(C, TValor, TamTxt).X + TamTxt * 1.6f;
		FlorUI::Valor(C, EFlorIcone::Moeda, TValor, X + W - P - LValor, Y2 + (TamNum - TamTxt) * 0.65f, TamTxt, D.Prontos > 0 ? FlorUI::Tinta : FlorUI::Cinza);

		// Linha 3: barra da composicao.
		const float Y3 = Y2 + TamNum * 1.3f + 8.f * S + Folga;
		PEST_BarraComposta(C, X + P, Y3, W - 2.f * P, BarraH, D, FlorUI::CremeEscuro);

		// Linha 4: prontos, crescendo, com sede, murchos e mortos (zero fica cinza; alerta so quando tem).
		const float Y4 = Y3 + BarraH + 12.f * S + Folga;
		const EFlorIcone Icones[] = { EFlorIcone::Check, EFlorIcone::Muda, EFlorIcone::Gota, EFlorIcone::Alerta, EFlorIcone::Lixeira };
		const int32 Numeros[] = { D.Prontos, D.Crescendo, D.Sede, D.Murchos, D.Mortos };
		const FLinearColor Cores[] = { FlorUI::Verde, FlorUI::Tinta, FlorUI::Laranja, FlorUI::Coral, FlorUI::Vermelho };
		const float Vaga = (W - 2.f * P) / 5.f;
		for (int32 k = 0; k < 5; k++)
			FlorUI::Valor(C, Icones[k], FString::FromInt(Numeros[k]), X + P + k * Vaga, Y4, TamTxt * 1.15f, Numeros[k] > 0 ? Cores[k] : FlorUI::Cinza);

		// Linha 5 (temporizador, ACrescimento): quando o proximo vaso fica pronto e quantos ficam ate amanha.
		const float Y5 = Y4 + TamTxt * 1.15f * 1.3f + 6.f * S + Folga;
		const FString TProxima = D.ProximaMin >= 0 ? FString::Printf(TEXT("Proxima pronta em %s"), *ACrescimento::TextoTempo(D.ProximaMin))
			: (D.Crescendo > 0 ? FString(TEXT("Crescendo")) : (D.Prontos > 0 ? FString(TEXT("Todas prontas")) : FString(TEXT("Nada crescendo"))));
		const float LAmanha = D.ProntasDia > 0 ? FlorUI::LarguraSelo(C, FString::Printf(TEXT("+%d ate amanha"), D.ProntasDia), TamPeq) : 0.f;
		FlorUI::Valor(C, EFlorIcone::Relogio, FlorUI::Caber(C, TProxima, TamTxt, W - 2.f * P - LAmanha - TamTxt * 2.f), X + P, Y5, TamTxt,
			D.ProximaMin >= 0 ? FlorUI::Tinta : FlorUI::Cinza);
		if (D.ProntasDia > 0)
			FlorUI::Selo(C, FString::Printf(TEXT("+%d ate amanha"), D.ProntasDia), X + W - P - LAmanha, Y5, TamPeq, FlorUI::Verde, FlorUI::Branco);
		if (bSobreRega && bClique) return 2;
		return bSobre && bClique ? 1 : 0;
	}
}

// ======================= montagem =======================

APainelEstufas::APainelEstufas()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = PEST_TICK;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void APainelEstufas::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	SetActorLocationAndRotation(AMundoFlor::U(PEST_POS_X, 0.f, PEST_POS_Z), FRotator(0.f, PEST_YAW, 0.f));
	MontarEstrutura();

	// Tela digital desenhada com FlorUI num render target (so redesenha quando os numeros mudam).
	Tela = UFlorTela::Criar(this, PEST_RT_W, PEST_RT_H, [this](UCanvas* TC, float TW, float TH) { DesenharFace(TC, TW, TH); }, PEST_BRILHO_DIA);
	UMaterialInterface* MatTela = Tela ? Tela->Material() : nullptr;
	if (MatTela)
		Face = UFlorTela::Quadro(this, RootComponent, FTransform(FRotator::ZeroRotator, PEST_L(0.f, PEST_TELA_BASE + PEST_TELA_H * 0.5f, PEST_TELA_FRENTE)),
			PEST_TELA_W, PEST_TELA_H, MatTela, true);
	if (!Face)
	{
		Tela = nullptr;   // sem o material M_UI_Tela (editor ainda nao abriu): solta o render target e usa texto 3D
		MontarReserva();
	}

	// Luz da cobertura (so a noite): ilumina o chao na frente e a estrutura.
	const float VFrente = PEST_TETO_V - (PEST_TETO_X1 - (PEST_TETO_X0 + PEST_TETO_X1) * 0.5f) * FMath::Tan(FMath::DegreesToRadians(PEST_TETO_INCL));
	LuzNoite = NewObject<UPointLightComponent>(this);
	LuzNoite->SetupAttachment(RootComponent);
	LuzNoite->SetMobility(EComponentMobility::Movable);
	LuzNoite->SetRelativeLocation(PEST_L(0.f, VFrente - 14.f, PEST_TETO_X1 - PEST_FITA_RECUO));
	LuzNoite->SetIntensityUnits(ELightUnits::Candelas);
	LuzNoite->SetIntensity(PEST_LUZ_CD);
	LuzNoite->SetAttenuationRadius(PEST_LUZ_RAIO);
	LuzNoite->SetLightColor(FLinearColor(1.f, 0.9f, 0.75f));
	LuzNoite->SetCastShadows(false);
	LuzNoite->SetVisibility(false);
	LuzNoite->RegisterComponent();

	Calcular();
	AtualizarPainel(true);
	AtualizarNoite(true);
}

UInstancedStaticMeshComponent* APainelEstufas::NovaIsm(UStaticMesh* Malha, UMaterialInterface* Mat, bool bColisao, bool bSombra)
{
	UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
	G->SetupAttachment(RootComponent);
	G->SetMobility(EComponentMobility::Movable);
	G->SetStaticMesh(Malha);
	if (Mat) G->SetMaterial(0, Mat);
	G->SetCollisionEnabled(bColisao ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	G->SetCastShadow(bSombra);
	G->RegisterComponent();
	return G;
}

void APainelEstufas::PecaPainel(float U, float V, float Frente, float SU, float SV, float SD, UMaterialInterface* Mat, int32 Malha, bool bColisao, const FRotator& Giro)
{
	if (!M || !Mat) return;
	// Detalhes finos nao fazem sombra; pecas com colisao entram na lista da mira.
	const bool bSombra = FMath::Min3(SU, SV, SD) >= 4.f;
	const FString Chave = FString::Printf(TEXT("%d|%p|%d|%d"), Malha, Mat, bColisao ? 1 : 0, bSombra ? 1 : 0);
	UInstancedStaticMeshComponent* G = Grupos.FindRef(Chave);
	if (!G)
	{
		G = NovaIsm(M->MalhaBasica(Malha), Mat, bColisao, bSombra);
		Grupos.Add(Chave, G);
		if (bColisao) PecasSolidas.Add(G);
	}
	G->AddInstance(FTransform(Giro, PEST_L(U, V, Frente), FVector(SD / 100.f, SU / 100.f, SV / 100.f)));
}

void APainelEstufas::MontarEstrutura()
{
	// Totem de fazenda moderna: dois postes de tubo quadrado em sapatas de concreto, gabinete preto da tela
	// preso por maos-francesas e travessas, cobertura de chapa verde inclinada com testeira e fita de LED.
	UMaterialInterface* Grafite = M->Cor(TEXT("#3b4247"), 0.45f, 0.7f);
	UMaterialInterface* Gabinete = M->Cor(TEXT("#16191a"), 0.5f, 0.2f);
	UMaterialInterface* Concreto = M->Cor(TEXT("#bdb8ae"), 0.9f);
	UMaterialInterface* Chapa = M->Cor(TEXT("#2e8b57"), 0.5f, 0.4f);
	UMaterialInterface* Testeira = M->Cor(TEXT("#1f5e43"), 0.5f, 0.4f);
	UMaterialInterface* Fita = M->Emissivo(TEXT("#fff1d0"), PEST_FITA_FORCA);

	const float GabW = PEST_TELA_W + 2.f * PEST_GAB_MARGEM, GabH = PEST_TELA_H + 2.f * PEST_GAB_MARGEM;
	const float GabV = PEST_TELA_BASE + PEST_TELA_H * 0.5f, GabX = (PEST_GAB_X0 + PEST_GAB_X1) * 0.5f, GabD = PEST_GAB_X1 - PEST_GAB_X0;
	const float MeioGab = GabW * 0.5f, FacePoste = PEST_POSTE_U - PEST_POSTE_LADO * 0.5f;
	for (float Lado : { -1.f, 1.f })
	{
		PecaPainel(Lado * PEST_POSTE_U, PEST_SAPATA_ALT * 0.5f, PEST_POSTE_X, PEST_SAPATA, PEST_SAPATA_ALT, PEST_SAPATA, Concreto);
		PecaPainel(Lado * PEST_POSTE_U, PEST_POSTE_ALT * 0.5f, PEST_POSTE_X, PEST_POSTE_LADO, PEST_POSTE_ALT, PEST_POSTE_LADO, Grafite);
		for (float VS : PEST_SUPORTE_V)
			PecaPainel(Lado * (MeioGab + FacePoste) * 0.5f, VS, PEST_POSTE_X, FacePoste - MeioGab, 8.f, 8.f, Grafite);
	}
	for (float VT : PEST_TRAVESSA_V)
		PecaPainel(0.f, VT, PEST_POSTE_X - PEST_POSTE_LADO * 0.5f - PEST_TRAVESSA_LADO * 0.5f, 2.f * PEST_POSTE_U, PEST_TRAVESSA_LADO, PEST_TRAVESSA_LADO, Grafite);
	PecaPainel(0.f, GabV, GabX, GabW, GabH, GabD, Gabinete);

	// Cobertura: chapa inclinada (frente mais baixa), bracos dos postes ate a frente, testeira e fita de LED.
	const float TetoX = (PEST_TETO_X0 + PEST_TETO_X1) * 0.5f, TetoD = PEST_TETO_X1 - PEST_TETO_X0;
	const float Inclina = FMath::Tan(FMath::DegreesToRadians(PEST_TETO_INCL));
	const float VFrente = PEST_TETO_V - (PEST_TETO_X1 - TetoX) * Inclina;
	PecaPainel(0.f, PEST_TETO_V, TetoX, PEST_TETO_W, PEST_TETO_ESP, TetoD, Chapa, 0, true, FRotator(-PEST_TETO_INCL, 0.f, 0.f));
	const float BracoX0 = PEST_POSTE_X, BracoX1 = PEST_TETO_X1 - PEST_FITA_RECUO;
	for (float Lado : { -1.f, 1.f })
		PecaPainel(Lado * PEST_POSTE_U, VFrente - PEST_TETO_ESP - PEST_BRACO_LADO * 0.5f, (BracoX0 + BracoX1) * 0.5f, PEST_BRACO_LADO, PEST_BRACO_LADO, BracoX1 - BracoX0, Grafite, 0, false);
	PecaPainel(0.f, VFrente - PEST_TESTEIRA_ALT * 0.25f, PEST_TETO_X1 + 1.f, PEST_TETO_W + 4.f, PEST_TESTEIRA_ALT, 2.f, Testeira, 0, false);
	PecaPainel(0.f, VFrente - PEST_TETO_ESP - 1.f, PEST_TETO_X1 - PEST_FITA_RECUO, PEST_FITA_W, 1.6f, 3.f, Fita, 0, false);
}

UTextRenderComponent* APainelEstufas::NovoTexto(float U, float V, float Tamanho, const FColor& Cor, int32 Alinhamento)
{
	UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
	T->SetupAttachment(RootComponent);
	T->SetHorizontalAlignment(Alinhamento == 0 ? EHTA_Left : (Alinhamento == 1 ? EHTA_Center : EHTA_Right));
	T->SetVerticalAlignment(EVRTA_TextCenter);
	T->SetWorldSize(Tamanho);
	T->SetTextRenderColor(Cor);
	T->SetRelativeLocation(PEST_L(U, V, PEST_TELA_FRENTE + 0.8f));
	T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	T->SetCastShadow(false);
	T->RegisterComponent();
	return T;
}

void APainelEstufas::MontarReserva()
{
	// Plano B: tela escura (miravel), faixa verde do titulo e textos 3D (hora, irrigacao, resumo e uma linha por estufa).
	const float Topo = PEST_TELA_BASE + PEST_TELA_H;
	PecaPainel(0.f, PEST_TELA_BASE + PEST_TELA_H * 0.5f, PEST_TELA_FRENTE - 0.2f, PEST_TELA_W, PEST_TELA_H, 0.6f, M->Emissivo(TEXT("#101a15"), 0.3f));
	PecaPainel(0.f, Topo - PEST_B_FAIXA * 0.5f, PEST_TELA_FRENTE + 0.3f, PEST_TELA_W, PEST_B_FAIXA, 0.4f, M->Emissivo(TEXT("#2e8b57"), 1.2f), 0, false);
	const float Margem = 6.f;
	NovoTexto(-PEST_TELA_W * 0.5f + Margem, Topo - PEST_B_FAIXA * 0.5f, 11.f, FColor::White, 0)->SetText(FText::FromString(TEXT("ESTUFAS")));
	TxtFixos.Add(NovoTexto(PEST_TELA_W * 0.5f - Margem, Topo - PEST_B_FAIXA * 0.5f, 7.f, PEST_COR_CREME, 2));   // hora
	TxtFixos.Add(NovoTexto(15.f, Topo - PEST_B_FAIXA * 0.5f, 6.5f, PEST_COR_CREME, 1));                       // irrigacao
	TxtFixos.Add(NovoTexto(0.f, Topo - PEST_B_RESUMO_DV, 8.f, PEST_COR_CREME, 1));                            // resumo
}

void APainelEstufas::MontarLinhasReserva(int32 N)
{
	LinhasReserva = N;
	const int32 Cols = N > PEST_MAX_UMA_COLUNA ? 2 : 1;
	const int32 Filas = FMath::Max(1, (N + Cols - 1) / Cols);
	const float Topo = PEST_TELA_BASE + PEST_TELA_H;
	const float VCab = Topo - PEST_B_CAB_DV;
	const float VIni = VCab - 6.f, VFim = PEST_TELA_BASE + 4.f;
	const float LinhaH = FMath::Min(PEST_B_LINHA_MAX, (VIni - VFim) / Filas);
	const float ColW = (PEST_TELA_W - 8.f - (Cols - 1) * 4.f) / Cols;
	const float Tam = FMath::Min3(LinhaH * 0.6f, ColW * 0.034f, PEST_B_TAM_MAX);

	// Titulos das colunas (um jogo por coluna).
	while (TxtCabecalho.Num() < Cols * PEST_CAMPOS) TxtCabecalho.Add(NovoTexto(0.f, 0.f, 4.f, PEST_COR_CINZA, 1));
	for (int32 i = 0; i < TxtCabecalho.Num(); i++)
	{
		UTextRenderComponent* T = TxtCabecalho[i];
		if (!T) continue;
		const int32 Col = i / PEST_CAMPOS, Campo = i % PEST_CAMPOS;
		T->SetVisibility(Col < Cols);
		if (Col >= Cols) continue;
		const float U0 = -PEST_TELA_W * 0.5f + 4.f + Col * (ColW + 4.f);
		T->SetRelativeLocation(PEST_L(U0 + PEST_B_FRAC[Campo] * ColW, VCab, PEST_TELA_FRENTE + 0.8f));
		T->SetHorizontalAlignment(Campo == 0 ? EHTA_Left : EHTA_Center);
		T->SetWorldSize(FMath::Max(3.f, Tam * 0.5f));
		PorTexto(T, PEST_B_TITULOS[Campo], PEST_COR_CINZA);
	}
	// Linhas das estufas (coluna por coluna, de cima para baixo).
	while (TxtLinhas.Num() < N * PEST_CAMPOS) TxtLinhas.Add(NovoTexto(0.f, 0.f, Tam, PEST_COR_CREME, 1));
	for (int32 i = 0; i < TxtLinhas.Num(); i++)
	{
		UTextRenderComponent* T = TxtLinhas[i];
		if (!T) continue;
		const int32 Linha = i / PEST_CAMPOS, Campo = i % PEST_CAMPOS;
		T->SetVisibility(Linha < N);
		if (Linha >= N) continue;
		const int32 Col = Linha / Filas, Fila = Linha % Filas;
		const float U0 = -PEST_TELA_W * 0.5f + 4.f + Col * (ColW + 4.f);
		T->SetRelativeLocation(PEST_L(U0 + PEST_B_FRAC[Campo] * ColW, VIni - LinhaH * (Fila + 0.5f), PEST_TELA_FRENTE + 0.8f));
		T->SetHorizontalAlignment(Campo == 0 ? EHTA_Left : EHTA_Center);
		T->SetWorldSize(Campo == 0 ? Tam * 0.9f : Tam);
	}
}

// ======================= dados =======================

void APainelEstufas::MapearModulos()
{
	if (!M) return;
	if (ModulosMapeados == M->Modulos.Num() && EstufasMapeadas == M->EstufasInfo.Num()) return;
	ModulosMapeados = M->Modulos.Num();
	EstufasMapeadas = M->EstufasInfo.Num();
	EstufaDoModulo.Init(INDEX_NONE, ModulosMapeados);
	for (int32 m = 0; m < ModulosMapeados; m++)
	{
		const FModulo& Mo = M->Modulos[m];
		if (Mo.bVitrine) continue;
		// Centro em cm da Unreal -> metros Unity (x = Y/100, z = X/100).
		const float MX = static_cast<float>(Mo.Centro.Y) / 100.f, MZ = static_cast<float>(Mo.Centro.X) / 100.f;
		for (int32 e = 0; e < EstufasMapeadas; e++)
		{
			const FEstufaInfo& I = M->EstufasInfo[e];
			if (MX >= I.MinX - PEST_MARGEM_ESTUFA && MX <= I.MaxX + PEST_MARGEM_ESTUFA
				&& MZ <= I.FrenteZ + PEST_MARGEM_ESTUFA && MZ >= I.FrenteZ - I.Comprimento - PEST_MARGEM_ESTUFA)
			{
				EstufaDoModulo[m] = e;
				break;
			}
		}
	}
}

void APainelEstufas::Calcular()
{
	if (!M) return;
	MapearModulos();
	const TArray<FEstufaInfo>& Infos = M->EstufasInfo;
	Dados.SetNum(Infos.Num());
	for (int32 e = 0; e < Infos.Num(); e++)
	{
		FPestEstufa& D = Dados[e];
		D = FPestEstufa();
		FString Antes, Numero;
		D.Numero = Infos[e].Nome.Split(TEXT(" "), &Antes, &Numero, ESearchCase::IgnoreCase, ESearchDir::FromEnd) ? FCString::Atoi(*Numero) : 0;
		if (D.Numero <= 0) D.Numero = e + 1;
		D.Tipo = PEST_Tipo(D.Numero, Infos[e]);
		D.Irrig = !M->IrrigacaoEstufa(e) ? 2 : (M->Irrigando() ? 1 : 0);
	}
	// Conta os lugares e os vasos de cada modulo de estufa (bancadas e varais; vitrines da loja ficam de fora).
	const TArray<FEspecieFlor>& Catalogo = CatalogoEspecies();
	for (int32 m = 0; m < M->Modulos.Num() && m < EstufaDoModulo.Num(); m++)
	{
		if (!Dados.IsValidIndex(EstufaDoModulo[m])) continue;
		FPestEstufa& D = Dados[EstufaDoModulo[m]];
		for (int32 s : M->Modulos[m].Slots)
		{
			if (!M->Slots.IsValidIndex(s)) continue;
			D.Total++;
			const int32 Id = M->Slots[s].Vaso;
			if (!M->Vasos.IsValidIndex(Id)) continue;
			const FVaso& V = M->Vasos[Id];
			if (V.Onde != EOndeVaso::Bancada) continue;
			D.Ocupados++;
			if (V.bMorta)
			{
				D.Mortos++;
				continue;
			}
			if (M->Vendavel(V))
			{
				D.Prontos++;
				D.Valor += M->Preco(V);
			}
			else
			{
				D.Crescendo++;
				// Temporizador (ACrescimento): quando o proximo fica pronto e quantos ficam ate amanha.
				FCresPrevisao Prev;
				if (M->Crescimento && M->Crescimento->Prever(V, Prev) && Prev.MinPronta >= 0)
				{
					if (D.ProximaMin < 0 || Prev.MinPronta < D.ProximaMin) D.ProximaMin = Prev.MinPronta;
					if (Prev.MinPronta <= PEST_MIN_DIA) D.ProntasDia++;
				}
			}
			if (Catalogo.Num() > 0 && V.Agua < Catalogo[FMath::Clamp(V.Esp, 0, Catalogo.Num() - 1)].AguaMin) D.Sede++;
			if (V.Saude < PEST_SAUDE_MURCHO) D.Murchos++;
		}
	}
	Resumo = FPestResumo();
	for (const FPestEstufa& D : Dados)
	{
		Resumo.Prontos += D.Prontos;
		Resumo.Valor += D.Valor;
		Resumo.Sede += D.Sede;
		Resumo.Problemas += D.Murchos + D.Mortos;
		if (D.ProximaMin >= 0 && (Resumo.ProximaMin < 0 || D.ProximaMin < Resumo.ProximaMin)) Resumo.ProximaMin = D.ProximaMin;
	}
	Resumo.LitrosHoje = AguaHoje();
	Resumo.Reservatorio = M->Agua ? M->Agua->NivelReservatorio() : -1.f;
	Resumo.NEstufas = Infos.Num();
	Resumo.Ligadas = M->EstufasIrrigadas();
	Resumo.bAutomatica = Resumo.Ligadas > 0;
	Resumo.bRegando = M->Irrigando() && Resumo.Ligadas > 0;
}

float APainelEstufas::AguaHoje() const
{
	if (!M) return 0.f;
	// Litros medidos pela Gestao (irrigacao + regador); sem ela, o contador do dia do AMundoFlor.
	if (M->Gestao && M->Gestao->NumDias() > 0) return M->Gestao->Hoje().Litros;
	return M->LitrosHoje;
}

int32 APainelEstufas::EstadoIrrigacao() const
{
	if (Resumo.bRegando) return 1;
	if (Resumo.Ligadas <= 0) return 2;
	return Resumo.Ligadas >= Resumo.NEstufas ? 0 : 3;
}

void APainelEstufas::Atualizar()
{
	Calcular();
	AtualizarPainel(false);
}

// ======================= atualizacao =======================

void APainelEstufas::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M || !GetWorld()) return;
	AtualizarNoite(false);
	const float Agora = static_cast<float>(GetWorld()->GetTimeSeconds());
	if (Agora < ProximaAtualizacao) return;
	// So reconta com o jogador perto (ou com a tela cheia aberta): longe, ninguem esta olhando.
	bool bPerto = bTela;
	if (!bPerto)
		if (const APawn* Jog = UGameplayStatics::GetPlayerPawn(this, 0))
			bPerto = FVector::DistSquared(Jog->GetActorLocation(), GetActorLocation()) < FMath::Square(PEST_RAIO_ATUALIZA);
	ProximaAtualizacao = Agora + (bTela ? PEST_INTERVALO_TELA : (bPerto ? PEST_INTERVALO : PEST_INTERVALO_LONGE));
	if (bPerto) Atualizar();
}

void APainelEstufas::AtualizarPainel(bool bForcar)
{
	if (!M) return;
	const int32 Relogio = M->MinutoAbsoluto() / PEST_MIN_RELOGIO;
	if (!bForcar && Relogio == RelogioDesenhado && Dados == DadosDesenhados && PEST_MesmoResumo(Resumo, ResumoDesenhado)) return;
	RelogioDesenhado = Relogio;
	DadosDesenhados = Dados;
	ResumoDesenhado = Resumo;
	if (Face && Tela) Tela->Redesenhar();
	else AtualizarReserva();
}

void APainelEstufas::AtualizarNoite(bool bForcar)
{
	if (!M) return;
	const float H = M->HoraDoDia();
	const int32 Agora = (H >= PEST_NOITE_INI || H < PEST_NOITE_FIM) ? 1 : 0;
	if (!bForcar && Agora == Noite) return;
	Noite = Agora;
	if (LuzNoite) LuzNoite->SetVisibility(Noite == 1);
	if (Face && Tela) Tela->DefinirBrilho(Noite == 1 ? PEST_BRILHO_NOITE : PEST_BRILHO_DIA);
}

void APainelEstufas::PorTexto(UTextRenderComponent* T, const FString& Novo, const FColor& Cor)
{
	if (!T) return;
	const FString* Antes = TextoAtual.Find(T);
	if (!Antes || *Antes != Novo)
	{
		T->SetText(FText::FromString(Novo));
		TextoAtual.Add(T, Novo);
	}
	const FColor* CorAntes = CorAtual.Find(T);
	if (!CorAntes || *CorAntes != Cor)
	{
		T->SetTextRenderColor(Cor);
		CorAtual.Add(T, Cor);
	}
}

void APainelEstufas::AtualizarReserva()
{
	if (LinhasReserva != Dados.Num()) MontarLinhasReserva(Dados.Num());
	const int32 Estado = EstadoIrrigacao();
	if (TxtFixos.Num() >= 3)
	{
		const int32 Minuto = M->MinutoAbsoluto();
		PorTexto(TxtFixos[0], FString::Printf(TEXT("DIA %d  %s"), Minuto / 1440 + 1, *FlorUI::Hora((Minuto % 1440) / PEST_MIN_RELOGIO * PEST_MIN_RELOGIO)), PEST_COR_CREME);
		const FString TIrrig = Estado == 1 ? FString(TEXT("IRRIGANDO AGORA")) : (Estado == 0 ? FString(TEXT("IRRIGACAO AUTO  7h 11h 15h"))
			: (Estado == 3 ? FString::Printf(TEXT("IRRIGACAO AUTO EM %d DE %d"), Resumo.Ligadas, Resumo.NEstufas) : FString(TEXT("IRRIGACAO DESLIGADA"))));
		PorTexto(TxtFixos[1], TIrrig, Estado == 2 ? PEST_COR_CORAL : (Estado == 3 ? PEST_COR_LARANJA : PEST_COR_CREME));
		const FString Nivel = Resumo.Reservatorio >= 0.f ? FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Resumo.Reservatorio * 100.f)) : FString(TEXT("--"));
		PorTexto(TxtFixos[2], FString::Printf(TEXT("PRONTOS %d     %s     AGUA HOJE %.0f L     RESERVATORIO %s"),
			Resumo.Prontos, *PEST_Reais(Resumo.Valor), Resumo.LitrosHoje, *Nivel), PEST_COR_CREME);
	}
	for (int32 i = 0; i < Dados.Num(); i++)
	{
		if (!TxtLinhas.IsValidIndex(i * PEST_CAMPOS + PEST_CAMPOS - 1)) break;
		const FPestEstufa& D = Dados[i];
		UTextRenderComponent* const* L = &TxtLinhas[i * PEST_CAMPOS];
		const int32 Problemas = D.Murchos + D.Mortos;
		// Nome em coral quando a irrigacao desta estufa esta desligada.
		PorTexto(L[0], FString::Printf(TEXT("%d %s"), D.Numero, *D.Tipo), D.Irrig == 2 ? PEST_COR_CORAL : PEST_COR_CREME);
		PorTexto(L[1], FString::Printf(TEXT("%d/%d"), D.Ocupados, D.Total), PEST_COR_CREME);
		PorTexto(L[2], FString::FromInt(D.Prontos), D.Prontos > 0 ? PEST_COR_VERDE : PEST_COR_CINZA);
		PorTexto(L[3], FString::FromInt(D.Crescendo), D.Crescendo > 0 ? PEST_COR_CREME : PEST_COR_CINZA);
		PorTexto(L[4], FString::FromInt(D.Sede), D.Sede > 0 ? PEST_COR_LARANJA : PEST_COR_CINZA);
		PorTexto(L[5], FString::FromInt(Problemas), Problemas > 0 ? PEST_COR_CORAL : PEST_COR_CINZA);
	}
}

// ======================= tela do painel (render target, FlorUI) =======================

void APainelEstufas::DesenharFace(UCanvas* C, float W, float H)
{
	if (!C || !M) return;
	const float K = W / static_cast<float>(PEST_RT_W);
	const FLinearColor Suave = FlorUI::ComAlfa(FlorUI::Creme, 0.7f);
	FlorUI::Retangulo(C, 0.f, 0.f, W, H, FlorUI::Tinta);

	// Cabecalho: estufa + ESTUFAS, selo da irrigacao no meio, dia e hora a direita.
	const float HC = 88.f * K;
	FlorUI::Retangulo(C, 0.f, 0.f, W, HC, FlorUI::Verde);
	FlorUI::Icone(C, EFlorIcone::Estufa, 52.f * K, HC * 0.5f, 58.f * K);
	PEST_TextoMeio(C, TEXT("ESTUFAS"), 94.f * K, HC * 0.5f, 50.f * K, 0.f, FlorUI::Creme, EFlorAlinha::Esquerda);
	const int32 Estado = EstadoIrrigacao();
	const FString TIrrig = Estado == 1 ? FString(TEXT("REGANDO")) : (Estado == 0 ? FString(TEXT("AUTO  7h  11h  15h"))
		: (Estado == 3 ? FString::Printf(TEXT("AUTO  %d de %d"), Resumo.Ligadas, Resumo.NEstufas) : FString(TEXT("DESLIGADA"))));
	const float TamSelo = 30.f * K;
	const float LSelo = FlorUI::LarguraSelo(C, TIrrig, TamSelo, EFlorIcone::Regador);
	FlorUI::Selo(C, TIrrig, W * 0.52f - LSelo * 0.5f, HC * 0.5f - TamSelo * 0.75f, TamSelo, Estado == 0 ? FlorUI::VerdeEscuro : PEST_CorIrrigacao(Estado), FlorUI::Creme, EFlorIcone::Regador);
	const int32 Minuto = M->MinutoAbsoluto();
	const FString TDia = FString::Printf(TEXT("Dia %d  %s"), Minuto / 1440 + 1, *FlorUI::Hora((Minuto % 1440) / PEST_MIN_RELOGIO * PEST_MIN_RELOGIO));
	const float LDia = PEST_TextoMeio(C, TDia, W - 24.f * K, HC * 0.5f, 34.f * K, 0.f, FlorUI::Creme, EFlorAlinha::Direita);
	FlorUI::Icone(C, EFlorIcone::Relogio, W - 24.f * K - LDia - 26.f * K, HC * 0.5f, 36.f * K);

	// Resumo: prontos, valor estimado, agua de hoje e reservatorio.
	const float Margem = 20.f * K, Vao = 16.f * K;
	const float YR = HC + 16.f * K, HR = 112.f * K;
	const float WR = (W - 2.f * Margem - 3.f * Vao) / 4.f;
	const EFlorIcone IconesR[] = { EFlorIcone::Check, EFlorIcone::Moeda, EFlorIcone::Regador, EFlorIcone::Gota };
	const FString NumerosR[] = {
		FString::FromInt(Resumo.Prontos),
		PEST_Reais(Resumo.Valor),
		FString::Printf(TEXT("%.0f L"), Resumo.LitrosHoje),
		Resumo.Reservatorio >= 0.f ? FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Resumo.Reservatorio * 100.f)) : FString(TEXT("--")) };
	const FLinearColor CoresR[] = { FlorUI::VerdeClaro, FlorUI::Amarelo, FlorUI::Creme, FlorUI::Creme };
	// Rotulo dos prontos vira "proxima em 1h 10" quando ha vaso crescendo (temporizador, ACrescimento).
	const FString RotuloProntos = Resumo.ProximaMin >= 0 ? TEXT("proxima em ") + ACrescimento::TextoTempo(Resumo.ProximaMin) : FString(TEXT("prontos"));
	const FString RotulosR[] = { RotuloProntos, TEXT("valor estimado"), TEXT("agua hoje"), TEXT("reservatorio") };
	for (int32 i = 0; i < 4; i++)
	{
		const float XR = Margem + i * (WR + Vao);
		FlorUI::RetanguloRedondo(C, XR, YR, WR, HR, 14.f * K, FlorUI::VerdeEscuro);
		FlorUI::Icone(C, IconesR[i], XR + 50.f * K, YR + HR * 0.5f, 62.f * K);
		PEST_TextoMeio(C, NumerosR[i], XR + 96.f * K, YR + 42.f * K, 52.f * K, WR - 110.f * K, CoresR[i], EFlorAlinha::Esquerda);
		if (i == 3 && Resumo.Reservatorio >= 0.f)
			FlorUI::Barra(C, XR + 98.f * K, YR + 78.f * K, WR - 120.f * K, 16.f * K, Resumo.Reservatorio, FlorUI::Azul, FlorUI::ComAlfa(FlorUI::Creme, 0.2f), true);
		else
			PEST_TextoMeio(C, RotulosR[i], XR + 98.f * K, YR + 86.f * K, 22.f * K, WR - 110.f * K, Suave, EFlorAlinha::Esquerda);
	}

	// Tabela: uma linha por estufa (duas colunas quando ha muitas).
	const int32 N = Dados.Num();
	const float YCab = YR + HR + 30.f * K;
	const float YIni = YCab + 26.f * K, YFim = H - 12.f * K;
	if (N == 0)
	{
		PEST_TextoMeio(C, TEXT("Nenhuma estufa"), W * 0.5f, (YIni + YFim) * 0.5f, 40.f * K, 0.f, Suave, EFlorAlinha::Centro);
		return;
	}
	const int32 Cols = N > PEST_MAX_UMA_COLUNA ? 2 : 1;
	const int32 Filas = FMath::Max(1, (N + Cols - 1) / Cols);
	const float ColW = (W - 2.f * Margem - (Cols - 1) * Vao) / Cols;
	const float LinhaH = FMath::Min(72.f * K, (YFim - YIni) / Filas);
	const float Tn = FMath::Min(LinhaH * 0.58f, ColW * 0.045f);
	const EFlorIcone IconesCol[] = { EFlorIcone::Vaso, EFlorIcone::Check, EFlorIcone::Muda, EFlorIcone::Gota, EFlorIcone::Alerta };
	static_assert(static_cast<int32>(UE_ARRAY_COUNT(IconesCol)) == PEST_N_COL, "IconesCol");
	const float TamIcone = FMath::Min(38.f * K, Tn * 1.15f);
	for (int32 c = 0; c < Cols; c++)
	{
		const float X0 = Margem + c * (ColW + Vao);
		FlorUI::Icone(C, EFlorIcone::Regador, X0 + PEST_F_LED * ColW, YCab, TamIcone * 0.8f);
		for (int32 k = 0; k < PEST_N_COL; k++) FlorUI::Icone(C, IconesCol[k], X0 + PEST_F_COL[k] * ColW, YCab, TamIcone);
		FlorUI::Icone(C, EFlorIcone::Relogio, X0 + PEST_F_PROXIMA * ColW, YCab, TamIcone);
	}
	for (int32 i = 0; i < N; i++)
	{
		const FPestEstufa& D = Dados[i];
		const FLinearColor CorLed = PEST_CorIrrigacao(D.Irrig);   // LED da irrigacao desta estufa
		const int32 Col = i / Filas, Fila = i % Filas;
		const float X0 = Margem + Col * (ColW + Vao);
		const float YL = YIni + Fila * LinhaH, YM = YL + LinhaH * 0.5f;
		if (Fila % 2 == 0) FlorUI::RetanguloRedondo(C, X0, YL + 2.f * K, ColW, LinhaH - 4.f * K, 10.f * K, FlorUI::ComAlfa(FlorUI::VerdeEscuro, 0.55f));
		// LED da irrigacao (com halo), numero no circulo e tipo.
		const float RLed = Tn * 0.26f;
		FlorUI::Circulo(C, X0 + PEST_F_LED * ColW, YM, RLed * 1.9f, FlorUI::ComAlfa(CorLed, 0.25f));
		FlorUI::Circulo(C, X0 + PEST_F_LED * ColW, YM, RLed, CorLed);
		const float RNum = Tn * 0.66f;
		FlorUI::Circulo(C, X0 + PEST_F_NUM * ColW, YM, RNum, FlorUI::Verde);
		PEST_TextoMeio(C, FString::FromInt(D.Numero), X0 + PEST_F_NUM * ColW, YM, Tn * 0.8f, RNum * 1.8f, FlorUI::Creme, EFlorAlinha::Centro);
		const float LTipo = (PEST_F_BARRA0 - PEST_F_TIPO) * ColW - 10.f * K;
		PEST_TextoMeio(C, D.Tipo, X0 + PEST_F_TIPO * ColW, YM, Tn * 0.82f, LTipo, FlorUI::Creme, EFlorAlinha::Esquerda);
		// Barra da composicao.
		const float BH = FMath::Min(16.f * K, Tn * 0.42f);
		PEST_BarraComposta(C, X0 + PEST_F_BARRA0 * ColW, YM - BH * 0.5f, (PEST_F_BARRA1 - PEST_F_BARRA0) * ColW, BH, D, FlorUI::ComAlfa(FlorUI::Creme, 0.15f));
		// Numeros: zero fica apagado; alertas so acendem quando tem.
		const int32 Problemas = D.Murchos + D.Mortos;
		const FString Textos[] = { FString::Printf(TEXT("%d/%d"), D.Ocupados, D.Total), FString::FromInt(D.Prontos), FString::FromInt(D.Crescendo),
			FString::FromInt(D.Sede), FString::FromInt(Problemas) };
		const FLinearColor Cores[] = { FlorUI::Creme, D.Prontos > 0 ? FlorUI::VerdeClaro : FlorUI::Cinza, D.Crescendo > 0 ? Suave : FlorUI::Cinza,
			D.Sede > 0 ? FlorUI::Laranja : FlorUI::Cinza, Problemas > 0 ? FlorUI::Coral : FlorUI::Cinza };
		for (int32 k = 0; k < PEST_N_COL; k++)
		{
			const float LMax = (k == 0 ? 0.15f : 0.085f) * ColW;
			PEST_TextoMeio(C, Textos[k], X0 + PEST_F_COL[k] * ColW, YM, Tn, LMax, Cores[k], EFlorAlinha::Centro);
		}
		// Proxima pronta (temporizador): verde claro quando falta menos de 1 hora; "--" apagado sem nada crescendo.
		const FString TProxima = D.ProximaMin >= 0 ? ACrescimento::TextoTempo(D.ProximaMin) : FString(TEXT("--"));
		PEST_TextoMeio(C, TProxima, X0 + PEST_F_PROXIMA * ColW, YM, Tn * 0.85f, PEST_L_PROXIMA * ColW,
			D.ProximaMin < 0 ? FlorUI::Cinza : (D.ProximaMin <= 60 ? FlorUI::VerdeClaro : Suave), EFlorAlinha::Centro);
	}
}

// ======================= mira, E e tela cheia =======================

bool APainelEstufas::EhDoPainel(const UPrimitiveComponent* Alvo) const
{
	if (!Alvo) return false;
	if (Face && Alvo == Face) return true;
	for (const UInstancedStaticMeshComponent* P : PecasSolidas)
		if (P && Alvo == P) return true;
	return false;
}

FString APainelEstufas::DicaInterativa(const UPrimitiveComponent* Alvo) const
{
	if (!EhDoPainel(Alvo)) return FString();
	FFlorCartao CartaoMira;
	CartaoMira.Titulo(EFlorIcone::Estufa, TEXT("Painel das estufas"));
	CartaoMira.Valor(EFlorIcone::Check, FString::FromInt(Resumo.Prontos), FlorUI::Verde);
	CartaoMira.Valor(EFlorIcone::Moeda, PEST_Reais(Resumo.Valor));
	if (Resumo.Sede > 0) CartaoMira.Valor(EFlorIcone::Gota, FString::FromInt(Resumo.Sede), FlorUI::Laranja);
	if (Resumo.Problemas > 0) CartaoMira.Valor(EFlorIcone::Alerta, FString::FromInt(Resumo.Problemas), FlorUI::Coral);
	if (Resumo.ProximaMin >= 0) CartaoMira.Linha(EFlorIcone::Relogio, FString::Printf(TEXT("Proxima pronta em %s"), *ACrescimento::TextoTempo(Resumo.ProximaMin)));
	CartaoMira.Tecla(TEXT("E"), TEXT("Detalhes"));
	return CartaoMira.ToString();
}

bool APainelEstufas::UsarInterativo(const UPrimitiveComponent* Alvo)
{
	if (bTela)
	{
		FecharTela();
		return true;
	}
	if (!EhDoPainel(Alvo)) return false;
	AbrirTela();
	return true;
}

void APainelEstufas::AbrirTela()
{
	if (bTela) return;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC) return;
	bTela = true;
	bMouseAntes = true;     // o clique que ja estiver apertado nao conta
	Atualizar();
	// Mouse solto e visivel; a camera e o andar ficam parados enquanto a tela esta aberta (como o mural do deposito).
	PC->bShowMouseCursor = true;
	FInputModeGameAndUI Modo;
	Modo.SetHideCursorDuringCapture(false);
	Modo.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Modo);
	PC->SetIgnoreLookInput(true);
	PC->SetIgnoreMoveInput(true);
	int32 VX = 0, VY = 0;
	PC->GetViewportSize(VX, VY);
	PC->SetMouseLocation(VX / 2, VY / 2);
}

void APainelEstufas::FecharTela()
{
	if (!bTela) return;
	bTela = false;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetIgnoreLookInput(false);
		PC->SetIgnoreMoveInput(false);
	}
}

void APainelEstufas::TrocarIrrigacao()
{
	// Atalho geral (irrigacao por estufa no AMundoFlor): com alguma desligada liga todas; com todas ligadas desliga todas.
	const bool bLigar = M->EstufasIrrigadas() < M->EstufasInfo.Num();
	M->DefinirIrrigacaoGeral(bLigar);
	Mensagem = bLigar ? TEXT("Irrigacao ligada em todas as estufas") : TEXT("Irrigacao desligada em todas as estufas");
	MensagemAte = static_cast<float>(GetWorld()->GetTimeSeconds()) + PEST_MENSAGEM_S;
	Atualizar();
}

void APainelEstufas::TrocarIrrigacaoEstufa(int32 Estufa)
{
	if (!M || !M->EstufasInfo.IsValidIndex(Estufa)) return;
	const bool bLigar = !M->IrrigacaoEstufa(Estufa);
	M->DefinirIrrigacaoEstufa(Estufa, bLigar);
	Mensagem = FString::Printf(TEXT("%s: irrigacao %s"), *M->EstufasInfo[Estufa].Nome, bLigar ? TEXT("ligada") : TEXT("desligada"));
	MensagemAte = static_cast<float>(GetWorld()->GetTimeSeconds()) + PEST_MENSAGEM_S;
	Atualizar();
}

void APainelEstufas::PulsoAgora()
{
	// Mesmo R do painel da central: um pulso de 25 minutos nos microaspersores das estufas ligadas.
	if (M->Irrigando() || !M->AlgumaIrrigacaoLigada()) return;
	M->PulsoIrrigacao();
	Mensagem = TEXT("Pulso de irrigacao nas estufas ligadas");
	MensagemAte = static_cast<float>(GetWorld()->GetTimeSeconds()) + PEST_MENSAGEM_S;
	Atualizar();
}

void APainelEstufas::DesenharTela(AHUD* Hud, UCanvas* Canvas)
{
	if (!Hud || !Canvas || !M) return;
	APlayerController* PC = Hud->GetOwningPlayerController();
	if (PC && (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::Tab)))
	{
		FecharTela();
		return;
	}
	// Mouse: posicao e clique (borda de subida do botao esquerdo).
	float MX = -1.f, MY = -1.f;
	if (PC) PC->GetMousePosition(MX, MY);
	const bool bBotao = PC && PC->IsInputKeyDown(EKeys::LeftMouseButton);
	const bool bClique = bBotao && !bMouseAntes;
	bMouseAntes = bBotao;

	const float S = FlorUI::Escala(Canvas);
	const float CW = Canvas->ClipX, CH = Canvas->ClipY;
	const float PW = FMath::Min(1680.f * S, CW - 40.f), PH = FMath::Min(960.f * S, CH - 40.f);
	const float X0 = (CW - PW) * 0.5f, Y0 = (CH - PH) * 0.5f;
	const float TamTxt = FlorUI::TAM_TEXTO * S, TamPeq = FlorUI::TAM_PEQUENO * S;

	auto Botao = [Canvas, MX, MY, bClique, S](float BX, float BY, float BW, float BH, const FString& BT, const FLinearColor& BCor, bool bBAtivo, EFlorIcone BI) -> bool
	{
		const bool bBSobre = MX >= BX && MX <= BX + BW && MY >= BY && MY <= BY + BH;
		const FLinearColor BFundo = !bBAtivo ? FlorUI::CremeEscuro : (bBSobre ? FlorUI::ComAlfa(BCor * 1.15f, 1.f) : BCor);
		FlorUI::RetanguloRedondo(Canvas, BX, BY, BW, BH, FMath::Min(BH * 0.5f, 12.f * S), BFundo);
		const float BTam = FlorUI::TAM_TEXTO * S;
		const FVector2D BMed = FlorUI::Medir(Canvas, BT, BTam);
		const float BIcone = BI != EFlorIcone::Nenhum ? BTam * 1.4f : 0.f;
		const float BTX = BX + (BW - BMed.X - BIcone) * 0.5f;
		if (BI != EFlorIcone::Nenhum) FlorUI::Icone(Canvas, BI, BTX + BTam * 0.55f, BY + BH * 0.5f, BTam * 1.15f);
		FlorUI::Texto(Canvas, BT, BTX + BIcone, BY + (BH - BMed.Y) * 0.5f, BTam, bBAtivo ? FlorUI::Branco : FlorUI::Cinza);
		return bBAtivo && bBSobre && bClique;
	};

	// Fundo escurecido, folha creme e faixa verde do titulo.
	FlorUI::Retangulo(Canvas, 0.f, 0.f, CW, CH, FlorUI::ComAlfa(FlorUI::Tinta, 0.55f));
	FlorUI::Cartao(Canvas, X0, Y0, PW, PH, FlorUI::Creme, FlorUI::CremeEscuro, FlorUI::RAIO_CARTAO * S * 1.5f, true);
	const float HH = 78.f * S;
	FlorUI::RetanguloRedondo(Canvas, X0, Y0, PW, HH, FlorUI::RAIO_CARTAO * S * 1.5f, FlorUI::Verde);
	FlorUI::Retangulo(Canvas, X0, Y0 + HH * 0.5f, PW, HH * 0.5f, FlorUI::Verde);
	FlorUI::Icone(Canvas, EFlorIcone::Estufa, X0 + 44.f * S, Y0 + HH * 0.5f, 46.f * S);
	PEST_TextoMeio(Canvas, TEXT("Painel das estufas"), X0 + 80.f * S, Y0 + HH * 0.5f, FlorUI::TAM_TITULO * 1.3f * S, 0.f, FlorUI::Creme, EFlorAlinha::Esquerda);
	if (Botao(X0 + PW - 170.f * S, Y0 + 17.f * S, 150.f * S, 44.f * S, TEXT("Fechar"), FlorUI::Coral, true, EFlorIcone::Nenhum))
	{
		FecharTela();
		return;
	}
	const int32 Minuto = M->MinutoAbsoluto();
	const FString TDia = FString::Printf(TEXT("Dia %d  %s"), Minuto / 1440 + 1, *FlorUI::Hora(Minuto % 1440));
	const float LDia = PEST_TextoMeio(Canvas, TDia, X0 + PW - 196.f * S, Y0 + HH * 0.5f, TamTxt * 1.2f, 0.f, FlorUI::Creme, EFlorAlinha::Direita);
	FlorUI::Icone(Canvas, EFlorIcone::Relogio, X0 + PW - 196.f * S - LDia - 22.f * S, Y0 + HH * 0.5f, 30.f * S);

	// Resumo: prontos, valor, agua de hoje, reservatorio e o controle da irrigacao.
	const float MR = 24.f * S, GR = 16.f * S;
	const float YR = Y0 + HH + 18.f * S, HR = 118.f * S;
	const float WR = (PW - 2.f * MR - 4.f * GR) / 5.f;
	const EFlorIcone IconesR[] = { EFlorIcone::Check, EFlorIcone::Moeda, EFlorIcone::Regador };
	const FString NumerosR[] = { FString::FromInt(Resumo.Prontos), FlorUI::Reais(Resumo.Valor), FString::Printf(TEXT("%.0f L"), Resumo.LitrosHoje) };
	const FLinearColor CoresR[] = { FlorUI::Verde, FlorUI::Tinta, FlorUI::Azul };
	const TCHAR* RotulosR[] = { TEXT("prontos para vender"), TEXT("valor estimado"), TEXT("agua gasta hoje") };
	for (int32 i = 0; i < 4; i++)
	{
		const float XR = X0 + MR + i * (WR + GR);
		FlorUI::Cartao(Canvas, XR, YR, WR, HR, FlorUI::Branco, FlorUI::CremeEscuro, FlorUI::RAIO_CARTAO * S, true);
		if (i < 3)
		{
			FlorUI::Icone(Canvas, IconesR[i], XR + 46.f * S, YR + HR * 0.5f, 52.f * S);
			PEST_TextoMeio(Canvas, NumerosR[i], XR + 84.f * S, YR + 44.f * S, FlorUI::TAM_NUMERO * 1.25f * S, WR - 96.f * S, CoresR[i], EFlorAlinha::Esquerda);
			PEST_TextoMeio(Canvas, RotulosR[i], XR + 86.f * S, YR + 88.f * S, TamPeq, WR - 96.f * S, FlorUI::Cinza, EFlorAlinha::Esquerda);
		}
		else
		{
			FlorUI::Icone(Canvas, EFlorIcone::Gota, XR + 46.f * S, YR + HR * 0.5f, 52.f * S);
			const FString TNivel = Resumo.Reservatorio >= 0.f ? FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Resumo.Reservatorio * 100.f)) : FString(TEXT("--"));
			PEST_TextoMeio(Canvas, TNivel, XR + 84.f * S, YR + 40.f * S, FlorUI::TAM_NUMERO * 1.25f * S, WR - 96.f * S, FlorUI::Azul, EFlorAlinha::Esquerda);
			FlorUI::Barra(Canvas, XR + 86.f * S, YR + 70.f * S, WR - 106.f * S, 14.f * S, FMath::Max(Resumo.Reservatorio, 0.f), FlorUI::Azul, FlorUI::CremeEscuro, true);
			PEST_TextoMeio(Canvas, TEXT("reservatorio"), XR + 86.f * S, YR + 98.f * S, TamPeq, WR - 96.f * S, FlorUI::Cinza, EFlorAlinha::Esquerda);
		}
	}
	{
		// Irrigacao: e uma so para todas as estufas (a central liga os pulsos em toda a rede).
		const float XR = X0 + MR + 4.f * (WR + GR);
		FlorUI::Cartao(Canvas, XR, YR, WR, HR, FlorUI::Branco, FlorUI::CremeEscuro, FlorUI::RAIO_CARTAO * S, true);
		PEST_TextoMeio(Canvas, TEXT("irrigacao: todas as estufas"), XR + 16.f * S, YR + 20.f * S, TamPeq, WR - 32.f * S, FlorUI::Cinza, EFlorAlinha::Esquerda);
		const bool bTodas = Resumo.Ligadas >= Resumo.NEstufas, bNenhuma = Resumo.Ligadas <= 0;
		const FString TGeral = bTodas ? FString(TEXT("TODAS LIGADAS")) : (bNenhuma ? FString(TEXT("TODAS DESLIGADAS"))
			: FString::Printf(TEXT("%d DE %d LIGADAS"), Resumo.Ligadas, Resumo.NEstufas));
		if (Botao(XR + 16.f * S, YR + 36.f * S, WR - 32.f * S, 40.f * S, TGeral, bTodas ? FlorUI::Verde : (bNenhuma ? FlorUI::Vermelho : FlorUI::Laranja), true, EFlorIcone::Regador))
			TrocarIrrigacao();
		if (Botao(XR + 16.f * S, YR + 82.f * S, WR - 32.f * S, 30.f * S, Resumo.bRegando ? TEXT("Regando...") : TEXT("Pulso agora"), FlorUI::Azul, !Resumo.bRegando && !bNenhuma, EFlorIcone::Gota))
			PulsoAgora();
	}

	// Cartoes das estufas.
	const int32 N = Dados.Num();
	const float Rodape = 52.f * S;
	const float YG = YR + HR + 22.f * S;
	const float AreaH = Y0 + PH - Rodape - YG;
	if (N == 0) PEST_TextoMeio(Canvas, TEXT("Nenhuma estufa construida"), X0 + PW * 0.5f, YG + AreaH * 0.5f, TamTxt * 1.3f, 0.f, FlorUI::Cinza, EFlorAlinha::Centro);
	const int32 Cols = N <= 6 ? 3 : (N <= 12 ? 4 : 5);
	const int32 Filas = FMath::Max(1, (N + Cols - 1) / Cols);
	const float GG = 16.f * S;
	const float WC = (PW - 2.f * MR - (Cols - 1) * GG) / Cols;
	const float HCd = FMath::Min(310.f * S, (AreaH - (Filas - 1) * GG) / Filas);
	int32 Clicada = INDEX_NONE, Regar = INDEX_NONE;
	for (int32 i = 0; i < N; i++)
	{
		// Botao REGAR da estufa (gotejo de todas as fileiras): so com a irrigacao manual montada.
		int32 Rega = -1;
		if (M->IrrigacaoManual) Rega = M->IrrigacaoManual->EstufaRegando(i) ? 2 : (M->IrrigacaoManual->PrecisamEstufa(i) > 0 ? 1 : 0);
		const int32 Clique = PEST_CartaoEstufa(Canvas, Dados[i], X0 + MR + (i % Cols) * (WC + GG), YG + (i / Cols) * (HCd + GG), WC, HCd, S, MX, MY, bClique, Rega);
		if (Clique == 1) Clicada = i;
		else if (Clique == 2) Regar = i;
	}
	if (Clicada != INDEX_NONE) TrocarIrrigacaoEstufa(Clicada);
	if (Regar != INDEX_NONE && M->IrrigacaoManual && M->IrrigacaoManual->RegarEstufa(Regar, true))
	{
		Mensagem = FString::Printf(TEXT("Estufa %d: regando %d vasos"), Dados[Regar].Numero, M->IrrigacaoManual->PrecisamEstufa(Regar));
		MensagemAte = static_cast<float>(GetWorld()->GetTimeSeconds()) + PEST_MENSAGEM_S;
	}

	// Rodape: legenda dos icones, mensagem da ultima acao e tecla para fechar.
	const float YF = Y0 + PH - Rodape * 0.5f - TamPeq * 0.65f;
	const EFlorIcone IconesL[] = { EFlorIcone::Check, EFlorIcone::Muda, EFlorIcone::Gota, EFlorIcone::Alerta, EFlorIcone::Lixeira };
	const TCHAR* TextosL[] = { TEXT("prontos"), TEXT("crescendo"), TEXT("com sede"), TEXT("murchos"), TEXT("mortos") };
	float XL = X0 + MR;
	for (int32 k = 0; k < 5; k++) XL += FlorUI::Valor(Canvas, IconesL[k], TextosL[k], XL, YF, TamPeq, FlorUI::Cinza) + 22.f * S;
	if (!Mensagem.IsEmpty() && GetWorld() && GetWorld()->GetTimeSeconds() < MensagemAte)
		PEST_TextoMeio(Canvas, Mensagem, X0 + PW * 0.62f, Y0 + PH - Rodape * 0.5f, TamTxt, PW * 0.3f, FlorUI::Verde, EFlorAlinha::Centro);
	FlorUI::Acao(Canvas, TEXT("E"), TEXT("Fechar"), X0 + PW - MR - 130.f * S, YF - 4.f * S, TamPeq, FlorUI::Tinta);

	// Cursor desenhado por cima (o do sistema pode nao aparecer em tela cheia).
	if (MX >= 0.f && MY >= 0.f)
	{
		FlorUI::Retangulo(Canvas, MX - 1.f, MY - 1.f, 12.f * S + 2.f, 3.f * S + 2.f, FlorUI::Tinta);
		FlorUI::Retangulo(Canvas, MX - 1.f, MY - 1.f, 3.f * S + 2.f, 12.f * S + 2.f, FlorUI::Tinta);
		FlorUI::Retangulo(Canvas, MX, MY, 12.f * S, 3.f * S, FlorUI::Branco);
		FlorUI::Retangulo(Canvas, MX, MY, 3.f * S, 12.f * S, FlorUI::Branco);
	}
}
