#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cliente.generated.h"

class AMundoFlor;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UProceduralMeshComponent;
class UCapsuleComponent;
class UTextRenderComponent;
class USkeletalMeshComponent;
class UAnimPessoa;

/** O que a pessoa esta fazendo (quem decide e a AClientela; aqui so o corpo, o caminho e os gestos). */
enum class EEstadoCliente : uint8
{
	IndoVitrine,      // indo pegar o que escolheu (vaso na vitrine, maco na geladeira)
	Escolhendo,       // parado na frente do item decidindo
	IndoCaixa,        // andando para o lugar dele na fila
	NaFila,           // esperando na fila do caixa
	Saindo,           // indo embora pela porta
	Funcionario,      // ajudante ou operador (nao e cliente)
	Olhando,          // passeando pela loja, olhando vitrines antes de decidir
	EsperandoBuque    // fez o pedido e espera o buque ficar pronto dentro da loja
};

/** O que o cliente veio buscar. */
enum class EDesejo : uint8 { Vaso, Maco, Buque, Retirar };
enum class EPersonalidade : uint8 { Paciente, Apressado, Indeciso };
enum class EIdade : uint8 { Jovem, Adulto, Idoso };

/** Gesto da parte de cima do corpo (dura alguns segundos e volta ao normal). */
enum class EGesto : uint8 { Nenhum, Falar, Acenar, Palmas, Polegar, Decepcao, Bravo, Relogio, Celular, Escrever, Cobrar, Alcancar, Agachar, Entregar, Varrer, Regar };

/** O que esta nas maos (Sacola: so a pose da sacola pendurada; o vaso dentro dela continua sendo EPega::Vaso). */
enum class EPega : uint8 { Nada, Vaso, Maco, Buque, Vassoura, Regador, PostIt, Sacola };

/** Como o item comprado sai da loja (depois de pagar). */
enum class EEmbrulho : uint8 { Nenhum, Papel, Sacola };

/**
 * Uma pessoa. Se as malhas realistas foram importadas (Content/Python/etapa_pessoas.py, gerador/pessoas), usa uma
 * delas (USkeletalMeshComponent + UAnimPessoa em CorpoPessoa.h, montagem em ClienteMalha.cpp) com a mesma animacao
 * procedural aplicada nos ossos; senao, o corpo feito por codigo descrito abaixo.
 * Corpo feito por codigo (sem assets): proporcoes humanas (cabeca ~1/7,5 da altura, medidas de Drillis e
 * Contini), corpo com volumes suaves (tronco e saia em malha procedural de revolucao, membros em elipsoides),
 * roupas em camadas, cabelo, rosto com olhos, sobrancelhas e boca que mudam com o humor.
 * Animacao procedural barata: caminhada com quadril, joelho e tornozelo (curvas de marcha reais, pe no chao pela
 * perna de apoio), balanco de braco e contra-rotacao do tronco, respiracao, troca de apoio parado, piscar, olhar
 * para alvos, gestos (falar, acenar, palmas, polegar, ombros, relogio, celular, escrever, cobrar, varrer, regar).
 * Longe da camera ou fora da tela a animacao roda com menos frequencia.
 */
UCLASS()
class FLORICULTURAUNREAL_API ACliente : public AActor
{
	GENERATED_BODY()

public:
	ACliente();
	virtual void Tick(float Dt) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Motivo) override;

	/** Monta o corpo. Mesma semente = mesma pessoa (cliente que volta para retirar o buque). */
	void Montar(AMundoFlor* Mundo, int32 SementeCorpo, bool bFuncionario);
	/** Capsula invisivel que a mira do jogador acerta (so canal Visibility; ninguem tromba nela). */
	void AtivarToque();
	UPrimitiveComponent* Toque() const;

	// ---------- caminhar ----------
	void Ir(const TArray<FVector>& Pontos);
	bool Parado() const { return Caminho.Num() == 0; }
	/** Vira o corpo para o alvo (suave). */
	void Olhar(const FVector& Alvo);
	/** Vira so a cabeca para o alvo por alguns segundos (vitrines, o atendente...). */
	void OlharCabeca(const FVector& Alvo, float Segundos);
	/** Multiplica a velocidade de caminhada (vassoura: devagar). */
	void RitmoAndar(float Fator) { FatorAndar = Fator; }

	// ---------- convivencia: desvio local entre pessoas (Cliente.cpp, "desvio") ----------
	/**
	 * Gargalo de fila unica (a porta da loja): segmento A-B no chao (cm), A do lado de dentro, B do lado da rua.
	 * Quem vai atravessar espera se alguem vem no sentido contrario la dentro; quem sai tem a vez. Vale para todos.
	 */
	static void DefinirGargalo(const FVector& A, const FVector& B, float Raio);
	/** Velocidade real no chao (cm/s) do ultimo quadro: os outros usam para prever e desviar. */
	FVector Velocidade() const { return VelMundo; }
	/** Esperando para passar (porta, alguem parado no caminho) ha quantos segundos. */
	float TempoBloqueado() const { return TempoEsperando; }

	// ---------- maos: o objeto de verdade (mesma malha e escala do mundo) acompanha os ossos das maos ----------
	/** Vaso nas duas maos: a malha da instancia da prateleira (especie e cor) na escala com que estava la (1:1). */
	void Segurar(UStaticMesh* Malha, float Escala);
	/** Maco de flores de corte numa mao, flores para cima (hastes reais do item, HastesCorte). */
	void SegurarMaco(const FLinearColor& Cor, int32 Hastes);
	/** Buque pronto numa mao (cabecas reais das flores do pedido). */
	void SegurarBuque(const FLinearColor& Papel, const TArray<FLinearColor>& Flores);
	/** Vassoura, regador (pela alca), post-it ou Nada. */
	void SegurarFerramenta(EPega Qual);
	void Soltar();
	EPega Pega() const { return PegaAtual; }
	/** Depois de pagar: vaso pequeno vai na sacola kraft, grande e maco vao embrulhados em papel kraft. */
	void Embrulhar(EEmbrulho Tipo);
	EEmbrulho Embrulho() const { return EmbrulhoAtual; }
	/** Poe o que segura no balcao (Ponto = tampo, cm; Lado = direcao do comprimento para o que fica deitado). */
	void PousarNoBalcao(const FVector& Ponto, const FVector& Lado);
	/** Pega de volta do balcao (com o embrulho que estiver). */
	void PegarDoBalcao();
	/** O item esta (ou esta indo) para o balcao. */
	bool ItemNoBalcao() const { return bNoBalcao || TrocaBalcao > 0; }
	/** Maos ocupadas com o que comprou (gestos de braco ficam so na cabeca e no rosto). */
	bool MaosCheias() const;
	/**
	 * Acessorio comprado junto (APrecos::VendaCasada, Ids do CatalogoAcessorios): vai na mao esquerda ate a saida.
	 * regador_* pela alca, vaso_vazio (cachepo) pela borda, adubo, cartao, sacola_presente (qualquer outro Id).
	 */
	void LevarAcessorio(const FString& Id, const FLinearColor& Cor);

	// ---------- expressao ----------
	void Gesto(EGesto Qual, float Segundos);
	bool EmGesto() const { return GestoAtual != EGesto::Nenhum; }
	/** Termina o gesto atual suavemente (0,25 s). */
	void PararGesto() { if (GestoAtual != EGesto::Nenhum) GestoDur = FMath::Min(GestoDur, GestoT + 0.25f); }
	/** Balao de fala 3D acima da cabeca; a boca mexe enquanto fala. */
	void Falar(const FString& Texto, float Segundos = 3.f);
	/** Humor do rosto: -1 bravo/triste, 0 neutro, 1 feliz. */
	void Humor(float Valor) { HumorAlvo = FMath::Clamp(Valor, -1.f, 1.f); }
	/** Reacao ao receber o buque (nota 0..100): rosto, gesto e fala. */
	void Reagir(float Nota);

	// ---------- estado usado pela AClientela ----------
	EEstadoCliente Estado = EEstadoCliente::IndoVitrine;
	EDesejo Desejo = EDesejo::Vaso;
	EPersonalidade Personalidade = EPersonalidade::Paciente;
	EIdade Idade = EIdade::Adulto;
	bool bFeminino = false;
	bool bEhFuncionario = false;
	FString Nome;
	int32 Semente = 0;
	int32 Vaso = INDEX_NONE;
	float Espera = 0.f;
	float Paciencia = 70.f;
	bool bCartao = true;
	int32 PosFila = 0;
	/** 0..1: cai com fila longa e atraso; define o rosto e a gorjeta. */
	float Satisfacao = 0.8f;
	/** Quanto pretende gastar num buque (R$), a ocasiao e a cor preferida (lidos pelo ABuques::NovoPedido). */
	float Orcamento = 80.f;
	FString Ocasiao;
	FString CorPreferida;
	int32 PedidoBuque = INDEX_NONE;
	/** Maco de flores de corte: item do CatalogoBuque, quantas hastes e o preco combinado. */
	FString ItemMaco;
	int32 HastesMaco = 0;
	float PrecoItem = 0.f;
	/** Passeio: onde parar (cm) e para onde olhar em cada parada. */
	TArray<FVector> PasseioPe;
	TArray<FVector> PasseioVer;
	int32 Etapa = 0;
	float Relogio = 0.f;
	bool bMudouIdeia = false;
	bool bCumprimentado = false;
	bool bReclamou = false;

private:
	// ---------- componentes ----------
	UPROPERTY()
	USceneComponent* Raiz;
	UPROPERTY()
	USceneComponent* Corpo = nullptr;
	UPROPERTY()
	USceneComponent* Pelve = nullptr;
	UPROPERTY()
	USceneComponent* Tronco = nullptr;
	UPROPERTY()
	USceneComponent* Pescoco = nullptr;
	UPROPERTY()
	USceneComponent* Cabeca = nullptr;
	UPROPERTY()
	TArray<USceneComponent*> Coxa;
	UPROPERTY()
	TArray<USceneComponent*> Joelho;
	UPROPERTY()
	TArray<USceneComponent*> Pe;
	UPROPERTY()
	TArray<USceneComponent*> Ombro;
	UPROPERTY()
	TArray<USceneComponent*> Cotovelo;
	UPROPERTY()
	TArray<USceneComponent*> Mao;
	UPROPERTY()
	TArray<USceneComponent*> Olho;
	UPROPERTY()
	TArray<USceneComponent*> Sobrancelha;
	UPROPERTY()
	TArray<USceneComponent*> CantoBoca;
	UPROPERTY()
	UStaticMeshComponent* Boca = nullptr;
	UPROPERTY()
	UStaticMeshComponent* BocaDentro = nullptr;
	UPROPERTY()
	UProceduralMeshComponent* Torso = nullptr;
	UPROPERTY()
	USceneComponent* AventalBaixo = nullptr;
	UPROPERTY()
	USceneComponent* Pendurado = nullptr;      // bolsa ou sacola que balanca na vertical
	UPROPERTY()
	UStaticMeshComponent* NaMao = nullptr;     // vaso (preso na Raiz; o lugar vem das maos a cada quadro)
	UPROPERTY()
	USceneComponent* EmbrulhoVaso = nullptr;   // papel kraft em volta do vaso (filho do NaMao, escala 1:1 do mundo)
	UPROPERTY()
	TArray<UProceduralMeshComponent*> PapelVaso;
	UPROPERTY()
	USceneComponent* EmbrulhoMaco = nullptr;   // papel kraft em volta do maco
	UPROPERTY()
	USceneComponent* GrupoSacola = nullptr;    // sacola kraft (origem = alcas na mao)
	UPROPERTY()
	TArray<UStaticMeshComponent*> PecasSacola;
	UPROPERTY()
	USceneComponent* GrupoAcessorio = nullptr; // acessorio comprado junto (mao esquerda)
	UPROPERTY()
	USceneComponent* GrupoMaco = nullptr;
	UPROPERTY()
	USceneComponent* GrupoBuque = nullptr;
	UPROPERTY()
	USceneComponent* GrupoVassoura = nullptr;  // cabeca da vassoura (cerdas no chao)
	UPROPERTY()
	USceneComponent* CaboVassoura = nullptr;   // cabo: passa pelas palmas (posto a cada quadro)
	UPROPERTY()
	USceneComponent* GrupoRegador = nullptr;
	UPROPERTY()
	USceneComponent* GrupoPostIt = nullptr;
	UPROPERTY()
	USceneComponent* GrupoCelular = nullptr;
	UPROPERTY()
	TArray<UStaticMeshComponent*> FloresMaco;
	UPROPERTY()
	TArray<UStaticMeshComponent*> FloresBuque;
	UPROPERTY()
	UStaticMeshComponent* PapelBuque = nullptr;
	UPROPERTY()
	USceneComponent* Balao = nullptr;
	UPROPERTY()
	UStaticMeshComponent* BalaoFundo = nullptr;
	UPROPERTY()
	UTextRenderComponent* BalaoTexto = nullptr;
	UPROPERTY()
	UCapsuleComponent* Capsula = nullptr;
	UPROPERTY()
	AMundoFlor* M = nullptr;
	/** Pessoa realista (malha esqueletica importada); nullptr = corpo procedural. */
	UPROPERTY()
	USkeletalMeshComponent* MalhaPessoa = nullptr;
	UPROPERTY()
	UAnimPessoa* AnimMalha = nullptr;

	// ---------- medidas (cm) ----------
	float Altura = 170.f;
	float LCoxa = 41.f, LCanela = 42.f, LBraco = 31.f, LAntebraco = 25.f, AltTornozelo = 7.f;
	float LarguraOmbro = 19.f, LarguraQuadril = 9.f, AltCintura = 12.f, AltOmbro = 35.f;
	float Curvatura = 0.f;           // idosos andam um pouco curvados (graus)
	float Passada = 1.f;             // amplitude da marcha (saia e idade encurtam)

	// ---------- caminhada ----------
	TArray<FVector> Caminho;
	float VelocidadeAndar = 120.f;   // cm/s
	float FatorAndar = 1.f;
	float VelAtual = 0.f;            // velocidade pedida ao longo do caminho (acelera e freia)
	float Fase = 0.f;                // fase da passada (0..2pi)
	float GiroAlvo = 0.f;
	bool bGirar = false;

	// ---------- desvio local ----------
	FVector VelMundo = FVector::ZeroVector;   // deslocamento real / Dt (cm/s, no chao)
	float VelAnim = 0.f;                      // velocidade real suavizada: e ela que move as pernas (nada desliza)
	FVector Ancora = FVector::ZeroVector;     // onde parou de proposito (volta para ca depois de abrir passagem)
	bool bTemAncora = false;
	float TempoEsperando = 0.f;               // s parado esperando a vez (porta, fila indiana, alguem no caminho)
	float LotacaoUltima = 0.f;                // vizinhos perto no ultimo quadro (aglomeracao: anda mais devagar)
	bool bFalouPorta = false;

	// ---------- o que esta nas maos ----------
	EEmbrulho EmbrulhoAtual = EEmbrulho::Nenhum;
	float EscalaVaso = 1.f;          // escala da malha do vaso (a mesma da prateleira)
	float AltVaso = 14.f;            // cm, so o vaso (as maos seguram no meio dele)
	float DiamVaso = 17.f;           // cm, boca do vaso (afasta as maos)
	float AltPlanta = 40.f;          // cm, planta inteira com o vaso
	float BaseVaso = 0.f;            // cm do pivo da malha ate o fundo do vaso (ja na escala)
	float FundoSacola = -35.f;       // cm das alcas (origem da sacola) ate o fundo de fora dela
	int32 HastesVisiveis = 7;
	bool bAcessorio = false;
	bool bNoBalcao = false;
	int32 TrocaBalcao = 0;           // 1 pousando no balcao, -1 pegando de volta (no meio do gesto)
	float TrocaT = 0.f;
	FVector BalcaoPonto = FVector::ZeroVector;
	FVector BalcaoLado = FVector(0.f, 1.f, 0.f);
	float PesoGestoAtual = 0.f;      // peso do gesto no ultimo Animar (regador inclina regando)
	// Vassoura (posta a cada quadro pelas maos em AtualizarCarga): eixo planejado do cabo (ator), quanto as duas maos
	// seguram (varrendo) e quanto as cerdas sobem do chao (carregando).
	FVector VassouraEixo = FVector(0.f, 0.f, 1.f);
	float VassouraDuas = 0.f;
	float VassouraLevanta = 0.f;
	float VarrerPeso = 0.f, VarrerPesoV = 0.f, VarrerFase = 0.f;
	// Pendulo do que vai pendurado (0 acessorio na mao esquerda, 1 sacola na direita): angulos (rad) e a mao.
	float PendP[2] = { 0.f, 0.f }, PendR[2] = { 0.f, 0.f }, PendVP[2] = { 0.f, 0.f }, PendVR[2] = { 0.f, 0.f };
	FVector PendMao[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector PendVelMao[2] = { FVector::ZeroVector, FVector::ZeroVector };
	bool bPendIni[2] = { false, false };
	/** Raios das pegadas (cm do eixo do objeto ate o centro da palma, mao fechada). */
	static constexpr float RAIO_PEGA_CABO = 2.2f;
	static constexpr float RAIO_PEGA_HASTES = 2.4f;
	static constexpr float RAIO_PEGA_ALCA = 1.8f;
	/** Vassoura (fracao da altura): cabo, altura do encaixe do cabo na cabeca. */
	static constexpr float VASS_CABO = 0.8f;
	static constexpr float VASS_ENCAIXE = 0.06f;

	// ---------- animacao ----------
	float Tempo = 0.f;
	float AcumAnim = 0.f;
	int32 QuadroAnim = 0;
	float ApoioTroca = 0.f;          // troca de perna de apoio parado
	float ApoioLado = 1.f;
	float ApoioAtual = 0.f;
	float ProxPiscar = 2.f;
	float Piscando = 0.f;
	FVector AlvoCabeca = FVector::ZeroVector;
	float TempoCabeca = 0.f;
	float CabecaYaw = 0.f, CabecaPitch = 0.f;
	float ProxEspiada = 3.f;
	float EspiadaYaw = 0.f;
	float EspiadaPitch = 0.f;
	FVector EspiadaPonto = FVector::ZeroVector;   // alguem perto para olhar (mundo)
	bool bEspiadaPonto = false;
	float OlharYaw = 0.f, OlharYawV = 0.f, OlharPitch = 0.f, OlharPitchV = 0.f;   // olhar da malha (molas)
	float UltimoAlvoYaw = 0.f;
	float FalaPeso = 0.f, FalaPesoV = 0.f;        // gesticular falando (mao livre)
	float PiscarTotal = 0.f;
	float HumorAlvo = 0.f, HumorAtual = 0.f;
	EGesto GestoAtual = EGesto::Nenhum;
	float GestoT = 0.f, GestoDur = 0.f;
	EPega PegaAtual = EPega::Nada;
	float PesoPega = 0.f;
	float FalaFim = -1.f;
	float Pulo = 0.f;

	// ---------- montagem ----------
	UStaticMeshComponent* Peca(USceneComponent* Pai, int32 Forma, const FVector& Pos, const FVector& TamCm, UMaterialInterface* Mat, const FRotator& Giro = FRotator::ZeroRotator, bool bSombra = true);
	USceneComponent* Pivo(USceneComponent* Pai, const FVector& Pos);
	UProceduralMeshComponent* Revolucao(USceneComponent* Pai, const TArray<FVector4f>& Perfil, float AngIni, float AngFim, UMaterialInterface* Mat, bool bSombra = true, bool bAvesso = false);
	/** (Re)preenche uma malha de revolucao ja criada; bAvesso vira as faces para dentro (lado de dentro do papel). */
	static void PreencherRevolucao(UProceduralMeshComponent* P, const TArray<FVector4f>& Perfil, float AngIni, float AngFim, bool bAvesso);
	void MontarCabelo(int32 Estilo, UMaterialInterface* MatCabelo, float H);
	void CriarNaMao(USceneComponent* Pai);
	void CriarMaco();
	void CriarBuque();
	void CriarVassoura();
	/** Poe a cabeca da vassoura no chao e o cabo pelas palmas (todo quadro). */
	void AtualizarVassoura();
	void CriarRegador();
	/** Regador de florista (mesmas medidas do ALojaFlor::Regador) no Pai, com a base em Z = DZ (cm). */
	void MontarRegador(USceneComponent* Pai, UMaterialInterface* Mat, float DZ);
	void CriarPostIt();
	void CriarCelular();
	void CriarSacola();
	void MontarSacola();
	void MontarEmbrulhoVaso();
	void CriarEmbrulhoMaco();
	/** Barra (cilindro) de A ate B, em cm no espaco do Pai. */
	UStaticMeshComponent* Vareta(USceneComponent* Pai, const FVector& A, const FVector& B, float Diametro, UMaterialInterface* Mat);
	/** Liga/desliga cada grupo das maos pelo que segura e pelo embrulho. */
	void AtualizarVisiveis();
	/** Pose dos bracos para o que segura (vaso na sacola = pose da sacola; item no balcao = maos livres). */
	EPega PegaPose() const;
	/** Centro da palma da mao K (0 esquerda, 1 direita) no mundo: segue os ossos (malha) ou os pivos (procedural). */
	FVector PalmaMundo(int32 K) const;
	/** Centro do que a mao K segura (eixo do cabo, alca, hastes): palma + normal da palma * Raio (cm, mundo). */
	FVector PegaMundo(int32 K, float Raio) const;
	/** Balanco de pendulo do que vai pendurado na mao K (sacola, acessorio), pela aceleracao da mao. */
	FRotator Pendulo(int32 K, const FVector& Mao, float Comprimento, float Dt);
	/** Poe o que segura no lugar certo: entre as palmas, na mao, pela alca, ou no balcao. Todo quadro. */
	void AtualizarCarga(float Dt);

	// ---------- desvio local ----------
	/** Velocidade desejada + separacao + evitacao preditiva + fila indiana + porta; bEsperar = parar e esperar a vez. */
	FVector Desviar(const FVector& P0, const FVector& VPref, const FVector& Dir, float DistAlvo, bool bUltimo, float VMax, bool& bEsperar, float& Lotacao);
	/** Passinhos de quem esta parado: abre passagem para quem espera atras e volta para o lugar. */
	FVector AjusteParado(const FVector& P0, float Dt);
	/** Algum obstaculo do cenario (o que bloqueia o jogador) entre A e B na altura dos joelhos. */
	bool Bloqueado(const FVector& A, const FVector& B) const;
	/** Alguem parado em cima do destino final (para antes, do lado). */
	bool AlvoOcupado(const FVector& Alvo, const FVector& P0) const;
	void CriarBalao();
	/** Carrega a malha realista que combina com a pessoa (ClienteMalha.cpp); false = usar o corpo procedural. */
	bool MontarMalha();
	/** Pivo preso a um osso (EOssoPessoa) com os eixos do ator na pose neutra; DeslocAtor em cm. */
	USceneComponent* PivoOsso(int32 Osso, const FVector& DeslocAtor);
	/** Rosto da malha realista por morph targets (piscar, falar, humor). */
	void RostoMalha(float Dt);

	// ---------- animacao ----------
	void Andar(float Dt);
	void Animar(float Dt);
	/** Avanca o gesto atual e devolve o peso dele (entra e sai suave). */
	float AvancarGesto(float Dt);
	/** Pessoa realista: motor de passos, IK dos bracos para pegadas e gestos, olhar (ClienteMalha.cpp). */
	void AnimarMalha(float Dt, float PesoG);
	/** Escolhe a proxima espiada: alguem perto (cliente, ajudante, jogador), um ponto das prateleiras ou a frente. */
	void EscolherEspiada();
	void AnimarRosto(float Dt);
	void AtualizarBalao();
	/** Altura do quadril ate a sola com a perna nesses angulos (graus). */
	float AlturaPerna(float Quadril, float Joelho) const;
};
