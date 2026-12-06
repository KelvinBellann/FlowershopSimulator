// Etapa 3: agua em todo o jogo (gotas e nevoa dos microaspersores, chao molhado, pingos, regador,
// visor das caixas d'agua, bomba e adutora, chafariz e torneira) com sons espacializados.
#include "Agua.h"
#include "MundoFlor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	constexpr float AGUA_TAU = 2.f * UE_PI;

	// ---------- orcamento de particulas (instancias fixas, ~2.800 no total) ----------
	constexpr int32 AGUA_POOL_BICOS = 1800;      // gotas dos microaspersores
	constexpr int32 AGUA_POOL_NEVOA = 320;       // flocos de nevoa
	constexpr int32 AGUA_POOL_REGA = 360;        // chuveiro do regador e respingos
	constexpr int32 AGUA_POOL_FONTE = 260;       // chafariz
	constexpr int32 AGUA_POOL_PINGOS = 80;       // pingos de bancadas, varais e torneira
	constexpr float AGUA_ESCALA_OCULTA = 0.001f; // instancia livre: encolhida no ultimo lugar onde esteve
	constexpr float AGUA_GRAVIDADE = 980.f;      // cm/s2
	constexpr float AGUA_PASSO_MAX = 0.05f;      // limita o Dt (queda de quadros nao explode a fisica)
	constexpr float AGUA_ENCOLHE = 0.12f;        // s finais em que a gota encolhe ate sumir
	constexpr float AGUA_CHANCE_RESPINGO = 0.3f;
	constexpr int32 AGUA_GOTAS_RESPINGO = 3;
	constexpr float AGUA_VIDA_RESPINGO = 0.35f;

	// ---------- microaspersores ----------
	constexpr float AGUA_RAIO_GOTAS = 1000.f;    // bicos ate 10 m do jogador soltam gotas
	constexpr float AGUA_RAIO_NEVOA = 1800.f;    // ate 18 m soltam nevoa
	constexpr int32 AGUA_MAX_BICOS_GOTAS = 48;
	constexpr int32 AGUA_MAX_BICOS_NEVOA = 110;
	constexpr float AGUA_INTERVALO_BICOS = 0.4f; // s entre escolhas dos bicos perto do jogador
	constexpr float AGUA_GOTAS_POR_BICO = 55.f;  // gotas/s de um bico (teto; cai se houver muitos bicos)
	constexpr float AGUA_NEVOA_POR_BICO = 3.f;   // flocos/s de um bico (teto)
	constexpr float AGUA_VIDA_GOTA_MEDIA = 0.6f; // vida media de uma gota, para dividir o orcamento
	constexpr float AGUA_VIDA_GOTA_MAX = 1.6f;
	constexpr float AGUA_VIDA_NEVOA_MEDIA = 2.2f;
	constexpr float AGUA_GIRO_BICO = 9.f;        // rad/s do rotor do microaspersor (bracos de agua girando)
	constexpr int32 AGUA_BRACOS_BICO = 4;
	constexpr float AGUA_ARRASTO_GAROA = 3.2f;   // garoa fina: velocidade final ~3 m/s
	constexpr float AGUA_QUEDA_NEVOA = 35.f;     // cm/s em que a nevoa desce
	constexpr float AGUA_NEVOA_SOBE = 0.2f;      // fracao da vida em que o floco aparece
	constexpr float AGUA_SUBIDA_PULSO = 1.2f;    // s para a pressao subir
	constexpr float AGUA_DESCIDA_PULSO = 1.8f;   // s para os bicos pararem de pingar
	constexpr float AGUA_ALTURA_BANCADA = 82.f;  // tampo de grade das bancadas (cm)
	constexpr float AGUA_ALTURA_BAIXO_BANCADA = 75.f;  // de onde pinga embaixo da bancada
	constexpr float AGUA_MEIA_BANCADA_X = 170.f; // a bancada e continua ao longo da linha
	constexpr float AGUA_MEIA_BANCADA_Y = 60.f;  // bancada de 1,2 m de largura
	constexpr float AGUA_ALTURA_CHAO = 3.6f;     // logo acima do piso de terra/concreto
	constexpr float AGUA_DIST_CORREDOR = 95.f;   // do eixo da bancada ao meio do corredor entre bancadas

	// ---------- chao molhado ----------
	constexpr float AGUA_MOLHAR = 5.f;            // s de pulso para molhar tudo
	constexpr float AGUA_SECAGEM = 100.f;         // s reais para a estufa secar
	constexpr float AGUA_UMIDADE_MIN = 0.003f;
	constexpr float AGUA_UMIDADE_PINGA = 0.15f;   // abaixo disso as bancadas param de pingar
	constexpr float AGUA_OPACIDADE_MOLHADO = 0.5f;
	constexpr float AGUA_ESPESSURA_PLANO_B = 0.002f; // disco fino (cilindro) quando falta M_AguaMolhado
	constexpr int32 AGUA_MAX_MANCHAS = 24;
	constexpr float AGUA_INTERVALO_MANCHAS = 0.25f;
	constexpr float AGUA_MOLHAR_REGA = 0.8f;      // s ate a mancha do regador ficar cheia
	constexpr float AGUA_PLENO_REGA = 8.f;        // s encharcada antes de comecar a secar
	constexpr float AGUA_SECAGEM_REGA = 70.f;
	constexpr int32 AGUA_SEMENTE_MANCHAS = 31;

	// ---------- pingos ----------
	constexpr int32 AGUA_MAX_PINGADORES = 12;
	constexpr float AGUA_PINGOS_ESTUFA = 7.f;     // pingos/s embaixo das bancadas perto do jogador (estufa encharcada)
	constexpr float AGUA_PINGOS_REGA = 3.f;       // pingos/s de um modulo recem regado
	constexpr float AGUA_DURACAO_PINGOS = 45.f;
	constexpr float AGUA_RAIO_PINGOS = 1500.f;
	constexpr float AGUA_RAIO_SOM_GOTA = 650.f;
	constexpr float AGUA_INTERVALO_TORNEIRA = 3.2f;
	constexpr float AGUA_RAIO_TORNEIRA = 2500.f;

	// ---------- regador ----------
	constexpr int32 AGUA_MAX_REGAS = 4;
	constexpr float AGUA_DURACAO_REGA = 1.5f;
	constexpr float AGUA_GOTAS_REGA = 230.f;      // gotas/s do chuveiro
	constexpr float AGUA_ARRASTO_REGA = 1.1f;
	constexpr float AGUA_ALTURA_VARAL = 150.f;    // modulo com centro acima disso e varal de pendentes
	constexpr float AGUA_MEIA_ALTURA_BANCADA = 50.f;
	constexpr float AGUA_MEIA_VARAL = 14.f;

	// ---------- caixas d'agua ----------
	constexpr float AGUA_RAIO_CAIXA = 112.5f;
	constexpr float AGUA_ALTURA_CAIXA = 240.f;
	constexpr float AGUA_MARGEM_VISOR = 14.f;
	constexpr float AGUA_LARG_VISOR = 16.f;
	constexpr float AGUA_NIVEL_CHEIO = 0.82f;
	constexpr float AGUA_NIVEL_MIN = 0.45f;
	constexpr float AGUA_CONSUMO_PULSO = 0.006f;  // fracao/s com a bomba ligada
	constexpr float AGUA_REPOSICAO = 0.0025f;     // fracao/s enchendo pela boia
	constexpr float AGUA_ONDA_VISOR = 0.5f;       // cm de balanco da linha d'agua com a bomba ligada
	constexpr float AGUA_ONDAS_REPOUSO = 0.04f;
	constexpr float AGUA_ONDAS_BOMBA = 0.3f;
	constexpr float AGUA_RAIO_CAIXAS = 4000.f;    // so redesenha o visor ate 40 m

	// Adutora (metros Unity, mesmos pontos de AMundoFlor::CriarIrrigacao): bomba, patio, ramal, subida.
	constexpr float AGUA_ADUTORA[][3] = {
		{ -9.7f, 0.18f, -15.5f }, { -9.7f, 0.18f, -21.8f }, { 1.6f, 0.18f, -21.8f },
		{ 1.6f, 0.18f, -23.65f }, { 1.6f, 1.4f, -23.65f }, { 1.6f, 1.4f, -24.3f }, { 1.6f, 3.25f, -24.3f } };

	// ---------- chafariz (metros Unity; patio entre a loja e a central, fora dos caminhos) ----------
	constexpr float AGUA_FONTE_X = -8.f, AGUA_FONTE_Z = -1.f;
	constexpr float AGUA_FONTE_RAIO = 0.8f;
	constexpr float AGUA_FONTE_PAREDE = 0.12f;
	constexpr float AGUA_FONTE_ALTURA = 0.45f;
	constexpr int32 AGUA_FONTE_SEGMENTOS = 18;
	constexpr float AGUA_FONTE_NIVEL = 38.f;      // cm: espelho d'agua da bacia
	constexpr float AGUA_TACA_TOPO = 105.f;       // cm: topo da taca
	constexpr float AGUA_TACA_RAIO = 33.f;        // cm
	constexpr float AGUA_RAIO_FONTE = 2500.f;     // so anima ate 25 m do jogador
	constexpr float AGUA_JATO_POR_S = 110.f;
	constexpr float AGUA_BORDA_POR_S = 170.f;
	constexpr float AGUA_VOLUME_FONTE = 0.35f;
	constexpr float AGUA_ALCANCE_FONTE = 700.f;

	// ---------- torneira com mangueira (metros Unity; parede da frente da Estufa 1, entre canteiro e registro) ----------
	constexpr float AGUA_TORNEIRA_X = 0.3f, AGUA_TORNEIRA_Z = -23.92f;
	constexpr float AGUA_RAIO_ROLO = 0.2f;
	constexpr int32 AGUA_SEGMENTOS_ROLO = 18;
	constexpr float AGUA_RAIO_MANGUEIRA = 0.012f;

	FAguaGota* AguaSoltar(FAguaPool& Pool)
	{
		// Pega a proxima vaga do anel (se todas estao em uso, a mais antiga cede o lugar).
		const int32 N = Pool.Gotas.Num();
		if (N == 0) return nullptr;
		FAguaGota* G = &Pool.Gotas[Pool.Cursor];
		Pool.Cursor = (Pool.Cursor + 1) % N;
		*G = FAguaGota();
		Pool.Soltas++;
		return G;
	}

	void AguaRespingar(FAguaPool& Pool, const FVector& Onde, float Tam)
	{
		const int32 Qtd = 1 + FMath::RandHelper(AGUA_GOTAS_RESPINGO);
		for (int32 k = 0; k < Qtd; k++)
			if (FAguaGota* G = AguaSoltar(Pool))
			{
				const float Ang = FMath::FRand() * AGUA_TAU;
				const float Vh = FMath::FRandRange(25.f, 70.f);
				G->P = Onde + FVector(0.f, 0.f, 0.5f);
				G->V = FVector(FMath::Cos(Ang) * Vh, FMath::Sin(Ang) * Vh, FMath::FRandRange(70.f, 140.f));
				G->Vida = G->VidaMax = AGUA_VIDA_RESPINGO;
				G->Tam = Tam * 0.55f;
				G->Arrasto = 2.f;
				G->ChaoBaixo = static_cast<float>(Onde.Z) - 1.f;
			}
	}

	void AguaPingar(FAguaPool& Pool, const FVector& Onde, float Chao)
	{
		if (FAguaGota* G = AguaSoltar(Pool))
		{
			G->P = Onde;
			G->V = FVector(0.f, 0.f, -15.f);
			G->Vida = G->VidaMax = 3.f;
			G->Tam = FMath::FRandRange(0.9f, 1.3f);
			G->Arrasto = 0.25f;
			G->ChaoBaixo = Chao;
			G->bRespinga = true;
			G->bSom = true;
		}
	}

	void AguaLigarSom(UAudioComponent* A, bool bLigar, float Entrada, float Saida)
	{
		if (!A) return;
		if (bLigar) A->FadeIn(Entrada, 1.f);
		else A->FadeOut(Saida, 0.f);
	}
}

AAguaFlor::AAguaFlor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
}

// ======================= montagem =======================

UInstancedStaticMeshComponent* AAguaFlor::NovaIsm(UStaticMesh* Malha, UMaterialInterface* Mat, int32 Dados)
{
	// Grupo instanciado proprio (movel): sem colisao, sem sombra, sem navegacao.
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetupAttachment(RootComponent);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Malha);
	if (Mat) C->SetMaterial(0, Mat);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->SetCanEverAffectNavigation(false);
	C->SetCastShadow(false);
	if (Dados > 0) C->SetNumCustomDataFloats(Dados);
	C->RegisterComponent();
	return C;
}

UMaterialInstanceDynamic* AAguaFlor::NovoMaterial(const TCHAR* Nome, const TCHAR* CorHex, float Opacidade, bool* bProprio)
{
	UMaterialInterface* Pai = M->MaterialPorNome(Nome);
	if (bProprio) *bProprio = Pai != nullptr;
	if (!Pai) Pai = M->MaterialBase(2);   // plano B: M_Filme (translucido) do kit
	if (!Pai) Pai = M->MaterialBase(0);
	if (!Pai) return nullptr;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Pai, this);
	if (!D) return nullptr;
	const FLinearColor C = AMundoFlor::HexCor(CorHex);
	D->SetVectorParameterValue(TEXT("Cor"), C);
	D->SetVectorParameterValue(TEXT("Color"), C);
	D->SetScalarParameterValue(TEXT("Opacidade"), Opacidade);
	return D;
}

void AAguaFlor::PrepararPool(FAguaPool& Pool, UStaticMesh* Malha, UMaterialInterface* Mat, int32 Quantas, const FVector& Casa, bool bFlocos)
{
	Pool.Ism = NovaIsm(Malha, Mat, bFlocos ? 1 : 0);
	Pool.bNevoa = bFlocos;
	Pool.Gotas.SetNum(Quantas);
	Pool.Buffer.Init(FTransform(FQuat::Identity, Casa, FVector(AGUA_ESCALA_OCULTA)), Quantas);
	Pool.Ism->AddInstances(Pool.Buffer, false);
	Pool.Ism->SetVisibility(false);
	Pool.bVisivel = false;
}

void AAguaFlor::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	TempoAtual = GetWorld()->GetTimeSeconds();
	UStaticMesh* MalhaPlano = M->MalhaBasica(4);
	UStaticMesh* MalhaEsfera = M->MalhaBasica(2);

	CaixaBicos = FBox(ForceInit);
	for (const FVector& B : M->Bicos) CaixaBicos += B;
	// Altura do apoio embaixo de cada bico (bancada de 0,8 ou 1,0 m, canteiro no chao...): raio para baixo.
	TopoBico.SetNum(M->Bicos.Num());
	for (int32 i = 0; i < M->Bicos.Num(); i++) TopoBico[i] = MedirTopo(M->Bicos[i]);
	const FVector Casa = M->Bicos.Num() > 0 ? CaixaBicos.GetCenter() : M->PosBomba;
	// Trechos de cano com agua (pares inicio/fim, cm): publicados pela etapa dos encanamentos; senao a adutora fixa.
	if (M->CanosAgua.Num() >= 2) Adutora = M->CanosAgua;
	else
		for (int32 i = 0; i + 1 < (int32)UE_ARRAY_COUNT(AGUA_ADUTORA); i++)
		{
			Adutora.Add(AMundoFlor::U(AGUA_ADUTORA[i][0], AGUA_ADUTORA[i][1], AGUA_ADUTORA[i][2]));
			Adutora.Add(AMundoFlor::U(AGUA_ADUTORA[i + 1][0], AGUA_ADUTORA[i + 1][1], AGUA_ADUTORA[i + 1][2]));
		}

	// Materiais: gotas e nevoa claras, chao molhado escuro, agua azul-esverdeada no chafariz e no visor.
	MatGota = NovoMaterial(TEXT("M_AguaGota"), TEXT("#d6ebff"), 0.6f, nullptr);
	MatNevoa = NovoMaterial(TEXT("M_AguaNevoa"), TEXT("#eef5ff"), 0.14f, &bNevoaPropria);
	MatMolhadoEstufa = NovoMaterial(TEXT("M_AguaMolhado"), TEXT("#2b1e12"), AGUA_OPACIDADE_MOLHADO, &bMolhadoProprio);
	MatMolhadoRega = NovoMaterial(TEXT("M_AguaMolhado"), TEXT("#2b1e12"), AGUA_OPACIDADE_MOLHADO, nullptr);
	MatNivel = NovoMaterial(TEXT("M_AguaSuperficie"), TEXT("#1d5a73"), 0.85f, nullptr);
	MatFonte = NovoMaterial(TEXT("M_AguaSuperficie"), TEXT("#2f8296"), 0.62f, nullptr);
	MatTaca = NovoMaterial(TEXT("M_AguaSuperficie"), TEXT("#3a92a6"), 0.55f, nullptr);
	MatVeu = NovoMaterial(TEXT("M_AguaSuperficie"), TEXT("#d4eef6"), 0.1f, nullptr);
	if (MatFonte) MatFonte->SetScalarParameterValue(TEXT("Ondas"), 0.35f);
	if (MatTaca) MatTaca->SetScalarParameterValue(TEXT("Ondas"), 0.55f);
	if (MatVeu) MatVeu->SetScalarParameterValue(TEXT("Ondas"), 0.9f);
	if (!bMolhadoProprio && MatMolhadoEstufa) MatMolhadoEstufa->SetScalarParameterValue(TEXT("Opacidade"), 0.f);

	// Particulas: planos virados para a camera (2 triangulos cada). Sem M_AguaNevoa, a nevoa usa esferas.
	PrepararPool(PoolBicos, MalhaPlano, MatGota, AGUA_POOL_BICOS, Casa, false);
	PrepararPool(PoolNevoa, bNevoaPropria ? MalhaPlano : MalhaEsfera, MatNevoa, AGUA_POOL_NEVOA, Casa, true);
	PrepararPool(PoolRega, MalhaPlano, MatGota, AGUA_POOL_REGA, Casa, false);
	PrepararPool(PoolPingos, MalhaPlano, MatGota, AGUA_POOL_PINGOS, Casa, false);

	Regas.SetNum(AGUA_MAX_REGAS);
	Pingadores.SetNum(AGUA_MAX_PINGADORES);
	Candidatos.Reserve(M->Bicos.Num());
	BicosGotas.Reserve(AGUA_MAX_BICOS_GOTAS);
	BicosNevoa.Reserve(AGUA_MAX_BICOS_NEVOA);

	MontarMolhado();
	MontarReservatorios();
	MontarFonte();
	PrepararPool(PoolFonte, MalhaPlano, MatGota, AGUA_POOL_FONTE, FonteCentro, false);
	MontarTorneira();
	MontarSons();
}

float AAguaFlor::MedirTopo(const FVector& Bico) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(TEXT("AguaTopo"), false, this);
	return GetWorld()->LineTraceSingleByChannel(Hit, Bico - FVector(0.f, 0.f, 20.f), Bico - FVector(0.f, 0.f, 400.f), ECC_Visibility, Q)
		? static_cast<float>(Hit.ImpactPoint.Z) : AGUA_ALTURA_BANCADA;
}

void AAguaFlor::RecarregarBicos()
{
	// Estufa nova construida no jogo: mede o apoio dos bicos novos e cria as manchas molhadas deles.
	if (!M) return;
	const int32 De = TopoBico.Num();
	if (M->Bicos.Num() <= De) return;
	CaixaBicos = FBox(ForceInit);
	for (const FVector& B : M->Bicos) CaixaBicos += B;
	TopoBico.SetNum(M->Bicos.Num());
	for (int32 i = De; i < M->Bicos.Num(); i++) TopoBico[i] = MedirTopo(M->Bicos[i]);
	if (MolhadoEstufa)
	{
		const float EscalaZ = bMolhadoProprio ? 1.f : AGUA_ESPESSURA_PLANO_B;
		FRandomStream Sorteio(AGUA_SEMENTE_MANCHAS + De);
		auto Por = [&](const FVector& Onde, float CompX, float LargY, float Secagem)
		{
			const int32 I = MolhadoEstufa->AddInstance(FTransform(FRotator(0.f, Sorteio.FRandRange(-8.f, 8.f), 0.f), Onde, FVector(CompX / 100.f, LargY / 100.f, EscalaZ)));
			MolhadoEstufa->SetCustomDataValue(I, 0, Secagem, false);
		};
		for (int32 i = De; i < M->Bicos.Num(); i++)
		{
			const FVector& B = M->Bicos[i];
			Por(FVector(B.X + Sorteio.FRandRange(-20.f, 20.f), B.Y, TopoBico[i] + 0.5f), Sorteio.FRandRange(130.f, 170.f), Sorteio.FRandRange(100.f, 116.f), Sorteio.FRandRange(0.8f, 1.6f));
			for (float S : { -1.f, 1.f })
				Por(FVector(B.X + Sorteio.FRandRange(-45.f, 45.f), B.Y + S * AGUA_DIST_CORREDOR, AGUA_ALTURA_CHAO), Sorteio.FRandRange(80.f, 150.f), Sorteio.FRandRange(40.f, 70.f), Sorteio.FRandRange(0.7f, 1.5f));
		}
		MolhadoEstufa->MarkRenderStateDirty();
	}
	ProxBicos = 0.f;   // escolhe de novo os bicos perto do jogador no proximo quadro
}

void AAguaFlor::MontarMolhado()
{
	// Manchas da estufa: tampo de cada bancada e os dois corredores ao lado de cada bico, mais pocas na porta.
	// Todas secam juntas pelo parametro Umidade; o dado 0 de cada uma (0,7 a 1,6) faz umas secarem antes.
	UStaticMesh* Malha = bMolhadoProprio ? M->MalhaBasica(4) : M->MalhaBasica(1);
	const float EscalaZ = bMolhadoProprio ? 1.f : AGUA_ESPESSURA_PLANO_B;
	MolhadoEstufa = NovaIsm(Malha, MatMolhadoEstufa, 1);
	FRandomStream Sorteio(AGUA_SEMENTE_MANCHAS);
	auto Por = [&](const FVector& Onde, float CompX, float LargY, float Secagem)
	{
		const int32 I = MolhadoEstufa->AddInstance(FTransform(FRotator(0.f, Sorteio.FRandRange(-8.f, 8.f), 0.f), Onde, FVector(CompX / 100.f, LargY / 100.f, EscalaZ)));
		MolhadoEstufa->SetCustomDataValue(I, 0, Secagem, false);
	};
	for (int32 i = 0; i < M->Bicos.Num(); i++)
	{
		const FVector& B = M->Bicos[i];
		Por(FVector(B.X + Sorteio.FRandRange(-20.f, 20.f), B.Y, TopoBico[i] + 0.5f), Sorteio.FRandRange(130.f, 170.f), Sorteio.FRandRange(100.f, 116.f), Sorteio.FRandRange(0.8f, 1.6f));
		for (float S : { -1.f, 1.f })
			Por(FVector(B.X + Sorteio.FRandRange(-45.f, 45.f), B.Y + S * AGUA_DIST_CORREDOR, AGUA_ALTURA_CHAO), Sorteio.FRandRange(80.f, 150.f), Sorteio.FRandRange(40.f, 70.f), Sorteio.FRandRange(0.7f, 1.5f));
	}
	// Pocas na frente da porta da Estufa 1 (porta em x 4, z -24): fora no concreto e no corredor de dentro.
	const float Pocas[][2] = { { 3.4f, -23.5f }, { 4.7f, -23.0f }, { 5.6f, -23.6f }, { 4.0f, -24.6f }, { 3.3f, -25.4f } };
	for (const auto& Pc : Pocas)
	{
		FVector Onde = AMundoFlor::U(Pc[0], 0.f, Pc[1]);
		Onde.Z = AGUA_ALTURA_CHAO + 0.2f;
		Por(Onde, Sorteio.FRandRange(60.f, 110.f), Sorteio.FRandRange(50.f, 90.f), Sorteio.FRandRange(0.9f, 1.4f));
	}
	MolhadoEstufa->SetVisibility(false);
	MolhadoEstufa->MarkRenderStateDirty();

	// Manchas do regador: vagas fixas, cada uma seca no seu tempo (dado 0 = quanto esta molhada).
	MolhadoRega = NovaIsm(Malha, MatMolhadoRega, 1);
	Manchas.SetNum(AGUA_MAX_MANCHAS);
	for (int32 i = 0; i < AGUA_MAX_MANCHAS; i++)
	{
		Manchas[i].Base.SetScale3D(FVector(1.f, 1.f, EscalaZ));
		MolhadoRega->AddInstance(FTransform(FQuat::Identity, M->Bicos.Num() > 0 ? CaixaBicos.GetCenter() : M->PosBomba, FVector(AGUA_ESCALA_OCULTA)));
	}
	MolhadoRega->SetVisibility(false);
}

void AAguaFlor::MontarReservatorios()
{
	// Visor de nivel na frente (+X, lado da rua) de cada caixa d'agua: faixa translucida com a agua escura
	// embaixo, o ar claro em cima, a linha d'agua e a boia laranja. A agua ondula com a bomba ligada.
	if (M->Reservatorios.Num() == 0) return;
	UStaticMesh* MalhaCubo = M->MalhaBasica(0);
	NivelAgua = NovaIsm(MalhaCubo, MatNivel ? static_cast<UMaterialInterface*>(MatNivel) : M->Filme(TEXT("#1d5a73"), 0.85f), 0);
	NivelAr = NovaIsm(MalhaCubo, M->Filme(TEXT("#e4f1f7"), 0.5f), 0);
	NivelLinha = NovaIsm(MalhaCubo, M->Cor(TEXT("#eef8ff"), 0.15f), 0);
	NivelBoia = NovaIsm(M->MalhaBasica(2), M->Cor(TEXT("#ff7a1a"), 0.45f), 0);
	UInstancedStaticMeshComponent* Moldura = M->Grupo(MalhaCubo, M->Cor(TEXT("#f3f5f2"), 0.5f), TEXT("agua-visor"), false, false);
	UInstancedStaticMeshComponent* Marcas = M->Grupo(MalhaCubo, M->Cor(TEXT("#24323a"), 0.6f), TEXT("agua-visor-marca"), false, false);
	for (const FVector& Topo : M->Reservatorios)
	{
		const float X = static_cast<float>(Topo.X) + AGUA_RAIO_CAIXA + 0.8f;
		const float Y = static_cast<float>(Topo.Y);
		const float Fundo = static_cast<float>(Topo.Z) - AGUA_ALTURA_CAIXA + AGUA_MARGEM_VISOR;
		const float Alto = static_cast<float>(Topo.Z) - AGUA_MARGEM_VISOR;
		for (float S : { -1.f, 1.f })
			Moldura->AddInstance(FTransform(FQuat::Identity, FVector(X, Y + S * (AGUA_LARG_VISOR * 0.5f + 1.2f), (Fundo + Alto) * 0.5f), FVector(0.016f, 0.024f, (Alto - Fundo + 4.f) / 100.f)));
		for (int32 k = 1; k <= 3; k++)
			Marcas->AddInstance(FTransform(FQuat::Identity, FVector(X + 0.6f, Y - AGUA_LARG_VISOR * 0.5f - 3.f, FMath::Lerp(Fundo, Alto, k * 0.25f)), FVector(0.018f, 0.05f, 0.006f)));
		NivelAgua->AddInstance(FTransform::Identity);
		NivelAr->AddInstance(FTransform::Identity);
		NivelLinha->AddInstance(FTransform::Identity);
		NivelBoia->AddInstance(FTransform::Identity);
	}
	if (MatNivel) MatNivel->SetScalarParameterValue(TEXT("Ondas"), AGUA_ONDAS_REPOUSO);
	OndasNivel = AGUA_ONDAS_REPOUSO;
	DesenharNivel();
}

void AAguaFlor::MontarFonte()
{
	// Chafariz de pedra clara: bacia redonda (anel de blocos com borda), fundo de azulejo azul, coluna,
	// taca transbordando e um jatinho no topo. Agua caindo em loop e som baixinho de agua corrente.
	FonteCentro = AMundoFlor::U(AGUA_FONTE_X, 0.f, AGUA_FONTE_Z);
	UStaticMesh* MalhaCubo = M->MalhaBasica(0);
	UStaticMesh* MalhaCilindro = M->MalhaBasica(1);
	UMaterialInterface* Pedra = M->Cor(TEXT("#d9cfbf"), 0.8f);
	UMaterialInterface* Borda = M->Cor(TEXT("#efe6d6"), 0.7f);
	UMaterialInterface* Azulejo = M->Cor(TEXT("#2c6e86"), 0.3f);
	UInstancedStaticMeshComponent* Paredes = M->Grupo(MalhaCubo, Pedra, TEXT("agua-chafariz"), true, true);
	UInstancedStaticMeshComponent* Bordas = M->Grupo(MalhaCubo, Borda, TEXT("agua-chafariz-borda"), true, true);
	const float RaioMeio = (AGUA_FONTE_RAIO - AGUA_FONTE_PAREDE * 0.5f) * 100.f;
	const float Arco = AGUA_TAU * AGUA_FONTE_RAIO / AGUA_FONTE_SEGMENTOS * 1.1f;   // comprimento de um bloco (m)
	for (int32 i = 0; i < AGUA_FONTE_SEGMENTOS; i++)
	{
		const float Ang = i * AGUA_TAU / AGUA_FONTE_SEGMENTOS;
		const FVector Raio(FMath::Cos(Ang) * RaioMeio, FMath::Sin(Ang) * RaioMeio, 0.f);
		const FRotator Giro(0.f, FMath::RadiansToDegrees(Ang), 0.f);
		Paredes->AddInstance(FTransform(Giro, FonteCentro + Raio + FVector(0.f, 0.f, AGUA_FONTE_ALTURA * 50.f), FVector(AGUA_FONTE_PAREDE, Arco, AGUA_FONTE_ALTURA)));
		Bordas->AddInstance(FTransform(Giro, FonteCentro + Raio + FVector(0.f, 0.f, AGUA_FONTE_ALTURA * 100.f + 2.5f), FVector(AGUA_FONTE_PAREDE + 0.06f, Arco * 1.05f, 0.05f)));
	}
	M->AdicionarDica(Paredes, TEXT("Chafariz"));
	M->AdicionarDica(Bordas, TEXT("Chafariz"));
	const float Dentro = (AGUA_FONTE_RAIO - AGUA_FONTE_PAREDE) * 2.f;   // diametro interno (m)
	M->Grupo(MalhaCilindro, Azulejo, TEXT("agua-chafariz-fundo"), false, false)->AddInstance(FTransform(FQuat::Identity, FonteCentro + FVector(0.f, 0.f, 4.f), FVector(Dentro, Dentro, 0.08f)));
	UMaterialInterface* AguaBacia = MatFonte ? static_cast<UMaterialInterface*>(MatFonte) : M->Filme(TEXT("#2f8296"), 0.62f);
	M->Grupo(MalhaCilindro, AguaBacia, TEXT("agua-chafariz-agua"), false, false)->AddInstance(FTransform(FQuat::Identity, FonteCentro + FVector(0.f, 0.f, AGUA_FONTE_NIVEL), FVector(Dentro + 0.02f, Dentro + 0.02f, 0.006f)));
	// Coluna, taca (cilindro com um cone invertido embaixo) e pinha no topo.
	M->Tubo(FonteCentro + FVector(0.f, 0.f, 8.f), FonteCentro + FVector(0.f, 0.f, 86.f), 0.07f, Pedra);
	M->Grupo(M->MalhaBasica(3), Pedra, TEXT("agua-chafariz-taca"), false, true)->AddInstance(FTransform(FRotator(180.f, 0.f, 0.f), FonteCentro + FVector(0.f, 0.f, AGUA_TACA_TOPO - 15.f), FVector(0.66f, 0.66f, 0.1f)));
	M->Grupo(MalhaCilindro, Pedra, TEXT("agua-chafariz-taca"), false, true)->AddInstance(FTransform(FQuat::Identity, FonteCentro + FVector(0.f, 0.f, AGUA_TACA_TOPO - 5.f), FVector(0.7f, 0.7f, 0.1f)));
	UMaterialInterface* AguaTaca = MatTaca ? static_cast<UMaterialInterface*>(MatTaca) : M->Filme(TEXT("#3a92a6"), 0.55f);
	M->Grupo(MalhaCilindro, AguaTaca, TEXT("agua-chafariz-taca-agua"), false, false)->AddInstance(FTransform(FQuat::Identity, FonteCentro + FVector(0.f, 0.f, AGUA_TACA_TOPO + 0.3f), FVector(0.68f, 0.68f, 0.006f)));
	M->Grupo(M->MalhaBasica(2), Borda, TEXT("agua-chafariz-pinha"), false, true)->AddInstance(FTransform(FQuat::Identity, FonteCentro + FVector(0.f, 0.f, AGUA_TACA_TOPO + 7.f), FVector(0.1f)));
	FonteBico = FonteCentro + FVector(0.f, 0.f, AGUA_TACA_TOPO + 12.5f);
	// Veu d'agua escorrendo da borda da taca ate a bacia (bem transparente, com fios descendo no material).
	UMaterialInterface* AguaVeu = MatVeu ? static_cast<UMaterialInterface*>(MatVeu) : M->Filme(TEXT("#d4eef6"), 0.1f);
	M->Grupo(MalhaCilindro, AguaVeu, TEXT("agua-chafariz-veu"), false, false)->AddInstance(FTransform(FQuat::Identity, FonteCentro + FVector(0.f, 0.f, (30.f + AGUA_TACA_TOPO - 5.f) * 0.5f), FVector(0.72f, 0.72f, (AGUA_TACA_TOPO - 5.f - 30.f) / 100.f)));
	// Quatro vasos floridos nas diagonais (hortensia azul combina com agua).
	const TCHAR* Flores[] = { TEXT("hortensia"), TEXT("begonia"), TEXT("hortensia"), TEXT("amor_perfeito") };
	for (int32 i = 0; i < 4; i++)
	{
		const float Ang = (i + 0.5f) * AGUA_TAU / 4.f;
		const FVector Pos = FonteCentro + FVector(FMath::Cos(Ang) * 105.f, FMath::Sin(Ang) * 105.f, 2.f);
		M->Enfeitar(Flores[i], Pos, FMath::RadiansToDegrees(Ang), 1.f, 700 + i);
	}
	SomFonte = M->Som(TEXT("agua_corrente"), FonteCentro + FVector(0.f, 0.f, 60.f), AGUA_VOLUME_FONTE, AGUA_ALCANCE_FONTE, true);
}

void AAguaFlor::MontarTorneira()
{
	// Torneira de jardim na parede da frente da estufa, mangueira verde enrolada num gancho e uma poca embaixo
	// (o engate pinga de vez em quando).
	const float X = AGUA_TORNEIRA_X, Z = AGUA_TORNEIRA_Z;
	UMaterialInterface* Pvc = M->Cor(TEXT("#ecebe4"), 0.6f);
	UMaterialInterface* Latao = M->Cor(TEXT("#b8914a"), 0.35f, 0.9f);
	UMaterialInterface* Verde = M->Cor(TEXT("#2f9e4f"), 0.55f);
	UMaterialInterface* Vermelho = M->Cor(TEXT("#c0282b"), 0.5f);
	UMaterialInterface* Cinza = M->Cor(TEXT("#777b7a"), 0.5f, 0.6f);
	M->Tubo(AMundoFlor::U(X, 0.f, Z), AMundoFlor::U(X, 0.78f, Z), 0.018f, Pvc);
	M->Caixa(X, 0.8f, Z + 0.03f, 0.05f, 0.06f, 0.09f, Latao, TEXT("Torneira (mangueira de jardim)"));
	M->Caixa(X, 0.85f, Z + 0.04f, 0.07f, 0.015f, 0.02f, Vermelho, TEXT(""), false);
	M->Tubo(AMundoFlor::U(X, 0.8f, Z + 0.07f), AMundoFlor::U(X, 0.73f, Z + 0.1f), 0.009f, Latao);
	TorneiraBico = AMundoFlor::U(X, 0.7f, Z + 0.1f);
	// Rolo de mangueira: tres voltas penduradas no gancho (o topo de cada volta no gancho).
	const float RX = X - 0.75f, Gancho = 1.2f;
	M->Tubo(AMundoFlor::U(RX, Gancho, Z), AMundoFlor::U(RX, Gancho, Z + 0.12f), 0.008f, Cinza);
	for (int32 Volta = 0; Volta < 3; Volta++)
	{
		const float Rv = AGUA_RAIO_ROLO + Volta * 0.01f;
		const float Zv = Z + 0.03f + Volta * 0.025f;
		FVector Ant = AMundoFlor::U(RX, Gancho, Zv);
		for (int32 s = 1; s <= AGUA_SEGMENTOS_ROLO; s++)
		{
			const float A = s * AGUA_TAU / AGUA_SEGMENTOS_ROLO;
			const FVector Prox = AMundoFlor::U(RX + Rv * FMath::Sin(A), Gancho - Rv + Rv * FMath::Cos(A), Zv);
			M->Tubo(Ant, Prox, AGUA_RAIO_MANGUEIRA, Verde);
			Ant = Prox;
		}
	}
	// Trecho solto: do engate da torneira desce ao chao, faz uma barriga e sobe ate o rolo.
	const float Trecho[][3] = {
		{ X, 0.72f, Z + 0.1f }, { X - 0.02f, 0.45f, Z + 0.17f }, { X - 0.08f, 0.12f, Z + 0.22f }, { X - 0.25f, 0.04f, Z + 0.25f },
		{ X - 0.5f, 0.04f, Z + 0.22f }, { X - 0.68f, 0.2f, Z + 0.14f }, { RX, 0.5f, Z + 0.09f }, { RX, Gancho - 2.f * (AGUA_RAIO_ROLO + 0.02f), Z + 0.08f } };
	const int32 NTrecho = static_cast<int32>(UE_ARRAY_COUNT(Trecho));
	for (int32 i = 0; i + 1 < NTrecho; i++)
		M->Tubo(AMundoFlor::U(Trecho[i][0], Trecho[i][1], Trecho[i][2]), AMundoFlor::U(Trecho[i + 1][0], Trecho[i + 1][1], Trecho[i + 1][2]), AGUA_RAIO_MANGUEIRA, Verde);
	// Poca fixa embaixo do engate.
	FVector Poca = AMundoFlor::U(X - 0.05f, 0.f, Z + 0.3f);
	Poca.Z = AGUA_ALTURA_CHAO + 0.2f;
	NovaMancha(Poca, FVector2D(30.f, 24.f), true);
	ProxPingoTorneira = AGUA_INTERVALO_TORNEIRA;
}

void AAguaFlor::MontarSons()
{
	// Sons das maquinas da agua: so tocam durante o pulso (entram e saem com fade). Os de uma vez (rega e gota)
	// ficam num pequeno conjunto reaproveitado, movido para onde a agua cai.
	const FVector Estufa = M->Bicos.Num() > 0 ? CaixaBicos.GetCenter() : M->PosBomba;
	SomAspersorPerto = M->Som(TEXT("agua_aspersor"), Estufa, 0.6f, 1300.f, false);
	SomAspersorGeral = M->Som(TEXT("agua_aspersor"), Estufa, 0.3f, 4500.f, false);
	SomBomba = M->Som(TEXT("agua_bomba"), M->PosBomba, 0.7f, 1800.f, false);
	SomAdutora = M->Som(TEXT("agua_corrente"), Adutora.Num() > 0 ? Adutora[0] : M->PosBomba, 0.28f, 700.f, false);
	if (M->Reservatorios.Num() > 0)
		SomEnchendo = M->Som(TEXT("agua_corrente"), M->Reservatorios[0] - FVector(0.f, 0.f, 20.f), 0.2f, 900.f, false);
	for (int32 i = 0; i < 2; i++)
		if (UAudioComponent* A = M->Som(TEXT("agua_rega"), Estufa, 0.9f, 1500.f, false)) SonsRega.Add(A);
	for (int32 i = 0; i < 3; i++)
		if (UAudioComponent* A = M->Som(TEXT("agua_gota"), Estufa, 0.45f, 900.f, false)) SonsGota.Add(A);
}

// ======================= rega manual =======================

void AAguaFlor::Regar(const FVector& Centro, const FVector& Meia)
{
	if (!M || Regas.Num() == 0) return;
	TempoAtual = GetWorld()->GetTimeSeconds();
	// Vaga: uma rega parada, ou a mais antiga.
	int32 Vaga = 0;
	for (int32 i = 0; i < Regas.Num(); i++)
	{
		if (!Regas[i].bAtiva) { Vaga = i; break; }
		if (Regas[i].T0 < Regas[Vaga].T0) Vaga = i;
	}
	const bool bVaral = Centro.Z >= AGUA_ALTURA_VARAL;
	const bool bBancada = !bVaral && Meia.Z <= AGUA_MEIA_ALTURA_BANCADA;
	const float CentroZ = static_cast<float>(Centro.Z), MeiaZ = static_cast<float>(Meia.Z);
	FAguaRega& R = Regas[Vaga];
	R.Centro = Centro;
	R.Meia = Meia;
	R.T0 = TempoAtual;
	R.bAtiva = true;
	R.bEixoX = Meia.X >= Meia.Y;
	if (bBancada)
	{
		R.Topo = CentroZ + MeiaZ + 20.f;
		R.ChaoAlto = CentroZ - 3.f;
		R.Plataforma = FVector2D(Meia.X * 0.97, Meia.Y * 0.97);
	}
	else if (bVaral)
	{
		R.Topo = CentroZ + MeiaZ + 30.f;
		R.ChaoAlto = CentroZ + 22.f;
		R.Plataforma = FVector2D(Meia.X, AGUA_MEIA_VARAL);
	}
	else
	{
		R.Topo = CentroZ + MeiaZ + 10.f;
		R.ChaoAlto = CentroZ;
		R.Plataforma = FVector2D(Meia.X, Meia.Y);
	}
	// Som do regador, manchas molhadas (tampo e chao em volta) e pingos depois.
	if (SonsRega.Num() > 0)
	{
		UAudioComponent* A = SonsRega[CursorSomRega];
		CursorSomRega = (CursorSomRega + 1) % SonsRega.Num();
		if (A)
		{
			A->SetWorldLocation(Centro + FVector(0.f, 0.f, Meia.Z));
			A->SetPitchMultiplier(FMath::FRandRange(0.93f, 1.07f));
			A->Play();
		}
	}
	if (bBancada) NovaMancha(FVector(Centro.X, Centro.Y, CentroZ - 2.5f), FVector2D(Meia.X * 0.95, Meia.Y * 0.92), false);
	const FVector2D MeiaChao = bBancada ? FVector2D(Meia.X * 1.05, Meia.Y * 1.6) : (bVaral ? FVector2D(Meia.X, AGUA_MEIA_VARAL * 3.f) : FVector2D(Meia.X * 1.1, Meia.Y));
	NovaMancha(FVector(Centro.X, Centro.Y, AGUA_ALTURA_CHAO + 0.3f), MeiaChao, false);
	if (bBancada) NovoPingador(Centro, FVector2D(Meia.X * 0.95, Meia.Y * 0.9), AGUA_ALTURA_BAIXO_BANCADA, AGUA_ALTURA_CHAO);
	else if (bVaral) NovoPingador(Centro, FVector2D(Meia.X, AGUA_MEIA_VARAL), CentroZ + 12.f, AGUA_ALTURA_CHAO);
}

void AAguaFlor::NovaMancha(const FVector& Onde, const FVector2D& MeiaMancha, bool bFixa)
{
	if (!MolhadoRega || Manchas.Num() == 0) return;
	// Mesmo lugar ja molhado: so molha de novo.
	for (FAguaMancha& Ma : Manchas)
		if (Ma.bAtiva && FVector::DistSquared(Ma.Centro, Onde) < 100.0)
		{
			Ma.T0 = TempoAtual;
			Ma.Ultimo = -1.f;
			ProxManchas = 0.f;
			return;
		}
	int32 Vaga = INDEX_NONE;
	for (int32 i = 0; i < Manchas.Num() && Vaga == INDEX_NONE; i++)
		if (!Manchas[i].bAtiva) Vaga = i;
	if (Vaga == INDEX_NONE)
	{
		float MaisVelha = TNumericLimits<float>::Max();
		for (int32 i = 0; i < Manchas.Num(); i++)
			if (!Manchas[i].bPermanente && Manchas[i].T0 < MaisVelha)
			{
				MaisVelha = Manchas[i].T0;
				Vaga = i;
			}
	}
	if (Vaga == INDEX_NONE) return;
	FAguaMancha& Ma = Manchas[Vaga];
	const float EscalaZ = static_cast<float>(Ma.Base.GetScale3D().Z);
	Ma.Base = FTransform(FRotator(0.f, FMath::FRandRange(-6.f, 6.f), 0.f), Onde, FVector(MeiaMancha.X / 50.0, MeiaMancha.Y / 50.0, EscalaZ));
	Ma.Centro = Onde;
	Ma.T0 = TempoAtual;
	Ma.Ultimo = -1.f;
	Ma.bAtiva = true;
	Ma.bPermanente = bFixa;
	MolhadoRega->SetCustomDataValue(Vaga, 0, 0.f, false);
	ProxManchas = 0.f;
}

void AAguaFlor::NovoPingador(const FVector& Onde, const FVector2D& MeiaPingo, float Alto, float Chao)
{
	if (Pingadores.Num() == 0) return;
	int32 Vaga = 0;
	for (int32 i = 0; i < Pingadores.Num(); i++)
	{
		if (Pingadores[i].bAtivo && FVector::DistSquared(Pingadores[i].Centro, Onde) < 100.0) { Vaga = i; break; }
		if (!Pingadores[i].bAtivo) { Vaga = i; break; }
		if (Pingadores[i].T0 < Pingadores[Vaga].T0) Vaga = i;
	}
	FAguaPingador& Pi = Pingadores[Vaga];
	Pi.Centro = Onde;
	Pi.Meia = MeiaPingo;
	Pi.Alto = Alto;
	Pi.Chao = Chao;
	Pi.T0 = TempoAtual;
	Pi.Duracao = AGUA_DURACAO_PINGOS;
	Pi.bAtivo = true;
}

// ======================= por quadro =======================

void AAguaFlor::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M) return;
	const float Passo = FMath::Min(Dt, AGUA_PASSO_MAX);
	TempoAtual = GetWorld()->GetTimeSeconds();
	const APawn* Peao = UGameplayStatics::GetPlayerPawn(this, 0);
	bTemJogador = Peao != nullptr;
	if (Peao) Jogador = Peao->GetActorLocation();
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	PosCamera = Cam ? Cam->GetCameraLocation() : Jogador + FVector(0.f, 0.f, 60.f);

	TickAspersores(Passo);
	TickRegas(Passo);
	TickPingos(Passo);
	TickFonte(Passo);
	AtualizarPool(PoolBicos, Passo);
	AtualizarPool(PoolNevoa, Passo);
	AtualizarPool(PoolRega, Passo);
	AtualizarPool(PoolFonte, Passo);
	AtualizarPool(PoolPingos, Passo);
	TickMolhado(Passo);
	TickReservatorios(Passo);
	TickSons();
	TickBrilho(Passo);
}

void AAguaFlor::EscolherBicos()
{
	// Os bicos mais perto do jogador soltam gotas; um anel maior so nevoa. O resto da estufa fica parado.
	Candidatos.Reset();
	BicosGotas.Reset();
	BicosNevoa.Reset();
	if (!bTemJogador) return;
	const float R2Nevoa = FMath::Square(AGUA_RAIO_NEVOA), R2Gotas = FMath::Square(AGUA_RAIO_GOTAS);
	for (int32 i = 0; i < M->Bicos.Num(); i++)
	{
		const float D2 = static_cast<float>(FVector::DistSquared(M->Bicos[i], Jogador));
		if (D2 < R2Nevoa && M->BicoIrrigando(i)) Candidatos.Emplace(D2, i);   // so jorram os bicos das estufas com a irrigacao ligada
	}
	Candidatos.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
	for (const TPair<float, int32>& Par : Candidatos)
	{
		if (BicosNevoa.Num() >= AGUA_MAX_BICOS_NEVOA) break;
		BicosNevoa.Add(Par.Value);
		if (Par.Key < R2Gotas && BicosGotas.Num() < AGUA_MAX_BICOS_GOTAS) BicosGotas.Add(Par.Value);
	}
}

void AAguaFlor::TickAspersores(float Dt)
{
	// Pulso comecou ou acabou (7h, 11h, 15h ou pelo painel): sons entram/saem e a pressao sobe/desce suave.
	const bool bAgora = M->Irrigando();
	if (bAgora != bPulso)
	{
		bPulso = bAgora;
		AguaLigarSom(SomAspersorPerto, bPulso, 1.2f, 2.f);
		AguaLigarSom(SomAspersorGeral, bPulso, 1.5f, 2.f);
		AguaLigarSom(SomBomba, bPulso, 0.6f, 1.2f);
		AguaLigarSom(SomAdutora, bPulso, 1.f, 1.5f);
		ProxBicos = 0.f;
	}
	ForcaPulso = FMath::Clamp(ForcaPulso + (bPulso ? Dt / AGUA_SUBIDA_PULSO : -Dt / AGUA_DESCIDA_PULSO), 0.f, 1.f);
	if (M->Bicos.Num() == 0) return;
	// A lista de bicos perto vale tambem para os pingos depois do pulso.
	if (ForcaPulso > 0.f || Umidade > AGUA_UMIDADE_PINGA)
	{
		ProxBicos -= Dt;
		if (ProxBicos <= 0.f)
		{
			EscolherBicos();
			ProxBicos = AGUA_INTERVALO_BICOS;
		}
	}
	if (ForcaPulso <= 0.f) return;
	GiroBicos = FMath::Fmod(GiroBicos + Dt * AGUA_GIRO_BICO, AGUA_TAU);

	// Gotas: bracos de agua girando em leque (rotor do microaspersor) que freiam no ar e caem como garoa.
	if (BicosGotas.Num() > 0)
	{
		const float Teto = static_cast<float>(AGUA_POOL_BICOS) / (static_cast<float>(BicosGotas.Num()) * AGUA_VIDA_GOTA_MEDIA);
		const float Taxa = FMath::Min(AGUA_GOTAS_POR_BICO, Teto) * ForcaPulso;
		const float Pressao = 0.55f + 0.45f * ForcaPulso;
		for (int32 Idx : BicosGotas)
		{
			const FVector& B = M->Bicos[Idx];
			const int32 Qtd = FMath::FloorToInt(Taxa * Dt + FMath::FRand());
			for (int32 k = 0; k < Qtd; k++)
			{
				FAguaGota* G = AguaSoltar(PoolBicos);
				if (!G) break;
				const float Ang = GiroBicos + Idx * 1.7f + FMath::RandHelper(AGUA_BRACOS_BICO) * (AGUA_TAU / AGUA_BRACOS_BICO) + FMath::FRandRange(-0.22f, 0.22f);
				const float Vh = FMath::FRandRange(110.f, 320.f) * Pressao;
				G->P = B + FVector(0.f, 0.f, -2.f);
				G->V = FVector(FMath::Cos(Ang) * Vh, FMath::Sin(Ang) * Vh, FMath::FRandRange(-60.f, 20.f));
				G->Vida = G->VidaMax = AGUA_VIDA_GOTA_MAX;
				G->Tam = FMath::FRandRange(0.6f, 1.1f);
				G->Arrasto = AGUA_ARRASTO_GAROA * FMath::FRandRange(0.8f, 1.3f);
				G->Ref = FVector2D(B.X, B.Y);
				G->Meia = FVector2D(AGUA_MEIA_BANCADA_X, AGUA_MEIA_BANCADA_Y);
				G->ChaoAlto = TopoBico.IsValidIndex(Idx) ? TopoBico[Idx] : AGUA_ALTURA_BANCADA;
				G->ChaoBaixo = AGUA_ALTURA_CHAO;
			}
		}
	}
	// Nevoa: flocos grandes e quase transparentes que descem devagar embaixo de cada bico.
	if (BicosNevoa.Num() > 0)
	{
		const float Teto = static_cast<float>(AGUA_POOL_NEVOA) / (static_cast<float>(BicosNevoa.Num()) * AGUA_VIDA_NEVOA_MEDIA);
		const float Taxa = FMath::Min(AGUA_NEVOA_POR_BICO, Teto) * ForcaPulso;
		for (int32 Idx : BicosNevoa)
		{
			const FVector& B = M->Bicos[Idx];
			const int32 Qtd = FMath::FloorToInt(Taxa * Dt + FMath::FRand());
			for (int32 k = 0; k < Qtd; k++)
			{
				FAguaGota* G = AguaSoltar(PoolNevoa);
				if (!G) break;
				G->P = B + FVector(FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(-25.f, 25.f), -FMath::FRandRange(5.f, 35.f));
				G->V = FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), -FMath::FRandRange(10.f, 40.f));
				G->Vida = G->VidaMax = FMath::FRandRange(1.6f, 2.8f);
				G->Tam = FMath::FRandRange(30.f, 60.f);
				G->Arrasto = 1.2f;
			}
		}
	}
}

void AAguaFlor::TickRegas(float Dt)
{
	// Chuveiro do regador: a "rosa" varre o modulo de ponta a ponta em ~1,5 s, balancando de lado.
	for (FAguaRega& R : Regas)
	{
		if (!R.bAtiva) continue;
		const float U01 = (TempoAtual - R.T0) / AGUA_DURACAO_REGA;
		if (U01 >= 1.f)
		{
			R.bAtiva = false;
			continue;
		}
		const float Ida = FMath::Lerp(-0.85f, 0.85f, U01);
		const float Lado = FMath::Sin(U01 * UE_PI * 3.f) * 0.3f;
		const FVector Desvio = R.bEixoX ? FVector(Ida * R.Meia.X, Lado * R.Meia.Y, 0.f) : FVector(Lado * R.Meia.X, Ida * R.Meia.Y, 0.f);
		const FVector Rosa(R.Centro.X + Desvio.X, R.Centro.Y + Desvio.Y, R.Topo);
		const float Envelope = FMath::Clamp(U01 * 8.f, 0.f, 1.f) * FMath::Clamp((1.f - U01) * 6.f, 0.f, 1.f);
		const int32 Qtd = FMath::FloorToInt(AGUA_GOTAS_REGA * Envelope * Dt + FMath::FRand());
		for (int32 k = 0; k < Qtd; k++)
		{
			FAguaGota* G = AguaSoltar(PoolRega);
			if (!G) break;
			G->P = Rosa + FVector(FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f), 0.f);
			G->V = FVector(FMath::FRandRange(-55.f, 55.f), FMath::FRandRange(-55.f, 55.f), -FMath::FRandRange(70.f, 160.f));
			G->Vida = G->VidaMax = 2.5f;
			G->Tam = FMath::FRandRange(0.9f, 1.5f);
			G->Arrasto = AGUA_ARRASTO_REGA;
			G->Ref = FVector2D(R.Centro.X, R.Centro.Y);
			G->Meia = R.Plataforma;
			G->ChaoAlto = R.ChaoAlto;
			G->ChaoBaixo = AGUA_ALTURA_CHAO;
			G->bRespinga = true;
		}
	}
}

void AAguaFlor::TickPingos(float Dt)
{
	if (!bTemJogador) return;
	// Modulos recem regados pingam cada vez menos ate secar.
	const double R2 = FMath::Square(static_cast<double>(AGUA_RAIO_PINGOS));
	for (FAguaPingador& Pi : Pingadores)
	{
		if (!Pi.bAtivo) continue;
		const float Idade = TempoAtual - Pi.T0;
		if (Idade > Pi.Duracao)
		{
			Pi.bAtivo = false;
			continue;
		}
		if (FVector::DistSquared(Pi.Centro, Jogador) > R2) continue;
		const int32 Qtd = FMath::FloorToInt(AGUA_PINGOS_REGA * (1.f - Idade / Pi.Duracao) * Dt + FMath::FRand());
		const float MX = static_cast<float>(Pi.Meia.X), MY = static_cast<float>(Pi.Meia.Y);
		for (int32 k = 0; k < Qtd; k++)
			AguaPingar(PoolPingos, FVector(Pi.Centro.X + FMath::FRandRange(-MX, MX), Pi.Centro.Y + FMath::FRandRange(-MY, MY), Pi.Alto), Pi.Chao);
	}
	// Estufa encharcada depois do pulso: pinga embaixo das bancadas perto do jogador.
	if (Umidade > AGUA_UMIDADE_PINGA && ForcaPulso <= 0.f && BicosGotas.Num() > 0)
	{
		const int32 Qtd = FMath::FloorToInt(AGUA_PINGOS_ESTUFA * Umidade * Dt + FMath::FRand());
		for (int32 k = 0; k < Qtd; k++)
		{
			const FVector& B = M->Bicos[BicosGotas[FMath::RandHelper(BicosGotas.Num())]];
			AguaPingar(PoolPingos, FVector(B.X + FMath::FRandRange(-140.f, 140.f), B.Y + FMath::FRandRange(-50.f, 50.f), AGUA_ALTURA_BAIXO_BANCADA), AGUA_ALTURA_CHAO);
		}
	}
	// Engate da mangueira pingando de vez em quando.
	ProxPingoTorneira -= Dt;
	if (ProxPingoTorneira <= 0.f)
	{
		ProxPingoTorneira = AGUA_INTERVALO_TORNEIRA * FMath::FRandRange(0.7f, 1.3f);
		if (FVector::DistSquared(TorneiraBico, Jogador) < FMath::Square(static_cast<double>(AGUA_RAIO_TORNEIRA)))
			AguaPingar(PoolPingos, TorneiraBico, AGUA_ALTURA_CHAO + 2.f);
	}
}

void AAguaFlor::TickFonte(float Dt)
{
	// Longe do chafariz nao solta nada: as gotas que estao no ar terminam e o conjunto para de atualizar.
	if (!bTemJogador || FVector::DistSquared(FonteCentro, Jogador) > FMath::Square(static_cast<double>(AGUA_RAIO_FONTE))) return;
	const float TacaZ = static_cast<float>(FonteCentro.Z) + AGUA_TACA_TOPO + 0.6f;
	const float BaciaZ = static_cast<float>(FonteCentro.Z) + AGUA_FONTE_NIVEL + 0.6f;
	const FVector2D Eixo(FonteCentro.X, FonteCentro.Y);
	// Jatinho da pinha: sobe ~30 cm e cai na taca (o que escapa cai na bacia).
	int32 Qtd = FMath::FloorToInt(AGUA_JATO_POR_S * Dt + FMath::FRand());
	for (int32 k = 0; k < Qtd; k++)
	{
		FAguaGota* G = AguaSoltar(PoolFonte);
		if (!G) break;
		const float Ang = FMath::FRand() * AGUA_TAU;
		const float Vh = FMath::FRandRange(8.f, 34.f);
		G->P = FonteBico + FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f);
		G->V = FVector(FMath::Cos(Ang) * Vh, FMath::Sin(Ang) * Vh, FMath::FRandRange(230.f, 275.f));
		G->Vida = G->VidaMax = 2.f;
		G->Tam = FMath::FRandRange(0.8f, 1.3f);
		G->Arrasto = 0.45f;
		G->bCirculo = true;
		G->Ref = Eixo;
		G->Meia = FVector2D(AGUA_TACA_RAIO, 0.f);
		G->ChaoAlto = TacaZ;
		G->ChaoBaixo = BaciaZ;
		G->bRespinga = true;
	}
	// Agua transbordando pela borda da taca em volta toda, caindo na bacia.
	Qtd = FMath::FloorToInt(AGUA_BORDA_POR_S * Dt + FMath::FRand());
	for (int32 k = 0; k < Qtd; k++)
	{
		FAguaGota* G = AguaSoltar(PoolFonte);
		if (!G) break;
		const float Ang = FMath::FRand() * AGUA_TAU;
		const float Vr = FMath::FRandRange(15.f, 38.f);
		const FVector Fora(FMath::Cos(Ang), FMath::Sin(Ang), 0.f);
		G->P = FonteCentro + Fora * (AGUA_TACA_RAIO + 1.5f) + FVector(0.f, 0.f, AGUA_TACA_TOPO - 1.f);
		G->V = Fora * Vr - FVector(0.f, 0.f, FMath::FRandRange(0.f, 15.f));
		G->Vida = G->VidaMax = 2.f;
		G->Tam = FMath::FRandRange(0.9f, 1.4f);
		G->Arrasto = 0.5f;
		G->ChaoBaixo = BaciaZ;
		G->bRespinga = true;
	}
}

void AAguaFlor::AtualizarPool(FAguaPool& Pool, float Dt)
{
	// Nada no ar: nem mexe no ISM (fica escondido).
	if (!Pool.Ism || (Pool.Vivas <= 0 && Pool.Soltas <= 0)) return;
	Pool.Soltas = 0;
	int32 NVivas = 0;
	const FVector Queda(0.f, 0.f, -AGUA_GRAVIDADE);
	const FVector QuedaNevoa(0.f, 0.f, -AGUA_QUEDA_NEVOA);
	for (int32 i = 0; i < Pool.Gotas.Num(); i++)
	{
		FAguaGota& G = Pool.Gotas[i];
		if (G.Vida <= 0.f) continue;   // vaga livre: a instancia ja esta escondida
		G.Vida -= Dt;
		if (Pool.bNevoa) G.V += (QuedaNevoa - G.V) * FMath::Min(1.f, G.Arrasto * Dt);
		else G.V += (Queda - G.V * G.Arrasto) * Dt;
		G.P += G.V * Dt;
		// Bateu na plataforma (bancada, taca) ou no chao/espelho d'agua: some e talvez respingue/pingue.
		if (!Pool.bNevoa && G.Vida > 0.f && G.V.Z < 0.f)
		{
			const double DX = G.P.X - G.Ref.X, DY = G.P.Y - G.Ref.Y;
			const bool bDentro = G.bCirculo ? (DX * DX + DY * DY <= G.Meia.X * G.Meia.X)
				: (FMath::Abs(DX) <= G.Meia.X && FMath::Abs(DY) <= G.Meia.Y);
			const float Chao = bDentro ? G.ChaoAlto : G.ChaoBaixo;
			if (G.P.Z <= Chao)
			{
				const FVector Impacto(G.P.X, G.P.Y, Chao);
				const float TamGota = G.Tam;
				const bool bRespingo = G.bRespinga, bToca = G.bSom;
				G.Vida = 0.f;
				Pool.Buffer[i] = FTransform(FQuat::Identity, Impacto, FVector(AGUA_ESCALA_OCULTA));
				// Respingos podem reusar esta mesma vaga: por isso a gota ja foi apagada antes.
				if (bRespingo && FMath::FRand() < AGUA_CHANCE_RESPINGO) AguaRespingar(Pool, Impacto, TamGota);
				if (bToca) TocarGota(Impacto);
				continue;
			}
		}
		if (G.Vida <= 0.f)
		{
			Pool.Buffer[i] = FTransform(FQuat::Identity, G.P, FVector(AGUA_ESCALA_OCULTA));
			if (Pool.bNevoa) Pool.Ism->SetCustomDataValue(i, 0, 0.f, false);
			continue;
		}
		NVivas++;
		const FVector ParaCamera = PosCamera - G.P;
		if (Pool.bNevoa)
		{
			// Floco virado para a camera: aparece, cresce enquanto desce e se desfaz.
			const float T = 1.f - G.Vida / G.VidaMax;
			const float Alfa = T < AGUA_NEVOA_SOBE ? T / AGUA_NEVOA_SOBE : (1.f - T) / (1.f - AGUA_NEVOA_SOBE);
			const float D = G.Tam * (0.55f + 0.9f * T) / 100.f;
			Pool.Buffer[i] = FTransform(FRotationMatrix::MakeFromZ(ParaCamera).ToQuat(), G.P, FVector(D));
			Pool.Ism->SetCustomDataValue(i, 0, Alfa, false);
		}
		else
		{
			// Gota alinhada com a velocidade e virada para a camera: esticada quando cai rapido (fio de chuva).
			const float Vel = static_cast<float>(G.V.Size());
			const FVector Dir = Vel > 1.f ? G.V / Vel : FVector(0.f, 0.f, -1.f);
			const float Fim = FMath::Min(1.f, G.Vida / AGUA_ENCOLHE);
			const float Comp = G.Tam * (1.4f + FMath::Min(Vel * 0.012f, 4.5f)) * Fim;
			Pool.Buffer[i] = FTransform(FRotationMatrix::MakeFromXZ(Dir, ParaCamera).ToQuat(), G.P, FVector(Comp / 100.f, G.Tam * Fim / 100.f, 1.f));
		}
	}
	Pool.Vivas = NVivas + Pool.Soltas;
	Pool.Soltas = 0;
	Pool.Ism->BatchUpdateInstancesTransforms(0, Pool.Buffer, false, true, true);
	const bool bVer = NVivas > 0;
	if (bVer != Pool.bVisivel)
	{
		Pool.bVisivel = bVer;
		Pool.Ism->SetVisibility(bVer);
	}
}

void AAguaFlor::TocarGota(const FVector& Onde)
{
	// "Plic" de uma gota perto do jogador, sem encavalar (intervalo aleatorio entre um e outro).
	if (!bTemJogador || SonsGota.Num() == 0 || TempoAtual < ProxSomGota) return;
	if (FVector::DistSquared(Onde, Jogador) > FMath::Square(static_cast<double>(AGUA_RAIO_SOM_GOTA))) return;
	ProxSomGota = TempoAtual + FMath::FRandRange(0.3f, 1.1f);
	UAudioComponent* A = SonsGota[CursorSomGota];
	CursorSomGota = (CursorSomGota + 1) % SonsGota.Num();
	if (!A) return;
	A->SetWorldLocation(Onde);
	A->SetPitchMultiplier(FMath::FRandRange(0.8f, 1.35f));
	A->Play();
}

void AAguaFlor::TickMolhado(float Dt)
{
	// Estufa: molha durante o pulso e seca devagar (um parametro para todas as manchas).
	if (ForcaPulso > 0.5f) Umidade = FMath::Min(1.f, Umidade + Dt / AGUA_MOLHAR);
	else Umidade = FMath::Max(0.f, Umidade - Dt / AGUA_SECAGEM);
	const bool bVer = Umidade > AGUA_UMIDADE_MIN;
	if (MolhadoEstufa && bVer != bMolhadoVisivel)
	{
		bMolhadoVisivel = bVer;
		MolhadoEstufa->SetVisibility(bVer);
	}
	if (bVer && MatMolhadoEstufa)
	{
		MatMolhadoEstufa->SetScalarParameterValue(TEXT("Umidade"), Umidade);
		if (!bMolhadoProprio) MatMolhadoEstufa->SetScalarParameterValue(TEXT("Opacidade"), AGUA_OPACIDADE_MOLHADO * Umidade);
	}
	// Regador: cada mancha molha rapido, fica encharcada uns segundos e seca encolhendo pelas bordas.
	ProxManchas -= Dt;
	if (ProxManchas > 0.f || !MolhadoRega) return;
	ProxManchas = AGUA_INTERVALO_MANCHAS;
	bool bAlguma = false, bMudou = false;
	for (int32 i = 0; i < Manchas.Num(); i++)
	{
		FAguaMancha& Ma = Manchas[i];
		if (!Ma.bAtiva) continue;
		const float Idade = TempoAtual - Ma.T0;
		if (!Ma.bPermanente && Idade > AGUA_PLENO_REGA + AGUA_SECAGEM_REGA)
		{
			Ma.bAtiva = false;
			MolhadoRega->UpdateInstanceTransform(i, FTransform(FQuat::Identity, Ma.Centro, FVector(AGUA_ESCALA_OCULTA)), false, false, true);
			bMudou = true;
			continue;
		}
		bAlguma = true;
		const float Molhada = Ma.bPermanente ? 1.f
			: FMath::Clamp(Idade / AGUA_MOLHAR_REGA, 0.f, 1.f) * FMath::Clamp(1.f - (Idade - AGUA_PLENO_REGA) / AGUA_SECAGEM_REGA, 0.f, 1.f);
		if (FMath::Abs(Molhada - Ma.Ultimo) < 0.005f) continue;
		Ma.Ultimo = Molhada;
		const float Encolhe = 0.65f + 0.35f * Molhada;
		FTransform T = Ma.Base;
		T.SetScale3D(Ma.Base.GetScale3D() * FVector(Encolhe, Encolhe, 1.f));
		MolhadoRega->UpdateInstanceTransform(i, T, false, false, true);
		MolhadoRega->SetCustomDataValue(i, 0, Molhada, false);
		bMudou = true;
	}
	if (bMudou) MolhadoRega->MarkRenderStateDirty();
	if (bAlguma != bManchasVisiveis)
	{
		bManchasVisiveis = bAlguma;
		MolhadoRega->SetVisibility(bAlguma);
	}
}

void AAguaFlor::TickReservatorios(float Dt)
{
	if (M->Reservatorios.Num() == 0 || !NivelAgua) return;
	// A bomba puxa agua no pulso; depois a boia repoe devagar (som de agua entrando na caixa).
	if (bPulso) Nivel = FMath::Max(AGUA_NIVEL_MIN, Nivel - AGUA_CONSUMO_PULSO * Dt);
	else Nivel = FMath::Min(AGUA_NIVEL_CHEIO, Nivel + AGUA_REPOSICAO * Dt);
	const bool bEnche = !bPulso && Nivel < AGUA_NIVEL_CHEIO - 0.002f;
	if (bEnche != bEnchendo)
	{
		bEnchendo = bEnche;
		AguaLigarSom(SomEnchendo, bEnchendo, 1.f, 2.5f);
	}
	const float Ondas = AGUA_ONDAS_REPOUSO + AGUA_ONDAS_BOMBA * ForcaPulso;
	if (MatNivel && FMath::Abs(Ondas - OndasNivel) > 0.005f)
	{
		OndasNivel = Ondas;
		MatNivel->SetScalarParameterValue(TEXT("Ondas"), Ondas);
	}
	if (!bTemJogador || FVector::DistSquared(M->Reservatorios[0], Jogador) > FMath::Square(static_cast<double>(AGUA_RAIO_CAIXAS))) return;
	if (ForcaPulso <= 0.f && FMath::Abs(Nivel - NivelDesenhado) < 0.0005f) return;
	DesenharNivel();
}

void AAguaFlor::DesenharNivel()
{
	if (!NivelAgua || !NivelAr || !NivelLinha || !NivelBoia) return;
	NivelDesenhado = Nivel;
	for (int32 i = 0; i < M->Reservatorios.Num(); i++)
	{
		const FVector& Topo = M->Reservatorios[i];
		// Com a bomba ligada a linha d'agua balanca um pouco (cada caixa numa fase).
		const float Onda = ForcaPulso * AGUA_ONDA_VISOR * FMath::Sin(TempoAtual * 15.f + i * 2.1f);
		const float X = static_cast<float>(Topo.X) + AGUA_RAIO_CAIXA + 0.8f;
		const float Y = static_cast<float>(Topo.Y);
		const float Fundo = static_cast<float>(Topo.Z) - AGUA_ALTURA_CAIXA + AGUA_MARGEM_VISOR;
		const float Alto = static_cast<float>(Topo.Z) - AGUA_MARGEM_VISOR;
		const float Linha = FMath::Lerp(Fundo, Alto, Nivel) + Onda;
		NivelAgua->UpdateInstanceTransform(i, FTransform(FQuat::Identity, FVector(X, Y, (Fundo + Linha) * 0.5f), FVector(0.012f, AGUA_LARG_VISOR / 100.f, (Linha - Fundo) / 100.f)), false, false, true);
		NivelAr->UpdateInstanceTransform(i, FTransform(FQuat::Identity, FVector(X, Y, (Linha + Alto) * 0.5f), FVector(0.01f, AGUA_LARG_VISOR / 100.f, (Alto - Linha) / 100.f)), false, false, true);
		NivelLinha->UpdateInstanceTransform(i, FTransform(FQuat::Identity, FVector(X + 0.4f, Y, Linha), FVector(0.014f, (AGUA_LARG_VISOR + 1.f) / 100.f, 0.008f)), false, false, true);
		NivelBoia->UpdateInstanceTransform(i, FTransform(FQuat::Identity, FVector(X + 2.5f, Y, Linha), FVector(0.07f)), false, false, true);
	}
	NivelAgua->MarkRenderStateDirty();
	NivelAr->MarkRenderStateDirty();
	NivelLinha->MarkRenderStateDirty();
	NivelBoia->MarkRenderStateDirty();
}

void AAguaFlor::TickSons()
{
	// Durante o pulso o som dos bicos acompanha o jogador por cima da estufa (preso dentro dela), e o da
	// adutora vai para o ponto do cano mais perto dele.
	if (!bTemJogador || ForcaPulso <= 0.f) return;
	if (SomAspersorPerto && M->Bicos.Num() > 0)
		SomAspersorPerto->SetWorldLocation(FVector(FMath::Clamp(Jogador.X, CaixaBicos.Min.X, CaixaBicos.Max.X),
			FMath::Clamp(Jogador.Y, CaixaBicos.Min.Y, CaixaBicos.Max.Y), CaixaBicos.Max.Z));
	if (SomAdutora && Adutora.Num() > 1)
	{
		FVector Melhor = Adutora[0];
		double MelhorD2 = TNumericLimits<double>::Max();
		for (int32 i = 0; i + 1 < Adutora.Num(); i += 2)
		{
			const FVector Q = FMath::ClosestPointOnSegment(Jogador, Adutora[i], Adutora[i + 1]);
			const double D2 = FVector::DistSquared(Q, Jogador);
			if (D2 < MelhorD2)
			{
				MelhorD2 = D2;
				Melhor = Q;
			}
		}
		SomAdutora->SetWorldLocation(Melhor);
	}
}

void AAguaFlor::TickBrilho(float Dt)
{
	// De noite as gotas brilham menos (o brilho e uma luz propria fraca para a agua nao sumir na sombra).
	ProxBrilho -= Dt;
	if (ProxBrilho > 0.f) return;
	ProxBrilho = 2.f;
	const float Dia = FMath::Clamp(FMath::Sin((M->HoraDoDia() - 6.f) / 12.f * UE_PI), 0.f, 1.f);
	if (MatGota) MatGota->SetScalarParameterValue(TEXT("Brilho"), FMath::Lerp(0.06f, 0.35f, Dia));
	if (MatNevoa) MatNevoa->SetScalarParameterValue(TEXT("Brilho"), FMath::Lerp(0.05f, 0.25f, Dia));
}
