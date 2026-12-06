// Mural da loja (agente UI): lousa com cartoes de papel na parede direita da loja, desenhada com FlorUI num render
// target (UFlorTela) que so redesenha quando os numeros mudam. E abre a versao em tela cheia no HUD.
#include "MuralLoja.h"
#include "FlorUI.h"
#include "FlorTela.h"
#include "MundoFlor.h"
#include "FlorEspecies.h"
#include "BuqueCatalogo.h"
#include "Buques.h"
#include "Loja.h"
#include "Deposito.h"
#include "FlorSave.h"
#include "Gestao.h"
#include "Components/SceneComponent.h"
#include "Components/TextRenderComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// ---------- lugar (metros Unity: x lado, y altura, z frente) ----------
	constexpr float MUR_PAREDE_X = 5.9f;        // face interna da parede direita da loja
	constexpr float MUR_Z = 8.62f;              // centro (acima da lixeira do caixa, entre o armario e a estante de baldes)
	constexpr float MUR_Y = 1.75f;              // centro na altura dos olhos
	constexpr float MUR_LARG = 1.65f, MUR_ALT = 1.0f;
	constexpr float MUR_MOLDURA = 0.05f;        // ripa da moldura (largura e profundidade)
	constexpr float MUR_RECUO = 0.035f;         // a tela fica entre a parede e a frente da moldura
	// ---------- render target (mesma proporcao do quadro) ----------
	constexpr int32 MUR_RT_W = 1320, MUR_RT_H = 800;
	constexpr float MUR_BRILHO = 0.85f;         // a lousa fica num canto pouco iluminado: emissivo forte para ler de longe
	// ---------- regras ----------
	constexpr float MUR_TICK = 0.5f;            // s entre conferencias dos dados
	constexpr float MUR_FECHA_LONGE = 450.f;    // cm: longe disso a tela cheia fecha sozinha
	constexpr int32 MUR_VITRINE_LINHAS = 4;
	constexpr int32 MUR_ENCOMENDAS_LINHAS = 4;
	constexpr int32 MUR_BUQUES_LINHAS = 3;
	constexpr int32 MUR_FALTA_LINHAS = 5;

	FVector MUR_U(float X, float Y, float Z) { return AMundoFlor::U(X, Y, Z); }

	/** Prazo curto: "07:00", "amanha 07:00" ou "dia 5 07:00". */
	FString MUR_Quando(int32 Minuto, int32 Agora)
	{
		const int32 DiaM = Minuto / 1440, DiaA = Agora / 1440;
		if (DiaM == DiaA) return TEXT("hoje ") + FlorUI::Hora(Minuto);
		if (DiaM == DiaA + 1) return TEXT("amanha ") + FlorUI::Hora(Minuto);
		return FString::Printf(TEXT("dia %d %s"), DiaM + 1, *FlorUI::Hora(Minuto));
	}

	/** Cartao de papel preso com alfinete; devolve o Y do conteudo (abaixo do titulo). */
	float MUR_Papel(UCanvas* C, float X, float Y, float W, float H, float K, EFlorIcone I, const FString& Titulo, const FLinearColor& Alfinete, const FLinearColor& Papel)
	{
		FlorUI::RetanguloRedondo(C, X + 4.f * K, Y + 7.f * K, W, H, 10.f * K, FLinearColor(0.f, 0.f, 0.f, 0.35f));
		FlorUI::RetanguloRedondo(C, X, Y, W, H, 10.f * K, Papel);
		FlorUI::Retangulo(C, X, Y + 58.f * K, W, 2.f * K, FlorUI::ComAlfa(FlorUI::Tinta, 0.12f));
		FlorUI::Circulo(C, X + W * 0.5f + 2.f * K, Y + 4.f * K, 10.f * K, FLinearColor(0.f, 0.f, 0.f, 0.3f), 16);
		FlorUI::Circulo(C, X + W * 0.5f, Y + 2.f * K, 10.f * K, Alfinete, 16);
		FlorUI::Circulo(C, X + W * 0.5f - 3.f * K, Y - 1.f * K, 3.5f * K, FLinearColor(1.f, 1.f, 1.f, 0.6f), 8);
		FlorUI::Icone(C, I, X + 34.f * K, Y + 32.f * K, 40.f * K);
		FlorUI::Texto(C, Titulo, X + 62.f * K, Y + 17.f * K, 27.f * K, FlorUI::Tinta, EFlorAlinha::Esquerda, false);
		return Y + 70.f * K;
	}

	/** Pilula de numero (fundo colorido, texto branco) alinhada a direita em XD; devolve a largura. */
	float MUR_Numero(UCanvas* C, const FString& T, float XD, float Y, float K, const FLinearColor& Fundo)
	{
		const float Tam = 19.f * K;
		const float W = FlorUI::LarguraSelo(C, T, Tam);
		FlorUI::Selo(C, T, XD - W, Y, Tam, Fundo, FlorUI::Branco);
		return W;
	}
}

// ======================= dados =======================

TArray<int32> FMuralDados::Chave() const
{
	TArray<int32> K;
	K.Add(Dia);
	K.Add(LugaresVitrine);
	K.Add(LivresVitrine);
	K.Add(SedeVitrine);
	for (const TPair<int32, int32>& P : Vitrine)
	{
		K.Add(P.Key);
		K.Add(P.Value);
	}
	for (const FMuralItem& It : Camara) K.Add(It.Qtd);
	K.Add(Falta.Num());
	for (const FMuralItem& It : Falta)
	{
		K.Add(It.Item);
		K.Add(It.Qtd);
	}
	for (const FMuralEncomenda& E : Encomendas)
	{
		K.Add(E.Id);
		K.Add(E.bChegou ? 1 : 0);
		// O "hoje/amanha" muda na virada do dia (Dia ja esta na chave).
	}
	K.Add(BuquesFila);
	K.Add(BuquesProntos);
	for (const FMuralBuque& B : ProximosBuques)
	{
		K.Add(B.Prazo);
		K.Add(B.bEsperando ? 1 : 0);
		K.Add(static_cast<int32>(GetTypeHash(B.Cliente)));
		// Atrasado muda a cor: entra quando passa do prazo.
		K.Add(!B.bEsperando && AgoraMin > B.Prazo ? 1 : 0);
	}
	K.Add(bGestao ? 1 : 0);
	K.Add(FMath::RoundToInt(Entradas));
	K.Add(FMath::RoundToInt(Saidas));
	K.Add(FMath::RoundToInt(SaldoCaixa));
	K.Add(Alertas);
	K.Add(static_cast<int32>(GetTypeHash(Acao)));
	return K;
}

// ======================= ator =======================

AMuralLoja::AMuralLoja()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = MUR_TICK;
	Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	RootComponent = Raiz;
}

void AMuralLoja::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	// ---- Moldura de madeira, fundo e aparador de giz (kit do AMundoFlor, metros Unity) ----
	UMaterialInterface* Madeira = M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#b07848")));
	UMaterialInterface* Fundo = M->Cor(TEXT("#1c2f27"), 0.9f);
	const float XF = MUR_PAREDE_X - MUR_MOLDURA * 0.5f;          // centro das ripas (encostadas na parede)
	const float MeiaL = MUR_LARG * 0.5f, MeiaA = MUR_ALT * 0.5f;
	M->Caixa(MUR_PAREDE_X - 0.01f, MUR_Y, MUR_Z, 0.02f, MUR_ALT + 0.02f, MUR_LARG + 0.02f, Fundo, TEXT(""), false);
	M->Caixa(XF, MUR_Y + MeiaA + MUR_MOLDURA * 0.5f, MUR_Z, MUR_MOLDURA, MUR_MOLDURA, MUR_LARG + 2.f * MUR_MOLDURA, Madeira, TEXT(""), false);
	M->Caixa(XF, MUR_Y - MeiaA - MUR_MOLDURA * 0.5f, MUR_Z, MUR_MOLDURA, MUR_MOLDURA, MUR_LARG + 2.f * MUR_MOLDURA, Madeira, TEXT(""), false);
	M->Caixa(XF, MUR_Y, MUR_Z - MeiaL - MUR_MOLDURA * 0.5f, MUR_MOLDURA, MUR_ALT, MUR_MOLDURA, Madeira, TEXT(""), false);
	M->Caixa(XF, MUR_Y, MUR_Z + MeiaL + MUR_MOLDURA * 0.5f, MUR_MOLDURA, MUR_ALT, MUR_MOLDURA, Madeira, TEXT(""), false);
	// Aparador de giz embaixo (com dois tocos de giz).
	M->Caixa(MUR_PAREDE_X - 0.05f, MUR_Y - MeiaA - MUR_MOLDURA - 0.015f, MUR_Z, 0.1f, 0.03f, MUR_LARG * 0.8f, Madeira, TEXT(""), false);
	M->Caixa(MUR_PAREDE_X - 0.06f, MUR_Y - MeiaA - MUR_MOLDURA + 0.008f, MUR_Z - 0.3f, 0.012f, 0.012f, 0.07f, M->Cor(TEXT("#f4f0e2"), 0.95f), TEXT(""), false);
	M->Caixa(MUR_PAREDE_X - 0.07f, MUR_Y - MeiaA - MUR_MOLDURA + 0.008f, MUR_Z - 0.18f, 0.012f, 0.012f, 0.05f, M->Cor(TEXT("#f8bbd0"), 0.95f), TEXT(""), false);

	// ---- Tela (render target) num quad virado para dentro da loja (-x Unity = -Y Unreal) ----
	Centro = MUR_U(MUR_PAREDE_X - MUR_RECUO, MUR_Y, MUR_Z);
	Tela = UFlorTela::Criar(this, MUR_RT_W, MUR_RT_H, [this](UCanvas* C, float W, float H) { DesenharConteudo(C, 0.f, 0.f, W, H); }, MUR_BRILHO);
	UMaterialInterface* MatTela = Tela ? Tela->Material() : nullptr;
	Quadro = UFlorTela::Quadro(this, Raiz, FTransform(FRotator(0.f, -90.f, 0.f), Centro), MUR_LARG * 100.f, MUR_ALT * 100.f,
		MatTela ? MatTela : M->Cor(TEXT("#1f5e43"), 0.9f), true);
	if (!MatTela)
	{
		// Plano B: linhas de texto 3D (sem o material da tela, ex.: o editor ainda nao rodou a etapa_ui.py).
		for (int32 i = 0; i < 6; i++)
		{
			UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
			T->SetupAttachment(Raiz);
			T->SetRelativeLocationAndRotation(MUR_U(MUR_PAREDE_X - MUR_RECUO - 0.005f, MUR_Y + MeiaA - 0.12f - i * 0.15f, MUR_Z), FRotator(0.f, -90.f, 0.f));
			T->SetHorizontalAlignment(EHTA_Center);
			T->SetVerticalAlignment(EVRTA_TextCenter);
			T->SetWorldSize(i == 0 ? 9.f : 6.5f);
			T->SetTextRenderColor(i == 0 ? FColor(255, 246, 227) : FColor(230, 240, 232));
			T->SetCastShadow(false);
			T->RegisterComponent();
			Reserva.Add(T);
		}
	}
	Atualizar(true);
}

void AMuralLoja::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M) return;
	Atualizar(false);
	// Tela cheia: fecha se o jogador se afasta (ele continua andando enquanto ve o mural).
	if (bTela)
		if (const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
			if (FVector::Dist(P->GetActorLocation(), Centro) > MUR_FECHA_LONGE) FecharTela();
}

void AMuralLoja::AbrirTela()
{
	Atualizar(true);
	bTela = true;
}

void AMuralLoja::FecharTela()
{
	bTela = false;
}

void AMuralLoja::Coletar(FMuralDados& D) const
{
	D = FMuralDados();
	const FFlorStatus St = M->Status();
	D.Dia = St.Dia;
	D.AgoraMin = M->MinutoAbsoluto();
	D.SaldoCaixa = St.Saldo;
	// Vitrines: vasos por especie, lugares livres e sede.
	TMap<int32, int32> PorEspecie;
	M->ResumoVitrines(PorEspecie, D.LivresVitrine, D.SedeVitrine);
	D.LugaresVitrine = St.LugaresVitrine;
	for (const TPair<int32, int32>& P : PorEspecie) D.Vitrine.Add(TPair<int32, int32>(P.Key, P.Value));
	D.Vitrine.Sort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Value != B.Value ? A.Value > B.Value : A.Key < B.Key; });
	// Estoque: camara fria (flores e folhagens) e o que esta abaixo de um pacote (camara e estoque seco).
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	for (int32 i = 0; i < Cat.Num(); i++)
	{
		FMuralItem It;
		It.Item = i;
		It.Qtd = M->Estoque(Cat[i].Id);
		It.Minimo = FMath::Max(1, Cat[i].Pacote);
		if (Cat[i].bRefrigerado) D.Camara.Add(It);
		if (It.Qtd < It.Minimo) D.Falta.Add(It);
	}
	// Encomendas a caminho (deposito).
	if (M->Loja)
		if (const ADeposito* Dep = M->Loja->Deposito())
			for (const FEncomendaSalva& E : Dep->Encomendas())
			{
				FMuralEncomenda En;
				En.Id = E.Id;
				En.Chegada = E.MinutoChegada;
				En.Itens = E.Itens.Num();
				for (int32 Pac : E.Pacotes) En.Pacotes += Pac;
				En.bExpressa = E.bExpressa;
				En.bChegou = E.MinutoChegada <= D.AgoraMin;
				D.Encomendas.Add(En);
			}
	D.Encomendas.Sort([](const FMuralEncomenda& A, const FMuralEncomenda& B) { return A.Chegada < B.Chegada; });
	// Pedidos de buque (fila com prioridade).
	if (M->Buques)
	{
		for (const FPedidoBuque& P : M->Buques->Pedidos())
		{
			if (P.Estado == EEstadoPedido::NaFila) D.BuquesFila++;
			else if (P.Estado == EEstadoPedido::Pronto) D.BuquesProntos++;
		}
		const TArray<int32> Fila = M->Buques->FilaPrioridade();
		for (int32 k = 0; k < Fila.Num() && D.ProximosBuques.Num() < MUR_BUQUES_LINHAS; k++)
			if (const FPedidoBuque* P = M->Buques->Pedido(Fila[k]))
			{
				FMuralBuque B;
				B.Cliente = P->Cliente;
				B.Prazo = P->Prazo;
				B.bEsperando = P->Quem.IsValid();
				B.bTelefone = P->bTelefone;
				D.ProximosBuques.Add(B);
			}
	}
	// Resumo do dia (livro caixa da gestao; sem ela, so as vendas do HUD).
	if (M->Gestao)
	{
		const FDiaGestao& Hoje = M->Gestao->Hoje();
		D.bGestao = true;
		D.Entradas = UGestao::Entradas(Hoje);
		D.Saidas = UGestao::Saidas(Hoje);
		D.Alertas = M->Gestao->Alertas();
	}
	else D.Entradas = St.VendasHoje;
	// Faca agora: uma tarefa so, a mais importante, em palavras simples (jogador leigo).
	int32 Acabou = 0;
	for (const FMuralItem& It : D.Falta)
		if (It.Qtd <= 0) Acabou++;
	const FMuralBuque* Urgente = nullptr;
	for (const FMuralBuque& B : D.ProximosBuques)
		if (B.bEsperando || D.AgoraMin > B.Prazo)
		{
			Urgente = &B;
			break;
		}
	auto Definir = [&D](EFlorSemaforo Cor, EFlorIcone I, const FString& T) { D.CorAcao = Cor; D.IconeAcao = I; D.Acao = T; };
	if (Urgente) Definir(EFlorSemaforo::Urgente, EFlorIcone::Buque, FString::Printf(TEXT("Monte o buque de %s"), *Urgente->Cliente));
	else if (D.LugaresVitrine > 0 && D.LivresVitrine >= D.LugaresVitrine) Definir(EFlorSemaforo::Urgente, EFlorIcone::Vaso, TEXT("Vitrine vazia: traga vasos floridos"));
	else if (D.SedeVitrine > 0) Definir(EFlorSemaforo::Urgente, EFlorIcone::Gota, TEXT("Regue a vitrine"));
	else if (Acabou > 0) Definir(EFlorSemaforo::Atencao, EFlorIcone::Caminhao, FString::Printf(TEXT("Acabaram %d flores: encomende no deposito"), Acabou));
	else if (D.Falta.Num() > 0) Definir(EFlorSemaforo::Atencao, EFlorIcone::Caminhao, TEXT("Estoque acabando: encomende no deposito"));
	else if (D.LivresVitrine * 2 > D.LugaresVitrine) Definir(EFlorSemaforo::Atencao, EFlorIcone::Vaso, TEXT("Tem espaco na vitrine: traga vasos"));
	else if (D.BuquesFila > 0) Definir(EFlorSemaforo::Bom, EFlorIcone::Buque, TEXT("Monte os buques da fila"));
	else Definir(EFlorSemaforo::Bom, EFlorIcone::Check, TEXT("Tudo em dia!"));
}

void AMuralLoja::Atualizar(bool bForcar)
{
	if (!M) return;
	Coletar(Dados);
	const TArray<int32> Nova = Dados.Chave();
	if (!bForcar && Nova == ChaveAtual) return;
	ChaveAtual = Nova;
	if (Tela) Tela->Redesenhar();
	AtualizarDica();
	AtualizarReserva();
}

void AMuralLoja::AtualizarDica()
{
	if (!M || !Quadro) return;
	int32 Vasos = 0;
	for (const TPair<int32, int32>& P : Dados.Vitrine) Vasos += P.Value;
	FFlorCartao C;
	C.Titulo(EFlorIcone::Lista, TEXT("Mural da loja"));
	C.Passo(Dados.CorAcao, Dados.Acao, Dados.IconeAcao);
	C.Valor(EFlorIcone::Vaso, FString::Printf(TEXT("%d/%d"), Vasos, Dados.LugaresVitrine));
	if (Dados.Falta.Num() > 0) C.Valor(EFlorIcone::Alerta, FString::Printf(TEXT("%d faltam"), Dados.Falta.Num()), FlorUI::Coral);
	if (Dados.Encomendas.Num() > 0) C.Valor(EFlorIcone::Caminhao, FString::Printf(TEXT("%d"), Dados.Encomendas.Num()));
	if (Dados.BuquesFila > 0) C.Valor(EFlorIcone::Buque, FString::Printf(TEXT("%d"), Dados.BuquesFila));
	C.Tecla(TEXT("E"), TEXT("Ver"));
	C.Acao(EFlorAcao::Mural);
	M->AdicionarDica(Quadro, C.ToString());
}

void AMuralLoja::AtualizarReserva()
{
	if (Reserva.Num() < 6) return;
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	int32 Vasos = 0;
	for (const TPair<int32, int32>& P : Dados.Vitrine) Vasos += P.Value;
	TArray<FString> L;
	L.Add(TEXT("MURAL DA LOJA"));
	L.Add(FString::Printf(TEXT("Vitrines: %d/%d vasos"), Vasos, Dados.LugaresVitrine));
	FString Falta = TEXT("Falta: ");
	for (int32 i = 0; i < Dados.Falta.Num() && i < 3; i++)
		Falta += (i > 0 ? TEXT(", ") : TEXT("")) + FString(Cat[Dados.Falta[i].Item].Nome);
	L.Add(Dados.Falta.Num() > 0 ? Falta : FString(TEXT("Estoque em dia")));
	L.Add(FString::Printf(TEXT("Encomendas a caminho: %d"), Dados.Encomendas.Num()));
	L.Add(FString::Printf(TEXT("Buques: %d na fila, %d prontos"), Dados.BuquesFila, Dados.BuquesProntos));
	L.Add(FString::Printf(TEXT("Hoje: +%s  -%s"), *FlorUI::Reais(Dados.Entradas), *FlorUI::Reais(Dados.Saidas)));
	for (int32 i = 0; i < Reserva.Num() && i < L.Num(); i++)
		if (Reserva[i]) Reserva[i]->SetText(FText::FromString(L[i]));
}

// ======================= desenho =======================

void AMuralLoja::DesenharTela(UCanvas* Canvas)
{
	if (!Canvas) return;
	const float SW = Canvas->ClipX, SH = Canvas->ClipY;
	FlorUI::Retangulo(Canvas, 0.f, 0.f, SW, SH, FLinearColor(0.f, 0.f, 0.f, 0.6f));
	// Mesma proporcao do quadro, 92% da tela.
	const float Prop = static_cast<float>(MUR_RT_W) / MUR_RT_H;
	float W = SW * 0.92f, H = W / Prop;
	if (H > SH * 0.86f)
	{
		H = SH * 0.86f;
		W = H * Prop;
	}
	const float X = (SW - W) * 0.5f, Y = (SH - H) * 0.5f - SH * 0.02f;
	const float S = FlorUI::Escala(Canvas);
	FlorUI::RetanguloRedondo(Canvas, X - 14.f * S, Y - 14.f * S, W + 28.f * S, H + 28.f * S, 16.f * S, FlorUI::Hex(TEXT("#b07848")));
	DesenharConteudo(Canvas, X, Y, W, H);
	FlorUI::Acao(Canvas, TEXT("E"), TEXT("Fechar"), X, Y + H + 24.f * S, FlorUI::TAM_TEXTO * S, FlorUI::Creme);
}

void AMuralLoja::DesenharConteudo(UCanvas* C, float X, float Y, float W, float H) const
{
	if (!C) return;
	const float K = W / MUR_RT_W;                  // tudo medido no tamanho do render target (1320 x 800)
	const FMuralDados& D = Dados;
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	const TArray<FEspecieFlor>& Esp = CatalogoEspecies();
	const FLinearColor Papel = FlorUI::Creme;
	const FLinearColor Suave = FlorUI::Hex(TEXT("#6b766f"));

	// ---- Lousa: verde escuro com manchas de giz apagado ----
	FlorUI::Retangulo(C, X, Y, W, H, FlorUI::Hex(TEXT("#22392f")));
	FRandomStream R(31);
	for (int32 i = 0; i < 14; i++)
		FlorUI::Circulo(C, X + R.FRandRange(0.f, W), Y + R.FRandRange(0.f, H), R.FRandRange(40.f, 140.f) * K, FLinearColor(1.f, 1.f, 1.f, 0.025f), 20);
	// Titulo escrito "a giz".
	FlorUI::Icone(C, EFlorIcone::Flor, X + 50.f * K, Y + 44.f * K, 46.f * K);
	const float WTit = FlorUI::Texto(C, TEXT("MURAL DA LOJA"), X + 84.f * K, Y + 12.f * K, 34.f * K, FlorUI::Creme);
	FlorUI::Texto(C, FString::Printf(TEXT("Dia %d"), D.Dia), X + 86.f * K, Y + 50.f * K, 20.f * K, FlorUI::Hex(TEXT("#f8bbd0")));
	// Faixa "faca agora" (semaforo): a primeira coisa que o olho ve no mural.
	{
		const float XA = X + 84.f * K + FMath::Max(WTit, 260.f * K) + 30.f * K, YA = Y + 14.f * K, HA = 56.f * K;
		const float WA = X + W - 30.f * K - XA;
		const FLinearColor CorA = FlorUI::CorSemaforo(D.CorAcao);
		const bool bClaro = D.CorAcao == EFlorSemaforo::Atencao;
		FlorUI::RetanguloRedondo(C, XA + 3.f * K, YA + 5.f * K, WA, HA, 14.f * K, FLinearColor(0.f, 0.f, 0.f, 0.3f));
		FlorUI::RetanguloRedondo(C, XA, YA, WA, HA, 14.f * K, CorA);
		FlorUI::Circulo(C, XA + 34.f * K, YA + HA * 0.5f, 22.f * K, FLinearColor(1.f, 1.f, 1.f, 0.92f), 20);
		FlorUI::Icone(C, D.IconeAcao, XA + 34.f * K, YA + HA * 0.5f, 34.f * K);
		FlorUI::Texto(C, TEXT("FACA AGORA"), XA + 66.f * K, YA + 6.f * K, 15.f * K, bClaro ? FlorUI::Tinta : FlorUI::Creme, EFlorAlinha::Esquerda, false);
		FlorUI::Texto(C, FlorUI::Caber(C, D.Acao, 26.f * K, WA - 82.f * K), XA + 66.f * K, YA + 22.f * K, 26.f * K, bClaro ? FlorUI::Tinta : FlorUI::Branco, EFlorAlinha::Esquerda, !bClaro);
	}
	FlorUI::Retangulo(C, X + 30.f * K, Y + 78.f * K, W - 60.f * K, 2.f * K, FLinearColor(1.f, 1.f, 1.f, 0.18f));

	const float M0 = 28.f * K, Gap = 22.f * K;
	const float ColW = (W - 2.f * M0 - 2.f * Gap) / 3.f;
	const float Y0 = Y + 100.f * K;
	const float RowH = 258.f * K;
	const float Col[3] = { X + M0, X + M0 + ColW + Gap, X + M0 + 2.f * (ColW + Gap) };
	const float Lin = 30.f * K, Tam = 20.f * K;

	// ---- 1) Na loja: vasos nas vitrines por especie ----
	{
		const float CX = Col[0], CW = ColW;
		float YY = MUR_Papel(C, CX, Y0, CW, RowH, K, EFlorIcone::Vaso, TEXT("Na loja"), FlorUI::Verde, Papel);
		if (D.Vitrine.Num() == 0)
			FlorUI::Texto(C, TEXT("Vitrines vazias!"), CX + 20.f * K, YY + 6.f * K, Tam, FlorUI::Vermelho, EFlorAlinha::Esquerda, false);
		for (int32 i = 0; i < D.Vitrine.Num() && i < MUR_VITRINE_LINHAS; i++)
		{
			const int32 E = D.Vitrine[i].Key;
			const bool bUltima = i == MUR_VITRINE_LINHAS - 1 && D.Vitrine.Num() > MUR_VITRINE_LINHAS;
			FlorUI::Icone(C, bUltima ? EFlorIcone::Lista : (Esp.IsValidIndex(E) && Esp[E].bFolhagem ? EFlorIcone::Folha : EFlorIcone::Flor), CX + 30.f * K, YY + Lin * 0.5f, 24.f * K);
			const FString Nome = bUltima ? FString::Printf(TEXT("+%d especies"), D.Vitrine.Num() - i) : FString(Esp.IsValidIndex(E) ? Esp[E].Nome : TEXT("?"));
			FlorUI::Texto(C, FlorUI::Caber(C, Nome, Tam, CW - 130.f * K), CX + 50.f * K, YY + (Lin - Tam) * 0.5f, Tam, FlorUI::Tinta, EFlorAlinha::Esquerda, false);
			if (!bUltima) MUR_Numero(C, FString::Printf(TEXT("x%d"), D.Vitrine[i].Value), CX + CW - 16.f * K, YY + 1.f * K, K, FlorUI::Verde);
			YY += Lin;
		}
		// Rodape: lugares ocupados, livres e sede.
		const float YR = Y0 + RowH - 44.f * K;
		float XR = CX + 16.f * K;
		XR += FlorUI::Selo(C, FString::Printf(TEXT("%d/%d"), D.LugaresVitrine - D.LivresVitrine, D.LugaresVitrine), XR, YR, 18.f * K, FlorUI::VerdeEscuro, FlorUI::Branco, EFlorIcone::Vaso) + 8.f * K;
		if (D.LivresVitrine > 0) XR += FlorUI::Selo(C, FString::Printf(TEXT("%d livres"), D.LivresVitrine), XR, YR, 18.f * K, FlorUI::Laranja, FlorUI::Branco) + 8.f * K;
		if (D.SedeVitrine > 0) FlorUI::Selo(C, FString::Printf(TEXT("%d"), D.SedeVitrine), XR, YR, 18.f * K, FlorUI::Vermelho, FlorUI::Branco, EFlorIcone::Gota);
	}

	// ---- 2) Camara fria: estoque de flores e folhagens (vermelho abaixo de um pacote) ----
	{
		const float CX = Col[1], CW = ColW, CH = 2.f * RowH + Gap;
		float YY = MUR_Papel(C, CX, Y0, CW, CH, K, EFlorIcone::Neve, TEXT("Camara fria"), FlorUI::Azul, Papel);
		// Jogador leigo: tres numeros grandes (tem / pouco / acabou) em vez da lista inteira; o detalhe fica na tela cheia (E).
		int32 NOk = 0, NPouco = 0, NAcabou = 0;
		for (const FMuralItem& It : D.Camara)
		{
			if (It.Qtd <= 0) NAcabou++;
			else if (It.Qtd < It.Minimo) NPouco++;
			else NOk++;
		}
		struct FMurContagem { EFlorIcone Icone; const TCHAR* Rotulo; int32 N; FLinearColor Cor; };
		const FMurContagem Contas[] = {
			{ EFlorIcone::Check, TEXT("tem"), NOk, FlorUI::Verde },
			{ EFlorIcone::Alerta, TEXT("pouco"), NPouco, FlorUI::Laranja },
			{ EFlorIcone::Lixeira, TEXT("acabou"), NAcabou, FlorUI::Vermelho },
		};
		const float HL = 92.f * K;
		for (const FMurContagem& Ct : Contas)
		{
			const bool bApagado = Ct.N == 0 && Ct.Cor != FlorUI::Verde;
			const FLinearColor CorL = bApagado ? FlorUI::Hex(TEXT("#b9c2bc")) : Ct.Cor;
			FlorUI::RetanguloRedondo(C, CX + 16.f * K, YY, CW - 32.f * K, HL - 12.f * K, 14.f * K, FLinearColor(CorL.R, CorL.G, CorL.B, 0.16f));
			FlorUI::Icone(C, Ct.Icone, CX + 56.f * K, YY + (HL - 12.f * K) * 0.5f, 44.f * K);
			FlorUI::Texto(C, FString::Printf(TEXT("%d"), Ct.N), CX + 96.f * K, YY + 8.f * K, 52.f * K, CorL, EFlorAlinha::Esquerda, false);
			FlorUI::Texto(C, Ct.Rotulo, CX + CW - 30.f * K, YY + 22.f * K, 28.f * K, CorL, EFlorAlinha::Direita, false);
			YY += HL;
		}
		// Uma linha de cor por item (bolinhas), so para dar o panorama de um olhar.
		const float Bol = FMath::Min(22.f * K, (CW - 32.f * K) / FMath::Max(1, D.Camara.Num()));
		float XBol = CX + 16.f * K + Bol * 0.5f;
		for (const FMuralItem& It : D.Camara)
		{
			const FItemBuque& B = Cat[It.Item];
			const FLinearColor Anel = It.Qtd <= 0 ? FlorUI::Vermelho : (It.Qtd < It.Minimo ? FlorUI::Laranja : FlorUI::Verde);
			FlorUI::Circulo(C, XBol, YY + 14.f * K, Bol * 0.48f, Anel, 14);
			FlorUI::Circulo(C, XBol, YY + 14.f * K, Bol * 0.34f, FlorUI::Hex(B.CorHex), 14);
			XBol += Bol;
		}
		FlorUI::Texto(C, TEXT("E: ver a lista"), CX + CW * 0.5f, YY + 34.f * K, 18.f * K, Suave, EFlorAlinha::Centro, false);
	}

	// ---- 3) Encomendas a caminho ----
	{
		const float CX = Col[2], CW = ColW;
		float YY = MUR_Papel(C, CX, Y0, CW, RowH, K, EFlorIcone::Caminhao, TEXT("Encomendas"), FlorUI::Laranja, Papel);
		if (D.Encomendas.Num() == 0)
			FlorUI::Texto(C, TEXT("Nada a caminho"), CX + 20.f * K, YY + 6.f * K, Tam, Suave, EFlorAlinha::Esquerda, false);
		for (int32 i = 0; i < D.Encomendas.Num() && i < MUR_ENCOMENDAS_LINHAS; i++)
		{
			const FMuralEncomenda& E = D.Encomendas[i];
			const float LinE = 40.f * K;
			FlorUI::Icone(C, E.bChegou ? EFlorIcone::Check : EFlorIcone::Relogio, CX + 30.f * K, YY + LinE * 0.5f, 26.f * K);
			const FString Quando = E.bChegou ? FString(TEXT("chegou: doca")) : MUR_Quando(E.Chegada, D.AgoraMin);
			FlorUI::Texto(C, Quando, CX + 52.f * K, YY + (LinE - Tam) * 0.5f, Tam, E.bChegou ? FlorUI::Verde : FlorUI::Tinta, EFlorAlinha::Esquerda, false);
			float XD = CX + CW - 16.f * K;
			XD -= MUR_Numero(C, FString::Printf(TEXT("%d %s"), E.Pacotes, E.Pacotes == 1 ? TEXT("caixa") : TEXT("caixas")), XD, YY + 6.f * K, K, FlorUI::VerdeEscuro) + 6.f * K;
			if (E.bExpressa) MUR_Numero(C, TEXT("2h"), XD, YY + 6.f * K, K, FlorUI::Laranja);
			YY += LinE;
		}
		if (D.Encomendas.Num() > MUR_ENCOMENDAS_LINHAS)
			FlorUI::Texto(C, FString::Printf(TEXT("+%d"), D.Encomendas.Num() - MUR_ENCOMENDAS_LINHAS), CX + 52.f * K, YY, Tam, Suave, EFlorAlinha::Esquerda, false);
	}

	// ---- 4) Falta (estoque abaixo de um pacote e vitrine vazia) ----
	{
		const float CX = Col[0], CW = ColW, YC = Y0 + RowH + Gap;
		const bool bTudoOk = D.Falta.Num() == 0 && D.LivresVitrine < D.LugaresVitrine;
		float YY = MUR_Papel(C, CX, YC, CW, RowH, K, bTudoOk ? EFlorIcone::Check : EFlorIcone::Alerta, TEXT("Falta"),
			FlorUI::Vermelho, bTudoOk ? Papel : FlorUI::Hex(TEXT("#ffe3df")));
		if (bTudoOk) FlorUI::Texto(C, TEXT("Tudo em dia!"), CX + 20.f * K, YY + 6.f * K, Tam, FlorUI::Verde, EFlorAlinha::Esquerda, false);
		int32 Linhas = 0;
		if (D.LugaresVitrine > 0 && D.LivresVitrine >= D.LugaresVitrine)
		{
			FlorUI::Icone(C, EFlorIcone::Vaso, CX + 30.f * K, YY + Lin * 0.5f, 24.f * K);
			FlorUI::Texto(C, TEXT("Vitrines vazias"), CX + 50.f * K, YY + (Lin - Tam) * 0.5f, Tam, FlorUI::Vermelho, EFlorAlinha::Esquerda, false);
			YY += Lin;
			Linhas++;
		}
		for (int32 i = 0; i < D.Falta.Num() && Linhas < MUR_FALTA_LINHAS; i++, Linhas++)
		{
			const FMuralItem& It = D.Falta[i];
			const bool bUltima = Linhas == MUR_FALTA_LINHAS - 1 && D.Falta.Num() - i > 1;
			const FItemBuque& B = Cat[It.Item];
			FlorUI::Circulo(C, CX + 30.f * K, YY + Lin * 0.5f, 9.f * K, FlorUI::Tinta, 14);
			FlorUI::Circulo(C, CX + 30.f * K, YY + Lin * 0.5f, 7.f * K, FlorUI::Hex(B.CorHex), 14);
			const FString Nome = bUltima ? FString::Printf(TEXT("+%d itens"), D.Falta.Num() - i) : FString(B.Nome);
			FlorUI::Texto(C, FlorUI::Caber(C, Nome, Tam, CW - 140.f * K), CX + 50.f * K, YY + (Lin - Tam) * 0.5f, Tam, FlorUI::Vermelho, EFlorAlinha::Esquerda, false);
			// Palavra simples em vez de "12/20": acabou (vermelho) ou pouco (laranja).
			if (!bUltima) MUR_Numero(C, It.Qtd <= 0 ? FString(TEXT("acabou")) : FString(TEXT("pouco")), CX + CW - 16.f * K, YY + 1.f * K, K, It.Qtd <= 0 ? FlorUI::Vermelho : FlorUI::Laranja);
			YY += Lin;
		}
	}

	// ---- 5) Buques: fila, prontos e os proximos ----
	{
		const float CX = Col[2], CW = ColW, YC = Y0 + RowH + Gap;
		float YY = MUR_Papel(C, CX, YC, CW, RowH, K, EFlorIcone::Buque, TEXT("Buques"), FlorUI::Rosa, Papel);
		float XB = CX + 16.f * K;
		XB += FlorUI::Selo(C, FString::Printf(TEXT("%d na fila"), D.BuquesFila), XB, YY, 18.f * K, FlorUI::Roxo, FlorUI::Branco, EFlorIcone::Lista) + 8.f * K;
		FlorUI::Selo(C, FString::Printf(TEXT("%d %s"), D.BuquesProntos, D.BuquesProntos == 1 ? TEXT("pronto") : TEXT("prontos")), XB, YY, 18.f * K, FlorUI::Verde, FlorUI::Branco, EFlorIcone::Check);
		YY += 40.f * K;
		for (const FMuralBuque& B : D.ProximosBuques)
		{
			const bool bAtraso = !B.bEsperando && D.AgoraMin > B.Prazo;
			FlorUI::Icone(C, B.bEsperando ? EFlorIcone::Pessoa : (B.bTelefone ? EFlorIcone::Telefone : EFlorIcone::Relogio), CX + 30.f * K, YY + Lin * 0.5f, 24.f * K);
			FlorUI::Texto(C, FlorUI::Caber(C, B.Cliente, Tam, CW - 190.f * K), CX + 50.f * K, YY + (Lin - Tam) * 0.5f, Tam, FlorUI::Tinta, EFlorAlinha::Esquerda, false);
			const FString Quando = B.bEsperando ? FString(TEXT("esperando")) : (bAtraso ? FString(TEXT("atrasado")) : MUR_Quando(B.Prazo, D.AgoraMin));
			FlorUI::Texto(C, Quando, CX + CW - 16.f * K, YY + (Lin - Tam) * 0.5f, Tam, B.bEsperando || bAtraso ? FlorUI::Vermelho : FlorUI::VerdeEscuro, EFlorAlinha::Direita, false);
			YY += Lin;
		}
		if (D.BuquesFila + D.BuquesProntos == 0)
			FlorUI::Texto(C, TEXT("Sem pedidos"), CX + 20.f * K, YY, Tam, Suave, EFlorAlinha::Esquerda, false);
	}

	// ---- 6) Hoje: faturamento, gastos, resultado e alertas (faixa de baixo, giz sobre a lousa) ----
	{
		const float YH = Y0 + 2.f * RowH + Gap + 20.f * K;
		const float HH = Y + H - 20.f * K - YH;
		const float WT = (W - 2.f * M0 - 3.f * Gap) / 4.f;
		struct FMurTile { EFlorIcone Icone; FString Rotulo; FString Valor; FLinearColor Cor; };
		const float Lucro = D.Entradas - D.Saidas;
		const FMurTile Tiles[4] = {
			{ EFlorIcone::Faturamento, TEXT("Faturamento hoje"), FlorUI::Reais(D.Entradas, true), FlorUI::VerdeClaro },
			{ EFlorIcone::Gasto, TEXT("Gastos hoje"), D.bGestao ? TEXT("-") + FlorUI::Reais(D.Saidas) : FString(TEXT("--")), FlorUI::Coral },
			{ EFlorIcone::Moeda, TEXT("Resultado"), D.bGestao ? FlorUI::Reais(Lucro, true) : FString(TEXT("--")), Lucro >= 0.f ? FlorUI::Amarelo : FlorUI::Coral },
			{ D.Alertas > 0 ? EFlorIcone::Alerta : EFlorIcone::Check, TEXT("Alertas"), FString::Printf(TEXT("%d"), D.Alertas), D.Alertas > 0 ? FlorUI::Coral : FlorUI::VerdeClaro },
		};
		for (int32 i = 0; i < 4; i++)
		{
			const float XT = X + M0 + i * (WT + Gap);
			FlorUI::RetanguloRedondo(C, XT, YH, WT, HH, 12.f * K, FLinearColor(1.f, 1.f, 1.f, 0.07f));
			FlorUI::Icone(C, Tiles[i].Icone, XT + 40.f * K, YH + HH * 0.5f, 50.f * K);
			FlorUI::Texto(C, Tiles[i].Rotulo, XT + 76.f * K, YH + HH * 0.5f - 30.f * K, 17.f * K, FlorUI::Hex(TEXT("#b9c9bf")));
			FlorUI::Texto(C, FlorUI::Caber(C, Tiles[i].Valor, 30.f * K, WT - 86.f * K), XT + 76.f * K, YH + HH * 0.5f - 6.f * K, 30.f * K, Tiles[i].Cor);
		}
	}
}
