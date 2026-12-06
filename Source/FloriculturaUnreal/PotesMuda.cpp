// Vaso cheio das mudas (agente IRRIGACAO MANUAL, correcao do print "estufa_regar_fileira"): a malha de cada planta
// traz o proprio vaso (parte "vaso_*" do gerador) e o AMundoFlor escala a instancia inteira pelo estagio
// (EscalaEstagio: 0,3 na muda). Assim o vaso de uma muda ficava com 4-5 cm (pote 15 a 30%), escondido na grade da
// bancada: de longe as mudas pareciam soltas no tampo, sem vaso. Aqui o vaso de verdade fica do tamanho certo
// (cilindro na cor do vaso da especie + disco de terra) e a planta pequena sobe ate a terra dele (TransformDoSlot):
// o vasinho encolhido da malha fica escondido dentro do vaso cheio. Planta adulta (escala 1) nao muda nada.
// Membros do AMundoFlor declarados em MundoFlor.h; chamados por AtualizarVisual e LiberarVaso (MundoJogo.cpp).
#include "PotesMuda.h"
#include "MundoFlor.h"
#include "FlorEspecies.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace
{
	struct FPoteTabela
	{
		const TCHAR* Id;
		float Diam, Alt;
		uint8 Cor;
	};
	// Medido nas malhas importadas (FloriculturaUnreal/Importar/plantas/<id>_a.glb, primeira parte = vaso).
	const FPoteTabela POTE_TABELA[] = {
		{ TEXT("rosa"), 0.173f, 0.145f, 0 },
		{ TEXT("gerbera"), 0.173f, 0.145f, 0 },
		{ TEXT("crisantemo"), 0.153f, 0.128f, 0 },
		{ TEXT("orquidea"), 0.170f, 0.153f, 1 },
		{ TEXT("kalanchoe"), 0.153f, 0.128f, 0 },
		{ TEXT("samambaia_media"), 0.173f, 0.145f, 0 },
		{ TEXT("violeta"), 0.117f, 0.097f, 2 },
		{ TEXT("girassol"), 0.214f, 0.178f, 0 },
		{ TEXT("samambaia"), 0.309f, 0.135f, 3 },
		{ TEXT("renda_portuguesa"), 0.309f, 0.135f, 3 },
		{ TEXT("hera"), 0.153f, 0.128f, 0 },
		{ TEXT("fucsia"), 0.159f, 0.132f, 2 },
		{ TEXT("anturio"), 0.170f, 0.153f, 1 },
		{ TEXT("begonia"), 0.153f, 0.128f, 0 },
		{ TEXT("suculenta"), 0.117f, 0.097f, 2 },
	};

	// Materiais das malhas (init_unreal.py) e o plano B em cor linear (os mesmos valores).
	const TCHAR* const POTE_MATERIAIS[] = { TEXT("MI_Vaso_Preto"), TEXT("MI_Vaso_Branco"), TEXT("MI_Vaso_Terracota"), TEXT("MI_Vaso_Cuia") };
	const FLinearColor POTE_CORES[] = { FLinearColor(0.012f, 0.012f, 0.012f), FLinearColor(0.86f, 0.85f, 0.82f),
		FLinearColor(0.45f, 0.16f, 0.07f), FLinearColor(0.3f, 0.2f, 0.12f) };
	constexpr int32 POTE_N_CORES = static_cast<int32>(UE_ARRAY_COUNT(POTE_MATERIAIS));
	const FLinearColor POTE_TERRA_COR(0.08f, 0.05f, 0.03f);

	constexpr float POTE_ESCALA_CHEIA = 0.999f;    // a partir daqui a planta ja e adulta: sem vaso extra
	constexpr float POTE_CORPO_LARG = 0.97f;       // cilindro um pouco mais fino que a boca (o vaso real afunila)
	constexpr float POTE_CORPO_ALT = 0.93f;        // borda do cilindro um pouco acima da terra
	constexpr float POTE_TERRA_LARG = 0.9f;
	constexpr float POTE_TERRA_ESP = 0.006f;       // m: disco de terra
	constexpr float POTE_TERRA_BAIXO = 0.004f;     // m: a terra do vaso cheio fica logo abaixo da terra da muda
	const FTransform POTE_ESCONDIDO(FRotator::ZeroRotator, FVector(0.f, 0.f, -5000.f), FVector(0.001f));
}

FFlorPote FlorPoteDaEspecie(int32 Esp)
{
	// Cache por indice (a tabela e pequena, mas AtualizarVisual roda milhares de vezes por hora de jogo).
	static TArray<FFlorPote> Cache;
	const TArray<FEspecieFlor>& Cat = CatalogoEspecies();
	if (Cache.Num() != Cat.Num())
	{
		Cache.SetNum(Cat.Num());
		for (int32 i = 0; i < Cat.Num(); i++)
		{
			Cache[i] = FFlorPote();
			for (const FPoteTabela& T : POTE_TABELA)
				if (FCString::Strcmp(T.Id, Cat[i].Id) == 0)
				{
					Cache[i].Diam = T.Diam;
					Cache[i].Alt = T.Alt;
					Cache[i].Cor = T.Cor;
					break;
				}
		}
	}
	return Cache.IsValidIndex(Esp) ? Cache[Esp] : FFlorPote();
}

float AMundoFlor::AlturaMuda(const FVaso& V) const
{
	// Planta menor que adulta num lugar (bancada, vitrine): sobe ate a terra do vaso cheio. A terra da malha fica a
	// FLOR_POTE_TERRA * Alt * escala; a do vaso cheio a FLOR_POTE_TERRA * Alt * escala do lugar.
	if (!Slots.IsValidIndex(V.Slot) || (V.Onde != EOndeVaso::Bancada && V.Onde != EOndeVaso::Vitrine)) return 0.f;
	const float Est = EscalaEstagio(V);
	if (Est >= POTE_ESCALA_CHEIA) return 0.f;
	return FlorPoteDaEspecie(V.Esp).Alt * 100.f * FLOR_POTE_TERRA * Slots[V.Slot].Escala * (1.f - Est);
}

void AMundoFlor::AtualizarPote(int32 Id)
{
	if (!Vasos.IsValidIndex(Id)) return;
	while (PoteCorpo.Num() <= Id)
	{
		PoteCorpo.Add(INDEX_NONE);
		PoteTerra.Add(INDEX_NONE);
		PoteCor.Add(0);
	}
	const FVaso& V = Vasos[Id];
	const FFlorPote P = FlorPoteDaEspecie(V.Esp);
	const uint8 CorPote = static_cast<uint8>(FMath::Clamp(static_cast<int32>(P.Cor), 0, POTE_N_CORES - 1));
	const bool bMostrar = V.Grupo && V.Inst != INDEX_NONE && AlturaMuda(V) > 0.f;

	// Grupos do kit (um por cor + a terra), achados uma vez: sem colisao e sem sombra (o vaso e baixo, a planta ja faz sombra).
	if (GruposPote.Num() != POTE_N_CORES + 1)
	{
		GruposPote.Reset();
		for (int32 c = 0; c <= POTE_N_CORES; c++)
		{
			const bool bTerra = c == POTE_N_CORES;
			UMaterialInterface* Mat = MaterialPorNome(bTerra ? FString(TEXT("MI_Terra")) : FString(POTE_MATERIAIS[c]));
			if (!Mat) Mat = bTerra ? CorL(POTE_TERRA_COR, 0.95f) : CorL(POTE_CORES[c], 0.55f);
			GruposPote.Add(Grupo(MalhaBasica(1), Mat, FString::Printf(TEXT("pote-muda-%d"), c), false, false, true));
		}
	}
	UInstancedStaticMeshComponent* GTerra = GruposPote[POTE_N_CORES];

	// Sem vaso extra (adulta, fora do lugar, liberada) ou cor trocada (o id foi reaproveitado por outra especie): solta.
	if (PoteCorpo[Id] != INDEX_NONE && (!bMostrar || PoteCor[Id] != CorPote))
	{
		UInstancedStaticMeshComponent* GVelho = GruposPote[FMath::Min(static_cast<int32>(PoteCor[Id]), POTE_N_CORES - 1)];
		GVelho->UpdateInstanceTransform(PoteCorpo[Id], POTE_ESCONDIDO, false, false, true);
		InstLivres.FindOrAdd(GVelho).Add(PoteCorpo[Id]);
		GVelho->MarkRenderStateDirty();
		if (PoteTerra[Id] != INDEX_NONE)
		{
			GTerra->UpdateInstanceTransform(PoteTerra[Id], POTE_ESCONDIDO, false, false, true);
			InstLivres.FindOrAdd(GTerra).Add(PoteTerra[Id]);
			GTerra->MarkRenderStateDirty();
		}
		PoteCorpo[Id] = INDEX_NONE;
		PoteTerra[Id] = INDEX_NONE;
	}
	if (!bMostrar) return;

	const FSlot& S = Slots[V.Slot];
	const float Esc = S.Escala;
	const FVector Base = S.Pos;
	const FTransform TCorpo(FRotator(0.f, S.Yaw, 0.f), Base + FVector(0.f, 0.f, P.Alt * POTE_CORPO_ALT * 50.f * Esc),
		FVector(P.Diam * POTE_CORPO_LARG * Esc, P.Diam * POTE_CORPO_LARG * Esc, P.Alt * POTE_CORPO_ALT * Esc));
	const FTransform TTerra(FRotator::ZeroRotator, Base + FVector(0.f, 0.f, (P.Alt * FLOR_POTE_TERRA - POTE_TERRA_BAIXO) * 100.f * Esc),
		FVector(P.Diam * POTE_TERRA_LARG * Esc, P.Diam * POTE_TERRA_LARG * Esc, POTE_TERRA_ESP));
	UInstancedStaticMeshComponent* GCorpo = GruposPote[CorPote];
	auto Colocar = [this](UInstancedStaticMeshComponent* G, int32& Inst, const FTransform& T)
	{
		if (Inst == INDEX_NONE)
		{
			TArray<int32>* Livres = InstLivres.Find(G);
			if (Livres && Livres->Num() > 0) Inst = Livres->Pop();
			else
			{
				Inst = G->AddInstance(T);
				G->MarkRenderStateDirty();
				return;
			}
		}
		G->UpdateInstanceTransform(Inst, T, false, false, true);
		G->MarkRenderStateDirty();
	};
	Colocar(GCorpo, PoteCorpo[Id], TCorpo);
	Colocar(GTerra, PoteTerra[Id], TTerra);
	PoteCor[Id] = CorPote;
}
