// Objetos manuseaveis de gavetas e armarios (agente MANUSEAVEIS): recheio modelado, pegar, levar na mao, pousar na
// mesa de montagem, guardar e usar. Contrato: /home/claude/ue/API_MANUSEAVEIS.md.
#include "Manuseaveis.h"
#include "MundoFlor.h"
#include "Loja.h"
#include "Deposito.h"
#include "PartesMoveis.h"
#include "JogadorFP.h"
#include "Buques.h"
#include "BuqueCatalogo.h"
#include "FlorSave.h"
#include "FlorUI.h"
#include "ProceduralMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/InputComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr int32 MAN_CASA = -1;                 // FManItem::Lugar: em casa (gaveta/armario)
	constexpr int32 MAN_MAO = -2;                  // na mao do jogador
	constexpr float MAN_VOO = 0.32f;               // s do voo ate a mesa ou de volta para casa
	constexpr float MAN_VOO_ARCO = 9.f;            // cm que o objeto sobe no meio do voo
	constexpr float MAN_CHECAGEM = 0.5f;           // s entre conferencias de estoque e do dia
	constexpr float MAN_USAR = 0.3f;               // s da animacao do clique
	constexpr float MAN_MAO_TAM = 15.f;            // cm: tamanho maximo do objeto na mao (objetos grandes encolhem)
	constexpr float MAN_MAO_ESCALA_MIN = 0.3f;
	constexpr float MAN_MARGEM_MIRA = 0.8f;        // cm de folga da caixa de mira
	constexpr float MAN_ALCANCE = 350.f;           // cm (o mesmo da mira do jogador)
	const FVector MAN_MAO_POS(44.f, -18.f, -21.f); // canto de baixo a esquerda (o vaso fica a direita)
	const FRotator MAN_MAO_GIRO(42.f, -28.f, 8.f);

	// ---- mesa de montagem (metros "Unity", mesmos numeros do Loja.cpp: mesa x 1,7..4,7, z 4,12..4,92, tampo 0,92) ----
	constexpr float MAN_MESA_TAMPO = 0.92f;
	constexpr float MAN_MESA_X = 3.2f, MAN_MESA_Z = 4.52f, MAN_MESA_LARG = 3.0f, MAN_MESA_FUNDO = 0.8f;
	constexpr float MAN_FELTRO = 0.25f;            // cm de espessura do feltro dos lugares

	// ---- papel e fita: tamanho conforme o estoque ----
	constexpr float MAN_ROLO_COMP = 50.f, MAN_ROLO_MIN = 2.8f, MAN_ROLO_MAX = 6.4f;
	constexpr float MAN_CARRETEL_DISCO = 4.2f, MAN_CARRETEL_LARG = 3.2f, MAN_FITA_MIN = 1.1f, MAN_FITA_MAX = 3.9f;

	// ---- armario baixo da loja (parede direita): miolo x 5,42..5,88, z 5,32..6,49 e 6,51..7,68, pisos 0,08 e 0,38 ----
	constexpr float MAN_ARM_PISO = 0.08f, MAN_ARM_PRAT = 0.38f;

	FVector ManU(float X, float Y, float Z) { return AMundoFlor::U(X, Y, Z); }
	/** Objeto deitado no fundo de uma gaveta: posicao no pivo (cm) e giro em graus. */
	FTransform ManNaGaveta(float X, float Y, float Z, float Yaw) { return FTransform(FRotator(0.f, Yaw, 0.f), FVector(X, Y, Z)); }
	/** Objeto no mundo (metros Unity) com giro em graus. */
	FTransform ManNoMundo(float X, float Y, float Z, float Yaw) { return FTransform(FRotator(0.f, Yaw, 0.f), ManU(X, Y, Z)); }

	void ManMiravel(UPrimitiveComponent* C, bool bLigar)
	{
		if (!C) return;
		if (bLigar) UPartesMoveis::Miravel(C, false);
		else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	EFlorIcone ManIcone(EManTipo Tipo)
	{
		switch (Tipo)
		{
		case EManTipo::Rolo:
		case EManTipo::Carretel: return EFlorIcone::Buque;
		case EManTipo::Espuma: return EFlorIcone::Folha;
		case EManTipo::Borrifador: return EFlorIcone::Gota;
		case EManTipo::Luvas: return EFlorIcone::Mao;
		case EManTipo::Calculadora: return EFlorIcone::Moeda;
		case EManTipo::Bloco:
		case EManTipo::Caneta: return EFlorIcone::Lista;
		case EManTipo::Grampeador:
		case EManTipo::Durex: return EFlorIcone::Caixa;
		default: return EFlorIcone::Tesoura;
		}
	}

	/** Caixa (centro e meia medida) dos vertices de uma geometria. */
	void ManCaixaDe(const FBuqueGeo& G, FVector& Centro, FVector& Meia)
	{
		FBox B(ForceInit);
		for (const FBuqueGeo::FSecaoGeo& S : G.Secoes())
			for (const FVector& P : S.V) B += P;
		if (!B.IsValid)
		{
			Centro = FVector::ZeroVector;
			Meia = FVector(2.f, 2.f, 2.f);
			return;
		}
		Centro = B.GetCenter();
		Meia = B.GetExtent();
	}
}

AManuseaveis::AManuseaveis()
{
	PrimaryActorTick.bCanEverTick = true;
	// Depois de tudo (gavetas ja andaram neste quadro): os voos seguem a gaveta sem atraso.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	RootComponent = Raiz;
}

AManuseaveis* AManuseaveis::Do(const UObject* Contexto)
{
	static TWeakObjectPtr<AManuseaveis> Ultimo;
	UWorld* W = Contexto ? Contexto->GetWorld() : nullptr;
	if (!W) return nullptr;
	if (Ultimo.IsValid() && Ultimo->GetWorld() == W) return Ultimo.Get();
	TActorIterator<AManuseaveis> It(W);
	if (!It) return nullptr;
	Ultimo = *It;
	return *It;
}

// ======================= montagem =======================

void AManuseaveis::Montar(AMundoFlor* Mundo, ALojaFlor* LojaDona)
{
	M = Mundo;
	Loja = LojaDona;
	if (!M || !Loja) return;
	ManPrepararMats(Mt, M);
	SomPegar = M->CarregarSom(TEXT("gaveta"));
	SomTesoura = M->CarregarSom(TEXT("tesoura"));
	SomPapel = M->CarregarSom(TEXT("papel_buque"));
	SomAgua = M->CarregarSom(TEXT("agua_rega"));
	LugaresDaMesa();
	if (UPartesMoveis* Partes = Loja->Partes())
	{
		GavetasDaLoja(Partes);
		ArmarioDaLoja(Partes);
	}
	Deposito();
	AtualizarToques();
	DiaVisto = M->MinutoAbsoluto() / 1440;
}

int32 AManuseaveis::AcharParte(const UPartesMoveis* Partes, const FString& Nome, int32 Ordem) const
{
	if (!Partes) return INDEX_NONE;
	int32 Vistas = 0;
	for (int32 i = 0; i < Partes->Quantas(); i++)
		if (Partes->NomeDe(i) == Nome && Vistas++ == Ordem) return i;
	return INDEX_NONE;
}

UProceduralMeshComponent* AManuseaveis::NovaDecor(AActor* Dono, USceneComponent* Pai, const FBuqueGeo& G)
{
	if (!Dono || G.Vazio()) return nullptr;
	UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(Dono);
	P->SetMobility(EComponentMobility::Movable);
	P->SetupAttachment(Pai ? Pai : Dono->GetRootComponent());
	P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P->SetCastShadow(false);
	P->RegisterComponent();
	G.Aplicar(P);
	Decor.Add(P);
	return P;
}

int32 AManuseaveis::NovoItem(AActor* Dono, USceneComponent* Casa, UPartesMoveis* Partes, int32 Parte, const FTransform& CasaXf, EManTipo Tipo,
	const FString& Id, const FString& Nome, int32 ItemBuque, int32 Variante)
{
	if (!Dono) return INDEX_NONE;
	USceneComponent* Pai = Casa ? Casa : Dono->GetRootComponent();
	FManItem It;
	It.Id = Id;
	It.Nome = Nome;
	It.Tipo = Tipo;
	It.Encaixe = Tipo == EManTipo::Rolo ? EManEncaixe::Papel : (Tipo == EManTipo::Carretel ? EManEncaixe::Fita : EManEncaixe::Pequeno);
	It.ItemBuque = ItemBuque;
	It.Variante = Variante;
	It.Casa = Pai;
	It.CasaPartes = Partes;
	It.CasaParte = Parte;
	It.CasaXf = CasaXf;
	It.Lugar = MAN_CASA;
	It.Malha = NewObject<UProceduralMeshComponent>(Dono);
	It.Malha->SetMobility(EComponentMobility::Movable);
	It.Malha->SetupAttachment(Pai);
	It.Malha->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	It.Malha->SetCastShadow(false);
	It.Malha->RegisterComponent();
	It.Malha->SetRelativeTransform(CasaXf);
	It.Toque = NewObject<UBoxComponent>(Dono);
	It.Toque->SetupAttachment(It.Malha);
	It.Toque->SetGenerateOverlapEvents(false);
	It.Toque->RegisterComponent();
	It.CasaToque = NewObject<UBoxComponent>(Dono);
	It.CasaToque->SetupAttachment(Pai);
	It.CasaToque->SetGenerateOverlapEvents(false);
	It.CasaToque->RegisterComponent();
	ConstruirGeo(It);
	return Itens.Add(It);
}

void AManuseaveis::ConstruirGeo(FManItem& It)
{
	FBuqueGeo G;
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	const bool bBuque = Cat.IsValidIndex(It.ItemBuque);
	const int32 Est = bBuque && M ? M->Estoque(Cat[It.ItemBuque].Id) : 0;
	// Quanto do pacote resta (2 pacotes = rolo/carretel cheio): o volume acompanha o estoque de verdade.
	const float Fracao = bBuque ? FMath::Clamp(Est / (2.f * FMath::Max(1, Cat[It.ItemBuque].Pacote)), 0.f, 1.f) : 0.f;
	switch (It.Tipo)
	{
	case EManTipo::TesouraFlorista: ObjTesoura(G, Mt.Inox, Mt.CaboVerde, FTransform::Identity, 0.f, true); break;
	case EManTipo::TesouraFita: ObjTesoura(G, Mt.Inox, Mt.CaboPreto, FTransform::Identity, 0.f, false); break;
	case EManTipo::Alicate: ObjAlicatePoda(G, Mt.Inox, Mt.CaboVermelho, Mt.Inox, FTransform::Identity, 0.f); break;
	case EManTipo::Faca: ManFacaFloral(G, Mt, FTransform::Identity); break;
	case EManTipo::Carretel:
		if (bBuque)
		{
			const FItemBuque& Fi = Cat[It.ItemBuque];
			const bool bJuta = FCString::Strstr(Fi.Id, TEXT("juta")) != nullptr;
			const float RaioFita = Est <= 0 ? 0.f : FMath::Lerp(MAN_FITA_MIN, MAN_FITA_MAX, FMath::Sqrt(Fracao));
			ManCarretel(G, Mt.DiscoCarretel, M->Cor(Fi.CorHex, bJuta ? 1.f : 0.3f), FTransform::Identity, MAN_CARRETEL_DISCO, MAN_CARRETEL_LARG, RaioFita,
				70 + It.Variante);
		}
		break;
	case EManTipo::Rolo:
		if (bBuque)
		{
			const FItemBuque& Pp = Cat[It.ItemBuque];
			const float Raio = Est <= 0 ? 0.f : FMath::Lerp(MAN_ROLO_MIN, MAN_ROLO_MAX, FMath::Sqrt(Fracao));
			ManRolo(G, BuqueMatPapel(M, Pp), BuqueMatPapel(M, Pp, 0.8f), Mt.Papelao, FTransform::Identity, MAN_ROLO_COMP, Raio, 80 + It.Variante);
		}
		break;
	case EManTipo::Espuma: ManEspuma(G, Mt, FTransform::Identity, 90 + It.Variante); break;
	case EManTipo::Borrifador: ObjBorrifador(G, Mt.Vidro, Mt.Agua, Mt.CaboVerde, FTransform::Identity); break;
	case EManTipo::Luvas: ManLuvas(G, Mt, FTransform::Identity); break;
	case EManTipo::Grampeador: ManGrampeador(G, Mt, Mt.GrampoCorpo, FTransform::Identity); break;
	case EManTipo::Calculadora: ManCalculadora(G, Mt, FTransform::Identity); break;
	case EManTipo::Bloco: ManBlocoNotas(G, Mt, FTransform::Identity); break;
	case EManTipo::Caneta: ManCaneta(G, Mt, Mt.CanetaAzul, FTransform::Identity); break;
	case EManTipo::Durex: ManFitaAdesiva(G, Mt, FTransform::Identity); break;
	default: break;
	}
	It.EstoqueVisto = Est;
	// Centro da caixa no eixo Z do objeto (Z 0 continua sendo o apoio): encaixa no meio do lugar.
	FVector C, Meia;
	ManCaixaDe(G, C, Meia);
	It.Geo.Limpar();
	It.Geo.Juntar(G, FTransform(FVector(-C.X, -C.Y, 0.f)));
	ManCaixaDe(It.Geo, It.Centro, It.Meia);
	if (It.Malha) It.Geo.Aplicar(It.Malha);
	const FVector Ext = It.Meia + FVector(MAN_MARGEM_MIRA);
	for (UBoxComponent* B : { It.Toque.Get(), It.CasaToque.Get() })
		if (B)
		{
			B->SetBoxExtent(Ext, false);
			B->SetRelativeLocation(It.Centro);
		}
	// A casa vazia fica onde o objeto mora (o CasaToque e filho da casa, nao da malha).
	if (It.CasaToque) It.CasaToque->SetRelativeTransform(FTransform(It.CasaXf.GetRotation(), It.CasaXf.TransformPosition(It.Centro)));
}

void AManuseaveis::LugaresDaMesa()
{
	// Feltros de apoio no tampo: rolo de papel (fundo, a esquerda), carretel de fita e tres lugares pequenos.
	struct FManDefLugar { float X, Z, Yaw; EManEncaixe Tipo; float L, W; };
	const FManDefLugar Defs[] = {
		{ 2.62f, 4.29f, 90.f, EManEncaixe::Papel, 56.f, 16.f },
		{ 3.62f, 4.76f, 90.f, EManEncaixe::Fita, 12.f, 12.f },
		{ 3.95f, 4.74f, 90.f, EManEncaixe::Pequeno, 20.f, 12.f },
		{ 4.14f, 4.46f, 90.f, EManEncaixe::Pequeno, 20.f, 12.f },
		{ 2.42f, 4.70f, 90.f, EManEncaixe::Pequeno, 20.f, 12.f },
	};
	for (const FManDefLugar& D : Defs)
	{
		FManLugarMesa Lu;
		Lu.Tipo = D.Tipo;
		const FVector Base = ManU(D.X, MAN_MESA_TAMPO, D.Z);
		FBuqueGeo G;
		ManFeltro(G, Mt.Marca, FTransform::Identity, D.L, D.W);
		Lu.Feltro = NewObject<UProceduralMeshComponent>(this);
		Lu.Feltro->SetupAttachment(Raiz);
		Lu.Feltro->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Lu.Feltro->SetCastShadow(false);
		Lu.Feltro->RegisterComponent();
		Lu.Feltro->SetWorldTransform(FTransform(FRotator(0.f, D.Yaw, 0.f), Base + FVector(0.f, 0.f, 0.05f)));
		G.Aplicar(Lu.Feltro);
		Lu.Xf = FTransform(FRotator(0.f, D.Yaw, 0.f), Base + FVector(0.f, 0.f, MAN_FELTRO + 0.05f));
		Lugares.Add(Lu);
	}
	// Caixa sobre o tampo inteiro: com algo na mao, mirar a mesa = "Colocar" (encaixa no lugar certo sozinho).
	ZonaMesa = NewObject<UBoxComponent>(this);
	ZonaMesa->SetupAttachment(Raiz);
	ZonaMesa->SetGenerateOverlapEvents(false);
	ZonaMesa->RegisterComponent();
	ZonaMesa->SetWorldLocation(ManU(MAN_MESA_X, MAN_MESA_TAMPO + 0.12f, MAN_MESA_Z));
	ZonaMesa->SetBoxExtent(AMundoFlor::UT(MAN_MESA_LARG, 0.24f, MAN_MESA_FUNDO) * 50.f, false);
	ManMiravel(ZonaMesa, false);
}

// ======================= gavetas da loja =======================

void AManuseaveis::GavetasDaLoja(UPartesMoveis* Partes)
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	auto Gaveta = [this, Partes](const TCHAR* Nome, int32 Ordem, int32& Indice, float& Piso) -> USceneComponent*
	{
		Indice = AcharParte(Partes, Nome, Ordem);
		FVector LAP;
		if (Indice == INDEX_NONE || !Partes->MedidasGaveta(Indice, LAP)) return nullptr;
		Partes->LimparRecheio(Indice);
		Piso = -LAP.Y * 0.5f + 1.2f;   // fundo de dentro (tabua de 1,2 cm)
		return Partes->PivoDe(Indice);
	};
	FBuqueGeo G;
	int32 Parte = INDEX_NONE;
	float Z = 0.f;

	// ---- Mesa de montagem, gaveta 1: ferramentas de corte (pivo na frente, X para quem trabalha, interior X -57..-3) ----
	if (USceneComponent* P = Gaveta(TEXT("Gaveta da mesa de montagem"), 0, Parte, Z))
	{
		NovoItem(Loja, P, Partes, Parte, ManNaGaveta(-15.f, -22.f, Z, 180.f), EManTipo::TesouraFlorista, TEXT("tesoura_florista"), TEXT("Tesoura de florista"));
		NovoItem(Loja, P, Partes, Parte, ManNaGaveta(-20.f, -9.f, Z, 180.f), EManTipo::Alicate, TEXT("tesoura_poda"), TEXT("Tesoura de poda"));
		NovoItem(Loja, P, Partes, Parte, ManNaGaveta(-16.f, 3.f, Z, 180.f), EManTipo::Faca, TEXT("faca_floral"), TEXT("Faca floral"));
		G.Limpar();
		ManArame(G, Mt, ManNaGaveta(-31.f, 13.f, Z, 0.f), 34.f, 11);
		ManArame(G, Mt, ManNaGaveta(-33.f, 17.f, Z, 2.f), 34.f, 12);
		ObjFitaFloral(G, Mt.CaboVerde, Mt.Papelao, ManNaGaveta(-12.f, 24.f, Z + 0.7f, 30.f));
		ManElasticos(G, Mt, ManNaGaveta(-44.f, 24.f, Z, 0.f), 9, 13);
		ObjEstilete(G, Mt.CaboAmarelo, Mt.Inox, Mt.AcoEscuro, ManNaGaveta(-46.f, -20.f, Z, 90.f));
		NovaDecor(Loja, P, G);
		Partes->DefinirConteudo(Parte, TEXT("Tesouras, faca floral e arame"));
	}
	// ---- Mesa de montagem, gaveta 2: carreteis das fitas do estoque e papelaria do cartao ----
	if (USceneComponent* P = Gaveta(TEXT("Gaveta da mesa de montagem"), 1, Parte, Z))
	{
		int32 n = 0;
		for (int32 i = 0; i < Cat.Num(); i++)
		{
			if (Cat[i].Cat != ECatBuque::Fita) continue;
			NovoItem(Loja, P, Partes, Parte, ManNaGaveta(-14.f, -26.f + n * 10.f, Z, 0.f), EManTipo::Carretel, Cat[i].Id, Cat[i].Nome, i, n);
			if (++n >= 5) break;
		}
		G.Limpar();
		ManCartoes(G, Mt, ManNaGaveta(-40.f, -18.f, Z, 90.f), 7, 21);
		ManEnvelopes(G, Mt.Kraft, Mt.KraftEscuro, ManNaGaveta(-38.f, 9.f, Z, 90.f), 3, 22);
		ObjBarbante(G, Mt.Juta, ManNaGaveta(-13.f, 24.f, Z + 3.f, 0.f));
		ManEtiquetas(G, Mt, ManNaGaveta(-26.f, 25.f, Z, 0.f), 4, 23);
		NovaDecor(Loja, P, G);
		Partes->DefinirConteudo(Parte, TEXT("Fitas, cartoes e etiquetas"));
	}
	// ---- Balcao do caixa (lado do atendente; a gaveta do dinheiro e da registradora, nao mexe). Interior X -47..-3 ----
	if (USceneComponent* P = Gaveta(TEXT("Gaveta do balcao"), 0, Parte, Z))
	{
		NovoItem(Loja, P, Partes, Parte, ManNaGaveta(-18.f, -20.f, Z, 180.f), EManTipo::TesouraFita, TEXT("tesoura_fita"), TEXT("Tesoura de fita"));
		G.Limpar();
		const TCHAR* Cores[] = { TEXT("#e2477e"), TEXT("#d4a64a"), TEXT("#b39ddb") };
		for (int32 k = 0; k < 3; k++)
			ManCarretel(G, Mt.DiscoCarretel, M->Cor(Cores[k], 0.3f), ManNaGaveta(-14.f, 4.f + k * 10.f, Z, 0.f), MAN_CARRETEL_DISCO, MAN_CARRETEL_LARG, 3.f + 0.3f * k, 40 + k);
		ManElasticos(G, Mt, ManNaGaveta(-37.f, -18.f, Z, 0.f), 7, 31);
		ManCartoes(G, Mt, ManNaGaveta(-36.f, 16.f, Z, 90.f), 4, 32);
		NovaDecor(Loja, P, G);
	}
	if (USceneComponent* P = Gaveta(TEXT("Gaveta do balcao"), 1, Parte, Z))
	{
		NovoItem(Loja, P, Partes, Parte, ManNaGaveta(-14.f, -24.f, Z, 90.f), EManTipo::Caneta, TEXT("caneta"), TEXT("Caneta"));
		G.Limpar();
		ManCaneta(G, Mt, Mt.CaboVermelho, ManNaGaveta(-14.f, -19.f, Z, 94.f));
		ManCaneta(G, Mt, Mt.CaboPreto, ManNaGaveta(-15.f, -15.f, Z, 87.f));
		ManCartoes(G, Mt, ManNaGaveta(-36.f, -14.f, Z, 90.f), 9, 33);
		ManCartoes(G, Mt, ManNaGaveta(-36.f, 2.f, Z, 84.f), 5, 34);
		ManEnvelopes(G, Mt.Creme, Mt.PapelBranco, ManNaGaveta(-22.f, 20.f, Z, 90.f), 4, 35);
		NovaDecor(Loja, P, G);
	}
	if (USceneComponent* P = Gaveta(TEXT("Gaveta do balcao"), 2, Parte, Z))
	{
		NovoItem(Loja, P, Partes, Parte, ManNaGaveta(-30.f, -20.f, Z, 180.f), EManTipo::Bloco, TEXT("bloco"), TEXT("Bloco de pedidos"));
		NovoItem(Loja, P, Partes, Parte, ManNaGaveta(-15.f, 4.f, Z, 90.f), EManTipo::Grampeador, TEXT("grampeador"), TEXT("Grampeador"));
		NovoItem(Loja, P, Partes, Parte, ManNaGaveta(-30.f, 18.f, Z, 180.f), EManTipo::Calculadora, TEXT("calculadora"), TEXT("Calculadora"));
		G.Limpar();
		ManNotasFiscais(G, Mt, ManNaGaveta(-12.f, -19.f, Z, 0.f), 36);
		NovaDecor(Loja, P, G);
	}
	if (USceneComponent* P = Gaveta(TEXT("Gaveta do balcao"), 3, Parte, Z))
	{
		NovoItem(Loja, P, Partes, Parte, ManNaGaveta(-16.f, -18.f, Z, 180.f), EManTipo::Durex, TEXT("fita_adesiva"), TEXT("Fita adesiva"));
		G.Limpar();
		ManEtiquetas(G, Mt, ManNaGaveta(-36.f, -16.f, Z, 0.f), 6, 37);
		ObjBarbante(G, Mt.Juta, ManNaGaveta(-16.f, 12.f, Z + 3.f, 0.f));
		ManElasticos(G, Mt, ManNaGaveta(-36.f, 16.f, Z, 0.f), 8, 38);
		NovaDecor(Loja, P, G);
	}
	// ---- Armario baixo, duas gavetas de cima (interior X -41..-3, Y -55..55) ----
	if (USceneComponent* P = Gaveta(TEXT("Gaveta do armario"), 0, Parte, Z))
	{
		G.Limpar();
		ManEnvelopes(G, Mt.Kraft, Mt.KraftEscuro, ManNaGaveta(-22.f, -42.f, Z, 90.f), 5, 41);
		ManEnvelopes(G, Mt.Rosa, Mt.PresenteRosa, ManNaGaveta(-22.f, -22.f, Z, 90.f), 4, 42);
		ManCartoes(G, Mt, ManNaGaveta(-14.f, 0.f, Z, 0.f), 10, 43);
		ManCartoes(G, Mt, ManNaGaveta(-32.f, 0.f, Z, 8.f), 6, 44);
		ManEtiquetas(G, Mt, ManNaGaveta(-22.f, 22.f, Z, 0.f), 8, 45);
		ObjBarbante(G, Mt.Juta, ManNaGaveta(-20.f, 42.f, Z + 3.f, 0.f));
		NovaDecor(Loja, P, G);
		Partes->DefinirConteudo(Parte, TEXT("Cartoes, envelopes e etiquetas"));
	}
	if (USceneComponent* P = Gaveta(TEXT("Gaveta do armario"), 1, Parte, Z))
	{
		NovoItem(Loja, P, Partes, Parte, ManNaGaveta(-20.f, 36.f, Z, 180.f), EManTipo::Luvas, TEXT("luvas"), TEXT("Luvas de jardinagem"));
		G.Limpar();
		ManPistolaCola(G, Mt, ManNaGaveta(-26.f, -36.f, Z, 0.f));
		ManBastoesCola(G, Mt, ManNaGaveta(-34.f, -10.f, Z, 90.f), 6);
		ManArame(G, Mt, ManNaGaveta(-12.f, 4.f, Z, 90.f), 34.f, 46);
		ManArame(G, Mt, ManNaGaveta(-16.f, 6.f, Z, 92.f), 34.f, 47);
		NovaDecor(Loja, P, G);
		Partes->DefinirConteudo(Parte, TEXT("Pistola de cola, arame e luvas"));
	}
}

// ======================= armario baixo da loja (portas) =======================

void AManuseaveis::ArmarioDaLoja(UPartesMoveis* Partes)
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	const int32 Porta[4] = { AcharParte(Partes, TEXT("Porta do armario"), 0), AcharParte(Partes, TEXT("Porta do armario"), 1),
		AcharParte(Partes, TEXT("Porta do armario"), 2), AcharParte(Partes, TEXT("Porta do armario"), 3) };
	if (Porta[0] == INDEX_NONE) return;
	USceneComponent* Raiz0 = Loja->GetRootComponent();
	FBuqueGeo G;
	// Lado da mesa (z 5,32..6,49): vasos de vidro e vasinhos no piso; presentes e espuma floral na prateleira.
	ObjVasoVidro(G, Mt.Vidro, Mt.Agua, FTransform(ManU(5.62f, MAN_ARM_PISO, 5.45f)), 6.f, 19.f, 0.f);
	ObjVasoVidro(G, Mt.Vidro, Mt.Agua, FTransform(ManU(5.76f, MAN_ARM_PISO, 5.62f)), 4.5f, 24.f, 0.f);
	ObjVasoVidro(G, Mt.Vidro, Mt.Agua, FTransform(ManU(5.6f, MAN_ARM_PISO, 5.78f)), 7.f, 15.f, 0.f);
	ManVasinhos(G, Mt, FTransform(ManU(5.62f, MAN_ARM_PISO, 6.02f)), 5, 5.5f);
	ManVasinhos(G, Mt, FTransform(ManU(5.74f, MAN_ARM_PISO, 6.3f)), 4, 4.5f);
	ManCaixaPresente(G, Mt.PresenteRosa, Mt.FitaPresente, ManNoMundo(5.64f, MAN_ARM_PRAT, 5.5f, 4.f), 16.f, 16.f, 10.f);
	ManCaixaPresente(G, Mt.PresenteMenta, Mt.FitaDourada, ManNoMundo(5.64f, MAN_ARM_PRAT + 0.105f, 5.5f, -8.f), 11.f, 11.f, 7.f);
	ManCaixaPresente(G, Mt.PresenteCreme, Mt.FitaPresente, ManNoMundo(5.65f, MAN_ARM_PRAT, 5.79f, 0.f), 14.f, 18.f, 9.f);
	ManEspuma(G, Mt, ManNoMundo(5.65f, MAN_ARM_PRAT, 6.2f, 0.f), 51);
	NovaDecor(Loja, Raiz0, G);
	NovoItem(Loja, Raiz0, Partes, Porta[1], ManNoMundo(5.65f, MAN_ARM_PRAT + 0.075f, 6.2f, 0.f), EManTipo::Espuma, TEXT("espuma"), TEXT("Espuma floral"));
	// Lado do caixa (z 6,51..7,68): rolos de papel do estoque deitados, borrifador; sacolas na prateleira.
	struct FManRoloArm { const TCHAR* Papel; float X; float Y; };
	const FManRoloArm Rolos[] = {
		{ TEXT("papel_kraft"), 5.5f, MAN_ARM_PISO }, { TEXT("papel_coreano_rosa"), 5.64f, MAN_ARM_PISO }, { TEXT("papel_coreano_preto"), 5.78f, MAN_ARM_PISO },
		{ TEXT("papel_seda_branco"), 5.55f, MAN_ARM_PRAT }, { TEXT("celofane"), 5.74f, MAN_ARM_PRAT },
	};
	for (int32 k = 0; k < static_cast<int32>(UE_ARRAY_COUNT(Rolos)); k++)
	{
		const int32 Indice = IndiceItemBuque(Rolos[k].Papel);
		if (!Cat.IsValidIndex(Indice)) continue;
		NovoItem(Loja, Raiz0, Partes, Porta[k < 3 ? 3 : 2], ManNoMundo(Rolos[k].X, Rolos[k].Y, 7.1f, 0.f), EManTipo::Rolo, Cat[Indice].Id, Cat[Indice].Nome, Indice, k);
	}
	NovoItem(Loja, Raiz0, Partes, Porta[2], ManNoMundo(5.66f, MAN_ARM_PISO, 6.68f, 200.f), EManTipo::Borrifador, TEXT("borrifador"), TEXT("Borrifador"));
	G.Limpar();
	ManSacolas(G, Mt, ManNoMundo(5.65f, MAN_ARM_PRAT, 6.74f, 180.f), 5, 52);
	NovaDecor(Loja, Raiz0, G);
	const TCHAR* Conteudos[4] = { TEXT("Vasos, presentes e espuma floral"), TEXT("Vasos, presentes e espuma floral"), TEXT("Papeis de embrulho, sacolas e borrifador"),
		TEXT("Papeis de embrulho, sacolas e borrifador") };
	for (int32 k = 0; k < 4; k++)
		if (Porta[k] != INDEX_NONE) Partes->DefinirConteudo(Porta[k], Conteudos[k]);
}

// ======================= deposito: gaveta da mesa, engradados e sacos =======================

void AManuseaveis::Deposito()
{
	ADeposito* D = Loja ? Loja->Deposito() : nullptr;
	UPartesMoveis* Partes = D ? D->Partes() : nullptr;
	if (!D || !Partes) return;
	USceneComponent* RaizDep = D->GetRootComponent();
	FBuqueGeo G;
	const int32 Gav = AcharParte(Partes, TEXT("Gaveta da mesa do deposito"), 0);
	FVector LAP;
	if (Gav != INDEX_NONE && Partes->MedidasGaveta(Gav, LAP))
	{
		Partes->LimparRecheio(Gav);
		const float Z = -LAP.Y * 0.5f + 1.2f;
		ObjEstilete(G, Mt.CaboAmarelo, Mt.Inox, Mt.AcoEscuro, ManNaGaveta(-14.f, -16.f, Z, 80.f));
		ManFitaEmpacotar(G, Mt, ManNaGaveta(-36.f, 13.f, Z, 0.f));
		ManNotasFiscais(G, Mt, ManNaGaveta(-38.f, -12.f, Z, 90.f), 61);
		ManCaneta(G, Mt, Mt.CanetaAzul, ManNaGaveta(-13.f, 9.f, Z, 96.f));
		ManElasticos(G, Mt, ManNaGaveta(-18.f, 20.f, Z, 0.f), 6, 62);
		NovaDecor(D, Partes->PivoDe(Gav), G);
		Partes->DefinirConteudo(Gav, TEXT("Estilete, fita de empacotar e notas"));
	}
	// Engradados da parede leste (o deposito nao desenha mais o recheio deles): vasinhos de barro e espuma floral.
	const float XE = 5.57f, YFundo = 0.06f;
	G.Limpar();
	for (int32 k = 0; k < 4; k++)
		ManVasinhos(G, Mt, FTransform(ManU(XE + ((k % 2) - 0.5f) * 0.27f, YFundo, -0.3f + ((k / 2) - 0.5f) * 0.27f)), 5 - (k % 2), 5.5f + 0.5f * (k % 2));
	for (int32 k = 0; k < 6; k++)
		ManEspuma(G, Mt, ManNoMundo(XE + ((k % 3) - 1.f) * 0.125f, YFundo + (k / 3) * 0.076f, 0.33f, 0.f), 63 + k);
	ManArame(G, Mt, ManNoMundo(XE - 0.04f, YFundo, 0.55f, 90.f), 34.f, 70);
	ManArame(G, Mt, ManNoMundo(XE + 0.03f, YFundo, 0.6f, 93.f), 34.f, 71);
	// Sacos de substrato e de adubo na prateleira de baixo da mesa de trabalho (tampo da prateleira em y 0,1625).
	ManSaco(G, Mt.SacoSubstrato, Mt.RotuloClaro, Mt.RotuloAmarelo, ManNoMundo(3.15f, 0.1625f, 0.6f, 90.f), 50.f, 32.f, 10.f);
	ManSaco(G, Mt.SacoAdubo, Mt.RotuloClaro, Mt.CaboVerde, ManNoMundo(3.95f, 0.1625f, 0.62f, 80.f), 32.f, 21.f, 7.f);
	NovaDecor(D, RaizDep, G);
}

// ======================= mira e E =======================

int32 AManuseaveis::ItemDoToque(const UPrimitiveComponent* Comp) const
{
	if (!Comp) return INDEX_NONE;
	for (int32 i = 0; i < Itens.Num(); i++)
		if (Itens[i].Toque == Comp) return i;
	return INDEX_NONE;
}

int32 AManuseaveis::ItemDaCasa(const UPrimitiveComponent* Comp) const
{
	if (!Comp) return INDEX_NONE;
	for (int32 i = 0; i < Itens.Num(); i++)
		if (Itens[i].CasaToque == Comp) return i;
	return INDEX_NONE;
}

int32 AManuseaveis::LugarDoFeltro(const UPrimitiveComponent* Comp) const
{
	if (!Comp) return INDEX_NONE;
	for (int32 i = 0; i < Lugares.Num(); i++)
		if (Lugares[i].Feltro == Comp) return i;
	return INDEX_NONE;
}

bool AManuseaveis::EhDaMesa(const UPrimitiveComponent* Comp) const
{
	if (!Comp) return false;
	if (Comp == ZonaMesa || LugarDoFeltro(Comp) != INDEX_NONE) return true;
	const int32 I = ItemDoToque(Comp);
	return Itens.IsValidIndex(I) && Itens[I].Lugar >= 0;
}

int32 AManuseaveis::LugarPara(int32 Item) const
{
	if (!Itens.IsValidIndex(Item)) return INDEX_NONE;
	const EManEncaixe Tipo = Itens[Item].Encaixe;
	int32 Ocupado = INDEX_NONE;
	for (int32 i = 0; i < Lugares.Num(); i++)
	{
		if (Lugares[i].Tipo != Tipo) continue;
		if (Lugares[i].Item == INDEX_NONE || Lugares[i].Item == Item) return i;
		if (Ocupado == INDEX_NONE) Ocupado = i;
	}
	return Ocupado;
}

FString AManuseaveis::NomeQuantidade(const FManItem& It) const
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	if (!M || !Cat.IsValidIndex(It.ItemBuque)) return FString();
	const int32 Est = M->Estoque(Cat[It.ItemBuque].Id);
	return FString::Printf(TEXT("%d %s"), Est, It.Tipo == EManTipo::Rolo ? TEXT("folhas") : TEXT("lacos"));
}

FString AManuseaveis::Dica(const UPrimitiveComponent* Comp) const
{
	if (!Comp || !M) return FString();
	const int32 I = ItemDoToque(Comp);
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	if (Itens.IsValidIndex(NaMao))
	{
		const FManItem& H = Itens[NaMao];
		// Mesa de montagem (tampo, feltro ou objeto ja pousado): coloca no lugar certo sozinho.
		if (EhDaMesa(Comp))
		{
			FFlorCartao C;
			C.Titulo(EFlorIcone::Mao, H.Nome);
			if (H.Encaixe == EManEncaixe::Pequeno) C.Passo(EFlorSemaforo::Bom, TEXT("Lugar marcado na mesa"), EFlorIcone::Check);
			else C.Passo(EFlorSemaforo::Bom, TEXT("Ja vem escolhido no buque"), EFlorIcone::Buque);
			const int32 L = LugarPara(NaMao);
			if (Lugares.IsValidIndex(L) && Itens.IsValidIndex(Lugares[L].Item) && Lugares[L].Item != NaMao)
				C.Linha(EFlorIcone::Info, FString::Printf(TEXT("Troca com: %s"), *Itens[Lugares[L].Item].Nome));
			return C.Tecla(TEXT("E"), TEXT("Colocar")).ToString();
		}
		// Casa do objeto (lugar vazio, ou a gaveta/porta dele aberta): guardar.
		const bool bGavetaDele = H.CasaPartes && H.CasaParte != INDEX_NONE && H.CasaPartes->ParteDe(Comp) == H.CasaParte && H.CasaPartes->EstaAberta(H.CasaParte);
		if (ItemDaCasa(Comp) == NaMao || bGavetaDele)
			return FFlorCartao().Titulo(EFlorIcone::Mao, H.Nome).Passo(EFlorSemaforo::Bom, TEXT("O lugar dele e aqui"), EFlorIcone::Check)
				.Tecla(TEXT("E"), TEXT("Guardar")).ToString();
		if (Itens.IsValidIndex(I))
			return FFlorCartao().Titulo(ManIcone(Itens[I].Tipo), Itens[I].Nome).Sub(FString::Printf(TEXT("Guarda: %s"), *H.Nome))
				.Tecla(TEXT("E"), TEXT("Trocar")).ToString();
		return FString();
	}
	if (Itens.IsValidIndex(I))
	{
		const FManItem& It = Itens[I];
		FFlorCartao C;
		C.Titulo(ManIcone(It.Tipo), It.Nome);
		if (Cat.IsValidIndex(It.ItemBuque))
		{
			if (M->Estoque(Cat[It.ItemBuque].Id) <= 0) C.Passo(EFlorSemaforo::Atencao, TEXT("Acabou: encomende no deposito"), EFlorIcone::Caminhao);
			else C.Valor(EFlorIcone::Caixa, NomeQuantidade(It));
			if (It.Lugar >= 0) C.Selo(TEXT("NO BUQUE"), FlorUI::Verde, EFlorIcone::Buque);
		}
		return C.Tecla(TEXT("E"), TEXT("Pegar")).ToString();
	}
	const int32 Casa = ItemDaCasa(Comp);
	if (Itens.IsValidIndex(Casa))
	{
		const FManItem& It = Itens[Casa];
		return FFlorCartao().Titulo(ManIcone(It.Tipo), It.Nome).Sub(It.Lugar >= 0 ? TEXT("Esta na mesa de montagem") : TEXT("Fora do lugar"))
			.Tecla(TEXT("E"), TEXT("Trazer")).ToString();
	}
	return FString();
}

bool AManuseaveis::Usar(const UPrimitiveComponent* Comp, AJogadorFP* Jogador)
{
	if (!M) return false;
	const int32 I = ItemDoToque(Comp);
	if (Itens.IsValidIndex(NaMao))
	{
		const FManItem& H = Itens[NaMao];
		if (EhDaMesa(Comp))
		{
			const int32 L = LugarPara(NaMao);
			if (Lugares.IsValidIndex(L)) Colocar(NaMao, L);
			return true;
		}
		const bool bGavetaDele = Comp && H.CasaPartes && H.CasaParte != INDEX_NONE && H.CasaPartes->ParteDe(Comp) == H.CasaParte && H.CasaPartes->EstaAberta(H.CasaParte);
		if ((Comp && ItemDaCasa(Comp) == NaMao) || bGavetaDele)
		{
			Guardar(NaMao, true);
			return true;
		}
		if (Itens.IsValidIndex(I))
		{
			Pegar(I, Jogador);
			return true;
		}
		// Atalho: E mirando o nada (ninguem mais usaria esse E): o objeto volta sozinho para o lugar dele.
		if (!Comp || (Jogador && Jogador->Dica.IsEmpty()))
		{
			M->Avisar(FlorUI::Aviso(EFlorIcone::Check, FString::Printf(TEXT("%s guardado no lugar"), *H.Nome)));
			Guardar(NaMao, true);
			return true;
		}
		return false;
	}
	if (Itens.IsValidIndex(I))
	{
		Pegar(I, Jogador);
		return true;
	}
	const int32 Casa = ItemDaCasa(Comp);
	if (Itens.IsValidIndex(Casa))
	{
		Guardar(Casa, true);
		return true;
	}
	return false;
}

// ======================= pegar, colocar, guardar =======================

void AManuseaveis::Pegar(int32 Item, AJogadorFP* Jogador)
{
	if (!Itens.IsValidIndex(Item) || !Jogador) return;
	if (NaMao != INDEX_NONE && NaMao != Item) Guardar(NaMao, true);
	FManItem& It = Itens[Item];
	if (Lugares.IsValidIndex(It.Lugar)) Lugares[It.Lugar].Item = INDEX_NONE;
	It.Lugar = MAN_MAO;
	It.VooT = -1.f;
	NaMao = Item;
	if (It.Malha)
	{
		Tocar(It.Tipo == EManTipo::Rolo ? SomPapel : SomPegar, It.Malha->GetComponentLocation(), 0.3f);
		It.Malha->SetVisibility(false, true);
	}
	MostrarNaMao(Jogador);
	AtualizarToques();
}

void AManuseaveis::MostrarNaMao(AJogadorFP* Jogador)
{
	if (!Jogador || !Jogador->Camera || !Itens.IsValidIndex(NaMao)) return;
	if (!MaoMalha || JogadorMao != Jogador)
	{
		if (MaoMalha) MaoMalha->DestroyComponent();
		// Componente do proprio jogador, preso na camera (anda junto sem atraso, como o vaso na mao).
		MaoMalha = NewObject<UProceduralMeshComponent>(Jogador);
		MaoMalha->SetMobility(EComponentMobility::Movable);
		MaoMalha->SetupAttachment(Jogador->Camera);
		MaoMalha->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MaoMalha->SetCastShadow(false);
		MaoMalha->RegisterComponent();
		JogadorMao = Jogador;
	}
	const FManItem& It = Itens[NaMao];
	It.Geo.Aplicar(MaoMalha);
	const float Maior = 2.f * static_cast<float>(It.Meia.GetMax());
	const float S = FMath::Clamp(MAN_MAO_TAM / FMath::Max(Maior, 1.f), MAN_MAO_ESCALA_MIN, 1.f);
	const FQuat Q = MAN_MAO_GIRO.Quaternion();
	MaoBase = FTransform(Q, MAN_MAO_POS - Q.RotateVector(It.Centro * S), FVector(S));
	MaoMalha->SetRelativeTransform(MaoBase);
	MaoMalha->SetVisibility(true, true);
	MaoAnim = -1.f;
}

void AManuseaveis::EsconderMao()
{
	if (MaoMalha) MaoMalha->SetVisibility(false, true);
	MaoAnim = -1.f;
}

void AManuseaveis::Colocar(int32 Item, int32 Lugar)
{
	if (!Itens.IsValidIndex(Item) || !Lugares.IsValidIndex(Lugar)) return;
	const int32 Antigo = Lugares[Lugar].Item;
	if (Antigo != INDEX_NONE && Antigo != Item) Guardar(Antigo, true);
	FManItem& It = Itens[Item];
	FTransform De = It.Malha ? It.Malha->GetComponentTransform() : Lugares[Lugar].Xf;
	if (NaMao == Item)
	{
		if (MaoMalha) De = MaoMalha->GetComponentTransform();
		NaMao = INDEX_NONE;
		EsconderMao();
	}
	if (Lugares.IsValidIndex(It.Lugar)) Lugares[It.Lugar].Item = INDEX_NONE;
	It.Lugar = Lugar;
	Lugares[Lugar].Item = Item;
	if (It.Malha)
	{
		It.Malha->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		It.Malha->SetWorldTransform(De);
		It.Malha->SetVisibility(true, true);
		Tocar(It.Encaixe == EManEncaixe::Papel ? SomPapel : SomPegar, Lugares[Lugar].Xf.GetLocation(), 0.3f);
	}
	It.VooDe = De;
	It.VooT = 0.f;
	if (It.Encaixe != EManEncaixe::Pequeno)
		M->Avisar(FlorUI::Aviso(EFlorIcone::Buque, FString::Printf(TEXT("%s na mesa: ja vem no buque"), *It.Nome)));
	AtualizarToques();
}

void AManuseaveis::Guardar(int32 Item, bool bVoo)
{
	if (!Itens.IsValidIndex(Item)) return;
	FManItem& It = Itens[Item];
	FTransform De = It.Malha ? It.Malha->GetComponentTransform() : FTransform::Identity;
	if (NaMao == Item)
	{
		if (MaoMalha) De = MaoMalha->GetComponentTransform();
		NaMao = INDEX_NONE;
		EsconderMao();
	}
	if (Lugares.IsValidIndex(It.Lugar)) Lugares[It.Lugar].Item = INDEX_NONE;
	It.Lugar = MAN_CASA;
	if (It.Malha) It.Malha->SetVisibility(true, true);
	if (!bVoo || !It.Malha)
	{
		It.VooT = -1.f;
		Pousar(It);
	}
	else
	{
		It.Malha->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		It.Malha->SetWorldTransform(De);
		It.VooDe = De;
		It.VooT = 0.f;
		Tocar(SomPegar, It.Malha->GetComponentLocation(), 0.25f);
	}
	AtualizarToques();
}

FTransform AManuseaveis::DestinoDe(const FManItem& It) const
{
	if (Lugares.IsValidIndex(It.Lugar)) return Lugares[It.Lugar].Xf;
	return It.Casa ? It.CasaXf * It.Casa->GetComponentTransform() : It.CasaXf;
}

void AManuseaveis::Pousar(FManItem& It)
{
	It.VooT = -1.f;
	if (!It.Malha) return;
	if (It.Lugar == MAN_CASA && It.Casa)
	{
		It.Malha->AttachToComponent(It.Casa, FAttachmentTransformRules::KeepRelativeTransform);
		It.Malha->SetRelativeTransform(It.CasaXf);
	}
	else if (Lugares.IsValidIndex(It.Lugar))
	{
		It.Malha->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		It.Malha->SetWorldTransform(Lugares[It.Lugar].Xf);
	}
	AtualizarToques();
}

void AManuseaveis::RecolherTudo(bool bAvisar)
{
	int32 Fora = 0;
	for (int32 i = 0; i < Itens.Num(); i++)
		if (Itens[i].Lugar != MAN_CASA || Itens[i].VooT >= 0.f)
		{
			Guardar(i, false);
			Fora++;
		}
	if (bAvisar && Fora > 0 && M) M->Avisar(FlorUI::Aviso(EFlorIcone::Check, TEXT("Ferramentas guardadas no lugar")));
}

void AManuseaveis::AtualizarToques()
{
	for (FManItem& It : Itens)
	{
		ManMiravel(It.Toque, It.Lugar != MAN_MAO && It.VooT < 0.f);
		ManMiravel(It.CasaToque, It.Lugar != MAN_CASA);
	}
	const bool bZona = NaMao != INDEX_NONE;
	if (bZona != bZonaAtiva)
	{
		bZonaAtiva = bZona;
		ManMiravel(ZonaMesa, bZona);
	}
}

void AManuseaveis::AtualizarDestaque()
{
	// Com algo na mao, o lugar da mesa onde ele vai encaixar fica aceso.
	const int32 Alvo = NaMao != INDEX_NONE ? LugarPara(NaMao) : INDEX_NONE;
	for (int32 i = 0; i < Lugares.Num(); i++)
	{
		FManLugarMesa& Lu = Lugares[i];
		const bool bAceso = i == Alvo;
		if (bAceso == Lu.bAceso || !Lu.Feltro) continue;
		Lu.bAceso = bAceso;
		Lu.Feltro->SetMaterial(0, bAceso ? Mt.MarcaAcesa : Mt.Marca);
	}
}

void AManuseaveis::ConferirEstoque()
{
	for (int32 i = 0; i < Itens.Num(); i++)
	{
		FManItem& It = Itens[i];
		if (!CatalogoBuque().IsValidIndex(It.ItemBuque)) continue;
		if (M->Estoque(CatalogoBuque()[It.ItemBuque].Id) == It.EstoqueVisto) continue;
		ConstruirGeo(It);
		if (i == NaMao) MostrarNaMao(JogadorMao);
	}
}

// ======================= usar (clique) e mao =======================

void AManuseaveis::LigarEntrada()
{
	UWorld* W = GetWorld();
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC) return;
	EnableInput(PC);
	if (InputComponent)
	{
		// Clique esquerdo = usar o objeto da mao. Nao consome o clique (a montagem e as telas continuam recebendo).
		FInputKeyBinding& Clicar = InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AManuseaveis::Clique);
		Clicar.bConsumeInput = false;
	}
	bEntradaLigada = true;
}

void AManuseaveis::Clique()
{
	if (!M || !Itens.IsValidIndex(NaMao) || !JogadorMao) return;
	APlayerController* PC = Cast<APlayerController>(JogadorMao->GetController());
	if (!PC || PC->bShowMouseCursor) return;           // tela aberta (quadro, mural, montagem): o clique e dela
	if (M->Buques && M->Buques->EmMontagem()) return;
	const FManItem& It = Itens[NaMao];
	MaoAnim = 0.f;
	const FVector Onde = JogadorMao->GetActorLocation();
	switch (It.Tipo)
	{
	case EManTipo::TesouraFlorista:
	case EManTipo::TesouraFita:
	case EManTipo::Alicate:
	case EManTipo::Faca:
		Tocar(SomTesoura, Onde, 0.5f);
		break;
	case EManTipo::Borrifador:
	{
		// Borrifa o que esta na mira (o mesmo que o R: rega a bancada ou a vitrine).
		Tocar(SomAgua, Onde, 0.35f);
		if (JogadorMao->Camera)
		{
			const FVector Ini = JogadorMao->Camera->GetComponentLocation();
			const FVector Dir = JogadorMao->Camera->GetForwardVector();
			FHitResult Hit;
			FCollisionQueryParams Q(TEXT("ManBorrifar"), true, JogadorMao);
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Ini, Ini + Dir * MAN_ALCANCE, ECC_Visibility, Q);
			M->Regar(JogadorMao, Ini, Dir, bHit ? &Hit : nullptr);
		}
		break;
	}
	case EManTipo::Calculadora:
		M->Avisar(FlorUI::Aviso(EFlorIcone::Moeda, FString::Printf(TEXT("Vendas de hoje: %s"), *FlorUI::Reais(M->Status().VendasHoje))));
		break;
	case EManTipo::Bloco:
	case EManTipo::Caneta:
	{
		const FString Resumo = M->Buques ? M->Buques->TextoResumo() : FString();
		M->Avisar(FlorUI::Aviso(EFlorIcone::Lista, Resumo.IsEmpty() ? FString(TEXT("Nenhum pedido de buque")) : Resumo));
		break;
	}
	case EManTipo::Rolo:
	case EManTipo::Carretel:
		Tocar(SomPapel, Onde, 0.3f);
		M->Avisar(FlorUI::Aviso(EFlorIcone::Buque, FString::Printf(TEXT("%s: %s. Leve para a mesa de montagem"), *It.Nome, *NomeQuantidade(It))));
		break;
	case EManTipo::Espuma:
		M->Avisar(FlorUI::Aviso(EFlorIcone::Folha, TEXT("Espuma floral: deixe na mesa de montagem")));
		break;
	default:
		Tocar(SomPapel, Onde, 0.25f);
		break;
	}
}

void AManuseaveis::Tocar(USoundBase* Som, const FVector& Onde, float Volume) const
{
	if (Som) UGameplayStatics::PlaySoundAtLocation(this, Som, Onde, Volume);
}

FString AManuseaveis::TextoMao() const
{
	if (!Itens.IsValidIndex(NaMao)) return FString();
	const FManItem& It = Itens[NaMao];
	FFlorCartao C;
	C.Titulo(ManIcone(It.Tipo), It.Nome);
	C.Passo(EFlorSemaforo::Bom, It.Encaixe == EManEncaixe::Pequeno ? TEXT("Leve para a mesa ou guarde") : TEXT("Leve para a mesa de montagem"), EFlorIcone::Buque);
	if (CatalogoBuque().IsValidIndex(It.ItemBuque)) C.Valor(EFlorIcone::Caixa, NomeQuantidade(It));
	C.Tecla(TEXT("E"), TEXT("Colocar"));
	C.Tecla(TEXT("Clique"), TEXT("Usar"));
	return C.ToString();
}

// ======================= montagem de buques =======================

int32 AManuseaveis::NaMesa(bool bFita) const
{
	const EManEncaixe Tipo = bFita ? EManEncaixe::Fita : EManEncaixe::Papel;
	for (const FManLugarMesa& Lu : Lugares)
		if (Lu.Tipo == Tipo && Itens.IsValidIndex(Lu.Item)) return Itens[Lu.Item].ItemBuque;
	return INDEX_NONE;
}

TArray<FString> AManuseaveis::FerramentasNaMesa() const
{
	TArray<FString> Nomes;
	for (const FManLugarMesa& Lu : Lugares)
		if (Lu.Tipo == EManEncaixe::Pequeno && Itens.IsValidIndex(Lu.Item)) Nomes.Add(Itens[Lu.Item].Nome);
	return Nomes;
}

void AManuseaveis::AoEntrarNaMontagem(ABuques* Buques)
{
	if (!Buques) return;
	Buques->PreSelecionar(NaMesa(false), NaMesa(true));
}

// ======================= save =======================

void AManuseaveis::SalvarEm(UFlorSave* Save) const
{
	if (!Save) return;
	Save->ManuseaveisNaMesa.Reset();
	for (int32 i = 0; i < Lugares.Num(); i++)
		if (Itens.IsValidIndex(Lugares[i].Item)) Save->ManuseaveisNaMesa.Add(FString::Printf(TEXT("%s=%d"), *Itens[Lugares[i].Item].Id, i));
}

void AManuseaveis::CarregarDe(const UFlorSave* Save)
{
	RecolherTudo(false);
	if (!Save) return;
	for (const FString& Linha : Save->ManuseaveisNaMesa)
	{
		FString Id, Num;
		if (!Linha.Split(TEXT("="), &Id, &Num)) continue;
		const int32 L = FCString::Atoi(*Num);
		if (!Lugares.IsValidIndex(L) || Lugares[L].Item != INDEX_NONE) continue;
		for (int32 i = 0; i < Itens.Num(); i++)
		{
			FManItem& It = Itens[i];
			if (It.Id != Id || It.Encaixe != Lugares[L].Tipo || It.Lugar != MAN_CASA) continue;
			It.Lugar = L;
			Lugares[L].Item = i;
			Pousar(It);
			break;
		}
	}
	AtualizarToques();
}

// ======================= tick =======================

void AManuseaveis::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M) return;
	if (!bEntradaLigada) LigarEntrada();
	// Voos (pousar na mesa, voltar para casa).
	for (FManItem& It : Itens)
	{
		if (It.VooT < 0.f || !It.Malha) continue;
		It.VooT += Dt;
		const float A = FMath::Clamp(It.VooT / MAN_VOO, 0.f, 1.f);
		if (A >= 1.f)
		{
			Pousar(It);
			continue;
		}
		const float E = FMath::SmoothStep(0.f, 1.f, A);
		const FTransform Para = DestinoDe(It);
		const FVector Pos = FMath::Lerp(It.VooDe.GetLocation(), Para.GetLocation(), E) + FVector(0.f, 0.f, MAN_VOO_ARCO * FMath::Sin(UE_PI * A));
		const FQuat Rot = FQuat::Slerp(It.VooDe.GetRotation(), Para.GetRotation(), E);
		const FVector Esc = FMath::Lerp(It.VooDe.GetScale3D(), Para.GetScale3D(), E);
		It.Malha->SetWorldTransform(FTransform(Rot, Pos, Esc));
	}
	// Animacao do clique: o objeto da mao balanca rapido (tesoura cortando, borrifador apertando).
	if (MaoAnim >= 0.f && MaoMalha)
	{
		MaoAnim += Dt;
		if (MaoAnim >= MAN_USAR)
		{
			MaoAnim = -1.f;
			MaoMalha->SetRelativeTransform(MaoBase);
		}
		else
		{
			const float Balanco = 14.f * FMath::Sin(2.f * UE_PI * MaoAnim / MAN_USAR);
			MaoMalha->SetRelativeTransform(FTransform(FRotator(Balanco, 0.f, 0.f).Quaternion() * MaoBase.GetRotation(), MaoBase.GetLocation(), MaoBase.GetScale3D()));
		}
	}
	AtualizarDestaque();
	Checagem -= Dt;
	if (Checagem > 0.f) return;
	Checagem = MAN_CHECAGEM;
	ConferirEstoque();
	// Virada do dia: tudo volta para o lugar (o jogador leigo nao perde ferramenta).
	const int32 Dia = M->MinutoAbsoluto() / 1440;
	if (Dia != DiaVisto)
	{
		DiaVisto = Dia;
		RecolherTudo(true);
	}
}
