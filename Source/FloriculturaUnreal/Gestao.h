#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GestaoSalvo.h"
#include "Gestao.generated.h"

class AMundoFlor;

/** Flor de corte perto de vencer (aba Estoque do mural). */
struct FVencendo
{
	int32 Item = INDEX_NONE;     // indice no CatalogoBuque
	int32 Qtd = 0;               // hastes do lote mais velho
	int32 Dias = 0;              // dias ate comecar a perder (0 = ja perdendo)
	float Frescor = 1.f;         // 1 fresca .. 0 vencida
};

/**
 * Gestao da floricultura (agente GESTAO): livro caixa por categoria e por dia, desperdicios (flores de corte que
 * vencem, plantas mortas ou passadas, vasos, agua e luz gastas a toa), consumo de agua (litros) e de energia (kWh das
 * cargas reais da loja, deposito, camara fria, estufas e bomba) e a validade das flores de corte na camara fria.
 * So registra: o saldo continua no AMundoFlor (Pagar/Receber). Contrato em /home/claude/ue/API_GESTAO.md.
 */
UCLASS()
class FLORICULTURAUNREAL_API UGestao : public UObject
{
	GENERATED_BODY()

public:
	void Iniciar(AMundoFlor* Mundo);

	// ---------- registrar ----------
	/** A proxima saida (Pagar) ou entrada (Receber) vai para Cat; se Parte > 0, Parte dela vai para CatParte. */
	void ProximoComo(ECatFin Cat, ECatFin CatParte = ECatFin::Outros, float Parte = 0.f);
	void CancelarProximo() { bProximo = false; }
	/** Ganchos do AMundoFlor (MundoJogo.cpp): Pagar deu certo / Receber. */
	void AoPagar(float Valor, const FString& Motivo);
	void AoReceber(float Valor, const FString& Motivo);
	/** Receita bruta e os descontos (imposto e taxa do cartao, vao para Impostos). Nao mexe no saldo. */
	void Receita(ECatFin Cat, float Bruto, float Descontos);
	void Gasto(ECatFin Cat, float Valor);
	void Desperdicio(EDesp Tipo, float Quantidade, float ValorReais);

	// ---------- ganchos da simulacao (MundoJogo.cpp) ----------
	void AoMinuto();                          // energia do minuto; de hora em hora: validade, plantas passadas
	void AoPulsoIrrigacao();                  // antes do pulso mudar a agua dos vasos
	void AoRegarVaso(int32 VasoId);           // antes do regador mudar a agua do vaso
	/** Rega por gotejo (IrrigacaoManual.cpp): Litros gastos no total, dos quais LitrosDesp escorreram (gotejador sem vaso, vaso morto ou ja cheio). Mesma tarifa. */
	void AoGotejar(float Litros, float LitrosDesp);
	void AoMorrer(int32 VasoId);              // a planta acabou de morrer
	void AoDescartarVaso(int32 VasoId);       // planta morta jogada fora (antes de liberar o vaso)
	/** Custo do dia aberto (cobrado pelo AMundoFlor no fechamento). */
	float CustoAguaDia() const;
	float CustoLuzDia() const;
	/** Fecha o dia (depois de cobrar agua, luz, diaria e aluguel) e abre o seguinte. */
	void FecharDia();

	// ---------- consultas ----------
	const FDiaGestao& Hoje() const { return Dias.Last(); }
	const FDiaGestao* DiaAtras(int32 N) const { return Dias.IsValidIndex(Dias.Num() - 1 - N) ? &Dias[Dias.Num() - 1 - N] : nullptr; }
	int32 NumDias() const { return Dias.Num(); }
	FDiaGestao SomaDias(int32 N, int32 Pular = 0) const;
	const FDiaGestao& Acumulado() const { return Total; }
	static float Entradas(const FDiaGestao& D);
	static float Saidas(const FDiaGestao& D);
	static float Lucro(const FDiaGestao& D) { return Entradas(D) - Saidas(D); }
	static bool EhReceita(ECatFin C) { return C <= ECatFin::Atacado || C == ECatFin::Acessorios; }
	static const TCHAR* NomeCat(ECatFin C);
	static FLinearColor CorCat(ECatFin C);
	static const TCHAR* NomeDesp(EDesp D);
	static const TCHAR* UnidadeDesp(EDesp D);
	static float TarifaKWh();
	static float TarifaM3();
	float PotenciaAgoraW() const { return PotenciaW; }
	float LitrosAgora() const { return VazaoLh; }
	int32 Alertas(TArray<FString>* Lista = nullptr) const;
	void ItensVencendo(TArray<FVencendo>& Saida) const;
	/** Dias ate o lote mais velho do item comecar a murchar (99: sem estoque ou nao perecivel). */
	int32 DiasRestantes(const FString& ItemId) const;
	/** Frescor do lote mais velho: 1 fresco .. 0 vencido (1 sem estoque ou nao perecivel). */
	float Frescor(const FString& ItemId) const;
	/** Vasos agora: prontos para vender na estufa, na vitrine, com sede e mortos (aba Estoque do mural). */
	void ContarPlantas(int32& Prontas, int32& NaVitrine, int32& ComSede, int32& Mortas) const;
	/** Confere os lotes da camara fria com o estoque real (o mural chama ao abrir). */
	void Sincronizar();

	// ---------- save ----------
	void SalvarEm(FGestaoSalva& S) const;
	void CarregarDe(const FGestaoSalva& S);

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;

	TArray<FDiaGestao> Dias;
	FDiaGestao Total;
	TArray<FLoteCorte> Lotes;
	bool bProximo = false;
	ECatFin Proximo = ECatFin::Outros;
	ECatFin ProximoParte = ECatFin::Outros;
	float ParteProximo = 0.f;
	float PotenciaW = 0.f;
	float VazaoLh = 0.f;
	float FracaoDespPulso = 0.f;              // parte da agua do pulso atual que escorre a toa (para a bomba)
	TArray<int32> VivasPorEstufa;             // plantas vivas em cada EstufasInfo (atualizado de hora em hora)

	static void Zerar(FDiaGestao& D, int32 Dia);
	static void Somar(FDiaGestao& A, const FDiaGestao& B);
	void Somar(ECatFin Cat, float Valor);
	ECatFin Classificar(const FString& Motivo, bool bEntrada) const;
	void AoHora();
	void ContarVivas();
	void Envelhecer();
	void PlantasPassadas();
	int32 EstufaDoModulo(int32 Modulo) const;
};
