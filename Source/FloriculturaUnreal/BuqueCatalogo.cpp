// Catalogo do material de buques. Precos de referencia de atacado de flores no Brasil (haste, folha ou laco).
#include "BuqueCatalogo.h"

const TArray<FItemBuque>& CatalogoBuque()
{
	static const TArray<FItemBuque> Lista = {
		// ---- flores de corte ----
		{ TEXT("rosa_vermelha"), TEXT("Rosa vermelha"), ECatBuque::Flor, TEXT("rosa"), TEXT("#b5122b"), 3.5f, 20, 9.f, true },
		{ TEXT("rosa_branca"), TEXT("Rosa branca"), ECatBuque::Flor, TEXT("rosa"), TEXT("#f6f1e7"), 3.5f, 20, 9.f, true },
		{ TEXT("rosa_rosa"), TEXT("Rosa cor-de-rosa"), ECatBuque::Flor, TEXT("rosa"), TEXT("#f19bb5"), 3.5f, 20, 9.f, true },
		{ TEXT("rosa_amarela"), TEXT("Rosa amarela"), ECatBuque::Flor, TEXT("rosa"), TEXT("#f6cf3a"), 3.5f, 20, 9.f, true },
		{ TEXT("girassol"), TEXT("Girassol"), ECatBuque::Flor, TEXT("girassol"), TEXT("#f5b816"), 4.5f, 10, 11.f, true },
		{ TEXT("gerbera_laranja"), TEXT("Gerbera laranja"), ECatBuque::Flor, TEXT("gerbera"), TEXT("#ff6a2b"), 2.5f, 10, 6.f, true },
		{ TEXT("gerbera_rosa"), TEXT("Gerbera rosa"), ECatBuque::Flor, TEXT("gerbera"), TEXT("#f2618f"), 2.5f, 10, 6.f, true },
		{ TEXT("lirio_branco"), TEXT("Lirio branco"), ECatBuque::Flor, TEXT("lirio"), TEXT("#fbf7ef"), 8.f, 10, 18.f, true },
		{ TEXT("lisianthus_roxo"), TEXT("Lisianthus roxo"), ECatBuque::Flor, TEXT("lisianthus"), TEXT("#7b4fb3"), 4.f, 10, 9.f, true },
		{ TEXT("lisianthus_branco"), TEXT("Lisianthus branco"), ECatBuque::Flor, TEXT("lisianthus"), TEXT("#f3eef7"), 4.f, 10, 9.f, true },
		{ TEXT("alstroemeria"), TEXT("Alstroemeria"), ECatBuque::Flor, TEXT("alstroemeria"), TEXT("#f28c28"), 2.5f, 10, 6.f, true },
		{ TEXT("tulipa_vermelha"), TEXT("Tulipa vermelha"), ECatBuque::Flor, TEXT("tulipa"), TEXT("#e8344a"), 9.f, 10, 20.f, true },
		{ TEXT("crisantemo_branco"), TEXT("Crisantemo branco"), ECatBuque::Flor, TEXT("crisantemo"), TEXT("#f5f0e6"), 2.f, 10, 5.f, true },
		{ TEXT("cravo_vermelho"), TEXT("Cravo vermelho"), ECatBuque::Flor, TEXT("cravo"), TEXT("#d6204e"), 2.f, 20, 5.f, true },
		// ---- folhagens e enchimento ----
		{ TEXT("eucalipto"), TEXT("Eucalipto baby blue"), ECatBuque::Folhagem, TEXT("eucalipto"), TEXT("#8fae9f"), 1.5f, 10, 3.f, true },
		{ TEXT("gipsofila"), TEXT("Gipsofila"), ECatBuque::Folhagem, TEXT("gipsofila"), TEXT("#fbfbf6"), 3.f, 5, 6.f, true },
		{ TEXT("aspargo"), TEXT("Aspargo plumoso"), ECatBuque::Folhagem, TEXT("aspargo"), TEXT("#4f8a3a"), 1.f, 10, 2.f, true },
		{ TEXT("ruscus"), TEXT("Ruscus"), ECatBuque::Folhagem, TEXT("ruscus"), TEXT("#2f6a2a"), 1.f, 10, 2.f, true },
		{ TEXT("solidago"), TEXT("Tango (solidago)"), ECatBuque::Folhagem, TEXT("solidago"), TEXT("#e8c62f"), 1.5f, 10, 3.f, true },
		// ---- embrulho ----
		{ TEXT("papel_kraft"), TEXT("Papel kraft"), ECatBuque::Embrulho, TEXT("papel"), TEXT("#c79a66"), 1.f, 20, 4.f, false },
		{ TEXT("papel_seda_branco"), TEXT("Papel de seda branco"), ECatBuque::Embrulho, TEXT("papel"), TEXT("#f7f5ef"), 0.5f, 20, 3.f, false },
		{ TEXT("papel_coreano_rosa"), TEXT("Papel coreano rosa"), ECatBuque::Embrulho, TEXT("papel"), TEXT("#f4c4cf"), 2.f, 20, 7.f, false },
		{ TEXT("papel_coreano_preto"), TEXT("Papel coreano preto"), ECatBuque::Embrulho, TEXT("papel"), TEXT("#2a2a2a"), 2.f, 20, 7.f, false },
		{ TEXT("celofane"), TEXT("Celofane transparente"), ECatBuque::Embrulho, TEXT("papel"), TEXT("#e8f4f8"), 1.f, 20, 3.f, false },
		// ---- fitas (um laco) ----
		{ TEXT("fita_cetim_vermelha"), TEXT("Fita de cetim vermelha"), ECatBuque::Fita, TEXT("fita"), TEXT("#c4161c"), 0.8f, 20, 3.f, false },
		{ TEXT("fita_cetim_branca"), TEXT("Fita de cetim branca"), ECatBuque::Fita, TEXT("fita"), TEXT("#fbf8f1"), 0.8f, 20, 3.f, false },
		{ TEXT("fita_cetim_rosa"), TEXT("Fita de cetim rosa"), ECatBuque::Fita, TEXT("fita"), TEXT("#f19bb5"), 0.8f, 20, 3.f, false },
		{ TEXT("fita_juta"), TEXT("Fita de juta"), ECatBuque::Fita, TEXT("fita"), TEXT("#b8925f"), 0.6f, 20, 2.f, false },
	};
	return Lista;
}

int32 IndiceItemBuque(const FString& Id)
{
	const TArray<FItemBuque>& L = CatalogoBuque();
	for (int32 i = 0; i < L.Num(); i++)
		if (Id == L[i].Id) return i;
	return INDEX_NONE;
}
