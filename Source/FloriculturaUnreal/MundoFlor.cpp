#include "MundoFlor.h"
#include "JogadorFP.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Loja.h"
#include "Paisagem.h"
#include "Agua.h"
#include "Estufas.h"
#include "Encanamentos.h"
#include "Doca.h"
#include "Animais.h"
#include "Buques.h"
#include "IluminacaoExterna.h"
#include "Banheiro.h"
#include "EncaixePlanta.h"

namespace
{
	// Mesmas medidas da estufa da Unity.


	FLinearColor Hex(const FString& H)
	{
		FColor C = FColor::FromHex(H);
		return FLinearColor::FromSRGBColor(C);
	}
}

AMundoFlor::AMundoFlor()
{
	PrimaryActorTick.bCanEverTick = true;
	Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	// Raiz estatica: os grupos instanciados sao estaticos e nao podem pendurar numa raiz movel.
	Raiz->SetMobility(EComponentMobility::Static);
	RootComponent = Raiz;
}

// ======================= materiais =======================

UMaterialInterface* AMundoFlor::CorL(const FLinearColor& C, float Rug, float Metal)
{
	const FString K = FString::Printf(TEXT("cor|%s|%.2f|%.2f"), *C.ToString(), Rug, Metal);
	if (UMaterialInterface** M = CacheMat.Find(K)) return *M;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(MCor, this);
	D->SetVectorParameterValue(TEXT("Cor"), C);
	D->SetScalarParameterValue(TEXT("Rugosidade"), Rug);
	D->SetScalarParameterValue(TEXT("Metalico"), Metal);
	// Parametro do material basico da engine (caso o M_Cor ainda nao exista).
	D->SetVectorParameterValue(TEXT("Color"), C);
	Materiais.Add(D);
	CacheMat.Add(K, D);
	return D;
}

UMaterialInterface* AMundoFlor::Cor(const FString& H, float Rug, float Metal) { return CorL(Hex(H), Rug, Metal); }

FLinearColor AMundoFlor::HexCor(const FString& H) { return Hex(H); }

UMaterialInterface* AMundoFlor::Chao(const FString& Textura, float Escala, const FLinearColor& Tinta)
{
	const FString K = FString::Printf(TEXT("chao|%s|%.2f|%s"), *Textura, Escala, *Tinta.ToString());
	if (UMaterialInterface** M = CacheMat.Find(K)) return *M;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(MChao ? MChao : MCor, this);
	if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Floricultura/Texturas/%s.%s"), *Textura, *Textura)))
		D->SetTextureParameterValue(TEXT("Textura"), T);
	D->SetScalarParameterValue(TEXT("Escala"), Escala * 100.f);
	D->SetVectorParameterValue(TEXT("Cor"), Tinta);
	D->SetVectorParameterValue(TEXT("Color"), Tinta);
	Materiais.Add(D);
	CacheMat.Add(K, D);
	return D;
}

UMaterialInterface* AMundoFlor::Filme(const FString& H, float Opacidade)
{
	const FString K = FString::Printf(TEXT("filme|%s|%.2f"), *H, Opacidade);
	if (UMaterialInterface** M = CacheMat.Find(K)) return *M;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(MFilme ? MFilme : MCor, this);
	D->SetVectorParameterValue(TEXT("Cor"), Hex(H));
	D->SetVectorParameterValue(TEXT("Color"), Hex(H));
	D->SetScalarParameterValue(TEXT("Opacidade"), Opacidade);
	Materiais.Add(D);
	CacheMat.Add(K, D);
	return D;
}

UMaterialInterface* AMundoFlor::Emissivo(const FString& H, float Forca)
{
	const FString K = FString::Printf(TEXT("emi|%s|%.2f"), *H, Forca);
	if (UMaterialInterface** M = CacheMat.Find(K)) return *M;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(MEmissivo ? MEmissivo : MCor, this);
	D->SetVectorParameterValue(TEXT("Cor"), Hex(H));
	D->SetVectorParameterValue(TEXT("Color"), Hex(H));
	D->SetScalarParameterValue(TEXT("Forca"), Forca);
	Materiais.Add(D);
	CacheMat.Add(K, D);
	return D;
}

// ======================= utilitarios =======================

UInstancedStaticMeshComponent* AMundoFlor::Grupo(UStaticMesh* Malha, UMaterialInterface* Mat, const FString& Chave, bool bColisao, bool bSombra, bool bHier)
{
	const FString K = Chave + TEXT("|") + (Malha ? Malha->GetName() : TEXT("")) + TEXT("|") + FString::Printf(TEXT("%p"), Mat);
	if (UInstancedStaticMeshComponent** G = Grupos.Find(K)) return *G;
	UInstancedStaticMeshComponent* G = bHier ? NewObject<UHierarchicalInstancedStaticMeshComponent>(this) : NewObject<UInstancedStaticMeshComponent>(this);
	G->SetupAttachment(Raiz);
	G->SetMobility(EComponentMobility::Static);
	G->SetStaticMesh(Malha);
	if (Mat) G->SetMaterial(0, Mat);
	G->SetCollisionEnabled(bColisao ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	G->SetCastShadow(bSombra);
	if (bHier)
	{
		// Plantas balancam com o vento (WPO no material): longe a 30 m param, e a sombra virtual fica em cache
		// como se fossem rigidas, para milhares de vasos nao invalidarem as sombras a cada quadro.
		G->WorldPositionOffsetDisableDistance = 3000;
		G->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Rigid;
	}
	G->RegisterComponent();
	Grupos.Add(K, G);
	return G;
}

void AMundoFlor::Caixa(float CX, float CY, float CZ, float SX, float SY, float SZ, UMaterialInterface* Mat, const FString& Dica, bool bColisao)
{
	UInstancedStaticMeshComponent* G = Grupo(Cubo, Mat, Dica.IsEmpty() ? TEXT("caixa") : TEXT("caixa:") + Dica, bColisao);
	G->AddInstance(FTransform(FRotator::ZeroRotator, U(CX, CY, CZ), UT(SX, SY, SZ)));
	if (!Dica.IsEmpty()) Dicas.Add(G, Dica);
}

void AMundoFlor::Tubo(const FVector& A, const FVector& B, float Raio, UMaterialInterface* Mat, bool bColisao)
{
	const FVector D = B - A;
	const float L = D.Size();
	if (L < 1.f) return;
	const FRotator R = FRotationMatrix::MakeFromZ(D / L).Rotator();
	const float S = Raio * 2.f;   // cilindro basico: 1 m de diametro
	Grupo(Cilindro, Mat, TEXT("tubo"), bColisao)->AddInstance(FTransform(R, (A + B) * 0.5f, FVector(S, S, L / 100.f)));
}

void AMundoFlor::Piso(float CX, float CZ, float W, float D, UMaterialInterface* Mat, float Y, bool bColisao)
{
	Grupo(Plano, Mat, TEXT("piso"), bColisao, false)->AddInstance(FTransform(FRotator::ZeroRotator, U(CX, Y, CZ), FVector(D, W, 1.f)));
}

void AMundoFlor::Texto(const FString& T, const FVector& Pos, float Yaw, float Tamanho, const FColor& C)
{
	UTextRenderComponent* R = NewObject<UTextRenderComponent>(this);
	R->SetupAttachment(Raiz);
	R->SetText(FText::FromString(T));
	R->SetWorldSize(Tamanho);
	R->SetHorizontalAlignment(EHTA_Center);
	R->SetVerticalAlignment(EVRTA_TextCenter);
	R->SetTextRenderColor(C);
	R->SetRelativeLocationAndRotation(Pos, FRotator(0.f, Yaw, 0.f));
	R->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	R->RegisterComponent();
}

void AMundoFlor::Luz(const FVector& Pos, float Intensidade, float Raio, const FLinearColor& C)
{
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(Raiz);
	L->SetMobility(EComponentMobility::Movable);
	L->SetRelativeLocation(Pos);
	L->SetIntensity(Intensidade);
	L->SetAttenuationRadius(Raio);
	L->SetLightColor(C);
	L->SetCastShadows(false);
	L->RegisterComponent();
}

UProceduralMeshComponent* AMundoFlor::Procedural(const TArray<FVector>& V, const TArray<int32>& T, const TArray<FVector>& N, UMaterialInterface* Mat, bool bColisao, bool bSombra)
{
	UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(this);
	P->SetupAttachment(Raiz);
	TArray<FVector2D> UV;
	UV.SetNum(V.Num());
	for (int32 i = 0; i < V.Num(); i++) UV[i] = FVector2D(V[i].X / 200.f, V[i].Y / 200.f);
	TArray<FLinearColor> C;
	TArray<FProcMeshTangent> Tg;
	P->CreateMeshSection_LinearColor(0, V, T, N, UV, C, Tg, bColisao);
	P->SetMaterial(0, Mat);
	P->SetCastShadow(bSombra);
	P->SetCollisionEnabled(bColisao ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	P->RegisterComponent();
	return P;
}

UStaticMesh* AMundoFlor::MalhaPlanta(const FString& Nome)
{
	// Variante _b nao existe para folhagens: carrega em silencio e o chamador cai para a _a.
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Floricultura/Plantas/%s.%s"), *Nome, *Nome), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

int32 AMundoFlor::NovoModulo(const FString& Nome, const FVector& Centro, const FVector& Meia, bool bVitrine)
{
	FModulo M;
	M.Nome = Nome;
	M.Centro = Centro;
	M.Meia = Meia * 100.f;   // chega em metros (UT), a mira trabalha em centimetros
	M.bVitrine = bVitrine;
	return Modulos.Add(M);
}

void AMundoFlor::Plantar(const FString& Especie, const FVector& Pos, float Yaw, float Escala, int32 Modulo)
{
	// So registra o lugar: os vasos nascem em IniciarJogo (do save ou do estado inicial).
	FSlot S;
	S.Pos = Pos;
	S.Yaw = Yaw;
	S.Escala = Escala;
	S.Modulo = Modulo;
	S.EspPadrao = FMath::Max(0, IndiceEspecie(Especie));
	const int32 Id = Slots.Add(S);
	if (Modulos.IsValidIndex(Modulo)) Modulos[Modulo].Slots.Add(Id);
}

UStaticMesh* AMundoFlor::MalhaBasica(int32 Qual) const
{
	switch (Qual)
	{
	case 0: return Cubo;
	case 1: return Cilindro;
	case 3: return Cone;
	case 4: return Plano;
	default: return Esfera;
	}
}

// ======================= montagem =======================

void AMundoFlor::BeginPlay()
{
	Super::BeginPlay();
	Cubo = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cilindro = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Plano = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	Esfera = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	UMaterialInterface* Basico = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	MCor = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Floricultura/Materiais/M_Cor.M_Cor"));
	MChao = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Floricultura/Materiais/M_Chao.M_Chao"));
	MFilme = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Floricultura/Materiais/M_Filme.M_Filme"));
	MEmissivo = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Floricultura/Materiais/M_Emissivo.M_Emissivo"));
	if (!MCor) MCor = Basico;

	// Cada etapa e um ator no seu arquivo; a ordem importa (a loja registra as vitrines antes do jogo comecar).
	FActorSpawnParameters P;
	P.Owner = this;
	CriarCeu();
	Paisagem = GetWorld()->SpawnActor<APaisagem>(APaisagem::StaticClass(), FTransform::Identity, P);
	if (Paisagem) Paisagem->Montar(this);
	Loja = GetWorld()->SpawnActor<ALojaFlor>(ALojaFlor::StaticClass(), FTransform::Identity, P);
	if (Loja) Loja->Montar(this);
	Estufas = GetWorld()->SpawnActor<AEstufas>(AEstufas::StaticClass(), FTransform::Identity, P);
	if (Estufas) Estufas->Montar(this);
	Encanamentos = GetWorld()->SpawnActor<AEncanamentos>(AEncanamentos::StaticClass(), FTransform::Identity, P);
	if (Encanamentos) Encanamentos->Montar(this);
	Doca = GetWorld()->SpawnActor<ADoca>(ADoca::StaticClass(), FTransform::Identity, P);
	if (Doca) Doca->Montar(this);
	// Postes, balizadores e luz das estufas (IluminacaoExterna.cpp): depois das estufas e da doca; lotes do save entram no Tick.
	if (AIluminacaoExterna* Ilum = GetWorld()->SpawnActor<AIluminacaoExterna>(AIluminacaoExterna::StaticClass(), FTransform::Identity, P))
		Ilum->Montar(this);
	Agua = GetWorld()->SpawnActor<AAguaFlor>(AAguaFlor::StaticClass(), FTransform::Identity, P);
	if (Agua) Agua->Montar(this);
	Animais = GetWorld()->SpawnActor<AAnimais>(AAnimais::StaticClass(), FTransform::Identity, P);
	if (Animais) Animais->Montar(this);
	Buques = GetWorld()->SpawnActor<ABuques>(ABuques::StaticClass(), FTransform::Identity, P);
	if (Buques) Buques->Montar(this);
	// Lavabo atras do deposito (Banheiro.cpp, agente ARQUITETURA): a porta fica na parede sul do deposito.
	Banheiro = GetWorld()->SpawnActor<ABanheiro>(ABanheiro::StaticClass(), FTransform::Identity, P);
	if (Banheiro) Banheiro->Montar(this);
	IniciarJogo();
	if (PlantasSemMalha > 0)
		UE_LOG(LogTemp, Warning, TEXT("Floricultura: %d plantas sem malha. Abra o editor uma vez para o script importar as plantas."), PlantasSemMalha);
}

void AMundoFlor::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bJogadorPosto)
		if (AJogadorFP* J = Cast<AJogadorFP>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			Vista(J, 1);
			AtualizarJogadorMao(J);
			bJogadorPosto = true;
		}
	// Relogio da Unity: 1 minuto de jogo = 0,5 s reais (vezes a velocidade).
	Acumulado += Dt * Velocidade;
	for (int32 Limite = 240; Acumulado >= 0.5f && Limite > 0; Limite--)
	{
		Acumulado -= 0.5f;
		AvancarMinuto();
	}
	Hora = (MinutoTotal % 1440) / 60.f + Acumulado / 30.f;
	PosicionarSol();
	AtualizarClientes(Dt);
	for (int32 i = Avisos.Num() - 1; i >= 0; i--)
		if (Avisos[i].Value < GetWorld()->GetTimeSeconds()) Avisos.RemoveAt(i);
}

void AMundoFlor::PosicionarSol()
{
	if (!Sol) return;
	// Nasce no leste e se poe no oeste; mais de 60 graus ao meio-dia.
	const float T = (Hora - 6.f) / 12.f;
	const float Elev = FMath::Sin(T * UE_PI) * 62.f;
	const float Azim = FMath::Lerp(-100.f, 100.f, T) + 90.f;
	Sol->SetActorRotation(FRotator(-Elev, Azim, 0.f));
}

void AMundoFlor::CriarCeu()
{
	UWorld* W = GetWorld();
	FActorSpawnParameters P;
	Sol = W->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform::Identity, P);
	if (Sol)
	{
		Sol->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		if (UDirectionalLightComponent* D = Cast<UDirectionalLightComponent>(Sol->GetLightComponent()))
		{
			D->SetAtmosphereSunLight(true);
			D->SetIntensity(10.f);
			D->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));   // sol de manha/tarde, mais quente
			D->SetDynamicShadowDistanceMovableLight(20000.f);
		}
	}
	W->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FTransform::Identity, P);
	if (ASkyLight* S = W->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform::Identity, P))
	{
		USkyLightComponent* C = S->GetLightComponent();
		C->bRealTimeCapture = true;
		C->SetMobility(EComponentMobility::Movable);
		C->SetIntensity(1.7f);   // sombra mais aberta: as cores aparecem tambem embaixo das bancadas
		C->RecaptureSky();
	}
	if (AExponentialHeightFog* F = W->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(), FTransform(FVector(0, 0, -100)), P))
	{
		F->GetComponent()->SetFogDensity(0.006f);
		F->GetComponent()->SetFogHeightFalloff(0.2f);
	}
	W->SpawnActor<AVolumetricCloud>(AVolumetricCloud::StaticClass(), FTransform::Identity, P);
	if (APostProcessVolume* PP = W->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity, P))
	{
		PP->bUnbound = true;
		// Sol de 9 lux deixa o chao claro perto de EV100 4. A exposicao fica presa em volta disso para
		// o auto-exposure nao clarear tudo quando a camera olha para a sombra das bancadas.
		PP->Settings.bOverride_AutoExposureBias = true;
		PP->Settings.AutoExposureBias = 0.45f;
		PP->Settings.bOverride_AutoExposureMinBrightness = true;
		PP->Settings.AutoExposureMinBrightness = 2.5f;
		PP->Settings.bOverride_AutoExposureMaxBrightness = true;
		PP->Settings.AutoExposureMaxBrightness = 5.5f;
		PP->Settings.bOverride_BloomIntensity = true;
		PP->Settings.BloomIntensity = 0.3f;
		// Cores mais vivas (flores, toldo, placas) sem estourar: saturacao e contraste um pouco acima do neutro.
		PP->Settings.bOverride_ColorSaturation = true;
		PP->Settings.ColorSaturation = FVector4(1.22f, 1.22f, 1.22f, 1.f);
		PP->Settings.bOverride_ColorContrast = true;
		PP->Settings.ColorContrast = FVector4(1.06f, 1.06f, 1.06f, 1.f);
		PP->Settings.bOverride_WhiteTemp = true;
		PP->Settings.WhiteTemp = 6100.f;
		PP->Settings.bOverride_VignetteIntensity = true;
		PP->Settings.VignetteIntensity = 0.25f;
	}
	PosicionarSol();
}

// ======================= vistas =======================

void AMundoFlor::Vista(AJogadorFP* J, int32 N)
{
	if (!J) return;
	// Yaw na Unreal: 0 = +X (rua, z da Unity), 90 = +Y (x da Unity), 180 = fundos.
	switch (N)
	{
	case 1: J->IrPara(U(4.f, 1.f, -25.3f), 180.f); break;          // dentro da estufa, pela porta
	case 2: J->IrPara(U(3.6f, 1.f, 7.4f), 0.f); break;             // atras do caixa da loja
	case 3: J->IrPara(U(2.f, 1.f, -15.f), 200.f); break;           // patio olhando as estufas
	default: J->IrPara(U(-6.f, 1.6f, -10.5f), 233.f); break;       // frente aberta da central de irrigacao
	}
}

// ======================= vida e cor: jardins, placas e borboletas =======================

void AMundoFlor::Enfeitar(const FString& Especie, const FVector& Pos, float Yaw, float Escala, int32 Semente)
{
	// Planta so de enfeite (canteiros e balcao): usa o mesmo grupo dos vasos do jogo, mas sem lugar nem regra.
	FRandomStream R(Semente);
	UStaticMesh* M = MalhaPlanta(Especie + (R.FRand() < 0.5f ? TEXT("_a") : TEXT("_b")));
	if (!M) M = MalhaPlanta(Especie + TEXT("_a"));
	if (!M) return;
	UInstancedStaticMeshComponent* G = Grupo(M, nullptr, TEXT("planta"), false, true, true);
	if (G->NumCustomDataFloats < 2) G->SetNumCustomDataFloats(2);   // 0 murcha, 1 molhado (sempre 0 no enfeite)
	G->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), Pos, FVector(Escala)));
}

void AMundoFlor::Canteiro(float CX, float CZ, float W, float D, const TArray<FString>& Especies, int32 Semente)
{
	// Canteiro de tijolo com terra; os vasos ficam enterrados ate a boca, so as flores aparecem.
	UMaterialInterface* Tijolo = Cor(TEXT("#b5532f"), 0.9f);
	UMaterialInterface* Terra = Chao(TEXT("terra_cor"), 1.f, Hex(TEXT("#7a5236")));
	const float A = 0.32f, E = 0.08f;
	Caixa(CX, A / 2.f, CZ - D / 2.f + E / 2.f, W, A, E, Tijolo);
	Caixa(CX, A / 2.f, CZ + D / 2.f - E / 2.f, W, A, E, Tijolo);
	Caixa(CX - W / 2.f + E / 2.f, A / 2.f, CZ, E, A, D - 2.f * E, Tijolo);
	Caixa(CX + W / 2.f - E / 2.f, A / 2.f, CZ, E, A, D - 2.f * E, Tijolo);
	Caixa(CX, A - 0.03f, CZ, W - 2.f * E, 0.04f, D - 2.f * E, Terra, TEXT(""), false);
	if (Especies.Num() == 0) return;
	// Mudas encaixadas (EncaixePlanta.cpp): nada passa por dentro da parede abaixo da borda (pode transbordar por cima),
	// fileira unica no meio quando o canteiro e estreito, espacadas pelo tamanho real de cada uma.
	FEncaixeRecipiente Rec;
	Rec.Centro = U(CX, 0.f, CZ);
	Rec.MeioX = (D / 2.f - E) * 100.f;   // U(): o z da Unity vira o X da Unreal
	Rec.MeioY = (W / 2.f - E) * 100.f;
	Rec.Parede = E * 100.f;
	Rec.ZBorda = A * 100.f;
	Rec.ZTerra = Rec.ZTerraMax = (A - 0.01f) * 100.f;   // topo da terra acima
	Rec.ZChao = 0.f;
	// Canteiro quadrado pequeno e pe de arvore (Paisagem): o meio fica livre para o tronco.
	const bool bPeDeArvore = FMath::IsNearlyEqual(W, D, 0.01f) && W < 1.5f;
	EncaixePlanta::Preencher(this, Rec, Especies, Semente, 0.9f, 1.15f, bPeDeArvore);
}

void AMundoFlor::Placa(const FString& T, float X, float Z, const FString& CorHex)
{
	Tubo(U(X, 0.f, Z), U(X, 1.0f, Z), 0.02f, Cor(TEXT("#3b3b3b"), 0.6f, 0.4f));
	Caixa(X, 1.14f, Z, 1.0f, 0.3f, 0.03f, Cor(CorHex, 0.7f), TEXT("Placa da linha"));
	// Texto cabe na placa de 1 m: encolhe quando o nome e longo (ex.: "Samambaia media").
	const float Tam = FMath::Min(15.f, 90.f / (FMath::Max(1, T.Len()) * 0.62f));
	Texto(T, U(X, 1.14f, Z + 0.02f), 0.f, Tam, FColor::White);
}

UMaterialInterface* AMundoFlor::MaterialPorNome(const FString& Nome) const
{
	return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Floricultura/Materiais/%s.%s"), *Nome, *Nome), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

// ======================= sons =======================

USoundBase* AMundoFlor::CarregarSom(const FString& Nome) const
{
	return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Floricultura/Sons/%s.%s"), *Nome, *Nome), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

UAudioComponent* AMundoFlor::Som(const FString& Nome, const FVector& Pos, float Volume, float Alcance, bool bTocar)
{
	USoundBase* S = CarregarSom(Nome);
	if (!S)
	{
		UE_LOG(LogTemp, Warning, TEXT("Floricultura: som %s nao encontrado (abra o editor para importar)."), *Nome);
		return nullptr;
	}
	UAudioComponent* A = NewObject<UAudioComponent>(this);
	A->SetupAttachment(Raiz);
	A->SetMobility(EComponentMobility::Movable);
	A->SetSound(S);
	A->SetVolumeMultiplier(Volume);
	A->bAutoActivate = false;
	// Atenuacao 3D simples: volume cheio ate 15% do alcance e some no alcance.
	A->bOverrideAttenuation = true;
	A->AttenuationOverrides.bAttenuate = true;
	A->AttenuationOverrides.bSpatialize = true;
	A->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	A->AttenuationOverrides.AttenuationShapeExtents = FVector(Alcance * 0.15f, 0.f, 0.f);
	A->AttenuationOverrides.FalloffDistance = Alcance * 0.85f;
	A->SetWorldLocation(Pos);
	A->RegisterComponent();
	if (bTocar) A->Play();
	return A;
}
