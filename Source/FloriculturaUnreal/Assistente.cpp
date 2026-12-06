// Assistente do jogador (agente FACILITACAO): "o que eu faco agora?" respondido sozinho. Um cartao discreto no HUD
// com UMA acao por vez (prioridade: cliente esperando > pedido atrasado > estoque zerado > prontos parados > sede...),
// seta 3D e contorno no lugar certo, seta na borda da tela quando o lugar esta fora da vista, tutorial do primeiro dia,
// metas do dia (estrela + moeda), atalhos de um clique (tecla G) e o modo facil. Desenho 100% FlorUI (API_UI.md).
// Avalia o jogo 1 vez por segundo (0,5 s no tutorial); por quadro so anima a seta e le as teclas.
// Contrato: /home/claude/ue/API_ASSISTENTE.md. Previews do cartao: /tmp/assistente/preview.py.
#include "Assistente.h"
#include "MundoFlor.h"
#include "FlorUI.h"
#include "FlorEspecies.h"
#include "BuqueCatalogo.h"
#include "Buques.h"
#include "Cliente.h"
#include "Clientela.h"
#include "Loja.h"
#include "Deposito.h"
#include "Gestao.h"
#include "MuralLoja.h"
#include "PainelEstufas.h"
#include "Lixeira.h"
#include "Apresentacao.h"
#include "Precos.h"
#include "Estufas.h"
#include "IrrigacaoManual.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// ---------- ritmo ----------
	constexpr float ASS_PERIODO = 1.f;               // s entre avaliacoes (nada por quadro)
	constexpr float ASS_PERIODO_TUT = 0.5f;          // s no tutorial (resposta mais rapida)
	constexpr float ASS_JANELA_CONFIRMA = 10.f;      // s para repetir um gasto avisado e confirmar
	const TCHAR* ASS_SLOT = TEXT("floricultura_assistente");

	// ---------- contas (mesmas regras do MundoJogo.cpp) ----------
	constexpr float ASS_DIARIA_AJUDANTE = 1936.f * 1.7f / 26.f;   // = DIARIA_ATENDENTE
	constexpr float ASS_ALUGUEL = 600.f + 900.f;                  // terreno + loja, no 1o dia de cada estacao
	constexpr int32 ASS_DIAS_ESTACAO = 28;
	constexpr float ASS_LUZ_AGUA_MIN = 18.f;                      // estimativa minima da conta do dia
	constexpr float ASS_RESERVA_MIN = 100.f;
	constexpr float ASS_FRETE_NORMAL = 15.f;                      // = DEP_FRETE (Deposito.cpp)

	// ---------- entrega para as vitrines ----------
	constexpr float ASS_ENTREGA_TAXA = 5.f, ASS_ENTREGA_POR_VASO = 1.f;   // entregador: R$ 5 + R$ 1 por vaso
	constexpr int32 ASS_ENTREGA_MIN = 15, ASS_ENTREGA_MIN_VASO = 1;       // 15 min + 1 min por vaso
	constexpr int32 ASS_AJUDANTE_MIN = 5, ASS_AJUDANTE_MIN_VASO = 3;      // ajudante: sem custo, mais devagar

	// ---------- limites dos passos ----------
	constexpr int32 ASS_PRAZO_URGENTE = 90;          // min de jogo: buque "para as 16h" vira passo
	constexpr int32 ASS_SEDE_MIN = 3;                // vasos com sede nas estufas para virar passo
	constexpr int32 ASS_SEDE_QUADRO = 6;             // com tantos numa estufa, aponta o registro/quadro REGAR TUDO (IrrigacaoManual)
	constexpr int32 ASS_VAZIOS_MIN = 6;              // furos vazios nas estufas para sugerir plantar
	constexpr int32 ASS_MAX_PACOTES = 5;             // por item no pedido recomendado
	constexpr float ASS_DIAS_COBERTURA = 1.5f;       // estoque para 1,5 dia de consumo (a encomenda chega amanha 7h)
	constexpr int32 ASS_HORA_ABRE = 8, ASS_HORA_FECHA = 18;

	// ---------- tutorial (passo a passo, TUTORIAL_DESIGN.md) ----------
	// Passos na ordem do caminho: loja -> deposito -> patio e estufas -> de volta a loja.
	constexpr int32 ASS_TUT_BALCAO = 1, ASS_TUT_REGAR = 2, ASS_TUT_MORTA = 3, ASS_TUT_MURAL = 4, ASS_TUT_PRECO = 5,
		ASS_TUT_CLIENTE = 6, ASS_TUT_BUQUE = 7, ASS_TUT_ENCOMENDA = 8, ASS_TUT_ENTREGA = 9, ASS_TUT_ESTUFAS = 10,
		ASS_TUT_VITRINE = 11;
	constexpr int32 ASS_TUT_PASSOS = 11;
	constexpr int32 ASS_TUT_FIM = ASS_TUT_PASSOS + 1;     // tela "Pronto! Agora a loja e sua"
	// Estado no save do jogo (M->TutorialEstado, FlorSave).
	constexpr int32 ASS_TUT_NUNCA = 0, ASS_TUT_ANDANDO = 1, ASS_TUT_PAUSADO = 2, ASS_TUT_FEITO = 3;
	constexpr float ASS_TUT_FINAL = 6.f;                  // s da tela final
	constexpr float ASS_TUT_RELOGIO = 0.5f;               // relogio do jogo a meia velocidade no passo a passo
	constexpr float ASS_TUT_NADA_A_FAZER = 3.f;           // s: passo sem nada para fazer (sem planta morta) passa sozinho
	constexpr float ASS_TUT_PERTO_BALCAO = 250.f;         // cm
	constexpr float ASS_TUT_PERTO_RECEBE = 600.f;         // cm da area dos caixotes
	constexpr float ASS_TUT_PERTO_LOTE = 900.f;           // cm da placa do lote
	constexpr float ASS_TUT_ENTREGA_ESPERA = 25.f;        // s: a 1a entrega chega mesmo sem o jogador perto
	constexpr float ASS_TUT_ENTREGA_VER = 2.5f;           // s olhando os caixotes antes do proximo passo
	constexpr float ASS_TUT_ENTREGA_DESISTE = 120.f;      // s: entregue e o jogador nao foi ver: segue assim mesmo
	// Primeiro dia arrumado para o tutorial (so no jogo novo).
	constexpr float ASS_TUT_AGUA_SEDE = 0.5f;             // fracao da agua minima da especie (vaso com sede)
	constexpr int32 ASS_TUT_SEMENTE_BUQUE = 3141;
	constexpr float ASS_TUT_ORCAMENTO_BUQUE = 110.f;
	constexpr int32 ASS_TUT_RETIRADA_MIN = 10 * 60;       // retirada amanha as 10h
	constexpr float ASS_PREMIO_TUTORIAL = 50.f;
	constexpr float ASS_PREMIO_META = 15.f, ASS_PREMIO_DIA = 30.f;

	// ---------- lugares fixos (metros Unity: x, y, z) ----------
	constexpr float ASS_MURAL_X = 5.55f, ASS_MURAL_Y = 1.55f, ASS_MURAL_Z = 1.75f;   // mural digital do deposito (API_DEPOSITO)
	constexpr float ASS_PAINEL_X = 9.6f, ASS_PAINEL_Z = -17.2f;                      // na frente do totem das estufas
	constexpr float ASS_MURAL_LOJA_X = 5.85f, ASS_MURAL_LOJA_Y = 1.75f, ASS_MURAL_LOJA_Z = 8.62f;   // mural da loja (API_UI)
	// Lotes para estufas novas: mesmas medidas do Estufas.cpp (EST_LOTE_*), placa VENDE-SE na frente de cada lote.
	constexpr int32 ASS_LOTE_COLUNAS = 3, ASS_LOTE_FILAS = 2, ASS_LOTES = ASS_LOTE_COLUNAS * ASS_LOTE_FILAS;
	constexpr float ASS_LOTE_X0 = -40.f, ASS_LOTE_LARG = 28.f, ASS_LOTE_PLACA_DZ = 2.4f;
	constexpr float ASS_LOTE_FRENTE_Z[ASS_LOTE_FILAS] = { -125.f, -170.5f };

	// ---------- marca 3D ----------
	constexpr float ASS_SETA_LARG = 0.32f, ASS_SETA_ALT = 0.42f;   // escala do cone (malha de 100 cm)
	constexpr float ASS_BALANCO = 8.f;                             // cm de sobe e desce

	// ---------- HUD (px a 1080p, x Escala) ----------
	constexpr float ASS_MARGEM = 20.f;
	constexpr float ASS_TOPO = 18.f + 52.f + 8.f + 34.f + 16.f;   // mesmo lugar do cartao de passo do FlorHUD (abaixo dos selos)
	constexpr float ASS_CARTAO_W = 420.f;
	constexpr float ASS_AJUDA_W = 470.f;
	constexpr float ASS_FIM_W = 600.f, ASS_FIM_H = 300.f;       // cartao "Pronto!" do fim do tutorial
	constexpr float ASS_PAD = 14.f;

	const TCHAR* ASS_HexNivel(EAssNivel N)
	{
		return N == EAssNivel::Agir ? TEXT("#ff6f61") : (N == EAssNivel::Atencao ? TEXT("#ffc93c") : TEXT("#8fd19e"));
	}

	const FEspecieFlor& ASS_Esp(int32 I)
	{
		const TArray<FEspecieFlor>& Lista = CatalogoEspecies();
		return Lista[FMath::Clamp(I, 0, Lista.Num() - 1)];
	}

	/** "Rosa vermelha" -> o nome do item do catalogo de buques. */
	FString ASS_NomeItem(const FString& ItemId)
	{
		const int32 I = IndiceItemBuque(ItemId);
		return CatalogoBuque().IsValidIndex(I) ? FString(CatalogoBuque()[I].Nome) : ItemId;
	}

	/** Passo com alvo num ponto fixo (cm). */
	void ASS_Mirar(FAssPasso& P, const FVector& Alvo, float Altura, float DiscoCm = 0.f)
	{
		P.bAlvo = true;
		P.Alvo = Alvo;
		P.Altura = Altura;
		P.Disco = FVector2D(DiscoCm, DiscoCm);
	}
}

// ======================= montagem =======================

AAssistente::AAssistente()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // le as teclas depois do PlayerController processar a entrada
	Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	RootComponent = Raiz;
}

void AAssistente::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	Carregar();
	// Seta 3D (cone de ponta para baixo) e contorno no lugar: sem colisao (nao atrapalha a mira) e sem sombra.
	Seta = NewObject<UStaticMeshComponent>(this);
	Seta->SetMobility(EComponentMobility::Movable);
	Seta->SetupAttachment(Raiz);
	Seta->SetStaticMesh(M->MalhaBasica(3));
	Seta->SetRelativeScale3D(FVector(ASS_SETA_LARG, ASS_SETA_LARG, ASS_SETA_ALT));
	Seta->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Seta->SetGenerateOverlapEvents(false);
	Seta->SetCastShadow(false);
	Seta->SetVisibility(false);
	Seta->RegisterComponent();
	Disco = NewObject<UStaticMeshComponent>(this);
	Disco->SetMobility(EComponentMobility::Movable);
	Disco->SetupAttachment(Raiz);
	Disco->SetStaticMesh(M->MalhaBasica(1));
	Disco->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Disco->SetGenerateOverlapEvents(false);
	Disco->SetCastShadow(false);
	Disco->SetVisibility(false);
	Disco->RegisterComponent();
	for (int32 n = 0; n < 3; n++)
	{
		const EAssNivel Nv = static_cast<EAssNivel>(n);
		MatSeta.Add(M->Emissivo(ASS_HexNivel(Nv), 6.f));
		MatDisco.Add(M->Filme(ASS_HexNivel(Nv), 0.4f));
	}
	NivelMarca = EAssNivel::Ok;
	Seta->SetMaterial(0, MatSeta[2]);
	Disco->SetMaterial(0, MatDisco[2]);
	// Buques prontos contam na meta do dia.
	if (M->Buques) M->Buques->AoPronto.AddUObject(this, &AAssistente::AoBuquePronto);
	// Passo a passo: o estado vem do save do jogo (M->TutorialEstado; save antigo = feito). Andando: continua no passo
	// salvo. Jogo novo: espera a apresentacao perguntar (ComecarPassoAPasso).
	bTutorialFeito = M->TutorialEstado == ASS_TUT_FEITO;
	if (M->TutorialEstado == ASS_TUT_ANDANDO) IniciarTutorial(M->TutorialPasso);
	Avaliar();
}

// ======================= quadro a quadro: teclas e seta =======================

void AAssistente::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M) return;
	Relogio += Dt;
	// Apresentacao na tela (agente ONBOARDING): nada de teclas, avaliacao nem seta 3D aparecendo nas cenas.
	if (M->Apresentacao && M->Apresentacao->Ativa())
	{
		if (Seta && Seta->IsVisible()) Seta->SetVisibility(false);
		if (Disco && Disco->IsVisible()) Disco->SetVisibility(false);
		return;
	}
	// Passo a passo: relogio do jogo a meia velocidade (o dia e a loja aberta duram o tutorial inteiro). A montagem
	// de buques e a apresentacao mexem no mesmo CustomTimeDilation: so mexe quando esta no normal (1) ou no nosso.
	const bool bLento = PassoTut >= ASS_TUT_BALCAO && PassoTut <= ASS_TUT_PASSOS;
	if (bLento && FMath::IsNearlyEqual(M->CustomTimeDilation, 1.f)) M->CustomTimeDilation = ASS_TUT_RELOGIO;
	else if (!bLento && bRelogioLento && FMath::IsNearlyEqual(M->CustomTimeDilation, ASS_TUT_RELOGIO)) M->CustomTimeDilation = 1.f;
	bRelogioLento = bLento;
	LerTeclas();
	ProximaAvaliacao -= Dt;
	if (ProximaAvaliacao <= 0.f)
	{
		ProximaAvaliacao = PassoTut >= 0 ? ASS_PERIODO_TUT : ASS_PERIODO;
		Avaliar();
	}
	// Seta 3D: sobe e desce devagar em cima do alvo (segue a pessoa, se o alvo for uma).
	const bool bVer = Atual.bAlvo && !bOculto;
	if (Seta && Seta->IsVisible() != bVer) Seta->SetVisibility(bVer);
	const bool bVerDisco = bVer && Atual.Disco.X > 0.f && !Atual.Ator.IsValid();
	if (Disco && Disco->IsVisible() != bVerDisco) Disco->SetVisibility(bVerDisco);
	if (bVer && Seta)
	{
		const float Balanco = FMath::Sin(Relogio * 3.f) * ASS_BALANCO;
		Seta->SetWorldLocationAndRotation(PosMarca() + FVector(0.f, 0.f, Balanco), FRotator(0.f, 0.f, 180.f));
	}
}

bool AAssistente::TelaCheia() const
{
	return (M->Buques && M->Buques->EmMontagem()) || (M->Loja && M->Loja->QuadroAberto())
		|| (M->PainelEstufas && M->PainelEstufas->TelaAberta()) || (M->Mural && M->Mural->TelaAberta());
}

void AAssistente::LerTeclas()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || TelaCheia()) return;
	if (PC->WasInputKeyJustPressed(EKeys::I))
	{
		bAjuda = !bAjuda;
		if (bAjuda) bOculto = false;
	}
	if (PC->WasInputKeyJustPressed(EKeys::P))
	{
		// P: no tutorial para (fica pausado no passo); com a Ajuda aberta continua de onde parou.
		if (PassoTut >= ASS_TUT_FIM) TerminarTutorial();
		else if (PassoTut >= ASS_TUT_BALCAO) PausarTutorial();
		else if (bAjuda) ContinuarTutorial();
	}
	// N: pula so o passo atual (sem estrela).
	if (!bAjuda && PassoTut >= ASS_TUT_BALCAO && PassoTut <= ASS_TUT_PASSOS && PC->WasInputKeyJustPressed(EKeys::N)) AvancarTutorial(false);
	// U (com a Ajuda aberta): ver a apresentacao de novo.
	if (bAjuda && M->Apresentacao && PC->WasInputKeyJustPressed(EKeys::U))
	{
		bAjuda = false;
		M->Apresentacao->Tocar(false);
		return;
	}
	if (bAjuda && PC->WasInputKeyJustPressed(EKeys::M))
	{
		bModoFacil = !bModoFacil;
		M->Avisar(FlorUI::Aviso(EFlorIcone::Info, bModoFacil ? TEXT("Modo facil LIGADO: aviso antes de gastos e lembretes")
			: TEXT("Modo facil DESLIGADO")));
		Salvar();
	}
	if (bAjuda && PC->WasInputKeyJustPressed(EKeys::O))
	{
		bOculto = !bOculto;
		bAjuda = false;
		Salvar();
	}
	if (PC->WasInputKeyJustPressed(EKeys::G)) FazerAtalho();
}

FVector AAssistente::PosJogador() const
{
	const APawn* J = UGameplayStatics::GetPlayerPawn(this, 0);
	return J ? J->GetActorLocation() : FVector::ZeroVector;
}

FVector AAssistente::PosMarca() const
{
	const FVector Base = Atual.Ator.IsValid() ? Atual.Ator->GetActorLocation() : Atual.Alvo;
	return Base + FVector(0.f, 0.f, Atual.Altura);
}

void AAssistente::AtualizarMarca()
{
	if (!Seta || !Disco || MatSeta.Num() < 3 || MatDisco.Num() < 3) return;
	if (Atual.Nivel != NivelMarca)
	{
		NivelMarca = Atual.Nivel;
		const int32 K = static_cast<int32>(NivelMarca);
		Seta->SetMaterial(0, MatSeta[K]);
		Disco->SetMaterial(0, MatDisco[K]);
	}
	if (Atual.bAlvo && Atual.Disco.X > 0.f)
	{
		// Cilindro de 100 cm achatado: contorno do tamanho do vaso, da bancada ou da vitrine (1 cm acima do tampo).
		Disco->SetWorldLocationAndRotation(Atual.Alvo + FVector(0.f, 0.f, 1.f), FRotator::ZeroRotator);
		Disco->SetWorldScale3D(FVector(static_cast<float>(Atual.Disco.X) / 100.f, static_cast<float>(Atual.Disco.Y) / 100.f, 0.012f));
	}
}

// ======================= avaliacao (1 vez por segundo) =======================

void AAssistente::Avaliar()
{
	if (!M) return;
	AtualizarConsumo();
	AtualizarMetas();
	AtualizarEntrega();
	int32 SedeTotal = 0;
	TArray<FAssPasso> Cands;
	Candidatos(Cands, SedeTotal);
	LembretesModoFacil(SedeTotal);
	FAssPasso Novo;
	if (PassoTut >= 0) AvaliarTutorial();
	if (PassoTut >= 0) PassoDoTutorial(Novo);
	else if (Cands.Num() > 0) Novo = Cands[0];
	// "Feito!": o passo anterior sumiu da lista (foi resolvido, nao so passado para tras por um mais urgente).
	if (PassoTut < 0 && !ChaveAnterior.IsEmpty() && Novo.Chave != ChaveAnterior && !ChaveAnterior.StartsWith(TEXT("tut"))
		&& ChaveAnterior != TEXT("ok") && ChaveAnterior != TEXT("fechada"))
	{
		const FString Antes = ChaveAnterior;
		if (!Cands.ContainsByPredicate([&Antes](const FAssPasso& C) { return C.Chave == Antes; })) FeitoAte = Relogio + 1.6f;
	}
	if (Novo.Chave != Atual.Chave) TrocouEm = Relogio;
	ChaveAnterior = Novo.Chave;
	Atual = Novo;
	AtualizarMarca();
}

int32 AAssistente::VitrinesLivres() const
{
	int32 N = 0;
	for (const FModulo& Mo : M->Modulos)
		if (Mo.bVitrine)
			for (int32 s : Mo.Slots)
				if (M->Slots.IsValidIndex(s) && M->Slots[s].Vaso == INDEX_NONE) N++;
	return N;
}

int32 AAssistente::ProntosParados() const
{
	int32 N = 0;
	for (const FVaso& V : M->Vasos)
		if (V.Onde == EOndeVaso::Bancada && !V.bMorta && !V.bReservado && M->Vendavel(V)) N++;
	return N;
}

void AAssistente::CustoEntrega(int32 Qtd, float& Custo, int32& Minutos) const
{
	const bool bAjud = M->Clientela ? M->Clientela->AjudanteAtivo() : M->bAtendente;
	if (bAjud)
	{
		Custo = 0.f;
		Minutos = ASS_AJUDANTE_MIN + ASS_AJUDANTE_MIN_VASO * Qtd;
	}
	else
	{
		Custo = ASS_ENTREGA_TAXA + ASS_ENTREGA_POR_VASO * Qtd;
		Minutos = ASS_ENTREGA_MIN + ASS_ENTREGA_MIN_VASO * Qtd;
	}
}

void AAssistente::Candidatos(TArray<FAssPasso>& Saida, int32& SedeTotal) const
{
	// Uma passada nos lugares: prontos, sede, mortos e furos vazios por modulo; lugares livres nas vitrines.
	const int32 NM = M->Modulos.Num();
	TArray<int32> ProntosMod, SedeMod, MortosMod, VaziosMod;
	ProntosMod.Init(0, NM);
	SedeMod.Init(0, NM);
	MortosMod.Init(0, NM);
	VaziosMod.Init(0, NM);
	int32 Livres = 0, Prontos = 0, Mortos = 0, Vazios = 0, SedeVitrine = 0;
	float CustoMudas = 0.f;
	SedeTotal = 0;
	for (int32 m = 0; m < NM; m++)
	{
		const FModulo& Mo = M->Modulos[m];
		for (int32 s : Mo.Slots)
		{
			if (!M->Slots.IsValidIndex(s)) continue;
			const int32 Id = M->Slots[s].Vaso;
			if (!M->Vasos.IsValidIndex(Id))
			{
				if (Mo.bVitrine) Livres++;
				else
				{
					VaziosMod[m]++;
					Vazios++;
					CustoMudas += ASS_Esp(M->Slots[s].EspPadrao).PrecoMuda;
				}
				continue;
			}
			const FVaso& V = M->Vasos[Id];
			if (V.Onde == EOndeVaso::Cliente) continue;
			if (V.bMorta)
			{
				MortosMod[m]++;
				Mortos++;
				continue;
			}
			if (V.Agua < ASS_Esp(V.Esp).AguaMin)
			{
				SedeMod[m]++;
				SedeTotal++;
				if (Mo.bVitrine) SedeVitrine++;
			}
			if (!Mo.bVitrine && !V.bReservado && M->Vendavel(V))
			{
				ProntosMod[m]++;
				Prontos++;
			}
		}
	}
	auto MaiorDe = [NM](const TArray<int32>& Contagem) -> int32
	{
		int32 Melhor = INDEX_NONE;
		for (int32 k = 0; k < NM; k++)
			if (Contagem[k] > 0 && (Melhor == INDEX_NONE || Contagem[k] > Contagem[Melhor])) Melhor = k;
		return Melhor;
	};
	auto NomeLugar = [this](int32 Mod) -> FString
	{
		const int32 Est = M->EstufaDeModulo(Mod);
		if (M->EstufasInfo.IsValidIndex(Est)) return M->EstufasInfo[Est].Nome;
		return M->Modulos.IsValidIndex(Mod) ? M->Modulos[Mod].Nome : FString(TEXT("estufa"));
	};
	auto NoModulo = [this](FAssPasso& P, int32 Mod)
	{
		const FModulo& Mo = M->Modulos[Mod];
		P.bAlvo = true;
		P.Alvo = Mo.Centro;
		P.Altura = 120.f;
		P.Disco = FVector2D(Mo.Meia.X * 2.0 + 20.0, Mo.Meia.Y * 2.0 + 20.0);
	};
	const FVector Jog = PosJogador();
	const int32 Agora = M->MinutoAbsoluto();
	const int32 MinDia = Agora % 1440;
	ADeposito* Dep = M->Loja ? M->Loja->Deposito() : nullptr;
	const FVector PosMural = AMundoFlor::U(ASS_MURAL_X, ASS_MURAL_Y, ASS_MURAL_Z);
	const FVector PosPostits = M->Loja ? M->Loja->LugarQuadroPostits().GetLocation() : (M->Buques ? M->Buques->PontoQuadro() : FVector::ZeroVector);

	// 1) Vaso na mao: termine o que comecou (vitrine se ja vende, senao de volta na bancada).
	if (M->Vasos.IsValidIndex(M->VasoNaMao))
	{
		const bool bVende = M->Vendavel(M->Vasos[M->VasoNaMao]);
		int32 Melhor = INDEX_NONE;
		float MelhorD = 1e12f;
		for (int32 m = 0; m < NM; m++)
		{
			if (M->Modulos[m].bVitrine != bVende) continue;
			for (int32 s : M->Modulos[m].Slots)
			{
				if (!M->Slots.IsValidIndex(s) || M->Slots[s].Vaso != INDEX_NONE) continue;
				const float D = static_cast<float>(FVector::DistSquared(M->Slots[s].Pos, Jog));
				if (D < MelhorD)
				{
					MelhorD = D;
					Melhor = s;
				}
			}
		}
		FAssPasso P;
		P.Chave = TEXT("mao");
		P.Icone = bVende ? EFlorIcone::Vaso : EFlorIcone::Muda;
		P.Nivel = EAssNivel::Atencao;
		if (bVende && Melhor != INDEX_NONE) P.Texto = TEXT("Ponha o vaso na vitrine: mire num lugar livre e aperte E");
		else if (bVende) P.Texto = TEXT("Vitrines cheias: espere uma venda ou ponha o vaso de volta (E)");
		else P.Texto = TEXT("Este vaso ainda nao vende: ponha de volta na bancada (E)");
		if (Melhor != INDEX_NONE) ASS_Mirar(P, M->Slots[Melhor].Pos, 70.f, 45.f);
		// Morreu na mao: a lixeira mais perto (agente DESCARTE).
		if (M->Vasos[M->VasoNaMao].bMorta && M->Lixeira)
		{
			P.Icone = EFlorIcone::Lixeira;
			P.Texto = TEXT("Planta morta na mao: jogue na lixeira (X)");
			ASS_Mirar(P, M->Lixeira->MaisProxima(Jog), 60.f, 70.f);
		}
		Saida.Add(P);
	}

	// 2) Cliente esperando no caixa e ninguem para atender.
	const bool bAjudante = M->Clientela ? M->Clientela->AjudanteAtivo() : M->bAtendente;
	ACliente* Cabeca = M->Clientela ? M->Clientela->CabecaDaFila() : M->CabecaDaFila();
	if (Cabeca && !bAjudante)
	{
		FAssPasso P;
		P.Chave = TEXT("caixa");
		P.Texto = TEXT("Cliente esperando no caixa: mire no balcao e aperte E");
		P.Icone = EFlorIcone::Carrinho;
		P.Nivel = EAssNivel::Agir;
		ASS_Mirar(P, Cabeca->GetActorLocation(), 215.f);
		P.Ator = Cabeca;
		Saida.Add(P);
	}

	// Estoque de buques: o que a fila pede e o que ja esta a caminho.
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	TArray<int32> Caminho;
	Caminho.Init(0, Cat.Num());
	if (Dep)
		for (const FEncomendaSalva& Enc : Dep->Encomendas())
			for (int32 k = 0; k < Enc.Itens.Num() && k < Enc.Pacotes.Num(); k++)
			{
				const int32 Item = IndiceItemBuque(Enc.Itens[k]);
				if (Cat.IsValidIndex(Item)) Caminho[Item] += Enc.Pacotes[k] * Cat[Item].Pacote;
			}
	auto FaltaNoPedido = [this, &Caminho](const FPedidoBuque& Ped) -> FString
	{
		for (const FString& F : Ped.Flores)
		{
			const int32 Item = IndiceItemBuque(F);
			if (Item != INDEX_NONE && M->Estoque(F) <= 0 && Caminho[Item] <= 0) return F;
		}
		return FString();
	};

	// 3) e 4) Buques: dono esperando na loja, depois atrasados (sem flor: primeiro pedir).
	const FPedidoBuque* Esperando = nullptr;
	const FPedidoBuque* Atrasado = nullptr;
	const FPedidoBuque* Proximo = nullptr;
	int32 NaFila = 0;
	if (M->Buques)
		for (const FPedidoBuque& Ped : M->Buques->Pedidos())
		{
			if (Ped.Estado != EEstadoPedido::NaFila) continue;
			NaFila++;
			if (Ped.Quem.IsValid() && !Esperando) Esperando = &Ped;
			if (Agora > Ped.Prazo && (!Atrasado || Ped.Prazo < Atrasado->Prazo)) Atrasado = &Ped;
			if (!Proximo || Ped.Prazo < Proximo->Prazo) Proximo = &Ped;
		}
	auto PassoBuque = [&](const FPedidoBuque& Ped, const FString& Chave, const FString& Texto, EAssNivel Nv)
	{
		const FString Falta = FaltaNoPedido(Ped);
		FAssPasso P;
		P.Nivel = Nv;
		if (!Falta.IsEmpty())
		{
			P.Chave = TEXT("falta:") + Falta;
			P.Texto = FString::Printf(TEXT("Falta %s para o buque de %s: peca no mural"), *ASS_NomeItem(Falta), *Ped.Cliente);
			P.Icone = EFlorIcone::Caminhao;
			P.Atalho = EAssAtalho::PedirRecomendado;
			P.Verbo = TEXT("Pedir o recomendado");
			ASS_Mirar(P, PosMural, 95.f);
		}
		else
		{
			P.Chave = Chave;
			P.Texto = Texto;
			P.Icone = EFlorIcone::Buque;
			ASS_Mirar(P, PosPostits, 65.f);
		}
		Saida.Add(P);
	};
	if (Esperando)
		PassoBuque(*Esperando, FString::Printf(TEXT("espera:%d"), Esperando->Id),
			FString::Printf(TEXT("%s espera o buque na loja: monte agora (E nos post-its)"), *Esperando->Cliente), EAssNivel::Agir);
	if (Atrasado && Atrasado != Esperando)
		PassoBuque(*Atrasado, FString::Printf(TEXT("atraso:%d"), Atrasado->Id),
			FString::Printf(TEXT("Buque de %s atrasado: monte agora (E nos post-its)"), *Atrasado->Cliente), EAssNivel::Agir);

	// 5) Estoque zerado: flor que a fila pede e nao tem, ou camara fria vazia.
	TArray<int32> Recomendado;
	const int32 NRec = PacotesRecomendados(Recomendado);
	{
		FString Falta;
		if (M->Buques)
			for (const FPedidoBuque& Ped : M->Buques->Pedidos())
				if (Ped.Estado == EEstadoPedido::NaFila && Falta.IsEmpty()) Falta = FaltaNoPedido(Ped);
		int32 Fria = 0, FriaCaminho = 0;
		for (int32 i = 0; i < Cat.Num(); i++)
			if (Cat[i].bRefrigerado)
			{
				Fria += M->Estoque(Cat[i].Id);
				FriaCaminho += Caminho[i];
			}
		if (!Falta.IsEmpty() || (Fria == 0 && FriaCaminho == 0))
		{
			FAssPasso P;
			P.Chave = Falta.IsEmpty() ? FString(TEXT("camara")) : TEXT("falta:") + Falta;
			P.Texto = Falta.IsEmpty() ? FString(TEXT("Camara fria vazia: peca flores no mural do deposito"))
				: FString::Printf(TEXT("%s acabou: peca no mural do deposito"), *ASS_NomeItem(Falta));
			P.Icone = Falta.IsEmpty() ? EFlorIcone::Neve : EFlorIcone::Caminhao;
			P.Nivel = EAssNivel::Agir;
			if (NRec > 0)
			{
				P.Atalho = EAssAtalho::PedirRecomendado;
				P.Verbo = TEXT("Pedir o recomendado");
			}
			ASS_Mirar(P, PosMural, 95.f);
			Saida.Add(P);
		}
	}

	// 6) Buque com prazo perto ("Buque para as 16h").
	if (Proximo && Proximo != Esperando && Proximo != Atrasado && Proximo->Prazo - Agora <= ASS_PRAZO_URGENTE)
		PassoBuque(*Proximo, FString::Printf(TEXT("prazo:%d"), Proximo->Id),
			FString::Printf(TEXT("Buque de %s para as %s: monte agora"), *Proximo->Cliente, *FlorUI::Hora(Proximo->Prazo)), EAssNivel::Atencao);

	// 7) Saldo negativo.
	if (M->Saldo < 0.f)
	{
		FAssPasso P;
		P.Chave = TEXT("saldo");
		P.Texto = TEXT("Saldo negativo: venda vasos e segure as compras");
		P.Icone = EFlorIcone::Moeda;
		P.Nivel = EAssNivel::Agir;
		Saida.Add(P);
	}

	// 8) Prontos parados na estufa com lugar na vitrine.
	if (Prontos > 0 && Livres > 0 && EntregaFim == INDEX_NONE)
	{
		const int32 Mod = MaiorDe(ProntosMod);
		const int32 N = FMath::Min(Livres, Prontos);
		float Custo = 0.f;
		int32 Minutos = 0;
		CustoEntrega(N, Custo, Minutos);
		FAssPasso P;
		P.Chave = TEXT("prontos");
		P.Texto = FString::Printf(TEXT("Tem %d %s na %s: leve para a vitrine"), ProntosMod.IsValidIndex(Mod) ? ProntosMod[Mod] : Prontos,
			(ProntosMod.IsValidIndex(Mod) ? ProntosMod[Mod] : Prontos) == 1 ? TEXT("vaso pronto") : TEXT("vasos prontos"), *NomeLugar(Mod));
		P.Icone = EFlorIcone::Vaso;
		P.Nivel = EAssNivel::Atencao;
		P.Atalho = EAssAtalho::ReporVitrines;
		P.Verbo = Custo > 0.f ? FString::Printf(TEXT("Repor %d (%s, %d min)"), N, *FlorUI::Reais(Custo), Minutos)
			: FString::Printf(TEXT("Ajudante repoe %d (%d min)"), N, Minutos);
		if (Mod != INDEX_NONE) NoModulo(P, Mod);
		Saida.Add(P);
	}

	// 9) Sede (nas estufas a partir de alguns vasos; na vitrine, qualquer um).
	if (SedeTotal >= ASS_SEDE_MIN || SedeVitrine > 0)
	{
		const int32 Mod = MaiorDe(SedeMod);
		FAssPasso P;
		P.Chave = TEXT("sede");
		P.Texto = FString::Printf(TEXT("%d %s com sede na %s: mire e aperte R"), SedeTotal, SedeTotal == 1 ? TEXT("vaso") : TEXT("vasos"), *NomeLugar(Mod));
		P.Icone = EFlorIcone::Gota;
		P.Nivel = EAssNivel::Atencao;
		P.Atalho = EAssAtalho::RegarTudo;
		P.Verbo = TEXT("Regar tudo");
		if (Mod != INDEX_NONE) NoModulo(P, Mod);
		// Muitos com sede numa estufa: o caminho facil e o registro da fileira (dentro) ou o quadro da porta (fora).
		FVector AlvoRega = FVector::ZeroVector;
		FString TextoRega;
		if (M->IrrigacaoManual && M->IrrigacaoManual->SugestaoSede(Jog, ASS_SEDE_QUADRO, AlvoRega, TextoRega))
		{
			P.Texto = TextoRega;
			ASS_Mirar(P, AlvoRega, 60.f, 60.f);
		}
		Saida.Add(P);
	}

	// 10) Plantas mortas ocupando lugar.
	if (Mortos > 0)
	{
		const int32 Mod = MaiorDe(MortosMod);
		FAssPasso P;
		P.Chave = TEXT("mortos");
		P.Texto = FString::Printf(TEXT("%d %s na %s: mire e aperte E para tirar"), Mortos, Mortos == 1 ? TEXT("planta morta") : TEXT("plantas mortas"), *NomeLugar(Mod));
		P.Icone = EFlorIcone::Lixeira;
		P.Nivel = EAssNivel::Atencao;
		P.Atalho = EAssAtalho::JogarMortos;
		P.Verbo = TEXT("Tirar todas");
		if (M->Lixeira)
		{
			// Agente DESCARTE: a seta vai para a lixeira mais perto do jogador; E nela tira todas as mortas.
			FString Onde;
			const FVector Boca = M->Lixeira->MaisProxima(Jog, &Onde);
			P.Texto = FString::Printf(TEXT("%d %s: aperte E na lixeira (%s) para tirar"), Mortos, Mortos == 1 ? TEXT("planta morta") : TEXT("plantas mortas"), *Onde);
			ASS_Mirar(P, Boca, 60.f, 70.f);
		}
		else if (Mod != INDEX_NONE) NoModulo(P, Mod);
		Saida.Add(P);
	}

	// 11) Estoque de buques baixo (consumo dos ultimos dias): pedir o recomendado.
	if (NRec > 0)
	{
		FAssPasso P;
		P.Chave = TEXT("estoque");
		P.Texto = FString::Printf(TEXT("Estoque de buques baixo: pedir %d %s"), NRec, NRec == 1 ? TEXT("pacote") : TEXT("pacotes"));
		P.Icone = EFlorIcone::Caixa;
		P.Nivel = EAssNivel::Atencao;
		P.Atalho = EAssAtalho::PedirRecomendado;
		P.Verbo = TEXT("Pedir o recomendado");
		ASS_Mirar(P, PosMural, 95.f);
		Saida.Add(P);
	}

	// 12) Furos vazios nas estufas (se o dinheiro deixa).
	if (Vazios >= ASS_VAZIOS_MIN && M->Saldo - CustoMudas >= ReservaContas())
	{
		const int32 Mod = MaiorDe(VaziosMod);
		FAssPasso P;
		P.Chave = TEXT("vazios");
		P.Texto = FString::Printf(TEXT("%d lugares vazios na %s: mire e aperte E para plantar"), Vazios, *NomeLugar(Mod));
		P.Icone = EFlorIcone::Muda;
		P.Nivel = EAssNivel::Ok;
		P.Atalho = EAssAtalho::PlantarMudas;
		P.Verbo = FString::Printf(TEXT("Plantar %d (%s)"), Vazios, *FlorUI::Reais(CustoMudas));
		if (Mod != INDEX_NONE) NoModulo(P, Mod);
		Saida.Add(P);
	}

	// 13) Buques na fila sem pressa.
	if (NaFila > 0 && Proximo)
		PassoBuque(*Proximo, TEXT("fila"), FString::Printf(TEXT("%d %s na fila: monte quando puder"), NaFila, NaFila == 1 ? TEXT("buque") : TEXT("buques")), EAssNivel::Ok);

	// 14) Loja fechada e 15) tudo em dia.
	FAssPasso Fim;
	if (MinDia < ASS_HORA_ABRE * 60 || MinDia >= ASS_HORA_FECHA * 60)
	{
		Fim.Chave = TEXT("fechada");
		Fim.Texto = TEXT("Loja fechada: acelere o tempo (V) ate amanha");
		Fim.Icone = EFlorIcone::Lua;
	}
	else
	{
		Fim.Chave = TEXT("ok");
		Fim.Texto = TEXT("Tudo em dia! Monte um buque ou acelere o tempo (V)");
		Fim.Icone = EFlorIcone::Check;
	}
	Fim.Nivel = EAssNivel::Ok;
	Saida.Add(Fim);
}

// ======================= pedido recomendado =======================

int32 AAssistente::PacotesRecomendados(TArray<int32>& Pacotes) const
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	Pacotes.Init(0, Cat.Num());
	if (!M) return 0;
	// O que a fila de buques pede (flores obrigatorias, papel e fita preferidos).
	TArray<int32> Fila;
	Fila.Init(0, Cat.Num());
	if (M->Buques)
		for (const FPedidoBuque& Ped : M->Buques->Pedidos())
		{
			if (Ped.Estado != EEstadoPedido::NaFila) continue;
			const int32 NF = FMath::Max(1, Ped.Flores.Num());
			for (const FString& F : Ped.Flores)
			{
				const int32 Item = IndiceItemBuque(F);
				if (Cat.IsValidIndex(Item)) Fila[Item] += FMath::CeilToInt(static_cast<float>(Ped.Hastes) / NF);
			}
			const int32 Papel = IndiceItemBuque(Ped.Embrulho);
			if (Cat.IsValidIndex(Papel)) Fila[Papel] += 2;
			const int32 Laco = IndiceItemBuque(Ped.Fita);
			if (Cat.IsValidIndex(Laco)) Fila[Laco] += 1;
		}
	// Ja a caminho.
	TArray<int32> Caminho;
	Caminho.Init(0, Cat.Num());
	if (const ADeposito* Dep = M->Loja ? M->Loja->Deposito() : nullptr)
		for (const FEncomendaSalva& Enc : Dep->Encomendas())
			for (int32 k = 0; k < Enc.Itens.Num() && k < Enc.Pacotes.Num(); k++)
			{
				const int32 Item = IndiceItemBuque(Enc.Itens[k]);
				if (Cat.IsValidIndex(Item)) Caminho[Item] += Enc.Pacotes[k] * Cat[Item].Pacote;
			}
	// Ponto de pedido = fila + consumo de 1,5 dia (no minimo meio pacote do que foi usado); pede ate passar meio pacote.
	const float Dias = static_cast<float>(FMath::Clamp(DiasConsumo, 1, 3));
	float Custo = 0.f;
	int32 Total = 0;
	for (int32 i = 0; i < Cat.Num(); i++)
	{
		float Usado = 0.f;
		for (int32 d = 0; d < 3; d++)
			if (Consumo[d].IsValidIndex(i)) Usado += Consumo[d][i];
		const float Taxa = Usado / Dias;
		if (Taxa <= 0.f && Fila[i] <= 0) continue;
		const int32 Meio = FMath::Max(1, Cat[i].Pacote / 2);
		const int32 Ponto = FMath::Max(Meio, Fila[i] + FMath::CeilToInt(Taxa * ASS_DIAS_COBERTURA));
		const int32 Tem = M->Estoque(Cat[i].Id) + Caminho[i];
		if (Tem >= Ponto) continue;
		const int32 Meta = Ponto + (Taxa > 0.f ? Meio : 0);
		Pacotes[i] = FMath::Clamp(FMath::CeilToInt(static_cast<float>(Meta - Tem) / Cat[i].Pacote), 1, ASS_MAX_PACOTES);
		Custo += Pacotes[i] * Cat[i].Pacote * Cat[i].Custo;
		Total += Pacotes[i];
	}
	// Modo facil: nao passa da reserva das contas (corta primeiro o que a fila nao pede, o mais caro antes).
	if (bModoFacil && Total > 0)
	{
		const float Limite = M->Saldo - ReservaContas() - ASS_FRETE_NORMAL;
		while (Total > 0 && Custo > Limite)
		{
			int32 Corta = INDEX_NONE;
			for (int32 Passo = 0; Passo < 2 && Corta == INDEX_NONE; Passo++)
				for (int32 i = 0; i < Cat.Num(); i++)
				{
					if (Pacotes[i] <= 0 || (Passo == 0 && Fila[i] > 0)) continue;
					if (Corta == INDEX_NONE || Cat[i].Custo * Cat[i].Pacote > Cat[Corta].Custo * Cat[Corta].Pacote) Corta = i;
				}
			if (Corta == INDEX_NONE) break;
			Pacotes[Corta]--;
			Custo -= Cat[Corta].Custo * Cat[Corta].Pacote;
			Total--;
		}
	}
	return Total;
}

void AAssistente::AtualizarConsumo()
{
	// Estoque que desce (buques montados, macos vendidos, flores vencidas) conta como consumo do dia.
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	const int32 Dia = M->MinutoAbsoluto() / 1440;
	if (EstoqueVisto.Num() != Cat.Num())
	{
		EstoqueVisto.SetNum(Cat.Num());
		for (int32 i = 0; i < Cat.Num(); i++) EstoqueVisto[i] = M->Estoque(Cat[i].Id);
		for (int32 d = 0; d < 3; d++) Consumo[d].Init(0.f, Cat.Num());
		DiaConsumo = Dia;
		DiasConsumo = 1;
		return;
	}
	if (Dia != DiaConsumo)
	{
		const int32 Passou = FMath::Clamp(Dia - DiaConsumo, 1, 3);
		for (int32 k = 0; k < Passou; k++)
		{
			Consumo[2] = Consumo[1];
			Consumo[1] = Consumo[0];
			Consumo[0].Init(0.f, Cat.Num());
		}
		DiasConsumo = FMath::Min(3, DiasConsumo + Passou);
		DiaConsumo = Dia;
	}
	for (int32 i = 0; i < Cat.Num(); i++)
	{
		const int32 Est = M->Estoque(Cat[i].Id);
		if (Est < EstoqueVisto[i] && Consumo[0].IsValidIndex(i)) Consumo[0][i] += static_cast<float>(EstoqueVisto[i] - Est);
		EstoqueVisto[i] = Est;
	}
}

// ======================= metas do dia =======================

void AAssistente::NovasMetas(int32 Dia)
{
	DiaMetas = Dia;
	BuquesHoje = 0;
	Metas[0] = FAssMeta();
	Metas[0].Tipo = 0;
	Metas[0].Alvo = FMath::Clamp(4 + Dia, 5, 15);
	Metas[1] = FAssMeta();
	Metas[1].Tipo = 1;
	Metas[1].Alvo = Dia >= 5 ? 2 : 1;
	Metas[2] = FAssMeta();
	Metas[2].Tipo = 2;
	Metas[2].Alvo = FMath::RoundToInt((250.f + 75.f * FMath::Min(Dia, 12)) / 50.f) * 50;
}

FString AAssistente::TextoMeta(const FAssMeta& Meta) const
{
	switch (Meta.Tipo)
	{
	case 0: return FString::Printf(TEXT("Venda %d vasos"), Meta.Alvo);
	case 1: return Meta.Alvo == 1 ? FString(TEXT("Monte 1 buque")) : FString::Printf(TEXT("Monte %d buques"), Meta.Alvo);
	default: return FString::Printf(TEXT("Fature %s"), *FlorUI::ReaisCurto(static_cast<float>(Meta.Alvo)));
	}
}

void AAssistente::AoBuquePronto(int32 PedidoId)
{
	BuquesHoje++;
	if (PassoTut == ASS_TUT_BUQUE)
	{
		bTutBuque = true;
		ProximaAvaliacao = 0.f;
	}
	(void)PedidoId;
}

void AAssistente::AtualizarMetas()
{
	const int32 Dia = M->DiaJogo();
	if (Dia != DiaMetas)
	{
		// Dia novo (ou save de outro dia): metas novas; as do mesmo dia voltam do save do assistente.
		const int32 Feitas = Dia == DiaSalvoMetas ? BitsSalvosMetas : 0;
		NovasMetas(Dia);
		for (int32 k = 0; k < 3; k++) Metas[k].bCumprida = (Feitas & (1 << k)) != 0;
		DiaSalvoMetas = Dia;
		BitsSalvosMetas = Feitas;
	}
	bool bMudou = false;
	for (int32 k = 0; k < 3; k++)
	{
		FAssMeta& Meta = Metas[k];
		Meta.Feito = Meta.Tipo == 0 ? M->ClientesHoje : (Meta.Tipo == 1 ? BuquesHoje : FMath::FloorToInt(M->VendasHoje));
		if (Meta.bCumprida || Meta.Feito < Meta.Alvo) continue;
		Meta.bCumprida = true;
		bMudou = true;
		Premiar(1, ASS_PREMIO_META, FString::Printf(TEXT("Meta: %s!"), *TextoMeta(Meta)));
	}
	if (!bMudou) return;
	BitsSalvosMetas = (Metas[0].bCumprida ? 1 : 0) | (Metas[1].bCumprida ? 2 : 0) | (Metas[2].bCumprida ? 4 : 0);
	if (BitsSalvosMetas == 7)
	{
		M->MudarReputacao(1.f);
		Premiar(1, ASS_PREMIO_DIA, TEXT("Dia perfeito! Reputacao +1"));
	}
	Salvar();
}

void AAssistente::Premiar(int32 NovasEstrelas, float Moedas, const FString& Motivo)
{
	// Moeda de premio: entra direto no caixa (o HUD mostra o "+R$" sozinho); nao e venda, nao vai para o livro caixa.
	Estrelas += NovasEstrelas;
	if (Moedas > 0.f) M->Saldo += Moedas;
	if (!Motivo.IsEmpty())
	{
		FString T = Motivo;
		if (NovasEstrelas > 0) T += FString::Printf(TEXT("  +%d estrela"), NovasEstrelas);
		if (Moedas > 0.f) T += TEXT("  ") + FlorUI::Reais(Moedas, true);
		M->Avisar(FlorUI::Aviso(EFlorIcone::Estrela, T));
	}
	Salvar();
}

// ======================= modo facil =======================

float AAssistente::ReservaContas() const
{
	// Contas do proximo fechamento: diaria do ajudante, agua e luz (o que o dia ja gastou, no minimo R$ 18) e o
	// aluguel quando amanha comeca uma estacao.
	float R = 0.f;
	const bool bAjud = M->Clientela ? M->Clientela->AjudanteAtivo() : M->bAtendente;
	if (bAjud) R += ASS_DIARIA_AJUDANTE;
	R += M->Gestao ? FMath::Max(ASS_LUZ_AGUA_MIN, M->Gestao->CustoAguaDia() + M->Gestao->CustoLuzDia()) : ASS_LUZ_AGUA_MIN;
	if (M->DiaJogo() % ASS_DIAS_ESTACAO == 0) R += ASS_ALUGUEL;
	return FMath::Max(R, ASS_RESERVA_MIN);
}

bool AAssistente::ConfirmarGasto(float Valor, const FString& Motivo)
{
	if (!M || !bModoFacil || bPagandoAtalho) return true;
	const float SaldoAgora = M->Saldo;
	if (Valor > SaldoAgora) return true;          // falta de saldo: o PodeCobrar avisa
	const float Reserva = ReservaContas();
	if (SaldoAgora - Valor >= Reserva) return true;
	const FString Chave = FString::Printf(TEXT("%d|%s"), FMath::RoundToInt(Valor * 100.f), *Motivo);
	if (Chave == GastoPendente && Relogio - GastoAvisadoEm <= ASS_JANELA_CONFIRMA)
	{
		GastoPendente.Reset();
		return true;
	}
	GastoPendente = Chave;
	GastoAvisadoEm = Relogio;
	M->Avisar(FlorUI::Aviso(EFlorIcone::Alerta, FString::Printf(TEXT("Cuidado: sobra so %s e amanha tem %s de contas. Repita para confirmar"),
		*FlorUI::ReaisCurto(SaldoAgora - Valor), *FlorUI::ReaisCurto(Reserva))));
	return false;
}

void AAssistente::LembretesModoFacil(int32 SedeTotal)
{
	if (!bModoFacil) return;
	const int32 Agora = M->MinutoAbsoluto();
	const int32 Hora = (Agora % 1440) / 60;
	const int32 Marca = (Agora / 1440) * 24 + Hora;
	if (Marca != UltimoLembreteHora)
	{
		// Antes da noite: quem esta com sede passa a noite toda sem agua (o ultimo pulso e as 15h).
		if (Hora == 17 && SedeTotal > 0)
		{
			UltimoLembreteHora = Marca;
			M->Avisar(FlorUI::Aviso(EFlorIcone::Regador, FString::Printf(TEXT("Antes da noite: %d vasos com sede. Regue (R)"), SedeTotal)));
		}
		// De manha: estufa com a irrigacao desligada nao recebe os pulsos.
		const int32 Desligadas = M->EstufasInfo.Num() - M->EstufasIrrigadas();
		if (Hora == 7 && Desligadas > 0)
		{
			UltimoLembreteHora = Marca;
			M->Avisar(FlorUI::Aviso(EFlorIcone::Gota, FString::Printf(TEXT("Irrigacao desligada em %d %s: lembre de regar"), Desligadas,
				Desligadas == 1 ? TEXT("estufa") : TEXT("estufas"))));
		}
	}
	// Camara fria: um aviso por dia quando fica vazia sem nada a caminho (o cartao tambem mostra).
	const int32 Dia = M->DiaJogo();
	if (DiaCamaraAvisada != Dia)
	{
		int32 Fria = 0;
		for (const FItemBuque& It : CatalogoBuque())
			if (It.bRefrigerado) Fria += M->Estoque(It.Id);
		const ADeposito* Dep = M->Loja ? M->Loja->Deposito() : nullptr;
		if (Fria == 0 && (!Dep || Dep->Encomendas().Num() == 0))
		{
			DiaCamaraAvisada = Dia;
			M->Avisar(FlorUI::Aviso(EFlorIcone::Neve, TEXT("Camara fria vazia: sem flores para buques. Peca no mural")));
		}
	}
}

// ======================= atalhos (G) =======================

void AAssistente::FazerAtalho()
{
	switch (Atual.Atalho)
	{
	case EAssAtalho::ReporVitrines: ReporVitrines(); break;
	case EAssAtalho::RegarTudo: RegarTudoComSede(); break;
	case EAssAtalho::PedirRecomendado: PedirRecomendado(); break;
	case EAssAtalho::JogarMortos: JogarMortos(); break;
	case EAssAtalho::PlantarMudas: PlantarMudas(); break;
	case EAssAtalho::AbrirEncomendas: AbrirEncomendas(); break;
	default:
		if (Atual.bAlvo) M->Avisar(FlorUI::Aviso(EFlorIcone::Info, TEXT("Siga a seta: o lugar esta marcado")));
		break;
	}
	ProximaAvaliacao = 0.f;
}

int32 AAssistente::ReporVitrines()
{
	if (!M) return 0;
	if (EntregaFim != INDEX_NONE)
	{
		M->Avisar(FlorUI::Aviso(EFlorIcone::Caminhao, TEXT("Ja tem vasos a caminho das vitrines")));
		return 0;
	}
	const int32 N = FMath::Min(VitrinesLivres(), ProntosParados());
	if (N <= 0)
	{
		M->Avisar(FlorUI::Aviso(EFlorIcone::Info, TEXT("Nada para repor: sem lugar livre ou sem vaso pronto")));
		return 0;
	}
	float Custo = 0.f;
	int32 Minutos = 0;
	CustoEntrega(N, Custo, Minutos);
	if (Custo > M->Saldo)
	{
		M->Avisar(FlorUI::Aviso(EFlorIcone::Alerta, FString::Printf(TEXT("Saldo insuficiente para o entregador (%s)"), *FlorUI::Reais(Custo))));
		return 0;
	}
	bEntregaAjudante = Custo <= 0.f;
	EntregaFim = M->MinutoAbsoluto() + Minutos;
	EntregaQtd = N;
	EntregaCusto = Custo;
	M->Avisar(FlorUI::Aviso(EFlorIcone::Caminhao, bEntregaAjudante
		? FString::Printf(TEXT("Ajudante vai levar %d vasos para as vitrines (%d min)"), N, Minutos)
		: FString::Printf(TEXT("Entregador vai levar %d vasos para as vitrines (%d min)"), N, Minutos)));
	return N;
}

void AAssistente::AtualizarEntrega()
{
	if (EntregaFim == INDEX_NONE || M->MinutoAbsoluto() < EntregaFim) return;
	EntregaFim = INDEX_NONE;
	const int32 Levados = MoverParaVitrines(EntregaQtd);
	if (Levados <= 0)
	{
		M->Avisar(FlorUI::Aviso(EFlorIcone::Info, TEXT("Entrega cancelada: nada para levar (sem cobranca)")));
		return;
	}
	// Cobra so o que levou (o preco ja estava no cartao); sem dinheiro agora, sai de graca.
	float Custo = 0.f;
	int32 Minutos = 0;
	CustoEntrega(Levados, Custo, Minutos);
	if (bEntregaAjudante) Custo = 0.f;
	if (Custo > 0.f && Custo <= M->Saldo)
	{
		bPagandoAtalho = true;
		if (M->Gestao) M->Gestao->ProximoComo(ECatFin::Frete);
		M->Pagar(Custo, TEXT("o entregador"));
		bPagandoAtalho = false;
	}
	else Custo = 0.f;
	M->Avisar(FlorUI::Aviso(EFlorIcone::Vaso, Custo > 0.f ? FString::Printf(TEXT("%d vasos na vitrine  -%s"), Levados, *FlorUI::Reais(Custo))
		: FString::Printf(TEXT("%d vasos na vitrine"), Levados)));
}

int32 AAssistente::MoverParaVitrines(int32 Max)
{
	// Lugares livres nas vitrines e o que ja esta exposto (para variar as especies).
	TArray<int32> Livres;
	TSet<int32> Expostas;
	for (const FModulo& Mo : M->Modulos)
	{
		if (!Mo.bVitrine) continue;
		for (int32 s : Mo.Slots)
		{
			if (!M->Slots.IsValidIndex(s)) continue;
			const int32 Id = M->Slots[s].Vaso;
			if (M->Vasos.IsValidIndex(Id)) Expostas.Add(M->Vasos[Id].Esp);
			else Livres.Add(s);
		}
	}
	TArray<int32> Cand;
	for (int32 i = 0; i < M->Vasos.Num(); i++)
	{
		const FVaso& V = M->Vasos[i];
		if (V.Onde == EOndeVaso::Bancada && !V.bMorta && !V.bReservado && M->Vendavel(V) && M->Slots.IsValidIndex(V.Slot)) Cand.Add(i);
	}
	int32 Levados = 0;
	while (Levados < Max && Livres.Num() > 0 && Cand.Num() > 0)
	{
		// Florida antes de botao, passada por ultimo; especie que falta na vitrine primeiro; depois o mais caro.
		int32 MelhorK = 0;
		float MelhorNota = -1e9f;
		for (int32 k = 0; k < Cand.Num(); k++)
		{
			const FVaso& V = M->Vasos[Cand[k]];
			const FString Est = M->Estagio(V);
			const float Rank = Est == TEXT("florida") ? 0.f : (Est == TEXT("botao") ? 1.f : 2.f);
			const float Nota = -Rank * 1000.f + (Expostas.Contains(V.Esp) ? 0.f : 500.f) + M->Preco(V);
			if (Nota > MelhorNota)
			{
				MelhorNota = Nota;
				MelhorK = k;
			}
		}
		const int32 Id = Cand[MelhorK];
		Cand.RemoveAtSwap(MelhorK);
		const int32 Lugar = Livres.Pop();
		FVaso& V = M->Vasos[Id];
		if (M->Slots.IsValidIndex(V.Slot) && M->Slots[V.Slot].Vaso == Id) M->Slots[V.Slot].Vaso = INDEX_NONE;
		V.Slot = Lugar;
		V.Onde = EOndeVaso::Vitrine;
		M->Slots[Lugar].Vaso = Id;
		M->MostrarVaso(Id);
		Expostas.Add(V.Esp);
		Levados++;
	}
	return Levados;
}

int32 AAssistente::RegarTudoComSede()
{
	if (!M) return 0;
	auto ContarSede = [this](int32 Mod) -> int32
	{
		int32 N = 0;
		for (int32 s : M->Modulos[Mod].Slots)
		{
			const int32 Id = M->Slots.IsValidIndex(s) ? M->Slots[s].Vaso : INDEX_NONE;
			if (!M->Vasos.IsValidIndex(Id)) continue;
			const FVaso& V = M->Vasos[Id];
			if (!V.bMorta && V.Onde != EOndeVaso::Cliente && V.Agua < ASS_Esp(V.Esp).AguaMin) N++;
		}
		return N;
	};
	int32 Antes = 0;
	bool bBancada = false;
	for (int32 m = 0; m < M->Modulos.Num(); m++)
	{
		const int32 N = ContarSede(m);
		Antes += N;
		if (N > 0 && !M->Modulos[m].bVitrine && M->ModuloIrrigado(M->Modulos[m])) bBancada = true;
	}
	if (Antes == 0)
	{
		M->Avisar(FlorUI::Aviso(EFlorIcone::Check, TEXT("Nenhum vaso com sede")));
		return 0;
	}
	// Estufas com irrigacao ligada: um pulso (mesmo do R na central). O resto (vitrines, estufas desligadas): regador.
	if (bBancada && M->MinutosPulso == 0) M->PulsoIrrigacao();
	for (int32 m = 0; m < M->Modulos.Num(); m++)
		if (ContarSede(m) > 0) M->RegarModulo(m, false);
	M->Avisar(FlorUI::Aviso(EFlorIcone::Regador, FString::Printf(TEXT("Regado: %d vasos com sede"), Antes)));
	return Antes;
}

bool AAssistente::PedirRecomendado()
{
	ADeposito* Dep = (M && M->Loja) ? M->Loja->Deposito() : nullptr;
	if (!Dep) return false;
	TArray<int32> Rec;
	if (PacotesRecomendados(Rec) <= 0)
	{
		M->Avisar(FlorUI::Aviso(EFlorIcone::Check, TEXT("Estoque em dia: nada a pedir agora")));
		return false;
	}
	Dep->AbrirMural(0);
	if (!Dep->QuadroAberto()) return false;
	Dep->PreencherCarrinho(Rec);
	return true;
}

int32 AAssistente::JogarMortos()
{
	if (!M) return 0;
	if (M->Lixeira) return M->Lixeira->RecolherMortas();   // mesmo descarte das lixeiras (efeito, Gestao e composto)
	int32 N = 0;
	for (int32 i = 0; i < M->Vasos.Num(); i++)
	{
		const FVaso& V = M->Vasos[i];
		if (!V.bMorta || (V.Onde != EOndeVaso::Bancada && V.Onde != EOndeVaso::Vitrine)) continue;
		if (M->Gestao) M->Gestao->AoDescartarVaso(i);
		M->LiberarVaso(i);
		N++;
	}
	if (N > 0) M->Avisar(FlorUI::Aviso(EFlorIcone::Lixeira, FString::Printf(TEXT("%d plantas mortas para a compostagem"), N)));
	return N;
}

int32 AAssistente::PlantarMudas()
{
	if (!M) return 0;
	TArray<int32> Vazios;
	float Custo = 0.f;
	for (const FModulo& Mo : M->Modulos)
	{
		if (Mo.bVitrine) continue;
		for (int32 s : Mo.Slots)
			if (M->Slots.IsValidIndex(s) && M->Slots[s].Vaso == INDEX_NONE)
			{
				Vazios.Add(s);
				Custo += ASS_Esp(M->Slots[s].EspPadrao).PrecoMuda;
			}
	}
	if (Vazios.Num() == 0 || !M->PodeCobrar(Custo, TEXT("as mudas"))) return 0;
	for (int32 s : Vazios)
	{
		const int32 Id = M->NovoVaso(M->Slots[s].EspPadrao, s, 0.02f);
		M->Vasos[Id].Agua = 0.7f;
		M->MostrarVaso(Id);
	}
	M->Avisar(FlorUI::Aviso(EFlorIcone::Muda, FString::Printf(TEXT("%d mudas plantadas"), Vazios.Num())));
	return Vazios.Num();
}

// ======================= passo a passo (tutorial guiado) =======================
// Roteiro (TUTORIAL_DESIGN.md): loja (balcao, regar, planta morta, mural, preco, cliente, buque) -> deposito (encomenda,
// entrega) -> patio (painel, lote a venda) -> estufa e de volta a loja (vaso florido na vitrine). Cada passo termina
// sozinho pelo evento real do jogo; N pula, P para (Ajuda I + P continua). O estado vai no save do jogo (FlorSave).

bool AAssistente::PassoAPassoNaoPerguntado() const
{
	return M && M->TutorialEstado == ASS_TUT_NUNCA;
}

void AAssistente::ComecarPassoAPasso(bool bSim)
{
	if (!M) return;
	if (bSim)
	{
		PrepararPrimeiroDia();
		IniciarTutorial(ASS_TUT_BALCAO);
		return;
	}
	// Agora nao: fica pausado no passo 1 (Ajuda I + P comeca quando quiser).
	PassoTut = -1;
	M->TutorialEstado = ASS_TUT_PAUSADO;
	M->TutorialPasso = ASS_TUT_BALCAO;
	M->Avisar(FlorUI::Aviso(EFlorIcone::Info, TEXT("Passo a passo quando quiser: I e depois P")));
}

void AAssistente::ContinuarTutorial()
{
	if (!M) return;
	const bool bPausado = M->TutorialEstado == ASS_TUT_PAUSADO;
	PrepararPrimeiroDia();   // so no 1o dia de um jogo novo, uma vez
	IniciarTutorial(bPausado ? FMath::Clamp(M->TutorialPasso, ASS_TUT_BALCAO, ASS_TUT_PASSOS) : ASS_TUT_BALCAO);
}

void AAssistente::IniciarTutorial(int32 Passo)
{
	if (!M) return;
	bTutPremio = M->TutorialEstado != ASS_TUT_FEITO;   // rever o tutorial nao paga de novo
	PassoTut = FMath::Clamp(Passo, ASS_TUT_BALCAO, ASS_TUT_PASSOS);
	while (PassoTut <= ASS_TUT_PASSOS && !PassoDisponivel(PassoTut)) PassoTut++;
	bAjuda = false;
	bOculto = false;
	bTutorialFeito = false;
	TutEncomenda = INDEX_NONE;
	ResetarBasesTutorial();
	GravarTutorial();
	ProximaAvaliacao = 0.f;
	if (PassoTut <= ASS_TUT_PASSOS)
		M->Avisar(FlorUI::Aviso(EFlorIcone::Relogio, TEXT("Passo a passo: siga a seta. O relogio anda mais devagar")));
}

void AAssistente::ResetarBasesTutorial()
{
	TutInicio = Relogio;
	TutFase = 0;
	TutMarca = -1.f;
	TutRegas = M->RegasDoJogador;
	TutMortas = ContarMortas();
	TutVendas = M->VendasHoje;
	TutVaso = INDEX_NONE;
	TutVersaoPreco = M->Precos ? M->Precos->Versao() : 0;
	bTutPrecoAberto = false;
	bTutBuque = false;
	TutMaiorEncomenda = MaiorEncomenda();
}

void AAssistente::GravarTutorial()
{
	// O save do jogo (AMundoFlor::Salvar) leva estes dois numeros; nada e gravado aqui.
	if (PassoTut >= ASS_TUT_BALCAO && PassoTut <= ASS_TUT_PASSOS)
	{
		M->TutorialEstado = ASS_TUT_ANDANDO;
		M->TutorialPasso = PassoTut;
	}
	else if (PassoTut > ASS_TUT_PASSOS)
	{
		M->TutorialEstado = ASS_TUT_FEITO;
		M->TutorialPasso = 0;
	}
}

void AAssistente::PausarTutorial()
{
	const int32 Onde = PassoTut;
	if (Onde > ASS_TUT_PASSOS)
	{
		TerminarTutorial();
		return;
	}
	PassoTut = -1;
	ProximaAvaliacao = 0.f;
	M->TutorialEstado = ASS_TUT_PAUSADO;
	M->TutorialPasso = FMath::Clamp(Onde, ASS_TUT_BALCAO, ASS_TUT_PASSOS);
	M->Avisar(FlorUI::Aviso(EFlorIcone::Info, TEXT("Passo a passo parado. Para continuar: I e depois P")));
}

void AAssistente::TerminarTutorial()
{
	PassoTut = -1;
	bTutorialFeito = true;
	ProximaAvaliacao = 0.f;
	M->TutorialEstado = ASS_TUT_FEITO;
	M->TutorialPasso = 0;
	if (bTutPremio) Premiar(1, ASS_PREMIO_TUTORIAL, TEXT("Passo a passo completo!"));
	else Salvar();
	bTutPremio = false;
}

void AAssistente::AvancarTutorial(bool bConcluiu)
{
	if (bConcluiu && PassoTut >= ASS_TUT_BALCAO && PassoTut <= ASS_TUT_PASSOS)
	{
		if (bTutPremio) Estrelas++;   // estrela quieta por passo (o selo "Feito!" pisca no cartao)
		FeitoAte = Relogio + 1.4f;
	}
	PassoTut++;
	// Passos sem o modulo (mural, precos, buques, deposito, painel/lotes) sao pulados.
	while (PassoTut <= ASS_TUT_PASSOS && !PassoDisponivel(PassoTut)) PassoTut++;
	ResetarBasesTutorial();
	GravarTutorial();
	ProximaAvaliacao = 0.f;
	Salvar();
}

bool AAssistente::PassoDisponivel(int32 Passo) const
{
	const ADeposito* Dep = M->Loja ? M->Loja->Deposito() : nullptr;
	switch (Passo)
	{
	case ASS_TUT_BALCAO: return M->Loja != nullptr;
	case ASS_TUT_MURAL: return M->Mural != nullptr;
	case ASS_TUT_PRECO: return M->Precos != nullptr;
	case ASS_TUT_BUQUE: return M->Buques != nullptr;
	case ASS_TUT_ENCOMENDA:
	case ASS_TUT_ENTREGA: return Dep != nullptr;
	case ASS_TUT_ESTUFAS:
	{
		FVector Placa;
		return M->PainelEstufas != nullptr || LoteMaisPerto(PosJogador(), Placa);
	}
	default: return true;
	}
}

int32 AAssistente::ContarMortas() const
{
	int32 N = 0;
	for (const FVaso& V : M->Vasos)
		if (V.bMorta && (V.Onde == EOndeVaso::Bancada || V.Onde == EOndeVaso::Vitrine || V.Onde == EOndeVaso::Jogador)) N++;
	return N;
}

int32 AAssistente::MaiorEncomenda() const
{
	const ADeposito* Dep = M->Loja ? M->Loja->Deposito() : nullptr;
	int32 Maior = 0;
	if (Dep)
		for (const FEncomendaSalva& Enc : Dep->Encomendas()) Maior = FMath::Max(Maior, Enc.Id);
	return Maior;
}

bool AAssistente::LoteMaisPerto(const FVector& De, FVector& Placa) const
{
	if (!M->Estufas) return false;
	const TArray<int32>& Feitos = M->Estufas->LotesConstruidos();
	bool bAchou = false;
	float Melhor = 1e12f;
	for (int32 L = 0; L < ASS_LOTES; L++)
	{
		if (Feitos.Contains(L)) continue;
		const float CX = ASS_LOTE_X0 + ASS_LOTE_LARG * (L % ASS_LOTE_COLUNAS + 0.5f);
		const float FZ = ASS_LOTE_FRENTE_Z[FMath::Clamp(L / ASS_LOTE_COLUNAS, 0, ASS_LOTE_FILAS - 1)];
		const FVector P = AMundoFlor::U(CX, 0.f, FZ + ASS_LOTE_PLACA_DZ);
		const float D = static_cast<float>(FVector::DistSquared2D(P, De));
		if (D < Melhor)
		{
			Melhor = D;
			Placa = P;
			bAchou = true;
		}
	}
	return bAchou;
}

bool AAssistente::AbrirEncomendas()
{
	// Mural do deposito direto no Encomendar, com o recomendado no carrinho se houver (o jogador confere e clica PEDIR).
	ADeposito* Dep = (M && M->Loja) ? M->Loja->Deposito() : nullptr;
	if (!Dep) return false;
	TArray<int32> Rec;
	const int32 N = PacotesRecomendados(Rec);
	Dep->AbrirMural(0);
	if (!Dep->QuadroAberto()) return false;
	if (N > 0) Dep->PreencherCarrinho(Rec);
	return true;
}

void AAssistente::PrepararPrimeiroDia()
{
	if (!M || M->bTutorialPreparado) return;
	M->bTutorialPreparado = true;
	if (M->DiaJogo() > 1) return;   // so no 1o dia: depois disso o jogo ja tem as proprias situacoes
	// Vitrines: o vaso mais perto do caixa fica com sede e o mais longe morre (abre o lugar do ultimo passo).
	const FVector Ref = M->Loja ? M->Loja->Balcao() : PosJogador();
	int32 Sede = INDEX_NONE, Morta = INDEX_NONE;
	float DSede = 1e12f, DMorta = -1.f;
	for (const FModulo& Mo : M->Modulos)
	{
		if (!Mo.bVitrine) continue;
		for (int32 s : Mo.Slots)
		{
			if (!M->Slots.IsValidIndex(s)) continue;
			const int32 Id = M->Slots[s].Vaso;
			if (!M->Vasos.IsValidIndex(Id) || M->Vasos[Id].bMorta || M->Vasos[Id].Onde != EOndeVaso::Vitrine) continue;
			const float D = static_cast<float>(FVector::DistSquared(M->Slots[s].Pos, Ref));
			if (D < DSede)
			{
				DSede = D;
				Sede = Id;
			}
			if (D > DMorta)
			{
				DMorta = D;
				Morta = Id;
			}
		}
	}
	if (M->Vasos.IsValidIndex(Sede))
	{
		FVaso& V = M->Vasos[Sede];
		V.Agua = ASS_Esp(V.Esp).AguaMin * ASS_TUT_AGUA_SEDE;
		V.Molhado = 0.f;
		M->MostrarVaso(Sede);
	}
	if (M->Vasos.IsValidIndex(Morta) && Morta != Sede)
	{
		FVaso& V = M->Vasos[Morta];
		V.bMorta = true;
		V.Saude = 0.f;
		M->MostrarVaso(Morta);
	}
	// Um pedido de buque no quadro para amanha as 10h (sem pressa), se a fila esta vazia.
	if (M->Buques)
	{
		const bool bTemPedido = M->Buques->Pedidos().ContainsByPredicate([](const FPedidoBuque& Ped) { return Ped.Estado == EEstadoPedido::NaFila; });
		if (!bTemPedido)
			M->Buques->NovoPedidoDados(TEXT("Dona Lurdes"), ASS_TUT_SEMENTE_BUQUE, ASS_TUT_ORCAMENTO_BUQUE, TEXT("aniversario"), TEXT("amarelo"),
				M->DiaJogo() * 1440 + ASS_TUT_RETIRADA_MIN, false, nullptr, true);
	}
}

void AAssistente::AvaliarTutorial()
{
	const FVector Jog = PosJogador();
	ADeposito* Dep = M->Loja ? M->Loja->Deposito() : nullptr;
	switch (PassoTut)
	{
	case ASS_TUT_BALCAO:
		if (!M->Loja || FVector::Dist2D(Jog, M->Loja->Balcao()) < ASS_TUT_PERTO_BALCAO) AvancarTutorial(true);
		break;
	case ASS_TUT_REGAR:
		// Rega do jogador (R ou borrifador); a do ajudante e a da irrigacao nao contam.
		if (M->RegasDoJogador > TutRegas) AvancarTutorial(true);
		break;
	case ASS_TUT_MORTA:
	{
		const int32 N = ContarMortas();
		if (N > TutMortas) TutMortas = N;   // morreu outra no meio do passo: a base sobe
		if (N < TutMortas) AvancarTutorial(true);
		else if (N == 0 && Relogio - TutInicio >= ASS_TUT_NADA_A_FAZER) AvancarTutorial(false);
		break;
	}
	case ASS_TUT_MURAL:
		if (M->Mural && M->Mural->TelaAberta()) AvancarTutorial(true);
		break;
	case ASS_TUT_PRECO:
	{
		const bool bAberto = M->Loja && M->Loja->QuadroAberto();
		if (M->Precos && M->Precos->Versao() != TutVersaoPreco) AvancarTutorial(true);
		else if (bAberto) bTutPrecoAberto = true;
		else if (bTutPrecoAberto) AvancarTutorial(true);   // viu a tabela e fechou: tambem vale
		break;
	}
	case ASS_TUT_CLIENTE:
	{
		const int32 MinDia = M->MinutoAbsoluto() % 1440;
		const bool bAberta = MinDia >= ASS_HORA_ABRE * 60 && MinDia < ASS_HORA_FECHA * 60;
		if (M->VendasHoje < TutVendas) TutVendas = M->VendasHoje;   // virou o dia: as vendas do dia zeraram
		else if (M->VendasHoje > TutVendas + 0.01f) AvancarTutorial(true);
		else if (!bAberta && !(M->Clientela && M->Clientela->CabecaDaFila()) && Relogio - TutInicio >= ASS_TUT_NADA_A_FAZER)
			AvancarTutorial(false);   // loja fechada: o caixa fica para amanha
		break;
	}
	case ASS_TUT_BUQUE:
		if (bTutBuque) AvancarTutorial(true);
		break;
	case ASS_TUT_ENCOMENDA:
	{
		if (!Dep) break;
		int32 Nova = INDEX_NONE;
		for (const FEncomendaSalva& Enc : Dep->Encomendas())
			if (Enc.Id > TutMaiorEncomenda) Nova = Enc.Id;
		if (Nova != INDEX_NONE)
		{
			AvancarTutorial(true);
			TutEncomenda = Nova;
		}
		break;
	}
	case ASS_TUT_ENTREGA:
	{
		if (!Dep) break;
		if (TutMarca >= 0.f)
		{
			if (Relogio - TutMarca >= ASS_TUT_ENTREGA_VER) AvancarTutorial(true);
			break;
		}
		if (TutEncomenda == INDEX_NONE && Dep->Encomendas().Num() > 0) TutEncomenda = Dep->Encomendas().Last().Id;   // voltou do save
		const int32 IdEnc = TutEncomenda;
		const bool bPendente = IdEnc != INDEX_NONE && Dep->Encomendas().ContainsByPredicate([IdEnc](const FEncomendaSalva& E) { return E.Id == IdEnc; });
		const bool bPerto = FVector::Dist2D(Jog, Dep->AreaCaixotes()) < ASS_TUT_PERTO_RECEBE;
		if (bPendente && (bPerto || Relogio - TutInicio >= ASS_TUT_ENTREGA_ESPERA))
			Dep->EntregarEncomenda(IdEnc);   // a 1a entrega chega na hora: freio a ar, porta abre, caixotes
		else if (!bPendente && bPerto) TutMarca = Relogio;
		else if (!bPendente && Relogio - TutInicio >= ASS_TUT_ENTREGA_DESISTE) AvancarTutorial(false);
		break;
	}
	case ASS_TUT_ESTUFAS:
	{
		if (TutFase == 0)
		{
			// Primeiro o painel do patio; depois o lote a venda mais perto.
			if (!M->PainelEstufas || M->PainelEstufas->TelaAberta())
			{
				TutFase = 1;
				TutInicio = Relogio;
				if (M->PainelEstufas) FeitoAte = Relogio + 1.4f;
			}
			break;
		}
		FVector Placa;
		if (!LoteMaisPerto(Jog, Placa) || FVector::Dist2D(Jog, Placa) < ASS_TUT_PERTO_LOTE) AvancarTutorial(true);
		break;
	}
	case ASS_TUT_VITRINE:
	{
		if (M->Vasos.IsValidIndex(M->VasoNaMao))
		{
			TutVaso = M->VasoNaMao;
			TutFase = 1;
		}
		if (TutFase == 0 || !M->Vasos.IsValidIndex(TutVaso)) break;
		if (M->Vasos[TutVaso].Onde == EOndeVaso::Vitrine) AvancarTutorial(true);
		else if (!M->Vasos.IsValidIndex(M->VasoNaMao))
		{
			// Pos de volta na bancada (ou jogou fora): pega de novo.
			TutFase = 0;
			TutVaso = INDEX_NONE;
		}
		break;
	}
	default:
		if (PassoTut > ASS_TUT_PASSOS && Relogio - TutInicio >= ASS_TUT_FINAL) TerminarTutorial();
		break;
	}
}

bool AAssistente::PassoDoTutorial(FAssPasso& Saida) const
{
	FAssPasso P;
	P.Chave = FString::Printf(TEXT("tut%d_%d"), PassoTut, TutFase);
	P.Nivel = EAssNivel::Atencao;
	const FVector Jog = PosJogador();
	const ADeposito* Dep = M->Loja ? M->Loja->Deposito() : nullptr;
	// Lugar mais perto do jogador que satisfaz o filtro (vaso ou lugar livre).
	auto MaisPerto = [this, &Jog](TFunctionRef<bool(int32)> Filtro) -> int32
	{
		int32 Melhor = INDEX_NONE;
		float MelhorD = 1e12f;
		for (int32 s = 0; s < M->Slots.Num(); s++)
		{
			if (!Filtro(s)) continue;
			const float D = static_cast<float>(FVector::DistSquared(M->Slots[s].Pos, Jog));
			if (D < MelhorD)
			{
				MelhorD = D;
				Melhor = s;
			}
		}
		return Melhor;
	};
	auto EhVitrine = [this](int32 s) { return M->Modulos.IsValidIndex(M->Slots[s].Modulo) && M->Modulos[M->Slots[s].Modulo].bVitrine; };
	auto VasoVivo = [this](int32 s)
	{
		const int32 Id = M->Slots[s].Vaso;
		return M->Vasos.IsValidIndex(Id) && !M->Vasos[Id].bMorta && M->Vasos[Id].Onde != EOndeVaso::Cliente;
	};
	switch (PassoTut)
	{
	case ASS_TUT_BALCAO:
		P.Texto = TEXT("Ande ate o balcao do caixa");
		P.Icone = EFlorIcone::Pessoa;
		P.Tecla = TEXT("WASD");
		P.Verbo = TEXT("Andar");
		if (M->Loja) ASS_Mirar(P, M->Loja->Balcao(), 110.f);
		break;
	case ASS_TUT_REGAR:
	{
		P.Texto = TEXT("Regue o vaso com sede: mire nele");
		P.Icone = EFlorIcone::Regador;
		P.Tecla = TEXT("R");
		P.Verbo = TEXT("Regar");
		int32 S = MaisPerto([this, &VasoVivo](int32 s)
		{
			if (!VasoVivo(s)) return false;
			const FVaso& V = M->Vasos[M->Slots[s].Vaso];
			return V.Agua < ASS_Esp(V.Esp).AguaMin;
		});
		if (S == INDEX_NONE)
		{
			// A ajudante ja regou o vaso com sede: qualquer vaso da vitrine serve para aprender o R.
			P.Texto = TEXT("Regue um vaso da vitrine: mire nele");
			S = MaisPerto([&EhVitrine, &VasoVivo](int32 s) { return EhVitrine(s) && VasoVivo(s); });
		}
		if (S != INDEX_NONE) ASS_Mirar(P, M->Slots[S].Pos, 75.f, 45.f);
		break;
	}
	case ASS_TUT_MORTA:
	{
		P.Icone = EFlorIcone::Lixeira;
		const int32 S = MaisPerto([this](int32 s) { const int32 Id = M->Slots[s].Vaso; return M->Vasos.IsValidIndex(Id) && M->Vasos[Id].bMorta; });
		if (M->Vasos.IsValidIndex(M->VasoNaMao) && M->Vasos[M->VasoNaMao].bMorta)
		{
			P.Texto = TEXT("Jogue a planta morta fora");
			P.Tecla = TEXT("X");
			P.Verbo = TEXT("Jogar fora");
		}
		else if (S != INDEX_NONE)
		{
			P.Texto = TEXT("Tire a planta morta: mire nela");
			P.Tecla = TEXT("X");
			P.Verbo = TEXT("Jogar fora");
			ASS_Mirar(P, M->Slots[S].Pos, 75.f, 45.f);
		}
		else
		{
			P.Texto = TEXT("Nenhuma planta morta agora");
			P.Icone = EFlorIcone::Check;
			P.Nivel = EAssNivel::Ok;
		}
		break;
	}
	case ASS_TUT_MURAL:
		P.Texto = TEXT("Veja o mural: o que tem e o que falta");
		P.Icone = EFlorIcone::Lista;
		P.Tecla = TEXT("E");
		P.Verbo = TEXT("Abrir");
		ASS_Mirar(P, AMundoFlor::U(ASS_MURAL_LOJA_X, ASS_MURAL_LOJA_Y, ASS_MURAL_LOJA_Z), 90.f);
		break;
	case ASS_TUT_PRECO:
	{
		P.Icone = EFlorIcone::Moeda;
		if (M->Loja && M->Loja->QuadroAberto())
		{
			P.Texto = TEXT("Mude com + ou - e feche a tela");
			break;
		}
		P.Texto = TEXT("Mude um preco: mire num vaso da vitrine");
		P.Tecla = TEXT("C");
		P.Verbo = TEXT("Preco");
		const int32 S = MaisPerto([&EhVitrine, &VasoVivo](int32 s) { return EhVitrine(s) && VasoVivo(s); });
		if (S != INDEX_NONE) ASS_Mirar(P, M->Slots[S].Pos, 75.f, 45.f);
		break;
	}
	case ASS_TUT_CLIENTE:
	{
		P.Icone = EFlorIcone::Carrinho;
		ACliente* Cab = M->Clientela ? M->Clientela->CabecaDaFila() : M->CabecaDaFila();
		if (Cab)
		{
			P.Texto = TEXT("Atenda o cliente no caixa");
			P.Tecla = TEXT("E");
			P.Verbo = TEXT("Cobrar");
			ASS_Mirar(P, Cab->GetActorLocation(), 215.f);
			P.Ator = Cab;
		}
		else if (M->MinutoAbsoluto() % 1440 < ASS_HORA_ABRE * 60 || M->MinutoAbsoluto() % 1440 >= ASS_HORA_FECHA * 60)
		{
			P.Texto = TEXT("Loja fechada: amanha tem clientes");
			P.Icone = EFlorIcone::Lua;
			P.Nivel = EAssNivel::Ok;
		}
		else
		{
			P.Texto = TEXT("Espere um cliente chegar ao caixa");
			P.Icone = EFlorIcone::Relogio;
			P.Nivel = EAssNivel::Ok;
			if (M->Loja) ASS_Mirar(P, M->Loja->Balcao(), 110.f);
		}
		break;
	}
	case ASS_TUT_BUQUE:
		P.Texto = TEXT("Monte o buque do post-it: mire no papel");
		P.Icone = EFlorIcone::Buque;
		P.Tecla = TEXT("E");
		P.Verbo = TEXT("Montar");
		if (M->Loja) ASS_Mirar(P, M->Loja->LugarQuadroPostits().GetLocation(), 55.f);
		else if (M->Buques) ASS_Mirar(P, M->Buques->PontoQuadro(), 160.f);
		break;
	case ASS_TUT_ENCOMENDA:
		P.Texto = TEXT("Va ao deposito e encomende flores");
		P.Icone = EFlorIcone::Caminhao;
		P.Tecla = TEXT("G");
		P.Verbo = TEXT("Abrir o pedido");
		P.Atalho = EAssAtalho::AbrirEncomendas;
		if (M->Loja && M->Loja->QuadroAberto()) P.Texto = TEXT("Escolha as flores e clique PEDIR");
		else ASS_Mirar(P, AMundoFlor::U(ASS_MURAL_X, ASS_MURAL_Y, ASS_MURAL_Z), 95.f);
		break;
	case ASS_TUT_ENTREGA:
	{
		P.Icone = EFlorIcone::Caixa;
		const int32 IdEnc = TutEncomenda;
		const bool bPendente = Dep && IdEnc != INDEX_NONE && Dep->Encomendas().ContainsByPredicate([IdEnc](const FEncomendaSalva& E) { return E.Id == IdEnc; });
		P.Texto = bPendente ? FString(TEXT("Receba a entrega no fundo do deposito")) : FString(TEXT("Chegou! Veja as caixas no recebimento"));
		if (Dep) ASS_Mirar(P, Dep->AreaCaixotes(), 120.f, 160.f);
		break;
	}
	case ASS_TUT_ESTUFAS:
	{
		P.Icone = EFlorIcone::Estufa;
		FVector Placa;
		if (TutFase == 0)
		{
			P.Texto = TEXT("Veja suas estufas no painel do patio");
			P.Tecla = TEXT("E");
			P.Verbo = TEXT("Ver");
			ASS_Mirar(P, AMundoFlor::U(ASS_PAINEL_X, 0.f, ASS_PAINEL_Z), 230.f, 140.f);
		}
		else if (LoteMaisPerto(Jog, Placa))
		{
			P.Texto = TEXT("Agora veja um lote a venda");
			ASS_Mirar(P, Placa, 250.f);
		}
		else P.Texto = TEXT("Todos os lotes ja tem estufa");
		break;
	}
	case ASS_TUT_VITRINE:
	{
		const bool bMao = M->Vasos.IsValidIndex(M->VasoNaMao);
		if (!bMao)
		{
			P.Texto = TEXT("Pegue um vaso florido na estufa");
			P.Icone = EFlorIcone::Mao;
			P.Tecla = TEXT("E");
			P.Verbo = TEXT("Pegar");
			const int32 S = MaisPerto([this, &EhVitrine](int32 s)
			{
				const int32 Id = M->Slots[s].Vaso;
				return !EhVitrine(s) && M->Vasos.IsValidIndex(Id) && !M->Vasos[Id].bReservado && !M->Vasos[Id].bMorta && M->Vendavel(M->Vasos[Id]);
			});
			if (S != INDEX_NONE) ASS_Mirar(P, M->Slots[S].Pos, 75.f, 45.f);
			break;
		}
		P.Icone = EFlorIcone::Vaso;
		if (!M->Vendavel(M->Vasos[M->VasoNaMao]))
		{
			P.Texto = TEXT("Este ainda nao vende: ponha de volta e pegue um florido");
			P.Tecla = TEXT("E");
			P.Verbo = TEXT("Por");
			break;
		}
		const int32 S = MaisPerto([this, &EhVitrine](int32 s) { return EhVitrine(s) && M->Slots[s].Vaso == INDEX_NONE; });
		if (S != INDEX_NONE)
		{
			P.Texto = TEXT("Leve para a loja e ponha na vitrine");
			P.Tecla = TEXT("E");
			P.Verbo = TEXT("Por");
			ASS_Mirar(P, M->Slots[S].Pos, 70.f, 45.f);
		}
		else
		{
			P.Texto = TEXT("Vitrines cheias: espere um cliente comprar");
			const int32 V = MaisPerto([&EhVitrine](int32 s) { return EhVitrine(s); });
			if (V != INDEX_NONE) ASS_Mirar(P, M->Modulos[M->Slots[V].Modulo].Centro, 120.f);
		}
		break;
	}
	default:
		P.Texto = TEXT("Pronto! Agora a loja e sua");
		P.Icone = EFlorIcone::Estrela;
		P.Nivel = EAssNivel::Ok;
		break;
	}
	Saida = P;
	return true;
}

// ======================= save do assistente =======================

void AAssistente::Salvar() const
{
	UAssistenteSalvo* S = Cast<UAssistenteSalvo>(UGameplayStatics::CreateSaveGameObject(UAssistenteSalvo::StaticClass()));
	if (!S) return;
	S->bTutorialFeito = bTutorialFeito;
	S->bModoFacil = bModoFacil;
	S->bOculto = bOculto;
	S->Estrelas = Estrelas;
	S->DiaMetas = DiaMetas;
	S->MetasFeitas = (Metas[0].bCumprida ? 1 : 0) | (Metas[1].bCumprida ? 2 : 0) | (Metas[2].bCumprida ? 4 : 0);
	UGameplayStatics::SaveGameToSlot(S, ASS_SLOT, 0);
}

void AAssistente::Carregar()
{
	if (!UGameplayStatics::DoesSaveGameExist(ASS_SLOT, 0)) return;
	const UAssistenteSalvo* S = Cast<UAssistenteSalvo>(UGameplayStatics::LoadGameFromSlot(ASS_SLOT, 0));
	if (!S) return;
	bTutorialFeito = S->bTutorialFeito;
	bModoFacil = S->bModoFacil;
	bOculto = S->bOculto;
	Estrelas = S->Estrelas;
	DiaSalvoMetas = S->DiaMetas;
	BitsSalvosMetas = S->MetasFeitas;
}

// ======================= desenho (HUD) =======================

FFlorPasso AAssistente::PassoParaUI() const
{
	// O cartao e o do FlorUI (DesenharPasso): mesma cara de todo o jogo. Aqui so o conteudo.
	FFlorPasso P;
	P.Icone = Atual.Icone;
	P.Titulo = Atual.Texto;
	P.Cor = Atual.Nivel == EAssNivel::Agir ? EFlorSemaforo::Urgente : (Atual.Nivel == EAssNivel::Atencao ? EFlorSemaforo::Atencao : EFlorSemaforo::Bom);
	if (PassoTut >= 0)
	{
		// Passo a passo: frase curta, "Passo 3 de 11" com barra e a tecla da acao do passo (N/P ficam na pilula de baixo).
		if (PassoTut <= ASS_TUT_PASSOS)
		{
			P.Texto = FString::Printf(TEXT("Passo %d de %d"), PassoTut, ASS_TUT_PASSOS);
			P.Progresso = static_cast<float>(PassoTut - 1) / ASS_TUT_PASSOS;
			P.Tecla = Atual.Tecla;
			P.Verbo = Atual.Verbo;
		}
		else
		{
			P.Texto = bTutPremio ? FString(TEXT("Premio: 1 estrela e R$ 50")) : FString(TEXT("Siga o cartao Proximo passo"));
			P.Progresso = 1.f;
			P.Tecla = TEXT("P");
			P.Verbo = TEXT("Fechar");
		}
		return P;
	}
	if (EntregaFim != INDEX_NONE)
		P.Texto = FString::Printf(TEXT("%d vasos a caminho da vitrine: %d min"), EntregaQtd, FMath::Max(0, EntregaFim - M->MinutoAbsoluto()));
	if (Atual.Atalho != EAssAtalho::Nenhum)
	{
		P.Tecla = TEXT("G");
		P.Verbo = Atual.Verbo;
	}
	return P;
}

void AAssistente::DesenharHUD(AHUD* Hud, UCanvas* Canvas)
{
	if (!Canvas || !M) return;
	const float S = FlorUI::Escala(Canvas);
	const float X = ASS_MARGEM * S, Y = ASS_TOPO * S;
	if (bAjuda)
	{
		DesenharAjuda(Canvas, X, Y);
		return;
	}
	if (bOculto)
	{
		// So uma pilula pequena para lembrar onde reabrir.
		const float Tam = FlorUI::TAM_PEQUENO * S;
		const float WP = Tam * 1.5f + Tam * 0.4f + FlorUI::Largura(Canvas, TEXT("Ajuda"), Tam) + 20.f * S;
		FlorUI::Cartao(Canvas, X, Y, WP, Tam * 1.5f + 12.f * S, FlorUI::ComAlfa(FlorUI::Painel, 0.6f));
		FlorUI::Acao(Canvas, TEXT("I"), TEXT("Ajuda"), X + 10.f * S, Y + 6.f * S, Tam, FlorUI::Creme);
		return;
	}
	// Fim do passo a passo: cartao grande no meio da tela ("Pronto! Agora a loja e sua").
	if (PassoTut > ASS_TUT_PASSOS)
	{
		DesenharFimTutorial(Canvas);
		return;
	}
	const FFlorPasso P = PassoParaUI();
	// Destaque no mundo (anel pulsando na seta 3D; fora da vista, seta na borda da tela com a distancia).
	if (Atual.bAlvo)
		if (APlayerController* PC = Hud ? Hud->GetOwningPlayerController() : nullptr)
		{
			const FVector Alvo = PosMarca();
			const float Dist = static_cast<float>(FVector::Dist2D(Alvo, PosJogador())) / 100.f;
			const FString Rotulo = Dist < 2.5f ? FString(TEXT("aqui")) : FString::Printf(TEXT("%d m"), FMath::RoundToInt(Dist));
			FlorUI::DestacarNoMundo(Canvas, PC, Alvo, Rotulo, FlorUI::CorSemaforo(P.Cor), Relogio);
		}
	// Cartao (desliza da esquerda quando o passo muda) e a faixa das metas embaixo.
	const float Entra = FMath::Clamp((Relogio - TrocouEm) / 0.3f, 0.f, 1.f);
	const float X0 = X - (1.f - (1.f - FMath::Square(1.f - Entra))) * (ASS_CARTAO_W * S + X);
	const FVector2D Tam = FlorUI::DesenharPasso(Canvas, P, X0, Y, Relogio);
	const float WC = FMath::Max(static_cast<float>(Tam.X), 300.f * S);
	if (Relogio < FeitoAte)
	{
		const float TamP = FlorUI::TAM_PEQUENO * S;
		const float WF = FlorUI::LarguraSelo(Canvas, TEXT("Feito!"), TamP, EFlorIcone::Check);
		FlorUI::Selo(Canvas, TEXT("Feito!"), X0 + static_cast<float>(Tam.X) - WF * 0.6f, Y - TamP * 0.6f, TamP, FlorUI::Verde, FlorUI::Branco, EFlorIcone::Check);
	}
	// No tutorial, embaixo do cartao: N pular passo e P parar (as metas do dia voltam depois).
	if (PassoTut >= ASS_TUT_BALCAO) DesenharTeclasTutorial(Canvas, X0, Y + static_cast<float>(Tam.Y) + 8.f * S, WC);
	else DesenharMetas(Canvas, X0, Y + static_cast<float>(Tam.Y) + 8.f * S, WC);
}

void AAssistente::DesenharTeclasTutorial(UCanvas* Canvas, float X, float Y, float W) const
{
	UCanvas* C = Canvas;
	const float S = FlorUI::Escala(C);
	const float TamP = FlorUI::TAM_PEQUENO * S;
	const float H = TamP * 1.5f + 10.f * S;
	FlorUI::Cartao(C, X, Y, W, H, FlorUI::ComAlfa(FlorUI::Painel, 0.75f));
	float XX = X + 10.f * S;
	const float YT = Y + 5.f * S;
	XX += FlorUI::Acao(C, TEXT("N"), TEXT("Pular passo"), XX, YT, TamP, FlorUI::Creme) + 18.f * S;
	FlorUI::Acao(C, TEXT("P"), TEXT("Parar"), XX, YT, TamP, FlorUI::Hex(TEXT("#b9c9bf")));
}

void AAssistente::DesenharFimTutorial(UCanvas* Canvas) const
{
	UCanvas* C = Canvas;
	const float S = FlorUI::Escala(C);
	const float Entra = FMath::Clamp((Relogio - TutInicio) / 0.35f, 0.f, 1.f);
	const float W = ASS_FIM_W * S, H = ASS_FIM_H * S;
	const float X = (C->ClipX - W) * 0.5f;
	const float Y = C->ClipY * 0.28f + (1.f - Entra) * 30.f * S;
	FlorUI::Cartao(C, X, Y, W, H, FlorUI::Painel, FlorUI::ComAlfa(FlorUI::Amarelo, 0.6f), 18.f);
	const float CX = X + W * 0.5f;
	float YY = Y + 24.f * S;
	FlorUI::Icone(C, EFlorIcone::Estrela, CX, YY + 28.f * S, 58.f * S);
	YY += 64.f * S;
	const float TamT = 34.f * S, Tam = FlorUI::TAM_TEXTO * S, TamP = FlorUI::TAM_PEQUENO * S;
	FlorUI::Texto(C, TEXT("Pronto! Agora a loja e sua"), CX, YY, TamT, FlorUI::Creme, EFlorAlinha::Centro, true);
	YY += TamT * 1.5f;
	FlorUI::Texto(C, TEXT("O cartao Proximo passo sempre mostra o que fazer."), CX, YY, Tam, FlorUI::Hex(TEXT("#cfe3d6")), EFlorAlinha::Centro, false);
	YY += Tam * 1.7f;
	if (bTutPremio)
	{
		const FString Premio = FString::Printf(TEXT("+1 estrela  %s"), *FlorUI::Reais(ASS_PREMIO_TUTORIAL, true));
		const float WS = FlorUI::LarguraSelo(C, Premio, TamP, EFlorIcone::Estrela);
		FlorUI::Selo(C, Premio, CX - WS * 0.5f, YY, TamP, FlorUI::Verde, FlorUI::Branco, EFlorIcone::Estrela);
	}
	const float WA = FMath::Max(TamP * 1.5f, FlorUI::Largura(C, TEXT("I"), TamP) + TamP * 0.9f) + TamP * 0.4f
		+ FlorUI::Largura(C, TEXT("Ajuda quando precisar"), TamP);
	FlorUI::Acao(C, TEXT("I"), TEXT("Ajuda quando precisar"), CX - WA * 0.5f, Y + H - TamP * 1.5f - 18.f * S, TamP, FlorUI::Creme);
}

void AAssistente::DesenharMetas(UCanvas* Canvas, float X, float Y, float W) const
{
	// Faixa pequena: estrelas das 3 metas do dia, a proxima meta com o progresso e o total de estrelas.
	UCanvas* C = Canvas;
	const float S = FlorUI::Escala(C);
	const float TamP = FlorUI::TAM_PEQUENO * S;
	const float H = TamP * 1.5f + 10.f * S;
	FlorUI::Cartao(C, X, Y, W, H, FlorUI::ComAlfa(FlorUI::Painel, 0.75f));
	const float YT = Y + (H - TamP) * 0.5f - 1.f * S;
	float XX = X + 10.f * S;
	int32 Primeira = INDEX_NONE;
	for (int32 k = 0; k < 3; k++)
	{
		FlorUI::Icone(C, EFlorIcone::Estrela, XX + TamP * 0.6f, Y + H * 0.5f, TamP * 1.2f,
			Metas[k].bCumprida ? FLinearColor::White : FLinearColor(1.f, 1.f, 1.f, 0.5f));
		XX += TamP * 1.25f;
		if (!Metas[k].bCumprida && Primeira == INDEX_NONE) Primeira = k;
	}
	XX += 6.f * S;
	// Total de estrelas na direita.
	const FString TxtEst = FString::FromInt(Estrelas);
	const float WEst = TamP * 1.3f + TamP * 0.25f + FlorUI::Largura(C, TxtEst, TamP * 0.9f);
	const float XE = X + W - 10.f * S - WEst;
	FlorUI::Valor(C, EFlorIcone::Estrela, TxtEst, XE, Y + (H - TamP * 1.17f) * 0.5f, TamP * 0.9f, FlorUI::Amarelo);
	if (Primeira == INDEX_NONE)
	{
		FlorUI::Texto(C, FlorUI::Caber(C, TEXT("Metas de hoje completas!"), TamP, XE - XX - 8.f * S), XX, YT, TamP, FlorUI::VerdeClaro, EFlorAlinha::Esquerda, false);
		return;
	}
	const FAssMeta& Meta = Metas[Primeira];
	const FString Prog = Meta.Tipo == 2 ? FString::Printf(TEXT("%s/%s"), *FlorUI::ReaisCurto(static_cast<float>(Meta.Feito)), *FlorUI::ReaisCurto(static_cast<float>(Meta.Alvo)))
		: FString::Printf(TEXT("%d/%d"), FMath::Min(Meta.Feito, Meta.Alvo), Meta.Alvo);
	const float WP = FlorUI::Largura(C, Prog, TamP);
	FlorUI::Texto(C, Prog, XE - 10.f * S - WP, YT, TamP, FlorUI::Amarelo, EFlorAlinha::Esquerda, false);
	FlorUI::Texto(C, FlorUI::Caber(C, TextoMeta(Meta), TamP, XE - 20.f * S - WP - XX), XX, YT, TamP, FlorUI::Creme, EFlorAlinha::Esquerda, false);
}

void AAssistente::DesenharAjuda(UCanvas* Canvas, float X, float Y)
{
	UCanvas* C = Canvas;
	const float S = FlorUI::Escala(C);
	const float W = ASS_AJUDA_W * S, Pad = ASS_PAD * S;
	const float TamT = FlorUI::TAM_TEXTO * S, TamP = FlorUI::TAM_PEQUENO * S;
	const float Passo = TamT * 1.75f;
	const float H = Pad + TamT * 1.6f + 5.f * Passo + 10.f * S + TamP * 1.4f + 3.f * TamP * 1.55f + Pad;
	FlorUI::Cartao(C, X, Y, W, H, FlorUI::Painel, FlorUI::ComAlfa(FlorUI::VerdeClaro, 0.45f));
	float YY = Y + Pad;
	FlorUI::Icone(C, EFlorIcone::Info, X + Pad + TamT * 0.6f, YY + TamT * 0.6f, TamT * 1.3f);
	FlorUI::Texto(C, TEXT("Ajuda"), X + Pad + TamT * 1.6f, YY, FlorUI::TAM_TITULO * S, FlorUI::Creme);
	const float WF = FlorUI::Largura(C, TEXT("Fechar"), TamP) + TamP * 2.0f;
	FlorUI::Acao(C, TEXT("I"), TEXT("Fechar"), X + W - Pad - WF, YY + 2.f * S, TamP, FlorUI::Hex(TEXT("#b9c9bf")));
	YY += TamT * 1.6f;
	struct FAssLinhaAjuda { const TCHAR* Tecla; FString Texto; FString Selo; FLinearColor CorSelo; };
	// P: parar / continuar (do passo onde parou) / ver de novo o passo a passo; U: ver a apresentacao.
	const bool bPausado = M->TutorialEstado == ASS_TUT_PAUSADO;
	const FString TxtTut = PassoTut >= 0 ? FString(TEXT("Parar o passo a passo"))
		: (bPausado ? FString(TEXT("Continuar o passo a passo"))
		: (M->TutorialEstado == ASS_TUT_FEITO ? FString(TEXT("Ver o passo a passo de novo")) : FString(TEXT("Comecar o passo a passo"))));
	const FString SeloTut = bPausado && PassoTut < 0 ? FString::Printf(TEXT("%d/%d"), FMath::Clamp(M->TutorialPasso, 1, ASS_TUT_PASSOS), ASS_TUT_PASSOS) : FString();
	const FAssLinhaAjuda Itens[5] = {
		{ TEXT("G"), FString(TEXT("Fazer o atalho do cartao")), FString(), FlorUI::Verde },
		{ TEXT("M"), FString(TEXT("Modo facil")), bModoFacil ? FString(TEXT("LIGADO")) : FString(TEXT("DESLIGADO")), bModoFacil ? FlorUI::Verde : FlorUI::Cinza },
		{ TEXT("P"), TxtTut, SeloTut, FlorUI::Laranja },
		{ TEXT("U"), FString(TEXT("Ver a apresentacao do jogo")), FString(), FlorUI::Verde },
		{ TEXT("O"), FString(TEXT("Esconder o cartao de dicas")), FString(), FlorUI::Verde },
	};
	for (const FAssLinhaAjuda& It : Itens)
	{
		const float WA = FlorUI::Acao(C, It.Tecla, It.Texto, X + Pad, YY + (Passo - TamT * 1.5f) * 0.5f, TamT, FlorUI::Creme);
		if (!It.Selo.IsEmpty())
			FlorUI::Selo(C, It.Selo, X + Pad + WA + 10.f * S, YY + (Passo - TamP * 1.5f) * 0.5f, TamP, It.CorSelo, FlorUI::Branco);
		YY += Passo;
	}
	FlorUI::Retangulo(C, X + Pad, YY + 4.f * S, W - 2.f * Pad, 1.f * S, FLinearColor(1.f, 1.f, 1.f, 0.12f));
	YY += 10.f * S;
	FlorUI::Texto(C, TEXT("Metas de hoje"), X + Pad, YY, TamP, FlorUI::VerdeClaro, EFlorAlinha::Esquerda, false);
	const FString TxtEst = FString::Printf(TEXT("%d estrelas"), Estrelas);
	const float WE = FlorUI::Largura(C, TxtEst, TamP) + TamP * 1.6f;
	FlorUI::Valor(C, EFlorIcone::Estrela, TxtEst, X + W - Pad - WE, YY - 3.f * S, TamP, FlorUI::Amarelo);
	YY += TamP * 1.4f;
	for (int32 k = 0; k < 3; k++)
	{
		const FAssMeta& Meta = Metas[k];
		FlorUI::Icone(C, Meta.bCumprida ? EFlorIcone::Check : EFlorIcone::Estrela, X + Pad + TamP * 0.6f, YY + TamP * 0.6f, TamP * 1.2f,
			Meta.bCumprida ? FLinearColor::White : FLinearColor(1.f, 1.f, 1.f, 0.45f));
		FlorUI::Texto(C, TextoMeta(Meta), X + Pad + TamP * 1.6f, YY, TamP, Meta.bCumprida ? FlorUI::VerdeClaro : FlorUI::Creme, EFlorAlinha::Esquerda, false);
		const FString Prog = Meta.bCumprida ? FlorUI::Reais(ASS_PREMIO_META, true) : (Meta.Tipo == 2
			? FString::Printf(TEXT("%s/%s"), *FlorUI::ReaisCurto(static_cast<float>(Meta.Feito)), *FlorUI::ReaisCurto(static_cast<float>(Meta.Alvo)))
			: FString::Printf(TEXT("%d/%d"), FMath::Min(Meta.Feito, Meta.Alvo), Meta.Alvo));
		FlorUI::Texto(C, Prog, X + W - Pad, YY, TamP, Meta.bCumprida ? FlorUI::VerdeClaro : FlorUI::Amarelo, EFlorAlinha::Direita, false);
		YY += TamP * 1.55f;
	}
}
