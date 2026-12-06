// Irrigacao por estufa (agente ESTUFAS-PAINEL): cada estufa liga/desliga a propria irrigacao automatica.
// Membros do AMundoFlor declarados em MundoFlor.h; o pulso (MundoJogo.cpp, PulsoIrrigacao) so rega os lugares das
// estufas ligadas (SlotIrrigado), a Gestao so conta a agua delas (ModuloIrrigado) e a Agua so faz jorrar os bicos
// delas (BicoIrrigando). O estado vai no save (UFlorSave::IrrigacaoEstufas; vazio = save antigo, todas ligadas).
#include "MundoFlor.h"
#include "FlorUI.h"

namespace
{
	constexpr float PEST_IRR_MARGEM = 0.5f;   // m de folga em volta da estufa para achar modulos e bicos
}

int32 AMundoFlor::EstufaEm(const FVector& PosCm) const
{
	// cm da Unreal -> metros Unity (x = Y/100, z = X/100), como em U().
	const float PX = static_cast<float>(PosCm.Y) / 100.f, PZ = static_cast<float>(PosCm.X) / 100.f;
	for (int32 e = 0; e < EstufasInfo.Num(); e++)
	{
		const FEstufaInfo& Info = EstufasInfo[e];
		if (PX >= Info.MinX - PEST_IRR_MARGEM && PX <= Info.MaxX + PEST_IRR_MARGEM
			&& PZ <= Info.FrenteZ + PEST_IRR_MARGEM && PZ >= Info.FrenteZ - Info.Comprimento - PEST_IRR_MARGEM)
			return e;
	}
	return INDEX_NONE;
}

int32 AMundoFlor::EstufaDeModulo(int32 Modulo) const
{
	if (CacheModulosN != Modulos.Num() || CacheEstufasModN != EstufasInfo.Num())
	{
		CacheModulosN = Modulos.Num();
		CacheEstufasModN = EstufasInfo.Num();
		CacheEstufaModulo.SetNum(CacheModulosN);
		for (int32 m = 0; m < CacheModulosN; m++)
			CacheEstufaModulo[m] = Modulos[m].bVitrine ? INDEX_NONE : EstufaEm(Modulos[m].Centro);
	}
	return CacheEstufaModulo.IsValidIndex(Modulo) ? CacheEstufaModulo[Modulo] : INDEX_NONE;
}

bool AMundoFlor::IrrigacaoEstufa(int32 Estufa) const
{
	return !IrrigEstufa.IsValidIndex(Estufa) || IrrigEstufa[Estufa];
}

int32 AMundoFlor::EstufasIrrigadas() const
{
	int32 Ligadas = 0;
	for (int32 e = 0; e < EstufasInfo.Num(); e++)
		if (IrrigacaoEstufa(e)) Ligadas++;
	return Ligadas;
}

bool AMundoFlor::ModuloIrrigado(const FModulo& Mod) const
{
	if (Mod.bVitrine) return false;
	const int32 Est = EstufaEm(Mod.Centro);
	return Est == INDEX_NONE || IrrigacaoEstufa(Est);
}

bool AMundoFlor::SlotIrrigado(int32 Slot) const
{
	if (!Slots.IsValidIndex(Slot)) return false;
	const int32 Est = EstufaDeModulo(Slots[Slot].Modulo);
	return Est == INDEX_NONE || IrrigacaoEstufa(Est);
}

bool AMundoFlor::BicoIrrigando(int32 Bico) const
{
	if (CacheBicosN != Bicos.Num() || CacheEstufasBicoN != EstufasInfo.Num())
	{
		CacheBicosN = Bicos.Num();
		CacheEstufasBicoN = EstufasInfo.Num();
		CacheEstufaBico.SetNum(CacheBicosN);
		for (int32 b = 0; b < CacheBicosN; b++) CacheEstufaBico[b] = EstufaEm(Bicos[b]);
	}
	if (!CacheEstufaBico.IsValidIndex(Bico)) return true;
	const int32 Est = CacheEstufaBico[Bico];
	return Est == INDEX_NONE || IrrigacaoEstufa(Est);
}

void AMundoFlor::SincronizarIrrigacao()
{
	// bIrrigacaoAuto (HUD, save antigo) passa a ser "alguma estufa com a irrigacao ligada".
	bIrrigacaoAuto = AlgumaIrrigacaoLigada();
}

void AMundoFlor::DefinirIrrigacaoEstufa(int32 Estufa, bool bLigada, bool bAvisar)
{
	if (!EstufasInfo.IsValidIndex(Estufa)) return;
	while (IrrigEstufa.Num() < EstufasInfo.Num()) IrrigEstufa.Add(true);
	IrrigEstufa[Estufa] = bLigada;
	SincronizarIrrigacao();
	if (bAvisar)
		Avisar(FlorUI::Aviso(bLigada ? EFlorIcone::Gota : EFlorIcone::Regador, FString::Printf(TEXT("%s: irrigacao %s"),
			*EstufasInfo[Estufa].Nome, bLigada ? TEXT("LIGADA (7h, 11h, 15h)") : TEXT("DESLIGADA"))));
}

void AMundoFlor::DefinirIrrigacaoGeral(bool bLigada, bool bAvisar)
{
	IrrigEstufa.Init(bLigada, EstufasInfo.Num());
	SincronizarIrrigacao();
	if (bAvisar)
		Avisar(bLigada ? FlorUI::Aviso(EFlorIcone::Gota, TEXT("Irrigacao LIGADA em todas as estufas (7h, 11h, 15h)"))
			: FlorUI::Aviso(EFlorIcone::Regador, TEXT("Irrigacao DESLIGADA em todas as estufas: regue com R")));
}
