#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MundoFlor.generated.h"

class UInstancedStaticMeshComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class ADirectionalLight;
class AJogadorFP;
class ACliente;
class ALojaFlor;
class APaisagem;
class AAguaFlor;
class AEstufas;
class AEncanamentos;
class ADoca;
class AAnimais;
class ABuques;
class AClientela;
class UGestao;
class APainelEstufas;
class AMuralLoja;
class AAssistente;
class ALixeira;
class APrecos;
class ABanheiro;
class AApresentacao;
class ACrescimento;
class ACarrinhos;
class AIrrigacaoManual;
struct FFlorCartao;
class UAudioComponent;
class USoundBase;

/** Especie do catalogo (mesmos numeros do plantas.json da versao Unity). */
struct FEspecieFlor
{
	const TCHAR* Id;
	const TCHAR* Nome;
	float CicloDias;
	float AguaMin, AguaMax;
	float PrecoMuda, PrecoBase;
	float DiasFlorida;
	bool bFolhagem;
};

/** Estufa publicada pela etapa das estufas (metros, coordenadas Unity) para irrigacao, agua e outras etapas. */
struct FEstufaInfo
{
	FString Nome;
	float MinX = 0.f, MaxX = 0.f;
	float FrenteZ = 0.f;          // z da frente (porta); a estufa vai de FrenteZ - Comprimento ate FrenteZ
	float Comprimento = 0.f;
	float PortaX = 0.f;
	TArray<float> Linhas;          // x de cada linha de bancadas
	float Z0 = 0.f, Z1 = 0.f;      // inicio e fim das bancadas em z
};

/** Numeros do HUD (AMundoFlor::Status em MundoJogo.cpp; desenhados pelo FlorHUD com icones). */
struct FFlorStatus
{
	int32 Dia = 1;
	int32 MinutoDoDia = 0;
	FString Estacao;
	int32 Velocidade = 1;
	float Saldo = 0.f;
	float Reputacao = 0.f;
	float VendasHoje = 0.f;
	bool bIrrigacaoAuto = true;
	bool bRegando = false;
	bool bAjudante = false;
	FString Ajudante;              // nome do ajudante (vazio sem ajudante)
	int32 ProntosEstufa = 0;
	int32 NaVitrine = 0;
	int32 LugaresVitrine = 0;
	int32 ComSede = 0;
	int32 Clientes = 0;
};

/** Onde um vaso esta agora. */
enum class EOndeVaso : uint8 { Bancada, Vitrine, Jogador, Cliente, Fora, Carrinho };   // Carrinho: carrinho de flores (Carrinho.h)

/** Um vaso vivo: o modelo da planta (regra 02 da Unity) e a instancia que o desenha. */
struct FVaso
{
	int32 Esp = 0;
	UInstancedStaticMeshComponent* Grupo = nullptr;
	int32 Inst = INDEX_NONE;
	int32 Slot = INDEX_NONE;
	EOndeVaso Onde = EOndeVaso::Bancada;
	bool bReservado = false;
	float Progresso = 0.f;
	float Agua = 0.6f;
	float Saude = 1.f;
	float QualSoma = 0.f;
	int32 QualN = 0;
	int32 HorasFlorida = 0;
	bool bMorta = false;
	float Molhado = 0.f;   // 1 logo depois de regado, seca a cada hora (dado 1 da instancia: gotas nas folhas)
};

/** Lugar fixo onde cabe um vaso (furo da bancada, degrau da vitrine, gancho do varal). */
struct FSlot
{
	FVector Pos;
	float Yaw = 0.f;
	float Escala = 1.f;
	int32 Modulo = INDEX_NONE;
	int32 EspPadrao = 0;
	int32 Vaso = INDEX_NONE;
};

/** Bancada (modulo de 3 m), vitrine da loja ou varal de pendentes. */
struct FModulo
{
	FString Nome;
	FVector Centro;
	FVector Meia;
	bool bVitrine = false;
	TArray<int32> Slots;
};

/**
 * Monta a floricultura por codigo (mesmas medidas da Unity) e roda o jogo: relogio, plantas com agua, luz,
 * crescimento, saude e qualidade, irrigacao automatica com pulsos e regador manual, colheita e replantio,
 * vitrines, clientes com fila no caixa, atendente, economia com taxas e custos, e save.
 */
UCLASS()
class FLORICULTURAUNREAL_API AMundoFlor : public AActor
{
	GENERATED_BODY()
	// Clientes, fila do caixa e ajudante (Clientela.cpp, agente NPC) mexem nos vasos, no saldo e no relogio.
	friend class AClientela;
	// Livro caixa, desperdicios, agua e luz (Gestao.cpp, agente GESTAO) leem vasos, lugares, relogio e saldo.
	friend class UGestao;
	// Painel das estufas (PainelEstufas.cpp, agente ESTUFAS-PAINEL) le vasos e lugares e liga a irrigacao automatica.
	friend class APainelEstufas;
	// Assistente do jogador (Assistente.cpp, agente FACILITACAO) le vasos/lugares e usa os atalhos (repor, regar, plantar).
	friend class AAssistente;
	// Lixeiras de compostagem (Lixeira.cpp, agente DESCARTE) tiram vasos do jogo (LiberarVaso) e leem a mao e a mira.
	friend class ALixeira;
	// Tabela de precos (Precos.cpp, agente PRECOS) le vasos/lugares, usa SlotNaMira/Preco e soma vendas de acessorios.
	friend class APrecos;
	// Apresentacao do jogo novo (Apresentacao.cpp, agente ONBOARDING): gira o sol so no visual (Sol, PosicionarSol).
	friend class AApresentacao;
	// Temporizador de crescimento (Crescimento.cpp, agente CULTIVO/UI): le vasos/lugares, EscalaEstagio e simula as horas.
	friend class ACrescimento;
	// Carrinhos de flores (Carrinho.cpp, agente LOGISTICA): tira e poe vasos (Slots, VasoNaMao, NovoVaso, MostrarVaso),
	// le Vendavel/Estagio/EscalaEstagio/Murcha/Preco e rega (LitrosHoje).
	friend class ACarrinhos;
	// Irrigacao manual (IrrigacaoManual.cpp, agente IRRIGACAO MANUAL): registro por fileira e botoeira por estufa; le e rega os vasos.
	friend class AIrrigacaoManual;

public:
	AMundoFlor();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

	// ---------- usados pelo jogador e pelo HUD ----------
	void Vista(AJogadorFP* J, int32 N);
	void AvancarHora(float Horas);
	FString TextoHora() const;
	FString TextoStatus() const;
	FString TextoMao() const;
	/** Numeros do HUD em estrutura (o FlorHUD desenha com icones). */
	FFlorStatus Status() const;
	/** Vitrines da loja: vasos por especie (indice do catalogo), lugares livres e vasos com sede (mural da loja). */
	void ResumoVitrines(TMap<int32, int32>& PorEspecie, int32& Livres, int32& ComSede) const;
	FString DicaMira(const FVector& Ini, const FVector& Dir, const FHitResult* Hit) const;
	void Usar(AJogadorFP* J, const FVector& Ini, const FVector& Dir, const FHitResult* Hit);
	void Regar(AJogadorFP* J, const FVector& Ini, const FVector& Dir, const FHitResult* Hit);
	void TrocarVelocidade();
	void TrocarAtendente();
	void Salvar(bool bAvisar);
	void Avisar(const FString& Texto);
	const TArray<TPair<FString, float>>& ListaAvisos() const { return Avisos; }

	UMaterialInterface* CorL(const FLinearColor& C, float Rug = 0.85f, float Metal = 0.f);
	UStaticMesh* MalhaBasica(int32 Qual) const;   // 0 cubo, 1 cilindro, 2 esfera, 3 cone, 4 plano

	// ---------- kit de construcao (usado pelos atores de cada etapa: loja, paisagem, agua...) ----------
	// Coordenadas em metros como na Unity: x direita, y cima, z frente/rua. U() converte para a Unreal (cm).
	static FVector U(float X, float Y, float Z) { return FVector(Z * 100.f, X * 100.f, Y * 100.f); }
	static FVector UT(float SX, float SY, float SZ) { return FVector(SZ, SX, SY); }
	static FLinearColor HexCor(const FString& Hex);

	UMaterialInterface* Cor(const FString& Hex, float Rug = 0.85f, float Metal = 0.f);
	UMaterialInterface* Chao(const FString& Textura, float Escala, const FLinearColor& Tinta = FLinearColor::White);
	UMaterialInterface* Filme(const FString& Hex, float Opacidade);
	UMaterialInterface* Emissivo(const FString& Hex, float Forca);

	UInstancedStaticMeshComponent* Grupo(UStaticMesh* Malha, UMaterialInterface* Mat, const FString& Chave, bool bColisao = true, bool bSombra = true, bool bHier = false);
	void Caixa(float CX, float CY, float CZ, float SX, float SY, float SZ, UMaterialInterface* Mat, const FString& Dica = TEXT(""), bool bColisao = true);
	void Tubo(const FVector& A, const FVector& B, float Raio, UMaterialInterface* Mat, bool bColisao = false);
	void Piso(float CX, float CZ, float W, float D, UMaterialInterface* Mat, float Y = 0.f, bool bColisao = false);
	void Texto(const FString& T, const FVector& Pos, float Yaw, float Tamanho, const FColor& Cor);
	void Luz(const FVector& Pos, float Intensidade, float Raio, const FLinearColor& Cor);
	UProceduralMeshComponent* Procedural(const TArray<FVector>& V, const TArray<int32>& T, const TArray<FVector>& N, UMaterialInterface* Mat, bool bColisao, bool bSombra);

	int32 NovoModulo(const FString& Nome, const FVector& Centro, const FVector& Meia, bool bVitrine);
	void Plantar(const FString& Especie, const FVector& Pos, float Yaw, float Escala, int32 Modulo);
	UStaticMesh* MalhaPlanta(const FString& Nome);
	void Canteiro(float CX, float CZ, float W, float D, const TArray<FString>& Especies, int32 Semente);
	void Enfeitar(const FString& Especie, const FVector& Pos, float Yaw, float Escala, int32 Semente);
	void Placa(const FString& T, float X, float Z, const FString& CorHex);
	void AdicionarDica(const UPrimitiveComponent* C, const FString& Dica) { Dicas.Add(C, Dica); }
	/** Som 3D do pacote /Game/Floricultura/Sons (gerados por codigo). Alcance em cm; bLoop depende do asset. */
	UAudioComponent* Som(const FString& Nome, const FVector& Pos, float Volume = 1.f, float Alcance = 2500.f, bool bTocar = true);
	USoundBase* CarregarSom(const FString& Nome) const;
	UMaterialInterface* MaterialBase(int32 Qual) const { return Qual == 0 ? MCor : (Qual == 1 ? MChao : (Qual == 2 ? MFilme : MEmissivo)); }
	/** Material criado por uma etapa (Content/Python/etapa_*.py) em /Game/Floricultura/Materiais; nullptr se nao existe. */
	UMaterialInterface* MaterialPorNome(const FString& Nome) const;
	const TArray<ACliente*>& ListaClientes() const { return Clientes; }
	/**
	 * Venda no atacado (caminhao da doca): tira ate Max vasos prontos das bancadas da estufa (passados primeiro,
	 * depois floridos), paga 70% do preco de cada um ja com imposto e devolve quantos sairam e o valor (ValorPago).
	 * Os malhas dos vasos tirados vao em Malhas (para desenhar a carga no caminhao).
	 */
	int32 CarregarAtacado(int32 Max, float& ValorPago, TArray<UStaticMesh*>* Malhas = nullptr);
	int32 ProntosNaEstufa() const;
	/** Dias de jogo do ciclo da especie (indice do catalogo), a mesma conta do crescimento no SimularHora. */
	int32 DiasCicloEspecie(int32 Esp) const;
	/**
	 * A etapa das estufas chama depois de construir uma estufa durante o jogo (ja publicada em EstufasInfo
	 * e com os lugares registrados): liga a irrigacao, as gotas e avisa. Nao chame na montagem inicial.
	 */
	void AoConstruirEstufa(int32 IndiceInfo, bool bAvisar = true);

	// ---------- usados pela montagem de buques (etapa 9) ----------
	/** Cobra do saldo (false + aviso se nao tem dinheiro). */
	bool Pagar(float Valor, const FString& Motivo) { return PodeCobrar(Valor, Motivo); }
	/** Recebe uma venda (buque, encomenda...): entra no saldo e nas vendas do dia. */
	void Receber(float Valor, const FString& Motivo);
	/** Hastes de flor de corte disponiveis: soltas + 3 por vaso pronto da especie nas bancadas. */
	int32 HastesDisponiveis(const FString& EspecieId) const;
	/** Usa N hastes: gasta as soltas e corta vasos prontos da bancada (cada vaso rende 3 hastes). */
	bool UsarHastes(const FString& EspecieId, int32 N);
	/** Estoque do material de buques (Id do CatalogoBuque em BuqueCatalogo.h). Salvo no save. */
	int32 Estoque(const FString& ItemId) const { return EstoqueBuque.FindRef(ItemId); }
	/** Soma Delta (negativo para gastar). Falha (e nao muda nada) se faltaria material. */
	bool MudarEstoque(const FString& ItemId, int32 Delta);
	float HoraDoDia() const { return Hora; }
	/** Minuto de jogo desde o inicio (dia*1440 + h*60 + min); prazos de pedidos de buque. Dia = MinutoAbsoluto()/1440 + 1. */
	int32 MinutoAbsoluto() const { return MinutoTotal; }
	/** Dinheiro em caixa agora (R$), para telas como o quadro de encomendas do deposito. */
	float SaldoAtual() const { return Saldo; }
	/** Soma Delta na reputacao (0..100): avaliacao de buques e outros servicos. */
	void MudarReputacao(float Delta) { Reputacao = FMath::Clamp(Reputacao + Delta, 0.f, 100.f); }
	int32 VelocidadeTempo() const { return Velocidade; }
	bool Irrigando() const { return MinutosPulso > 0; }
	// ---------- irrigacao por estufa (IrrigacaoEstufas.cpp, agente ESTUFAS-PAINEL) ----------
	// Cada estufa (indice em EstufasInfo) liga/desliga a propria irrigacao: o pulso (7h, 11h, 15h ou manual) so rega
	// e so jorra nas ligadas. Estufa sem estado (nova num lote, save antigo) = ligada. bIrrigacaoAuto = alguma ligada.
	bool IrrigacaoEstufa(int32 Estufa) const;
	void DefinirIrrigacaoEstufa(int32 Estufa, bool bLigada, bool bAvisar = true);
	/** Atalho geral: liga ou desliga a irrigacao de todas as estufas. */
	void DefinirIrrigacaoGeral(bool bLigada, bool bAvisar = true);
	int32 EstufasIrrigadas() const;
	bool AlgumaIrrigacaoLigada() const { return EstufasInfo.Num() == 0 || EstufasIrrigadas() > 0; }
	/** Estufa (indice em EstufasInfo) que contem o ponto (cm); INDEX_NONE fora de todas. */
	int32 EstufaEm(const FVector& PosCm) const;
	int32 EstufaDeModulo(int32 Modulo) const;
	/** Modulo de estufa com a irrigacao ligada (vitrine = false); lugar (Slot) idem; bico (M->Bicos) que jorra no pulso. */
	bool ModuloIrrigado(const FModulo& Mod) const;
	bool SlotIrrigado(int32 Slot) const;
	bool BicoIrrigando(int32 Bico) const;

	// Pontos de agua publicados pela montagem da irrigacao (para a etapa da agua desenhar e tocar sons).
	TArray<FVector> Bicos;              // microaspersores (ponta do bico, em cm)
	TArray<FVector> Reservatorios;      // centro do topo de cada caixa d'agua (cm)
	FVector PosBomba = FVector::ZeroVector;
	TArray<FVector> CanosAgua;          // trechos de cano com agua correndo, em pares (inicio, fim), cm

	// Atores das etapas (cada um no seu arquivo).
	UPROPERTY()
	ALojaFlor* Loja;
	UPROPERTY()
	APaisagem* Paisagem;
	UPROPERTY()
	AAguaFlor* Agua;
	UPROPERTY()
	AEstufas* Estufas;
	UPROPERTY()
	AEncanamentos* Encanamentos;
	UPROPERTY()
	ADoca* Doca;
	UPROPERTY()
	AAnimais* Animais;
	UPROPERTY()
	ABuques* Buques;
	UPROPERTY()
	AClientela* Clientela = nullptr;
	/** Livro caixa, desperdicios, agua e luz (Gestao.h, agente GESTAO). Criado no IniciarJogo; teste nullptr. */
	UPROPERTY()
	UGestao* Gestao = nullptr;
	/** Mural da loja (MuralLoja.h, agente UI): criado no IniciarJogo; teste nullptr. */
	UPROPERTY()
	AMuralLoja* Mural = nullptr;
	/** Painel das estufas do lado de fora (PainelEstufas.h, agente ESTUFAS-PAINEL): criado no IniciarJogo; teste nullptr. */
	UPROPERTY()
	APainelEstufas* PainelEstufas = nullptr;
	/** Assistente do jogador: cartao "Proximo passo", tutorial, metas e modo facil (Assistente.h). Teste nullptr. */
	UPROPERTY()
	AAssistente* Assistente = nullptr;
	/** Lixeiras de compostagem (loja, deposito e saida das estufas; Lixeira.h, agente DESCARTE). Teste nullptr. */
	UPROPERTY()
	ALixeira* Lixeira = nullptr;
	/** Tabela de precos do jogador, etiquetas e acessorios (Precos.h, agente PRECOS). Criada antes do Carregar; teste nullptr. */
	UPROPERTY()
	APrecos* Precos = nullptr;
	/** Lavabo atras do deposito (Banheiro.h, agente ARQUITETURA): criado no BeginPlay; teste nullptr. */
	UPROPERTY()
	ABanheiro* Banheiro = nullptr;
	/** Apresentacao (intro) do jogo novo, revista pela Ajuda (Apresentacao.h, agente ONBOARDING). Teste nullptr. */
	UPROPERTY()
	AApresentacao* Apresentacao = nullptr;
	/** Temporizador de crescimento: previsao, aneis sobre os vasos e aviso de lote pronto (Crescimento.h). Teste nullptr. */
	UPROPERTY()
	ACrescimento* Crescimento = nullptr;
	/** Carrinhos de flores empurraveis (Carrinho.h, agente LOGISTICA): criado antes do Carregar; teste nullptr. */
	UPROPERTY()
	ACarrinhos* Carrinhos = nullptr;
	/** Irrigacao manual: registro de gotejo em cada fileira e botoeira "REGAR TUDO" na porta de cada estufa (IrrigacaoManual.h). Teste nullptr. */
	UPROPERTY()
	AIrrigacaoManual* IrrigacaoManual = nullptr;
	TArray<FEstufaInfo> EstufasInfo;

	// ---------- apresentacao e passo a passo (Apresentacao.cpp, Assistente.cpp; vao no FlorSave) ----------
	// Padroes = "ja visto/feito" (saves antigos); o IniciarJogo de um jogo novo poe os valores de jogo novo.
	bool bJogoNovo = false;              // IniciarJogo nao achou save (Popular): a apresentacao toca sozinha
	bool bIntroVista = true;             // FlorSave.bIntroVista
	int32 TutorialEstado = 3;            // FlorSave.TutorialEstado: 0 nunca perguntado, 1 andando, 2 pausado, 3 feito
	int32 TutorialPasso = 0;             // FlorSave.TutorialPasso: passo atual (andando) ou onde parou (pausado)
	bool bTutorialPreparado = true;      // FlorSave.bTutorialPreparado: primeiro dia ja arrumado para o tutorial
	int32 RegasDoJogador = 0;            // regas feitas pelo jogador (R, borrifador) desde que o jogo abriu (passo "regar")

private:
	UPROPERTY()
	USceneComponent* Raiz;

	UPROPERTY()
	TMap<FString, UInstancedStaticMeshComponent*> Grupos;

	UPROPERTY()
	TArray<UMaterialInstanceDynamic*> Materiais;

	UPROPERTY()
	TArray<ACliente*> Clientes;

	UPROPERTY()
	ACliente* Atendente;

	UPROPERTY()
	UStaticMesh* Cubo;
	UPROPERTY()
	UStaticMesh* Cilindro;
	UPROPERTY()
	UStaticMesh* Plano;
	UPROPERTY()
	UStaticMesh* Esfera;
	UPROPERTY()
	UStaticMesh* Cone;

	UPROPERTY()
	UMaterialInterface* MCor;
	UPROPERTY()
	UMaterialInterface* MChao;
	UPROPERTY()
	UMaterialInterface* MFilme;
	UPROPERTY()
	UMaterialInterface* MEmissivo;

	UPROPERTY()
	ADirectionalLight* Sol;

	TMap<FString, UMaterialInterface*> CacheMat;
	TMap<const UPrimitiveComponent*, FString> Dicas;
	bool bJogadorPosto = false;
	int32 PlantasSemMalha = 0;

	// ---------- estado do jogo ----------
	TArray<FVaso> Vasos;
	TArray<int32> VasosLivres;
	TMap<int32, int32> HastesSoltas;   // por especie
	TMap<FString, int32> EstoqueBuque; // material de buques por Id do catalogo
	TArray<FSlot> Slots;
	TArray<FModulo> Modulos;
	TMap<UInstancedStaticMeshComponent*, TArray<int32>> InstLivres;
	TArray<TPair<FString, float>> Avisos;
	int32 MinutoTotal = 9 * 60;
	float Acumulado = 0.f;
	float Hora = 9.f;
	int32 Velocidade = 1;
	float Saldo = 15000.f;
	float Reputacao = 60.f;
	float Xp = 0.f;
	float LitrosHoje = 0.f;
	float VendasHoje = 0.f;
	int32 ClientesHoje = 0;
	bool bIrrigacaoAuto = true;
	int32 MinutosPulso = 0;
	TArray<bool> IrrigEstufa;                    // irrigacao ligada por estufa (vai no save)
	mutable TArray<int32> CacheEstufaModulo;     // estufa de cada modulo (refeito quando mudam modulos/estufas)
	mutable TArray<int32> CacheEstufaBico;       // estufa de cada bico
	mutable int32 CacheModulosN = -1, CacheEstufasModN = -1, CacheBicosN = -1, CacheEstufasBicoN = -1;
	void SincronizarIrrigacao();
	// ---------- vaso cheio das mudas (PotesMuda.cpp): a planta encolhe com o estagio, o vaso nao ----------
	UPROPERTY()
	TArray<UInstancedStaticMeshComponent*> GruposPote;   // um por cor de vaso + a terra (kit, sem colisao)
	TArray<int32> PoteCorpo;                             // instancia do vaso cheio de cada vaso (INDEX_NONE = sem)
	TArray<int32> PoteTerra;
	TArray<uint8> PoteCor;
	/** cm que a planta menor que adulta sobe para a terra da malha ficar na terra do vaso cheio (0 adulta/fora do lugar). */
	float AlturaMuda(const FVaso& V) const;
	void AtualizarPote(int32 Id);
	bool bAtendente = false;
	float TempoAtendente = 0.f;
	int32 VasoNaMao = INDEX_NONE;

	// ---------- partes do mundo ----------
	void CriarCeu();
	void PosicionarSol();

	// ---------- jogo (MundoJogo.cpp) ----------
	void IniciarJogo();
	void Popular();
	bool Carregar();
	int32 NovoVaso(int32 Esp, int32 Slot, float Progresso);
	void SoltarInstancia(FVaso& V);
	void MostrarVaso(int32 Id);
	void AtualizarVisual(int32 Id);
	void LiberarVaso(int32 Id);
	void AvancarMinuto();
	void SimularHora();
	void NovoDia();
	void PulsoIrrigacao();
	void AtualizarClientes(float Dt);
	void NovoCliente();
	void Vender(ACliente* C, bool bPeloAtendente);
	void ClienteDesiste(ACliente* C);
	void RegarModulo(int32 Mod, bool bPeloJogador);
	int32 SlotNaMira(const FVector& Ini, const FVector& Dir, const FHitResult* Hit, bool bOcupado, float MaxDist) const;
	int32 ModuloEm(const FVector& P) const;
	int32 IndiceEspecie(const FString& Id) const;
	bool PodeCobrar(float Valor, const FString& Motivo);
	void Registrar(float Valor);
	void AtualizarJogadorMao(AJogadorFP* J);
	AJogadorFP* Jogador() const;

	// regras da planta
	FString Estagio(const FVaso& V) const;
	FString NomeEstagio(const FVaso& V) const;
	bool Vendavel(const FVaso& V) const;
	FString Qualidade(const FVaso& V) const;
	float Preco(const FVaso& V) const;
	float Murcha(const FVaso& V) const;
	float EscalaEstagio(const FVaso& V) const;
	FTransform TransformDoSlot(const FVaso& V) const;
	ACliente* CabecaDaFila() const;
	static FString Reais(float Valor);
	FString DescreverVaso(const FVaso& V) const;
	/** Cartao do vaso (FlorUI): especie, estagio, barras de crescimento/agua/saude, preco e selos. */
	void MontarCartaoVaso(const FVaso& V, FFlorCartao& C) const;
	int32 DiaJogo() const { return MinutoTotal / 1440 + 1; }
	FString Estacao() const;
};
