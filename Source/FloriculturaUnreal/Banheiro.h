#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Banheiro.generated.h"

class AMundoFlor;
class UPartesMoveis;
class USceneComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;
class UProceduralMeshComponent;
class ULocalLightComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UAudioComponent;
class UBoxComponent;

/**
 * Planta do lavabo (metros Unity: x direita, y cima, z frente/rua). Publica: o Deposito.cpp abre a porta na parede
 * sul do deposito com estes numeros (a parede do deposito e a parede norte do lavabo).
 */
namespace BanheiroPlanta
{
	constexpr float X0 = -2.6f, X1 = -0.3f;             // faces de fora das paredes oeste e leste do anexo
	constexpr float Z0 = -6.5f, Z1 = -4.1f;             // face de fora da parede sul do anexo; face de fora da parede do deposito
	constexpr float PortaX0 = -1.32f, PortaX1 = -0.52f; // vao da porta na parede sul do deposito (z -4,1 .. -3,9)
	constexpr float PortaAltura = 2.10f;
}

/**
 * Lavabo da floricultura (agente ARQUITETURA): anexo pequeno atras do deposito (1,9 x 2,2 m uteis, pe-direito do
 * deposito), entrada por uma porta na parede sul do deposito, ao lado da porta de servico. Piso de ladrilho
 * hidraulico florido, lambri verde-salvia com papel de parede botanico em cima, bancada de madeira com cuba de
 * ceramica e torneira de latao, espelho redondo de rattan, vaso com caixa acoplada, plantas em macrame.
 * Interacoes (E): porta, torneira, descarga e interruptor. Montado pelo AMundoFlor (Banheiro->Montar no BeginPlay);
 * a mira e o E chegam por DicaInterativa / UsarInterativo (MundoJogo.cpp). Contrato em /home/claude/ue/API_BANHEIRO.md.
 */
UCLASS()
class FLORICULTURAUNREAL_API ABanheiro : public AActor
{
	GENERATED_BODY()

public:
	ABanheiro();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

	/** Dica (cartao do FlorUI) da peca mirada; vazio se nao e do lavabo. */
	FString DicaInterativa(const UPrimitiveComponent* Comp) const;
	/** E do jogador: abre/fecha a porta, liga/desliga a torneira e a luz, da descarga. true se tratou. */
	bool UsarInterativo(const UPrimitiveComponent* Comp);

	/** Chao do lado do deposito, em frente a porta do lavabo (cm). */
	FVector PontoPorta() const;
	/** Centro do piso do lavabo (cm). */
	FVector CentroPiso() const;
	bool LuzAcesa() const { return bLuz; }
	UPartesMoveis* Partes() const { return PartesBan; }

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;
	UPROPERTY()
	UPartesMoveis* PartesBan = nullptr;
	/** Loucas, metais, moveis, ladrilhos, papel de parede e detalhes numa malha procedural so (uma secao por material). */
	UPROPERTY()
	UProceduralMeshComponent* MalhaBan = nullptr;
	UPROPERTY()
	TArray<ULocalLightComponent*> Luzes;
	/** Emissivos que apagam com o interruptor (globo da arandela, lampada do pendente) e a forca acesa de cada um. */
	UPROPERTY()
	TArray<UMaterialInstanceDynamic*> Leds;
	TArray<float> LedsForca;
	UPROPERTY()
	TArray<UMaterialInterface*> MatsProprios;

	// ---------- pecas que se mexem ----------
	UPROPERTY()
	USceneComponent* Tecla = nullptr;            // tecla do interruptor (vira um pouco)
	UPROPERTY()
	USceneComponent* Alavanca = nullptr;         // alavanca da torneira (levanta aberta)
	UPROPERTY()
	UStaticMeshComponent* Jato = nullptr;        // filete d'agua da torneira
	UPROPERTY()
	USceneComponent* BotaoDescarga = nullptr;    // botao em cima da caixa acoplada (afunda ao apertar)
	UPROPERTY()
	UAudioComponent* SomTorneira = nullptr;
	UPROPERTY()
	UAudioComponent* SomDescargaLoop = nullptr;  // plano B da descarga (agua corrente por alguns segundos)

	/** Peca mirada -> o que ela faz (EBanAlvo em Banheiro.cpp). */
	TMap<const UPrimitiveComponent*, int32> Alvos;

	// ---------- estado ----------
	bool bLuz = true;
	bool bTorneira = false;
	float DescargaAte = -1.f;      // s de jogo: ate quando o botao fica afundado
	float FimSomDescarga = -1.f;   // s de jogo: para a agua usada no lugar do som de descarga
	float Relogio = 0.f;

	// ---------- montagem ----------
	void Porta();
	void Interativos();
	void Iluminacao();
	void Plantas();
	void Colisoes();
	void Placas();

	// ---------- uso ----------
	void TrocarLuz();
	void TrocarTorneira();
	void DarDescarga();
	void AtualizarTick();

	// ---------- kit local ----------
	UMaterialInterface* Led(const TCHAR* CorHex, float Forca);
	UMaterialInterface* Agua(const TCHAR* Nome, const TCHAR* CorHex, float Opacidade);
	UStaticMeshComponent* Peca(USceneComponent* Pai, int32 Forma, const FVector& PosCm, const FRotator& Giro, const FVector& Escala, UMaterialInterface* Mat);
	USceneComponent* Pivo(const FVector& PosCm, const FRotator& Giro = FRotator::ZeroRotator);
	UBoxComponent* Alvo(const FVector& CentroCm, const FVector& MeiaCm, int32 Tipo);
	void Bloqueio(float CX, float CY, float CZ, float SX, float SY, float SZ);
	ULocalLightComponent* NovaLuz(const FVector& PosCm, float Candelas, float RaioCm, bool bSombra);
};
