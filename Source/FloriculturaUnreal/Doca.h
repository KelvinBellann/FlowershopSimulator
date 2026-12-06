#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Doca.generated.h"

class AMundoFlor;
class ACliente;
class ACaminhao;
class UStaticMesh;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UPrimitiveComponent;
class UMaterialInterface;
class UAudioComponent;
class USpotLightComponent;
class UPointLightComponent;
class UBoxComponent;
class UPostProcessComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class FBoolProperty;

// ======================= caminhos (sem fisica) =======================

/** Trecho de caminho no chao: Bezier cubica em metros (coordenadas Unity: X = x, Y = z), com tabela de comprimento. */
struct FDocaTrecho
{
	static constexpr int32 Amostras = 16;
	FVector2f P[4];
	float Inicio = 0.f;                  // distancia acumulada no comeco do trecho (m)
	float Comprimento = 0.f;             // m
	float VelMax = 4.f;                  // m/s
	int32 Seta = 0;                      // pisca: 0 nenhum, 1 direita, -1 esquerda, 2 alerta
	float Tabela[Amostras + 1] = {};     // comprimento acumulado em cada amostra de t

	FVector2f Ponto(float T) const;
	FVector2f Tangente(float T) const;
	float TPorDistancia(float SLocal) const;
};

/** Caminho feito de trechos, andado so para frente ou so de re (a direcao do veiculo segue a tangente). */
struct FDocaRota
{
	TArray<FDocaTrecho> Trechos;
	float Total = 0.f;
	bool bRe = false;

	void Limpar(bool bDeRe);
	void Bezier(const FVector2f& A, const FVector2f& B, const FVector2f& C, const FVector2f& D, float Vel, int32 Seta);
	void Reta(const FVector2f& A, const FVector2f& B, float Vel, int32 Seta);
	/** Curva de 90 graus (quarto de circulo) de A, andando na direcao DirA, ate B, saindo na direcao DirB. */
	void Curva(const FVector2f& A, const FVector2f& DirA, const FVector2f& B, const FVector2f& DirB, float Vel, int32 Seta);
	/** Ponto e direcao do movimento a S metros do comeco; devolve o indice do trecho. */
	int32 Avaliar(float S, FVector2f& Pos, FVector2f& Dir) const;
	/** Maior velocidade em S que ainda respeita o limite dos trechos seguintes freando com Desacel (m/s2). */
	float Limite(float S, float Desacel) const;
};

// ======================= estado da logistica =======================

/** Fase de uma viagem de caminhao (chegada, manobra, carga e saida). */
enum class EDocaFase : uint8 { Livre, Rodando, EsperaFaixa, Pausa, AbrindoPortas, Encostado, Carregando, Pronto, FechandoPortas, EsperaSaida };

/** Uma viagem: o caminhao, a baia, a perna do caminho e a carga. */
struct FDocaViagem
{
	bool bAtiva = false;
	ACaminhao* Caminhao = nullptr;   // vem da Frota (UPROPERTY no ADoca)
	int32 Tipo = 0;
	int32 Baia = 0;
	int32 Perna = 0;
	int32 ProximaPerna = 0;
	EDocaFase Fase = EDocaFase::Livre;
	float S = 0.f;                         // metros andados na perna
	float Vel = 0.f;                       // m/s (sempre >= 0, a perna diz se e de re)
	float Acel = 0.f;                      // m/s2 no sentido de "para frente" do caminhao
	float Curv = 0.f;                      // rad/m (para o volante e as rodas)
	float Rumo = 0.f;                      // yaw Unreal em radianos
	FVector2f Pos = FVector2f::ZeroVector;
	FVector2f Frente = FVector2f(1.f, 0.f);
	float Timer = 0.f;
	float Portas = 0.f;
	float Espera = 0.f;                    // minutos de jogo esperando vasos prontos
	bool bAvisouEspera = false;
	bool bCarregou = false;
	bool bReservouFaixa = false;
	float ProximoAvisoJogador = 0.f;       // Relogio (s) a partir do qual pode avisar de novo que o jogador atrapalha
	int32 Vasos = 0;
	int32 Racks = 0;
	float Valor = 0.f;
	int32 Seta = 0;
	TArray<UStaticMesh*> Malhas;           // malhas dos vasos carregados (as instancias ficam nos grupos do mundo)
};

/** Baia de carga: niveladora, semaforo, calco, luz de doca e pedidos para a paleteira. */
struct FDocaBaia
{
	int32 Viagem = INDEX_NONE;
	float Nivel = 0.f;                     // 0 recolhida, 1 apoiada no piso do bau
	float NivelAlvo = 0.f;
	float NivelAplicado = -1.f;
	float PisoCaminhao = 1.2f;             // altura do piso do bau encostado (m)
	int32 RacksPedidos = 0;                // racks que o caminhao encostado vai levar
	int32 ProximoRack = 0;                 // proximo rack que a paleteira vai buscar
	int32 RacksEntregues = 0;
	float PedidoDesde = 0.f;
	bool bVermelho = false;
	bool bLuzDoca = false;
	bool bCalco = false;
	bool bAplicado = false;
	float Braco = 0.f;                     // luz de doca articulada: 0 recolhida, 1 aberta mirando o bau
	float BracoAplicado = -1.f;
	FString Dica;
};

/** O que a paleteira eletrica esta fazendo. */
enum class EDocaPal : uint8 { Parada, Andando, Pegando, Soltando, Manobra };

struct FDocaPaleteira
{
	EDocaPal Estado = EDocaPal::Parada;
	int32 Etapa = 0;                       // indice em Etapas
	int32 Baia = INDEX_NONE;
	int32 Rack = 0;
	float S = 0.f;
	float Vel = 0.f;
	float Timer = 0.f;
	float Garfo = 0.f;                     // 0 baixo, 1 levantado
	float Pisca = 0.f;
	bool bGiroAceso = false;
	bool bSom = false;
	FVector2f Pos = FVector2f::ZeroVector;
	FVector2f Frente = FVector2f(0.f, -1.f);
	FDocaRota Etapas[5];
};

/** Vaso desenhado no expositor de racks da plataforma. */
struct FDocaVasoExpo
{
	int32 Grupo = 0;
	int32 Inst = INDEX_NONE;
	FTransform Lugar;
};

// ======================= caminhao =======================

/**
 * Caminhao bau (VUC estilo Daily de capo curto; toco e truck cara-chata estilo Delivery/Accelo) modelado em malhas
 * procedurais (Doca.cpp, trecho CAMINHAO_GEO): cabine com para-brisa e janelas de vidro, colunas, retrovisores com
 * braco, para-sol, farois com lente, LED e seta, grade com emblema, para-choque com degrau, chassi com longarinas,
 * tanque, protecao lateral, para-lamas e apara-barros, rodas com pneu, aro e porcas (rodado duplo atras no toco e no
 * truck), bau de aluminio (seco com colunas ou refrigerado com unidade de frio), portas traseiras com dobradicas,
 * travas e faixas refletivas, adesivo com logo de flor, placas Mercosul e motorista sentado. Poucos componentes por
 * caminhao (uma malha por peca que mexe, uma secao por material). Nao tem Tick proprio: a doca move e anima.
 */
UCLASS()
class FLORICULTURAUNREAL_API ACaminhao : public AActor
{
	GENERATED_BODY()

public:
	ACaminhao();

	void Montar(AMundoFlor* Mundo, int32 QualTipo, int32 QualEmpresa, int32 Semente);
	void Ativar(bool bLigar);
	/** Pivo no meio do eixo traseiro (metros, coordenadas Unity x,z) e direcao da frente (unitaria). */
	void Pousar(const FVector2f& PosM, const FVector2f& FrenteM);
	/** VelM: m/s reais (negativa de re); Curv: rad/m; Acel: m/s2 no sentido da frente. */
	void Animar(float Dt, float VelM, float CurvM, float AcelM, bool bDeRe, int32 ModoSeta, bool bNoiteAgora);
	void Portas(float Alfa);
	void FreioAr();
	void LimparCarga();
	/** Prepara os grupos das malhas que vao entrar (cria so as que faltam). */
	void PrepararCarga(const TArray<UStaticMesh*>& Malhas);
	/** Centro da base do rack Indice dentro do bau (cm, local). */
	FVector RackLocal(int32 Indice, int32 Total) const;
	void PorRack(int32 Indice, int32 Total, const TArray<UStaticMesh*>& Malhas, int32 Inicio, int32 Num);
	UPrimitiveComponent* AlvoDica() const;
	FString Nome() const;
	/** Ponto (cm, mundo) dentro do bau ou na soleira das portas traseiras (o jogador ficaria preso ao fechar). */
	bool NoBau(const FVector& PontoCm) const;
	/** Ponto (cm, mundo) no corredor a frente do para-choque (ou atras do bau, de re) ate AlcanceCm. */
	bool NoCaminho(const FVector& PontoCm, float RaioCm, float AlcanceCm, bool bDeRe) const;

	int32 Tipo = 0;
	int32 Empresa = 0;
	bool bEmUso = false;

private:
	UPROPERTY()
	AMundoFlor* M;

	UPROPERTY()
	USceneComponent* Raiz;

	/** Carroceria (balanca um pouco ao frear e nas curvas); as rodas ficam na Raiz. */
	UPROPERTY()
	USceneComponent* Corpo;

	UPROPERTY()
	TArray<USceneComponent*> Rodas;

	UPROPERTY()
	USceneComponent* PortaE;

	UPROPERTY()
	USceneComponent* PortaD;

	UPROPERTY()
	TArray<UPrimitiveComponent*> LuzesFreio;

	UPROPERTY()
	TArray<UPrimitiveComponent*> LuzesRe;

	UPROPERTY()
	TArray<UPrimitiveComponent*> SetasE;

	UPROPERTY()
	TArray<UPrimitiveComponent*> SetasD;

	UPROPERTY()
	USceneComponent* Cabeca;

	UPROPERTY()
	USceneComponent* Volante;

	UPROPERTY()
	UBoxComponent* Alvo;

	/** Colisao solida (so canal Pawn): caixas simples de cabine, chassi, bau oco e folhas das portas. */
	UPROPERTY()
	TArray<UBoxComponent*> Solidos;

	UPROPERTY()
	UAudioComponent* SomLenta;

	UPROPERTY()
	UAudioComponent* SomRodando;

	UPROPERTY()
	UAudioComponent* SomRe;

	UPROPERTY()
	UAudioComponent* SomFreio;

	UPROPERTY()
	USpotLightComponent* Farois;

	UPROPERTY()
	UInstancedStaticMeshComponent* Fumaca;

	UPROPERTY()
	UInstancedStaticMeshComponent* RackMetal;

	UPROPERTY()
	UInstancedStaticMeshComponent* RackPreto;

	UPROPERTY()
	TMap<UStaticMesh*, UInstancedStaticMeshComponent*> Vasos;

	UPROPERTY()
	UMaterialInterface* MatFreioAceso;
	UPROPERTY()
	UMaterialInterface* MatFreioApagado;
	UPROPERTY()
	UMaterialInterface* MatLanterna;
	UPROPERTY()
	UMaterialInterface* MatReAceso;
	UPROPERTY()
	UMaterialInterface* MatReApagado;
	UPROPERTY()
	UMaterialInterface* MatSetaAcesa;
	UPROPERTY()
	UMaterialInterface* MatSetaApagada;

	TArray<bool> RodaDianteira;
	TArray<float> IdadeFumaca;
	TArray<FVector> PosFumaca;
	TArray<FVector> VentoFumaca;
	int32 ProximaFumaca = 0;
	float RelogioFumaca = 0.f;
	float GiroRodas = 0.f;
	float Esterco = 0.f;
	float Arfagem = 0.f;
	float Rolagem = 0.f;
	float CabecaYaw = 0.f;
	float Pisca = 0.f;
	float Parado = 0.f;
	int32 EstadoLuzes = -1;   // bits: 1 freio, 2 re, 4 seta E, 8 seta D, 16 noite
	bool bSomLigado = false;
	bool bReTocando = false;
	FVector2f UltimaPos = FVector2f::ZeroVector;

	/** Componente de malha procedural preso em Pai (sem colisao). */
	UProceduralMeshComponent* NovaMalha(USceneComponent* Pai, bool bSombra);
	/** Caixa invisivel que barra o jogador (canal Pawn), presa em Pai; centro e meias medidas em cm. */
	UBoxComponent* NovaColisao(USceneComponent* Pai, const FVector& CentroCm, const FVector& MeiaCm);
	USceneComponent* Pivo(USceneComponent* Pai, const FVector& PosCm, const FRotator& Giro = FRotator::ZeroRotator);
	void Letreiro(USceneComponent* Pai, const FString& Texto, const FVector& PosCm, const FRotator& Giro, float Tamanho, const FColor& Cor);
	UAudioComponent* NovoSom(const TCHAR* NomeSom, const FVector& PosCm, float Volume, float Alcance);
	UInstancedStaticMeshComponent* GrupoVaso(UStaticMesh* Malha);
	/** Pivo da roda na Raiz (gira e, na frente, vira); devolve a malha para receber a geometria. */
	UProceduralMeshComponent* MontarRoda(const FVector& CentroCm, bool bDianteira);
	/** Pivos da cabeca (vira para olhar) e do volante (na coluna inclinada) do motorista; devolve as malhas. */
	void MontarMotorista(const FVector& PosCabeca, const FVector& PosColuna, const FRotator& GiroColuna, UProceduralMeshComponent*& MalhaCabeca,
		UProceduralMeshComponent*& MalhaVolante);
	void AtualizarFumaca(float Dt, float Pe);
};

// ======================= doca =======================

/**
 * Etapa 4: doca de caminhoes. Patio de concreto com plataforma coberta de duas baias (niveladoras, calcos, semaforos,
 * para-choques, faixas zebradas, balizadores, luz de doca), camara fria, racks de vasos prontos e uma paleteira
 * eletrica com operador. Caminhoes de tres tamanhos chegam pela rua nos horarios do atacado, entram pela estrada de
 * cascalho, dao re ate a baia, recebem os racks (M->CarregarAtacado) e saem pela saida do patio para a rua.
 */
UCLASS()
class FLORICULTURAUNREAL_API ADoca : public AActor
{
	GENERATED_BODY()

public:
	ADoca();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

private:
	UPROPERTY()
	AMundoFlor* M;

	/** Dois caminhoes de cada tipo, criados uma vez e reaproveitados. */
	UPROPERTY()
	TArray<ACaminhao*> Frota;

	/** Carros da Paisagem (so leitura: posicao e visibilidade) para o caminhao nao passar por cima deles. */
	UPROPERTY()
	TArray<USceneComponent*> CarrosRua;

	UPROPERTY()
	ACliente* Operador;

	UPROPERTY()
	USceneComponent* Paleteira;

	UPROPERTY()
	USceneComponent* Garfos;

	UPROPERTY()
	USceneComponent* RackMovel;

	UPROPERTY()
	UInstancedStaticMeshComponent* RackMovelMetal;

	UPROPERTY()
	UInstancedStaticMeshComponent* RackMovelPreto;

	UPROPERTY()
	TMap<UStaticMesh*, UInstancedStaticMeshComponent*> RackMovelVasos;

	UPROPERTY()
	UStaticMeshComponent* Giroflex;

	UPROPERTY()
	UAudioComponent* SomPaleteira;

	UPROPERTY()
	TArray<USceneComponent*> Niveladoras;

	UPROPERTY()
	TArray<USceneComponent*> Labios;

	/** Duas por baia: [baia * 2] vermelha, [baia * 2 + 1] verde. */
	UPROPERTY()
	TArray<UStaticMeshComponent*> Semaforos;

	UPROPERTY()
	TArray<UStaticMeshComponent*> Calcos;

	/** Componentes que mostram a dica de cada baia (AlvosBaiaIndice diz de qual baia e cada um). */
	UPROPERTY()
	TArray<UPrimitiveComponent*> AlvosBaia;

	/** Luz de doca de cada baia (spot com sombra, presa na cabeca do braco articulado). */
	UPROPERTY()
	TArray<USpotLightComponent*> LuzesDoca;

	/** Braco articulado de cada baia: ombro (gira no poste), cotovelo e cabeca da lampada. */
	UPROPERTY()
	TArray<USceneComponent*> Ombros;

	UPROPERTY()
	TArray<USceneComponent*> Cotovelos;

	UPROPERTY()
	TArray<USceneComponent*> Cabecas;

	UPROPERTY()
	TArray<UStaticMeshComponent*> LentesDoca;

	/** Projetores dos postes do patio (spots), acesos so a noite. */
	UPROPERTY()
	TArray<UPointLightComponent*> LuzesNoite;

	/** Lentes dos projetores do patio (emissivo trocado a noite). */
	UPROPERTY()
	TArray<UStaticMeshComponent*> Luminarias;

	/** High bays do galpao: luz real e lente de cada luminaria (GalpaoVigia diz quais ficam acesas de madrugada). */
	UPROPERTY()
	TArray<USpotLightComponent*> LuzesGalpao;

	UPROPERTY()
	TArray<UStaticMeshComponent*> LentesGalpao;

	UPROPERTY()
	UStaticMeshComponent* FaixaFace;

	/** Volume de pos-processo da doca coberta (a caixa da a forma do volume). */
	UPROPERTY()
	UBoxComponent* VolumeDoca;

	UPROPERTY()
	UPostProcessComponent* PosDoca;

	UPROPERTY()
	TArray<UInstancedStaticMeshComponent*> ExpoGrupos;

	UPROPERTY()
	UInstancedStaticMeshComponent* ExpoArmacao;

	/** Paredes invisiveis dos guarda-corpos da rampa (so o canal Pawn: jogador e carrinho nao passam entre os postes). */
	UPROPERTY()
	TArray<UBoxComponent*> RampaBarreiras;

	UPROPERTY()
	UMaterialInterface* MatVermelhoAceso;
	UPROPERTY()
	UMaterialInterface* MatVermelhoApagado;
	UPROPERTY()
	UMaterialInterface* MatVerdeAceso;
	UPROPERTY()
	UMaterialInterface* MatVerdeApagado;
	UPROPERTY()
	UMaterialInterface* MatLampadaAcesa;
	UPROPERTY()
	UMaterialInterface* MatLampadaApagada;
	UPROPERTY()
	UMaterialInterface* MatGiroAceso;
	UPROPERTY()
	UMaterialInterface* MatGiroApagado;
	UPROPERTY()
	UMaterialInterface* MatLedAceso;
	UPROPERTY()
	UMaterialInterface* MatLedApagado;
	UPROPERTY()
	UMaterialInterface* MatFaixaAcesa;
	UPROPERTY()
	UMaterialInterface* MatFaixaApagada;
	/** Painel difusor das claraboias: o brilho acompanha a luz do dia. */
	UPROPERTY()
	UMaterialInstanceDynamic* MatClaraboia;

	// ---------- estado ----------
	TArray<FDocaRota> Rotas;               // [tipo][baia][perna]
	TArray<FDocaViagem> Viagens;           // no maximo duas ativas
	TArray<FDocaBaia> Baias;
	TArray<int32> AlvosBaiaIndice;
	TArray<float> PendentesHora;           // caminhoes agendados que ainda nao sairam para a rua
	TArray<float> PendentesIdade;          // minutos de jogo de atraso
	TArray<FDocaVasoExpo> ExpoVasos;
	TArray<FString> DicasCaminhao;
	FDocaPaleteira Pal;
	FBoolProperty* PropFaixaReservada = nullptr;
	int32 DonoPatio = INDEX_NONE;          // viagem que esta manobrando no patio (uma por vez)
	int32 ProntosCache = 0;
	int32 ExpoVisiveis = -1;
	float HoraAnterior = -1.f;
	float Relogio = 0.f;                   // segundos reais desde o comeco
	float ProximaLeitura = 0.f;
	float ProximaDica = 0.f;
	float ProximoExpo = 0.f;
	int32 NoiteAplicada = -1;
	int32 ExpedienteAplicado = -1;
	float ClaraboiaAplicada = -1.f;
	TArray<bool> GalpaoVigia;
	bool bMontada = false;

	// ---------- montagem ----------
	void Solido(UMaterialInterface* Mat, float CX, float CY, float CZ, float SX, float SY, float SZ, const FRotator& Giro = FRotator::ZeroRotator, bool bColisao = true, bool bSombra = true, int32 Malha = 0);
	UStaticMeshComponent* Peca(USceneComponent* Pai, int32 Malha, UMaterialInterface* Mat, const FVector& PosCm, const FVector& Escala, const FRotator& Giro = FRotator::ZeroRotator, bool bAlvo = false);
	USceneComponent* Pivo(USceneComponent* Pai, const FVector& PosCm, const FRotator& Giro = FRotator::ZeroRotator);
	void TextoChao(const FString& Texto, float X, float Z, float Yaw, float Tamanho, const FColor& Cor, float Y = 0.03f);
	void SetaPintada(float X, float Z, float Yaw, UMaterialInterface* Tinta, float Y = 0.026f);
	void Patio();
	void Plataforma();
	/** Rampa de concreto para os carrinhos de flores (plataforma -> patio, lado das estufas; NBR 9050). */
	void Rampa();
	/**
	 * Corrimao duplo (0,92 e 0,70 m) amarelo ao longo de uma linha de pontos (metros Unity: X = x, Y = altura do piso,
	 * Z = z). Lado 1: o lado de dentro (onde ficam os corrimaos) e a esquerda de quem anda do primeiro ponto ao ultimo;
	 * -1 a direita. bGuarda: guarda-corpo de 1,10 m com travessa e parede invisivel (canal Pawn). Prolonga: m de corrimao
	 * reto alem do primeiro/ultimo ponto (NBR 9050: 0,30 m).
	 */
	void RampaCorrimao(const TArray<FVector>& Pontos, float Lado, bool bGuarda, float ProlongaIni, float ProlongaFim);
	void Cobertura();
	void CamaraFria();
	void BaiasDeCarga();
	void Sinalizacao();
	void Iluminacao();
	void PosProcesso();
	USpotLightComponent* NovoSpot(USceneComponent* Pai, const FVector& PosCm, const FRotator& Giro, float LumensJogo, float ConeInt, float ConeExt, float RaioCm, const FLinearColor& CorLuz, bool bSombra);
	void PosicionarBraco(int32 Baia, float Alfa);
	void Expositor();
	void CriarPaleteira();
	void CriarFrota();
	void CriarRotas();
	void AcharCarros();

	// ---------- logistica ----------
	FDocaRota& Rota(int32 Tipo, int32 Baia, int32 Perna);
	void Agenda(float Dt, int32 Vel);
	void Despachar();
	int32 Disponiveis() const;
	int32 EscolherTipo() const;
	void AtualizarViagem(int32 Idx, float Dt, float DtMov);
	void Andar(int32 Idx, float DtP, float Dt);
	void Posicionar(FDocaViagem& V, float DtP, float Dt);
	void IniciarPerna(int32 Idx, int32 Perna);
	void FimDaPerna(int32 Idx);
	void Encostar(int32 Idx);
	void Encostado(int32 Idx, float DtJogo);
	void Terminar(int32 Idx);
	void ReservarFaixa(FDocaViagem& V, bool bReservar);
	bool FaixaLivre(int32 Faixa, float X0, float X1) const;
	float VelSeguindo(float XFrente) const;
	bool PosJogador(FVector& Pos) const;
	bool JogadorNaFrente(const FDocaViagem& V, bool bDeRe) const;
	bool JogadorNoBau(const FDocaViagem& V) const;
	void AvisarJogador(FDocaViagem& V, const FString& Texto);
	void AtualizarBaias(float DtMov);
	void AtualizarPaleteira(float Dt, float DtCarga);
	void PlanejarViagemPaleteira(int32 Baia);
	void PousarPaleteira();
	void EncherRackMovel(const TArray<UStaticMesh*>& Malhas, int32 Inicio, int32 Num);
	UInstancedStaticMeshComponent* GrupoRackMovel(UStaticMesh* Malha);
	float AlturaPaleteira(float X, float Z) const;
	void AtualizarDicas();
	void AtualizarExpositor();
	void AtualizarNoite(bool bForcar);
	FString TextoBaia(int32 Baia) const;
	static bool EhNoite(float Hora);
};
