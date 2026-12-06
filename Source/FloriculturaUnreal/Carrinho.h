#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Carrinho.generated.h"

class AMundoFlor;
class AJogadorFP;
class AHUD;
class UCanvas;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UTextRenderComponent;
class UAudioComponent;
class UPrimitiveComponent;
class UMaterialInterface;
class UFlorSave;
enum class EFlorIcone : uint8;

/**
 * Medidas e lugares fixos dos carrinhos de flores (metros, coordenadas Unity). A Doca pinta as marcas de atacado nos
 * lugares da plataforma; o ACarrinhos cria os carrinhos neles.
 */
namespace CarrinhoPlanta
{
	constexpr float Comprimento = 1.35f, Largura = 0.565f;   // carrinho dinamarques (CC) de flores: 1350 x 565 mm
	constexpr int32 Capacidade = 24;                          // 4 prateleiras x 6 vasos
	constexpr int32 PorPrateleira = 6;
	constexpr float PlataformaZ = -26.55f;                    // fila na plataforma da doca (comprimento ao longo de z)
	constexpr float PlataformaX[] = { 25.6f, 26.45f, 27.3f, 43.4f, 44.25f, 45.1f };
	constexpr int32 NaPlataforma = UE_ARRAY_COUNT(PlataformaX);
	/** Plataforma da doca (piso a 1,2 m): carrinho parado aqui = vasos para o atacado (o caminhao leva primeiro). */
	constexpr float AtacadoX0 = 24.2f, AtacadoX1 = 45.8f, AtacadoZ0 = -27.6f, AtacadoZ1 = -20.6f, AtacadoYMin = 1.f;
}

/** Um vaso real (indice em AMundoFlor::Vasos, Onde = Carrinho) numa casa do carrinho. */
struct FCarrVaso
{
	int32 Id = INDEX_NONE;
	int32 Lugar = 0;   // 0..Capacidade-1: prateleira = Lugar / PorPrateleira (de baixo para cima)
};

/** Linha da tela "Carregar": vasos prontos de uma especie nas bancadas perto do carrinho. */
struct FCarrLinha
{
	int32 Esp = 0;
	int32 Tem = 0;
	int32 Quer = 0;
};

/** Um carrinho de flores: pecas (presas no ACarrinhos) e estado. */
USTRUCT()
struct FCarrinhoFlor
{
	GENERATED_BODY()

	/** No chao, no centro do carrinho; gira no yaw. */
	UPROPERTY()
	USceneComponent* Base = nullptr;
	/** Inclina com o piso (rampa); armacao, vasos e caixa presos nele. */
	UPROPERTY()
	USceneComponent* Corpo = nullptr;
	/** Mira (Visibility) e colisao do carrinho parado (Pawn). */
	UPROPERTY()
	UBoxComponent* Caixa = nullptr;
	/** 4 rodizios (giram no eixo vertical) e as rodas deles (rolam no eixo). */
	UPROPERTY()
	TArray<USceneComponent*> Garfos;
	UPROPERTY()
	TArray<USceneComponent*> Rodas;
	/** "12/24" nas duas pontas. */
	UPROPERTY()
	TArray<UTextRenderComponent*> Placas;
	/** Vasos por malha (instancias presas no Corpo, com os mesmos dados de murcha/molhado da bancada). */
	UPROPERTY()
	TMap<UStaticMesh*, UInstancedStaticMeshComponent*> Grupos;

	TArray<FCarrVaso> Itens;
	FVector Pos = FVector::ZeroVector;   // cm, centro no chao
	float Yaw = 0.f;
	float Pitch = 0.f;
	float Roll = 0.f;
	float Alturas[4] = { 0.f, 0.f, 0.f, 0.f };   // cm: piso embaixo dos cantos (frente esq/dir, tras esq/dir)
	float GiroRodas = 0.f;
	float GiroGarfo[4] = { 0.f, 0.f, 0.f, 0.f };
	FString TextoPlaca;
};

/**
 * Carrinhos de flores empurraveis (agente LOGISTICA): 6 na plataforma da doca (marcas de atacado), 1 no passeio das
 * estufas e 1 na porta de servico do deposito. E pega/solta, o carrinho vai na frente do jogador (segue o olhar com
 * atraso, gira com raio de carrinho, varre a colisao e nao atravessa parede, nao desce degrau). F abre a tela de
 * carregar (vasos prontos da bancada perto, por especie com - e +) e descarregar (vitrines, bancada, mao). Os vasos sao
 * os reais (AMundoFlor::Vasos com Onde = Carrinho): continuam crescendo, bebem agua (R rega) e vao no save.
 * Carrinho deixado na plataforma da doca: o caminhao do atacado leva esses vasos primeiro (AMundoFlor::CarregarAtacado).
 */
UCLASS()
class FLORICULTURAUNREAL_API ACarrinhos : public AActor
{
	GENERATED_BODY()

public:
	ACarrinhos();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

	// ---------- ganchos do AMundoFlor (MundoJogo.cpp) ----------
	/** Cartao da mira: o carrinho empurrado (sempre) ou o carrinho na mira; vazio se nao e com o carrinho. */
	FString DicaInterativa(const UPrimitiveComponent* Alvo) const;
	/** E: fecha a tela, solta o carrinho empurrado, poe o vaso da mao no carrinho ou pega o carrinho. true = tratado. */
	bool UsarInterativo(AJogadorFP* J, const UPrimitiveComponent* Alvo);
	/** R: rega os vasos do carrinho empurrado ou do que esta na mira. true = tratado. */
	bool Regar(const UPrimitiveComponent* Alvo);
	/** Chamado por AMundoFlor::LiberarVaso (vendido, jogado fora): tira o vaso do carrinho. */
	void AoLiberarVaso(int32 VasoId);
	/** Atacado: vasos vendaveis nos carrinhos parados na plataforma da doca (ate Max no total de Saida). */
	void VasosParaAtacado(TArray<int32>& Saida, int32 Max) const;
	int32 ProntosParaAtacado() const;
	void SalvarEm(UFlorSave& S) const;
	void CarregarDe(const UFlorSave& S);

	// ---------- HUD (FlorHUD.cpp) ----------
	bool TelaAberta() const { return bTela; }
	void DesenharTela(AHUD* Hud, UCanvas* Canvas);
	/** Destaque num carrinho vazio quando ha muitos vasos prontos (ate o jogador empurrar um pela primeira vez). */
	void DesenharHUD(AHUD* Hud, UCanvas* Canvas);
	bool Empurrando() const { return Empurrado != INDEX_NONE; }
	int32 NumCarrinhos() const { return Carros.Num(); }

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;

	UPROPERTY()
	TArray<FCarrinhoFlor> Carros;

	UPROPERTY()
	UAudioComponent* SomRodas = nullptr;

	UPROPERTY()
	UMaterialInterface* MatMetal = nullptr;
	UPROPERTY()
	UMaterialInterface* MatPrateleira = nullptr;
	UPROPERTY()
	UMaterialInterface* MatPreto = nullptr;
	UPROPERTY()
	UMaterialInterface* MatBorracha = nullptr;
	UPROPERTY()
	UMaterialInterface* MatPlaca = nullptr;

	int32 Empurrado = INDEX_NONE;
	float DistMao = 55.f;            // cm do centro do jogador ate a ponta do carrinho
	float Engate = 0.f;              // s desde que pegou (o carrinho encosta nas maos)
	bool bJaEmpurrou = false;        // a seta de dica some depois da primeira vez
	int32 HoraVista = -1;
	mutable int32 Mirado = INDEX_NONE;
	mutable float MiradoAte = 0.f;
	// Cache do cartao da mira (o DicaMira roda todo quadro).
	mutable int32 CacheCarro = INDEX_NONE;
	mutable float CacheAte = 0.f;
	mutable int32 CacheProntas = 0;
	mutable int32 CacheVitrine = 0;
	// Seta de dica.
	int32 DicaCarro = INDEX_NONE;
	float ProximaDica = 0.f;

	// ---------- tela ----------
	bool bTela = false;
	bool bMouseAntes = false;
	int32 TelaCarro = INDEX_NONE;
	TArray<FCarrLinha> Linhas;
	int32 VitrineLivres = 0;
	int32 BancadaLivres = 0;
	float ProximoRecalculo = 0.f;
	FString Mensagem;
	float MensagemAte = 0.f;

	// ---------- montagem ----------
	void CriarCarro(const FVector& PosCm, float YawGraus);
	void CriarRampinhas();
	USceneComponent* NovoPivo(USceneComponent* Pai, const FVector& PosCm, const FRotator& Giro = FRotator::ZeroRotator);
	UStaticMeshComponent* NovaPeca(USceneComponent* Pai, int32 Malha, UMaterialInterface* Mat, const FVector& PosCm, const FVector& Escala, const FRotator& Giro = FRotator::ZeroRotator);
	UInstancedStaticMeshComponent* NovoGrupo(USceneComponent* Pai, UStaticMesh* Malha, UMaterialInterface* Mat);

	// ---------- movimento ----------
	float Agora() const;
	bool MedirPiso(const FVector& Pos, float YawGraus, float Alturas[4]) const;
	void AplicarPiso(FCarrinhoFlor& C, const float Alturas[4]);
	void AplicarPose(FCarrinhoFlor& C);
	void Assentar(FCarrinhoFlor& C);
	/** Leva o carrinho para Alvo (cm; so x, y) com o yaw dado, varrendo a colisao. false = travou (parede, degrau, queda). */
	bool Mover(FCarrinhoFlor& C, const FVector& Alvo, float YawAlvo);
	void Empurrar(float Dt);
	void AnimarRodas(FCarrinhoFlor& C, const FVector& Antes, float Dt);
	void Pegar(int32 I, AJogadorFP* J);
	void Soltar();

	// ---------- vasos ----------
	int32 CarroDe(const UPrimitiveComponent* Alvo) const;
	int32 LugarLivre(const FCarrinhoFlor& C) const;
	FTransform TransformDoLugar(const FCarrinhoFlor& C, int32 Lugar, int32 VasoId, UStaticMesh* Malha) const;
	UInstancedStaticMeshComponent* GrupoVaso(FCarrinhoFlor& C, UStaticMesh* Malha);
	void RefazerVasos(FCarrinhoFlor& C);
	void AtualizarPlaca(FCarrinhoFlor& C);
	bool PorNoCarrinho(int32 I, int32 VasoId);
	bool TirarDoCarrinho(int32 I, int32 VasoId);
	bool NaDoca(const FCarrinhoFlor& C) const;
	bool NaLoja(const FCarrinhoFlor& C) const;
	/** Vasos prontos (vendaveis, vivos, livres) nas bancadas perto do carrinho, melhores primeiro. */
	void ProntasPerto(const FCarrinhoFlor& C, TArray<int32>& Ids) const;
	/** Lugares livres perto: vitrines (bVitrine) ou bancadas, mais perto primeiro. */
	void LugaresLivresPerto(const FCarrinhoFlor& C, bool bVitrine, TArray<int32>& SlotsLivres) const;
	FString Cartao(int32 I, bool bEmpurrando) const;
	void PorDaMao(int32 I);
	bool UmNaMao(int32 I, int32 Esp);
	int32 Carregar(int32 I);
	int32 Descarregar(int32 I, bool bVitrine);
	int32 RegarCarro(int32 I);
	int32 JogarForaMortas(int32 I);

	// ---------- tela ----------
	void AbrirTela(int32 I);
	void FecharTela();
	void Recalcular();
	void Avisar(EFlorIcone Icone, const FString& Texto);
};
