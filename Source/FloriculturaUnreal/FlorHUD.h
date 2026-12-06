#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FlorUI.h"
#include "FlorHUD.generated.h"

class AMundoFlor;
struct FFlorStatus;

/** Um "+R$ 12,00" / "-R$ 3,00" subindo ao lado do saldo (FlorHUD). */
struct FFlorDeltaSaldo
{
	float Valor = 0.f;
	float Inicio = 0.f;
};

/**
 * HUD principal (agente UI, Canvas com FlorUI): dinheiro com moeda e deltas animados, relogio, selos de status,
 * cartao do que esta na mira, toasts de aviso, vaso na mao, pedidos de buque e teclas. Telas cheias (montagem de
 * buques, mural digital do deposito, painel das estufas, mural da loja) desenham no lugar do HUD.
 */
UCLASS()
class FLORICULTURAUNREAL_API AFlorHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	TArray<FFlorDeltaSaldo> Deltas;
	float SaldoVisto = 0.f;        // ultimo saldo real lido
	float SaldoMostrado = 0.f;     // numero que o HUD mostra (corre ate o real)
	bool bSaldoIniciado = false;
	float PulsoSaldo = -100.f;     // quando o saldo mudou (s): a moeda pula
	// Cartao da mira ja lido e medido (a dica so muda quando o alvo ou o estado dele muda).
	FString DicaLida;
	FFlorCartao CartaoDica;
	FVector2D TamDica = FVector2D::ZeroVector;
	float EscalaDica = 0.f;

	void AtualizarSaldo(float Saldo, float Agora, float Dt);
	void DesenharStatus(const FFlorStatus& St, float Agora);
	void DesenharAvisos(AMundoFlor* Mundo, float Agora);
	void DesenharMira(bool bAlvo);
	void DesenharTeclas(float Agora);
	void DesenharBuques(AMundoFlor* Mundo);
};
