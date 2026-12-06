// Gestao da floricultura (agente GESTAO): livro caixa por categoria e por dia, desperdicios, consumo de agua e luz
// e validade das flores de corte na camara fria. So registra; o saldo continua no AMundoFlor.
#include "Gestao.h"
#include "MundoFlor.h"
#include "FlorEspecies.h"
#include "BuqueCatalogo.h"
#include "Loja.h"
#include "Deposito.h"
#include "FlorUI.h"

namespace
{
	// ---------- tarifas (R$) ----------
	// Tarifas reais (referencia):
	// Energia: tarifa media da classe "Comercial, servicos e outras" no Brasil em dez/2025 = R$ 828,28/MWh
	// (MME, Informativo Tarifario do Setor Eletrico 2025, Tabela 7); com ICMS, PIS e COFINS na conta fica ~R$ 1,00/kWh.
	constexpr float GES_TARIFA_KWH_REAL = 1.0f;
	// Agua: receita media de agua na regiao Sul em 2024 = R$ 7,12/m3 (SINISA 2025, abastecimento de agua, IFA1001);
	// a conta comercial soma o esgoto (~70% da agua) e fica ~R$ 12/m3.
	constexpr float GES_TARIFA_M3_REAL = 12.f;
	// Fator de jogo: o consumo e medido de verdade (cargas e litros reais), mas a economia do jogo e menor que a de uma
	// floricultura real desse tamanho. Num dia comum (loja + as 6 estufas iniciais, 3 pulsos de irrigacao) o consumo
	// medido da ~123 kWh e ~10,4 m3 = ~R$ 248 com as tarifas reais; x 0,073 fica ~R$ 18/dia, a conta fixa de antes.
	// Para deixar a conta mais pesada ou mais leve, mude so este fator.
	constexpr float GES_FATOR_JOGO = 0.073f;
	constexpr float GES_TARIFA_KWH = GES_TARIFA_KWH_REAL * GES_FATOR_JOGO;   // R$ 0,073/kWh no jogo
	constexpr float GES_TARIFA_M3 = GES_TARIFA_M3_REAL * GES_FATOR_JOGO;     // R$ 0,88/m3 no jogo

	// ---------- cargas eletricas (W eletricos estimados de equipamentos reais) ----------
	constexpr float GES_LOJA_W = 440.f;          // 10 paineis LED de 40 W + 3 pendentes de 12 W na mesa de buques
	constexpr float GES_FACHADA_W = 120.f;       // letreiro e 2 refletores LED da fachada (so a noite)
	constexpr float GES_DEP_W = 180.f;           // 5 luminarias tubulares LED 2 x 18 W no deposito
	constexpr float GES_CAMARA_COMP_W = 1300.f;  // unidade condensadora ~1,5 HP para ~55 m3 a +4 C
	constexpr float GES_CAMARA_CICLO = 0.5f;     // compressor liga metade do tempo com a porta fechada
	constexpr float GES_CAMARA_EVAP_W = 140.f;   // 2 ventiladores do evaporador (sempre ligados)
	constexpr float GES_CAMARA_LUZ_W = 72.f;     // 4 luminarias estanques de 18 W (acendem com a porta aberta)
	constexpr float GES_GELADEIRA_W = 450.f;     // geladeira expositora de 2 portas da loja
	constexpr float GES_GELADEIRA_CICLO = 0.5f;
	constexpr float GES_EXAUSTOR_W = 900.f;      // exaustor axial 50 pol, motor de 1 cv (0,75 kW no eixo)
	constexpr float GES_FOTO_W = 30.f;           // refletor LED de fotoperiodo (1 a cada 3 m nas passagens laterais)
	constexpr float GES_BOMBA_W = 900.f;         // bomba centrifuga de 1 cv da central de irrigacao
	constexpr float GES_ABRE = 7.5f, GES_FECHA = 19.f;                  // luzes da loja e do deposito
	constexpr float GES_NOITE_INI = 17.75f, GES_NOITE_FIM = 6.25f;      // fachada (igual a luz de fora da loja)
	constexpr float GES_EXAUSTOR_INI = 9.5f, GES_EXAUSTOR_FIM = 17.5f;  // mesmo horario do AEstufas
	constexpr float GES_FOTO_INI = 18.f, GES_FOTO_FIM = 22.f;           // dia longo: +4 h de luz depois do por do sol
	constexpr float GES_VAO_M = 8.f, GES_MODULO_M = 3.f;                // vao das estufas e passo das luminarias

	// ---------- agua ----------
	constexpr float GES_DOSE_PULSO = 0.5f;       // L por furo de bancada em cada pulso de 25 min dos microaspersores
	constexpr float GES_PULSO_MIN = 25.f;        // duracao do pulso (MundoJogo.cpp)
	constexpr float GES_REGADOR_L = 0.8f;        // L por vaso no regador (MundoJogo.cpp)
	constexpr float GES_REGADOR_AGUA = 0.4f;     // agua do vaso (0..1) que o regador repoe

	// ---------- desperdicio ----------
	constexpr float GES_VASO_SUBSTRATO = 3.5f;   // vaso plastico pote 15 + 1,3 L de substrato que vao fora com a planta
	constexpr float GES_PASSADA_PERDA = 3.f;     // florida vale 4x a passada (MultEstagio): perde 3x o preco de agora
	constexpr int32 GES_DIAS_MAX = 35;           // dias guardados no save
	constexpr int32 GES_JUNTAR_MIN = 60;         // entradas no mesmo lote se chegam com menos de 1 h de diferenca

	/**
	 * Validade das flores de corte na camara fria (+4 C, em balde com agua): dias bons e dias ate perder tudo.
	 * Referencia: GCCA Commodity Storage & Handling Manual, Floral and Nursery Stock (rev. 2024): rosa em agua a
	 * 0,6-2 C dura 4-5 dias (1-2 semanas a seco a 0 C); gerbera 1-2 semanas a 1-4 C; lirio 2-3 semanas a 0-2 C;
	 * tulipa 2-3 semanas a -0,6-0,6 C; crisantemo e cravo 2-4 semanas a -0,6-0,6 C; eucalipto 1-3 semanas e aspargo
	 * 2-3 semanas a 2-4 C. A +4 C e com agua a vida e menor que a da tabela (que e a melhor temperatura).
	 */
	struct FGesValidade
	{
		const TCHAR* Forma;
		float Bons;
		float Max;
	};
	const FGesValidade GES_VALIDADE[] = {
		{ TEXT("rosa"), 5.f, 9.f }, { TEXT("girassol"), 5.f, 8.f }, { TEXT("gerbera"), 6.f, 10.f }, { TEXT("lirio"), 8.f, 13.f },
		{ TEXT("lisianthus"), 7.f, 12.f }, { TEXT("alstroemeria"), 8.f, 14.f }, { TEXT("tulipa"), 4.f, 7.f },
		{ TEXT("crisantemo"), 12.f, 20.f }, { TEXT("cravo"), 12.f, 20.f }, { TEXT("eucalipto"), 10.f, 18.f },
		{ TEXT("gipsofila"), 5.f, 9.f }, { TEXT("aspargo"), 10.f, 16.f }, { TEXT("ruscus"), 14.f, 24.f }, { TEXT("solidago"), 7.f, 12.f },
	};

	bool GesValidade(const FItemBuque& It, float& DBons, float& DMax)
	{
		if (!It.bRefrigerado) return false;
		for (const FGesValidade& V : GES_VALIDADE)
			if (FCString::Stricmp(It.Forma, V.Forma) == 0)
			{
				DBons = V.Bons;
				DMax = V.Max;
				return true;
			}
		DBons = 6.f;
		DMax = 10.f;
		return true;
	}

	bool GesEntre(float Hora, float Ini, float Fim)
	{
		return Ini <= Fim ? (Hora >= Ini && Hora < Fim) : (Hora >= Ini || Hora < Fim);
	}

	/** Mesmo alvo do pulso de irrigacao do AMundoFlor (MundoJogo.cpp, PulsoIrrigacao). */
	float GesAlvoPulso(const FEspecieFlor& E)
	{
		return FMath::Min(E.AguaMax, (E.AguaMin + E.AguaMax) * 0.5f + 0.1f);
	}

	const FEspecieFlor& GesEsp(int32 I)
	{
		const TArray<FEspecieFlor>& C = CatalogoEspecies();
		return C[FMath::Clamp(I, 0, C.Num() - 1)];
	}
}

// ======================= inicio =======================

void UGestao::Iniciar(AMundoFlor* Mundo)
{
	M = Mundo;
	Dias.Reset();
	Dias.AddDefaulted();
	Zerar(Dias[0], M ? M->DiaJogo() : 1);
	Zerar(Total, 0);
	Lotes.Reset();
}

void UGestao::Zerar(FDiaGestao& D, int32 Dia)
{
	D.Dia = Dia;
	D.Cat.Init(0.f, static_cast<int32>(ECatFin::Num));
	D.DQtd.Init(0.f, static_cast<int32>(EDesp::Num));
	D.DReais.Init(0.f, static_cast<int32>(EDesp::Num));
	D.Litros = D.LitrosDesp = D.KWh = D.KWhDesp = 0.f;
	D.Clientes = 0;
}

void UGestao::Somar(FDiaGestao& A, const FDiaGestao& B)
{
	if (A.Cat.Num() < static_cast<int32>(ECatFin::Num)) A.Cat.SetNumZeroed(static_cast<int32>(ECatFin::Num));
	if (A.DQtd.Num() < static_cast<int32>(EDesp::Num)) A.DQtd.SetNumZeroed(static_cast<int32>(EDesp::Num));
	if (A.DReais.Num() < static_cast<int32>(EDesp::Num)) A.DReais.SetNumZeroed(static_cast<int32>(EDesp::Num));
	for (int32 i = 0; i < A.Cat.Num() && i < B.Cat.Num(); i++) A.Cat[i] += B.Cat[i];
	for (int32 i = 0; i < A.DQtd.Num() && i < B.DQtd.Num(); i++) A.DQtd[i] += B.DQtd[i];
	for (int32 i = 0; i < A.DReais.Num() && i < B.DReais.Num(); i++) A.DReais[i] += B.DReais[i];
	A.Litros += B.Litros;
	A.LitrosDesp += B.LitrosDesp;
	A.KWh += B.KWh;
	A.KWhDesp += B.KWhDesp;
	A.Clientes += B.Clientes;
}

// ======================= registrar =======================

void UGestao::Somar(ECatFin Cat, float Valor)
{
	if (Dias.Num() == 0 || Valor == 0.f || Cat >= ECatFin::Num) return;
	const int32 I = static_cast<int32>(Cat);
	FDiaGestao& D = Dias.Last();
	if (!D.Cat.IsValidIndex(I)) D.Cat.SetNumZeroed(static_cast<int32>(ECatFin::Num));
	if (!Total.Cat.IsValidIndex(I)) Total.Cat.SetNumZeroed(static_cast<int32>(ECatFin::Num));
	D.Cat[I] += Valor;
	Total.Cat[I] += Valor;
}

void UGestao::ProximoComo(ECatFin Cat, ECatFin CatParte, float Parte)
{
	bProximo = true;
	Proximo = Cat;
	ProximoParte = CatParte;
	ParteProximo = FMath::Max(0.f, Parte);
}

ECatFin UGestao::Classificar(const FString& Motivo, bool bEntrada) const
{
	if (bEntrada)
	{
		if (Motivo.Contains(TEXT("maco"))) return ECatFin::Macos;
		if (Motivo.Contains(TEXT("acessorio"))) return ECatFin::Acessorios;
		if (Motivo.Contains(TEXT("atacado"))) return ECatFin::Atacado;
		if (Motivo.Contains(TEXT("vaso"))) return ECatFin::VendaVasos;
		return ECatFin::Buques;   // hoje so os buques usam M->Receber
	}
	if (Motivo.Contains(TEXT("muda")) || Motivo.Contains(TEXT("substrato")) || Motivo.Contains(TEXT("terra"))) return ECatFin::Mudas;
	if (Motivo.Contains(TEXT("Lote")) || Motivo.Contains(TEXT("estufa"))) return ECatFin::Construcao;
	if (Motivo.Contains(TEXT("encomenda"))) return ECatFin::Encomendas;
	if (Motivo.Contains(TEXT("frete"))) return ECatFin::Frete;
	if (Motivo.Contains(TEXT("aluguel"))) return ECatFin::Aluguel;
	if (Motivo.Contains(TEXT("diaria")) || Motivo.Contains(TEXT("salario"))) return ECatFin::Salario;
	return ECatFin::Outros;
}

void UGestao::AoPagar(float Valor, const FString& Motivo)
{
	if (Valor <= 0.f) return;
	if (bProximo)
	{
		bProximo = false;
		const float Parte = FMath::Min(ParteProximo, Valor);
		Somar(ProximoParte, Parte);
		Somar(Proximo, Valor - Parte);
		return;
	}
	Somar(Classificar(Motivo, false), Valor);
}

void UGestao::AoReceber(float Valor, const FString& Motivo)
{
	if (Valor <= 0.f) return;
	ECatFin Cat = Classificar(Motivo, true);
	if (bProximo)
	{
		bProximo = false;
		Cat = UGestao::EhReceita(Proximo) ? Proximo : Cat;
	}
	Somar(Cat, Valor);
	if (Cat != ECatFin::Atacado && Dias.Num() > 0)
	{
		Dias.Last().Clientes++;
		Total.Clientes++;
	}
}

void UGestao::Receita(ECatFin Cat, float Bruto, float Descontos)
{
	Somar(Cat, Bruto);
	Somar(ECatFin::Impostos, Descontos);
	if (Cat != ECatFin::Atacado && Dias.Num() > 0)
	{
		Dias.Last().Clientes++;
		Total.Clientes++;
	}
}

void UGestao::Gasto(ECatFin Cat, float Valor)
{
	Somar(Cat, Valor);
}

void UGestao::Desperdicio(EDesp Tipo, float Quantidade, float ValorReais)
{
	const int32 I = static_cast<int32>(Tipo);
	if (Dias.Num() == 0 || I < 0 || I >= static_cast<int32>(EDesp::Num)) return;
	for (FDiaGestao* D : { &Dias.Last(), &Total })
	{
		if (!D->DQtd.IsValidIndex(I)) D->DQtd.SetNumZeroed(static_cast<int32>(EDesp::Num));
		if (!D->DReais.IsValidIndex(I)) D->DReais.SetNumZeroed(static_cast<int32>(EDesp::Num));
		D->DQtd[I] += Quantidade;
		D->DReais[I] += ValorReais;
	}
}

// ======================= agua =======================

void UGestao::AoPulsoIrrigacao()
{
	if (!M || Dias.Num() == 0) return;
	// Cada furo de bancada recebe a dose do microaspersor; o que o vaso nao absorve (ja estava molhado), o que cai em
	// furo vazio e o que cai em planta morta escorre a toa.
	float Litros = 0.f, Desp = 0.f;
	for (const FModulo& Mod : M->Modulos)
	{
		if (Mod.bVitrine || !M->ModuloIrrigado(Mod)) continue;   // irrigacao por estufa: so as ligadas recebem o pulso
		for (int32 s : Mod.Slots)
		{
			const int32 Id = M->Slots.IsValidIndex(s) ? M->Slots[s].Vaso : INDEX_NONE;
			if (!M->Vasos.IsValidIndex(Id) || M->Vasos[Id].bMorta || M->Vasos[Id].Onde != EOndeVaso::Bancada)
			{
				Litros += GES_DOSE_PULSO;
				Desp += GES_DOSE_PULSO;
				continue;
			}
			const FVaso& V = M->Vasos[Id];
			const float Util = FMath::Max(0.f, GesAlvoPulso(GesEsp(V.Esp)) - V.Agua) * 2.f;   // mesmo calculo do LitrosHoje
			const float Dose = FMath::Max(GES_DOSE_PULSO, Util);
			Litros += Dose;
			Desp += Dose - Util;
		}
	}
	FDiaGestao& D = Dias.Last();
	D.Litros += Litros;
	D.LitrosDesp += Desp;
	Total.Litros += Litros;
	Total.LitrosDesp += Desp;
	Desperdicio(EDesp::Agua, Desp, Desp * GES_TARIFA_M3 / 1000.f);
	FracaoDespPulso = Litros > 0.f ? Desp / Litros : 0.f;
	VazaoLh = Litros / (GES_PULSO_MIN / 60.f);
}

void UGestao::AoRegarVaso(int32 VasoId)
{
	if (!M || Dias.Num() == 0 || !M->Vasos.IsValidIndex(VasoId)) return;
	const FVaso& V = M->Vasos[VasoId];
	// O regador poe 0,8 L; so aproveita o que cabe ate a agua maxima da especie, o resto escorre pelo furo do vaso.
	const float Cabe = FMath::Clamp(GesEsp(V.Esp).AguaMax - V.Agua, 0.f, GES_REGADOR_AGUA) / GES_REGADOR_AGUA;
	const float Desp = GES_REGADOR_L * (1.f - Cabe);
	FDiaGestao& D = Dias.Last();
	D.Litros += GES_REGADOR_L;
	D.LitrosDesp += Desp;
	Total.Litros += GES_REGADOR_L;
	Total.LitrosDesp += Desp;
	if (Desp > 0.f) Desperdicio(EDesp::Agua, Desp, Desp * GES_TARIFA_M3 / 1000.f);
}

void UGestao::AoGotejar(float Litros, float LitrosDesp)
{
	// Registro de gotejo das fileiras e botoeira das estufas (agente IRRIGACAO MANUAL): mesma conta de agua do dia.
	if (!M || Dias.Num() == 0 || Litros <= 0.f) return;
	const float Desp = FMath::Clamp(LitrosDesp, 0.f, Litros);
	FDiaGestao& D = Dias.Last();
	D.Litros += Litros;
	D.LitrosDesp += Desp;
	Total.Litros += Litros;
	Total.LitrosDesp += Desp;
	if (Desp > 0.f) Desperdicio(EDesp::Agua, Desp, Desp * GES_TARIFA_M3 / 1000.f);
}

float UGestao::CustoAguaDia() const
{
	return Dias.Num() > 0 ? Dias.Last().Litros * GES_TARIFA_M3 / 1000.f : 0.f;
}

float UGestao::CustoLuzDia() const
{
	return Dias.Num() > 0 ? Dias.Last().KWh * GES_TARIFA_KWH : 0.f;
}

float UGestao::TarifaKWh() { return GES_TARIFA_KWH; }
float UGestao::TarifaM3() { return GES_TARIFA_M3; }

// ======================= luz (energia por minuto) =======================

int32 UGestao::EstufaDoModulo(int32 Modulo) const
{
	if (!M || !M->Modulos.IsValidIndex(Modulo)) return INDEX_NONE;
	// Centro do modulo em cm Unreal (X = z Unity, Y = x Unity).
	const FVector& C = M->Modulos[Modulo].Centro;
	const float XU = static_cast<float>(C.Y) / 100.f, ZU = static_cast<float>(C.X) / 100.f;
	for (int32 e = 0; e < M->EstufasInfo.Num(); e++)
	{
		const FEstufaInfo& E = M->EstufasInfo[e];
		if (XU >= E.MinX && XU <= E.MaxX && ZU <= E.FrenteZ + 0.5f && ZU >= E.FrenteZ - E.Comprimento - 0.5f) return e;
	}
	return INDEX_NONE;
}

void UGestao::ContarVivas()
{
	if (!M) return;
	VivasPorEstufa.Init(0, M->EstufasInfo.Num());
	for (const FVaso& V : M->Vasos)
	{
		if (V.bMorta || V.Onde != EOndeVaso::Bancada || !M->Slots.IsValidIndex(V.Slot)) continue;
		const int32 E = EstufaDoModulo(M->Slots[V.Slot].Modulo);
		if (VivasPorEstufa.IsValidIndex(E)) VivasPorEstufa[E]++;
	}
}

void UGestao::AoMinuto()
{
	if (!M || Dias.Num() == 0) return;
	const float Hora = (M->MinutoTotal % 1440) / 60.f;
	const bool bAberta = GesEntre(Hora, GES_ABRE, GES_FECHA);
	float W = 0.f, WDesp = 0.f;
	if (bAberta) W += GES_LOJA_W + GES_DEP_W;
	if (GesEntre(Hora, GES_NOITE_INI, GES_NOITE_FIM)) W += GES_FACHADA_W;
	W += GES_GELADEIRA_W * GES_GELADEIRA_CICLO;

	// Camara fria: porta aberta faz o compressor trabalhar direto (o extra e desperdicio); vazia, tudo e desperdicio.
	ADeposito* Dep = M->Loja ? M->Loja->Deposito() : nullptr;
	const bool bPorta = Dep && Dep->CamaraAberta();
	const float Camara = GES_CAMARA_COMP_W * GES_CAMARA_CICLO + GES_CAMARA_EVAP_W;
	const float Extra = bPorta ? GES_CAMARA_COMP_W * (1.f - GES_CAMARA_CICLO) + GES_CAMARA_LUZ_W : 0.f;
	W += Camara + Extra;
	WDesp += Extra;
	int32 Hastes = 0;
	for (const FItemBuque& It : CatalogoBuque())
		if (It.bRefrigerado) Hastes += M->Estoque(It.Id);
	if (Hastes == 0) WDesp += Camara;

	// Estufas: exaustores (1 por vao) e luminarias de fotoperiodo; sem planta viva, gastam a toa.
	const bool bExaustor = GesEntre(Hora, GES_EXAUSTOR_INI, GES_EXAUSTOR_FIM);
	const bool bFoto = GesEntre(Hora, GES_FOTO_INI, GES_FOTO_FIM);
	if (VivasPorEstufa.Num() != M->EstufasInfo.Num()) ContarVivas();
	for (int32 e = 0; e < M->EstufasInfo.Num(); e++)
	{
		const FEstufaInfo& E = M->EstufasInfo[e];
		const int32 Vaos = FMath::Max(1, FMath::RoundToInt((E.MaxX - E.MinX) / GES_VAO_M));
		float WE = 0.f;
		if (bExaustor) WE += Vaos * GES_EXAUSTOR_W;
		if (bFoto) WE += 2 * Vaos * FMath::Max(1, FMath::FloorToInt(E.Comprimento / GES_MODULO_M)) * GES_FOTO_W;
		W += WE;
		if (VivasPorEstufa.IsValidIndex(e) && VivasPorEstufa[e] == 0) WDesp += WE;
	}
	// Bomba da irrigacao durante o pulso: a parte da agua que escorre a toa tambem e energia a toa.
	if (M->Irrigando())
	{
		W += GES_BOMBA_W;
		WDesp += GES_BOMBA_W * FracaoDespPulso;
	}
	else VazaoLh = 0.f;

	PotenciaW = W;
	const float KWh = W / 60000.f, KWhDesp = WDesp / 60000.f;
	FDiaGestao& D = Dias.Last();
	D.KWh += KWh;
	D.KWhDesp += KWhDesp;
	Total.KWh += KWh;
	Total.KWhDesp += KWhDesp;
	if (KWhDesp > 0.f) Desperdicio(EDesp::Luz, KWhDesp, KWhDesp * GES_TARIFA_KWH);

	if (M->MinutoTotal % 60 == 0) AoHora();
}

// ======================= de hora em hora: plantas e validade =======================

void UGestao::AoHora()
{
	ContarVivas();
	PlantasPassadas();
	Sincronizar();
}

void UGestao::PlantasPassadas()
{
	if (!M) return;
	// Florida que passou do ponto nesta hora sem ser vendida: perde 3/4 do valor (MultEstagio passada = 0,25).
	for (const FVaso& V : M->Vasos)
	{
		if (V.Onde == EOndeVaso::Fora || V.bMorta || V.Progresso < 1.f) continue;
		const FEspecieFlor& E = GesEsp(V.Esp);
		if (E.bFolhagem) continue;
		const float Limite = E.DiasFlorida * 24.f;
		if (V.HorasFlorida > Limite && V.HorasFlorida - 1 <= Limite)
			Desperdicio(EDesp::Plantas, 1.f, M->Preco(V) * GES_PASSADA_PERDA);
	}
}

void UGestao::AoMorrer(int32 VasoId)
{
	if (!M || !M->Vasos.IsValidIndex(VasoId)) return;
	Desperdicio(EDesp::Plantas, 1.f, GesEsp(M->Vasos[VasoId].Esp).PrecoMuda);
}

void UGestao::AoDescartarVaso(int32 VasoId)
{
	if (!M || !M->Vasos.IsValidIndex(VasoId)) return;
	Desperdicio(EDesp::Vasos, 1.f, GES_VASO_SUBSTRATO);
}

void UGestao::Sincronizar()
{
	if (!M) return;
	const int32 Agora = M->MinutoTotal;
	for (const FItemBuque& It : CatalogoBuque())
	{
		float DBons = 0.f, DMax = 0.f;
		if (!GesValidade(It, DBons, DMax)) continue;
		const FString Id(It.Id);
		const int32 Est = M->Estoque(Id);
		int32 Soma = 0;
		int32 UltimoLote = INDEX_NONE;
		for (int32 k = 0; k < Lotes.Num(); k++)
			if (Lotes[k].Item == Id)
			{
				Soma += Lotes[k].Qtd;
				UltimoLote = k;
			}
		if (Est > Soma)
		{
			// Chegou mercadoria (ou voltou um maco): lote novo, ou junta com o que chegou ha pouco.
			if (UltimoLote != INDEX_NONE && Agora - Lotes[UltimoLote].Entrada < GES_JUNTAR_MIN)
			{
				Lotes[UltimoLote].Qtd += Est - Soma;
				Lotes[UltimoLote].Inicial += Est - Soma;
			}
			else
			{
				FLoteCorte L;
				L.Item = Id;
				L.Qtd = L.Inicial = Est - Soma;
				L.Entrada = Agora;
				Lotes.Add(L);
			}
		}
		else if (Est < Soma)
		{
			// Foi usado em buque ou maco: sai primeiro o mais velho (FIFO, como na camara de verdade).
			int32 Falta = Soma - Est;
			for (int32 k = 0; k < Lotes.Num() && Falta > 0; k++)
			{
				if (Lotes[k].Item != Id) continue;
				const int32 Tira = FMath::Min(Falta, Lotes[k].Qtd);
				Lotes[k].Qtd -= Tira;
				Falta -= Tira;
			}
		}
	}
	Lotes.RemoveAll([](const FLoteCorte& L) { return L.Qtd <= 0; });
}

void UGestao::Envelhecer()
{
	if (!M) return;
	Sincronizar();
	const int32 Agora = M->MinutoTotal;
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	int32 Perdidas = 0;
	for (FLoteCorte& L : Lotes)
	{
		const int32 I = IndiceItemBuque(L.Item);
		float DBons = 0.f, DMax = 0.f;
		if (!Catalogo.IsValidIndex(I) || !GesValidade(Catalogo[I], DBons, DMax)) continue;
		const float Idade = (Agora - L.Entrada) / 1440.f;
		if (Idade <= DBons) continue;
		// Perda gradual: depois dos dias bons, o lote murcha em linha reta ate sumir no dia maximo.
		const float Resta = Idade >= DMax ? 0.f : L.Inicial * (1.f - (Idade - DBons) / FMath::Max(1.f, DMax - DBons));
		const int32 Tira = FMath::Clamp(L.Qtd - FMath::CeilToInt(Resta), 0, L.Qtd);
		if (Tira <= 0 || !M->MudarEstoque(L.Item, -Tira)) continue;
		L.Qtd -= Tira;
		Perdidas += Tira;
		Desperdicio(EDesp::Flores, static_cast<float>(Tira), Tira * Catalogo[I].Custo);
	}
	Lotes.RemoveAll([](const FLoteCorte& L) { return L.Qtd <= 0; });
	if (Perdidas > 0)
		M->Avisar(FString::Printf(TEXT("Camara fria: %d hastes murcharam e foram para o lixo."), Perdidas));
}

// ======================= fechamento do dia =======================

void UGestao::FecharDia()
{
	if (!M) return;
	Envelhecer();
	Dias.AddDefaulted();
	Zerar(Dias.Last(), M->DiaJogo());
	while (Dias.Num() > GES_DIAS_MAX) Dias.RemoveAt(0);
}

// ======================= consultas =======================

FDiaGestao UGestao::SomaDias(int32 N, int32 Pular) const
{
	FDiaGestao S;
	Zerar(S, Dias.Num() > 0 ? Dias.Last().Dia : 1);
	for (int32 k = Pular; k < Pular + N; k++)
		if (const FDiaGestao* D = DiaAtras(k)) Somar(S, *D);
	return S;
}

float UGestao::Entradas(const FDiaGestao& D)
{
	float S = 0.f;
	for (int32 i = 0; i < D.Cat.Num(); i++)
		if (EhReceita(static_cast<ECatFin>(i))) S += D.Cat[i];
	return S;
}

float UGestao::Saidas(const FDiaGestao& D)
{
	float S = 0.f;
	for (int32 i = 0; i < D.Cat.Num() && i < static_cast<int32>(ECatFin::Num); i++)
		if (!EhReceita(static_cast<ECatFin>(i))) S += D.Cat[i];
	return S;
}

const TCHAR* UGestao::NomeCat(ECatFin C)
{
	switch (C)
	{
	case ECatFin::VendaVasos: return TEXT("Vasos");
	case ECatFin::Buques: return TEXT("Buques");
	case ECatFin::Macos: return TEXT("Macos avulsos");
	case ECatFin::Atacado: return TEXT("Atacado");
	case ECatFin::Encomendas: return TEXT("Encomendas");
	case ECatFin::Mudas: return TEXT("Mudas e vasos");
	case ECatFin::Agua: return TEXT("Agua");
	case ECatFin::Energia: return TEXT("Energia");
	case ECatFin::Salario: return TEXT("Ajudante");
	case ECatFin::Frete: return TEXT("Frete");
	case ECatFin::Construcao: return TEXT("Estufas");
	case ECatFin::Aluguel: return TEXT("Aluguel");
	case ECatFin::Impostos: return TEXT("Impostos");
	case ECatFin::Acessorios: return TEXT("Acessorios");
	default: return TEXT("Outros");
	}
}

FLinearColor UGestao::CorCat(ECatFin C)
{
	// Paleta unica do FlorUI (receitas e gastos aparecem em graficos separados).
	switch (C)
	{
	case ECatFin::VendaVasos: return FlorUI::Verde;
	case ECatFin::Buques: return FlorUI::Rosa;
	case ECatFin::Macos: return FlorUI::Laranja;
	case ECatFin::Atacado: return FlorUI::Azul;
	case ECatFin::Encomendas: return FlorUI::Coral;
	case ECatFin::Mudas: return FlorUI::VerdeClaro;
	case ECatFin::Agua: return FlorUI::Azul;
	case ECatFin::Energia: return FlorUI::Amarelo;
	case ECatFin::Salario: return FlorUI::Roxo;
	case ECatFin::Frete: return FlorUI::Laranja;
	case ECatFin::Construcao: return FlorUI::Verde;
	case ECatFin::Aluguel: return FlorUI::Vermelho;
	case ECatFin::Impostos: return FlorUI::Cinza;
	case ECatFin::Acessorios: return FlorUI::Roxo;
	default: return FlorUI::CremeEscuro;
	}
}

const TCHAR* UGestao::NomeDesp(EDesp D)
{
	switch (D)
	{
	case EDesp::Flores: return TEXT("Flores de corte");
	case EDesp::Plantas: return TEXT("Plantas");
	case EDesp::Vasos: return TEXT("Vasos");
	case EDesp::Agua: return TEXT("Agua");
	default: return TEXT("Luz");
	}
}

const TCHAR* UGestao::UnidadeDesp(EDesp D)
{
	switch (D)
	{
	case EDesp::Flores: return TEXT("hastes");
	case EDesp::Plantas: return TEXT("plantas");
	case EDesp::Vasos: return TEXT("vasos");
	case EDesp::Agua: return TEXT("L");
	default: return TEXT("kWh");
	}
}

int32 UGestao::Alertas(TArray<FString>* Lista) const
{
	if (!M) return 0;
	int32 N = 0;
	auto Add = [&N, Lista](const FString& T)
	{
		N++;
		if (Lista) Lista->Add(T);
	};
	int32 Faltando = 0;
	for (const FItemBuque& It : CatalogoBuque())
		if (M->Estoque(It.Id) <= 0) Faltando++;
	if (Faltando > 0) Add(FString::Printf(TEXT("%d itens em falta"), Faltando));
	TArray<FVencendo> Vence;
	ItensVencendo(Vence);
	int32 Hastes = 0;
	for (const FVencendo& V : Vence)
		if (V.Dias <= 1) Hastes += V.Qtd;
	if (Hastes > 0) Add(FString::Printf(TEXT("%d hastes vencendo"), Hastes));
	int32 Mortas = 0;
	for (const FVaso& V : M->Vasos)
		if (V.bMorta && V.Onde != EOndeVaso::Fora) Mortas++;
	if (Mortas > 0) Add(FString::Printf(TEXT("%d plantas mortas"), Mortas));
	if (M->Saldo < 0.f) Add(TEXT("Saldo negativo"));
	return N;
}

void UGestao::ItensVencendo(TArray<FVencendo>& Saida) const
{
	Saida.Reset();
	if (!M) return;
	const int32 Agora = M->MinutoTotal;
	const TArray<FItemBuque>& Catalogo = CatalogoBuque();
	for (int32 i = 0; i < Catalogo.Num(); i++)
	{
		float DBons = 0.f, DMax = 0.f;
		if (!GesValidade(Catalogo[i], DBons, DMax)) continue;
		const FString Id(Catalogo[i].Id);
		// Lote mais velho do item (o primeiro na lista e o mais antigo).
		const FLoteCorte* Velho = Lotes.FindByPredicate([&Id](const FLoteCorte& L) { return L.Item == Id && L.Qtd > 0; });
		if (!Velho) continue;
		const float Idade = (Agora - Velho->Entrada) / 1440.f;
		if (Idade < DBons - 2.f) continue;
		FVencendo V;
		V.Item = i;
		V.Qtd = Velho->Qtd;
		V.Dias = FMath::Max(0, FMath::CeilToInt(DBons - Idade));
		V.Frescor = FMath::Clamp(1.f - Idade / DMax, 0.f, 1.f);
		Saida.Add(V);
	}
	Saida.Sort([](const FVencendo& A, const FVencendo& B) { return A.Frescor < B.Frescor; });
}

void UGestao::ContarPlantas(int32& Prontas, int32& NaVitrine, int32& ComSede, int32& Mortas) const
{
	Prontas = NaVitrine = ComSede = Mortas = 0;
	if (!M) return;
	for (const FVaso& V : M->Vasos)
	{
		if (V.Onde == EOndeVaso::Fora) continue;
		if (V.bMorta)
		{
			Mortas++;
			continue;
		}
		if (V.Agua < GesEsp(V.Esp).AguaMin) ComSede++;
		if (V.Onde == EOndeVaso::Bancada && M->Vendavel(V)) Prontas++;
		if (V.Onde == EOndeVaso::Vitrine) NaVitrine++;
	}
}

int32 UGestao::DiasRestantes(const FString& ItemId) const
{
	const int32 I = IndiceItemBuque(ItemId);
	float DBons = 0.f, DMax = 0.f;
	if (!M || I == INDEX_NONE || !GesValidade(CatalogoBuque()[I], DBons, DMax)) return 99;
	const FLoteCorte* Velho = Lotes.FindByPredicate([&ItemId](const FLoteCorte& L) { return L.Item == ItemId && L.Qtd > 0; });
	if (!Velho) return 99;
	return FMath::Max(0, FMath::CeilToInt(DBons - (M->MinutoTotal - Velho->Entrada) / 1440.f));
}

float UGestao::Frescor(const FString& ItemId) const
{
	const int32 I = IndiceItemBuque(ItemId);
	float DBons = 0.f, DMax = 0.f;
	if (!M || I == INDEX_NONE || !GesValidade(CatalogoBuque()[I], DBons, DMax)) return 1.f;
	const FLoteCorte* Velho = Lotes.FindByPredicate([&ItemId](const FLoteCorte& L) { return L.Item == ItemId && L.Qtd > 0; });
	if (!Velho) return 1.f;
	return FMath::Clamp(1.f - (M->MinutoTotal - Velho->Entrada) / 1440.f / DMax, 0.f, 1.f);
}

// ======================= save =======================

void UGestao::SalvarEm(FGestaoSalva& S) const
{
	S.Versao = 1;
	S.Dias = Dias;
	S.Total = Total;
	S.Lotes = Lotes;
}

void UGestao::CarregarDe(const FGestaoSalva& S)
{
	if (!M || S.Versao < 1 || S.Dias.Num() == 0)
	{
		Iniciar(M);
		return;
	}
	Dias = S.Dias;
	Total = S.Total;
	Lotes = S.Lotes;
	// Saves de versoes futuras podem ter menos categorias: completa com zero.
	for (FDiaGestao& D : Dias) Somar(D, FDiaGestao());
	Somar(Total, FDiaGestao());
	if (Dias.Last().Dia != M->DiaJogo())
	{
		Dias.AddDefaulted();
		Zerar(Dias.Last(), M->DiaJogo());
	}
	Sincronizar();
}
