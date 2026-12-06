#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Estufas.generated.h"

class AMundoFlor;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UPrimitiveComponent;
class UTextRenderComponent;
class UAudioComponent;
struct FEstPlano;

/**
 * Etapa 5: estufas de producao (estrutura galvanizada em arco alto com trelica, filme difusor, janela zenital,
 * cortinas com manivela, tela anti-inseto, sombrite com trilho, portas de correr automaticas, exaustores,
 * luminarias de fotoperiodo, bancadas com os lugares dos vasos, varais em dois niveis com gotejo,
 * area de servico com carrinho, engradados, substrato e bancada de mudas; caminhos e placas por fora).
 * Estufa 1 (principal/mista) e mais cinco especializadas, uma para cada grupo de flores, com pe-direito de 6 m
 * e cumeeira a 8,5 m; e seis lotes vazios no fundo do terreno, onde o jogador compra estufas novas.
 * Cada estufa publica um FEstufaInfo em M->EstufasInfo para a rede de irrigacao (Encanamentos) e a agua.
 * Os lugares dos vasos sao criados com M->NovoModulo + M->Plantar; a ordem de criacao e a do save
 * (a Estufa 1 e sempre a primeira; as estufas dos lotes vem depois de tudo, na ordem em que foram compradas).
 */
UCLASS()
class FLORICULTURAUNREAL_API AEstufas : public AActor
{
	GENERATED_BODY()

public:
	AEstufas();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

	// ---------- lotes para estufas novas (construidas pelo jogador) ----------
	/** E (bTrocarTipo=false) compra e constroi a estufa do lote mirado; R (true) troca o tipo antes de comprar. */
	bool UsarLote(const UPrimitiveComponent* Alvo, bool bTrocarTipo);
	/** Texto da mira para a placa/terreno de um lote (preco, tipo, teclas). Vazio se nao e lote. */
	FString DicaLote(const UPrimitiveComponent* Alvo) const;
	/** Lotes construidos pelo jogador, na ordem (vai para o save: a ordem define os lugares dos vasos). */
	const TArray<int32>& LotesConstruidos() const { return Construidos; }
	/** No carregamento: reconstroi (sem cobrar) os lotes do save, na mesma ordem, antes dos vasos voltarem. */
	void ConstruirLotesSalvos(const TArray<int32>& Lotes, const TArray<int32>& Tipos);
	const TArray<int32>& TiposConstruidos() const { return TiposLote; }

private:
	TArray<int32> Construidos;   // indices dos lotes construidos, em ordem
	TArray<int32> TiposLote;     // tipo de estufa escolhido em cada lote construido (mesma ordem)

	/** Tudo o que desenha um lote vazio (estacas, fita, chao, placa e textos): some quando o lote e comprado. */
	UPROPERTY()
	TArray<UPrimitiveComponent*> PecasLote;
	TArray<int32> DonoPeca;                 // lote de cada peca de PecasLote
	/** Linha da placa de cada lote com o tipo de estufa e o preco (R troca). */
	UPROPERTY()
	TArray<UTextRenderComponent*> TextoTipoLote;
	TArray<int32> TipoEscolhido;            // tipo mostrado na placa de cada lote

	UPROPERTY()
	AMundoFlor* M;

	/** Materiais proprios (M_EstFilme / M_EstTela do etapa_estufas.py) ou nullptr se ainda nao existem. */
	UPROPERTY()
	UMaterialInterface* BaseFilme;
	UPROPERTY()
	UMaterialInterface* BaseTela;
	UPROPERTY()
	TArray<UMaterialInstanceDynamic*> MateriaisEst;
	UPROPERTY()
	TMap<FString, UMaterialInterface*> CacheEst;

	// ---------- portas de correr (2 folhas por porta, abrem com o jogador perto) ----------
	UPROPERTY()
	TArray<USceneComponent*> FolhasPorta;   // [2p] folha de fora (anda o vao todo), [2p+1] folha de dentro
	TArray<FVector> FolhaFechada;           // posicao relativa de cada folha fechada (cm)
	TArray<float> FolhaCurso;               // quanto cada folha anda em +Y (cm)
	TArray<FVector> PortaCentro;            // centro de cada porta no chao (cm)
	TArray<float> PortaAbertura;            // 0 fechada, 1 aberta

	// ---------- exaustores (helice gira de dia com o jogador perto) ----------
	UPROPERTY()
	TArray<USceneComponent*> Helices;
	TArray<float> HeliceAngulo;
	TArray<float> HeliceVel;                // graus por segundo agora (acelera e desacelera)

	// ---------- termo-higrometros digitais (texto atualizado com o jogador perto) ----------
	UPROPERTY()
	TArray<UTextRenderComponent*> Visores;
	TArray<FVector2D> VisorClima;           // (temperatura media, umidade media) de cada estufa
	float ProxVisor = 0.f;

	// ---------- som dos exaustores (so se existir o asset "exaustor") ----------
	UPROPERTY()
	TArray<UAudioComponent*> SonsExaustor;
	TArray<FVector> PosSomExaustor;

	// ---------- montagem ----------
	/** Constroi a estufa e publica o FEstufaInfo; devolve o indice dele em M->EstufasInfo. */
	int32 CriarEstufa(const FEstPlano& P);
	void CriarEstrutura(const FEstPlano& P, const TArray<float>& Xs, const TArray<float>& Zs, float ZFim);
	void CriarCobertura(const FEstPlano& P, const TArray<float>& Xs, float PortaX);
	void CriarZenital(const FEstPlano& P, const TArray<float>& Xs);
	void CriarPorta(const FEstPlano& P, float PortaX);
	void CriarManivela(float X, float Lado, float FrenteZ, float RoloY);
	void CriarPendurais(const FEstPlano& P, const TArray<float>& LinhasX);
	void CriarLuminarias(const FEstPlano& P, const TArray<float>& Xs, float Z0, float ZFim);
	void CriarExaustor(float VX, float MinZ, float Y);
	void CriarBancadas(const FEstPlano& P, const TArray<float>& Xs, float Z0, int32 NMod, float ZPlacas, FRandomStream& R, TArray<float>& LinhasX);
	void CriarBancadaModulo(const FEstPlano& P, float LX, float BZ, const FString& Dica, const TCHAR* CorLinha);
	void CriarVarais(const FEstPlano& P, const TArray<float>& Xs, float Z0, int32 NMod, FRandomStream& R);
	void CriarAreaServico(const FEstPlano& P, float PortaX, float ZPlacas);
	void CriarTermometro(const FEstPlano& P, float PortaX);
	void CriarArmadilhas(const FEstPlano& P, const TArray<float>& Xs, float Z0, float ZFim);
	void CriarNebulizacao(const FEstPlano& P, const TArray<float>& Xs, float Z0, float ZFim);
	void CriarFrente(const FEstPlano& P, float PortaX);
	void CriarRuaServico();

	// ---------- lotes ----------
	void CriarLotes();
	void CriarLoteVazio(int32 Lote);
	UInstancedStaticMeshComponent* NovaPecaLote(int32 Lote, int32 Malha, UMaterialInterface* Mat, bool bColisao, bool bSombra, const FString& Dica);
	UTextRenderComponent* TextoLote(int32 Lote, const FString& Texto, const FVector& Pos, float Tamanho, const FColor& Cor);
	int32 LoteDe(const UPrimitiveComponent* Alvo) const;
	void AtualizarPlacaLote(int32 Lote);
	void EsconderLote(int32 Lote);
	void ConstruirLote(int32 Lote, int32 Tipo, bool bAvisar);

	// ---------- pecas da area de servico ----------
	void CarrinhoDinamarques(float X, float Z, bool bAoLongoDeZ, const TArray<FString>& Plantas, int32 Semente);
	void Engradados(float X, float Z, int32 Pilhas, int32 Semente);
	void PaleteSubstrato(float X, float Z);
	void BancadaMudas(float X, float Z, bool bAoLongoDeZ, int32 Semente);

	// ---------- utilitarios ----------
	UMaterialInterface* FilmeEst(const FString& Tom, float Opacidade, float Brilho = 0.6f, float Rug = 0.3f);
	UMaterialInterface* TelaEst(const FString& Tom, float Passo);
	void Detalhe(float CX, float CY, float CZ, float SX, float SY, float SZ, UMaterialInterface* Mat, bool bSombra = false);
	void Peca(const FVector& CentroCm, const FRotator& Rot, const FVector& Escala, UMaterialInterface* Mat, int32 Malha = 0, bool bSombra = false);
	void Fio(const FVector& A, const FVector& B, float Raio, UMaterialInterface* Mat);
	UStaticMeshComponent* PecaMovel(USceneComponent* Pai, UStaticMesh* Malha, UMaterialInterface* Mat, const FVector& PosRel, const FRotator& RotRel, const FVector& Escala, bool bColisao, bool bSombra);
	void AnimarPortas(const FVector& Jogador, float Dt);
	void AnimarExaustores(const FVector& Jogador, float Dt);
	void AtualizarVisores(const FVector& Jogador, float Dt);
};
