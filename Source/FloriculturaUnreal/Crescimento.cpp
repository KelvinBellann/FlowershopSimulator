// Temporizador de crescimento das plantas (agente CULTIVO/UI): previsao pelas regras reais do jogo, anel com icone e
// tempo sobre os vasos perto do jogador na estufa, tempo no cartao do vaso, proxima pronta no painel das estufas e
// aviso agrupado quando um lote fica pronto. Nada vai no save. Contrato: /home/claude/ue/API_CRESCIMENTO.md.
#include "Crescimento.h"
#include "MundoFlor.h"
#include "FlorEspecies.h"
#include "FlorUI.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// ---- limites dos estagios (iguais a AMundoFlor::Estagio em MundoJogo.cpp) ----
	constexpr float CRES_FIM_MUDA = 0.25f, CRES_FIM_VEGETATIVO = 0.7f;

	// ---- espelho das contas de AMundoFlor::SimularHora e PulsoIrrigacao (MundoJogo.cpp): se mudar la, mude aqui ----
	constexpr float CRES_TEMP_MEDIA = 21.f, CRES_TEMP_AMPLITUDE = 6.f, CRES_TEMP_HORA0 = 9.f;
	constexpr float CRES_EVAP_BASE = 0.011f, CRES_EVAP_TEMP0 = 18.f, CRES_EVAP_TEMP_ESCALA = 12.f, CRES_EVAP_LOJA = 0.8f;
	constexpr float CRES_ENCHARCA_MIN = 0.05f, CRES_ENCHARCA_PESO = 0.8f;
	constexpr float CRES_LUZ_BANCADA = 0.92f, CRES_LUZ_LOJA = 0.75f, CRES_PESO_LUZ = 0.55f, CRES_PESO_TEMP = 0.45f;
	constexpr float CRES_CALOR_LIMITE = 30.f, CRES_CALOR_FAIXA = 8.f;
	constexpr float CRES_SAUDE_PERDE_ABAIXO = 0.25f, CRES_SAUDE_GANHA_ACIMA = 0.55f;
	constexpr float CRES_SAUDE_PERDA = 1.f / 60.f, CRES_SAUDE_GANHO = 1.f / 48.f;
	constexpr int32 CRES_HORAS_PULSO[] = { 7, 11, 15 };
	constexpr float CRES_PULSO_ACIMA_MEIO = 0.1f;
	constexpr int32 CRES_MIN_HORA = 60, CRES_HORAS_DIA = 24, CRES_MIN_DIA = 1440;
	constexpr float CRES_SEG_POR_MINUTO = 0.5f;          // AMundoFlor::Tick: 1 minuto de jogo = 0,5 s reais / velocidade

	// ---- previsao ----
	constexpr int32 CRES_PASSOS_SIMULA = 240;            // horas simuladas uma a uma; depois extrapola pela media
	constexpr int32 CRES_JANELA_MEDIA = 24;              // ultimo dia simulado = um ciclo da irrigacao (7h, 11h, 15h)
	constexpr int32 CRES_PASSOS_PRONTA = 48;             // ja crescida: so procura a sede nas proximas 48 h
	constexpr float CRES_FA_PARADA = 0.5f;               // com sede e crescendo a menos da metade = "parada"
	constexpr float CRES_TAXA_MIN = 1e-6f;
	constexpr float CRES_FOLGA_TETO = 1e-4f;             // arredondamento do CeilToInt das contas de passos

	// ---- indicadores sobre os vasos ----
	constexpr float CRES_TICK = 0.25f;                   // s reais entre ticks do ator
	constexpr float CRES_INTERVALO = 0.5f;               // s reais entre montagens da lista de indicadores
	constexpr float CRES_DIST_CHEIA = 600.f;             // cm: ate aqui o indicador fica inteiro
	constexpr float CRES_DIST_SOME = 800.f;              // cm: daqui em diante some (fade entre os dois)
	constexpr float CRES_DIST_TEXTO = 320.f;             // cm: so os perto mostram o tempo escrito
	constexpr int32 CRES_MAX_MARCADORES = 64;
	constexpr int32 CRES_MAX_TEXTOS = 14;
	constexpr float CRES_PESO_OLHAR = 1.5f;              // vaso no centro da vista ganha prioridade (lugar e texto)
	constexpr float CRES_RAIO_CM = 6.5f;                 // raio do anel no mundo
	constexpr float CRES_RAIO_MIN = 7.f, CRES_RAIO_MAX = 20.f;   // px numa tela de 1080 linhas
	constexpr float CRES_ACIMA_CM = 10.f;                // folga acima da folha mais alta
	constexpr float CRES_ALTURA_PADRAO = 35.f;           // cm, planta sem malha
	constexpr float CRES_ALTURA_MIN = 5.f;
	constexpr float CRES_FADE_VEL = 3.f;                 // alfa por segundo (entrar e sair da estufa)
	constexpr float CRES_PERTO_CAMERA = 30.f;            // cm: mais perto que isso da camera nao desenha
	constexpr int32 CRES_GOTA_LOGO_MIN = 180;            // sede em menos de 3 h de jogo: gotinha ao lado do tempo
	constexpr float CRES_PULSO_BRILHO = 4.f;             // velocidade do brilho do "Pronta!"
	constexpr int32 CRES_LADOS = 20;

	// ---- avisos de lote pronto ----
	constexpr float CRES_AGRUPAR_S = 2.f;                // s juntando vasos que ficam prontos antes de avisar
	constexpr int32 CRES_MAX_AVISOS = 2;                 // mais estufas que isso no mesmo aviso: um total so
	constexpr int32 CRES_ESP_CHAVE = 64;                 // especies cabem em 6 bits nas chaves

	/** Estagio sem FString (mesmos limites do AMundoFlor::Estagio). */
	ECresEstagio CRES_Estagio(const FVaso& V, const FEspecieFlor& E)
	{
		if (V.bMorta) return ECresEstagio::Morta;
		if (V.Progresso < CRES_FIM_MUDA) return ECresEstagio::Muda;
		if (E.bFolhagem) return V.Progresso < 1.f ? ECresEstagio::Vegetativo : ECresEstagio::Florida;
		if (V.Progresso < CRES_FIM_VEGETATIVO) return ECresEstagio::Vegetativo;
		if (V.Progresso < 1.f) return ECresEstagio::Botao;
		return static_cast<float>(V.HorasFlorida) > E.DiasFlorida * CRES_HORAS_DIA ? ECresEstagio::Passada : ECresEstagio::Florida;
	}

	/** Vendavel (AMundoFlor::Vendavel): botao, florida ou passada; folhagem so crescida. */
	bool CRES_EhPronta(ECresEstagio Es)
	{
		return Es == ECresEstagio::Botao || Es == ECresEstagio::Florida || Es == ECresEstagio::Passada;
	}

	float CRES_MetaPronta(const FEspecieFlor& E) { return E.bFolhagem ? 1.f : CRES_FIM_VEGETATIVO; }

	float CRES_MetaProximo(float Prog, const FEspecieFlor& E)
	{
		if (Prog < CRES_FIM_MUDA) return CRES_FIM_MUDA;
		if (!E.bFolhagem && Prog < CRES_FIM_VEGETATIVO) return CRES_FIM_VEGETATIVO;
		return 1.f;
	}

	float CRES_Temperatura(int32 HoraDia)
	{
		return CRES_TEMP_MEDIA + CRES_TEMP_AMPLITUDE * FMath::Sin((static_cast<float>(HoraDia) - CRES_TEMP_HORA0) / CRES_HORAS_DIA * 2.f * UE_PI);
	}

	float CRES_FatorCalor(float Temp)
	{
		return Temp > CRES_CALOR_LIMITE ? FMath::Max(0.f, 1.f - (Temp - CRES_CALOR_LIMITE) / CRES_CALOR_FAIXA) : 1.f;
	}

	float CRES_FatorAgua(float Agua, const FEspecieFlor& E)
	{
		if (Agua < E.AguaMin) return Agua / FMath::Max(0.01f, E.AguaMin);
		if (Agua > E.AguaMax) return FMath::Max(0.f, 1.f - (Agua - E.AguaMax) / FMath::Max(CRES_ENCHARCA_MIN, 1.f - E.AguaMax) * CRES_ENCHARCA_PESO);
		return 1.f;
	}

	struct FCresPassos
	{
		int32 KProximo = -1, KPronta = -1, KFlorida = -1, KSede = -1;
		bool bMorre = false;
	};

	/**
	 * Simula as proximas horas cheias como o SimularHora (evaporacao pela temperatura do dia, fator agua, luz, calor,
	 * saude) e os pulsos das 7h, 11h e 15h das estufas irrigadas. K = numero da hora cheia em que a marca e atingida.
	 * Depois de CRES_PASSOS_SIMULA horas sem chegar (e viva), extrapola pela media do ultimo dia.
	 */
	void CRES_Simular(const FVaso& V, const FEspecieFlor& E, float HorasCiclo, bool bLoja, bool bIrrigado, int32 HoraAbs0, FCresPassos& Out)
	{
		const float MetaProx = CRES_MetaProximo(V.Progresso, E), MetaPronta = CRES_MetaPronta(E);
		float Agua = V.Agua, Prog = V.Progresso, Saude = V.Saude;
		if (Prog >= MetaPronta) Out.KPronta = 0;
		if (Prog >= 1.f)
		{
			Out.KProximo = 0;
			Out.KFlorida = 0;
		}
		if (Agua < E.AguaMin) Out.KSede = 0;
		const bool bJaCrescida = Prog >= 1.f;
		const int32 Limite = bJaCrescida ? CRES_PASSOS_PRONTA : CRES_PASSOS_SIMULA;
		const float Luz = bLoja ? CRES_LUZ_LOJA : CRES_LUZ_BANCADA;
		const float Div = FMath::Max(1.f, HorasCiclo);
		float ProgJanela = Prog;
		int32 j = 1;
		for (; j <= Limite; j++)
		{
			const int32 H = (HoraAbs0 + j) % CRES_HORAS_DIA;
			const float Temp = CRES_Temperatura(H);
			float Evap = CRES_EVAP_BASE * (1.f + FMath::Max(0.f, Temp - CRES_EVAP_TEMP0) / CRES_EVAP_TEMP_ESCALA);
			if (bLoja) Evap *= CRES_EVAP_LOJA;
			Agua = FMath::Max(0.f, Agua - Evap);
			const float Total = CRES_FatorAgua(Agua, E) * (CRES_PESO_LUZ * Luz + CRES_PESO_TEMP * CRES_FatorCalor(Temp));
			if (Prog < 1.f) Prog = FMath::Min(1.f, Prog + Total / Div);
			if (Total < CRES_SAUDE_PERDE_ABAIXO) Saude -= CRES_SAUDE_PERDA;
			else if (Total > CRES_SAUDE_GANHA_ACIMA) Saude = FMath::Min(1.f, Saude + CRES_SAUDE_GANHO);
			if (Saude <= 0.f)
			{
				Out.bMorre = true;
				break;
			}
			// Pulso da irrigacao na mesma hora cheia, logo depois do SimularHora (AvancarMinuto).
			if (bIrrigado)
				for (const int32 HP : CRES_HORAS_PULSO)
					if (H == HP)
					{
						const float Alvo = FMath::Min(E.AguaMax, (E.AguaMin + E.AguaMax) * 0.5f + CRES_PULSO_ACIMA_MEIO);
						Agua = FMath::Max(Agua, Alvo);
					}
			if (Out.KSede < 0 && Agua < E.AguaMin) Out.KSede = j;
			if (Out.KProximo < 0 && Prog >= MetaProx) Out.KProximo = j;
			if (Out.KPronta < 0 && Prog >= MetaPronta) Out.KPronta = j;
			if (Out.KFlorida < 0 && Prog >= 1.f) Out.KFlorida = j;
			if (j == Limite - CRES_JANELA_MEDIA) ProgJanela = Prog;
			if (Out.KFlorida >= 0 && (!bJaCrescida || Out.KSede >= 0)) break;   // achou tudo o que precisa
		}
		if (Out.bMorre || j <= Limite || Out.KFlorida >= 0) return;
		// Viva e ainda crescendo no fim da simulacao (irrigacao em ciclo diario): segue a media do ultimo dia.
		const float Taxa = (Prog - ProgJanela) / CRES_JANELA_MEDIA;
		if (Taxa <= CRES_TAXA_MIN) return;
		const float ProgFim = Prog;
		auto Extrapolar = [Limite, ProgFim, Taxa](int32& K, float Meta)
		{
			if (K < 0) K = Limite + FMath::Max(1, FMath::CeilToInt((Meta - ProgFim) / Taxa - CRES_FOLGA_TETO));
		};
		Extrapolar(Out.KProximo, MetaProx);
		Extrapolar(Out.KPronta, MetaPronta);
		Extrapolar(Out.KFlorida, 1.f);
	}

	/** Horas cheias ate a marca com a agua sempre na faixa certa (o jogador rega): so luz e calor do dia. */
	int32 CRES_PassosIdeais(float Prog, float Meta, float HorasCiclo, bool bLoja)
	{
		if (Prog >= Meta) return 0;
		const float Luz = bLoja ? CRES_LUZ_LOJA : CRES_LUZ_BANCADA;
		float SomaDia = 0.f;
		for (int32 h = 0; h < CRES_HORAS_DIA; h++) SomaDia += CRES_PESO_LUZ * Luz + CRES_PESO_TEMP * CRES_FatorCalor(CRES_Temperatura(h));
		const float Taxa = SomaDia / CRES_HORAS_DIA / FMath::Max(1.f, HorasCiclo);
		if (Taxa <= CRES_TAXA_MIN) return -1;
		return FMath::Max(1, FMath::CeilToInt((Meta - Prog) / Taxa - CRES_FOLGA_TETO));
	}

	/** Nome da especie em minusculas, no plural quando N > 1 ("orquideas", "samambaias medias", "girassois"). */
	FString CRES_NomeEspecie(const FEspecieFlor& E, int32 N)
	{
		const FString Nome = FString(E.Nome).ToLower();
		if (N <= 1) return Nome;
		TArray<FString> Palavras;
		Nome.ParseIntoArray(Palavras, TEXT(" "), true);
		FString Saida;
		for (const FString& Palavra : Palavras)
		{
			FString Plural = Palavra;
			if (Plural.EndsWith(TEXT("ol"))) Plural = Plural.LeftChop(1) + TEXT("is");
			else if (!Plural.EndsWith(TEXT("s"))) Plural += TEXT("s");
			if (!Saida.IsEmpty()) Saida += TEXT(" ");
			Saida += Plural;
		}
		return Saida;
	}

	/** Especies de nome masculino (o resto e feminino: "rosas prontas", "girassois prontos"). */
	bool CRES_Masculino(const FEspecieFlor& E)
	{
		static const TCHAR* const IDS[] = { TEXT("crisantemo"), TEXT("kalanchoe"), TEXT("girassol"), TEXT("anturio") };
		for (const TCHAR* Id : IDS)
			if (FCString::Stricmp(E.Id, Id) == 0) return true;
		return false;
	}
}

// ======================= montagem =======================

ACrescimento::ACrescimento()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = CRES_TICK;
}

void ACrescimento::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	HoraVista = -1;   // a primeira conferencia so anota o estado (nao avisa o que ja estava pronto no save)
}

// ======================= previsao =======================

bool ACrescimento::Prever(const FVaso& V, FCresPrevisao& Saida) const
{
	Saida = FCresPrevisao();
	if (!M || V.Onde == EOndeVaso::Fora) return false;
	const TArray<FEspecieFlor>& Catalogo = CatalogoEspecies();
	if (Catalogo.Num() == 0) return false;
	const int32 EspIdx = FMath::Clamp(V.Esp, 0, Catalogo.Num() - 1);
	const FEspecieFlor& E = Catalogo[EspIdx];
	Saida.bFolhagem = E.bFolhagem;
	Saida.Estagio = CRES_Estagio(V, E);
	if (V.bMorta)
	{
		Saida.FracaoEstagio = 1.f;
		return true;
	}
	const float Prog = FMath::Clamp(V.Progresso, 0.f, 1.f);
	const float MetaPronta = CRES_MetaPronta(E);
	const float HorasFloridaMax = FMath::Max(1.f, E.DiasFlorida * CRES_HORAS_DIA);
	Saida.bPronta = CRES_EhPronta(Saida.Estagio);
	Saida.FracaoPronta = FMath::Clamp(Prog / MetaPronta, 0.f, 1.f);
	switch (Saida.Estagio)
	{
	case ECresEstagio::Muda: Saida.FracaoEstagio = Prog / CRES_FIM_MUDA; break;
	case ECresEstagio::Vegetativo: Saida.FracaoEstagio = (Prog - CRES_FIM_MUDA) / (MetaPronta - CRES_FIM_MUDA); break;
	case ECresEstagio::Botao: Saida.FracaoEstagio = (Prog - CRES_FIM_VEGETATIVO) / (1.f - CRES_FIM_VEGETATIVO); break;
	case ECresEstagio::Florida: Saida.FracaoEstagio = E.bFolhagem ? 1.f : static_cast<float>(V.HorasFlorida) / HorasFloridaMax; break;
	default: Saida.FracaoEstagio = 1.f; break;
	}
	Saida.FracaoEstagio = FMath::Clamp(Saida.FracaoEstagio, 0.f, 1.f);
	Saida.bSede = V.Agua < E.AguaMin;
	Saida.bParada = Saida.bSede && CRES_FatorAgua(V.Agua, E) < CRES_FA_PARADA;

	// Passos (horas cheias) ate cada marca: do cache se nada mudou desde a ultima conta nesta hora de jogo.
	const int32 Agora = M->MinutoAbsoluto();
	const int32 HoraAbs = Agora / CRES_MIN_HORA;
	const bool bLoja = V.Onde != EOndeVaso::Bancada;
	const bool bIrrigado = !bLoja && M->SlotIrrigado(V.Slot) && M->AlgumaIrrigacaoLigada();
	FCresCache Local;
	FCresCache* C = &Local;
	const FVaso* Inicio = M->Vasos.GetData();
	if (Inicio && &V >= Inicio && &V < Inicio + M->Vasos.Num())
	{
		if (Cache.Num() < M->Vasos.Num()) Cache.SetNum(M->Vasos.Num());
		C = &Cache[static_cast<int32>(&V - Inicio)];
	}
	if (C->HoraAbs != HoraAbs || C->Slot != V.Slot || C->Esp != V.Esp || C->HorasFlorida != V.HorasFlorida || C->Agua != V.Agua
		|| C->Progresso != V.Progresso || C->Saude != V.Saude || C->Onde != static_cast<uint8>(V.Onde) || C->bMorta != V.bMorta || C->bIrrigado != bIrrigado)
	{
		C->HoraAbs = HoraAbs;
		C->Slot = V.Slot;
		C->Esp = V.Esp;
		C->HorasFlorida = V.HorasFlorida;
		C->Agua = V.Agua;
		C->Progresso = V.Progresso;
		C->Saude = V.Saude;
		C->Onde = static_cast<uint8>(V.Onde);
		C->bMorta = V.bMorta;
		C->bIrrigado = bIrrigado;
		const float HorasCiclo = static_cast<float>(M->DiasCicloEspecie(EspIdx) * CRES_HORAS_DIA);
		FCresPassos Passos;
		CRES_Simular(V, E, HorasCiclo, bLoja, bIrrigado, HoraAbs, Passos);
		C->KProximo = Passos.KProximo;
		C->KPronta = Passos.KPronta;
		C->KFlorida = Passos.KFlorida;
		C->KSede = Passos.KSede;
		C->bMorre = Passos.bMorre;
		C->KIdealProximo = CRES_PassosIdeais(Prog, CRES_MetaProximo(Prog, E), HorasCiclo, bLoja);
		C->KIdealPronta = CRES_PassosIdeais(Prog, MetaPronta, HorasCiclo, bLoja);
		C->KIdealFlorida = CRES_PassosIdeais(Prog, 1.f, HorasCiclo, bLoja);
	}
	// Passo K = K-esima hora cheia a partir de agora (o SimularHora roda quando o minuto do dia e multiplo de 60).
	auto Minutos = [HoraAbs, Agora](int32 K) -> int32 { return K < 0 ? -1 : (K == 0 ? 0 : (HoraAbs + K) * CRES_MIN_HORA - Agora); };
	// Com a agua atual nao chega: mostra o tempo de quem rega e avisa (bPrevisaoIdeal).
	Saida.bPrevisaoIdeal = !Saida.bPronta && C->KPronta < 0;
	Saida.bMorreSemAgua = C->bMorre && C->KPronta < 0 && !Saida.bPronta;
	Saida.MinPronta = Minutos(C->KPronta >= 0 ? C->KPronta : C->KIdealPronta);
	Saida.MinFlorida = Minutos(C->KFlorida >= 0 ? C->KFlorida : C->KIdealFlorida);
	Saida.MinSede = Minutos(C->KSede);
	if (Saida.Estagio == ECresEstagio::Florida && !E.bFolhagem)
		Saida.MinPassada = Minutos(FMath::Max(1, FMath::FloorToInt(E.DiasFlorida * CRES_HORAS_DIA - static_cast<float>(V.HorasFlorida)) + 1));
	if (Prog < 1.f) Saida.MinProximo = Minutos(C->KProximo >= 0 ? C->KProximo : C->KIdealProximo);
	else if (Saida.Estagio == ECresEstagio::Florida) Saida.MinProximo = Saida.MinPassada;
	return true;
}

FString ACrescimento::TextoTempo(int32 Minutos)
{
	if (Minutos <= 0) return TEXT("agora");
	if (Minutos < CRES_MIN_HORA) return FString::Printf(TEXT("%d min"), Minutos);
	if (Minutos < CRES_MIN_DIA)
	{
		// Horas com os minutos arredondados para cima de 10 em 10 ("2h 30"); hora cheia sem minutos ("3h").
		int32 H = Minutos / CRES_MIN_HORA;
		int32 Resto = (Minutos % CRES_MIN_HORA + 9) / 10 * 10;
		if (Resto >= CRES_MIN_HORA)
		{
			H++;
			Resto = 0;
		}
		if (H >= CRES_HORAS_DIA) return TEXT("1 dia");
		return Resto > 0 ? FString::Printf(TEXT("%dh %02d"), H, Resto) : FString::Printf(TEXT("%dh"), H);
	}
	int32 Dias = Minutos / CRES_MIN_DIA;
	int32 Horas = (Minutos % CRES_MIN_DIA + CRES_MIN_HORA - 1) / CRES_MIN_HORA;
	if (Horas >= CRES_HORAS_DIA)
	{
		Dias++;
		Horas = 0;
	}
	const TCHAR* Palavra = Dias > 1 ? TEXT("dias") : TEXT("dia");
	if (Dias >= 10 || Horas == 0) return FString::Printf(TEXT("%d %s"), Dias, Palavra);
	return FString::Printf(TEXT("%d %s %dh"), Dias, Palavra, Horas);
}

FString ACrescimento::TextoTempoReal(int32 Minutos) const
{
	if (!M || Minutos <= 0) return FString();
	const float Ritmo = static_cast<float>(M->VelocidadeTempo()) * M->CustomTimeDilation;
	if (Ritmo <= 0.f) return FString();
	const float Seg = static_cast<float>(Minutos) * CRES_SEG_POR_MINUTO / Ritmo;
	if (Seg < 60.f) return FString::Printf(TEXT("~%d s reais"), FMath::Max(1, FMath::CeilToInt(Seg)));
	if (Seg < 3600.f) return FString::Printf(TEXT("~%d min reais"), FMath::CeilToInt(Seg / 60.f));
	const int32 MinReais = FMath::CeilToInt(Seg / 60.f);
	return FString::Printf(TEXT("~%dh %02d reais"), MinReais / 60, MinReais % 60);
}

// ======================= atualizacao =======================

void ACrescimento::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M || !GetWorld()) return;
	const float Agora = static_cast<float>(GetWorld()->GetTimeSeconds());
	// As plantas so mudam de estagio na hora cheia (SimularHora): confere uma vez por hora de jogo.
	const int32 Hora = M->MinutoAbsoluto() / CRES_MIN_HORA;
	if (Hora != HoraVista)
	{
		VerificarProntas(HoraVista >= 0);
		HoraVista = Hora;
	}
	if (Pendentes.Num() > 0 && Agora - PendentesDesde >= CRES_AGRUPAR_S) SoltarAvisos();
	if (Agora >= ProximaMontagem)
	{
		ProximaMontagem = Agora + CRES_INTERVALO;
		MontarMarcadores();
	}
}

void ACrescimento::VerificarProntas(bool bAvisar)
{
	const int32 N = M->Vasos.Num();
	if (UltEstado.Num() != N)
	{
		const int32 Antes = FMath::Min(UltEstado.Num(), N);
		UltEstado.SetNum(N);
		UltChave.SetNum(N);
		for (int32 i = Antes; i < N; i++)
		{
			UltEstado[i] = 0;
			UltChave[i] = INDEX_NONE;
		}
	}
	const TArray<FEspecieFlor>& Catalogo = CatalogoEspecies();
	if (Catalogo.Num() == 0) return;
	for (int32 i = 0; i < N; i++)
	{
		const FVaso& V = M->Vasos[i];
		uint8 Estado = 0;
		int32 Chave = INDEX_NONE;
		const int32 EspIdx = FMath::Clamp(V.Esp, 0, FMath::Min(Catalogo.Num(), CRES_ESP_CHAVE) - 1);
		if (V.Onde == EOndeVaso::Bancada && !V.bMorta && M->Slots.IsValidIndex(V.Slot))
		{
			Estado = CRES_EhPronta(CRES_Estagio(V, Catalogo[EspIdx])) ? 2 : 1;
			Chave = V.Slot * CRES_ESP_CHAVE + EspIdx;
		}
		// Mesmo vaso, no mesmo lugar, que estava crescendo e agora esta pronto.
		if (bAvisar && Estado == 2 && UltEstado[i] == 1 && UltChave[i] == Chave)
		{
			const int32 Estufa = M->EstufaDeModulo(M->Slots[V.Slot].Modulo);
			if (Pendentes.Num() == 0 && GetWorld()) PendentesDesde = static_cast<float>(GetWorld()->GetTimeSeconds());
			Pendentes.FindOrAdd((FMath::Max(Estufa, -1) + 1) * CRES_ESP_CHAVE + EspIdx)++;
		}
		UltEstado[i] = Estado;
		UltChave[i] = Chave;
	}
}

void ACrescimento::SoltarAvisos()
{
	// "3 orquideas prontas na Estufa 2"; varias especies: "5 vasos prontos na Estufa 2"; muitas estufas: o total.
	TMap<int32, int32> PorEstufa;     // estufa + 1 -> vasos
	TMap<int32, int32> EspDaEstufa;   // estufa + 1 -> especie unica (-1 = mistura)
	int32 Total = 0;
	for (const auto& Par : Pendentes)
	{
		const int32 Est1 = Par.Key / CRES_ESP_CHAVE, Esp = Par.Key % CRES_ESP_CHAVE;
		PorEstufa.FindOrAdd(Est1) += Par.Value;
		if (const int32* Ja = EspDaEstufa.Find(Est1)) { if (*Ja != Esp) EspDaEstufa.Add(Est1, -1); }
		else EspDaEstufa.Add(Est1, Esp);
		Total += Par.Value;
	}
	Pendentes.Reset();
	PendentesDesde = -1.f;
	if (!M || Total <= 0) return;
	if (PorEstufa.Num() > CRES_MAX_AVISOS)
	{
		M->Avisar(FlorUI::Aviso(EFlorIcone::Flor, FString::Printf(TEXT("%d vasos prontos nas estufas"), Total)));
		return;
	}
	const TArray<FEspecieFlor>& Catalogo = CatalogoEspecies();
	for (const auto& Par : PorEstufa)
	{
		const int32 Estufa = Par.Key - 1, N = Par.Value;
		const FString Onde = M->EstufasInfo.IsValidIndex(Estufa) ? TEXT("na ") + M->EstufasInfo[Estufa].Nome : FString(TEXT("na estufa"));
		const int32 Esp = EspDaEstufa.FindRef(Par.Key);
		FString Texto;
		EFlorIcone Icone = EFlorIcone::Flor;
		if (Catalogo.IsValidIndex(Esp))
		{
			const FEspecieFlor& E = Catalogo[Esp];
			const bool bMasc = CRES_Masculino(E);
			const FString Nome = CRES_NomeEspecie(E, N);
			if (E.bFolhagem) Icone = EFlorIcone::Folha;
			if (N == 1 && Nome.EndsWith(TEXT("s"))) Texto = FString::Printf(TEXT("1 vaso de %s pronto %s"), *Nome, *Onde);
			else Texto = FString::Printf(TEXT("%d %s %s %s"), N, *Nome, N > 1 ? (bMasc ? TEXT("prontos") : TEXT("prontas")) : (bMasc ? TEXT("pronto") : TEXT("pronta")), *Onde);
		}
		else Texto = FString::Printf(TEXT("%d %s %s"), N, N > 1 ? TEXT("vasos prontos") : TEXT("vaso pronto"), *Onde);
		M->Avisar(FlorUI::Aviso(Icone, Texto));
	}
}

float ACrescimento::TopoDaPlanta(const FVaso& V) const
{
	// Altura da malha (bounds) na escala do lugar e do estagio, como no TransformDoSlot.
	const float Escala = M->Slots.IsValidIndex(V.Slot) ? M->Slots[V.Slot].Escala * M->EscalaEstagio(V) : 1.f;
	if (V.Grupo)
		if (const UStaticMesh* Malha = V.Grupo->GetStaticMesh())
		{
			const FBoxSphereBounds Limites = Malha->GetBounds();
			return FMath::Max(CRES_ALTURA_MIN, static_cast<float>(Limites.Origin.Z + Limites.BoxExtent.Z) * Escala);
		}
	return CRES_ALTURA_PADRAO * Escala;
}

void ACrescimento::MontarMarcadores()
{
	Marcadores.Reset();
	bMostrar = false;
	const APawn* Jog = UGameplayStatics::GetPlayerPawn(this, 0);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!Jog || !PC) return;
	// So dentro de uma estufa, e so os vasos dela (vidro e bancadas: nada aparece atravessando paredes).
	const int32 Estufa = M->EstufaEm(Jog->GetActorLocation());
	if (Estufa == INDEX_NONE) return;
	bMostrar = true;
	FVector Olho;
	FRotator Giro;
	PC->GetPlayerViewPoint(Olho, Giro);
	const FVector Frente = Giro.Vector();
	Candidatos.Reset();
	const float Raio2 = FMath::Square(CRES_DIST_SOME);
	for (int32 m = 0; m < M->Modulos.Num(); m++)
	{
		const FModulo& Mo = M->Modulos[m];
		if (Mo.bVitrine || M->EstufaDeModulo(m) != Estufa) continue;
		const float Alcance = CRES_DIST_SOME + static_cast<float>(Mo.Meia.Size());
		if (FVector::DistSquared(Mo.Centro, Olho) > static_cast<double>(Alcance * Alcance)) continue;   // bancada inteira longe
		for (const int32 s : Mo.Slots)
		{
			if (!M->Slots.IsValidIndex(s)) continue;
			const int32 Id = M->Slots[s].Vaso;
			if (!M->Vasos.IsValidIndex(Id) || M->Vasos[Id].Onde != EOndeVaso::Bancada) continue;
			const FVector D = M->Slots[s].Pos - Olho;
			const float Dist2 = static_cast<float>(D.SizeSquared());
			if (Dist2 > Raio2) continue;
			const float Dist = FMath::Sqrt(Dist2);
			const float Alinha = Dist > 1.f ? static_cast<float>(FVector::DotProduct(D, Frente)) / Dist : 1.f;
			if (Alinha < 0.f) continue;   // atras do jogador
			Candidatos.Add(TPair<int32, float>(Id, Dist * (1.f + CRES_PESO_OLHAR * (1.f - Alinha))));
		}
	}
	Candidatos.Sort([](const TPair<int32, float>& X, const TPair<int32, float>& Y) { return X.Value < Y.Value; });
	const int32 N = FMath::Min(Candidatos.Num(), CRES_MAX_MARCADORES);
	int32 Textos = 0;
	for (int32 k = 0; k < N; k++)
	{
		const int32 Id = Candidatos[k].Key;
		const FVaso& V = M->Vasos[Id];
		FCresPrevisao Pr;
		if (!Prever(V, Pr)) continue;
		FCresMarcador Mk;
		Mk.Vaso = Id;
		Mk.Pos = M->Slots[V.Slot].Pos + FVector(0.f, 0.f, TopoDaPlanta(V) + CRES_ACIMA_CM);
		Mk.Fracao = Pr.FracaoPronta;
		if (Pr.Estagio == ECresEstagio::Morta)
		{
			Mk.Tipo = 3;
			Mk.Cor = FlorUI::Cinza;
			Mk.Icone = EFlorIcone::Lixeira;
			Mk.Fracao = 1.f;
		}
		else if (Pr.bSede)
		{
			Mk.Tipo = 2;
			Mk.Cor = FlorUI::Vermelho;
			Mk.Icone = EFlorIcone::Gota;
			Mk.Texto = Pr.bParada ? TEXT("Parada") : TEXT("Regue!");
		}
		else if (Pr.Estagio == ECresEstagio::Passada)
		{
			Mk.Tipo = 4;
			Mk.Cor = FlorUI::Laranja;
			Mk.Icone = EFlorIcone::Carrinho;
			Mk.Texto = TEXT("Venda ja");
		}
		else if (Pr.bPronta)
		{
			Mk.Tipo = 1;
			Mk.Cor = Pr.bFolhagem ? FlorUI::VerdeClaro : (Pr.Estagio == ECresEstagio::Florida ? FlorUI::Rosa : FlorUI::Roxo);
			Mk.Icone = Pr.bFolhagem ? EFlorIcone::Folha : EFlorIcone::Flor;
			Mk.Texto = TEXT("Pronta!");
		}
		else
		{
			Mk.Tipo = 0;
			Mk.Cor = Pr.Estagio == ECresEstagio::Muda ? FlorUI::VerdeClaro : FlorUI::Verde;
			Mk.Icone = Pr.Estagio == ECresEstagio::Muda ? EFlorIcone::Muda : EFlorIcone::Folha;
			Mk.Texto = TextoTempo(Pr.MinPronta);
			Mk.bGota = Pr.bPrevisaoIdeal || (Pr.MinSede >= 0 && Pr.MinSede <= CRES_GOTA_LOGO_MIN);
		}
		const bool bPerto = FVector::Dist(Mk.Pos, Olho) < static_cast<double>(CRES_DIST_TEXTO);
		Mk.bTexto = !Mk.Texto.IsEmpty() && bPerto && Textos < CRES_MAX_TEXTOS;
		if (Mk.bTexto) Textos++;
		Marcadores.Add(Mk);
	}
	// Desenha do mais longe para o mais perto (o de perto fica por cima).
	const FVector OlhoAgora = Olho;
	Marcadores.Sort([OlhoAgora](const FCresMarcador& X, const FCresMarcador& Y)
	{
		return FVector::DistSquared(X.Pos, OlhoAgora) > FVector::DistSquared(Y.Pos, OlhoAgora);
	});
}

// ======================= desenho (FlorHUD) =======================

void ACrescimento::DesenharHUD(AHUD* Hud, UCanvas* Canvas)
{
	if (!M || !Hud || !Canvas || !GetWorld()) return;
	// Fade suave ao entrar/sair da estufa (a lista so muda a cada 0,5 s; a projecao e a cada quadro).
	AlfaGlobal = FMath::FInterpConstantTo(AlfaGlobal, bMostrar ? 1.f : 0.f, GetWorld()->GetDeltaSeconds(), CRES_FADE_VEL);
	if (AlfaGlobal <= 0.01f || Marcadores.Num() == 0) return;
	APlayerController* PC = Hud->GetOwningPlayerController();
	if (!PC) return;
	FVector Olho;
	FRotator Giro;
	PC->GetPlayerViewPoint(Olho, Giro);
	const FVector Frente = Giro.Vector();
	const FVector Direita = Giro.Quaternion().GetRightVector();
	// Pixels por cm a 1 cm da camera (px = Foco * tamanho / distancia), medido projetando 10 cm a 1 m de distancia.
	FVector2D T0, T1;
	if (!PC->ProjectWorldLocationToScreen(Olho + Frente * 100.f, T0, false) || !PC->ProjectWorldLocationToScreen(Olho + Frente * 100.f + Direita * 10.f, T1, false)) return;
	const float Foco = static_cast<float>(FVector2D::Distance(T0, T1)) * 10.f;
	const float S = FlorUI::Escala(Canvas);
	const float Pulso = 0.5f + 0.5f * FMath::Sin(static_cast<float>(GetWorld()->GetRealTimeSeconds()) * CRES_PULSO_BRILHO);
	for (const FCresMarcador& Mk : Marcadores)
	{
		const FVector D = Mk.Pos - Olho;
		const float Prof = static_cast<float>(FVector::DotProduct(D, Frente));
		if (Prof < CRES_PERTO_CAMERA) continue;
		const float Dist = static_cast<float>(D.Size());
		const float Alfa = AlfaGlobal * (1.f - FMath::Clamp((Dist - CRES_DIST_CHEIA) / (CRES_DIST_SOME - CRES_DIST_CHEIA), 0.f, 1.f));
		if (Alfa <= 0.01f) continue;
		FVector2D Tela;
		if (!PC->ProjectWorldLocationToScreen(Mk.Pos, Tela, false)) continue;
		const float CX = static_cast<float>(Tela.X), CY = static_cast<float>(Tela.Y);
		const float R = FMath::Clamp(CRES_RAIO_CM * Foco / FMath::Max(Dist, 1.f), CRES_RAIO_MIN * S, CRES_RAIO_MAX * S);
		if (CX < -R || CY < -R || CX > Canvas->ClipX + R || CY > Canvas->ClipY + R) continue;
		const float Esp = FMath::Max(2.f, R * 0.22f);
		// Brilho pulsando em volta do "Pronta!".
		if (Mk.Tipo == 1) FlorUI::Circulo(Canvas, CX, CY, R * (1.3f + 0.25f * Pulso), FlorUI::ComAlfa(Mk.Cor, 0.3f * Alfa * (0.4f + 0.6f * Pulso)), CRES_LADOS);
		FlorUI::Circulo(Canvas, CX, CY, R, FlorUI::ComAlfa(FlorUI::Painel, 0.82f * Alfa), CRES_LADOS);
		FlorUI::Anel(Canvas, CX, CY, R, Esp, FlorUI::ComAlfa(FlorUI::Branco, 0.16f * Alfa), 1.f, CRES_LADOS);
		FlorUI::Anel(Canvas, CX, CY, R, Esp, FlorUI::ComAlfa(Mk.Cor, Alfa), Mk.Fracao, CRES_LADOS);
		FlorUI::Icone(Canvas, Mk.Icone, CX, CY, (R - Esp) * 1.45f, FLinearColor(1.f, 1.f, 1.f, Alfa));
		if (!Mk.bTexto) continue;
		// Pilula com o tempo embaixo do anel: verde "Pronta!", vermelha "Regue!", laranja "Venda ja", escura com o tempo.
		const float Tam = FlorUI::TAM_PEQUENO * S * FMath::Clamp(R / (CRES_RAIO_MAX * S) * 1.1f, 0.8f, 1.05f);
		const float LargTexto = FlorUI::Largura(Canvas, Mk.Texto, Tam);
		const float LargGota = Mk.bGota ? Tam * 1.1f : 0.f;
		const float PilW = LargTexto + LargGota + Tam * 0.8f, PilH = Tam * 1.35f;
		const float PilX = CX - PilW * 0.5f, PilY = CY + R + 3.f * S;
		const FLinearColor Fundo = Mk.Tipo == 1 ? FlorUI::Verde : (Mk.Tipo == 2 ? FlorUI::Vermelho : (Mk.Tipo == 4 ? FlorUI::Laranja : FlorUI::Painel));
		FlorUI::RetanguloRedondo(Canvas, PilX, PilY, PilW, PilH, PilH * 0.5f, FlorUI::ComAlfa(Fundo, 0.92f * Alfa));
		if (Mk.bGota) FlorUI::Icone(Canvas, EFlorIcone::Gota, PilX + Tam * 0.4f + LargGota * 0.45f, PilY + PilH * 0.5f, Tam * 0.95f, FLinearColor(1.f, 1.f, 1.f, Alfa));
		FlorUI::Texto(Canvas, Mk.Texto, PilX + Tam * 0.4f + LargGota, PilY + (PilH - Tam) * 0.5f - Tam * 0.05f, Tam,
			FlorUI::ComAlfa(Mk.Tipo == 0 ? FlorUI::Creme : FlorUI::Branco, Alfa), EFlorAlinha::Esquerda, false);
	}
}
