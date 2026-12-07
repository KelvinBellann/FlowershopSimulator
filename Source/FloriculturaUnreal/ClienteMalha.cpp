// Pessoas realistas (agente NPC): carrega a malha esqueletica importada pelo etapa_pessoas.py (gerada com o
// MakeHuman/MPFB, assets CC0) que combina com a pessoa (sexo, faixa de idade, funcionario), varia as cores da
// roupa e do cabelo por instancia, prende os pivos dos objetos segurados (tronco, maos, cabeca) aos ossos e anima
// o rosto por morph targets. Sem os assets, ACliente::Montar segue com o corpo procedural (nada quebra).
#include "Cliente.h"
#include "CorpoPessoa.h"
#include "MundoFlor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ReferenceSkeleton.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	/** Elenco importado (Importar/pessoas, ver gerador/pessoas/elenco.py). Faixa: 0 jovem, 1 adulto, 2 idoso. */
	struct FNPCMPessoa
	{
		const TCHAR* Id;
		bool bFeminino;
		uint8 Faixa;
		bool bFuncionario;
		float AlturaCm;
	};
	const FNPCMPessoa NPCM_ELENCO[] = {
		{ TEXT("Ana"), true, 0, false, 165.f }, { TEXT("Juliana"), true, 0, false, 170.f },
		{ TEXT("Camila"), true, 1, false, 162.f }, { TEXT("Mariana"), true, 1, false, 163.f },
		{ TEXT("DonaLurdes"), true, 2, false, 155.f }, { TEXT("DonaNeusa"), true, 2, false, 157.f },
		{ TEXT("Pedro"), false, 0, false, 172.f }, { TEXT("Lucas"), false, 0, false, 178.f },
		{ TEXT("Rafael"), false, 1, false, 175.f }, { TEXT("Marcelo"), false, 1, false, 182.f },
		{ TEXT("SeuValdir"), false, 2, false, 170.f }, { TEXT("SeuArno"), false, 2, false, 171.f },
		{ TEXT("AjudanteF"), true, 0, true, 165.f }, { TEXT("AjudanteM"), false, 0, true, 173.f },
	};
	const TCHAR* NPCM_PASTA = TEXT("/Game/Floricultura/Pessoas");
	constexpr float NPCM_ALTURA_MIN = 120.f, NPCM_ALTURA_MAX = 230.f;   // cm: fora disso a unidade do FBX veio errada
	constexpr float NPCM_CHANCE_TROCA_CIMA = 0.6f, NPCM_CHANCE_TROCA_BAIXO = 0.35f, NPCM_CHANCE_TROCA_CABELO = 0.3f;

	// Cores de roupa de rua (sRGB), tons de tecido tingido de verdade (nada de cor pura de desenho).
	const TCHAR* NPCM_CIMA[] = { TEXT("#b0413e"), TEXT("#2f5d8a"), TEXT("#3f7d5a"), TEXT("#c9973b"), TEXT("#6c4f86"), TEXT("#2b7f78"),
		TEXT("#ecebe6"), TEXT("#e8b4ae"), TEXT("#a9c4dc"), TEXT("#e9dca0"), TEXT("#3a4656"), TEXT("#c46a36"), TEXT("#8a8f96"), TEXT("#9fc3a8"),
		TEXT("#d9cbb5"), TEXT("#1f1f23") };
	const TCHAR* NPCM_BAIXO[] = { TEXT("#2a3a55"), TEXT("#3c5378"), TEXT("#55678a"), TEXT("#1e1f24"), TEXT("#5a4a3c"), TEXT("#a8977a"),
		TEXT("#6f7378"), TEXT("#3d4a3b") };
	const TCHAR* NPCM_CABELO[] = { TEXT("#1a1310"), TEXT("#2e1f16"), TEXT("#4a3020"), TEXT("#6b4a2e"), TEXT("#8f6a45"), TEXT("#b89466") };

	FLinearColor NPCM_Cor(const TCHAR* Hex) { return FLinearColor(FColor::FromHex(Hex)); }

	template <int32 N>
	const TCHAR* NPCM_Sortear(FRandomStream& R, const TCHAR* (&Lista)[N]) { return Lista[R.RandHelper(N)]; }
}

USceneComponent* ACliente::PivoOsso(int32 Osso, const FVector& DeslocAtor)
{
	// Pivo preso ao osso, com eixos iguais aos do ator na pose neutra (o mesmo referencial dos pivos procedurais).
	if (!MalhaPessoa || !AnimMalha) return nullptr;
	const FRigPessoa& Rig = AnimMalha->Rig;
	const FQuat Inv = Rig.NeutroAtor[Osso].Inverse();
	USceneComponent* P = NewObject<USceneComponent>(this);
	P->SetMobility(EComponentMobility::Movable);
	const FName NomeOsso = FRigPessoa::NomeOsso(Osso);
	P->SetupAttachment(MalhaPessoa, NomeOsso);
	// Escala absoluta: o pivo nao herda a escala da malha nem a dos ossos (FBX em metro, armature 0.01 do Blender).
	// Sem isso tudo que o cliente segura (maco, buque, sacola) nascia 100x maior.
	P->SetUsingAbsoluteScale(true);
	P->SetRelativeScale3D(GetActorScale3D());
	P->SetRelativeRotation(Inv);
	// O deslocamento e transformado pela escala do osso no mundo (malha x ossos): divide por ela.
	const FVector EscOsso = MalhaPessoa->GetSocketTransform(NomeOsso, RTS_World).GetScale3D().GetAbs();
	const float EscalaOsso = FMath::Max(0.001f, (EscOsso.X + EscOsso.Y + EscOsso.Z) / 3.f);
	P->SetRelativeLocation(Inv.RotateVector(DeslocAtor) * GetActorScale3D().X / EscalaOsso);
	P->RegisterComponent();
	return P;
}

bool ACliente::MontarMalha()
{
	// Escolhe a pessoa do elenco pela semente (mesma semente = mesma pessoa).
	FRandomStream R(Semente * 7919 + 13);
	const uint8 Faixa = Idade == EIdade::Jovem ? 0 : (Idade == EIdade::Adulto ? 1 : 2);
	TArray<int32> Opcoes;
	for (int32 Passo = 0; Passo < 3 && Opcoes.Num() == 0; Passo++)
		for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(NPCM_ELENCO)); i++)
		{
			const FNPCMPessoa& P = NPCM_ELENCO[i];
			if (P.bFuncionario != bEhFuncionario) continue;
			if (Passo < 2 && P.bFeminino != bFeminino) continue;
			if (Passo == 0 && P.Faixa != Faixa) continue;
			Opcoes.Add(i);
		}
	if (Opcoes.Num() == 0) return false;
	const FNPCMPessoa& Esc = NPCM_ELENCO[Opcoes[R.RandHelper(Opcoes.Num())]];
	const FString CaminhoAsset = FString::Printf(TEXT("%s/%s/SK_Pessoa_%s.SK_Pessoa_%s"), NPCM_PASTA, Esc.Id, Esc.Id, Esc.Id);
	USkeletalMesh* Asset = LoadObject<USkeletalMesh>(nullptr, *CaminhoAsset, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Asset) return false;

	// Orientacao (frente do modelo -> +X do ator) e escala (corrige FBX em metro/centimetro trocado).
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	const FVector Frente = FRigPessoa::FrenteNoComponente(Ref);
	const FQuat CompParaAtor(FVector::UpVector, -FMath::Atan2(Frente.Y, Frente.X));
	const float AlturaMalha = Asset->GetImportedBounds().GetBox().Max.Z;
	const float AlturaProcedural = Altura;
	float EscalaMalha = 1.f;
	if (AlturaMalha > 1.f && (AlturaMalha < NPCM_ALTURA_MIN || AlturaMalha > NPCM_ALTURA_MAX)) EscalaMalha = Esc.AlturaCm / AlturaMalha;
	Altura = (AlturaMalha > 1.f ? AlturaMalha : Esc.AlturaCm) * EscalaMalha;

	MalhaPessoa = NewObject<USkeletalMeshComponent>(this);
	MalhaPessoa->SetMobility(EComponentMobility::Movable);
	MalhaPessoa->SetupAttachment(Raiz);
	MalhaPessoa->SetSkeletalMeshAsset(Asset);
	// Materiais por nome de slot (MI_<id>_<slot>, criados pelo etapa_pessoas.py). Aplicados aqui no componente porque a
	// troca feita na malha pelo script de importacao nao ficou gravada no asset (slots vazios = material quadriculado).
	{
		const TArray<FName> Slots = MalhaPessoa->GetMaterialSlotNames();
		for (int32 SlotIdx = 0; SlotIdx < Slots.Num(); SlotIdx++)
		{
			const FString NomeSlot = Slots[SlotIdx].ToString();
			const FString CaminhoMI = FString::Printf(TEXT("%s/%s/MI_%s_%s.MI_%s_%s"), NPCM_PASTA, Esc.Id, Esc.Id, *NomeSlot, Esc.Id, *NomeSlot);
			if (UMaterialInterface* MI = LoadObject<UMaterialInterface>(nullptr, *CaminhoMI, nullptr, LOAD_NoWarn | LOAD_Quiet))
				MalhaPessoa->SetMaterial(MalhaPessoa->GetMaterialIndex(Slots[SlotIdx]), MI);
		}
	}
	MalhaPessoa->SetRelativeRotation(CompParaAtor);
	MalhaPessoa->SetRelativeScale3D(FVector(EscalaMalha));
	MalhaPessoa->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	MalhaPessoa->SetAnimInstanceClass(UAnimPessoa::StaticClass());
	MalhaPessoa->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MalhaPessoa->SetGenerateOverlapEvents(false);
	MalhaPessoa->SetCastShadow(true);
	// Desempenho: so avalia a pose quando esta sendo desenhado; longe, a engine reduz a taxa (URO) e troca o LOD.
	MalhaPessoa->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	MalhaPessoa->bEnableUpdateRateOptimizations = true;
	MalhaPessoa->RegisterComponent();
	AnimMalha = Cast<UAnimPessoa>(MalhaPessoa->GetAnimInstance());
	if (!AnimMalha || !AnimMalha->Rig.Preparar(Ref, CompParaAtor, EscalaMalha))
	{
		UE_LOG(LogTemp, Warning, TEXT("Cliente: malha %s sem o esqueleto esperado; usando o corpo procedural"), Esc.Id);
		MalhaPessoa->DestroyComponent();
		MalhaPessoa = nullptr;
		AnimMalha = nullptr;
		Altura = AlturaProcedural;
		return false;
	}
	const FRigPessoa& Rig = AnimMalha->Rig;
	if (Rig.PosNeutra[static_cast<int32>(EOssoPessoa::CoxaE)].Y > 0.f)
		UE_LOG(LogTemp, Warning, TEXT("Cliente: malha %s parece espelhada (perna esquerda em +Y)"), Esc.Id);

	// Medidas usadas pela marcha (pe no chao pela perna de apoio).
	LCoxa = Rig.LCoxa;
	LCanela = Rig.LCanela;
	AltTornozelo = Rig.AltTornozelo;
	LarguraOmbro = Rig.LarguraOmbro;

	// Pivos para o que vai nas maos: tronco (na cintura, gira com a coluna inteira), maos e cabeca.
	const int32 C1 = static_cast<int32>(EOssoPessoa::Coluna1), C3 = static_cast<int32>(EOssoPessoa::Coluna3);
	Tronco = PivoOsso(C3, Rig.PosNeutra[C1] - Rig.PosNeutra[C3]);
	Mao.SetNum(2);
	Mao[0] = PivoOsso(static_cast<int32>(EOssoPessoa::MaoE), FVector::ZeroVector);
	Mao[1] = PivoOsso(static_cast<int32>(EOssoPessoa::MaoD), FVector::ZeroVector);
	Cabeca = PivoOsso(static_cast<int32>(EOssoPessoa::Cabeca), FVector::ZeroVector);

	// Cores por instancia (o funcionario fica com o uniforme como foi feito).
	if (!bEhFuncionario)
	{
		auto Tingir = [this](const TCHAR* Slot, const FLinearColor& Cor)
		{
			const int32 I = MalhaPessoa->GetMaterialIndex(FName(Slot));
			if (I == INDEX_NONE || !MalhaPessoa->GetMaterial(I)) return;   // slot sem material importado: deixa como esta
			if (UMaterialInstanceDynamic* D = MalhaPessoa->CreateDynamicMaterialInstance(I)) D->SetVectorParameterValue(TEXT("Cor"), Cor);
		};
		if (R.FRand() < NPCM_CHANCE_TROCA_CIMA) Tingir(TEXT("Cima"), NPCM_Cor(NPCM_Sortear(R, NPCM_CIMA)));
		if (R.FRand() < NPCM_CHANCE_TROCA_BAIXO) Tingir(TEXT("Baixo"), NPCM_Cor(NPCM_Sortear(R, NPCM_BAIXO)));
		if (Idade != EIdade::Idoso && R.FRand() < NPCM_CHANCE_TROCA_CABELO)
		{
			const FLinearColor Cab = NPCM_Cor(NPCM_Sortear(R, NPCM_CABELO));
			Tingir(TEXT("Cabelo"), Cab);
			Tingir(TEXT("CabeloCalota"), Cab);
		}
	}

	// Vaso nas maos (malha da planta do jogo), como no corpo procedural: preso na Raiz e posto entre as palmas
	// (pivos Mao[0..1] presos aos ossos) a cada quadro em AtualizarCarga, sempre na escala 1:1 do mundo.
	CriarNaMao(Raiz);
	return true;
}

void ACliente::RostoMalha(float Dt)
{
	// Expressoes por morph target (unidades de expressao do MakeHuman): piscar, falar, sorrir, triste, bravo.
	if (!MalhaPessoa) return;
	HumorAtual = FMath::FInterpTo(HumorAtual, HumorAlvo, Dt, 2.5f);
	const float Hm = HumorAtual;
	float Abre = 0.f;
	if (Tempo < FalaFim) Abre = 0.25f + 0.75f * FMath::Abs(FMath::Sin(Tempo * 9.f));
	if (GestoAtual == EGesto::Palmas) Abre = FMath::Max(Abre, 0.6f);
	ProxPiscar -= Dt;
	if (ProxPiscar <= 0.f)
	{
		Piscando = 0.13f;
		ProxPiscar = FMath::FRandRange(2.5f, 5.5f);
	}
	const float Fecha = Piscando > 0.f ? 1.f : 0.f;
	Piscando = FMath::Max(0.f, Piscando - Dt);
	MalhaPessoa->SetMorphTarget(TEXT("piscar"), Fecha);
	MalhaPessoa->SetMorphTarget(TEXT("boca_aberta"), 0.45f * Abre);
	MalhaPessoa->SetMorphTarget(TEXT("sorriso"), 0.75f * FMath::Max(0.f, Hm));
	MalhaPessoa->SetMorphTarget(TEXT("triste"), 0.7f * FMath::Clamp(-Hm / 0.5f, 0.f, 1.f) * (Hm > -0.6f ? 1.f : 0.5f));
	MalhaPessoa->SetMorphTarget(TEXT("bravo"), 0.8f * FMath::Clamp((-Hm - 0.45f) / 0.55f, 0.f, 1.f));
}
