#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Loja.generated.h"

class AMundoFlor;
class ACliente;
class UMaterialInterface;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UTextRenderComponent;
class UAudioComponent;
class UPrimitiveComponent;
class UPartesMoveis;
class ADeposito;
class AManuseaveis;
class AJogadorFP;
class AHUD;
class UCanvas;
class UFlorSave;
class UProceduralMeshComponent;
class ACaixaLoja;
class FBuqueGeo;

/**
 * Etapa 1: a loja da floricultura (predio, fachada, vitrines, caixa, decoracao) e os caminhos dos clientes
 * la dentro. O AMundoFlor chama Montar() no BeginPlay e usa as rotas abaixo para os clientes e a atendente.
 * Regras: as vitrines sao registradas com M->NovoModulo(..., true) + M->Plantar(...) (vasos do jogo);
 * o balcao precisa ter dica "Caixa" (o jogador cobra mirando nele).
 * O que se mexe (portas automaticas, plaquinha ABERTO/FECHADO, ventilador, relogio, sininho, luzes da
 * fachada a noite) e componente do proprio ator e anda no Tick.
 */
UCLASS()
class FLORICULTURAUNREAL_API ALojaFlor : public AActor
{
	GENERATED_BODY()

public:
	ALojaFlor();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

	// ---------- caminhos dos clientes (cm, coordenadas da Unreal) ----------
	FVector PontoNaRua() const;
	TArray<FVector> RotaVitrine(const FVector& CentroVitrine, const FVector& PosVaso) const;
	TArray<FVector> RotaAteCaixa(int32 PosFila, const FVector& De) const;
	FVector PosFila(int32 PosFila) const;
	TArray<FVector> RotaSaida(const FVector& De) const;
	FVector Balcao() const;
	FVector PosAtendente() const;
	FRotator GiroAtendente() const;
	/** Centro do tampo da mesa de montagem de buques (cm), para a etapa dos buques. */
	FVector MesaBuques() const;
	/** Chamado pelo jogo em cada venda (antes do cliente sair), para som/efeito no caixa. */
	void AoVender(ACliente* Cliente, bool bPeloAtendente);

	// ---------- partes que abrem, deposito e encomendas (chamados pelo AMundoFlor e pelo HUD) ----------
	/** Dica de uma parte interativa da loja ou do deposito (gaveta, porta, quadro...); vazio se nao e nenhuma. */
	FString DicaInterativa(const UPrimitiveComponent* Comp) const;
	/** E do jogador: abre/fecha a parte ou usa o quadro. true se tratou (o AMundoFlor nao faz mais nada). */
	bool UsarInterativo(const UPrimitiveComponent* Comp, AJogadorFP* Jogador);
	/** Tela do quadro de encomendas aberta (o HUD desenha so ela). */
	bool QuadroAberto() const;
	void DesenharQuadro(AHUD* Hud, UCanvas* Canvas);
	/** Encomendas pendentes no save (chamados em AMundoFlor::Salvar / Carregar). */
	void SalvarDeposito(UFlorSave* Save) const;
	void CarregarDeposito(const UFlorSave* Save);
	ADeposito* Deposito() const { return DepositoAtor; }
	/** Objetos de gaveta/armario que o jogador pega e leva para a mesa de montagem (Manuseaveis.h). */
	AManuseaveis* Manuseaveis() const { return ManuseaveisAtor; }
	UPartesMoveis* Partes() const { return PartesLoja; }

	// ---------- lugares reservados para o agente BUQUE (cm; X local aponta para fora da parede) ----------
	FTransform LugarQuadroPostits() const;
	FVector PontoQuadroPostits() const;
	FTransform LugarProntos() const;
	FVector PontoProntos() const;
	/** Abre as duas folhas da geladeira expositora por alguns segundos (cliente pegando um maco, por exemplo). */
	void AbrirGeladeira(float Segundos);

private:
	UPROPERTY()
	AMundoFlor* M;

	UPROPERTY()
	UPartesMoveis* PartesLoja = nullptr;
	UPROPERTY()
	ADeposito* DepositoAtor = nullptr;
	UPROPERTY()
	AManuseaveis* ManuseaveisAtor = nullptr;
	/** Balcao do caixa (Caixa.h, agente CAIXA): movel, PDV com tela, embalagens, placas e tapetes. */
	UPROPERTY()
	ACaixaLoja* CaixaAtor = nullptr;
	/** Objetos da bancada de buques (rolos de papel, porta-fitas, ferramentas, baldes, buques prontos...). */
	UPROPERTY()
	UProceduralMeshComponent* MalhaBancada = nullptr;
	/** Baldes de florista de exposicao (calcada, carrinho, geladeira, estante): uma malha so, uma secao por material. */
	UPROPERTY()
	UProceduralMeshComponent* MalhaBaldes = nullptr;
	/** Agua dos baldes (M_AguaSuperficie translucida ou M_Filme). */
	UPROPERTY()
	UMaterialInterface* AguaBaldes = nullptr;
	/** Geometria dos baldes sendo montada (so durante Montar; aponta para uma variavel local). */
	FBuqueGeo* GeoBaldes = nullptr;
	/** Etiquetas de preco dos baldes: texto do preco, item do catalogo (vazio = preco fixo), preco padrao e o desenhado. */
	UPROPERTY()
	TArray<UTextRenderComponent*> EtiquetaTextos;
	TArray<FString> EtiquetaItens;
	TArray<float> EtiquetaPadrao;
	TArray<int32> EtiquetaCentavos;
	float EtiquetaEspera = 0.f;      // s ate conferir os precos de novo
	int32 EtiquetaVersao = -1;       // versao da tabela de precos ja escrita nas etiquetas
	/** Alvos invisiveis dos baldes com etiqueta (mirar + C abre o preco da flor; uma instancia por balde). */
	UPROPERTY()
	UInstancedStaticMeshComponent* MiraBaldes = nullptr;
	int32 GavetaRegistradora = INDEX_NONE;
	TArray<int32> PortasGeladeira;

	// ---------- partes que se mexem (componentes do proprio ator) ----------
	UPROPERTY()
	USceneComponent* FolhaPortaE = nullptr;
	UPROPERTY()
	USceneComponent* FolhaPortaD = nullptr;
	UPROPERTY()
	USceneComponent* PortaFundos = nullptr;      // pivo da folha da porta dos fundos (dobradica)
	UPROPERTY()
	USceneComponent* Ventilador = nullptr;
	UPROPERTY()
	USceneComponent* Sininho = nullptr;
	UPROPERTY()
	USceneComponent* PonteiroHora = nullptr;
	UPROPERTY()
	USceneComponent* PonteiroMinuto = nullptr;
	UPROPERTY()
	USceneComponent* PlacaPivo = nullptr;
	UPROPERTY()
	UStaticMeshComponent* PlacaFrente = nullptr;
	UPROPERTY()
	UStaticMeshComponent* PlacaVerso = nullptr;
	UPROPERTY()
	UTextRenderComponent* PlacaTextoFora = nullptr;
	UPROPERTY()
	UTextRenderComponent* PlacaTextoDentro = nullptr;
	UPROPERTY()
	UMaterialInterface* MatAberto = nullptr;
	UPROPERTY()
	UMaterialInterface* MatFechado = nullptr;
	UPROPERTY()
	TArray<UPointLightComponent*> LuzesNoite;
	UPROPERTY()
	UAudioComponent* SomSino = nullptr;
	UPROPERTY()
	UAudioComponent* SomCaixa = nullptr;
	UPROPERTY()
	UAudioComponent* SomPapel = nullptr;

	// ---------- estado das partes moveis ----------
	FVector PortaBaseE = FVector::ZeroVector;
	FVector PortaBaseD = FVector::ZeroVector;
	float Abertura = 0.f;            // 0 fechada, 1 aberta
	float AberturaFundos = 0.f;      // porta dos fundos: 0 fechada, 1 aberta
	float InicioSino = -100.f;       // quando o sino tocou (s de jogo real)
	bool bPlacaAberta = true;        // o que a plaquinha mostra para a rua agora
	bool bPlacaAlvo = true;
	float PlacaGiro = 1.f;           // 0..1 durante a virada; 1 = parada
	int32 MinutoRelogio = -1;
	int32 EstadoNoite = -1;          // -1 ainda nao definido, 0 dia, 1 noite
	float PapelEm = -1.f;            // hora (s) para tocar o papel do embrulho depois da venda

	// Vitrines registradas: centro e direcao da frente (cm e vetor unitario da Unreal), para as rotas.
	TArray<FVector> VitCentro;
	TArray<FVector> VitFrente;

	// ---------- montagem ----------
	void Predio();
	void Fachada();
	void ToldoELetreiro();
	void Calcada();
	void Vitrines();
	void BalcaoDoCaixa();
	void FundoDaLoja();
	/** Mesa de montagem de buques: estrutura (com a dica que abre a montagem), objetos da florista e luz das pendentes. */
	void BancadaDeBuques();
	void EstanteDeBaldes();
	void Decoracao();
	void Iluminacao();
	void PartesMoveis();
	void PortaDosFundos();
	void GavetasDoBalcao();
	void ArmarioBaixo();
	void GavetasDaMesa();
	void PortasDaGeladeira();

	// ---------- partes que abrem (kit) ----------
	/**
	 * Gaveta: caixa aberta em cima (frente, fundo, laterais) presa a um pivo no centro da frente.
	 * Centro da frente em metros Unity; Frente = direcao (Unreal, unitaria) para onde ela sai; L x A x P em metros.
	 * Devolve o pivo (para pendurar o conteudo; coordenadas do conteudo em cm a partir do centro da frente).
	 */
	USceneComponent* NovaGaveta(const FString& Nome, const FString& Conteudo, float X, float Y, float Z, const FVector& Frente, float L, float A, float P, float Curso, UMaterialInterface* MatFrente, UMaterialInterface* MatCaixa, UMaterialInterface* MatPuxador, int32* OutIndice = nullptr);
	/** Item solto dentro de uma gaveta (no pivo). */
	void NaGaveta(USceneComponent* Gaveta, int32 Forma, const FVector& PosCm, const FRotator& Giro, const FVector& Escala, UMaterialInterface* Mat);
	/** Conteudo pronto de gaveta (tesouras, cartoes, dinheiro...). L, P, A da gaveta em cm. */
	void RecheioGaveta(USceneComponent* Gaveta, int32 Tipo, float L, float P, float A);

	// ---------- kit local (metros Unity, como o kit do AMundoFlor) ----------
	UMaterialInterface* Tinta(const TCHAR* CodigoCor, float Rug = 0.85f, float Metal = 0.f) const;
	UInstancedStaticMeshComponent* GrupoLoja(int32 Forma, UMaterialInterface* Mat, bool bColisao, bool bSombra) const;
	void Inst(int32 Forma, UMaterialInterface* Mat, const FTransform& T, bool bColisao = false, bool bSombra = true) const;
	void InstDica(int32 Forma, UMaterialInterface* Mat, const FTransform& T, const FString& Dica, bool bSombra = true) const;
	void Cubo(float CX, float CY, float CZ, float SX, float SY, float SZ, UMaterialInterface* Mat, bool bSombra = true) const;
	void CuboGiro(float CX, float CY, float CZ, float SX, float SY, float SZ, const FRotator& Giro, UMaterialInterface* Mat, bool bSombra = true) const;
	void Cilindro(float CX, float CY, float CZ, float Diam, float Alt, UMaterialInterface* Mat, bool bColisao = false, bool bSombra = true) const;
	void Haste(const FVector& A, const FVector& B, float RaioCm, UMaterialInterface* Mat, bool bSombra = false) const;
	void Maco(const FVector& Base, int32 Tipo, const TCHAR* CodigoCor, float Altura, int32 Semente) const;
	/**
	 * Balde de florista (BaldesExpo) com maco de hastes reais. Yaw = para onde fica a frente/etiqueta (graus, Unreal);
	 * Estilo: 0 zinco, 1 plastico, 2 esmaltado, -1 alterna zinco/esmaltado pela semente; AlturaMax: cm acima da base
	 * que as flores nao passam (0 = livre); PrecoPadrao > 0 poe a etiqueta de preco por haste (lido da tabela de precos).
	 */
	void BaldeComFlores(const FVector& Base, int32 Tipo, const TCHAR* CodigoCor, int32 Semente, float Escala = 1.f, float Yaw = 0.f,
		int32 Estilo = -1, float AlturaMax = 0.f, float PrecoPadrao = 0.f, float FolgaTras = 0.f);
	/** Confere os precos da tabela e reescreve so as etiquetas que mudaram. */
	void AtualizarEtiquetas();
	void Regador(const FVector& Base, float Yaw, UMaterialInterface* Mat) const;
	void PlantaPendurada(float X, float Z, float AltPote, const FString& Especie, float Escala, int32 Semente) const;
	/** Texto 3D proprio (Pos em cm relativo ao Pai ou a raiz). Alinhamento: 0 esquerda, 1 centro, 2 direita. */
	UTextRenderComponent* Escrever(const FString& Txt, const FVector& Pos, const FRotator& Giro, float Tamanho, const FColor& CorTexto, int32 Alinhamento = 1, USceneComponent* Pai = nullptr);
	UStaticMeshComponent* Peca(USceneComponent* Pai, int32 Forma, const FVector& PosCm, const FRotator& Giro, const FVector& Escala, UMaterialInterface* Mat);
	USceneComponent* Pivo(USceneComponent* Pai, const FVector& PosCm);
	UPointLightComponent* NovaLuz(const FVector& PosCm, float Candelas, float RaioCm, const FLinearColor& CorLuz, bool bSombra);

	// ---------- tick ----------
	void AtualizarPortas(float Dt, float Agora);
	void AtualizarPortaFundos(float Dt);
	void AtualizarPlaca(float Dt);
	void MostrarPlaca(bool bAberta);
	void AtualizarRelogio();
	void AtualizarNoite();

	// ---------- rotas ----------
	FVector PontoNaFrente(const FVector& CentroVitrine, const FVector& PosVaso) const;
	int32 ZonaDe(const FVector& P) const;
};
