// Animacao procedural das pessoas realistas (malha esqueletica importada): pose neutra calculada do esqueleto e
// rotacoes no referencial do ator aplicadas osso a osso. Formula (rotacao local nova do osso i):
//   L = Pn^-1 * D * Pn * Ln
// Pn = rotacao do pai na pose neutra (referencial do ator), Ln = rotacao local neutra, D = rotacao pedida (ator).
// Com o pai parado o osso gira D em torno da propria junta; com o pai girando, os giros se compoem como nos pivos
// do corpo procedural (filho = Dpai * Dfilho * neutro).
//
// Motor de movimento (FMotorPessoa), referencias usadas nas constantes abaixo:
// - Marcha: apoio ~60% / balanco ~40% da passada; centro de massa sobe e desce ~5 cm (duas vezes por passada, mais
//   alto no meio do apoio) e vai de um lado ao outro ~6 cm (uma vez por passada) (OUHSC, Kinematic analyses of gait).
// - Comprimento do passo x cadencia: "walk ratio" (passo/cadencia) ~0,0063 m/(passos/min) e quase constante acima de
//   ~1 m/s; abaixo disso o passo encurta menos que a cadencia (PMC5430280). Passo ~0,70 m e ~112 passos/min a
//   ~1,3 m/s.
// - Bracos: cada braco balanca com a perna do lado oposto; a amplitude cresce com a velocidade (Wikipedia, Arm swing in
//   human locomotion); idosos balancam menos (~36 contra ~53 graus, Mirelman et al. 2015, PMC4549059).
// - Pes presos ao chao enquanto apoiam ("footskate cleanup", Kovar et al.) com IK fechado de dois ossos; perto de
//   esticar a perna o IK e "macio" (aproxima exponencialmente, sem estalo do joelho).
// - Molas criticamente amortecidas exatas ("Spring-It-On", D. Holden): estaveis com Dt grande (LOD de animacao).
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
	constexpr float CORPO_DOBRA_DEDOS = 95.f;     // graus somados nas tres falanges com a mao fechada
	constexpr float CORPO_DOBRA_POLEGAR = 60.f;   // graus somados nas falanges do polegar

	// ---------- motor de movimento (constantes ajustaveis) ----------
	constexpr float MOV_WALK_RATIO = 0.0063f;     // m/(passos/min) num adulto de 1,70 m (PMC5430280)
	constexpr float MOV_WR_IDOSO = 0.88f;         // idoso: passo mais curto para a mesma cadencia
	constexpr float MOV_WR_LENTO = 0.95f;         // m/s: abaixo disso o walk ratio sobe (passo encurta menos)
	constexpr float MOV_PASSO_MIN = 0.14f, MOV_PASSO_MAX = 0.48f;   // passo em fracao da altura
	constexpr float MOV_DUTY = 0.60f;             // fracao de apoio na velocidade normal
	constexpr float MOV_DUTY_LENTO = 0.07f;       // a mais devagar (duplo apoio maior)
	constexpr float MOV_DUTY_IDOSO = 0.04f;
	constexpr float MOV_TELEPORTE = 0.8f;         // fracao da altura num quadro: foi teleportado
	constexpr float MOV_ANDA_LIGA = 16.f;         // cm/s: comeca a marcha
	constexpr float MOV_ANDA_DESLIGA = 7.f;       // cm/s: volta aos passinhos parados
	constexpr float MOV_BALANCO_MAX = 0.65f;      // s: o pe no ar nunca demora mais que isso (mesmo freando)
	constexpr float MOV_PASSINHO = 0.32f;         // s de um passinho parado (idoso +35%)
	constexpr float MOV_LIM_POS = 0.055f;         // fracao da altura: pe longe do lugar -> passinho
	constexpr float MOV_LIM_YAW = 24.f;           // graus de pe torto -> passinho (virando: MOV_LIM_YAW_GIRO)
	constexpr float MOV_LIM_YAW_GIRO = 13.f;
	constexpr float MOV_BICO_FORA = 6.f;          // graus: pes um pouco abertos (angulo de progressao)
	constexpr float MOV_LARG_ANDA = 0.55f;        // largura dos passos andando (fracao da largura do quadril)
	constexpr float MOV_LARG_PARADO = 0.95f;      // parado: pes na largura do quadril
	constexpr float MOV_LEVANTA = 0.03f;          // fracao da altura que o pe levanta andando (+2 cm)
	constexpr float MOV_PE_TOQUE = 13.f;          // graus de ponta para cima no toque do calcanhar
	constexpr float MOV_PE_SAIDA = 30.f;          // graus de calcanhar levantado na saida (ponta empurrando)
	constexpr float MOV_SOBE_DESCE = 3.2f;        // cm pico a pico da pelve na marcha normal (~5 cm do centro de massa)
	constexpr float MOV_LADO_LADO = 2.2f;         // cm da pelve para o lado do pe de apoio
	constexpr float MOV_PELVE_YAW = 4.5f;         // graus de giro da pelve
	constexpr float MOV_PELVE_ROLL = 3.f;         // graus: o lado do pe no ar cai um pouco
	constexpr float MOV_CONTRA_TRONCO = 1.7f;     // tronco gira contra a pelve (ombros em contrafase)
	constexpr float MOV_JOELHO_MACIO = 0.985f;    // fracao da perna esticada em pe (joelho levemente solto)
	constexpr float MOV_AGACHA = 0.24f;           // fracao da altura que a pelve desce agachando
	constexpr float MOV_IK_MACIO = 0.03f;         // fracao do membro onde o IK comeca a amaciar
	constexpr float MOV_RESPIRA = 4.2f;           // s por respiracao parado (~14 por minuto)
	constexpr float MOV_RESPIRA_ANDANDO = 2.9f;
	constexpr float MOV_TROCA_MIN = 4.f, MOV_TROCA_MAX = 9.f;      // s entre trocas de perna de apoio
	constexpr float MOV_PESO_LADO = 2.8f;         // cm da pelve para o lado da perna de apoio (parado)
	constexpr float MOV_PESO_ROLL = 2.5f;         // graus de pelve (contrapposto)
	constexpr float MOV_OSCILA = 0.45f;           // cm de oscilacao postural parado
	constexpr float MOV_BRACO_AMP = 17.f;         // graus de balanco do braco no ritmo normal (cada lado)
	constexpr float MOV_BRACO_COTOVELO = 13.f;    // graus de cotovelo solto
	constexpr float MOV_MAO_FOLGA = 3.5f;         // cm entre a palma e o quadril/roupa
	constexpr float MOV_QUADRIL_LARG = 0.066f;    // meia largura do quadril alem da junta (fracao da altura, medido nas malhas)
	constexpr float MOV_PULSO_MAX = 80.f;         // graus maximos do pulso
	constexpr float MOV_TORCAO_ANTEBRACO = 0.5f;  // parte da torcao da mao que vai para o antebraco
	constexpr float MOV_CLAV_SOBE = 12.f;         // graus que a clavicula sobe com a mao alta
	constexpr float MOV_CLAV_FRENTE = 9.f;        // graus que ela vai para a frente com a mao esticada
	constexpr float MOV_CABECA_YAW = 75.f, MOV_CABECA_BAIXO = 45.f, MOV_CABECA_CIMA = 30.f;
	constexpr float MOV_PESCOCO = 0.4f;           // parte do giro da cabeca no pescoco

	int32 CorpoAchar(const FReferenceSkeleton& Ref, const FString& Nome) { return Ref.FindBoneIndex(FName(*Nome)); }
	constexpr int32 MovI(EOssoPessoa O) { return static_cast<int32>(O); }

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

	/** Suavizacao "smoothstep" em 0..1. */
	float MovSuave(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }

	/** IK de dois ossos com polo e alcance macio. Devolve as direcoes dos ossos e o eixo de dobra. */
	void MovDoisOssos(const FVector& Raiz, const FVector& Alvo, float L1, float L2, const FVector& Polo,
		FVector& OutU, FVector& OutF, FVector& OutEixo, FVector& OutMeio, FVector& OutFim)
	{
		const FVector D = Alvo - Raiz;
		double Dist = D.Size();
		const FVector N = Dist > 1e-3 ? D / Dist : FVector(0.f, 0.f, -1.f);
		const double LMax = static_cast<double>(L1) + L2;
		const double LMin = FMath::Abs(static_cast<double>(L1) - L2) + 0.5;
		const double Macio = MOV_IK_MACIO * LMax;
		const double Inicio = LMax - Macio;
		if (Dist > Inicio) Dist = Inicio + Macio * (1.0 - FMath::Exp(-(Dist - Inicio) / Macio));
		Dist = FMath::Max(Dist, LMin);
		const double A = (static_cast<double>(L1) * L1 - static_cast<double>(L2) * L2 + Dist * Dist) / (2.0 * Dist);
		const double Alt = FMath::Sqrt(FMath::Max(0.0, static_cast<double>(L1) * L1 - A * A));
		FVector Pp = FVector::VectorPlaneProject(Polo, N);
		if (Pp.SizeSquared() < 1e-6)
		{
			Pp = FVector::VectorPlaneProject(FVector(-1.f, 0.f, 0.f), N);
			if (Pp.SizeSquared() < 1e-6) Pp = FVector::VectorPlaneProject(FVector(0.f, 0.f, 1.f), N);
		}
		Pp = Pp.GetSafeNormal();
		OutMeio = Raiz + N * A + Pp * Alt;
		OutFim = Raiz + N * Dist;
		OutU = (OutMeio - Raiz).GetSafeNormal();
		OutF = (OutFim - OutMeio).GetSafeNormal();
		OutEixo = FVector::CrossProduct(Pp, N).GetSafeNormal();
	}

	/** Limita o angulo de um giro (mantendo o eixo). */
	FQuat MovLimitar(const FQuat& Q, float GrausMax)
	{
		FQuat R = Q;
		if (R.W < 0.0) R = FQuat(-R.X, -R.Y, -R.Z, -R.W);
		const double Ang = R.GetAngle();
		const double Max = FMath::DegreesToRadians(static_cast<double>(GrausMax));
		if (Ang <= Max || Ang < 1e-6) return R;
		return FQuat::Slerp(FQuat::Identity, R, static_cast<float>(Max / Ang)).GetNormalized();
	}

	/** Angulo (graus) interpolado pelo menor caminho. */
	float MovYawLerp(float A, float B, float T) { return A + FMath::FindDeltaAngleDegrees(A, B) * T; }
}

// ======================= rig =======================

FName FRigPessoa::NomeOsso(int32 K)
{
	return (K >= 0 && K < static_cast<int32>(EOssoPessoa::Num)) ? FName(CORPO_OSSOS[K]) : NAME_None;
}

FQuat FRigPessoa::Base(const FVector& A, const FVector& B)
{
	return FRotationMatrix::MakeFromXY(A, B).ToQuat();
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
	// Pose de referencia intacta (para levar os eixos de dobra de cotovelo e joelho).
	FCorpoNeutra RefPose;
	RefPose.Ref = &Ref;
	RefPose.Local = Ref.GetRefBonePose();
	RefPose.Recalcular();
	int32 Idx[static_cast<int32>(EOssoPessoa::Num)];
	for (int32 k = 0; k < static_cast<int32>(EOssoPessoa::Num); k++)
	{
		Idx[k] = CorpoAchar(Ref, CORPO_OSSOS[k]);
		if (Idx[k] == INDEX_NONE) return false;   // esqueleto diferente: o Cliente volta ao corpo procedural
	}
	auto PosAtor = [this, &Neutra](int32 i) { return CompParaAtor.RotateVector(Neutra.Comp[i].GetLocation()) * Escala; };
	auto RotAtor = [this, &Neutra](int32 i) { return CompParaAtor * Neutra.Comp[i].GetRotation(); };
	auto PosRef = [this, &RefPose](int32 i) { return CompParaAtor.RotateVector(RefPose.Comp[i].GetLocation()) * Escala; };
	auto RotRef = [this, &RefPose](int32 i) { return CompParaAtor * RefPose.Comp[i].GetRotation(); };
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
		const int32 Pe = Idx[MovI(EOssoPessoa::PeE) + Lado];
		const int32 Ponta = CorpoAchar(Ref, FString(TEXT("ball")) + (Lado == 0 ? TEXT("_l") : TEXT("_r")));
		if (Ponta != INDEX_NONE) SenoPe[Lado] = static_cast<float>(FMath::Clamp((PosAtor(Ponta) - PosAtor(Pe)).GetSafeNormal().Z, -0.7, 0.0));
	}
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		const TCHAR* S = Lado == 0 ? TEXT("_l") : TEXT("_r");
		const int32 Braco = Idx[MovI(EOssoPessoa::BracoE) + Lado];
		const int32 Antebraco = Idx[MovI(EOssoPessoa::AntebracoE) + Lado];
		const int32 Mao = Idx[MovI(EOssoPessoa::MaoE) + Lado];
		const int32 Coxa = Idx[MovI(EOssoPessoa::CoxaE) + Lado];
		const int32 Canela = Idx[MovI(EOssoPessoa::CanelaE) + Lado];
		const int32 Pe = Idx[MovI(EOssoPessoa::PeE) + Lado];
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
	// Itens controlados e o osso controlado mais proximo acima de cada um.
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
		PaiCtrl[k] = INDEX_NONE;
		for (int32 Acima = Pai; Acima != INDEX_NONE && PaiCtrl[k] == INDEX_NONE; Acima = Ref.GetParentIndex(Acima))
			for (int32 j = 0; j < static_cast<int32>(EOssoPessoa::Num); j++)
				if (Idx[j] == Acima) PaiCtrl[k] = j;
		BaseNeutraInv[k] = FQuat::Identity;
		DirNeutra[k] = FVector(0.f, 0.f, -1.f);
	}
	if (PaiCtrl[MovI(EOssoPessoa::Pelve)] != INDEX_NONE) return false;   // a pelve precisa ser a raiz da cadeia

	// Eixos de dobra (cotovelo/joelho): da pose de referencia (membro levemente dobrado) para a neutra, junto com o
	// giro que endireitou o osso de cima. Membro reto demais: eixo padrao (braco -Y, perna +Y; ver MovDoisOssos).
	auto Membro = [&](int32 KCima, int32 KBaixo, int32 KPonta, const FVector& Padrao)
	{
		const int32 IC = Idx[KCima], IB = Idx[KBaixo], IP = Idx[KPonta];
		const FVector URef = (PosRef(IB) - PosRef(IC)).GetSafeNormal();
		const FVector FRef = (PosRef(IP) - PosRef(IB)).GetSafeNormal();
		FVector Eixo = FVector::CrossProduct(URef, FRef);
		if (Eixo.Size() < 0.05) Eixo = Padrao;
		else Eixo = (RotAtor(IC) * RotRef(IC).Inverse()).RotateVector(Eixo.GetSafeNormal());
		if (FVector::DotProduct(Eixo, Padrao) < 0.0) Eixo = Padrao;   // seguranca: nunca dobra ao contrario
		const FVector DC = (PosNeutra[KBaixo] - PosNeutra[KCima]).GetSafeNormal();
		const FVector DB = (PosNeutra[KPonta] - PosNeutra[KBaixo]).GetSafeNormal();
		DirNeutra[KCima] = DC;
		DirNeutra[KBaixo] = DB;
		BaseNeutraInv[KCima] = Base(DC, Eixo).Inverse();
		BaseNeutraInv[KBaixo] = Base(DB, Eixo).Inverse();
	};
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		Membro(MovI(EOssoPessoa::BracoE) + Lado, MovI(EOssoPessoa::AntebracoE) + Lado, MovI(EOssoPessoa::MaoE) + Lado, FVector(0.f, -1.f, 0.f));
		Membro(MovI(EOssoPessoa::CoxaE) + Lado, MovI(EOssoPessoa::CanelaE) + Lado, MovI(EOssoPessoa::PeE) + Lado, FVector(0.f, 1.f, 0.f));
	}

	// Maos: dedos, palma, indicador; eixos de dobra dos dedos e do polegar.
	for (int32 Lado = 0; Lado < 2; Lado++)
	{
		const TCHAR* S = Lado == 0 ? TEXT("_l") : TEXT("_r");
		const int32 KMao = MovI(EOssoPessoa::MaoE) + Lado;
		Dedos[Lado].Reset();
		PesoDedo[Lado].Reset();
		Polegar[Lado].Reset();
		PesoPolegar[Lado].Reset();
		const int32 I1 = CorpoAchar(Ref, FString(TEXT("index_01")) + S);
		const int32 P1 = CorpoAchar(Ref, FString(TEXT("pinky_01")) + S);
		const int32 M1 = CorpoAchar(Ref, FString(TEXT("middle_01")) + S);
		const int32 M2 = CorpoAchar(Ref, FString(TEXT("middle_02")) + S);
		const int32 Pol2 = CorpoAchar(Ref, FString(TEXT("thumb_02")) + S);
		const int32 Pol = CorpoAchar(Ref, FString(TEXT("thumb_03")) + S);
		const FVector Pulso = PosAtor(Idx[KMao]);
		if (M1 != INDEX_NONE)
		{
			DedosNeutro[Lado] = (PosAtor(M1) - Pulso).GetSafeNormal();
			DistPalma = 0.8f * static_cast<float>(FVector::Dist(PosAtor(M1), Pulso));
		}
		if (I1 == INDEX_NONE || P1 == INDEX_NONE || M1 == INDEX_NONE || M2 == INDEX_NONE || Pol == INDEX_NONE) continue;
		const FVector Dedo = (PosAtor(M2) - PosAtor(M1)).GetSafeNormal();
		const FVector Juntas = (PosAtor(I1) - PosAtor(P1)).GetSafeNormal();
		FVector Palma = FVector::CrossProduct(Dedo, Juntas).GetSafeNormal();
		if (FVector::DotProduct(PosAtor(Pol) - PosAtor(M1), Palma) < 0.0) Palma = -Palma;
		EixoDedos[Lado] = FVector::CrossProduct(Dedo, Palma).GetSafeNormal();
		PalmaNeutra[Lado] = FVector::VectorPlaneProject(Palma, DedosNeutro[Lado]).GetSafeNormal();
		SinalIndicador[Lado] = FVector::DotProduct(FVector::CrossProduct(PalmaNeutra[Lado], DedosNeutro[Lado]), Juntas) >= 0.0 ? 1.f : -1.f;
		BaseNeutraInv[KMao] = Base(DedosNeutro[Lado], PalmaNeutra[Lado]).Inverse();
		DirNeutra[KMao] = DedosNeutro[Lado];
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
				PesoDedo[Lado].Add(f == 1 ? 0.4f : (f == 2 ? 0.37f : 0.23f));
			}
		// Polegar: dobra para a palma e para o lado do minimo (oposicao); o sinal e conferido girando a ponta.
		if (Pol2 != INDEX_NONE)
		{
			const FVector DirPol = (PosAtor(Pol) - PosAtor(Pol2)).GetSafeNormal();
			const FVector Para = (Palma * 0.6f - Juntas * 0.8f).GetSafeNormal();
			FVector Eixo = FVector::CrossProduct(DirPol, Para).GetSafeNormal();
			const FVector Centro = (PosAtor(M1) + Pulso) * 0.5f + Palma * 3.f;
			const FVector Ponta = PosAtor(Pol) - PosAtor(Pol2);
			const FVector Girada = FQuat(Eixo, 0.2).RotateVector(Ponta);
			if (FVector::Dist(PosAtor(Pol2) + Girada, Centro) > FVector::Dist(PosAtor(Pol), Centro)) Eixo = -Eixo;
			EixoPolegar[Lado] = Eixo;
			for (int32 f = 2; f <= 3; f++)
			{
				const int32 i = CorpoAchar(Ref, FString::Printf(TEXT("thumb_%02d%s"), f, S));
				if (i == INDEX_NONE) continue;
				const int32 Pai = Ref.GetParentIndex(i);
				FItem It;
				It.Indice = i;
				It.PaiNeutro = Pai == INDEX_NONE ? CompParaAtor : RotAtor(Pai);
				It.LocalNeutro = Neutra.Local[i].GetRotation();
				Polegar[Lado].Add(It);
				PesoPolegar[Lado].Add(f == 2 ? 0.55f : 0.45f);
			}
		}
	}
	// Medidas da pose neutra.
	const int32 CoxaE = MovI(EOssoPessoa::CoxaE);
	LCoxa = static_cast<float>(FVector::Dist(PosNeutra[CoxaE], PosNeutra[MovI(EOssoPessoa::CanelaE)]));
	LCanela = static_cast<float>(FVector::Dist(PosNeutra[MovI(EOssoPessoa::CanelaE)], PosNeutra[MovI(EOssoPessoa::PeE)]));
	LBraco = static_cast<float>(FVector::Dist(PosNeutra[MovI(EOssoPessoa::BracoE)], PosNeutra[MovI(EOssoPessoa::AntebracoE)]));
	LAntebraco = static_cast<float>(FVector::Dist(PosNeutra[MovI(EOssoPessoa::AntebracoE)], PosNeutra[MovI(EOssoPessoa::MaoE)]));
	// Tornozelo e pe: altura e bola do pe na pose de referencia (pessoa em pe, pe no chao).
	{
		const int32 IPe = Idx[MovI(EOssoPessoa::PeE)];
		const FVector Tornozelo = PosRef(IPe);
		AltTornozelo = FMath::Max(2.f, static_cast<float>(Tornozelo.Z));
		const int32 Bola = CorpoAchar(Ref, TEXT("ball_l"));
		if (Bola != INDEX_NONE)
		{
			const FVector B = PosRef(Bola) - Tornozelo;
			PeBola = FMath::Clamp(static_cast<float>(FVector(B.X, B.Y, 0.f).Size()), 6.f, 20.f);
		}
		PeCalcanhar = 0.5f * PeBola;
	}
	AltQuadril = static_cast<float>(PosNeutra[CoxaE].Z);
	LarguraOmbro = static_cast<float>(FMath::Abs(PosNeutra[MovI(EOssoPessoa::BracoD)].Y - PosNeutra[MovI(EOssoPessoa::BracoE)].Y) * 0.5);
	LarguraQuadril = static_cast<float>(FMath::Abs(PosNeutra[MovI(EOssoPessoa::CoxaD)].Y - PosNeutra[CoxaE].Y) * 0.5);
	Versao++;
	bPronto = true;
	return true;
}

// ======================= molas =======================

void FMolaPessoa::Escalar(float& X, float& V, float Alvo, float MeiaVida, float Dt)
{
	const float Y = 0.5f * (4.f * 0.69314718f) / (MeiaVida + 1e-5f);
	const float J0 = X - Alvo;
	const float J1 = V + J0 * Y;
	const float E = FMath::Exp(-Y * Dt);
	X = E * (J0 + J1 * Dt) + Alvo;
	V = E * (V - J1 * Y * Dt);
}

void FMolaPessoa::Vetor(FVector& X, FVector& V, const FVector& Alvo, float MeiaVida, float Dt)
{
	const float Y = 0.5f * (4.f * 0.69314718f) / (MeiaVida + 1e-5f);
	const FVector J0 = X - Alvo;
	const FVector J1 = V + J0 * Y;
	const float E = FMath::Exp(-Y * Dt);
	X = (J0 + J1 * Dt) * E + Alvo;
	V = (V - J1 * (Y * Dt)) * E;
}

void FMolaPessoa::Rotacao(FQuat& X, FVector& V, const FQuat& Alvo, float MeiaVida, float Dt)
{
	const float Y = 0.5f * (4.f * 0.69314718f) / (MeiaVida + 1e-5f);
	FQuat Dif = X * Alvo.Inverse();
	if (Dif.W < 0.0) Dif = FQuat(-Dif.X, -Dif.Y, -Dif.Z, -Dif.W);
	const FVector J0 = Dif.ToRotationVector();
	const FVector J1 = V + J0 * Y;
	const float E = FMath::Exp(-Y * Dt);
	X = (FQuat::MakeFromRotationVector((J0 + J1 * Dt) * E) * Alvo).GetNormalized();
	V = (V - J1 * (Y * Dt)) * E;
}

FAlvoMao FAlvoMao::Misturar(const FAlvoMao& A, const FAlvoMao& B, float T)
{
	if (T <= 0.f) return A;
	if (T >= 1.f) return B;
	FAlvoMao R;
	R.Palma = FMath::Lerp(A.Palma, B.Palma, static_cast<double>(T));
	R.Mao = FQuat::Slerp(A.Mao, B.Mao, T).GetNormalized();
	R.Polo = FMath::Lerp(A.Polo, B.Polo, static_cast<double>(T));
	R.Fecha = FMath::Lerp(A.Fecha, B.Fecha, T);
	R.Polegar = FMath::Lerp(A.Polegar, B.Polegar, T);
	return R;
}

// ======================= motor =======================

FMotorPessoa::FMotorPessoa()
{
	for (int32 k = 0; k < static_cast<int32>(EOssoPessoa::Num); k++)
	{
		Pos[k] = FVector::ZeroVector;
		Acc[k] = FQuat::Identity;
	}
	RuidoFase[0] = FMath::FRand() * 6.f;
	RuidoFase[1] = FMath::FRand() * 6.f;
	RuidoFase[2] = FMath::FRand() * 6.f;
	ProxTroca = FMath::FRandRange(1.f, 5.f);
}

void FMotorPessoa::Cinematica(const FRigPessoa& Rig, const FPosePessoa& P, int32 K)
{
	const int32 Pai = Rig.PaiCtrl[K];
	if (Pai == INDEX_NONE)
	{
		Acc[K] = P.Osso[K];
		Pos[K] = Rig.PosNeutra[K] + P.PelveDesl;
		return;
	}
	Acc[K] = (Acc[Pai] * P.Osso[K]).GetNormalized();
	Pos[K] = Pos[Pai] + Acc[Pai].RotateVector(Rig.PosNeutra[K] - Rig.PosNeutra[Pai]);
}

void FMotorPessoa::Levantar(FPeMotor& F, bool bMarcha) const
{
	F.bAr = true;
	F.bMarcha = bMarcha;
	F.De = F.Pos;
	F.YawDe = F.Yaw;
	F.Para = F.Pos;
	F.YawPara = F.Yaw;
	F.S = 0.f;
}

void FMotorPessoa::Pousar(FPeMotor& F)
{
	F.bAr = false;
	F.S = 0.f;
	F.Pos = F.Para;
	F.Yaw = F.YawPara;
	UltimoPasso = Tempo;
}

FVector FMotorPessoa::Tornozelo(const FRigPessoa& Rig, const FPeMotor& F, const FVector& Chao, float Elev) const
{
	// Pe chato no lugar (Base); com a ponta para cima gira no calcanhar, com o calcanhar no ar gira na bola do pe:
	// os pontos de apoio ficam parados no chao (sem deslizar) e o tornozelo sobe sozinho.
	FVector Base = F.Pos;
	float Yaw = F.Yaw;
	if (F.bAr)
	{
		const float T = MovSuave(0.f, 1.f, F.S);
		Base = FMath::Lerp(F.De, F.Para, static_cast<double>(T));
		Yaw = MovYawLerp(F.YawDe, F.YawPara, T);
	}
	Base.Z = Chao.Z;
	const FQuat GiroYaw = FRotator(0.f, Yaw, 0.f).Quaternion();
	const FQuat GiroPe = FRotator(F.Pitch, Yaw, 0.f).Quaternion();
	const FVector Apoio = F.Pitch >= 0.f ? FVector(-Rig.PeCalcanhar, 0.f, 0.f) : FVector(Rig.PeBola, 0.f, 0.f);
	return Base + GiroYaw.RotateVector(Apoio) + GiroPe.RotateVector(FVector(0.f, 0.f, Rig.AltTornozelo) - Apoio) + FVector(0.f, 0.f, Elev);
}

void FMotorPessoa::Perna(const FRigPessoa& Rig, FPosePessoa& P, int32 Lado, const FVector& AlvoTornozelo, const FQuat& GiroPe, const FVector& Polo)
{
	const int32 KC = MovI(EOssoPessoa::CoxaE) + Lado, KJ = MovI(EOssoPessoa::CanelaE) + Lado, KP = MovI(EOssoPessoa::PeE) + Lado;
	const int32 KPelve = MovI(EOssoPessoa::Pelve);
	Cinematica(Rig, P, KC);   // so a posicao do quadril importa aqui
	FVector U, F, Eixo, Joelho, Fim;
	MovDoisOssos(Pos[KC], AlvoTornozelo, Rig.LCoxa, Rig.LCanela, Polo, U, F, Eixo, Joelho, Fim);
	const FQuat AccCoxa = (FRigPessoa::Base(U, Eixo) * Rig.BaseNeutraInv[KC]).GetNormalized();
	const FQuat AccCanela = (FRigPessoa::Base(F, Eixo) * Rig.BaseNeutraInv[KJ]).GetNormalized();
	P.Osso[KC] = (Acc[KPelve].Inverse() * AccCoxa).GetNormalized();
	P.Osso[KJ] = (AccCoxa.Inverse() * AccCanela).GetNormalized();
	P.Osso[KP] = (AccCanela.Inverse() * GiroPe).GetNormalized();
	Cinematica(Rig, P, KC);
	Cinematica(Rig, P, KJ);
	Cinematica(Rig, P, KP);
}

void FMotorPessoa::Corpo(const FRigPessoa& Rig, FPosePessoa& P, const FEntradaMotor& E, float InDt)
{
	const float Dt = FMath::Clamp(InDt, 0.f, 0.25f);
	Tempo += Dt;
	const float H = FMath::Max(100.f, E.Altura);
	const FVector Origem = E.Ator.GetLocation();
	const FQuat RotAtor = E.Ator.GetRotation();
	const float YawAtor = static_cast<float>(E.Ator.Rotator().Yaw);
	const FVector Frente = RotAtor.GetForwardVector(), Direita = RotAtor.GetRightVector();
	const float Idade = FMath::Clamp(E.Idade01, 0.f, 1.f);
	const float LargParado = Rig.LarguraQuadril * MOV_LARG_PARADO + 1.5f * Idade;
	const float LargAndando = Rig.LarguraQuadril * MOV_LARG_ANDA + 1.5f * Idade;
	auto Lado = [](int32 K) { return K == 0 ? -1.f : 1.f; };
	auto Descanso = [&](int32 K)
	{
		return Origem + Frente * RestoPe[K].X + Direita * (Lado(K) * (LargParado + RestoPe[K].Y));
	};
	auto YawDescanso = [&](int32 K) { return YawAtor + Lado(K) * (MOV_BICO_FORA + static_cast<float>(RestoPe[K].Z)); };

	// Teleporte (posto em outro lugar pela Clientela/Doca): os pes recomecam no lugar novo.
	if (bIniciado && FVector::Dist2D(Origem, OrigemAnterior) > MOV_TELEPORTE * H) bIniciado = false;
	if (!bIniciado)
	{
		bIniciado = true;
		YawAnterior = YawAtor;
		OrigemAnterior = Origem;
		for (int32 K = 0; K < 2; K++)
		{
			Pe[K] = FPeMotor();
			Pe[K].Pos = Descanso(K);
			Pe[K].Yaw = YawDescanso(K);
		}
		PelveZ = Rig.AltTornozelo + (Rig.LCoxa + Rig.LCanela) * MOV_JOELHO_MACIO;
	}

	// ---------- velocidade, aceleracao e giro (suavizados) ----------
	// Velocidade medida pelo deslocamento real (inclui desvio e ser carregado junto com outra coisa).
	FVector V = Dt > 1e-4f ? (Origem - OrigemAnterior) / Dt : E.Vel;
	OrigemAnterior = Origem;
	V.Z = 0.f;
	const float Rapidez = static_cast<float>(V.Size());
	const float VelAntes = Vel;
	FMolaPessoa::Escalar(Vel, VelV, Rapidez, 0.12f, Dt);
	if (Dt > 1e-4f) Acel = FMath::Lerp(Acel, (Vel - VelAntes) / Dt, 1.f - FMath::Exp(-Dt / 0.2f));
	const float GiroAgora = Dt > 1e-4f ? FMath::Clamp(FMath::FindDeltaAngleDegrees(YawAnterior, YawAtor) / Dt, -400.f, 400.f) : 0.f;
	YawAnterior = YawAtor;
	FMolaPessoa::Escalar(GiroVel, GiroVelV, GiroAgora, 0.15f, Dt);
	const float VNorm = FMath::Max(40.f, E.VelNormal);
	Intensidade = FMath::Clamp(Vel / VNorm, 0.f, 1.25f);
	const float W = FMath::Min(1.f, Intensidade);

	// ---------- passo pela velocidade (walk ratio) ----------
	const float Vm = FMath::Max(0.15f, Rapidez / 100.f);
	float Ratio = MOV_WALK_RATIO * (H / 170.f) * FMath::Lerp(1.f, MOV_WR_IDOSO, Idade);
	if (Vm < MOV_WR_LENTO) Ratio *= FMath::Pow(MOV_WR_LENTO / Vm, 0.5f);
	const float Cadencia = FMath::Sqrt(60.f * Vm / Ratio);   // passos/min
	const float Passo = FMath::Clamp(Ratio * Cadencia * 100.f, MOV_PASSO_MIN * H, MOV_PASSO_MAX * H);
	Duty = MOV_DUTY + MOV_DUTY_IDOSO * Idade + MOV_DUTY_LENTO * FMath::Clamp(1.f - Rapidez / VNorm, 0.f, 1.f);

	// ---------- pes ----------
	const bool bQuer = Rapidez > (bAndando ? MOV_ANDA_DESLIGA : MOV_ANDA_LIGA);
	const FVector DirMov = Rapidez > 1.f ? V / Rapidez : Frente;
	if (bQuer && !bAndando)
	{
		// Comeca pelo pe que esta mais para tras (ou pelo que ja esta no ar).
		bAndando = true;
		int32 Primeiro = FVector::DotProduct(Pe[0].Pos - Origem, DirMov) < FVector::DotProduct(Pe[1].Pos - Origem, DirMov) ? 0 : 1;
		if (Pe[0].bAr) Primeiro = 0;
		else if (Pe[1].bAr) Primeiro = 1;
		const float Local = Pe[Primeiro].bAr ? Duty + Pe[Primeiro].S * (1.f - Duty) : Duty;
		Fase = FMath::Frac(Local - 0.5f * static_cast<float>(Primeiro) + 0.001f);
		for (int32 K = 0; K < 2; K++)
			if (Pe[K].bAr) Pe[K].bMarcha = true;
	}
	else if (!bQuer && bAndando) bAndando = false;

	if (bAndando)
	{
		Fase = FMath::Frac(Fase + Rapidez * Dt / (2.f * Passo));
		for (int32 K = 0; K < 2; K++)
		{
			FPeMotor& F = Pe[K];
			const FPeMotor& O = Pe[1 - K];
			const float Local = FMath::Frac(Fase + 0.5f * static_cast<float>(K));
			if (!F.bAr && Local >= Duty && Local < Duty + 0.2f && !O.bAr)
			{
				Levantar(F, true);
				F.Alt = MOV_LEVANTA * H * FMath::Min(1.f, W) + 2.f;
			}
			if (!F.bAr) continue;
			// Progresso: pela distancia (sem deslizar); freando, termina no tempo.
			const float SFase = Local >= Duty ? (Local - Duty) / (1.f - Duty) : 1.f;
			F.S = FMath::Min(1.f, FMath::Max(F.S + Dt / MOV_BALANCO_MAX, SFase));
			// Onde vai pousar: posicao prevista do corpo + meio passo de apoio a frente, na faixa do proprio pe.
			const float Falta = Local >= Duty ? (1.f - Local) * 2.f * Passo : 0.f;
			const float TFalta = Falta / FMath::Max(Rapidez, 1.f);
			const float YawPrev = YawAtor + FMath::Clamp(GiroVel * TFalta, -35.f, 35.f);
			const FQuat GiroPrev = FRotator(0.f, YawPrev, 0.f).Quaternion();
			F.Para = Origem + DirMov * (Falta + Duty * Passo) + GiroPrev.RotateVector(FVector(0.f, Lado(K) * LargAndando, 0.f));
			F.YawPara = YawPrev + Lado(K) * MOV_BICO_FORA;
			if (F.S >= 1.f) Pousar(F);
		}
	}
	else
	{
		// Parado: o pe que estava no ar vai para o lugar de descanso; depois, pe longe do lugar (virando, abrindo
		// passagem, troca de apoio) da um passinho (um pe por vez).
		for (int32 K = 0; K < 2; K++)
		{
			FPeMotor& F = Pe[K];
			if (!F.bAr) continue;
			F.Para = Descanso(K);
			F.YawPara = YawDescanso(K) + FMath::Clamp(GiroVel * 0.15f, -25.f, 25.f);
			F.S = FMath::Min(1.f, F.S + Dt / (F.bMarcha ? MOV_BALANCO_MAX * 0.6f : F.Dur));
			if (F.S >= 1.f) Pousar(F);
		}
		if (!Pe[0].bAr && !Pe[1].bAr && Tempo - UltimoPasso > 0.08f)
		{
			float Erro[2];
			const float LimYaw = E.bGirando || FMath::Abs(GiroVel) > 30.f ? MOV_LIM_YAW_GIRO : MOV_LIM_YAW;
			for (int32 K = 0; K < 2; K++)
			{
				const float DPos = static_cast<float>(FVector::Dist2D(Pe[K].Pos, Descanso(K)));
				const float DYaw = FMath::Abs(FMath::FindDeltaAngleDegrees(Pe[K].Yaw, YawDescanso(K)));
				Erro[K] = FMath::Max(DPos / (MOV_LIM_POS * H), DYaw / LimYaw);
			}
			const int32 K = Erro[0] >= Erro[1] ? 0 : 1;
			if (Erro[K] > 1.f)
			{
				FPeMotor& F = Pe[K];
				Levantar(F, false);
				F.Dur = MOV_PASSINHO * (1.f + 0.35f * Idade);
				F.Alt = 2.5f + 1.5f * (1.f - Idade);
			}
		}
	}

	// Troca de perna de apoio parado (e de vez em quando ajeita um pe: postura nunca fica simetrica).
	ProxTroca -= Dt;
	if (ProxTroca <= 0.f && !bAndando)
	{
		PesoAlvo = (PesoAlvo > 0.f ? -1.f : 1.f) * FMath::FRandRange(0.5f, 1.f);
		ProxTroca = FMath::FRandRange(MOV_TROCA_MIN, MOV_TROCA_MAX);
		const int32 Livre = PesoAlvo > 0.f ? 0 : 1;   // o pe que ficou sem peso
		if (FMath::FRand() < 0.35f)
			RestoPe[Livre] = FVector(FMath::FRandRange(-0.05f, 0.06f) * H, FMath::FRandRange(-0.01f, 0.025f) * H, FMath::FRandRange(-3.f, 9.f));
	}
	FMolaPessoa::Escalar(Peso, PesoV, bAndando ? 0.f : PesoAlvo, 0.55f, Dt);
	const float PesoParado = Peso * (1.f - W);

	// Inclinacao do pe (calcanhar/ponta) pela fase.
	for (int32 K = 0; K < 2; K++)
	{
		FPeMotor& F = Pe[K];
		float Alvo = 0.f;
		const float Local = FMath::Frac(Fase + 0.5f * static_cast<float>(K));
		if (F.bAr)
		{
			if (F.bMarcha)
				Alvo = -MOV_PE_SAIDA * W * (1.f - MovSuave(0.f, 0.4f, F.S)) + MOV_PE_TOQUE * W * MovSuave(0.55f, 1.f, F.S);
			else
				Alvo = -6.f * FMath::Sin(UE_PI * F.S);
		}
		else if (bAndando)
		{
			const float U = Local / FMath::Max(0.3f, Duty);
			Alvo = MOV_PE_TOQUE * W * (1.f - MovSuave(0.f, 0.15f, U)) - MOV_PE_SAIDA * W * MovSuave(0.5f, 1.f, U);
		}
		FMolaPessoa::Escalar(F.Pitch, F.PitchV, Alvo, 0.035f, Dt);
	}

	// ---------- pelve ----------
	const float Respira = 2.f * UE_PI * Tempo / FMath::Lerp(MOV_RESPIRA, MOV_RESPIRA_ANDANDO, W);
	const float Volta = 2.f * UE_PI;
	const float PelveYaw = MOV_PELVE_YAW * W * (1.f - 0.3f * Idade) * FMath::Cos(Volta * Fase);
	const float Inclina = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(Vel * FMath::DegreesToRadians(GiroVel) / 980.f)) * 0.6f, -5.f, 5.f);
	const float PelveRoll = MOV_PELVE_ROLL * W * FMath::Cos(Volta * (Fase - 0.3f)) - MOV_PESO_ROLL * PesoParado + Inclina;
	const float Oscila1 = FMath::Sin(Tempo * 0.83f + RuidoFase[0]) + 0.6f * FMath::Sin(Tempo * 1.91f + RuidoFase[1]);
	const float Oscila2 = FMath::Sin(Tempo * 0.67f + RuidoFase[2]) + 0.5f * FMath::Sin(Tempo * 1.37f + RuidoFase[0]);
	FVector Desl(0.f, 0.f, 0.f);
	Desl.X = MOV_OSCILA * (1.f - W) * Oscila2;
	Desl.Y = -MOV_LADO_LADO * W * FMath::Cos(Volta * (Fase - 0.3f)) * (1.f + 0.3f * Idade) + MOV_PESO_LADO * PesoParado + MOV_OSCILA * (1.f - W) * Oscila1
		+ Inclina * 0.4f;
	P.Osso[MovI(EOssoPessoa::Pelve)] = FRotator(0.f, PelveYaw, PelveRoll).Quaternion();
	// Altura: em pe com joelho solto; andando sobe e desce (mais alto no meio do apoio); agachando desce.
	const float Base = Rig.AltTornozelo + (Rig.LCoxa + Rig.LCanela) * MOV_JOELHO_MACIO;
	float Alvo = Base - (1.2f * W + 2.f * Idade) - MOV_SOBE_DESCE * W * 0.5f * (1.f - FMath::Cos(2.f * Volta * (Fase - 0.3f)))
		- MOV_AGACHA * H * FMath::Clamp(E.Agacha, 0.f, 1.f) - 0.6f * FMath::Abs(PesoParado) + 0.15f * FMath::Sin(Respira);
	// Nunca mais alto que a perna de apoio alcanca (o pe nao sai do chao; IK sem estalo).
	P.PelveDesl = FVector(Desl.X, Desl.Y, 0.f);
	Cinematica(Rig, P, MovI(EOssoPessoa::Pelve));
	FVector Torno[2];
	for (int32 K = 0; K < 2; K++)
	{
		const float Elev = Pe[K].bAr ? Pe[K].Alt * FMath::Sin(UE_PI * FMath::Pow(Pe[K].S, 0.8f)) : 0.f;
		Torno[K] = E.Ator.InverseTransformPosition(Tornozelo(Rig, Pe[K], Origem, Elev + E.Salto));
		if (Pe[K].bAr) continue;
		const FVector Quadril = Pos[MovI(EOssoPessoa::Pelve)] + Acc[MovI(EOssoPessoa::Pelve)].RotateVector(Rig.PosNeutra[MovI(EOssoPessoa::CoxaE) + K] - Rig.PosNeutra[MovI(EOssoPessoa::Pelve)]);
		const double Horiz2 = FVector::DistSquared2D(Quadril, Torno[K]);
		const double Alcance = (Rig.LCoxa + Rig.LCanela) * 0.995;
		const float AltMax = static_cast<float>(Torno[K].Z + FMath::Sqrt(FMath::Max(1.0, Alcance * Alcance - Horiz2)));
		Alvo = FMath::Min(Alvo, AltMax - static_cast<float>(Quadril.Z) + Rig.AltQuadril);
	}
	if (PelveZ <= 0.f) PelveZ = Alvo;
	FMolaPessoa::Escalar(PelveZ, PelveZV, Alvo, Alvo < PelveZ ? 0.03f : 0.07f, Dt);
	P.PelveDesl = FVector(Desl.X, Desl.Y, PelveZ - Rig.AltQuadril + E.Salto);
	Cinematica(Rig, P, MovI(EOssoPessoa::Pelve));

	// ---------- pernas (IK ate os tornozelos; joelho aponta para onde o pe aponta) ----------
	for (int32 K = 0; K < 2; K++)
	{
		const float YawRel = FMath::FindDeltaAngleDegrees(YawAtor, Pe[K].bAr ? MovYawLerp(Pe[K].YawDe, Pe[K].YawPara, MovSuave(0.f, 1.f, Pe[K].S)) : Pe[K].Yaw);
		const FQuat GiroPe = FRotator(Pe[K].Pitch, YawRel, 0.f).Quaternion();
		const FVector FrentePe = FRotator(0.f, YawRel, 0.f).Vector();
		const FVector Polo = (FrentePe + FVector(0.f, Lado(K) * 0.12f, 0.f)).GetSafeNormal();
		Perna(Rig, P, K, Torno[K], GiroPe, Polo);
	}

	// ---------- tronco: contrafase, inclinacao, respiracao, olhar ----------
	const float AcelInclina = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(Acel / 980.f)) * 0.7f, -5.f, 5.f);
	const float TroncoP = -2.5f * W - E.Curvatura - AcelInclina + E.TroncoP + 0.1f * E.OlharPitch - 28.f * FMath::Clamp(E.Agacha, 0.f, 1.f);
	const float TroncoY = -MOV_CONTRA_TRONCO * PelveYaw + E.TroncoY + 0.15f * E.OlharYaw;
	const float TroncoR = -0.8f * (PelveRoll - Inclina) + E.TroncoR;
	const float Partes[3] = { 0.3f, 0.3f, 0.4f };
	for (int32 i = 0; i < 3; i++)
	{
		const int32 K = MovI(EOssoPessoa::Coluna1) + i;
		const float Extra = i == 2 ? -0.7f * FMath::Sin(Respira) : 0.f;   // inspira: o peito abre um pouco
		P.Osso[K] = FRotator(TroncoP * Partes[i] + Extra, TroncoY * Partes[i], TroncoR * Partes[i]).Quaternion();
		Cinematica(Rig, P, K);
	}
	// Claviculas: respiracao e dar de ombros (o IK do braco soma o resto).
	for (int32 K = 0; K < 2; K++)
	{
		const int32 KC = MovI(EOssoPessoa::ClaviculaE) + K;
		const FVector Ponta(0.f, Lado(K), 0.f);
		const float Sobe = E.OmbroSobe * 3.8f + 0.35f * FMath::Sin(Respira) + 1.5f * W * FMath::Cos(Volta * (Fase + 0.5f * static_cast<float>(K)));
		P.Osso[KC] = FQuat(FVector::CrossProduct(Ponta, FVector::UpVector).GetSafeNormal(), FMath::DegreesToRadians(Sobe));
		Cinematica(Rig, P, KC);
		Cinematica(Rig, P, MovI(EOssoPessoa::BracoE) + K);
	}
	Cinematica(Rig, P, MovI(EOssoPessoa::Pescoco));
	Cinematica(Rig, P, MovI(EOssoPessoa::Cabeca));
}

FAlvoMao FMotorPessoa::BracoLivre(const FRigPessoa& Rig, int32 L, const FEntradaMotor& E, float Dt)
{
	const float S = L == 0 ? -1.f : 1.f;
	const float H = FMath::Max(100.f, E.Altura);
	const float Idade = FMath::Clamp(E.Idade01, 0.f, 1.f);
	const float W = FMath::Min(1.f, Intensidade);
	// Balanco: cada braco vai a frente junto com a perna do lado oposto; cresce com a velocidade.
	const float Amp = MOV_BRACO_AMP * FMath::Clamp(Vel / 130.f, 0.f, 1.3f) * FMath::Clamp(Vel / 50.f, 0.f, 1.f) * (1.f - 0.35f * Idade)
		* FMath::Clamp(E.Energia, 0.5f, 1.5f) * FMath::Clamp(E.BalancoBraco[L], 0.f, 1.f);
	const float Alvo = bAndando || Vel > 5.f ? Amp * FMath::Cos(2.f * UE_PI * (Fase + (L == 0 ? 0.5f : 0.f))) + 3.f * W : 0.f;
	FMolaPessoa::Escalar(BracoAng[L], BracoAngV[L], Alvo, 0.07f, Dt);
	const float Micro = 0.8f * FMath::Sin(Tempo * 0.9f + RuidoFase[L]);
	const float Flex = FMath::DegreesToRadians(2.f + BracoAng[L] + Micro);
	// Abertura: a mao passa fora do quadril e da roupa (nunca grudada nele).
	const int32 KB = MovI(EOssoPessoa::BracoE) + L;
	const FVector Ombro = Pos[KB];
	const float Comprimento = Rig.LBraco + Rig.LAntebraco + Rig.DistPalma;
	const float Precisa = Rig.LarguraQuadril + MOV_QUADRIL_LARG * H + (E.bFeminino ? 1.f : 0.f) + MOV_MAO_FOLGA - static_cast<float>(FMath::Abs(Ombro.Y));
	const float Abre = FMath::Asin(FMath::Clamp(Precisa / Comprimento, 0.06f, 0.3f));
	const FVector U(FMath::Sin(Flex) * FMath::Cos(Abre), S * FMath::Sin(Abre), -FMath::Cos(Flex) * FMath::Cos(Abre));
	const FVector Avante = FVector::VectorPlaneProject(FVector::ForwardVector, U).GetSafeNormal();
	const float Cot = FMath::DegreesToRadians(MOV_BRACO_COTOVELO + 6.f * W + 0.45f * FMath::Max(0.f, BracoAng[L]) + 6.f * Idade);
	const FVector Fa = (U * FMath::Cos(Cot) + Avante * FMath::Sin(Cot)).GetSafeNormal();
	const FVector Cotovelo = Ombro + U * Rig.LBraco;
	const FVector Pulso = Cotovelo + Fa * Rig.LAntebraco;
	// Mao relaxada: continua o antebraco com o pulso levemente dobrado, palma para a coxa (um pouco para tras).
	const FVector Dedos = (Fa + Avante * 0.12f).GetSafeNormal();
	const FVector Normal = FVector(-0.3f, -S, 0.f).GetSafeNormal();
	FAlvoMao R;
	R.Mao = FRigPessoa::Base(Dedos, Normal);
	R.Palma = Pulso + Dedos * Rig.DistPalma;
	R.Polo = (-Avante + FVector(0.f, S * 0.3f, 0.f)).GetSafeNormal();
	R.Fecha = 0.38f + 0.04f * FMath::Sin(Tempo * 0.7f + RuidoFase[2]);
	R.Polegar = 0.3f;
	return R;
}

FAlvoMao FMotorPessoa::Suavizar(int32 L, const FAlvoMao& Alvo, float MeiaVida, float Dt)
{
	FAlvoMao& S = Suave[L];
	if (!bSuave[L])
	{
		bSuave[L] = true;
		S = Alvo;
		return S;
	}
	FMolaPessoa::Vetor(S.Palma, SuavePosV[L], Alvo.Palma, MeiaVida, Dt);
	FMolaPessoa::Rotacao(S.Mao, SuaveRotV[L], Alvo.Mao, MeiaVida, Dt);
	FMolaPessoa::Vetor(S.Polo, SuavePoloV[L], Alvo.Polo, MeiaVida * 1.5f, Dt);
	const float A = 1.f - FMath::Exp(-Dt / FMath::Max(0.01f, MeiaVida));
	S.Fecha = FMath::Lerp(S.Fecha, Alvo.Fecha, A);
	S.Polegar = FMath::Lerp(S.Polegar, Alvo.Polegar, A);
	return S;
}

void FMotorPessoa::Braco(const FRigPessoa& Rig, FPosePessoa& P, int32 L, const FAlvoMao& Alvo)
{
	const int32 KC = MovI(EOssoPessoa::ClaviculaE) + L, KB = MovI(EOssoPessoa::BracoE) + L;
	const int32 KA = MovI(EOssoPessoa::AntebracoE) + L, KM = MovI(EOssoPessoa::MaoE) + L;
	const float S = L == 0 ? -1.f : 1.f;
	const float Comprimento = Rig.LBraco + Rig.LAntebraco;
	// Clavicula acompanha a mao alta (sobe) ou esticada para a frente (avanca), como no corpo de verdade.
	{
		const FVector Rel = Alvo.Palma - Pos[KB];
		const float Sobe = MOV_CLAV_SOBE * MovSuave(-0.25f, 0.6f, static_cast<float>(Rel.Z) / Comprimento);
		const float Avanca = MOV_CLAV_FRENTE * MovSuave(0.35f, 0.95f, static_cast<float>(Rel.X) / Comprimento);
		const FVector Ponta(0.f, S, 0.f);
		const FQuat Extra = FQuat(FVector::CrossProduct(Ponta, FVector::UpVector).GetSafeNormal(), FMath::DegreesToRadians(Sobe))
			* FQuat(FVector::CrossProduct(Ponta, FVector::ForwardVector).GetSafeNormal(), FMath::DegreesToRadians(Avanca));
		P.Osso[KC] = (Extra * P.Osso[KC]).GetNormalized();
		Cinematica(Rig, P, KC);
		Cinematica(Rig, P, KB);
	}
	const FVector Dedos = Alvo.Mao.GetAxisX();
	const FVector Pulso = Alvo.Palma - Dedos * Rig.DistPalma;
	FVector U, F, Eixo, Cotovelo, Fim;
	MovDoisOssos(Pos[KB], Pulso, Rig.LBraco, Rig.LAntebraco, Alvo.Polo, U, F, Eixo, Cotovelo, Fim);
	const FQuat AccBraco = (FRigPessoa::Base(U, Eixo) * Rig.BaseNeutraInv[KB]).GetNormalized();
	FQuat AccAnte = (FRigPessoa::Base(F, Eixo) * Rig.BaseNeutraInv[KA]).GetNormalized();
	FQuat AccMao = (Alvo.Mao * Rig.BaseNeutraInv[KM]).GetNormalized();
	// Metade da torcao da mao vai para o antebraco (pronacao/supinacao), o resto no pulso; pulso limitado.
	{
		FQuat Swing, Twist;
		(AccAnte.Inverse() * AccMao).GetNormalized().ToSwingTwist(Rig.DirNeutra[KA], Swing, Twist);
		AccAnte = (AccAnte * FQuat::Slerp(FQuat::Identity, Twist, MOV_TORCAO_ANTEBRACO)).GetNormalized();
		const FQuat Rel = MovLimitar((AccAnte.Inverse() * AccMao).GetNormalized(), MOV_PULSO_MAX);
		AccMao = (AccAnte * Rel).GetNormalized();
	}
	P.Osso[KB] = (Acc[KC].Inverse() * AccBraco).GetNormalized();
	P.Osso[KA] = (AccBraco.Inverse() * AccAnte).GetNormalized();
	P.Osso[KM] = (AccAnte.Inverse() * AccMao).GetNormalized();
	Cinematica(Rig, P, KB);
	Cinematica(Rig, P, KA);
	Cinematica(Rig, P, KM);
	MaoAcc[L] = Acc[KM];
	Palma[L] = Pos[KM] + MaoAcc[L].RotateVector(Rig.DedosNeutro[L]) * Rig.DistPalma;
	P.Dedos[L] = FMath::Clamp(Alvo.Fecha, 0.f, 1.f);
	P.Polegar[L] = FMath::Clamp(Alvo.Polegar, 0.f, 1.f);
	bPalmaPronta = true;
}

void FMotorPessoa::Cabeca(const FRigPessoa& Rig, FPosePessoa& P, float Yaw, float Pitch, float Roll)
{
	// Direcao pedida relativa ao ator; o pescoco e a cabeca descontam o que pelve e coluna ja giraram (o olhar fica
	// estavel andando) e respeitam os limites do pescoco.
	const int32 K3 = MovI(EOssoPessoa::Coluna3), KN = MovI(EOssoPessoa::Pescoco), KH = MovI(EOssoPessoa::Cabeca);
	const FQuat Quer = FRotator(Pitch, Yaw, Roll).Quaternion();
	const FRotator Rel = (Acc[K3].Inverse() * Quer).GetNormalized().Rotator();
	const FRotator Limitado(FMath::Clamp(static_cast<float>(Rel.Pitch), -MOV_CABECA_BAIXO, MOV_CABECA_CIMA),
		FMath::Clamp(static_cast<float>(Rel.Yaw), -MOV_CABECA_YAW, MOV_CABECA_YAW), FMath::Clamp(static_cast<float>(Rel.Roll), -20.f, 20.f));
	const FQuat Total = Limitado.Quaternion();
	const FQuat Pescoco = FQuat::Slerp(FQuat::Identity, Total, MOV_PESCOCO).GetNormalized();
	P.Osso[KN] = Pescoco;
	P.Osso[KH] = (Pescoco.Inverse() * Total).GetNormalized();
	Cinematica(Rig, P, KN);
	Cinematica(Rig, P, KH);
}

FAlvoMao FMotorPessoa::PegaBastao(const FRigPessoa& Rig, int32 L, const FVector& Centro, const FVector& Indicador, float Raio) const
{
	// Mao fechada em volta do bastao: os dedos continuam o antebraco (do ombro para a pegada) por fora do bastao.
	const FVector K = Indicador.GetSafeNormal();
	const FVector Ombro = Pos[MovI(EOssoPessoa::BracoE) + L];
	FVector Dedos = FVector::VectorPlaneProject((Centro - Ombro).GetSafeNormal(), K);
	if (Dedos.SizeSquared() < 1e-4) Dedos = FVector::VectorPlaneProject(FVector::ForwardVector, K);
	Dedos = Dedos.GetSafeNormal();
	const FVector Normal = (FVector::CrossProduct(Dedos, K) * Rig.SinalIndicador[L]).GetSafeNormal();
	FAlvoMao R;
	R.Mao = FRigPessoa::Base(Dedos, Normal);
	R.Palma = Centro - Normal * Raio;
	R.Polo = FVector(-0.6f, L == 0 ? -0.5f : 0.5f, -0.6f).GetSafeNormal();
	R.Fecha = 0.9f;
	R.Polegar = 0.65f;
	return R;
}

FAlvoMao FMotorPessoa::PegaSuperficie(const FVector& InPalma, const FVector& Dedos, const FVector& Normal, const FVector& Polo, float Fecha, float InPolegar)
{
	FAlvoMao R;
	R.Palma = InPalma;
	R.Mao = FRigPessoa::Base(Dedos.GetSafeNormal(), Normal.GetSafeNormal());
	R.Polo = Polo.GetSafeNormal();
	R.Fecha = Fecha;
	R.Polegar = InPolegar;
	return R;
}

// ======================= anim instance =======================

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
		Aplicar(RigCopia.Itens[k], PoseCopia.Osso[k]);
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
		const float AngPol = FMath::DegreesToRadians(CORPO_DOBRA_POLEGAR * FMath::Clamp(PoseCopia.Polegar[Lado], 0.f, 1.f));
		for (int32 i = 0; i < RigCopia.Polegar[Lado].Num(); i++)
			Aplicar(RigCopia.Polegar[Lado][i], FQuat(RigCopia.EixoPolegar[Lado], AngPol * RigCopia.PesoPolegar[Lado][i]));
	}
	return true;
}
