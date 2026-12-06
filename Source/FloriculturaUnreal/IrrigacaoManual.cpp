// Irrigacao manual das estufas (agente IRRIGACAO MANUAL): registro de gotejo na cabeceira de cada fileira e quadro de
// comando "REGAR TUDO" na porta de cada estufa. Contrato: /home/claude/ue/API_IRRIGACAO_MANUAL.md.
#include "IrrigacaoManual.h"
#include "MundoFlor.h"
#include "FlorEspecies.h"
#include "FlorUI.h"
#include "Gestao.h"
#include "PotesMuda.h"
#include "Components/SceneComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// ---------- tempos da rega de uma fileira (s reais) ----------
	constexpr float IRM_T_ABRIR = 0.35f;        // alavanca girando para abrir
	constexpr float IRM_T_FRENTE = 1.6f;        // a agua corre da cabeceira ate o fundo da bancada
	constexpr float IRM_T_FECHA = 4.0f;         // comeca a fechar (gotejando ate aqui)
	constexpr float IRM_T_FECHAR = 0.35f;
	constexpr float IRM_CASCATA = 0.45f;        // REGAR TUDO: uma fileira abre um pouco depois da outra
	constexpr float IRM_CONTAGEM = 1.f;         // s entre contagens de sede (visor, dicas, assistente)
	constexpr float IRM_BOTAO_T = 0.3f;         // botao afundado
	constexpr float IRM_BOTAO_CURSO = 0.012f;   // m
	constexpr float IRM_CHAVE_GRAUS = 40.f;     // seletor: AUTO a esquerda, DESL a direita
	constexpr float IRM_CHAVE_VEL = 300.f;      // graus/s
	constexpr float IRM_PISCA = 2.f;            // Hz da lampada azul regando

	// ---------- agua (mesma conta do pulso da irrigacao em MundoJogo.cpp e Gestao.cpp) ----------
	constexpr float IRM_FOLGA = 0.03f;          // vaso a menos disso do ponto ideal ja conta como cheio
	constexpr float IRM_LITROS_POR_AGUA = 2.f;  // L por unidade de agua (0..1) do vaso, como no pulso
	constexpr float IRM_DESP_GOTEJADOR = 0.05f; // L que um gotejador solta a toa (furo vazio, planta morta, vaso cheio)

	// ---------- geometria das fileiras (m, Unity) ----------
	constexpr float IRM_MAX_MODULO_Y = 2.f;     // centro de modulo acima disso e varal (nao e bancada)
	constexpr float IRM_LINHA_TOL = 0.35f;      // modulo pertence a linha com o eixo a menos disso
	constexpr float IRM_MEIO_MODULO = 1.5f;     // meia bancada de 3 m (Estufas.cpp, EST_MODULO)
	constexpr float IRM_REG_DX = 0.38f;         // subida e registro: a direita do eixo da bancada
	constexpr float IRM_REG_DZ = 0.16f;         // ... e a frente da ponta dela, no corredor da cabeceira
	constexpr float IRM_VALV_ABAIXO = 0.2f;     // registro abaixo do tampo
	constexpr float IRM_VALV_MIN = 0.42f;       // canteiro no chao: registro em pe a esta altura
	constexpr float IRM_COLETOR_MIN = 0.18f;    // coletor passa por cima da tabua do canteiro
	constexpr float IRM_CAB_DENTRO = 0.03f;     // coletor deitado logo dentro da ponta da bancada
	constexpr float IRM_COLUNA_TOL = 0.06f;     // furos com x a menos disso sao da mesma coluna
	constexpr float IRM_LATERAL_SOZINHA = 0.12f;// uma coluna so: mangueira ao lado dela
	constexpr float IRM_R_PVC = 0.0125f;        // PVC soldavel 25 mm (azul)
	constexpr float IRM_R_COLETOR = 0.0095f;    // PE 20 mm preto
	constexpr float IRM_R_MANGUEIRA = 0.008f;   // PE 16 mm preto (linha lateral)
	constexpr float IRM_R_MICRO = 0.002f;       // microtubo 4 mm
	constexpr float IRM_R_ESTACA = 0.0035f;     // estaca gotejadora
	constexpr float IRM_ESTACA_ACIMA = 0.03f;   // topo da estaca acima da borda do vaso
	constexpr float IRM_R_CUBO = 0.005f;        // canos mais finos que isso viram cubo alongado
	constexpr float IRM_ALAVANCA = 0.14f;       // m
	constexpr float IRM_CORTE_DETALHE = 2200.f; // cm: microtubos e estacas somem longe
	constexpr float IRM_CORTE_PECA = 4500.f;    // cm: registro, subida, plaquinha
	constexpr float IRM_CORTE_TEXTO = 1600.f;   // cm

	// ---------- quadro de comando (m, Unity; a esquerda da porta, encostado na parede da frente) ----------
	constexpr float IRM_Q_DX = 1.95f;           // da porta (fora da folha de correr e do cavalete em PortaX - 2,4)
	constexpr float IRM_Q_PAREDE = 0.08f;       // folga da parede
	constexpr float IRM_Q_Y = 1.28f, IRM_Q_W = 0.42f, IRM_Q_H = 0.56f, IRM_Q_D = 0.18f;
	constexpr float IRM_Q_POSTE_DX = 0.15f, IRM_Q_POSTE_ALT = 1.7f;
	constexpr float IRM_Q_BOTAO_DX = -0.06f, IRM_Q_BOTAO_DY = -0.07f, IRM_Q_BOTAO_D = 0.11f;
	constexpr float IRM_Q_LUZ_DX = 0.13f, IRM_Q_LUZ_DY = -0.02f;
	constexpr float IRM_Q_CHAVE_DX = 0.13f, IRM_Q_CHAVE_DY = -0.15f;
	constexpr float IRM_Q_VISOR_DY = 0.11f;

	// ---------- efeitos ----------
	constexpr float IRM_FX_RAIO = 22.f;          // m: fileira mais longe que isso do jogador nao desenha agua
	constexpr float IRM_FIO_RAIO = 12.f;         // m: filetes nos gotejadores so perto
	constexpr int32 IRM_POOL_CANO = 48, IRM_POOL_FIO = 320, IRM_POOL_GOTA = 240;
	constexpr float IRM_GOTAS_POR_S = 26.f;      // por fileira regando perto
	constexpr float IRM_GRAVIDADE = 980.f;       // cm/s2
	constexpr float IRM_SOM_RAIO = 2500.f;       // cm
	constexpr int32 IRM_SONS = 3;

	// ---------- alvos da mira ----------
	constexpr int32 IRM_ALVO_FILEIRA = 0, IRM_ALVO_BOTAO = 1, IRM_ALVO_CHAVE = 2, IRM_ALVO_BASE = 100000;

	// ---------- cores ----------
	const TCHAR* const IRM_COR_PVC = TEXT("#2f6db5");
	const TCHAR* const IRM_COR_PE = TEXT("#141514");
	const TCHAR* const IRM_COR_ESTACA = TEXT("#1f2320");
	const TCHAR* const IRM_COR_REGISTRO = TEXT("#a9b1b8");
	const TCHAR* const IRM_COR_ALAVANCA = TEXT("#d32f2f");
	const TCHAR* const IRM_COR_PLACA = TEXT("#1565c0");
	const TCHAR* const IRM_COR_GALV = TEXT("#c4c8c6");
	const TCHAR* const IRM_COR_QUADRO = TEXT("#e4e6e2");
	const TCHAR* const IRM_COR_AGUA = TEXT("#7cc8ff");

	const FTransform IRM_ESCONDIDO(FRotator::ZeroRotator, FVector(0.f, 0.f, -5000.f), FVector(0.001f));

	const FEspecieFlor& IRM_Esp(int32 I)
	{
		const TArray<FEspecieFlor>& C = CatalogoEspecies();
		return C[FMath::Clamp(I, 0, C.Num() - 1)];
	}

	/** Ponto ideal do pulso (MundoJogo.cpp PulsoIrrigacao): nunca passa da agua maxima da especie. */
	float IRM_AguaAlvo(const FEspecieFlor& E)
	{
		return FMath::Min(E.AguaMax, (E.AguaMin + E.AguaMax) * 0.5f + 0.1f);
	}

	/** Cilindro de 100 cm (kit) entre A e B (cm), raio em cm. */
	FTransform IRM_Haste(const FVector& A, const FVector& B, float RaioCm)
	{
		const FVector D = B - A;
		const float Comp = static_cast<float>(D.Size());
		if (Comp < 0.05f) return IRM_ESCONDIDO;
		const FRotator Giro = FRotationMatrix::MakeFromZ(D / Comp).Rotator();
		return FTransform(Giro, (A + B) * 0.5, FVector(RaioCm * 0.02f, RaioCm * 0.02f, Comp / 100.f));
	}

	FString IRM_Plural(int32 N, const TCHAR* Um, const TCHAR* Varios)
	{
		return FString::Printf(TEXT("%d %s"), N, N == 1 ? Um : Varios);
	}
}

AIrrigacaoManual::AIrrigacaoManual()
	: Sorteio(4242)
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	Raiz->SetMobility(EComponentMobility::Static);
	RootComponent = Raiz;
}

// ======================= montagem =======================

void AIrrigacaoManual::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	MatLampada = { M->Emissivo(TEXT("#35d44f"), 5.f), M->Emissivo(TEXT("#ffa31a"), 5.f), M->Emissivo(TEXT("#2fa8ff"), 7.f), M->Cor(TEXT("#3c4a5a"), 0.35f) };

	// Efeitos de agua: tres grupos moveis com as instancias ja criadas (escondidas) e reaproveitadas.
	auto NovoFx = [this](int32 Malha, UMaterialInterface* Mat, int32 Quantas) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
		G->SetupAttachment(RootComponent);
		G->SetMobility(EComponentMobility::Movable);
		G->SetStaticMesh(M->MalhaBasica(Malha));
		if (Mat) G->SetMaterial(0, Mat);
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->SetCastShadow(false);
		G->RegisterComponent();
		for (int32 i = 0; i < Quantas; i++) G->AddInstance(IRM_ESCONDIDO);
		return G;
	};
	FxCano = NovoFx(1, M->Emissivo(TEXT("#2fa8ff"), 3.f), IRM_POOL_CANO);
	FxFio = NovoFx(1, M->Filme(IRM_COR_AGUA, 0.6f), IRM_POOL_FIO);
	FxGota = NovoFx(0, M->Filme(IRM_COR_AGUA, 0.7f), IRM_POOL_GOTA);   // gotinhas de 6 mm: cubo basta (milhares de triangulos a menos que a esfera)
	Gotas.SetNum(IRM_POOL_GOTA);
	BufCano.Reserve(IRM_POOL_CANO);
	BufFio.Reserve(IRM_POOL_FIO);
	BufGota.Reserve(IRM_POOL_GOTA);
	for (int32 i = 0; i < IRM_SONS; i++)
		if (UAudioComponent* A = M->Som(TEXT("agua_corrente"), FVector::ZeroVector, 0.5f, IRM_SOM_RAIO, false)) SonsAgua.Add(A);

	for (int32 e = 0; e < M->EstufasInfo.Num(); e++) MontarEstufa(e);
	EstufasMontadas = M->EstufasInfo.Num();
	Contar();
	AtualizarQuadros(0.f, true);
}

void AIrrigacaoManual::MontarEstufa(int32 Estufa)
{
	if (!M || !M->EstufasInfo.IsValidIndex(Estufa)) return;
	while (Quadros.Num() <= Estufa)
	{
		Quadros.AddDefaulted();
		Alavancas.Add(nullptr);
		Botoes.Add(nullptr);
		Lampadas.Add(nullptr);
		Ponteiros.Add(nullptr);
		TxtSede.Add(nullptr);
		TxtHora.Add(nullptr);
		TxtAuto.Add(nullptr);
		TxtDesl.Add(nullptr);
	}
	if (Quadros[Estufa].bMontado) return;
	const FEstufaInfo& Info = M->EstufasInfo[Estufa];

	// Modulos de bancada desta estufa (sem vitrines e sem varais), separados pela linha mais perto.
	TArray<TArray<int32>> PorLinha;
	PorLinha.SetNum(Info.Linhas.Num());
	for (int32 m = 0; m < M->Modulos.Num(); m++)
	{
		const FModulo& Mo = M->Modulos[m];
		if (Mo.bVitrine || Mo.Slots.Num() == 0 || Mo.Centro.Z > IRM_MAX_MODULO_Y * 100.f) continue;
		if (M->EstufaDeModulo(m) != Estufa) continue;
		const float XU = static_cast<float>(Mo.Centro.Y) / 100.f;
		int32 Linha = INDEX_NONE;
		float DLinha = IRM_LINHA_TOL;
		for (int32 l = 0; l < Info.Linhas.Num(); l++)
		{
			const float D = FMath::Abs(XU - Info.Linhas[l]);
			if (D < DLinha)
			{
				DLinha = D;
				Linha = l;
			}
		}
		if (Linha != INDEX_NONE) PorLinha[Linha].Add(m);
	}

	if (!Alavancas[Estufa])
	{
		UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
		G->SetupAttachment(RootComponent);
		G->SetMobility(EComponentMobility::Movable);
		G->SetStaticMesh(M->MalhaBasica(0));
		G->SetMaterial(0, M->Cor(IRM_COR_ALAVANCA, 0.4f));
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->SetCastShadow(false);
		G->RegisterComponent();
		Alavancas[Estufa] = G;
	}

	FIrmQuadro& Q = Quadros[Estufa];
	for (int32 l = 0; l < PorLinha.Num(); l++)
	{
		TArray<int32>& Lista = PorLinha[l];
		if (Lista.Num() == 0) continue;
		// Da cabeceira (frente, z maior) para o fundo.
		Lista.Sort([this](int32 A, int32 B) { return M->Modulos[A].Centro.X > M->Modulos[B].Centro.X; });
		FIrmFileira F;
		F.Estufa = Estufa;
		F.X = Info.Linhas[l];
		F.Modulos = Lista;
		F.Topo = static_cast<float>(M->Modulos[Lista[0]].Centro.Z) / 100.f - 0.035f;   // Estufas.cpp: centro a Topo + 0,035
		F.ZCabeca = static_cast<float>(M->Modulos[Lista[0]].Centro.X) / 100.f + IRM_MEIO_MODULO;
		F.ZFundo = static_cast<float>(M->Modulos[Lista.Last()].Centro.X) / 100.f - IRM_MEIO_MODULO;
		const FModulo& Primeiro = M->Modulos[Lista[0]];
		F.Nome = M->Slots.IsValidIndex(Primeiro.Slots[0]) ? FString(IRM_Esp(M->Slots[Primeiro.Slots[0]].EspPadrao).Nome) : FString(TEXT("bancada"));
		const int32 Indice = Fileiras.Add(F);
		MontarFileira(Estufa, Fileiras[Indice], Indice);
		Q.Fileiras.Add(Indice);
	}
	// REGAR TUDO comeca pelas fileiras perto da porta.
	const float PortaX = Info.PortaX;
	Q.Fileiras.Sort([this, PortaX](int32 A, int32 B) { return FMath::Abs(Fileiras[A].X - PortaX) < FMath::Abs(Fileiras[B].X - PortaX); });
	MontarQuadro(Estufa);
	Q.bMontado = true;
	// Pecas fixas foram para grupos Static depois de registrados: redesenha.
	for (auto& Par : Grupos)
		if (Par.Value) Par.Value->MarkRenderStateDirty();
}

UInstancedStaticMeshComponent* AIrrigacaoManual::GrupoDe(int32 Estufa, int32 Malha, UMaterialInterface* Mat, bool bSombra, float CorteCm)
{
	const FString Chave = FString::Printf(TEXT("%d|%d|%p|%d|%d"), Estufa, Malha, Mat, bSombra ? 1 : 0, FMath::RoundToInt(CorteCm));
	if (UInstancedStaticMeshComponent** Achado = Grupos.Find(Chave)) return *Achado;
	UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
	G->SetupAttachment(RootComponent);
	G->SetMobility(EComponentMobility::Static);
	G->SetStaticMesh(M->MalhaBasica(Malha));
	if (Mat) G->SetMaterial(0, Mat);
	G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	G->SetCastShadow(bSombra);
	if (CorteCm > 0.f) G->SetCullDistances(FMath::RoundToInt(CorteCm * 0.8f), FMath::RoundToInt(CorteCm));
	G->RegisterComponent();
	Grupos.Add(Chave, G);
	return G;
}

void AIrrigacaoManual::Peca(int32 Estufa, int32 Malha, UMaterialInterface* Mat, const FVector& CentroM, const FVector& TamanhoM, const FRotator& Giro, bool bSombra, float CorteCm)
{
	// Centro e tamanho em metros Unity (x, y, z); malhas basicas de 100 cm.
	GrupoDe(Estufa, Malha, Mat, bSombra, CorteCm)->AddInstance(FTransform(Giro, AMundoFlor::U(CentroM.X, CentroM.Y, CentroM.Z), AMundoFlor::UT(TamanhoM.X, TamanhoM.Y, TamanhoM.Z)));
}

void AIrrigacaoManual::Cano(int32 Estufa, const FVector& AM, const FVector& BM, float RaioM, UMaterialInterface* Mat, float CorteCm)
{
	// Fino (microtubo, estaca): cubo alongado (12 triangulos) no lugar do cilindro; sao milhares e ninguem ve a diferenca.
	const FTransform T = IRM_Haste(AMundoFlor::U(AM.X, AM.Y, AM.Z), AMundoFlor::U(BM.X, BM.Y, BM.Z), RaioM * 100.f);
	GrupoDe(Estufa, RaioM < IRM_R_CUBO ? 0 : 1, Mat, false, CorteCm)->AddInstance(T);
}

UBoxComponent* AIrrigacaoManual::NovaMira(const FVector& CentroM, const FVector& MeiaM, int32 Codigo)
{
	// Caixa invisivel que a mira (canal Visibility) acerta; segura o jogador como uma peca solida.
	UBoxComponent* B = NewObject<UBoxComponent>(this);
	B->SetupAttachment(RootComponent);
	B->SetMobility(EComponentMobility::Static);
	B->SetBoxExtent(AMundoFlor::UT(MeiaM.X, MeiaM.Y, MeiaM.Z) * 100.f, false);
	B->SetRelativeLocation(AMundoFlor::U(CentroM.X, CentroM.Y, CentroM.Z));
	B->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	B->SetGenerateOverlapEvents(false);
	B->RegisterComponent();
	CaixasMira.Add(B);
	Alvos.Add(B, Codigo);
	return B;
}

UStaticMeshComponent* AIrrigacaoManual::NovaPeca(int32 Malha, UMaterialInterface* Mat, const FTransform& T)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(RootComponent);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(M->MalhaBasica(Malha));
	if (Mat) C->SetMaterial(0, Mat);
	C->SetRelativeTransform(T);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->RegisterComponent();
	return C;
}

UTextRenderComponent* AIrrigacaoManual::NovoTexto(const FString& Texto, const FVector& PosM, float TamanhoCm, const FColor& Cor, float CorteCm)
{
	// Virado para +z Unity (para fora da parede / para o corredor da cabeceira), como as placas das estufas.
	UTextRenderComponent* R = NewObject<UTextRenderComponent>(this);
	R->SetupAttachment(RootComponent);
	R->SetMobility(EComponentMobility::Movable);
	R->SetText(FText::FromString(Texto));
	R->SetWorldSize(TamanhoCm);
	R->SetHorizontalAlignment(EHTA_Center);
	R->SetVerticalAlignment(EVRTA_TextCenter);
	R->SetTextRenderColor(Cor);
	R->SetRelativeLocationAndRotation(AMundoFlor::U(PosM.X, PosM.Y, PosM.Z), FRotator::ZeroRotator);
	R->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	R->SetCastShadow(false);
	if (CorteCm > 0.f) R->SetCullDistance(CorteCm);
	R->RegisterComponent();
	return R;
}

void AIrrigacaoManual::MontarFileira(int32 Estufa, FIrmFileira& F, int32 IndiceFileira)
{
	UMaterialInterface* MatPvc = M->Cor(IRM_COR_PVC, 0.45f);
	UMaterialInterface* MatPe = M->Cor(IRM_COR_PE, 0.6f);
	UMaterialInterface* MatEstaca = M->Cor(IRM_COR_ESTACA, 0.7f);
	UMaterialInterface* MatCorpo = M->Cor(IRM_COR_REGISTRO, 0.4f);
	UMaterialInterface* MatMetal = M->Cor(IRM_COR_GALV, 0.35f, 0.8f);
	UMaterialInterface* MatPlaca = M->Cor(IRM_COR_PLACA, 0.5f);
	UMaterialInterface* MatBranco = M->Cor(TEXT("#f4f4ef"), 0.6f);
	UMaterialInterface* MatConcreto = M->Cor(TEXT("#9e9a92"), 0.9f);

	const float XR = F.X + IRM_REG_DX, ZR = F.ZCabeca + IRM_REG_DZ;
	const float YV = FMath::Max(F.Topo - IRM_VALV_ABAIXO, IRM_VALV_MIN);
	const float YLat = F.Topo + IRM_R_MANGUEIRA;                       // mangueira deitada no tampo
	const float YCol = FMath::Max(F.Topo + IRM_R_COLETOR + 0.006f, IRM_COLETOR_MIN);
	const float ZCol = F.ZCabeca - IRM_CAB_DENTRO;

	// Colunas de furos (x relativo ao eixo) -> mangueiras entre pares de colunas, sem passar por cima de vaso.
	TArray<float> Colunas;
	for (int32 Mod : F.Modulos)
		for (int32 s : M->Modulos[Mod].Slots)
		{
			if (!M->Slots.IsValidIndex(s)) continue;
			const float Dx = static_cast<float>(M->Slots[s].Pos.Y) / 100.f - F.X;
			bool bTem = false;
			for (const float C : Colunas) bTem = bTem || FMath::Abs(C - Dx) < IRM_COLUNA_TOL;
			if (!bTem) Colunas.Add(Dx);
		}
	Colunas.Sort();
	F.Laterais.Reset();
	if (Colunas.Num() == 1) F.Laterais.Add(F.X + Colunas[0] + IRM_LATERAL_SOZINHA);
	for (int32 i = 0; i + 1 < Colunas.Num(); i += 2) F.Laterais.Add(F.X + (Colunas[i] + Colunas[i + 1]) * 0.5f);
	if (Colunas.Num() >= 3 && Colunas.Num() % 2 == 1) F.Laterais.Add(F.X + (Colunas[Colunas.Num() - 2] + Colunas.Last()) * 0.5f);
	if (F.Laterais.Num() == 0) F.Laterais.Add(F.X);
	float LatMin = F.Laterais[0];
	for (const float L : F.Laterais) LatMin = FMath::Min(LatMin, L);

	// Caixa de registro no chao, subida de PVC azul, registro de esfera (uniao, corpo, haste) e plaquinha.
	// Acima do registro a subida vai ate YSobe, atravessa para a ponta da bancada e (canteiro no chao) desce ao coletor.
	const float YSobe = FMath::Max(YCol, YV + 0.07f);
	Peca(Estufa, 0, MatConcreto, FVector(XR, 0.02f, ZR), FVector(0.2f, 0.04f, 0.2f), FRotator::ZeroRotator, false, IRM_CORTE_PECA);
	Cano(Estufa, FVector(XR, 0.04f, ZR), FVector(XR, YV - 0.05f, ZR), IRM_R_PVC, MatPvc, IRM_CORTE_PECA);
	for (const float S : { -1.f, 1.f })
		Cano(Estufa, FVector(XR, YV + S * 0.03f, ZR), FVector(XR, YV + S * 0.05f, ZR), IRM_R_PVC * 1.6f, MatCorpo, IRM_CORTE_PECA);
	Peca(Estufa, 2, MatCorpo, FVector(XR, YV, ZR), FVector(0.058f, 0.07f, 0.058f), FRotator::ZeroRotator, false, IRM_CORTE_PECA);
	Cano(Estufa, FVector(XR, YV, ZR + 0.02f), FVector(XR, YV, ZR + 0.045f), 0.006f, MatMetal, IRM_CORTE_PECA);
	Cano(Estufa, FVector(XR, YV + 0.05f, ZR), FVector(XR, YSobe, ZR), IRM_R_PVC, MatPvc, IRM_CORTE_PECA);
	Peca(Estufa, 2, MatPvc, FVector(XR, YSobe, ZR), FVector(0.034f, 0.034f, 0.034f), FRotator::ZeroRotator, false, IRM_CORTE_PECA);
	Cano(Estufa, FVector(XR, YSobe, ZR), FVector(XR, YSobe, ZCol), IRM_R_PVC * 0.85f, MatPvc, IRM_CORTE_PECA);
	if (YSobe > YCol + 0.01f)
	{
		Peca(Estufa, 2, MatPvc, FVector(XR, YSobe, ZCol), FVector(0.03f, 0.03f, 0.03f), FRotator::ZeroRotator, false, IRM_CORTE_PECA);
		Cano(Estufa, FVector(XR, YSobe, ZCol), FVector(XR, YCol, ZCol), IRM_R_PVC * 0.85f, MatPvc, IRM_CORTE_PECA);
	}
	Peca(Estufa, 2, MatPe, FVector(XR, YCol, ZCol), FVector(0.028f, 0.028f, 0.028f), FRotator::ZeroRotator, false, IRM_CORTE_PECA);
	// Coletor preto atravessando a ponta da bancada e as mangueiras ao longo dela (com tampao no fim).
	Cano(Estufa, FVector(LatMin, YCol, ZCol), FVector(XR, YCol, ZCol), IRM_R_COLETOR, MatPe, IRM_CORTE_PECA);
	for (const float L : F.Laterais)
	{
		Peca(Estufa, 2, MatPe, FVector(L, YCol, ZCol), FVector(0.026f, 0.026f, 0.026f), FRotator::ZeroRotator, false, IRM_CORTE_PECA);
		if (YCol - YLat > 0.01f) Cano(Estufa, FVector(L, YCol, ZCol), FVector(L, YLat, ZCol), IRM_R_MANGUEIRA, MatPe, IRM_CORTE_PECA);
		Cano(Estufa, FVector(L, YLat, ZCol), FVector(L, YLat, F.ZFundo + 0.06f), IRM_R_MANGUEIRA, MatPe, IRM_CORTE_PECA);
		Peca(Estufa, 0, MatPe, FVector(L, YLat, F.ZFundo + 0.05f), FVector(0.022f, 0.022f, 0.03f), FRotator::ZeroRotator, false, IRM_CORTE_DETALHE);
	}

	// Gotejador em cada furo: microtubo da mangueira ate a borda do vaso e estaca enfiada na terra.
	F.Saidas.Reset();
	F.Pontas.Reset();
	F.SaidaModulo.Reset();
	for (int32 mi = 0; mi < F.Modulos.Num(); mi++)
		for (int32 s : M->Modulos[F.Modulos[mi]].Slots)
		{
			if (!M->Slots.IsValidIndex(s)) continue;
			const FSlot& Sl = M->Slots[s];
			const FFlorPote Pote = FlorPoteDaEspecie(Sl.EspPadrao);
			const float PX = static_cast<float>(Sl.Pos.Y) / 100.f, PZ = static_cast<float>(Sl.Pos.X) / 100.f;
			const float R = Pote.Diam * 0.5f * Sl.Escala, H = Pote.Alt * Sl.Escala;
			float Lat = F.Laterais[0];
			for (const float L : F.Laterais)
				if (FMath::Abs(L - PX) < FMath::Abs(Lat - PX)) Lat = L;
			const float Lado = Lat >= PX ? 1.f : -1.f;
			const FVector TopoEstaca(PX + Lado * (R + 0.012f), F.Topo + H + IRM_ESTACA_ACIMA, PZ);
			const FVector PontaEstaca(PX + Lado * R * 0.5f, F.Topo + H * 0.72f, PZ);
			Cano(Estufa, FVector(Lat, YLat + IRM_R_MANGUEIRA * 0.6f, PZ), TopoEstaca, IRM_R_MICRO, MatPe, IRM_CORTE_DETALHE);
			Cano(Estufa, TopoEstaca, PontaEstaca, IRM_R_ESTACA, MatEstaca, IRM_CORTE_DETALHE);
			F.Saidas.Add(AMundoFlor::U(TopoEstaca.X, TopoEstaca.Y, TopoEstaca.Z));
			F.Pontas.Add(AMundoFlor::U(PontaEstaca.X, PontaEstaca.Y, PontaEstaca.Z));
			F.SaidaModulo.Add(mi);
		}

	// Plaquinha azul "REGAR FILEIRA" presa na subida, a esquerda do registro, virada para o corredor.
	const float XP = F.X + 0.2f, ZP = ZR + 0.004f;
	Peca(Estufa, 0, MatMetal, FVector((XP + XR) * 0.5f + 0.04f, YV, ZR), FVector(XR - XP - 0.08f, 0.012f, 0.004f), FRotator::ZeroRotator, false, IRM_CORTE_PECA);
	Peca(Estufa, 0, MatBranco, FVector(XP, YV, ZP - 0.002f), FVector(0.185f, 0.095f, 0.004f), FRotator::ZeroRotator, false, IRM_CORTE_PECA);
	Peca(Estufa, 0, MatPlaca, FVector(XP, YV, ZP), FVector(0.175f, 0.085f, 0.004f), FRotator::ZeroRotator, false, IRM_CORTE_PECA);
	// Gota branca (bolinha + ponta) a esquerda do texto.
	Peca(Estufa, 2, MatBranco, FVector(XP - 0.064f, YV - 0.008f, ZP + 0.004f), FVector(0.026f, 0.026f, 0.008f), FRotator::ZeroRotator, false, IRM_CORTE_PECA);
	Peca(Estufa, 3, MatBranco, FVector(XP - 0.064f, YV + 0.014f, ZP + 0.004f), FVector(0.02f, 0.026f, 0.006f), FRotator::ZeroRotator, false, IRM_CORTE_PECA);
	NovoTexto(TEXT("REGAR"), FVector(XP + 0.014f, YV + 0.016f, ZP + 0.006f), 2.6f, FColor::White, IRM_CORTE_TEXTO);
	NovoTexto(TEXT("FILEIRA"), FVector(XP + 0.014f, YV - 0.018f, ZP + 0.006f), 2.f, FColor::White, IRM_CORTE_TEXTO);

	// Alavanca (instancia movel) e caixa da mira em volta do registro e da plaquinha.
	F.Registro = AMundoFlor::U(XR, YV, ZR);
	F.Pivo = AMundoFlor::U(XR, YV, ZR + 0.045f);
	F.InstAlavanca = Alavancas[Estufa]->AddInstance(IRM_ESCONDIDO);
	F.Alavanca = -1.f;
	DesenharAlavanca(F, 0.f);
	NovaMira(FVector(F.X + 0.33f, YV, ZR + 0.01f), FVector(0.23f, 0.13f, 0.07f), IRM_ALVO_FILEIRA * IRM_ALVO_BASE + IndiceFileira);
}

void AIrrigacaoManual::MontarQuadro(int32 Estufa)
{
	const FEstufaInfo& Info = M->EstufasInfo[Estufa];
	FIrmQuadro& Q = Quadros[Estufa];
	UMaterialInterface* MatGalv = M->Cor(IRM_COR_GALV, 0.4f, 0.8f);
	UMaterialInterface* MatChapa = M->Cor(IRM_COR_QUADRO, 0.45f, 0.15f);
	UMaterialInterface* MatEscuro = M->Cor(TEXT("#22262a"), 0.5f);
	UMaterialInterface* MatAzul = M->Cor(IRM_COR_PLACA, 0.5f);
	UMaterialInterface* MatAmarelo = M->Cor(TEXT("#f2c12e"), 0.5f);
	UMaterialInterface* MatVisor = M->Emissivo(TEXT("#b4d39c"), 0.8f);
	UMaterialInterface* MatBotao = M->Emissivo(TEXT("#29c24a"), 1.6f);
	UMaterialInterface* MatGota = M->Cor(TEXT("#2f8be0"), 0.3f);
	UMaterialInterface* MatCinza = M->Cor(TEXT("#9aa0a4"), 0.5f, 0.3f);

	const float BX = Info.PortaX - IRM_Q_DX, FZ = Info.FrenteZ;
	const float ZTras = FZ + IRM_Q_PAREDE, ZFrente = ZTras + IRM_Q_D, YC = IRM_Q_Y;

	// Dois perfis galvanizados com sapata, travessas, caixa metalica com chapeu contra chuva e eletroduto.
	for (const float S : { -1.f, 1.f })
	{
		Peca(Estufa, 0, MatGalv, FVector(BX + S * IRM_Q_POSTE_DX, IRM_Q_POSTE_ALT * 0.5f, FZ + 0.05f), FVector(0.04f, IRM_Q_POSTE_ALT, 0.04f), FRotator::ZeroRotator, true);
		Peca(Estufa, 0, MatGalv, FVector(BX + S * IRM_Q_POSTE_DX, 0.005f, FZ + 0.05f), FVector(0.1f, 0.01f, 0.1f));
	}
	for (const float S : { -1.f, 1.f })
		Peca(Estufa, 0, MatGalv, FVector(BX, YC + S * 0.2f, FZ + 0.06f), FVector(0.4f, 0.035f, 0.02f));
	Peca(Estufa, 0, MatChapa, FVector(BX, YC, ZTras + IRM_Q_D * 0.5f), FVector(IRM_Q_W, IRM_Q_H, IRM_Q_D), FRotator::ZeroRotator, true);
	Peca(Estufa, 0, MatChapa, FVector(BX, YC + IRM_Q_H * 0.5f + 0.01f, ZTras + IRM_Q_D * 0.5f + 0.03f), FVector(IRM_Q_W + 0.06f, 0.012f, IRM_Q_D + 0.08f), FRotator::ZeroRotator, true);
	Peca(Estufa, 0, MatEscuro, FVector(BX + IRM_Q_W * 0.5f - 0.03f, YC + 0.02f, ZFrente + 0.008f), FVector(0.016f, 0.09f, 0.016f));   // macaneta
	Peca(Estufa, 0, MatEscuro, FVector(BX, YC, ZFrente + 0.001f), FVector(IRM_Q_W - 0.02f, IRM_Q_H - 0.02f, 0.002f));               // junta da porta
	Peca(Estufa, 0, MatChapa, FVector(BX, YC, ZFrente + 0.002f), FVector(IRM_Q_W - 0.03f, IRM_Q_H - 0.03f, 0.002f));
	Cano(Estufa, FVector(BX + 0.12f, YC + IRM_Q_H * 0.5f + 0.015f, ZTras + 0.05f), FVector(BX + 0.12f, 2.6f, ZTras + 0.05f), 0.012f, MatCinza);
	Cano(Estufa, FVector(BX + 0.12f, 2.6f, ZTras + 0.05f), FVector(BX + 0.12f, 2.6f, FZ), 0.012f, MatCinza);

	// Faixa azul do titulo.
	const float YTit = YC + IRM_Q_H * 0.5f - 0.05f;
	Peca(Estufa, 0, MatAzul, FVector(BX, YTit, ZFrente + 0.004f), FVector(IRM_Q_W - 0.05f, 0.065f, 0.003f));
	NovoTexto(FString::Printf(TEXT("IRRIGACAO  %s"), *Info.Nome.ToUpper()), FVector(BX, YTit, ZFrente + 0.007f), 2.6f, FColor::White, 0.f);

	// Visor (LCD) com a sede e a hora da ultima rega.
	const float YVis = YC + IRM_Q_VISOR_DY;
	Peca(Estufa, 0, MatEscuro, FVector(BX, YVis, ZFrente + 0.004f), FVector(0.31f, 0.11f, 0.004f));
	Peca(Estufa, 0, MatVisor, FVector(BX, YVis, ZFrente + 0.007f), FVector(0.29f, 0.094f, 0.002f));
	TxtSede[Estufa] = NovoTexto(TEXT(""), FVector(BX, YVis + 0.022f, ZFrente + 0.009f), 3.2f, FColor(24, 40, 22), 0.f);
	TxtHora[Estufa] = NovoTexto(TEXT(""), FVector(BX, YVis - 0.026f, ZFrente + 0.009f), 2.4f, FColor(24, 40, 22), 0.f);

	// Botao verde grande (cogumelo) com anel amarelo, e "REGAR TUDO" com uma gota embaixo.
	const float XB = BX + IRM_Q_BOTAO_DX, YB = YC + IRM_Q_BOTAO_DY;
	Peca(Estufa, 1, MatAmarelo, FVector(XB, YB, ZFrente + 0.008f), FVector(0.15f, 0.012f, 0.15f), FRotator(90.f, 0.f, 0.f));
	Peca(Estufa, 1, MatEscuro, FVector(XB, YB, ZFrente + 0.018f), FVector(0.085f, 0.02f, 0.085f), FRotator(90.f, 0.f, 0.f));
	Q.BotaoBase = AMundoFlor::U(XB, YB, ZFrente + 0.042f);
	Botoes[Estufa] = NovaPeca(1, MatBotao, FTransform(FRotator(90.f, 0.f, 0.f), Q.BotaoBase, FVector(IRM_Q_BOTAO_D, IRM_Q_BOTAO_D, 0.035f)));   // escala local: eixo do cilindro vira +X
	const float YRot = YB - 0.105f;
	Peca(Estufa, 2, MatGota, FVector(XB - 0.105f, YRot - 0.004f, ZFrente + 0.005f), FVector(0.022f, 0.022f, 0.008f));
	Peca(Estufa, 3, MatGota, FVector(XB - 0.105f, YRot + 0.013f, ZFrente + 0.005f), FVector(0.017f, 0.022f, 0.006f));
	NovoTexto(TEXT("REGAR TUDO"), FVector(XB + 0.012f, YRot, ZFrente + 0.006f), 3.f, FColor(20, 94, 40), 0.f);

	// Lampada de estado (verde ok, laranja com sede, azul piscando regando).
	Peca(Estufa, 1, MatEscuro, FVector(BX + IRM_Q_LUZ_DX, YC + IRM_Q_LUZ_DY, ZFrente + 0.006f), FVector(0.05f, 0.01f, 0.05f), FRotator(90.f, 0.f, 0.f));
	Lampadas[Estufa] = NovaPeca(2, MatLampada[0], FTransform(FRotator::ZeroRotator, AMundoFlor::U(BX + IRM_Q_LUZ_DX, YC + IRM_Q_LUZ_DY, ZFrente + 0.016f), AMundoFlor::UT(0.036f, 0.036f, 0.03f)));

	// Seletor AUTO / DESL da irrigacao automatica desta estufa.
	const float XC = BX + IRM_Q_CHAVE_DX, YCh = YC + IRM_Q_CHAVE_DY;
	Peca(Estufa, 1, MatEscuro, FVector(XC, YCh, ZFrente + 0.01f), FVector(0.055f, 0.016f, 0.055f), FRotator(90.f, 0.f, 0.f));
	Ponteiros[Estufa] = NovaPeca(0, M->Cor(TEXT("#f4f4ef"), 0.5f), FTransform(FRotator::ZeroRotator, AMundoFlor::U(XC, YCh, ZFrente + 0.022f), AMundoFlor::UT(0.011f, 0.046f, 0.012f)));
	TxtAuto[Estufa] = NovoTexto(TEXT("AUTO"), FVector(XC - 0.034f, YCh + 0.045f, ZFrente + 0.005f), 1.8f, FColor(120, 120, 120), 0.f);
	TxtDesl[Estufa] = NovoTexto(TEXT("DESL"), FVector(XC + 0.034f, YCh + 0.045f, ZFrente + 0.005f), 1.8f, FColor(120, 120, 120), 0.f);
	Q.ChaveAng = 999.f;   // forca o primeiro desenho

	// Mira: a caixa inteira e o botao; o seletor tem a propria caixa, mais a frente (a mira acerta ela primeiro).
	NovaMira(FVector(BX, YC, ZTras + IRM_Q_D * 0.5f + 0.01f), FVector(IRM_Q_W * 0.5f, IRM_Q_H * 0.5f, IRM_Q_D * 0.5f + 0.02f), IRM_ALVO_BOTAO * IRM_ALVO_BASE + Estufa);
	NovaMira(FVector(XC, YCh, ZFrente + 0.03f), FVector(0.038f, 0.038f, 0.035f), IRM_ALVO_CHAVE * IRM_ALVO_BASE + Estufa);
	Q.Centro = AMundoFlor::U(BX, YC, ZFrente);
}

// ======================= tick =======================

void AIrrigacaoManual::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M) return;
	Relogio += Dt;

	// Estufa nova (lote comprado em jogo ou reconstruido do save): registros e quadro.
	const int32 NEst = M->EstufasInfo.Num();
	if (NEst > EstufasMontadas)
	{
		for (int32 e = EstufasMontadas; e < NEst; e++) MontarEstufa(e);
		EstufasMontadas = NEst;
		ProxContagem = 0.f;
	}

	ProxContagem -= Dt;
	const bool bContou = ProxContagem <= 0.f;
	if (bContou)
	{
		ProxContagem = IRM_CONTAGEM;
		Contar();
	}

	bool bRegando = false;
	for (FIrmFileira& F : Fileiras)
	{
		if (F.Espera >= 0.f)
		{
			F.Espera -= Dt;
			if (F.Espera < 0.f) Abrir(F);
		}
		if (F.T >= 0.f)
		{
			Avancar(F, Dt);
			bRegando = true;
		}
	}
	if (bPlantasSujas)
	{
		bPlantasSujas = false;
		for (auto& Par : M->Grupos)
			if (Par.Value && Par.Value->NumCustomDataFloats > 0) Par.Value->MarkRenderStateDirty();
	}

	const APawn* PawnJog = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Jog = PawnJog ? PawnJog->GetActorLocation() : FVector::ZeroVector;
	AtualizarQuadros(Dt, bContou);
	if (bRegando || bFxVisivel) AtualizarAgua(Dt, Jog);
	if (bRegando || bSomTocando) TocarSons(Jog);
}

// ======================= contagem =======================

void AIrrigacaoManual::ContarFileira(FIrmFileira& F) const
{
	F.Vasos = 0;
	F.Sede = 0;
	F.Precisam = 0;
	for (int32 Mod : F.Modulos)
	{
		if (!M->Modulos.IsValidIndex(Mod)) continue;
		for (int32 s : M->Modulos[Mod].Slots)
		{
			const int32 Id = M->Slots.IsValidIndex(s) ? M->Slots[s].Vaso : INDEX_NONE;
			if (!M->Vasos.IsValidIndex(Id)) continue;
			const FVaso& V = M->Vasos[Id];
			if (V.bMorta || V.Onde != EOndeVaso::Bancada) continue;
			const FEspecieFlor& E = IRM_Esp(V.Esp);
			F.Vasos++;
			if (V.Agua < E.AguaMin) F.Sede++;
			if (V.Agua < IRM_AguaAlvo(E) - IRM_FOLGA) F.Precisam++;
		}
	}
}

void AIrrigacaoManual::Contar()
{
	for (FIrmQuadro& Q : Quadros)
	{
		Q.Sede = 0;
		Q.Precisam = 0;
		Q.Vasos = 0;
	}
	for (FIrmFileira& F : Fileiras)
	{
		ContarFileira(F);
		if (!Quadros.IsValidIndex(F.Estufa)) continue;
		FIrmQuadro& Q = Quadros[F.Estufa];
		Q.Sede += F.Sede;
		Q.Precisam += F.Precisam;
		Q.Vasos += F.Vasos;
	}
	// O pulso da irrigacao automatica tambem conta como "regada" no visor.
	if (M->Irrigando())
		for (int32 e = 0; e < Quadros.Num(); e++)
			if (M->IrrigacaoEstufa(e)) Quadros[e].UltimaRega = M->MinutoAbsoluto();
}

int32 AIrrigacaoManual::SedeEstufa(int32 Estufa) const
{
	return Quadros.IsValidIndex(Estufa) ? Quadros[Estufa].Sede : 0;
}

int32 AIrrigacaoManual::PrecisamEstufa(int32 Estufa) const
{
	return Quadros.IsValidIndex(Estufa) ? Quadros[Estufa].Precisam : 0;
}

bool AIrrigacaoManual::EstufaRegando(int32 Estufa) const
{
	if (!Quadros.IsValidIndex(Estufa)) return false;
	if (Quadros[Estufa].bRodando) return true;
	for (int32 Idx : Quadros[Estufa].Fileiras)
		if (Fileiras.IsValidIndex(Idx) && Fileiras[Idx].Ocupada()) return true;
	return false;
}

FVector AIrrigacaoManual::PosQuadro(int32 Estufa) const
{
	return Quadros.IsValidIndex(Estufa) && Quadros[Estufa].bMontado ? Quadros[Estufa].Centro : FVector::ZeroVector;
}

// ======================= rega =======================

bool AIrrigacaoManual::RegarFileira(int32 Fileira, bool bPeloJogador)
{
	if (!M || !Fileiras.IsValidIndex(Fileira)) return false;
	FIrmFileira& F = Fileiras[Fileira];
	if (F.Ocupada()) return false;
	ContarFileira(F);
	if (F.Precisam <= 0)
	{
		M->Avisar(FlorUI::Aviso(EFlorIcone::Check, FString::Printf(TEXT("Fileira de %s ja esta molhada"), *F.Nome)));
		return false;
	}
	F.bDaEstufa = false;
	Abrir(F);
	if (bPeloJogador) M->RegasDoJogador++;   // passo "regar" do tutorial (Assistente.cpp): 1 por acao
	return true;
}

bool AIrrigacaoManual::RegarEstufa(int32 Estufa, bool bPeloJogador)
{
	if (!M || !Quadros.IsValidIndex(Estufa) || !Quadros[Estufa].bMontado) return false;
	FIrmQuadro& Q = Quadros[Estufa];
	Q.BotaoT = 0.f;
	if (Q.bRodando) return false;
	// So as fileiras com vaso que cabe agua; uma abre IRM_CASCATA s depois da outra, a partir da porta.
	int32 N = 0;
	for (int32 Idx : Q.Fileiras)
	{
		if (!Fileiras.IsValidIndex(Idx)) continue;
		FIrmFileira& F = Fileiras[Idx];
		if (F.Ocupada()) continue;
		ContarFileira(F);
		if (F.Precisam <= 0) continue;
		F.bDaEstufa = true;
		F.Espera = N * IRM_CASCATA;
		N++;
	}
	const FString& NomeEstufa = M->EstufasInfo[Estufa].Nome;
	if (N == 0)
	{
		M->Avisar(FlorUI::Aviso(EFlorIcone::Check, FString::Printf(TEXT("%s: tudo molhado"), *NomeEstufa)));
		return false;
	}
	Q.bRodando = true;
	Q.Pendentes = N;
	Q.Regados = 0;
	Q.bPeloJogador = bPeloJogador;
	if (bPeloJogador) M->RegasDoJogador++;
	return true;
}

void AIrrigacaoManual::Abrir(FIrmFileira& F)
{
	F.Espera = -1.f;
	F.T = 0.f;
	F.ProxModulo = 0;
	F.Regados = 0;
	F.Litros = 0.f;
	F.LitrosDesp = 0.f;
}

void AIrrigacaoManual::Avancar(FIrmFileira& F, float Dt)
{
	F.T += Dt;
	// A agua chega em cada modulo quando a frente passa pelo meio dele (da cabeceira para o fundo).
	const float Frente = FMath::Clamp((F.T - IRM_T_ABRIR) / IRM_T_FRENTE, 0.f, 1.f) * (F.ZCabeca - F.ZFundo);
	const bool bChegouTudo = F.T >= IRM_T_ABRIR + IRM_T_FRENTE;
	while (F.ProxModulo < F.Modulos.Num())
	{
		const int32 Mod = F.Modulos[F.ProxModulo];
		const float ZMod = M->Modulos.IsValidIndex(Mod) ? static_cast<float>(M->Modulos[Mod].Centro.X) / 100.f : F.ZFundo;
		if (!bChegouTudo && (F.T < IRM_T_ABRIR || F.ZCabeca - ZMod > Frente)) break;
		RegarModulo(F, Mod);
		F.ProxModulo++;
	}
	float Abertura = 1.f;
	if (F.T < IRM_T_ABRIR) Abertura = F.T / IRM_T_ABRIR;
	else if (F.T > IRM_T_FECHA) Abertura = 1.f - (F.T - IRM_T_FECHA) / IRM_T_FECHAR;
	DesenharAlavanca(F, FMath::Clamp(Abertura, 0.f, 1.f));
	if (F.T >= IRM_T_FECHA + IRM_T_FECHAR)
	{
		DesenharAlavanca(F, 0.f);
		F.T = -1.f;
		Concluir(F);
	}
}

void AIrrigacaoManual::RegarModulo(FIrmFileira& F, int32 Modulo)
{
	if (!M->Modulos.IsValidIndex(Modulo)) return;
	for (int32 s : M->Modulos[Modulo].Slots)
	{
		const int32 Id = M->Slots.IsValidIndex(s) ? M->Slots[s].Vaso : INDEX_NONE;
		if (!M->Vasos.IsValidIndex(Id))
		{
			F.LitrosDesp += IRM_DESP_GOTEJADOR;
			continue;
		}
		FVaso& V = M->Vasos[Id];
		if (V.bMorta || V.Onde != EOndeVaso::Bancada)
		{
			F.LitrosDesp += IRM_DESP_GOTEJADOR;
			continue;
		}
		// Como o pulso: completa ate o ponto ideal da especie; quem ja esta cheio nao recebe (so escorre o pingo).
		const float AguaIdeal = IRM_AguaAlvo(IRM_Esp(V.Esp));
		if (V.Agua >= AguaIdeal - IRM_FOLGA)
		{
			F.LitrosDesp += IRM_DESP_GOTEJADOR;
			continue;
		}
		F.Litros += (AguaIdeal - V.Agua) * IRM_LITROS_POR_AGUA;
		V.Agua = AguaIdeal;
		V.Molhado = 1.f;
		M->AtualizarVisual(Id);
		F.Regados++;
	}
	bPlantasSujas = true;
}

void AIrrigacaoManual::Concluir(FIrmFileira& F)
{
	// Agua: livro da Gestao (mesma tarifa da irrigacao; o que escorreu vira desperdicio) e o contador do AMundoFlor.
	if (M->Gestao) M->Gestao->AoGotejar(F.Litros + F.LitrosDesp, F.LitrosDesp);
	M->LitrosHoje += F.Litros;
	ProxContagem = 0.f;
	const bool bValido = Quadros.IsValidIndex(F.Estufa);
	if (bValido && F.Regados > 0) Quadros[F.Estufa].UltimaRega = M->MinutoAbsoluto();
	if (F.bDaEstufa && bValido)
	{
		F.bDaEstufa = false;
		FIrmQuadro& Q = Quadros[F.Estufa];
		Q.Regados += F.Regados;
		Q.Pendentes--;
		if (Q.Pendentes <= 0)
		{
			Q.bRodando = false;
			const FString& NomeEstufa = M->EstufasInfo[F.Estufa].Nome;
			M->Avisar(FlorUI::Aviso(EFlorIcone::Gota, Q.Regados > 0
				? FString::Printf(TEXT("%s regada: %s"), *NomeEstufa, *IRM_Plural(Q.Regados, TEXT("vaso"), TEXT("vasos")))
				: FString::Printf(TEXT("%s: tudo ja estava molhado"), *NomeEstufa)));
		}
		return;
	}
	F.bDaEstufa = false;
	M->Avisar(FlorUI::Aviso(EFlorIcone::Gota, F.Regados > 0
		? FString::Printf(TEXT("Fileira de %s regada: %s"), *F.Nome, *IRM_Plural(F.Regados, TEXT("vaso"), TEXT("vasos")))
		: FString::Printf(TEXT("Fileira de %s ja estava molhada"), *F.Nome)));
}

void AIrrigacaoManual::TrocarAutomatica(int32 Estufa)
{
	if (!M || !M->EstufasInfo.IsValidIndex(Estufa)) return;
	M->DefinirIrrigacaoEstufa(Estufa, !M->IrrigacaoEstufa(Estufa));   // avisa "Estufa N: irrigacao LIGADA/DESLIGADA"
}

// ======================= mira =======================

int32 AIrrigacaoManual::FileiraDoAlvo(const UPrimitiveComponent* Alvo, int32& Tipo) const
{
	Tipo = INDEX_NONE;
	if (!Alvo) return INDEX_NONE;
	const int32* Codigo = Alvos.Find(Alvo);
	if (!Codigo) return INDEX_NONE;
	Tipo = *Codigo / IRM_ALVO_BASE;
	const int32 Indice = *Codigo % IRM_ALVO_BASE;
	if (Tipo == IRM_ALVO_FILEIRA) return Fileiras.IsValidIndex(Indice) ? Indice : INDEX_NONE;
	return Quadros.IsValidIndex(Indice) && Quadros[Indice].bMontado ? Indice : INDEX_NONE;
}

FString AIrrigacaoManual::DicaInterativa(const UPrimitiveComponent* Alvo) const
{
	if (!M) return FString();
	int32 Tipo = INDEX_NONE;
	const int32 Idx = FileiraDoAlvo(Alvo, Tipo);
	if (Idx == INDEX_NONE) return FString();
	FFlorCartao C;
	if (Tipo == IRM_ALVO_FILEIRA)
	{
		const FIrmFileira& F = Fileiras[Idx];
		C.Titulo(EFlorIcone::Regador, FString::Printf(TEXT("Fileira de %s"), *F.Nome));
		if (F.Ocupada()) C.Passo(EFlorSemaforo::Bom, TEXT("Regando..."), EFlorIcone::Gota);
		else if (F.Sede > 0) C.Passo(EFlorSemaforo::Urgente, FString::Printf(TEXT("%d com sede: regue"), F.Sede), EFlorIcone::Gota);
		else if (F.Precisam > 0) C.Passo(EFlorSemaforo::Bom, TEXT("Pode regar"), EFlorIcone::Gota);
		else C.Passo(EFlorSemaforo::Bom, TEXT("Tudo molhado"), EFlorIcone::Check);
		C.Valor(EFlorIcone::Vaso, IRM_Plural(F.Vasos, TEXT("vaso"), TEXT("vasos")));
		if (F.Sede > 0) C.Valor(EFlorIcone::Gota, FString::Printf(TEXT("%d com sede"), F.Sede), FlorUI::Laranja);
		if (!F.Ocupada() && F.Precisam > 0) C.Tecla(TEXT("E"), FString::Printf(TEXT("Regar fileira (%s)"), *IRM_Plural(F.Precisam, TEXT("vaso"), TEXT("vasos"))));
		return C.ToString();
	}
	const FIrmQuadro& Q = Quadros[Idx];
	const bool bAuto = M->IrrigacaoEstufa(Idx);
	const FString& NomeEstufa = M->EstufasInfo[Idx].Nome;
	if (Tipo == IRM_ALVO_CHAVE)
	{
		C.Titulo(EFlorIcone::Regador, FString::Printf(TEXT("Irrigacao automatica: %s"), *NomeEstufa));
		if (bAuto) C.Passo(EFlorSemaforo::Bom, TEXT("LIGADA: rega 7h, 11h e 15h"), EFlorIcone::Relogio);
		else C.Passo(EFlorSemaforo::Atencao, TEXT("DESLIGADA: regue voce"), EFlorIcone::Alerta);
		C.Tecla(TEXT("E"), bAuto ? TEXT("Desligar") : TEXT("Ligar"));
		return C.ToString();
	}
	C.Titulo(EFlorIcone::Estufa, FString::Printf(TEXT("Irrigacao: %s"), *NomeEstufa));
	if (Q.bRodando) C.Passo(EFlorSemaforo::Bom, TEXT("Regando..."), EFlorIcone::Gota);
	else if (Q.Sede > 0) C.Passo(EFlorSemaforo::Urgente, FString::Printf(TEXT("%d com sede: aperte REGAR TUDO"), Q.Sede), EFlorIcone::Gota);
	else if (Q.Precisam > 0) C.Passo(EFlorSemaforo::Bom, TEXT("Pode regar"), EFlorIcone::Gota);
	else C.Passo(EFlorSemaforo::Bom, TEXT("Tudo molhado"), EFlorIcone::Check);
	if (Q.Sede > 0) C.Valor(EFlorIcone::Gota, FString::Printf(TEXT("%d com sede"), Q.Sede), FlorUI::Laranja);
	C.Valor(EFlorIcone::Relogio, Q.TxtHoraAtual.IsEmpty() ? FString(TEXT("--:--")) : Q.TxtHoraAtual);
	C.Linha(EFlorIcone::Regador, bAuto ? FString(TEXT("Automatica ligada")) : FString(TEXT("Automatica desligada")), bAuto ? FlorUI::Verde : FlorUI::Coral);
	if (!Q.bRodando && Q.Precisam > 0) C.Tecla(TEXT("E"), FString::Printf(TEXT("Regar estufa toda (%d)"), Q.Precisam));
	return C.ToString();
}

bool AIrrigacaoManual::UsarInterativo(const UPrimitiveComponent* Alvo)
{
	int32 Tipo = INDEX_NONE;
	const int32 Idx = FileiraDoAlvo(Alvo, Tipo);
	if (Idx == INDEX_NONE) return false;
	if (Tipo == IRM_ALVO_FILEIRA) RegarFileira(Idx, true);
	else if (Tipo == IRM_ALVO_BOTAO) RegarEstufa(Idx, true);
	else if (Tipo == IRM_ALVO_CHAVE) TrocarAutomatica(Idx);
	return true;
}

bool AIrrigacaoManual::SugestaoSede(const FVector& Jogador, int32 MinSede, FVector& AlvoCm, FString& Texto) const
{
	if (!M) return false;
	int32 Melhor = INDEX_NONE;
	for (int32 e = 0; e < Quadros.Num(); e++)
	{
		const FIrmQuadro& Q = Quadros[e];
		if (!Q.bMontado || EstufaRegando(e) || Q.Sede < MinSede) continue;
		if (Melhor == INDEX_NONE || Q.Sede > Quadros[Melhor].Sede) Melhor = e;
	}
	if (Melhor == INDEX_NONE) return false;
	const FIrmQuadro& Q = Quadros[Melhor];
	if (M->EstufaEm(Jogador) == Melhor)
	{
		// Dentro da estufa: o registro da fileira com mais sede.
		int32 Fil = INDEX_NONE;
		for (int32 Idx : Q.Fileiras)
			if (Fileiras.IsValidIndex(Idx) && Fileiras[Idx].Sede > 0 && (Fil == INDEX_NONE || Fileiras[Idx].Sede > Fileiras[Fil].Sede)) Fil = Idx;
		if (Fil != INDEX_NONE)
		{
			AlvoCm = Fileiras[Fil].Registro;
			Texto = FString::Printf(TEXT("%d com sede nesta fileira: abra o registro (E)"), Fileiras[Fil].Sede);
			return true;
		}
	}
	AlvoCm = Q.Centro;
	Texto = FString::Printf(TEXT("%d com sede na %s: aperte REGAR TUDO na porta"), Q.Sede, *M->EstufasInfo[Melhor].Nome);
	return true;
}

// ======================= desenho =======================

void AIrrigacaoManual::DesenharAlavanca(FIrmFileira& F, float Valor)
{
	if (FMath::Abs(F.Alavanca - Valor) < 0.002f || !Alavancas.IsValidIndex(F.Estufa) || !Alavancas[F.Estufa] || F.InstAlavanca == INDEX_NONE) return;
	F.Alavanca = Valor;
	// Registro na subida vertical: fechada = alavanca deitada (atravessada no cano), aberta = em pe (alinhada com o cano).
	const float Ang = FMath::DegreesToRadians(90.f * Valor);
	const FVector Dir(0.f, FMath::Cos(Ang), FMath::Sin(Ang));   // cm Unreal: +Y = +x Unity, +Z = para cima
	const FRotator Giro = FRotationMatrix::MakeFromX(Dir).Rotator();
	const FTransform T(Giro, F.Pivo + Dir * (IRM_ALAVANCA * 50.f), FVector(IRM_ALAVANCA, 0.022f, 0.009f));
	Alavancas[F.Estufa]->UpdateInstanceTransform(F.InstAlavanca, T, false, true, true);
}

void AIrrigacaoManual::AtualizarQuadros(float Dt, bool bTextos)
{
	const int32 Agora = M->MinutoAbsoluto();
	for (int32 e = 0; e < Quadros.Num(); e++)
	{
		FIrmQuadro& Q = Quadros[e];
		if (!Q.bMontado) continue;
		// Botao: afunda e volta.
		if (Q.BotaoT >= 0.f && Botoes[e])
		{
			Q.BotaoT += Dt;
			const float Fundo = Q.BotaoT >= IRM_BOTAO_T ? 0.f : FMath::Sin(UE_PI * Q.BotaoT / IRM_BOTAO_T) * IRM_BOTAO_CURSO * 100.f;
			Botoes[e]->SetRelativeLocation(Q.BotaoBase - FVector(Fundo, 0.f, 0.f));
			if (Q.BotaoT >= IRM_BOTAO_T) Q.BotaoT = -1.f;
		}
		// Lampada: azul piscando regando, laranja com sede, verde tudo certo.
		const bool bRega = EstufaRegando(e);
		const int32 Estado = bRega ? (FMath::Frac(Relogio * IRM_PISCA) < 0.5f ? 2 : 3) : (Q.Sede > 0 ? 1 : 0);
		if (Estado != Q.Lampada && Lampadas[e] && MatLampada.IsValidIndex(Estado))
		{
			Q.Lampada = Estado;
			Lampadas[e]->SetMaterial(0, MatLampada[Estado]);
		}
		// Seletor AUTO (esquerda) / DESL (direita).
		const bool bAuto = M->IrrigacaoEstufa(e);
		const float AlvoAng = bAuto ? -IRM_CHAVE_GRAUS : IRM_CHAVE_GRAUS;
		if (Ponteiros[e] && !FMath::IsNearlyEqual(Q.ChaveAng, AlvoAng, 0.01f))
		{
			Q.ChaveAng = FMath::Abs(Q.ChaveAng) > 180.f ? AlvoAng : FMath::FInterpConstantTo(Q.ChaveAng, AlvoAng, Dt, IRM_CHAVE_VEL);
			Ponteiros[e]->SetRelativeRotation(FRotator(0.f, 0.f, Q.ChaveAng));
		}
		const int32 EstadoAuto = bAuto ? 1 : 0;
		if (EstadoAuto != Q.AutoDesenhado)
		{
			Q.AutoDesenhado = EstadoAuto;
			if (TxtAuto[e]) TxtAuto[e]->SetTextRenderColor(bAuto ? FColor(40, 170, 60) : FColor(130, 130, 130));
			if (TxtDesl[e]) TxtDesl[e]->SetTextRenderColor(bAuto ? FColor(130, 130, 130) : FColor(200, 50, 40));
		}
		// Visor (texto 3D so quando muda; as contas so 1x por segundo ou quando a rega comeca/termina).
		if (!bTextos && Q.RegaDesenhada == (bRega ? 1 : 0)) continue;
		Q.RegaDesenhada = bRega ? 1 : 0;
		const FString Linha1 = bRega ? FString(TEXT("Regando...")) : (Q.Sede > 0 ? FString::Printf(TEXT("%d com sede"), Q.Sede) : FString(TEXT("Tudo molhado")));
		FString Linha2 = TEXT("Regada --:--");
		if (Q.UltimaRega >= 0)
		{
			const int32 Dias = Agora / 1440 - Q.UltimaRega / 1440;
			Linha2 = Dias <= 0 ? FString::Printf(TEXT("Regada %s"), *FlorUI::Hora(Q.UltimaRega % 1440))
				: (Dias == 1 ? FString(TEXT("Regada ontem")) : FString::Printf(TEXT("Regada ha %d dias"), Dias));
		}
		if (Linha1 != Q.TxtSedeAtual && TxtSede[e])
		{
			Q.TxtSedeAtual = Linha1;
			TxtSede[e]->SetText(FText::FromString(Linha1));
		}
		if (Linha2 != Q.TxtHoraAtual && TxtHora[e])
		{
			Q.TxtHoraAtual = Linha2;
			TxtHora[e]->SetText(FText::FromString(Linha2));
		}
	}
}

void AIrrigacaoManual::AtualizarAgua(float Dt, const FVector& Jogador)
{
	// Agua so das fileiras regando perto do jogador: brilho correndo nas mangueiras, filete em cada estaca alcancada e
	// gotas escorrendo pela grade ate o chao. Tudo em tres grupos com instancias reaproveitadas.
	BufCano.Reset();
	BufFio.Reset();
	BufGota.Reset();
	const float JX = static_cast<float>(Jogador.Y) / 100.f, JZ = static_cast<float>(Jogador.X) / 100.f;
	int32 Perto = 0;
	for (int32 i = 0; i < Fileiras.Num(); i++)
	{
		FIrmFileira& F = Fileiras[i];
		if (F.T < IRM_T_ABRIR || F.T > IRM_T_FECHA + IRM_T_FECHAR * 0.5f) continue;
		const float DZ = FMath::Clamp(JZ, F.ZFundo, F.ZCabeca) - JZ, DX = F.X - JX;
		if (DX * DX + DZ * DZ > IRM_FX_RAIO * IRM_FX_RAIO) continue;
		Perto++;
		const float Comp = F.ZCabeca - F.ZFundo;
		const float Ate = FMath::Clamp((F.T - IRM_T_ABRIR) / IRM_T_FRENTE, 0.f, 1.f) * Comp;
		const float Pulso = 1.f + 0.3f * FMath::Sin(Relogio * 15.f + F.X * 2.f);
		const float YLat = F.Topo + IRM_R_MANGUEIRA;
		const float ZCol = F.ZCabeca - IRM_CAB_DENTRO;
		for (const float L : F.Laterais)
			if (BufCano.Num() < IRM_POOL_CANO && Ate > 0.02f)
				BufCano.Add(IRM_Haste(AMundoFlor::U(L, YLat, ZCol), AMundoFlor::U(L, YLat, FMath::Max(ZCol - Ate, F.ZFundo + 0.06f)), IRM_R_MANGUEIRA * 100.f * 1.35f * Pulso));
		// Filetes: estacas ja alcancadas pela agua, perto do jogador.
		for (int32 k = 0; k < F.Saidas.Num() && BufFio.Num() < IRM_POOL_FIO; k++)
		{
			if (F.SaidaModulo[k] >= F.ProxModulo) continue;
			const FVector& S = F.Saidas[k];
			const float SX = static_cast<float>(S.Y) / 100.f - JX, SZ = static_cast<float>(S.X) / 100.f - JZ;
			if (SX * SX + SZ * SZ > IRM_FIO_RAIO * IRM_FIO_RAIO) continue;
			const float Brilho = 0.75f + 0.25f * FMath::Sin(Relogio * 22.f + k * 1.7f);
			BufFio.Add(IRM_Haste(S, F.Pontas[k], IRM_R_ESTACA * 100.f * 1.5f * Brilho));
		}
		// Gotas novas embaixo da parte molhada da bancada (no canteiro do chao nao ha "embaixo").
		if (F.Topo > IRM_VALV_MIN && Ate > 0.1f)
		{
			GotasAcum += Dt * IRM_GOTAS_POR_S;
			while (GotasAcum >= 1.f)
			{
				GotasAcum -= 1.f;
				for (FIrmGota& G : Gotas)
				{
					if (G.bViva) continue;
					const float GZ = F.ZCabeca - Sorteio.FRandRange(0.f, Ate);
					const float GX = F.X + Sorteio.FRandRange(-0.55f, 0.55f);
					G.Pos = AMundoFlor::U(GX, F.Topo - 0.03f, GZ);
					G.Vel = Sorteio.FRandRange(0.f, 60.f);
					G.Chao = 1.5f;
					G.bViva = true;
					break;
				}
			}
		}
	}
	if (Perto == 0) GotasAcum = 0.f;
	for (FIrmGota& G : Gotas)
	{
		if (!G.bViva) continue;
		G.Vel += IRM_GRAVIDADE * Dt;
		G.Pos.Z -= G.Vel * Dt;
		if (G.Pos.Z <= G.Chao)
		{
			G.bViva = false;
			continue;
		}
		const float Estica = 0.6f + FMath::Min(G.Vel * 0.004f, 1.6f);
		BufGota.Add(FTransform(FRotator::ZeroRotator, G.Pos, FVector(0.006f, 0.006f, 0.006f * Estica)));
	}

	// Escreve nos grupos: o que esta em uso e esconde o que sobrou do quadro anterior.
	auto Escrever = [](UInstancedStaticMeshComponent* G, TArray<FTransform>& Buf, int32& Usados)
	{
		if (!G) return;
		const int32 Agora = Buf.Num();
		for (int32 k = Agora; k < Usados; k++) Buf.Add(IRM_ESCONDIDO);
		if (Buf.Num() > 0) G->BatchUpdateInstancesTransforms(0, Buf, false, true, true);
		Usados = Agora;
	};
	Escrever(FxCano, BufCano, CanoUsados);
	Escrever(FxFio, BufFio, FioUsados);
	Escrever(FxGota, BufGota, GotaUsadas);
	bFxVisivel = CanoUsados > 0 || FioUsados > 0 || GotaUsadas > 0;
}

void AIrrigacaoManual::TocarSons(const FVector& Jogador)
{
	// Agua correndo no registro das fileiras regando mais perto (ate IRM_SONS ao mesmo tempo).
	int32 Escolha[IRM_SONS];
	float Dist[IRM_SONS];
	for (int32 k = 0; k < IRM_SONS; k++)
	{
		Escolha[k] = INDEX_NONE;
		Dist[k] = IRM_SOM_RAIO * IRM_SOM_RAIO;
	}
	for (int32 i = 0; i < Fileiras.Num(); i++)
	{
		const FIrmFileira& F = Fileiras[i];
		if (F.T < IRM_T_ABRIR * 0.5f || F.T > IRM_T_FECHA + IRM_T_FECHAR) continue;
		float D = static_cast<float>(FVector::DistSquared(Jogador, F.Registro));
		int32 Atual = i;
		for (int32 k = 0; k < IRM_SONS && Atual != INDEX_NONE; k++)
			if (D < Dist[k])
			{
				Swap(D, Dist[k]);
				Swap(Atual, Escolha[k]);
			}
	}
	bSomTocando = false;
	for (int32 k = 0; k < SonsAgua.Num() && k < IRM_SONS; k++)
	{
		UAudioComponent* A = SonsAgua[k];
		if (!A) continue;
		if (Escolha[k] != INDEX_NONE)
		{
			A->SetWorldLocation(Fileiras[Escolha[k]].Registro);
			if (!A->IsPlaying()) A->Play();
			bSomTocando = true;
		}
		else if (A->IsPlaying()) A->Stop();
	}
}
