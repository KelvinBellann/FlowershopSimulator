// Clientes da floricultura e ajudante de atendimento (agente NPC). Contrato: /home/claude/ue/API_CLIENTES.md.
#include "Clientela.h"
#include "Cliente.h"
#include "MundoFlor.h"
#include "Loja.h"
#include "Buques.h"
#include "BuqueCatalogo.h"
#include "FlorEspecies.h"
#include "Gestao.h"
#include "Precos.h"
#include "FlorUI.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	constexpr int32 NPC_MAX_CLIENTES = 6;
	constexpr float NPC_CHANCE_MINUTO = 0.035f;          // chance de chegar alguem por minuto (vezes reputacao)
	constexpr float NPC_IMPOSTO = 0.06f, NPC_TAXA_CARTAO = 0.03f;   // iguais aos da venda de vasos
	constexpr int32 NPC_SEMENTE_AJUDANTE = 77;
	constexpr float NPC_CHAO = 0.02f;                     // altura dos pes (m)
	constexpr float NPC_OCIOSO_TAREFA = 7.f;              // s parado no caixa antes de uma tarefa leve
	constexpr int32 NPC_ATRASO_DESISTE = 120;             // min de jogo esperando um buque atrasado
	constexpr float NPC_FECHA_ESPERA = 18.25f;            // h: quem espera buque vai embora e volta amanha

	/** Pontos do salao (metros Unity x, z). Os de funcionario ficam atras do balcao. */
	struct FNPCNo { float X, Z; bool bFuncionario; };
	const FNPCNo NPC_NOS[] = {
		{ 0.f, 12.7f, false },      // 0 porta (dentro)
		{ 1.0f, 10.6f, false },     // 1 meio, antes da fila
		{ -0.9f, 7.2f, false },     // 2 corredor do fundo
		{ -3.3f, 11.0f, false },    // 3 curva da vitrine esquerda
		{ 1.5f, 7.55f, false },     // 4 ponta do balcao (saida do atendente)
		{ 3.6f, 7.55f, true },      // 5 caixa (atras do balcao)
		{ 4.95f, 6.5f, true },      // 6 prateleira de buques prontos
		{ 5.0f, 5.25f, true },      // 7 quadro de post-its
		{ -0.95f, 5.65f, false },   // 8 geladeira de flores
		{ -3.4f, 5.75f, false },    // 9 vitrine do fundo
		{ -4.2f, 8.9f, false },     // 10 vitrine da parede esquerda
		{ -3.4f, 11.85f, false },   // 11 vitrine da frente
		{ -1.3f, 9.7f, false },     // 12 mesa de presentes
		{ 0.3f, 9.0f, false },      // 13 centro do salao
	};
	constexpr int32 NPC_NUM_NOS = static_cast<int32>(UE_ARRAY_COUNT(NPC_NOS));
	/** Corredores livres entre os pontos (conferidos contra vitrines, mesa redonda, balcao e geladeira). */
	const int32 NPC_ARESTAS[][2] = {
		{ 0, 1 }, { 0, 3 }, { 0, 11 }, { 1, 13 }, { 1, 4 }, { 13, 2 }, { 13, 12 }, { 13, 4 }, { 2, 8 }, { 2, 4 }, { 2, 9 },
		{ 2, 12 }, { 12, 3 }, { 3, 10 }, { 3, 11 }, { 10, 9 }, { 9, 8 }, { 8, 4 }, { 4, 5 }, { 5, 6 }, { 5, 7 }, { 6, 7 } };

	/** Paradas de passeio: ponto do salao, para onde olhar (m Unity) e quanto pode variar de lado. */
	struct FNPCParada { int32 No; float VX, VY, VZ; float LadoX, LadoZ; const TCHAR* Comentario; };
	const FNPCParada NPC_PARADAS[] = {
		{ 11, -3.4f, 1.0f, 13.0f, 0.6f, 0.f, TEXT("Que lindas!") },
		{ 10, -5.35f, 1.0f, 8.9f, 0.f, 0.5f, TEXT("Olha essa orquidea...") },
		{ 9, -3.4f, 1.0f, 4.6f, 0.6f, 0.f, TEXT("Quanto custa essa?") },
		{ 8, -0.95f, 1.2f, 4.5f, 0.3f, 0.f, TEXT("Que flores frescas!") },
		{ 12, -2.3f, 0.9f, 9.0f, 0.15f, 0.15f, TEXT("Que cheiro bom aqui.") },
		{ 1, 5.2f, 0.8f, 11.2f, 0.15f, 0.f, TEXT("Hmm, girassois...") },
		{ 13, 3.2f, 1.0f, 4.52f, 0.15f, 0.15f, TEXT("Que buques bonitos!") },
	};
	constexpr int32 NPC_NUM_PARADAS = static_cast<int32>(UE_ARRAY_COUNT(NPC_PARADAS));
	constexpr int32 NPC_PARADA_GELADEIRA = 3;
	constexpr float NPC_ENTRADA_X = 0.f, NPC_RUA_Z = 16.5f, NPC_PORTA_FORA_Z = 14.6f, NPC_PORTA_DENTRO_Z = 12.7f;

	// ---------- itens de verdade: balcao, embrulho e devolucao (Cliente.h: PousarNoBalcao, Embrulhar...) ----------
	constexpr float NPCB_BALCAO_X = 3.72f, NPCB_BALCAO_Y = 1.0f, NPCB_BALCAO_Z = 8.84f;   // m: tampo do caixa (0,95 + 0,05), lado do cliente, livre
	constexpr float NPCB_POUSAR_APOS = 0.6f;          // s parado na frente do caixa antes de por o item no balcao
	constexpr float NPCB_PEGAR_ATRASO = 1.4f;         // s minimo antes de sair (pega do balcao ja embrulhado)
	constexpr int32 NPCB_DEVOLVER_FALA = -1, NPCB_DEVOLVER_ANDA = -2, NPCB_DEVOLVER_POE = -3;   // etapas de Saindo
	constexpr float NPCB_DEVOLVER_ESPERA = 1.8f;      // s reclamando antes de ir devolver
	constexpr float NPCB_PORTA_RAIO = 90.f;           // cm: gargalo de fila unica da porta (ACliente::DefinirGargalo)
	constexpr float NPCB_PORTA_DENTRO_Z = 13.3f, NPCB_PORTA_FORA_Z = 14.7f;   // m: pontas do gargalo (fachada em z 14)
	constexpr float NPCB_GELADEIRA_LADO = 0.3f;       // m: onde o cliente para na geladeira (as portas abrem dos lados)

	FVector NPC_Ponto(float X, float Z) { return AMundoFlor::U(X, NPC_CHAO, Z); }
	FVector NPC_PosNo(int32 I) { return NPC_Ponto(NPC_NOS[I].X, NPC_NOS[I].Z); }

	int32 NPC_NoPerto(const FVector& P, bool bFuncionario)
	{
		int32 Melhor = 0;
		double MelhorD = TNumericLimits<double>::Max();
		for (int32 i = 0; i < NPC_NUM_NOS; i++)
		{
			if (NPC_NOS[i].bFuncionario && !bFuncionario) continue;
			const double D = FVector::DistSquared2D(P, NPC_PosNo(i));
			if (D < MelhorD)
			{
				MelhorD = D;
				Melhor = i;
			}
		}
		return Melhor;
	}

	const TCHAR* NPC_Obrigado(const ACliente* C) { return C && C->bFeminino ? TEXT("Obrigada") : TEXT("Obrigado"); }
}

AClientela::AClientela()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
}

void AClientela::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (M && M->Buques) M->Buques->AoPronto.AddUObject(this, &AClientela::AoBuquePronto);
	// A porta da frente e um gargalo de fila unica: quem entra espera quem sai (desvio local em Cliente.cpp).
	ACliente::DefinirGargalo(NPC_Ponto(NPC_ENTRADA_X, NPCB_PORTA_DENTRO_Z), NPC_Ponto(NPC_ENTRADA_X, NPCB_PORTA_FORA_Z), NPCB_PORTA_RAIO);
}

bool AClientela::LojaAberta() const
{
	const float H = M ? M->HoraDoDia() : 12.f;
	return H >= 8.f && H < 18.f;
}

FString AClientela::Saudacao() const
{
	const float H = M ? M->HoraDoDia() : 12.f;
	return H < 12.f ? TEXT("Bom dia") : (H < 18.f ? TEXT("Boa tarde") : TEXT("Boa noite"));
}

FString AClientela::HoraTexto(int32 MinutoAbs) const
{
	const int32 Dia = MinutoAbs / 1440, Hoje = M ? M->MinutoAbsoluto() / 1440 : Dia;
	const int32 Min = MinutoAbs % 1440;
	const FString Hora = FString::Printf(TEXT("%02d:%02d"), Min / 60, Min % 60);
	if (Dia == Hoje) return TEXT("as ") + Hora;
	if (Dia == Hoje + 1) return TEXT("amanha as ") + Hora;
	return FString::Printf(TEXT("dia %d as %s"), Dia + 1, *Hora);
}

FVector AClientela::PosCaixa() const
{
	return M && M->Loja ? M->Loja->PosAtendente() : NPC_PosNo(5);
}

FVector AClientela::FrenteVitrine(int32 Modulo) const
{
	if (!M || !M->Loja || !M->Modulos.IsValidIndex(Modulo)) return NPC_PosNo(13);
	const FVector Centro = M->Modulos[Modulo].Centro;
	const TArray<FVector> R = M->Loja->RotaVitrine(Centro, Centro);
	return R.Num() > 0 ? R.Last() : NPC_PosNo(13);
}

TArray<FVector> AClientela::Rota(const FVector& De, const FVector& Para, bool bFuncionario) const
{
	// Menor caminho (Dijkstra, 14 pontos) entre os pontos do salao mais perto da origem e do destino.
	const int32 A = NPC_NoPerto(De, bFuncionario), B = NPC_NoPerto(Para, bFuncionario);
	float Dist[NPC_NUM_NOS];
	int32 Ant[NPC_NUM_NOS];
	bool bFeito[NPC_NUM_NOS];
	for (int32 i = 0; i < NPC_NUM_NOS; i++)
	{
		Dist[i] = TNumericLimits<float>::Max();
		Ant[i] = INDEX_NONE;
		bFeito[i] = false;
	}
	Dist[A] = 0.f;
	for (int32 Volta = 0; Volta < NPC_NUM_NOS; Volta++)
	{
		int32 U = INDEX_NONE;
		for (int32 i = 0; i < NPC_NUM_NOS; i++)
			if (!bFeito[i] && Dist[i] < TNumericLimits<float>::Max() && (U == INDEX_NONE || Dist[i] < Dist[U])) U = i;
		if (U == INDEX_NONE || U == B) break;
		bFeito[U] = true;
		for (const int32 (&E)[2] : NPC_ARESTAS)
		{
			const int32 V = E[0] == U ? E[1] : (E[1] == U ? E[0] : INDEX_NONE);
			if (V == INDEX_NONE || bFeito[V] || (NPC_NOS[V].bFuncionario && !bFuncionario)) continue;
			const float D = Dist[U] + static_cast<float>(FVector::Dist2D(NPC_PosNo(U), NPC_PosNo(V)));
			if (D < Dist[V])
			{
				Dist[V] = D;
				Ant[V] = U;
			}
		}
	}
	TArray<FVector> Saida;
	for (int32 N = B; N != INDEX_NONE; N = Ant[N])
	{
		Saida.Insert(NPC_PosNo(N), 0);
		if (N == A) break;
	}
	// Pula o primeiro ponto se ja esta nele; o ultimo e o destino exato.
	if (Saida.Num() > 0 && FVector::DistSquared2D(Saida[0], De) < FMath::Square(40.f)) Saida.RemoveAt(0);
	if (Saida.Num() > 0 && FVector::DistSquared2D(Saida.Last(), Para) < FMath::Square(25.f)) Saida.Pop();
	FVector Fim = Para;
	Fim.Z = NPC_Ponto(0.f, 0.f).Z;
	Saida.Add(Fim);
	return Saida;
}

// ======================= chegada dos clientes =======================

ACliente* AClientela::Criar(int32 SementeCliente, const FVector& Inicio)
{
	if (!M || !GetWorld()) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Porta = NPC_Ponto(NPC_ENTRADA_X, NPC_RUA_Z);
	ACliente* C = GetWorld()->SpawnActor<ACliente>(ACliente::StaticClass(), FTransform((Porta - Inicio).GetSafeNormal2D().Rotation(), Inicio), P);
	if (!C) return nullptr;
	C->Montar(M, SementeCliente, false);
	C->AtivarToque();
	switch (C->Personalidade)
	{
	case EPersonalidade::Paciente: C->Paciencia = 130.f; break;
	case EPersonalidade::Apressado: C->Paciencia = 60.f; break;
	default: C->Paciencia = 95.f; break;
	}
	if (C->Idade == EIdade::Idoso) C->Paciencia += 20.f;
	C->Satisfacao = FMath::FRandRange(0.75f, 0.92f);
	C->Humor(0.3f);
	M->Clientes.Add(C);
	return C;
}

void AClientela::NovoCliente()
{
	if (!M || !M->Loja) return;
	// O que da para comprar agora: vasos floridos na vitrine, flores de corte na camara fria, buques (ate 17h).
	TArray<int32> Opcoes;
	for (int32 s = 0; s < M->Slots.Num(); s++)
	{
		const int32 Id = M->Slots[s].Vaso;
		if (M->Vasos.IsValidIndex(Id) && M->Vasos[Id].Onde == EOndeVaso::Vitrine && !M->Vasos[Id].bReservado && M->Vendavel(M->Vasos[Id])) Opcoes.Add(Id);
	}
	bool bTemFlor = false;
	for (const FItemBuque& It : CatalogoBuque())
		if (It.Cat == ECatBuque::Flor && M->Estoque(It.Id) >= 3)
		{
			bTemFlor = true;
			break;
		}
	const bool bBuque = M->Buques != nullptr && M->HoraDoDia() < 17.f;
	const float PV = Opcoes.Num() > 0 ? 0.5f : 0.f, PM = bTemFlor ? 0.25f : 0.f, PB = bBuque ? 0.25f : 0.f;
	const float Total = PV + PM + PB;
	if (Total <= 0.f) return;
	const float Sorte = FMath::FRand() * Total;
	const EDesejo Quer = Sorte < PV ? EDesejo::Vaso : (Sorte < PV + PM ? EDesejo::Maco : EDesejo::Buque);
	ACliente* C = Criar(FMath::Rand(), M->Loja->PontoNaRua());
	if (!C) return;
	C->Desejo = Quer;
	if (Quer == EDesejo::Vaso)
	{
		C->Vaso = Opcoes[FMath::RandHelper(Opcoes.Num())];
		M->Vasos[C->Vaso].bReservado = true;
	}
	int32 Paradas = 1;
	switch (C->Personalidade)
	{
	case EPersonalidade::Apressado: Paradas = FMath::RandRange(0, 1); break;
	case EPersonalidade::Indeciso: Paradas = FMath::RandRange(2, 3); break;
	default: Paradas = FMath::RandRange(1, 2); break;
	}
	Entrar(C, Paradas);
}

void AClientela::PlanejarPasseio(ACliente* C, int32 Paradas)
{
	C->PasseioPe.Reset();
	C->PasseioVer.Reset();
	TArray<int32> Ordem;
	for (int32 i = 0; i < NPC_NUM_PARADAS; i++) Ordem.Add(i);
	// Quem quer maco ou buque passa na geladeira de flores de corte.
	if (C->Desejo == EDesejo::Maco || C->Desejo == EDesejo::Buque)
	{
		Ordem.Remove(NPC_PARADA_GELADEIRA);
		if (C->Desejo == EDesejo::Buque) Ordem.Insert(NPC_PARADA_GELADEIRA, 0);
	}
	for (int32 i = Ordem.Num() - 1; i > 0; i--)
		if (!(C->Desejo == EDesejo::Buque && i == 0)) Ordem.Swap(i, FMath::RandRange(C->Desejo == EDesejo::Buque ? 1 : 0, i));
	for (int32 i = 0; i < Paradas && i < Ordem.Num(); i++)
	{
		const FNPCParada& P = NPC_PARADAS[Ordem[i]];
		const float Lado = FMath::FRandRange(-1.f, 1.f);
		C->PasseioPe.Add(NPC_Ponto(NPC_NOS[P.No].X + P.LadoX * Lado, NPC_NOS[P.No].Z + P.LadoZ * Lado));
		C->PasseioVer.Add(AMundoFlor::U(P.VX, P.VY, P.VZ));
	}
}

void AClientela::Entrar(ACliente* C, int32 Paradas)
{
	PlanejarPasseio(C, Paradas);
	TArray<FVector> R = { NPC_Ponto(NPC_ENTRADA_X, NPC_RUA_Z), NPC_Ponto(NPC_ENTRADA_X, NPC_PORTA_FORA_Z), NPC_Ponto(NPC_ENTRADA_X, NPC_PORTA_DENTRO_Z) };
	if (C->PasseioPe.Num() > 0) R.Append(Rota(R.Last(), C->PasseioPe[0], false));
	C->Ir(R);
	C->Estado = EEstadoCliente::Olhando;
	C->Etapa = 0;
}

void AClientela::DepoisDoPasseio(ACliente* C)
{
	switch (C->Desejo)
	{
	case EDesejo::Vaso:
	case EDesejo::Maco:
		if (!IrParaItem(C)) Desistir(C, TEXT("Ah, nao tem o que eu queria..."));
		break;
	default:
		// Buque: o cliente ve o preco do tamanho que quer na tabela (agente PRECOS); caro demais ou fora do orcamento, desiste.
		if (C->Desejo == EDesejo::Buque && C->PedidoBuque == INDEX_NONE && M->Precos && FMath::FRand() >= M->Precos->ChanceBuque(C->Orcamento, C->Semente))
		{
			Desistir(C, M->Precos->FalaCaroBuque(C->Orcamento, C->Semente));
			break;
		}
		IrParaFila(C);
		break;
	}
}

bool AClientela::IrParaItem(ACliente* C)
{
	FVector Pe;
	if (C->Desejo == EDesejo::Vaso)
	{
		// O vaso pode ter saido da vitrine enquanto o cliente passeava: procura outro.
		if (!M->Vasos.IsValidIndex(C->Vaso) || M->Vasos[C->Vaso].Onde != EOndeVaso::Vitrine)
		{
			if (M->Vasos.IsValidIndex(C->Vaso)) M->Vasos[C->Vaso].bReservado = false;
			C->Vaso = INDEX_NONE;
			for (int32 s = 0; s < M->Slots.Num() && C->Vaso == INDEX_NONE; s++)
			{
				const int32 Id = M->Slots[s].Vaso;
				if (M->Vasos.IsValidIndex(Id) && M->Vasos[Id].Onde == EOndeVaso::Vitrine && !M->Vasos[Id].bReservado && M->Vendavel(M->Vasos[Id]))
				{
					C->Vaso = Id;
					M->Vasos[Id].bReservado = true;
				}
			}
			if (C->Vaso == INDEX_NONE) return false;
		}
		const FSlot& S = M->Slots[M->Vasos[C->Vaso].Slot];
		const TArray<FVector> RV = M->Loja ? M->Loja->RotaVitrine(M->Modulos[S.Modulo].Centro, S.Pos) : TArray<FVector>();
		Pe = RV.Num() > 0 ? RV.Last() : NPC_PosNo(13);
	}
	else
	{
		const FNPCParada& G = NPC_PARADAS[NPC_PARADA_GELADEIRA];
		Pe = NPC_Ponto(NPC_NOS[G.No].X + FMath::FRandRange(-NPCB_GELADEIRA_LADO, NPCB_GELADEIRA_LADO), NPC_NOS[G.No].Z);
	}
	C->Ir(Rota(C->GetActorLocation(), Pe, false));
	C->Estado = EEstadoCliente::IndoVitrine;
	return true;
}

bool AClientela::EscolherMaco(ACliente* C)
{
	// Flor de corte com estoque; de preferencia na cor que o cliente gosta.
	TArray<int32> Opcoes, NaCor;
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	for (int32 i = 0; i < Cat.Num(); i++)
	{
		if (Cat[i].Cat != ECatBuque::Flor || M->Estoque(Cat[i].Id) < 1) continue;
		Opcoes.Add(i);
		if (FString(Cat[i].Id).Contains(C->CorPreferida.Left(4)) || FString(Cat[i].Nome).Contains(C->CorPreferida.Left(4))) NaCor.Add(i);
	}
	if (Opcoes.Num() == 0) return false;
	const TArray<int32>& De = NaCor.Num() > 0 && FMath::FRand() < 0.7f ? NaCor : Opcoes;
	const FItemBuque& It = Cat[De[FMath::RandHelper(De.Num())]];
	static const int32 Tamanhos[] = { 1, 3, 6, 6, 10, 12 };
	const int32 Quer = Tamanhos[FMath::RandHelper(static_cast<int32>(UE_ARRAY_COUNT(Tamanhos)))];
	const int32 N = FMath::Min(Quer, M->Estoque(It.Id));
	if (N < 1 || !M->MudarEstoque(It.Id, -N)) return false;
	C->ItemMaco = It.Id;
	C->HastesMaco = N;
	C->PrecoItem = N * (M->Precos ? M->Precos->PrecoHaste(It.Id) : It.ValorBuque);   // preco por haste da tabela do jogador
	C->SegurarMaco(AMundoFlor::HexCor(It.CorHex), N);
	return true;
}

void AClientela::PegarItem(ACliente* C)
{
	if (C->Desejo == EDesejo::Vaso)
	{
		if (!M->Vasos.IsValidIndex(C->Vaso) || M->Vasos[C->Vaso].Onde != EOndeVaso::Vitrine)
		{
			if (!IrParaItem(C)) Desistir(C, TEXT("Ah, levaram o que eu queria..."));
			return;
		}
		FVaso& V = M->Vasos[C->Vaso];
		V.Onde = EOndeVaso::Cliente;
		// O vaso de verdade sai da prateleira (a instancia some em MostrarVaso) e vai para as maos: mesma malha
		// (especie e variante de cor) e mesma escala com que estava la (lugar x estagio), 1:1 com o mundo.
		if (V.Grupo) C->Segurar(V.Grupo->GetStaticMesh(), M->Slots.IsValidIndex(V.Slot) ? M->Slots[V.Slot].Escala * M->EscalaEstagio(V) : 1.f);
		M->MostrarVaso(C->Vaso);
	}
	else if (!EscolherMaco(C))
	{
		Desistir(C, TEXT("Acabaram as flores de corte..."));
		return;
	}
	// Preco da tabela (agente PRECOS): acima do justo, parte desiste (devolve o que pegou); o humor acompanha o preco.
	if (M->Precos && !M->Precos->ClienteAceita(C))
	{
		Desistir(C, M->Precos->FalaCaro(C));
		return;
	}
	C->Humor(0.5f);
	// Apressado nao encara fila grande.
	if (C->Personalidade == EPersonalidade::Apressado && TamanhoFila(C) >= 3)
	{
		Desistir(C, TEXT("Fila grande... volto outra hora."));
		return;
	}
	IrParaFila(C);
}

void AClientela::IrParaFila(ACliente* C)
{
	C->PosFila = TamanhoFila(C);
	C->Estado = EEstadoCliente::IndoCaixa;
	C->Espera = 0.f;
	C->Relogio = FMath::FRandRange(5.f, 9.f);
	if (M->Loja) C->Ir(M->Loja->RotaAteCaixa(C->PosFila, C->GetActorLocation()));
}

int32 AClientela::TamanhoFila(const ACliente* Ignorar) const
{
	int32 N = 0;
	if (M)
		for (const ACliente* O : M->Clientes)
			if (O && O != Ignorar && (O->Estado == EEstadoCliente::IndoCaixa || O->Estado == EEstadoCliente::NaFila)) N++;
	return N;
}

ACliente* AClientela::CabecaDaFila() const
{
	if (M)
		for (ACliente* C : M->Clientes)
			if (IsValid(C) && C->Estado == EEstadoCliente::NaFila && C->PosFila == 0) return C;
	return nullptr;
}

bool AClientela::AlguemNaFila() const
{
	return TamanhoFila(nullptr) > 0;
}

void AClientela::AndarFila()
{
	// A fila anda: quem esta atras ocupa o lugar livre da frente.
	TArray<ACliente*> Fila;
	for (ACliente* C : M->Clientes)
		if (IsValid(C) && (C->Estado == EEstadoCliente::IndoCaixa || C->Estado == EEstadoCliente::NaFila)) Fila.Add(C);
	Fila.Sort([](const ACliente& A, const ACliente& B) { return A.PosFila < B.PosFila; });
	for (int32 k = 0; k < Fila.Num(); k++)
		if (Fila[k]->PosFila != k)
		{
			Fila[k]->PosFila = k;
			if (Fila[k]->Estado == EEstadoCliente::NaFila && M->Loja)
			{
				Fila[k]->Estado = EEstadoCliente::IndoCaixa;
				Fila[k]->Ir({ M->Loja->PosFila(k) });
			}
		}
}

void AClientela::Sair(ACliente* C, float Atraso)
{
	C->Estado = EEstadoCliente::Saindo;
	C->Etapa = 0;
	C->Relogio = Atraso;
	C->Ir(TArray<FVector>());
}

void AClientela::EsperarBuque(ACliente* C)
{
	C->Estado = EEstadoCliente::EsperandoBuque;
	C->Etapa = 1;
	C->Relogio = 1.5f;
	if (M->Buques && C->PedidoBuque != INDEX_NONE) M->Buques->ClienteNaLoja(C->PedidoBuque, C);
}

void AClientela::ClienteAposPedido(ACliente* C)
{
	const FPedidoBuque* P = M->Buques ? M->Buques->Pedido(C->PedidoBuque) : nullptr;
	if (!P)
	{
		Sair(C, 1.f);
		return;
	}
	C->Humor(0.5f);
	if (P->bEsperaNaLoja)
	{
		C->Falar(FString::Printf(TEXT("Eu espero aqui, %s!"), *FString(NPC_Obrigado(C)).ToLower()), 3.f);
		EsperarBuque(C);
	}
	else
	{
		C->Falar(FString::Printf(TEXT("Volto %s pra buscar!"), *HoraTexto(P->Prazo)), 3.f);
		C->Gesto(EGesto::Acenar, 1.2f);
		Voltando.Remove(P->Id);
		Sair(C, 1.6f);
	}
}

void AClientela::AposVenda(ACliente* C, bool bPeloAjudante, float Atraso, bool bAgradecer)
{
	if (!C) return;
	C->Vaso = INDEX_NONE;
	C->ItemMaco.Reset();
	// Leva embrulhado: o atendente embrulha no balcao (vaso pequeno na sacola kraft, vaso grande e maco no papel kraft)
	// e o cliente pega de volta; cobrado antes de por no balcao, embrulha ali mesmo nas maos.
	if (C->Pega() == EPega::Vaso || C->Pega() == EPega::Maco)
	{
		C->Embrulhar(C->Pega() == EPega::Vaso ? EEmbrulho::Sacola : EEmbrulho::Papel);
		if (C->ItemNoBalcao())
		{
			C->PegarDoBalcao();
			Atraso = FMath::Max(Atraso, NPCB_PEGAR_ATRASO);
		}
	}
	if (bAgradecer)
	{
		C->Humor(FMath::Max(0.4f, C->Satisfacao));
		C->Falar(FString::Printf(TEXT("%s! Ate logo."), NPC_Obrigado(C)), 2.5f);
	}
	// Atendimento rapido e simpatico vale reputacao; espera longa custa.
	if (M) M->MudarReputacao(C->Satisfacao > 0.7f ? 0.2f : (C->Satisfacao < 0.3f ? -0.5f : 0.f));
	// As vezes leva um acessorio junto (adubo, regador, cartao, sacola: agente PRECOS).
	if (M && M->Precos) M->Precos->VendaCasada(C, bPeloAjudante);
	Sair(C, Atraso);
}

void AClientela::Desistir(ACliente* C, const FString& Fala)
{
	if (!C || !M) return;
	// Com o item nas maos (ou no balcao): pega de volta e leva ate o lugar dele antes de ir embora (PassoDevolver).
	const bool bVasoNaMao = C->Pega() == EPega::Vaso && M->Vasos.IsValidIndex(C->Vaso) && M->Vasos[C->Vaso].Onde == EOndeVaso::Cliente;
	const bool bMacoNaMao = C->Pega() == EPega::Maco && !C->ItemMaco.IsEmpty() && C->HastesMaco > 0;
	const bool bDevolver = bVasoNaMao || bMacoNaMao;
	if (bDevolver && C->ItemNoBalcao()) C->PegarDoBalcao();
	if (!bDevolver) DevolverAgora(C);
	if (C->PedidoBuque != INDEX_NONE && M->Buques)
	{
		M->Buques->CancelarPedido(C->PedidoBuque);
		Voltando.Remove(C->PedidoBuque);
		C->PedidoBuque = INDEX_NONE;
	}
	C->Humor(-0.8f);
	C->Gesto(C->Personalidade == EPersonalidade::Apressado ? EGesto::Bravo : EGesto::Decepcao, 1.8f);
	C->Falar(Fala, 3.f);
	M->MudarReputacao(-2.f);
	M->Avisar(FlorUI::Aviso(EFlorIcone::RostoTriste, FString::Printf(TEXT("%s foi embora: \"%s\""), *C->Nome, *Fala)));
	Sair(C, NPCB_DEVOLVER_ESPERA);
	if (bDevolver) C->Etapa = NPCB_DEVOLVER_FALA;
}

void AClientela::DevolverAgora(ACliente* C)
{
	// O item sai das maos e volta, o mesmo, para o lugar: o vaso reaparece na vitrine, as hastes voltam ao estoque.
	if (M->Vasos.IsValidIndex(C->Vaso))
	{
		FVaso& V = M->Vasos[C->Vaso];
		V.bReservado = false;
		if (V.Onde == EOndeVaso::Cliente)
		{
			V.Onde = EOndeVaso::Vitrine;
			M->MostrarVaso(C->Vaso);
		}
	}
	C->Vaso = INDEX_NONE;
	if (!C->ItemMaco.IsEmpty() && C->HastesMaco > 0) M->MudarEstoque(C->ItemMaco, C->HastesMaco);
	C->ItemMaco.Reset();
	C->HastesMaco = 0;
	C->Soltar();
}

void AClientela::PassoDevolver(ACliente* C, float Dt)
{
	// Desistiu segurando o item: anda ate a vitrine (ou a geladeira), estica o braco, poe de volta e so entao sai.
	const bool bVaso = M->Vasos.IsValidIndex(C->Vaso) && M->Vasos[C->Vaso].Onde == EOndeVaso::Cliente && M->Slots.IsValidIndex(M->Vasos[C->Vaso].Slot);
	const FSlot* Lugar = bVaso ? &M->Slots[M->Vasos[C->Vaso].Slot] : nullptr;
	const FVector Item = Lugar ? Lugar->Pos : AMundoFlor::U(-0.95f, 1.0f, 4.5f);   // vaso na vitrine ou geladeira
	switch (C->Etapa)
	{
	case NPCB_DEVOLVER_FALA:
	{
		C->Relogio -= Dt;
		if (C->Relogio > 0.f) break;
		FVector Pe = NPC_Ponto(NPC_NOS[NPC_PARADAS[NPC_PARADA_GELADEIRA].No].X, NPC_NOS[NPC_PARADAS[NPC_PARADA_GELADEIRA].No].Z);
		if (Lugar && M->Loja && M->Modulos.IsValidIndex(Lugar->Modulo))
		{
			const TArray<FVector> RV = M->Loja->RotaVitrine(M->Modulos[Lugar->Modulo].Centro, Lugar->Pos);
			if (RV.Num() > 0) Pe = RV.Last();
		}
		C->Ir(Rota(C->GetActorLocation(), Pe, false));
		C->Etapa = NPCB_DEVOLVER_ANDA;
		break;
	}
	case NPCB_DEVOLVER_ANDA:
		if (!C->Parado()) break;
		C->Olhar(Item);
		C->OlharCabeca(Item, 2.f);
		C->Gesto(Lugar && Item.Z < 60.f ? EGesto::Agachar : EGesto::Alcancar, 1.3f);
		if (!Lugar && M->Loja) M->Loja->AbrirGeladeira(2.5f);
		C->Relogio = 1.f;
		C->Etapa = NPCB_DEVOLVER_POE;
		break;
	default:
		C->Relogio -= Dt;
		if (C->Relogio > 0.f) break;
		DevolverAgora(C);
		C->Etapa = 0;
		C->Relogio = 0.5f;
		break;
	}
}

// ======================= cada cliente, a cada quadro =======================

bool AClientela::AtualizarCliente(ACliente* C, float Dt)
{
	const FVector Balcao = M->Loja ? M->Loja->Balcao() : AMundoFlor::U(3.6f, 0.9f, 8.6f);
	switch (C->Estado)
	{
	case EEstadoCliente::Olhando:
		// Etapa par: andando ate a parada Etapa/2; impar: parado olhando.
		if (C->Etapa % 2 == 0)
		{
			const int32 i = C->Etapa / 2;
			if (C->PasseioVer.IsValidIndex(i) && FVector::DistSquared2D(C->GetActorLocation(), C->PasseioPe[i]) < FMath::Square(250.f))
				C->OlharCabeca(C->PasseioVer[i], 0.5f);
			if (!C->Parado()) break;
			if (!C->PasseioPe.IsValidIndex(i))
			{
				DepoisDoPasseio(C);
				break;
			}
			C->Olhar(C->PasseioVer[i]);
			const float Fica = C->Personalidade == EPersonalidade::Indeciso ? FMath::FRandRange(4.f, 7.f) : FMath::FRandRange(2.5f, 4.5f);
			C->OlharCabeca(C->PasseioVer[i], Fica);
			C->Relogio = Fica;
			C->Etapa++;
			if (FMath::FRand() < 0.3f)
				for (const FNPCParada& P : NPC_PARADAS)
					if (AMundoFlor::U(P.VX, P.VY, P.VZ).Equals(C->PasseioVer[i], 1.f))
					{
						C->Falar(P.Comentario, 2.5f);
						break;
					}
		}
		else
		{
			C->Relogio -= Dt;
			if (C->Relogio > 0.f) break;
			const int32 Prox = (C->Etapa - 1) / 2 + 1;
			if (C->PasseioPe.IsValidIndex(Prox))
			{
				C->Ir(Rota(C->GetActorLocation(), C->PasseioPe[Prox], false));
				C->Etapa++;
			}
			else DepoisDoPasseio(C);
		}
		break;

	case EEstadoCliente::IndoVitrine:
		if (C->Parado())
		{
			C->Estado = EEstadoCliente::Escolhendo;
			C->Etapa = 0;
			FVector Item = AMundoFlor::U(-0.95f, 1.0f, 4.5f);   // geladeira
			if (C->Desejo == EDesejo::Vaso && M->Vasos.IsValidIndex(C->Vaso) && M->Slots.IsValidIndex(M->Vasos[C->Vaso].Slot))
				Item = M->Slots[M->Vasos[C->Vaso].Slot].Pos;
			C->Olhar(Item);
			C->OlharCabeca(Item, 6.f);
			switch (C->Personalidade)
			{
			case EPersonalidade::Apressado: C->Relogio = 1.5f; break;
			case EPersonalidade::Indeciso: C->Relogio = 5.f; break;
			default: C->Relogio = 3.f; break;
			}
		}
		break;

	case EEstadoCliente::Escolhendo:
		C->Relogio -= Dt;
		if (C->Etapa == 0 && C->Relogio < 1.1f)
		{
			// Estica o braco (ou se abaixa para o degrau de baixo / prateleira baixa da geladeira).
			bool bBaixo = C->Desejo == EDesejo::Maco ? FMath::FRand() < 0.4f : false;
			if (C->Desejo == EDesejo::Vaso && M->Vasos.IsValidIndex(C->Vaso) && M->Slots.IsValidIndex(M->Vasos[C->Vaso].Slot))
				bBaixo = M->Slots[M->Vasos[C->Vaso].Slot].Pos.Z < 60.f;
			C->Gesto(bBaixo ? EGesto::Agachar : EGesto::Alcancar, 1.3f);
			if (C->Desejo == EDesejo::Maco && M->Loja) M->Loja->AbrirGeladeira(2.5f);   // abre a porta de vidro para pegar
			C->Etapa = 1;
		}
		if (C->Relogio > 0.f) break;
		// O indeciso as vezes muda de ideia uma vez.
		if (C->Personalidade == EPersonalidade::Indeciso && !C->bMudouIdeia && FMath::FRand() < 0.4f)
		{
			C->bMudouIdeia = true;
			C->Falar(TEXT("Hmm... acho que prefiro outro."), 2.5f);
			if (C->Desejo == EDesejo::Vaso && M->Vasos.IsValidIndex(C->Vaso))
			{
				M->Vasos[C->Vaso].bReservado = false;
				C->Vaso = INDEX_NONE;   // IrParaItem escolhe outro vaso livre
			}
			if (!IrParaItem(C)) Desistir(C, TEXT("Nao me decidi, volto outro dia."));
			break;
		}
		PegarItem(C);
		break;

	case EEstadoCliente::IndoCaixa:
		if (C->Parado())
		{
			C->Estado = EEstadoCliente::NaFila;
			C->Espera = 0.f;
		}
		break;

	case EEstadoCliente::NaFila:
	{
		C->Olhar(Balcao);
		C->Espera += Dt;
		// Na frente do caixa: poe o que vai pagar no balcao (o atendente embrulha e o cliente pega de volta em AposVenda).
		if (C->PosFila == 0 && C->Parado() && C->Espera > NPCB_POUSAR_APOS && !C->ItemNoBalcao() && (C->Pega() == EPega::Vaso || C->Pega() == EPega::Maco))
			C->PousarNoBalcao(AMundoFlor::U(NPCB_BALCAO_X, NPCB_BALCAO_Y, NPCB_BALCAO_Z), FVector(0.f, 1.f, 0.f));
		const bool bServido = Servindo.Get() == C;
		const float Taxa = C->Personalidade == EPersonalidade::Apressado ? 0.012f : (C->Personalidade == EPersonalidade::Indeciso ? 0.007f : 0.004f);
		C->Satisfacao = FMath::Max(0.f, C->Satisfacao - Taxa * Dt * (bServido ? 0.3f : 1.f));
		if (!bServido && !C->EmGesto()) C->Humor((C->Satisfacao - 0.55f) * 2.2f);
		C->Relogio -= Dt;
		if (C->Relogio <= 0.f)
		{
			C->Relogio = FMath::FRandRange(6.f, 11.f);
			if (C->Satisfacao < 0.55f && !bServido && !C->EmGesto())
				C->Gesto(C->Personalidade == EPersonalidade::Apressado ? EGesto::Relogio : (FMath::FRand() < 0.5f ? EGesto::Celular : EGesto::Decepcao), 2.5f);
			else if (FMath::FRand() < 0.4f) C->OlharCabeca(C->GetActorLocation() + C->GetActorForwardVector() * 200.f + FVector(FMath::FRandRange(-300.f, 300.f), FMath::FRandRange(-300.f, 300.f), 100.f), 2.f);
		}
		if (!C->bReclamou && C->Satisfacao < 0.3f)
		{
			C->bReclamou = true;
			C->Falar(TEXT("Vai demorar muito?"), 2.5f);
		}
		if (!bServido && (C->Espera > C->Paciencia || C->Satisfacao <= 0.05f))
			Desistir(C, TEXT("Desisto, demora demais!"));
		break;
	}

	case EEstadoCliente::EsperandoBuque:
	{
		ABuques* B = M->Buques;
		if (!B || !B->PedidoExiste(C->PedidoBuque))
		{
			C->PedidoBuque = INDEX_NONE;
			Sair(C, 0.5f);
			break;
		}
		if (B->PedidoPronto(C->PedidoBuque))
		{
			AoBuquePronto(C->PedidoBuque);
			break;
		}
		const FPedidoBuque* P = B->Pedido(C->PedidoBuque);
		const int32 Atraso = P ? M->MinutoAbsoluto() - P->Prazo : 0;
		if (Atraso > 0) C->Satisfacao = FMath::Max(0.f, C->Satisfacao - 0.003f * Dt);
		if (Atraso > NPC_ATRASO_DESISTE)
		{
			Desistir(C, TEXT("Cansei de esperar pelo buque!"));
			break;
		}
		if (M->HoraDoDia() >= NPC_FECHA_ESPERA)
		{
			// Fechou: vai embora sem cancelar e volta amanha cedo.
			C->Falar(TEXT("Ja esta fechando... volto amanha!"), 3.f);
			B->ClienteNaLoja(C->PedidoBuque, nullptr);
			Voltando.Remove(C->PedidoBuque);
			C->PedidoBuque = INDEX_NONE;
			Sair(C, 1.5f);
			break;
		}
		// Passeia devagar entre as vitrines e mexe no celular.
		if (C->Etapa % 2 == 0)
		{
			if (!C->Parado()) break;
			if (C->PasseioVer.Num() > 0)
			{
				C->Olhar(C->PasseioVer[0]);
				C->OlharCabeca(C->PasseioVer[0], 4.f);
			}
			C->Relogio = FMath::FRandRange(6.f, 12.f);
			if (FMath::FRand() < 0.6f) C->Gesto(EGesto::Celular, C->Relogio * 0.7f);
			if (!C->EmGesto()) C->Humor((C->Satisfacao - 0.55f) * 2.2f);
			C->Etapa++;
		}
		else
		{
			C->Relogio -= Dt;
			if (C->Relogio > 0.f) break;
			const FNPCParada& P2 = NPC_PARADAS[FMath::RandHelper(NPC_NUM_PARADAS)];
			const float Lado = FMath::FRandRange(-1.f, 1.f);
			const FVector Para = NPC_Ponto(NPC_NOS[P2.No].X + P2.LadoX * Lado, NPC_NOS[P2.No].Z + P2.LadoZ * Lado);
			C->PasseioVer.Reset();
			C->PasseioVer.Add(AMundoFlor::U(P2.VX, P2.VY, P2.VZ));
			C->Ir(Rota(C->GetActorLocation(), Para, false));
			C->Etapa++;
		}
		break;
	}

	case EEstadoCliente::Saindo:
		if (C->Etapa < 0)
		{
			PassoDevolver(C, Dt);
			break;
		}
		if (C->Etapa == 0)
		{
			C->Relogio -= Dt;
			if (C->Relogio > 0.f) break;
			if (M->Loja) C->Ir(M->Loja->RotaSaida(C->GetActorLocation()));
			C->Etapa = 1;
		}
		else if (C->Parado())
		{
			if (C->PedidoBuque != INDEX_NONE && M->Buques) M->Buques->ClienteNaLoja(C->PedidoBuque, nullptr);
			C->Destroy();
			return true;
		}
		break;

	default:
		break;
	}
	return false;
}

void AClientela::Atualizar(float Dt)
{
	if (!M) return;
	Agora += Dt;
	for (int32 i = M->Clientes.Num() - 1; i >= 0; i--)
	{
		ACliente* C = M->Clientes[i];
		if (!IsValid(C) || AtualizarCliente(C, Dt)) M->Clientes.RemoveAt(i);
	}
	AndarFila();
	// Ajudante contratado (bAtendente) tem que estar no balcao: se o ator sumiu (save carregado antes da Clientela,
	// destruido por engano), nasce de novo atras do caixa.
	if (M->bAtendente && !IsValid(M->Atendente)) DefinirAjudante(true);
	AtualizarAjudante(Dt);
}

void AClientela::AoMinuto(int32 MinutoDoDia)
{
	if (!M) return;
	const bool bAberto = MinutoDoDia >= 8 * 60 && MinutoDoDia < 18 * 60;
	if (!bAberto) return;
	// Quem encomendou buque e foi embora volta na hora marcada (um por minuto; funciona tambem depois do save).
	if (M->Buques && M->Loja)
	{
		const int32 MinAgora = M->MinutoAbsoluto();
		for (const FPedidoBuque& P : M->Buques->Pedidos())
		{
			if (P.bTelefone || P.bAutoRetirada || P.Quem.IsValid() || Voltando.Contains(P.Id)) continue;
			if ((P.Estado != EEstadoPedido::NaFila && P.Estado != EEstadoPedido::Pronto) || MinAgora < P.Prazo) continue;
			ACliente* C = Criar(P.SementeCliente, M->Loja->PontoNaRua());
			if (!C) break;
			C->Desejo = EDesejo::Retirar;
			C->PedidoBuque = P.Id;
			C->Satisfacao = FMath::Max(C->Satisfacao, 0.8f);
			Voltando.Add(P.Id);
			M->Buques->ClienteNaLoja(P.Id, C);
			Entrar(C, 0);
			break;
		}
	}
	// Precos baratos trazem mais gente, caros afastam (APrecos::FatorMovimento, 0,6 a 1,3).
	const float Movimento = M->Precos ? M->Precos->FatorMovimento() : 1.f;
	if (M->Clientes.Num() < NPC_MAX_CLIENTES && FMath::FRand() < NPC_CHANCE_MINUTO * (0.5f + M->Reputacao / 100.f) * Movimento) NovoCliente();
}

// ======================= atendimento =======================

FString AClientela::TextoQuer(const ACliente* C) const
{
	switch (C->Desejo)
	{
	case EDesejo::Vaso:
		if (M->Vasos.IsValidIndex(C->Vaso))
		{
			const TArray<FEspecieFlor>& E = CatalogoEspecies();
			const FVaso& V = M->Vasos[C->Vaso];
			return FString::Printf(TEXT("vaso de %s (%s)"), E.IsValidIndex(V.Esp) ? E[V.Esp].Nome : TEXT("planta"), *AMundoFlor::Reais(M->Preco(V)));
		}
		return TEXT("um vaso florido");
	case EDesejo::Maco:
		if (C->HastesMaco > 0)
		{
			const int32 I = IndiceItemBuque(C->ItemMaco);
			return FString::Printf(TEXT("%d x %s (%s)"), C->HastesMaco, I != INDEX_NONE ? CatalogoBuque()[I].Nome : TEXT("flor"), *AMundoFlor::Reais(C->PrecoItem));
		}
		return TEXT("flores de corte avulsas");
	case EDesejo::Buque:
		return C->PedidoBuque != INDEX_NONE ? FString(TEXT("esperando o buque encomendado")) : FString::Printf(TEXT("encomendar um buque (%s, ate %s)"), *C->Ocasiao, *AMundoFlor::Reais(C->Orcamento));
	case EDesejo::Retirar:
		return TEXT("retirar o buque encomendado");
	default:
		return FString();
	}
}

FString AClientela::TextoAtender(const ACliente* C) const
{
	const TCHAR* Pag = C->bCartao ? TEXT("cartao") : TEXT("dinheiro");
	switch (C->Desejo)
	{
	case EDesejo::Vaso:
	case EDesejo::Maco:
		return FString::Printf(TEXT("E: cobrar %s: %s, %s"), *C->Nome, *TextoQuer(C), Pag);
	case EDesejo::Buque:
		return FString::Printf(TEXT("E: anotar o pedido de buque de %s (post-it no quadro)"), *C->Nome);
	case EDesejo::Retirar:
		if (M->Buques && M->Buques->PedidoPronto(C->PedidoBuque)) return FString::Printf(TEXT("E: entregar o buque de %s e cobrar"), *C->Nome);
		return FString::Printf(TEXT("O buque de %s ainda nao esta pronto (E: pedir para aguardar)"), *C->Nome);
	default:
		return FString();
	}
}

void AClientela::Atender(ACliente* C, bool bPeloAjudante)
{
	if (!C || !M) return;
	switch (C->Desejo)
	{
	case EDesejo::Vaso:
		if (!M->Vasos.IsValidIndex(C->Vaso))
		{
			Desistir(C, TEXT("Ue, cade o meu vaso?"));
			break;
		}
		M->Vender(C, bPeloAjudante);   // dinheiro, reputacao e aviso; depois chama AposVenda
		break;
	case EDesejo::Maco:
		VenderMaco(C, bPeloAjudante);
		break;
	case EDesejo::Buque:
		if (C->PedidoBuque == INDEX_NONE && RegistrarPedido(C, bPeloAjudante) == INDEX_NONE)
		{
			Desistir(C, TEXT("Hoje nao da? Que pena."));
			return;
		}
		if (M->Buques)
		{
			C->Falar(M->Buques->ResumoPedido(C->PedidoBuque), 4.f);
			if (!bPeloAjudante) M->Buques->ColarPostIt(C->PedidoBuque);   // o jogador cola o post-it na hora
		}
		if (!bPeloAjudante && M->Buques) M->Avisar(FlorUI::Aviso(EFlorIcone::Lista, FString::Printf(TEXT("Pedido de %s anotado: %s"), *C->Nome, *M->Buques->ResumoPedido(C->PedidoBuque))));
		ClienteAposPedido(C);
		break;
	case EDesejo::Retirar:
		if (!EntregarBuque(C, bPeloAjudante))
		{
			C->Falar(TEXT("Ainda nao ficou pronto? Eu espero."), 3.f);
			C->Satisfacao = FMath::Max(0.f, C->Satisfacao - 0.1f);
			EsperarBuque(C);
		}
		break;
	default:
		break;
	}
}

void AClientela::VenderMaco(ACliente* C, bool bPeloAjudante)
{
	const float Bruto = C->PrecoItem;
	float Liquido = Bruto * (1.f - NPC_IMPOSTO);
	if (C->bCartao) Liquido -= Bruto * NPC_TAXA_CARTAO;
	M->Saldo += Liquido;
	M->VendasHoje += Bruto;
	M->ClientesHoje++;
	M->Xp += Bruto;
	if (M->Gestao) M->Gestao->Receita(ECatFin::Macos, Bruto, Bruto - Liquido);   // livro caixa (agente GESTAO)
	M->Avisar(FlorUI::Aviso(C->bCartao ? EFlorIcone::Cartao : EFlorIcone::Nota, FString::Printf(TEXT("%s%s  liquido +%s"),
		bPeloAjudante ? TEXT("Ajudante vendeu: ") : TEXT(""), *TextoQuer(C), *AMundoFlor::Reais(Liquido))));
	if (M->Loja) M->Loja->AoVender(C, bPeloAjudante);
	C->HastesMaco = 0;
	AposVenda(C, bPeloAjudante);
}

int32 AClientela::RegistrarPedido(ACliente* C, bool bPeloAjudante)
{
	if (!M->Buques) return INDEX_NONE;
	// Paciente espera na loja; apressado sempre volta depois; indeciso as vezes.
	bool bEspera = false;
	switch (C->Personalidade)
	{
	case EPersonalidade::Paciente: bEspera = FMath::FRand() < 0.85f; break;
	case EPersonalidade::Indeciso: bEspera = FMath::FRand() < 0.4f; break;
	default: break;
	}
	// O ajudante cola o post-it quando chega no quadro; o jogador cola na hora.
	C->PedidoBuque = M->Buques->NovoPedido(C, INDEX_NONE, bEspera, !bPeloAjudante);
	return C->PedidoBuque;
}

bool AClientela::EntregarBuque(ACliente* C, bool bPeloAjudante)
{
	ABuques* B = M->Buques;
	const int32 Id = C->PedidoBuque;
	if (!B || !B->PedidoPronto(Id)) return false;
	FResultadoBuque Res;
	const bool bRes = B->ResultadoDoPedido(Id, Res);
	float Preco = 0.f, Nota = 0.f;
	FLinearColor Papel = FLinearColor::White;
	TArray<FLinearColor> Cores;
	if (!B->RetirarPedido(Id, Preco, Nota, Papel, Cores)) return false;
	C->SegurarBuque(Papel, Cores);
	C->Reagir(Nota);
	if (bRes && !Res.Mensagem.IsEmpty()) C->Falar(Res.Comentario.IsEmpty() ? Res.Mensagem : Res.Mensagem + TEXT(" ") + Res.Comentario, 4.5f);
	M->Receber(Preco, FString::Printf(TEXT("%s: buque de %s (nota %d)"), bPeloAjudante ? TEXT("Ajudante entregou") : TEXT("Entrega"), *C->Nome, FMath::RoundToInt(Nota)));
	M->ClientesHoje++;
	if (M->Loja) M->Loja->AoVender(C, bPeloAjudante);
	Voltando.Remove(Id);
	C->PedidoBuque = INDEX_NONE;
	AposVenda(C, bPeloAjudante, 3.5f, false);
	return true;
}

void AClientela::AoBuquePronto(int32 PedidoId)
{
	ACliente* C = ClienteDoPedido(PedidoId);
	if (!C || C->Estado != EEstadoCliente::EsperandoBuque) return;
	C->Desejo = EDesejo::Retirar;
	C->PararGesto();
	C->Falar(TEXT("Oba, ficou pronto!"), 2.5f);
	C->Humor(0.7f);
	IrParaFila(C);
}

ACliente* AClientela::ClienteDoPedido(int32 PedidoId) const
{
	if (M && PedidoId != INDEX_NONE)
		for (ACliente* C : M->Clientes)
			if (IsValid(C) && C->PedidoBuque == PedidoId) return C;
	return nullptr;
}

/** Acao de atender o cliente no cartao de mira (FlorUI, agente UI): o que ele quer, pagamento e tecla. */
static void NPC_CartaoAtender(FFlorCartao& Cart, const ACliente* C, const FString& Quer, bool bBuquePronto)
{
	switch (C->Desejo)
	{
	case EDesejo::Vaso:
	case EDesejo::Maco:
		Cart.Linha(C->Desejo == EDesejo::Vaso ? EFlorIcone::Vaso : EFlorIcone::Flor, Quer);
		Cart.Valor(C->bCartao ? EFlorIcone::Cartao : EFlorIcone::Nota, C->bCartao ? TEXT("cartao") : TEXT("dinheiro"));
		Cart.Tecla(TEXT("E"), TEXT("Cobrar"));
		break;
	case EDesejo::Buque:
		Cart.Linha(EFlorIcone::Buque, Quer);
		Cart.Tecla(TEXT("E"), TEXT("Anotar pedido"));
		break;
	case EDesejo::Retirar:
		if (bBuquePronto)
		{
			Cart.Linha(EFlorIcone::Buque, TEXT("Veio retirar o buque"));
			Cart.Tecla(TEXT("E"), TEXT("Entregar e cobrar"));
		}
		else
		{
			Cart.Linha(EFlorIcone::Relogio, TEXT("O buque ainda nao esta pronto"), FlorUI::Coral);
			Cart.Tecla(TEXT("E"), TEXT("Pedir para aguardar"));
		}
		break;
	default:
		break;
	}
}

FString AClientela::DicaCaixa() const
{
	FFlorCartao Cart;
	Cart.Titulo(EFlorIcone::Carrinho, TEXT("Caixa"));
	const ACliente* Vez = CabecaDaFila();
	if (Vez) Cart.Passo(EFlorSemaforo::Urgente, FString::Printf(TEXT("%s esperando: atenda"), *Vez->Nome), EFlorIcone::Pessoa);
	else if (AjudanteAtivo()) Cart.Passo(EFlorSemaforo::Bom, TEXT("O ajudante cuida do caixa"), EFlorIcone::Check);
	else Cart.Passo(EFlorSemaforo::Bom, TEXT("Ninguem na fila"), EFlorIcone::Check);
	Cart.Valor(EFlorIcone::Pessoa, FString::Printf(TEXT("%d na fila"), TamanhoFila(nullptr)));
	if (AjudanteAtivo()) Cart.Valor(EFlorIcone::Pessoa, FString::Printf(TEXT("%s: %s"), *M->Atendente->Nome, *TextoTarefa()), FlorUI::VerdeClaro);
	if (const ACliente* Cab = CabecaDaFila())
		NPC_CartaoAtender(Cart, Cab, Cab->Nome + TEXT(": ") + TextoQuer(Cab), M->Buques && M->Buques->PedidoPronto(Cab->PedidoBuque));
	return Cart.ToString();
}

void AClientela::CobrarNoCaixa()
{
	ACliente* C = CabecaDaFila();
	if (!C)
	{
		if (M) M->Avisar(FlorUI::Aviso(EFlorIcone::Pessoa, TEXT("Ninguem no caixa")));
		return;
	}
	// O jogador assume: se o ajudante estava com esse cliente, ele larga e volta ao caixa.
	if (Servindo.Get() == C && IsValid(M->Atendente))
	{
		Servindo = nullptr;
		M->Atendente->Soltar();
		M->Atendente->PararGesto();
		VoltarAoCaixa(M->Atendente, false);
	}
	Atender(C, false);
}

FString AClientela::DicaPessoa(const UPrimitiveComponent* Comp) const
{
	if (!M || !Comp) return FString();
	if (IsValid(M->Atendente) && M->Atendente->Toque() == Comp)
	{
		FFlorCartao Cart;
		Cart.Titulo(EFlorIcone::Pessoa, M->Atendente->Nome).Passo(EFlorSemaforo::Bom, TEXT("Ajudante: atende sozinho"), EFlorIcone::Check);
		Cart.Linha(EFlorIcone::Relogio, TextoTarefa());
		Cart.Tecla(TEXT("H"), TEXT("Dispensar"));
		return Cart.ToString();
	}
	for (const ACliente* C : M->Clientes)
	{
		if (!IsValid(C) || C->Toque() != Comp) continue;
		// Nome com rostinho do humor, jeito e barra de paciencia; o que quer com icone; atender se e a vez dele.
		static const TCHAR* Jeitos[] = { TEXT("PACIENTE"), TEXT("APRESSADO"), TEXT("INDECISO") };
		const float S = C->Satisfacao;
		const TCHAR* Humor = S > 0.75f ? TEXT("CONTENTE") : (S > 0.5f ? TEXT("TRANQUILO") : (S > 0.3f ? TEXT("IMPACIENTE") : TEXT("IRRITADO")));
		FFlorCartao Cart;
		Cart.Titulo(FlorUI::IconeHumor(S * 2.f - 1.f), C->Nome);
		if (C == CabecaDaFila()) Cart.Passo(S > 0.3f ? EFlorSemaforo::Atencao : EFlorSemaforo::Urgente, TEXT("E a vez dele: atenda"), EFlorIcone::Pessoa);
		else if (S <= 0.3f) Cart.Passo(EFlorSemaforo::Urgente, TEXT("Impaciente: atenda logo"), EFlorIcone::RostoTriste);
		Cart.Selo(Humor, S > 0.5f ? FlorUI::Verde : (S > 0.3f ? FlorUI::Laranja : FlorUI::Vermelho)).Selo(Jeitos[static_cast<int32>(C->Personalidade)], FlorUI::Roxo);
		Cart.Barra(EFlorIcone::Coracao, TEXT("Humor"), S);
		if (C == CabecaDaFila()) NPC_CartaoAtender(Cart, C, TextoQuer(C), M->Buques && M->Buques->PedidoPronto(C->PedidoBuque));
		else
		{
			const EFlorIcone IQ = C->Desejo == EDesejo::Vaso ? EFlorIcone::Vaso : (C->Desejo == EDesejo::Maco ? EFlorIcone::Flor : EFlorIcone::Buque);
			Cart.Linha(IQ, TextoQuer(C));
		}
		return Cart.ToString();
	}
	return FString();
}

bool AClientela::UsarPessoa(const UPrimitiveComponent* Comp)
{
	if (!M || !Comp) return false;
	const APawn* Jog = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Olhos = Jog ? Jog->GetActorLocation() + FVector(0.f, 0.f, 60.f) : FVector::ZeroVector;
	if (IsValid(M->Atendente) && M->Atendente->Toque() == Comp)
	{
		M->Atendente->OlharCabeca(Olhos, 2.f);
		M->Atendente->Falar(AlguemNaFila() ? TEXT("Ja estou atendendo!") : TEXT("Tudo certo por aqui, chefe!"), 2.5f);
		return true;
	}
	for (ACliente* C : M->Clientes)
	{
		if (!IsValid(C) || C->Toque() != Comp) continue;
		if (C == CabecaDaFila())
		{
			CobrarNoCaixa();
			return true;
		}
		C->OlharCabeca(Olhos, 2.5f);
		switch (C->Estado)
		{
		case EEstadoCliente::Olhando:
		case EEstadoCliente::IndoVitrine:
		case EEstadoCliente::Escolhendo:
			C->Falar(FString::Printf(TEXT("So estou olhando, %s!"), *FString(NPC_Obrigado(C)).ToLower()), 2.5f);
			break;
		case EEstadoCliente::EsperandoBuque:
			C->Falar(TEXT("Estou esperando o meu buque."), 2.5f);
			break;
		case EEstadoCliente::NaFila:
		case EEstadoCliente::IndoCaixa:
			C->Falar(TEXT("Estou na fila do caixa."), 2.5f);
			break;
		default:
			C->Falar(TEXT("Tchau!"), 2.f);
			break;
		}
		return true;
	}
	return false;
}

// ======================= ajudante de atendimento =======================

bool AClientela::AjudanteAtivo() const { return M && IsValid(M->Atendente); }

void AClientela::DefinirAjudante(bool bLigado)
{
	if (!M || !GetWorld()) return;
	if (bLigado)
	{
		if (IsValid(M->Atendente)) return;
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACliente* A = GetWorld()->SpawnActor<ACliente>(ACliente::StaticClass(), FTransform(M->Loja ? M->Loja->GiroAtendente() : FRotator::ZeroRotator, PosCaixa()), P);
		if (!A) return;
		A->Montar(M, NPC_SEMENTE_AJUDANTE, true);
		A->Estado = EEstadoCliente::Funcionario;
		A->AtivarToque();
		A->Humor(0.5f);
		A->Falar(FString::Printf(TEXT("Oi! Sou %s. Pode deixar o caixa comigo!"), *A->Nome), 3.5f);
		M->Atendente = A;
		Tarefa = ETarefaAjudante::Caixa;
		Ocioso = 0.f;
		Servindo = nullptr;
	}
	else
	{
		// Post-it que estava indo para o quadro: cola na hora para o pedido nao sumir.
		if (Tarefa == ETarefaAjudante::ColarPostIt && M->Buques && M->Buques->PedidoExiste(PedidoAjudante)) M->Buques->ColarPostIt(PedidoAjudante);
		PedidoAjudante = INDEX_NONE;
		if (IsValid(M->Atendente)) M->Atendente->Destroy();
		M->Atendente = nullptr;
		Servindo = nullptr;
		Tarefa = ETarefaAjudante::Caixa;
	}
}

FString AClientela::TextoTarefa() const
{
	switch (Tarefa)
	{
	case ETarefaAjudante::Caixa: return TEXT("no caixa");
	case ETarefaAjudante::Voltando: return TEXT("voltando ao caixa");
	case ETarefaAjudante::Atender: return TEXT("atendendo");
	case ETarefaAjudante::BuscarBuque: return TEXT("buscando um buque pronto");
	case ETarefaAjudante::ColarPostIt: return TEXT("colando o post-it do pedido");
	case ETarefaAjudante::Regar: return TEXT("regando a vitrine");
	case ETarefaAjudante::Arrumar: return TEXT("arrumando a vitrine");
	case ETarefaAjudante::Varrer: return TEXT("varrendo o salao");
	case ETarefaAjudante::Geladeira: return TEXT("repondo a geladeira");
	default: return FString();
	}
}

FString AClientela::TextoAjudante() const
{
	if (!AjudanteAtivo()) return FString();
	return FString::Printf(TEXT("Ajudante %s: %s"), *M->Atendente->Nome, *TextoTarefa());
}

void AClientela::VoltarAoCaixa(ACliente* A, bool bAvisar)
{
	A->Soltar();
	A->PararGesto();
	A->RitmoAndar(1.f);
	if (bAvisar) A->Falar(TEXT("Ja vou!"), 1.8f);
	A->Ir(Rota(A->GetActorLocation(), PosCaixa(), true));
	Tarefa = ETarefaAjudante::Voltando;
	Passo = 0;
	TempoPasso = 0.f;
}

void AClientela::EscolherTarefa(ACliente* A)
{
	// 1) Vitrine com vasos com sede: rega de verdade. 2) Senao: varrer, arrumar vitrine ou repor a geladeira.
	int32 Melhor = INDEX_NONE, MaisSede = 0;
	const TArray<FEspecieFlor>& E = CatalogoEspecies();
	for (int32 m = 0; m < M->Modulos.Num(); m++)
	{
		if (!M->Modulos[m].bVitrine) continue;
		int32 Sede = 0;
		for (int32 s : M->Modulos[m].Slots)
		{
			const int32 Id = M->Slots[s].Vaso;
			if (!M->Vasos.IsValidIndex(Id) || M->Vasos[Id].bMorta || M->Vasos[Id].Onde != EOndeVaso::Vitrine) continue;
			const int32 Esp = M->Vasos[Id].Esp;
			if (E.IsValidIndex(Esp) && M->Vasos[Id].Agua < E[Esp].AguaMin + 0.05f) Sede++;
		}
		if (Sede > MaisSede)
		{
			MaisSede = Sede;
			Melhor = m;
		}
	}
	Passo = 0;
	TempoPasso = 0.f;
	Ocioso = -FMath::FRandRange(6.f, 14.f);   // folga entre uma tarefa e outra
	if (Melhor != INDEX_NONE)
	{
		Tarefa = ETarefaAjudante::Regar;
		AlvoModulo = Melhor;
		AlvoOlhar = M->Modulos[Melhor].Centro;
		A->SegurarFerramenta(EPega::Regador);
		A->Ir(Rota(A->GetActorLocation(), FrenteVitrine(Melhor), true));
		return;
	}
	const float Sorte = FMath::FRand();
	if (Sorte < 0.4f)
	{
		Tarefa = ETarefaAjudante::Varrer;
		static const int32 NosVarrer[] = { 13, 12, 2, 1, 0, 8, 3 };
		PontosVarrer.Reset();
		const int32 N = FMath::RandRange(3, 4);
		for (int32 i = 0; i < N; i++)
		{
			const int32 No = NosVarrer[FMath::RandHelper(static_cast<int32>(UE_ARRAY_COUNT(NosVarrer)))];
			PontosVarrer.Add(NPC_Ponto(NPC_NOS[No].X + FMath::FRandRange(-0.4f, 0.4f), NPC_NOS[No].Z + FMath::FRandRange(-0.4f, 0.4f)));
		}
		A->SegurarFerramenta(EPega::Vassoura);
		A->RitmoAndar(0.5f);
		A->Gesto(EGesto::Varrer, 90.f);
		A->Ir(Rota(A->GetActorLocation(), PontosVarrer[0], true));
	}
	else if (Sorte < 0.75f)
	{
		TArray<int32> Vitrines;
		for (int32 m = 0; m < M->Modulos.Num(); m++)
			if (M->Modulos[m].bVitrine) Vitrines.Add(m);
		if (Vitrines.Num() == 0) return;
		Tarefa = ETarefaAjudante::Arrumar;
		AlvoModulo = Vitrines[FMath::RandHelper(Vitrines.Num())];
		AlvoOlhar = M->Modulos[AlvoModulo].Centro;
		A->Ir(Rota(A->GetActorLocation(), FrenteVitrine(AlvoModulo), true));
	}
	else
	{
		Tarefa = ETarefaAjudante::Geladeira;
		const FNPCParada& G = NPC_PARADAS[NPC_PARADA_GELADEIRA];
		AlvoOlhar = AMundoFlor::U(G.VX, G.VY, G.VZ);
		A->Ir(Rota(A->GetActorLocation(), NPC_PosNo(G.No), true));
	}
}

void AClientela::PassoAtender(ACliente* A, ACliente* C)
{
	switch (Passo)
	{
	case 0:
		A->Olhar(C->GetActorLocation());
		A->OlharCabeca(C->GetActorLocation() + FVector(0.f, 0.f, 150.f), 3.f);
		if (!C->bCumprimentado)
		{
			A->Falar(Saudacao() + TEXT("! Posso ajudar?"), 2.f);
			A->Gesto(EGesto::Acenar, 1.1f);
			C->bCumprimentado = true;
		}
		else A->Falar(TEXT("Posso ajudar?"), 1.8f);
		Passo = 1;
		TempoPasso = 0.f;
		break;
	case 1:
		if (TempoPasso < 1.3f) break;
		TempoPasso = 0.f;
		switch (C->Desejo)
		{
		case EDesejo::Vaso:
		case EDesejo::Maco:
		{
			C->Falar(C->Desejo == EDesejo::Vaso ? TEXT("Vou levar este aqui.") : TEXT("Vou levar essas flores."), 2.f);
			C->Gesto(EGesto::Falar, 1.5f);
			const float Valor = C->Desejo == EDesejo::Vaso && M->Vasos.IsValidIndex(C->Vaso) ? M->Preco(M->Vasos[C->Vaso]) : C->PrecoItem;
			A->Falar(FString::Printf(TEXT("Fica %s. %s?"), *AMundoFlor::Reais(Valor), C->bCartao ? TEXT("No cartao") : TEXT("Em dinheiro")), 2.4f);
			A->Gesto(EGesto::Cobrar, 2.4f);
			Passo = 2;
			break;
		}
		case EDesejo::Buque:
			if (RegistrarPedido(C, true) == INDEX_NONE)
			{
				Desistir(C, TEXT("Hoje nao da? Que pena."));
				Servindo = nullptr;
				Tarefa = ETarefaAjudante::Caixa;
				break;
			}
			C->Falar(M->Buques ? M->Buques->ResumoPedido(C->PedidoBuque) : FString(TEXT("Quero um buque.")), 4.f);
			C->Gesto(EGesto::Falar, 3.f);
			A->Gesto(EGesto::Escrever, 3.4f);
			Passo = 3;
			break;
		case EDesejo::Retirar:
			C->Falar(TEXT("Vim buscar o meu buque."), 2.f);
			if (M->Buques && M->Buques->PedidoPronto(C->PedidoBuque))
			{
				A->Falar(TEXT("Esta pronto! Um momento."), 2.f);
				PedidoAjudante = C->PedidoBuque;
				Tarefa = ETarefaAjudante::BuscarBuque;
				Passo = 0;
				A->Ir(Rota(A->GetActorLocation(), M->Buques->PontoPrateleira(), true));
			}
			else
			{
				A->Falar(TEXT("Ainda estamos montando, ja fica pronto!"), 2.5f);
				C->Satisfacao = FMath::Max(0.f, C->Satisfacao - 0.1f);
				EsperarBuque(C);
				Servindo = nullptr;
				Tarefa = ETarefaAjudante::Caixa;
			}
			break;
		default:
			Tarefa = ETarefaAjudante::Caixa;
			break;
		}
		break;
	case 2:
		if (TempoPasso < 2.4f) break;
		Atender(C, true);
		A->Falar(FString::Printf(TEXT("%s, volte sempre!"), NPC_Obrigado(A)), 2.f);
		Servindo = nullptr;
		Tarefa = ETarefaAjudante::Caixa;
		Ocioso = 0.f;
		break;
	case 3:
	{
		if (TempoPasso < 3.4f) break;
		const FPedidoBuque* P = M->Buques ? M->Buques->Pedido(C->PedidoBuque) : nullptr;
		A->Falar(P ? FString::Printf(TEXT("Anotado! Fica pronto %s."), *HoraTexto(P->Prazo)) : FString(TEXT("Anotado!")), 2.5f);
		PedidoAjudante = C->PedidoBuque;
		ClienteAposPedido(C);
		Servindo = nullptr;
		// Leva o post-it ate o quadro de cortica.
		Tarefa = ETarefaAjudante::ColarPostIt;
		Passo = 0;
		TempoPasso = 0.f;
		A->SegurarFerramenta(EPega::PostIt);
		A->Ir(Rota(A->GetActorLocation(), M->Buques ? M->Buques->PontoQuadro() : NPC_PosNo(7), true));
		break;
	}
	default:
		break;
	}
}

void AClientela::AtualizarAjudante(float Dt)
{
	ACliente* A = M->Atendente;
	if (!IsValid(A)) return;
	// O trabalho no balcao acompanha a velocidade do tempo (ate 3x); andar e sempre no passo normal.
	TempoPasso += Dt * FMath::Min(M->Velocidade, 3);
	const bool bFila = AlguemNaFila();
	ACliente* Cab = CabecaDaFila();
	switch (Tarefa)
	{
	case ETarefaAjudante::Caixa:
	{
		if (A->Parado() && FVector::DistSquared2D(A->GetActorLocation(), PosCaixa()) > FMath::Square(30.f))
		{
			VoltarAoCaixa(A, false);
			break;
		}
		if (A->Parado() && !A->EmGesto()) A->Olhar(A->GetActorLocation() + FVector(100.f, 0.f, 0.f));
		if (Cab && Cab->Parado())
		{
			Servindo = Cab;
			Tarefa = ETarefaAjudante::Atender;
			Passo = 0;
			TempoPasso = 0.f;
			break;
		}
		// Cumprimenta quem entra pela porta.
		for (ACliente* C : M->Clientes)
			if (IsValid(C) && !C->bCumprimentado && C->Estado == EEstadoCliente::Olhando && Agora - UltimoCumprimento > 5.f &&
				FVector::DistSquared2D(C->GetActorLocation(), NPC_Ponto(NPC_ENTRADA_X, NPC_PORTA_DENTRO_Z)) < FMath::Square(220.f))
			{
				C->bCumprimentado = true;
				UltimoCumprimento = Agora;
				A->Falar(Saudacao() + TEXT("! Fique a vontade."), 2.5f);
				A->Gesto(EGesto::Acenar, 1.2f);
				A->OlharCabeca(C->GetActorLocation() + FVector(0.f, 0.f, 150.f), 2.5f);
				C->OlharCabeca(A->GetActorLocation() + FVector(0.f, 0.f, 150.f), 1.5f);
				if (FMath::FRand() < 0.5f) C->Falar(Saudacao() + TEXT("!"), 1.5f);
				break;
			}
		Ocioso += Dt;
		if (!bFila && Ocioso > NPC_OCIOSO_TAREFA && LojaAberta()) EscolherTarefa(A);
		break;
	}
	case ETarefaAjudante::Voltando:
		if (A->Parado())
		{
			Tarefa = ETarefaAjudante::Caixa;
			Ocioso = FMath::Min(Ocioso, 0.f);
			A->Olhar(A->GetActorLocation() + FVector(100.f, 0.f, 0.f));
		}
		break;
	case ETarefaAjudante::Atender:
	{
		ACliente* C = Servindo.Get();
		if (!IsValid(C) || C->Estado != EEstadoCliente::NaFila || C->PosFila != 0)
		{
			Servindo = nullptr;
			Tarefa = ETarefaAjudante::Caixa;
			break;
		}
		PassoAtender(A, C);
		break;
	}
	case ETarefaAjudante::ColarPostIt:
		if (Passo == 0 && A->Parado())
		{
			A->Olhar(A->GetActorLocation() - FVector(100.f, 0.f, 0.f));   // quadro na parede do fundo
			A->Gesto(EGesto::Alcancar, 1.2f);
			Passo = 1;
			TempoPasso = 0.f;
		}
		else if (Passo == 1 && TempoPasso > 1.2f)
		{
			if (M->Buques && M->Buques->PedidoExiste(PedidoAjudante)) M->Buques->ColarPostIt(PedidoAjudante);
			PedidoAjudante = INDEX_NONE;
			VoltarAoCaixa(A, false);
		}
		break;
	case ETarefaAjudante::BuscarBuque:
	{
		ACliente* C = Servindo.Get();
		const bool bClienteOk = IsValid(C) && C->Estado == EEstadoCliente::NaFila && C->PosFila == 0 && C->PedidoBuque == PedidoAjudante;
		if (!bClienteOk)
		{
			// O cliente desistiu ou o jogador entregou: o buque fica na prateleira.
			Servindo = nullptr;
			PedidoAjudante = INDEX_NONE;
			VoltarAoCaixa(A, false);
			break;
		}
		if (Passo == 0 && A->Parado())
		{
			A->Olhar(A->GetActorLocation() + FVector(0.f, 100.f, 0.f));   // prateleira na parede direita
			A->Gesto(EGesto::Alcancar, 1.f);
			Passo = 1;
			TempoPasso = 0.f;
		}
		else if (Passo == 1 && TempoPasso > 1.f)
		{
			if (const FPedidoBuque* P = M->Buques ? M->Buques->Pedido(PedidoAjudante) : nullptr) A->SegurarBuque(P->CorPapel, P->CoresFlores);
			A->Ir(Rota(A->GetActorLocation(), PosCaixa(), true));
			Passo = 2;
		}
		else if (Passo == 2 && A->Parado())
		{
			A->Olhar(C->GetActorLocation());
			A->Gesto(EGesto::Entregar, 1.f);
			A->Falar(TEXT("Aqui esta! Espero que goste."), 2.f);
			Passo = 3;
			TempoPasso = 0.f;
		}
		else if (Passo == 3 && TempoPasso > 1.f)
		{
			A->Soltar();
			if (!EntregarBuque(C, true))
			{
				C->Falar(TEXT("Hmm, cade o meu buque?"), 2.5f);
				EsperarBuque(C);
			}
			Servindo = nullptr;
			PedidoAjudante = INDEX_NONE;
			Tarefa = ETarefaAjudante::Caixa;
			Ocioso = 0.f;
		}
		break;
	}
	case ETarefaAjudante::Regar:
	case ETarefaAjudante::Arrumar:
	case ETarefaAjudante::Geladeira:
		if (bFila && Passo < 2)
		{
			VoltarAoCaixa(A, true);
			break;
		}
		if (Passo == 0 && A->Parado())
		{
			A->Olhar(AlvoOlhar);
			A->OlharCabeca(AlvoOlhar, 4.f);
			A->Gesto(Tarefa == ETarefaAjudante::Regar ? EGesto::Regar : (Tarefa == ETarefaAjudante::Geladeira ? EGesto::Agachar : EGesto::Alcancar), 2.6f);
			Passo = 1;
			TempoPasso = 0.f;
		}
		else if (Passo == 1 && TempoPasso > 2.6f)
		{
			if (Tarefa == ETarefaAjudante::Regar) M->RegarModulo(AlvoModulo, false);
			A->Gesto(Tarefa == ETarefaAjudante::Arrumar ? EGesto::Agachar : EGesto::Alcancar, 2.f);
			Passo = 2;
			TempoPasso = 0.f;
		}
		else if (Passo == 2 && TempoPasso > 2.f) VoltarAoCaixa(A, false);
		break;
	case ETarefaAjudante::Varrer:
		if (bFila)
		{
			VoltarAoCaixa(A, true);
			break;
		}
		if (A->Parado())
		{
			Passo++;
			if (PontosVarrer.IsValidIndex(Passo)) A->Ir(Rota(A->GetActorLocation(), PontosVarrer[Passo], true));
			else VoltarAoCaixa(A, false);
		}
		break;
	default:
		break;
	}
}
