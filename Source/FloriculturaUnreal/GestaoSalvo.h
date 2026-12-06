#pragma once

#include "CoreMinimal.h"
#include "GestaoSalvo.generated.h"

/** Categorias do livro caixa: 4 receitas e depois os gastos. Acrescente novas so antes de Num (o save guarda o indice). */
enum class ECatFin : uint8
{
	VendaVasos, Buques, Macos, Atacado,
	Encomendas, Mudas, Agua, Energia, Salario, Frete, Construcao, Aluguel, Impostos, Outros,
	Acessorios,   // receita (agente PRECOS): regadores, adubo, cartoes, sacolas... vendidos junto (UGestao::EhReceita)
	Num
};

/** Tipos de desperdicio mostrados no mural (quantidade em hastes, plantas, vasos, litros e kWh). */
enum class EDesp : uint8 { Flores, Plantas, Vasos, Agua, Luz, Num };

/**
 * Um dia do livro caixa (agente GESTAO, Gestao.h): valores por categoria financeira (ECatFin, R$ sempre positivo),
 * desperdicios por tipo (EDesp: quantidade e R$) e consumo de agua (litros) e luz (kWh).
 */
USTRUCT()
struct FDiaGestao
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Dia = 1;
	UPROPERTY()
	TArray<float> Cat;           // R$ por ECatFin (indice = enum)
	UPROPERTY()
	TArray<float> DQtd;          // quantidade por EDesp (hastes, plantas, vasos, litros, kWh)
	UPROPERTY()
	TArray<float> DReais;        // R$ perdidos por EDesp
	UPROPERTY()
	float Litros = 0.f;          // agua gasta no dia (irrigacao + regador)
	UPROPERTY()
	float LitrosDesp = 0.f;      // parte que escorreu a toa
	UPROPERTY()
	float KWh = 0.f;             // energia gasta no dia
	UPROPERTY()
	float KWhDesp = 0.f;         // parte gasta a toa
	UPROPERTY()
	int32 Clientes = 0;          // vendas no dia (vaso, maco, buque)

	float Valor(ECatFin C) const { const int32 I = static_cast<int32>(C); return Cat.IsValidIndex(I) ? Cat[I] : 0.f; }
	float DespQtd(EDesp D) const { const int32 I = static_cast<int32>(D); return DQtd.IsValidIndex(I) ? DQtd[I] : 0.f; }
	float DespValor(EDesp D) const { const int32 I = static_cast<int32>(D); return DReais.IsValidIndex(I) ? DReais[I] : 0.f; }
};

/** Lote de flor ou folhagem de corte na camara fria: quantas hastes entraram juntas e quando (validade FIFO). */
USTRUCT()
struct FLoteCorte
{
	GENERATED_BODY()

	UPROPERTY()
	FString Item;                // Id do CatalogoBuque
	UPROPERTY()
	int32 Qtd = 0;               // hastes que ainda restam do lote
	UPROPERTY()
	int32 Inicial = 0;           // hastes quando entrou (base da perda gradual)
	UPROPERTY()
	int32 Entrada = 0;           // minuto absoluto de jogo da entrada
};

/** Tudo o que a gestao guarda no save (UFlorSave::Gestao). */
USTRUCT()
struct FGestaoSalva
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Versao = 0;            // 0 = save sem gestao (comeca do zero)
	UPROPERTY()
	TArray<FDiaGestao> Dias;     // ultimos dias, o ultimo e o dia aberto
	UPROPERTY()
	FDiaGestao Total;            // acumulado desde o inicio
	UPROPERTY()
	TArray<FLoteCorte> Lotes;
};
