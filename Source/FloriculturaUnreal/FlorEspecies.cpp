// Etapa 7: catalogo das especies de flores.
#include "FlorEspecies.h"

const TArray<FEspecieFlor>& CatalogoEspecies()
{
	// Ciclo em dias reais, agua minima e maxima, preco da muda e do vaso pronto, dias florida, folhagem.
	static const TArray<FEspecieFlor> Lista = {
		{ TEXT("rosa"), TEXT("Rosa"), 60.f, 0.35f, 0.85f, 6.f, 40.f, 7.f, false },
		{ TEXT("gerbera"), TEXT("Gerbera"), 90.f, 0.35f, 0.85f, 4.f, 27.f, 7.f, false },
		{ TEXT("crisantemo"), TEXT("Crisantemo"), 80.f, 0.35f, 0.9f, 4.f, 30.f, 8.f, false },
		{ TEXT("orquidea"), TEXT("Orquidea"), 180.f, 0.25f, 0.7f, 20.f, 90.f, 20.f, false },
		{ TEXT("kalanchoe"), TEXT("Kalanchoe"), 100.f, 0.2f, 0.7f, 3.f, 21.f, 20.f, false },
		{ TEXT("samambaia_media"), TEXT("Samambaia media"), 100.f, 0.5f, 1.f, 4.f, 26.f, 999.f, true },
		{ TEXT("violeta"), TEXT("Violeta"), 90.f, 0.35f, 0.75f, 3.f, 17.f, 25.f, false },
		{ TEXT("girassol"), TEXT("Girassol"), 53.f, 0.35f, 0.9f, 3.f, 24.f, 5.f, false },
		{ TEXT("samambaia"), TEXT("Samambaia grande"), 150.f, 0.5f, 1.f, 6.f, 48.f, 999.f, true },
		{ TEXT("renda_portuguesa"), TEXT("Renda portuguesa"), 120.f, 0.5f, 1.f, 5.f, 34.f, 999.f, true },
		{ TEXT("hera"), TEXT("Hera"), 90.f, 0.35f, 0.75f, 3.f, 20.f, 999.f, true },
		{ TEXT("fucsia"), TEXT("Fucsia"), 110.f, 0.45f, 0.8f, 5.f, 30.f, 20.f, false },
		{ TEXT("anturio"), TEXT("Anturio"), 180.f, 0.35f, 0.8f, 10.f, 60.f, 30.f, false },
		{ TEXT("begonia"), TEXT("Begonia"), 80.f, 0.35f, 0.8f, 3.f, 18.f, 25.f, false },
		{ TEXT("suculenta"), TEXT("Suculentas"), 90.f, 0.1f, 0.5f, 2.f, 15.f, 999.f, true },
	};
	return Lista;
}
