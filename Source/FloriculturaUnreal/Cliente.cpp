// Pessoas da floricultura (clientes, ajudante de atendimento, operador da doca): corpo procedural e animacao.
// Proporcoes pela altura H (Drillis e Contini): tornozelo 0,039H, joelho 0,285H, quadril 0,53H, ombro 0,818H,
// queixo 0,87H, cabeca 0,13H (1/7,5); braco 0,186H, antebraco 0,146H, mao 0,108H, coxa 0,245H, canela 0,246H.
// Marcha (Perry): apoio 60% / balanco 40%; quadril +25 a -20 graus; joelho ~15 no apoio e ~60 no balanco;
// pelve gira ~5 graus e inclina ~3; tronco contra-gira; o centro do corpo sobe e desce ~4 cm (aqui sai sozinho:
// a altura da pelve e a da perna de apoio). Cadencia ~105 passos/min com passo de 0,4H.
#include "Cliente.h"
#include "CorpoPessoa.h"
#include "MundoFlor.h"
#include "Components/SkeletalMeshComponent.h"
#include "HastesCorte.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "CollisionQueryParams.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// Formas basicas do kit (malhas de 100 cm, pivo no centro).
	constexpr int32 NPC_CUBO = 0, NPC_CILINDRO = 1, NPC_ESFERA = 2, NPC_CONE = 3, NPC_PLANO = 4;
	constexpr int32 NPC_LADOS = 18;                    // segmentos das malhas de revolucao (tronco, saia, casaco)
	constexpr float NPC_PASSO = 0.40f;                 // comprimento do passo em fracao da altura
	constexpr float NPC_RESPIRA = 4.2f;                // segundos por respiracao (~14 por minuto)
	constexpr float NPC_ROSTO_ALCANCE = 1500.f;        // cm: mais longe que isso o rosto nao anima
	constexpr float NPC_LOD_1 = 1200.f, NPC_LOD_2 = 2500.f, NPC_LOD_3 = 6000.f;   // cm: animacao a cada 1, 2, 3, 8 quadros
	constexpr float NPC_BALAO_ALCANCE = 1600.f;        // cm: balao de fala so aparece perto
	constexpr float NPC_LETRA = 7.f;                   // cm, altura da letra do balao
	constexpr int32 NPC_LETRAS_LINHA = 26;
	constexpr float NPC_GIRO_ANDANDO = 300.f;          // graus/s
	constexpr float NPC_GIRO_PARADO = 130.f;          // graus/s (os pes acompanham com passinhos)
	constexpr float NPC_GIRO_FREIO = 4.f;             // graus/s por grau que falta: o giro desacelera no fim
	constexpr float NPC_ESPIADA_MIN = 1.8f, NPC_ESPIADA_MAX = 5.f;   // s entre espiadas
	constexpr float NPC_ESPIADA_FRENTE = 0.3f;        // chance de so olhar para a frente
	constexpr float NPC_ESPIADA_PESSOA = 0.4f;        // chance de olhar alguem perto
	constexpr float NPC_ESPIADA_ALCANCE = 450.f;      // cm

	// Paletas fixas (o AMundoFlor guarda um material por cor; paleta fechada = poucos materiais).
	const TCHAR* NPC_PELES[] = { TEXT("#f6d5b8"), TEXT("#efc4a0"), TEXT("#e3b083"), TEXT("#d39a6a"), TEXT("#b97a4f"), TEXT("#9a6240"), TEXT("#7a4a2e"), TEXT("#55321f") };
	const TCHAR* NPC_CABELOS[] = { TEXT("#16110e"), TEXT("#2b1d14"), TEXT("#4a2c17"), TEXT("#6e4426"), TEXT("#a0522d"), TEXT("#c9a26b"), TEXT("#e1c38a") };
	const TCHAR* NPC_GRISALHOS[] = { TEXT("#8a8784"), TEXT("#b5b2ad"), TEXT("#dcdad5"), TEXT("#f0efea") };
	const TCHAR* NPC_CAMISAS[] = { TEXT("#c0392b"), TEXT("#2471a3"), TEXT("#229954"), TEXT("#d68910"), TEXT("#7d3c98"), TEXT("#17a589"), TEXT("#f2f2f2"), TEXT("#f5b7b1"), TEXT("#aed6f1"), TEXT("#f9e79f"), TEXT("#34495e"), TEXT("#e67e22"), TEXT("#d98880"), TEXT("#a9dfbf") };
	const TCHAR* NPC_CALCAS[] = { TEXT("#2c3e50"), TEXT("#1f3a5f"), TEXT("#3b5b85"), TEXT("#5d4037"), TEXT("#212121"), TEXT("#7f8c8d"), TEXT("#c2b280") };
	const TCHAR* NPC_SAIAS[] = { TEXT("#8e44ad"), TEXT("#c0392b"), TEXT("#1f3a5f"), TEXT("#f1948a"), TEXT("#2e4053"), TEXT("#d4ac0d"), TEXT("#48c9b0"), TEXT("#f8f9f9") };
	const TCHAR* NPC_VESTIDOS[] = { TEXT("#e74c3c"), TEXT("#f7dc6f"), TEXT("#5dade2"), TEXT("#f1948a"), TEXT("#58d68d"), TEXT("#af7ac5"), TEXT("#fdfefe"), TEXT("#273746") };
	const TCHAR* NPC_CASACOS[] = { TEXT("#5d4037"), TEXT("#2c3e50"), TEXT("#7b241c"), TEXT("#1e8449"), TEXT("#839192"), TEXT("#b9770e"), TEXT("#283747"), TEXT("#d5c4a1") };
	const TCHAR* NPC_SAPATOS[] = { TEXT("#1b1b1b"), TEXT("#3e2723"), TEXT("#f2f2f2"), TEXT("#7b5e3b"), TEXT("#922b21"), TEXT("#34495e") };
	const TCHAR* NPC_IRIS[] = { TEXT("#3b2414"), TEXT("#2b1a0f"), TEXT("#3c5a2c"), TEXT("#3a5f8a"), TEXT("#1a1a1a") };
	const TCHAR* NPC_BOLSAS[] = { TEXT("#7b3f00"), TEXT("#1b1b1b"), TEXT("#c0392b"), TEXT("#d4ac0d"), TEXT("#f5f5dc"), TEXT("#5b2c6f") };
	const TCHAR* NPC_SACOLAS[] = { TEXT("#c49a6c"), TEXT("#f4f6f7"), TEXT("#e74c3c"), TEXT("#27ae60") };

	const TCHAR* NPC_NOMES_F[] = { TEXT("Ana"), TEXT("Julia"), TEXT("Mariana"), TEXT("Camila"), TEXT("Fernanda"), TEXT("Patricia"), TEXT("Aline"), TEXT("Leticia"), TEXT("Vanessa"), TEXT("Carla"), TEXT("Gabriela"), TEXT("Beatriz"), TEXT("Larissa"), TEXT("Daniela"), TEXT("Tatiane"), TEXT("Priscila") };
	const TCHAR* NPC_NOMES_M[] = { TEXT("Joao"), TEXT("Pedro"), TEXT("Lucas"), TEXT("Rafael"), TEXT("Gustavo"), TEXT("Felipe"), TEXT("Bruno"), TEXT("Diego"), TEXT("Marcelo"), TEXT("Rodrigo"), TEXT("Thiago"), TEXT("Eduardo"), TEXT("Vinicius"), TEXT("Matheus"), TEXT("Leandro"), TEXT("Fabio") };
	const TCHAR* NPC_NOMES_IDOSA[] = { TEXT("Dona Lurdes"), TEXT("Dona Neusa"), TEXT("Dona Cleusa"), TEXT("Dona Ivone"), TEXT("Dona Marlene"), TEXT("Dona Ilse"), TEXT("Dona Terezinha"), TEXT("Dona Erica") };
	const TCHAR* NPC_NOMES_IDOSO[] = { TEXT("Seu Valdir"), TEXT("Seu Arno"), TEXT("Seu Osmar"), TEXT("Seu Ernesto"), TEXT("Seu Lauro"), TEXT("Seu Nelson"), TEXT("Seu Darci"), TEXT("Seu Ivo") };
	const TCHAR* NPC_OCASIOES[] = { TEXT("aniversario"), TEXT("namoro"), TEXT("casamento"), TEXT("formatura"), TEXT("condolencias"), TEXT("maes"), TEXT("agradecimento"), TEXT("desculpas"), TEXT("melhoras"), TEXT("so porque sim") };
	const TCHAR* NPC_CORES[] = { TEXT("vermelho"), TEXT("branco"), TEXT("rosa"), TEXT("amarelo"), TEXT("laranja"), TEXT("roxo") };

	// Uniforme da floricultura (mesmo verde da fachada).
	const TCHAR* NPC_AVENTAL = TEXT("#2f7a3a");
	const TCHAR* NPC_UNIFORME = TEXT("#f4f1ea");

	/** Aproximacao de normal padrao (soma de 3 uniformes), media 0 e desvio ~1. */
	float NPC_Normal(FRandomStream& R) { return (R.FRand() + R.FRand() + R.FRand() - 1.5f) * 2.f; }

	/** Sino gaussiano numa fase ciclica 0..1 (curvas da marcha). */
	float NPC_Sino(float T, float Centro, float Largura)
	{
		float D = FMath::Abs(T - Centro);
		D = FMath::Min(D, 1.f - D);
		return FMath::Exp(-(D / Largura) * (D / Largura));
	}

	template <int32 N>
	const TCHAR* NPC_Sortear(FRandomStream& R, const TCHAR* (&Lista)[N]) { return Lista[R.RandHelper(N)]; }

	/**
	 * Angulos dos dois bracos (graus): ombro pitch/yaw/abertura, cotovelo e pulso. Indice 0 esquerda, 1 direita.
	 * R e a abertura no sentido "positivo levanta o lado +Y" (esquerdo abre com R negativo, direito com R positivo);
	 * na aplicacao vira Roll = -R (na Unreal Roll positivo leva +Z para +Y).
	 */
	struct FNPCBracos
	{
		float P[2] = { 0.f, 0.f };
		float Y[2] = { 0.f, 0.f };
		float R[2] = { 0.f, 0.f };
		float C[2] = { 0.f, 0.f };
		float Pu[2] = { 0.f, 0.f };

		void Por(int32 K, float InP, float InY, float InR, float InC)
		{
			P[K] = InP;
			Y[K] = InY;
			R[K] = InR;
			C[K] = InC;
		}
		void Misturar(const FNPCBracos& Outro, float A)
		{
			for (int32 K = 0; K < 2; K++)
			{
				P[K] = FMath::Lerp(P[K], Outro.P[K], A);
				Y[K] = FMath::Lerp(Y[K], Outro.Y[K], A);
				R[K] = FMath::Lerp(R[K], Outro.R[K], A);
				C[K] = FMath::Lerp(C[K], Outro.C[K], A);
				Pu[K] = FMath::Lerp(Pu[K], Outro.Pu[K], A);
			}
		}
	};

	/** Quebra o texto do balao em linhas (<br> do UTextRenderComponent); devolve linhas e a maior largura. */
	FString NPC_Quebrar(const FString& Texto, int32& Linhas, int32& Maior)
	{
		TArray<FString> Palavras;
		Texto.ParseIntoArray(Palavras, TEXT(" "), true);
		FString Saida, Linha;
		Linhas = 1;
		Maior = 0;
		for (const FString& P : Palavras)
		{
			if (!Linha.IsEmpty() && Linha.Len() + 1 + P.Len() > NPC_LETRAS_LINHA)
			{
				Saida += Linha + TEXT("<br>");
				Maior = FMath::Max(Maior, Linha.Len());
				Linha.Reset();
				Linhas++;
			}
			Linha += Linha.IsEmpty() ? P : TEXT(" ") + P;
		}
		Maior = FMath::Max(Maior, Linha.Len());
		return Saida + Linha;
	}

	// ---------- desvio local entre pessoas (forcas sociais + evitacao preditiva por tempo ate a colisao) ----------
	constexpr float NPCD_RAIO = 36.f;                 // cm: raio pessoal de cada um (ombros + folga)
	constexpr float NPCD_RAIO_JOGADOR = 38.f;
	constexpr float NPCD_FOLGA = 14.f;                // cm a mais de conforto entre quem anda
	constexpr float NPCD_ALCANCE = 320.f;             // cm: vizinhos mais longe nao contam
	constexpr float NPCD_HORIZONTE = 2.2f;            // s: so desvia de colisao prevista ate esse tempo
	constexpr float NPCD_K_SEPARA = 2.4f;             // cm/s de afastamento por cm dentro da zona de conforto
	constexpr float NPCD_K_PREVE = 0.85f;             // fracao da velocidade maxima usada para desviar do previsto
	constexpr float NPCD_SEGUIR = 92.f;               // cm: distancia de quem vai na frente (fila indiana, porta)
	constexpr float NPCD_SEGUIR_PERTO = 76.f;         // cm: encostando um pouco mais depois de esperar (pede passagem)
	constexpr float NPCD_LOTADO = 150.f;              // cm: vizinhos nesse raio contam como aglomeracao
	constexpr float NPCD_LOTADO_REDUZ = 0.12f;        // cada vizinho a mais tira 12% da velocidade
	constexpr float NPCD_LOTADO_MIN = 0.6f;
	constexpr float NPCD_LATERAL_MAX = 0.7f;          // desvio lateral maximo (fracao da velocidade maxima)
	constexpr float NPCD_LATERAL_PORTA = 0.15f;       // na porta quase nao desvia: fila unica
	constexpr float NPCD_CHEGADA = 40.f;              // cm: perto do destino o desvio lateral diminui (chega certinho)
	constexpr float NPCD_ACEITE_MEIO = 28.f;          // cm: ponto do meio do caminho "alcancado" quando desviando
	constexpr float NPCD_CHEGA_ANTES = 110.f;         // cm: destino ocupado por alguem parado: para antes, do lado
	constexpr float NPCD_ALVO_OCUPADO = 2.f * NPCD_RAIO - 4.f;   // cm: alguem parado (ou chegando antes) tao perto do destino o ocupa
	constexpr float NPCD_PERTO_OCUPANTE = 2.f * NPCD_RAIO + NPCD_FOLGA + 25.f;   // cm: e eu ja estou perto dele: paro aqui
	constexpr float NPCD_DESVIO_LADO = 0.35f;         // fracao da velocidade: passo para o lado quando alguem trava o caminho
	constexpr float NPCD_AJUSTE_MAX = 40.f;           // cm/s: passinhos de quem esta parado e abre espaco
	constexpr float NPCD_K_AJUSTE = 2.f;              // cm/s por cm de sobreposicao
	constexpr float NPCD_VOLTA_ANCORA = 12.f;         // cm fora do lugar para voltar a ele
	constexpr float NPCD_VEL_VOLTA = 30.f;            // cm/s
	constexpr float NPCD_PEDE_PASSAGEM = 0.8f;        // s esperando atras de alguem parado: ele da um passo para o lado
	constexpr float NPCD_ENCOSTA = 1.2f;              // s esperando: chega mais perto (NPCD_SEGUIR_PERTO)
	constexpr float NPCD_ESPERA_MAX = 6.f;            // s: depois disso passa assim mesmo (nunca trava)
	constexpr float NPCD_SONDA_ALT = 45.f, NPCD_SONDA_RAIO = 16.f;   // cm: sonda contra paredes e balcoes (canal Pawn)
	constexpr float NPCD_PORTA_AVISO = 90.f;          // cm antes do gargalo: decide se espera a vez
	constexpr float NPCD_PRIORIDADE_SAIDA = 260.f;    // cm: quem esta saindo e chega na porta tem a vez
	constexpr float NPCD_VEL_PARADO = 10.f;           // cm/s: abaixo disso conta como parado
	constexpr float NPCD_VEL_MIN = 15.f;              // cm/s: ritmo minimo de quem anda livre
	constexpr float NPCD_ANIM_SUAVE = 10.f;           // suavizacao da velocidade das pernas

	/** Todas as pessoas vivas (clientes, ajudante, operador da doca): registradas no BeginPlay, saem no EndPlay. */
	TArray<ACliente*> NPCD_Pessoas;

	/** Gargalo de fila unica (porta da loja). */
	struct FNPCDGargalo
	{
		FVector A = FVector::ZeroVector;
		FVector B = FVector::ZeroVector;
		float Raio = 0.f;
	};
	FNPCDGargalo NPCD_Porta;

	FVector NPCD_Chao(const FVector& V) { return FVector(V.X, V.Y, 0.f); }

	/** Distancia no chao de P ao segmento A-B (cm). */
	float NPCD_DistSegmento(const FVector& P, const FVector& A, const FVector& B)
	{
		const FVector AB = NPCD_Chao(B - A), AP = NPCD_Chao(P - A);
		const double L2 = AB.SizeSquared();
		const double T = L2 > 1.0 ? FMath::Clamp(FVector::DotProduct(AP, AB) / L2, 0.0, 1.0) : 0.0;
		return static_cast<float>((AP - AB * T).Size());
	}

	/**
	 * Tempo ate os dois circulos (soma dos raios) se tocarem andando com a velocidade relativa; -1 = nao colidem.
	 * Rel = eu - outro, VRel = minha - dele (no chao).
	 */
	float NPCD_TempoColisao(const FVector& Rel, const FVector& VRel, float Soma)
	{
		const double A = VRel.SizeSquared();
		const double B = FVector::DotProduct(Rel, VRel);
		const double C = Rel.SizeSquared() - static_cast<double>(Soma) * Soma;
		if (C <= 0.0) return 0.f;                 // ja encostados
		if (B >= 0.0 || A < 1.0) return -1.f;     // se afastando ou parados
		const double Disc = B * B - A * C;
		if (Disc <= 0.0) return -1.f;
		return static_cast<float>((-B - FMath::Sqrt(Disc)) / A);
	}

	// ---------- o que vai nas maos (cm, escala 1:1 do mundo) ----------
	constexpr float NPC_PALMA = 0.045f;               // centro da palma a partir do pulso (fracao da altura)
	constexpr int32 NPC_MACO_HASTES = 12;               // pecas do maco (ate 12 hastes na mao)
	constexpr float NPC_INCLINA_MAO = -14.f;          // graus: maco/buque com as flores um pouco para a frente
	constexpr float NPC_BUQUE_PEGA = 0.11f;           // a mao segura o buque esse tanto (fracao da altura) abaixo da origem
	constexpr float NPC_REGADOR_ALCA = 27.5f;         // cm da base do regador ate onde a mao segura a alca
	constexpr float NPC_SACOLA_ALCA = 11.f;           // cm das alcas (na mao) ate a boca da sacola
	constexpr float NPC_SACOLA_PAREDE = 0.6f;         // cm de papel
	constexpr float NPC_SACOLA_MAX_DIAM = 17.5f;      // cm: vaso ate P17 vai na sacola; maior vai embrulhado
	constexpr float NPC_SACOLA_MAX_ALT = 60.f;        // cm de planta
	constexpr float NPC_VASS_EIXO_MIN = 0.35f;        // o cabo nunca deita mais que isso (seno da elevacao)
	constexpr float NPC_CEL_GIRO = 35.f;              // graus entre os dedos e o comprido do celular (mao direita)
	constexpr float NPC_CEL_AVANCO = 2.f;             // cm do centro da palma ate o centro do celular (para a ponta)
	constexpr float NPC_GRAVIDADE = 980.f;            // cm/s2
	constexpr float NPC_PENDULO_AMORT = 0.22f;        // fracao do amortecimento critico (sacola de papel balanca e para)
	constexpr float NPC_PENDULO_ACEL = 900.f;         // cm/s2: limite (teleporte, troca brusca)
	constexpr float NPC_PENDULO_ACESSORIO = 18.f;     // cm da mao ate o centro do acessorio pendurado
	constexpr float NPC_TROCA_GESTO = 1.f;            // s do gesto de pousar/pegar no balcao
	constexpr float NPC_TROCA_MEIO = 0.5f;            // s ate o item trocar de lugar (meio do gesto)
	constexpr float NPC_VASO_ALTURA = 0.85f;          // altura do vaso / diametro (gerador: vaso comum 0,85)
	constexpr float NPC_MACO_DEITADO_ALT = 7.f;       // cm acima do tampo: eixo do maco deitado no balcao
	constexpr float NPC_MACO_DEITADO_RECUO = 7.f;     // cm: centraliza o maco deitado (o punho fica para tras)
	const TCHAR* NPC_KRAFT = TEXT("#c49a6c");          // mesmo papel kraft das sacolas do balcao (Loja.cpp)
	const TCHAR* NPC_KRAFT_DENTRO = TEXT("#d8b68c");
	const TCHAR* NPC_FITA = TEXT("#e2477e");
	const TCHAR* NPC_ALCA_COR = TEXT("#3b3b3b");

	/** Diametro do vaso (cm) pela altura da planta inteira (mesma tabela do gerador: P11, P15, P17, P21, P28). */
	float NPC_DiametroVaso(float AlturaCm)
	{
		if (AlturaCm <= 20.f) return 11.f;
		if (AlturaCm <= 35.f) return 15.f;
		if (AlturaCm <= 55.f) return 17.f;
		if (AlturaCm <= 80.f) return 21.f;
		return 28.f;
	}
}

ACliente::ACliente()
{
	PrimaryActorTick.bCanEverTick = true;
	Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	Raiz->SetMobility(EComponentMobility::Movable);
	RootComponent = Raiz;
}

void ACliente::BeginPlay()
{
	Super::BeginPlay();
	NPCD_Pessoas.AddUnique(this);
	Ancora = GetActorLocation();
	bTemAncora = true;
}

void ACliente::EndPlay(const EEndPlayReason::Type Motivo)
{
	NPCD_Pessoas.Remove(this);
	Super::EndPlay(Motivo);
}

void ACliente::DefinirGargalo(const FVector& A, const FVector& B, float Raio)
{
	NPCD_Porta.A = A;
	NPCD_Porta.B = B;
	NPCD_Porta.Raio = FMath::Max(0.f, Raio);
}

// ======================= kit de montagem =======================

USceneComponent* ACliente::Pivo(USceneComponent* Pai, const FVector& Pos)
{
	USceneComponent* P = NewObject<USceneComponent>(this);
	P->SetMobility(EComponentMobility::Movable);
	P->SetupAttachment(Pai);
	P->SetRelativeLocation(Pos);
	P->RegisterComponent();
	return P;
}

UStaticMeshComponent* ACliente::Peca(USceneComponent* Pai, int32 Forma, const FVector& Pos, const FVector& TamCm, UMaterialInterface* Mat, const FRotator& Giro, bool bSombra)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(Pai);
	C->SetStaticMesh(M ? M->MalhaBasica(Forma) : nullptr);
	C->SetRelativeLocationAndRotation(Pos, Giro);
	C->SetRelativeScale3D(TamCm / 100.f);
	C->SetMaterial(0, Mat);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->SetCastShadow(bSombra);
	C->RegisterComponent();
	return C;
}

UProceduralMeshComponent* ACliente::Revolucao(USceneComponent* Pai, const TArray<FVector4f>& Perfil, float AngIni, float AngFim, UMaterialInterface* Mat, bool bSombra, bool bAvesso)
{
	if (Perfil.Num() < 2) return nullptr;
	UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(this);
	P->SetMobility(EComponentMobility::Movable);
	P->SetupAttachment(Pai);
	PreencherRevolucao(P, Perfil, AngIni, AngFim, bAvesso);
	P->SetMaterial(0, Mat);
	P->SetCastShadow(bSombra);
	P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P->SetGenerateOverlapEvents(false);
	P->RegisterComponent();
	return P;
}

void ACliente::PreencherRevolucao(UProceduralMeshComponent* P, const TArray<FVector4f>& Perfil, float AngIni, float AngFim, bool bAvesso)
{
	// Perfil (de baixo para cima): X = altura, Y = meia largura (eixo Y), Z = meia profundidade (eixo X),
	// W = deslocamento para a frente. Secao eliptica; AngIni..AngFim em graus a partir da frente (+X) para +Y.
	const int32 NR = Perfil.Num();
	if (!P || NR < 2) return;
	const bool bFechado = (AngFim - AngIni) >= 359.f;
	const int32 Seg = bFechado ? NPC_LADOS : FMath::Max(4, FMath::RoundToInt(NPC_LADOS * (AngFim - AngIni) / 360.f));
	const int32 Col = bFechado ? Seg : Seg + 1;
	TArray<FVector> V;
	TArray<FVector> N;
	TArray<FVector2D> UV;
	TArray<int32> T;
	V.Reserve(NR * Col);
	N.Reserve(NR * Col);
	UV.Reserve(NR * Col);
	T.Reserve((NR - 1) * Seg * 6);
	for (int32 i = 0; i < NR; i++)
	{
		const FVector4f& A = Perfil[i];
		const FVector4f& Ant = Perfil[FMath::Max(i - 1, 0)];
		const FVector4f& Prox = Perfil[FMath::Min(i + 1, NR - 1)];
		const float Dz = FMath::Max(0.01f, Prox.X - Ant.X);
		const float DW = (Prox.Y - Ant.Y) / Dz, DD = (Prox.Z - Ant.Z) / Dz, DX = (Prox.W - Ant.W) / Dz;
		for (int32 j = 0; j < Col; j++)
		{
			const float Ang = FMath::DegreesToRadians(AngIni + (AngFim - AngIni) * j / Seg);
			const float Co = FMath::Cos(Ang), Se = FMath::Sin(Ang);
			V.Add(FVector(A.W + A.Z * Co, A.Y * Se, A.X));
			// Normal = derivada ao redor x derivada ao longo da altura (aponta para fora).
			const FVector TAng(-A.Z * Se, A.Y * Co, 0.f);
			const FVector TAlt(DX + DD * Co, DW * Se, 1.f);
			const FVector Normal = FVector::CrossProduct(TAng, TAlt).GetSafeNormal();
			N.Add(bAvesso ? -Normal : Normal);
			UV.Add(FVector2D(static_cast<float>(j) / Seg, static_cast<float>(i) / (NR - 1)));
		}
	}
	for (int32 i = 0; i + 1 < NR; i++)
		for (int32 j = 0; j < Seg; j++)
		{
			const int32 A0 = i * Col + j;
			const int32 B0 = i * Col + (bFechado ? (j + 1) % Col : j + 1);
			const int32 C0 = A0 + Col, D0 = B0 + Col;
			if (bAvesso) T.Append({ A0, C0, B0, B0, C0, D0 });   // ordem invertida: a face olha para dentro
			else T.Append({ A0, B0, C0, B0, D0, C0 });
		}
	P->CreateMeshSection_LinearColor(0, V, T, N, UV, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
}

// ======================= montagem do corpo =======================

void ACliente::Montar(AMundoFlor* Mundo, int32 SementeCorpo, bool bFuncionario)
{
	if (!Mundo || Pelve || MalhaPessoa) return;
	M = Mundo;
	Semente = SementeCorpo;
	bEhFuncionario = bFuncionario;
	FRandomStream R(SementeCorpo);

	// ---------- quem e ----------
	bFeminino = R.FRand() < 0.55f;
	const float SorteIdade = R.FRand();
	if (bFuncionario) Idade = SorteIdade < 0.6f ? EIdade::Jovem : EIdade::Adulto;
	else Idade = SorteIdade < 0.28f ? EIdade::Jovem : (SorteIdade < 0.76f ? EIdade::Adulto : EIdade::Idoso);
	const bool bIdoso = Idade == EIdade::Idoso;
	const float SorteJeito = R.FRand();
	Personalidade = SorteJeito < 0.4f ? EPersonalidade::Paciente : (SorteJeito < 0.7f ? EPersonalidade::Apressado : EPersonalidade::Indeciso);
	if (bIdoso && R.FRand() < 0.5f) Personalidade = EPersonalidade::Paciente;
	if (bIdoso) Nome = bFeminino ? NPC_Sortear(R, NPC_NOMES_IDOSA) : NPC_Sortear(R, NPC_NOMES_IDOSO);
	else Nome = bFeminino ? NPC_Sortear(R, NPC_NOMES_F) : NPC_Sortear(R, NPC_NOMES_M);
	bCartao = R.FRand() < 0.7f;
	Orcamento = FMath::RoundToFloat((bIdoso ? R.FRandRange(60.f, 150.f) : R.FRandRange(50.f, 180.f)) / 10.f) * 10.f;
	Ocasiao = NPC_Sortear(R, NPC_OCASIOES);
	CorPreferida = NPC_Sortear(R, NPC_CORES);

	// ---------- medidas ----------
	Altura = (bFeminino ? 161.f : 174.f) + NPC_Normal(R) * (bFeminino ? 6.f : 7.f) - (bIdoso ? 4.f : 0.f);
	if (Idade == EIdade::Jovem) Altura += 1.f;
	Altura = FMath::Clamp(Altura, 148.f, 194.f);
	const float H = Altura;
	const float Porte = FMath::Clamp(1.f + NPC_Normal(R) * 0.07f + (bIdoso ? 0.04f : 0.f), 0.86f, 1.2f);
	LCoxa = 0.245f * H;
	LCanela = 0.246f * H;
	AltTornozelo = 0.043f * H;
	LBraco = 0.186f * H;
	LAntebraco = 0.146f * H;
	LarguraOmbro = (bFeminino ? 0.1f : 0.112f) * H * FMath::Sqrt(Porte);
	LarguraQuadril = (bFeminino ? 0.054f : 0.05f) * H;
	AltCintura = 0.07f * H;
	AltOmbro = 0.205f * H;
	Curvatura = bIdoso ? R.FRandRange(5.f, 12.f) : 0.f;
	VelocidadeAndar = bIdoso ? R.FRandRange(85.f, 105.f) : R.FRandRange(110.f, 135.f);
	if (Personalidade == EPersonalidade::Apressado) VelocidadeAndar *= 1.15f;
	Passada = bIdoso ? 0.75f : 1.f;
	Fase = R.FRand() * 6.f;
	ApoioTroca = R.FRandRange(1.f, 6.f);
	ProxPiscar = R.FRandRange(1.f, 4.f);

	// Pessoa realista importada (ClienteMalha.cpp); sem os assets segue o corpo procedural abaixo.
	if (MontarMalha())
	{
		Animar(0.f);
		return;
	}

	// ---------- cores e roupas ----------
	auto MatCor = [this](const TCHAR* CodigoHex, float Rug) { return M->Cor(CodigoHex, Rug); };
	const int32 NumPeles = static_cast<int32>(UE_ARRAY_COUNT(NPC_PELES));
	const int32 IndPele = FMath::Min(R.RandHelper(NumPeles), R.RandHelper(NumPeles + 2));
	UMaterialInterface* MPele = MatCor(NPC_PELES[FMath::Min(IndPele, NumPeles - 1)], 0.55f);
	const bool bPeleEscura = IndPele >= 5;
	const TCHAR* HexCabelo = (bIdoso && R.FRand() < 0.7f) ? NPC_Sortear(R, NPC_GRISALHOS)
		: NPC_CABELOS[bPeleEscura ? R.RandHelper(3) : R.RandHelper(static_cast<int32>(UE_ARRAY_COUNT(NPC_CABELOS)))];
	UMaterialInterface* MCabelo = MatCor(HexCabelo, 0.75f);
	// Parte de baixo: 0 calca, 1 bermuda, 2 saia, 3 vestido, 4 legging.
	const float SorteBaixo = R.FRand();
	int32 Baixo = 0;
	if (bFuncionario) Baixo = 0;
	else if (bFeminino) Baixo = SorteBaixo < 0.3f ? 0 : (SorteBaixo < 0.58f ? 2 : (SorteBaixo < 0.8f ? 3 : 4));
	else Baixo = (SorteBaixo < 0.75f || bIdoso) ? 0 : 1;
	const bool bPernaDeFora = Baixo == 2 || Baixo == 3;
	const bool bCasaco = !bFuncionario && R.FRand() < (bIdoso ? 0.55f : 0.28f);
	bool bMangaLonga = bCasaco || (bIdoso ? R.FRand() < 0.7f : R.FRand() < 0.3f);
	const bool bSemManga = Baixo == 3 && !bCasaco && R.FRand() < 0.4f;
	if (bSemManga) bMangaLonga = false;
	const TCHAR* HexCamisa = bFuncionario ? NPC_UNIFORME : (Baixo == 3 ? NPC_Sortear(R, NPC_VESTIDOS) : NPC_Sortear(R, NPC_CAMISAS));
	const TCHAR* HexBaixo = Baixo == 3 ? HexCamisa : (Baixo == 2 ? NPC_Sortear(R, NPC_SAIAS) : (bFuncionario ? TEXT("#2c3e50") : NPC_Sortear(R, NPC_CALCAS)));
	if (Baixo == 4) HexBaixo = TEXT("#212121");
	UMaterialInterface* MCamisa = MatCor(HexCamisa, 0.85f);
	UMaterialInterface* MBaixo = MatCor(HexBaixo, 0.85f);
	UMaterialInterface* MCasaco = MatCor(NPC_Sortear(R, NPC_CASACOS), 0.9f);
	UMaterialInterface* MSapato = MatCor(NPC_Sortear(R, NPC_SAPATOS), 0.45f);
	UMaterialInterface* MSola = MatCor(TEXT("#2b2b2b"), 0.8f);
	UMaterialInterface* MMeia = MatCor(TEXT("#3a3030"), 0.6f);
	const bool bMeiaCalca = bPernaDeFora && R.FRand() < 0.25f;
	UMaterialInterface* MPerna = bMeiaCalca ? MMeia : MPele;
	UMaterialInterface* MCoxa = bPernaDeFora ? MPerna : MBaixo;
	UMaterialInterface* MCanela = (Baixo == 1 || bPernaDeFora) ? MPerna : MBaixo;
	UMaterialInterface* MManga = bCasaco ? MCasaco : MCamisa;
	const float Justa = Baixo == 4 ? 0.9f : 1.f;

	// ---------- esqueleto: raiz -> corpo -> pelve -> (pernas, tronco -> bracos, pescoco -> cabeca) ----------
	Corpo = Pivo(Raiz, FVector::ZeroVector);
	Pelve = Pivo(Corpo, FVector(0.f, 0.f, LCoxa + LCanela + AltTornozelo));
	Peca(Pelve, NPC_ESFERA, FVector(0.f, 0.f, 0.012f * H), FVector(0.128f * H * Porte, (bFeminino ? 0.216f : 0.192f) * H * Porte, 0.16f * H), MBaixo);
	if (Baixo == 0 || Baixo == 1)   // cinto
		Peca(Pelve, NPC_CILINDRO, FVector(0.f, 0.f, 0.066f * H), FVector(0.136f * H * Porte, (bFeminino ? 0.17f : 0.184f) * H * Porte, 0.014f * H), MatCor(TEXT("#3b2a1e"), 0.5f), FRotator::ZeroRotator, false);

	Coxa.SetNum(2);
	Joelho.SetNum(2);
	Pe.SetNum(2);
	Ombro.SetNum(2);
	Cotovelo.SetNum(2);
	Mao.SetNum(2);
	Olho.SetNum(2);
	Sobrancelha.SetNum(2);
	CantoBoca.SetNum(2);
	for (int32 k = 0; k < 2; k++)
	{
		const float S = k == 0 ? -1.f : 1.f;
		Coxa[k] = Pivo(Pelve, FVector(0.f, S * LarguraQuadril, 0.f));
		Peca(Coxa[k], NPC_ESFERA, FVector(0.f, 0.f, -0.118f * H), FVector(0.092f * H * Porte * Justa, 0.086f * H * Porte * Justa, 0.29f * H), MCoxa);
		if (Baixo == 1)   // barra da bermuda
			Peca(Coxa[k], NPC_CILINDRO, FVector(0.f, 0.f, -0.2f * H), FVector(0.084f * H * Porte, 0.08f * H * Porte, 0.03f * H), MBaixo, FRotator::ZeroRotator, false);
		Joelho[k] = Pivo(Coxa[k], FVector(0.f, 0.f, -LCoxa));
		Peca(Joelho[k], NPC_ESFERA, FVector::ZeroVector, FVector(0.064f * H * Justa), MCanela, FRotator::ZeroRotator, false);
		Peca(Joelho[k], NPC_ESFERA, FVector(0.f, 0.f, -0.12f * H), FVector(0.066f * H * Justa, 0.062f * H * Justa, 0.275f * H), MCanela);
		Pe[k] = Pivo(Joelho[k], FVector(0.f, 0.f, -LCanela));
		Peca(Pe[k], NPC_ESFERA, FVector(0.035f * H, 0.f, -0.02f * H), FVector(0.155f * H, 0.058f * H, 0.05f * H), MSapato);
		Peca(Pe[k], NPC_CUBO, FVector(0.035f * H, 0.f, -0.039f * H), FVector(0.15f * H, 0.054f * H, 0.009f * H), MSola, FRotator::ZeroRotator, false);
	}

	// Saia ou parte de baixo do vestido (malha de revolucao presa na pelve; abre um pouco na barra).
	if (bPernaDeFora)
	{
		const bool bLonga = R.FRand() < (Baixo == 3 ? 0.5f : 0.35f);
		const float Barra = bLonga ? -0.27f : -0.17f;
		const float Abre = bLonga ? 0.135f : 0.125f;
		const TArray<FVector4f> Saia = {
			FVector4f(Barra * H, Abre * H * Porte, (Abre - 0.03f) * H * Porte, 0.f),
			FVector4f(Barra * 0.5f * H, (Abre + 0.11f) * 0.5f * H * Porte, (Abre + 0.04f) * 0.5f * H * Porte, 0.f),
			FVector4f(0.f, 0.11f * H * Porte, 0.072f * H * Porte, 0.f),
			FVector4f(0.04f * H, 0.104f * H * Porte, 0.068f * H * Porte, 0.002f * H),
			FVector4f(0.075f * H, 0.082f * H * Porte, 0.06f * H * Porte, 0.002f * H),
		};
		Revolucao(Pelve, Saia, 0.f, 360.f, MBaixo);
	}

	// Tronco: camisa/blusa em malha de revolucao (ombros largos e peito no homem; cintura e busto na mulher).
	Tronco = Pivo(Pelve, FVector(0.f, 0.f, AltCintura));
	const float Barriga = (bIdoso && !bFeminino) ? 1.1f : 1.f;
	struct FNPCAnel { float Z, W, D, X; };
	static const FNPCAnel PerfilM[] = {
		{ -0.04f, 0.097f, 0.066f, 0.f }, { 0.f, 0.089f, 0.063f, 0.002f }, { 0.04f, 0.09f, 0.064f, 0.003f }, { 0.09f, 0.097f, 0.068f, 0.005f },
		{ 0.14f, 0.106f, 0.07f, 0.006f }, { 0.18f, 0.113f, 0.066f, 0.004f }, { 0.205f, 0.112f, 0.058f, 0.f }, { 0.222f, 0.094f, 0.05f, -0.004f },
		{ 0.236f, 0.055f, 0.042f, -0.006f }, { 0.25f, 0.03f, 0.032f, -0.004f } };
	static const FNPCAnel PerfilF[] = {
		{ -0.04f, 0.108f, 0.066f, 0.f }, { 0.f, 0.076f, 0.057f, 0.002f }, { 0.04f, 0.079f, 0.059f, 0.003f }, { 0.085f, 0.085f, 0.065f, 0.007f },
		{ 0.12f, 0.089f, 0.073f, 0.013f }, { 0.15f, 0.093f, 0.067f, 0.009f }, { 0.185f, 0.099f, 0.058f, 0.002f }, { 0.205f, 0.1f, 0.052f, -0.002f },
		{ 0.222f, 0.085f, 0.046f, -0.004f }, { 0.236f, 0.05f, 0.04f, -0.006f }, { 0.25f, 0.028f, 0.03f, -0.004f } };
	const FNPCAnel* Aneis = bFeminino ? PerfilF : PerfilM;
	const int32 NumAneis = static_cast<int32>(bFeminino ? UE_ARRAY_COUNT(PerfilF) : UE_ARRAY_COUNT(PerfilM));
	TArray<FVector4f> PerfilTorso;
	for (int32 i = 0; i < NumAneis; i++)
	{
		const FNPCAnel& A = Aneis[i];
		const float Bar = (A.Z > -0.01f && A.Z < 0.11f) ? Barriga : 1.f;
		PerfilTorso.Add(FVector4f(A.Z * H, A.W * H * Porte, A.D * H * Porte * Bar, A.X * H));
	}
	Torso = Revolucao(Tronco, PerfilTorso, 0.f, 360.f, MCamisa);
	// Gola (camisa polo, social e uniforme).
	if (bFuncionario || (!bFeminino && R.FRand() < 0.4f))
		Peca(Tronco, NPC_CILINDRO, FVector(0.002f * H, 0.f, 0.243f * H), FVector(0.072f * H, 0.078f * H, 0.02f * H), MCamisa, FRotator(-8.f, 0.f, 0.f), false);
	// Casaco aberto na frente: mesma forma um pouco maior, mais comprido, sem a faixa da frente.
	if (bCasaco)
	{
		TArray<FVector4f> PerfilCasaco;
		PerfilCasaco.Add(FVector4f(-0.1f * H, (bFeminino ? 0.116f : 0.104f) * H * Porte, 0.074f * H * Porte, 0.f));
		for (const FVector4f& A : PerfilTorso)
			PerfilCasaco.Add(FVector4f(A.X, A.Y * 1.06f + 0.004f * H, A.Z * 1.06f + 0.004f * H, A.W));
		Revolucao(Tronco, PerfilCasaco, 24.f, 336.f, MCasaco);
	}
	// Avental do uniforme: peitilho acompanhando o peito, cinta, saia do avental (balanca com as coxas) e cracha.
	if (bFuncionario)
	{
		UMaterialInterface* MAvental = MatCor(NPC_AVENTAL, 0.85f);
		TArray<FVector4f> Peito;
		for (const FVector4f& A : PerfilTorso)
			if (A.X >= 0.f && A.X <= 0.175f * H) Peito.Add(FVector4f(A.X, A.Y + 0.004f * H, A.Z + 0.004f * H, A.W));
		Revolucao(Tronco, Peito, -50.f, 50.f, MAvental);
		Peca(Tronco, NPC_CILINDRO, FVector(0.002f * H, 0.f, 0.f), FVector(2.f * (PerfilTorso[1].Z + 0.005f * H), 2.f * (PerfilTorso[1].Y + 0.005f * H), 0.016f * H), MAvental, FRotator::ZeroRotator, false);
		for (float S : { -1.f, 1.f })   // alcas do pescoco
			Peca(Tronco, NPC_CUBO, FVector(0.055f * H, S * 0.04f * H, 0.205f * H), FVector(0.006f * H, 0.012f * H, 0.07f * H), MAvental, FRotator(35.f, 0.f, -S * 12.f), false);
		AventalBaixo = Pivo(Pelve, FVector((0.064f * Porte + 0.006f) * H, 0.f, 0.075f * H));
		Peca(AventalBaixo, NPC_CUBO, FVector(0.f, 0.f, -0.16f * H), FVector(0.006f * H, 0.2f * H, 0.32f * H), MAvental);
		Peca(AventalBaixo, NPC_CUBO, FVector(0.004f * H, 0.f, -0.2f * H), FVector(0.004f * H, 0.09f * H, 0.07f * H), MatCor(TEXT("#276631"), 0.85f), FRotator::ZeroRotator, false);   // bolso
		const float FrentePeito = PerfilTorso[4].Z + PerfilTorso[4].W + 0.006f * H;
		Peca(Tronco, NPC_CUBO, FVector(FrentePeito + 0.002f * H, -0.045f * H, 0.15f * H), FVector(0.003f * H, 0.034f * H, 0.048f * H), MatCor(TEXT("#ffffff"), 0.4f), FRotator::ZeroRotator, false);   // cracha
		Peca(Tronco, NPC_CUBO, FVector(FrentePeito + 0.0035f * H, -0.045f * H, 0.168f * H), FVector(0.002f * H, 0.034f * H, 0.01f * H), MAvental, FRotator::ZeroRotator, false);
		Peca(Tronco, NPC_CUBO, FVector(FrentePeito + 0.0035f * H, -0.045f * H, 0.145f * H), FVector(0.002f * H, 0.02f * H, 0.016f * H), MatCor(TEXT("#c9d6cf"), 0.6f), FRotator::ZeroRotator, false);   // foto
		// Logo da floricultura no peitilho.
		UTextRenderComponent* Logo = NewObject<UTextRenderComponent>(this);
		Logo->SetMobility(EComponentMobility::Movable);
		Logo->SetupAttachment(Tronco);
		Logo->SetRelativeLocation(FVector(PerfilTorso[3].Z + PerfilTorso[3].W + 0.008f * H, 0.f, 0.1f * H));
		Logo->SetHorizontalAlignment(EHTA_Center);
		Logo->SetVerticalAlignment(EVRTA_TextCenter);
		Logo->SetWorldSize(0.014f * H);
		Logo->SetTextRenderColor(FColor(244, 240, 226));
		Logo->SetText(FText::FromString(TEXT("FLORICULTURA")));
		Logo->SetCastShadow(false);
		Logo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Logo->RegisterComponent();
		Peca(Tronco, NPC_ESFERA, FVector(PerfilTorso[3].Z + PerfilTorso[3].W + 0.006f * H, 0.f, 0.125f * H), FVector(0.006f * H, 0.018f * H, 0.018f * H), MatCor(TEXT("#e2477e"), 0.5f), FRotator::ZeroRotator, false);
	}

	// Bracos: ombro arredondado, braco, cotovelo, antebraco e mao (manga curta, longa ou sem manga).
	for (int32 k = 0; k < 2; k++)
	{
		const float S = k == 0 ? -1.f : 1.f;
		Ombro[k] = Pivo(Tronco, FVector(0.f, S * LarguraOmbro, AltOmbro));
		Peca(Ombro[k], NPC_ESFERA, FVector(0.f, 0.f, -0.006f * H), FVector(0.07f * H * Porte), bSemManga ? MPele : MManga);
		Peca(Ombro[k], NPC_ESFERA, FVector(0.f, 0.f, -0.09f * H), FVector(0.056f * H * Porte, 0.056f * H * Porte, 0.21f * H), bMangaLonga ? MManga : MPele);
		if (!bMangaLonga && !bSemManga)
			Peca(Ombro[k], NPC_ESFERA, FVector(0.f, 0.f, -0.045f * H), FVector(0.066f * H * Porte, 0.066f * H * Porte, 0.12f * H), MManga);
		Cotovelo[k] = Pivo(Ombro[k], FVector(0.f, 0.f, -LBraco));
		Peca(Cotovelo[k], NPC_ESFERA, FVector::ZeroVector, FVector(0.048f * H * Porte), bMangaLonga ? MManga : MPele, FRotator::ZeroRotator, false);
		Peca(Cotovelo[k], NPC_ESFERA, FVector(0.f, 0.f, -0.07f * H), FVector(0.047f * H * Porte, 0.044f * H * Porte, 0.165f * H), bMangaLonga ? MManga : MPele);
		Mao[k] = Pivo(Cotovelo[k], FVector(0.f, 0.f, -LAntebraco));
		Peca(Mao[k], NPC_ESFERA, FVector(0.f, 0.f, -0.04f * H), FVector(0.046f * H, 0.024f * H, 0.085f * H), MPele, FRotator::ZeroRotator, false);
		Peca(Mao[k], NPC_ESFERA, FVector(0.016f * H, -S * 0.004f * H, -0.022f * H), FVector(0.014f * H, 0.014f * H, 0.04f * H), MPele, FRotator(-30.f, 0.f, 0.f), false);   // polegar
	}

	// Pescoco e cabeca (elipsoide 0,112 x 0,09 x 0,131 H: 1/7,6 da altura).
	Pescoco = Pivo(Tronco, FVector(0.f, 0.f, 0.235f * H));
	Peca(Pescoco, NPC_ESFERA, FVector(0.004f * H, 0.f, 0.025f * H), FVector(0.058f * H, 0.06f * H, 0.09f * H), MPele);
	Cabeca = Pivo(Pescoco, FVector(0.005f * H, 0.f, 0.05f * H));
	Peca(Cabeca, NPC_ESFERA, FVector(0.006f * H, 0.f, 0.048f * H), FVector(0.112f * H, 0.09f * H, 0.131f * H), MPele);
	Peca(Cabeca, NPC_ESFERA, FVector(0.061f * H, 0.f, 0.041f * H), FVector(0.02f * H, 0.014f * H, 0.027f * H), MPele, FRotator(8.f, 0.f, 0.f), false);   // nariz
	UMaterialInterface* MBranco = MatCor(TEXT("#f4f1ea"), 0.35f);
	UMaterialInterface* MIris = MatCor(NPC_Sortear(R, NPC_IRIS), 0.3f);
	UMaterialInterface* MSobr = MatCor(bIdoso ? HexCabelo : NPC_CABELOS[FMath::Min(2, R.RandHelper(3))], 0.8f);
	UMaterialInterface* MLabio = MatCor(bPeleEscura ? TEXT("#5e2b28") : ((bFeminino && R.FRand() < 0.5f) ? TEXT("#b0303f") : TEXT("#a9544e")), 0.5f);
	for (int32 k = 0; k < 2; k++)
	{
		const float S = k == 0 ? -1.f : 1.f;
		Peca(Cabeca, NPC_ESFERA, FVector(-0.002f * H, S * 0.044f * H, 0.046f * H), FVector(0.024f * H, 0.01f * H, 0.034f * H), MPele, FRotator::ZeroRotator, false);   // orelha
		Olho[k] = Pivo(Cabeca, FVector(0.053f * H, S * 0.019f * H, 0.063f * H));
		Peca(Olho[k], NPC_ESFERA, FVector::ZeroVector, FVector(0.008f * H, 0.02f * H, 0.011f * H), MBranco, FRotator(0.f, S * 18.f, 0.f), false);
		Peca(Olho[k], NPC_ESFERA, FVector(0.0028f * H, S * 0.0005f * H, 0.f), FVector(0.006f * H, 0.009f * H, 0.009f * H), MIris, FRotator::ZeroRotator, false);
		Sobrancelha[k] = Pivo(Cabeca, FVector(0.051f * H, S * 0.02f * H, 0.077f * H));
		Peca(Sobrancelha[k], NPC_CUBO, FVector::ZeroVector, FVector(0.006f * H, 0.02f * H, 0.0045f * H), MSobr, FRotator(0.f, S * 35.f, S * 5.f), false);
		CantoBoca[k] = Pivo(Cabeca, FVector(0.0548f * H, S * 0.0105f * H, 0.022f * H));
		Peca(CantoBoca[k], NPC_ESFERA, FVector(0.f, S * 0.003f * H, 0.f), FVector(0.005f * H, 0.01f * H, 0.0042f * H), MLabio, FRotator(0.f, S * 20.f, 0.f), false);
	}
	Boca = Peca(Cabeca, NPC_ESFERA, FVector(0.0565f * H, 0.f, 0.022f * H), FVector(0.006f * H, 0.016f * H, 0.0045f * H), MLabio, FRotator::ZeroRotator, false);
	BocaDentro = Peca(Cabeca, NPC_ESFERA, FVector(0.0555f * H, 0.f, 0.021f * H), FVector(0.006f * H, 0.013f * H, 0.002f * H), MatCor(TEXT("#3a1414"), 0.6f), FRotator::ZeroRotator, false);

	// Cabelo, barba, oculos e chapeu.
	int32 Estilo = 0;
	const float SorteCabelo = R.FRand();
	if (bFuncionario) Estilo = bFeminino ? 4 : 0;
	else if (bFeminino)
	{
		if (bIdoso && SorteCabelo < 0.55f) Estilo = 5;
		else if (bPeleEscura && SorteCabelo < 0.35f) Estilo = 6;
		else Estilo = SorteCabelo < 0.3f ? 3 : (SorteCabelo < 0.5f ? 4 : (SorteCabelo < 0.68f ? 7 : (SorteCabelo < 0.85f ? 2 : 5)));
	}
	else
	{
		if (bIdoso && SorteCabelo < 0.45f) Estilo = 1;
		else if (bPeleEscura && SorteCabelo < 0.3f) Estilo = 6;
		else Estilo = SorteCabelo < 0.8f ? 0 : 2;
	}
	MontarCabelo(Estilo, MCabelo, H);
	if (!bFeminino && !bFuncionario && Idade != EIdade::Jovem)
	{
		const float SorteBarba = R.FRand();
		if (SorteBarba < 0.2f)
			Peca(Cabeca, NPC_ESFERA, FVector(0.012f * H, 0.f, 0.006f * H), FVector(0.088f * H, 0.07f * H, 0.042f * H), MCabelo);
		else if (SorteBarba < 0.35f)
			Peca(Cabeca, NPC_CUBO, FVector(0.0605f * H, 0.f, 0.03f * H), FVector(0.005f * H, 0.024f * H, 0.005f * H), MCabelo, FRotator::ZeroRotator, false);
	}
	if (!bFuncionario && R.FRand() < (bIdoso ? 0.7f : 0.18f))
	{
		UMaterialInterface* MLente = M->Filme(TEXT("#cfe3ee"), 0.25f);
		UMaterialInterface* MArmacao = MatCor(R.FRand() < 0.5f ? TEXT("#1b1b1b") : TEXT("#7b4a2a"), 0.4f);
		for (float S : { -1.f, 1.f })
		{
			Peca(Cabeca, NPC_CILINDRO, FVector(0.0595f * H, S * 0.019f * H, 0.063f * H), FVector(0.025f * H, 0.025f * H, 0.002f * H), MLente, FRotator(90.f, 0.f, 0.f), false);
			Peca(Cabeca, NPC_CUBO, FVector(0.03f * H, S * 0.046f * H, 0.07f * H), FVector(0.058f * H, 0.002f * H, 0.003f * H), MArmacao, FRotator::ZeroRotator, false);
		}
		Peca(Cabeca, NPC_CUBO, FVector(0.0605f * H, 0.f, 0.0755f * H), FVector(0.003f * H, 0.068f * H, 0.0035f * H), MArmacao, FRotator::ZeroRotator, false);
	}
	if (!bFuncionario && !bFeminino && (Estilo == 0 || Estilo == 1))
	{
		const float SorteChapeu = R.FRand();
		if (bIdoso && SorteChapeu < 0.3f)
		{
			UMaterialInterface* MChapeu = MatCor(R.FRand() < 0.5f ? TEXT("#d8c9a3") : TEXT("#4a4a4a"), 0.85f);
			Peca(Cabeca, NPC_CILINDRO, FVector(0.004f * H, 0.f, 0.1f * H), FVector(0.17f * H, 0.15f * H, 0.006f * H), MChapeu);
			Peca(Cabeca, NPC_CILINDRO, FVector(0.002f * H, 0.f, 0.122f * H), FVector(0.105f * H, 0.095f * H, 0.045f * H), MChapeu);
			Peca(Cabeca, NPC_CILINDRO, FVector(0.002f * H, 0.f, 0.106f * H), FVector(0.107f * H, 0.097f * H, 0.012f * H), MatCor(TEXT("#2b2b2b"), 0.6f), FRotator::ZeroRotator, false);
		}
		else if (Idade == EIdade::Jovem && SorteChapeu < 0.2f)
		{
			UMaterialInterface* MBone = MatCor(NPC_Sortear(R, NPC_CAMISAS), 0.8f);
			Peca(Cabeca, NPC_ESFERA, FVector(0.f, 0.f, 0.095f * H), FVector(0.118f * H, 0.098f * H, 0.075f * H), MBone);
			Peca(Cabeca, NPC_CUBO, FVector(0.07f * H, 0.f, 0.084f * H), FVector(0.055f * H, 0.085f * H, 0.004f * H), MBone, FRotator(-8.f, 0.f, 0.f), false);
		}
	}

	// Bolsas: mochila (jovens), bolsa transversal nas costas (mulheres) ou sacola de compras na mao.
	if (!bFuncionario)
	{
		const float SorteBolsa = R.FRand();
		const float Costas = -(PerfilTorso[4].Z + 0.03f * H);
		if (Idade == EIdade::Jovem && SorteBolsa < 0.35f)
		{
			UMaterialInterface* MMochila = MatCor(NPC_Sortear(R, NPC_CALCAS), 0.8f);
			Peca(Tronco, NPC_CUBO, FVector(Costas - 0.006f * H, 0.f, 0.12f * H), FVector(0.07f * H, 0.16f * H, 0.2f * H), MMochila);
			Peca(Tronco, NPC_ESFERA, FVector(Costas - 0.006f * H, 0.f, 0.22f * H), FVector(0.07f * H, 0.16f * H, 0.06f * H), MMochila);
			for (float S : { -1.f, 1.f })
				Peca(Tronco, NPC_CUBO, FVector(PerfilTorso[5].Z + 0.004f * H, S * 0.06f * H, 0.16f * H), FVector(0.006f * H, 0.022f * H, 0.11f * H), MMochila, FRotator::ZeroRotator, false);
		}
		else if (bFeminino && SorteBolsa < 0.55f)
		{
			UMaterialInterface* MBolsa = MatCor(NPC_Sortear(R, NPC_BOLSAS), 0.5f);
			Peca(Tronco, NPC_CUBO, FVector(Costas + 0.012f * H, -0.075f * H, -0.02f * H), FVector(0.04f * H, 0.13f * H, 0.1f * H), MBolsa);
			Peca(Tronco, NPC_CUBO, FVector(PerfilTorso[4].Z + 0.005f * H, 0.f, 0.12f * H), FVector(0.004f * H, 0.012f * H, 0.27f * H), MBolsa, FRotator(0.f, 0.f, 38.f), false);
			Peca(Tronco, NPC_CUBO, FVector(-PerfilTorso[4].Z - 0.005f * H, 0.f, 0.12f * H), FVector(0.004f * H, 0.012f * H, 0.27f * H), MBolsa, FRotator(0.f, 0.f, 38.f), false);
		}
		else if (SorteBolsa > 0.84f)
		{
			// Sacola pendurada na mao direita: o pivo fica sempre na vertical (Animar).
			UMaterialInterface* MSacola = MatCor(NPC_Sortear(R, NPC_SACOLAS), 0.9f);
			Pendurado = Pivo(Mao[1], FVector(0.f, 0.f, -0.05f * H));
			Peca(Pendurado, NPC_CUBO, FVector(0.f, 0.01f * H, -0.12f * H), FVector(0.17f * H, 0.06f * H, 0.17f * H), MSacola);
			Peca(Pendurado, NPC_CUBO, FVector(0.f, 0.f, -0.02f * H), FVector(0.06f * H, 0.004f * H, 0.05f * H), MSacola, FRotator::ZeroRotator, false);
		}
	}

	// Vaso nas maos (a mesma malha da planta da vitrine; o lugar vem das palmas a cada quadro).
	CriarNaMao(Raiz);

	Animar(0.f);
}

void ACliente::CriarNaMao(USceneComponent* Pai)
{
	// Preso na Raiz (escala 1 do ator): a escala do vaso e a da prateleira, sem herdar escala de osso nenhum.
	if (NaMao) return;
	NaMao = NewObject<UStaticMeshComponent>(this);
	NaMao->SetMobility(EComponentMobility::Movable);
	NaMao->SetupAttachment(Pai);
	NaMao->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NaMao->SetGenerateOverlapEvents(false);
	NaMao->SetVisibility(false);
	NaMao->RegisterComponent();
}

void ACliente::MontarCabelo(int32 Estilo, UMaterialInterface* MatCabelo, float H)
{
	// Calota (elipsoide inclinada para tras: a frente sobe e deixa a testa; atras desce ate a nuca).
	auto Parte = [this, MatCabelo, H](float X, float Y, float Z, float TX, float TY, float TZ, float Incl)
	{
		Peca(Cabeca, NPC_ESFERA, FVector(X * H, Y * H, Z * H), FVector(TX * H, TY * H, TZ * H), MatCabelo, FRotator(Incl, 0.f, 0.f));
	};
	switch (Estilo)
	{
	case 1:   // calvo: so a coroa de tras e dos lados
		Parte(-0.02f, 0.f, 0.045f, 0.12f, 0.1f, 0.1f, 10.f);
		break;
	case 6:   // cacheado volumoso (black power)
		Parte(-0.018f, 0.f, 0.08f, 0.15f, 0.14f, 0.135f, 22.f);
		break;
	default:
		Parte(-0.008f, 0.f, 0.074f, 0.12f, 0.098f, 0.104f, 34.f);
		break;
	}
	switch (Estilo)
	{
	case 0:   // curto: um topete
		Parte(0.005f, 0.f, 0.1f, 0.09f, 0.085f, 0.04f, 10.f);
		break;
	case 2:   // medio: cobre a nuca
		Parte(-0.03f, 0.f, 0.025f, 0.075f, 0.105f, 0.11f, 0.f);
		break;
	case 3:   // longo: atras ate os ombros e mechas dos lados do rosto
		Parte(-0.035f, 0.f, -0.01f, 0.07f, 0.11f, 0.19f, 0.f);
		Parte(0.f, -0.047f, 0.03f, 0.03f, 0.02f, 0.12f, 0.f);
		Parte(0.f, 0.047f, 0.03f, 0.03f, 0.02f, 0.12f, 0.f);
		break;
	case 4:   // rabo de cavalo
		Parte(-0.062f, 0.f, 0.07f, 0.035f, 0.035f, 0.035f, 0.f);
		Parte(-0.075f, 0.f, 0.02f, 0.03f, 0.03f, 0.1f, -15.f);
		break;
	case 5:   // coque
		Parte(-0.045f, 0.f, 0.105f, 0.05f, 0.05f, 0.045f, 0.f);
		break;
	case 7:   // chanel
		Parte(-0.008f, 0.f, 0.035f, 0.115f, 0.112f, 0.085f, 0.f);
		break;
	default:
		break;
	}
}

void ACliente::AtivarToque()
{
	if (Capsula) return;
	Capsula = NewObject<UCapsuleComponent>(this);
	Capsula->SetMobility(EComponentMobility::Movable);
	Capsula->SetupAttachment(Raiz);
	Capsula->SetCapsuleSize(0.15f * Altura, 0.5f * Altura);
	Capsula->SetRelativeLocation(FVector(0.f, 0.f, 0.5f * Altura));
	Capsula->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Capsula->SetCollisionObjectType(ECC_WorldDynamic);
	Capsula->SetCollisionResponseToAllChannels(ECR_Ignore);
	Capsula->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Capsula->SetGenerateOverlapEvents(false);
	Capsula->RegisterComponent();
}

UPrimitiveComponent* ACliente::Toque() const { return Capsula; }

// ======================= o que vai nas maos =======================

UStaticMeshComponent* ACliente::Vareta(USceneComponent* Pai, const FVector& A, const FVector& B, float Diametro, UMaterialInterface* Mat)
{
	const FVector Eixo = B - A;
	const float Comp = static_cast<float>(Eixo.Size());
	const FRotator Giro = Comp > KINDA_SMALL_NUMBER ? FRotationMatrix::MakeFromZ(Eixo / Comp).Rotator() : FRotator::ZeroRotator;
	return Peca(Pai, NPC_CILINDRO, (A + B) * 0.5f, FVector(Diametro, Diametro, FMath::Max(Comp, 0.1f)), Mat, Giro, false);
}

EPega ACliente::PegaPose() const
{
	if (bNoBalcao) return EPega::Nada;
	if (PegaAtual == EPega::Vaso && EmbrulhoAtual == EEmbrulho::Sacola) return EPega::Sacola;
	return PegaAtual;
}

bool ACliente::MaosCheias() const
{
	const EPega Pose = PegaPose();
	return Pose == EPega::Vaso || Pose == EPega::Maco || Pose == EPega::Buque || Pose == EPega::Sacola;
}

void ACliente::AtualizarVisiveis()
{
	// Cada grupo aparece so com o que esta nas maos; o embrulho por cima (filhos ligados depois do pai).
	const bool bVaso = PegaAtual == EPega::Vaso;
	const bool bMaco = PegaAtual == EPega::Maco;
	auto Ver = [](USceneComponent* Comp, bool bSim) { if (Comp) Comp->SetVisibility(bSim, true); };
	Ver(NaMao, bVaso);
	Ver(EmbrulhoVaso, bVaso && EmbrulhoAtual == EEmbrulho::Papel);
	Ver(GrupoSacola, bVaso && EmbrulhoAtual == EEmbrulho::Sacola);
	Ver(GrupoMaco, bMaco);
	if (bMaco)
		for (int32 i = 0; i < FloresMaco.Num(); i++)
			if (FloresMaco[i]) FloresMaco[i]->SetVisibility(i < HastesVisiveis);
	Ver(EmbrulhoMaco, bMaco && EmbrulhoAtual == EEmbrulho::Papel);
	Ver(GrupoBuque, PegaAtual == EPega::Buque);
	Ver(GrupoVassoura, PegaAtual == EPega::Vassoura);
	Ver(CaboVassoura, PegaAtual == EPega::Vassoura);
	Ver(GrupoRegador, PegaAtual == EPega::Regador);
	Ver(GrupoPostIt, PegaAtual == EPega::PostIt);
	// A sacola de rua do corpo procedural (mao direita) sai quando a mao segura outra coisa.
	Ver(Pendurado, PegaAtual == EPega::Nada);
}

void ACliente::CriarMaco()
{
	if (GrupoMaco || !M) return;
	const float H = Altura;
	// Origem = onde a mao segura (AtualizarCarga poe na palma a cada quadro). Preso na Raiz: escala 1:1 do mundo.
	GrupoMaco = Pivo(Raiz, FVector::ZeroVector);
	UMaterialInterface* Verde = M->Cor(TEXT("#3f7d3a"), 0.7f);
	Peca(GrupoMaco, NPC_CONE, FVector(0.f, 0.f, -0.02f * H), FVector(0.09f * H, 0.09f * H, 0.2f * H), M->Filme(TEXT("#eef7fb"), 0.35f), FRotator(180.f, 0.f, 0.f), false);
	Peca(GrupoMaco, NPC_CILINDRO, FVector(0.f, 0.f, -0.03f * H), FVector(0.025f * H, 0.025f * H, 0.2f * H), Verde, FRotator::ZeroRotator, false);
	for (int32 i = 0; i < NPC_MACO_HASTES; i++)
	{
		// Desenho antigo (sem as malhas das hastes): centro, anel de 6 e anel de fora de 5, um pouco mais baixo.
		FVector P(0.f, 0.f, 0.125f * H);
		if (i >= 1 && i <= 6)
		{
			const float A = (i - 1) * 2.f * UE_PI / 6.f;
			P = FVector(FMath::Cos(A) * 0.026f * H, FMath::Sin(A) * 0.026f * H, (0.1f + 0.01f * (i % 2)) * H);
		}
		else if (i > 6)
		{
			const float A = (i - 7) * 2.f * UE_PI / 5.f + 0.3f;
			P = FVector(FMath::Cos(A) * 0.045f * H, FMath::Sin(A) * 0.045f * H, 0.088f * H);
		}
		FloresMaco.Add(Peca(GrupoMaco, NPC_ESFERA, P, FVector(0.04f * H, 0.04f * H, 0.036f * H), Verde, FRotator::ZeroRotator, false));
	}
	if (!HastesCorte::Disponivel())   // com as hastes reais as folhas ja vem nelas
		for (float S : { -1.f, 1.f })
			Peca(GrupoMaco, NPC_ESFERA, FVector(0.f, S * 0.035f * H, 0.07f * H), FVector(0.015f * H, 0.03f * H, 0.07f * H), Verde, FRotator(0.f, 0.f, S * 30.f), false);
	GrupoMaco->SetVisibility(false, true);
}

void ACliente::CriarEmbrulhoMaco()
{
	if (EmbrulhoMaco || !GrupoMaco || !M) return;
	EmbrulhoMaco = Pivo(GrupoMaco, FVector::ZeroVector);
	// Cone de papel kraft (cm; a mao segura na altura 0), lado de dentro mais claro e fita no punho.
	const TArray<FVector4f> Fora = {
		FVector4f(-15.f, 2.2f, 2.2f, 0.f), FVector4f(-4.f, 3.3f, 3.3f, 0.f), FVector4f(0.f, 3.8f, 3.8f, 0.f),
		FVector4f(10.f, 7.2f, 7.2f, 0.f), FVector4f(20.f, 11.5f, 11.5f, 0.f), FVector4f(26.f, 14.f, 14.f, 0.f) };
	TArray<FVector4f> Dentro;
	for (const FVector4f& Anel : Fora) Dentro.Add(FVector4f(Anel.X, Anel.Y - 0.25f, Anel.Z - 0.25f, Anel.W));
	const TArray<FVector4f> Fita = { FVector4f(-1.2f, 3.9f, 3.9f, 0.f), FVector4f(1.8f, 4.65f, 4.65f, 0.f) };
	Revolucao(EmbrulhoMaco, Fora, 0.f, 360.f, M->Cor(NPC_KRAFT, 0.95f), false);
	Revolucao(EmbrulhoMaco, Dentro, 0.f, 360.f, M->Cor(NPC_KRAFT_DENTRO, 0.95f), false, true);
	Revolucao(EmbrulhoMaco, Fita, 0.f, 360.f, M->Cor(NPC_FITA, 0.5f), false);
	EmbrulhoMaco->SetVisibility(false, true);
}

void ACliente::MontarEmbrulhoVaso()
{
	if (!NaMao || !M) return;
	if (!EmbrulhoVaso)
	{
		// Escala absoluta: o papel fica em cm do mundo, seja qual for a escala da malha do vaso.
		EmbrulhoVaso = Pivo(NaMao, FVector::ZeroVector);
		EmbrulhoVaso->SetUsingAbsoluteScale(true);
		EmbrulhoVaso->SetRelativeScale3D(FVector::OneVector);
	}
	// A base do vaso pode nao estar na origem da malha: a posicao relativa e na escala da malha.
	EmbrulhoVaso->SetRelativeLocation(FVector(0.f, 0.f, BaseVaso / FMath::Max(EscalaVaso, 0.05f)));
	// Papel kraft franzido em volta do vaso, abrindo para cima (a planta sai pela boca), e uma fita na borda.
	const float R = DiamVaso * 0.5f, Hv = AltVaso;
	const TArray<FVector4f> Fora = {
		FVector4f(-1.5f, R * 0.8f + 1.f, R * 0.8f + 1.f, 0.f),
		FVector4f(Hv * 0.5f, R * 0.92f + 1.2f, R * 0.92f + 1.2f, 0.f),
		FVector4f(Hv + 1.f, R + 1.6f, R + 1.6f, 0.f),
		FVector4f(Hv * 1.3f + 3.f, R + Hv * 0.3f + 3.5f, R + Hv * 0.3f + 3.5f, 0.f),
		FVector4f(Hv * 1.55f + 5.f, R + Hv * 0.5f + 6.f, R + Hv * 0.5f + 6.f, 0.f) };
	TArray<FVector4f> Dentro;
	for (const FVector4f& Anel : Fora) Dentro.Add(FVector4f(Anel.X, Anel.Y - 0.3f, Anel.Z - 0.3f, Anel.W));
	const TArray<FVector4f> Fita = { FVector4f(Hv - 0.5f, R + 1.85f, R + 1.85f, 0.f), FVector4f(Hv + 2.f, R + 2.3f, R + 2.3f, 0.f) };
	if (PapelVaso.Num() < 3)
	{
		PapelVaso.Reset();
		PapelVaso.Add(Revolucao(EmbrulhoVaso, Fora, 0.f, 360.f, M->Cor(NPC_KRAFT, 0.95f), true));
		PapelVaso.Add(Revolucao(EmbrulhoVaso, Dentro, 0.f, 360.f, M->Cor(NPC_KRAFT_DENTRO, 0.95f), false, true));
		PapelVaso.Add(Revolucao(EmbrulhoVaso, Fita, 0.f, 360.f, M->Cor(NPC_FITA, 0.5f), false));
	}
	else
	{
		PreencherRevolucao(PapelVaso[0], Fora, 0.f, 360.f, false);
		PreencherRevolucao(PapelVaso[1], Dentro, 0.f, 360.f, true);
		PreencherRevolucao(PapelVaso[2], Fita, 0.f, 360.f, false);
	}
	EmbrulhoVaso->SetVisibility(false, true);
}

void ACliente::CriarSacola()
{
	if (GrupoSacola || !M) return;
	// Mesma sacola kraft com alcas escuras do balcao do caixa (Loja.cpp), com o selo verde da floricultura.
	GrupoSacola = Pivo(Raiz, FVector::ZeroVector);
	UMaterialInterface* Kraft = M->Cor(NPC_KRAFT, 0.95f);
	UMaterialInterface* Alca = M->Cor(NPC_ALCA_COR, 0.6f);
	UMaterialInterface* Selo = M->Cor(TEXT("#2f7a3a"), 0.8f);
	for (int32 i = 0; i < 5; i++)   // 0 fundo, 1-2 frente e tras (X), 3-4 lados largos (Y)
		PecasSacola.Add(Peca(GrupoSacola, NPC_CUBO, FVector::ZeroVector, FVector(1.f), Kraft, FRotator::ZeroRotator, i >= 3));
	for (int32 i = 0; i < 4; i++)   // 5-8 alcas
		PecasSacola.Add(Peca(GrupoSacola, NPC_CILINDRO, FVector::ZeroVector, FVector(1.f), Alca, FRotator::ZeroRotator, false));
	for (int32 i = 0; i < 2; i++)   // 9-10 selos
		PecasSacola.Add(Peca(GrupoSacola, NPC_CUBO, FVector::ZeroVector, FVector(1.f), Selo, FRotator::ZeroRotator, false));
	GrupoSacola->SetVisibility(false, true);
}

void ACliente::MontarSacola()
{
	CriarSacola();
	if (PecasSacola.Num() < 11) return;
	// Do tamanho do vaso: largura ao longo da frente da pessoa (X), lados largos para os lados (Y).
	const float L = FMath::Max(22.f, DiamVaso + 8.f);
	const float F = FMath::Max(12.f, DiamVaso + 3.f);
	const float AltSac = FMath::Clamp(AltVaso + 10.f, 24.f, 34.f);
	const float BocaSac = -NPC_SACOLA_ALCA, MeioSac = BocaSac - AltSac * 0.5f, E = NPC_SACOLA_PAREDE;
	FundoSacola = BocaSac - AltSac;
	auto Por = [](UStaticMeshComponent* Comp, const FVector& Pos, const FVector& Tam, const FRotator& Giro)
	{
		if (!Comp) return;
		Comp->SetRelativeLocationAndRotation(Pos, Giro);
		Comp->SetRelativeScale3D(Tam / 100.f);
	};
	Por(PecasSacola[0], FVector(0.f, 0.f, FundoSacola + E * 0.5f), FVector(L, F, E), FRotator::ZeroRotator);
	Por(PecasSacola[1], FVector(L * 0.5f, 0.f, MeioSac), FVector(E, F, AltSac), FRotator::ZeroRotator);
	Por(PecasSacola[2], FVector(-L * 0.5f, 0.f, MeioSac), FVector(E, F, AltSac), FRotator::ZeroRotator);
	Por(PecasSacola[3], FVector(0.f, F * 0.5f, MeioSac), FVector(L, E, AltSac), FRotator::ZeroRotator);
	Por(PecasSacola[4], FVector(0.f, -F * 0.5f, MeioSac), FVector(L, E, AltSac), FRotator::ZeroRotator);
	int32 k = 5;
	for (float S : { -1.f, 1.f })
		for (float Q : { -1.f, 1.f })
		{
			// Alca de cordao: da borda do lado largo ate a mao (origem do grupo).
			const FVector De(Q * L * 0.2f, S * F * 0.5f, BocaSac), Ate(Q * 0.8f, S * 0.6f, 0.f);
			const FVector Eixo = Ate - De;
			Por(PecasSacola[k++], (De + Ate) * 0.5f, FVector(0.8f, 0.8f, static_cast<float>(Eixo.Size())), FRotationMatrix::MakeFromZ(Eixo.GetSafeNormal()).Rotator());
		}
	Por(PecasSacola[9], FVector(0.f, F * 0.5f + E, MeioSac + 2.f), FVector(8.f, 0.3f, 8.f), FRotator::ZeroRotator);
	Por(PecasSacola[10], FVector(0.f, -F * 0.5f - E, MeioSac + 2.f), FVector(8.f, 0.3f, 8.f), FRotator::ZeroRotator);
}

void ACliente::CriarBuque()
{
	if (GrupoBuque || !M) return;
	const float H = Altura;
	// Origem = topo do cone de papel; a mao segura NPC_BUQUE_PEGA * H abaixo (AtualizarCarga).
	GrupoBuque = Pivo(Raiz, FVector::ZeroVector);
	UMaterialInterface* Verde = M->Cor(TEXT("#4f8a3a"), 0.7f);
	PapelBuque = Peca(GrupoBuque, NPC_CONE, FVector(0.f, 0.f, -0.03f * H), FVector(0.2f * H, 0.2f * H, 0.3f * H), M->Cor(TEXT("#c79a66"), 0.9f), FRotator(180.f, 0.f, 0.f));
	for (int32 i = 0; i < 5; i++)
	{
		const float A = i * 2.f * UE_PI / 5.f + 0.3f;
		UStaticMeshComponent* Folha = Peca(GrupoBuque, NPC_ESFERA, FVector(FMath::Cos(A) * 0.09f * H, FMath::Sin(A) * 0.09f * H, 0.1f * H), FVector(0.03f * H, 0.03f * H, 0.07f * H), Verde,
			FRotator(-25.f, FMath::RadiansToDegrees(A), 0.f), false);
		HastesCorte::FolhagemNaMao(Folha, A, Semente + i);   // ramo de ruscus/eucalipto real, se importado
	}
	for (int32 i = 0; i < 12; i++)
	{
		FVector P(0.f, 0.f, 0.145f * H);
		if (i > 0 && i <= 5)
		{
			const float A = (i - 1) * 2.f * UE_PI / 5.f;
			P = FVector(FMath::Cos(A) * 0.045f * H, FMath::Sin(A) * 0.045f * H, 0.13f * H);
		}
		else if (i > 5)
		{
			const float A = (i - 6) * 2.f * UE_PI / 6.f + 0.5f;
			P = FVector(FMath::Cos(A) * 0.08f * H, FMath::Sin(A) * 0.08f * H, 0.105f * H);
		}
		FloresBuque.Add(Peca(GrupoBuque, NPC_ESFERA, P, FVector(0.05f * H, 0.05f * H, 0.044f * H), Verde, FRotator::ZeroRotator, false));
	}
	// Laco da fita na frente do papel.
	UMaterialInterface* Fita = M->Cor(TEXT("#fbf8f1"), 0.4f);
	for (float S : { -1.f, 1.f })
		Peca(GrupoBuque, NPC_ESFERA, FVector(0.05f * H, S * 0.018f * H, -0.07f * H), FVector(0.01f * H, 0.03f * H, 0.018f * H), Fita, FRotator(0.f, 0.f, S * 20.f), false);
	GrupoBuque->SetVisibility(false, true);
}

void ACliente::CriarVassoura()
{
	// Cabeca (cerdas) e cabo separados, os dois presos na Raiz e postos a cada quadro em AtualizarVassoura: as cerdas
	// ficam no chao e o cabo passa pelas palmas (mao esquerda perto da ponta, direita no meio do cabo).
	if (GrupoVassoura || !M) return;
	const float H = Altura;
	const float Encaixe = VASS_ENCAIXE * H;
	const float Cerdas = Encaixe - 0.025f * H;
	GrupoVassoura = Pivo(Raiz, FVector::ZeroVector);
	Peca(GrupoVassoura, NPC_CUBO, FVector(0.f, 0.f, Encaixe - 0.0125f * H), FVector(0.035f * H, 0.17f * H, 0.025f * H), M->Cor(TEXT("#2f7a3a"), 0.6f), FRotator::ZeroRotator, false);
	Peca(GrupoVassoura, NPC_CUBO, FVector(0.f, 0.f, Cerdas * 0.5f), FVector(0.03f * H, 0.165f * H, Cerdas), M->Cor(TEXT("#e0c27a"), 0.95f), FRotator::ZeroRotator, false);
	CaboVassoura = Pivo(Raiz, FVector::ZeroVector);
	const float Cabo = VASS_CABO * H;
	Peca(CaboVassoura, NPC_CILINDRO, FVector(0.f, 0.f, Cabo * 0.5f), FVector(0.016f * H, 0.016f * H, Cabo), M->Cor(TEXT("#b5835a"), 0.7f), FRotator::ZeroRotator, false);
	GrupoVassoura->SetVisibility(false, true);
	CaboVassoura->SetVisibility(false, true);
}

void ACliente::AtualizarVassoura()
{
	// O cabo passa pela mao direita (mao de baixo) na direcao planejada pela animacao; com as duas maos no cabo
	// (varrendo) a direcao e a da reta entre as duas palmas. A cabeca fica deitada no chao onde o cabo chega.
	if (!GrupoVassoura || !CaboVassoura) return;
	const FTransform T = GetActorTransform();
	const FVector Cima(0.f, 0.f, 1.f);
	FVector Eixo = T.TransformVectorNoScale(VassouraEixo).GetSafeNormal();
	const FVector Baixo = PegaMundo(1, RAIO_PEGA_CABO);
	if (VassouraDuas > 0.01f)
	{
		const FVector Duas = (PegaMundo(0, RAIO_PEGA_CABO) - Baixo).GetSafeNormal();
		if (Duas.Z > 0.2) Eixo = FMath::Lerp(Eixo, Duas, static_cast<double>(FMath::Square(FMath::Clamp(VassouraDuas, 0.f, 1.f)))).GetSafeNormal();
	}
	if (Eixo.Z < NPC_VASS_EIXO_MIN) Eixo = (FVector(Eixo.X, Eixo.Y, 0.f).GetSafeNormal() * FMath::Sqrt(1.f - FMath::Square(NPC_VASS_EIXO_MIN)) + Cima * NPC_VASS_EIXO_MIN).GetSafeNormal();
	const float Encaixe = VASS_ENCAIXE * Altura;
	const double Chao = GetActorLocation().Z + Encaixe + VassouraLevanta;
	const double Desce = FMath::Max(0.0, (Baixo.Z - Chao) / Eixo.Z);
	const FVector Ponta = Baixo - Eixo * Desce;
	FVector Largura(Eixo.X, Eixo.Y, 0.f);
	Largura = Largura.SizeSquared() > 1e-4 ? Largura.GetSafeNormal() : T.GetRotation().GetRightVector();
	GrupoVassoura->SetWorldLocationAndRotation(Ponta - Cima * Encaixe, FRotationMatrix::MakeFromYZ(Largura, Cima).Rotator());
	CaboVassoura->SetWorldLocationAndRotation(Ponta, FRotationMatrix::MakeFromZ(Eixo).Rotator());
}

void ACliente::CriarRegador()
{
	if (GrupoRegador || !M) return;
	// O mesmo regador verde do caixote "Regadores a venda" (ALojaFlor::Regador); a mao segura no alto da alca.
	GrupoRegador = Pivo(Raiz, FVector::ZeroVector);
	MontarRegador(GrupoRegador, M->Cor(TEXT("#5aa469"), 0.5f), 0.f);
	GrupoRegador->SetVisibility(false, true);
}

void ACliente::MontarRegador(USceneComponent* Pai, UMaterialInterface* Mat, float DZ)
{
	// cm, base em DZ: corpo de 17 x 19 cm, bico comprido com crivo para a frente (+X) e alca em arco por cima.
	const FVector Z0(0.f, 0.f, DZ);
	Peca(Pai, NPC_CILINDRO, Z0 + FVector(0.f, 0.f, 9.5f), FVector(17.f, 17.f, 19.f), Mat);
	Vareta(Pai, Z0 + FVector(6.f, 0.f, 4.f), Z0 + FVector(22.f, 0.f, 19.f), 2.2f, Mat);
	Peca(Pai, NPC_CILINDRO, Z0 + FVector(23.f, 0.f, 20.f), FVector(5.f, 5.f, 2.5f), Mat, FRotationMatrix::MakeFromZ(FVector(1.f, 0.f, 0.95f).GetSafeNormal()).Rotator(), false);
	Vareta(Pai, Z0 + FVector(-6.f, 0.f, 19.f), Z0 + FVector(-4.f, 0.f, 27.f), 1.6f, Mat);
	Vareta(Pai, Z0 + FVector(-4.f, 0.f, 27.f), Z0 + FVector(4.f, 0.f, 27.f), 1.6f, Mat);
	Vareta(Pai, Z0 + FVector(4.f, 0.f, 27.f), Z0 + FVector(6.f, 0.f, 19.f), 1.6f, Mat);
}

void ACliente::LevarAcessorio(const FString& Id, const FLinearColor& Cor)
{
	if (!M || GrupoAcessorio) return;
	// Origem = onde a mao esquerda segura; cm do mundo, preso na Raiz e posto na palma a cada quadro (AtualizarCarga).
	GrupoAcessorio = Pivo(Raiz, FVector::ZeroVector);
	UMaterialInterface* Mat = M->CorL(Cor, 0.5f);
	if (Id.StartsWith(TEXT("regador")))
		MontarRegador(GrupoAcessorio, Mat, -NPC_REGADOR_ALCA);
	else if (Id == TEXT("vaso_vazio"))
	{
		// Cachepo de ceramica seguro pela borda: parede aberta (fora e dentro) e fundo.
		const TArray<FVector4f> Parede = { FVector4f(-15.f, 5.5f, 5.5f, 0.f), FVector4f(-1.f, 7.5f, 7.5f, 0.f), FVector4f(0.f, 7.8f, 7.8f, 0.f) };
		TArray<FVector4f> Dentro;
		for (const FVector4f& Anel : Parede) Dentro.Add(FVector4f(Anel.X, Anel.Y - 0.6f, Anel.Z - 0.6f, Anel.W));
		Revolucao(GrupoAcessorio, Parede, 0.f, 360.f, Mat, true);
		Revolucao(GrupoAcessorio, Dentro, 0.f, 360.f, Mat, false, true);
		Peca(GrupoAcessorio, NPC_CILINDRO, FVector(0.f, 0.f, -14.6f), FVector(11.f, 11.f, 0.8f), Mat, FRotator::ZeroRotator, false);
	}
	else if (Id == TEXT("adubo"))
	{
		// Pacote de adubo em pe, com a dobra de cima (onde a mao segura) e o rotulo branco.
		Peca(GrupoAcessorio, NPC_CUBO, FVector(0.f, 0.f, -9.f), FVector(6.f, 11.f, 16.f), Mat);
		Peca(GrupoAcessorio, NPC_CUBO, FVector(0.f, 0.f, -0.8f), FVector(4.f, 11.5f, 1.6f), Mat, FRotator::ZeroRotator, false);
		for (float S : { -1.f, 1.f })
			Peca(GrupoAcessorio, NPC_CUBO, FVector(0.f, S * 5.55f, -10.f), FVector(4.5f, 0.2f, 7.f), M->Cor(TEXT("#f4f1ea"), 0.7f), FRotator::ZeroRotator, false);
	}
	else if (Id == TEXT("cartao"))
	{
		// Cartao de mensagem no envelope, preso entre os dedos.
		Peca(GrupoAcessorio, NPC_CUBO, FVector(0.f, 0.f, -4.f), FVector(11.f, 0.4f, 7.5f), Mat, FRotator::ZeroRotator, false);
		Peca(GrupoAcessorio, NPC_CUBO, FVector(0.f, 0.25f, -3.f), FVector(10.f, 0.1f, 6.f), M->Cor(TEXT("#fbf8f1"), 0.8f), FRotator::ZeroRotator, false);
	}
	else
	{
		// Sacola de presente kraft com alcas de fita e papel de seda saindo pela boca.
		const float L = 16.f, F = 8.f, AltPres = 20.f, BocaPres = -8.f;
		Peca(GrupoAcessorio, NPC_CUBO, FVector(0.f, 0.f, BocaPres - AltPres * 0.5f), FVector(L, F, AltPres), Mat);
		Peca(GrupoAcessorio, NPC_CUBO, FVector(0.f, 0.f, BocaPres + 2.f), FVector(L * 0.75f, F * 0.6f, 5.f), M->Cor(TEXT("#f8cddc"), 0.9f), FRotator(0.f, 0.f, 8.f), false);
		UMaterialInterface* Fita = M->Cor(NPC_FITA, 0.5f);
		for (float S : { -1.f, 1.f })
			for (float Q : { -1.f, 1.f })
				Vareta(GrupoAcessorio, FVector(Q * L * 0.2f, S * F * 0.5f, BocaPres), FVector(Q * 0.6f, S * 0.5f, 0.f), 0.6f, Fita);
	}
	bAcessorio = true;
	AtualizarCarga(0.f);
}

void ACliente::CriarPostIt()
{
	if (GrupoPostIt || Mao.Num() < 2) return;
	const float H = Altura;
	GrupoPostIt = Pivo(Mao[1], FVector(0.01f * H, 0.f, -0.09f * H));
	Peca(GrupoPostIt, NPC_CUBO, FVector::ZeroVector, FVector(0.045f * H, 0.002f * H, 0.045f * H), M->Cor(TEXT("#ffe66d"), 0.9f), FRotator::ZeroRotator, false);
	GrupoPostIt->SetVisibility(false, true);
}

void ACliente::CriarCelular()
{
	if (GrupoCelular || Mao.Num() < 2 || !Mao[1]) return;
	const float H = Altura;
	UMaterialInterface* MCorpo = M->Cor(TEXT("#1c1c1c"), 0.3f);
	UMaterialInterface* MTela = M->Emissivo(TEXT("#8fc9ff"), 1.5f);
	if (MalhaPessoa && AnimMalha && AnimMalha->Rig.bPronto)
	{
		// Na palma da mao direita (pivo do osso: eixos do ator na pose neutra): costas do aparelho na palma, tela para
		// onde a palma olha, comprido girado em relacao a mao (os dedos abracam a borda, o polegar fica na tela).
		const FRigPessoa& Rig = AnimMalha->Rig;
		const FVector Dedos = Rig.DedosNeutro[1], Palma = Rig.PalmaNeutra[1];
		const FVector Comprido = FQuat(Palma, FMath::DegreesToRadians(NPC_CEL_GIRO)).RotateVector(Dedos);
		GrupoCelular = Pivo(Mao[1], Dedos * Rig.DistPalma + Palma * (0.004f * H + 0.8f) + Comprido * NPC_CEL_AVANCO);
		GrupoCelular->SetRelativeRotation(FRotationMatrix::MakeFromZY(Comprido, -Palma).Rotator());
	}
	else GrupoCelular = Pivo(Mao[1], FVector(0.004f * H, 0.f, -0.075f * H));
	Peca(GrupoCelular, NPC_CUBO, FVector::ZeroVector, FVector(0.04f * H, 0.008f * H, 0.085f * H), MCorpo, FRotator::ZeroRotator, false);
	Peca(GrupoCelular, NPC_CUBO, FVector(0.f, -0.0045f * H, 0.f), FVector(0.034f * H, 0.001f * H, 0.074f * H), MTela, FRotator::ZeroRotator, false);
	GrupoCelular->SetVisibility(false, true);
}

void ACliente::Segurar(UStaticMesh* Malha, float Escala)
{
	if (!NaMao) return;
	if (!Malha)
	{
		Soltar();
		return;
	}
	// A mesma malha da instancia da prateleira (especie e variante de cor) na mesma escala: 1:1 com o mundo.
	EscalaVaso = FMath::Max(0.05f, Escala);
	NaMao->SetStaticMesh(Malha);
	NaMao->SetRelativeScale3D(FVector(EscalaVaso));
	// Medidas pela caixa da malha: altura da planta; o vaso pela tabela de diametros do gerador (P11..P28).
	const FBox CaixaMalha = Malha->GetBoundingBox();
	const float AltMalha = FMath::Max(1.f, static_cast<float>(CaixaMalha.Max.Z - CaixaMalha.Min.Z));
	BaseVaso = static_cast<float>(CaixaMalha.Min.Z) * EscalaVaso;
	AltPlanta = AltMalha * EscalaVaso;
	DiamVaso = NPC_DiametroVaso(AltMalha) * EscalaVaso;
	AltVaso = DiamVaso * NPC_VASO_ALTURA;
	EmbrulhoAtual = EEmbrulho::Nenhum;
	bNoBalcao = false;
	TrocaBalcao = 0;
	PegaAtual = EPega::Vaso;
	AtualizarVisiveis();
	AtualizarCarga(0.f);
}

void ACliente::SegurarMaco(const FLinearColor& CorFlor, int32 Hastes)
{
	CriarMaco();
	if (!GrupoMaco) return;
	// Hastes reais do item (HastesCorte.h), tantas quantas o cliente levou (ate 12); sem as malhas, as pecas antigas.
	HastesVisiveis = FMath::Clamp(Hastes, 1, FloresMaco.Num());
	TArray<UStaticMeshComponent*> Usadas;
	Usadas.Append(FloresMaco.GetData(), HastesVisiveis);
	if (!HastesCorte::MacoNaMao(Usadas, ItemMaco, CorFlor, Semente))
	{
		UMaterialInterface* MatFlor = M->CorL(CorFlor, 0.6f);
		for (UStaticMeshComponent* Flor : FloresMaco)
			if (Flor) Flor->SetMaterial(0, MatFlor);
	}
	EmbrulhoAtual = EEmbrulho::Nenhum;
	bNoBalcao = false;
	TrocaBalcao = 0;
	PegaAtual = EPega::Maco;
	AtualizarVisiveis();
	AtualizarCarga(0.f);
}

void ACliente::SegurarBuque(const FLinearColor& Papel, const TArray<FLinearColor>& Flores)
{
	CriarBuque();
	if (!GrupoBuque) return;
	if (PapelBuque) PapelBuque->SetMaterial(0, M->CorL(Papel, 0.9f));
	static const FLinearColor Padrao[] = { FLinearColor(0.85f, 0.2f, 0.35f), FLinearColor(0.95f, 0.75f, 0.8f), FLinearColor(0.97f, 0.95f, 0.9f) };
	// Cabecas realistas das flores do pedido (HastesCorte.h); sem as malhas, as pecas antigas pintadas.
	if (!HastesCorte::BuqueNaMao(FloresBuque, Flores, Semente))
		for (int32 i = 0; i < FloresBuque.Num(); i++)
		{
			const FLinearColor C = Flores.Num() > 0 ? Flores[i % Flores.Num()] : Padrao[i % 3];
			if (FloresBuque[i]) FloresBuque[i]->SetMaterial(0, M->CorL(C, 0.6f));
		}
	EmbrulhoAtual = EEmbrulho::Nenhum;
	bNoBalcao = false;
	TrocaBalcao = 0;
	PegaAtual = EPega::Buque;
	AtualizarVisiveis();
	AtualizarCarga(0.f);
}

void ACliente::SegurarFerramenta(EPega Qual)
{
	USceneComponent* G = nullptr;
	switch (Qual)
	{
	case EPega::Vassoura: CriarVassoura(); G = GrupoVassoura; break;
	case EPega::Regador: CriarRegador(); G = GrupoRegador; break;
	case EPega::PostIt: CriarPostIt(); G = GrupoPostIt; break;
	default: break;
	}
	if (!G)
	{
		Soltar();
		return;
	}
	EmbrulhoAtual = EEmbrulho::Nenhum;
	bNoBalcao = false;
	TrocaBalcao = 0;
	PegaAtual = Qual;
	AtualizarVisiveis();
	AtualizarCarga(0.f);
}

void ACliente::Soltar()
{
	if (GrupoAcessorio) GrupoAcessorio->SetVisibility(false, true);
	bAcessorio = false;
	PegaAtual = EPega::Nada;
	EmbrulhoAtual = EEmbrulho::Nenhum;
	bNoBalcao = false;
	TrocaBalcao = 0;
	AtualizarVisiveis();
}

void ACliente::Embrulhar(EEmbrulho Tipo)
{
	EEmbrulho Final = Tipo;
	switch (PegaAtual)
	{
	case EPega::Vaso:
		// Vaso pequeno (ate P17, planta ate 60 cm) vai na sacola; maior vai embrulhado no papel kraft.
		if (Final == EEmbrulho::Sacola && (DiamVaso > NPC_SACOLA_MAX_DIAM || AltPlanta > NPC_SACOLA_MAX_ALT)) Final = EEmbrulho::Papel;
		if (Final == EEmbrulho::Papel) MontarEmbrulhoVaso();
		else if (Final == EEmbrulho::Sacola) MontarSacola();
		break;
	case EPega::Maco:
		if (Final != EEmbrulho::Nenhum)
		{
			Final = EEmbrulho::Papel;
			CriarEmbrulhoMaco();
		}
		break;
	default:
		Final = EEmbrulho::Nenhum;   // buque ja vem embrulhado; ferramenta nao se embrulha
		break;
	}
	EmbrulhoAtual = Final;
	AtualizarVisiveis();
	AtualizarCarga(0.f);
}

void ACliente::PousarNoBalcao(const FVector& Ponto, const FVector& Lado)
{
	if (bNoBalcao || TrocaBalcao > 0) return;
	if (PegaAtual != EPega::Vaso && PegaAtual != EPega::Maco && PegaAtual != EPega::Buque) return;
	BalcaoPonto = Ponto;
	BalcaoLado = NPCD_Chao(Lado).GetSafeNormal();
	if (BalcaoLado.IsNearlyZero()) BalcaoLado = FVector(0.f, 1.f, 0.f);
	// Estende os bracos para o balcao; no meio do gesto o item sai das maos e fica no tampo.
	Gesto(EGesto::Entregar, NPC_TROCA_GESTO);
	TrocaBalcao = 1;
	TrocaT = NPC_TROCA_MEIO;
}

void ACliente::PegarDoBalcao()
{
	if (TrocaBalcao > 0)
	{
		// Ainda nem tinha soltado: continua nas maos.
		TrocaBalcao = 0;
		bNoBalcao = false;
		return;
	}
	if (!bNoBalcao) return;
	Gesto(EGesto::Entregar, NPC_TROCA_GESTO);
	TrocaBalcao = -1;
	TrocaT = NPC_TROCA_MEIO;
}

FVector ACliente::PalmaMundo(int32 K) const
{
	// Pessoa realista: a palma que o motor acabou de posicionar (mesma pose que vai para os ossos, sem atraso).
	if (MalhaPessoa && AnimMalha && AnimMalha->Motor.bPalmaPronta && (K == 0 || K == 1))
		return GetActorTransform().TransformPosition(AnimMalha->Motor.Palma[K]);
	// Pivo do pulso (preso ao osso da mao na malha realista, ou o pivo Mao do corpo procedural): o eixo -Z dele aponta
	// para os dedos na pose neutra e gira junto com a mao, entao o centro da palma acompanha a animacao.
	if (Mao.IsValidIndex(K) && Mao[K]) return Mao[K]->GetComponentTransform().TransformPosition(FVector(0.f, 0.f, -NPC_PALMA * Altura));
	return GetActorLocation() + GetActorRotation().RotateVector(FVector(30.f, K == 0 ? -12.f : 12.f, 0.58f * Altura));
}

FVector ACliente::PegaMundo(int32 K, float Raio) const
{
	if (MalhaPessoa && AnimMalha && AnimMalha->Motor.bPalmaPronta && (K == 0 || K == 1))
	{
		const FMotorPessoa& Mo = AnimMalha->Motor;
		return GetActorTransform().TransformPosition(Mo.Palma[K] + Mo.NormalPalma(AnimMalha->Rig, K) * Raio);
	}
	return PalmaMundo(K);
}

FRotator ACliente::Pendulo(int32 K, const FVector& MaoMundo, float Comprimento, float Dt)
{
	// Pendulo amortecido preso na mao: a mao acelera para um lado, o que esta pendurado fica para tras e balanca.
	// Pitch: frente/tras; Roll: lados (referencial do ator). Sem Dt (primeiro quadro) so guarda a mao.
	if (!bPendIni[K] || Dt <= 0.f || Dt > 0.2f)
	{
		bPendIni[K] = true;
		PendMao[K] = MaoMundo;
		PendVelMao[K] = FVector::ZeroVector;
		return FRotator(FMath::RadiansToDegrees(PendP[K]), GetActorRotation().Yaw, FMath::RadiansToDegrees(PendR[K]));
	}
	const FVector VelMao = (MaoMundo - PendMao[K]) / Dt;
	const FVector Acel = GetActorTransform().InverseTransformVectorNoScale((VelMao - PendVelMao[K]) / Dt);
	PendMao[K] = MaoMundo;
	PendVelMao[K] = VelMao;
	const float W0 = FMath::Sqrt(NPC_GRAVIDADE / FMath::Max(5.f, Comprimento));
	const float Amort = 2.f * NPC_PENDULO_AMORT * W0;
	const float AX = FMath::Clamp(static_cast<float>(Acel.X), -NPC_PENDULO_ACEL, NPC_PENDULO_ACEL);
	const float AY = FMath::Clamp(static_cast<float>(Acel.Y), -NPC_PENDULO_ACEL, NPC_PENDULO_ACEL);
	// Semi-implicito em passos de ate 1/60 s (estavel).
	const int32 Passos = FMath::Clamp(FMath::CeilToInt(Dt * 60.f), 1, 6);
	const float H = Dt / static_cast<float>(Passos);
	for (int32 i = 0; i < Passos; i++)
	{
		PendVP[K] += (-W0 * W0 * FMath::Sin(PendP[K]) - Amort * PendVP[K] - AX / Comprimento) * H;
		PendVR[K] += (-W0 * W0 * FMath::Sin(PendR[K]) - Amort * PendVR[K] + AY / Comprimento) * H;
		PendP[K] = FMath::Clamp(PendP[K] + PendVP[K] * H, -0.6f, 0.6f);
		PendR[K] = FMath::Clamp(PendR[K] + PendVR[K] * H, -0.5f, 0.5f);
	}
	return FRotator(FMath::RadiansToDegrees(PendP[K]), GetActorRotation().Yaw, FMath::RadiansToDegrees(PendR[K]));
}

void ACliente::AtualizarCarga(float Dt)
{
	// Troca com o balcao no meio do gesto (pousar ou pegar de volta).
	if (TrocaBalcao != 0)
	{
		TrocaT -= Dt;
		if (TrocaT <= 0.f)
		{
			bNoBalcao = TrocaBalcao > 0;
			TrocaBalcao = 0;
		}
	}
	const float Yaw = static_cast<float>(GetActorRotation().Yaw);
	// Acessorio comprado junto: na mao esquerda (pela alca/borda), balancando como pendulo.
	if (GrupoAcessorio && bAcessorio)
	{
		const FVector Alca = PegaMundo(0, RAIO_PEGA_ALCA);
		GrupoAcessorio->SetWorldLocationAndRotation(Alca, Pendulo(0, Alca, NPC_PENDULO_ACESSORIO, Dt));
	}
	if (PegaAtual == EPega::Vassoura)
	{
		AtualizarVassoura();
		return;
	}
	if (PegaAtual != EPega::Vaso && PegaAtual != EPega::Maco && PegaAtual != EPega::Buque && PegaAtual != EPega::Regador) return;
	const FVector Cima(0.f, 0.f, 1.f);
	if (bNoBalcao)
	{
		// No balcao: vaso em pe (dentro da sacola, se ja foi embrulhado), maco e buque deitados ao longo do tampo.
		const FRotator GiroBalcao(0.f, static_cast<float>(BalcaoLado.Rotation().Yaw), 0.f);
		const FRotator Deitado = FRotationMatrix::MakeFromZX(BalcaoLado, Cima).Rotator();
		switch (PegaAtual)
		{
		case EPega::Vaso:
			if (!NaMao) break;
			if (EmbrulhoAtual == EEmbrulho::Sacola && GrupoSacola)
			{
				GrupoSacola->SetWorldLocationAndRotation(BalcaoPonto - Cima * FundoSacola, GiroBalcao);
				NaMao->SetWorldLocationAndRotation(BalcaoPonto + Cima * (NPC_SACOLA_PAREDE - BaseVaso), GiroBalcao);
			}
			else NaMao->SetWorldLocationAndRotation(BalcaoPonto - Cima * BaseVaso, GiroBalcao);
			break;
		case EPega::Maco:
			if (GrupoMaco) GrupoMaco->SetWorldLocationAndRotation(BalcaoPonto + Cima * NPC_MACO_DEITADO_ALT - BalcaoLado * NPC_MACO_DEITADO_RECUO, Deitado);
			break;
		case EPega::Buque:
			if (GrupoBuque) GrupoBuque->SetWorldLocationAndRotation(BalcaoPonto + Cima * (0.1f * Altura) - BalcaoLado * (0.03f * Altura), Deitado);
			break;
		default:
			break;
		}
		return;
	}
	const FRotator GiroCorpo(0.f, Yaw, 0.f);
	switch (PegaAtual)
	{
	case EPega::Vaso:
		if (!NaMao) break;
		if (EmbrulhoAtual == EEmbrulho::Sacola && GrupoSacola)
		{
			// Sacola pendurada pelas alcas na mao direita (pendulo pela aceleracao da mao); o vaso em pe no fundo dela.
			const FVector Alcas = PegaMundo(1, RAIO_PEGA_ALCA);
			const FRotator GiroSacola = Pendulo(1, Alcas, -FundoSacola * 0.6f, Dt);
			GrupoSacola->SetWorldLocationAndRotation(Alcas, GiroSacola);
			NaMao->SetWorldLocationAndRotation(Alcas + GiroSacola.RotateVector(FVector(0.f, 0.f, FundoSacola + NPC_SACOLA_PAREDE - BaseVaso)), GiroSacola);
		}
		else
		{
			// As duas palmas dos lados do vaso, na metade da altura dele; de pe, virado para onde a pessoa olha.
			const FVector Meio = (PalmaMundo(0) + PalmaMundo(1)) * 0.5f;
			NaMao->SetWorldLocationAndRotation(Meio - Cima * (BaseVaso + AltVaso * 0.5f), GiroCorpo);
		}
		break;
	case EPega::Maco:
		// Uma mao no punho do maco, flores para cima e um pouco para a frente.
		if (GrupoMaco) GrupoMaco->SetWorldLocationAndRotation(PegaMundo(1, RAIO_PEGA_HASTES), FRotator(NPC_INCLINA_MAO, Yaw, 0.f));
		break;
	case EPega::Buque:
		if (GrupoBuque)
		{
			const FRotator GiroBuque(NPC_INCLINA_MAO, Yaw, 0.f);
			GrupoBuque->SetWorldLocationAndRotation(PegaMundo(1, RAIO_PEGA_HASTES) + GiroBuque.RotateVector(FVector(0.f, 0.f, NPC_BUQUE_PEGA * Altura)), GiroBuque);
		}
		break;
	case EPega::Regador:
		if (GrupoRegador)
		{
			// Pela alca: a mao fica no alto do arco; regando, o regador gira em volta da mao e o bico desce.
			const FRotator GiroRegador(GestoAtual == EGesto::Regar ? -32.f * PesoGestoAtual : 0.f, Yaw, 0.f);
			GrupoRegador->SetWorldLocationAndRotation(PegaMundo(1, RAIO_PEGA_ALCA) - GiroRegador.RotateVector(FVector(0.f, 0.f, NPC_REGADOR_ALCA)), GiroRegador);
		}
		break;
	default:
		break;
	}
}

// ======================= fala, gestos e reacao =======================

void ACliente::CriarBalao()
{
	if (Balao) return;
	Balao = Pivo(Raiz, FVector(0.f, 0.f, Altura + 30.f));
	BalaoFundo = Peca(Balao, NPC_PLANO, FVector::ZeroVector, FVector(30.f, 100.f, 1.f), M->Cor(TEXT("#fffdf5"), 0.9f), FRotator(-90.f, 0.f, 0.f), false);
	BalaoTexto = NewObject<UTextRenderComponent>(this);
	BalaoTexto->SetMobility(EComponentMobility::Movable);
	BalaoTexto->SetupAttachment(Balao);
	BalaoTexto->SetRelativeLocation(FVector(0.6f, 0.f, 0.f));
	BalaoTexto->SetHorizontalAlignment(EHTA_Center);
	BalaoTexto->SetVerticalAlignment(EVRTA_TextCenter);
	BalaoTexto->SetWorldSize(NPC_LETRA);
	BalaoTexto->SetTextRenderColor(FColor(45, 45, 45));
	BalaoTexto->SetCastShadow(false);
	BalaoTexto->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BalaoTexto->RegisterComponent();
	Balao->SetVisibility(false, true);
}

void ACliente::Falar(const FString& Texto, float Segundos)
{
	if (Texto.IsEmpty() || !M) return;
	CriarBalao();
	int32 Linhas = 1, Maior = 1;
	const FString Quebrado = NPC_Quebrar(Texto, Linhas, Maior);
	BalaoTexto->SetText(FText::FromString(Quebrado));
	const float Largura = Maior * NPC_LETRA * 0.55f + 10.f;
	const float AltBalao = Linhas * NPC_LETRA * 1.2f + 6.f;
	BalaoFundo->SetRelativeScale3D(FVector(AltBalao / 100.f, Largura / 100.f, 1.f));
	Balao->SetRelativeLocation(FVector(0.f, 0.f, Altura + 22.f + AltBalao * 0.5f));
	Balao->SetVisibility(true, true);
	FalaFim = Tempo + Segundos;
	AtualizarBalao();
}

void ACliente::Gesto(EGesto Qual, float Segundos)
{
	if (GestoAtual == EGesto::Celular && Qual != EGesto::Celular && GrupoCelular) GrupoCelular->SetVisibility(false, true);
	GestoAtual = Qual;
	GestoT = 0.f;
	GestoDur = FMath::Max(0.3f, Segundos);
	if (Qual == EGesto::Celular)
	{
		CriarCelular();
		if (GrupoCelular) GrupoCelular->SetVisibility(true, true);
	}
}

void ACliente::Reagir(float Nota)
{
	const float N = FMath::Clamp(Nota / 100.f, 0.f, 1.f);
	Satisfacao = FMath::Clamp(Satisfacao * 0.4f + N * 0.6f, 0.f, 1.f);
	const bool bMaosCheias = MaosCheias();
	const TCHAR* Obrigado = bFeminino ? TEXT("obrigada") : TEXT("obrigado");
	if (N >= 0.9f)
	{
		Humor(1.f);
		if (bMaosCheias) Pulo = 1.f;
		else Gesto(EGesto::Palmas, 2.2f);
		Falar(FString::Printf(TEXT("Perfeito! Amei, %s!"), Obrigado), 3.5f);
	}
	else if (N >= 0.7f)
	{
		Humor(0.7f);
		Gesto(bMaosCheias ? EGesto::Falar : EGesto::Polegar, 1.8f);
		Falar(FString::Printf(TEXT("Ficou lindo, %s!"), Obrigado), 3.f);
	}
	else if (N >= 0.5f)
	{
		Humor(0.1f);
		Gesto(EGesto::Falar, 1.5f);
		Falar(TEXT("Ta bom, serve."), 3.f);
	}
	else if (N >= 0.3f)
	{
		Humor(-0.4f);
		Gesto(EGesto::Decepcao, 2.f);
		Falar(TEXT("Hmm... esperava mais."), 3.f);
	}
	else
	{
		Humor(-1.f);
		Gesto(bMaosCheias ? EGesto::Falar : EGesto::Bravo, 2.5f);
		Falar(TEXT("Nao foi isso que eu pedi!"), 3.5f);
	}
}

void ACliente::AtualizarBalao()
{
	if (!Balao || !Balao->IsVisible()) return;
	if (Tempo > FalaFim)
	{
		Balao->SetVisibility(false, true);
		return;
	}
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam) return;
	const FVector Ver = Cam->GetCameraLocation() - Balao->GetComponentLocation();
	const bool bPerto = Ver.SizeSquared() < FMath::Square(NPC_BALAO_ALCANCE);
	if (BalaoFundo) BalaoFundo->SetVisibility(bPerto);
	if (BalaoTexto) BalaoTexto->SetVisibility(bPerto);
	if (bPerto) Balao->SetWorldRotation(FRotator(0.f, Ver.Rotation().Yaw, 0.f));
}

// ======================= caminhar =======================

void ACliente::Ir(const TArray<FVector>& Pontos)
{
	Caminho = Pontos;
	bGirar = false;
	TempoEsperando = 0.f;
	bFalouPorta = false;
	if (Caminho.Num() == 0)
	{
		Ancora = GetActorLocation();
		bTemAncora = true;
	}
}

void ACliente::Olhar(const FVector& Alvo)
{
	FVector D = Alvo - GetActorLocation();
	D.Z = 0.f;
	if (D.IsNearlyZero()) return;
	GiroAlvo = static_cast<float>(D.Rotation().Yaw);
	bGirar = FMath::Abs(FMath::FindDeltaAngleDegrees(static_cast<float>(GetActorRotation().Yaw), GiroAlvo)) > 2.f;
}

void ACliente::OlharCabeca(const FVector& Alvo, float Segundos)
{
	AlvoCabeca = Alvo;
	TempoCabeca = Segundos;
}

void ACliente::EscolherEspiada()
{
	// Gente de verdade olha para frente, para os produtos (abaixo da linha dos olhos) e para quem esta perto (mais
	// quem vem na direcao dela). O indeciso olha mais em volta.
	bEspiadaPonto = false;
	EspiadaYaw = 0.f;
	EspiadaPitch = 0.f;
	ProxEspiada = FMath::FRandRange(NPC_ESPIADA_MIN, NPC_ESPIADA_MAX) * (Personalidade == EPersonalidade::Indeciso ? 0.7f : 1.f);
	const float Sorte = FMath::FRand();
	if (Sorte < NPC_ESPIADA_FRENTE) return;
	const FVector Eu = GetActorLocation();
	const FVector Frente = GetActorForwardVector();
	if (Sorte < NPC_ESPIADA_FRENTE + NPC_ESPIADA_PESSOA)
	{
		// Alguem perto e na frente (nao vira a cabeca para tras); o jogador conta.
		FVector Melhor = FVector::ZeroVector;
		float MelhorNota = 0.f;
		auto Considerar = [&](const FVector& PontoCabeca, const FVector& VelOutro)
		{
			const FVector D = PontoCabeca - Eu;
			const float Dist = static_cast<float>(D.Size2D());
			if (Dist < 30.f || Dist > NPC_ESPIADA_ALCANCE) return;
			const float Na = static_cast<float>(FVector::DotProduct(D.GetSafeNormal2D(), Frente));
			if (Na < -0.2f) return;
			const float Vindo = FVector::DotProduct(VelOutro.GetSafeNormal2D(), -D.GetSafeNormal2D()) > 0.5f ? 1.5f : 1.f;
			const float Nota = (1.f - Dist / NPC_ESPIADA_ALCANCE) * (0.6f + Na) * Vindo * FMath::FRandRange(0.6f, 1.f);
			if (Nota > MelhorNota)
			{
				MelhorNota = Nota;
				Melhor = PontoCabeca;
			}
		};
		for (const ACliente* Outro : NPCD_Pessoas)
			if (Outro && Outro != this) Considerar(Outro->GetActorLocation() + FVector(0.f, 0.f, 0.92f * Outro->Altura), Outro->Velocidade());
		if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0)) Considerar(Cam->GetCameraLocation(), FVector::ZeroVector);
		if (MelhorNota > 0.f)
		{
			EspiadaPonto = Melhor;
			bEspiadaPonto = true;
			return;
		}
	}
	// Um ponto qualquer: prateleiras, vitrines, o chao da loja.
	EspiadaYaw = FMath::FRandRange(-40.f, 40.f);
	EspiadaPitch = FMath::FRandRange(-20.f, 4.f);
}

float ACliente::AlturaPerna(float Quadril, float Dobra) const
{
	return LCoxa * FMath::Cos(FMath::DegreesToRadians(Quadril)) + LCanela * FMath::Cos(FMath::DegreesToRadians(Quadril + Dobra)) + AltTornozelo;
}

bool ACliente::Bloqueado(const FVector& A, const FVector& B) const
{
	// Mesma colisao que segura o jogador (canal Pawn): paredes, balcao, vitrines, geladeira. As pessoas nao contam
	// (a capsula delas so responde ao canal Visibility) e o jogador e ignorado (o desvio cuida dele).
	const UWorld* Mundo = GetWorld();
	if (!Mundo) return false;
	FCollisionQueryParams Params(FName(TEXT("NPCDesvio")), false, this);
	if (const APawn* Jog = UGameplayStatics::GetPlayerPawn(this, 0)) Params.AddIgnoredActor(Jog);
	const FVector Sobe(0.f, 0.f, NPCD_SONDA_ALT);
	return Mundo->SweepTestByChannel(A + Sobe, B + Sobe, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(NPCD_SONDA_RAIO), Params);
}

bool ACliente::AlvoOcupado(const FVector& Alvo, const FVector& P0) const
{
	// Ocupa: quem esta parado ali, ou quem vai para o mesmo lugar e ja esta mais perto dele (chegou antes).
	const double MinhaDist = FVector::DistSquared2D(P0, Alvo);
	for (const ACliente* O : NPCD_Pessoas)
	{
		if (!O || O == this || O->GetWorld() != GetWorld()) continue;
		const FVector PosO = O->GetActorLocation();
		const bool bMesmoLugar = !O->Parado() && FVector::DistSquared2D(O->Caminho.Last(), Alvo) < FMath::Square(NPCD_ALVO_OCUPADO) &&
			FVector::DistSquared2D(PosO, Alvo) < MinhaDist;
		if (!O->Parado() && !bMesmoLugar) continue;
		if (FVector::DistSquared2D(PosO, Alvo) < FMath::Square(NPCD_ALVO_OCUPADO) &&
			FVector::DistSquared2D(PosO, P0) < FMath::Square(NPCD_PERTO_OCUPANTE)) return true;
	}
	return false;
}

FVector ACliente::Desviar(const FVector& P0, const FVector& VPref, const FVector& Dir, float DistAlvo, bool bUltimo, float VMax, bool& bEsperar, float& Lotacao)
{
	// Navegacao local estilo forcas sociais (Helbing) + antecipacao por tempo ate a colisao (Karamouzas/RVO):
	// a rota continua mandando; o desvio so corrige a velocidade perto dos outros.
	bEsperar = false;
	Lotacao = 0.f;
	const FVector Direita(-Dir.Y, Dir.X, 0.f);
	const FVector AlvoFinal = Caminho.Num() > 0 ? Caminho.Last() : P0;
	const FVector AlvoAgora = Caminho.Num() > 0 ? Caminho[0] : P0;
	const float VPrefTam = static_cast<float>(VPref.Size());
	// No ultimo trecho so preve ate chegar: quem esta parado depois do meu destino (fila) nao e obstaculo.
	const float Horizonte = (bUltimo && VPrefTam > 1.f) ? FMath::Clamp(DistAlvo / VPrefTam, 0.05f, NPCD_HORIZONTE) : NPCD_HORIZONTE;
	const bool bForcar = TempoEsperando > NPCD_ESPERA_MAX;   // esperou demais: passa assim mesmo (nunca trava)
	const float Seguir = TempoEsperando > NPCD_ENCOSTA ? NPCD_SEGUIR_PERTO : NPCD_SEGUIR;

	// Porta da loja (gargalo de fila unica).
	bool bNaPorta = false, bVaiPassar = false;
	FVector EixoPorta = FVector::ZeroVector;
	float Sentido = 0.f;
	if (NPCD_Porta.Raio > 0.f)
	{
		EixoPorta = NPCD_Chao(NPCD_Porta.B - NPCD_Porta.A).GetSafeNormal();
		const float DPorta = NPCD_DistSegmento(P0, NPCD_Porta.A, NPCD_Porta.B);
		bNaPorta = DPorta < NPCD_Porta.Raio;
		Sentido = static_cast<float>(FVector::DotProduct(Dir, EixoPorta));
		bVaiPassar = !bNaPorta && DPorta < NPCD_Porta.Raio + NPCD_PORTA_AVISO && FMath::Abs(Sentido) > 0.3f &&
			NPCD_DistSegmento(AlvoAgora, NPCD_Porta.A, NPCD_Porta.B) < NPCD_Porta.Raio;
	}

	FVector Forca = FVector::ZeroVector;
	float LimFrente = TNumericLimits<float>::Max();
	float LadoDesvio = 0.f, FrenteTrava = TNumericLimits<float>::Max();   // passo para o lado (+1 direita, -1 esquerda)
	auto Vizinho = [&](const FVector& PosO, const FVector& VelO, const FVector& DirO, float RaioO, bool bParadoO, bool bCoopera)
	{
		const FVector Rel = NPCD_Chao(P0 - PosO);
		const float DO = static_cast<float>(Rel.Size());
		if (DO > NPCD_ALCANCE) return;
		if (DO < NPCD_LOTADO) Lotacao += 1.f;
		float Soma = NPCD_RAIO + RaioO;
		float Conforto = Soma + NPCD_FOLGA;
		if (bUltimo)
		{
			// Pode chegar tao perto quanto o proprio destino deixa (lugares da fila a 75 cm), nunca dentro do outro.
			const float Cabe = FMath::Max(NPCD_ALVO_OCUPADO, static_cast<float>(FVector::Dist2D(AlvoFinal, PosO)) - 2.f);
			Soma = FMath::Min(Soma, Cabe);
			Conforto = FMath::Min(Conforto, Cabe);
		}
		const FVector Afasta = DO > 1.f ? Rel / DO : Direita;
		// 1) Separacao: dentro da zona de conforto empurra para longe.
		if (!bForcar && DO < Conforto) Forca += Afasta * (NPCD_K_SEPARA * (Conforto - DO));
		// 2) Antecipacao: onde vamos nos encontrar se cada um seguir como esta.
		const FVector VRel = NPCD_Chao(VPref - VelO);
		const float Tc = NPCD_TempoColisao(Rel, VRel, Soma);
		if (!bForcar && Tc > 0.f && Tc < Horizonte)
		{
			FVector Em = NPCD_Chao(Rel + VRel * Tc).GetSafeNormal();
			// De frente (ou parado bem no caminho): desvia pela direita, como na calcada.
			if (FMath::Abs(FVector::CrossProduct(Em, Dir).Z) < 0.25 && FVector::DotProduct(Em, Dir) < 0.0) Em = (Em + Direita).GetSafeNormal();
			const float Peso = (Horizonte - Tc) / Horizonte;
			const float Parte = (bCoopera && !bParadoO) ? 0.5f : 1.f;   // quem tambem anda desvia a outra metade
			Forca += Em * (VMax * NPCD_K_PREVE * Peso * Parte);
		}
		// 3) Fila indiana: alguem logo a frente no meu caminho -> nao chega mais perto que Seguir.
		const float Frente = -static_cast<float>(FVector::DotProduct(Rel, Dir));
		const float LadoComSinal = static_cast<float>(FVector::DotProduct(Rel, Direita));
		if (!bForcar && Frente > 0.f && FMath::Abs(LadoComSinal) < Soma * 0.9f)
		{
			const float VelDele = FMath::Max(0.f, static_cast<float>(FVector::DotProduct(VelO, Dir)));
			const float Minimo = bUltimo ? FMath::Min(Seguir, Soma) : Seguir;
			const float Pode = FMath::Max(0.f, VelDele + (Frente - Minimo) * 2.f);
			LimFrente = FMath::Min(LimFrente, Pode);
			// Travado por quem esta parado no caminho ou vem de frente: da um passo para o lado (quem vai no mesmo
			// sentido e so esta mais devagar nao e ultrapassado: fila indiana). Parado: pelo lado em que ele nao esta;
			// de frente: pela direita, como na calcada (os dois vao cada um para a sua direita e se cruzam).
			const bool bContra = FVector::DotProduct(VelO, Dir) < -NPCD_VEL_PARADO || FVector::DotProduct(DirO, Dir) < -0.3;
			if (Pode < 0.5f * NPCD_VEL_MIN && (bParadoO || bContra) && Frente < FrenteTrava)
			{
				FrenteTrava = Frente;
				LadoDesvio = bParadoO ? (LadoComSinal >= 0.f ? 1.f : -1.f) : 1.f;
			}
		}
		// 4) Porta: quem vem no sentido contrario (ou esta parado nela) passa primeiro; quem sai tem a vez.
		if (bVaiPassar && !bForcar)
		{
			const float DPortaO = NPCD_DistSegmento(PosO, NPCD_Porta.A, NPCD_Porta.B);
			const float SentO = static_cast<float>(FVector::DotProduct(VelO, EixoPorta));
			const bool bDeDentro = FVector::DotProduct(NPCD_Chao(PosO - NPCD_Porta.A), EixoPorta) < 0.0;
			if (DPortaO < NPCD_Porta.Raio && (SentO * Sentido < -NPCD_VEL_PARADO || bParadoO)) bEsperar = true;
			else if (Sentido < 0.f && SentO > 2.f * NPCD_VEL_PARADO && bDeDentro && DPortaO < NPCD_PRIORIDADE_SAIDA) bEsperar = true;
		}
	};
	for (const ACliente* O : NPCD_Pessoas)
	{
		if (!O || O == this || O->GetWorld() != GetWorld()) continue;
		const FVector DirO = O->Caminho.Num() > 0 ? NPCD_Chao(O->Caminho[0] - O->GetActorLocation()).GetSafeNormal() : FVector::ZeroVector;
		Vizinho(O->GetActorLocation(), O->VelMundo, DirO, NPCD_RAIO, O->Parado() && O->VelMundo.SizeSquared() < FMath::Square(NPCD_VEL_PARADO), true);
	}
	if (const APawn* Jog = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const FVector VelJ = NPCD_Chao(Jog->GetVelocity());
		Vizinho(Jog->GetActorLocation(), VelJ, VelJ.GetSafeNormal(), NPCD_RAIO_JOGADOR, VelJ.SizeSquared() < FMath::Square(NPCD_VEL_PARADO), false);
	}
	if (bEsperar) return FVector::ZeroVector;

	// Junta: para a frente nunca mais que o desejado (nem para tras); de lado limitado (e quase nada na porta).
	const FVector V = VPref + Forca;
	float Fwd = static_cast<float>(FVector::DotProduct(V, Dir));
	FVector Lat = V - Dir * Fwd;
	if (LadoDesvio != 0.f && !bNaPorta) Lat += Direita * (VMax * NPCD_DESVIO_LADO * LadoDesvio);
	float LatMax = VMax * NPCD_LATERAL_MAX;
	if (bNaPorta) LatMax *= NPCD_LATERAL_PORTA;
	if (bUltimo) LatMax *= FMath::Clamp(DistAlvo / NPCD_CHEGADA, 0.2f, 1.f);
	Lat = NPCD_Chao(Lat).GetClampedToMaxSize(LatMax);
	Fwd = FMath::Clamp(Fwd, 0.f, VPrefTam);
	Fwd = FMath::Min(Fwd, LimFrente);
	return Dir * Fwd + Lat;
}

FVector ACliente::AjusteParado(const FVector& P0, float Dt)
{
	// Quem esta parado so se mexe para abrir passagem a quem espera atras dele, para desgrudar de outro parado e para
	// sair da frente do jogador; depois volta devagar para o lugar (Ancora). Passinhos de verdade (VelAnim > 0).
	FVector Empurra = FVector::ZeroVector;
	bool bPorParado = false, bPedindo = false;
	const float Zona = 2.f * NPCD_RAIO + NPCD_FOLGA;
	for (const ACliente* O : NPCD_Pessoas)
	{
		if (!O || O == this || O->GetWorld() != GetWorld()) continue;
		const FVector PosO = O->GetActorLocation();
		const FVector Rel = NPCD_Chao(P0 - PosO);
		const float DO = static_cast<float>(Rel.Size());
		if (DO > Zona + 40.f) continue;
		if (!O->Parado() && O->TempoEsperando > NPCD_PEDE_PASSAGEM)
		{
			// Alguem esperando para passar por onde estou: um passo para o lado, saindo da linha dele.
			const FVector DirO = NPCD_Chao(O->Caminho[0] - PosO).GetSafeNormal();
			const float Adiante = static_cast<float>(FVector::DotProduct(Rel, DirO));
			const float Falta = static_cast<float>(FVector::Dist2D(O->Caminho[0], PosO));
			if (Adiante > 0.f && Adiante < Falta + NPCD_RAIO)
			{
				bPedindo = true;
				FVector Fora = Rel - DirO * Adiante;
				if (Fora.SizeSquared() < 1.0) Fora = FVector(-DirO.Y, DirO.X, 0.f);   // bem na linha: vai para a direita dele
				const float Livre = Zona - static_cast<float>(Fora.Size());
				if (Livre > 0.f) Empurra += Fora.GetSafeNormal() * (NPCD_K_AJUSTE * Livre + NPCD_VOLTA_ANCORA);
			}
		}
		else if (O->Parado() && DO < 2.f * NPCD_RAIO - 6.f)
		{
			// Dois parados um dentro do outro (chegaram juntos no mesmo lugar): desgrudam.
			const FVector Afasta = DO > 1.f ? Rel / DO : FVector(-GetActorForwardVector().Y, GetActorForwardVector().X, 0.f);
			Empurra += Afasta * (NPCD_K_AJUSTE * (2.f * NPCD_RAIO - DO));
			bPorParado = true;
		}
	}
	if (const APawn* Jog = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const FVector Rel = NPCD_Chao(P0 - Jog->GetActorLocation());
		const float DO = static_cast<float>(Rel.Size());
		const float Perto = NPCD_RAIO + NPCD_RAIO_JOGADOR;
		if (DO < Perto)
		{
			bPedindo = true;
			Empurra += (DO > 1.f ? Rel / DO : -GetActorForwardVector()) * (NPCD_K_AJUSTE * (Perto - DO) + NPCD_VOLTA_ANCORA);
		}
	}
	Empurra = NPCD_Chao(Empurra);
	if (!Empurra.IsNearlyZero(0.5))
	{
		const FVector V = Empurra.GetClampedToMaxSize(NPCD_AJUSTE_MAX);
		// Empurrado so por outro parado: o lugar novo passa a ser o dele (senao os dois ficariam indo e voltando).
		if (bPorParado && !bPedindo) Ancora = P0 + V * Dt;
		return V;
	}
	// Ninguem mais apertando: volta devagar para onde tinha parado.
	if (!bPedindo && bTemAncora && FVector::DistSquared2D(P0, Ancora) > FMath::Square(NPCD_VOLTA_ANCORA))
		return NPCD_Chao(Ancora - P0).GetSafeNormal() * NPCD_VEL_VOLTA;
	return FVector::ZeroVector;
}

void ACliente::Andar(float Dt)
{
	if (Dt <= 0.f) return;
	const FVector P0 = GetActorLocation();
	const float VMax = VelocidadeAndar * FatorAndar;
	FVector Mov = FVector::ZeroVector;   // deslocamento deste quadro (cm, no chao)
	if (Caminho.Num() > 0)
	{
		FVector Alvo = Caminho[0];
		Alvo.Z = P0.Z;
		const FVector D = NPCD_Chao(Alvo - P0);
		const float Dist = static_cast<float>(D.Size());
		const bool bUltimo = Caminho.Num() == 1;
		if (Dist < 3.f)
		{
			SetActorLocation(Alvo);
			Caminho.RemoveAt(0);
			if (Caminho.Num() == 0)
			{
				Ancora = Alvo;
				bTemAncora = true;
				TempoEsperando = 0.f;
			}
		}
		else if (bUltimo && Dist < NPCD_CHEGA_ANTES && AlvoOcupado(Alvo, P0))
		{
			// Alguem ja esta parado no lugar: fica aqui do lado, sem empurrar ninguem.
			Caminho.Reset();
			Ancora = P0;
			bTemAncora = true;
			TempoEsperando = 0.f;
		}
		else
		{
			const FVector Dir = D / Dist;
			const float YawAlvo = static_cast<float>(Dir.Rotation().Yaw);
			const float YawAgora = static_cast<float>(GetActorRotation().Yaw);
			const float Delta = FMath::Abs(FMath::FindDeltaAngleDegrees(YawAgora, YawAlvo));
			// Curva fechada: quase para e vira; chegando no ultimo ponto: desacelera; aglomerado: mais devagar.
			float Fator = FMath::Clamp(1.f - (Delta - 30.f) / 90.f, 0.15f, 1.f);
			if (bUltimo) Fator = FMath::Min(Fator, FMath::Clamp(Dist / 60.f, 0.35f, 1.f));
			Fator *= FMath::Clamp(1.f - NPCD_LOTADO_REDUZ * FMath::Max(0.f, LotacaoUltima - 1.f), NPCD_LOTADO_MIN, 1.f);
			VelAtual = FMath::FInterpTo(VelAtual, VMax * Fator, Dt, 4.f);
			const FVector VPref = Dir * FMath::Max(VelAtual, NPCD_VEL_MIN);
			bool bEsperar = false;
			float Lotacao = 0.f;
			const FVector V = Desviar(P0, VPref, Dir, Dist, bUltimo, VMax, bEsperar, Lotacao);
			LotacaoUltima = Lotacao;
			// Travado = sem avancar no caminho (de lado nao conta: quem so balanca de lado tambem esta preso).
			const bool bTravado = bEsperar || FVector::DotProduct(V, Dir) < 0.25f * NPCD_VEL_MIN;
			// Passando "assim mesmo" (esperou demais), continua assim ate se soltar; livre, zera rapido.
			if (bTravado) TempoEsperando += Dt;
			else TempoEsperando = FMath::Max(0.f, TempoEsperando - (TempoEsperando > NPCD_ESPERA_MAX ? 0.25f : 2.f) * Dt);
			if (bEsperar)
			{
				// Esperando a vez na porta: para (idle) olhando para onde vai; as vezes cede a passagem falando.
				VelAtual = FMath::FInterpTo(VelAtual, 0.f, Dt, 8.f);
				if (!bFalouPorta && !bEhFuncionario && TempoEsperando > 0.6f)
				{
					bFalouPorta = true;
					if (FMath::FRand() < 0.35f) Falar(FMath::FRand() < 0.5f ? TEXT("Pode passar!") : TEXT("Com licenca..."), 1.6f);
				}
			}
			else if (!bTravado) bFalouPorta = false;
			Mov = V * Dt;
			// Nao passa do ponto.
			const float Fwd = static_cast<float>(FVector::DotProduct(Mov, Dir));
			if (Fwd > Dist) Mov *= Dist / Fwd;
			// O desvio de lado nunca entra em parede/balcao/vitrine: sem espaco livre, segue so a rota (que ja e livre).
			const FVector Lat = Mov - Dir * FVector::DotProduct(Mov, Dir);
			if (Lat.SizeSquared() > FMath::Square(0.3f) && Bloqueado(P0, P0 + Mov)) Mov = Dir * FMath::Max(0.0, FVector::DotProduct(Mov, Dir));
			// Vira para onde anda de verdade (parado esperando: para onde vai).
			const float VelPasso = static_cast<float>(Mov.Size()) / Dt;
			const float YawMov = VelPasso > 2.f * NPCD_VEL_PARADO ? static_cast<float>(Mov.Rotation().Yaw) : YawAlvo;
			const float GiroMax = FMath::Min(NPC_GIRO_ANDANDO, 20.f + NPC_GIRO_FREIO * FMath::Abs(FMath::FindDeltaAngleDegrees(YawAgora, YawMov)));
			SetActorRotation(FRotator(0.f, FMath::FixedTurn(YawAgora, YawMov, GiroMax * Dt), 0.f));
			// Chegou no ponto: o ultimo exato; os do meio, perto basta quando ha gente em volta (senao rodearia).
			const float Dist1 = static_cast<float>(FVector::Dist2D(P0 + Mov, Alvo));
			if (Dist1 < 3.f || (!bUltimo && Lotacao > 0.f && Dist1 < NPCD_ACEITE_MEIO))
			{
				if (bUltimo) Mov = NPCD_Chao(Alvo - P0);
				Caminho.RemoveAt(0);
				if (Caminho.Num() == 0)
				{
					Ancora = Alvo;
					bTemAncora = true;
					TempoEsperando = 0.f;
				}
			}
		}
		bGirar = false;
	}
	else
	{
		VelAtual = FMath::FInterpTo(VelAtual, 0.f, Dt, 6.f);
		TempoEsperando = 0.f;
		LotacaoUltima = 0.f;
		if (bGirar)
		{
			const float YawAgora = static_cast<float>(GetActorRotation().Yaw);
			const float GiroMax = FMath::Min(NPC_GIRO_PARADO, 15.f + NPC_GIRO_FREIO * FMath::Abs(FMath::FindDeltaAngleDegrees(YawAgora, GiroAlvo)));
			const float Yaw = FMath::FixedTurn(YawAgora, GiroAlvo, GiroMax * Dt);
			SetActorRotation(FRotator(0.f, Yaw, 0.f));
			if (FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, GiroAlvo)) < 1.f) bGirar = false;
		}
		// Passinhos para abrir passagem / desgrudar / voltar ao lugar (sem entrar em parede). Quem esta preso a
		// outra coisa (operador na paleteira da doca) anda com ela, nao sozinho.
		const USceneComponent* RaizAtor = GetRootComponent();
		if (!RaizAtor || !RaizAtor->GetAttachParent())
		{
			Mov = AjusteParado(P0, Dt) * Dt;
			if (!Mov.IsNearlyZero(0.01) && Bloqueado(P0, P0 + Mov)) Mov = FVector::ZeroVector;
		}
	}
	if (!Mov.IsNearlyZero(0.001)) SetActorLocation(GetActorLocation() + Mov);
	// Velocidade real: os outros preveem com ela e as pernas andam com ela (parado esperando = idle, nada desliza).
	VelMundo = Mov / Dt;
	VelAnim = FMath::FInterpTo(VelAnim, static_cast<float>(Mov.Size()) / Dt, Dt, NPCD_ANIM_SUAVE);
	// Fase da passada: cadencia = velocidade / (2 passos); virando parado da passinhos.
	const float PassoCm = NPC_PASSO * Altura * Passada;
	const float Vel = VelAnim + (bGirar ? 45.f : 0.f);
	Fase = FMath::Fmod(Fase + 2.f * UE_PI * Vel / (2.f * PassoCm) * Dt, 2.f * UE_PI);
}

// ======================= animacao procedural =======================

void ACliente::Tick(float Dt)
{
	Super::Tick(Dt);
	Tempo += Dt;
	Andar(Dt);
	if (Pulo > 0.f) Pulo = FMath::Max(0.f, Pulo - Dt * 0.45f);
	// Nivel de detalhe: perto anima todo quadro; longe ou fora da tela, de vez em quando.
	int32 Cada = 1;
	float Dist2 = 0.f;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
		Dist2 = static_cast<float>(FVector::DistSquared(Cam->GetCameraLocation(), GetActorLocation()));
	if (Dist2 > FMath::Square(NPC_LOD_3)) Cada = 8;
	else if (Dist2 > FMath::Square(NPC_LOD_2)) Cada = 3;
	else if (Dist2 > FMath::Square(NPC_LOD_1)) Cada = 2;
	if (!WasRecentlyRendered(0.3f)) Cada = FMath::Max(Cada, 10);
	AcumAnim += Dt;
	if (++QuadroAnim >= Cada)
	{
		QuadroAnim = 0;
		Animar(AcumAnim);
		if (Dist2 < FMath::Square(NPC_ROSTO_ALCANCE)) AnimarRosto(AcumAnim);
		AcumAnim = 0.f;
	}
	// O que esta nas maos segue as palmas (ossos) todo quadro: e barato (um componente).
	AtualizarCarga(Dt);
	AtualizarBalao();
}

float ACliente::AvancarGesto(float Dt)
{
	if (GestoAtual == EGesto::Nenhum) return 0.f;
	GestoT += Dt;
	if (GestoT >= GestoDur)
	{
		if (GestoAtual == EGesto::Celular && GrupoCelular) GrupoCelular->SetVisibility(false, true);
		GestoAtual = EGesto::Nenhum;
		return 0.f;
	}
	// Entra em 0,2 s e sai em 0,25 s com curva suave (sem quina na velocidade).
	return FMath::SmoothStep(0.f, 1.f, FMath::Clamp(FMath::Min(GestoT / 0.2f, (GestoDur - GestoT) / 0.25f), 0.f, 1.f));
}

void ACliente::Animar(float Dt)
{
	// Pessoa realista: motor de movimento proprio (ClienteMalha.cpp). Abaixo, o corpo procedural (sem assets).
	const bool bMalha = MalhaPessoa && AnimMalha && AnimMalha->Rig.bPronto;
	if (MalhaPessoa && !bMalha) return;
	if (!bMalha && (!Pelve || !Tronco || Coxa.Num() < 2 || Ombro.Num() < 2)) return;
	const float PesoG = AvancarGesto(Dt);
	const EPega Pose = PegaPose();
	PesoPega = FMath::FInterpTo(PesoPega, (Pose == EPega::Nada && !bAcessorio) ? 0.f : 1.f, Dt, 6.f);
	PesoGestoAtual = PesoG;
	if (bMalha)
	{
		AnimarMalha(Dt, PesoG);
		return;
	}
	const float Volta = 2.f * UE_PI;
	const float VRef = FMath::Max(40.f, VelocidadeAndar * FatorAndar * 0.75f);
	// Peso da marcha pela velocidade REAL (parado esperando a vez fica em idle, nada desliza).
	float W = FMath::Clamp(VelAnim / VRef, 0.f, 1.f);
	if (bGirar) W = FMath::Max(W, 0.35f);
	const float T = Fase / Volta;
	const float Amp = Passada * FMath::Lerp(0.6f, 1.f, FatorAndar);

	// ---- troca de perna de apoio parado (contrapposto) ----
	ApoioTroca -= Dt;
	if (ApoioTroca <= 0.f)
	{
		ApoioLado = -ApoioLado;
		ApoioTroca = FMath::FRandRange(4.f, 9.f);
	}
	ApoioAtual = FMath::FInterpTo(ApoioAtual, ApoioLado, Dt, 1.2f);

	// ---- pernas: curvas de marcha ----
	float Agacha = 0.f;
	if (GestoAtual == EGesto::Agachar) Agacha = 45.f * PesoG;
	float Qd[2], Jo[2], Tz[2];
	for (int32 k = 0; k < 2; k++)
	{
		const float TL = FMath::Frac(T + 0.5f * k);
		float Q = (2.5f + 22.5f * FMath::Cos(Volta * TL)) * Amp * W;
		float J = -(5.f + 12.f * NPC_Sino(TL, 0.12f, 0.07f) + 55.f * NPC_Sino(TL, 0.72f, 0.12f)) * W;
		const float PePitch = (10.f * NPC_Sino(TL, 0.f, 0.06f) - 25.f * NPC_Sino(TL, 0.58f, 0.06f)) * W;
		// Parado: a perna sem peso dobra um pouco o joelho.
		const float Relax = (1.f - W) * FMath::Max(0.f, k == 0 ? -ApoioAtual : ApoioAtual) * 7.f;
		J -= Relax;
		Q += Relax * 0.5f;
		Q += Agacha;
		J -= 2.f * Agacha;
		Qd[k] = Q;
		Jo[k] = J;
		Tz[k] = PePitch - (Q + J);   // pe paralelo ao chao (mais o rolamento calcanhar/ponta)
	}
	// A pelve fica na altura da perna mais esticada: o pe de apoio sempre no chao e o sobe-desce sai sozinho.
	const float AltPelve = FMath::Max(AlturaPerna(Qd[0], Jo[0]), AlturaPerna(Qd[1], Jo[1]));
	const float PelveYaw = 5.f * W * Amp * FMath::Cos(Volta * T);
	const float PelveRoll = -2.5f * W * FMath::Sin(Volta * T) - 2.f * (1.f - W) * ApoioAtual;
	const float Lateral = -2.f * W * FMath::Sin(Volta * T) - 1.5f * (1.f - W) * ApoioAtual;
	const float Salto = Pulo > 0.f ? FMath::Abs(FMath::Sin(Tempo * 9.f)) * 5.f * FMath::Min(1.f, Pulo * 2.f) : 0.f;
	{
		Corpo->SetRelativeLocation(FVector(0.f, Lateral, Salto));
		Pelve->SetRelativeLocationAndRotation(FVector(0.f, 0.f, AltPelve), FRotator(0.f, PelveYaw, -PelveRoll));   // PelveRoll: positivo levanta o lado +Y
		for (int32 k = 0; k < 2; k++)
		{
			Coxa[k]->SetRelativeRotation(FRotator(Qd[k], 0.f, 0.f));
			Joelho[k]->SetRelativeRotation(FRotator(Jo[k], 0.f, 0.f));
			Pe[k]->SetRelativeRotation(FRotator(FMath::Clamp(Tz[k], -35.f, 50.f), 0.f, 0.f));
		}
	}
	if (AventalBaixo) AventalBaixo->SetRelativeRotation(FRotator(FMath::Max3(Qd[0], Qd[1], 0.f) * 0.85f, 0.f, 0.f));

	// ---- tronco: contra-rotacao, inclinacao e respiracao ----
	float TroncoP = -3.f * W - Curvatura - Agacha * 0.4f;
	float TroncoY = -1.6f * PelveYaw;
	float CabP = 0.f, CabY = 0.f, CabR = 0.f, OmbroSobe = 0.f;

	// ---- bracos: balanco oposto as pernas ----
	FNPCBracos B;
	for (int32 k = 0; k < 2; k++)
	{
		const float S = k == 0 ? -1.f : 1.f;
		const float Balanco = -(Qd[k] - Agacha - 2.5f * W * Amp) * 0.55f;
		B.Por(k, Balanco + 3.f, 0.f, S * 6.f, 8.f + 10.f * W + FMath::Max(0.f, Balanco) * 0.6f);
	}
	// Pose de segurar.
	if (PesoPega > 0.01f)
	{
		FNPCBracos P = B;
		for (int32 k = 0; k < 2; k++)
		{
			const float S = k == 0 ? -1.f : 1.f;
			switch (Pose)
			{
			case EPega::Vaso:
			{
				// Palmas dos dois lados do vaso: o antebraco fecha so o que falta para a largura do vaso.
				// Vaso grande (P21/P28 ou planta alta): abraca, bracos mais abertos e altos.
				const float MeiaLarg = FMath::Clamp(DiamVaso * 0.5f + 2.5f, 6.f, 22.f);
				const float Alcance = FMath::Max(10.f, LAntebraco + NPC_PALMA * Altura);
				const float Fecha = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp((LarguraOmbro - MeiaLarg) / Alcance, -0.6f, 0.9f)));
				const bool bAbraca = DiamVaso > 22.f || AltPlanta > 90.f;
				P.Por(k, bAbraca ? 16.f : 8.f, -S * Fecha, S * (bAbraca ? 10.f : 4.f), bAbraca ? 70.f : 80.f);
				break;
			}
			case EPega::Maco:
			case EPega::Buque: if (k == 1) P.Por(k, 28.f, -14.f, 6.f, 78.f); break;   // uma mao so, na frente do peito
			case EPega::Sacola: if (k == 1) P.Por(k, 3.f, 0.f, 12.f, 8.f); break;     // braco caido, aberto: a sacola nao bate na perna
			case EPega::Vassoura:
				if (k == 0) P.Por(k, 40.f, 12.f, -4.f, 65.f);
				else P.Por(k, 35.f, -22.f, 4.f, 45.f);
				break;
			case EPega::Regador: if (k == 1) P.Por(k, 8.f, -4.f, 8.f, 12.f); break;   // pela alca, braco quase caido
			case EPega::PostIt: if (k == 1) P.Por(k, 20.f, -10.f, 6.f, 70.f); break;
			default: break;
			}
			// Acessorio na mao esquerda (se ela nao esta no vaso ou na vassoura): braco caido, um pouco aberto.
			if (k == 0 && bAcessorio && Pose != EPega::Vaso && Pose != EPega::Vassoura) P.Por(k, 3.f, 0.f, -12.f, 8.f);
		}
		B.Misturar(P, PesoPega);
	}
	// Gestos (por cima da pose). Com as duas maos ocupadas, so cabeca, rosto e tronco.
	if (PesoG > 0.f)
	{
		const bool bMaosCheias = MaosCheias();
		FNPCBracos G = B;
		const float Tg = Tempo;
		switch (GestoAtual)
		{
		case EGesto::Falar:
			if (!bMaosCheias)
			{
				G.Por(1, 25.f + 10.f * FMath::Sin(Tg * 5.f), -10.f, 8.f, 75.f + 15.f * FMath::Sin(Tg * 4.3f));
				G.Por(0, 10.f + 5.f * FMath::Sin(Tg * 3.1f), 4.f, -6.f, 35.f);
			}
			CabP = 3.f * FMath::Sin(Tg * 6.f);
			break;
		case EGesto::Acenar:
			if (!bMaosCheias) G.Por(1, 10.f, 0.f, 140.f + 12.f * FMath::Sin(Tg * 10.f), 25.f);
			CabR = 4.f;
			break;
		case EGesto::Palmas:
		{
			const float Junta = 14.f + 12.f * (0.5f + 0.5f * FMath::Sin(Tg * 14.f));
			G.Por(0, 55.f, Junta, -4.f, 70.f);
			G.Por(1, 55.f, -Junta, 4.f, 70.f);
			Pulo = FMath::Max(Pulo, 0.3f);
			CabP = 6.f;
			break;
		}
		case EGesto::Polegar:
			if (!bMaosCheias) G.Por(1, 45.f, -10.f, 6.f, 85.f);
			CabP = 4.f * FMath::Sin(Tg * 7.f);
			break;
		case EGesto::Decepcao:
			if (!bMaosCheias)
				for (int32 k = 0; k < 2; k++) G.Por(k, 10.f, 0.f, (k == 0 ? -1.f : 1.f) * 28.f, 85.f);
			OmbroSobe = 2.5f;
			CabR = 8.f;
			CabP = -5.f;
			break;
		case EGesto::Bravo:
			if (!bMaosCheias)
			{
				G.Por(0, 30.f, 35.f, -4.f, 110.f);
				G.Por(1, 32.f, -35.f, 4.f, 108.f);
			}
			CabY = GestoT < 1.3f ? 12.f * FMath::Sin(Tg * 7.f) : 0.f;
			break;
		case EGesto::Relogio:
			if (!bMaosCheias) G.Por(0, 40.f, 30.f, -4.f, 95.f);
			CabP = -15.f;
			CabY = -8.f;
			break;
		case EGesto::Celular:
			if (!bMaosCheias) G.Por(1, 30.f, -25.f, 4.f, 105.f);
			CabP = -22.f;
			break;
		case EGesto::Escrever:
			G.Por(1, 30.f + 3.f * FMath::Cos(Tg * 8.f), -20.f + 4.f * FMath::Sin(Tg * 8.f), 4.f, 75.f);
			G.Por(0, 25.f, 20.f, -4.f, 70.f);
			CabP = -20.f;
			break;
		case EGesto::Cobrar:
			G.Por(0, 25.f, 12.f, -4.f, 70.f + 6.f * FMath::Sin(Tg * 11.f));
			G.Por(1, 25.f, -12.f, 4.f, 70.f + 6.f * FMath::Sin(Tg * 11.f + 1.6f));
			CabP = -12.f;
			break;
		case EGesto::Alcancar:
			G.Por(1, 70.f + 10.f * FMath::Sin(Tg * 2.f), -8.f, 6.f, 20.f);
			G.Por(0, 40.f + 8.f * FMath::Sin(Tg * 2.3f + 1.f), 6.f, -6.f, 40.f);
			TroncoP -= 6.f * PesoG;
			CabP = 8.f;
			break;
		case EGesto::Agachar:
			G.Por(0, 50.f, 8.f, -6.f, 20.f);
			G.Por(1, 55.f + 8.f * FMath::Sin(Tg * 2.f), -8.f, 6.f, 20.f);
			TroncoP -= 20.f * PesoG;
			CabP = 10.f;
			break;
		case EGesto::Entregar:
			G.Por(0, 50.f, 10.f, -4.f, 30.f);
			G.Por(1, 50.f, -10.f, 4.f, 30.f);
			break;
		case EGesto::Varrer:
			TroncoY += 10.f * FMath::Sin(Tg * 5.f) * PesoG;
			CabP = -12.f;
			break;
		case EGesto::Regar:
			G.Por(1, 45.f, -6.f, 6.f, 25.f);
			CabP = -18.f;
			break;
		default:
			break;
		}
		B.Misturar(G, PesoG);
		CabP *= PesoG;
		CabY *= PesoG;
		CabR *= PesoG;
		OmbroSobe *= PesoG;
	}
	Tronco->SetRelativeRotation(FRotator(TroncoP, TroncoY, 0.6f * PelveRoll));   // compensa metade da inclinacao da pelve
	if (Torso)
	{
		const float Fole = FMath::Sin(2.f * UE_PI * Tempo / NPC_RESPIRA);
		Torso->SetRelativeScale3D(FVector(1.f + 0.014f * Fole, 1.f + 0.006f * Fole, 1.f));
	}
	for (int32 k = 0; k < 2; k++)
	{
		const float S = k == 0 ? -1.f : 1.f;
		Ombro[k]->SetRelativeLocationAndRotation(FVector(0.f, S * LarguraOmbro, AltOmbro + OmbroSobe + 0.3f * FMath::Sin(2.f * UE_PI * Tempo / NPC_RESPIRA)),
			FRotator(B.P[k], B.Y[k], -B.R[k]));
		if (Cotovelo[k]) Cotovelo[k]->SetRelativeRotation(FRotator(FMath::Clamp(B.C[k], 0.f, 145.f), 0.f, 0.f));
		if (Mao[k]) Mao[k]->SetRelativeRotation(FRotator(B.Pu[k], 0.f, 0.f));
	}
	// Vassoura do corpo procedural: cabo mais ou menos em pe na mao direita (AtualizarCarga poe pelas palmas).
	VassouraEixo = FVector(-0.25f, -0.2f, 1.f).GetSafeNormal();
	VassouraDuas = GestoAtual == EGesto::Varrer ? PesoG : 0.f;
	VassouraLevanta = W > 0.3f ? 6.f : 0.f;
	if (Pendurado) Pendurado->SetWorldRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));

	// ---- cabeca: alvo, espiadas e estabilizacao do olhar ----
	float AlvoYaw = 0.f, AlvoPitch = 0.f;
	if (TempoCabeca > 0.f && Cabeca)
	{
		TempoCabeca -= Dt;
		const FVector Local = GetActorTransform().InverseTransformVectorNoScale(AlvoCabeca - Cabeca->GetComponentLocation());
		const float YawLocal = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X)));
		const float PitchLocal = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Local.Z, FVector2D(Local.X, Local.Y).Size())));
		AlvoYaw = FMath::Clamp(YawLocal - PelveYaw - TroncoY, -75.f, 75.f);
		AlvoPitch = FMath::Clamp(PitchLocal, -40.f, 30.f);
	}
	else
	{
		ProxEspiada -= Dt;
		if (ProxEspiada <= 0.f)
		{
			EspiadaYaw = FMath::FRand() < 0.4f ? 0.f : FMath::FRandRange(-35.f, 35.f);
			ProxEspiada = FMath::FRandRange(2.5f, 6.f);
		}
		AlvoYaw = EspiadaYaw * (1.f - 0.6f * W);
	}
	CabecaYaw = FMath::FInterpTo(CabecaYaw, AlvoYaw, Dt, 5.f);
	CabecaPitch = FMath::FInterpTo(CabecaPitch, AlvoPitch, Dt, 5.f);
	const float Estabiliza = -(PelveYaw + TroncoY);
	const float YawTotal = CabecaYaw + Estabiliza + CabY;
	const float PitchTotal = CabecaPitch + CabP + Curvatura * 0.8f + Agacha * 0.3f;
	if (Pescoco) Pescoco->SetRelativeRotation(FRotator(PitchTotal * 0.3f, YawTotal * 0.35f, 0.f));
	if (Cabeca) Cabeca->SetRelativeRotation(FRotator(PitchTotal * 0.7f, YawTotal * 0.65f, CabR));
}

void ACliente::AnimarRosto(float Dt)
{
	if (MalhaPessoa)
	{
		RostoMalha(Dt);
		return;
	}
	if (Sobrancelha.Num() < 2 || Olho.Num() < 2 || CantoBoca.Num() < 2) return;
	const float H = Altura;
	HumorAtual = FMath::FInterpTo(HumorAtual, HumorAlvo, Dt, 2.5f);
	const float Hm = HumorAtual;
	// Sobrancelhas: ponta de dentro sobe (preocupado/triste) ou desce (bravo); felizes sobem um pouco.
	const float Interna = Hm >= -0.45f ? 14.f * FMath::Clamp(-Hm / 0.45f, 0.f, 1.f) : 14.f - 30.f * ((-Hm - 0.45f) / 0.55f);
	const float Sobe = FMath::Max(0.f, Hm) * 0.0025f * H;
	for (int32 k = 0; k < 2; k++)
	{
		const float S = k == 0 ? -1.f : 1.f;
		if (Sobrancelha[k]) Sobrancelha[k]->SetRelativeLocationAndRotation(FVector(0.051f * H, S * 0.02f * H, 0.077f * H + Sobe), FRotator(0.f, 0.f, S * Interna));
		// Cantos da boca: para cima sorrindo, para baixo triste.
		if (CantoBoca[k]) CantoBoca[k]->SetRelativeRotation(FRotator(0.f, 0.f, -S * 28.f * Hm));
	}
	// Boca abre e fecha falando (e fica aberta nas palmas).
	float Abre = 0.f;
	if (Tempo < FalaFim) Abre = 0.35f + 0.65f * FMath::Abs(FMath::Sin(Tempo * 9.f));
	if (GestoAtual == EGesto::Palmas) Abre = FMath::Max(Abre, 0.7f);
	if (BocaDentro) BocaDentro->SetRelativeScale3D(FVector(0.006f * H, 0.013f * H, (0.002f + 0.011f * Abre) * H) / 100.f);
	// Piscar a cada 2,5-5,5 s (0,13 s fechado).
	ProxPiscar -= Dt;
	if (ProxPiscar <= 0.f)
	{
		Piscando = 0.13f;
		ProxPiscar = FMath::FRandRange(2.5f, 5.5f);
	}
	const float Fecha = Piscando > 0.f ? 0.12f : 1.f;
	Piscando = FMath::Max(0.f, Piscando - Dt);
	for (int32 k = 0; k < 2; k++)
		if (Olho[k]) Olho[k]->SetRelativeScale3D(FVector(1.f, 1.f, Fecha));
}
