// Animacao procedural das pessoas realistas (malha esqueletica importada): pose neutra calculada do esqueleto e
// rotacoes no referencial do ator aplicadas osso a osso. Formula (rotacao local nova do osso i):
//   L = Pn^-1 * D * Pn * Ln
// Pn = rotacao do pai na pose neutra (referencial do ator), Ln = rotacao local neutra, D = rotacao pedida (ator).
// Com o pai parado o osso gira D em torno da propria junta; com o pai girando, os giros se compoem como nos pivos
// do corpo procedural (filho = Dpai * Dfilho * neutro).
#include "CorpoPessoa.h"
#include "ReferenceSkeleton.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Animation/AnimNodeBase.h"

namespace
{
	// Nomes dos ossos na ordem do EOssoPessoa.
	const TCHAR* CORPO_OSSOS[] = {
		TEXT("pelvis"), TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("neck_01"), TEXT("head"),
		TEXT("clavicle_l"), TEXT("clavicle_r"), TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("lowerarm_l"), TEXT("lowerarm_r"),
		TEXT("hand_l"), TEXT("hand_r"), TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r"), TEXT("foot_l"), TEXT("foot_r") };
	static_assert(static_cast<int32>(UE_ARRAY_COUNT(CORPO_OSSOS)) == static_cast<int32>(EOssoPessoa::Num), "nomes dos ossos");

	const TCHAR* CORPO_DEDOS[] = { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
	constexpr float CORPO_DOBRA_DEDOS = 80.f;   // graus somados nas tres falanges com a mao fechada

	int32 CorpoAchar(const FReferenceSkeleton& Ref, const FString& Nome) { return Ref.FindBoneIndex(FName(*Nome)); }

	/** Pose neutra no espaco do componente: transformacoes locais e de componente de todos os ossos. */
	struct FCorpoNeutra
	{
		TArray<FTransform> Local;
		TArray<FTransform> Comp;
		const FReferenceSkeleton* Ref = nullptr;

		void Recalcular()
		{
			const int32 N = Local.Num();
			Comp.SetNum(N);
			for (int32 i = 0; i < N; i++)
			{
				const int32 Pai = Ref->GetParentIndex(i);
				Comp[i] = Pai == INDEX_NONE ? Local[i] : Local[i] * Comp[Pai];
			}
		}
	};
}

FName FRigPessoa::NomeOsso(int32 K)
{
	return (K >= 0 && K < static_cast<int32>(EOssoPessoa::Num)) ? FName(CORPO_OSSOS[K]) : NAME_None;
}

FVector FRigPessoa::FrenteNoComponente(const FReferenceSkeleton& Ref)
{
	TArray<FTransform> Comp;
	const TArray<FTransform>& Pose = Ref.GetRefBonePose();
	Comp.SetNum(Pose.Num());
	for (int32 i = 0; i < Pose.Num(); i++)
	{
		const int32 Pai = Ref.GetParentIndex(i);
		Comp[i] = Pai == INDEX_NONE ? Pose[i] : Pose[i] * Comp[Pai];
	}
	FVector Frente = FVector::ZeroVector;
	for (const TCHAR* Lado : { TEXT("_l"), TEXT("_r") })
	{
		const int32 Pe = CorpoAchar(Ref, FString(TEXT("foot")) + Lado);
		const int32 Ponta = CorpoAchar(Ref, FString(TEXT("ball")) + Lado);
		if (Pe != INDEX_NONE && Ponta != INDEX_NONE) Frente += Comp[Ponta].GetLocation() - Comp[Pe].GetLocation();
	}
	Frente.Z = 0.f;
	return Frente.IsNearlyZero() ? FVector(0.f, 1.f, 0.f) : Frente.GetSafeNormal();
}

bool FRigPessoa::Preparar(const FReferenceSkeleton& Ref, const FQuat& InCompParaAtor, float InEscala)
{
	bPronto = false;
	CompParaAtor = InCompParaAtor;
	Escala = InEscala;
	FCorpoNeutra Neutra;
	Neutra.Ref = &Ref;
	Neutra.Local = Ref.GetRefBonePose();
	Neutra.Recalcular();
	int32 Idx[static_cast<int32>(EOssoPessoa::Num)];
	for (int32 k = 0; k < static_cast<int32>(EOssoPessoa::Num); k++)
	{
		Idx[k] = CorpoAchar(Ref, CORPO_OSSOS[k]);
		if (Idx[k] == INDEX_NONE) return false;   // esqueleto diferente: o Cliente volta ao corpo procedural
	}
	auto PosAtor = [this, &Neutra](int32 i) { return CompParaAtor.RotateVector(Neutra.Comp[i].GetLocation()) * Escala; };
	auto RotAtor = [this, &Neutra](int32 i) { return CompParaAtor * Neutra.Comp[i].GetRotation(); };
	// Endireita uma cadeia: gira o osso (na junta) ate a direcao osso->ponta ficar igual ao alvo (ator).
	auto Alinhar = [&Neutra, &Ref, &PosAtor, &RotAtor](int32 Osso, int32 Ponta, const FVector& Alvo)
	{
		if (Osso == INDEX_NONE || Ponta == INDEX_NONE) return;
		const FVector Dir = (PosAtor(Ponta) - PosAtor(Osso)).GetSafeNormal();
		if (Dir.IsNearlyZero()) return;
		const FQuat B = FQuat::FindBetweenNormals(Dir, Alvo.GetSafeNormal());
		const int32 Pai = Ref.GetParentIndex(Osso);
		const FQuat Pn = Pai == INDEX_NONE ? FQuat::Identity : RotAtor(Pai);
		Neutra.Local[Osso].SetRotation((Pn.Inverse() * B * Pn * Neutra.Local[Osso].GetRotation()).GetNormalized());
		Neutra.Recalcular();
	};
	const FVector Baixo(0.f, 0.f, -1.f);
	// Inclinacao do pe (tornozelo -> ponta) na pose de referencia: o pe volta a ela depois de endireitar a perna.
	float SenoPe[2] = { -0.25f, -0.25f };
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		const int32 Pe = Idx[static_cast<int32>(EOssoPessoa::PeE) + Lado];
		const int32 Ponta = CorpoAchar(Ref, FString(TEXT("ball")) + (Lado == 0 ? TEXT("_l") : TEXT("_r")));
		if (Ponta != INDEX_NONE) SenoPe[Lado] = FMath::Clamp((PosAtor(Ponta) - PosAtor(Pe)).GetSafeNormal().Z, -0.7f, 0.f);
	}
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		const TCHAR* S = Lado == 0 ? TEXT("_l") : TEXT("_r");
		const int32 Braco = Idx[static_cast<int32>(EOssoPessoa::BracoE) + Lado];
		const int32 Antebraco = Idx[static_cast<int32>(EOssoPessoa::AntebracoE) + Lado];
		const int32 Mao = Idx[static_cast<int32>(EOssoPessoa::MaoE) + Lado];
		const int32 Coxa = Idx[static_cast<int32>(EOssoPessoa::CoxaE) + Lado];
		const int32 Canela = Idx[static_cast<int32>(EOssoPessoa::CanelaE) + Lado];
		const int32 Pe = Idx[static_cast<int32>(EOssoPessoa::PeE) + Lado];
		Alinhar(Braco, Antebraco, Baixo);
		Alinhar(Antebraco, Mao, Baixo);
		Alinhar(Mao, CorpoAchar(Ref, FString(TEXT("middle_01")) + S), Baixo);
		Alinhar(Coxa, Canela, Baixo);
		Alinhar(Canela, Pe, Baixo);
		const int32 Ponta = CorpoAchar(Ref, FString(TEXT("ball")) + S);
		if (Ponta != INDEX_NONE)
		{
			FVector Reto = PosAtor(Ponta) - PosAtor(Pe);
			Reto.Z = 0.f;
			const float Sz = SenoPe[Lado];
			Alinhar(Pe, Ponta, Reto.GetSafeNormal() * FMath::Sqrt(1.f - Sz * Sz) + FVector(0.f, 0.f, Sz));
		}
	}
	// Itens controlados.
	for (int32 k = 0; k < static_cast<int32>(EOssoPessoa::Num); k++)
	{
		FItem& It = Itens[k];
		const int32 i = Idx[k];
		const int32 Pai = Ref.GetParentIndex(i);
		It.Indice = i;
		It.PaiNeutro = Pai == INDEX_NONE ? CompParaAtor : RotAtor(Pai);
		It.LocalNeutro = Neutra.Local[i].GetRotation();
		It.PaiComp = Pai == INDEX_NONE ? FTransform::Identity : Neutra.Comp[Pai];
		It.RefTranslacao = Neutra.Local[i].GetTranslation();
		NeutroAtor[k] = RotAtor(i);
		PosNeutra[k] = PosAtor(i);
	}
	// Dedos: eixo de dobrar = perpendicular ao dedo, virado para a palma (o polegar fica do lado da palma).
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		const TCHAR* S = Lado == 0 ? TEXT("_l") : TEXT("_r");
		Dedos[Lado].Reset();
		PesoDedo[Lado].Reset();
		const int32 I1 = CorpoAchar(Ref, FString(TEXT("index_01")) + S);
		const int32 P1 = CorpoAchar(Ref, FString(TEXT("pinky_01")) + S);
		const int32 M1 = CorpoAchar(Ref, FString(TEXT("middle_01")) + S);
		const int32 M2 = CorpoAchar(Ref, FString(TEXT("middle_02")) + S);
		const int32 Pol = CorpoAchar(Ref, FString(TEXT("thumb_03")) + S);
		if (I1 == INDEX_NONE || P1 == INDEX_NONE || M1 == INDEX_NONE || M2 == INDEX_NONE || Pol == INDEX_NONE) continue;
		const FVector Dedo = (PosAtor(M2) - PosAtor(M1)).GetSafeNormal();
		const FVector Juntas = (PosAtor(I1) - PosAtor(P1)).GetSafeNormal();
		FVector Palma = FVector::CrossProduct(Dedo, Juntas).GetSafeNormal();
		if (FVector::DotProduct(PosAtor(Pol) - PosAtor(M1), Palma) < 0.f) Palma = -Palma;
		EixoDedos[Lado] = FVector::CrossProduct(Dedo, Palma).GetSafeNormal();
		for (const TCHAR* D : CORPO_DEDOS)
			for (int32 f = 1; f <= 3; f++)
			{
				const int32 i = CorpoAchar(Ref, FString::Printf(TEXT("%s_%02d%s"), D, f, S));
				if (i == INDEX_NONE) continue;
				const int32 Pai = Ref.GetParentIndex(i);
				FItem It;
				It.Indice = i;
				It.PaiNeutro = Pai == INDEX_NONE ? CompParaAtor : RotAtor(Pai);
				It.LocalNeutro = Neutra.Local[i].GetRotation();
				Dedos[Lado].Add(It);
				PesoDedo[Lado].Add(f == 1 ? 0.35f : (f == 2 ? 0.4f : 0.25f));
			}
	}
	// Medidas da pose neutra.
	const int32 CoxaE = static_cast<int32>(EOssoPessoa::CoxaE);
	LCoxa = FVector::Dist(PosNeutra[CoxaE], PosNeutra[static_cast<int32>(EOssoPessoa::CanelaE)]);
	LCanela = FVector::Dist(PosNeutra[static_cast<int32>(EOssoPessoa::CanelaE)], PosNeutra[static_cast<int32>(EOssoPessoa::PeE)]);
	// Tornozelo: altura do pe na pose de referencia (pessoa em pe, pe no chao).
	{
		FCorpoNeutra RefPose;
		RefPose.Ref = &Ref;
		RefPose.Local = Ref.GetRefBonePose();
		RefPose.Recalcular();
		AltTornozelo = FMath::Max(2.f, CompParaAtor.RotateVector(RefPose.Comp[Idx[static_cast<int32>(EOssoPessoa::PeE)]].GetLocation()).Z * Escala);
	}
	AltQuadril = PosNeutra[CoxaE].Z;
	LarguraOmbro = FMath::Abs(PosNeutra[static_cast<int32>(EOssoPessoa::BracoD)].Y - PosNeutra[static_cast<int32>(EOssoPessoa::BracoE)].Y) * 0.5f;
	Versao++;
	bPronto = true;
	return true;
}

FAnimInstanceProxy* UAnimPessoa::CreateAnimInstanceProxy()
{
	return new FAnimPessoaProxy(this);
}

void FAnimPessoaProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UAnimPessoa* A = Cast<UAnimPessoa>(InAnimInstance))
	{
		PoseCopia = A->Pose;
		if (A->Rig.Versao != RigCopia.Versao) RigCopia = A->Rig;
	}
}

bool FAnimPessoaProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	if (!RigCopia.bPronto) return true;
	const FBoneContainer& Ossos = Output.Pose.GetBoneContainer();
	auto Aplicar = [&Output, &Ossos](const FRigPessoa::FItem& It, const FQuat& D)
	{
		if (It.Indice == INDEX_NONE) return;
		const FCompactPoseBoneIndex C = Ossos.MakeCompactPoseIndex(FMeshPoseBoneIndex(It.Indice));
		if (!C.IsValid()) return;
		Output.Pose[C].SetRotation((It.PaiNeutro.Inverse() * D * It.PaiNeutro * It.LocalNeutro).GetNormalized());
	};
	for (int32 k = 0; k < static_cast<int32>(EOssoPessoa::Num); k++)
		Aplicar(RigCopia.Itens[k], PoseCopia.Osso[k].Quaternion());
	// Pelve: translacao (no espaco do pai, sem escala do componente).
	const FRigPessoa::FItem& Pelve = RigCopia.Itens[static_cast<int32>(EOssoPessoa::Pelve)];
	if (Pelve.Indice != INDEX_NONE)
	{
		const FCompactPoseBoneIndex C = Ossos.MakeCompactPoseIndex(FMeshPoseBoneIndex(Pelve.Indice));
		if (C.IsValid())
		{
			const FVector NoComp = RigCopia.CompParaAtor.UnrotateVector(PoseCopia.PelveDesl) / FMath::Max(0.001f, RigCopia.Escala);
			Output.Pose[C].SetTranslation(Pelve.RefTranslacao + Pelve.PaiComp.InverseTransformVector(NoComp));
		}
	}
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		const float Angulo = FMath::DegreesToRadians(CORPO_DOBRA_DEDOS * FMath::Clamp(PoseCopia.Dedos[Lado], 0.f, 1.f));
		for (int32 i = 0; i < RigCopia.Dedos[Lado].Num(); i++)
			Aplicar(RigCopia.Dedos[Lado][i], FQuat(RigCopia.EixoDedos[Lado], Angulo * RigCopia.PesoDedo[Lado][i]));
	}
	return true;
}
