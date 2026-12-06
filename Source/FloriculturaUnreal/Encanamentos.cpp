// Etapa 6: encanamentos da irrigacao. Central de bombeamento e fertirrigacao, adutora principal (enterrada sob os
// caminhos, apoiada em bercos no gramado), um ramal com cavalete para cada estufa, barrilete acima da porta,
// descidas e linhas de microaspersores. Tudo em ISM; o Tick so mexe nos ponteiros, na luz do quadro e no motor.
#include "Encanamentos.h"
#include "MundoFlor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
#include "Engine/World.h"

namespace
{
	// ---------- central (metros Unity: x direita, y cima, z frente/rua) ----------
	constexpr float ENC_CX = -12.f, ENC_CZ = -15.5f;                  // centro da laje (fixo: chafariz e patio perto)
	constexpr float ENC_LAJE_W = 8.f, ENC_LAJE_D = 5.f, ENC_LAJE_Y = 0.15f;
	constexpr float ENC_RES_X[] = { -14.6f, -12.2f };                 // caixas d'agua azuis (2 x 10.000 L)
	constexpr float ENC_RES_Z = -16.4f, ENC_RES_DIAM = 2.25f, ENC_RES_ALT = 2.4f;
	constexpr float ENC_RES_TOMADA = 0.55f;                           // tomada de agua fora do centro (o visor fica no meio)
	constexpr float ENC_RES_TAMPA_Y = 2.55f;
	// Casa de bombas: ripado nos fundos e dos lados, aberta na frente (z maior), telhado de fibrocimento em meia-agua.
	constexpr float ENC_CASA_X0 = -10.95f, ENC_CASA_X1 = -8.1f, ENC_CASA_Z0 = -17.9f, ENC_CASA_Z1 = -13.25f;
	constexpr float ENC_CASA_ALT_FRENTE = 2.65f, ENC_CASA_ALT_FUNDO = 2.35f, ENC_BEIRAL = 0.22f;
	constexpr float ENC_RIPA_PASSO = 0.12f, ENC_RIPA_LARG = 0.07f, ENC_RIPA_ESP = 0.022f;
	constexpr float ENC_ONDA_TELHA = 0.18f;                           // passo das ondas do fibrocimento
	// Motobomba (eixo ao longo de x)
	constexpr float ENC_BOMBA_Z = -14.45f, ENC_BOMBA_Y = 0.42f;
	constexpr float ENC_VOLUTA_X = -10.45f, ENC_VOLUTA_R = 0.19f, ENC_VOLUTA_ESP = 0.13f;
	constexpr float ENC_MOTOR_X0 = -10.25f, ENC_MOTOR_X1 = -9.8f, ENC_MOTOR_R = 0.155f;
	constexpr float ENC_RECALQUE_Y = 1.45f;
	// Bateria de filtros de disco e injetor de fertilizante (Venturi em bypass)
	constexpr float ENC_FILTRO_Z = -16.95f, ENC_COLETOR_Z = -17.35f, ENC_COLETOR_Y = 1.0f;
	constexpr float ENC_FILTROS_X[] = { -10.65f, -10.25f, -9.85f };
	constexpr float ENC_FILTRO_TOPO = 1.32f, ENC_FILTRO_FUNDO = 0.96f;
	constexpr float ENC_INJ_X0 = -9.55f, ENC_INJ_X1 = -8.95f, ENC_INJ_Y = 1.3f;
	constexpr float ENC_TANQUE_X = -8.72f, ENC_TANQUE_R = 0.27f, ENC_TANQUE_ALT = 0.85f;
	constexpr float ENC_TANQUE_Z[] = { -15.95f, -15.25f };
	constexpr int32 ENC_N_RES = 2, ENC_N_FILTROS = 3, ENC_N_TANQUES = 2;   // tamanhos das listas acima
	static_assert(static_cast<int32>(UE_ARRAY_COUNT(ENC_RES_X)) == ENC_N_RES, "ENC_N_RES");
	static_assert(static_cast<int32>(UE_ARRAY_COUNT(ENC_FILTROS_X)) == ENC_N_FILTROS, "ENC_N_FILTROS");
	static_assert(static_cast<int32>(UE_ARRAY_COUNT(ENC_TANQUE_Z)) == ENC_N_TANQUES, "ENC_N_TANQUES");
	constexpr float ENC_SAIDA_X = -8.55f, ENC_SAIDA_Z = -18.2f;       // a adutora sai pelos fundos e desce para o chao
	// Quadro de comando (frente direita da casa, virado para o patio)
	constexpr float ENC_QUADRO_X = -8.6f, ENC_QUADRO_Y = 1.5f, ENC_QUADRO_Z = -13.55f;
	constexpr float ENC_QUADRO_W = 0.55f, ENC_QUADRO_H = 0.75f, ENC_QUADRO_P = 0.2f;
	// Entrada de agua da rede (cavalete com hidrometro) e alimentacao das caixas por cima
	constexpr float ENC_ENTRADA_X0 = -15.8f, ENC_ENTRADA_X1 = -15.3f, ENC_ENTRADA_Z = -13.6f, ENC_ENTRADA_Y = 0.6f;
	constexpr float ENC_ALIM_X = -15.88f, ENC_ALIM_Y = 2.85f, ENC_ALIM_BOIA = 0.6f;

	// ---------- rede ----------
	constexpr float ENC_Y_APOIO = 0.2f;              // eixo dos canos apoiados nos bercos de concreto
	constexpr float ENC_Y_ENTERRAVEL = 0.3f;         // so trechos horizontais abaixo disso vao para baixo do chao
	constexpr float ENC_Z_PASSEIO = -22.6f;          // linha enterrada sob o passeio em frente as estufas
	constexpr float ENC_FUNDO_PASSEIO = -24.f;       // borda de tras do passeio
	constexpr float ENC_Z_FRENTE_PASSEIO = -27.f;    // estufa com a frente acima disso e servida pela linha do passeio
	constexpr float ENC_TRONCO_OESTE_Z = -25.2f;     // tronco oeste no gramado, logo atras do passeio
	constexpr float ENC_TRONCO_LESTE_Z = -30.f;      // tronco leste atras da doca (que vai ate z -28)
	constexpr float ENC_TRONCO_LESTE_X = 12.4f;      // descida do tronco leste (fora do canteiro x 8,6 a 12)
	constexpr float ENC_X_LIMITE = 80.f;             // alcance maximo dos troncos para os lados
	constexpr float ENC_FOLGA_TRONCO = 1.2f;         // o tronco passa pelo menos isso na frente das estufas
	constexpr float ENC_FOLGA_ESTUFA = 0.3f;         // canos nao chegam mais perto que isso das paredes
	constexpr float ENC_CORREDOR = 0.9f;             // distancia do cano a lateral da estufa quando contorna
	constexpr float ENC_RECUO_ROTA = 0.8f;           // trecho na frente da estufa quando o ramal contorna
	constexpr float ENC_PASSO_SUPORTE = 2.f;         // bercos com abracadeira a cada 2 m
	constexpr float ENC_BARRA = 6.f;                 // barras de 6 m: uma luva em cada emenda
	constexpr float ENC_EMENDA_MIN = 0.8f;           // trecho visivel menor que isso entre duas passagens fica enterrado
	constexpr float ENC_ACESSO = 12.f, ENC_ACESSO_MEIO = 1.7f;   // faixa de passagem na frente de cada porta
	constexpr float ENC_FUNDO = -0.1f;               // onde o cano some no chao
	constexpr float ENC_AFASTA_TAMPA = 0.33f;        // tampa de inspecao ao lado do mergulho
	constexpr float ENC_PASSO_FAIXA = 0.25f;         // amostragem da faixa de recomposicao do piso
	constexpr float ENC_REGISTRO_RAMAL = 0.3f;       // registro do ramal logo depois do te

	// Areas de passagem fixas (x0, x1, z0, z1, pavimentada): ali a rede passa enterrada.
	const FEncRet ENC_AREAS[] = {
		{ -39.f, 13.f, -22.f, 0.5f, true },          // patio de concreto
		{ -41.5f, 47.5f, -24.f, -20.8f, true },      // passeio de concreto em frente as estufas
		{ 14.f, 20.f, -26.f, 20.f, false },          // estrada de cascalho
		{ 22.f, 46.f, -28.f, 12.f, false },          // doca de caminhoes
		{ 22.f, 23.5f, -72.8f, -29.8f, false },      // corredor de cascalho ate a Estufa 6
		{ 13.f, 40.5f, -29.8f, -28.2f, false },      // rua de servico das estufas do leste
		{ 14.f, 20.f, -28.2f, -26.f, false },        // ligacao da rua de servico com a estrada de cascalho
	};
	const FEncRet ENC_CENTRAL = { -16.f, -8.f, -18.f, -13.f, false };

	// ---------- cabecal (cavalete na frente de cada estufa) e interior ----------
	constexpr float ENC_CAB_DX = 2.4f;        // da porta ate a subida do cabecal (lado esquerdo da porta)
	constexpr float ENC_CAB_LARG = 0.8f;      // cavalete horizontal (registro, filtro, hidrometro)
	constexpr float ENC_CAB_DZ = 0.45f;       // distancia da parede da frente (fora da porta de correr aberta)
	constexpr float ENC_CAB_Y = 0.5f;         // altura do cavalete
	constexpr float ENC_SOLENOIDE_Y = 0.9f, ENC_MANOMETRO_Y = 1.25f;
	constexpr float ENC_POSTE_ALT = 3.35f;    // poste galvanizado que segura a subida ate o barrilete
	constexpr float ENC_DENTRO = 0.3f;        // barrilete e descidas a 30 cm da parede, por dentro
	constexpr float ENC_BARRILETE_Y = 3.25f;  // acima da porta (3 m) e da porta de correr aberta
	constexpr float ENC_GOTEJO = 2.1f;        // linha dos microaspersores
	constexpr float ENC_CABO_Y = 2.45f;       // cabo de aco que segura a linha
	constexpr float ENC_BICO_Y = 1.85f;       // ponta do bico (publicada em M->Bicos)
	constexpr float ENC_BICO_INI = 0.5f, ENC_BICO_PASSO = 1.5f;
	constexpr float ENC_REG_LINHA_Y = 2.7f;   // registro de cada linha
	constexpr float ENC_FOLGA_LINHA = 0.15f;  // a subida do ramal nao pode cair em cima de uma descida

	// ---------- lotes de estufas novas (caminhos e avenidas desenhados pela etapa das estufas, Estufas.cpp EST_LOTE_*) ----------
	constexpr float ENC_LOTE_X = 10.f;                // espinha sob o caminho de acesso aos lotes (x 9,3 a 10,7)
	constexpr float ENC_LOTE_CONECTOR_X = 16.f;       // ligacao entre as avenidas (caminho x 15,3 a 16,7)
	constexpr float ENC_LOTE_CAMINHO_MEIA = 0.7f;
	constexpr float ENC_LOTE_AVENIDA_Z = -119.8f;     // centro da primeira avenida (frente dos lotes 1 a 3)
	constexpr float ENC_LOTE_AVENIDA_DZ = 5.2f;       // centro da avenida = frente da estufa + isso
	constexpr float ENC_LOTE_AVENIDA_MEIA = 1.8f;
	constexpr float ENC_LOTE_AVENIDA_X0 = -41.f, ENC_LOTE_AVENIDA_X1 = 47.f;
	constexpr float ENC_LOTE_MESMA_AVENIDA = 0.5f;    // tolerancia para duas estufas usarem a mesma avenida

	// Raios (m)
	constexpr float ENC_R_SUCCAO = 0.045f, ENC_R_RECALQUE = 0.042f, ENC_R_ADUTORA = 0.042f, ENC_R_RAMAL = 0.03f;
	constexpr float ENC_R_BARRILETE = 0.03f, ENC_R_DESCIDA = 0.016f, ENC_R_LINHA = 0.009f, ENC_R_MICRO = 0.003f;
	constexpr float ENC_R_ENTRADA = 0.016f, ENC_R_INJ = 0.02f, ENC_R_FILTRO = 0.085f, ENC_R_ELETRODUTO = 0.012f;
	constexpr float ENC_R_CABO = 0.0025f, ENC_R_MANGUEIRA = 0.007f;

	// Cores (padrao de obra: marrom agua fria, branco PVC, azul pressao, preto polietileno)
	const TCHAR* const ENC_COR_PVC = TEXT("#ecebe4");
	const TCHAR* const ENC_COR_MARROM = TEXT("#8a5a3c");
	const TCHAR* const ENC_COR_AZUL = TEXT("#2f66c2");
	const TCHAR* const ENC_COR_PRETO = TEXT("#1e1f1e");
	const TCHAR* const ENC_COR_GALV = TEXT("#a9adb0");
	const TCHAR* const ENC_COR_BRONZE = TEXT("#b08d57");
	const TCHAR* const ENC_COR_VERMELHO = TEXT("#c62828");
	const TCHAR* const ENC_COR_CONCRETO = TEXT("#bab5ab");
	const TCHAR* const ENC_COR_CINZA = TEXT("#7d8287");

	// ---------- animacao ----------
	constexpr float ENC_BAR_MAX = 6.f, ENC_BAR_REPOUSO = 0.2f;   // escala do manometro e pressao parada
	constexpr float ENC_ANG_MAX = 135.f;                         // graus do zero ao fundo de escala, cada lado
	constexpr float ENC_SUBIDA = 1.4f, ENC_DESCIDA = 0.6f;       // carga por segundo ao ligar e ao desligar
	constexpr float ENC_TREMOR = 0.06f;                          // bar de tremida do ponteiro com a bomba ligada
	constexpr float ENC_VIBRA = 0.12f;                           // cm de vibracao do motor
	constexpr float ENC_LUZ_ACESA = 12.f, ENC_LUZ_APAGADA = 0.03f;
	constexpr float ENC_PONTEIRO_CM = 3.4f, ENC_MOSTRADOR_CM = 4.2f;

	/** Metros Unity -> cm Unreal (igual a AMundoFlor::U, sem perder precisao). */
	FVector EncCm(const FVector& P) { return FVector(P.Z * 100.0, P.X * 100.0, P.Y * 100.0); }
	FVector EncDir(const FVector& D) { return EncCm(D).GetSafeNormal(); }

	/** Cilindro basico (1 m de diametro e de altura) esticado de A ate B (metros Unity). */
	FTransform EncTransfCil(const FVector& A, const FVector& B, float Raio)
	{
		const FVector Ac = EncCm(A), Bc = EncCm(B);
		const FVector D = Bc - Ac;
		const double L = D.Size();
		const FQuat Giro = L > KINDA_SMALL_NUMBER ? FRotationMatrix::MakeFromZ(D / L).ToQuat() : FQuat::Identity;
		const double S = Raio * 2.0;
		return FTransform(Giro, (Ac + Bc) * 0.5, FVector(S, S, L / 100.0));
	}

	/** Peca alinhada aos eixos: centro e medidas em metros Unity (sx, sy, sz). */
	FTransform EncTransfPeca(const FVector& C, const FVector& Tam)
	{
		return FTransform(FQuat::Identity, EncCm(C), FVector(Tam.Z, Tam.X, Tam.Y));
	}

	/** Recorte de Liang-Barsky de um eixo: estreita [T0, T1] para a parte do segmento entre Lo e Hi. */
	bool EncRecortar(double P0, double D, float Lo, float Hi, double& T0, double& T1)
	{
		if (FMath::Abs(D) < 1e-6) return P0 >= Lo && P0 <= Hi;
		double Ta = (Lo - P0) / D, Tb = (Hi - P0) / D;
		if (Ta > Tb) Swap(Ta, Tb);
		T0 = FMath::Max(T0, Ta);
		T1 = FMath::Min(T1, Tb);
		return T1 - T0 > 1e-4;
	}

	bool EncDentro(const FEncRet& R, double X, double Z) { return X >= R.X0 && X <= R.X1 && Z >= R.Z0 && Z <= R.Z1; }

	/** Segmento alinhado aos eixos invade o retangulo (interior)? */
	bool EncCruza(const FEncRet& R, const FVector& A, const FVector& B)
	{
		return FMath::Min(A.X, B.X) < R.X1 && FMath::Max(A.X, B.X) > R.X0 && FMath::Min(A.Z, B.Z) < R.Z1 && FMath::Max(A.Z, B.Z) > R.Z0;
	}

	/** Altura do beiral da casa de bombas em z (meia-agua caindo para os fundos). */
	float EncAlturaCasa(float Z)
	{
		return ENC_CASA_ALT_FUNDO + (ENC_CASA_ALT_FRENTE - ENC_CASA_ALT_FUNDO) * (Z - ENC_CASA_Z0) / (ENC_CASA_Z1 - ENC_CASA_Z0);
	}

	/** Direcao no mostrador (cm Unreal) para uma fracao da escala, girando no sentido horario de quem olha. */
	FVector EncDirMostrador(const FVector& Frente, float Frac)
	{
		const FVector Cima(0.0, 0.0, 1.0);
		const FVector Direita = FVector::CrossProduct(Frente, Cima).GetSafeNormal();
		const float Ang = FMath::DegreesToRadians(FMath::Lerp(-ENC_ANG_MAX, ENC_ANG_MAX, FMath::Clamp(Frac, 0.f, 1.f)));
		return Direita * FMath::Sin(Ang) + Cima * FMath::Cos(Ang);
	}
}

AEncanamentos::AEncanamentos()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	M = nullptr;
	Ponteiros = nullptr;
	LuzVerde = nullptr;
}

// ======================= montagem =======================

void AEncanamentos::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	PrepararAreas();
	// Luz verde propria (o material emissivo do kit e compartilhado pelo cache, entao a etapa cria o seu).
	UMaterialInterface* MatLuz = M->MaterialBase(3);
	if (!MatLuz) MatLuz = M->MaterialBase(0);
	if (MatLuz) LuzVerde = UMaterialInstanceDynamic::Create(MatLuz, this);
	AcenderLuz(false);
	Ponteiros = NovaIsm(0, Tinta(TEXT("#c41e1e"), 0.4f), false);
	CriarCentral();
	CriarRede();
	DesenharPonteiros(0.f);
	CargaDesenhada = 0.f;
}

void AEncanamentos::PrepararAreas()
{
	// Passagens: patio, passeio, estrada, doca e a faixa em frente a porta de cada estufa (cano enterrado ali).
	// Obstaculos: a central e as estufas com folga (os ramais contornam).
	Passagens.Reset();
	for (const FEncRet& R : ENC_AREAS) Passagens.Add(R);
	Obstaculos.Reset();
	Obstaculos.Add(ENC_CENTRAL);
	for (const FEstufaInfo& E : M->EstufasInfo)
	{
		FEncRet O;
		O.X0 = E.MinX - ENC_FOLGA_ESTUFA;
		O.X1 = E.MaxX + ENC_FOLGA_ESTUFA;
		O.Z0 = E.FrenteZ - E.Comprimento - ENC_FOLGA_ESTUFA;
		O.Z1 = E.FrenteZ + ENC_FOLGA_ESTUFA;
		Obstaculos.Add(O);
		const float ZAcesso = FMath::Min(ENC_FUNDO_PASSEIO, E.FrenteZ + ENC_ACESSO);
		if (ZAcesso > E.FrenteZ + 0.1f)
		{
			FEncRet P;
			P.X0 = E.PortaX - ENC_ACESSO_MEIO;
			P.X1 = E.PortaX + ENC_ACESSO_MEIO;
			P.Z0 = E.FrenteZ;
			P.Z1 = ZAcesso;
			P.bPavimento = false;
			Passagens.Add(P);
		}
	}
}

void AEncanamentos::CriarCentral()
{
	M->Caixa(ENC_CX, ENC_LAJE_Y / 2.f, ENC_CZ, ENC_LAJE_W, ENC_LAJE_Y, ENC_LAJE_D, M->Chao(TEXT("concreto_cor"), 2.f), TEXT("Central de irrigacao e fertirrigacao"));
	CriarReservatorios();
	CriarCasaDeBombas();
	CriarMotobomba();
	CriarFiltrosEInjetor();
	CriarQuadro();
}

void AEncanamentos::CriarReservatorios()
{
	UMaterialInterface* Azul = M->Cor(TEXT("#2b5fb8"), 0.6f);
	UMaterialInterface* AzulTampa = Tinta(TEXT("#244f9c"), 0.55f);
	UMaterialInterface* Preto = Tinta(ENC_COR_PRETO, 0.7f);
	UMaterialInterface* Marrom = Tinta(ENC_COR_MARROM, 0.6f);
	UInstancedStaticMeshComponent* GRes = M->Grupo(M->MalhaBasica(1), Azul, TEXT("caixa-dagua"), true);
	M->AdicionarDica(GRes, TEXT("Reservatorio de irrigacao 2 x 10.000 L"));
	const float Raio = ENC_RES_DIAM / 2.f;
	for (float X : ENC_RES_X)
	{
		// Corpo (o visor de nivel da etapa da agua fica na frente, +z), aneis de reforco, tampa e inspecao.
		GRes->AddInstance(FTransform(FRotator::ZeroRotator, AMundoFlor::U(X, ENC_LAJE_Y + ENC_RES_ALT / 2.f, ENC_RES_Z), FVector(ENC_RES_DIAM, ENC_RES_DIAM, ENC_RES_ALT)));
		M->Reservatorios.Add(AMundoFlor::U(X, ENC_RES_TAMPA_Y, ENC_RES_Z));
		for (float Y : { 0.6f, 1.1f, 1.6f, 2.1f })
			Cil(FVector(X, Y, ENC_RES_Z), FVector(X, Y + 0.035f, ENC_RES_Z), Raio + 0.005f, Azul);
		Cil(FVector(X, ENC_RES_TAMPA_Y - 0.05f, ENC_RES_Z), FVector(X, ENC_RES_TAMPA_Y + 0.02f, ENC_RES_Z), Raio + 0.01f, AzulTampa);
		Peca(2, AzulTampa, FVector(X, ENC_RES_TAMPA_Y, ENC_RES_Z), FVector(2.05f, 0.3f, 2.05f), true);
		Cil(FVector(X, ENC_RES_TAMPA_Y + 0.1f, ENC_RES_Z), FVector(X, ENC_RES_TAMPA_Y + 0.19f, ENC_RES_Z), 0.32f, AzulTampa);
		// Adaptador de saida (flange de caixa d'agua) na tomada da succao.
		const float ZFrente = ENC_RES_Z + FMath::Sqrt(FMath::Square(Raio) - FMath::Square(ENC_RES_TOMADA));
		Cil(FVector(X + ENC_RES_TOMADA, ENC_BOMBA_Y, ZFrente - 0.03f), FVector(X + ENC_RES_TOMADA, ENC_BOMBA_Y, ZFrente + 0.04f), 0.075f, Preto);
		// Calco do cano de alimentacao sobre a tampa.
		Peca(0, Preto, FVector(X, (2.7f + ENC_ALIM_Y - ENC_R_ENTRADA) * 0.5f, ENC_RES_Z), FVector(0.08f, ENC_ALIM_Y - ENC_R_ENTRADA - 2.7f, 0.08f));
	}

	// Entrada da rede publica: abrigo de alvenaria com o cavalete (registro, hidrometro, retencao).
	UMaterialInterface* Reboco = Tinta(TEXT("#e8dfcb"), 0.9f);
	const float AX = (ENC_ENTRADA_X0 + ENC_ENTRADA_X1) * 0.5f;
	const float AH = 0.95f;
	Peca(0, Reboco, FVector(AX, ENC_LAJE_Y + AH / 2.f, ENC_ENTRADA_Z - 0.14f), FVector(0.85f, AH, 0.06f), true, Ism(0, Reboco, true, true));
	for (float S : { -1.f, 1.f })
		Peca(0, Reboco, FVector(AX + S * 0.4f, ENC_LAJE_Y + AH / 2.f, ENC_ENTRADA_Z + 0.08f), FVector(0.06f, AH, 0.5f), true, Ism(0, Reboco, true, true));
	Peca(0, Reboco, FVector(AX, ENC_LAJE_Y + AH + 0.03f, ENC_ENTRADA_Z + 0.08f), FVector(0.95f, 0.06f, 0.58f), true, Ism(0, Reboco, true, true));
	Cano(TArray<FVector>{ FVector(ENC_ENTRADA_X0, ENC_LAJE_Y, ENC_ENTRADA_Z), FVector(ENC_ENTRADA_X0, ENC_ENTRADA_Y, ENC_ENTRADA_Z),
		FVector(ENC_ENTRADA_X1, ENC_ENTRADA_Y, ENC_ENTRADA_Z), FVector(ENC_ENTRADA_X1, ENC_LAJE_Y, ENC_ENTRADA_Z) }, ENC_R_ENTRADA, Marrom, false, false);
	Registro(FVector(ENC_ENTRADA_X0 + 0.11f, ENC_ENTRADA_Y, ENC_ENTRADA_Z), FVector(1, 0, 0), FVector(0, 1, 0), ENC_R_ENTRADA, TEXT("Registro da entrada de agua (rede)"));
	{
		const FString Dica = TEXT("Hidrometro da entrada de agua (rede)");
		const FVector H(AX, ENC_ENTRADA_Y, ENC_ENTRADA_Z);
		Peca(0, Tinta(ENC_COR_BRONZE, 0.4f, 0.7f), H, FVector(0.15f, 0.08f, 0.09f), false, IsmDica(0, Tinta(ENC_COR_BRONZE, 0.4f, 0.7f), Dica));
		Cil(H + FVector(0, 0.04f, 0), H + FVector(0, 0.075f, 0), 0.045f, Preto, IsmDica(1, Preto, Dica));
		Cil(H + FVector(0, 0.075f, 0), H + FVector(0, 0.08f, 0), 0.038f, Tinta(TEXT("#f4f4ee"), 0.2f));
		Peca(0, Tinta(ENC_COR_AZUL, 0.5f), H + FVector(0, 0.115f, -0.045f), FVector(0.09f, 0.07f, 0.008f));
	}
	Peca(0, Tinta(ENC_COR_CINZA, 0.5f, 0.5f), FVector(ENC_ENTRADA_X1 - 0.09f, ENC_ENTRADA_Y, ENC_ENTRADA_Z), FVector(0.07f, 0.06f, 0.06f));

	// Alimentacao das caixas: sobe pelo lado oeste e corre por cima das tampas, com uma descida (boia) em cada.
	Cano(TArray<FVector>{ FVector(ENC_ALIM_X, ENC_LAJE_Y, ENC_RES_Z), FVector(ENC_ALIM_X, ENC_ALIM_Y, ENC_RES_Z),
		FVector(ENC_RES_X[1] + ENC_ALIM_BOIA, ENC_ALIM_Y, ENC_RES_Z) }, ENC_R_ENTRADA, Marrom, false, false);
	Registro(FVector(ENC_ALIM_X, 1.4f, ENC_RES_Z), FVector(0, 1, 0), FVector(-1, 0, 0), ENC_R_ENTRADA, FString());
	for (int32 i = 0; i < ENC_N_RES; i++)
	{
		const float XB = ENC_RES_X[i] + ENC_ALIM_BOIA;
		const FVector Q(XB, ENC_ALIM_Y, ENC_RES_Z);
		Cil(Q, FVector(XB, ENC_RES_TAMPA_Y + 0.05f, ENC_RES_Z), ENC_R_ENTRADA, Marrom);
		if (i == ENC_N_RES - 1) Cotovelo(Q, FVector(1, 0, 0), FVector(0, -1, 0), ENC_R_ENTRADA, Marrom);
		else Te(Q, FVector(1, 0, 0), FVector(0, -1, 0), ENC_R_ENTRADA, Marrom);
	}
}

void AEncanamentos::CriarCasaDeBombas()
{
	UMaterialInterface* Ripa = Tinta(TEXT("#a8794e"), 0.85f);
	UMaterialInterface* Esteio = Tinta(TEXT("#7a5534"), 0.85f);
	UMaterialInterface* Telha = Tinta(TEXT("#a4a8a6"), 0.8f);
	UInstancedStaticMeshComponent* GEsteio = Ism(0, Esteio, true, true);
	UInstancedStaticMeshComponent* GRipa = Ism(0, Ripa, true, true);
	const float Y0 = ENC_LAJE_Y;
	const float ZMeio = (ENC_CASA_Z0 + ENC_CASA_Z1) * 0.5f, XMeio = (ENC_CASA_X0 + ENC_CASA_X1) * 0.5f;

	// Esteios nos cantos e no meio dos lados.
	for (float X : { ENC_CASA_X0, ENC_CASA_X1 })
		for (float Z : { ENC_CASA_Z0, ZMeio, ENC_CASA_Z1 })
		{
			const float H = EncAlturaCasa(Z) - Y0;
			Peca(0, Esteio, FVector(X, Y0 + H / 2.f, Z), FVector(0.1f, H, 0.1f), true, GEsteio);
		}
	// Travessas que seguram o ripado.
	for (float Y : { 0.28f, 2.05f })
	{
		Peca(0, Esteio, FVector(XMeio, Y, ENC_CASA_Z0), FVector(ENC_CASA_X1 - ENC_CASA_X0, 0.06f, 0.04f), false, GEsteio);
		for (float X : { ENC_CASA_X0, ENC_CASA_X1 })
			Peca(0, Esteio, FVector(X, Y, ZMeio), FVector(0.04f, 0.06f, ENC_CASA_Z1 - ENC_CASA_Z0), false, GEsteio);
	}
	// Ripado vertical espacado (da para ver o que tem dentro), com folga onde os canos atravessam.
	const float YR = Y0 + 0.05f;
	for (float X = ENC_CASA_X0 + 0.1f; X < ENC_CASA_X1 - 0.08f; X += ENC_RIPA_PASSO)
	{
		if (FMath::Abs(X - ENC_SAIDA_X) < 0.09f) continue;
		const float H = EncAlturaCasa(ENC_CASA_Z0) - 0.03f - YR;
		Peca(0, Ripa, FVector(X, YR + H / 2.f, ENC_CASA_Z0 - 0.04f), FVector(ENC_RIPA_LARG, H, ENC_RIPA_ESP), false, GRipa);
	}
	for (float Z = ENC_CASA_Z0 + 0.1f; Z < ENC_CASA_Z1 - 0.08f; Z += ENC_RIPA_PASSO)
	{
		const float H = EncAlturaCasa(Z) - 0.03f - YR;
		if (FMath::Abs(Z - ENC_BOMBA_Z) > 0.09f)
			Peca(0, Ripa, FVector(ENC_CASA_X0 - 0.04f, YR + H / 2.f, Z), FVector(ENC_RIPA_ESP, H, ENC_RIPA_LARG), false, GRipa);
		Peca(0, Ripa, FVector(ENC_CASA_X1 + 0.04f, YR + H / 2.f, Z), FVector(ENC_RIPA_ESP, H, ENC_RIPA_LARG), false, GRipa);
	}

	// Telhado de fibrocimento em meia-agua: tercas, placa inclinada com ondas, calha e condutor.
	const float ZF = ENC_CASA_Z1 + ENC_BEIRAL, ZT = ENC_CASA_Z0 - ENC_BEIRAL;
	const float XA = ENC_CASA_X0 - 0.05f, XB = ENC_CASA_X1 + 0.1f;   // a oeste nao avanca sobre a caixa d'agua
	for (float Z : { ENC_CASA_Z0, ZMeio, ENC_CASA_Z1 })
		Peca(0, Esteio, FVector(XMeio, EncAlturaCasa(Z), Z), FVector(XB - XA, 0.08f, 0.06f), true, GEsteio);
	{
		const float Inclinacao = FMath::Atan2(ENC_CASA_ALT_FRENTE - ENC_CASA_ALT_FUNDO, ENC_CASA_Z1 - ENC_CASA_Z0);
		const float Rampa = (ZF - ZT) / FMath::Cos(Inclinacao);
		const float ZC = (ZF + ZT) * 0.5f;
		const FVector Centro = EncCm(FVector((XA + XB) * 0.5f, EncAlturaCasa(ZC) + 0.06f, ZC));
		Ism(0, Telha, true, true)->AddInstance(FTransform(FRotator(FMath::RadiansToDegrees(Inclinacao), 0.f, 0.f), Centro, FVector(Rampa, XB - XA, 0.02f)));
		for (float X = XA + 0.06f; X < XB - 0.03f; X += ENC_ONDA_TELHA)
			Cil(FVector(X, EncAlturaCasa(ZF) + 0.072f, ZF), FVector(X, EncAlturaCasa(ZT) + 0.072f, ZT), 0.016f, Telha);
		UMaterialInterface* Chapa = Tinta(TEXT("#9aa1a6"), 0.4f, 0.6f);
		const float YCalha = EncAlturaCasa(ZT) + 0.01f;
		Cil(FVector(XA, YCalha, ZT - 0.05f), FVector(XB, YCalha, ZT - 0.05f), 0.045f, Chapa);
		Cil(FVector(XB - 0.06f, YCalha, ZT - 0.05f), FVector(XB - 0.06f, 0.02f, ZT - 0.05f), 0.035f, Chapa);
	}
	// Placa da central no beiral da frente.
	const float YPlaca = EncAlturaCasa(ENC_CASA_Z1) - 0.13f;
	Peca(0, Tinta(TEXT("#2b5fb8"), 0.6f), FVector(XMeio, YPlaca, ENC_CASA_Z1 + 0.06f), FVector(ENC_CASA_X1 - ENC_CASA_X0 + 0.1f, 0.26f, 0.03f), false);
	M->Texto(TEXT("CENTRAL DE IRRIGACAO"), AMundoFlor::U(XMeio, YPlaca, ENC_CASA_Z1 + 0.08f), 0.f, 17.f, FColor::White);
}

void AEncanamentos::CriarMotobomba()
{
	// Conjunto motobomba centrifuga monoestagio: base de concreto, chassi, voluta azul, lanterna e motor verde.
	UMaterialInterface* Verde = Tinta(TEXT("#2f7a3a"), 0.45f, 0.35f);
	UMaterialInterface* AzulBomba = Tinta(TEXT("#1f4e9a"), 0.45f, 0.4f);
	UMaterialInterface* Concreto = Tinta(ENC_COR_CONCRETO, 0.9f);
	UMaterialInterface* Aco = Tinta(TEXT("#4a4f55"), 0.5f, 0.6f);
	UMaterialInterface* Preto = Tinta(ENC_COR_PRETO, 0.7f);
	const FString Dica = TEXT("Motobomba centrifuga 3 cv");
	const float Y = ENC_BOMBA_Y, Z = ENC_BOMBA_Z, VX = ENC_VOLUTA_X;
	const float BX0 = VX - 0.35f, BX1 = ENC_MOTOR_X1 + 0.2f;
	Peca(0, Concreto, FVector((BX0 + BX1) * 0.5f, ENC_LAJE_Y + 0.035f, Z), FVector(BX1 - BX0, 0.07f, 0.5f), true);
	Peca(0, Aco, FVector((BX0 + BX1) * 0.5f, ENC_LAJE_Y + 0.085f, Z), FVector(BX1 - BX0 - 0.1f, 0.03f, 0.36f), false);
	UInstancedStaticMeshComponent* GVoluta = IsmDica(1, AzulBomba, Dica);
	Cil(FVector(VX - ENC_VOLUTA_ESP / 2.f, Y, Z), FVector(VX + ENC_VOLUTA_ESP / 2.f, Y, Z), ENC_VOLUTA_R, AzulBomba, GVoluta);
	Cil(FVector(VX - ENC_VOLUTA_ESP / 2.f - 0.15f, Y, Z), FVector(VX - ENC_VOLUTA_ESP / 2.f, Y, Z), 0.05f, AzulBomba, GVoluta);       // bocal de succao
	Cil(FVector(VX, Y + 0.1f, Z), FVector(VX, Y + ENC_VOLUTA_R + 0.02f, Z), 0.05f, AzulBomba, GVoluta);                             // bocal de recalque
	Cil(FVector(VX + ENC_VOLUTA_ESP / 2.f, Y, Z), FVector(ENC_MOTOR_X0, Y, Z), 0.085f, AzulBomba, GVoluta);                         // lanterna
	Peca(0, AzulBomba, FVector(VX, ENC_LAJE_Y + 0.12f, Z), FVector(0.1f, 0.06f, 0.24f), false);
	M->PosBomba = AMundoFlor::U(VX, Y, Z);

	// Motor (vibra de leve durante o pulso): carcaca com aletas, tampa do ventilador, grade, caixa de ligacao, pes.
	Vibrantes.Reset();
	BaseVibrantes.Reset();
	Vibrantes.Add(NovaIsm(1, Verde, true));
	Vibrantes.Add(NovaIsm(0, Verde, false));
	Vibrantes.Add(NovaIsm(1, Preto, false));
	BaseVibrantes.SetNum(Vibrantes.Num());
	M->AdicionarDica(Vibrantes[0], Dica);
	const float MX0 = ENC_MOTOR_X0, MX1 = ENC_MOTOR_X1, MR = ENC_MOTOR_R;
	PecaMovel(0, EncTransfCil(FVector(MX0, Y, Z), FVector(MX1, Y, Z), MR));
	for (float X = MX0 + 0.04f; X < MX1 - 0.02f; X += 0.06f)
		PecaMovel(0, EncTransfCil(FVector(X - 0.006f, Y, Z), FVector(X + 0.006f, Y, Z), MR + 0.012f));
	PecaMovel(0, EncTransfCil(FVector(MX1, Y, Z), FVector(MX1 + 0.1f, Y, Z), MR - 0.005f));
	PecaMovel(2, EncTransfCil(FVector(MX1 + 0.1f, Y, Z), FVector(MX1 + 0.104f, Y, Z), MR - 0.03f));
	PecaMovel(1, EncTransfPeca(FVector(MX0 + 0.15f, Y + MR + 0.04f, Z), FVector(0.13f, 0.09f, 0.12f)));
	for (float X : { MX0 + 0.08f, MX1 - 0.08f })
		for (float S : { -1.f, 1.f })
			PecaMovel(1, EncTransfPeca(FVector(X, ENC_LAJE_Y + 0.12f, Z + S * 0.1f), FVector(0.06f, 0.05f, 0.06f)));
	Peca(0, Tinta(TEXT("#d9dcdf"), 0.3f, 0.8f), FVector((MX0 + MX1) * 0.5f, Y, Z + MR + 0.014f), FVector(0.08f, 0.05f, 0.004f));

	// Succao (PVC branco): tomada de cada caixa com registro, coletor com uniao e filtro Y, reducao e flange.
	UMaterialInterface* Branco = Tinta(ENC_COR_PVC, 0.55f);
	UMaterialInterface* Bronze = Tinta(ENC_COR_BRONZE, 0.4f, 0.7f);
	const float ZFrente = ENC_RES_Z + FMath::Sqrt(FMath::Square(ENC_RES_DIAM / 2.f) - FMath::Square(ENC_RES_TOMADA));
	const float XT1 = ENC_RES_X[0] + ENC_RES_TOMADA, XT2 = ENC_RES_X[1] + ENC_RES_TOMADA;
	const float XEntrada = VX - ENC_VOLUTA_ESP / 2.f - 0.15f;
	Cano(TArray<FVector>{ FVector(XT1, Y, ZFrente), FVector(XT1, Y, Z), FVector(XEntrada, Y, Z) }, ENC_R_SUCCAO, Branco, true, false);
	Cano(TArray<FVector>{ FVector(XT2, Y, ZFrente), FVector(XT2, Y, Z) }, ENC_R_SUCCAO, Branco, true, false);
	Te(FVector(XT2, Y, Z), FVector(1, 0, 0), FVector(0, 0, -1), ENC_R_SUCCAO, Branco);
	Registro(FVector(XT1, Y, ZFrente + 0.4f), FVector(0, 0, 1), FVector(0, 1, 0), ENC_R_SUCCAO, TEXT("Registro do reservatorio 1"));
	Registro(FVector(XT2, Y, ZFrente + 0.4f), FVector(0, 0, 1), FVector(0, 1, 0), ENC_R_SUCCAO, TEXT("Registro do reservatorio 2"));
	Cil(FVector(-12.9f, Y, Z), FVector(-12.84f, Y, Z), ENC_R_SUCCAO * 1.5f, Bronze);   // uniao
	{
		// Filtro Y: corpo e perna inclinada para baixo com o tampao da tela.
		const FVector F(-11.3f, Y, Z);
		Cil(F - FVector(0.07f, 0, 0), F + FVector(0.07f, 0, 0), ENC_R_SUCCAO * 1.35f, Bronze);
		Cil(F, F + FVector(0.08f, -0.1f, 0), 0.04f, Bronze);
		Cil(F + FVector(0.08f, -0.1f, 0), F + FVector(0.095f, -0.12f, 0), 0.046f, Tinta(ENC_COR_GALV, 0.4f, 0.8f));
	}
	Luva(FVector(XEntrada - 0.06f, Y, Z), FVector(1, 0, 0), ENC_R_SUCCAO * 1.15f, Branco);   // reducao excentrica
	Flange(FVector(XEntrada, Y, Z), FVector(1, 0, 0), ENC_R_SUCCAO);
	for (float X : { -13.4f, -12.3f })
		Suporte(FVector(X, Y, Z), FVector(1, 0, 0), ENC_R_SUCCAO, ENC_LAJE_Y);

	// Recalque (azul): flange, valvula de retencao, registro, manometro e curva para os filtros nos fundos.
	UMaterialInterface* Azul = Tinta(ENC_COR_AZUL, 0.5f);
	const FVector Topo(VX, Y + ENC_VOLUTA_R + 0.02f, Z);
	Cano(TArray<FVector>{ Topo, FVector(VX, ENC_RECALQUE_Y, Z), FVector(VX, ENC_RECALQUE_Y, ENC_FILTRO_Z) }, ENC_R_RECALQUE, Azul, true, false);
	Flange(Topo + FVector(0, 0.012f, 0), FVector(0, 1, 0), ENC_R_RECALQUE);
	Peca(0, Aco, FVector(VX, 0.78f, Z), FVector(0.12f, 0.13f, 0.11f), false, IsmDica(0, Aco, TEXT("Valvula de retencao")));
	Cil(FVector(VX, 0.78f, Z + 0.055f), FVector(VX, 0.78f, Z + 0.08f), 0.035f, Aco);
	Registro(FVector(VX, 0.98f, Z), FVector(0, 1, 0), FVector(0, 0, 1), ENC_R_RECALQUE, TEXT("Registro de recalque da bomba"));
	Manometro(FVector(VX, 1.2f, Z), FVector(0, 0, 1), 0.08f, 3.2f, TEXT("Manometro da bomba"));
}

void AEncanamentos::CriarFiltrosEInjetor()
{
	UMaterialInterface* Azul = Tinta(ENC_COR_AZUL, 0.5f);
	UMaterialInterface* Branco = Tinta(ENC_COR_PVC, 0.55f);
	UMaterialInterface* Vermelho = Tinta(ENC_COR_VERMELHO, 0.45f);
	UMaterialInterface* Preto = Tinta(ENC_COR_PRETO, 0.7f);
	UMaterialInterface* Galv = Tinta(ENC_COR_GALV, 0.4f, 0.8f);
	UMaterialInterface* Bronze = Tinta(ENC_COR_BRONZE, 0.4f, 0.7f);
	const float FX0 = ENC_FILTROS_X[0], FX1 = ENC_FILTROS_X[ENC_N_FILTROS - 1];

	// Bateria de filtros de disco: coletor de entrada em cima, filtros pendurados, saidas para o coletor de baixo.
	Cano(TArray<FVector>{ FVector(FX0, ENC_RECALQUE_Y, ENC_FILTRO_Z), FVector(FX1, ENC_RECALQUE_Y, ENC_FILTRO_Z) }, ENC_R_RECALQUE, Azul, true, false);
	Te(FVector(ENC_VOLUTA_X, ENC_RECALQUE_Y, ENC_FILTRO_Z), FVector(1, 0, 0), FVector(0, 0, 1), ENC_R_RECALQUE, Azul);
	UInstancedStaticMeshComponent* GFiltro = IsmDica(1, Vermelho, TEXT("Filtros de disco 120 mesh"));
	for (int32 i = 0; i < ENC_N_FILTROS; i++)
	{
		const float X = ENC_FILTROS_X[i];
		Peca(0, Preto, FVector(X, ENC_FILTRO_TOPO + 0.05f, ENC_FILTRO_Z), FVector(0.12f, 0.1f, 0.13f));
		Cil(FVector(X, ENC_FILTRO_TOPO, ENC_FILTRO_Z), FVector(X, ENC_FILTRO_FUNDO, ENC_FILTRO_Z), ENC_R_FILTRO, Vermelho, GFiltro);
		Cil(FVector(X, ENC_FILTRO_TOPO - 0.05f, ENC_FILTRO_Z), FVector(X, ENC_FILTRO_TOPO - 0.02f, ENC_FILTRO_Z), ENC_R_FILTRO + 0.008f, Preto);
		Cil(FVector(X, ENC_FILTRO_FUNDO, ENC_FILTRO_Z), FVector(X, ENC_FILTRO_FUNDO - 0.03f, ENC_FILTRO_Z), 0.05f, Preto);
		Cil(FVector(X, ENC_FILTRO_FUNDO - 0.03f, ENC_FILTRO_Z), FVector(X, ENC_FILTRO_FUNDO - 0.07f, ENC_FILTRO_Z), 0.01f, Bronze);   // dreno
		// Saida lateral do filtro para o coletor de baixo.
		const FVector S0(X, ENC_COLETOR_Y, ENC_FILTRO_Z - ENC_R_FILTRO), S1(X, ENC_COLETOR_Y, ENC_COLETOR_Z);
		Cil(S0, S1, ENC_R_RAMAL, Azul);
		M->CanosAgua.Add(EncCm(S0));
		M->CanosAgua.Add(EncCm(S1));
		if (i == 0) Cotovelo(S1, FVector(0, 0, -1), FVector(1, 0, 0), ENC_R_ADUTORA, Azul);
		else Te(S1, FVector(1, 0, 0), FVector(0, 0, 1), ENC_R_ADUTORA, Azul);
	}
	Cil(FVector(FX0 - 0.04f, ENC_RECALQUE_Y, ENC_FILTRO_Z), FVector(FX0, ENC_RECALQUE_Y, ENC_FILTRO_Z), ENC_R_RECALQUE * 1.2f, Azul);   // tampoes
	Cil(FVector(FX1, ENC_RECALQUE_Y, ENC_FILTRO_Z), FVector(FX1 + 0.04f, ENC_RECALQUE_Y, ENC_FILTRO_Z), ENC_R_RECALQUE * 1.2f, Azul);
	// Manometro de entrada dos filtros (em cima do coletor, virado para a frente).
	const float XM = (ENC_FILTROS_X[1] + ENC_FILTROS_X[2]) * 0.5f;
	Cil(FVector(XM, ENC_RECALQUE_Y, ENC_FILTRO_Z), FVector(XM, ENC_RECALQUE_Y + 0.11f, ENC_FILTRO_Z), 0.008f, Bronze);
	Manometro(FVector(XM, ENC_RECALQUE_Y + 0.11f, ENC_FILTRO_Z), FVector(0, 0, 1), 0.012f, 3.f, TEXT("Manometro dos filtros"));
	// Cavaletes galvanizados que seguram os coletores.
	for (float X : { -10.45f, -9.15f })
	{
		Cil(FVector(X, ENC_LAJE_Y, ENC_COLETOR_Z), FVector(X, ENC_COLETOR_Y - ENC_R_ADUTORA, ENC_COLETOR_Z), 0.02f, Galv);
		Peca(0, Galv, FVector(X, ENC_LAJE_Y + 0.005f, ENC_COLETOR_Z), FVector(0.12f, 0.01f, 0.12f));
	}

	// Injetor Venturi em bypass no coletor de saida: registro de pressao diferencial no meio, laco por cima.
	const float XI = (ENC_INJ_X0 + ENC_INJ_X1) * 0.5f;
	Cano(TArray<FVector>{ FVector(ENC_INJ_X0, ENC_COLETOR_Y, ENC_COLETOR_Z), FVector(ENC_INJ_X0, ENC_INJ_Y, ENC_COLETOR_Z),
		FVector(ENC_INJ_X1, ENC_INJ_Y, ENC_COLETOR_Z), FVector(ENC_INJ_X1, ENC_COLETOR_Y, ENC_COLETOR_Z) }, ENC_R_INJ, Branco, false, false);
	for (float X : { ENC_INJ_X0, ENC_INJ_X1 })
	{
		Te(FVector(X, ENC_COLETOR_Y, ENC_COLETOR_Z), FVector(1, 0, 0), FVector(0, 1, 0), ENC_R_ADUTORA, Azul);
		// Registro de esfera em cada perna do laco.
		Cil(FVector(X, 1.12f, ENC_COLETOR_Z), FVector(X, 1.19f, ENC_COLETOR_Z), 0.03f, Preto);
		Peca(0, Tinta(ENC_COR_AZUL, 0.5f), FVector(X + 0.045f, 1.165f, ENC_COLETOR_Z), FVector(0.09f, 0.012f, 0.018f));
	}
	Registro(FVector(XI, ENC_COLETOR_Y, ENC_COLETOR_Z), FVector(1, 0, 0), FVector(0, 0, 1), ENC_R_ADUTORA, TEXT("Registro do injetor (bypass)"));
	{
		UInstancedStaticMeshComponent* GInj = IsmDica(1, Preto, TEXT("Injetor de fertilizante (Venturi)"));
		Cil(FVector(XI - 0.12f, ENC_INJ_Y, ENC_COLETOR_Z), FVector(XI - 0.04f, ENC_INJ_Y, ENC_COLETOR_Z), 0.032f, Preto, GInj);
		Cil(FVector(XI - 0.04f, ENC_INJ_Y, ENC_COLETOR_Z), FVector(XI + 0.04f, ENC_INJ_Y, ENC_COLETOR_Z), 0.02f, Preto, GInj);
		Cil(FVector(XI + 0.04f, ENC_INJ_Y, ENC_COLETOR_Z), FVector(XI + 0.12f, ENC_INJ_Y, ENC_COLETOR_Z), 0.032f, Preto, GInj);
		Cil(FVector(XI, ENC_INJ_Y, ENC_COLETOR_Z), FVector(XI, ENC_INJ_Y - 0.08f, ENC_COLETOR_Z), 0.012f, Preto);
	}

	// Tanques de solucao (A e B) com agitador; mangueiras de succao ate o injetor.
	UMaterialInterface* Mangueira = Tinta(TEXT("#7fbf8a"), 0.3f);
	const TCHAR* Tampas[] = { TEXT("#2b5fb8"), TEXT("#e67e22") };
	const TCHAR* Dicas[] = { TEXT("Tanque de fertilizante A (nitrato de calcio)"), TEXT("Tanque de fertilizante B (NPK e micronutrientes)") };
	const FVector Porta(XI, ENC_INJ_Y - 0.08f, ENC_COLETOR_Z);
	for (int32 i = 0; i < ENC_N_TANQUES; i++)
	{
		const float TZ = ENC_TANQUE_Z[i];
		const float YT = ENC_LAJE_Y + ENC_TANQUE_ALT;
		UMaterialInterface* Corpo = Tinta(TEXT("#f3f1ea"), 0.6f);
		Cil(FVector(ENC_TANQUE_X, ENC_LAJE_Y, TZ), FVector(ENC_TANQUE_X, YT, TZ), ENC_TANQUE_R, Corpo, IsmDica(1, Corpo, Dicas[i]));
		Cil(FVector(ENC_TANQUE_X, YT, TZ), FVector(ENC_TANQUE_X, YT + 0.035f, TZ), ENC_TANQUE_R * 0.75f, Tinta(Tampas[i], 0.5f));
		Cil(FVector(ENC_TANQUE_X, YT + 0.035f, TZ), FVector(ENC_TANQUE_X, YT + 0.15f, TZ), 0.045f, Tinta(ENC_COR_CINZA, 0.5f, 0.4f));
		const FVector Entrada(ENC_TANQUE_X - 0.12f, YT + 0.03f, TZ - 0.05f);
		const FVector Meio((Porta.X + Entrada.X) * 0.5f, FMath::Max(Porta.Y, Entrada.Y) - 0.06f, (Porta.Z + Entrada.Z) * 0.5f);
		Cil(Porta, Meio, ENC_R_MANGUEIRA, Mangueira);
		Cil(Meio, Entrada, ENC_R_MANGUEIRA, Mangueira);
	}
}

void AEncanamentos::CriarQuadro()
{
	// Quadro de comando num pedestal galvanizado, virado para o patio: luzes (verde = bomba ligada), seletor,
	// botao de emergencia, display do temporizador e eletroduto ate o motor.
	UMaterialInterface* Galv = Tinta(ENC_COR_GALV, 0.4f, 0.8f);
	UMaterialInterface* Preto = Tinta(ENC_COR_PRETO, 0.7f);
	const float QX = ENC_QUADRO_X, QY = ENC_QUADRO_Y, QZ = ENC_QUADRO_Z;
	const float Zf = QZ + ENC_QUADRO_P / 2.f;
	for (float S : { -0.2f, 0.2f })
		Peca(0, Galv, FVector(QX + S, (ENC_LAJE_Y + QY + ENC_QUADRO_H / 2.f) * 0.5f, QZ - ENC_QUADRO_P / 2.f - 0.02f), FVector(0.04f, QY + ENC_QUADRO_H / 2.f - ENC_LAJE_Y, 0.04f), true);
	M->Caixa(QX, QY, QZ, ENC_QUADRO_W, ENC_QUADRO_H, ENC_QUADRO_P, M->Cor(TEXT("#d9dbd7"), 0.5f, 0.2f), TEXT("Painel da irrigacao"));
	Peca(0, Tinta(TEXT("#e6e8e4"), 0.45f, 0.2f), FVector(QX, QY, Zf + 0.004f), FVector(ENC_QUADRO_W - 0.04f, ENC_QUADRO_H - 0.04f, 0.008f));
	Peca(0, Tinta(ENC_COR_CINZA, 0.5f, 0.5f), FVector(QX + ENC_QUADRO_W / 2.f - 0.05f, QY, Zf + 0.012f), FVector(0.015f, 0.08f, 0.012f));   // fecho
	// Luzes: verde (bomba ligada, animada), ambar (energia), vermelha (falha, apagada).
	const float YL = QY + 0.26f;
	const float Xs[] = { QX - 0.15f, QX - 0.03f, QX + 0.09f };
	UMaterialInterface* Luzes[] = { LuzVerde ? static_cast<UMaterialInterface*>(LuzVerde) : M->Cor(TEXT("#3cff5a")), M->Emissivo(TEXT("#ffb020"), 4.f), Tinta(TEXT("#5a1414"), 0.3f) };
	for (int32 i = 0; i < 3; i++)
	{
		Cil(FVector(Xs[i], YL, Zf + 0.008f), FVector(Xs[i], YL, Zf + 0.018f), 0.028f, Preto);
		Cil(FVector(Xs[i], YL, Zf + 0.018f), FVector(Xs[i], YL, Zf + 0.03f), 0.02f, Luzes[i], Ism(1, Luzes[i], false));
	}
	// Seletor manual/automatico, botao de emergencia e display.
	Cil(FVector(QX - 0.15f, QY + 0.1f, Zf + 0.008f), FVector(QX - 0.15f, QY + 0.1f, Zf + 0.04f), 0.024f, Preto);
	Peca(0, Tinta(TEXT("#f2f2f2"), 0.4f), FVector(QX - 0.15f, QY + 0.11f, Zf + 0.042f), FVector(0.006f, 0.03f, 0.004f));
	Peca(0, Tinta(TEXT("#f2c12e"), 0.5f), FVector(QX + 0.12f, QY + 0.1f, Zf + 0.01f), FVector(0.09f, 0.09f, 0.005f));
	Cil(FVector(QX + 0.12f, QY + 0.1f, Zf + 0.012f), FVector(QX + 0.12f, QY + 0.1f, Zf + 0.045f), 0.016f, Tinta(ENC_COR_VERMELHO, 0.4f));
	Bola(FVector(QX + 0.12f, QY + 0.1f, Zf + 0.045f), 0.028f, Tinta(ENC_COR_VERMELHO, 0.4f));
	Peca(0, M->Emissivo(TEXT("#7fdc8a"), 0.8f), FVector(QX - 0.01f, QY - 0.06f, Zf + 0.01f), FVector(0.17f, 0.07f, 0.006f));
	M->Texto(TEXT("IRRIGACAO"), AMundoFlor::U(QX, QY - 0.22f, Zf + 0.012f), 0.f, 4.f, FColor(45, 45, 45));
	// Eletroduto do quadro ate a caixa de ligacao do motor (pelo piso da casa).
	const float XM = ENC_MOTOR_X0 + 0.15f;
	Cano(TArray<FVector>{ FVector(QX - 0.18f, QY - ENC_QUADRO_H / 2.f, QZ - 0.02f), FVector(QX - 0.18f, ENC_LAJE_Y + 0.04f, QZ - 0.02f),
		FVector(XM, ENC_LAJE_Y + 0.04f, QZ - 0.02f), FVector(XM, ENC_LAJE_Y + 0.04f, ENC_BOMBA_Z + 0.25f),
		FVector(XM, ENC_BOMBA_Y + ENC_MOTOR_R + 0.04f, ENC_BOMBA_Z + 0.25f), FVector(XM, ENC_BOMBA_Y + ENC_MOTOR_R + 0.04f, ENC_BOMBA_Z + 0.06f) },
		ENC_R_ELETRODUTO, Tinta(TEXT("#8c9196"), 0.6f), false, false);
}

// ======================= rede: adutora, troncos e ramais =======================

void AEncanamentos::CriarRede()
{
	UMaterialInterface* Azul = Tinta(ENC_COR_AZUL, 0.5f);
	const float SX = ENC_SAIDA_X, ZP = ENC_Z_PASSEIO, Y = ENC_Y_APOIO;

	// 1) Quem serve cada estufa: a linha do passeio (frente no passeio), o tronco oeste ou o tronco leste.
	struct FEncServico
	{
		int32 Estufa = 0;
		int32 Linha = 0;       // 0 passeio, 1 oeste, 2 leste
		float BX = 0.f, Tx = 0.f, Tz = 0.f;
		TArray<FVector> Caminho;
	};
	TArray<FEncServico> Servicos;
	float FrenteOeste = -1000.f, FrenteLeste = -1000.f;
	for (int32 i = 0; i < M->EstufasInfo.Num(); i++)
	{
		const FEstufaInfo& E = M->EstufasInfo[i];
		FEncServico S;
		S.Estufa = i;
		S.BX = E.PortaX - ENC_CAB_DX;
		for (int32 Tentativa = 0; Tentativa < 4; Tentativa++)
		{
			bool bPerto = false;
			for (float LX : E.Linhas)
				if (FMath::Abs(LX - S.BX) < ENC_FOLGA_LINHA) bPerto = true;
			if (!bPerto) break;
			S.BX -= 2.f * ENC_FOLGA_LINHA;
		}
		S.Tx = S.BX - ENC_CAB_LARG;
		S.Tz = E.FrenteZ + ENC_CAB_DZ;
		if (E.FrenteZ >= ENC_Z_FRENTE_PASSEIO) S.Linha = 0;
		else if ((E.MinX + E.MaxX) * 0.5f < SX)
		{
			S.Linha = 1;
			FrenteOeste = FMath::Max(FrenteOeste, E.FrenteZ);
		}
		else
		{
			S.Linha = 2;
			FrenteLeste = FMath::Max(FrenteLeste, E.FrenteZ);
		}
		Servicos.Add(S);
	}
	const float ZTO = FMath::Max(ENC_TRONCO_OESTE_Z, FrenteOeste + ENC_FOLGA_TRONCO);
	const float ZTE = FMath::Max(ENC_TRONCO_LESTE_Z, FrenteLeste + ENC_FOLGA_TRONCO);
	// Descida do tronco leste: a padrao, ou o primeiro corredor livre entre as estufas.
	float XL = ENC_TRONCO_LESTE_X;
	{
		TArray<float> Cands;
		Cands.Add(ENC_TRONCO_LESTE_X);
		for (const FEncRet& O : Obstaculos)
		{
			Cands.Add(O.X1 + ENC_CORREDOR - ENC_FOLGA_ESTUFA);
			Cands.Add(O.X0 - ENC_CORREDOR + ENC_FOLGA_ESTUFA);
		}
		Cands.Sort([](float A1, float A2) { return FMath::Abs(A1 - ENC_TRONCO_LESTE_X) < FMath::Abs(A2 - ENC_TRONCO_LESTE_X); });
		for (float Xc : Cands)
			if (Xc > SX + 1.f && Livre(FVector(Xc, Y, ZP), FVector(Xc, Y, ZTE)))
			{
				XL = Xc;
				break;
			}
	}

	// 2) Rotas dos ramais (ortogonais, contornando as estufas da frente) e alcance de cada linha.
	float XOeste = SX, XLeste = XL, XPasMin = SX, XPasMax = SX;
	bool bOeste = false, bLeste = false;
	for (FEncServico& S : Servicos)
	{
		const FEstufaInfo& E = M->EstufasInfo[S.Estufa];
		if (S.Linha == 0)
		{
			S.Caminho = { FVector(S.Tx, Y, ZP), FVector(S.Tx, Y, S.Tz) };
			XPasMin = FMath::Min(XPasMin, S.Tx);
			XPasMax = FMath::Max(XPasMax, S.Tx);
		}
		else if (S.Linha == 1)
		{
			Rota(E, S.Tx, S.Tz, ZTO, -ENC_X_LIMITE, SX - 0.5f, S.Caminho);
			XOeste = FMath::Min(XOeste, static_cast<float>(S.Caminho[0].X));
			bOeste = true;
		}
		else
		{
			Rota(E, S.Tx, S.Tz, ZTE, XL, ENC_X_LIMITE, S.Caminho);
			XLeste = FMath::Max(XLeste, static_cast<float>(S.Caminho[0].X));
			bLeste = true;
		}
	}

	// 3) Saida da central: coletor -> fundos -> desce (registro geral) -> enterrada ate o passeio.
	Cano(TArray<FVector>{ FVector(ENC_FILTROS_X[0], ENC_COLETOR_Y, ENC_COLETOR_Z), FVector(SX, ENC_COLETOR_Y, ENC_COLETOR_Z),
		FVector(SX, ENC_COLETOR_Y, ENC_SAIDA_Z), FVector(SX, Y, ENC_SAIDA_Z), FVector(SX, Y, ZP) }, ENC_R_ADUTORA, Azul, true, false);
	Registro(FVector(SX, 0.62f, ENC_SAIDA_Z), FVector(0, 1, 0), FVector(1, 0, 0), ENC_R_ADUTORA, TEXT("Registro geral da adutora"));
	if (Servicos.Num() == 0) return;
	TampaValvula(SX, ZP);

	// 4) Linha do passeio (enterrada) e troncos.
	const float XPasLeste = bLeste ? FMath::Max(XPasMax, XL) : XPasMax;
	if (XPasLeste > SX + 0.05f) Cano(TArray<FVector>{ FVector(SX, Y, ZP), FVector(XPasLeste, Y, ZP) }, ENC_R_ADUTORA, Azul, true);
	if (XPasMin < SX - 0.05f) Cano(TArray<FVector>{ FVector(SX, Y, ZP), FVector(XPasMin, Y, ZP) }, ENC_R_ADUTORA, Azul, true);
	if (bOeste)
	{
		TArray<FVector> Tronco = { FVector(SX, Y, ZP), FVector(SX, Y, ZTO) };
		if (XOeste < SX - 0.05f) Tronco.Add(FVector(XOeste, Y, ZTO));
		Cano(Tronco, ENC_R_ADUTORA, Azul, true);
	}
	if (bLeste)
	{
		if (XL < XPasLeste - 0.05f) TampaValvula(XL, ZP);
		else TampaInspecao(XL, ZP);
		TArray<FVector> Tronco = { FVector(XL, Y, ZP), FVector(XL, Y, ZTE) };
		if (XLeste > XL + 0.05f) Tronco.Add(FVector(XLeste, Y, ZTE));
		Cano(Tronco, ENC_R_ADUTORA, Azul, true);
	}

	// 5) Ramais: te (ou caixa de registro) no tronco, rota ate a frente da estufa, cavalete, barrilete e linhas.
	for (const FEncServico& S : Servicos)
	{
		const FEstufaInfo& E = M->EstufasInfo[S.Estufa];
		if (S.Caminho.Num() == 0) continue;
		const FVector J = S.Caminho[0];
		FVector DT(1, 0, 0);
		float XFim = XPasLeste;
		if (S.Linha == 0)
		{
			if (J.X < SX) { DT = FVector(-1, 0, 0); XFim = XPasMin; }
		}
		else if (S.Linha == 1) { DT = FVector(-1, 0, 0); XFim = XOeste; }
		else XFim = XLeste;
		const FVector DR = S.Caminho.Num() > 1 ? (S.Caminho[1] - J).GetSafeNormal() : FVector(0, 0, -1);
		if (Enterrado(J.X, J.Z)) TampaValvula(static_cast<float>(J.X), static_cast<float>(J.Z));
		else
		{
			if (FMath::Abs(J.X - XFim) < 0.02) Cotovelo(J, DT, DR, ENC_R_ADUTORA, Azul);
			else Te(J, DT, DR, ENC_R_ADUTORA, Azul);
			const FVector PR = J + DR * ENC_REGISTRO_RAMAL;
			if (!Enterrado(PR.X, PR.Z)) Registro(PR, DR, FVector(0, 1, 0), ENC_R_RAMAL, FString());
		}
		TArray<FVector> Pontos = S.Caminho;
		const float ZB = E.FrenteZ - ENC_DENTRO;
		Pontos.Add(FVector(S.Tx, ENC_CAB_Y, S.Tz));
		Pontos.Add(FVector(S.BX, ENC_CAB_Y, S.Tz));
		Pontos.Add(FVector(S.BX, ENC_BARRILETE_Y, S.Tz));
		Pontos.Add(FVector(S.BX, ENC_BARRILETE_Y, ZB));
		Cano(Pontos, ENC_R_RAMAL, Azul, true, true);
		CriarCabecal(E, S.BX, S.Tz, Enterrado(S.Tx, S.Tz));
		CriarInterior(E, S.BX);
	}
}

bool AEncanamentos::Rota(const FEstufaInfo& E, float Tx, float Tz, float ZT, float Lo, float Hi, TArray<FVector>& Saida) const
{
	// Reto do tronco ate a frente; se uma estufa da frente atrapalha, desce por um corredor entre as estufas
	// e chega pela frente da estufa (preferindo o corredor mais perto do cavalete).
	const float Y = ENC_Y_APOIO;
	TArray<float> Cands;
	Cands.Add(FMath::Clamp(Tx, Lo, Hi));
	Cands.Add(E.MinX - ENC_CORREDOR);
	Cands.Add(E.MaxX + ENC_CORREDOR);
	for (const FEncRet& O : Obstaculos)
	{
		Cands.Add(O.X0 - ENC_CORREDOR + ENC_FOLGA_ESTUFA);
		Cands.Add(O.X1 + ENC_CORREDOR - ENC_FOLGA_ESTUFA);
	}
	Cands.Sort([Tx](float A1, float A2) { return FMath::Abs(A1 - Tx) < FMath::Abs(A2 - Tx); });
	for (float Xc : Cands)
	{
		if (Xc < Lo - 0.01f || Xc > Hi + 0.01f) continue;
		TArray<FVector> P;
		if (FMath::Abs(Xc - Tx) < 0.01f) P = { FVector(Tx, Y, ZT), FVector(Tx, Y, Tz) };
		else
		{
			const float Zm = Tz + ENC_RECUO_ROTA;
			P = { FVector(Xc, Y, ZT), FVector(Xc, Y, Zm), FVector(Tx, Y, Zm), FVector(Tx, Y, Tz) };
		}
		bool bOk = true;
		for (int32 i = 0; i + 1 < P.Num() && bOk; i++) bOk = Livre(P[i], P[i + 1]);
		if (bOk)
		{
			Saida = P;
			return true;
		}
	}
	Saida = { FVector(FMath::Clamp(Tx, Lo, Hi), Y, ZT), FVector(FMath::Clamp(Tx, Lo, Hi), Y, Tz) };
	if (FMath::Abs(Saida[0].X - Tx) > 0.01) Saida.Add(FVector(Tx, Y, Tz));
	return false;
}

void AEncanamentos::CriarCabecal(const FEstufaInfo& E, float BX, float Tz, bool bEnterrado)
{
	// Cavalete na frente da estufa (fluxo da esquerda para a direita): registro, filtro de linha, hidrometro;
	// na subida: valvula solenoide com LED e manometro; poste galvanizado com abracadeiras e placa da estufa.
	UMaterialInterface* Preto = Tinta(ENC_COR_PRETO, 0.7f);
	UMaterialInterface* Vermelho = Tinta(ENC_COR_VERMELHO, 0.45f);
	UMaterialInterface* Galv = Tinta(ENC_COR_GALV, 0.4f, 0.8f);
	UMaterialInterface* Bronze = Tinta(ENC_COR_BRONZE, 0.4f, 0.7f);
	UMaterialInterface* Azul = Tinta(ENC_COR_AZUL, 0.5f);
	const float Tx = BX - ENC_CAB_LARG, YC = ENC_CAB_Y;
	if (!bEnterrado)
		Peca(0, Tinta(ENC_COR_CONCRETO, 0.9f), FVector(BX - ENC_CAB_LARG * 0.5f + 0.05f, 0.025f, Tz), FVector(ENC_CAB_LARG + 0.5f, 0.05f, 0.6f), true);

	Registro(FVector(Tx + 0.18f, YC, Tz), FVector(1, 0, 0), FVector(0, 1, 0), ENC_R_RAMAL, FString::Printf(TEXT("Registro de irrigacao da %s"), *E.Nome));
	{
		const FVector F(Tx + 0.38f, YC, Tz);
		Peca(0, Preto, F, FVector(0.09f, 0.08f, 0.09f));
		Cil(F - FVector(0, 0.04f, 0), F - FVector(0, 0.22f, 0), 0.042f, Vermelho, IsmDica(1, Vermelho, TEXT("Filtro de linha (disco 120 mesh)")));
		Cil(F - FVector(0, 0.06f, 0), F - FVector(0, 0.085f, 0), 0.047f, Preto);
		Cil(F - FVector(0, 0.22f, 0), F - FVector(0, 0.24f, 0), 0.025f, Preto);
	}
	{
		const FString Dica = FString::Printf(TEXT("Hidrometro da %s"), *E.Nome);
		const FVector H(Tx + 0.6f, YC, Tz);
		Peca(0, Bronze, H, FVector(0.16f, 0.08f, 0.09f), false, IsmDica(0, Bronze, Dica));
		Cil(H + FVector(0, 0.04f, 0), H + FVector(0, 0.075f, 0), 0.045f, Preto, IsmDica(1, Preto, Dica));
		Cil(H + FVector(0, 0.075f, 0), H + FVector(0, 0.08f, 0), 0.038f, Tinta(TEXT("#f4f4ee"), 0.2f));
		Peca(0, Azul, H + FVector(0, 0.115f, -0.045f), FVector(0.09f, 0.07f, 0.008f));
		for (float S : { -1.f, 1.f })
			Cil(H + FVector(S * 0.08f, 0, 0), H + FVector(S * 0.105f, 0, 0), ENC_R_RAMAL * 1.45f, Bronze);   // porcas
	}
	{
		const FString Dica = FString::Printf(TEXT("Valvula solenoide da %s"), *E.Nome);
		const FVector S(BX, ENC_SOLENOIDE_Y, Tz);
		Cil(S - FVector(0, 0.07f, 0), S + FVector(0, 0.07f, 0), 0.05f, Preto, IsmDica(1, Preto, Dica));
		Cil(S + FVector(0, 0.02f, 0.04f), S + FVector(0, 0.02f, 0.11f), 0.032f, Tinta(TEXT("#1d3557"), 0.5f));
		UMaterialInterface* Led = LuzVerde ? static_cast<UMaterialInterface*>(LuzVerde) : M->Cor(TEXT("#3cff5a"));
		Cil(S + FVector(0, 0.02f, 0.11f), S + FVector(0, 0.02f, 0.118f), 0.01f, Led, Ism(1, Led, false));
		Cil(S + FVector(0.03f, -0.01f, 0.07f), FVector(BX + 0.03f, 0.f, Tz + 0.07f), 0.004f, Tinta(ENC_COR_CINZA, 0.6f));   // cabo
	}
	Manometro(FVector(BX, ENC_MANOMETRO_Y, Tz), FVector(0, 0, 1), 0.07f, 2.5f, FString::Printf(TEXT("Manometro da %s"), *E.Nome));

	// Poste e abracadeiras.
	const float XP = BX + 0.17f;
	Peca(0, Galv, FVector(XP, ENC_POSTE_ALT / 2.f, Tz), FVector(0.05f, ENC_POSTE_ALT, 0.05f), true, Ism(0, Galv, true, true));
	for (float YA : { 0.7f, 1.55f, 2.6f, 3.1f })
	{
		Peca(0, Galv, FVector((BX + XP) * 0.5f, YA, Tz), FVector(XP - BX, 0.03f, 0.025f));
		Cil(FVector(BX, YA - 0.02f, Tz), FVector(BX, YA + 0.02f, Tz), ENC_R_RAMAL * 1.25f, Galv);
	}
	Peca(0, Tinta(TEXT("#2b5fb8"), 0.6f), FVector(XP, 1.75f, Tz + 0.03f), FVector(0.22f, 0.08f, 0.008f));
	M->Texto(E.Nome.ToUpper(), AMundoFlor::U(XP, 1.75f, Tz + 0.036f), 0.f, 3.5f, FColor::White);
	// Passagem pela parede da frente (acima da porta de correr aberta): flanges de vedacao dos dois lados.
	for (float S : { 1.f, -1.f })
		Cil(FVector(BX, ENC_BARRILETE_Y, E.FrenteZ + S * 0.015f), FVector(BX, ENC_BARRILETE_Y, E.FrenteZ + S * 0.03f), ENC_R_RAMAL * 2.f, Tinta(ENC_COR_PVC, 0.55f));
}

void AEncanamentos::CriarInterior(const FEstufaInfo& E, float BX)
{
	// Barrilete de PVC branco acima da porta, descidas com registro de linha, linhas de polietileno preto a 2,1 m
	// presas num cabo de aco, microaspersores a cada 1,5 m com microtubo, peso e bailarina.
	if (E.Linhas.Num() == 0) return;
	UMaterialInterface* Branco = Tinta(ENC_COR_PVC, 0.55f);
	UMaterialInterface* Preto = Tinta(ENC_COR_PRETO, 0.7f);
	UMaterialInterface* Galv = Tinta(ENC_COR_GALV, 0.4f, 0.8f);
	UMaterialInterface* Azul = Tinta(ENC_COR_AZUL, 0.5f);
	UMaterialInterface* Cinza = Tinta(ENC_COR_CINZA, 0.5f);
	UMaterialInterface* Chumbo = Tinta(TEXT("#555a5e"), 0.5f, 0.6f);
	UMaterialInterface* Bailarina = Tinta(TEXT("#2a9df4"), 0.4f);
	const float ZB = E.FrenteZ - ENC_DENTRO, YB = ENC_BARRILETE_Y, G = ENC_GOTEJO;
	const float MinZ = E.FrenteZ - E.Comprimento;
	float XMin = BX, XMax = BX;
	for (float X : E.Linhas)
	{
		XMin = FMath::Min(XMin, X);
		XMax = FMath::Max(XMax, X);
	}
	if (XMax - XMin < 0.05f) return;

	// Barrilete e chegada do ramal (vem de fora, de +z).
	Cano(TArray<FVector>{ FVector(XMin, YB, ZB), FVector(XMax, YB, ZB) }, ENC_R_BARRILETE, Branco, true, false);
	const FVector Q(BX, YB, ZB);
	if (BX > XMin + 0.02f && BX < XMax - 0.02f) Te(Q, FVector(1, 0, 0), FVector(0, 0, 1), ENC_R_BARRILETE, Branco);
	else Cotovelo(Q, FVector(0, 0, -1), BX <= XMin + 0.02f ? FVector(1, 0, 0) : FVector(-1, 0, 0), ENC_R_BARRILETE, Branco);
	for (float X = XMin + 0.4f; X < XMax - 0.2f; X += ENC_PASSO_SUPORTE)
	{
		Peca(0, Galv, FVector(X, YB - ENC_R_BARRILETE - 0.015f, E.FrenteZ - ENC_DENTRO * 0.5f), FVector(0.03f, 0.03f, ENC_DENTRO + 0.03f));
		Cil(FVector(X - 0.015f, YB, ZB), FVector(X + 0.015f, YB, ZB), ENC_R_BARRILETE * 1.2f, Galv);
	}
	// Ventosa (valvula de ar) no ponto alto, perto da ponta.
	const float XAr = BX < XMax - 0.5f ? XMax - 0.25f : XMin + 0.25f;
	Cil(FVector(XAr, YB, ZB), FVector(XAr, YB + 0.09f, ZB), 0.008f, Branco);
	Cil(FVector(XAr, YB + 0.09f, ZB), FVector(XAr, YB + 0.16f, ZB), 0.022f, Preto);

	for (float X : E.Linhas)
	{
		const FVector Topo(X, YB, ZB), Curva(X, G, ZB);
		if (X <= XMin + 0.02f && BX > XMin + 0.02f) Cotovelo(Topo, FVector(-1, 0, 0), FVector(0, -1, 0), ENC_R_BARRILETE, Branco);
		else if (X >= XMax - 0.02f && BX < XMax - 0.02f) Cotovelo(Topo, FVector(1, 0, 0), FVector(0, -1, 0), ENC_R_BARRILETE, Branco);
		else Te(Topo, FVector(1, 0, 0), FVector(0, -1, 0), ENC_R_BARRILETE, Branco);
		// Descida com registro de esfera; curva e adaptador para o polietileno.
		Cano(TArray<FVector>{ Topo, Curva }, ENC_R_DESCIDA, Branco, true, false);
		Cil(FVector(X, ENC_REG_LINHA_Y - 0.04f, ZB), FVector(X, ENC_REG_LINHA_Y + 0.04f, ZB), 0.026f, Preto);
		Peca(0, Azul, FVector(X + 0.045f, ENC_REG_LINHA_Y + 0.02f, ZB), FVector(0.09f, 0.012f, 0.018f));
		Cotovelo(Curva, FVector(0, -1, 0), FVector(0, 0, -1), ENC_R_DESCIDA, Branco);
		Cil(FVector(X, G, ZB - ENC_R_DESCIDA * 2.4f), FVector(X, G, ZB - ENC_R_DESCIDA * 2.4f - 0.04f), ENC_R_LINHA * 1.9f, Cinza);
		// Linha preta ate o fundo, com o final dobrado e amarrado.
		Cano(TArray<FVector>{ Curva, FVector(X, G, E.Z0) }, ENC_R_LINHA, Preto, true, false);
		Cil(FVector(X, G, E.Z0), FVector(X, G, E.Z0 - 0.06f), ENC_R_LINHA * 1.6f, Preto);
		Cil(FVector(X, G, E.Z0 - 0.03f), FVector(X, G, E.Z0 - 0.04f), ENC_R_LINHA * 2.f, Galv);
		// Cabo de aco preso na descida e na parede do fundo.
		Cil(FVector(X, ENC_CABO_Y, ZB - ENC_R_DESCIDA - 0.004f), FVector(X, ENC_CABO_Y, MinZ + 0.05f), ENC_R_CABO, Galv);
		Peca(0, Galv, FVector(X, ENC_CABO_Y, MinZ + 0.03f), FVector(0.05f, 0.05f, 0.02f));
		// Microaspersores (a etapa da agua desenha a nevoa e toca o som em cada ponta publicada).
		for (float Z = E.Z0 + ENC_BICO_INI; Z < E.Z1; Z += ENC_BICO_PASSO)
		{
			const float ZG = Z + ENC_BICO_PASSO * 0.5f;
			if (ZG < ZB - 0.15f) Cil(FVector(X, G + ENC_R_LINHA, ZG), FVector(X, ENC_CABO_Y, ZG), 0.0018f, Galv);
			Cil(FVector(X, G - ENC_R_LINHA * 0.5f, Z), FVector(X, ENC_BICO_Y + 0.03f, Z), ENC_R_MICRO, Preto);
			Cil(FVector(X, ENC_BICO_Y + 0.075f, Z), FVector(X, ENC_BICO_Y + 0.04f, Z), 0.011f, Chumbo);
			Cil(FVector(X, ENC_BICO_Y + 0.03f, Z), FVector(X, ENC_BICO_Y + 0.008f, Z), 0.007f, Cinza);
			Cil(FVector(X, ENC_BICO_Y + 0.008f, Z), FVector(X, ENC_BICO_Y, Z), 0.016f, Bailarina);
			M->Bicos.Add(AMundoFlor::U(X, ENC_BICO_Y, Z));
		}
	}
}

// ======================= pecas =======================

UMaterialInterface* AEncanamentos::Tinta(const TCHAR* Hex6, float Rug, float Metal)
{
	return M->Cor(FString(Hex6), Rug, Metal);
}

UInstancedStaticMeshComponent* AEncanamentos::Ism(int32 Malha, UMaterialInterface* Mat, bool bSombra, bool bColisao)
{
	return M->Grupo(M->MalhaBasica(Malha), Mat, FString::Printf(TEXT("enc|%d|%d"), bSombra ? 1 : 0, bColisao ? 1 : 0), bColisao, bSombra);
}

UInstancedStaticMeshComponent* AEncanamentos::IsmDica(int32 Malha, UMaterialInterface* Mat, const FString& Dica)
{
	UInstancedStaticMeshComponent* G = M->Grupo(M->MalhaBasica(Malha), Mat, TEXT("enc-dica|") + Dica, true, true);
	M->AdicionarDica(G, Dica);
	return G;
}

UInstancedStaticMeshComponent* AEncanamentos::NovaIsm(int32 Malha, UMaterialInterface* Mat, bool bColisao)
{
	UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
	G->SetupAttachment(RootComponent);
	G->SetMobility(EComponentMobility::Movable);
	G->SetStaticMesh(M->MalhaBasica(Malha));
	if (Mat) G->SetMaterial(0, Mat);
	G->SetCollisionEnabled(bColisao ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	G->SetCastShadow(false);
	G->RegisterComponent();
	return G;
}

void AEncanamentos::Peca(int32 Malha, UMaterialInterface* Mat, const FVector& C, const FVector& Tam, bool bSombra, UInstancedStaticMeshComponent* Alvo)
{
	UInstancedStaticMeshComponent* G = Alvo ? Alvo : Ism(Malha, Mat, bSombra);
	if (G) G->AddInstance(EncTransfPeca(C, Tam));
}

void AEncanamentos::Cil(const FVector& A, const FVector& B, float Raio, UMaterialInterface* Mat, UInstancedStaticMeshComponent* Alvo)
{
	if (FVector::DistSquared(A, B) < 1e-6) return;
	UInstancedStaticMeshComponent* G = Alvo ? Alvo : Ism(1, Mat, Raio >= 0.025f);
	if (G) G->AddInstance(EncTransfCil(A, B, Raio));
}

void AEncanamentos::Bola(const FVector& C, float Raio, UMaterialInterface* Mat, UInstancedStaticMeshComponent* Alvo)
{
	Peca(2, Mat, C, FVector(Raio * 2.f), Raio >= 0.04f, Alvo);
}

void AEncanamentos::PecaMovel(int32 Indice, const FTransform& T)
{
	if (!Vibrantes.IsValidIndex(Indice) || !Vibrantes[Indice]) return;
	Vibrantes[Indice]->AddInstance(T);
	BaseVibrantes[Indice].Add(T);
}

// ======================= canos e conexoes =======================

void AEncanamentos::Cano(const TArray<FVector>& Pontos, float Raio, UMaterialInterface* Mat, bool bAgua, bool bApoiado)
{
	// Divide a poligonal em pedacos visiveis e enterrados (trechos rentes ao chao que cruzam passagens),
	// desenha os visiveis com luvas e bercos, e liga tudo com curvas, mergulhos e tampas de inspecao.
	struct FEncPedaco
	{
		FVector A;
		FVector B;
		bool bBaixo;
	};
	TArray<FEncPedaco> Pedacos;
	for (int32 i = 0; i + 1 < Pontos.Num(); i++)
	{
		const FVector& A = Pontos[i];
		const FVector& B = Pontos[i + 1];
		const double Len = FVector::Dist(A, B);
		if (Len < 0.005) continue;
		const bool bNaCentral = EncDentro(ENC_CENTRAL, A.X, A.Z) && EncDentro(ENC_CENTRAL, B.X, B.Z);
		const bool bRente = FMath::Abs(A.Y - B.Y) < 0.01 && A.Y < ENC_Y_ENTERRAVEL && !bNaCentral;
		if (!bRente)
		{
			Pedacos.Add({ A, B, false });
			continue;
		}
		TArray<FVector2D> Faixas;
		for (const FEncRet& R : Passagens)
		{
			double T0 = 0.0, T1 = 1.0;
			if (EncRecortar(A.X, B.X - A.X, R.X0, R.X1, T0, T1) && EncRecortar(A.Z, B.Z - A.Z, R.Z0, R.Z1, T0, T1))
				Faixas.Add(FVector2D(T0, T1));
		}
		Faixas.Sort([](const FVector2D& Um, const FVector2D& Outro) { return Um.X < Outro.X; });
		const double Emenda = ENC_EMENDA_MIN / Len;
		TArray<FVector2D> Juntas;
		for (const FVector2D& F : Faixas)
		{
			if (Juntas.Num() > 0 && F.X <= Juntas.Last().Y + Emenda) Juntas.Last().Y = FMath::Max(Juntas.Last().Y, F.Y);
			else Juntas.Add(F);
		}
		double Cur = 0.0;
		for (const FVector2D& Jt : Juntas)
		{
			if (Jt.X > Cur + 1e-4) Pedacos.Add({ FMath::Lerp(A, B, Cur), FMath::Lerp(A, B, Jt.X), false });
			Pedacos.Add({ FMath::Lerp(A, B, Jt.X), FMath::Lerp(A, B, Jt.Y), true });
			Cur = Jt.Y;
		}
		if (Cur < 1.0 - 1e-4) Pedacos.Add({ FMath::Lerp(A, B, Cur), B, false });
	}

	for (const FEncPedaco& Pd : Pedacos)
	{
		if (Pd.bBaixo)
		{
			Faixa(Pd.A, Pd.B);
			continue;
		}
		const FVector Dir = (Pd.B - Pd.A).GetSafeNormal();
		const double Len = FVector::Dist(Pd.A, Pd.B);
		Cil(Pd.A, Pd.B, Raio, Mat);
		if (bAgua)
		{
			M->CanosAgua.Add(EncCm(Pd.A));
			M->CanosAgua.Add(EncCm(Pd.B));
		}
		const bool bChao = FMath::Abs(Dir.Y) < 0.01 && Pd.A.Y < ENC_Y_ENTERRAVEL;
		if (bApoiado && bChao && Len > 0.9)
			for (double S = 0.45; S < Len - 0.3; S += ENC_PASSO_SUPORTE) Suporte(Pd.A + Dir * S, Dir, Raio, 0.f);
		for (double S = ENC_BARRA; S < Len - 0.2; S += ENC_BARRA) Luva(Pd.A + Dir * S, Dir, Raio, Mat);
	}

	for (int32 k = 0; k + 1 < Pedacos.Num(); k++)
	{
		const FEncPedaco& P1 = Pedacos[k];
		const FEncPedaco& P2 = Pedacos[k + 1];
		const FVector Q = P1.B;
		const FVector D1 = (P1.B - P1.A).GetSafeNormal(), D2 = (P2.B - P2.A).GetSafeNormal();
		const bool bVira = FVector::DotProduct(D1, D2) < 0.999;
		if (!P1.bBaixo && !P2.bBaixo)
		{
			if (bVira) Cotovelo(Q, D1, D2, Raio, Mat);
		}
		else if (!P1.bBaixo) Mergulho(Q, D2, Raio, Mat, FMath::Abs(D1.Y) < 0.5);
		else if (!P2.bBaixo) Mergulho(Q, -D1, Raio, Mat, FMath::Abs(D2.Y) < 0.5);
		else if (bVira) TampaInspecao(static_cast<float>(Q.X), static_cast<float>(Q.Z));
	}
}

void AEncanamentos::Cotovelo(const FVector& Q, const FVector& D1, const FVector& D2, float Raio, UMaterialInterface* Mat)
{
	// Curva de 90 graus soldavel: corpo e as duas bolsas.
	Bola(Q, Raio * 1.22f, Mat);
	Cil(Q - D1 * (Raio * 2.4f), Q, Raio * 1.2f, Mat);
	Cil(Q, Q + D2 * (Raio * 2.4f), Raio * 1.2f, Mat);
}

void AEncanamentos::Te(const FVector& Q, const FVector& DirTronco, const FVector& DirRamal, float Raio, UMaterialInterface* Mat)
{
	Cil(Q - DirTronco * (Raio * 2.2f), Q + DirTronco * (Raio * 2.2f), Raio * 1.22f, Mat);
	Cil(Q, Q + DirRamal * (Raio * 2.6f), Raio * 1.2f, Mat);
}

void AEncanamentos::Luva(const FVector& P, const FVector& Dir, float Raio, UMaterialInterface* Mat)
{
	Cil(P - Dir * (Raio * 1.3f), P + Dir * (Raio * 1.3f), Raio * 1.18f, Mat);
}

void AEncanamentos::Flange(const FVector& P, const FVector& Dir, float Raio)
{
	// Par de flanges de aco pintado com quatro parafusos.
	UMaterialInterface* Aco = Tinta(TEXT("#4a4f55"), 0.5f, 0.6f);
	UMaterialInterface* Galv = Tinta(ENC_COR_GALV, 0.4f, 0.8f);
	const FVector D = Dir.GetSafeNormal();
	Cil(P - D * 0.012f, P + D * 0.012f, Raio * 1.95f, Aco);
	const FVector Ref = FMath::Abs(D.Y) > 0.9 ? FVector(1, 0, 0) : FVector(0, 1, 0);
	const FVector E1 = FVector::CrossProduct(D, Ref).GetSafeNormal();
	const FVector E2 = FVector::CrossProduct(D, E1).GetSafeNormal();
	for (int32 i = 0; i < 4; i++)
	{
		const float A = (i + 0.5f) * UE_PI * 0.5f;
		const FVector O = (E1 * FMath::Cos(A) + E2 * FMath::Sin(A)) * (Raio * 1.6f);
		Cil(P + O - D * 0.022f, P + O + D * 0.022f, 0.006f, Galv);
	}
}

void AEncanamentos::Suporte(const FVector& P, const FVector& Dir, float Raio, float Chao)
{
	// Berco de concreto com abracadeira galvanizada.
	const float H = static_cast<float>(P.Y) - Raio - Chao - 0.005f;
	if (H > 0.02f)
	{
		const bool bEmX = FMath::Abs(Dir.X) > 0.5;
		Peca(0, Tinta(ENC_COR_CONCRETO, 0.9f), FVector(P.X, Chao + H / 2.f, P.Z), bEmX ? FVector(0.14f, H, 0.2f) : FVector(0.2f, H, 0.14f));
	}
	Cil(P - Dir * 0.02f, P + Dir * 0.02f, Raio * 1.2f, Tinta(ENC_COR_GALV, 0.4f, 0.8f));
}

void AEncanamentos::Mergulho(const FVector& Q, const FVector& DirEnterrado, float Raio, UMaterialInterface* Mat, bool bCotovelo)
{
	// O cano faz a curva e entra no chao; ao lado, a tampa da caixa de inspecao (o outro lado da travessia).
	const FVector H = FVector(DirEnterrado.X, 0.0, DirEnterrado.Z).GetSafeNormal();
	if (bCotovelo) Cotovelo(Q, H, FVector(0, -1, 0), Raio, Mat);
	Cil(Q, FVector(Q.X, ENC_FUNDO, Q.Z), Raio, Mat);
	Cil(FVector(Q.X, 0.0, Q.Z), FVector(Q.X, 0.035, Q.Z), Raio * 1.9f, Tinta(ENC_COR_CONCRETO, 0.9f));
	TampaInspecao(static_cast<float>(Q.X + H.X * ENC_AFASTA_TAMPA), static_cast<float>(Q.Z + H.Z * ENC_AFASTA_TAMPA));
}

void AEncanamentos::TampaInspecao(float X, float Z)
{
	// Caixa de inspecao de concreto 46 x 46 cm: aro, tampa e duas alcas.
	UMaterialInterface* Aro = Tinta(TEXT("#bdb7ab"), 0.9f);
	const float L = 0.46f, E = 0.05f;
	for (float S : { -1.f, 1.f })
	{
		Peca(0, Aro, FVector(X + S * (L - E) / 2.f, 0.03f, Z), FVector(E, 0.06f, L));
		Peca(0, Aro, FVector(X, 0.03f, Z + S * (L - E) / 2.f), FVector(L - 2.f * E, 0.06f, E));
	}
	Peca(0, Tinta(TEXT("#8e8a82"), 0.9f), FVector(X, 0.03f, Z), FVector(L - 2.f * E, 0.045f, L - 2.f * E));
	for (float S : { -1.f, 1.f })
		Peca(0, Tinta(TEXT("#3a3a3a"), 0.6f, 0.5f), FVector(X + S * 0.1f, 0.055f, Z), FVector(0.015f, 0.01f, 0.08f));
}

void AEncanamentos::TampaValvula(float X, float Z)
{
	// Caixa de valvula redonda verde (registro enterrado no te da adutora).
	Cil(FVector(X, 0.f, Z), FVector(X, 0.05f, Z), 0.19f, Tinta(TEXT("#2f6b3a"), 0.7f));
	Cil(FVector(X, 0.05f, Z), FVector(X, 0.062f, Z), 0.16f, Tinta(TEXT("#25562e"), 0.7f));
	Cil(FVector(X, 0.062f, Z), FVector(X, 0.068f, Z), 0.025f, Tinta(ENC_COR_PRETO, 0.7f));
}

void AEncanamentos::Faixa(const FVector& A, const FVector& B)
{
	// Faixa de recomposicao sobre o cano enterrado: concreto mais escuro no piso, terra no gramado/cascalho.
	const FVector D = B - A;
	const double Len = D.Size();
	if (Len < 0.05) return;
	const bool bEmX = FMath::Abs(D.X) >= FMath::Abs(D.Z);
	UMaterialInterface* Concreto = M->Chao(TEXT("concreto_cor"), 3.f, AMundoFlor::HexCor(TEXT("#b3ab9e")));
	UMaterialInterface* Terra = M->Chao(TEXT("terra_cor"), 1.5f, AMundoFlor::HexCor(TEXT("#8d7a63")));
	const int32 N = FMath::Max(1, FMath::CeilToInt(static_cast<float>(Len) / ENC_PASSO_FAIXA));
	TArray<bool> Pav;
	Pav.SetNum(N);
	for (int32 k = 0; k < N; k++)
	{
		const FVector P = A + D * ((k + 0.5) / N);
		Pav[k] = Pavimentado(P.X, P.Z);
	}
	int32 Ini = 0;
	for (int32 k = 1; k <= N; k++)
	{
		if (k < N && Pav[k] == Pav[Ini]) continue;
		const FVector P0 = A + D * (static_cast<double>(Ini) / N);
		const FVector P1 = A + D * (static_cast<double>(k) / N);
		const FVector C = (P0 + P1) * 0.5;
		const float L = static_cast<float>(FVector::Dist(P0, P1));
		const bool bPav = Pav[Ini];
		const float Larg = bPav ? 0.32f : 0.36f;
		const float YF = bPav ? (bEmX ? 0.027f : 0.029f) : (bEmX ? 0.017f : 0.019f);
		M->Piso(static_cast<float>(C.X), static_cast<float>(C.Z), bEmX ? L : Larg, bEmX ? Larg : L, bPav ? Concreto : Terra, YF, false);
		Ini = k;
	}
}

void AEncanamentos::Registro(const FVector& P, const FVector& DirCano, const FVector& DirVolante, float Raio, const FString& Dica)
{
	// Registro de gaveta de bronze com volante vermelho.
	UMaterialInterface* Bronze = Tinta(ENC_COR_BRONZE, 0.4f, 0.7f);
	UMaterialInterface* Vermelho = Tinta(ENC_COR_VERMELHO, 0.45f);
	const bool bDica = !Dica.IsEmpty();
	const float Castelo = Raio * 3.f + 0.02f;
	const float Volante = FMath::Max(0.045f, Raio * 1.6f);
	Cil(P - DirCano * (Raio * 1.6f), P + DirCano * (Raio * 1.6f), Raio * 1.45f, Bronze, bDica ? IsmDica(1, Bronze, Dica) : nullptr);
	Cil(P, P + DirVolante * Castelo, Raio * 0.8f, Bronze);
	Cil(P + DirVolante * Castelo, P + DirVolante * (Castelo + 0.045f), 0.006f, Tinta(ENC_COR_GALV, 0.4f, 0.8f));
	Cil(P + DirVolante * (Castelo + 0.03f), P + DirVolante * (Castelo + 0.045f), Volante, Vermelho, bDica ? IsmDica(1, Vermelho, Dica) : nullptr);
}

void AEncanamentos::Manometro(const FVector& Base, const FVector& Frente, float Haste, float Nominal, const FString& Dica)
{
	// Manometro de glicerina 0-6 bar: niple de latao, caixa cromada, mostrador branco com escala, marca vermelha
	// na pressao de trabalho e o ponteiro (instancia movel animada no Tick).
	UMaterialInterface* Cromo = Tinta(TEXT("#cfd3d6"), 0.25f, 0.9f);
	UMaterialInterface* Preto = Tinta(ENC_COR_PRETO, 0.7f);
	const FVector F = Frente.GetSafeNormal();
	Cil(Base, Base + F * Haste, 0.007f, Tinta(ENC_COR_BRONZE, 0.4f, 0.7f));
	const FVector C = Base + F * (Haste + 0.0125f);
	Cil(C - F * 0.0125f, C + F * 0.0125f, 0.048f, Cromo, Dica.IsEmpty() ? nullptr : IsmDica(1, Cromo, Dica));
	Cil(C + F * 0.0125f, C + F * 0.0135f, ENC_MOSTRADOR_CM / 100.f, Tinta(TEXT("#f7f7f2"), 0.3f));
	const FVector CentroCm = EncCm(C + F * 0.0135f);
	const FVector FrenteCm = EncDir(F);
	UInstancedStaticMeshComponent* GMarcas = Ism(0, Preto, false);
	for (int32 k = 0; k <= 6; k++)
	{
		const FVector D = EncDirMostrador(FrenteCm, k / 6.f);
		GMarcas->AddInstance(FTransform(FRotationMatrix::MakeFromZX(D, FrenteCm).ToQuat(), CentroCm + D * 3.5 + FrenteCm * 0.05, FVector(0.001f, 0.003f, 0.008f)));
	}
	{
		const FVector D = EncDirMostrador(FrenteCm, Nominal / ENC_BAR_MAX);
		Ism(0, Tinta(ENC_COR_VERMELHO, 0.45f), false)->AddInstance(FTransform(FRotationMatrix::MakeFromZX(D, FrenteCm).ToQuat(), CentroCm + D * 3.4 + FrenteCm * 0.06, FVector(0.001f, 0.005f, 0.01f)));
	}
	Bola(C + F * 0.016f, 0.004f, Preto);
	if (!Ponteiros) return;
	FEncManometro Novo;
	Novo.Centro = CentroCm + FrenteCm * 0.25;
	Novo.Frente = FrenteCm;
	Novo.Nominal = Nominal;
	Novo.Fase = Manometros.Num() * 1.7f;
	Manometros.Add(Novo);
	Ponteiros->AddInstance(FTransform::Identity);
}

bool AEncanamentos::Enterrado(double X, double Z) const
{
	for (const FEncRet& R : Passagens)
		if (EncDentro(R, X, Z)) return true;
	return false;
}

bool AEncanamentos::Pavimentado(double X, double Z) const
{
	for (const FEncRet& R : Passagens)
		if (R.bPavimento && EncDentro(R, X, Z)) return true;
	return false;
}

bool AEncanamentos::Livre(const FVector& A, const FVector& B) const
{
	for (const FEncRet& O : Obstaculos)
		if (EncCruza(O, A, B)) return false;
	return true;
}

// ======================= animacao =======================

void AEncanamentos::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M) return;
	const bool bLigada = M->Irrigando();
	if (bLigada != bLuzAcesa) AcenderLuz(bLigada);
	Carga = FMath::FInterpConstantTo(Carga, bLigada ? 1.f : 0.f, Dt, bLigada ? ENC_SUBIDA : ENC_DESCIDA);
	const float Tempo = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.f;
	if (Carga > 0.001f || CargaDesenhada > 0.f)
	{
		DesenharPonteiros(Tempo);
		CargaDesenhada = Carga > 0.001f ? Carga : 0.f;
	}
	if (Carga > 0.02f)
	{
		Vibrar(Tempo, false);
		bVibrando = true;
	}
	else if (bVibrando)
	{
		Vibrar(Tempo, true);
		bVibrando = false;
	}
}

void AEncanamentos::AcenderLuz(bool bAcesa)
{
	bLuzAcesa = bAcesa;
	if (!LuzVerde) return;
	const FLinearColor Cor = AMundoFlor::HexCor(bAcesa ? TEXT("#3cff5a") : TEXT("#0f3a17"));
	LuzVerde->SetVectorParameterValue(TEXT("Cor"), Cor);
	LuzVerde->SetVectorParameterValue(TEXT("Color"), Cor);
	LuzVerde->SetScalarParameterValue(TEXT("Forca"), bAcesa ? ENC_LUZ_ACESA : ENC_LUZ_APAGADA);
}

void AEncanamentos::DesenharPonteiros(float Tempo)
{
	// Pressao sobe com a bomba (carga) e treme de leve; o ponteiro gira no mostrador.
	if (!Ponteiros) return;
	const int32 N = FMath::Min(Manometros.Num(), Ponteiros->GetInstanceCount());
	for (int32 i = 0; i < N; i++)
	{
		const FEncManometro& G = Manometros[i];
		const float Bar = ENC_BAR_REPOUSO + (G.Nominal - ENC_BAR_REPOUSO) * Carga + ENC_TREMOR * Carga * FMath::Sin(Tempo * 11.f + G.Fase);
		const FVector D = EncDirMostrador(G.Frente, Bar / ENC_BAR_MAX);
		const FTransform T(FRotationMatrix::MakeFromZX(D, G.Frente).ToQuat(), G.Centro + D * (ENC_PONTEIRO_CM * 0.32f), FVector(0.002f, 0.0045f, ENC_PONTEIRO_CM / 100.f));
		Ponteiros->UpdateInstanceTransform(i, T, false, false, true);
	}
	Ponteiros->MarkRenderStateDirty();
}

void AEncanamentos::Vibrar(float Tempo, bool bParar)
{
	// O motor inteiro treme junto (mesmo deslocamento para todas as pecas), proporcional a carga.
	const float Amp = bParar ? 0.f : ENC_VIBRA * Carga;
	const FVector Desvio(0.0, FMath::Sin(Tempo * 93.f) * Amp, FMath::Cos(Tempo * 121.f) * Amp);
	for (int32 k = 0; k < Vibrantes.Num(); k++)
	{
		UInstancedStaticMeshComponent* G = Vibrantes[k];
		if (!G || !BaseVibrantes.IsValidIndex(k)) continue;
		const TArray<FTransform>& Bases = BaseVibrantes[k];
		for (int32 i = 0; i < Bases.Num(); i++)
		{
			FTransform T = Bases[i];
			T.AddToTranslation(Desvio);
			G->UpdateInstanceTransform(i, T, false, false, true);
		}
		G->MarkRenderStateDirty();
	}
}

void AEncanamentos::LigarEstufa(const FEstufaInfo& Info)
{
	// Estufa construida num lote durante o jogo: espinha enterrada do passeio ate a primeira avenida dos lotes
	// (uma vez so), linha enterrada sob a avenida da fila do lote (as outras filas por uma ligacao entre as
	// avenidas), ramal com cavalete, barrilete, linhas e microaspersores. Os bicos novos vao para M->Bicos (quem
	// chama, AMundoFlor::AoConstruirEstufa, recarrega a agua). Cada trecho da rede e assentado uma vez so.
	if (!M) return;
	UMaterialInterface* Azul = Tinta(ENC_COR_AZUL, 0.5f);
	const float Y = ENC_Y_APOIO;

	// 1) Areas: a estufa vira obstaculo e a frente da porta ate a avenida, passagem (cano enterrado ali).
	{
		FEncRet O;
		O.X0 = Info.MinX - ENC_FOLGA_ESTUFA;
		O.X1 = Info.MaxX + ENC_FOLGA_ESTUFA;
		O.Z0 = Info.FrenteZ - Info.Comprimento - ENC_FOLGA_ESTUFA;
		O.Z1 = Info.FrenteZ + ENC_FOLGA_ESTUFA;
		Obstaculos.Add(O);
		FEncRet Porta;
		Porta.X0 = Info.PortaX - ENC_ACESSO_MEIO;
		Porta.X1 = Info.PortaX + ENC_ACESSO_MEIO;
		Porta.Z0 = Info.FrenteZ;
		Porta.Z1 = Info.FrenteZ + ENC_LOTE_AVENIDA_DZ;
		Passagens.Add(Porta);
	}

	// 2) Espinha: caixa de valvula na linha do passeio e cano sob o caminho de cascalho ate a primeira avenida.
	if (!bEspinhaLotes)
	{
		bEspinhaLotes = true;
		FEncRet Caminho;
		Caminho.X0 = ENC_LOTE_X - ENC_LOTE_CAMINHO_MEIA;
		Caminho.X1 = ENC_LOTE_X + ENC_LOTE_CAMINHO_MEIA;
		Caminho.Z0 = ENC_LOTE_AVENIDA_Z;
		Caminho.Z1 = ENC_FUNDO_PASSEIO;
		Passagens.Add(Caminho);
		NovaAvenida(ENC_LOTE_AVENIDA_Z, ENC_LOTE_X);
		TampaValvula(ENC_LOTE_X, ENC_Z_PASSEIO);
		Cano(TArray<FVector>{ FVector(ENC_LOTE_X, Y, ENC_Z_PASSEIO), FVector(ENC_LOTE_X, Y, ENC_LOTE_AVENIDA_Z) }, ENC_R_ADUTORA, Azul, true);
	}

	// 3) Avenida da fila do lote; uma fila nova recebe agua por uma ligacao a partir da primeira avenida.
	const float ZAv = Info.FrenteZ + ENC_LOTE_AVENIDA_DZ;
	int32 Av = INDEX_NONE;
	for (int32 a = 0; a < Avenidas.Num(); a++)
		if (FMath::Abs(Avenidas[a].Z - ZAv) < ENC_LOTE_MESMA_AVENIDA) Av = a;
	if (Av == INDEX_NONE)
	{
		const float ZPrimeira = Avenidas[0].Z;
		EstenderAvenida(0, ENC_LOTE_CONECTOR_X);
		TampaValvula(ENC_LOTE_CONECTOR_X, ZPrimeira);
		FEncRet Ligacao;
		Ligacao.X0 = ENC_LOTE_CONECTOR_X - ENC_LOTE_CAMINHO_MEIA;
		Ligacao.X1 = ENC_LOTE_CONECTOR_X + ENC_LOTE_CAMINHO_MEIA;
		Ligacao.Z0 = FMath::Min(ZPrimeira, ZAv);
		Ligacao.Z1 = FMath::Max(ZPrimeira, ZAv);
		Passagens.Add(Ligacao);
		Cano(TArray<FVector>{ FVector(ENC_LOTE_CONECTOR_X, Y, ZPrimeira), FVector(ENC_LOTE_CONECTOR_X, Y, ZAv) }, ENC_R_ADUTORA, Azul, true);
		Av = NovaAvenida(ZAv, ENC_LOTE_CONECTOR_X);
	}

	// 4) Ramal: o mesmo cavalete das estufas fixas (a subida desvia das descidas das linhas), saindo da avenida.
	float BX = Info.PortaX - ENC_CAB_DX;
	for (int32 Tentativa = 0; Tentativa < 4; Tentativa++)
	{
		bool bPerto = false;
		for (float LX : Info.Linhas)
			if (FMath::Abs(LX - BX) < ENC_FOLGA_LINHA) bPerto = true;
		if (!bPerto) break;
		BX -= 2.f * ENC_FOLGA_LINHA;
	}
	const float Tx = BX - ENC_CAB_LARG, Tz = Info.FrenteZ + ENC_CAB_DZ, ZB = Info.FrenteZ - ENC_DENTRO;
	EstenderAvenida(Av, Tx);
	TampaValvula(Tx, ZAv);
	Cano(TArray<FVector>{ FVector(Tx, Y, ZAv), FVector(Tx, Y, Tz), FVector(Tx, ENC_CAB_Y, Tz), FVector(BX, ENC_CAB_Y, Tz),
		FVector(BX, ENC_BARRILETE_Y, Tz), FVector(BX, ENC_BARRILETE_Y, ZB) }, ENC_R_RAMAL, Azul, true, true);
	CriarCabecal(Info, BX, Tz, Enterrado(Tx, Tz));
	CriarInterior(Info, BX);
	// Poe os ponteiros dos manometros novos no lugar (a instancia nasce na origem).
	DesenharPonteiros(GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.f);
}

int32 AEncanamentos::NovaAvenida(float Z, float XEntrada)
{
	// A faixa da avenida vira passagem (cano enterrado sob o cascalho) e a linha comeca no ponto de entrada.
	FEncRet Area;
	Area.X0 = ENC_LOTE_AVENIDA_X0;
	Area.X1 = ENC_LOTE_AVENIDA_X1;
	Area.Z0 = Z - ENC_LOTE_AVENIDA_MEIA;
	Area.Z1 = Z + ENC_LOTE_AVENIDA_MEIA;
	Passagens.Add(Area);
	FEncAvenida Nova;
	Nova.Z = Z;
	Nova.X0 = XEntrada;
	Nova.X1 = XEntrada;
	return Avenidas.Add(Nova);
}

void AEncanamentos::EstenderAvenida(int32 Av, float X)
{
	// Assenta a linha da avenida ate X (so o que ainda falta, para um lado ou para o outro).
	if (!Avenidas.IsValidIndex(Av)) return;
	UMaterialInterface* Azul = Tinta(ENC_COR_AZUL, 0.5f);
	const float XAlvo = FMath::Clamp(X, ENC_LOTE_AVENIDA_X0, ENC_LOTE_AVENIDA_X1);
	const float Z = Avenidas[Av].Z;
	if (XAlvo < Avenidas[Av].X0 - 0.05f)
	{
		Cano(TArray<FVector>{ FVector(Avenidas[Av].X0, ENC_Y_APOIO, Z), FVector(XAlvo, ENC_Y_APOIO, Z) }, ENC_R_ADUTORA, Azul, true);
		Avenidas[Av].X0 = XAlvo;
	}
	if (XAlvo > Avenidas[Av].X1 + 0.05f)
	{
		Cano(TArray<FVector>{ FVector(Avenidas[Av].X1, ENC_Y_APOIO, Z), FVector(XAlvo, ENC_Y_APOIO, Z) }, ENC_R_ADUTORA, Azul, true);
		Avenidas[Av].X1 = XAlvo;
	}
}
