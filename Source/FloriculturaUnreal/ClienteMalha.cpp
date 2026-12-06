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

	// ---------- movimento da malha (cm medidos numa pessoa de 1,70 m; escalam com a altura) ----------
	constexpr float NPCM_REF_ALTURA = 170.f;
	constexpr float NPCM_MEIA_VIDA_MAO = 0.08f;       // s: suavizacao do alvo das maos (troca de gesto sem salto)
	constexpr float NPCM_MEIA_VIDA_OLHAR = 0.11f;     // s: giro da cabeca (chega em ~0,3-0,4 s)
	constexpr float NPCM_OLHAR_CHAO = 8.f;            // graus: andando olha o chao a frente
	constexpr float NPCM_GIRO_PISCA = 28.f;           // graus de virada de cabeca que provocam piscada
	constexpr float NPCM_PISCAR_FECHA = 0.06f, NPCM_PISCAR_FECHADO = 0.03f, NPCM_PISCAR_ABRE = 0.1f;   // s
	constexpr float NPCM_PISCAR_DUPLO = 0.12f;        // chance de piscar duas vezes
	constexpr float NPCM_FALA_GESTO = 0.55f;          // peso do gesticular falando
	constexpr float NPCM_INCLINA_MAO = -14.f;        // graus: maco/buque com as flores um pouco para a frente (= Cliente.cpp)
	constexpr float NPCM_CEL_GIRO = 35.f;            // graus entre o comprido do celular e os dedos (= NPC_CEL_GIRO)
	constexpr float NPCM_CEL_X = 31.f, NPCM_CEL_Y = 4.f, NPCM_CEL_Z = 12.f;   // celular: frente do peito, abaixo do queixo
	constexpr float NPCM_VASO_ALT = 0.58f;            // fracao da altura: maos no vaso (cotovelo ~90 graus)
	constexpr float NPCM_VASO_ABRACO_ALT = 0.52f;
	constexpr float NPCM_VASO_TOPO = 0.86f;           // a planta nao passa do queixo
	constexpr float NPCM_REGAR_ALT = 0.6f;
	constexpr float NPCM_REGADOR_ALCA = 27.5f;        // cm da base do regador ate a alca (= NPC_REGADOR_ALCA)
	constexpr float NPCM_BALCAO = 100.f;              // cm: tampo do balcao do caixa
	// Varrer (referencias: mao dominante no meio do cabo, a outra perto da ponta; varridas curtas e firmes).
	constexpr float NPCM_VARRER_CICLO = 1.15f;        // s por varrida (ida no chao + volta no ar)
	constexpr float NPCM_VARRER_IDA = 0.58f;          // fracao do ciclo com as cerdas puxando no chao
	constexpr float NPCM_VARRER_AMPLITUDE = 20.f;     // cm de cada lado do meio
	constexpr float NPCM_VARRER_LEVANTA = 2.5f;       // cm que as cerdas sobem na volta
	constexpr float NPCM_VARRER_TRONCO = 14.f;        // graus de tronco para a frente
	constexpr float NPCM_VARRER_GIRO = -7.f;          // graus de tronco acompanhando a varrida
	constexpr float NPCM_VARRER_BASE_X = 55.f, NPCM_VARRER_BASE_Y = 16.f;    // cm: meio da varrida (frente, direita)
	constexpr float NPCM_VARRER_TOPO_X = 20.f, NPCM_VARRER_TOPO_Y = -3.f, NPCM_VARRER_TOPO_Z = -2.f;   // mao de cima (peito)
	constexpr float NPCM_VARRER_PONTA = 9.f;          // cm da ponta do cabo ate a mao de cima
	constexpr float NPCM_VARRER_MEIO = 0.47f;         // mao de baixo: fracao do cabo a partir das cerdas
	constexpr float NPCM_VASS_LEVANTA = 7.f;          // cm: andando com a vassoura as cerdas saem do chao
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
	const float EscalaOsso = FMath::Max(0.001f, static_cast<float>((EscOsso.X + EscOsso.Y + EscOsso.Z) / 3.0));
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
	const float AlturaMalha = static_cast<float>(Asset->GetImportedBounds().GetBox().Max.Z);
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
	// Piscar: fecha rapido, fica fechado um instante e abre mais devagar (abrir e ~45% mais lento); mulheres piscam
	// mais (~19 contra ~11 por minuto); as vezes pisca duas vezes; virar a cabeca tambem provoca piscada.
	ProxPiscar -= Dt;
	if (ProxPiscar <= 0.f && Piscando <= 0.f)
	{
		PiscarTotal = NPCM_PISCAR_FECHA + NPCM_PISCAR_FECHADO + NPCM_PISCAR_ABRE;
		Piscando = PiscarTotal;
		ProxPiscar = bFeminino ? FMath::FRandRange(1.6f, 5.f) : FMath::FRandRange(2.5f, 8.f);
		if (FMath::FRand() < NPCM_PISCAR_DUPLO) ProxPiscar = PiscarTotal + 0.12f;
	}
	float Fecha = 0.f;
	if (Piscando > 0.f)
	{
		const float T = PiscarTotal - Piscando;
		if (T < NPCM_PISCAR_FECHA) Fecha = T / NPCM_PISCAR_FECHA;
		else if (T < NPCM_PISCAR_FECHA + NPCM_PISCAR_FECHADO) Fecha = 1.f;
		else Fecha = 1.f - (T - NPCM_PISCAR_FECHA - NPCM_PISCAR_FECHADO) / NPCM_PISCAR_ABRE;
		Fecha = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Fecha, 0.f, 1.f));
		Piscando = FMath::Max(0.f, Piscando - Dt);
	}
	// Olhando para baixo (celular, balcao) a palpebra desce um pouco.
	Fecha = FMath::Max(Fecha, FMath::Clamp(-OlharPitch / 90.f, 0.f, 0.3f));
	MalhaPessoa->SetMorphTarget(TEXT("piscar"), Fecha);
	MalhaPessoa->SetMorphTarget(TEXT("boca_aberta"), 0.45f * Abre);
	MalhaPessoa->SetMorphTarget(TEXT("sorriso"), 0.75f * FMath::Max(0.f, Hm));
	MalhaPessoa->SetMorphTarget(TEXT("triste"), 0.7f * FMath::Clamp(-Hm / 0.5f, 0.f, 1.f) * (Hm > -0.6f ? 1.f : 0.5f));
	MalhaPessoa->SetMorphTarget(TEXT("bravo"), 0.8f * FMath::Clamp((-Hm - 0.45f) / 0.55f, 0.f, 1.f));
}

void ACliente::AnimarMalha(float Dt, float PesoG)
{
	// Movimento da pessoa realista. Ordem: olhar -> corpo (pes presos ao chao, pelve, tronco) -> alvos das maos
	// (balanco livre, pegada do que segura, gesto) suavizados -> IK dos bracos -> cabeca. As posicoes das maos que o
	// motor guarda (Motor.Palma) sao as que AtualizarCarga usa para prender os objetos, no mesmo quadro.
	UAnimPessoa* A = AnimMalha;
	const FRigPessoa& Rig = A->Rig;
	FPosePessoa& P = A->Pose;
	FMotorPessoa& Mo = A->Motor;
	const float H = Altura;
	const float Es = H / NPCM_REF_ALTURA;
	const EPega Pose = PegaPose();
	const FTransform Ator = GetActorTransform();
	const float W = FMath::Min(1.f, Mo.Intensidade);
	const int32 KCab = static_cast<int32>(EOssoPessoa::Cabeca);

	// ---------- varrer: ciclo (antes do corpo: o tronco acompanha a varrida) ----------
	const bool bVarrendo = GestoAtual == EGesto::Varrer && PegaAtual == EPega::Vassoura;
	FMolaPessoa::Escalar(VarrerPeso, VarrerPesoV, bVarrendo ? PesoG : 0.f, 0.18f, Dt);
	const float Wv = FMath::Clamp(VarrerPeso, 0.f, 1.f);
	if (Wv > 0.01f) VarrerFase = FMath::Frac(VarrerFase + Dt / NPCM_VARRER_CICLO);
	float Sv = 0.f, LevantaV = 0.f;
	if (VarrerFase < NPCM_VARRER_IDA) Sv = -1.f + 2.f * FMath::SmoothStep(0.f, 1.f, VarrerFase / NPCM_VARRER_IDA);
	else
	{
		const float R = (VarrerFase - NPCM_VARRER_IDA) / (1.f - NPCM_VARRER_IDA);
		Sv = 1.f - 2.f * FMath::SmoothStep(0.f, 1.f, R);
		LevantaV = NPCM_VARRER_LEVANTA * FMath::Sin(UE_PI * R);
	}

	// ---------- olhar ----------
	auto Mirar = [&](const FVector& PontoMundo, float& OutYaw, float& OutPitch)
	{
		const FVector Olhos = Mo.bIniciado ? Mo.Pos[KCab] + FVector(9.f * Es, 0.f, 7.f * Es) : Rig.PosNeutra[KCab];
		const FVector L = Ator.InverseTransformPosition(PontoMundo) - Olhos;
		OutYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(L.Y, L.X)));
		OutPitch = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(L.Z, FMath::Max(1.0, L.Size2D()))));
	};
	float AlvoYaw = 0.f, AlvoPitch = -NPCM_OLHAR_CHAO * W;   // andando olha um pouco o chao a frente
	if (TempoCabeca > 0.f)
	{
		TempoCabeca -= Dt;
		Mirar(AlvoCabeca, AlvoYaw, AlvoPitch);
	}
	else
	{
		ProxEspiada -= Dt;
		if (ProxEspiada <= 0.f) EscolherEspiada();
		float EY = EspiadaYaw, EP = EspiadaPitch;
		if (bEspiadaPonto)
		{
			Mirar(EspiadaPonto, EY, EP);
			if (FMath::Abs(EY) > 100.f) EY = EP = 0.f;   // passou para tras: deixa
		}
		AlvoYaw = EY * (1.f - 0.6f * W);
		AlvoPitch += EP * (1.f - 0.6f * W);
	}
	// Gestos que pedem os olhos nas maos (relogio, celular, escrever, cobrar, varrer, regar): mais tarde, pela palma.
	float CabP = 0.f, CabY = 0.f, CabR = 0.f;
	switch (GestoAtual)
	{
	case EGesto::Falar: CabP = 3.f * FMath::Sin(Tempo * 6.f); break;
	case EGesto::Acenar: CabR = 4.f; break;
	case EGesto::Palmas: CabP = 6.f; break;
	case EGesto::Polegar: CabP = 4.f * FMath::Sin(Tempo * 7.f); break;
	case EGesto::Decepcao: CabR = 8.f; CabP = -5.f; break;
	case EGesto::Bravo: CabY = GestoT < 1.3f ? 12.f * FMath::Sin(Tempo * 7.f) : 0.f; break;
	case EGesto::Alcancar: CabP = 8.f; break;
	case EGesto::Agachar: CabP = -25.f; break;
	default: break;
	}
	CabP *= PesoG;
	CabY *= PesoG;
	CabR *= PesoG;
	AlvoYaw = FMath::Clamp(AlvoYaw, -100.f, 100.f);
	AlvoPitch = FMath::Clamp(AlvoPitch, -55.f, 30.f);

	// ---------- corpo ----------
	FEntradaMotor E;
	E.Ator = Ator;
	E.Vel = VelMundo;
	E.VelNormal = VelocidadeAndar * FatorAndar;
	E.Altura = H;
	E.Idade01 = Idade == EIdade::Idoso ? 1.f : (Idade == EIdade::Adulto ? 0.25f : 0.f);
	E.Energia = Personalidade == EPersonalidade::Apressado ? 1.2f : (Personalidade == EPersonalidade::Paciente ? 0.9f : 1.f);
	E.Curvatura = Curvatura;
	E.bGirando = bGirar;
	E.bFeminino = bFeminino;
	E.Salto = Pulo > 0.f ? FMath::Abs(FMath::Sin(Tempo * 9.f)) * 5.f * FMath::Min(1.f, Pulo * 2.f) : 0.f;
	E.Agacha = GestoAtual == EGesto::Agachar ? PesoG : 0.f;
	E.OmbroSobe = GestoAtual == EGesto::Decepcao ? 2.5f * PesoG : 0.f;
	if (GestoAtual == EGesto::Alcancar) E.TroncoP -= 6.f * PesoG;
	if (GestoAtual == EGesto::Bravo) E.TroncoP += 2.f * PesoG;
	E.TroncoP -= NPCM_VARRER_TRONCO * Wv;
	E.TroncoY += NPCM_VARRER_GIRO * Wv * Sv;
	E.Agacha = FMath::Max(E.Agacha, 0.06f * Wv);
	E.OlharYaw = OlharYaw;
	E.OlharPitch = OlharPitch;
	const bool bPendurada = Pose == EPega::Sacola || Pose == EPega::Regador;
	E.BalancoBraco[0] = bAcessorio ? 0.5f : 1.f;
	E.BalancoBraco[1] = bPendurada ? 0.45f : 1.f;
	Mo.Corpo(Rig, P, E, Dt);

	// ---------- alvos das maos ----------
	const int32 K3 = static_cast<int32>(EOssoPessoa::Coluna3);
	const FVector C3 = Mo.Pos[K3];
	const FQuat Peito = Mo.Acc[K3];
	auto NoPeito = [&](float X, float Y, float Z) { return C3 + Peito.RotateVector(FVector(X, Y, Z) * Es); };
	auto DirPeito = [&](float X, float Y, float Z) { return Peito.RotateVector(FVector(X, Y, Z)).GetSafeNormal(); };
	auto Sup = [&](const FVector& Palma, const FVector& Dedos, const FVector& Normal, const FVector& Polo, float Fecha, float Pol)
	{
		return FMotorPessoa::PegaSuperficie(Palma, Dedos, Normal, Polo, Fecha, Pol);
	};
	const FAlvoMao Livre[2] = { Mo.BracoLivre(Rig, 0, E, Dt), Mo.BracoLivre(Rig, 1, E, Dt) };
	FAlvoMao Alvo[2] = { Livre[0], Livre[1] };
	bool bOcupada[2] = { false, false };
	float PesoP = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(PesoPega, 0.f, 1.f));

	// O que segura (pegada certa para cada coisa; o objeto e posto pelas palmas em AtualizarCarga).
	VassouraDuas = 0.f;
	if (PesoP > 0.01f)
	{
		FAlvoMao G[2] = { Livre[0], Livre[1] };
		switch (Pose)
		{
		case EPega::Vaso:
		{
			// Duas maos dos lados do vaso, palmas viradas para ele, dedos para a frente e para baixo; vaso grande:
			// abraca por baixo, mais perto do corpo. A planta nunca sobe ate o rosto.
			const bool bAbraca = DiamVaso > 22.f || AltPlanta > 90.f;
			float Z = (bAbraca ? NPCM_VASO_ABRACO_ALT : NPCM_VASO_ALT) * H;
			Z = FMath::Clamp(FMath::Min(Z, NPCM_VASO_TOPO * H - (AltPlanta - BaseVaso - AltVaso * 0.5f)), 0.4f * H, Z);
			const float X = (bAbraca ? 24.f : 27.f) * Es + DiamVaso * 0.45f;
			for (int32 L = 0; L < 2; L++)
			{
				const float S = L == 0 ? -1.f : 1.f;
				if (bAbraca)
					G[L] = Sup(FVector(X, S * DiamVaso * 0.42f, Z - AltVaso * 0.2f), FVector(1.f, -S * 0.25f, -0.15f), FVector(0.f, -S * 0.6f, 0.8f),
						FVector(-0.5f, S * 0.8f, -0.3f), 0.4f, 0.3f);
				else
					G[L] = Sup(FVector(X, S * (DiamVaso * 0.5f + 1.2f), Z), FVector(0.55f, 0.f, -0.83f), FVector(0.f, -S, 0.f),
						FVector(-0.6f, S * 0.7f, -0.4f), 0.35f, 0.3f);
				bOcupada[L] = true;
			}
			break;
		}
		case EPega::Maco:
		case EPega::Buque:
		{
			// Uma mao fechada nas hastes ("tocha"): antebraco para a frente, hastes em pe, flores um pouco a frente.
			const FVector Hastes = FRotator(NPCM_INCLINA_MAO, 0.f, 0.f).RotateVector(FVector::UpVector);
			const FVector Centro = Pose == EPega::Buque ? NoPeito(24.f, 13.f, -17.f) : NoPeito(25.f, 14.f, -22.f);
			G[1] = Mo.PegaBastao(Rig, 1, Centro, Hastes, RAIO_PEGA_HASTES);
			bOcupada[1] = true;
			break;
		}
		case EPega::Sacola:
		case EPega::Regador:
		{
			// Pendurado pela alca (gancho dos dedos): braco quase esticado, um pouco aberto; balanco do braco menor.
			const float Frente = Pose == EPega::Regador ? 6.f * Es : 0.f;
			const FVector Centro = Livre[1].Palma + FVector(2.f + Frente, 2.5f * Es, -1.f);
			G[1] = Mo.PegaBastao(Rig, 1, Centro, FVector::ForwardVector, RAIO_PEGA_ALCA);
			G[1].Polo = FVector(-1.f, 0.35f, 0.f).GetSafeNormal();
			if (Pose == EPega::Regador && GestoAtual == EGesto::Regar)
			{
				FAlvoMao Regando = Mo.PegaBastao(Rig, 1, FVector(40.f * Es, 16.f * Es, NPCM_REGAR_ALT * H), FVector::ForwardVector, RAIO_PEGA_ALCA);
				Regando.Polo = FVector(-0.4f, 0.8f, -0.5f).GetSafeNormal();
				G[1] = FAlvoMao::Misturar(G[1], Regando, PesoG);
			}
			bOcupada[1] = true;
			break;
		}
		case EPega::PostIt:
			G[1] = Sup(NoPeito(26.f, 10.f, -14.f), DirPeito(0.7f, -0.3f, 0.2f), DirPeito(0.f, -0.3f, 0.95f), FVector(-0.5f, 0.7f, -0.5f), 0.55f, 0.7f);
			bOcupada[1] = true;
			break;
		case EPega::Vassoura:
		{
			// Parada/andando: so a mao direita no cabo, vassoura quase em pe do lado direito (cerdas no chao parado,
			// um pouco no ar andando). Varrendo: mao esquerda perto da ponta, direita no meio do cabo; as cerdas
			// vao e voltam em arco curto na frente (ida no chao, volta no ar), o tronco inclina e gira junto.
			const float Encaixe = VASS_ENCAIXE * H, Cabo = VASS_CABO * H;
			const float LevantaAnda = NPCM_VASS_LEVANTA * FMath::Clamp(Mo.Vel / 60.f, 0.f, 1.f);
			const FVector EixoSegura = FVector(-0.12f, -0.16f, 1.f).GetSafeNormal();
			const FVector EncaixeSegura(14.f * Es, 30.f * Es, Encaixe + LevantaAnda);
			const float AltMao = 0.55f * H;
			const FVector PegaSegura = EncaixeSegura + EixoSegura * ((AltMao - EncaixeSegura.Z) / EixoSegura.Z);
			FAlvoMao Segura = Mo.PegaBastao(Rig, 1, PegaSegura, EixoSegura, RAIO_PEGA_CABO);
			// Varrendo (referencial do ator).
			const FVector Topo0 = NoPeito(NPCM_VARRER_TOPO_X, NPCM_VARRER_TOPO_Y, NPCM_VARRER_TOPO_Z);
			const FVector Base0(NPCM_VARRER_BASE_X * Es, NPCM_VARRER_BASE_Y * Es, 0.f);
			const FVector Largura = FVector(Topo0.X - Base0.X, Topo0.Y - Base0.Y, 0.f).GetSafeNormal();
			const FVector Golpe = FVector::CrossProduct(FVector::UpVector, Largura).GetSafeNormal();
			FVector Cerdas = Base0 + Golpe * (NPCM_VARRER_AMPLITUDE * Es * Sv) - Largura * (4.f * Es * (1.f - Sv * Sv));
			Cerdas.Z = Encaixe + LevantaV;
			const FVector Topo = Topo0 - Golpe * (NPCM_VARRER_AMPLITUDE * 0.15f * Es * Sv);
			const FVector Eixo = (Topo - Cerdas).GetSafeNormal();
			const FAlvoMao Cima = Mo.PegaBastao(Rig, 0, Cerdas + Eixo * (Cabo - NPCM_VARRER_PONTA * Es), Eixo, RAIO_PEGA_CABO);
			const FAlvoMao Meio = Mo.PegaBastao(Rig, 1, Cerdas + Eixo * (Cabo * NPCM_VARRER_MEIO), Eixo, RAIO_PEGA_CABO);
			G[1] = FAlvoMao::Misturar(Segura, Meio, Wv);
			G[0] = FAlvoMao::Misturar(Livre[0], Cima, Wv);
			bOcupada[1] = true;
			bOcupada[0] = Wv > 0.05f;
			VassouraEixo = FMath::Lerp(EixoSegura, Eixo, static_cast<double>(Wv)).GetSafeNormal();
			VassouraDuas = Wv;
			VassouraLevanta = FMath::Lerp(LevantaAnda, LevantaV, Wv);
			break;
		}
		default:
			break;
		}
		// Acessorio comprado junto: mao esquerda pela alca/borda, pendurado.
		if (bAcessorio && !bOcupada[0])
		{
			G[0] = Mo.PegaBastao(Rig, 0, Livre[0].Palma + FVector(2.f, -2.5f * Es, -1.f), FVector::ForwardVector, RAIO_PEGA_ALCA);
			G[0].Polo = FVector(-1.f, -0.35f, 0.f).GetSafeNormal();
			bOcupada[0] = true;
		}
		for (int32 L = 0; L < 2; L++)
			if (bOcupada[L]) Alvo[L] = FAlvoMao::Misturar(Livre[L], G[L], PesoP);
	}

	// Gestos (so nas maos livres) e o que os olhos acompanham.
	FVector OlharMao = FVector::ZeroVector;
	float PesoOlharMao = 0.f;
	if (PesoG > 0.01f)
	{
		FAlvoMao G[2] = { Alvo[0], Alvo[1] };
		bool bUsa[2] = { false, false };
		const float Tg = Tempo;
		switch (GestoAtual)
		{
		case EGesto::Falar:
		{
			const float Batida = FMath::Pow(FMath::Abs(FMath::Sin(Tg * 3.7f)), 3.f);
			G[1] = Sup(NoPeito(26.f + 3.f * FMath::Sin(Tg * 2.1f), 15.f, -20.f + 5.f * Batida), DirPeito(0.85f, -0.45f, 0.15f), DirPeito(-0.15f, -0.35f, 0.92f),
				FVector(-0.5f, 0.6f, -0.6f), 0.3f, 0.15f);
			G[0] = FAlvoMao::Misturar(Alvo[0], Sup(NoPeito(22.f, -15.f, -26.f + 3.f * FMath::Sin(Tg * 2.9f)), DirPeito(0.85f, 0.45f, 0.1f), DirPeito(-0.15f, 0.35f, 0.92f),
				FVector(-0.5f, -0.6f, -0.6f), 0.3f, 0.15f), 0.6f);
			bUsa[0] = bUsa[1] = true;
			break;
		}
		case EGesto::Acenar:
		{
			const float Ang = FMath::DegreesToRadians(20.f * FMath::Sin(Tg * 11.f));
			G[1] = Sup(NoPeito(18.f, 30.f + 6.f * FMath::Sin(Ang), 30.f), DirPeito(0.1f, FMath::Sin(Ang), FMath::Cos(Ang)), DirPeito(1.f, 0.f, 0.f),
				DirPeito(0.f, 1.f, -1.f), 0.1f, 0.05f);
			bUsa[1] = true;
			break;
		}
		case EGesto::Palmas:
		{
			const float Meia = 1.5f + 8.f * (0.5f + 0.5f * FMath::Sin(Tg * 15.f));
			for (int32 L = 0; L < 2; L++)
			{
				const float S = L == 0 ? -1.f : 1.f;
				G[L] = Sup(NoPeito(30.f, S * Meia, -8.f), DirPeito(0.65f, 0.f, 0.76f), DirPeito(0.f, -S, 0.f), FVector(-0.4f, S * 0.8f, -0.5f), 0.15f, 0.1f);
				bUsa[L] = true;
			}
			Pulo = FMath::Max(Pulo, 0.3f);
			break;
		}
		case EGesto::Polegar:
		{
			const FVector Dedos = DirPeito(1.f, -0.15f, 0.f);
			const FVector Normal = (FVector::CrossProduct(Dedos, FVector::UpVector) * Rig.SinalIndicador[1]).GetSafeNormal();
			G[1] = Sup(NoPeito(30.f, 13.f, -10.f), Dedos, Normal, FVector(-0.5f, 0.6f, -0.6f), 1.f, 0.f);
			bUsa[1] = true;
			break;
		}
		case EGesto::Decepcao:
			for (int32 L = 0; L < 2; L++)
			{
				const float S = L == 0 ? -1.f : 1.f;
				G[L] = Sup(NoPeito(20.f, S * 30.f, -30.f), DirPeito(0.5f, S * 0.85f, 0.f), DirPeito(0.f, 0.f, 1.f), FVector(-0.4f, S, -0.4f), 0.15f, 0.1f);
				bUsa[L] = true;
			}
			break;
		case EGesto::Bravo:
			// Bracos cruzados: cada mao no braco do outro lado, perto do cotovelo.
			G[0] = Sup(NoPeito(15.f, 18.f, -18.f), DirPeito(-0.2f, 1.f, 0.3f), DirPeito(-0.95f, 0.f, 0.3f), FVector(-0.2f, -1.f, -0.6f), 0.45f, 0.3f);
			G[1] = Sup(NoPeito(18.f, -17.f, -12.f), DirPeito(-0.2f, -1.f, 0.3f), DirPeito(-0.95f, 0.f, 0.3f), FVector(-0.2f, 1.f, -0.6f), 0.45f, 0.3f);
			bUsa[0] = bUsa[1] = true;
			break;
		case EGesto::Relogio:
			G[0] = Sup(NoPeito(28.f, 2.f, -4.f), DirPeito(0.15f, 1.f, 0.f), DirPeito(0.f, 0.f, -1.f), FVector(-0.3f, -1.f, -0.6f), 0.4f, 0.3f);
			bUsa[0] = true;
			OlharMao = G[0].Palma;
			PesoOlharMao = 1.f;
			break;
		case EGesto::Celular:
		{
			// Celular na altura do peito, tela virada para os olhos; dedos abracam a borda, polegar na tela.
			const FVector Tela = NoPeito(NPCM_CEL_X, NPCM_CEL_Y, NPCM_CEL_Z);
			const FVector Olhos = Mo.Pos[KCab] + FVector(9.f * Es, 0.f, 7.f * Es);
			const FVector Normal = (Olhos - Tela).GetSafeNormal();
			const FVector Comprido = FVector::VectorPlaneProject(DirPeito(0.85f, 0.f, 0.52f), Normal).GetSafeNormal();
			const FVector Dedos = FQuat(Normal, FMath::DegreesToRadians(-NPCM_CEL_GIRO)).RotateVector(Comprido);
			G[1] = Sup(Tela - Normal * 1.5f - Comprido * 2.f, Dedos, Normal, DirPeito(-0.3f, 0.8f, -1.f), 0.62f,
				0.12f + 0.12f * FMath::Max(0.f, FMath::Sin(Tg * 2.3f)));
			bUsa[1] = true;
			OlharMao = Tela;
			PesoOlharMao = 1.f;
			break;
		}
		case EGesto::Escrever:
			G[0] = Sup(NoPeito(27.f, -5.f, -16.f), DirPeito(0.55f, 0.83f, 0.f), DirPeito(0.f, 0.15f, 1.f), FVector(-0.4f, -0.8f, -0.5f), 0.25f, 0.2f);
			G[1] = Sup(NoPeito(30.f + 2.f * FMath::Cos(Tg * 7.f), 5.f + 3.f * FMath::Sin(Tg * 7.f), -11.f), DirPeito(0.6f, -0.5f, -0.6f), DirPeito(0.f, -1.f, 0.f),
				FVector(-0.4f, 0.8f, -0.5f), 0.75f, 0.6f);
			bUsa[0] = bUsa[1] = true;
			OlharMao = G[0].Palma;
			PesoOlharMao = 1.f;
			break;
		case EGesto::Cobrar:
			for (int32 L = 0; L < 2; L++)
			{
				const float S = L == 0 ? -1.f : 1.f;
				const float Toque = L == 1 ? 2.f * FMath::Abs(FMath::Sin(Tg * 11.f)) : 0.f;
				G[L] = Sup(FVector(38.f * Es, S * 10.f * Es, NPCM_BALCAO + 4.f + Toque), FVector(1.f, 0.f, -0.25f), FVector(0.f, 0.f, -1.f), FVector(-0.5f, S * 0.8f, -0.3f), 0.35f, 0.3f);
				bUsa[L] = true;
			}
			OlharMao = (G[0].Palma + G[1].Palma) * 0.5f;
			PesoOlharMao = 1.f;
			break;
		case EGesto::Alcancar:
			G[1] = Sup(NoPeito(55.f + 5.f * FMath::Sin(Tg * 2.f), 12.f, 8.f), DirPeito(1.f, -0.1f, 0.2f), DirPeito(0.f, -1.f, 0.f), FVector(-0.3f, 0.8f, -0.6f), 0.45f, 0.3f);
			G[0] = Sup(NoPeito(35.f, -10.f, -15.f + 4.f * FMath::Sin(Tg * 2.3f + 1.f)), DirPeito(1.f, 0.1f, -0.2f), DirPeito(0.f, 1.f, 0.f), FVector(-0.3f, -0.8f, -0.6f), 0.4f, 0.3f);
			bUsa[0] = bUsa[1] = true;
			break;
		case EGesto::Agachar:
			for (int32 L = 0; L < 2; L++)
			{
				const float S = L == 0 ? -1.f : 1.f;
				const float Mexe = L == 1 ? 6.f * FMath::Sin(Tg * 2.f) : 0.f;
				G[L] = Sup(FVector((45.f + Mexe) * Es, S * 15.f * Es, 0.22f * H), FVector(0.5f, 0.f, -0.85f), FVector(0.f, -S, 0.f), FVector(-0.3f, S * 0.8f, 0.f), 0.45f, 0.3f);
				bUsa[L] = true;
			}
			break;
		case EGesto::Entregar:
			for (int32 L = 0; L < 2; L++)
			{
				const float S = L == 0 ? -1.f : 1.f;
				G[L] = Sup(FVector(44.f * Es, S * 11.f * Es, NPCM_BALCAO), FVector(1.f, 0.f, 0.f), FVector(0.f, -S * 0.7f, 0.7f), FVector(-0.4f, S * 0.8f, -0.4f), 0.35f, 0.3f);
				bUsa[L] = true;
			}
			OlharMao = (G[0].Palma + G[1].Palma) * 0.5f;
			PesoOlharMao = 1.f;
			break;
		case EGesto::Varrer:
			OlharMao = FVector(NPCM_VARRER_BASE_X * Es + 20.f, NPCM_VARRER_BASE_Y * Es, 0.f);
			PesoOlharMao = 0.7f * Wv;
			break;
		case EGesto::Regar:
			OlharMao = FVector(60.f * Es, 15.f * Es, 0.45f * H);
			PesoOlharMao = 1.f;
			break;
		default:
			break;
		}
		for (int32 L = 0; L < 2; L++)
			if (bUsa[L] && !bOcupada[L]) Alvo[L] = FAlvoMao::Misturar(Alvo[L], G[L], PesoG);
	}
	// Falando sem gesto: a mao livre acompanha a fala com batidas pequenas (gesticular de quem conversa).
	const bool bFalando = Tempo < FalaFim && GestoAtual == EGesto::Nenhum && !bOcupada[1] && W < 0.3f;
	FMolaPessoa::Escalar(FalaPeso, FalaPesoV, bFalando ? NPCM_FALA_GESTO : 0.f, 0.25f, Dt);
	if (FalaPeso > 0.01f && !bOcupada[1])
	{
		const float Batida = FMath::Pow(FMath::Abs(FMath::Sin(Tempo * 3.3f + 0.7f)), 3.f);
		const FAlvoMao Fala = Sup(NoPeito(22.f, 14.f, -24.f + 4.f * Batida), DirPeito(0.85f, -0.4f, 0.1f), DirPeito(-0.1f, -0.4f, 0.9f), FVector(-0.5f, 0.6f, -0.6f), 0.3f, 0.2f);
		Alvo[1] = FAlvoMao::Misturar(Alvo[1], Fala, FalaPeso);
	}
	// Celular so na mao direita livre.
	if (GrupoCelular) GrupoCelular->SetVisibility(GestoAtual == EGesto::Celular && !bOcupada[1], true);

	// ---------- IK dos bracos (direita primeiro: a esquerda pode apoiar o regador que ela segura) ----------
	Mo.Braco(Rig, P, 1, Mo.Suavizar(1, Alvo[1], NPCM_MEIA_VIDA_MAO, Dt));
	if (Pose == EPega::Regador && GestoAtual == EGesto::Regar && PesoG > 0.01f && !bAcessorio)
	{
		// Regando: a esquerda segura o fundo do regador por tras (o regador gira na mao direita como em AtualizarCarga).
		const FQuat Giro = FRotator(-32.f * PesoG, 0.f, 0.f).Quaternion();
		const FVector Alca = Mo.Palma[1] + Mo.NormalPalma(Rig, 1) * RAIO_PEGA_ALCA;
		const FVector Fundo = Alca - Giro.RotateVector(FVector(0.f, 0.f, NPCM_REGADOR_ALCA)) + Giro.RotateVector(FVector(-9.5f, 0.f, 6.f));
		const FVector Normal = Giro.RotateVector(FVector(1.f, 0.f, -0.2f)).GetSafeNormal();
		const FAlvoMao Apoio = Sup(Fundo - Normal * 1.2f, Giro.RotateVector(FVector(0.f, 1.f, 0.3f)), Normal, FVector(-0.4f, -0.8f, -0.6f), 0.4f, 0.3f);
		Alvo[0] = FAlvoMao::Misturar(Alvo[0], Apoio, PesoG);
	}
	Mo.Braco(Rig, P, 0, Mo.Suavizar(0, Alvo[0], NPCM_MEIA_VIDA_MAO, Dt));

	// ---------- cabeca ----------
	if (PesoOlharMao > 0.01f)
	{
		float MY = 0.f, MP = 0.f;
		Mirar(Ator.TransformPosition(OlharMao), MY, MP);
		const float Pm = PesoOlharMao * PesoG;
		AlvoYaw = FMath::Lerp(AlvoYaw, MY, Pm);
		AlvoPitch = FMath::Lerp(AlvoPitch, FMath::Clamp(MP, -55.f, 30.f), Pm);
	}
	// Virada grande de cabeca: pisca junto (como gente de verdade).
	if (FMath::Abs(AlvoYaw - UltimoAlvoYaw) > NPCM_GIRO_PISCA) ProxPiscar = FMath::Min(ProxPiscar, 0.03f);
	UltimoAlvoYaw = AlvoYaw;
	FMolaPessoa::Escalar(OlharYaw, OlharYawV, AlvoYaw, NPCM_MEIA_VIDA_OLHAR, Dt);
	FMolaPessoa::Escalar(OlharPitch, OlharPitchV, AlvoPitch, NPCM_MEIA_VIDA_OLHAR, Dt);
	Mo.Cabeca(Rig, P, OlharYaw + CabY, OlharPitch + CabP, CabR);
}
