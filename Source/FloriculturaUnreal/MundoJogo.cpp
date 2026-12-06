// Regras do jogo (portadas da versao Unity): relogio, plantas, irrigacao, colheita, vitrines, clientes,
// caixa, atendente, economia e save. A montagem do cenario fica em MundoFlor.cpp.
#include "MundoFlor.h"
#include "Cliente.h"
#include "JogadorFP.h"
#include "FlorSave.h"
#include "FlorEspecies.h"
#include "Loja.h"
#include "Agua.h"
#include "Buques.h"
#include "Clientela.h"
#include "BuqueCatalogo.h"
#include "Estufas.h"
#include "Encanamentos.h"
#include "Gestao.h"
#include "FlorUI.h"
#include "MuralLoja.h"
#include "PainelEstufas.h"
#include "Assistente.h"
#include "Banheiro.h"
#include "Precos.h"
#include "Lixeira.h"
#include "Apresentacao.h"
#include "Crescimento.h"
#include "Carrinho.h"
#include "IrrigacaoManual.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

namespace
{

	constexpr float IMPOSTO = 0.06f, CARTAO = 0.03f, AGUA_REDE = 0.08f;
	constexpr float ALUGUEL_TERRENO = 600.f, ALUGUEL_LOJA = 900.f, ENERGIA_DIA = 18.f;
	constexpr float DIARIA_ATENDENTE = 1936.f * 1.7f / 26.f;
	constexpr int32 DIAS_POR_ESTACAO = 28, DIAS_POR_ANO = 112;
	constexpr int32 MAX_CLIENTES = 6;
	const TCHAR* SLOT_SAVE = TEXT("floricultura");

	const FEspecieFlor& DadosEsp(int32 I)
	{
		const TArray<FEspecieFlor>& C = CatalogoEspecies();
		return C[FMath::Clamp(I, 0, C.Num() - 1)];
	}

	/** 365 dias reais viram 112 dias de jogo (regra 02). */
	int32 DiasCiclo(const FEspecieFlor& E) { return FMath::Max(3, FMath::CeilToInt(E.CicloDias / (365.f / DIAS_POR_ANO))); }

	float MultEstagio(const FString& E)
	{
		if (E == TEXT("florida")) return 1.f;
		if (E == TEXT("botao")) return 0.7f;
		if (E == TEXT("passada")) return 0.25f;
		if (E == TEXT("vegetativo")) return 0.3f;
		if (E == TEXT("muda")) return 0.15f;
		return 0.f;
	}

	float MultQualidade(const FString& Q) { return Q == TEXT("A") ? 1.3f : (Q == TEXT("B") ? 1.f : 0.6f); }

}

// ======================= utilitarios =======================

FString AMundoFlor::Reais(float Valor)
{
	FString T = FString::Printf(TEXT("R$ %.2f"), FMath::Abs(Valor)).Replace(TEXT("."), TEXT(","));
	return Valor < 0.f ? TEXT("-") + T : T;
}

int32 AMundoFlor::IndiceEspecie(const FString& Id) const
{
	const TArray<FEspecieFlor>& C = CatalogoEspecies();
	for (int32 i = 0; i < C.Num(); i++)
		if (Id == C[i].Id) return i;
	return INDEX_NONE;
}

int32 AMundoFlor::DiasCicloEspecie(int32 Esp) const
{
	return DiasCiclo(DadosEsp(Esp));
}

FString AMundoFlor::Estacao() const
{
	static const TCHAR* NOMES[] = { TEXT("Primavera"), TEXT("Verao"), TEXT("Outono"), TEXT("Inverno") };
	const int32 DiaAno = (DiaJogo() - 1) % DIAS_POR_ANO;
	return NOMES[DiaAno / DIAS_POR_ESTACAO];
}

void AMundoFlor::Avisar(const FString& Texto)
{
	UE_LOG(LogTemp, Display, TEXT("Floricultura: %s"), *Texto);
	const float Agora = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	// Toast (FlorHUD): o mesmo aviso de novo so renova o tempo, nao empilha.
	for (int32 i = Avisos.Num() - 1; i >= 0; i--)
		if (Avisos[i].Key == Texto) Avisos.RemoveAt(i);
	Avisos.Add(TPair<FString, float>(Texto, Agora + 6.f));
	while (Avisos.Num() > 5) Avisos.RemoveAt(0);
}

void AMundoFlor::Registrar(float Valor)
{
	Saldo += Valor;
}

bool AMundoFlor::PodeCobrar(float Valor, const FString& Motivo)
{
	// Modo facil (Assistente.cpp): gasto que come a reserva das contas de amanha so passa se repetido em 10 s.
	if (Assistente && !Assistente->ConfirmarGasto(Valor, Motivo))
	{
		if (Gestao) Gestao->CancelarProximo();
		return false;
	}
	if (Valor > Saldo)
	{
		Avisar(FlorUI::Aviso(EFlorIcone::Alerta, FString::Printf(TEXT("Saldo insuficiente: %s (%s)"), *Motivo, *Reais(Valor))));
		if (Gestao) Gestao->CancelarProximo();
		return false;
	}
	Saldo -= Valor;
	if (Gestao) Gestao->AoPagar(Valor, Motivo);   // livro caixa (categoria pelo ProximoComo ou pelo motivo)
	return true;
}

AJogadorFP* AMundoFlor::Jogador() const
{
	return Cast<AJogadorFP>(UGameplayStatics::GetPlayerPawn(this, 0));
}

// ======================= regras da planta =======================

FString AMundoFlor::Estagio(const FVaso& V) const
{
	const FEspecieFlor& E = DadosEsp(V.Esp);
	if (V.bMorta) return TEXT("morta");
	if (V.Progresso < 0.25f) return TEXT("muda");
	if (E.bFolhagem) return V.Progresso < 1.f ? TEXT("vegetativo") : TEXT("florida");
	if (V.Progresso < 0.7f) return TEXT("vegetativo");
	if (V.Progresso < 1.f) return TEXT("botao");
	return V.HorasFlorida > E.DiasFlorida * 24.f ? TEXT("passada") : TEXT("florida");
}

FString AMundoFlor::NomeEstagio(const FVaso& V) const
{
	const FString E = Estagio(V);
	if (DadosEsp(V.Esp).bFolhagem && E == TEXT("florida")) return TEXT("Pronta");
	if (E == TEXT("muda")) return TEXT("Muda");
	if (E == TEXT("vegetativo")) return TEXT("Vegetativo");
	if (E == TEXT("botao")) return TEXT("Em botao");
	if (E == TEXT("florida")) return TEXT("Florida");
	if (E == TEXT("passada")) return TEXT("Passada");
	return TEXT("Morta");
}

bool AMundoFlor::Vendavel(const FVaso& V) const
{
	const FString E = Estagio(V);
	return E == TEXT("florida") || E == TEXT("botao") || E == TEXT("passada");
}

FString AMundoFlor::Qualidade(const FVaso& V) const
{
	const float Media = V.QualN > 0 ? V.QualSoma / V.QualN : 0.75f;
	const float M = Media * (0.5f + 0.5f * V.Saude);
	return M > 0.85f ? TEXT("A") : (M >= 0.6f ? TEXT("B") : TEXT("C"));
}

float AMundoFlor::Preco(const FVaso& V) const
{
	// Preco base do jogador (tabela de precos, agente PRECOS) x estagio x qualidade.
	const float Base = Precos ? Precos->PrecoVaso(V.Esp) : DadosEsp(V.Esp).PrecoBase;
	const float P = Base * MultEstagio(Estagio(V)) * MultQualidade(Qualidade(V));
	return FMath::RoundToFloat(P * 100.f) / 100.f;
}

float AMundoFlor::Murcha(const FVaso& V) const
{
	if (V.bMorta) return 1.f;
	const FEspecieFlor& E = DadosEsp(V.Esp);
	const float Seca = V.Agua < E.AguaMin ? (E.AguaMin - V.Agua) / FMath::Max(0.05f, E.AguaMin) : 0.f;
	float M = FMath::Max(Seca * 0.9f, (1.f - V.Saude) * 0.8f);
	if (Estagio(V) == TEXT("passada")) M = FMath::Max(M, 0.35f);
	return FMath::Clamp(M, 0.f, 1.f);
}

float AMundoFlor::EscalaEstagio(const FVaso& V) const
{
	const float P = V.Progresso;
	if (V.bMorta) return 0.85f;
	if (DadosEsp(V.Esp).bFolhagem) return 0.3f + 0.7f * FMath::Clamp(P, 0.f, 1.f);
	if (P < 0.25f) return 0.3f + P / 0.25f * 0.2f;
	if (P < 0.7f) return 0.5f + (P - 0.25f) / 0.45f * 0.35f;
	if (P < 1.f) return 0.85f + (P - 0.7f) / 0.3f * 0.15f;
	return 1.f;
}

FString AMundoFlor::DescreverVaso(const FVaso& V) const
{
	const FEspecieFlor& E = DadosEsp(V.Esp);
	FString T = FString::Printf(TEXT("%s  |  %s  |  Agua %d%%  |  Saude %d%%  |  Qualidade %s"),
		E.Nome, *NomeEstagio(V), FMath::RoundToInt(V.Agua * 100.f), FMath::RoundToInt(V.Saude * 100.f), *Qualidade(V));
	if (V.bMorta) return T;
	if (Vendavel(V)) T += TEXT("  |  ") + Reais(Preco(V));
	else
	{
		const int32 Dias = FMath::CeilToInt((1.f - V.Progresso) * DiasCiclo(E));
		T += FString::Printf(TEXT("  |  pronta em ~%d dias"), FMath::Max(1, Dias));
	}
	if (V.Agua < E.AguaMin) T += TEXT("  |  COM SEDE");
	else if (V.Agua > E.AguaMax) T += TEXT("  |  encharcada");
	return T;
}

void AMundoFlor::MontarCartaoVaso(const FVaso& V, FFlorCartao& C) const
{
	// Jogador leigo (agente UI): primeiro o que fazer agora (faixa semaforo), depois selos e barras sem numero.
	// A informacao e a mesma do DescreverVaso, em palavras simples.
	const FEspecieFlor& E = DadosEsp(V.Esp);
	C.Titulo(E.bFolhagem ? EFlorIcone::Folha : EFlorIcone::Flor, E.Nome);
	const FString Est = Estagio(V);
	const bool bSede = !V.bMorta && V.Agua < E.AguaMin;
	const bool bEncharcada = !V.bMorta && V.Agua > E.AguaMax;
	const float Mu = Murcha(V);
	const int32 Dias = FMath::Max(1, FMath::CeilToInt((1.f - V.Progresso) * DiasCiclo(E)));
	// Temporizador (Crescimento.cpp, agente CULTIVO/UI): tempos de jogo pelas regras reais (agua, irrigacao, hora do dia).
	FCresPrevisao Prev;
	const bool bPrev = Crescimento && Crescimento->Prever(V, Prev);
	if (V.bMorta) C.Passo(EFlorSemaforo::Urgente, TEXT("Morreu: jogue fora"), EFlorIcone::Lixeira);
	else if (bSede) C.Passo(EFlorSemaforo::Urgente, bPrev && Prev.bParada ? TEXT("Parada: regue agora") : TEXT("Com sede: regue agora"), EFlorIcone::Gota);
	else if (Est == TEXT("passada") || Mu > 0.4f) C.Passo(EFlorSemaforo::Atencao, TEXT("Murchando: venda logo"), EFlorIcone::Carrinho);
	else if (bEncharcada) C.Passo(EFlorSemaforo::Atencao, TEXT("Agua demais: nao regue"), EFlorIcone::Gota);
	else if (Vendavel(V) && V.Onde == EOndeVaso::Vitrine) C.Passo(EFlorSemaforo::Bom, TEXT("Na vitrine, pronta para vender"), EFlorIcone::Carrinho);
	else if (Vendavel(V)) C.Passo(EFlorSemaforo::Bom, TEXT("Pronta! Leve para a vitrine"), EFlorIcone::Vaso);
	else if (bPrev && Prev.bPrevisaoIdeal && Prev.MinSede > 0)
		C.Passo(EFlorSemaforo::Atencao, FString::Printf(TEXT("Regue em %s: pronta em %s"), *ACrescimento::TextoTempo(Prev.MinSede), *ACrescimento::TextoTempo(Prev.MinPronta)), EFlorIcone::Regador);
	else if (bPrev) C.Passo(EFlorSemaforo::Bom, FString::Printf(TEXT("Aguarde: pronta em %s"), *ACrescimento::TextoTempo(Prev.MinPronta)), EFlorIcone::Relogio);
	else C.Passo(EFlorSemaforo::Bom, FString::Printf(TEXT("Crescendo: pronta em %d %s"), Dias, Dias > 1 ? TEXT("dias") : TEXT("dia")), EFlorIcone::Muda);
	if (V.bMorta) return;
	const FLinearColor CorEst = Est == TEXT("florida") ? FlorUI::Rosa : (Est == TEXT("passada") ? FlorUI::Laranja : (Est == TEXT("botao") ? FlorUI::Roxo : FlorUI::Verde));
	C.Selo(NomeEstagio(V).ToUpper(), CorEst);
	const FString Q = Qualidade(V);
	C.Selo(Q == TEXT("A") ? TEXT("OTIMA") : (Q == TEXT("B") ? TEXT("BOA") : TEXT("FRACA")), Q == TEXT("A") ? FlorUI::Verde : (Q == TEXT("B") ? FlorUI::Laranja : FlorUI::Vermelho), EFlorIcone::Estrela);
	if (bPrev && (Prev.Estagio == ECresEstagio::Muda || Prev.Estagio == ECresEstagio::Vegetativo || Prev.Estagio == ECresEstagio::Botao))
	{
		// Barra do estagio atual (enche ate o proximo), quando a flor abre e quanto isso leva em tempo real.
		const bool bMuda = Prev.Estagio == ECresEstagio::Muda, bBotao = Prev.Estagio == ECresEstagio::Botao;
		C.Barra(bMuda ? EFlorIcone::Muda : (bBotao ? EFlorIcone::Flor : EFlorIcone::Folha), bMuda ? TEXT("Muda") : (bBotao ? TEXT("Botao") : TEXT("Crescendo")),
			Prev.FracaoEstagio, bBotao ? FlorUI::Roxo : (bMuda ? FlorUI::VerdeClaro : FlorUI::Verde));
		if (!E.bFolhagem && Prev.MinFlorida > 0)
			C.Valor(EFlorIcone::Flor, FString::Printf(TEXT("Flor em %s%s"), *ACrescimento::TextoTempo(Prev.MinFlorida), bBotao ? TEXT(": vale mais") : TEXT("")), FlorUI::Rosa);
		const FString TempoReal = Crescimento->TextoTempoReal(bBotao ? Prev.MinFlorida : Prev.MinPronta);
		if (!TempoReal.IsEmpty()) C.Valor(EFlorIcone::Velocidade, TempoReal, FlorUI::Cinza);
	}
	else if (bPrev && Prev.MinPassada > 0) C.Valor(EFlorIcone::Relogio, FString::Printf(TEXT("Murcha em %s"), *ACrescimento::TextoTempo(Prev.MinPassada)), FlorUI::Laranja);
	else if (!bPrev) C.Barra(EFlorIcone::Muda, TEXT("Cresce"), FMath::Clamp(V.Progresso, 0.f, 1.f), FlorUI::VerdeClaro);
	C.Barra(EFlorIcone::Gota, TEXT("Agua"), V.Agua, bSede ? FlorUI::Vermelho : (bEncharcada ? FlorUI::Roxo : FlorUI::Azul));
	C.Barra(EFlorIcone::Coracao, TEXT("Saude"), V.Saude);
	if (Mu > 0.05f) C.Barra(EFlorIcone::Lixeira, TEXT("Murcha"), Mu, FlorUI::Coral);
	if (Vendavel(V)) C.Valor(EFlorIcone::Moeda, Reais(Preco(V)), FlorUI::Amarelo);
}

// ======================= vasos e instancias =======================

FTransform AMundoFlor::TransformDoSlot(const FVaso& V) const
{
	if (!Slots.IsValidIndex(V.Slot) || V.Onde == EOndeVaso::Jogador || V.Onde == EOndeVaso::Cliente || V.Onde == EOndeVaso::Fora)
		return FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -5000.f), FVector(0.001f));
	const FSlot& S = Slots[V.Slot];
	// Muda/crescendo: a planta sobe ate a terra do vaso cheio (PotesMuda.cpp; o vasinho encolhido da malha fica dentro dele).
	return FTransform(FRotator(0.f, S.Yaw, 0.f), S.Pos + FVector(0.f, 0.f, AlturaMuda(V)), FVector(S.Escala * EscalaEstagio(V)));
}

int32 AMundoFlor::NovoVaso(int32 EspIdx, int32 SlotIdx, float Progresso)
{
	FVaso V;
	V.Esp = EspIdx;
	V.Slot = SlotIdx;
	V.Progresso = Progresso;
	V.Onde = Slots.IsValidIndex(SlotIdx) && Modulos.IsValidIndex(Slots[SlotIdx].Modulo) && Modulos[Slots[SlotIdx].Modulo].bVitrine ? EOndeVaso::Vitrine : EOndeVaso::Bancada;
	// Variante de cor fixa por lugar (a/b), para o save reproduzir o mesmo visual.
	const FString Base = DadosEsp(EspIdx).Id;
	FRandomStream R(SlotIdx * 31 + EspIdx * 7 + 3);
	UStaticMesh* M = MalhaPlanta(Base + (R.FRand() < 0.5f ? TEXT("_a") : TEXT("_b")));
	if (!M) M = MalhaPlanta(Base + TEXT("_a"));
	if (M)
	{
		UInstancedStaticMeshComponent* G = Grupo(M, nullptr, TEXT("planta"), false, true, true);
		if (G->NumCustomDataFloats < 2) G->SetNumCustomDataFloats(2);   // 0 murcha, 1 molhado
		V.Grupo = G;
		TArray<int32>* Livres = InstLivres.Find(G);
		if (Livres && Livres->Num() > 0) V.Inst = Livres->Pop();
		else V.Inst = G->AddInstance(TransformDoSlot(V));
	}
	else PlantasSemMalha++;
	int32 Id;
	if (VasosLivres.Num() > 0)
	{
		Id = VasosLivres.Pop();
		Vasos[Id] = V;
	}
	else Id = Vasos.Add(V);
	if (Slots.IsValidIndex(SlotIdx)) Slots[SlotIdx].Vaso = Id;
	AtualizarVisual(Id);
	return Id;
}

void AMundoFlor::AtualizarVisual(int32 Id)
{
	if (!Vasos.IsValidIndex(Id)) return;
	FVaso& V = Vasos[Id];
	if (!V.Grupo || V.Inst == INDEX_NONE) return;
	V.Grupo->UpdateInstanceTransform(V.Inst, TransformDoSlot(V), false, false, true);
	V.Grupo->SetCustomDataValue(V.Inst, 0, Murcha(V), false);
	V.Grupo->SetCustomDataValue(V.Inst, 1, V.Molhado, false);
	AtualizarPote(Id);   // vaso cheio da muda (PotesMuda.cpp)
}

void AMundoFlor::MostrarVaso(int32 Id)
{
	AtualizarVisual(Id);
	if (Vasos.IsValidIndex(Id) && Vasos[Id].Grupo) Vasos[Id].Grupo->MarkRenderStateDirty();
}

void AMundoFlor::SoltarInstancia(FVaso& V)
{
	if (!V.Grupo || V.Inst == INDEX_NONE) return;
	V.Grupo->UpdateInstanceTransform(V.Inst, FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -5000.f), FVector(0.001f)), false, true, true);
	InstLivres.FindOrAdd(V.Grupo).Add(V.Inst);
	V.Grupo = nullptr;
	V.Inst = INDEX_NONE;
}

void AMundoFlor::LiberarVaso(int32 Id)
{
	if (!Vasos.IsValidIndex(Id)) return;
	FVaso& V = Vasos[Id];
	if (V.Onde == EOndeVaso::Carrinho && Carrinhos) Carrinhos->AoLiberarVaso(Id);   // vendido ou jogado fora do carrinho
	if (Slots.IsValidIndex(V.Slot) && Slots[V.Slot].Vaso == Id) Slots[V.Slot].Vaso = INDEX_NONE;
	SoltarInstancia(V);
	V.Onde = EOndeVaso::Fora;
	V.Slot = INDEX_NONE;
	V.bReservado = false;
	AtualizarPote(Id);   // solta o vaso cheio da muda (PotesMuda.cpp)
	VasosLivres.Add(Id);
	if (VasoNaMao == Id) VasoNaMao = INDEX_NONE;
}

// ======================= inicio, save e estado inicial =======================

void AMundoFlor::IniciarJogo()
{
	// Livro caixa, desperdicios, agua e luz (agente GESTAO): antes do Carregar, que le o save dele.
	if (!Gestao)
	{
		Gestao = NewObject<UGestao>(this);
		Gestao->Iniciar(this);
	}
	// Tabela de precos do jogador (agente PRECOS): antes do Carregar (le o save) e depois da Loja (etiquetas nas vitrines).
	if (!Precos && GetWorld())
	{
		FActorSpawnParameters PPr;
		PPr.Owner = this;
		Precos = GetWorld()->SpawnActor<APrecos>(APrecos::StaticClass(), FTransform::Identity, PPr);
		if (Precos) Precos->Montar(this);
	}
	// Carrinhos de flores (agente LOGISTICA): antes do Carregar, que poe os vasos de volta nas prateleiras deles.
	if (!Carrinhos && GetWorld())
	{
		FActorSpawnParameters PCar;
		PCar.Owner = this;
		Carrinhos = GetWorld()->SpawnActor<ACarrinhos>(ACarrinhos::StaticClass(), FTransform::Identity, PCar);
		if (Carrinhos) Carrinhos->Montar(this);
	}
	if (Carregar()) Avisar(FlorUI::Aviso(EFlorIcone::Check, FString::Printf(TEXT("Jogo carregado: dia %d"), DiaJogo())));
	else
	{
		Popular();
		Avisar(FlorUI::Aviso(EFlorIcone::Flor, TEXT("Bem-vindo! Leve vasos floridos da estufa para as vitrines")));
		// Jogo novo (agente ONBOARDING): a apresentacao toca e pergunta do passo a passo; o 1o dia ainda nao foi arrumado.
		bJogoNovo = true;
		bIntroVista = false;
		TutorialEstado = 0;
		TutorialPasso = 0;
		bTutorialPreparado = false;
	}
	for (auto& Par : Grupos)
		if (Par.Value) Par.Value->MarkRenderStateDirty();
	// Clientes, fila do caixa e ajudante de atendimento (Clientela.cpp, agente NPC).
	if (!Clientela && GetWorld())
	{
		FActorSpawnParameters PC;
		PC.Owner = this;
		Clientela = GetWorld()->SpawnActor<AClientela>(AClientela::StaticClass(), FTransform::Identity, PC);
		if (Clientela) Clientela->Montar(this);
	}
	// Mural da loja (agente UI): o que tem, o que falta, encomendas, buques e o resumo do dia.
	if (!Mural && GetWorld())
	{
		FActorSpawnParameters PM;
		PM.Owner = this;
		Mural = GetWorld()->SpawnActor<AMuralLoja>(AMuralLoja::StaticClass(), FTransform::Identity, PM);
		if (Mural) Mural->Montar(this);
	}
	// Temporizador de crescimento (Crescimento.cpp, agente CULTIVO/UI): depois do Carregar e antes do painel (que le a previsao).
	if (!Crescimento && GetWorld())
	{
		FActorSpawnParameters PCr;
		PCr.Owner = this;
		Crescimento = GetWorld()->SpawnActor<ACrescimento>(ACrescimento::StaticClass(), FTransform::Identity, PCr);
		if (Crescimento) Crescimento->Montar(this);
	}
	// Painel das estufas do lado de fora (PainelEstufas.cpp, agente ESTUFAS-PAINEL): depois do Carregar (lotes ja construidos).
	if (!PainelEstufas && GetWorld())
	{
		FActorSpawnParameters PP;
		PP.Owner = this;
		PainelEstufas = GetWorld()->SpawnActor<APainelEstufas>(APainelEstufas::StaticClass(), FTransform::Identity, PP);
		if (PainelEstufas) PainelEstufas->Montar(this);
	}
	// Irrigacao manual (agente IRRIGACAO MANUAL): registro em cada fileira e quadro REGAR TUDO na porta de cada estufa.
	// Depois do Carregar (lotes do save ja construidos; os comprados depois aparecem sozinhos) e antes do assistente.
	if (!IrrigacaoManual && GetWorld())
	{
		FActorSpawnParameters PIm;
		PIm.Owner = this;
		IrrigacaoManual = GetWorld()->SpawnActor<AIrrigacaoManual>(AIrrigacaoManual::StaticClass(), FTransform::Identity, PIm);
		if (IrrigacaoManual) IrrigacaoManual->Montar(this);
	}
	// Lixeiras de compostagem (agente DESCARTE): loja, deposito e saida das estufas. Antes do assistente (ele aponta para elas).
	if (!Lixeira && GetWorld())
	{
		FActorSpawnParameters PL;
		PL.Owner = this;
		Lixeira = GetWorld()->SpawnActor<ALixeira>(ALixeira::StaticClass(), FTransform::Identity, PL);
		if (Lixeira) Lixeira->Montar(this);
	}
	// Assistente do jogador (agente FACILITACAO): por ultimo, ja com Clientela, Mural, Painel e o save carregado.
	if (!Assistente && GetWorld())
	{
		FActorSpawnParameters PA;
		PA.Owner = this;
		Assistente = GetWorld()->SpawnActor<AAssistente>(AAssistente::StaticClass(), FTransform::Identity, PA);
		if (Assistente) Assistente->Montar(this);
	}
	if (bAtendente)
	{
		bAtendente = false;
		TrocarAtendente();
	}
	// Apresentacao (agente ONBOARDING): por ultimo (le o assistente e o ajudante ja no caixa). Jogo novo: toca sozinha.
	if (!Apresentacao && GetWorld())
	{
		FActorSpawnParameters PAp;
		PAp.Owner = this;
		Apresentacao = GetWorld()->SpawnActor<AApresentacao>(AApresentacao::StaticClass(), FTransform::Identity, PAp);
		if (Apresentacao) Apresentacao->Montar(this);
	}
}

void AMundoFlor::Popular()
{
	// Jogo novo ja comeca com o ajudante no caixa (H dispensa ou contrata de novo).
	bAtendente = true;
	// Jogo "virado": estufa cheia em varios estagios, vitrines abastecidas, irrigacao ligada.
	FRandomStream R(2026);
	// Camara fria e deposito comecam com um pacote de cada material de buque.
	for (const FItemBuque& It : CatalogoBuque()) EstoqueBuque.Add(It.Id, It.Pacote);
	for (int32 s = 0; s < Slots.Num(); s++)
	{
		const bool bVitrine = Modulos.IsValidIndex(Slots[s].Modulo) && Modulos[Slots[s].Modulo].bVitrine;
		if (!bVitrine && R.FRand() < 0.06f) continue;   // alguns furos vazios para replantar
		const int32 Id = NovoVaso(Slots[s].EspPadrao, s, bVitrine ? 1.f : R.FRandRange(0.4f, 1.f));
		FVaso& V = Vasos[Id];
		V.Agua = R.FRandRange(0.5f, 0.75f);
		V.QualN = 24;
		V.QualSoma = R.FRandRange(0.78f, 0.98f) * V.QualN;
		if (V.Progresso >= 1.f) V.HorasFlorida = R.RandRange(0, 60);
		AtualizarVisual(Id);
	}
}

void AMundoFlor::Salvar(bool bAvisar)
{
	UFlorSave* S = Cast<UFlorSave>(UGameplayStatics::CreateSaveGameObject(UFlorSave::StaticClass()));
	if (!S) return;
	S->NumSlots = Slots.Num();
	S->MinutoTotal = MinutoTotal;
	S->Saldo = Saldo;
	S->Reputacao = Reputacao;
	S->Xp = Xp;
	S->bIrrigacaoAuto = bIrrigacaoAuto;
	S->IrrigacaoEstufas = IrrigEstufa;
	S->bAtendente = bAtendente;
	S->EstoqueBuque = EstoqueBuque;
	// Apresentacao e passo a passo (agente ONBOARDING).
	S->bIntroVista = bIntroVista;
	S->TutorialEstado = TutorialEstado;
	S->TutorialPasso = TutorialPasso;
	S->bTutorialPreparado = bTutorialPreparado;
	if (Loja) Loja->SalvarDeposito(S);
	if (Buques) Buques->Salvar(S->PedidosBuque);
	if (Gestao) Gestao->SalvarEm(S->Gestao);
	if (Precos) Precos->SalvarEm(*S);
	if (Carrinhos) Carrinhos->SalvarEm(*S);
	if (Estufas)
	{
		S->Lotes = Estufas->LotesConstruidos();
		S->TiposLotes = Estufas->TiposConstruidos();
	}
	for (int32 i = 0; i < Vasos.Num(); i++)
	{
		const FVaso& V = Vasos[i];
		if (V.Onde == EOndeVaso::Fora || V.Onde == EOndeVaso::Carrinho) continue;   // os do carrinho vao em S->Carrinhos
		FVasoSalvo VS;
		VS.Slot = V.Onde == EOndeVaso::Jogador ? INDEX_NONE : V.Slot;
		VS.Esp = V.Esp;
		VS.Progresso = V.Progresso;
		VS.Agua = V.Agua;
		VS.Saude = V.Saude;
		VS.QualSoma = V.QualSoma;
		VS.QualN = V.QualN;
		VS.HorasFlorida = V.HorasFlorida;
		VS.bMorta = V.bMorta;
		S->Vasos.Add(VS);
	}
	const bool bOk = UGameplayStatics::SaveGameToSlot(S, SLOT_SAVE, 0);
	if (bAvisar) Avisar(bOk ? FlorUI::Aviso(EFlorIcone::Check, TEXT("Jogo salvo")) : FlorUI::Aviso(EFlorIcone::Alerta, TEXT("Nao foi possivel salvar")));
}

bool AMundoFlor::Carregar()
{
	if (!UGameplayStatics::DoesSaveGameExist(SLOT_SAVE, 0)) return false;
	UFlorSave* S = Cast<UFlorSave>(UGameplayStatics::LoadGameFromSlot(SLOT_SAVE, 0));
	// Estufas construidas pelo jogador voltam primeiro (na mesma ordem), para os lugares dos vasos baterem.
	if (S && Estufas && S->Lotes.Num() > 0) Estufas->ConstruirLotesSalvos(S->Lotes, S->TiposLotes);
	if (!S || S->NumSlots != Slots.Num())
	{
		Avisar(FlorUI::Aviso(EFlorIcone::Alerta, TEXT("Save antigo (o mapa mudou): jogo novo")));
		return false;
	}
	MinutoTotal = S->MinutoTotal;
	Saldo = S->Saldo;
	Reputacao = S->Reputacao;
	Xp = S->Xp;
	bIrrigacaoAuto = S->bIrrigacaoAuto;
	IrrigEstufa = S->IrrigacaoEstufas;   // vazio (save antigo) = todas ligadas
	SincronizarIrrigacao();
	// Saves anteriores a versao 2 nao tinham o ajudante novo: ele comeca contratado (H dispensa).
	bAtendente = S->Versao < 2 ? true : S->bAtendente;
	EstoqueBuque = S->EstoqueBuque;
	// Apresentacao e passo a passo: save antigo nao tem os campos e le os padroes ("ja visto", "feito").
	bIntroVista = S->bIntroVista;
	TutorialEstado = S->TutorialEstado;
	TutorialPasso = S->TutorialPasso;
	bTutorialPreparado = S->bTutorialPreparado;
	if (Loja) Loja->CarregarDeposito(S);
	if (Buques) Buques->Carregar(S->PedidosBuque);
	if (Gestao) Gestao->CarregarDe(S->Gestao);
	if (Precos) Precos->CarregarDe(*S);
	Hora = (MinutoTotal % 1440) / 60.f;
	for (const FVasoSalvo& VS : S->Vasos)
	{
		const bool bMao = VS.Slot == INDEX_NONE;
		if (!bMao && (!Slots.IsValidIndex(VS.Slot) || Slots[VS.Slot].Vaso != INDEX_NONE)) continue;
		if (bMao && VasoNaMao != INDEX_NONE) continue;
		const int32 Id = NovoVaso(VS.Esp, VS.Slot, VS.Progresso);
		FVaso& V = Vasos[Id];
		V.Agua = VS.Agua;
		V.Saude = VS.Saude;
		V.QualSoma = VS.QualSoma;
		V.QualN = VS.QualN;
		V.HorasFlorida = VS.HorasFlorida;
		V.bMorta = VS.bMorta;
		if (bMao)
		{
			V.Onde = EOndeVaso::Jogador;
			VasoNaMao = Id;
		}
		AtualizarVisual(Id);
	}
	// Vasos nos carrinhos de flores e onde cada carrinho ficou (save antigo: nada, ficam vazios nos lugares).
	if (Carrinhos) Carrinhos->CarregarDe(*S);
	return true;
}

// ======================= relogio e simulacao =======================

void AMundoFlor::AvancarHora(float Horas)
{
	const int32 N = FMath::RoundToInt(Horas * 60.f);
	for (int32 i = 0; i < N; i++) AvancarMinuto();
	Hora = (MinutoTotal % 1440) / 60.f;
	PosicionarSol();
}

FString AMundoFlor::TextoHora() const
{
	const int32 Min = MinutoTotal % 1440;
	return FString::Printf(TEXT("Dia %d  |  %s  |  %02d:%02d"), DiaJogo(), *Estacao(), Min / 60, Min % 60);
}

void AMundoFlor::AvancarMinuto()
{
	MinutoTotal++;
	if (MinutosPulso > 0) MinutosPulso--;
	const int32 Min = MinutoTotal % 1440;
	if (Min % 60 == 0)
	{
		if (Min == 0) NovoDia();
		SimularHora();
		const int32 H = Min / 60;
		if (AlgumaIrrigacaoLigada() && (H == 7 || H == 11 || H == 15)) PulsoIrrigacao();   // irrigacao por estufa
		if (H == 6) Salvar(false);
	}
	if (Gestao) Gestao->AoMinuto();   // kWh das cargas ligadas; de hora em hora: validade das flores e plantas passadas
	// Clientes entre 8h e 18h; reputacao alta traz mais gente. A Clientela tambem traz de volta quem encomendou buque.
	if (Clientela) Clientela->AoMinuto(Min);
	else if (Min >= 8 * 60 && Min < 18 * 60 && Clientes.Num() < MAX_CLIENTES)
	{
		const float Chance = 0.035f * (0.5f + Reputacao / 100.f);
		if (FMath::FRand() < Chance) NovoCliente();
	}
}

void AMundoFlor::SimularHora()
{
	// Temperatura da estufa ao longo do dia (sombrite e cortinas seguram o pico).
	// O temporizador (Crescimento.cpp, CRES_Simular) repete estas contas e as do PulsoIrrigacao: mude la tambem.
	const float H = (MinutoTotal % 1440) / 60.f;
	const float Temp = 21.f + 6.f * FMath::Sin((H - 9.f) / 24.f * 2.f * UE_PI);
	int32 Sede = 0;
	for (int32 i = 0; i < Vasos.Num(); i++)
	{
		FVaso& V = Vasos[i];
		if (V.Onde == EOndeVaso::Fora || V.bMorta) continue;
		const FEspecieFlor& E = DadosEsp(V.Esp);
		const bool bLoja = V.Onde != EOndeVaso::Bancada;
		float Evap = 0.011f * (1.f + FMath::Max(0.f, Temp - 18.f) / 12.f);
		if (bLoja) Evap *= 0.8f;
		V.Agua = FMath::Max(0.f, V.Agua - Evap);
		// Fator agua: falta reduz em linha reta, excesso encharca e tambem prejudica.
		float FA = 1.f;
		if (V.Agua < E.AguaMin) FA = V.Agua / E.AguaMin;
		else if (V.Agua > E.AguaMax) FA = FMath::Max(0.f, 1.f - (V.Agua - E.AguaMax) / FMath::Max(0.05f, 1.f - E.AguaMax) * 0.8f);
		const float FL = bLoja ? 0.75f : 0.92f;
		const float FT = Temp > 30.f ? FMath::Max(0.f, 1.f - (Temp - 30.f) / 8.f) : 1.f;
		// A agua multiplica: sem agua a planta nao cresce e perde saude (na Unity a seca nao matava).
		const float Total = FA * (0.55f * FL + 0.45f * FT);
		V.QualSoma += Total;
		V.QualN++;
		if (V.Progresso < 1.f) V.Progresso = FMath::Min(1.f, V.Progresso + Total / (DiasCiclo(E) * 24.f));
		else V.HorasFlorida++;
		if (Total < 0.25f) V.Saude -= 1.f / 60.f;
		else if (Total > 0.55f) V.Saude = FMath::Min(1.f, V.Saude + 1.f / 48.f);
		if (V.Saude <= 0.f)
		{
			V.Saude = 0.f;
			V.bMorta = true;
			if (Gestao) Gestao->AoMorrer(i);
		}
		if (V.Agua < E.AguaMin) Sede++;
		V.Molhado *= 0.3f;
		AtualizarVisual(i);
	}
	for (auto& Par : Grupos)
		if (Par.Value && Par.Value->NumCustomDataFloats > 0) Par.Value->MarkRenderStateDirty();
	if (Sede > 0 && (MinutoTotal / 60) % 3 == 0)
		Avisar(FlorUI::Aviso(EFlorIcone::Gota, FString::Printf(TEXT("%d vasos com sede  [R] regar"), Sede)));
}

void AMundoFlor::NovoDia()
{
	// Agua e luz medidas pela gestao (litros da irrigacao e do regador, kWh das cargas ligadas, tarifas reais);
	// sem a gestao, a conta antiga (litros x tarifa fixa e energia fixa por dia).
	const float CustoAgua = Gestao ? Gestao->CustoAguaDia() : LitrosHoje * AGUA_REDE;
	const float CustoLuz = Gestao ? Gestao->CustoLuzDia() : ENERGIA_DIA;
	float Custos = CustoAgua + CustoLuz;
	Saldo -= CustoAgua + CustoLuz;
	if (Gestao)
	{
		Gestao->Gasto(ECatFin::Agua, CustoAgua);
		Gestao->Gasto(ECatFin::Energia, CustoLuz);
	}
	if (bAtendente)
	{
		Saldo -= DIARIA_ATENDENTE;
		Custos += DIARIA_ATENDENTE;
		if (Gestao) Gestao->Gasto(ECatFin::Salario, DIARIA_ATENDENTE);
		Avisar(FlorUI::Aviso(EFlorIcone::Pessoa, FString::Printf(TEXT("Diaria do ajudante -%s"), *Reais(DIARIA_ATENDENTE))));
	}
	if ((DiaJogo() - 1) % DIAS_POR_ESTACAO == 0)
	{
		Saldo -= ALUGUEL_TERRENO + ALUGUEL_LOJA;
		Custos += ALUGUEL_TERRENO + ALUGUEL_LOJA;
		if (Gestao) Gestao->Gasto(ECatFin::Aluguel, ALUGUEL_TERRENO + ALUGUEL_LOJA);
		Avisar(FlorUI::Aviso(EFlorIcone::Calendario, FString::Printf(TEXT("%s! Aluguel -%s"), *Estacao(), *Reais(ALUGUEL_TERRENO + ALUGUEL_LOJA))));
	}
	Avisar(FlorUI::Aviso(EFlorIcone::Grafico, FString::Printf(TEXT("Ontem: %d clientes  +%s  -%s (agua %s, luz %s)"), ClientesHoje, *Reais(VendasHoje), *Reais(Custos),
		*Reais(CustoAgua), *Reais(CustoLuz))));
	if (Gestao) Gestao->FecharDia();   // flores de corte vencidas e dia novo no livro caixa
	if (Saldo < 0.f) Avisar(FlorUI::Aviso(EFlorIcone::Alerta, TEXT("Saldo negativo! Venda plantas")));
	LitrosHoje = 0.f;
	VendasHoje = 0.f;
	ClientesHoje = 0;
}

// ======================= irrigacao e regador =======================

void AMundoFlor::PulsoIrrigacao()
{
	// Pulso de 25 minutos nos microaspersores: completa a agua das estufas com a irrigacao ligada ate o ponto ideal.
	if (!AlgumaIrrigacaoLigada())
	{
		Avisar(FlorUI::Aviso(EFlorIcone::Regador, TEXT("Irrigacao desligada em todas as estufas")));
		return;
	}
	MinutosPulso = 25;
	if (Gestao) Gestao->AoPulsoIrrigacao();   // litros do pulso e o que escorre a toa (antes de mudar a agua)
	int32 N = 0;
	for (int32 i = 0; i < Vasos.Num(); i++)
	{
		FVaso& V = Vasos[i];
		if (V.Onde != EOndeVaso::Bancada || V.bMorta || !SlotIrrigado(V.Slot)) continue;   // estufa desligada: nao rega
		const FEspecieFlor& E = DadosEsp(V.Esp);
		const float Alvo = FMath::Min(E.AguaMax, (E.AguaMin + E.AguaMax) * 0.5f + 0.1f);
		if (V.Agua < Alvo)
		{
			LitrosHoje += (Alvo - V.Agua) * 2.f;
			V.Agua = Alvo;
			N++;
		}
		V.Molhado = 1.f;
		AtualizarVisual(i);
	}
	for (auto& Par : Grupos)
		if (Par.Value && Par.Value->NumCustomDataFloats > 0) Par.Value->MarkRenderStateDirty();
	if (N > 0) Avisar(FlorUI::Aviso(EFlorIcone::Gota, FString::Printf(TEXT("Irrigacao: %d vasos regados"), N)));
}

void AMundoFlor::RegarModulo(int32 Mod, bool bPeloJogador)
{
	if (!Modulos.IsValidIndex(Mod)) return;
	const FModulo& M = Modulos[Mod];
	int32 N = 0;
	for (int32 s : M.Slots)
	{
		const int32 Id = Slots[s].Vaso;
		if (!Vasos.IsValidIndex(Id) || Vasos[Id].bMorta || Vasos[Id].Onde == EOndeVaso::Cliente) continue;
		if (Gestao) Gestao->AoRegarVaso(Id);
		Vasos[Id].Agua = FMath::Min(1.f, Vasos[Id].Agua + 0.4f);
		Vasos[Id].Molhado = 1.f;
		LitrosHoje += 0.8f;
		AtualizarVisual(Id);
		N++;
	}
	for (auto& Par : Grupos)
		if (Par.Value && Par.Value->NumCustomDataFloats > 0) Par.Value->MarkRenderStateDirty();
	if (Agua) Agua->Regar(M.Centro, M.Meia);
	if (bPeloJogador) RegasDoJogador++;   // passo "regar" do tutorial (Assistente.cpp)
	if (bPeloJogador) Avisar(FlorUI::Aviso(EFlorIcone::Regador, FString::Printf(TEXT("%s: %d vasos regados"), *M.Nome, N)));
}

// ======================= mira =======================

int32 AMundoFlor::ModuloEm(const FVector& P) const
{
	for (int32 m = 0; m < Modulos.Num(); m++)
	{
		const FVector D = (P - Modulos[m].Centro).GetAbs();
		if (D.X <= Modulos[m].Meia.X + 10.f && D.Y <= Modulos[m].Meia.Y + 10.f && D.Z <= Modulos[m].Meia.Z + 20.f) return m;
	}
	return INDEX_NONE;
}

int32 AMundoFlor::SlotNaMira(const FVector& Ini, const FVector& Dir, const FHitResult* Hit, bool bOcupado, float MaxDist) const
{
	if (bOcupado)
	{
		// Vaso mais perto do raio da mira (as plantas nao tem colisao, entao mede a distancia ao raio).
		int32 Melhor = INDEX_NONE;
		float MelhorD = 1e9f;
		const float Limite = Hit ? Hit->Distance + 40.f : MaxDist;
		for (int32 s = 0; s < Slots.Num(); s++)
		{
			const int32 Id = Slots[s].Vaso;
			if (!Vasos.IsValidIndex(Id) || Vasos[Id].Onde == EOndeVaso::Cliente) continue;
			const FVector C = Slots[s].Pos + FVector(0.f, 0.f, 14.f * Slots[s].Escala);
			const float T = FVector::DotProduct(C - Ini, Dir);
			if (T < 0.f || T > FMath::Min(Limite, MaxDist)) continue;
			const float D = FVector::Dist(C, Ini + Dir * T);
			if (D < 20.f && D + T * 0.02f < MelhorD)
			{
				MelhorD = D + T * 0.02f;
				Melhor = s;
			}
		}
		return Melhor;
	}
	// Lugar vazio: o furo livre mais perto do ponto onde a mira bate na bancada ou vitrine.
	if (!Hit) return INDEX_NONE;
	const int32 Mod = ModuloEm(Hit->ImpactPoint);
	if (Mod == INDEX_NONE) return INDEX_NONE;
	int32 Melhor = INDEX_NONE;
	float MelhorD = 1e9f;
	for (int32 s : Modulos[Mod].Slots)
	{
		if (Slots[s].Vaso != INDEX_NONE) continue;
		const float D = FVector::Dist2D(Slots[s].Pos, Hit->ImpactPoint);
		if (D < MelhorD)
		{
			MelhorD = D;
			Melhor = s;
		}
	}
	return Melhor;
}

FString AMundoFlor::DicaMira(const FVector& Ini, const FVector& Dir, const FHitResult* Hit) const
{
	// Carrinho de flores (agente LOGISTICA): empurrando, o cartao dele fica sempre; parado, quando esta na mira.
	if (Carrinhos)
	{
		const FString DicaCarrinho = Carrinhos->DicaInterativa(Hit ? Hit->GetComponent() : nullptr);
		if (!DicaCarrinho.IsEmpty()) return DicaCarrinho;
	}
	// Painel das estufas (agente ESTUFAS-PAINEL): cartao com os prontos e o valor.
	if (Hit && PainelEstufas)
	{
		const FString DicaPainel = PainelEstufas->DicaInterativa(Hit->GetComponent());
		if (!DicaPainel.IsEmpty()) return DicaPainel;
	}
	// Registro da fileira, quadro REGAR TUDO e seletor AUTO/DESL (agente IRRIGACAO MANUAL).
	if (Hit && IrrigacaoManual)
	{
		const FString DicaRega = IrrigacaoManual->DicaInterativa(Hit->GetComponent());
		if (!DicaRega.IsEmpty()) return DicaRega;
	}
	// Lixeiras de compostagem (agente DESCARTE): "Descartar: especie (perde R$ X)" com vaso na mao.
	if (Hit && Lixeira)
	{
		const FString DicaLixeira = Lixeira->DicaInterativa(Hit->GetComponent());
		if (!DicaLixeira.IsEmpty()) return DicaLixeira;
	}
	// Partes que abrem, quadro de encomendas e estoque do deposito (agente LOJA): antes dos testes por substring.
	if (Hit && Loja)
	{
		const FString DicaLoja = Loja->DicaInterativa(Hit->GetComponent());
		if (!DicaLoja.IsEmpty()) return DicaLoja;
	}
	// Lavabo (agente ARQUITETURA): porta, torneira, descarga e interruptor.
	if (Hit && Banheiro)
	{
		const FString DicaBanheiro = Banheiro->DicaInterativa(Hit->GetComponent());
		if (!DicaBanheiro.IsEmpty()) return DicaBanheiro;
	}
	// Pessoas na mira (clientes e ajudante): nome, o que querem e humor (agente NPC).
	if (Hit && Clientela)
	{
		const FString DicaGente = Clientela->DicaPessoa(Hit->GetComponent());
		if (!DicaGente.IsEmpty()) return DicaGente;
	}
	const bool bMao = Vasos.IsValidIndex(VasoNaMao);
	const int32 SV = SlotNaMira(Ini, Dir, Hit, true, 350.f);
	if (SV != INDEX_NONE && !bMao)
	{
		const FVaso& V = Vasos[Slots[SV].Vaso];
		FFlorCartao C;
		MontarCartaoVaso(V, C);
		if (V.bMorta) C.Tecla(TEXT("E"), TEXT("Jogar fora"));
		else if (V.bReservado) C.Linha(EFlorIcone::Pessoa, TEXT("Reservado para um cliente"), FlorUI::Amarelo);
		else C.Tecla(TEXT("E"), TEXT("Pegar")).Tecla(TEXT("R"), TEXT("Regar"));
		if (Lixeira) Lixeira->CompletarCartaoVaso(Slots[SV].Vaso, C);   // X Jogar fora (feia) e a confirmacao
		return C.ToString();
	}
	if (Hit)
	{
		const int32 Mod = ModuloEm(Hit->ImpactPoint);
		if (Mod != INDEX_NONE)
		{
			const FModulo& M = Modulos[Mod];
			int32 Cheios = 0, Sede = 0, Mortos = 0;
			float CustoMudas = 0.f;
			for (int32 s : M.Slots)
			{
				const int32 Id = Slots[s].Vaso;
				if (!Vasos.IsValidIndex(Id))
				{
					CustoMudas += DadosEsp(Slots[s].EspPadrao).PrecoMuda;
					continue;
				}
				Cheios++;
				if (Vasos[Id].bMorta) Mortos++;
				else if (Vasos[Id].Agua < DadosEsp(Vasos[Id].Esp).AguaMin) Sede++;
			}
			FFlorCartao C;
			C.Titulo(M.bVitrine ? EFlorIcone::Vaso : EFlorIcone::Estufa, M.Nome);
			// O que fazer agora (semaforo), antes dos numeros.
			const int32 Livres = M.Slots.Num() - Cheios;
			if (bMao && Livres > 0) C.Passo(EFlorSemaforo::Bom, TEXT("Coloque o vaso aqui"), EFlorIcone::Mao);
			else if (Sede > 0) C.Passo(EFlorSemaforo::Urgente, FString::Printf(TEXT("%d com sede: regue"), Sede), EFlorIcone::Gota);
			else if (Mortos > 0) C.Passo(EFlorSemaforo::Atencao, TEXT("Tire as plantas mortas"), EFlorIcone::Lixeira);
			else if (!M.bVitrine && Livres > 0) C.Passo(EFlorSemaforo::Bom, TEXT("Lugar vazio: plante mudas"), EFlorIcone::Muda);
			else if (M.bVitrine && Livres > 0) C.Passo(EFlorSemaforo::Atencao, TEXT("Tem espaco: traga vasos floridos"), EFlorIcone::Vaso);
			else C.Passo(EFlorSemaforo::Bom, TEXT("Tudo certo aqui"));
			C.Valor(EFlorIcone::Vaso, FString::Printf(TEXT("%d/%d"), Cheios, M.Slots.Num()));
			if (Sede > 0) C.Valor(EFlorIcone::Gota, FString::Printf(TEXT("%d com sede"), Sede), FlorUI::Coral);
			if (Mortos > 0) C.Valor(EFlorIcone::Lixeira, FString::Printf(TEXT("%d mortos"), Mortos), FlorUI::Coral);
			if (bMao)
			{
				if (Cheios < M.Slots.Num()) C.Tecla(TEXT("E"), TEXT("Colocar"));
				else C.Linha(EFlorIcone::Alerta, TEXT("Sem lugar livre"), FlorUI::Coral);
			}
			else if (!M.bVitrine && Cheios < M.Slots.Num())
			{
				C.Valor(EFlorIcone::Muda, FString::Printf(TEXT("%d mudas  %s"), M.Slots.Num() - Cheios, *Reais(CustoMudas)), FlorUI::Amarelo);
				C.Tecla(TEXT("E"), TEXT("Plantar")).Tecla(TEXT("R"), TEXT("Regar"));
			}
			else C.Tecla(TEXT("R"), TEXT("Regar"));
			return C.ToString();
		}
		if (const FString* D = Dicas.Find(Hit->GetComponent()))
		{
			// A acao vem da tag do cartao (FlorUI::AcaoDaDica); dica de texto antigo cai nos testes por palavra.
			switch (FlorUI::AcaoDaDica(*D))
			{
			case EFlorAcao::Caixa:
			{
				if (Clientela) return Clientela->DicaCaixa();
				int32 Fila = 0;
				for (const ACliente* Cl : Clientes)
					if (Cl && (Cl->Estado == EEstadoCliente::NaFila || Cl->Estado == EEstadoCliente::IndoCaixa)) Fila++;
				const ACliente* Cab = CabecaDaFila();
				FFlorCartao C;
				C.Titulo(EFlorIcone::Carrinho, TEXT("Caixa"));
				if (Cab) C.Passo(EFlorSemaforo::Urgente, TEXT("Cliente esperando: cobre"), EFlorIcone::Pessoa);
				else C.Passo(EFlorSemaforo::Bom, TEXT("Ninguem na fila"));
				C.Valor(EFlorIcone::Pessoa, FString::Printf(TEXT("%d na fila"), Fila));
				if (Cab && Vasos.IsValidIndex(Cab->Vaso))
					C.Valor(Cab->bCartao ? EFlorIcone::Cartao : EFlorIcone::Nota, Reais(Preco(Vasos[Cab->Vaso])), FlorUI::Amarelo).Tecla(TEXT("E"), TEXT("Cobrar"));
				return C.ToString();
			}
			case EFlorAcao::Buque:
				if (FFlorCartao::EhCartao(*D)) return *D;
				return FFlorCartao().Titulo(EFlorIcone::Buque, *D).Tecla(TEXT("E"), TEXT("Montar buques")).ToString();
			case EFlorAcao::Lote:
				if (Estufas)
				{
					const FString T = Estufas->DicaLote(Hit->GetComponent());
					if (!T.IsEmpty()) return T;
				}
				break;
			case EFlorAcao::Irrigacao:
			{
				FFlorCartao C;
				C.Titulo(EFlorIcone::Gota, FFlorCartao::EhCartao(*D) ? FString(TEXT("Irrigacao")) : *D);
				const int32 Ligadas = EstufasIrrigadas();
				// Faixa do que fazer (agente UI): verde rega sozinha; amarelo falta ligar.
				if (Ligadas > 0 && Ligadas >= EstufasInfo.Num()) C.Passo(EFlorSemaforo::Bom, TEXT("Rega sozinha as 7h, 11h e 15h"), EFlorIcone::Relogio);
				else C.Passo(EFlorSemaforo::Atencao, TEXT("Ligue a rega automatica"), EFlorIcone::Regador);
				if (Ligadas >= EstufasInfo.Num()) C.Selo(TEXT("AUTO 7h 11h 15h"), FlorUI::Verde, EFlorIcone::Relogio);
				else if (Ligadas > 0) C.Selo(FString::Printf(TEXT("AUTO %d/%d"), Ligadas, EstufasInfo.Num()), FlorUI::Laranja, EFlorIcone::Relogio);
				else C.Selo(TEXT("MANUAL"), FlorUI::Laranja, EFlorIcone::Regador);
				if (MinutosPulso > 0) C.Selo(TEXT("REGANDO"), FlorUI::Azul, EFlorIcone::Gota);
				C.Tecla(TEXT("E"), PainelEstufas ? TEXT("Por estufa") : (bIrrigacaoAuto ? TEXT("Desligar auto") : TEXT("Ligar auto"))).Tecla(TEXT("R"), TEXT("Pulso agora"));
				return C.ToString();
			}
			default:
				break;
			}
			return *D;
		}
	}
	return FString();
}

// ======================= acoes do jogador =======================

void AMundoFlor::AtualizarJogadorMao(AJogadorFP* J)
{
	if (!J) return;
	if (Vasos.IsValidIndex(VasoNaMao) && Vasos[VasoNaMao].Grupo)
		J->Segurar(Vasos[VasoNaMao].Grupo->GetStaticMesh(), DadosEsp(Vasos[VasoNaMao].Esp).bFolhagem ? 0.38f : 0.5f);
	else J->Segurar(nullptr, 1.f);
}

void AMundoFlor::Usar(AJogadorFP* J, const FVector& Ini, const FVector& Dir, const FHitResult* Hit)
{
	// Carrinho de flores (agente LOGISTICA): E solta o carrinho empurrado, pega o da mira ou poe nele o vaso da mao.
	if (Carrinhos && Carrinhos->UsarInterativo(J, Hit ? Hit->GetComponent() : nullptr)) return;
	// Painel das estufas (agente ESTUFAS-PAINEL): E abre a tela de detalhe; com ela aberta, E a fecha.
	if (PainelEstufas && PainelEstufas->UsarInterativo(Hit ? Hit->GetComponent() : nullptr)) return;
	// Tela cheia do mural da loja aberta: E a fecha (agente UI).
	if (Mural && Mural->TelaAberta())
	{
		Mural->FecharTela();
		return;
	}
	// Registro da fileira, quadro REGAR TUDO e seletor AUTO/DESL (agente IRRIGACAO MANUAL).
	if (Hit && IrrigacaoManual && IrrigacaoManual->UsarInterativo(Hit->GetComponent())) return;
	// 0) Gavetas, portas, quadro de encomendas e caixotes (agente LOJA). Com a tela do quadro aberta, E a fecha.
	if (Loja && Loja->UsarInterativo(Hit ? Hit->GetComponent() : nullptr, J)) return;
	if (Banheiro && Banheiro->UsarInterativo(Hit ? Hit->GetComponent() : nullptr)) return;
	// Lixeiras de compostagem (agente DESCARTE): E joga fora o vaso da mao ou, sem vaso, tira as plantas mortas.
	if (Lixeira && Lixeira->UsarInterativo(Hit ? Hit->GetComponent() : nullptr, J)) return;
	// Pessoas na mira (agente NPC): E no cliente da frente da fila atende; os outros respondem.
	if (Hit && Clientela && Clientela->UsarPessoa(Hit->GetComponent())) return;
	// 1) Com vaso na mao: coloca no lugar livre da bancada ou vitrine.
	if (Vasos.IsValidIndex(VasoNaMao))
	{
		const int32 S = SlotNaMira(Ini, Dir, Hit, false, 350.f);
		if (S == INDEX_NONE)
		{
			Avisar(FlorUI::Aviso(EFlorIcone::Info, TEXT("Mire num lugar livre da bancada ou vitrine")));
			return;
		}
		FVaso& V = Vasos[VasoNaMao];
		V.Slot = S;
		V.Onde = Modulos[Slots[S].Modulo].bVitrine ? EOndeVaso::Vitrine : EOndeVaso::Bancada;
		Slots[S].Vaso = VasoNaMao;
		MostrarVaso(VasoNaMao);
		VasoNaMao = INDEX_NONE;
		AtualizarJogadorMao(J);
		return;
	}
	// 2) Vaso na mira: pega (ou joga fora se morreu).
	const int32 SV = SlotNaMira(Ini, Dir, Hit, true, 350.f);
	if (SV != INDEX_NONE)
	{
		const int32 Id = Slots[SV].Vaso;
		FVaso& V = Vasos[Id];
		if (V.bMorta && Lixeira)
		{
			Lixeira->Descartar(Id);   // voa ate a lixeira mais perto, Gestao e composto (agente DESCARTE)
			return;
		}
		if (V.bMorta)
		{
			Avisar(FlorUI::Aviso(EFlorIcone::Lixeira, FString::Printf(TEXT("%s morta: compostagem"), DadosEsp(V.Esp).Nome)));
			if (Gestao) Gestao->AoDescartarVaso(Id);
			LiberarVaso(Id);
			return;
		}
		if (V.bReservado) return;
		Slots[SV].Vaso = INDEX_NONE;
		V.Slot = INDEX_NONE;
		V.Onde = EOndeVaso::Jogador;
		MostrarVaso(Id);
		VasoNaMao = Id;
		AtualizarJogadorMao(J);
		return;
	}
	if (!Hit) return;
	// 3) Bancada com furos vazios: compra e planta as mudas da especie da linha.
	const int32 Mod = ModuloEm(Hit->ImpactPoint);
	if (Mod != INDEX_NONE)
	{
		if (Modulos[Mod].bVitrine)
		{
			Avisar(FlorUI::Aviso(EFlorIcone::Vaso, TEXT("Traga vasos floridos da estufa")));
			return;
		}
		TArray<int32> Vazios;
		float Custo = 0.f;
		for (int32 s : Modulos[Mod].Slots)
			if (Slots[s].Vaso == INDEX_NONE)
			{
				Vazios.Add(s);
				Custo += DadosEsp(Slots[s].EspPadrao).PrecoMuda;
			}
		if (Vazios.Num() == 0 || !PodeCobrar(Custo, TEXT("as mudas"))) return;
		for (int32 s : Vazios)
		{
			const int32 Id = NovoVaso(Slots[s].EspPadrao, s, 0.02f);
			Vasos[Id].Agua = 0.7f;
			MostrarVaso(Id);
		}
		Avisar(FlorUI::Aviso(EFlorIcone::Muda, FString::Printf(TEXT("%d mudas plantadas: %s"), Vazios.Num(), *Modulos[Mod].Nome)));
		return;
	}
	// 4) Caixa, montagem de buques, lotes, painel da irrigacao e mural: pela tag de acao da dica (FlorUI::AcaoDaDica).
	if (const FString* D = Dicas.Find(Hit->GetComponent()))
	{
		switch (FlorUI::AcaoDaDica(*D))
		{
		case EFlorAcao::Caixa:
			if (Clientela) Clientela->CobrarNoCaixa();
			else if (ACliente* C = CabecaDaFila()) Vender(C, false);
			else Avisar(FlorUI::Aviso(EFlorIcone::Pessoa, TEXT("Ninguem no caixa")));
			break;
		case EFlorAcao::Buque:
			if (Buques) Buques->Entrar(J);
			break;
		case EFlorAcao::Lote:
			if (Estufas) Estufas->UsarLote(Hit->GetComponent(), false);
			break;
		case EFlorAcao::Irrigacao:
			// Irrigacao por estufa: E abre a tela do painel das estufas (um botao por estufa e o geral).
			if (PainelEstufas) PainelEstufas->AbrirTela();
			else DefinirIrrigacaoGeral(!bIrrigacaoAuto);
			break;
		case EFlorAcao::Mural:
			if (Mural) Mural->AbrirTela();
			break;
		default:
			break;
		}
	}
}

void AMundoFlor::Regar(AJogadorFP* J, const FVector& Ini, const FVector& Dir, const FHitResult* Hit)
{
	// Carrinho de flores (agente LOGISTICA): R rega os vasos do carrinho empurrado ou do que esta na mira.
	if (Carrinhos && Carrinhos->Regar(Hit ? Hit->GetComponent() : nullptr)) return;
	// R no registro da fileira ou no quadro da estufa = E (agente IRRIGACAO MANUAL).
	if (Hit && IrrigacaoManual && IrrigacaoManual->UsarInterativo(Hit->GetComponent())) return;
	const int32 SV = SlotNaMira(Ini, Dir, Hit, true, 350.f);
	if (SV != INDEX_NONE)
	{
		RegarModulo(Slots[SV].Modulo, true);
		return;
	}
	if (!Hit) return;
	const int32 Mod = ModuloEm(Hit->ImpactPoint);
	if (Mod != INDEX_NONE)
	{
		RegarModulo(Mod, true);
		return;
	}
	if (const FString* D = Dicas.Find(Hit->GetComponent()))
	{
		const EFlorAcao Acao = FlorUI::AcaoDaDica(*D);
		if (Acao == EFlorAcao::Irrigacao) PulsoIrrigacao();
		else if (Acao == EFlorAcao::Lote && Estufas) Estufas->UsarLote(Hit->GetComponent(), true);
	}
}

void AMundoFlor::TrocarVelocidade()
{
	Velocidade = Velocidade == 1 ? 3 : (Velocidade == 3 ? 10 : 1);
	Avisar(FlorUI::Aviso(EFlorIcone::Velocidade, FString::Printf(TEXT("Tempo %dx"), Velocidade)));
}

void AMundoFlor::TrocarAtendente()
{
	// O ajudante de atendimento (corpo e comportamento) e da Clientela; aqui so liga, desliga e avisa.
	bAtendente = !bAtendente;
	if (Clientela) Clientela->DefinirAjudante(bAtendente);
	if (bAtendente)
		Avisar(FlorUI::Aviso(EFlorIcone::Pessoa, FString::Printf(TEXT("Ajudante %s contratado(a): diaria %s"),
			Atendente ? *Atendente->Nome : TEXT(""), *Reais(DIARIA_ATENDENTE))));
	else Avisar(FlorUI::Aviso(EFlorIcone::Pessoa, TEXT("Ajudante dispensado: o caixa e com voce")));
}

FString AMundoFlor::TextoStatus() const
{
	int32 Sede = 0, Prontos = 0, NaVitrine = 0;
	for (const FVaso& V : Vasos)
	{
		if (V.Onde == EOndeVaso::Fora || V.bMorta) continue;
		if (V.Agua < DadosEsp(V.Esp).AguaMin) Sede++;
		if (V.Onde == EOndeVaso::Bancada && Vendavel(V)) Prontos++;
		if (V.Onde == EOndeVaso::Vitrine) NaVitrine++;
	}
	FString T = FString::Printf(TEXT("%s   x%d\n%s   |   Reputacao %d   |   Vendas hoje %s\n"),
		*TextoHora(), Velocidade, *Reais(Saldo), FMath::RoundToInt(Reputacao), *Reais(VendasHoje));
	const FString Ajud = (Clientela && Clientela->AjudanteAtivo()) ? Clientela->TextoAjudante() : FString(bAtendente ? TEXT("Ajudante: sim") : TEXT("Ajudante: nao (H contrata)"));
	T += FString::Printf(TEXT("Irrigacao %s%s   |   %s\n"), bIrrigacaoAuto ? TEXT("automatica") : TEXT("manual"),
		MinutosPulso > 0 ? TEXT(" (regando)") : TEXT(""), *Ajud);
	T += FString::Printf(TEXT("Prontos na estufa %d   |   Na vitrine %d   |   Com sede %d   |   Clientes %d"), Prontos, NaVitrine, Sede, Clientes.Num());
	return T;
}

FString AMundoFlor::TextoMao() const
{
	if (!Vasos.IsValidIndex(VasoNaMao)) return FString();
	const FVaso& V = Vasos[VasoNaMao];
	FFlorCartao C;
	C.Titulo(EFlorIcone::Mao, DadosEsp(V.Esp).Nome);
	if (V.bMorta) C.Passo(EFlorSemaforo::Urgente, TEXT("Morreu: jogue na lixeira"), EFlorIcone::Lixeira);
	else C.Passo(EFlorSemaforo::Bom, Vendavel(V) ? TEXT("Leve para um lugar vazio da vitrine") : TEXT("Coloque numa bancada da estufa"), Vendavel(V) ? EFlorIcone::Vaso : EFlorIcone::Estufa);
	C.Selo(NomeEstagio(V).ToUpper(), Vendavel(V) ? FlorUI::Rosa : FlorUI::Verde);
	if (Vendavel(V)) C.Valor(EFlorIcone::Moeda, Reais(Preco(V)), FlorUI::Amarelo);
	else C.Valor(EFlorIcone::Relogio, TEXT("ainda nao vende"));
	C.Tecla(TEXT("E"), TEXT("Colocar"));
	if (Lixeira) Lixeira->CompletarCartaoVaso(VasoNaMao, C);   // X Jogar fora (morta/feia) e a confirmacao
	return C.ToString();
}

FFlorStatus AMundoFlor::Status() const
{
	FFlorStatus S;
	S.Dia = DiaJogo();
	S.MinutoDoDia = MinutoTotal % 1440;
	S.Estacao = Estacao();
	S.Velocidade = Velocidade;
	S.Saldo = Saldo;
	S.Reputacao = Reputacao;
	S.VendasHoje = VendasHoje;
	S.bIrrigacaoAuto = bIrrigacaoAuto;
	S.bRegando = MinutosPulso > 0;
	S.bAjudante = Clientela ? Clientela->AjudanteAtivo() : bAtendente;
	if (S.bAjudante && Atendente) S.Ajudante = Atendente->Nome;
	S.Clientes = Clientes.Num();
	for (const FVaso& V : Vasos)
	{
		if (V.Onde == EOndeVaso::Fora || V.bMorta) continue;
		if (V.Agua < DadosEsp(V.Esp).AguaMin) S.ComSede++;
		if (V.Onde == EOndeVaso::Bancada && Vendavel(V)) S.ProntosEstufa++;
		if (V.Onde == EOndeVaso::Vitrine) S.NaVitrine++;
	}
	for (const FModulo& Mo : Modulos)
		if (Mo.bVitrine) S.LugaresVitrine += Mo.Slots.Num();
	return S;
}

void AMundoFlor::ResumoVitrines(TMap<int32, int32>& PorEspecie, int32& Livres, int32& ComSede) const
{
	PorEspecie.Reset();
	Livres = 0;
	ComSede = 0;
	for (const FModulo& Mo : Modulos)
	{
		if (!Mo.bVitrine) continue;
		for (int32 s : Mo.Slots)
		{
			const int32 Id = Slots.IsValidIndex(s) ? Slots[s].Vaso : INDEX_NONE;
			if (!Vasos.IsValidIndex(Id))
			{
				Livres++;
				continue;
			}
			const FVaso& V = Vasos[Id];
			PorEspecie.FindOrAdd(V.Esp)++;
			if (!V.bMorta && V.Agua < DadosEsp(V.Esp).AguaMin) ComSede++;
		}
	}
}

// ======================= estufas construidas no jogo =======================

void AMundoFlor::AoConstruirEstufa(int32 IndiceInfo, bool bAvisar)
{
	if (!EstufasInfo.IsValidIndex(IndiceInfo)) return;
	if (Encanamentos) Encanamentos->LigarEstufa(EstufasInfo[IndiceInfo]);
	if (Agua) Agua->RecarregarBicos();
	SincronizarIrrigacao();   // estufa nova vem com a irrigacao ligada
	for (auto& Par : Grupos)
		if (Par.Value) Par.Value->MarkRenderStateDirty();
	if (bAvisar) Avisar(FlorUI::Aviso(EFlorIcone::Estufa, FString::Printf(TEXT("%s pronta! [E] nas bancadas: plantar"), *EstufasInfo[IndiceInfo].Nome)));
}

// ======================= atacado (doca) =======================

int32 AMundoFlor::ProntosNaEstufa() const
{
	int32 N = 0;
	for (const FVaso& V : Vasos)
		if (V.Onde == EOndeVaso::Bancada && !V.bMorta && Vendavel(V)) N++;
	// O caminhao do atacado (Doca) tambem conta os vasos deixados nos carrinhos da plataforma.
	if (Carrinhos) N += Carrinhos->ProntosParaAtacado();
	return N;
}

int32 AMundoFlor::CarregarAtacado(int32 Max, float& ValorPago, TArray<UStaticMesh*>* Malhas)
{
	ValorPago = 0.f;
	if (Max <= 0) return 0;
	// Primeiro os vasos que o jogador deixou nos carrinhos da plataforma da doca (agente LOGISTICA); depois, das
	// bancadas, passadas primeiro (perdem valor na loja), depois floridas e em botao.
	TArray<int32> Escolhidos;
	if (Carrinhos) Carrinhos->VasosParaAtacado(Escolhidos, Max);
	for (int32 Passo = 0; Passo < 2 && Escolhidos.Num() < Max; Passo++)
		for (int32 i = 0; i < Vasos.Num() && Escolhidos.Num() < Max; i++)
		{
			const FVaso& V = Vasos[i];
			if (V.Onde != EOndeVaso::Bancada || V.bMorta || !Vendavel(V)) continue;
			const bool bPassada = Estagio(V) == TEXT("passada");
			if ((Passo == 0) == bPassada) Escolhidos.Add(i);
		}
	for (int32 Id : Escolhidos)
	{
		// O atacado paga 70% do preco de mercado (nao da etiqueta do jogador).
		const float Bruto = Preco(Vasos[Id]) * 0.7f * (Precos ? Precos->FatorMercadoVaso(Vasos[Id].Esp) : 1.f);
		ValorPago += Bruto * (1.f - IMPOSTO);
		VendasHoje += Bruto;
		if (Malhas && Vasos[Id].Grupo) Malhas->Add(Vasos[Id].Grupo->GetStaticMesh());
		LiberarVaso(Id);
	}
	Saldo += ValorPago;
	Xp += ValorPago;
	if (Gestao && ValorPago > 0.f) Gestao->Receita(ECatFin::Atacado, ValorPago / (1.f - IMPOSTO), ValorPago / (1.f - IMPOSTO) - ValorPago);
	for (auto& Par : Grupos)
		if (Par.Value && Par.Value->NumCustomDataFloats > 0) Par.Value->MarkRenderStateDirty();
	if (Escolhidos.Num() > 0)
		Avisar(FlorUI::Aviso(EFlorIcone::Caminhao, FString::Printf(TEXT("Atacado: %d vasos  +%s"), Escolhidos.Num(), *Reais(ValorPago))));
	return Escolhidos.Num();
}

// ======================= flores de corte (buques) =======================

void AMundoFlor::Receber(float Valor, const FString& Motivo)
{
	Saldo += Valor;
	VendasHoje += Valor;
	Xp += Valor;
	if (Gestao) Gestao->AoReceber(Valor, Motivo);   // buques (ou a categoria do ProximoComo)
	Avisar(FlorUI::Aviso(EFlorIcone::Moeda, FString::Printf(TEXT("%s  +%s"), *Motivo, *Reais(Valor))));
}

bool AMundoFlor::MudarEstoque(const FString& ItemId, int32 Delta)
{
	int32& N = EstoqueBuque.FindOrAdd(ItemId);
	if (N + Delta < 0) return false;
	N += Delta;
	return true;
}

int32 AMundoFlor::HastesDisponiveis(const FString& EspecieId) const
{
	const int32 E = IndiceEspecie(EspecieId);
	if (E == INDEX_NONE) return 0;
	int32 N = HastesSoltas.FindRef(E);
	for (const FVaso& V : Vasos)
		if (V.Esp == E && V.Onde == EOndeVaso::Bancada && !V.bMorta && Vendavel(V)) N += 3;
	return N;
}

bool AMundoFlor::UsarHastes(const FString& EspecieId, int32 N)
{
	const int32 E = IndiceEspecie(EspecieId);
	if (E == INDEX_NONE || N <= 0 || HastesDisponiveis(EspecieId) < N) return false;
	int32& Soltas = HastesSoltas.FindOrAdd(E);
	// Corta vasos prontos (passados primeiro) ate ter hastes soltas suficientes.
	for (int32 Passo = 0; Passo < 2 && Soltas < N; Passo++)
		for (int32 i = 0; i < Vasos.Num() && Soltas < N; i++)
		{
			const FVaso& V = Vasos[i];
			if (V.Esp != E || V.Onde != EOndeVaso::Bancada || V.bMorta || !Vendavel(V)) continue;
			if ((Passo == 0) != (Estagio(V) == TEXT("passada"))) continue;
			LiberarVaso(i);
			Soltas += 3;
		}
	Soltas -= N;
	for (auto& Par : Grupos)
		if (Par.Value && Par.Value->NumCustomDataFloats > 0) Par.Value->MarkRenderStateDirty();
	return true;
}

// ======================= clientes =======================

ACliente* AMundoFlor::CabecaDaFila() const
{
	for (ACliente* C : Clientes)
		if (C && C->Estado == EEstadoCliente::NaFila && C->PosFila == 0) return C;
	return nullptr;
}

void AMundoFlor::NovoCliente()
{
	if (Clientela) Clientela->NovoCliente();
}

void AMundoFlor::Vender(ACliente* C, bool bPeloAtendente)
{
	if (!C || !Vasos.IsValidIndex(C->Vaso)) return;
	FVaso& V = Vasos[C->Vaso];
	const float Bruto = Preco(V);
	float Liquido = Bruto * (1.f - IMPOSTO);
	if (C->bCartao) Liquido -= Bruto * CARTAO;
	Saldo += Liquido;
	VendasHoje += Bruto;
	ClientesHoje++;
	if (Gestao) Gestao->Receita(ECatFin::VendaVasos, Bruto, Bruto - Liquido);
	Xp += Bruto;
	const FString Q = Qualidade(V);
	Reputacao = FMath::Clamp(Reputacao + (Q == TEXT("A") ? 0.6f : (Q == TEXT("B") ? 0.3f : -0.4f)), 0.f, 100.f);
	Avisar(FlorUI::Aviso(C->bCartao ? EFlorIcone::Cartao : EFlorIcone::Nota, FString::Printf(TEXT("%s%s (%s)  %s, liquido +%s"),
		bPeloAtendente ? TEXT("Ajudante vendeu: ") : TEXT(""), DadosEsp(V.Esp).Nome, *NomeEstagio(V), *Reais(Bruto), *Reais(Liquido))));
	if (Loja) Loja->AoVender(C, bPeloAtendente);
	LiberarVaso(C->Vaso);
	C->Vaso = INDEX_NONE;
	// O cliente agradece e sai carregando o vaso (Clientela).
	if (Clientela) Clientela->AposVenda(C, bPeloAtendente);
	else
	{
		C->Estado = EEstadoCliente::Saindo;
		if (Loja) C->Ir(Loja->RotaSaida(C->GetActorLocation()));
	}
}

void AMundoFlor::ClienteDesiste(ACliente* C)
{
	if (Clientela) Clientela->Desistir(C, TEXT("Desisto, demora demais!"));
}

void AMundoFlor::AtualizarClientes(float Dt)
{
	// Clientes, fila e ajudante: Clientela.cpp (agente NPC).
	if (Clientela) Clientela->Atualizar(Dt);
}
