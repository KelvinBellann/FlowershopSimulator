#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Encanamentos.generated.h"

class AMundoFlor;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
struct FEstufaInfo;

/** Retangulo no chao (metros, coordenadas Unity): area de passagem (cano enterrado) ou obstaculo (estufa, central). */
struct FEncRet
{
	float X0 = 0.f, X1 = 0.f, Z0 = 0.f, Z1 = 0.f;
	bool bPavimento = false;     // passagem pavimentada (concreto): faixa de recomposicao de concreto; senao de terra
};

/** Linha enterrada sob uma avenida de cascalho dos lotes (metros Unity): ate onde ela ja foi assentada em x. */
struct FEncAvenida
{
	float Z = 0.f;
	float X0 = 0.f, X1 = 0.f;
};

/** Manometro animado: centro do mostrador (cm), direcao para onde ele olha e pressao de trabalho (bar). */
struct FEncManometro
{
	FVector Centro = FVector::ZeroVector;
	FVector Frente = FVector(1.f, 0.f, 0.f);
	float Nominal = 2.5f;
	float Fase = 0.f;
};

/**
 * Etapa 6: encanamentos da irrigacao, como de um produtor profissional.
 * Central (casa de bombas de ripas com telhado, duas caixas d'agua, motobomba, filtros de disco, injetor de
 * fertilizante com tanques, valvulas e quadro de comando), adutora principal enterrada sob os caminhos e apoiada
 * em bercos no gramado, caixas de registro e de inspecao, um ramal para cada estufa publicada em M->EstufasInfo
 * (cavalete com registro, filtro de linha, hidrometro, valvula solenoide e manometro), barrilete acima da porta,
 * descidas e linhas de microaspersores. Tudo em ISM; so os ponteiros, a luz do quadro e o motor se mexem.
 * Publica M->Bicos, M->Reservatorios, M->PosBomba e M->CanosAgua para a etapa da agua.
 */
UCLASS()
class FLORICULTURAUNREAL_API AEncanamentos : public AActor
{
	GENERATED_BODY()

public:
	AEncanamentos();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);
	/** Estufa construida durante o jogo: liga a rede (ramal, cabecal, barrilete, linhas e bicos) so dela. */
	void LigarEstufa(const FEstufaInfo& Info);

private:
	UPROPERTY()
	AMundoFlor* M;

	/** Ponteiros dos manometros (uma instancia por manometro, na ordem de Manometros). */
	UPROPERTY()
	UInstancedStaticMeshComponent* Ponteiros;

	/** Pecas do motor da bomba que vibram durante o pulso. */
	UPROPERTY()
	TArray<UInstancedStaticMeshComponent*> Vibrantes;

	/** Luz verde do quadro e LEDs das solenoides (acesa durante o pulso). */
	UPROPERTY()
	UMaterialInstanceDynamic* LuzVerde;

	TArray<TArray<FTransform>> BaseVibrantes;
	TArray<FEncManometro> Manometros;
	TArray<FEncRet> Passagens;
	TArray<FEncRet> Obstaculos;
	TArray<FEncAvenida> Avenidas;   // rede dos lotes (estufas construidas no jogo), criada aos poucos
	bool bEspinhaLotes = false;     // cano do passeio ate a primeira avenida dos lotes ja assentado
	float Carga = 0.f;            // 0 rede parada, 1 pressao de trabalho
	float CargaDesenhada = -1.f;
	bool bLuzAcesa = false;
	bool bVibrando = false;

	// ---------- montagem ----------
	void PrepararAreas();
	void CriarCentral();
	void CriarCasaDeBombas();
	void CriarReservatorios();
	void CriarMotobomba();
	void CriarFiltrosEInjetor();
	void CriarQuadro();
	void CriarRede();
	void CriarCabecal(const FEstufaInfo& E, float BX, float Tz, bool bEnterrado);
	void CriarInterior(const FEstufaInfo& E, float BX);
	bool Rota(const FEstufaInfo& E, float Tx, float Tz, float ZT, float Lo, float Hi, TArray<FVector>& Saida) const;
	int32 NovaAvenida(float Z, float XEntrada);
	void EstenderAvenida(int32 Av, float X);

	// ---------- pecas (metros Unity) ----------
	UMaterialInterface* Tinta(const TCHAR* Hex6, float Rug = 0.6f, float Metal = 0.f);
	UInstancedStaticMeshComponent* Ism(int32 Malha, UMaterialInterface* Mat, bool bSombra, bool bColisao = false);
	UInstancedStaticMeshComponent* IsmDica(int32 Malha, UMaterialInterface* Mat, const FString& Dica);
	UInstancedStaticMeshComponent* NovaIsm(int32 Malha, UMaterialInterface* Mat, bool bColisao);
	void Peca(int32 Malha, UMaterialInterface* Mat, const FVector& C, const FVector& Tam, bool bSombra = false, UInstancedStaticMeshComponent* Alvo = nullptr);
	void Cil(const FVector& A, const FVector& B, float Raio, UMaterialInterface* Mat, UInstancedStaticMeshComponent* Alvo = nullptr);
	void Bola(const FVector& C, float Raio, UMaterialInterface* Mat, UInstancedStaticMeshComponent* Alvo = nullptr);
	void PecaMovel(int32 Indice, const FTransform& T);

	// ---------- canos e conexoes ----------
	void Cano(const TArray<FVector>& Pontos, float Raio, UMaterialInterface* Mat, bool bAgua, bool bApoiado = true);
	void Cotovelo(const FVector& Q, const FVector& D1, const FVector& D2, float Raio, UMaterialInterface* Mat);
	void Te(const FVector& Q, const FVector& DirTronco, const FVector& DirRamal, float Raio, UMaterialInterface* Mat);
	void Luva(const FVector& P, const FVector& Dir, float Raio, UMaterialInterface* Mat);
	void Flange(const FVector& P, const FVector& Dir, float Raio);
	void Suporte(const FVector& P, const FVector& Dir, float Raio, float Chao);
	void Mergulho(const FVector& Q, const FVector& DirEnterrado, float Raio, UMaterialInterface* Mat, bool bCotovelo);
	void TampaInspecao(float X, float Z);
	void TampaValvula(float X, float Z);
	void Faixa(const FVector& A, const FVector& B);
	void Registro(const FVector& P, const FVector& DirCano, const FVector& DirVolante, float Raio, const FString& Dica);
	void Manometro(const FVector& Base, const FVector& Frente, float Haste, float Nominal, const FString& Dica);
	bool Enterrado(double X, double Z) const;
	bool Pavimentado(double X, double Z) const;
	bool Livre(const FVector& A, const FVector& B) const;

	// ---------- animacao ----------
	void AcenderLuz(bool bAcesa);
	void DesenharPonteiros(float Tempo);
	void Vibrar(float Tempo, bool bParar);
};
