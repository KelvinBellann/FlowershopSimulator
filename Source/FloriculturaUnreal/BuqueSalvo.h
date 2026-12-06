#pragma once

#include "CoreMinimal.h"
#include "BuqueSalvo.generated.h"

/** Uma haste do buque: item do catalogo e direcao da cabeca em volta do amarrio (graus). */
USTRUCT()
struct FHasteSalva
{
	GENERATED_BODY()

	UPROPERTY()
	FString Item;
	UPROPERTY()
	float Theta = 0.f;   // volta em torno do eixo do buque
	UPROPERTY()
	float Phi = 0.f;     // inclinacao a partir do eixo (0 = no centro, em pe)
	UPROPERTY()
	int32 Semente = 0;
};

/** Pedido de buque salvo (so os abertos e os prontos na prateleira). */
USTRUCT()
struct FPedidoBuqueSalvo
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Id = 0;
	UPROPERTY()
	FString Cliente;
	UPROPERTY()
	int32 SementeCliente = 0;
	UPROPERTY()
	FString Ocasiao;
	UPROPERTY()
	TArray<FString> Flores;
	UPROPERTY()
	TArray<FString> Cores;
	UPROPERTY()
	int32 Hastes = 7;
	UPROPERTY()
	FString Embrulho;
	UPROPERTY()
	FString Fita;
	UPROPERTY()
	float PrecoMin = 0.f;
	UPROPERTY()
	float PrecoMax = 0.f;
	UPROPERTY()
	int32 Tamanho = -1;          // (PRECOS) 0 P, 1 M, 2 G; -1 = pedido de save antigo
	UPROPERTY()
	float PrecoTabela = 0.f;     // (PRECOS) preco da tabela no dia do pedido
	UPROPERTY()
	int32 Prazo = 0;
	UPROPERTY()
	int32 Criado = 0;
	UPROPERTY()
	bool bTelefone = false;
	UPROPERTY()
	bool bNoQuadro = true;
	UPROPERTY()
	uint8 Estado = 0;
	UPROPERTY()
	int32 ProntoEm = -1;
	UPROPERTY()
	float Nota = 0.f;
	UPROPERTY()
	float Preco = 0.f;
	UPROPERTY()
	float Gorjeta = 0.f;
	UPROPERTY()
	FString Mensagem;
	UPROPERTY()
	FString Comentario;
	UPROPERTY()
	FString EmbrulhoUsado;
	UPROPERTY()
	FString FitaUsada;
	UPROPERTY()
	TArray<FHasteSalva> Montado;
};

/** Tudo que a etapa dos buques guarda no save: pedidos, proximo numero e o buque em cima da bancada. */
USTRUCT()
struct FBuquesSalvos
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FPedidoBuqueSalvo> Pedidos;
	UPROPERTY()
	int32 ProximoId = 1;
	UPROPERTY()
	TArray<FHasteSalva> Bancada;
	UPROPERTY()
	FString BancadaEmbrulho;
	UPROPERTY()
	FString BancadaFita;
	UPROPERTY()
	int32 BancadaPedido = -1;
};
