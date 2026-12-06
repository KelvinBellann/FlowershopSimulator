#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IluminacaoExterna.generated.h"

class AMundoFlor;
class ULocalLightComponent;
class USceneComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class FFloatProperty;
struct FEstufaInfo;

/**
 * Iluminacao externa (agente ILUMINACAO): postes de jardim LED ao longo do patio, do passeio, do caminho dos lotes,
 * do corredor da Estufa 6 e das avenidas dos lotes; refletores de parede na rua de servico (fundo da doca);
 * balizadores baixos nos caminhos das estufas; em cada estufa, duas arandelas pescoco de ganso sobre a placa da
 * porta e fileiras de luminarias lineares de cultivo (LED) penduradas na estrutura alta; e um poste com refletor
 * na placa de cada lote ainda a venda (some quando o lote e comprado).
 *
 * Tudo acende sozinho ao anoitecer (rampa suave pelo relogio do jogo, M->HoraDoDia(), o mesmo da Doca) e apaga de
 * manha; de dia as luzes ficam invisiveis (custo zero). Desempenho: geometria em ISM do kit do mundo, luzes sem
 * sombra (so dois postes do patio fazem sombra), raio curto, distancia maxima de desenho e um teto de luzes acesas
 * perto da camera. Estufas construidas depois (lote comprado ou save carregado) ganham luz no Tick, sozinhas.
 */
UCLASS()
class FLORICULTURAUNREAL_API AIluminacaoExterna : public AActor
{
	GENERATED_BODY()

public:
	AIluminacaoExterna();
	virtual void Tick(float Dt) override;

	/** Monta postes, balizadores, refletores e a luz das estufas que ja existem (chame depois de Estufas e Doca). */
	void Montar(AMundoFlor* Mundo);

	/** Luz de uma estufa (indice em M->EstufasInfo): arandelas, luminarias de cultivo e balizadores do lote. */
	void IluminarEstufa(int32 Indice);

	/** Quantas luzes de verdade existem (acesas ou nao) e quantas estao visiveis agora. */
	int32 TotalLuzes() const { return Luzes.Num(); }
	int32 LuzesAcesas() const;
	/** 0 de dia, 1 de noite (ja suavizado). */
	float FatorNoite() const { return FatorAplicado; }

private:
	UPROPERTY()
	AMundoFlor* M;

	// ---------- luzes de verdade (todas com o mesmo ciclo de noite) ----------
	UPROPERTY()
	TArray<ULocalLightComponent*> Luzes;
	TArray<float> LuzBase;                 // intensidade cheia (lumens de jogo)
	TArray<FVector> LuzPos;                // posicao (cm) para o teto de luzes perto da camera
	TArray<uint8> LuzLiberada;             // 0 = desligada de vez (poste da placa de um lote ja comprado)
	TArray<uint8> LuzPerto;                // entrou entre as mais perto da camera no ultimo calculo
	TArray<uint8> LuzVisivel;              // visibilidade aplicada agora

	// ---------- lentes emissivas (uma por tipo; o brilho acompanha a luz) ----------
	UPROPERTY()
	TArray<UMaterialInstanceDynamic*> Lentes;
	TArray<float> LenteNits;               // brilho cheio de cada lente (Forca do M_Emissivo)
	UPROPERTY()
	UMaterialInterface* LentePoste;
	UPROPERTY()
	UMaterialInterface* LenteBalizador;
	UPROPERTY()
	UMaterialInterface* LenteArandela;
	UPROPERTY()
	UMaterialInterface* LenteCultivo;

	/** Grupos (ISM do kit do mundo) que recebem pecas daqui: redesenhados quando uma estufa nova ganha luz. */
	UPROPERTY()
	TArray<UInstancedStaticMeshComponent*> GruposUsados;

	// ---------- postes das placas dos lotes a venda ----------
	UPROPERTY()
	TArray<USceneComponent*> PosteLote;    // pivo de cada lote (esconde tudo de uma vez)
	UPROPERTY()
	TArray<UStaticMeshComponent*> HasteLote;   // a unica peca com colisao
	TArray<int32> LuzLote;                 // indice em Luzes do refletor de cada lote

	// ---------- estado ----------
	FFloatProperty* PropDistancia = nullptr;   // ULightComponent::MaxDrawDistance (por reflexao: funciona publico ou nao)
	FFloatProperty* PropFaixaFade = nullptr;   // ULightComponent::MaxDistanceFadeRange
	TArray<TPair<double, int32>> FilaPerto;    // rascunho do teto de luzes (sem alocar a cada vez)
	TArray<uint8> EstufaFeita;             // 1 = estufa (indice em M->EstufasInfo) ja tem luz
	int32 EstufasIluminadas = 0;
	int32 LotesVistos = 0;
	float FatorSuave = 0.f;                // segue o relogio com rampa em tempo real (o relogio pode pular)
	float FatorAplicado = -1.f;            // fator ja escrito nas luzes e lentes
	float ProximoTeto = 0.f;               // s reais ate recalcular as luzes perto da camera
	bool bSujo = true;                     // luz nova: reaplica tudo no proximo Tick

	// ---------- montagem ----------
	void CriarMateriais();
	void CriarPostes();
	void CriarBalizadoresFixos();
	void CriarRefletoresDoca();
	void CriarPostesLotes();
	void Poste(float X, float Z, float DirX, float DirZ, bool bSombra);
	void Balizador(float X, float Z);
	void Fachada(const FEstufaInfo& E);
	void Cultivo(const FEstufaInfo& E, float Pe);
	void ApagarPosteLote(int32 Lote);

	// ---------- pecas ----------
	UMaterialInterface* Lente(const TCHAR* TomHex, float Nits);
	void Instancia(int32 Malha, UMaterialInterface* Mat, const TCHAR* Chave, const FTransform& T, bool bColisao = false, bool bSombra = false);
	void Haste(const FVector& A, const FVector& B, float RaioM, UMaterialInterface* Mat, const TCHAR* Chave, bool bColisao = false, bool bSombra = false);
	UStaticMeshComponent* PecaSolta(USceneComponent* Pai, int32 Malha, UMaterialInterface* Mat, const FTransform& T, bool bColisao);

	// ---------- luzes ----------
	ULocalLightComponent* Spot(const FVector& PosCm, const FRotator& Giro, float Lumens, float ConeInt, float ConeExt, float RaioCm, const FLinearColor& CorLuz, bool bSombra);
	ULocalLightComponent* Pontual(const FVector& PosCm, float Lumens, float RaioCm, const FLinearColor& CorLuz);
	ULocalLightComponent* Retangular(const FVector& PosCm, const FRotator& Giro, float Lumens, float LarguraCm, float ComprimentoCm, float RaioCm, const FLinearColor& CorLuz);
	void Registrar(ULocalLightComponent* L, const FVector& PosCm, float Lumens, float DistanciaCm);

	// ---------- noite ----------
	void AtualizarPerto();
	void Aplicar(bool bForcar);
};
