// Etapa 4: doca de caminhoes. Patio de concreto, plataforma coberta com duas baias (niveladora, calcos, semaforo,
// para-choques, faixas zebradas, balizadores, luz de doca), camara fria, racks de vasos prontos e paleteira eletrica.
// Caminhoes (VUC, toco e truck) chegam pela rua nos horarios do atacado, entram pela estrada de cascalho, dao re ate
// a baia, recebem os racks (M->CarregarAtacado) e saem pela saida do patio. Tudo sem fisica: caminhos de Bezier.
#include "Doca.h"
#include "MundoFlor.h"
#include "Cliente.h"
#include "FlorUI.h"
#include "Paisagem.h"
#include "BuqueGeo.h"
#include "Carrinho.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UnrealType.h"

namespace
{
	// ======================= mapa (metros, coordenadas Unity: x direita, y cima, z frente/rua) =======================
	constexpr float DOCA_X0 = 24.f, DOCA_X1 = 46.f;                // plataforma
	constexpr float DOCA_MEIO_X = 35.f;                             // meio da plataforma (porta da camara fria)
	constexpr float DOCA_FACE_Z = -20.45f;                          // face da plataforma virada para o patio
	constexpr float DOCA_FUNDO_Z = -27.8f;                          // face de dentro da parede do fundo
	constexpr float DOCA_ALTURA = 1.2f;                             // altura da plataforma
	constexpr float DOCA_ENCOSTO_Z = -20.3f;                        // traseira do bau encostada nos para-choques
	constexpr float DOCA_FOLGA_PORTAS = 2.5f;                       // para antes de encostar para abrir as portas
	constexpr float DOCA_BAIA_X[] = { 30.f, 40.f };
	constexpr int32 DOCA_BAIAS = UE_ARRAY_COUNT(DOCA_BAIA_X);
	constexpr float DOCA_RUA_Z = 22.f;                              // faixa de ida (mao direita, carros para +x)
	constexpr float DOCA_CASCALHO_X = 17.f;                         // eixo da estrada de cascalho
	constexpr float DOCA_SAIDA_X = 43.5f;                           // eixo da saida do patio para a rua
	constexpr float DOCA_PARE_Z = 14.6f;                            // a frente do caminhao para antes da calcada
	constexpr float DOCA_SURGE_X = -160.f, DOCA_SOME_X = 190.f;     // onde o caminhao aparece e some na rua
	constexpr float DOCA_PATIO_X0 = 20.f, DOCA_PATIO_X1 = 47.f, DOCA_PATIO_Z1 = 14.95f;
	constexpr float DOCA_PATIO_FAIXA_Z = -2.f;                      // faixa do patio por onde o caminhao vem
	constexpr float DOCA_PATIO_SAI_Z = -5.f;                        // onde o caminhao que sai comeca a virar
	constexpr float DOCA_CAMARA_X0 = 33.4f, DOCA_CAMARA_X1 = 36.6f, DOCA_CAMARA_Z = -26.f, DOCA_CAMARA_PORTA = 1.6f;
	constexpr float DOCA_NIVELADORA_COMP = 2.f, DOCA_NIVELADORA_LARG = 2.f, DOCA_LABIO = 0.4f;
	constexpr float DOCA_LIMITE_FAIXAS_CM = 2350.f;                 // X Unreal entre as faixas (z 22 e z 25)
	constexpr float DOCA_TELHADO_FRENTE_Z = -17.6f, DOCA_TELHADO_Y_FRENTE = 6.15f, DOCA_TELHADO_Y_FUNDO = 5.75f;
	constexpr float DOCA_TRELICA_Z = -20.75f;

	// ---------- rampa dos carrinhos de flores (agente LOGISTICA; Rampa()) ----------
	// Rampa em U no lado oeste da plataforma, ao norte da escada (que continua): o carrinho sai da plataforma pelo patamar
	// de cima, desce o lance 1 para o norte, vira no patamar de retorno e desce o lance 2 para o sul, chegando no passeio
	// das estufas (z -24..-20,8) ao lado do pe da escada. Fica fora da curva de entrada dos caminhoes (que passa em z > -7)
	// e do recuo da baia 1 (caminhao em x > 28,4).
	// ABNT NBR 9050:2020, 6.6: i <= 8,33% com no maximo 0,80 m de desnivel por segmento; patamares de 1,20 m no minimo no
	// inicio, no fim e entre segmentos (na mudanca de direcao, do tamanho da largura); largura livre recomendada 1,50 m
	// (minimo 1,20 m); piso firme, regular e antiderrapante; guia de balizamento de 5 cm no minimo onde nao ha parede;
	// corrimao dos dois lados a 0,92 m e 0,70 m, secao de 3 a 4,5 cm, prolongado 0,30 m no inicio e no fim; sinalizacao
	// tatil de alerta antes e depois de cada segmento (NBR 16537). Carrinho empurrado a mao: ate 1:12 (4,8 graus).
	// Aqui: dois lances de 8 m com 0,60 m de desnivel cada = 7,5% (4,3 graus), 1,55 m livres entre as guias.
	constexpr float DOCA_RAMPA_X_OESTE = 20.45f;       // borda de fora do lance 2 (o cascalho vai ate x 20)
	constexpr float DOCA_RAMPA_X_MEIO = 22.25f;        // divisa dos lances (lance 1 a leste, lance 2 a oeste)
	constexpr float DOCA_RAMPA_Z_TOPO0 = -24.45f;      // patamar de cima = boca no guarda-corpo da plataforma
	constexpr float DOCA_RAMPA_Z_TOPO1 = -22.25f;
	constexpr float DOCA_RAMPA_COMP = 8.f;             // m de cada lance
	constexpr float DOCA_RAMPA_PATAMAR = 2.4f;         // patamar de retorno: cabe o giro do carrinho com quem empurra
	constexpr float DOCA_RAMPA_Z_VIRA0 = DOCA_RAMPA_Z_TOPO1 + DOCA_RAMPA_COMP;     // -14,25
	constexpr float DOCA_RAMPA_Z_VIRA1 = DOCA_RAMPA_Z_VIRA0 + DOCA_RAMPA_PATAMAR;  // -11,85
	constexpr float DOCA_RAMPA_Y_MEIO = DOCA_ALTURA * 0.5f;
	constexpr float DOCA_RAMPA_FUNDO = -0.05f;         // base enterrada (sem fresta no chao)
	constexpr float DOCA_RAMPA_GUIA = 0.1f, DOCA_RAMPA_GUIA_ALT = 0.15f;      // guia de balizamento / rodape
	constexpr float DOCA_RAMPA_GUARDA = 1.1f, DOCA_RAMPA_TRAVESSA = 0.5f;     // guarda-corpo (NBR 14718) e travessa do meio
	constexpr float DOCA_RAMPA_CORRIMAO[] = { 0.92f, 0.70f };
	constexpr float DOCA_RAMPA_CORR_R = 0.02f, DOCA_RAMPA_CORR_AFASTA = 0.06f; // 4 cm de diametro, 6 cm do poste
	constexpr float DOCA_RAMPA_POSTE_R = 0.025f;
	constexpr float DOCA_RAMPA_PROLONGA = 0.3f;
	constexpr float DOCA_RAMPA_POSTE = 1.5f;           // m no maximo entre postes
	constexpr float DOCA_RAMPA_TATIL = 0.4f, DOCA_RAMPA_TATIL_AFASTA = 0.32f, DOCA_RAMPA_TATIL_PASSO = 0.07f;
	constexpr float DOCA_RAMPA_FAIXA_PASSO = 0.4f, DOCA_RAMPA_FAIXA_LARG = 0.05f;   // faixas antiderrapantes
	constexpr float DOCA_RAMPA_BARREIRA = 3.f;         // cm: meia espessura da parede invisivel do guarda-corpo

	// ======================= iluminacao (unidades fisicas: lumens, candelas, nits, EV100) =======================
	// Escala fotometrica do mundo: o sol do jogo tem 10 lux (o real tem ~100 000) e a exposicao automatica so anda
	// 3 stops (EV100 2,5 a 5,5 em AMundoFlor::CriarCeu). Entre o patio ao sol e uma doca coberta o olho adapta uns
	// 9 stops; a camera do jogo nao. Por isso o fluxo real de cada luminaria entra multiplicado por DOCA_LUX_JOGO:
	// os 150 lux reais de uma doca (EN 12464-1, rampas e docas de carga) viram ~7,5 lux no jogo, perto do chao do
	// patio ao sol (~9 lux). As proporcoes entre as luzes (galpao x luz de doca x patio) ficam as do mundo real.
	constexpr float DOCA_LUX_JOGO = 0.05f;
	// High bay LED "UFO" (55 W, ~7000 lm, lente de 120 graus) pendurado no telhado: 2 fileiras de 3, uma luz real por
	// luminaria, sem sombra. 6 x 7000 lm sobre os 162 m2 da plataforma (fator de utilizacao 0,6 x manutencao 0,8)
	// dao ~150 lux reais. Cone 45/65 graus e espacamento de 7,5 m deixam o piso uniforme (~8 lux de jogo).
	constexpr float DOCA_HB_LM_REAL = 7000.f;
	constexpr float DOCA_HB_CONE_INT = 45.f, DOCA_HB_CONE_EXT = 65.f;
	constexpr float DOCA_HB_RAIO = 1100.f;                          // cm: cobre o vao ate a luminaria vizinha
	constexpr float DOCA_HB_Y = 5.3f;                               // altura da lente (4,1 m acima da plataforma)
	constexpr float DOCA_HB_X[] = { 27.5f, 35.f, 42.5f };
	constexpr float DOCA_HB_Z[] = { -21.6f, -25.f };                // a fileira da frente fica acesa de madrugada (vigia)
	constexpr int32 DOCA_HB_FILAS = UE_ARRAY_COUNT(DOCA_HB_Z);
	// Luz de doca LED (~4000 lm, facho de 60 graus) num braco articulado preso no poste do semaforo: abre quando o
	// caminhao encosta e mira o fundo do bau (~15 lux de jogo a 4 m, o dobro da plataforma, como os 300 lux reais
	// pedidos para carregar). Sao as unicas luzes com sombra (o bau e os racks), e so acendem com caminhao encostado.
	constexpr float DOCA_LUZDOCA_LM_REAL = 4000.f;
	constexpr float DOCA_LUZDOCA_CONE_INT = 15.f, DOCA_LUZDOCA_CONE_EXT = 30.f, DOCA_LUZDOCA_RAIO = 1200.f;
	constexpr float DOCA_LUZDOCA_MIRA_Y = 1.5f, DOCA_LUZDOCA_MIRA_Z = 4.5f;   // m: alvo dentro do bau (a partir da face)
	constexpr float DOCA_BRACO_Y = 2.35f;                           // ombro do braco (logo abaixo do semaforo)
	constexpr float DOCA_BRACO_L1 = 0.55f, DOCA_BRACO_L2 = 0.45f;   // m: braco e antebraco
	constexpr float DOCA_BRACO_COTOVELO = 26.6f;                    // graus: dobra do antebraco com o braco aberto
	constexpr float DOCA_BRACO_TEMPO = 1.5f;                        // s para abrir ou recolher
	// Patio: tres postes de 8 m com dois projetores LED de 200 W (~24 000 lm cada) somados numa luz so por poste,
	// mirando o patio. Media de ~50 lux reais (EN 12464-2, carga e descarga continua) -> ~2,5 lux de jogo, como a rua.
	constexpr float DOCA_PROJ_LM_REAL = 48000.f;
	constexpr float DOCA_PROJ_CONE_INT = 40.f, DOCA_PROJ_CONE_EXT = 65.f, DOCA_PROJ_RAIO = 3500.f;
	constexpr float DOCA_POSTE_ALT = 8.f;
	// Brilho das superficies emissivas (cd/m2): bem acima do piso iluminado (~2 cd/m2) para lerem como "aceso".
	constexpr float DOCA_EMI_LED = 40.f, DOCA_EMI_PROJ = 30.f, DOCA_EMI_FAIXA = 12.f;
	constexpr float DOCA_FAIXA_Y = 0.3f;                            // faixa de LED na face da plataforma
	// Claraboias: 4 faixas de telha translucida de 1,1 m (16% do telhado, na faixa de 10-15% usada em galpoes) com
	// painel difusor emissivo embaixo que acompanha a luz do dia. Baixo de proposito (8 cd/m2): o Lumen pega emissivo
	// so pela tela, e um painel forte mudaria a luz do chao conforme a camera olha para cima ou nao.
	constexpr float DOCA_CLARABOIA_X[] = { 29.f, 33.f, 37.f, 41.f };
	constexpr float DOCA_CLARABOIA_LARG = 1.1f, DOCA_CLARABOIA_MARGEM = 0.9f;
	constexpr float DOCA_CLARABOIA_NITS = 8.f;
	// Expediente da doca (high bays todas acesas); fora dele so a fileira de vigia.
	constexpr float DOCA_EXPEDIENTE_INI = 5.5f, DOCA_EXPEDIENTE_FIM = 22.f;
	// Pos-processo local da doca coberta: deixa a exposicao abrir 0,7 stop a mais que o resto do mundo e usa a
	// exposicao local para segurar o patio ao sol visto de dentro (sem mexer em quem esta fora do volume).
	constexpr float DOCA_PP_EV_MIN = 1.8f;                          // EV100 (o mundo usa 2,5)
	constexpr float DOCA_PP_CONTRASTE_SOMBRA = 0.9f, DOCA_PP_CONTRASTE_LUZ = 0.8f;
	constexpr float DOCA_PP_BLEND = 250.f, DOCA_PP_PRIORIDADE = 1.f;

	// ======================= tempo =======================
	constexpr float DOCA_HORARIOS[] = { 7.f, 10.f, 13.f, 16.f };
	constexpr int32 DOCA_MAX_PENDENTES = 2;
	constexpr int32 DOCA_MAX_ATIVOS = 2;
	constexpr float DOCA_ATRASO_MAX = 180.f;       // minutos de jogo que um caminhao atrasado ainda vem
	constexpr float DOCA_ESPERA_VASOS = 60.f;      // minutos de jogo que o caminhao espera juntar vasos prontos
	constexpr float DOCA_MIN_POR_SEG = 2.f;        // 1 minuto de jogo = 0,5 s reais (vezes a velocidade)
	constexpr float DOCA_ACELERA_MANOBRA = 3.f;    // patio e manobra no maximo 3x mais rapidos com o tempo acelerado
	constexpr float DOCA_ACELERA_CARGA = 5.f;      // paleteira no maximo 5x
	constexpr float DOCA_NOITE_INI = 17.75f, DOCA_NOITE_FIM = 6.25f;

	// ======================= caminhao =======================
	constexpr float DOCA_ACEL = 1.3f, DOCA_FREIO = 1.8f, DOCA_FREIO_MAX = 4.f;   // m/s2
	constexpr float DOCA_VEL_RUA = 11.f, DOCA_VEL_CHEGA = 10.f, DOCA_VEL_CURVA = 3.5f, DOCA_VEL_PATIO = 4.5f;
	constexpr float DOCA_VEL_RE = 2.f, DOCA_VEL_ENCOSTO = 0.6f, DOCA_VEL_SAIR_DOCA = 0.8f, DOCA_VEL_MIN = 0.2f;
	constexpr float DOCA_FOLGA_CARRO = 6.f, DOCA_TEMPO_SEGUIR = 1.6f, DOCA_MEIO_CARRO = 2.1f;
	constexpr float DOCA_TEMPO_PORTAS = 2.5f, DOCA_TEMPO_NIVELADORA = 1.8f;
	constexpr float DOCA_PAUSA_MARCHA = 1.2f, DOCA_PAUSA_PARE = 1.2f;
	constexpr float DOCA_ESTERCO_MAX = 38.f;       // graus
	constexpr float DOCA_ABRE_PORTA = 262.f;       // graus: a folha encosta na lateral do bau
	constexpr float DOCA_PISCA = 0.8f;             // s
	constexpr float DOCA_VIDA_FUMACA = 1.7f;       // s
	constexpr int32 DOCA_N_FUMACA = 10;
	constexpr float DOCA_VOL_RE = 0.5f, DOCA_VOL_FREIO = 0.8f, DOCA_ALCANCE_MOTOR = 4500.f, DOCA_ALCANCE_RE = 2500.f;
	constexpr float DOCA_OCULTO_CM = -6000.f;      // caminhao guardado (escondido) embaixo do chao
	// Colisao do caminhao (cm): caixas simples so para o canal Pawn; as malhas procedurais ficam sem colisao.
	constexpr float DOCA_COL_BASE = 5.f;           // fundo das caixas (logo acima do chao)
	constexpr float DOCA_COL_PAREDE = 5.f;         // meia espessura das paredes, teto e portas (o bau real tem 4 cm)
	constexpr float DOCA_COL_SOLEIRA = 40.f;       // atras do bau: quem esta na soleira conta como dentro
	// Jogador no caminho: o motorista freia e espera (sem empurrar nem prender ninguem).
	constexpr float DOCA_JOG_RAIO = 35.f;          // cm: um pouco mais que a capsula do jogador (32)
	constexpr float DOCA_JOG_FOLGA = 1.5f;         // m livres a frente do para-choque mesmo parado
	constexpr float DOCA_JOG_REACAO = 0.4f;        // s de reacao do motorista
	constexpr float DOCA_JOG_SURGE = 20.f;         // m: nao aparece na rua em cima do jogador
	constexpr float DOCA_JOG_AVISO = 6.f;          // s entre avisos repetidos
	// Janelas de transito (x em metros): o caminhao so sai/vira com a faixa livre nesses trechos.
	constexpr float DOCA_SURGE_LIVRE_X0 = -205.f, DOCA_SURGE_LIVRE_X1 = -100.f;
	constexpr float DOCA_CURVA_LIVRE_X0 = -5.f, DOCA_CURVA_LIVRE_X1 = 75.f;     // contramao na curva de entrada
	constexpr float DOCA_SAIDA_IDA_X0 = -40.f, DOCA_SAIDA_IDA_X1 = 75.f;
	constexpr float DOCA_SAIDA_VOLTA_X0 = 35.f, DOCA_SAIDA_VOLTA_X1 = 130.f;
	constexpr float DOCA_SAI_DA_RUA_Z = 18.5f;     // abaixo disso o caminhao ja saiu da rua

	// ======================= rack e paleteira =======================
	constexpr int32 DOCA_VASOS_RACK = 40;          // 4 prateleiras x 10 vasos
	constexpr float DOCA_RACK_C = 135.f, DOCA_RACK_L = 57.f, DOCA_RACK_A = 190.f;   // cm (carrinho de flores)
	constexpr float DOCA_NIVEIS_RACK[] = { 18.f, 62.f, 106.f, 150.f };             // cm: topo de cada prateleira
	constexpr float DOCA_RACK_LADO = 62.f;         // cm: dois racks lado a lado no bau
	constexpr float DOCA_RACK_FILA = 145.f;        // cm entre filas de racks no bau
	constexpr float DOCA_RACK_DIST = 1.1f;         // m do pivo da paleteira ate o centro do rack nos garfos
	constexpr float DOCA_VASO_ALT = 40.f, DOCA_VASO_LARG = 30.f;   // cm: tamanho maximo de um vaso no rack
	constexpr float DOCA_PAL_VEL = 1.8f, DOCA_PAL_VEL_CURVA = 1.2f, DOCA_PAL_VEL_CAMARA = 0.9f, DOCA_PAL_ACEL = 1.5f;
	constexpr float DOCA_PAL_LABIO_Z = -21.3f;     // onde a paleteira se alinha com o bau
	constexpr float DOCA_PAL_CASA_Z = -23.4f;      // espera virada para a camara fria
	constexpr float DOCA_PAL_PEGA_Z = -26.f;       // dentro da porta da camara fria
	constexpr float DOCA_PAL_SAIDA_Z = -23.f, DOCA_PAL_VOLTA_Z = -23.3f;
	constexpr float DOCA_TEMPO_PEGAR = 0.9f, DOCA_TEMPO_MANOBRA = 0.25f;
	// Os seis racks de enfeite da plataforma viraram carrinhos de flores de verdade (Carrinho.h, CarrinhoPlanta).

	/** Pernas do caminho de cada caminhao (por tipo e baia). */
	enum EDocaPerna : int32 { DOCA_P_RUA, DOCA_P_ENTRADA, DOCA_P_RE, DOCA_P_ENCOSTO, DOCA_P_DESENCOSTO, DOCA_P_PATIO, DOCA_P_SAIDA, DOCA_PERNAS };

	// >>> CAMINHAO_DADOS (tipos e transportadoras; o teste de render fora da engine le este trecho)
	/** Medidas de cada tipo de caminhao (metros; pivo no meio do eixo traseiro, frente em +x). */
	struct FDocaTipo
	{
		const TCHAR* Nome;
		int32 Capacidade;
		float Frente, Tras;            // do pivo ate o para-choque da frente e ate o fim do bau
		float Largura, LargCabine;
		float EntreEixos, RaioRoda, LargPneu, LargDuplo;
		float EixoA, EixoB;            // eixos traseiros (x em relacao ao pivo); iguais se so um
		float Piso, BauComp, BauAlt;   // altura do piso do bau, comprimento e altura interna
		float CabBase, CabAlt, CabComp;
		bool bDefletor;
		float Volume, Timbre;          // volume e tom do motor
	};
	const FDocaTipo DOCA_TIPOS[] = {
		// VUC (3/4): pequeno, ~40 vasos (1 rack).
		{ TEXT("VUC"), 40, 4.45f, 1.95f, 2.2f, 2.05f, 3.4f, 0.38f, 0.22f, 0.42f, 0.f, 0.f, 1.0f, 4.25f, 2.0f, 0.75f, 1.75f, 1.95f, false, 0.75f, 1.15f },
		// Toco (dois eixos): medio, ~120 vasos (3 racks).
		{ TEXT("toco"), 120, 6.1f, 2.9f, 2.5f, 2.35f, 4.8f, 0.5f, 0.28f, 0.52f, 0.f, 0.f, 1.2f, 6.75f, 2.4f, 1.05f, 1.95f, 2.05f, true, 0.9f, 1.f },
		// Truck (tres eixos, tandem atras): grande, ~300 vasos (8 racks).
		{ TEXT("truck"), 300, 7.6f, 4.4f, 2.6f, 2.45f, 6.2f, 0.52f, 0.3f, 0.55f, -0.68f, 0.68f, 1.3f, 9.5f, 2.5f, 1.1f, 2.05f, 2.25f, true, 1.f, 0.88f },
	};
	constexpr int32 DOCA_N_TIPOS = UE_ARRAY_COUNT(DOCA_TIPOS);

	/** Transportadoras (inventadas): cor da cabine, do bau, da faixa e das letras; bau refrigerado ou seco. */
	struct FDocaEmpresa
	{
		const TCHAR* Nome;
		const TCHAR* Curto;
		const TCHAR* Slogan;
		const TCHAR* Cabine;
		const TCHAR* Bau;
		const TCHAR* Faixa;
		FColor Letra;
		bool bRefrigerado;
	};
	const FDocaEmpresa DOCA_EMPRESAS[] = {
		{ TEXT("TRANSFLORES"), TEXT("Transflores"), TEXT("Logistica de plantas vivas"), TEXT("#2e7d32"), TEXT("#f5f5f0"), TEXT("#2e7d32"), FColor(30, 110, 45), true },
		{ TEXT("RAPIDO GAUCHO"), TEXT("Rapido Gaucho"), TEXT("Transportes desde 1978"), TEXT("#c62828"), TEXT("#f5f5f0"), TEXT("#c62828"), FColor(180, 30, 30), false },
		{ TEXT("FLORA SUL"), TEXT("Flora Sul"), TEXT("Distribuidora de flores"), TEXT("#1e5aa8"), TEXT("#1e5aa8"), TEXT("#f4c430"), FColor(255, 255, 255), true },
		{ TEXT("EXPRESSO SINOS"), TEXT("Expresso Sinos"), TEXT("Sapiranga - Porto Alegre"), TEXT("#ef8a17"), TEXT("#fdfaf2"), TEXT("#ef8a17"), FColor(200, 100, 10), false },
		{ TEXT("VALE VERDE LOG"), TEXT("Vale Verde"), TEXT("Cargas refrigeradas"), TEXT("#00897b"), TEXT("#eef7f5"), TEXT("#00897b"), FColor(0, 120, 105), true },
		{ TEXT("SERRA CARGAS"), TEXT("Serra Cargas"), TEXT("Entregas em todo o RS"), TEXT("#6a1b9a"), TEXT("#f6f2fa"), TEXT("#f4c430"), FColor(106, 27, 154), false },
	};
	constexpr int32 DOCA_N_EMPRESAS = UE_ARRAY_COUNT(DOCA_EMPRESAS);
	const TCHAR* DOCA_PELES[] = { TEXT("#f1c27d"), TEXT("#e0ac69"), TEXT("#c68642"), TEXT("#8d5524"), TEXT("#ffdbac") };

	const FDocaTipo& DocaTipo(int32 I) { return DOCA_TIPOS[FMath::Clamp(I, 0, DOCA_N_TIPOS - 1)]; }

	/** Tamanho da letra (cm) para o texto caber na largura (m) sem passar da altura (m). */
	float DocaTamanhoLetra(const TCHAR* Texto, float LargM, float AltM)
	{
		const int32 Letras = FMath::Max(1, FCString::Strlen(Texto));
		return FMath::Min(AltM * 100.f, LargM * 100.f / (Letras * 0.62f));
	}
	// <<< CAMINHAO_DADOS

	// >>> CAMINHAO_GEO (geometria do caminhao; testada fora da engine com um render de conferencia)
	// ======================= caminhao: construtor de malha =======================
	// Tudo em cm no espaco da peca (X frente, Y direita, Z cima). Mesma convencao de triangulos do FBuqueGeo
	// (indices gravados A, C, B), entao as pecas de revolucao e os tubos do FBuqueGeo entram direto com Geo().

	constexpr float CAM_UV_CM = 0.01f;            // uma repeticao de UV por metro
	constexpr float CAM_EPS = 0.05f;              // cm: abaixo disso dois pontos sao o mesmo

	/** Tag do trecho do perfil da cabine (decide o material de cada faixa da casca). */
	enum ECamTag : uint8 { CAM_TAG_PINTURA, CAM_TAG_VIDRO, CAM_TAG_BORRACHA };

	struct FCamSecao
	{
		UMaterialInterface* Mat = nullptr;
		TArray<FVector> V;
		TArray<int32> T;
		TArray<FVector> N;
		TArray<FVector2D> UV;
	};

	/** Area com sinal de um contorno 2D (positiva = anti-horario). */
	float CAM_Area(const TArray<FVector2D>& P)
	{
		double A = 0.0;
		for (int32 i = 0; i < P.Num(); i++)
		{
			const FVector2D& Pa = P[i];
			const FVector2D& Pb = P[(i + 1) % P.Num()];
			A += Pa.X * Pb.Y - Pb.X * Pa.Y;
		}
		return static_cast<float>(A * 0.5);
	}

	float CAM_Cruz(const FVector2D& A, const FVector2D& B, const FVector2D& C)
	{
		return static_cast<float>((B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X));
	}

	/** Triangulacao por orelhas de um poligono simples (qualquer sentido); triangulos sempre anti-horarios. */
	bool CAM_Triangular(const TArray<FVector2D>& P, TArray<int32>& Saida)
	{
		const int32 N = P.Num();
		if (N < 3) return false;
		TArray<int32> L;
		L.Reserve(N);
		const bool bAnti = CAM_Area(P) >= 0.f;
		for (int32 i = 0; i < N; i++)
		{
			// Pula pontos repetidos (o recorte deixa alguns) para nao travar as orelhas.
			const int32 Ii = bAnti ? i : N - 1 - i;
			if (L.Num() > 0 && (P[Ii] - P[L.Last()]).Size() < CAM_EPS) continue;
			L.Add(Ii);
		}
		while (L.Num() > 3 && (P[L[0]] - P[L.Last()]).Size() < CAM_EPS) L.RemoveAt(L.Num() - 1);
		// Tira os pontos alinhados (nunca sao orelha e podem sobrar no fim).
		for (int32 k = 0; k < L.Num() && L.Num() > 3;)
		{
			const FVector2D& A = P[L[(k + L.Num() - 1) % L.Num()]];
			const FVector2D& B = P[L[k]];
			const FVector2D& C = P[L[(k + 1) % L.Num()]];
			if (FMath::Abs(CAM_Cruz(A, B, C)) < 1.e-3f * FMath::Max(1.f, static_cast<float>((C - A).Size()))) L.RemoveAt(k);
			else k++;
		}
		int32 Voltas = 0;
		while (L.Num() > 3 && Voltas++ < 4 * N)
		{
			bool bCortou = false;
			for (int32 k = 0; k < L.Num() && !bCortou; k++)
			{
				const int32 Ia = L[(k + L.Num() - 1) % L.Num()], Ib = L[k], Ic = L[(k + 1) % L.Num()];
				if (CAM_Cruz(P[Ia], P[Ib], P[Ic]) <= 1.e-4f) continue;
				bool bOrelha = true;
				for (int32 m = 0; m < L.Num() && bOrelha; m++)
				{
					const int32 Im = L[m];
					if (Im == Ia || Im == Ib || Im == Ic) continue;
					const FVector2D& Q = P[Im];
					if (CAM_Cruz(P[Ia], P[Ib], Q) > 1.e-4f && CAM_Cruz(P[Ib], P[Ic], Q) > 1.e-4f && CAM_Cruz(P[Ic], P[Ia], Q) > 1.e-4f) bOrelha = false;
				}
				if (!bOrelha) continue;
				Saida.Add(Ia);
				Saida.Add(Ib);
				Saida.Add(Ic);
				L.RemoveAt(k);
				bCortou = true;
			}
			if (!bCortou)
			{
				// Nenhuma orelha limpa (contorno quase degenerado): corta a ponta mais convexa mesmo assim.
				int32 Melhor = 0;
				float MaiorCruz = -1.e9f;
				for (int32 k = 0; k < L.Num(); k++)
				{
					const float Cz = CAM_Cruz(P[L[(k + L.Num() - 1) % L.Num()]], P[L[k]], P[L[(k + 1) % L.Num()]]);
					if (Cz > MaiorCruz) { MaiorCruz = Cz; Melhor = k; }
				}
				if (MaiorCruz > 0.f)
				{
					Saida.Add(L[(Melhor + L.Num() - 1) % L.Num()]);
					Saida.Add(L[Melhor]);
					Saida.Add(L[(Melhor + 1) % L.Num()]);
				}
				L.RemoveAt(Melhor);
			}
		}
		if (L.Num() == 3 && CAM_Cruz(P[L[0]], P[L[1]], P[L[2]]) > 1.e-4f)
		{
			Saida.Add(L[0]);
			Saida.Add(L[1]);
			Saida.Add(L[2]);
		}
		return Saida.Num() > 0;
	}

	/** Corta o poligono pelo semiplano Normal . p <= Limite (Sutherland-Hodgman). */
	TArray<FVector2D> CAM_Cortar(const TArray<FVector2D>& P, const FVector2D& Normal, float Limite)
	{
		TArray<FVector2D> Saida;
		const int32 N = P.Num();
		for (int32 i = 0; i < N; i++)
		{
			const FVector2D& A = P[i];
			const FVector2D& B = P[(i + 1) % N];
			const float Da = static_cast<float>(FVector2D::DotProduct(Normal, A)) - Limite;
			const float Db = static_cast<float>(FVector2D::DotProduct(Normal, B)) - Limite;
			if (Da <= 0.f) Saida.Add(A);
			if ((Da < 0.f && Db > 0.f) || (Da > 0.f && Db < 0.f))
			{
				const float Alfa = Da / (Da - Db);
				Saida.Add(A + (B - A) * Alfa);
			}
		}
		return Saida;
	}

	/** Rotacao com o X local na direcao EixoX e o Z local o mais perto possivel de EixoZ. */
	FQuat CAM_Eixos(const FVector& EixoX, const FVector& EixoZ)
	{
		return FRotationMatrix::MakeFromXZ(EixoX, EixoZ).ToQuat();
	}

	struct FCamMalha
	{
		TArray<FCamSecao> Secoes;
		/** Transformacao aplicada em tudo que entra (para montar uma peca e copiar em varios lugares). */
		FTransform Xf = FTransform::Identity;

		FCamSecao& Secao(UMaterialInterface* Mat)
		{
			for (FCamSecao& S : Secoes)
				if (S.Mat == Mat) return S;
			Secoes.AddDefaulted();
			Secoes.Last().Mat = Mat;
			return Secoes.Last();
		}

		int32 Vert(FCamSecao& S, const FVector& P, const FVector& Nn, const FVector2D& Uv)
		{
			S.V.Add(Xf.TransformPosition(P));
			S.N.Add(Xf.TransformVectorNoScale(Nn));
			S.UV.Add(Uv);
			return S.V.Num() - 1;
		}

		/** Triangulo A, B, C anti-horario visto do lado de fora (normal chapada). */
		void Tri(UMaterialInterface* Mat, const FVector& A, const FVector& B, const FVector& C)
		{
			FVector Nn = FVector::CrossProduct(B - A, C - A);
			if (!Nn.Normalize()) return;
			// UV planar pelo eixo dominante da normal.
			const int32 Eixo = FMath::Abs(Nn.X) > FMath::Abs(Nn.Y) ? (FMath::Abs(Nn.X) > FMath::Abs(Nn.Z) ? 0 : 2) : (FMath::Abs(Nn.Y) > FMath::Abs(Nn.Z) ? 1 : 2);
			auto Uv = [Eixo](const FVector& Q)
			{
				return Eixo == 0 ? FVector2D(Q.Y, Q.Z) * CAM_UV_CM : (Eixo == 1 ? FVector2D(Q.X, Q.Z) * CAM_UV_CM : FVector2D(Q.X, Q.Y) * CAM_UV_CM);
			};
			FCamSecao& S = Secao(Mat);
			const int32 Ia = Vert(S, A, Nn, Uv(A));
			const int32 Ib = Vert(S, B, Nn, Uv(B));
			const int32 Ic = Vert(S, C, Nn, Uv(C));
			S.T.Add(Ia);
			S.T.Add(Ic);
			S.T.Add(Ib);
		}

		/** Quadrilatero plano A, B, C, D anti-horario visto de fora (UV 0..1). */
		void Quad(UMaterialInterface* Mat, const FVector& A, const FVector& B, const FVector& C, const FVector& D)
		{
			FVector Nn = FVector::CrossProduct(B - A, C - A) + FVector::CrossProduct(C - A, D - A);
			if (!Nn.Normalize()) return;
			FCamSecao& S = Secao(Mat);
			const int32 Ia = Vert(S, A, Nn, FVector2D(0.f, 0.f));
			const int32 Ib = Vert(S, B, Nn, FVector2D(1.f, 0.f));
			const int32 Ic = Vert(S, C, Nn, FVector2D(1.f, 1.f));
			const int32 Id = Vert(S, D, Nn, FVector2D(0.f, 1.f));
			S.T.Append({ Ia, Ic, Ib, Ia, Id, Ic });
		}

		/** Poligono plano: ponto = Origem + EixoU * u + EixoV * v; a face olha para EixoU x EixoV. */
		void Poligono(UMaterialInterface* Mat, const TArray<FVector2D>& Contorno, const FVector& Origem, const FVector& EixoU, const FVector& EixoV)
		{
			TArray<int32> Tr;
			if (!CAM_Triangular(Contorno, Tr)) return;
			auto Ponto = [&](int32 I) { return Origem + EixoU * Contorno[I].X + EixoV * Contorno[I].Y; };
			for (int32 k = 0; k + 2 < Tr.Num(); k += 3) Tri(Mat, Ponto(Tr[k]), Ponto(Tr[k + 1]), Ponto(Tr[k + 2]));
		}

		/**
		 * Grade de pontos P[j * CU + i] (u = i, v = j); normal = dP/du x dP/dv (diferenca central, como o FBuqueGeo).
		 * Fechada em u: a coluna CU - 1 repete a coluna 0. MatDe(i, j) escolhe o material de cada quadrado (nullptr pula).
		 */
		void Grade(int32 CU, int32 CV, const TArray<FVector>& P, bool bFecharU, TFunctionRef<UMaterialInterface*(int32, int32)> MatDe)
		{
			if (CU < 2 || CV < 2 || P.Num() < CU * CV) return;
			TArray<FVector> Nr;
			Nr.SetNum(CU * CV);
			for (int32 j = 0; j < CV; j++)
				for (int32 i = 0; i < CU; i++)
				{
					int32 I0 = i - 1, I1 = i + 1;
					if (bFecharU)
					{
						if (I0 < 0) I0 = CU - 2;
						if (I1 > CU - 1) I1 = 1;
					}
					else
					{
						I0 = FMath::Max(I0, 0);
						I1 = FMath::Min(I1, CU - 1);
					}
					const int32 J0 = FMath::Max(j - 1, 0), J1 = FMath::Min(j + 1, CV - 1);
					FVector Nn = FVector::CrossProduct(P[j * CU + I1] - P[j * CU + I0], P[J1 * CU + i] - P[J0 * CU + i]);
					if (!Nn.Normalize()) Nn = FVector::UpVector;
					Nr[j * CU + i] = Nn;
				}
			for (int32 j = 0; j + 1 < CV; j++)
				for (int32 i = 0; i + 1 < CU; i++)
				{
					UMaterialInterface* Mat = MatDe(i, j);
					if (!Mat) continue;
					FCamSecao& S = Secao(Mat);
					const int32 Ka = j * CU + i, Kb = Ka + 1, Kc = Ka + CU, Kd = Kc + 1;
					const float U0 = static_cast<float>(i) / (CU - 1), U1 = static_cast<float>(i + 1) / (CU - 1);
					const float V0 = static_cast<float>(j) / (CV - 1), V1 = static_cast<float>(j + 1) / (CV - 1);
					const int32 Ia = Vert(S, P[Ka], Nr[Ka], FVector2D(U0, V0));
					const int32 Ib = Vert(S, P[Kb], Nr[Kb], FVector2D(U1, V0));
					const int32 Ic = Vert(S, P[Kc], Nr[Kc], FVector2D(U0, V1));
					const int32 Id = Vert(S, P[Kd], Nr[Kd], FVector2D(U1, V1));
					S.T.Append({ Ia, Ic, Ib, Ib, Ic, Id });
				}
		}

		/**
		 * Bloco com quinas arredondadas: meias medidas Meia (cm), raio Rc nas arestas verticais e Re nas horizontais
		 * (Re <= Rc), centrado na origem de T (rotacao + posicao).
		 */
		void Bloco(UMaterialInterface* Mat, const FTransform& T, const FVector& Meia, float Rc, float Re, int32 Seg = 2)
		{
			const float Mx = static_cast<float>(Meia.X), My = static_cast<float>(Meia.Y), Mz = static_cast<float>(Meia.Z);
			const float RcB = FMath::Clamp(Rc, 0.15f, FMath::Min(Mx, My) - 0.01f);
			const float ReB = FMath::Clamp(Re, 0.f, FMath::Min(RcB - 0.1f, Mz - 0.01f));
			const float A0 = Mx - RcB, B0 = My - RcB;
			// Contorno em planta (anti-horario visto de cima): centro do arco de cada quina e direcao para fora.
			TArray<FVector2D> Centro, Dir;
			const float Sx[] = { 1.f, -1.f, -1.f, 1.f }, Sy[] = { 1.f, 1.f, -1.f, -1.f };
			for (int32 k = 0; k < 4; k++)
				for (int32 s = 0; s <= Seg; s++)
				{
					const float Ang = UE_PI * 0.5f * (k + static_cast<float>(s) / Seg);
					Centro.Add(FVector2D(Sx[k] * A0, Sy[k] * B0));
					Dir.Add(FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)));
				}
			// Copia antes: Add(Arr[0]) com realocacao e proibido (assert do TArray).
			const FVector2D Centro0 = Centro[0], Dir0 = Dir[0];
			Centro.Add(Centro0);
			Dir.Add(Dir0);
			// Perfil (afastamento para fora, altura) de baixo para cima.
			TArray<FVector2D> Perfil;
			if (ReB < 0.05f)
			{
				Perfil.Add(FVector2D(RcB, -Mz));
				Perfil.Add(FVector2D(RcB, Mz));
			}
			else
			{
				for (int32 s = 0; s <= Seg; s++)
				{
					const float Phi = -UE_PI * 0.5f + UE_PI * 0.5f * s / Seg;
					Perfil.Add(FVector2D(RcB - ReB + ReB * FMath::Cos(Phi), -Mz + ReB + ReB * FMath::Sin(Phi)));
				}
				for (int32 s = 0; s <= Seg; s++)
				{
					const float Phi = UE_PI * 0.5f * s / Seg;
					Perfil.Add(FVector2D(RcB - ReB + ReB * FMath::Cos(Phi), Mz - ReB + ReB * FMath::Sin(Phi)));
				}
			}
			const int32 CU = Centro.Num(), CV = Perfil.Num();
			TArray<FVector> P;
			P.SetNum(CU * CV);
			for (int32 j = 0; j < CV; j++)
				for (int32 i = 0; i < CU; i++)
				{
					const FVector2D Q = Centro[i] + Dir[i] * Perfil[j].X;
					P[j * CU + i] = T.TransformPosition(FVector(Q.X, Q.Y, Perfil[j].Y));
				}
			Grade(CU, CV, P, true, [Mat](int32, int32) { return Mat; });
			// Tampas (leque a partir do centro).
			const float Sb = static_cast<float>(Perfil[0].X), St = static_cast<float>(Perfil.Last().X);
			const FVector Cima = T.TransformPosition(FVector(0.f, 0.f, Mz)), Baixo = T.TransformPosition(FVector(0.f, 0.f, -Mz));
			for (int32 i = 0; i + 1 < CU; i++)
			{
				const FVector2D Qa = Centro[i] + Dir[i] * St, Qb = Centro[i + 1] + Dir[i + 1] * St;
				const FVector2D Ra = Centro[i] + Dir[i] * Sb, Rb = Centro[i + 1] + Dir[i + 1] * Sb;
				if ((Qb - Qa).Size() > 1.e-3)
					Tri(Mat, Cima, T.TransformPosition(FVector(Qa.X, Qa.Y, Mz)), T.TransformPosition(FVector(Qb.X, Qb.Y, Mz)));
				if ((Rb - Ra).Size() > 1.e-3)
					Tri(Mat, Baixo, T.TransformPosition(FVector(Rb.X, Rb.Y, -Mz)), T.TransformPosition(FVector(Ra.X, Ra.Y, -Mz)));
			}
		}

		/** Caixa de arestas vivas (6 faces chapadas). */
		void Caixa(UMaterialInterface* Mat, const FVector& Centro, const FVector& Meia, const FQuat& Giro = FQuat::Identity)
		{
			auto Canto = [&](float Sx, float Sy, float Sz) { return Centro + Giro.RotateVector(FVector(Sx * Meia.X, Sy * Meia.Y, Sz * Meia.Z)); };
			Quad(Mat, Canto(1, -1, -1), Canto(1, 1, -1), Canto(1, 1, 1), Canto(1, -1, 1));
			Quad(Mat, Canto(-1, 1, -1), Canto(-1, -1, -1), Canto(-1, -1, 1), Canto(-1, 1, 1));
			Quad(Mat, Canto(1, 1, -1), Canto(-1, 1, -1), Canto(-1, 1, 1), Canto(1, 1, 1));
			Quad(Mat, Canto(-1, -1, -1), Canto(1, -1, -1), Canto(1, -1, 1), Canto(-1, -1, 1));
			Quad(Mat, Canto(-1, -1, 1), Canto(1, -1, 1), Canto(1, 1, 1), Canto(-1, 1, 1));
			Quad(Mat, Canto(-1, 1, -1), Canto(1, 1, -1), Canto(1, -1, -1), Canto(-1, -1, -1));
		}

		/** Junta vertices iguais (posicao, normal e UV) de cada secao: a malha final fica bem menor. */
		void Soldar()
		{
			struct FCamChave
			{
				int32 K[8];
				int32 Indice;
			};
			for (FCamSecao& S : Secoes)
			{
				const int32 N = S.V.Num();
				if (N == 0) continue;
				TArray<FCamChave> Ch;
				Ch.SetNum(N);
				for (int32 i = 0; i < N; i++)
				{
					const FVector& P = S.V[i];
					const FVector& Nn = S.N[i];
					const FVector2D& Uv = S.UV[i];
					const double Q[8] = { P.X * 50.0, P.Y * 50.0, P.Z * 50.0, Nn.X * 200.0, Nn.Y * 200.0, Nn.Z * 200.0, Uv.X * 500.0, Uv.Y * 500.0 };
					for (int32 k = 0; k < 8; k++) Ch[i].K[k] = static_cast<int32>(FMath::RoundToDouble(Q[k]));
					Ch[i].Indice = i;
				}
				Ch.Sort([](const FCamChave& A, const FCamChave& B)
				{
					for (int32 k = 0; k < 8; k++)
						if (A.K[k] != B.K[k]) return A.K[k] < B.K[k];
					return false;
				});
				TArray<int32> Novo;
				Novo.SetNum(N);
				TArray<FVector> V2, N2;
				TArray<FVector2D> U2;
				for (int32 i = 0; i < N; i++)
				{
					bool bIgual = i > 0;
					for (int32 k = 0; k < 8 && bIgual; k++) bIgual = Ch[i].K[k] == Ch[i - 1].K[k];
					if (!bIgual)
					{
						V2.Add(S.V[Ch[i].Indice]);
						N2.Add(S.N[Ch[i].Indice]);
						U2.Add(S.UV[Ch[i].Indice]);
					}
					Novo[Ch[i].Indice] = V2.Num() - 1;
				}
				for (int32& Indice : S.T) Indice = Novo[Indice];
				S.V = V2;
				S.N = N2;
				S.UV = U2;
			}
		}

		/** Copia uma geometria do FBuqueGeo (Torno, Tubo, Elipsoide...). */
		void Geo(const FBuqueGeo& G)
		{
			for (const FBuqueGeo::FSecaoGeo& O : G.Secoes())
			{
				if (O.V.Num() == 0) continue;
				FCamSecao& S = Secao(O.Mat);
				const int32 Inicio = S.V.Num();
				for (int32 i = 0; i < O.V.Num(); i++) Vert(S, O.V[i], O.N[i], O.UV.IsValidIndex(i) ? O.UV[i] : FVector2D(0.f, 0.f));
				for (const int32 Indice : O.T) S.T.Add(Inicio + Indice);
			}
		}

		/** Solido de revolucao em volta do Z local de T (perfil (raio, z) como o FBuqueGeo::Torno). */
		void Torno(UMaterialInterface* Mat, const FTransform& T, const TArray<FVector2D>& Perfil, int32 Lados, float Quebra = 40.f)
		{
			FBuqueGeo G;
			G.Xf = T;
			G.Torno(Mat, Perfil, Lados, Quebra);
			Geo(G);
		}

		/** Cilindro fechado de raio R e comprimento L ao longo do Z local de T (centrado). */
		void Cilindro(UMaterialInterface* Mat, const FTransform& T, float R, float L, int32 Lados = 12)
		{
			Torno(Mat, T, { FVector2D(0.f, -L * 0.5f), FVector2D(R, -L * 0.5f), FVector2D(R, L * 0.5f), FVector2D(0.f, L * 0.5f) }, Lados);
		}

		void Tubo(UMaterialInterface* Mat, const TArray<FVector>& Pts, float R, int32 Lados = 6)
		{
			FBuqueGeo G;
			G.Tubo(Mat, Pts, R, R, Lados);
			Geo(G);
		}

		void Elipsoide(UMaterialInterface* Mat, const FVector& Centro, const FQuat& Giro, const FVector& Raios, int32 NU = 10, int32 NV = 7)
		{
			FBuqueGeo G;
			G.Elipsoide(Mat, Centro, Giro, Raios, NU, NV);
			Geo(G);
		}

		int32 Vertices() const
		{
			int32 Total = 0;
			for (const FCamSecao& S : Secoes) Total += S.V.Num();
			return Total;
		}
	};

	/** Canto de um perfil 2D: ponto, raio do arredondado e tag do trecho que sai dele. */
	struct FCamCanto
	{
		FVector2D P;
		float Raio = 0.f;
		uint8 Tag = CAM_TAG_PINTURA;
	};

	/**
	 * Perfil fechado com cantos arredondados. Saida: pontos e a tag do trecho de cada ponto ao seguinte. Trechos retos
	 * ganham pontos a 1 cm das pontas (sombreado chapado); trechos de vidro ganham Borda cm de borracha em cada ponta.
	 */
	void CAM_Perfil(const TArray<FCamCanto>& Cantos, float Borda, TArray<FVector2D>& Pts, TArray<uint8>& Tags)
	{
		const int32 N = Cantos.Num();
		TArray<FVector2D> Entra, Sai;   // tangencia de chegada e de saida de cada canto
		TArray<TArray<FVector2D>> Arcos;
		Entra.SetNum(N);
		Sai.SetNum(N);
		Arcos.SetNum(N);
		for (int32 k = 0; k < N; k++)
		{
			const FVector2D P = Cantos[k].P;
			const FVector2D A = Cantos[(k + N - 1) % N].P, B = Cantos[(k + 1) % N].P;
			const FVector2D Ua = (A - P).GetSafeNormal(), Ub = (B - P).GetSafeNormal();
			const float CosAng = FMath::Clamp(static_cast<float>(FVector2D::DotProduct(Ua, Ub)), -1.f, 1.f);
			const float Meio = 0.5f * FMath::Acos(CosAng);
			const float LimT = 0.45f * static_cast<float>(FMath::Min((A - P).Size(), (B - P).Size()));
			if (Cantos[k].Raio <= 0.f || Meio > UE_PI * 0.5f - 0.01f || Meio < 0.01f)
			{
				Entra[k] = Sai[k] = P;
				Arcos[k].Add(P);
				continue;
			}
			const float Tg = FMath::Min(Cantos[k].Raio / FMath::Tan(Meio), LimT);
			const float R = Tg * FMath::Tan(Meio);
			Entra[k] = P + Ua * Tg;
			Sai[k] = P + Ub * Tg;
			const FVector2D Bis = (Ua + Ub).GetSafeNormal();
			const FVector2D C = P + Bis * (R / FMath::Sin(Meio));
			const float A0 = FMath::Atan2(static_cast<float>(Entra[k].Y - C.Y), static_cast<float>(Entra[k].X - C.X));
			float A1 = FMath::Atan2(static_cast<float>(Sai[k].Y - C.Y), static_cast<float>(Sai[k].X - C.X));
			float Delta = A1 - A0;
			while (Delta > UE_PI) Delta -= 2.f * UE_PI;
			while (Delta < -UE_PI) Delta += 2.f * UE_PI;
			const int32 Seg = FMath::Clamp(FMath::CeilToInt(FMath::Abs(Delta) * R / 4.f), 2, 8);
			for (int32 s = 0; s <= Seg; s++)
			{
				const float Ang = A0 + Delta * s / Seg;
				Arcos[k].Add(FVector2D(C.X + R * FMath::Cos(Ang), C.Y + R * FMath::Sin(Ang)));
			}
		}
		for (int32 k = 0; k < N; k++)
		{
			for (int32 s = 0; s < Arcos[k].Num(); s++)
			{
				Pts.Add(Arcos[k][s]);
				Tags.Add(CAM_TAG_PINTURA);
			}
			// Trecho reto ate o proximo canto.
			const FVector2D A = Sai[k], B = Entra[(k + 1) % N];
			const float Comp = static_cast<float>((B - A).Size());
			const FVector2D Dir = (B - A).GetSafeNormal();
			const uint8 Tag = Cantos[k].Tag;
			Tags.Last() = Tag;
			if (Comp < 3.f) continue;
			const float Ponta = Tag == CAM_TAG_VIDRO ? FMath::Min(Borda, Comp * 0.3f) : 1.f;
			if (Tag == CAM_TAG_VIDRO) Tags.Last() = CAM_TAG_BORRACHA;
			Pts.Add(A + Dir * Ponta);
			Tags.Add(Tag);
			Pts.Add(B - Dir * Ponta);
			Tags.Add(Tag == CAM_TAG_VIDRO ? static_cast<uint8>(CAM_TAG_BORRACHA) : Tag);
		}
	}

	/** Normal para fora de cada ponto de um perfil percorrido no sentido horario (x direita, z cima). */
	TArray<FVector2D> CAM_NormaisPerfil(const TArray<FVector2D>& Pts)
	{
		TArray<FVector2D> Nr;
		const int32 N = Pts.Num();
		Nr.SetNum(N);
		for (int32 i = 0; i < N; i++)
		{
			const FVector2D Tg = (Pts[(i + 1) % N] - Pts[(i + N - 1) % N]).GetSafeNormal();
			Nr[i] = FVector2D(-Tg.Y, Tg.X);
		}
		return Nr;
	}

	/** Maior X do perfil na altura Z (a face da frente da cabine naquela altura). */
	float CAM_XNaAltura(const TArray<FVector2D>& Pts, float Z)
	{
		float Melhor = -1.e6f;
		for (int32 i = 0; i < Pts.Num(); i++)
		{
			const FVector2D& A = Pts[i];
			const FVector2D& B = Pts[(i + 1) % Pts.Num()];
			if ((A.Y - Z) * (B.Y - Z) > 0.0 || FMath::Abs(B.Y - A.Y) < 1.e-4) continue;
			const float Alfa = static_cast<float>((Z - A.Y) / (B.Y - A.Y));
			Melhor = FMath::Max(Melhor, static_cast<float>(A.X + (B.X - A.X) * Alfa));
		}
		return Melhor;
	}

	// ======================= caminhao: pecas da geometria =======================

	/** Materiais do caminhao (criados pelo kit do mundo; todos cacheados e compartilhados entre caminhoes). */
	struct FCamMats
	{
		UMaterialInterface* Pintura = nullptr;      // cabine
		UMaterialInterface* Faixa = nullptr;        // cor da faixa / adesivo
		UMaterialInterface* Bau = nullptr;
		UMaterialInterface* BauInterno = nullptr;
		UMaterialInterface* Piso = nullptr;
		UMaterialInterface* Aluminio = nullptr;
		UMaterialInterface* Cromo = nullptr;
		UMaterialInterface* Espelho = nullptr;
		UMaterialInterface* Vidro = nullptr;
		UMaterialInterface* Plastico = nullptr;     // plastico preto texturizado (grade, retrovisor)
		UMaterialInterface* ParaChoque = nullptr;
		UMaterialInterface* Borracha = nullptr;
		UMaterialInterface* Pneu = nullptr;
		UMaterialInterface* Aro = nullptr;
		UMaterialInterface* Cubo = nullptr;
		UMaterialInterface* Chassi = nullptr;
		UMaterialInterface* Farol = nullptr;        // lampada (emissivo)
		UMaterialInterface* Drl = nullptr;          // luz diurna de LED (emissivo)
		UMaterialInterface* Lente = nullptr;
		UMaterialInterface* Ambar = nullptr;        // lanternas laterais e do teto
		UMaterialInterface* FreioApagado = nullptr;
		UMaterialInterface* ReApagado = nullptr;
		UMaterialInterface* SetaApagada = nullptr;
		UMaterialInterface* Catadioptrico = nullptr;
		UMaterialInterface* Protecao = nullptr;     // protecao lateral (amarela ou cinza)
		UMaterialInterface* RefVermelho = nullptr;
		UMaterialInterface* RefBranco = nullptr;
		UMaterialInterface* PlacaBranca = nullptr;
		UMaterialInterface* PlacaAzul = nullptr;
		UMaterialInterface* Interior = nullptr;
		UMaterialInterface* Painel = nullptr;
		UMaterialInterface* Banco = nullptr;
		UMaterialInterface* Pele = nullptr;
		UMaterialInterface* Camisa = nullptr;
		UMaterialInterface* Calca = nullptr;
		UMaterialInterface* Bone = nullptr;
		UMaterialInterface* Cabelo = nullptr;
		UMaterialInterface* Escuro = nullptr;       // olhos, oculos, furos do aro
		UMaterialInterface* LogoPetala = nullptr;
		UMaterialInterface* LogoMiolo = nullptr;
		UMaterialInterface* LogoFolha = nullptr;
		UMaterialInterface* Frio = nullptr;         // carenagem da unidade de refrigeracao
		UMaterialInterface* Grelha = nullptr;
		UMaterialInterface* Escape = nullptr;
	};

	/** Texto (UTextRenderComponent) de uma peca. Parte: 0 carroceria, 1 porta esquerda, 2 porta direita. */
	struct FCamTexto
	{
		int32 Parte = 0;
		FString Texto;
		FVector Pos = FVector::ZeroVector;
		FRotator Giro = FRotator::ZeroRotator;
		float Tamanho = 10.f;
		FColor Cor = FColor::White;
	};

	struct FCamRoda
	{
		FVector Pos = FVector::ZeroVector;   // centro da roda (cm, preso na raiz)
		bool bDianteira = false;
		int32 Malha = 0;
	};

	/** Tudo que o ACaminhao precisa para montar os componentes (as malhas e onde ficam os pivos). */
	struct FCamPecas
	{
		FCamMalha Corpo, PortaE, PortaD, Cabeca, Volante, LuzFreio, LuzRe, SetaE, SetaD;
		TArray<FCamMalha> MalhasRoda;
		TArray<FCamRoda> Rodas;
		TArray<FCamTexto> Textos;
		FVector PosPortaE = FVector::ZeroVector, PosPortaD = FVector::ZeroVector;
		FVector PosCabeca = FVector::ZeroVector, PosColuna = FVector::ZeroVector;
		FRotator GiroColuna = FRotator::ZeroRotator;
		FVector Farol = FVector::ZeroVector;
	};

	/** Medidas em cm (do FDocaTipo) e escolhas de estilo. */
	struct FCamDim
	{
		int32 Tipo = 0;
		bool bCapo = false;           // cabine com capo curto (VUC, estilo Daily) ou cara-chata (Delivery/Accelo)
		bool bRefrig = false;
		bool bDuplo = false;          // rodado duplo atras
		float XF = 0.f, XCF = 0.f, XC = 0.f, XR = 0.f, XB = 0.f;
		float W = 0.f, Wc = 0.f, ZP = 0.f, ZT = 0.f, H = 0.f, L = 0.f;
		float ZC0 = 0.f, ZC1 = 0.f, ZW0 = 0.f, ZW1 = 0.f, ZCinta = 0.f;
		float EE = 0.f, RR = 0.f, LP = 0.f, LD = 0.f, EixoA = 0.f, EixoB = 0.f, EixoMin = 0.f, EixoMax = 0.f;
		float XPara = 0.f;            // base do para-brisa
		float YMot = 0.f;
		float YRodaF = 0.f, YRodaT = 0.f;
		float LargFolha = 0.f;
	};

	// Medidas fixas (cm).
	constexpr float CAM_RAIO_CABINE = 7.f;          // arredondado das arestas laterais da cabine
	constexpr float CAM_BORRACHA_VIDRO = 3.5f;      // borracha em volta do para-brisa
	constexpr float CAM_PILAR = 8.f;                // coluna A entre o para-brisa e a janela
	constexpr float CAM_PAREDE = 4.f;               // espessura das paredes do bau
	constexpr float CAM_REFLETIVA_SEG = 25.f;       // faixa refletiva: segmentos vermelho/branco
	constexpr float CAM_REFLETIVA_ALT = 5.f;
	constexpr float CAM_FRISO_PASSO = 62.f;         // colunas externas do bau seco

	/** Rotacao que leva o Z local para +X (pecas de revolucao viradas para a frente). */
	FQuat CAM_ParaFrente()
	{
		return CAM_Eixos(FVector(0.f, 1.f, 0.f), FVector(1.f, 0.f, 0.f));
	}

	/** Face retangular centrada (EixoU e EixoV com o tamanho das meias medidas) virada para Normal. */
	void CAM_Face(FCamMalha& G, UMaterialInterface* Mat, const FVector& Centro, const FVector& EixoU, const FVector& EixoV, const FVector& Normal)
	{
		const FVector A = Centro - EixoU - EixoV, B = Centro + EixoU - EixoV, C = Centro + EixoU + EixoV, D = Centro - EixoU + EixoV;
		if (FVector::DotProduct(FVector::CrossProduct(B - A, D - A), Normal) >= 0.0) G.Quad(Mat, A, B, C, D);
		else G.Quad(Mat, A, D, C, B);
	}

	/** Faixa refletiva (vermelho e branco alternados) de A ate B, virada para Normal, Cima = direcao da altura. */
	void CAM_Refletiva(FCamMalha& G, const FCamMats& Mt, const FVector& A, const FVector& B, const FVector& Normal, const FVector& Cima, float Alt, float Seg = CAM_REFLETIVA_SEG)
	{
		const float Comp = static_cast<float>((B - A).Size());
		const int32 N = FMath::Max(1, FMath::RoundToInt(Comp / Seg));
		const FVector Dir = (B - A) / Comp;
		const float Passo = Comp / N;
		for (int32 i = 0; i < N; i++)
		{
			const FVector Centro = A + Dir * (Passo * (i + 0.5f));
			CAM_Face(G, i % 2 == 0 ? Mt.RefVermelho : Mt.RefBranco, Centro, Dir * (Passo * 0.5f - 0.15f), Cima * (Alt * 0.5f), Normal);
		}
	}

	/** Poligono (x, z) desenhado no plano Y fixo, virado para fora do lado Lado (-1 esquerda, +1 direita). */
	void CAM_Lateral(FCamMalha& G, UMaterialInterface* Mat, const TArray<FVector2D>& Contorno, float Y, float Lado)
	{
		if (Contorno.Num() < 3) return;
		if (Lado < 0.f)
		{
			G.Poligono(Mat, Contorno, FVector(0.f, Y, 0.f), FVector(1.f, 0.f, 0.f), FVector(0.f, 0.f, 1.f));   // X x Z = -Y
		}
		else
		{
			TArray<FVector2D> Troca;
			for (const FVector2D& Q : Contorno) Troca.Add(FVector2D(Q.Y, Q.X));
			G.Poligono(Mat, Troca, FVector(0.f, Y, 0.f), FVector(0.f, 0.f, 1.f), FVector(1.f, 0.f, 0.f));      // Z x X = +Y
		}
	}

	/** Contorno fechado (x, z) como friso fino (largura Larg) no plano Y, para fora. */
	void CAM_Contorno(FCamMalha& G, UMaterialInterface* Mat, const TArray<FVector2D>& Pts, float Larg, float Y, float Lado, bool bFechado = true)
	{
		const int32 N = Pts.Num();
		for (int32 i = 0; i < (bFechado ? N : N - 1); i++)
		{
			const FVector2D A = Pts[i], B = Pts[(i + 1) % N];
			const FVector2D Dir = (B - A).GetSafeNormal();
			if ((B - A).Size() < 0.2) continue;
			const FVector2D Lat(-Dir.Y * Larg * 0.5f, Dir.X * Larg * 0.5f);
			// Estende meia largura nas pontas para fechar as quinas.
			const FVector2D A2 = A - Dir * (Larg * 0.5f), B2 = B + Dir * (Larg * 0.5f);
			CAM_Lateral(G, Mat, { A2 - Lat, B2 - Lat, B2 + Lat, A2 + Lat }, Y, Lado);
		}
	}

	/** Logo de flor (5 petalas, miolo e folha) no plano (Cima, Normal), centro em Centro, raio R. */
	void CAM_Logo(FCamMalha& G, const FCamMats& Mt, const FVector& Centro, const FVector& Normal, const FVector& Cima, float R)
	{
		const FVector EixoU = FVector::CrossProduct(Cima, Normal), EixoV = Cima;   // U x V = Normal
		// Folha e talo (atras da flor).
		TArray<FVector2D> Folha;
		for (int32 i = 0; i < 16; i++)
		{
			const float A = 2.f * UE_PI * i / 16.f;
			Folha.Add(FVector2D(0.55f * R * FMath::Cos(A), 0.2f * R * FMath::Sin(A)));
		}
		const float AngF = FMath::DegreesToRadians(-35.f);
		TArray<FVector2D> FolhaG;
		for (const FVector2D& Q : Folha)
		{
			const FVector2D Qr(Q.X * FMath::Cos(AngF) - Q.Y * FMath::Sin(AngF), Q.X * FMath::Sin(AngF) + Q.Y * FMath::Cos(AngF));
			FolhaG.Add(Qr + FVector2D(0.55f * R, -0.95f * R));
		}
		G.Poligono(Mt.LogoFolha, FolhaG, Centro + Normal * 0.2f, EixoU, EixoV);
		G.Poligono(Mt.LogoFolha, { FVector2D(-0.06f * R, -1.45f * R), FVector2D(0.06f * R, -1.45f * R), FVector2D(0.06f * R, -0.4f * R), FVector2D(-0.06f * R, -0.4f * R) },
			Centro + Normal * 0.2f, EixoU, EixoV);
		// Petalas: r(theta) com cinco lobos.
		TArray<FVector2D> Flor;
		for (int32 i = 0; i < 60; i++)
		{
			const float A = 2.f * UE_PI * i / 60.f + UE_PI * 0.5f;
			const float Lobo = FMath::Abs(FMath::Cos(2.5f * (A - UE_PI * 0.5f)));
			const float Rr = R * (0.42f + 0.58f * FMath::Pow(Lobo, 0.7f));
			Flor.Add(FVector2D(Rr * FMath::Cos(A), Rr * FMath::Sin(A)));
		}
		G.Poligono(Mt.LogoPetala, Flor, Centro + Normal * 0.35f, EixoU, EixoV);
		TArray<FVector2D> Miolo;
		for (int32 i = 0; i < 20; i++)
		{
			const float A = 2.f * UE_PI * i / 20.f;
			Miolo.Add(FVector2D(0.3f * R * FMath::Cos(A), 0.3f * R * FMath::Sin(A)));
		}
		G.Poligono(Mt.LogoMiolo, Miolo, Centro + Normal * 0.5f, EixoU, EixoV);
	}

	/** Placa Mercosul (40 x 13 cm) virada para Yaw (0 = frente +X, 180 = tras). */
	void CAM_Placa(FCamMalha& G, TArray<FCamTexto>& Textos, int32 Parte, const FCamMats& Mt, const FVector& Centro, float Yaw, const FString& Placa)
	{
		const FQuat Q = FRotator(0.f, Yaw, 0.f).Quaternion();
		const FVector Fx = Q.RotateVector(FVector(1.f, 0.f, 0.f));
		G.Bloco(Mt.PlacaBranca, FTransform(Q, Centro), FVector(0.5f, 20.f, 6.5f), 1.f, 0.3f, 1);
		G.Bloco(Mt.PlacaAzul, FTransform(Q, Centro + Fx * 0.3f + FVector(0.f, 0.f, 4.8f)), FVector(0.3f, 19.6f, 1.5f), 0.5f, 0.f, 1);
		FCamTexto Br;
		Br.Parte = Parte;
		Br.Texto = TEXT("BRASIL");
		Br.Pos = Centro + Fx * 0.8f + FVector(0.f, 0.f, 4.8f);
		Br.Giro = FRotator(0.f, Yaw, 0.f);
		Br.Tamanho = 2.4f;
		Br.Cor = FColor::White;
		Textos.Add(Br);
		FCamTexto Ch = Br;
		Ch.Texto = Placa;
		Ch.Pos = Centro + Fx * 0.8f + FVector(0.f, 0.f, -1.4f);
		Ch.Tamanho = 8.f;
		Ch.Cor = FColor(25, 25, 25);
		Textos.Add(Ch);
	}

	// ---------- cabine ----------

	void CAM_Cabine(FCamPecas& P, const FCamDim& D, const FCamMats& Mt, const FDocaEmpresa& E, int32 Semente)
	{
		FCamMalha& G = P.Corpo;
		const float R = CAM_RAIO_CABINE;
		const float XCF = D.XCF, ZC0 = D.ZC0, ZC1 = D.ZC1;
		// Perfil lateral (x, z) no sentido horario: teto para a frente, frente para baixo, fundo para tras, traseira para cima.
		TArray<FCamCanto> Cantos;
		int32 CantoTopoVidro = 0, CantoBaseVidro = 0;
		auto Canto = [&Cantos](float X, float Z, float Raio, uint8 Tag) { FCamCanto C; C.P = FVector2D(X, Z); C.Raio = Raio; C.Tag = Tag; Cantos.Add(C); };
		if (D.bCapo)
		{
			Canto(D.XC, ZC1, 8.f, CAM_TAG_PINTURA);
			Canto(XCF - 122.f, ZC1, 16.f, CAM_TAG_PINTURA);
			CantoTopoVidro = Cantos.Num();
			Canto(XCF - 112.f, D.ZW1, 8.f, CAM_TAG_VIDRO);
			CantoBaseVidro = Cantos.Num();
			Canto(XCF - 64.f, D.ZW0, 6.f, CAM_TAG_PINTURA);
			Canto(XCF - 10.f, ZC0 + 52.f, 16.f, CAM_TAG_PINTURA);
			Canto(XCF, ZC0 + 20.f, 10.f, CAM_TAG_PINTURA);
			Canto(XCF - 3.f, ZC0 - 8.f, 8.f, CAM_TAG_PINTURA);
			Canto(XCF - 38.f, ZC0 - 8.f, 8.f, CAM_TAG_PINTURA);
			Canto(XCF - 44.f, ZC0, 4.f, CAM_TAG_PINTURA);
			Canto(D.XC, ZC0, 8.f, CAM_TAG_PINTURA);
		}
		else
		{
			Canto(D.XC, ZC1, 8.f, CAM_TAG_PINTURA);
			Canto(XCF - 30.f, ZC1, 16.f, CAM_TAG_PINTURA);
			CantoTopoVidro = Cantos.Num();
			Canto(XCF - 24.f, D.ZW1, 8.f, CAM_TAG_VIDRO);
			CantoBaseVidro = Cantos.Num();
			Canto(XCF - 4.f, D.ZW0, 8.f, CAM_TAG_PINTURA);
			Canto(XCF, ZC0 + 40.f, 25.f, CAM_TAG_PINTURA);
			Canto(XCF - 2.f, ZC0 - 16.f, 8.f, CAM_TAG_PINTURA);
			Canto(XCF - 50.f, ZC0 - 16.f, 8.f, CAM_TAG_PINTURA);
			Canto(XCF - 58.f, ZC0, 5.f, CAM_TAG_PINTURA);
			Canto(D.XC, ZC0, 8.f, CAM_TAG_PINTURA);
		}
		TArray<FVector2D> Pf;
		TArray<uint8> Tg;
		CAM_Perfil(Cantos, CAM_BORRACHA_VIDRO, Pf, Tg);
		const TArray<FVector2D> Nf = CAM_NormaisPerfil(Pf);
		const int32 NP = Pf.Num();

		// ---- casca: frente, teto, fundo e traseira com as arestas laterais arredondadas ----
		const int32 Seg = 3;
		const float Hw = D.Wc * 0.5f - R, Gb = CAM_BORRACHA_VIDRO;
		const int32 CU = NP + 1, CV = 2 * (Seg + 1) + 2;
		TArray<FVector> Casca;
		Casca.SetNum(CU * CV);
		for (int32 i = 0; i < CU; i++)
		{
			const int32 k = i % NP;
			const FVector2D Dentro = Pf[k] - Nf[k] * R;
			for (int32 j = 0; j < CV; j++)
			{
				FVector2D Q(0.f, 0.f);
				float Y = 0.f;
				if (j <= Seg)
				{
					const float Th = UE_PI * 0.5f * (1.f - static_cast<float>(j) / Seg);
					Q = Dentro + Nf[k] * (R * FMath::Cos(Th));
					Y = -(Hw + R * FMath::Sin(Th));
				}
				else if (j == Seg + 1 || j == Seg + 2)
				{
					Q = Pf[k];
					Y = j == Seg + 1 ? -Hw + Gb : Hw - Gb;
				}
				else
				{
					const float Th = UE_PI * 0.5f * static_cast<float>(j - Seg - 3) / Seg;
					Q = Dentro + Nf[k] * (R * FMath::Cos(Th));
					Y = Hw + R * FMath::Sin(Th);
				}
				Casca[j * CU + i] = FVector(Q.X, Y, Q.Y);
			}
		}
		G.Grade(CU, CV, Casca, true, [&](int32 I, int32 J) -> UMaterialInterface*
		{
			const uint8 Tag = Tg[I % NP];
			if (J < Seg || J > Seg + 2) return Mt.Pintura;
			if (J == Seg || J == Seg + 2) return Tag == CAM_TAG_PINTURA ? Mt.Pintura : Mt.Borracha;
			return Tag == CAM_TAG_VIDRO ? Mt.Vidro : (Tag == CAM_TAG_BORRACHA ? Mt.Borracha : Mt.Pintura);
		});

		// ---- laterais: chapa, janela da porta com borracha, quebra-vento, frisos da porta, macaneta ----
		TArray<FVector2D> Lado2D;
		for (int32 k = 0; k < NP; k++) Lado2D.Add(Pf[k] - Nf[k] * R);
		const FVector2D VTopo = Cantos[CantoTopoVidro].P, VBase = Cantos[CantoBaseVidro].P;
		const FVector2D TgVidro = (VBase - VTopo).GetSafeNormal();
		const FVector2D NVidro(-TgVidro.Y, TgVidro.X);   // para a frente
		const float LimPilar = static_cast<float>(FVector2D::DotProduct(NVidro, VBase)) - R - CAM_PILAR;
		const float ZTopoJ = ZC1 - 13.f, XFundoJ = D.XC + 14.f;
		// Pedacos sem sobreposicao (faces coplanares sobrepostas dao briga de profundidade e sombra errada).
		const TArray<FVector2D> Faixa = CAM_Cortar(CAM_Cortar(Lado2D, FVector2D(0.f, -1.f), -D.ZCinta), FVector2D(0.f, 1.f), ZTopoJ);
		const TArray<FVector2D> Frente = CAM_Cortar(Faixa, FVector2D(-1.f, 0.f), -XFundoJ);
		const TArray<FVector2D> Janela = CAM_Cortar(Frente, NVidro, LimPilar);
		const TArray<FVector2D> Pedacos[] = {
			CAM_Cortar(Lado2D, FVector2D(0.f, 1.f), D.ZCinta),
			CAM_Cortar(Lado2D, FVector2D(0.f, -1.f), -ZTopoJ),
			CAM_Cortar(Faixa, FVector2D(1.f, 0.f), XFundoJ),
			CAM_Cortar(Frente, FVector2D(-NVidro.X, -NVidro.Y), -LimPilar),
		};
		const float XJanFrenteBaixo = CAM_XNaAltura(Janela, D.ZCinta + 0.5f);
		const float XJanFrenteAlto = CAM_XNaAltura(Janela, ZTopoJ - 0.5f);
		const float XPorta = XJanFrenteBaixo + 4.f;    // frente da porta abaixo da janela
		for (const float Lado : { -1.f, 1.f })
		{
			const float Y = Lado * D.Wc * 0.5f;
			for (const TArray<FVector2D>& Pd : Pedacos) CAM_Lateral(G, Mt.Pintura, Pd, Y, Lado);
			if (D.bCapo)
			{
				// Capo curto: triangulo preto na frente da janela (onde o retrovisor prende), resto de vidro.
				const float Xq = XJanFrenteBaixo - 10.f;
				CAM_Lateral(G, Mt.Vidro, CAM_Cortar(Janela, FVector2D(1.f, 0.f), Xq), Y, Lado);
				CAM_Lateral(G, Mt.Plastico, CAM_Cortar(Janela, FVector2D(-1.f, 0.f), -Xq), Y + Lado * 0.1f, Lado);
				CAM_Lateral(G, Mt.Borracha, { FVector2D(Xq - 1.2f, D.ZCinta), FVector2D(Xq + 1.2f, D.ZCinta), FVector2D(Xq + 1.2f, ZTopoJ), FVector2D(Xq - 1.2f, ZTopoJ) }, Y + Lado * 0.3f, Lado);
			}
			else
			{
				CAM_Lateral(G, Mt.Vidro, Janela, Y, Lado);
				// Quebra-vento: montante preto perto da frente da janela.
				const float Xq = XJanFrenteBaixo - 24.f;
				CAM_Lateral(G, Mt.Borracha, { FVector2D(Xq - 1.2f, D.ZCinta), FVector2D(Xq + 1.2f, D.ZCinta), FVector2D(Xq + 1.2f - 4.f, ZTopoJ), FVector2D(Xq - 1.2f - 4.f, ZTopoJ) }, Y + Lado * 0.3f, Lado);
			}
			CAM_Contorno(G, Mt.Borracha, Janela, 2.6f, Y + Lado * 0.25f, Lado);
			// Frisos da porta (vao entre a porta e a cabine).
			const TArray<FVector2D> Vao = { FVector2D(XPorta, ZC0 + 3.f), FVector2D(XPorta, D.ZCinta), FVector2D(XJanFrenteAlto + 4.f, ZTopoJ + 4.f),
				FVector2D(D.XC + 9.f, ZTopoJ + 4.f), FVector2D(D.XC + 9.f, ZC0 + 3.f) };
			CAM_Contorno(G, Mt.Borracha, Vao, 0.8f, Y + Lado * 0.15f, Lado);
			// Macaneta embutida e fechadura.
			const FVector Mac(D.XC + 24.f, Lado * (D.Wc * 0.5f + 0.4f), D.ZCinta - 11.f);
			G.Bloco(Mt.Plastico, FTransform(Mac), FVector(10.f, 0.5f, 3.6f), 2.f, 0.4f);
			G.Bloco(Mt.Cromo, FTransform(Mac + FVector(0.f, Lado * 0.9f, 0.f)), FVector(8.f, 0.6f, 1.4f), 1.f, 0.5f);
			G.Cilindro(Mt.Cromo, FTransform(CAM_Eixos(FVector(1.f, 0.f, 0.f), FVector(0.f, Lado, 0.f)), Mac + FVector(-14.f, Lado * 0.6f, 0.f)), 1.2f, 1.4f, 8);
			// Texto da transportadora e o registro da ANTT na porta.
			FCamTexto Tx;
			Tx.Texto = E.Curto;
			Tx.Pos = FVector((XPorta + D.XC) * 0.5f, Lado * (D.Wc * 0.5f + 0.7f), ZC0 + (D.ZCinta - ZC0) * 0.52f);
			Tx.Giro = FRotator(0.f, Lado * 90.f, 0.f);
			Tx.Tamanho = FMath::Min(10.f, DocaTamanhoLetra(E.Curto, (XPorta - D.XC) * 0.0075f, 0.1f));
			Tx.Cor = FColor::White;
			P.Textos.Add(Tx);
			Tx.Texto = FString::Printf(TEXT("RNTRC %08d"), 10000000 + (Semente * 7919) % 89999999);
			Tx.Pos.Z -= Tx.Tamanho * 0.95f;
			Tx.Tamanho = 3.6f;
			P.Textos.Add(Tx);
			// Alca de apoio cromada ao lado da porta.
			const float Xa = XPorta + 3.5f, Ya = Lado * (D.Wc * 0.5f + 3.2f);
			G.Tubo(Mt.Cromo, { FVector(Xa, Lado * D.Wc * 0.5f, ZC0 + 12.f), FVector(Xa, Ya, ZC0 + 15.f), FVector(Xa, Ya, D.ZCinta + 2.f), FVector(Xa, Lado * D.Wc * 0.5f, D.ZCinta + 5.f) }, 1.3f, 6);
			// Repetidor de seta na lateral.
			(Lado < 0.f ? P.SetaE : P.SetaD).Bloco(Mt.SetaApagada, FTransform(FVector(XCF - (D.bCapo ? 70.f : 30.f), Lado * (D.Wc * 0.5f + 0.6f), ZC0 + 16.f)), FVector(5.f, 0.8f, 2.f), 1.8f, 0.6f);
		}

		// ---- retrovisores com braco ----
		const float AltEsp = D.Tipo == 0 ? 30.f : 40.f;
		for (const float Lado : { -1.f, 1.f })
		{
			const float Xm = XJanFrenteBaixo - 2.f, Yc = Lado * D.Wc * 0.5f;
			const FVector CentroEsp(Xm + 16.f, Lado * (D.Wc * 0.5f + 27.f), D.ZCinta + 30.f);
			G.Bloco(Mt.Plastico, FTransform(CentroEsp), FVector(4.5f, 11.f, AltEsp * 0.5f), 3.f, 2.5f);
			G.Bloco(Mt.Espelho, FTransform(CentroEsp - FVector(4.4f, 0.f, 0.f)), FVector(0.5f, 9.5f, AltEsp * 0.5f - 1.5f), 2.f, 0.f, 1);
			const FVector CentroConv = CentroEsp - FVector(0.f, 0.f, AltEsp * 0.5f + 10.f);
			G.Bloco(Mt.Plastico, FTransform(CentroConv), FVector(4.f, 8.f, 7.f), 3.f, 2.f);
			G.Bloco(Mt.Espelho, FTransform(CentroConv - FVector(3.9f, 0.f, 0.f)), FVector(0.5f, 6.8f, 5.8f), 2.f, 0.f, 1);
			G.Tubo(Mt.Plastico, { FVector(Xm, Yc, D.ZCinta + 42.f), FVector(Xm + 8.f, Lado * (D.Wc * 0.5f + 14.f), D.ZCinta + 44.f),
				FVector(CentroEsp.X, CentroEsp.Y - Lado * 6.f, CentroEsp.Z + AltEsp * 0.5f - 2.f) }, 1.2f, 6);
			G.Tubo(Mt.Plastico, { FVector(Xm, Yc, D.ZCinta + 2.f), FVector(Xm + 10.f, Lado * (D.Wc * 0.5f + 14.f), D.ZCinta + 4.f),
				FVector(CentroConv.X, CentroConv.Y - Lado * 4.f, CentroConv.Z) }, 1.2f, 6);
			G.Bloco(Mt.Plastico, FTransform(FVector(Xm, Yc + Lado * 1.f, D.ZCinta + 22.f)), FVector(3.f, 1.5f, 24.f), 1.f, 1.f);
		}

		// ---- frente: grade, emblema, farois, setas, para-sol, limpadores ----
		auto XFrente = [&Pf](float Z) { return CAM_XNaAltura(Pf, Z); };
		float ZGrade0 = 0.f, ZGrade1 = 0.f, ZFarol = 0.f, LargGrade = 0.f;
		if (D.bCapo)
		{
			ZGrade0 = ZC0 + 14.f; ZGrade1 = ZC0 + 34.f; ZFarol = ZC0 + 40.f; LargGrade = D.Wc * 0.24f;
		}
		else
		{
			ZGrade0 = ZC0 + 28.f; ZGrade1 = D.ZW0 - 16.f; ZFarol = ZC0 + 6.f; LargGrade = D.Wc * 0.27f;
		}
		float XGrade = -1.e6f;
		for (int32 s = 0; s <= 4; s++) XGrade = FMath::Max(XGrade, XFrente(FMath::Lerp(ZGrade0, ZGrade1, s / 4.f)));
		const float ZGradeM = (ZGrade0 + ZGrade1) * 0.5f, MeiaGrade = (ZGrade1 - ZGrade0) * 0.5f;
		G.Bloco(Mt.Plastico, FTransform(FVector(XGrade - 0.5f, 0.f, ZGradeM)), FVector(2.f, LargGrade, MeiaGrade), 4.f, 1.5f);
		const int32 Lamelas = D.bCapo ? 3 : 4;
		for (int32 i = 0; i < Lamelas; i++)
		{
			const float Zl = ZGrade0 + (ZGrade1 - ZGrade0) * (i + 0.5f) / Lamelas;
			G.Bloco(i == 0 ? Mt.Cromo : Mt.Grelha, FTransform(FVector(XGrade + 1.8f, 0.f, Zl)), FVector(0.8f, LargGrade - 3.f, i == 0 ? 1.4f : 1.f), 1.f, 0.5f, 1);
		}
		// Emblema redondo (generico) no meio da grade.
		const FQuat ParaFrente = CAM_Eixos(FVector(0.f, 1.f, 0.f), FVector(1.f, 0.f, 0.f));
		const float ZEmb = D.bCapo ? ZGradeM : ZGrade1 - 6.f;
		G.Torno(Mt.Cromo, FTransform(ParaFrente, FVector(XGrade + 2.f, 0.f, ZEmb)), { FVector2D(6.5f, 0.f), FVector2D(7.f, 1.2f), FVector2D(6.2f, 2.f), FVector2D(5.f, 1.5f) }, 20);
		G.Torno(Mt.PlacaAzul, FTransform(ParaFrente, FVector(XGrade + 2.f, 0.f, ZEmb)), { FVector2D(0.f, 1.6f), FVector2D(5.2f, 1.5f) }, 20);
		G.Bloco(Mt.Cromo, FTransform(FVector(XGrade + 3.6f, 0.f, ZEmb)), FVector(0.3f, 0.8f, 3.6f), 0.4f, 0.f, 1);
		G.Bloco(Mt.Cromo, FTransform(FRotator(0.f, 0.f, 50.f).Quaternion(), FVector(XGrade + 3.6f, -1.6f, ZEmb + 0.6f)), FVector(0.3f, 0.7f, 3.f), 0.4f, 0.f, 1);
		G.Bloco(Mt.Cromo, FTransform(FRotator(0.f, 0.f, -50.f).Quaternion(), FVector(XGrade + 3.6f, 1.6f, ZEmb + 0.6f)), FVector(0.3f, 0.7f, 3.f), 0.4f, 0.f, 1);
		// Farois: carcaca preta, refletor, lampada, lente, LED diurno e seta ambar na ponta.
		const float LargFarol = D.bCapo ? 17.f : 19.f, AltFarol = D.bCapo ? 7.f : 8.f;
		for (const float Lado : { -1.f, 1.f })
		{
			const float Yf = Lado * (D.Wc * 0.5f - LargFarol - 7.f);
			const float Xf = FMath::Max(XFrente(ZFarol - AltFarol), XFrente(ZFarol + AltFarol)) + 0.5f;
			G.Bloco(Mt.Plastico, FTransform(FVector(Xf - 2.f, Yf, ZFarol)), FVector(3.f, LargFarol + 1.5f, AltFarol + 1.5f), 3.f, 2.f);
			G.Bloco(Mt.Cromo, FTransform(FVector(Xf + 0.6f, Yf, ZFarol - 1.f)), FVector(0.6f, LargFarol - 1.f, AltFarol - 2.5f), 2.f, 0.f, 1);
			for (const float Off : { -0.45f, 0.45f })
				G.Elipsoide(Mt.Farol, FVector(Xf + 1.3f, Yf + Lado * Off * LargFarol, ZFarol - 1.f), FQuat::Identity, FVector(1.2f, 3.6f, 3.6f), 10, 6);
			G.Bloco(Mt.Drl, FTransform(FVector(Xf + 1.4f, Yf, ZFarol + AltFarol - 2.f)), FVector(0.4f, LargFarol - 2.f, 0.9f), 0.5f, 0.f, 1);
			G.Bloco(Mt.Lente, FTransform(FVector(Xf + 2.2f, Yf, ZFarol)), FVector(0.6f, LargFarol, AltFarol), 2.f, 0.5f, 1);
			(Lado < 0.f ? P.SetaE : P.SetaD).Bloco(Mt.SetaApagada, FTransform(FVector(Xf + 0.6f, Lado * (D.Wc * 0.5f - 4.5f), ZFarol)), FVector(2.4f, 3.f, AltFarol), 2.f, 1.f);
		}
		if (!D.bCapo)
		{
			// Faixa preta de plastico ligando os farois (cara-chata moderna), com friso cromado.
			const float Xb = FMath::Max(XFrente(ZFarol - AltFarol), XFrente(ZFarol + AltFarol)) - 0.5f;
			G.Bloco(Mt.Plastico, FTransform(FVector(Xb, 0.f, ZFarol)), FVector(1.6f, D.Wc * 0.5f - 2.f * LargFarol - 8.f, AltFarol - 1.f), 1.f, 1.f, 1);
			G.Bloco(Mt.Cromo, FTransform(FVector(Xb + 1.4f, 0.f, ZFarol + AltFarol - 3.f)), FVector(0.4f, D.Wc * 0.5f - 2.f * LargFarol - 10.f, 0.7f), 0.5f, 0.f, 1);
		}
		P.Farol = FVector(D.XF + 5.f, 0.f, ZFarol);
		// Limpadores apoiados no pe do para-brisa.
		const FVector2D SobeVidro = (VTopo - VBase).GetSafeNormal();
		const FVector Sobe3(SobeVidro.X, 0.f, SobeVidro.Y), Fora3(NVidro.X, 0.f, NVidro.Y);
		for (const float Yl : { -D.Wc * 0.2f, D.Wc * 0.22f })
		{
			const FVector Dir = (FVector(0.f, 1.f, 0.f) * FMath::Cos(0.12f) + Sobe3 * FMath::Sin(0.12f)).GetSafeNormal();
			const FVector Base3 = FVector(VBase.X, Yl, VBase.Y) + Sobe3 * 8.f + Fora3 * 1.4f;
			G.Bloco(Mt.Plastico, FTransform(CAM_Eixos(Dir, Fora3), Base3 + Fora3 * 0.9f), FVector(D.Wc * 0.15f, 0.8f, 0.5f), 0.4f, 0.f, 1);
			G.Bloco(Mt.Borracha, FTransform(CAM_Eixos(Dir, Fora3), Base3), FVector(D.Wc * 0.145f, 0.5f, 0.8f), 0.3f, 0.f, 1);
			G.Cilindro(Mt.Plastico, FTransform(FQuat(FRotator(90.f - FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(SobeVidro.Y), static_cast<float>(SobeVidro.X))), 0.f, 0.f)),
				FVector(VBase.X, Yl - D.Wc * 0.15f, VBase.Y) + Sobe3 * 4.f + Fora3 * 1.5f), 2.f, 2.f, 10);
		}
		// Para-sol externo (cara-chata), com o nome da transportadora, e lanternas de teto.
		if (!D.bCapo)
		{
			const FVector2D Pivo(XCF - 30.f, ZC1 - 1.f);
			const float AngV = FMath::DegreesToRadians(58.f);
			const FVector2D Desce(FMath::Cos(AngV), -FMath::Sin(AngV));
			const FVector2D Meio = Pivo + Desce * 13.f;
			const FQuat Gv = CAM_Eixos(FVector(Desce.X, 0.f, Desce.Y), FVector(FMath::Sin(AngV), 0.f, FMath::Cos(AngV)));
			G.Bloco(Mt.Pintura, FTransform(Gv, FVector(Meio.X, 0.f, Meio.Y)), FVector(13.f, D.Wc * 0.5f - 7.f, 1.3f), 3.f, 1.f);
			FCamTexto Tx;
			Tx.Texto = E.Nome;
			Tx.Pos = FVector(Meio.X + FMath::Sin(AngV) * 1.6f, 0.f, Meio.Y + FMath::Cos(AngV) * 1.6f);
			Tx.Giro = FRotator(90.f - 58.f, 0.f, 0.f);
			Tx.Tamanho = DocaTamanhoLetra(E.Nome, (D.Wc - 30.f) * 0.01f, 0.13f);
			Tx.Cor = FColor::White;
			P.Textos.Add(Tx);
			for (int32 i = -2; i <= 2; i++)
				G.Elipsoide(Mt.Ambar, FVector(XCF - 42.f, i * D.Wc * 0.12f, ZC1 + 0.8f), FQuat::Identity, FVector(3.f, 4.5f, 2.4f), 10, 5);
		}
		// Antena do radio PX presa no braco do retrovisor direito.
		const FVector BaseAntena(XJanFrenteBaixo + 6.f, D.Wc * 0.5f + 12.f, D.ZCinta + 46.f);
		G.Cilindro(Mt.Plastico, FTransform(BaseAntena), 2.f, 5.f, 10);
		G.Tubo(Mt.Plastico, { BaseAntena + FVector(0.f, 0.f, 2.f), BaseAntena + FVector(-2.f, 0.f, 50.f), BaseAntena + FVector(-6.f, 0.f, 100.f) }, 0.4f, 5);
		// Defletor de ar no teto (cara-chata com bau seco): casca abaulada e laterais, da cor da faixa.
		if (!D.bCapo && !D.bRefrig && D.ZT > ZC1 + 20.f)
		{
			const FVector2D Fr(XCF - 46.f, ZC1), Tr(D.XB + 2.f, D.ZT + 3.f);
			const float Wd = D.Wc * 0.5f - 6.f;
			const int32 ND = 12;
			TArray<FVector2D> Curva;
			for (int32 i = 0; i <= ND; i++)
			{
				const float U = static_cast<float>(i) / ND;   // 0 = tras (alto), 1 = frente (baixo)
				const FVector2D Q = Tr + (Fr - Tr) * U;
				Curva.Add(FVector2D(Q.X, Q.Y + 7.f * FMath::Sin(UE_PI * U)));
			}
			TArray<FVector> Pd;
			Pd.SetNum((ND + 1) * 2);
			for (int32 i = 0; i <= ND; i++)
			{
				Pd[i] = FVector(Curva[i].X, -Wd, Curva[i].Y);
				Pd[ND + 1 + i] = FVector(Curva[i].X, Wd, Curva[i].Y);
			}
			UMaterialInterface* Md = Mt.Faixa;
			G.Grade(ND + 1, 2, Pd, false, [Md](int32, int32) { return Md; });
			TArray<FVector2D> LadoD = Curva;
			LadoD.Add(FVector2D(Tr.X, ZC1));
			for (const float Lado : { -1.f, 1.f }) CAM_Lateral(G, Md, LadoD, Lado * Wd, Lado);
		}

		// ---- interior: assoalho, painel, bancos, tampa do motor, parede do fundo ----
		G.Caixa(Mt.Interior, FVector((D.XC + D.XPara) * 0.5f, 0.f, ZC0 + 2.f), FVector((D.XPara - D.XC) * 0.5f - 4.f, D.Wc * 0.5f - 4.f, 1.5f));
		G.Bloco(Mt.Painel, FTransform(FVector(D.XPara - 17.f, 0.f, D.ZW0 - 12.f)), FVector(14.f, D.Wc * 0.5f - 6.f, 12.f), 4.f, 4.f);
		G.Bloco(Mt.Painel, FTransform(FVector(D.XPara - 30.f, D.YMot, D.ZW0 - 2.f)), FVector(7.f, 22.f, 5.f), 3.f, 3.f);
		G.Caixa(Mt.Interior, FVector(D.XC + 5.f, 0.f, (ZC0 + ZC1) * 0.5f), FVector(1.f, D.Wc * 0.5f - 4.f, (ZC1 - ZC0) * 0.5f - 4.f));
		if (!D.bCapo) G.Bloco(Mt.Interior, FTransform(FVector(D.XPara - 72.f, 0.f, ZC0 + 18.f)), FVector(24.f, 20.f, 16.f), 6.f, 6.f);
		for (const float Yb : { D.YMot, -D.YMot })
		{
			const float Xs = D.XPara - 84.f;
			G.Bloco(Mt.Banco, FTransform(FVector(Xs + 2.f, Yb, ZC0 + 38.f)), FVector(24.f, 24.f, 7.f), 5.f, 4.f);
			G.Bloco(Mt.Banco, FTransform(FRotator(-12.f, 0.f, 0.f).Quaternion(), FVector(Xs - 22.f, Yb, ZC0 + 76.f)), FVector(6.f, 23.f, 32.f), 6.f, 4.f);
			G.Bloco(Mt.Banco, FTransform(FRotator(-12.f, 0.f, 0.f).Quaternion(), FVector(Xs - 30.f, Yb, ZC0 + 116.f)), FVector(5.f, 13.f, 9.f), 4.f, 4.f);
			G.Caixa(Mt.Chassi, FVector(Xs + 2.f, Yb, ZC0 + 18.f), FVector(16.f, 16.f, 13.f));
		}
	}

	// ---------- bau ----------

	void CAM_Bau(FCamPecas& P, const FCamDim& D, const FCamMats& Mt, const FDocaEmpresa& E, const FString& Fone)
	{
		FCamMalha& G = P.Corpo;
		const float XR = D.XR, XB = D.XB, W = D.W, ZP = D.ZP, ZT = D.ZT, H = D.H, L = D.L, Mw = W * 0.5f;
		const float MeioX = (XR + XB) * 0.5f;
		// Piso, forro, teto, frente e paredes (oco para ver a carga com as portas abertas).
		G.Caixa(Mt.Piso, FVector(MeioX, 0.f, ZP - 1.5f), FVector(L * 0.5f - 1.f, Mw - 2.f, 1.5f));
		G.Caixa(Mt.Bau, FVector(MeioX, 0.f, ZT + 2.f), FVector(L * 0.5f, Mw - 1.f, 2.f));
		G.Caixa(Mt.BauInterno, FVector(MeioX, 0.f, ZT - 0.6f), FVector(L * 0.5f - 6.f, Mw - CAM_PAREDE - 1.f, 0.5f));
		G.Caixa(Mt.Bau, FVector(XB - CAM_PAREDE * 0.5f, 0.f, ZP + H * 0.5f), FVector(CAM_PAREDE * 0.5f, Mw - 2.f, H * 0.5f));
		G.Caixa(Mt.BauInterno, FVector(XB - CAM_PAREDE - 0.6f, 0.f, ZP + H * 0.5f), FVector(0.5f, Mw - CAM_PAREDE - 1.f, H * 0.5f - 1.f));
		for (const float Lado : { -1.f, 1.f })
		{
			G.Caixa(Mt.Bau, FVector(MeioX, Lado * (Mw - CAM_PAREDE * 0.5f), ZP + H * 0.5f), FVector(L * 0.5f - 1.f, CAM_PAREDE * 0.5f, H * 0.5f));
			G.Caixa(Mt.BauInterno, FVector(MeioX + 2.f, Lado * (Mw - CAM_PAREDE - 0.6f), ZP + H * 0.5f), FVector(L * 0.5f - 8.f, 0.5f, H * 0.5f - 1.f));
			// Perfis de aluminio: superior e inferior (com faixa refletiva), cantoneiras da frente.
			G.Bloco(Mt.Aluminio, FTransform(FVector(MeioX, Lado * (Mw - 2.5f), ZT)), FVector(L * 0.5f, 4.f, 6.f), 1.f, 2.5f);
			G.Bloco(Mt.Aluminio, FTransform(FVector(MeioX, Lado * (Mw - 2.5f), ZP - 2.f)), FVector(L * 0.5f, 4.f, 9.f), 1.f, 1.5f);
			G.Bloco(Mt.Aluminio, FTransform(FVector(XB - 3.f, Lado * (Mw - 3.f), (ZP + ZT) * 0.5f)), FVector(3.5f, 3.5f, H * 0.5f + 8.f), 3.f, 0.f, 2);
			CAM_Refletiva(G, Mt, FVector(XR + 14.f, Lado * (Mw + 1.6f), ZP - 3.f), FVector(XB - 10.f, Lado * (Mw + 1.6f), ZP - 3.f), FVector(0.f, Lado, 0.f), FVector(0.f, 0.f, 1.f), CAM_REFLETIVA_ALT);
			// Lanternas laterais ambar ao longo do perfil inferior.
			for (float X = XR + 50.f; X < XB - 30.f; X += 220.f)
				G.Bloco(Mt.Ambar, FTransform(FVector(X, Lado * (Mw + 1.8f), ZP - 8.5f)), FVector(4.f, 1.f, 1.8f), 1.5f, 0.6f);
			if (!D.bRefrig)
			{
				// Bau seco de aluminio: colunas externas (frisos) a cada CAM_FRISO_PASSO.
				for (float X = XR + 16.f + CAM_FRISO_PASSO; X < XB - 20.f; X += CAM_FRISO_PASSO)
					G.Bloco(Mt.Aluminio, FTransform(FVector(X, Lado * (Mw - 0.1f), ZP + H * 0.5f)), FVector(2.2f, 0.6f, H * 0.5f - 6.f), 0.6f, 0.f, 1);
			}
		}
		G.Bloco(Mt.Aluminio, FTransform(FVector(XB - 2.f, 0.f, ZT)), FVector(3.f, Mw - 2.f, 6.f), 1.f, 2.5f);
		G.Bloco(Mt.Aluminio, FTransform(FVector(XB - 2.f, 0.f, ZP - 2.f)), FVector(3.f, Mw - 2.f, 9.f), 1.f, 1.5f);
		// Portico traseiro de aco inox: colunas, travessa de cima e soleira (as folhas fecham por fora).
		for (const float Lado : { -1.f, 1.f })
			G.Bloco(Mt.Cromo, FTransform(FVector(XR + 5.f, Lado * (Mw - 5.5f), (ZP + ZT) * 0.5f - 2.f)), FVector(5.f, 6.5f, H * 0.5f + 10.f), 1.5f, 0.f, 1);
		G.Bloco(Mt.Cromo, FTransform(FVector(XR + 5.f, 0.f, ZT - 4.f)), FVector(5.f, Mw, 10.f), 1.5f, 1.5f);
		G.Bloco(Mt.Cromo, FTransform(FVector(XR + 5.f, 0.f, ZP - 5.f)), FVector(5.f, Mw, 7.f), 1.5f, 1.f);
		CAM_Refletiva(G, Mt, FVector(XR - 0.3f, -Mw + 4.f, ZP - 5.f), FVector(XR - 0.3f, Mw - 4.f, ZP - 5.f), FVector(-1.f, 0.f, 0.f), FVector(0.f, 0.f, 1.f), CAM_REFLETIVA_ALT);

		// Adesivo: faixa ondulada da cor da empresa, logo da flor, nome, slogan e telefone.
		const int32 NU = 40;
		for (const float Lado : { -1.f, 1.f })
		{
			const float Y = Lado * (Mw + 0.9f);
			TArray<FVector> Onda;
			Onda.SetNum((NU + 1) * 2);
			TArray<FVector> Onda2;
			Onda2.SetNum((NU + 1) * 2);
			for (int32 i = 0; i <= NU; i++)
			{
				const float U = static_cast<float>(i) / NU;        // 0 = traseira, 1 = frente
				const float X = FMath::Lerp(XR + 12.f, XB - 10.f, U);
				const float Base = ZP + 10.f;
				const float Topo = ZP + H * (0.17f + 0.13f * FMath::Sin(UE_PI * (U * 1.15f - 0.05f)) + 0.05f * U);
				const float Fino0 = Topo + H * 0.035f, Fino1 = Fino0 + H * (0.025f + 0.015f * U);
				// v vai para cima do lado direito e para baixo do esquerdo (normal para fora).
				Onda[(Lado > 0.f ? 0 : 1) * (NU + 1) + i] = FVector(X, Y, Base);
				Onda[(Lado > 0.f ? 1 : 0) * (NU + 1) + i] = FVector(X, Y, Topo);
				Onda2[(Lado > 0.f ? 0 : 1) * (NU + 1) + i] = FVector(X, Y, Fino0);
				Onda2[(Lado > 0.f ? 1 : 0) * (NU + 1) + i] = FVector(X, Y, Fino1);
			}
			UMaterialInterface* Mf = Mt.Faixa;
			G.Grade(NU + 1, 2, Onda, false, [Mf](int32, int32) { return Mf; });
			G.Grade(NU + 1, 2, Onda2, false, [Mf](int32, int32) { return Mf; });
			const float RLogo = H * 0.15f;
			const FVector CentroLogo(XB - L * 0.2f, Lado * (Mw + 1.1f), ZP + H * 0.64f);
			CAM_Logo(G, Mt, CentroLogo, FVector(0.f, Lado, 0.f), FVector(0.f, 0.f, 1.f), RLogo);
			const float XTexto = XR + (XB - L * 0.2f - RLogo * 1.3f - XR) * 0.5f;
			const float TamNome = DocaTamanhoLetra(E.Nome, (XB - L * 0.2f - RLogo * 1.4f - XR) * 0.0088f, H * 0.0021f);
			FCamTexto Tx;
			Tx.Texto = E.Nome;
			Tx.Pos = FVector(XTexto, Lado * (Mw + 1.8f), ZP + H * 0.68f);
			Tx.Giro = FRotator(0.f, Lado * 90.f, 0.f);
			Tx.Tamanho = TamNome;
			Tx.Cor = E.Letra;
			P.Textos.Add(Tx);
			Tx.Texto = E.Slogan;
			Tx.Pos.Z -= TamNome * 0.78f;
			Tx.Tamanho = TamNome * 0.34f;
			P.Textos.Add(Tx);
			Tx.Texto = Fone;
			Tx.Pos.Z -= TamNome * 0.42f;
			Tx.Tamanho = TamNome * 0.3f;
			P.Textos.Add(Tx);
		}

		// Unidade de refrigeracao na frente do bau (acima da cabine): carenagem, grade com ventiladores, aletas.
		if (D.bRefrig)
		{
			const float Fundo = D.Tipo == 0 ? 28.f : 36.f, AltU = D.Tipo == 0 ? 40.f : 54.f, LargU = D.Tipo == 0 ? 150.f : 180.f;
			const float ZU = ZT - 3.f - AltU * 0.5f, XU = XB + Fundo * 0.5f;
			G.Bloco(Mt.Frio, FTransform(FVector(XU, 0.f, ZU)), FVector(Fundo * 0.5f, LargU * 0.5f, AltU * 0.5f), 7.f, 6.f);
			G.Bloco(Mt.Grelha, FTransform(FVector(XU - 2.f, 0.f, ZU - AltU * 0.5f + 3.f)), FVector(Fundo * 0.5f - 1.f, LargU * 0.5f - 2.f, 3.5f), 5.f, 1.f);
			const float XFace = XB + Fundo;
			G.Bloco(Mt.Grelha, FTransform(FVector(XFace - 0.5f, 0.f, ZU + 2.f)), FVector(1.f, LargU * 0.5f - 12.f, AltU * 0.5f - 9.f), 4.f, 0.5f);
			const int32 NVent = D.Tipo == 0 ? 1 : 2;
			const float RVent = FMath::Min(AltU * 0.5f - 11.f, LargU * 0.2f);
			for (int32 v = 0; v < NVent; v++)
			{
				const float Yv = NVent == 1 ? 0.f : (v == 0 ? -1.f : 1.f) * LargU * 0.2f;
				const FTransform Tv(CAM_ParaFrente(), FVector(XFace + 0.6f, Yv, ZU + 2.f));
				for (int32 a = 1; a <= 4; a++)
				{
					const float Ra = RVent * a / 4.f;
					G.Torno(Mt.Cromo, Tv, { FVector2D(Ra - 0.6f, 0.f), FVector2D(Ra, 0.8f), FVector2D(Ra + 0.6f, 0.f) }, 24);
				}
				G.Cilindro(Mt.Cromo, FTransform(CAM_ParaFrente(), FVector(XFace + 1.f, Yv, ZU + 2.f)), RVent * 0.18f, 1.5f, 12);
				for (int32 a = 0; a < 3; a++)
				{
					const float Ang = UE_PI * 2.f * a / 3.f;
					G.Bloco(Mt.Cromo, FTransform(FVector(XFace + 0.9f, Yv + FMath::Cos(Ang) * RVent * 0.5f, ZU + 2.f + FMath::Sin(Ang) * RVent * 0.5f)), FVector(0.4f, 0.6f, 0.6f), 0.3f, 0.f, 1);
				}
			}
			for (const float Lado : { -1.f, 1.f })
				for (int32 a = 0; a < 4; a++)
					G.Bloco(Mt.Grelha, FTransform(FVector(XU + 2.f, Lado * (LargU * 0.5f + 0.2f), ZU - AltU * 0.2f + a * AltU * 0.13f)), FVector(Fundo * 0.32f, 0.6f, 1.1f), 0.5f, 0.3f, 1);
			FCamTexto Tx;
			Tx.Texto = TEXT("FRIOTEC");
			Tx.Pos = FVector(XFace + 0.3f, LargU * 0.5f - 14.f, ZU + AltU * 0.5f - 4.5f);
			Tx.Tamanho = 4.5f;
			Tx.Cor = FColor(30, 70, 140);
			P.Textos.Add(Tx);
		}
	}

	// ---------- portas traseiras ----------

	void CAM_Portas(FCamPecas& P, const FCamDim& D, const FCamMats& Mt, const FDocaEmpresa& E, const FString& Fone)
	{
		const float Lf = D.LargFolha, Hh = D.H * 0.5f - 2.f;
		P.PosPortaE = FVector(D.XR - 2.f, -(D.W * 0.5f + 3.f), D.ZP + D.H * 0.5f);
		P.PosPortaD = FVector(D.XR - 2.f, D.W * 0.5f + 3.f, D.ZP + D.H * 0.5f);
		for (int32 Folha = 0; Folha < 2; Folha++)
		{
			FCamMalha& G = Folha == 0 ? P.PortaE : P.PortaD;
			const float S = Folha == 0 ? 1.f : -1.f;     // para o meio do bau
			const float Y0 = S * 4.f, Y1 = S * (4.f + Lf), Ym = (Y0 + Y1) * 0.5f;
			G.Bloco(Mt.Bau, FTransform(FVector(-3.f, Ym, 0.f)), FVector(2.f, Lf * 0.5f, Hh), 0.6f, 0.f, 1);
			// Moldura de aluminio por fora e borracha de vedacao no encontro das folhas.
			G.Caixa(Mt.Aluminio, FVector(-5.4f, Ym, Hh - 2.f), FVector(0.6f, Lf * 0.5f, 2.f));
			G.Caixa(Mt.Aluminio, FVector(-5.4f, Ym, -Hh + 2.f), FVector(0.6f, Lf * 0.5f, 2.f));
			G.Caixa(Mt.Aluminio, FVector(-5.4f, Y0 + S * 2.f, 0.f), FVector(0.6f, 2.f, Hh));
			G.Caixa(Mt.Aluminio, FVector(-5.4f, Y1 - S * 2.f, 0.f), FVector(0.6f, 2.f, Hh));
			G.Caixa(Mt.Borracha, FVector(-3.f, Y1 + S * 2.f, 0.f), FVector(1.5f, 2.f, Hh - 1.f));
			// Travas verticais: barra, guias, came nas pontas e alavanca com trinco.
			for (const float F : { 0.24f, 0.72f })
			{
				const float Yb = S * (4.f + Lf * F);
				G.Cilindro(Mt.Cromo, FTransform(FVector(-8.5f, Yb, 0.f)), 1.6f, 2.f * Hh - 6.f, 10);
				for (const float Zg : { -Hh + 30.f, 0.f, Hh - 30.f })
					G.Bloco(Mt.Cromo, FTransform(FVector(-7.f, Yb, Zg)), FVector(2.5f, 3.f, 2.5f), 1.f, 0.5f);
				for (const float Zc : { -Hh + 3.f, Hh - 3.f })
					G.Bloco(Mt.Cromo, FTransform(FVector(-7.5f, Yb, Zc)), FVector(3.f, 3.5f, 3.f), 1.f, 1.f);
				const float Zm = -Hh * 0.18f;
				G.Bloco(Mt.Cromo, FTransform(FVector(-11.f, Yb + S * 12.f, Zm)), FVector(1.2f, 13.f, 1.6f), 1.f, 0.8f);
				G.Bloco(Mt.Plastico, FTransform(FVector(-12.f, Yb + S * 22.f, Zm)), FVector(1.6f, 4.f, 2.f), 1.2f, 1.f);
				G.Bloco(Mt.Cromo, FTransform(FVector(-6.5f, Yb + S * 25.f, Zm)), FVector(1.8f, 2.5f, 3.f), 1.f, 0.5f);
			}
			// Dobradicas: chapa na folha e o no no eixo.
			for (const float Zd : { -Hh * 0.8f, -Hh * 0.27f, Hh * 0.27f, Hh * 0.8f })
			{
				G.Bloco(Mt.Cromo, FTransform(FVector(-6.2f, S * 12.f, Zd)), FVector(0.7f, 12.f, 4.f), 0.5f, 0.3f, 1);
				G.Cilindro(Mt.Cromo, FTransform(FVector(-2.f, 0.f, Zd)), 2.2f, 10.f, 10);
				for (const float Yp : { 6.f, 18.f })
					G.Cilindro(Mt.Cromo, FTransform(CAM_Eixos(FVector(0.f, 1.f, 0.f), FVector(-1.f, 0.f, 0.f)), FVector(-7.1f, S * Yp, Zd)), 1.f, 0.8f, 6);
			}
			// Faixas refletivas: embaixo e o "L" do canto de cima de fora.
			CAM_Refletiva(G, Mt, FVector(-6.f, Y0 + S * 6.f, -Hh + 9.f), FVector(-6.f, Y1 - S * 3.f, -Hh + 9.f), FVector(-1.f, 0.f, 0.f), FVector(0.f, 0.f, 1.f), CAM_REFLETIVA_ALT);
			CAM_Refletiva(G, Mt, FVector(-6.f, Y0 + S * 6.f, Hh - 9.f), FVector(-6.f, Y0 + S * 46.f, Hh - 9.f), FVector(-1.f, 0.f, 0.f), FVector(0.f, 0.f, 1.f), CAM_REFLETIVA_ALT);
			CAM_Refletiva(G, Mt, FVector(-6.f, Y0 + S * 9.f, Hh - 12.f), FVector(-6.f, Y0 + S * 9.f, Hh - 52.f), FVector(-1.f, 0.f, 0.f), FVector(0.f, -S, 0.f), CAM_REFLETIVA_ALT);
			// Adesivo: logo e nome na esquerda, telefone na direita.
			FCamTexto Tx;
			Tx.Parte = Folha + 1;
			Tx.Giro = FRotator(0.f, 180.f, 0.f);
			Tx.Cor = E.Letra;
			if (Folha == 0)
			{
				const float RL = FMath::Min(Lf * 0.16f, Hh * 0.2f);
				CAM_Logo(G, Mt, FVector(-5.3f, Ym, Hh * 0.42f), FVector(-1.f, 0.f, 0.f), FVector(0.f, 0.f, 1.f), RL);
				Tx.Texto = E.Nome;
				Tx.Pos = FVector(-6.f, Ym, Hh * 0.05f);
				Tx.Tamanho = DocaTamanhoLetra(E.Nome, Lf * 0.0085f, 0.14f);
			}
			else
			{
				Tx.Texto = Fone;
				Tx.Pos = FVector(-6.f, Ym, Hh * 0.38f);
				Tx.Tamanho = DocaTamanhoLetra(*Fone, Lf * 0.0085f, 0.09f);
				P.Textos.Add(Tx);
				Tx.Texto = TEXT("PLANTAS VIVAS");
				Tx.Pos = FVector(-6.f, Ym, Hh * 0.05f);
				Tx.Tamanho = DocaTamanhoLetra(TEXT("PLANTAS VIVAS"), Lf * 0.0075f, 0.08f);
			}
			P.Textos.Add(Tx);
		}
	}

	// ---------- rodas ----------

	/** Um pneu com aro na origem; eixo de giro = Z local (de dentro para fora), raio R, largura Larg (cm). */
	void CAM_Pneu(FCamMalha& G, const FCamMats& Mt, const FTransform& T, float R, float Larg, bool bAroDeFora, int32 Porcas, bool bCubo)
	{
		const float Hw = Larg * 0.5f, Rb = R * 0.56f;
		// Pneu: talao, flanco abaulado, ombro, banda com tres sulcos, e o outro lado.
		TArray<FVector2D> Pp;
		Pp.Add(FVector2D(Rb, -Hw + 1.5f));
		Pp.Add(FVector2D(Rb + 2.5f, -Hw));
		Pp.Add(FVector2D(R * 0.78f, -Hw - 0.8f));
		Pp.Add(FVector2D(R - 4.f, -Hw + 0.2f));
		Pp.Add(FVector2D(R - 1.f, -Hw + 2.f));
		for (const float Zs : { -0.25f, 0.f, 0.25f })
		{
			const float Zg = Zs * Larg;
			Pp.Add(FVector2D(R, Zg - 1.8f));
			Pp.Add(FVector2D(R - 1.4f, Zg - 1.f));
			Pp.Add(FVector2D(R - 1.4f, Zg + 1.f));
			Pp.Add(FVector2D(R, Zg + 1.8f));
		}
		Pp.Add(FVector2D(R - 1.f, Hw - 2.f));
		Pp.Add(FVector2D(R - 4.f, Hw - 0.2f));
		Pp.Add(FVector2D(R * 0.78f, Hw + 0.8f));
		Pp.Add(FVector2D(Rb + 2.5f, Hw));
		Pp.Add(FVector2D(Rb, Hw - 1.5f));
		G.Torno(Mt.Pneu, T, Pp, 28, 50.f);
		// Garras nos ombros (dao para ver a roda girando).
		const int32 Garras = 26;
		for (int32 g = 0; g < Garras; g++)
		{
			const float Ang = 2.f * UE_PI * (g + (g % 2) * 0.5f) / Garras;
			const FVector Radial(FMath::Cos(Ang), FMath::Sin(Ang), 0.f);
			const FQuat Qg = CAM_Eixos(Radial, FVector(0.f, 0.f, 1.f));
			for (const float Lz : { -1.f, 1.f })
				G.Caixa(Mt.Pneu, T.TransformPosition(Radial * (R - 0.6f) + FVector(0.f, 0.f, Lz * (Hw - 3.5f))), FVector(1.4f, 2.f, 2.6f), T.GetRotation() * Qg);
		}
		// Aro de aco pintado: aba, canal, disco abaulado com furos, cubo, porcas e calota.
		const float Zf = bAroDeFora ? Hw : -Hw;
		const float Sz = bAroDeFora ? 1.f : -1.f;
		TArray<FVector2D> Pa = { FVector2D(Rb + 2.5f, Zf - Sz * 2.5f), FVector2D(Rb + 1.6f, Zf - Sz * 0.6f), FVector2D(Rb - 0.6f, Zf - Sz * 1.2f),
			FVector2D(Rb - 1.6f, Zf - Sz * 5.f), FVector2D(Rb * 0.64f, Zf - Sz * 6.5f), FVector2D(Rb * 0.5f, Zf - Sz * 5.f), FVector2D(Rb * 0.36f, Zf - Sz * 3.f),
			FVector2D(0.f, Zf - Sz * 3.f) };
		if (!bAroDeFora)
		{
			// Visto de dentro: inverte a ordem para a normal apontar para -Z.
			TArray<FVector2D> Inv;
			for (int32 i = Pa.Num() - 1; i >= 0; i--) Inv.Add(Pa[i]);
			Pa = Inv;
		}
		G.Torno(Mt.Aro, T, Pa, 24, 35.f);
		if (!bAroDeFora) return;
		for (int32 f = 0; f < 8; f++)
		{
			const float Ang = 2.f * UE_PI * (f + 0.5f) / 8.f;
			const float Rf = Rb * 0.8f;
			G.Elipsoide(Mt.Escuro, T.TransformPosition(FVector(Rf * FMath::Cos(Ang), Rf * FMath::Sin(Ang), Zf - 5.6f)), T.GetRotation() * FQuat(FVector(0.f, 0.f, 1.f), Ang),
				FVector(Rb * 0.09f, Rb * 0.17f, 0.8f), 8, 4);
		}
		for (int32 p = 0; p < Porcas; p++)
		{
			const float Ang = 2.f * UE_PI * p / Porcas;
			const float Rp = Rb * 0.43f;
			G.Torno(Mt.Cromo, FTransform(T.GetRotation(), T.TransformPosition(FVector(Rp * FMath::Cos(Ang), Rp * FMath::Sin(Ang), Zf - 3.f))),
				{ FVector2D(0.f, 0.f), FVector2D(1.5f, 0.f), FVector2D(1.5f, 1.6f), FVector2D(0.9f, 2.2f), FVector2D(0.f, 2.2f) }, 6, 30.f);
		}
		if (bCubo)
			G.Torno(Mt.Cubo, T, { FVector2D(Rb * 0.3f, Zf - 3.f), FVector2D(Rb * 0.28f, Zf + 1.5f), FVector2D(Rb * 0.2f, Zf + 4.f), FVector2D(0.f, Zf + 4.6f) }, 16, 30.f);
		else
			G.Torno(Mt.Cubo, T, { FVector2D(Rb * 0.25f, Zf - 3.f), FVector2D(Rb * 0.25f, Zf - 1.f), FVector2D(Rb * 0.18f, Zf - 0.2f), FVector2D(0.f, Zf - 0.2f) }, 14, 30.f);
	}

	/** Roda completa no espaco do pivo (eixo de giro = Y). Lado: -1 esquerda, +1 direita (aro para fora). */
	void CAM_Roda(FCamMalha& G, const FCamMats& Mt, const FCamDim& D, float Lado, bool bDianteira)
	{
		const FQuat Q = CAM_Eixos(FVector(1.f, 0.f, 0.f), FVector(0.f, Lado, 0.f));
		const int32 Porcas = D.Tipo == 0 ? 6 : 10;
		if (bDianteira || !D.bDuplo)
		{
			CAM_Pneu(G, Mt, FTransform(Q), D.RR, D.LP, true, Porcas, bDianteira);
			return;
		}
		const float Lp = D.LD * 0.5f - 1.f;
		CAM_Pneu(G, Mt, FTransform(Q, FVector(0.f, -Lado * D.LD * 0.25f, 0.f)), D.RR, Lp, false, Porcas, false);
		CAM_Pneu(G, Mt, FTransform(Q, FVector(0.f, Lado * D.LD * 0.25f, 0.f)), D.RR, Lp, true, Porcas, true);
	}

	// ---------- chassi, tanque, protecao lateral, para-lamas, para-choque traseiro ----------

	/** Para-lama em arco (casca de X0 a X1 por cima das rodas) com aba lateral; Y0 < Y1. */
	void CAM_ParaLama(FCamMalha& G, UMaterialInterface* Mat, const TArray<FVector2D>& Caminho, float Y0, float Y1, float Aba, float Lado)
	{
		// Caminho (x, z) de tras para a frente.
		const int32 N = Caminho.Num();
		TArray<FVector> Pc;
		Pc.SetNum(N * 2);
		for (int32 i = 0; i < N; i++)
		{
			Pc[i] = FVector(Caminho[i].X, Y0, Caminho[i].Y);
			Pc[N + i] = FVector(Caminho[i].X, Y1, Caminho[i].Y);
		}
		G.Grade(N, 2, Pc, false, [Mat](int32, int32) { return Mat; });
		// Aba do lado de fora: anel entre o caminho e o caminho recuado para dentro do arco.
		const TArray<FVector2D> Nr = CAM_NormaisPerfil(Caminho);
		TArray<FVector2D> Anel;
		for (int32 i = 0; i < N; i++) Anel.Add(Caminho[i]);
		for (int32 i = N - 1; i >= 0; i--)
		{
			// Normal do caminho aberto (tras -> frente por cima): para fora = para cima.
			const FVector2D Tg = (Caminho[FMath::Min(i + 1, N - 1)] - Caminho[FMath::Max(i - 1, 0)]).GetSafeNormal();
			const FVector2D Fora(-Tg.Y, Tg.X);
			Anel.Add(Caminho[i] - Fora * Aba);
		}
		CAM_Lateral(G, Mat, Anel, Lado > 0.f ? Y1 : Y0, Lado);
	}

	void CAM_Chassi(FCamPecas& P, const FCamDim& D, const FCamMats& Mt, const FString& Placa)
	{
		FCamMalha& G = P.Corpo;
		const float Mw = D.W * 0.5f, ZP = D.ZP, RR = D.RR;
		// Longarinas em C, sub-chassi do bau e travessas do assoalho.
		const float XL0 = D.XR + 25.f, XL1 = D.XF - 30.f;
		for (const float Yl : { -42.f, 42.f })
		{
			const float S = Yl > 0.f ? 1.f : -1.f;
			G.Caixa(Mt.Chassi, FVector((XL0 + XL1) * 0.5f, Yl + S * 3.f, ZP - 39.f), FVector((XL1 - XL0) * 0.5f, 0.8f, 11.f));
			for (const float Zf : { ZP - 29.f, ZP - 49.f })
				G.Caixa(Mt.Chassi, FVector((XL0 + XL1) * 0.5f, Yl, Zf), FVector((XL1 - XL0) * 0.5f, 3.8f, 0.8f));
			G.Caixa(Mt.Chassi, FVector((D.XR + 20.f + D.XB) * 0.5f, Yl, ZP - 21.f), FVector((D.XB - D.XR - 20.f) * 0.5f, 5.f, 7.f));
		}
		for (float X = D.XR + 20.f; X < D.XB - 10.f; X += 45.f)
			G.Caixa(Mt.Aluminio, FVector(X, 0.f, ZP - 9.f), FVector(2.5f, Mw - 3.f, 5.f));
		for (float X = XL0 + 40.f; X < XL1; X += 110.f)
			G.Caixa(Mt.Chassi, FVector(X, 0.f, ZP - 39.f), FVector(4.f, 41.f, 8.f));

		// Motor e cambio (aparecem por baixo da cabine), cardan ate o diferencial.
		const float XMotor = D.bCapo ? D.XCF - 52.f : D.XCF - 95.f;
		G.Bloco(Mt.Chassi, FTransform(FVector(XMotor, 0.f, D.ZC0 - 28.f)), FVector(38.f, 30.f, 26.f), 6.f, 5.f);
		G.Bloco(Mt.Chassi, FTransform(FVector(XMotor - 60.f, 0.f, D.ZC0 - 34.f)), FVector(26.f, 18.f, 16.f), 8.f, 6.f);
		G.Cilindro(Mt.Chassi, FTransform(CAM_Eixos(FVector(0.f, 1.f, 0.f), FVector(1.f, 0.f, 0.f)), FVector((XMotor - 86.f + D.EixoMax) * 0.5f, 0.f, (D.ZC0 - 34.f + RR + 8.f) * 0.5f)),
			5.f, XMotor - 86.f - D.EixoMax, 10);
		// Eixos: dianteiro (viga) e traseiros (carcaca com diferencial), feixes de mola.
		const FQuat AoLongoY = CAM_Eixos(FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f));
		G.Caixa(Mt.Chassi, FVector(D.EE, 0.f, RR - 2.f), FVector(6.f, D.YRodaF - 8.f, 5.f));
		TArray<float> Eixos = { D.EixoA };
		if (FMath::Abs(D.EixoB - D.EixoA) > 1.f) Eixos.Add(D.EixoB);
		for (const float Xe : Eixos)
		{
			G.Cilindro(Mt.Chassi, FTransform(AoLongoY, FVector(Xe, 0.f, RR)), 7.f, 2.f * D.YRodaT - 20.f, 12);
			G.Elipsoide(Mt.Chassi, FVector(Xe, 0.f, RR), FQuat::Identity, FVector(22.f, 20.f, 18.f), 12, 8);
		}
		TArray<float> EixosMola = Eixos;
		EixosMola.Add(D.EE);
		for (const float Xe : EixosMola)
			for (const float Yl : { -42.f, 42.f })
				for (int32 f = 0; f < 3; f++)
				{
					const float Meia = 55.f - f * 13.f;
					G.Caixa(Mt.Chassi, FVector(Xe, Yl, RR + 9.f + f * 2.4f + (ZP - 50.f - RR - 18.f) * 0.5f), FVector(Meia, 3.5f, 1.1f));
				}
		// Tanque de combustivel (esquerda), cintas e tampa; caixa de baterias e reservatorio de ar (direita).
		const float XLivre0 = D.EixoMax + RR + 24.f, XLivre1 = D.EE - RR - 22.f;
		const float RT = D.Tipo == 0 ? 19.f : 28.f, CT = D.Tipo == 0 ? 62.f : 105.f;
		const float XT = XLivre1 - CT * 0.5f - 8.f, YT = -(Mw - 9.f - RT), ZTq = ZP - 34.f - RT * 0.5f;
		G.Cilindro(Mt.Aluminio, FTransform(CAM_Eixos(FVector(0.f, 1.f, 0.f), FVector(1.f, 0.f, 0.f)), FVector(XT, YT, ZTq)), RT, CT, 20);
		for (const float Fc : { -0.3f, 0.3f })
			G.Torno(Mt.Chassi, FTransform(CAM_Eixos(FVector(0.f, 1.f, 0.f), FVector(1.f, 0.f, 0.f)), FVector(XT + Fc * CT, YT, ZTq)),
				{ FVector2D(RT + 0.1f, -2.f), FVector2D(RT + 0.7f, -1.5f), FVector2D(RT + 0.7f, 1.5f), FVector2D(RT + 0.1f, 2.f) }, 20);
		G.Cilindro(Mt.Plastico, FTransform(FVector(XT + CT * 0.3f, YT - RT * 0.35f, ZTq + RT * 0.93f)), 4.f, 3.f, 12);
		G.Bloco(Mt.Chassi, FTransform(FVector(XLivre0 + 34.f, Mw - 30.f, ZP - 52.f)), FVector(26.f, 20.f, 17.f), 2.f, 1.f);
		G.Caixa(Mt.Plastico, FVector(XLivre0 + 34.f, Mw - 9.5f, ZP - 52.f), FVector(22.f, 0.6f, 13.f));
		if (D.Tipo > 0)
			G.Cilindro(Mt.Aluminio, FTransform(CAM_Eixos(FVector(0.f, 1.f, 0.f), FVector(1.f, 0.f, 0.f)), FVector(XLivre0 + 60.f, 22.f, ZP - 62.f)), 11.f, 70.f, 14);
		// Escapamento: abafador sob o chassi e ponteira saindo para a direita (a fumaca do Animar sai dela).
		const FVector Ponta(D.XC - 35.f, Mw - 20.f, 42.f);
		G.Cilindro(Mt.Escape, FTransform(CAM_Eixos(FVector(0.f, 1.f, 0.f), FVector(1.f, 0.f, 0.f)), Ponta + FVector(-42.f, -26.f, 14.f)), 12.f, 55.f, 14);
		G.Tubo(Mt.Escape, { Ponta + FVector(-14.f, -26.f, 14.f), Ponta + FVector(-6.f, -20.f, 9.f), Ponta + FVector(-2.f, -8.f, 2.f), Ponta }, 4.f, 10);

		// Protecao lateral (obrigatoria): dois perfis com suportes entre as rodas.
		for (const float Lado : { -1.f, 1.f })
		{
			const float Yp = Lado * (Mw - 2.f);
			for (const float Zp : { D.Tipo == 0 ? 36.f : 42.f, D.Tipo == 0 ? 62.f : 72.f })
				G.Bloco(Mt.Protecao, FTransform(FVector((XLivre0 + XLivre1) * 0.5f, Yp, Zp)), FVector((XLivre1 - XLivre0) * 0.5f, 1.6f, 5.f), 1.f, 1.5f);
			for (float X = XLivre0 + 12.f; X < XLivre1; X += FMath::Max(60.f, (XLivre1 - XLivre0 - 24.f) / 3.f))
				G.Caixa(Mt.Chassi, FVector(X, Yp - Lado * 3.f, (34.f + ZP - 13.f) * 0.5f), FVector(2.f, 1.2f, (ZP - 13.f - 34.f) * 0.5f));
		}

		// Para-lamas: dianteiros (arco preto) e traseiros com apara-barro.
		for (const float Lado : { -1.f, 1.f })
		{
			const float Yf = Lado * D.YRodaF;
			TArray<FVector2D> Arco;
			for (int32 i = 0; i <= 14; i++)
			{
				const float Ang = FMath::DegreesToRadians(FMath::Lerp(172.f, 8.f, i / 14.f));
				Arco.Add(FVector2D(D.EE + (RR + 8.f) * FMath::Cos(Ang), RR + (RR + 8.f) * FMath::Sin(Ang)));
			}
			CAM_ParaLama(G, Mt.Plastico, Arco, Yf - D.LP * 0.5f - 7.f, Yf + D.LP * 0.5f + 7.f, 6.f, Lado);
			// Apara-barro atras da roda dianteira.
			G.Caixa(Mt.Borracha, FVector(D.EE - RR - 10.f, Yf, RR * 0.75f), FVector(0.6f, D.LP * 0.5f + 4.f, RR * 0.45f));
			// Traseiro: cobre o(s) eixo(s).
			const float Yt = Lado * D.YRodaT, Lt = (D.bDuplo ? D.LD : D.LP) * 0.5f + 4.f;
			const float Rt = RR + 7.f;
			TArray<FVector2D> Cam;
			for (int32 i = 0; i <= 6; i++)
			{
				const float Ang = FMath::DegreesToRadians(FMath::Lerp(165.f, 90.f, i / 6.f));
				Cam.Add(FVector2D(D.EixoMin + Rt * FMath::Cos(Ang), RR + Rt * FMath::Sin(Ang)));
			}
			for (int32 i = 1; i <= 6; i++)
			{
				const float Ang = FMath::DegreesToRadians(FMath::Lerp(90.f, 20.f, i / 6.f));
				Cam.Add(FVector2D(D.EixoMax + Rt * FMath::Cos(Ang), RR + Rt * FMath::Sin(Ang)));
			}
			CAM_ParaLama(G, Mt.Plastico, Cam, Yt - Lt, Yt + Lt, 7.f, Lado);
			// Suportes do para-lama traseiro no chassi.
			G.Caixa(Mt.Chassi, FVector((D.EixoMin + D.EixoMax) * 0.5f, Lado * ((D.YRodaT - Lt + 46.f) * 0.5f), 2.f * RR + 8.f), FVector(3.f, (D.YRodaT - Lt - 46.f) * 0.5f + 2.f, 1.5f));
			// Apara-barro atras da ultima roda, com chapinha de aluminio.
			const float Xa = D.EixoMin - Rt * 0.97f;
			G.Caixa(Mt.Borracha, FVector(Xa - 1.f, Yt, (16.f + RR + 10.f) * 0.5f), FVector(0.7f, Lt - 1.f, (RR + 10.f - 16.f) * 0.5f));
			G.Caixa(Mt.Aluminio, FVector(Xa - 1.9f, Yt, RR + 6.f), FVector(0.4f, Lt - 1.f, 2.5f));
		}

		// Degraus de acesso (cara-chata): degrau baixo com suporte na frente da roda.
		if (!D.bCapo)
			for (const float Lado : { -1.f, 1.f })
			{
				const FVector Dg(D.EE + RR + 17.f, Lado * (D.Wc * 0.5f - 16.f), 44.f);
				G.Bloco(Mt.Aluminio, FTransform(Dg), FVector(11.f, 15.f, 1.4f), 2.f, 0.5f);
				for (int32 r = -3; r <= 3; r++) G.Caixa(Mt.Chassi, Dg + FVector(r * 3.f, 0.f, 1.5f), FVector(0.5f, 13.f, 0.3f));
				G.Caixa(Mt.Chassi, Dg + FVector(0.f, -Lado * 14.f, 14.f), FVector(9.f, 1.f, 14.f));
			}

		// Para-choque dianteiro: parte do meio, pontas com degrau, farois de neblina, placa e gancho.
		const float ZBTopo = D.bCapo ? D.ZC0 - 9.f : D.ZC0 - 17.f, AltB = D.bCapo ? 34.f : 36.f;
		const float ZBm = ZBTopo - AltB * 0.5f, XBc = D.XF - 11.f;
		G.Bloco(Mt.ParaChoque, FTransform(FVector(XBc, 0.f, ZBm)), FVector(11.f, D.Wc * 0.5f - 30.f, AltB * 0.5f), 4.f, 4.f);
		for (const float Lado : { -1.f, 1.f })
		{
			const float Yp = Lado * (D.Wc * 0.5f - 13.f);
			G.Bloco(Mt.ParaChoque, FTransform(FVector(XBc - 2.f, Yp, ZBm - 7.5f)), FVector(13.f, 16.f, AltB * 0.5f - 7.5f), 9.f, 3.f);
			G.Bloco(Mt.Aluminio, FTransform(FVector(XBc - 4.f, Yp, ZBTopo - 14.5f)), FVector(9.f, 13.f, 0.8f), 2.f, 0.3f, 1);
			for (int32 r = -2; r <= 2; r++) G.Caixa(Mt.Chassi, FVector(XBc - 4.f + r * 3.5f, Yp, ZBTopo - 13.5f), FVector(0.5f, 12.f, 0.3f));
			const FVector Neb(D.XF + 0.2f, Lado * (D.Wc * 0.5f - 40.f), ZBm - 5.f);
			const FQuat Frente = CAM_Eixos(FVector(0.f, 1.f, 0.f), FVector(1.f, 0.f, 0.f));
			G.Torno(Mt.Cromo, FTransform(Frente, Neb), { FVector2D(5.f, -1.f), FVector2D(5.5f, 0.5f), FVector2D(4.3f, 0.8f) }, 16);
			G.Torno(Mt.Lente, FTransform(Frente, Neb), { FVector2D(0.f, 1.2f), FVector2D(4.4f, 0.6f) }, 16);
		}
		CAM_Placa(G, P.Textos, 0, Mt, FVector(D.XF + 0.8f, 0.f, ZBm + 2.f), 0.f, Placa);
		G.Torno(Mt.Chassi, FTransform(CAM_Eixos(FVector(0.f, 0.f, 1.f), FVector(0.f, 1.f, 0.f)), FVector(D.XF + 2.f, 22.f, ZBTopo - AltB + 3.f)),
			{ FVector2D(2.5f, -1.f), FVector2D(4.f, 0.f), FVector2D(2.5f, 1.f), FVector2D(1.f, 0.f) }, 10);

		// Traseira: travessa das lanternas, para-choque listrado (obrigatorio), lanternas e placa com luz.
		const float XT2 = D.XR + 12.f, ZL = 70.f;
		G.Bloco(Mt.Chassi, FTransform(FVector(XT2 + 2.f, 0.f, ZL)), FVector(3.f, Mw - 14.f, 8.f), 1.f, 0.5f);
		for (const float Ys : { -40.f, 40.f })
			G.Caixa(Mt.Chassi, FVector(XT2 + 4.f, Ys, (ZL + ZP - 30.f) * 0.5f), FVector(2.5f, 2.5f, (ZP - 30.f - ZL) * 0.5f + 1.f));
		const float ZPc = D.Tipo == 0 ? 46.f : 50.f;
		G.Bloco(Mt.Chassi, FTransform(FVector(XT2 + 2.f, 0.f, ZPc)), FVector(5.f, Mw - 12.f, 5.f), 1.5f, 1.f);
		for (const float Ys : { -55.f, 55.f })
			G.Caixa(Mt.Chassi, FVector(XT2 + 6.f, Ys, (ZPc + ZL) * 0.5f), FVector(2.5f, 2.5f, (ZL - ZPc) * 0.5f));
		const float LargPc = 2.f * (Mw - 12.f);
		for (int32 i = 0; i < 8; i++)
		{
			const FVector C(XT2 - 3.2f, -LargPc * 0.5f + LargPc * (i + 0.5f) / 8.f, ZPc);
			CAM_Face(G, i % 2 == 0 ? Mt.RefVermelho : Mt.RefBranco, C, FVector(0.f, LargPc / 16.f - 0.2f, 0.f), FVector(0.f, 0.f, 4.f), FVector(-1.f, 0.f, 0.f));
		}
		for (const float Lado : { -1.f, 1.f })
		{
			const float Yc = Lado * (Mw - 40.f);
			G.Bloco(Mt.Plastico, FTransform(FVector(XT2 - 3.f, Yc, ZL)), FVector(3.f, 26.f, 8.f), 2.f, 1.5f);
			const FVector Face(XT2 - 6.4f, 0.f, ZL);
			(Lado < 0.f ? P.SetaE : P.SetaD).Bloco(Mt.SetaApagada, FTransform(Face + FVector(0.f, Lado * (Mw - 22.f), 0.f)), FVector(1.f, 7.f, 6.5f), 1.5f, 0.6f);
			P.LuzFreio.Bloco(Mt.FreioApagado, FTransform(Face + FVector(0.f, Lado * (Mw - 39.f), 0.f)), FVector(1.f, 8.f, 6.5f), 1.5f, 0.6f);
			P.LuzRe.Bloco(Mt.ReApagado, FTransform(Face + FVector(0.f, Lado * (Mw - 56.f), 0.f)), FVector(1.f, 7.f, 6.5f), 1.5f, 0.6f);
			G.Torno(Mt.Catadioptrico, FTransform(CAM_Eixos(FVector(0.f, 1.f, 0.f), FVector(-1.f, 0.f, 0.f)), FVector(XT2 - 1.f, Lado * (Mw - 40.f), ZPc + 11.f)),
				{ FVector2D(0.f, 0.8f), FVector2D(4.f, 0.6f), FVector2D(4.2f, 0.f) }, 14);
		}
		CAM_Placa(G, P.Textos, 0, Mt, FVector(XT2 - 6.6f, 0.f, ZL), 180.f, Placa);
		G.Bloco(Mt.Cromo, FTransform(FVector(XT2 - 6.f, 0.f, ZL + 9.5f)), FVector(2.f, 6.f, 1.2f), 1.f, 0.5f);
	}

	// ---------- motorista ----------

	void CAM_Motorista(FCamPecas& P, const FCamDim& D, const FCamMats& Mt)
	{
		FCamMalha& G = P.Corpo;
		const float XD = D.XPara - 84.f, Y = D.YMot, ZA = D.ZC0 + 45.f;
		// Tronco, ombros, quadril e pernas dobradas (sentado).
		G.Elipsoide(Mt.Calca, FVector(XD - 2.f, Y, ZA + 9.f), FQuat::Identity, FVector(14.f, 17.f, 11.f));
		G.Elipsoide(Mt.Camisa, FVector(XD - 7.f, Y, ZA + 31.f), FRotator(-10.f, 0.f, 0.f).Quaternion(), FVector(12.f, 18.f, 24.f), 12, 8);
		G.Elipsoide(Mt.Camisa, FVector(XD - 9.f, Y, ZA + 49.f), FQuat::Identity, FVector(11.f, 21.f, 8.f), 12, 6);
		for (const float Lado : { -1.f, 1.f })
		{
			const FVector Quadril(XD + 2.f, Y + Lado * 9.f, ZA + 8.f), Joelho(XD + 42.f, Y + Lado * 11.f, ZA + 12.f), Pe(XD + 50.f, Y + Lado * 12.f, ZA - 34.f);
			G.Tubo(Mt.Calca, { Quadril, Joelho }, 7.5f, 8);
			G.Tubo(Mt.Calca, { Joelho, Pe + FVector(0.f, 0.f, 6.f) }, 6.f, 8);
			G.Elipsoide(Mt.Calca, Joelho, FQuat::Identity, FVector(7.5f), 8, 5);
			G.Bloco(Mt.Escuro, FTransform(Pe + FVector(6.f, 0.f, 0.f)), FVector(12.f, 5.f, 4.f), 3.f, 2.f);
		}
		// Cinto de seguranca (diagonal do ombro esquerdo ao quadril direito).
		G.Tubo(Mt.Interior, { FVector(XD - 6.f, Y - 14.f, ZA + 52.f), FVector(XD + 3.f, Y - 2.f, ZA + 34.f), FVector(XD + 6.f, Y + 12.f, ZA + 14.f) }, 1.6f, 4);
		G.Cilindro(Mt.Pele, FTransform(FVector(XD - 5.f, Y, ZA + 59.f)), 5.5f, 12.f, 10);
		// Volante quase deitado (coluna inclinada), girando com o esterco.
		P.PosColuna = FVector(D.XPara - 42.f, Y, ZA + 42.f);
		P.GiroColuna = FRotator(32.f, 0.f, 0.f);
		const FQuat Qc = P.GiroColuna.Quaternion();
		const float RV = 21.f;
		TArray<FVector2D> Aro;
		for (int32 i = 0; i <= 10; i++)
		{
			const float A = -UE_PI * 0.5f + 2.f * UE_PI * i / 10.f;
			Aro.Add(FVector2D(RV + 1.8f * FMath::Cos(A), 1.8f * FMath::Sin(A)));
		}
		P.Volante.Torno(Mt.Painel, FTransform::Identity, Aro, 24, 80.f);
		P.Volante.Cilindro(Mt.Painel, FTransform(FVector(0.f, 0.f, 1.f)), 6.f, 4.f, 14);
		for (int32 r = 0; r < 3; r++)
		{
			const float A = UE_PI * 0.5f + 2.f * UE_PI * r / 3.f + UE_PI;
			P.Volante.Bloco(Mt.Painel, FTransform(FQuat(FVector(0.f, 0.f, 1.f), A), FVector(FMath::Cos(A) * RV * 0.5f, FMath::Sin(A) * RV * 0.5f, 0.5f)), FVector(RV * 0.5f, 1.8f, 0.8f), 0.6f, 0.4f);
		}
		G.Tubo(Mt.Painel, { P.PosColuna - Qc.RotateVector(FVector(0.f, 0.f, 40.f)), P.PosColuna - Qc.RotateVector(FVector(0.f, 0.f, 3.f)) }, 2.5f, 8);
		// Bracos ate as maos no aro (10 e 10).
		for (const float Lado : { -1.f, 1.f })
		{
			const FVector Ombro(XD - 8.f, Y + Lado * 18.f, ZA + 47.f);
			const FVector Mao = P.PosColuna + Qc.RotateVector(FVector(RV * 0.45f, Lado * RV * 0.89f, 2.f));
			const FVector Cotovelo = (Ombro + Mao) * 0.5f + FVector(-6.f, Lado * 7.f, -14.f);
			G.Tubo(Mt.Camisa, { Ombro, Ombro + (Cotovelo - Ombro) * 0.55f }, 5.4f, 8);
			G.Tubo(Mt.Pele, { Ombro + (Cotovelo - Ombro) * 0.5f, Cotovelo, Mao }, 4.f, 8);
			G.Elipsoide(Mt.Pele, Mao, FQuat::Identity, FVector(4.5f, 3.8f, 4.f), 8, 5);
		}
		// Cabeca (pivo no pescoco): rosto, orelhas, nariz, olhos, bigode, cabelo e bone da transportadora.
		P.PosCabeca = FVector(XD - 4.f, Y, ZA + 63.f);
		FCamMalha& Cb = P.Cabeca;
		Cb.Elipsoide(Mt.Pele, FVector(1.f, 0.f, 12.f), FQuat::Identity, FVector(10.f, 8.6f, 12.f), 14, 10);
		Cb.Elipsoide(Mt.Cabelo, FVector(-2.5f, 0.f, 14.f), FQuat::Identity, FVector(9.f, 8.9f, 9.5f), 12, 8);
		for (const float Lado : { -1.f, 1.f })
		{
			Cb.Elipsoide(Mt.Pele, FVector(-0.5f, Lado * 8.6f, 12.f), FQuat::Identity, FVector(2.f, 1.2f, 3.2f), 8, 5);
			Cb.Elipsoide(Mt.Escuro, FVector(9.f, Lado * 3.4f, 14.f), FQuat::Identity, FVector(1.f, 1.6f, 1.f), 6, 4);
		}
		Cb.Elipsoide(Mt.Pele, FVector(10.5f, 0.f, 11.f), FRotator(-15.f, 0.f, 0.f).Quaternion(), FVector(2.2f, 1.5f, 3.f), 8, 5);
		Cb.Elipsoide(Mt.Cabelo, FVector(9.3f, 0.f, 7.2f), FQuat::Identity, FVector(1.3f, 3.6f, 1.f), 8, 4);
		Cb.Torno(Mt.Bone, FTransform::Identity, { FVector2D(10.2f, 15.5f), FVector2D(10.f, 18.5f), FVector2D(8.f, 22.f), FVector2D(4.f, 24.f), FVector2D(0.f, 24.5f) }, 16, 60.f);
		Cb.Bloco(Mt.Bone, FTransform(FRotator(-8.f, 0.f, 0.f).Quaternion(), FVector(13.f, 0.f, 16.5f)), FVector(7.f, 8.f, 0.6f), 6.f, 0.4f);
	}

	// ---------- medidas, materiais e montagem completa ----------

	FCamDim CAM_Medidas(const FDocaTipo& T, int32 Tipo, bool bRefrig)
	{
		FCamDim D;
		D.Tipo = Tipo;
		D.bCapo = Tipo == 0;
		D.bRefrig = bRefrig;
		D.bDuplo = Tipo > 0;
		D.XF = T.Frente * 100.f;
		D.XCF = D.XF - 8.f;
		D.XC = D.XF - T.CabComp * 100.f;
		D.XR = -T.Tras * 100.f;
		D.L = T.BauComp * 100.f;
		D.XB = D.XR + D.L;
		D.W = T.Largura * 100.f;
		D.Wc = T.LargCabine * 100.f;
		D.ZP = T.Piso * 100.f;
		D.H = T.BauAlt * 100.f;
		D.ZT = D.ZP + D.H;
		D.ZC0 = T.CabBase * 100.f;
		D.ZC1 = (T.CabBase + T.CabAlt) * 100.f;
		D.ZW0 = D.bCapo ? D.ZC0 + 66.f : D.ZC0 + 95.f;
		D.ZW1 = D.bCapo ? D.ZC1 - 9.f : D.ZC1 - 12.f;
		D.ZCinta = D.bCapo ? D.ZC0 + 72.f : D.ZW0 - 8.f;
		D.EE = T.EntreEixos * 100.f;
		D.RR = T.RaioRoda * 100.f;
		D.LP = T.LargPneu * 100.f;
		D.LD = T.LargDuplo * 100.f;
		D.EixoA = T.EixoA * 100.f;
		D.EixoB = T.EixoB * 100.f;
		D.EixoMin = FMath::Min(D.EixoA, D.EixoB);
		D.EixoMax = FMath::Max(D.EixoA, D.EixoB);
		D.XPara = D.bCapo ? D.XCF - 64.f : D.XCF - 4.f;
		D.YMot = -(D.Wc * 0.5f - 55.f);
		D.YRodaF = D.Wc * 0.5f - D.LP * 0.5f - 5.f;
		D.YRodaT = D.bDuplo ? D.W * 0.5f - D.LD * 0.5f - 3.f : D.YRodaF;
		D.LargFolha = D.W * 0.5f - 5.f;
		return D;
	}

	void CAM_Materiais(FCamMats& Mt, AMundoFlor* M, const FDocaEmpresa& E, int32 Empresa, bool bRefrig, int32 Semente)
	{
		FRandomStream R(Semente);
		Mt.Pintura = M->Cor(E.Cabine, 0.28f, 0.15f);
		Mt.Faixa = M->Cor(E.Faixa, 0.4f, 0.05f);
		Mt.Bau = M->Cor(E.Bau, bRefrig ? 0.3f : 0.42f, 0.05f);
		Mt.BauInterno = M->Cor(bRefrig ? TEXT("#f1f2ef") : TEXT("#d9dad4"), 0.7f);
		Mt.Piso = bRefrig ? M->Cor(TEXT("#a9adb2"), 0.45f, 0.7f) : M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#9a7650")));
		Mt.Aluminio = M->Cor(TEXT("#c3c7cc"), 0.38f, 0.85f);
		Mt.Cromo = M->Cor(TEXT("#d4d7db"), 0.2f, 0.95f);
		Mt.Espelho = M->Cor(TEXT("#b8c4cf"), 0.04f, 1.f);
		Mt.Vidro = M->Filme(TEXT("#2b3d48"), 0.42f);
		Mt.Plastico = M->Cor(TEXT("#1f2023"), 0.62f);
		Mt.ParaChoque = M->Cor(TEXT("#2a2c30"), 0.55f);
		Mt.Borracha = M->Cor(TEXT("#121212"), 0.9f);
		Mt.Pneu = M->Cor(TEXT("#1a1a1b"), 0.88f);
		Mt.Aro = M->Cor(Empresa % 2 == 0 ? TEXT("#e9e9e4") : TEXT("#b9bdc2"), 0.4f, Empresa % 2 == 0 ? 0.1f : 0.7f);
		Mt.Cubo = M->Cor(TEXT("#5a5e64"), 0.45f, 0.7f);
		Mt.Chassi = M->Cor(TEXT("#1b1c1e"), 0.6f, 0.2f);
		Mt.Farol = M->Emissivo(TEXT("#fff6dc"), 3.f);
		Mt.Drl = M->Emissivo(TEXT("#f4f8ff"), 6.f);
		Mt.Lente = M->Filme(TEXT("#eef4f8"), 0.18f);
		Mt.Ambar = M->Emissivo(TEXT("#ff9a1a"), 1.2f);
		Mt.FreioApagado = M->Cor(TEXT("#7a1212"), 0.25f);
		Mt.ReApagado = M->Cor(TEXT("#dcdcdc"), 0.15f);
		Mt.SetaApagada = M->Cor(TEXT("#c07018"), 0.3f);
		Mt.Catadioptrico = M->Cor(TEXT("#b01010"), 0.2f, 0.3f);
		Mt.Protecao = M->Cor(Empresa % 3 == 1 ? TEXT("#8a9098") : TEXT("#e8b400"), 0.5f, 0.2f);
		Mt.RefVermelho = M->Cor(TEXT("#d01515"), 0.3f);
		Mt.RefBranco = M->Cor(TEXT("#f4f4f2"), 0.3f);
		Mt.PlacaBranca = M->Cor(TEXT("#f4f4f4"), 0.45f);
		Mt.PlacaAzul = M->Cor(TEXT("#1d4fa8"), 0.45f);
		Mt.Interior = M->Cor(TEXT("#4a4e55"), 0.85f);
		Mt.Painel = M->Cor(TEXT("#2c2f34"), 0.7f);
		Mt.Banco = M->Cor(TEXT("#34373d"), 0.9f);
		Mt.Pele = M->Cor(DOCA_PELES[R.RandHelper(UE_ARRAY_COUNT(DOCA_PELES))], 0.6f);
		Mt.Camisa = M->Cor(R.FRand() < 0.5f ? E.Cabine : TEXT("#f2f2f2"), 0.8f);
		Mt.Calca = M->Cor(R.FRand() < 0.6f ? TEXT("#2f3d5a") : TEXT("#3d3a35"), 0.85f);
		Mt.Bone = M->Cor(E.Faixa, 0.7f);
		const TCHAR* Cabelos[] = { TEXT("#1a1310"), TEXT("#3b2a1e"), TEXT("#6b6b6b") };
		Mt.Cabelo = M->Cor(Cabelos[R.RandHelper(UE_ARRAY_COUNT(Cabelos))], 0.8f);
		Mt.Escuro = M->Cor(TEXT("#141516"), 0.6f);
		Mt.LogoPetala = M->Cor(E.Faixa, 0.4f);
		Mt.LogoMiolo = M->Cor(TEXT("#ffd23a"), 0.4f);
		Mt.LogoFolha = M->Cor(TEXT("#3f9a3a"), 0.45f);
		Mt.Frio = M->Cor(TEXT("#eef0ee"), 0.4f, 0.05f);
		Mt.Grelha = M->Cor(TEXT("#2a2d31"), 0.6f, 0.3f);
		Mt.Escape = M->Cor(TEXT("#55524e"), 0.55f, 0.6f);
	}

	/** Monta toda a geometria de um caminhao (sem criar componentes). */
	void CAM_Montar(FCamPecas& P, const FCamDim& D, const FCamMats& Mt, const FDocaEmpresa& E, const FString& Placa, const FString& Fone, int32 Semente)
	{
		CAM_Cabine(P, D, Mt, E, Semente);
		CAM_Bau(P, D, Mt, E, Fone);
		CAM_Portas(P, D, Mt, E, Fone);
		CAM_Chassi(P, D, Mt, Placa);
		CAM_Motorista(P, D, Mt);
		// Malhas das rodas: 0/1 dianteira esquerda/direita, 2/3 traseira esquerda/direita.
		P.MalhasRoda.SetNum(4);
		CAM_Roda(P.MalhasRoda[0], Mt, D, -1.f, true);
		CAM_Roda(P.MalhasRoda[1], Mt, D, 1.f, true);
		CAM_Roda(P.MalhasRoda[2], Mt, D, -1.f, false);
		CAM_Roda(P.MalhasRoda[3], Mt, D, 1.f, false);
		for (FCamMalha* Mg : { &P.Corpo, &P.PortaE, &P.PortaD, &P.Cabeca, &P.Volante, &P.LuzFreio, &P.LuzRe, &P.SetaE, &P.SetaD })
			Mg->Soldar();
		for (FCamMalha& Mg : P.MalhasRoda) Mg.Soldar();
		TArray<float> Traseiros = { D.EixoA };
		if (FMath::Abs(D.EixoB - D.EixoA) > 1.f) Traseiros.Add(D.EixoB);
		for (int32 l = 0; l < 2; l++)
		{
			const float Lado = l == 0 ? -1.f : 1.f;
			FCamRoda Rd;
			Rd.Pos = FVector(D.EE, Lado * D.YRodaF, D.RR);
			Rd.bDianteira = true;
			Rd.Malha = l;
			P.Rodas.Add(Rd);
			for (const float Xe : Traseiros)
			{
				Rd.Pos = FVector(Xe, Lado * D.YRodaT, D.RR);
				Rd.bDianteira = false;
				Rd.Malha = 2 + l;
				P.Rodas.Add(Rd);
			}
		}
	}
	// <<< CAMINHAO_GEO

	/** Altura (m) da face de baixo do telhado da doca no Z dado (o telhado cai da frente para o fundo). */
	float DocaYTelhado(float ZM)
	{
		const float ZBeiral = DOCA_FUNDO_Z - 0.3f;
		const float Alfa = (ZM - ZBeiral) / (DOCA_TELHADO_FRENTE_Z - ZBeiral);
		return FMath::Lerp(DOCA_TELHADO_Y_FUNDO, DOCA_TELHADO_Y_FRENTE, Alfa) - 0.06f;
	}

	/** Yaw da Unreal (graus) para uma direcao no chao da Unity (x, z). */
	float DocaYaw(const FVector2f& Dir) { return FMath::RadiansToDegrees(FMath::Atan2(Dir.X, Dir.Y)); }

	/** Posicao de um vaso no rack (cm, a partir do centro da base): 4 prateleiras de 5 x 2 vasos. */
	FVector DocaPosNoRack(int32 J)
	{
		const int32 Nivel = FMath::Clamp(J / 10, 0, 3);
		const int32 K = J % 10;
		return FVector((K % 5 - 2) * 26.f, K < 5 ? -14.f : 14.f, DOCA_NIVEIS_RACK[Nivel]);
	}

	/** Escala para a planta caber numa casa do rack (as folhagens grandes encolhem mais). */
	float DocaEscalaVaso(const UStaticMesh* Malha)
	{
		if (!Malha) return 1.f;
		const FBoxSphereBounds B = Malha->GetBounds();
		const float Alt = FMath::Max(1.f, float(B.Origin.Z + B.BoxExtent.Z));
		const float Larg = FMath::Max(1.f, 2.f * float(FMath::Max(B.BoxExtent.X, B.BoxExtent.Y)));
		return FMath::Clamp(FMath::Min(DOCA_VASO_ALT / Alt, DOCA_VASO_LARG / Larg), 0.15f, 1.f);
	}

	/** Carrinho de flores (rack de 4 prateleiras com rodinhas): adiciona as pecas nos dois grupos. */
	void DocaArmacaoRack(UInstancedStaticMeshComponent* Metal, UInstancedStaticMeshComponent* Rodinhas, const FTransform& Base)
	{
		if (!Metal || !Rodinhas) return;
		const float MeioC = DOCA_RACK_C * 0.5f, MeioL = DOCA_RACK_L * 0.5f;
		for (const float SX : { -1.f, 1.f })
			for (const float SY : { -1.f, 1.f })
			{
				Metal->AddInstance(FTransform(FRotator::ZeroRotator, FVector(SX * (MeioC - 1.5f), SY * (MeioL - 1.5f), (DOCA_RACK_A + 10.f) * 0.5f), FVector(0.03f, 0.03f, (DOCA_RACK_A - 10.f) / 100.f)) * Base);
				Rodinhas->AddInstance(FTransform(FRotator::ZeroRotator, FVector(SX * (MeioC - 9.f), SY * (MeioL - 9.f), 5.f), FVector(0.08f, 0.04f, 0.1f)) * Base);
			}
		for (const float Topo : DOCA_NIVEIS_RACK)
			Metal->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, Topo - 1.f), FVector(DOCA_RACK_C / 100.f, DOCA_RACK_L / 100.f, 0.02f)) * Base);
		for (const float SY : { -1.f, 1.f })
			Metal->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.f, SY * (MeioL - 1.5f), DOCA_RACK_A), FVector(DOCA_RACK_C / 100.f, 0.02f, 0.02f)) * Base);
	}

	/** Som 3D preso a um componente (mesma atenuacao do AMundoFlor::Som). Nao toca sozinho. */
	UAudioComponent* DocaSom(AActor* Dono, USceneComponent* Pai, AMundoFlor* Mundo, const TCHAR* Nome, const FVector& PosCm, float Volume, float Alcance)
	{
		USoundBase* Arquivo = Mundo ? Mundo->CarregarSom(Nome) : nullptr;
		if (!Arquivo || !Dono || !Pai) return nullptr;
		UAudioComponent* A = NewObject<UAudioComponent>(Dono);
		A->SetupAttachment(Pai);
		A->SetMobility(EComponentMobility::Movable);
		A->SetRelativeLocation(PosCm);
		A->SetSound(Arquivo);
		A->SetVolumeMultiplier(Volume);
		A->bAutoActivate = false;
		A->bOverrideAttenuation = true;
		A->AttenuationOverrides.bAttenuate = true;
		A->AttenuationOverrides.bSpatialize = true;
		A->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
		A->AttenuationOverrides.AttenuationShapeExtents = FVector(Alcance * 0.15f, 0.f, 0.f);
		A->AttenuationOverrides.FalloffDistance = Alcance * 0.85f;
		A->RegisterComponent();
		return A;
	}
}

// ======================= caminhos =======================

FVector2f FDocaTrecho::Ponto(float T) const
{
	const float U1 = 1.f - T;
	return P[0] * (U1 * U1 * U1) + P[1] * (3.f * U1 * U1 * T) + P[2] * (3.f * U1 * T * T) + P[3] * (T * T * T);
}

FVector2f FDocaTrecho::Tangente(float T) const
{
	const float U1 = 1.f - T;
	return (P[1] - P[0]) * (3.f * U1 * U1) + (P[2] - P[1]) * (6.f * U1 * T) + (P[3] - P[2]) * (3.f * T * T);
}

float FDocaTrecho::TPorDistancia(float SLocal) const
{
	if (SLocal <= 0.f) return 0.f;
	if (SLocal >= Comprimento) return 1.f;
	for (int32 i = 0; i < Amostras; i++)
		if (SLocal <= Tabela[i + 1])
		{
			const float Largura = FMath::Max(Tabela[i + 1] - Tabela[i], 1e-4f);
			return (float(i) + (SLocal - Tabela[i]) / Largura) / float(Amostras);
		}
	return 1.f;
}

void FDocaRota::Limpar(bool bDeRe)
{
	Trechos.Reset();
	Total = 0.f;
	bRe = bDeRe;
}

void FDocaRota::Bezier(const FVector2f& A, const FVector2f& B, const FVector2f& C, const FVector2f& D, float Vel, int32 SetaTrecho)
{
	FDocaTrecho& Novo = Trechos.AddDefaulted_GetRef();
	Novo.P[0] = A;
	Novo.P[1] = B;
	Novo.P[2] = C;
	Novo.P[3] = D;
	Novo.VelMax = Vel;
	Novo.Seta = SetaTrecho;
	Novo.Inicio = Total;
	Novo.Tabela[0] = 0.f;
	FVector2f Antes = A;
	for (int32 i = 1; i <= FDocaTrecho::Amostras; i++)
	{
		const FVector2f Agora = Novo.Ponto(float(i) / float(FDocaTrecho::Amostras));
		Novo.Tabela[i] = Novo.Tabela[i - 1] + (Agora - Antes).Size();
		Antes = Agora;
	}
	Novo.Comprimento = Novo.Tabela[FDocaTrecho::Amostras];
	Total += Novo.Comprimento;
}

void FDocaRota::Reta(const FVector2f& A, const FVector2f& B, float Vel, int32 SetaTrecho)
{
	const FVector2f D = B - A;
	Bezier(A, A + D / 3.f, A + D * (2.f / 3.f), B, Vel, SetaTrecho);
}

void FDocaRota::Curva(const FVector2f& A, const FVector2f& DirA, const FVector2f& B, const FVector2f& DirB, float Vel, int32 SetaTrecho)
{
	// Quarto de circulo como Bezier: controles a 0,5523 x raio na direcao de entrada e de saida.
	const float Raio = (B - A).Size() / UE_SQRT_2;
	const float K = 0.5523f * Raio;
	Bezier(A, A + DirA * K, B - DirB * K, B, Vel, SetaTrecho);
}

int32 FDocaRota::Avaliar(float S, FVector2f& Pos, FVector2f& Dir) const
{
	if (Trechos.Num() == 0)
	{
		Pos = FVector2f::ZeroVector;
		Dir = FVector2f(1.f, 0.f);
		return INDEX_NONE;
	}
	int32 J = 0;
	while (J + 1 < Trechos.Num() && S >= Trechos[J + 1].Inicio) J++;
	const FDocaTrecho& Tr = Trechos[J];
	const float Tt = Tr.TPorDistancia(S - Tr.Inicio);
	Pos = Tr.Ponto(Tt);
	Dir = Tr.Tangente(Tt).GetSafeNormal();
	if (Dir.IsNearlyZero()) Dir = (Tr.P[3] - Tr.P[0]).GetSafeNormal();
	return J;
}

float FDocaRota::Limite(float S, float Desacel) const
{
	if (Trechos.Num() == 0) return 0.f;
	int32 J = 0;
	while (J + 1 < Trechos.Num() && S >= Trechos[J + 1].Inicio) J++;
	float V = Trechos[J].VelMax;
	for (int32 k = J + 1; k < Trechos.Num(); k++)
	{
		const float D = FMath::Max(0.f, Trechos[k].Inicio - S);
		V = FMath::Min(V, FMath::Sqrt(Trechos[k].VelMax * Trechos[k].VelMax + 2.f * Desacel * D));
	}
	return V;
}

// ======================= caminhao: pecas =======================

namespace
{
	/** Passa uma malha do caminhao para um componente procedural (uma secao por material, sem colisao). */
	void CAM_Aplicar(const FCamMalha& G, UProceduralMeshComponent* P)
	{
		if (!P) return;
		P->ClearAllMeshSections();
		const TArray<FLinearColor> SemCor;
		const TArray<FProcMeshTangent> SemTangente;
		int32 Indice = 0;
		for (const FCamSecao& S : G.Secoes)
		{
			if (S.V.Num() == 0 || S.T.Num() == 0) continue;
			P->CreateMeshSection_LinearColor(Indice, S.V, S.T, S.N, S.UV, SemCor, SemTangente, false);
			P->SetMaterial(Indice, S.Mat);
			Indice++;
		}
	}
}

ACaminhao::ACaminhao()
{
	PrimaryActorTick.bCanEverTick = false;
	Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	Raiz->SetMobility(EComponentMobility::Movable);
	RootComponent = Raiz;
	M = nullptr;
	Corpo = nullptr;
	PortaE = nullptr;
	PortaD = nullptr;
	Cabeca = nullptr;
	Volante = nullptr;
	Alvo = nullptr;
	SomLenta = nullptr;
	SomRodando = nullptr;
	SomRe = nullptr;
	SomFreio = nullptr;
	Farois = nullptr;
	Fumaca = nullptr;
	RackMetal = nullptr;
	RackPreto = nullptr;
	MatFreioAceso = nullptr;
	MatFreioApagado = nullptr;
	MatLanterna = nullptr;
	MatReAceso = nullptr;
	MatReApagado = nullptr;
	MatSetaAcesa = nullptr;
	MatSetaApagada = nullptr;
}

UProceduralMeshComponent* ACaminhao::NovaMalha(USceneComponent* Pai, bool bSombra)
{
	UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(this);
	P->SetMobility(EComponentMobility::Movable);
	P->SetupAttachment(Pai);
	P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P->SetCanEverAffectNavigation(false);
	P->SetCastShadow(bSombra);
	P->RegisterComponent();
	return P;
}

UBoxComponent* ACaminhao::NovaColisao(USceneComponent* Pai, const FVector& CentroCm, const FVector& MeiaCm)
{
	// So consulta (o caminhao nao tem fisica: e movido por SetActorLocation sem sweep) e so barra o canal Pawn:
	// o jogador e os desvios das pessoas (ACliente::Bloqueado) enxergam; a mira (Visibility) continua no Alvo.
	UBoxComponent* B = NewObject<UBoxComponent>(this);
	B->SetMobility(EComponentMobility::Movable);
	B->SetupAttachment(Pai);
	B->SetBoxExtent(MeiaCm, false);
	B->SetRelativeLocation(CentroCm);
	B->SetCollisionObjectType(ECC_WorldDynamic);
	B->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	B->SetCollisionResponseToAllChannels(ECR_Ignore);
	B->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	B->SetGenerateOverlapEvents(false);
	B->SetCanEverAffectNavigation(false);
	B->SetHiddenInGame(true);
	B->RegisterComponent();
	Solidos.Add(B);
	return B;
}

USceneComponent* ACaminhao::Pivo(USceneComponent* Pai, const FVector& PosCm, const FRotator& Giro)
{
	USceneComponent* P = NewObject<USceneComponent>(this);
	P->SetMobility(EComponentMobility::Movable);
	P->SetupAttachment(Pai);
	P->SetRelativeLocationAndRotation(PosCm, Giro);
	P->RegisterComponent();
	return P;
}

void ACaminhao::Letreiro(USceneComponent* Pai, const FString& Texto, const FVector& PosCm, const FRotator& Giro, float Tamanho, const FColor& Cor)
{
	UTextRenderComponent* R = NewObject<UTextRenderComponent>(this);
	R->SetMobility(EComponentMobility::Movable);
	R->SetupAttachment(Pai);
	R->SetText(FText::FromString(Texto));
	R->SetWorldSize(Tamanho);
	R->SetHorizontalAlignment(EHTA_Center);
	R->SetVerticalAlignment(EVRTA_TextCenter);
	R->SetTextRenderColor(Cor);
	R->SetRelativeLocationAndRotation(PosCm, Giro);
	R->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	R->SetCastShadow(false);
	R->RegisterComponent();
}

UAudioComponent* ACaminhao::NovoSom(const TCHAR* NomeSom, const FVector& PosCm, float Volume, float Alcance)
{
	return DocaSom(this, Raiz, M, NomeSom, PosCm, Volume, Alcance);
}

UInstancedStaticMeshComponent* ACaminhao::GrupoVaso(UStaticMesh* Malha)
{
	if (UInstancedStaticMeshComponent** Achou = Vasos.Find(Malha)) return *Achou;
	UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
	G->SetMobility(EComponentMobility::Movable);
	G->SetupAttachment(Corpo ? Corpo : Raiz);
	G->SetStaticMesh(Malha);
	G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	G->SetCastShadow(false);
	G->SetNumCustomDataFloats(1);
	G->RegisterComponent();
	Vasos.Add(Malha, G);
	return G;
}

UProceduralMeshComponent* ACaminhao::MontarRoda(const FVector& CentroCm, bool bDianteira)
{
	// Pivo no centro da roda (preso na Raiz, nao balanca com a carroceria); gira no Y e as da frente viram no Z.
	USceneComponent* P = Pivo(Raiz, CentroCm);
	Rodas.Add(P);
	RodaDianteira.Add(bDianteira);
	return NovaMalha(P, true);
}

void ACaminhao::MontarMotorista(const FVector& PosCabeca, const FVector& PosColuna, const FRotator& GiroColuna, UProceduralMeshComponent*& MalhaCabeca,
	UProceduralMeshComponent*& MalhaVolante)
{
	// O corpo sentado e os bracos ficam na malha da carroceria; a cabeca e o volante tem pivo proprio (viram).
	Cabeca = Pivo(Corpo, PosCabeca);
	MalhaCabeca = NovaMalha(Cabeca, false);
	USceneComponent* Coluna = Pivo(Corpo, PosColuna, GiroColuna);
	Volante = Pivo(Coluna, FVector::ZeroVector);
	MalhaVolante = NovaMalha(Volante, false);
}

// ======================= caminhao: montagem =======================

void ACaminhao::Montar(AMundoFlor* Mundo, int32 QualTipo, int32 QualEmpresa, int32 Semente)
{
	M = Mundo;
	if (!M) return;
	Tipo = FMath::Clamp(QualTipo, 0, DOCA_N_TIPOS - 1);
	Empresa = FMath::Abs(QualEmpresa) % DOCA_N_EMPRESAS;
	const FDocaTipo& T = DocaTipo(Tipo);
	const FDocaEmpresa& E = DOCA_EMPRESAS[Empresa];
	FRandomStream R(Semente);
	Corpo = Pivo(Raiz, FVector::ZeroVector);

	// Materiais (todos do kit, cacheados: os caminhoes da mesma empresa dividem tudo).
	FCamMats Mt;
	CAM_Materiais(Mt, M, E, Empresa, E.bRefrigerado, Semente * 7 + 3);
	MatFreioAceso = M->Emissivo(TEXT("#ff1a1a"), 8.f);
	MatFreioApagado = Mt.FreioApagado;
	MatLanterna = M->Emissivo(TEXT("#ff2020"), 1.6f);
	MatReAceso = M->Emissivo(TEXT("#ffffff"), 8.f);
	MatReApagado = Mt.ReApagado;
	MatSetaAcesa = M->Emissivo(TEXT("#ff9a1a"), 10.f);
	MatSetaApagada = Mt.SetaApagada;
	const FString Placa = FString::Printf(TEXT("I%c%c%d%c%02d"), TCHAR('A' + R.RandHelper(26)), TCHAR('A' + R.RandHelper(26)),
		R.RandHelper(10), TCHAR('A' + R.RandHelper(26)), R.RandHelper(100));
	const FString Fone = FString::Printf(TEXT("(51) 3599-%04d"), 1000 + R.RandHelper(8999));

	// Geometria inteira (cabine modelada, bau, portas, chassi, rodas, motorista) em malhas procedurais.
	const FCamDim D = CAM_Medidas(T, Tipo, E.bRefrigerado);
	FCamPecas Pecas;
	CAM_Montar(Pecas, D, Mt, E, Placa, Fone, Semente);
	CAM_Aplicar(Pecas.Corpo, NovaMalha(Corpo, true));
	// Lentes que trocam de material (uma secao cada): freio, re e setas.
	UProceduralMeshComponent* Lente = NovaMalha(Corpo, false);
	CAM_Aplicar(Pecas.LuzFreio, Lente);
	LuzesFreio.Add(Lente);
	Lente = NovaMalha(Corpo, false);
	CAM_Aplicar(Pecas.LuzRe, Lente);
	LuzesRe.Add(Lente);
	Lente = NovaMalha(Corpo, false);
	CAM_Aplicar(Pecas.SetaE, Lente);
	SetasE.Add(Lente);
	Lente = NovaMalha(Corpo, false);
	CAM_Aplicar(Pecas.SetaD, Lente);
	SetasD.Add(Lente);

	// Portas traseiras: duas folhas com dobradica nos cantos, abrem 262 graus ate encostar nas laterais.
	PortaE = Pivo(Corpo, Pecas.PosPortaE);
	PortaD = Pivo(Corpo, Pecas.PosPortaD);
	CAM_Aplicar(Pecas.PortaE, NovaMalha(PortaE, true));
	CAM_Aplicar(Pecas.PortaD, NovaMalha(PortaD, true));

	// Adesivos e placas (texto 3D).
	for (const FCamTexto& Tx : Pecas.Textos)
		Letreiro(Tx.Parte == 1 ? PortaE : (Tx.Parte == 2 ? PortaD : Corpo), Tx.Texto, Tx.Pos, Tx.Giro, Tx.Tamanho, Tx.Cor);

	// Rodas (as da frente viram) e motorista.
	for (const FCamRoda& Rd : Pecas.Rodas)
		if (Pecas.MalhasRoda.IsValidIndex(Rd.Malha)) CAM_Aplicar(Pecas.MalhasRoda[Rd.Malha], MontarRoda(Rd.Pos, Rd.bDianteira));
	UProceduralMeshComponent* MalhaCabeca = nullptr;
	UProceduralMeshComponent* MalhaVolante = nullptr;
	MontarMotorista(Pecas.PosCabeca, Pecas.PosColuna, Pecas.GiroColuna, MalhaCabeca, MalhaVolante);
	CAM_Aplicar(Pecas.Cabeca, MalhaCabeca);
	CAM_Aplicar(Pecas.Volante, MalhaVolante);

	// ---------- alvo da mira (so responde ao tracado de visibilidade; quem segura o jogador sao os Solidos) ----------
	const float XR = -T.Tras, XF = T.Frente, W = T.Largura, ZT = T.Piso + T.BauAlt;
	Alvo = NewObject<UBoxComponent>(this);
	Alvo->SetMobility(EComponentMobility::Movable);
	Alvo->SetupAttachment(Raiz);
	Alvo->SetBoxExtent(FVector((XF - XR) * 50.f, W * 50.f, ZT * 50.f + 5.f), false);
	Alvo->SetRelativeLocation(FVector((XF + XR) * 50.f, 0.f, ZT * 50.f + 5.f));
	Alvo->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Alvo->SetCollisionResponseToAllChannels(ECR_Ignore);
	Alvo->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Alvo->SetHiddenInGame(true);
	Alvo->RegisterComponent();

	// ---------- colisao solida (canal Pawn) ----------
	// As malhas procedurais nao tem colisao (seria cara e nao acompanharia bem as pecas); o jogador bate nestas
	// caixas. Ficam na Raiz (nao balancam com a carroceria); as das portas sao filhas dos pivos e giram com elas.
	// O bau e oco (piso, paredes, frente e teto) para o jogador entrar pela doca com as portas abertas.
	{
		const float Mw = D.W * 0.5f, Ep = DOCA_COL_PAREDE;
		const float MeioBau = (D.XR + D.XB) * 0.5f, MeioAlt = D.ZP + D.H * 0.5f;
		// Chassi, rodas e piso do bau: um bloco do chao ate o piso, da traseira ate a cabine.
		NovaColisao(Raiz, FVector((D.XR + D.XC) * 0.5f, 0.f, (DOCA_COL_BASE + D.ZP) * 0.5f),
			FVector((D.XC - D.XR) * 0.5f, Mw, (D.ZP - DOCA_COL_BASE) * 0.5f));
		// Paredes laterais (face de dentro onde fica o forro) e teto.
		for (const float Lado : { -1.f, 1.f })
			NovaColisao(Raiz, FVector(MeioBau, Lado * (Mw - CAM_PAREDE + Ep), MeioAlt), FVector(D.L * 0.5f, Ep, D.H * 0.5f + Ep));
		NovaColisao(Raiz, FVector(MeioBau, 0.f, D.ZT - Ep + 4.f), FVector(D.L * 0.5f, Mw + Ep, Ep));
		// Frente do bau, fechando tambem o vao ate a cabine.
		const float XFrenteBau = D.XB - CAM_PAREDE - 2.f;
		NovaColisao(Raiz, FVector((XFrenteBau + D.XC) * 0.5f, 0.f, (D.ZP + D.ZT) * 0.5f + 2.f),
			FVector((D.XC - XFrenteBau) * 0.5f, Mw, D.H * 0.5f + 2.f));
		// Cabine com para-choque; no VUC (capo curto) o capo e mais baixo que a cabine.
		const float Mc = D.Wc * 0.5f + 2.f;
		const float XCabFim = D.bCapo ? D.XPara : D.XF;
		NovaColisao(Raiz, FVector((D.XC + XCabFim) * 0.5f, 0.f, (DOCA_COL_BASE + D.ZC1) * 0.5f),
			FVector((XCabFim - D.XC) * 0.5f, Mc, (D.ZC1 - DOCA_COL_BASE) * 0.5f));
		if (D.bCapo)
			NovaColisao(Raiz, FVector((D.XPara + D.XF) * 0.5f, 0.f, (DOCA_COL_BASE + D.ZW0) * 0.5f),
				FVector((D.XF - D.XPara) * 0.5f, Mc, (D.ZW0 - DOCA_COL_BASE) * 0.5f));
		// Folhas das portas traseiras (mesmas medidas do CAM_Portas): seguem o pivo ate os 262 graus.
		const float Lf = D.LargFolha, Hh = D.H * 0.5f - 2.f;
		if (PortaE) NovaColisao(PortaE, FVector(-3.f, 4.f + Lf * 0.5f, 0.f), FVector(Ep, Lf * 0.5f + 2.f, Hh));
		if (PortaD) NovaColisao(PortaD, FVector(-3.f, -(4.f + Lf * 0.5f), 0.f), FVector(Ep, Lf * 0.5f + 2.f, Hh));
	}

	// ---------- sons, farois de noite, fumaca do escapamento, carga ----------
	const FVector Motor = FVector(XF - T.CabComp + 0.4f, 0.f, 1.f) * 100.f;
	SomLenta = NovoSom(TEXT("motor_lenta"), Motor, T.Volume, DOCA_ALCANCE_MOTOR);
	SomRodando = NovoSom(TEXT("motor_rodando"), Motor, 0.02f, DOCA_ALCANCE_MOTOR * 1.3f);
	SomRe = NovoSom(TEXT("caminhao_re"), FVector(XR, 0.f, 1.2f) * 100.f, DOCA_VOL_RE, DOCA_ALCANCE_RE);
	SomFreio = NovoSom(TEXT("caminhao_freio_ar"), FVector(0.f, 0.f, 0.6f) * 100.f, DOCA_VOL_FREIO, 3500.f);

	// Luz real so a noite (de dia os farois sao so o emissivo das lampadas e do LED).
	Farois = NewObject<USpotLightComponent>(this);
	Farois->SetMobility(EComponentMobility::Movable);
	Farois->SetupAttachment(Corpo);
	Farois->SetRelativeLocationAndRotation(Pecas.Farol, FRotator(-7.f, 0.f, 0.f));
	Farois->SetIntensityUnits(ELightUnits::Candelas);
	Farois->SetIntensity(1800.f);
	Farois->SetAttenuationRadius(3500.f);
	Farois->SetInnerConeAngle(22.f);
	Farois->SetOuterConeAngle(40.f);
	Farois->SetLightColor(FLinearColor(1.f, 0.93f, 0.8f));
	Farois->SetCastShadows(false);
	Farois->SetVisibility(false);
	Farois->RegisterComponent();

	// Fumaca em coordenadas do mundo (fica para tras quando o caminhao anda).
	Fumaca = NewObject<UInstancedStaticMeshComponent>(this);
	Fumaca->SetMobility(EComponentMobility::Movable);
	Fumaca->SetupAttachment(Raiz);
	Fumaca->SetUsingAbsoluteLocation(true);
	Fumaca->SetUsingAbsoluteRotation(true);
	Fumaca->SetUsingAbsoluteScale(true);
	Fumaca->SetStaticMesh(M->MalhaBasica(2));
	Fumaca->SetMaterial(0, M->Filme(TEXT("#77746f"), 0.3f));
	Fumaca->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fumaca->SetCastShadow(false);
	Fumaca->RegisterComponent();
	Fumaca->SetWorldTransform(FTransform::Identity);
	IdadeFumaca.Init(DOCA_VIDA_FUMACA + 1.f, DOCA_N_FUMACA);
	PosFumaca.Init(FVector::ZeroVector, DOCA_N_FUMACA);
	VentoFumaca.Init(FVector::ZeroVector, DOCA_N_FUMACA);
	for (int32 i = 0; i < DOCA_N_FUMACA; i++)
		Fumaca->AddInstance(FTransform(FQuat::Identity, FVector(0.f, 0.f, DOCA_OCULTO_CM), FVector(0.001f)));

	UMaterialInterface* RackMat = M->Cor(TEXT("#9aa1a6"), 0.45f, 0.7f);
	for (int32 i = 0; i < 2; i++)
	{
		UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
		G->SetMobility(EComponentMobility::Movable);
		G->SetupAttachment(Corpo);
		G->SetStaticMesh(M->MalhaBasica(0));
		G->SetMaterial(0, i == 0 ? RackMat : Mt.Borracha);
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->SetCastShadow(false);
		G->RegisterComponent();
		(i == 0 ? RackMetal : RackPreto) = G;
	}
}

// ======================= caminhao: animacao =======================

void ACaminhao::Ativar(bool bLigar)
{
	bEmUso = bLigar;
	SetActorHiddenInGame(!bLigar);
	if (Alvo) Alvo->SetCollisionEnabled(bLigar ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	for (UBoxComponent* B : Solidos)
		if (B) B->SetCollisionEnabled(bLigar ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	EstadoLuzes = -1;
	if (!bLigar)
	{
		SetActorLocation(FVector(0.f, 0.f, DOCA_OCULTO_CM));
		for (UAudioComponent* A : { SomLenta, SomRodando, SomRe })
			if (A) A->Stop();
		if (Farois) Farois->SetVisibility(false);
		bSomLigado = false;
		bReTocando = false;
		return;
	}
	Portas(0.f);
	LimparCarga();
	Esterco = 0.f;
	Arfagem = 0.f;
	Rolagem = 0.f;
	CabecaYaw = 0.f;
	Parado = 0.f;
	for (float& Idade : IdadeFumaca) Idade = DOCA_VIDA_FUMACA + 1.f;
	// Motor ligado o tempo todo (marcha lenta parado, rodando quando anda); comeca em pontos diferentes do loop.
	if (SomLenta) SomLenta->Play(FMath::FRand() * 2.f);
	if (SomRodando) SomRodando->Play(FMath::FRand() * 2.f);
	bSomLigado = true;
}

void ACaminhao::Pousar(const FVector2f& PosM, const FVector2f& FrenteM)
{
	SetActorLocationAndRotation(AMundoFlor::U(PosM.X, 0.f, PosM.Y), FRotator(0.f, DocaYaw(FrenteM), 0.f));
}

void ACaminhao::Animar(float Dt, float VelM, float CurvM, float AcelM, bool bDeRe, int32 ModoSeta, bool bNoiteAgora)
{
	if (!M || Dt <= 0.f) return;
	const FDocaTipo& T = DocaTipo(Tipo);

	// Rodas giram com a distancia; as da frente viram como numa bicicleta: tan(esterco) = entre-eixos x curvatura.
	GiroRodas = FMath::Fmod(GiroRodas - VelM * Dt / T.RaioRoda * (180.f / UE_PI), 360.f);
	const float AlvoEsterco = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(T.EntreEixos * CurvM)), -DOCA_ESTERCO_MAX, DOCA_ESTERCO_MAX);
	Esterco = FMath::FInterpTo(Esterco, AlvoEsterco, Dt, 5.f);
	for (int32 i = 0; i < Rodas.Num(); i++)
		if (Rodas[i]) Rodas[i]->SetRelativeRotation(FRotator(GiroRodas, RodaDianteira[i] ? Esterco : 0.f, 0.f));
	if (Volante) Volante->SetRelativeRotation(FRotator(0.f, Esterco * 9.f, 0.f));

	// Carroceria: mergulha ao frear, agacha ao acelerar, inclina um pouco para fora nas curvas.
	Arfagem = FMath::FInterpTo(Arfagem, FMath::Clamp(AcelM * 0.35f, -0.9f, 0.9f), Dt, 4.f);
	Rolagem = FMath::FInterpTo(Rolagem, FMath::Clamp(-VelM * VelM * CurvM * 0.25f, -1.2f, 1.2f), Dt, 3.f);
	if (Corpo) Corpo->SetRelativeRotation(FRotator(Arfagem, 0.f, Rolagem));

	// Motor: marcha lenta parado; rodando sobe de volume e de tom com a velocidade e com o pe no acelerador.
	const float Rapidez = FMath::Clamp(FMath::Abs(VelM) / 10.f, 0.f, 1.f);
	const float AcelFrente = VelM >= 0.f ? AcelM : -AcelM;
	const float Pe = FMath::Clamp(AcelFrente / DOCA_ACEL, 0.f, 1.f);
	if (bSomLigado)
	{
		if (SomLenta)
		{
			SomLenta->SetVolumeMultiplier(T.Volume * (0.9f - 0.55f * Rapidez));
			SomLenta->SetPitchMultiplier(T.Timbre * (0.95f + 0.25f * Pe));
		}
		if (SomRodando)
		{
			SomRodando->SetVolumeMultiplier(FMath::Max(0.02f, T.Volume * (0.75f * Rapidez + 0.35f * Pe)));
			SomRodando->SetPitchMultiplier(T.Timbre * (0.75f + 0.5f * Rapidez + 0.12f * Pe));
		}
	}
	const bool bBipe = bDeRe && bSomLigado;
	if (SomRe && bBipe != bReTocando)
	{
		if (bBipe) SomRe->Play();
		else SomRe->Stop();
		bReTocando = bBipe;
	}

	// Luzes: freio (ou lanterna a noite), re, setas piscando; so troca material quando muda.
	Pisca += Dt;
	Parado = FMath::Abs(VelM) < 0.05f ? Parado + Dt : 0.f;
	const bool bAceso = FMath::Fmod(Pisca, DOCA_PISCA) < DOCA_PISCA * 0.55f;
	const bool bFreio = AcelFrente < -0.3f || FMath::Abs(VelM) < 0.05f;
	const bool bSetaE = bAceso && (ModoSeta == -1 || ModoSeta == 2);
	const bool bSetaD = bAceso && (ModoSeta == 1 || ModoSeta == 2);
	const int32 Luzes = (bFreio ? 1 : 0) | (bDeRe ? 2 : 0) | (bSetaE ? 4 : 0) | (bSetaD ? 8 : 0) | (bNoiteAgora ? 16 : 0);
	if (Luzes != EstadoLuzes)
	{
		EstadoLuzes = Luzes;
		for (UPrimitiveComponent* C : LuzesFreio)
			if (C) C->SetMaterial(0, bFreio ? MatFreioAceso : (bNoiteAgora ? MatLanterna : MatFreioApagado));
		for (UPrimitiveComponent* C : LuzesRe)
			if (C) C->SetMaterial(0, bDeRe ? MatReAceso : MatReApagado);
		for (UPrimitiveComponent* C : SetasE)
			if (C) C->SetMaterial(0, bSetaE ? MatSetaAcesa : MatSetaApagada);
		for (UPrimitiveComponent* C : SetasD)
			if (C) C->SetMaterial(0, bSetaD ? MatSetaAcesa : MatSetaApagada);
		if (Farois) Farois->SetVisibility(bNoiteAgora);
	}

	// Motorista: olha a curva, olha o espelho esquerdo dando re, olha em volta parado.
	float AlvoCabeca = bDeRe ? -70.f : Esterco * 1.3f;
	if (!bDeRe && Parado > 4.f) AlvoCabeca = FMath::Sin(Pisca * 0.35f) * 35.f;
	CabecaYaw = FMath::FInterpTo(CabecaYaw, AlvoCabeca, Dt, 2.5f);
	if (Cabeca) Cabeca->SetRelativeRotation(FRotator(0.f, CabecaYaw, 0.f));

	AtualizarFumaca(Dt, Pe);
}

void ACaminhao::AtualizarFumaca(float Dt, float Pe)
{
	if (!Fumaca || IdadeFumaca.Num() == 0) return;
	const FDocaTipo& T = DocaTipo(Tipo);
	const FVector Escape = GetActorTransform().TransformPosition(FVector(T.Frente - T.CabComp - 0.35f, T.Largura * 0.5f - 0.2f, 0.42f) * 100.f);
	RelogioFumaca -= Dt;
	if (bSomLigado && RelogioFumaca <= 0.f)
	{
		// Baforada: devagar em marcha lenta, seguida e mais forte acelerando.
		RelogioFumaca = Pe > 0.3f ? 0.11f : 0.5f;
		const int32 Nova = ProximaFumaca;
		ProximaFumaca = (ProximaFumaca + 1) % IdadeFumaca.Num();
		IdadeFumaca[Nova] = 0.f;
		PosFumaca[Nova] = Escape;
		VentoFumaca[Nova] = GetActorRightVector() * 40.f + FVector(FMath::FRandRange(-15.f, 15.f), FMath::FRandRange(-15.f, 15.f), 55.f + 50.f * Pe);
	}
	for (int32 i = 0; i < IdadeFumaca.Num(); i++)
	{
		FTransform Lugar(FQuat::Identity, Escape, FVector(0.001f));
		if (IdadeFumaca[i] < DOCA_VIDA_FUMACA)
		{
			IdadeFumaca[i] += Dt;
			PosFumaca[i] += VentoFumaca[i] * Dt;
			const float A = FMath::Clamp(IdadeFumaca[i] / DOCA_VIDA_FUMACA, 0.f, 1.f);
			const float Tam = FMath::Lerp(0.12f, 0.85f, A) * FMath::Clamp((1.f - A) * 4.f, 0.f, 1.f);
			Lugar = FTransform(FQuat::Identity, PosFumaca[i], FVector(FMath::Max(Tam, 0.001f)));
		}
		Fumaca->UpdateInstanceTransform(i, Lugar, true, false, true);
	}
	Fumaca->MarkRenderStateDirty();
}

void ACaminhao::Portas(float Alfa)
{
	const float S = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Alfa, 0.f, 1.f));
	if (PortaE) PortaE->SetRelativeRotation(FRotator(0.f, S * DOCA_ABRE_PORTA, 0.f));
	if (PortaD) PortaD->SetRelativeRotation(FRotator(0.f, -S * DOCA_ABRE_PORTA, 0.f));
}

void ACaminhao::FreioAr()
{
	if (SomFreio) SomFreio->Play();
}

void ACaminhao::LimparCarga()
{
	if (RackMetal) RackMetal->ClearInstances();
	if (RackPreto) RackPreto->ClearInstances();
	for (TPair<UStaticMesh*, UInstancedStaticMeshComponent*>& Par : Vasos)
		if (Par.Value) Par.Value->ClearInstances();
}

void ACaminhao::PrepararCarga(const TArray<UStaticMesh*>& Malhas)
{
	for (UStaticMesh* Ma : Malhas)
		if (Ma) GrupoVaso(Ma);
}

FVector ACaminhao::RackLocal(int32 Indice, int32 Total) const
{
	// Do fundo do bau para a porta, dois por fila; o ultimo de um total impar vai no meio.
	const FDocaTipo& T = DocaTipo(Tipo);
	const int32 Fila = Indice / 2;
	float Y = (Indice % 2 == 0 ? -1.f : 1.f) * DOCA_RACK_LADO;
	if (Indice == Total - 1 && Total % 2 == 1) Y = 0.f;
	const float X = (-T.Tras + T.BauComp - 0.14f) * 100.f - DOCA_RACK_C * 0.5f - Fila * DOCA_RACK_FILA;
	return FVector(X, Y, T.Piso * 100.f);
}

void ACaminhao::PorRack(int32 Indice, int32 Total, const TArray<UStaticMesh*>& Malhas, int32 Inicio, int32 Num)
{
	if (!RackMetal || !RackPreto) return;
	const FVector Base = RackLocal(Indice, Total);
	DocaArmacaoRack(RackMetal, RackPreto, FTransform(Base));
	for (int32 j = 0; j < Num; j++)
	{
		const int32 Idx = Inicio + j;
		if (!Malhas.IsValidIndex(Idx) || !Malhas[Idx]) continue;
		UStaticMesh* Ma = Malhas[Idx];
		GrupoVaso(Ma)->AddInstance(FTransform(FRotator(0.f, float((Idx * 47) % 360), 0.f), Base + DocaPosNoRack(j), FVector(DocaEscalaVaso(Ma))));
	}
}

UPrimitiveComponent* ACaminhao::AlvoDica() const
{
	return Alvo;
}

FString ACaminhao::Nome() const
{
	return FString::Printf(TEXT("%s da %s"), DocaTipo(Tipo).Nome, DOCA_EMPRESAS[Empresa].Curto);
}

bool ACaminhao::NoBau(const FVector& PontoCm) const
{
	if (!bEmUso) return false;
	const FDocaTipo& T = DocaTipo(Tipo);
	const FVector3f L(GetActorTransform().InverseTransformPosition(PontoCm));
	const float XR = -T.Tras * 100.f, XB = XR + T.BauComp * 100.f;
	const float ZP = T.Piso * 100.f, ZT = ZP + T.BauAlt * 100.f;
	return L.X > XR - DOCA_COL_SOLEIRA && L.X < XB && FMath::Abs(L.Y) < T.Largura * 50.f && L.Z > ZP - 50.f && L.Z < ZT + 50.f;
}

bool ACaminhao::NoCaminho(const FVector& PontoCm, float RaioCm, float AlcanceCm, bool bDeRe) const
{
	if (!bEmUso) return false;
	const FDocaTipo& T = DocaTipo(Tipo);
	const FVector3f L(GetActorTransform().InverseTransformPosition(PontoCm));
	const float Topo = (T.Piso + T.BauAlt) * 100.f;
	if (FMath::Abs(L.Y) > T.Largura * 50.f + RaioCm || L.Z < -RaioCm || L.Z > Topo + RaioCm) return false;
	// Distancia a frente do para-choque (ou atras do bau, de re); um pouco negativa = ja encostado nele.
	const float Frente = bDeRe ? -T.Tras * 100.f - L.X : L.X - T.Frente * 100.f;
	return Frente > -2.f * RaioCm && Frente < AlcanceCm + RaioCm;
}

// ======================= doca: kit proprio =======================

ADoca::ADoca()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	// Raiz estatica (como a do mundo); as pecas que mexem sao moveis presas nela.
	RootComponent->SetMobility(EComponentMobility::Static);
	M = nullptr;
	Operador = nullptr;
	Paleteira = nullptr;
	Garfos = nullptr;
	RackMovel = nullptr;
	RackMovelMetal = nullptr;
	RackMovelPreto = nullptr;
	Giroflex = nullptr;
	SomPaleteira = nullptr;
	ExpoArmacao = nullptr;
	MatVermelhoAceso = nullptr;
	MatVermelhoApagado = nullptr;
	MatVerdeAceso = nullptr;
	MatVerdeApagado = nullptr;
	MatLampadaAcesa = nullptr;
	MatLampadaApagada = nullptr;
	MatLedAceso = nullptr;
	MatLedApagado = nullptr;
	MatFaixaAcesa = nullptr;
	MatFaixaApagada = nullptr;
	MatClaraboia = nullptr;
	FaixaFace = nullptr;
	VolumeDoca = nullptr;
	PosDoca = nullptr;
	MatGiroAceso = nullptr;
	MatGiroApagado = nullptr;
}

void ADoca::Solido(UMaterialInterface* Mat, float CX, float CY, float CZ, float SX, float SY, float SZ, const FRotator& Giro, bool bColisao, bool bSombra, int32 Malha)
{
	const TCHAR* Chave = bColisao ? (bSombra ? TEXT("doca-cs") : TEXT("doca-c")) : (bSombra ? TEXT("doca-s") : TEXT("doca"));
	M->Grupo(M->MalhaBasica(Malha), Mat, Chave, bColisao, bSombra)->AddInstance(FTransform(Giro, AMundoFlor::U(CX, CY, CZ), AMundoFlor::UT(SX, SY, SZ)));
}

UStaticMeshComponent* ADoca::Peca(USceneComponent* Pai, int32 Malha, UMaterialInterface* Mat, const FVector& PosCm, const FVector& Escala, const FRotator& Giro, bool bAlvo)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(Pai ? Pai : RootComponent.Get());
	C->SetStaticMesh(M->MalhaBasica(Malha));
	C->SetMaterial(0, Mat);
	C->SetRelativeTransform(FTransform(Giro, PosCm, Escala));
	if (bAlvo)
	{
		// So a mira enxerga (para a dica); o jogador nao tropeca.
		C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		C->SetCollisionResponseToAllChannels(ECR_Ignore);
		C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
	else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->RegisterComponent();
	return C;
}

USceneComponent* ADoca::Pivo(USceneComponent* Pai, const FVector& PosCm, const FRotator& Giro)
{
	USceneComponent* P = NewObject<USceneComponent>(this);
	P->SetMobility(EComponentMobility::Movable);
	P->SetupAttachment(Pai ? Pai : RootComponent.Get());
	P->SetRelativeLocationAndRotation(PosCm, Giro);
	P->RegisterComponent();
	return P;
}

void ADoca::TextoChao(const FString& Texto, float X, float Z, float Yaw, float Tamanho, const FColor& Cor, float Y)
{
	// Texto deitado no chao (pitch 90): Yaw 180 le quem vai para +z, Yaw 0 le quem vem de +z.
	UTextRenderComponent* R = NewObject<UTextRenderComponent>(this);
	R->SetMobility(EComponentMobility::Movable);
	R->SetupAttachment(RootComponent);
	R->SetText(FText::FromString(Texto));
	R->SetWorldSize(Tamanho);
	R->SetHorizontalAlignment(EHTA_Center);
	R->SetVerticalAlignment(EVRTA_TextCenter);
	R->SetTextRenderColor(Cor);
	R->SetRelativeLocationAndRotation(AMundoFlor::U(X, Y, Z), FRotator(90.f, Yaw, 0.f));
	R->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	R->SetCastShadow(false);
	R->RegisterComponent();
}

void ADoca::SetaPintada(float X, float Z, float Yaw, UMaterialInterface* Tinta, float Y)
{
	// Seta pintada no chao apontando para Yaw (Unreal): haste e duas pontas.
	UInstancedStaticMeshComponent* G = M->Grupo(M->MalhaBasica(0), Tinta, TEXT("doca-pintura"), false, false);
	const FVector Centro = AMundoFlor::U(X, Y, Z);
	const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
	G->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), Centro, FVector(2.f, 0.28f, 0.004f)));
	const FVector Ponta = Centro + Dir * 100.f;
	for (const float Abre : { -35.f, 35.f })
	{
		const float YawPonta = Yaw + 180.f + Abre;
		G->AddInstance(FTransform(FRotator(0.f, YawPonta, 0.f), Ponta + FRotator(0.f, YawPonta, 0.f).Vector() * 40.f, FVector(0.85f, 0.26f, 0.004f)));
	}
}

FDocaRota& ADoca::Rota(int32 Tipo, int32 Baia, int32 Perna)
{
	return Rotas[(Tipo * DOCA_BAIAS + Baia) * DOCA_PERNAS + Perna];
}

bool ADoca::EhNoite(float Hora)
{
	return Hora < DOCA_NOITE_FIM || Hora > DOCA_NOITE_INI;
}

// ======================= doca: montagem =======================

void ADoca::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	MatVermelhoAceso = M->Emissivo(TEXT("#ff2a1a"), 12.f);
	MatVermelhoApagado = M->Cor(TEXT("#4a1410"), 0.4f);
	MatVerdeAceso = M->Emissivo(TEXT("#2aff4a"), 10.f);
	MatVerdeApagado = M->Cor(TEXT("#123d1a"), 0.4f);
	MatLampadaAcesa = M->Emissivo(TEXT("#fff1d8"), DOCA_EMI_PROJ);      // projetores do patio (4000 K)
	MatLampadaApagada = M->Cor(TEXT("#e9e9e4"), 0.3f);
	MatLedAceso = M->Emissivo(TEXT("#f4f8ff"), DOCA_EMI_LED);           // high bays e luz de doca (5000 K)
	MatLedApagado = M->Cor(TEXT("#d6dadd"), 0.3f);
	MatFaixaAcesa = M->Emissivo(TEXT("#fff3d6"), DOCA_EMI_FAIXA);
	MatFaixaApagada = M->Cor(TEXT("#cfd3d6"), 0.35f);
	MatGiroAceso = M->Emissivo(TEXT("#ffae1a"), 14.f);
	MatGiroApagado = M->Cor(TEXT("#b8741c"), 0.3f);

	Baias.SetNum(DOCA_BAIAS);
	Viagens.SetNum(DOCA_MAX_ATIVOS);
	for (FDocaViagem& V : Viagens) V.Malhas.Reserve(DOCA_TIPOS[DOCA_N_TIPOS - 1].Capacidade);
	DicasCaminhao.SetNum(DOCA_MAX_ATIVOS);
	PendentesHora.Reserve(DOCA_MAX_PENDENTES + 1);
	PendentesIdade.Reserve(DOCA_MAX_PENDENTES + 1);

	Patio();
	Plataforma();
	Rampa();
	Cobertura();
	CamaraFria();
	BaiasDeCarga();
	Sinalizacao();
	Iluminacao();
	PosProcesso();
	Expositor();
	CriarPaleteira();
	CriarFrota();
	CriarRotas();
	AcharCarros();

	// Gancho opcional na Paisagem: se existir UPROPERTY bool bFaixaIdaReservada, os carros novos nao entram na
	// faixa de ida enquanto um caminhao esta nela (sem ele, o caminhao so entra na rua com a faixa livre).
	PropFaixaReservada = FindFProperty<FBoolProperty>(APaisagem::StaticClass(), TEXT("bFaixaIdaReservada"));

	HoraAnterior = M->HoraDoDia();
	ProntosCache = M->ProntosNaEstufa();
	AtualizarNoite(true);
	AtualizarBaias(0.f);
	AtualizarExpositor();
	AtualizarDicas();
	bMontada = true;
}

void ADoca::Patio()
{
	UMaterialInterface* Concreto = M->Chao(TEXT("concreto_cor"), 3.f, AMundoFlor::HexCor(TEXT("#d3cec4")));
	UMaterialInterface* Junta = M->Cor(TEXT("#8d877c"), 0.9f);
	UMaterialInterface* Amarelo = M->Cor(TEXT("#f2c200"), 0.6f);
	UMaterialInterface* Branco = M->Cor(TEXT("#f4f4ee"), 0.6f);
	// Patio de concreto da estrada de cascalho ate a cerca e da plataforma ate a calcada, mais o canto da escada.
	const float CentroX = (DOCA_PATIO_X0 + DOCA_PATIO_X1) * 0.5f, LargX = DOCA_PATIO_X1 - DOCA_PATIO_X0;
	const float CentroZ = (DOCA_FACE_Z + DOCA_PATIO_Z1) * 0.5f, ProfZ = DOCA_PATIO_Z1 - DOCA_FACE_Z;
	M->Piso(CentroX, CentroZ, LargX, ProfZ, Concreto, 0.018f);
	M->Piso((DOCA_PATIO_X0 + DOCA_X0) * 0.5f, (DOCA_FACE_Z - 26.1f) * 0.5f, DOCA_X0 - DOCA_PATIO_X0, DOCA_FACE_Z + 26.1f, Concreto, 0.018f);
	for (float X = 25.f; X < DOCA_PATIO_X1; X += 5.f) M->Piso(X, CentroZ, 0.03f, ProfZ, Junta, 0.021f);
	for (float Z = -15.f; Z < DOCA_PATIO_Z1; Z += 5.f) M->Piso(CentroX, Z, LargX, 0.03f, Junta, 0.021f);

	// Faixas amarelas de guia de cada baia e o numero pintado.
	const float ZGuia1 = -9.f;
	for (int32 b = 0; b < DOCA_BAIAS; b++)
	{
		for (const float Lado : { -1.f, 1.f })
			M->Piso(DOCA_BAIA_X[b] + Lado * 1.65f, (DOCA_FACE_Z + ZGuia1) * 0.5f, 0.12f, ZGuia1 - DOCA_FACE_Z, Amarelo, 0.024f);
		TextoChao(FString::Printf(TEXT("%d"), b + 1), DOCA_BAIA_X[b], -12.f, 0.f, 160.f, FColor(242, 194, 0));
	}

	// Zebrado entre as baias (proibido parar): contorno e listras a 45 graus cortadas no retangulo.
	const float HX0 = 32.3f, HX1 = 37.7f, HZ0 = DOCA_FACE_Z, HZ1 = -15.5f;
	M->Piso(HX0, (HZ0 + HZ1) * 0.5f, 0.12f, HZ1 - HZ0, Amarelo, 0.024f);
	M->Piso(HX1, (HZ0 + HZ1) * 0.5f, 0.12f, HZ1 - HZ0, Amarelo, 0.024f);
	M->Piso((HX0 + HX1) * 0.5f, HZ1, HX1 - HX0 + 0.12f, 0.12f, Amarelo, 0.024f);
	UInstancedStaticMeshComponent* Listras = M->Grupo(M->MalhaBasica(0), Amarelo, TEXT("doca-pintura"), false, false);
	for (float C = HX0 - (HZ1 - HZ0); C < HX1; C += 0.7f)
	{
		const float ZIni = HZ0 + FMath::Max(0.f, HX0 - C);
		const float ZFim = HZ0 + FMath::Min(HZ1 - HZ0, HX1 - C);
		if (ZFim - ZIni < 0.1f) continue;
		const float XMeio = C + ((ZIni + ZFim) * 0.5f - HZ0);
		Listras->AddInstance(FTransform(FRotator(0.f, 45.f, 0.f), AMundoFlor::U(XMeio, 0.024f, (ZIni + ZFim) * 0.5f), FVector((ZFim - ZIni) * UE_SQRT_2, 0.12f, 0.004f)));
	}

	// Mao unica: entra pela estrada de cascalho, sai pelo lado da cerca; faixa de PARE antes da calcada.
	SetaPintada(22.3f, DOCA_PATIO_FAIXA_Z, 90.f, Branco);
	SetaPintada(DOCA_SAIDA_X, 3.f, 0.f, Branco);
	TextoChao(TEXT("SAIDA"), DOCA_SAIDA_X, 0.6f, 180.f, 70.f, FColor::White);
	M->Piso(DOCA_SAIDA_X, DOCA_PARE_Z + 0.15f, 4.f, 0.3f, Branco, 0.024f);
	TextoChao(TEXT("PARE"), DOCA_SAIDA_X, DOCA_PARE_Z - 1.2f, 180.f, 90.f, FColor::White);
}

void ADoca::Plataforma()
{
	UMaterialInterface* Concreto = M->Cor(TEXT("#bdb6aa"), 0.9f);
	UMaterialInterface* PisoMat = M->Chao(TEXT("concreto_cor"), 2.f, AMundoFlor::HexCor(TEXT("#dcd7cd")));
	UMaterialInterface* Aco = M->Cor(TEXT("#5d6873"), 0.5f, 0.6f);
	UMaterialInterface* Amarelo = M->Cor(TEXT("#f2c200"), 0.55f);
	UMaterialInterface* Preto = M->Cor(TEXT("#1c1c1c"), 0.6f);
	UMaterialInterface* Parede = M->Cor(TEXT("#efe9dc"), 0.85f);
	UMaterialInterface* Verde = M->Cor(TEXT("#2f7a3a"), 0.6f);
	const float ZTras = DOCA_FUNDO_Z - 0.2f;
	const float MeioX = (DOCA_X0 + DOCA_X1) * 0.5f, Larg = DOCA_X1 - DOCA_X0;

	// Plataforma de concreto a 1,2 m (altura do piso dos baus), piso por cima e cantoneira de aco na borda.
	Solido(Concreto, MeioX, DOCA_ALTURA * 0.5f, (ZTras + DOCA_FACE_Z) * 0.5f, Larg, DOCA_ALTURA, DOCA_FACE_Z - ZTras);
	M->Piso(MeioX, (DOCA_FUNDO_Z + DOCA_FACE_Z) * 0.5f, Larg, DOCA_FACE_Z - DOCA_FUNDO_Z, PisoMat, DOCA_ALTURA + 0.002f);
	Solido(Aco, MeioX, DOCA_ALTURA - 0.03f, DOCA_FACE_Z - 0.02f, Larg, 0.06f, 0.04f, FRotator::ZeroRotator, false, false);
	// Faixa zebrada amarela e preta na face (as listras pretas sao caixas giradas 45 graus).
	Solido(Amarelo, MeioX, 1.0f, DOCA_FACE_Z + 0.01f, Larg, 0.3f, 0.02f, FRotator::ZeroRotator, false, false);
	UInstancedStaticMeshComponent* Zebra = M->Grupo(M->MalhaBasica(0), Preto, TEXT("doca-zebra"), false, false);
	for (float X = DOCA_X0 + 0.15f; X < DOCA_X1 - 0.1f; X += 0.3f)
		Zebra->AddInstance(FTransform(FRotator(0.f, 0.f, 45.f), AMundoFlor::U(X, 1.0f, DOCA_FACE_Z + 0.025f), FVector(0.01f, 0.1f, 0.33f)));

	// Parede do fundo (com faixa verde da floricultura) e parede curta do lado da cerca.
	Solido(Parede, MeioX, 2.95f, DOCA_FUNDO_Z - 0.1f, Larg + 0.4f, 5.9f, 0.2f);
	Solido(Verde, MeioX, 4.9f, DOCA_FUNDO_Z + 0.005f, Larg, 0.35f, 0.01f, FRotator::ZeroRotator, false, false);
	const float ZParede1 = -23.3f;
	Solido(Parede, DOCA_X1 - 0.1f, 2.95f, (DOCA_FUNDO_Z + ZParede1) * 0.5f, 0.2f, 5.9f, ZParede1 - DOCA_FUNDO_Z);

	// Escada de concreto no lado oeste (degraus de 20 cm), com corrimao amarelo.
	const float EZ0 = -26.1f, EZ1 = -24.7f;
	for (int32 k = 1; k <= 5; k++)
	{
		const float Topo = 0.2f * k;
		Solido(Concreto, DOCA_X0 - 0.3f * (5 - k) - 0.15f, Topo * 0.5f, (EZ0 + EZ1) * 0.5f, 0.3f, Topo, EZ1 - EZ0);
	}
	const float RaioTubo = 0.025f;
	for (const float ZC : { EZ0 - 0.05f, EZ1 + 0.05f })
	{
		M->Tubo(AMundoFlor::U(22.65f, 0.2f, ZC), AMundoFlor::U(22.65f, 1.1f, ZC), RaioTubo, Amarelo, false);
		M->Tubo(AMundoFlor::U(23.85f, 1.0f, ZC), AMundoFlor::U(23.85f, 1.9f, ZC), RaioTubo, Amarelo, false);
		M->Tubo(AMundoFlor::U(22.65f, 1.1f, ZC), AMundoFlor::U(23.85f, 1.9f, ZC), RaioTubo, Amarelo, false);
	}
	// Guarda-corpo nas bordas laterais da plataforma (onde nao tem escada nem parede). No lado oeste, entre a escada e a
	// face, fica a boca da rampa dos carrinhos (DOCA_RAMPA_Z_TOPO0..1) e, depois dela, o guarda-corpo do lance 1 (Rampa()).
	struct FDocaTrechoGuarda { float X, Z0, Z1; };
	const FDocaTrechoGuarda Guardas[] = { { DOCA_X0 + 0.05f, DOCA_FUNDO_Z, EZ0 }, { DOCA_X0 + 0.05f, EZ1, DOCA_RAMPA_Z_TOPO0 }, { DOCA_X1 - 0.05f, ZParede1, DOCA_FACE_Z - 0.4f } };
	for (const FDocaTrechoGuarda& G : Guardas)
	{
		for (const float Y : { DOCA_ALTURA + 0.5f, DOCA_ALTURA + 1.0f })
			M->Tubo(AMundoFlor::U(G.X, Y, G.Z0), AMundoFlor::U(G.X, Y, G.Z1), RaioTubo, Amarelo, false);
		const int32 Postes = FMath::Max(1, FMath::CeilToInt((G.Z1 - G.Z0) / 1.5f));
		for (int32 i = 0; i <= Postes; i++)
		{
			const float Z = FMath::Lerp(G.Z0, G.Z1, float(i) / Postes);
			M->Tubo(AMundoFlor::U(G.X, DOCA_ALTURA, Z), AMundoFlor::U(G.X, DOCA_ALTURA + 1.0f, Z), RaioTubo, Amarelo, true);
		}
	}
	// Balizadores (postes amarelos com faixas pretas) nas quinas e entre as baias. O da quina oeste foi para a frente da
	// face (a rampa ocupa a quina); a ponta norte da rampa ganha o dela em Rampa().
	for (const float X : { DOCA_X0 + 0.4f, DOCA_MEIO_X, DOCA_X1 + 0.4f })
	{
		Solido(Amarelo, X, 0.5f, DOCA_FACE_Z + 0.4f, 0.2f, 1.0f, 0.2f, FRotator::ZeroRotator, true, true, 1);
		for (const float Y : { 0.55f, 0.85f })
			Solido(Preto, X, Y, DOCA_FACE_Z + 0.4f, 0.205f, 0.1f, 0.205f, FRotator::ZeroRotator, false, false, 1);
	}
}

// ======================= doca: rampa dos carrinhos de flores (agente LOGISTICA) =======================

namespace
{
	/** Malha da rampa em cm: vertices, triangulos e normais chapadas por face. */
	struct FDocaRampaMalha
	{
		TArray<FVector> V;
		TArray<int32> T;
		TArray<FVector> N;
	};

	/** Quadrilatero A, B, C, D (em volta, cm) com a face para o lado Fora (a ordem dos cantos tanto faz). */
	void DocaRampaQuad(FDocaRampaMalha& G, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Fora)
	{
		FVector Nn = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
		const bool bContra = FVector::DotProduct(Nn, Fora) < 0.f;
		if (bContra) Nn = -Nn;
		const int32 I = G.V.Num();
		G.V.Append({ A, B, C, D });
		G.N.Append({ Nn, Nn, Nn, Nn });
		// Na Unreal a face da frente tem (B - A) x (C - A) contra a normal (mesma regra do FBuqueGeo).
		if (bContra) G.T.Append({ I, I + 1, I + 2, I, I + 2, I + 3 });
		else G.T.Append({ I, I + 2, I + 1, I, I + 3, I + 2 });
	}

	/**
	 * Bloco de concreto (metros Unity): x de X0 a X1, z de Z0 a Z1, piso em Y0 (em Z0) e Y1 (em Z1), base em YBase.
	 * Faces de cima, dos lados e das pontas (a de baixo fica enterrada). bSoTopo: so a face de cima.
	 */
	void DocaRampaBloco(FDocaRampaMalha& G, float X0, float X1, float Z0, float Z1, float Y0, float Y1, float YBase, bool bSoTopo = false)
	{
		const FVector T00 = AMundoFlor::U(X0, Y0, Z0), T10 = AMundoFlor::U(X1, Y0, Z0), T01 = AMundoFlor::U(X0, Y1, Z1), T11 = AMundoFlor::U(X1, Y1, Z1);
		DocaRampaQuad(G, T00, T10, T11, T01, FVector::UpVector);
		if (bSoTopo) return;
		const FVector B00 = AMundoFlor::U(X0, YBase, Z0), B10 = AMundoFlor::U(X1, YBase, Z0), B01 = AMundoFlor::U(X0, YBase, Z1), B11 = AMundoFlor::U(X1, YBase, Z1);
		DocaRampaQuad(G, B00, B01, T01, T00, FVector(0.f, -1.f, 0.f));     // lado x0 (Unity -x = Unreal -Y)
		DocaRampaQuad(G, B10, T10, T11, B11, FVector(0.f, 1.f, 0.f));      // lado x1
		if (Y0 > YBase + 0.001f) DocaRampaQuad(G, B00, T00, T10, B10, FVector(-1.f, 0.f, 0.f));   // ponta z0 (Unreal -X)
		if (Y1 > YBase + 0.001f) DocaRampaQuad(G, B01, B11, T11, T01, FVector(1.f, 0.f, 0.f));    // ponta z1
	}

	/** Piso do lance 1 (desce para o norte) e do lance 2 (sobe para o norte) em z (m). */
	float DocaRampaY1(float Z) { return DOCA_ALTURA - DOCA_RAMPA_Y_MEIO * FMath::Clamp((Z - DOCA_RAMPA_Z_TOPO1) / DOCA_RAMPA_COMP, 0.f, 1.f); }
	float DocaRampaY2(float Z) { return DOCA_RAMPA_Y_MEIO * FMath::Clamp((Z - DOCA_RAMPA_Z_TOPO1) / DOCA_RAMPA_COMP, 0.f, 1.f); }

	/** Piso tatil de alerta (NBR 16537): faixa amarela com domos, centrada em ZC, de X0 a X1, sobre o piso em Y (m). */
	void DocaRampaTatil(AMundoFlor* Mundo, UMaterialInterface* Mat, float X0, float X1, float ZC, float Y)
	{
		Mundo->Grupo(Mundo->MalhaBasica(0), Mat, TEXT("doca"), false, false)->AddInstance(FTransform(FRotator::ZeroRotator,
			AMundoFlor::U((X0 + X1) * 0.5f, Y + 0.004f, ZC), AMundoFlor::UT(X1 - X0, 0.008f, DOCA_RAMPA_TATIL)));
		UInstancedStaticMeshComponent* Domos = Mundo->Grupo(Mundo->MalhaBasica(1), Mat, TEXT("doca-tatil"), false, false);
		const float Meia = DOCA_RAMPA_TATIL * 0.5f;
		for (float DX = X0 + 0.04f; DX < X1 - 0.02f; DX += DOCA_RAMPA_TATIL_PASSO)
			for (float DZ = ZC - Meia + 0.04f; DZ < ZC + Meia - 0.02f; DZ += DOCA_RAMPA_TATIL_PASSO)
				Domos->AddInstance(FTransform(FRotator::ZeroRotator, AMundoFlor::U(DX, Y + 0.0105f, DZ), FVector(0.025f, 0.025f, 0.005f)));
	}
}

void ADoca::Rampa()
{
	UMaterialInterface* Concreto = M->Cor(TEXT("#bdb6aa"), 0.9f);
	UMaterialInterface* PisoRampa = M->Chao(TEXT("concreto_cor"), 2.f, AMundoFlor::HexCor(TEXT("#cfc8bb")));
	UMaterialInterface* Amarelo = M->Cor(TEXT("#f2c200"), 0.55f);
	UMaterialInterface* Preto = M->Cor(TEXT("#1c1c1c"), 0.6f);
	UMaterialInterface* Faixa = M->Cor(TEXT("#5b5750"), 0.95f);
	UMaterialInterface* Verde = M->Cor(TEXT("#2f7a3a"), 0.6f);
	UMaterialInterface* Branco = M->Cor(TEXT("#f4f4ee"), 0.6f);
	const float XO = DOCA_RAMPA_X_OESTE, XM = DOCA_RAMPA_X_MEIO, XL = DOCA_X0;
	const float ZT0 = DOCA_RAMPA_Z_TOPO0, ZT1 = DOCA_RAMPA_Z_TOPO1, ZV0 = DOCA_RAMPA_Z_VIRA0, ZV1 = DOCA_RAMPA_Z_VIRA1;
	const float YA = DOCA_ALTURA, YM = DOCA_RAMPA_Y_MEIO, YB = DOCA_RAMPA_FUNDO;
	const float GL = DOCA_RAMPA_GUIA, GA = DOCA_RAMPA_GUIA_ALT;
	constexpr float Pele = 0.004f;   // m: piso vassourado logo acima do corpo (sem brigar no z-buffer)

	// Corpo macico de concreto: patamar de cima, lance 1, patamar de retorno e lance 2. A colisao e a propria malha
	// (piso inclinado continuo, sem degrau: o CharacterMovement sobe 4,3 graus com folga; WalkableFloorAngle = 50).
	FDocaRampaMalha Corpo, Topo, Guias;
	DocaRampaBloco(Corpo, XM, XL, ZT0, ZT1, YA, YA, YB);
	DocaRampaBloco(Corpo, XM, XL, ZT1, ZV0, YA, YM, YB);
	DocaRampaBloco(Corpo, XO, XL, ZV0, ZV1, YM, YM, YB);
	DocaRampaBloco(Corpo, XO, XM, ZT1, ZV0, 0.f, YM, YB);
	M->Procedural(Corpo.V, Corpo.T, Corpo.N, Concreto, true, true);
	DocaRampaBloco(Topo, XM, XL, ZT0, ZT1, YA + Pele, YA + Pele, YB, true);
	DocaRampaBloco(Topo, XM, XL, ZT1, ZV0, YA + Pele, YM + Pele, YB, true);
	DocaRampaBloco(Topo, XO, XL, ZV0, ZV1, YM + Pele, YM + Pele, YB, true);
	DocaRampaBloco(Topo, XO, XM, ZT1, ZV0, Pele, YM + Pele, YB, true);
	M->Procedural(Topo.V, Topo.T, Topo.N, PisoRampa, false, false);

	// Guias de balizamento amarelas (15 cm, servem de rodape: a roda do carrinho nao escapa) onde nao ha parede.
	DocaRampaBloco(Guias, XL - GL, XL, ZT1, ZV0, YA + GA, YM + GA, YM - 0.02f);          // lance 1, leste
	DocaRampaBloco(Guias, XM, XM + GL, ZT1, ZV0, YA + GA, YM + GA, YM - 0.02f);          // lance 1, oeste (queda para o lance 2)
	DocaRampaBloco(Guias, XM, XM + GL, ZT0, ZT1, YA + GA, YA + GA, YA - 0.02f);          // patamar de cima, oeste
	DocaRampaBloco(Guias, XM + GL, XL, ZT0, ZT0 + GL, YA + GA, YA + GA, YA - 0.02f);     // patamar de cima, sul (escada)
	DocaRampaBloco(Guias, XL - GL, XL, ZV0, ZV1, YM + GA, YM + GA, YM - 0.02f);          // retorno, leste
	DocaRampaBloco(Guias, XO, XL - GL, ZV1 - GL, ZV1, YM + GA, YM + GA, YM - 0.02f);     // retorno, norte
	DocaRampaBloco(Guias, XO, XO + GL, ZV0, ZV1 - GL, YM + GA, YM + GA, YM - 0.02f);     // retorno, oeste
	DocaRampaBloco(Guias, XO, XO + GL, ZT1, ZV0, GA, YM + GA, -0.02f);                   // lance 2, oeste
	M->Procedural(Guias.V, Guias.T, Guias.N, Amarelo, true, false);

	// Faixas antiderrapantes (ranhuras escuras) a cada 40 cm nos dois lances.
	const float Ang = FMath::RadiansToDegrees(FMath::Atan2(YM, DOCA_RAMPA_COMP));
	for (float ZF = ZT1 + DOCA_RAMPA_FAIXA_PASSO * 0.5f; ZF < ZV0; ZF += DOCA_RAMPA_FAIXA_PASSO)
	{
		Solido(Faixa, (XM + XL) * 0.5f, DocaRampaY1(ZF) + Pele + 0.002f, ZF, XL - XM - 2.f * GL, 0.004f, DOCA_RAMPA_FAIXA_LARG, FRotator(-Ang, 0.f, 0.f), false, false);
		Solido(Faixa, (XO + GL + XM) * 0.5f, DocaRampaY2(ZF) + Pele + 0.002f, ZF, XM - XO - GL, 0.004f, DOCA_RAMPA_FAIXA_LARG, FRotator(Ang, 0.f, 0.f), false, false);
	}

	// Piso tatil de alerta antes e depois de cada lance (afastado 32 cm da mudanca de plano).
	const float DT = DOCA_RAMPA_TATIL_AFASTA + DOCA_RAMPA_TATIL * 0.5f;
	DocaRampaTatil(M, Amarelo, XM + GL, XL - GL, ZT1 - DT, YA + Pele);
	DocaRampaTatil(M, Amarelo, XO + GL, XL - GL, ZV0 + DT, YM + Pele);
	DocaRampaTatil(M, Amarelo, XO + GL, XM, ZT1 - DT, 0.024f);

	// Corrimao duplo dos dois lados de cada lance; guarda-corpo de 1,10 m onde ha queda. Volta de fora: lance 1 (leste),
	// retorno e lance 2 (oeste) sem emenda; de dentro: sul e oeste do patamar de cima e oeste do lance 1; lance 2 do
	// lado da parede do lance 1: so corrimao.
	RampaCorrimao({ FVector(XL - 0.05f, YA, ZT1), FVector(XL - 0.05f, YM, ZV0), FVector(XL - 0.05f, YM, ZV1 - 0.05f),
		FVector(XO + 0.05f, YM, ZV1 - 0.05f), FVector(XO + 0.05f, YM, ZV0), FVector(XO + 0.05f, 0.f, ZT1) }, 1.f, true, 0.f, DOCA_RAMPA_PROLONGA);
	RampaCorrimao({ FVector(XL - 0.05f, YA, ZT0 + 0.05f), FVector(XM + 0.05f, YA, ZT0 + 0.05f), FVector(XM + 0.05f, YA, ZT1),
		FVector(XM + 0.05f, YM, ZV0) }, -1.f, true, 0.f, DOCA_RAMPA_PROLONGA);
	RampaCorrimao({ FVector(XM - 0.05f, YM, ZV0), FVector(XM - 0.05f, 0.f, ZT1) }, -1.f, false, DOCA_RAMPA_PROLONGA, DOCA_RAMPA_PROLONGA);

	// Balizador na ponta norte (lado do patio dos caminhoes).
	const float XB = XL + 0.35f, ZB = ZV1 + 0.35f;
	Solido(Amarelo, XB, 0.5f, ZB, 0.2f, 1.0f, 0.2f, FRotator::ZeroRotator, true, true, 1);
	for (const float YF : { 0.55f, 0.85f })
		Solido(Preto, XB, YF, ZB, 0.205f, 0.1f, 0.205f, FRotator::ZeroRotator, false, false, 1);

	// Sinalizacao: placa no guarda-corpo do patamar de cima (le quem chega da plataforma), seta pintada na plataforma
	// apontando a boca da rampa e setas no pe da rampa para as estufas (1 2 3 pelo passeio, 4 5 6 pela rua de servico).
	const float XPlaca = (XM + XL) * 0.5f, ZPlaca = ZT0 + 0.08f, YPlaca = YA + 0.8f;
	Solido(Verde, XPlaca, YPlaca, ZPlaca, 1.0f, 0.34f, 0.02f, FRotator::ZeroRotator, false, false);
	M->Texto(TEXT("RAMPA  7,5%"), AMundoFlor::U(XPlaca, YPlaca + 0.06f, ZPlaca + 0.015f), 0.f, 9.f, FColor::White);
	M->Texto(TEXT("CARRINHOS DE FLORES"), AMundoFlor::U(XPlaca, YPlaca - 0.07f, ZPlaca + 0.015f), 0.f, 5.5f, FColor::White);
	SetaPintada(XL + 1.7f, (ZT0 + ZT1) * 0.5f, -90.f, Amarelo, YA + 0.006f);
	TextoChao(TEXT("RAMPA"), XL + 1.7f, ZT1 + 0.45f, 90.f, 40.f, FColor(242, 194, 0), YA + 0.01f);
	SetaPintada(18.f, -22.4f, -90.f, Branco);
	TextoChao(TEXT("ESTUFAS 1 2 3"), 18.f, -23.45f, 90.f, 32.f, FColor::White);
	SetaPintada((XO + XM) * 0.5f, ZT0 - 0.55f, 180.f, Branco);
	TextoChao(TEXT("ESTUFAS\n4 5 6"), (XO + XM) * 0.5f, ZT1 - 1.4f, 0.f, 26.f, FColor::White);
}

void ADoca::RampaCorrimao(const TArray<FVector>& Pontos, float Lado, bool bGuarda, float ProlongaIni, float ProlongaFim)
{
	const int32 NP = Pontos.Num();
	if (NP < 2 || !M) return;
	UMaterialInterface* Amarelo = M->Cor(TEXT("#f2c200"), 0.55f);
	// Normal para dentro de cada trecho (plano x-z) e, nos vertices, a meia-esquadria (o corrimao afastado faz a quina).
	TArray<FVector2D> Dentro;
	for (int32 i = 0; i + 1 < NP; i++)
	{
		const FVector2D Dir = FVector2D(Pontos[i + 1].X - Pontos[i].X, Pontos[i + 1].Z - Pontos[i].Z).GetSafeNormal();
		Dentro.Add(FVector2D(-Dir.Y, Dir.X) * Lado);
	}
	TArray<FVector> Linha;
	for (int32 i = 0; i < NP; i++)
	{
		const FVector2D& NA = Dentro[FMath::Max(0, i - 1)];
		const FVector2D& NB = Dentro[FMath::Min(i, NP - 2)];
		const FVector2D Meio = (NA + NB).GetSafeNormal();
		const double Cosseno = FMath::Max(0.3, FVector2D::DotProduct(Meio, NB));
		const FVector2D Desvio = Meio * (DOCA_RAMPA_CORR_AFASTA / Cosseno);
		Linha.Add(FVector(Pontos[i].X + Desvio.X, Pontos[i].Y, Pontos[i].Z + Desvio.Y));
	}
	// Prolongamentos retos de 30 cm (sem poste) no comeco e no fim, com a ponta virada para baixo.
	auto Alem = [](const FVector& De, const FVector& Ate, float Metros)
	{
		const FVector2D Sentido = FVector2D(Ate.X - De.X, Ate.Z - De.Z).GetSafeNormal();
		return FVector(Ate.X + Sentido.X * Metros, Ate.Y, Ate.Z + Sentido.Y * Metros);
	};
	if (ProlongaIni > 0.f) Linha.Insert(Alem(Linha[1], Linha[0], ProlongaIni), 0);
	if (ProlongaFim > 0.f) Linha.Add(Alem(Linha[Linha.Num() - 2], Linha.Last(), ProlongaFim));
	auto Cm = [](const FVector& Ponto, float Alt) { return AMundoFlor::U(Ponto.X, Ponto.Y + Alt, Ponto.Z); };
	for (const float AltC : DOCA_RAMPA_CORRIMAO)
	{
		for (int32 i = 0; i + 1 < Linha.Num(); i++) M->Tubo(Cm(Linha[i], AltC), Cm(Linha[i + 1], AltC), DOCA_RAMPA_CORR_R, Amarelo, false);
		M->Tubo(Cm(Linha[0], AltC), Cm(Linha[0], AltC - 0.1f), DOCA_RAMPA_CORR_R, Amarelo, false);
		M->Tubo(Cm(Linha.Last(), AltC), Cm(Linha.Last(), AltC - 0.1f), DOCA_RAMPA_CORR_R, Amarelo, false);
	}
	// Postes com colisao a cada 1,5 m no maximo, suportes curtos ate os corrimaos e, no guarda-corpo, corrimao de cima,
	// travessa e a parede invisivel (o carrinho e o jogador nao passam entre os postes).
	const float AltPoste = bGuarda ? DOCA_RAMPA_GUARDA : DOCA_RAMPA_CORRIMAO[0];
	for (int32 i = 0; i + 1 < NP; i++)
	{
		const FVector& PA = Pontos[i];
		const FVector& PB = Pontos[i + 1];
		const float Comp = static_cast<float>(FVector2D(PB.X - PA.X, PB.Z - PA.Z).Size());
		const int32 NPostes = FMath::Max(1, FMath::CeilToInt(Comp / DOCA_RAMPA_POSTE));
		const FVector2D Suporte = Dentro[i] * DOCA_RAMPA_CORR_AFASTA;
		for (int32 k = (i == 0 ? 0 : 1); k <= NPostes; k++)
		{
			const FVector P = FMath::Lerp(PA, PB, static_cast<float>(k) / NPostes);
			M->Tubo(Cm(P, 0.f), Cm(P, AltPoste), DOCA_RAMPA_POSTE_R, Amarelo, true);
			for (const float AltC : DOCA_RAMPA_CORRIMAO)
				M->Tubo(Cm(P, AltC), Cm(FVector(P.X + Suporte.X, P.Y, P.Z + Suporte.Y), AltC), 0.012f, Amarelo, false);
		}
		if (!bGuarda) continue;
		for (const float AltG : { DOCA_RAMPA_GUARDA, DOCA_RAMPA_TRAVESSA })
			M->Tubo(Cm(PA, AltG), Cm(PB, AltG), DOCA_RAMPA_POSTE_R, Amarelo, false);
		const FVector CA = Cm(PA, 0.f), CB = Cm(PB, 0.f);
		const float MeiaAlt = DOCA_RAMPA_GUARDA * 50.f;
		UBoxComponent* Barreira = NewObject<UBoxComponent>(this);
		Barreira->SetupAttachment(RootComponent);
		Barreira->SetMobility(EComponentMobility::Static);
		Barreira->SetBoxExtent(FVector(FVector::Dist(CA, CB) * 0.5, DOCA_RAMPA_BARREIRA, MeiaAlt));
		Barreira->SetRelativeLocationAndRotation((CA + CB) * 0.5 + FVector(0.f, 0.f, MeiaAlt), (CB - CA).Rotation());
		Barreira->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Barreira->SetCollisionObjectType(ECC_WorldStatic);
		Barreira->SetCollisionResponseToAllChannels(ECR_Ignore);
		Barreira->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Barreira->SetHiddenInGame(true);
		Barreira->RegisterComponent();
		RampaBarreiras.Add(Barreira);
	}
}

void ADoca::Cobertura()
{
	// Telha pre-pintada branca (nao metalica): o metal nao tem difusa e devolvia pouca luz para a plataforma.
	UMaterialInterface* Telha = M->Cor(TEXT("#dfe4e6"), 0.55f, 0.f);
	UMaterialInterface* Aco = M->Cor(TEXT("#4f6d7a"), 0.5f, 0.55f);
	UMaterialInterface* Verde = M->Cor(TEXT("#2f7a3a"), 0.6f);
	UMaterialInterface* Amarelo = M->Cor(TEXT("#f2c200"), 0.55f);
	UMaterialInterface* Preto = M->Cor(TEXT("#1c1c1c"), 0.6f);
	const float ZFr = DOCA_TELHADO_FRENTE_Z, ZFu = DOCA_FUNDO_Z - 0.3f;
	const float YFr = DOCA_TELHADO_Y_FRENTE, YFu = DOCA_TELHADO_Y_FUNDO;
	const float CompTelhado = FMath::Sqrt(FMath::Square(ZFr - ZFu) + FMath::Square(YFr - YFu));
	const float Incl = FMath::RadiansToDegrees(FMath::Atan2(YFr - YFu, ZFr - ZFu));
	const float MeioX = (DOCA_X0 + DOCA_X1) * 0.5f;
	const FRotator GiroTelhado(Incl, 0.f, 0.f);
	const float YMeio = (YFr + YFu) * 0.5f, ZMeio = (ZFr + ZFu) * 0.5f;
	// Telhado de chapa caindo para o fundo, cobrindo a plataforma e a traseira dos caminhoes encostados. Vai em
	// faixas: entre elas ficam as claraboias (buracos de verdade na chapa, para o Lumen deixar o ceu entrar).
	const float CosI = FMath::Cos(FMath::DegreesToRadians(Incl)), SenI = FMath::Sin(FMath::DegreesToRadians(Incl));
	const float CompClaraboia = CompTelhado - 2.f * DOCA_CLARABOIA_MARGEM;
	float XChapa = DOCA_X0 - 0.4f;
	for (const float XC : DOCA_CLARABOIA_X)
	{
		const float XA = XC - DOCA_CLARABOIA_LARG * 0.5f;
		Solido(Telha, (XChapa + XA) * 0.5f, YMeio, ZMeio, XA - XChapa, 0.1f, CompTelhado, GiroTelhado);
		XChapa = XC + DOCA_CLARABOIA_LARG * 0.5f;
		// Chapa cheia no beiral e na cumeeira de cada claraboia.
		for (const float Lado : { -1.f, 1.f })
		{
			const float S = Lado * (CompTelhado - DOCA_CLARABOIA_MARGEM) * 0.5f;
			Solido(Telha, XC, YMeio + S * SenI, ZMeio + S * CosI, DOCA_CLARABOIA_LARG, 0.1f, DOCA_CLARABOIA_MARGEM, GiroTelhado);
		}
	}
	Solido(Telha, (XChapa + DOCA_X1 + 0.4f) * 0.5f, YMeio, ZMeio, DOCA_X1 + 0.4f - XChapa, 0.1f, CompTelhado, GiroTelhado);
	// Claraboia: telha translucida (filme leitoso) no plano da chapa e, logo abaixo, o painel difusor emissivo que
	// acende com a luz do dia. Nenhum dos dois faz sombra nem entra no campo de distancia (o Lumen traca o ceu e o
	// sol pelo buraco; a sombra do sol cai no piso como mancha clara).
	UInstancedStaticMeshComponent* GrupoFilme = M->Grupo(M->MalhaBasica(0), M->Filme(TEXT("#eef3ec"), 0.4f), TEXT("doca-claraboia"), false, false);
	GrupoFilme->SetAffectDistanceFieldLighting(false);
	if (UMaterialInterface* BaseEmissiva = M->MaterialBase(3))
	{
		MatClaraboia = UMaterialInstanceDynamic::Create(BaseEmissiva, this);
		MatClaraboia->SetVectorParameterValue(TEXT("Cor"), AMundoFlor::HexCor(TEXT("#eef5ff")));
		MatClaraboia->SetVectorParameterValue(TEXT("Color"), AMundoFlor::HexCor(TEXT("#eef5ff")));
		MatClaraboia->SetScalarParameterValue(TEXT("Forca"), 0.f);
	}
	UMaterialInterface* MatPainel = MatClaraboia ? static_cast<UMaterialInterface*>(MatClaraboia) : M->Cor(TEXT("#eef5ff"), 0.6f);
	UInstancedStaticMeshComponent* GrupoPainel = M->Grupo(M->MalhaBasica(0), MatPainel, TEXT("doca-claraboia-luz"), false, false);
	GrupoPainel->SetAffectDistanceFieldLighting(false);
	const float Baixo = 0.045f;   // m: o painel fica rente a face de baixo da chapa
	for (const float XC : DOCA_CLARABOIA_X)
	{
		GrupoFilme->AddInstance(FTransform(GiroTelhado, AMundoFlor::U(XC, YMeio, ZMeio), AMundoFlor::UT(DOCA_CLARABOIA_LARG, 0.03f, CompClaraboia)));
		GrupoPainel->AddInstance(FTransform(GiroTelhado, AMundoFlor::U(XC, YMeio - Baixo * CosI, ZMeio + Baixo * SenI),
			AMundoFlor::UT(DOCA_CLARABOIA_LARG - 0.04f, 0.01f, CompClaraboia - 0.04f)));
	}
	for (const float X : { DOCA_X0 + 0.25f, DOCA_MEIO_X, DOCA_X1 - 0.25f })
		Solido(Aco, X, (YFr + YFu) * 0.5f - 0.2f, (ZFr + ZFu) * 0.5f, 0.15f, 0.3f, CompTelhado, FRotator(Incl, 0.f, 0.f));
	// Colunas: duas na frente (nas quinas) e quatro encostadas na parede do fundo.
	const float YTrelica = YFu + (YFr - YFu) * ((DOCA_TRELICA_Z - ZFu) / (ZFr - ZFu)) - 0.12f;
	for (const float X : { DOCA_X0 + 0.25f, DOCA_X1 - 0.25f })
	{
		Solido(Aco, X, (DOCA_ALTURA + YTrelica) * 0.5f, DOCA_TRELICA_Z, 0.25f, YTrelica - DOCA_ALTURA, 0.25f);
		Solido(Amarelo, X, DOCA_ALTURA + 0.5f, DOCA_TRELICA_Z, 0.3f, 1.0f, 0.3f, FRotator::ZeroRotator, false, true);
		for (const float Y : { DOCA_ALTURA + 0.35f, DOCA_ALTURA + 0.75f })
			Solido(Preto, X, Y, DOCA_TRELICA_Z, 0.31f, 0.12f, 0.31f, FRotator::ZeroRotator, false, false);
	}
	for (const float X : { DOCA_X0 + 0.25f, 29.75f, 40.25f, DOCA_X1 - 0.25f })
		Solido(Aco, X, (DOCA_ALTURA + YFu) * 0.5f, DOCA_FUNDO_Z + 0.15f, 0.25f, YFu - DOCA_ALTURA, 0.2f);
	// Trelica da frente (banzos e diagonais em zigue-zague) entre as colunas das quinas.
	const float YBanzo = YTrelica - 0.8f, VaoX = DOCA_X1 - DOCA_X0 - 0.5f;
	Solido(Aco, MeioX, YTrelica, DOCA_TRELICA_Z, VaoX, 0.1f, 0.12f);
	Solido(Aco, MeioX, YBanzo, DOCA_TRELICA_Z, VaoX, 0.1f, 0.12f);
	const int32 Paineis = 12;
	const float PassoX = VaoX / Paineis;
	const float Diag = FMath::Sqrt(PassoX * PassoX + 0.64f);
	const float AngDiag = FMath::RadiansToDegrees(FMath::Atan2(0.8f, PassoX));
	for (int32 i = 0; i < Paineis; i++)
	{
		const float XA = DOCA_X0 + 0.25f + PassoX * i;
		Solido(Aco, XA, (YTrelica + YBanzo) * 0.5f, DOCA_TRELICA_Z, 0.06f, 0.8f, 0.06f, FRotator::ZeroRotator, false, false);
		Solido(Aco, XA + PassoX * 0.5f, (YTrelica + YBanzo) * 0.5f, DOCA_TRELICA_Z, Diag, 0.05f, 0.05f, FRotator(0.f, 0.f, i % 2 == 0 ? AngDiag : -AngDiag), false, false);
	}
	// Platibanda verde com o letreiro e as plaquinhas das baias penduradas.
	const float YPlatibanda = YFr - 0.15f;
	Solido(Verde, MeioX, YPlatibanda, ZFr + 0.05f, DOCA_X1 - DOCA_X0 + 0.8f, 0.9f, 0.1f);
	M->Texto(TEXT("DOCA - ATACADO"), AMundoFlor::U(MeioX, YPlatibanda, ZFr + 0.11f), 0.f, 65.f, FColor::White);
	for (int32 b = 0; b < DOCA_BAIAS; b++)
	{
		const float Bx = DOCA_BAIA_X[b];
		Solido(Amarelo, Bx, YPlatibanda - 0.85f, ZFr + 0.08f, 0.8f, 0.6f, 0.05f, FRotator::ZeroRotator, false, false);
		for (const float Dx : { -0.3f, 0.3f })
			M->Tubo(AMundoFlor::U(Bx + Dx, YPlatibanda - 0.55f, ZFr + 0.08f), AMundoFlor::U(Bx + Dx, YPlatibanda - 0.45f, ZFr + 0.08f), 0.01f, Preto, false);
		M->Texto(FString::Printf(TEXT("%d"), b + 1), AMundoFlor::U(Bx, YPlatibanda - 0.85f, ZFr + 0.115f), 0.f, 45.f, FColor(20, 20, 20));
	}
}

void ADoca::CamaraFria()
{
	UMaterialInterface* Iso = M->Cor(TEXT("#f2f4f5"), 0.5f);
	UMaterialInterface* Inox = M->Cor(TEXT("#c4c9cd"), 0.3f, 0.8f);
	UMaterialInterface* Azul = M->Cor(TEXT("#1565c0"), 0.5f);
	UMaterialInterface* Escuro = M->Cor(TEXT("#2a3036"), 0.6f);
	UMaterialInterface* Tira = M->Filme(TEXT("#cfe6ee"), 0.72f);
	const float Y0 = DOCA_ALTURA, Y1 = 4.0f, YPorta = Y0 + 2.4f;
	const float ZFr = DOCA_CAMARA_Z, ZMeio = (DOCA_FUNDO_Z + DOCA_CAMARA_Z) * 0.5f, Prof = DOCA_CAMARA_Z - DOCA_FUNDO_Z;
	const float XP0 = DOCA_MEIO_X - DOCA_CAMARA_PORTA * 0.5f, XP1 = DOCA_MEIO_X + DOCA_CAMARA_PORTA * 0.5f;
	// Caixa de isopainel encostada no fundo, porta com cortina de tiras de PVC (a paleteira entra por ela).
	Solido(Iso, DOCA_CAMARA_X0 + 0.05f, (Y0 + Y1) * 0.5f, ZMeio, 0.1f, Y1 - Y0, Prof);
	Solido(Iso, DOCA_CAMARA_X1 - 0.05f, (Y0 + Y1) * 0.5f, ZMeio, 0.1f, Y1 - Y0, Prof);
	Solido(Iso, DOCA_MEIO_X, Y1 + 0.05f, ZMeio, DOCA_CAMARA_X1 - DOCA_CAMARA_X0, 0.1f, Prof);
	Solido(Iso, (DOCA_CAMARA_X0 + XP0) * 0.5f, (Y0 + Y1) * 0.5f, ZFr - 0.05f, XP0 - DOCA_CAMARA_X0, Y1 - Y0, 0.1f);
	Solido(Iso, (XP1 + DOCA_CAMARA_X1) * 0.5f, (Y0 + Y1) * 0.5f, ZFr - 0.05f, DOCA_CAMARA_X1 - XP1, Y1 - Y0, 0.1f);
	M->Caixa(DOCA_MEIO_X, (YPorta + Y1) * 0.5f, ZFr - 0.05f, DOCA_CAMARA_PORTA, Y1 - YPorta, 0.1f, Iso,
		TEXT("Camara fria a 4 C: os vasos prontos esperam aqui o caminhao do atacado"));
	for (const float X : { XP0, XP1 })
		Solido(Inox, X, (Y0 + YPorta) * 0.5f, ZFr + 0.01f, 0.08f, YPorta - Y0, 0.06f, FRotator::ZeroRotator, false, false);
	Solido(Inox, DOCA_MEIO_X, YPorta, ZFr + 0.01f, DOCA_CAMARA_PORTA + 0.08f, 0.08f, 0.06f, FRotator::ZeroRotator, false, false);
	Solido(Escuro, DOCA_MEIO_X, (Y0 + YPorta) * 0.5f, DOCA_FUNDO_Z + 0.02f, DOCA_CAMARA_X1 - DOCA_CAMARA_X0 - 0.2f, YPorta - Y0, 0.02f, FRotator::ZeroRotator, false, false);
	const int32 Tiras = 8;
	for (int32 i = 0; i < Tiras; i++)
		Solido(Tira, XP0 + DOCA_CAMARA_PORTA * (i + 0.5f) / Tiras, (Y0 + YPorta) * 0.5f, ZFr - 0.02f, DOCA_CAMARA_PORTA / Tiras - 0.01f, YPorta - Y0 - 0.05f, 0.01f, FRotator::ZeroRotator, false, false);
	// Placa, termometro e o condensador no teto.
	Solido(Azul, DOCA_MEIO_X, Y1 - 0.2f, ZFr + 0.01f, 1.5f, 0.3f, 0.03f, FRotator::ZeroRotator, false, false);
	M->Texto(TEXT("CAMARA FRIA"), AMundoFlor::U(DOCA_MEIO_X, Y1 - 0.2f, ZFr + 0.035f), 0.f, 18.f, FColor::White);
	Solido(Escuro, XP1 + 0.4f, YPorta - 0.5f, ZFr + 0.02f, 0.3f, 0.16f, 0.04f, FRotator::ZeroRotator, false, false);
	M->Texto(TEXT("4.0 C"), AMundoFlor::U(XP1 + 0.4f, YPorta - 0.5f, ZFr + 0.045f), 0.f, 9.f, FColor(80, 255, 120));
	Solido(Inox, DOCA_MEIO_X, Y1 + 0.45f, ZMeio - 0.2f, 1.4f, 0.7f, 0.9f);
	Solido(Escuro, DOCA_MEIO_X, Y1 + 0.81f, ZMeio - 0.2f, 0.7f, 0.02f, 0.7f, FRotator::ZeroRotator, false, false, 1);
}

void ADoca::BaiasDeCarga()
{
	UMaterialInterface* Chapa = M->Cor(TEXT("#5b6168"), 0.45f, 0.75f);
	UMaterialInterface* Amarelo = M->Cor(TEXT("#f2c200"), 0.55f);
	UMaterialInterface* Preto = M->Cor(TEXT("#1c1c1c"), 0.6f);
	UMaterialInterface* Borracha = M->Cor(TEXT("#111111"), 0.95f);
	UMaterialInterface* Aco = M->Cor(TEXT("#6c7680"), 0.5f, 0.6f);
	const float ZNivel = DOCA_FACE_Z - DOCA_NIVELADORA_COMP;
	for (int32 b = 0; b < DOCA_BAIAS; b++)
	{
		const float Bx = DOCA_BAIA_X[b];
		const float Fora = b == 0 ? -1.f : 1.f;   // lado de fora da baia (semaforo e calco); a luz fica do lado de dentro

		// Niveladora: chapa com dobradica atras e labio articulado que apoia no piso do bau.
		M->Piso(Bx - DOCA_NIVELADORA_LARG * 0.5f - 0.06f, (ZNivel + DOCA_FACE_Z) * 0.5f, 0.06f, DOCA_NIVELADORA_COMP, Amarelo, DOCA_ALTURA + 0.004f);
		M->Piso(Bx + DOCA_NIVELADORA_LARG * 0.5f + 0.06f, (ZNivel + DOCA_FACE_Z) * 0.5f, 0.06f, DOCA_NIVELADORA_COMP, Amarelo, DOCA_ALTURA + 0.004f);
		M->Piso(Bx, ZNivel - 0.03f, DOCA_NIVELADORA_LARG + 0.18f, 0.06f, Amarelo, DOCA_ALTURA + 0.004f);
		USceneComponent* Dobradica = Pivo(nullptr, AMundoFlor::U(Bx, DOCA_ALTURA + 0.012f, ZNivel));
		UStaticMeshComponent* Chapao = Peca(Dobradica, 0, Chapa, FVector(DOCA_NIVELADORA_COMP * 50.f, 0.f, -4.f), FVector(DOCA_NIVELADORA_COMP, DOCA_NIVELADORA_LARG, 0.08f), FRotator::ZeroRotator, true);
		USceneComponent* Labio = Pivo(Dobradica, FVector(DOCA_NIVELADORA_COMP * 100.f, 0.f, 0.f), FRotator(-90.f, 0.f, 0.f));
		Peca(Labio, 0, Chapa, FVector(DOCA_LABIO * 50.f, 0.f, 2.f), FVector(DOCA_LABIO, DOCA_NIVELADORA_LARG - 0.04f, 0.04f));
		Niveladoras.Add(Dobradica);
		Labios.Add(Labio);
		AlvosBaia.Add(Chapao);
		AlvosBaiaIndice.Add(b);

		// Para-choques de borracha (o caminhao encosta neles) e guias de roda zebradas no chao.
		for (const float Lado : { -1.f, 1.f })
		{
			Solido(Borracha, Bx + Lado * 0.95f, 0.88f, DOCA_FACE_Z + 0.06f, 0.25f, 0.4f, 0.12f);
			for (int32 k = 0; k < 4; k++)
				Solido(k % 2 == 0 ? Amarelo : Preto, Bx + Lado * 1.62f, 0.09f, DOCA_FACE_Z + 0.5f + k, 0.12f, 0.18f, 1.f);
		}

		// Semaforo da baia (vermelho: encostado/carregando, nao sair; verde: livre ou pode sair).
		const float XS = Bx + Fora * 1.9f;
		Solido(Aco, XS, (DOCA_ALTURA + 2.95f) * 0.5f, DOCA_FACE_Z - 0.25f, 0.08f, 2.95f - DOCA_ALTURA, 0.08f);
		UStaticMeshComponent* Caixinha = Peca(nullptr, 0, Preto, AMundoFlor::U(XS, 2.75f, DOCA_FACE_Z - 0.12f), AMundoFlor::UT(0.3f, 0.62f, 0.16f), FRotator::ZeroRotator, true);
		AlvosBaia.Add(Caixinha);
		AlvosBaiaIndice.Add(b);
		Semaforos.Add(Peca(nullptr, 2, MatVermelhoApagado, AMundoFlor::U(XS, 2.9f, DOCA_FACE_Z - 0.03f), FVector(0.08f, 0.16f, 0.16f)));
		Semaforos.Add(Peca(nullptr, 2, MatVerdeApagado, AMundoFlor::U(XS, 2.6f, DOCA_FACE_Z - 0.03f), FVector(0.08f, 0.16f, 0.16f)));

		// Calco de roda: pendurado na face da plataforma; vai para a roda traseira quando o caminhao encosta.
		Calcos.Add(Peca(nullptr, 0, Amarelo, AMundoFlor::U(Bx + Fora * 1.45f, 0.55f, DOCA_FACE_Z + 0.1f), AMundoFlor::UT(0.2f, 0.18f, 0.28f)));

		// Luz de doca LED em braco articulado preso no poste do semaforo (abaixo dele). Recolhida, o braco fica
		// ao longo da face para fora da baia; com o caminhao encostado ele gira por tras do poste, o antebraco dobra
		// e a lampada para ao lado da porta do bau (fora da passagem da paleteira), mirando o fundo da carga.
		Peca(nullptr, 0, Aco, AMundoFlor::U(XS, DOCA_BRACO_Y, DOCA_FACE_Z - 0.25f), AMundoFlor::UT(0.14f, 0.12f, 0.14f));
		USceneComponent* Ombro = Pivo(nullptr, AMundoFlor::U(XS, DOCA_BRACO_Y, DOCA_FACE_Z - 0.25f));
		Peca(Ombro, 0, Amarelo, FVector(DOCA_BRACO_L1 * 50.f, 0.f, 0.f), FVector(DOCA_BRACO_L1, 0.05f, 0.05f));
		USceneComponent* Cotovelo = Pivo(Ombro, FVector(DOCA_BRACO_L1 * 100.f, 0.f, 0.f));
		Peca(Cotovelo, 1, Aco, FVector::ZeroVector, FVector(0.07f, 0.07f, 0.08f));
		Peca(Cotovelo, 0, Amarelo, FVector(DOCA_BRACO_L2 * 50.f, 0.f, 0.f), FVector(DOCA_BRACO_L2, 0.04f, 0.04f));
		USceneComponent* CabecaLuz = Pivo(Cotovelo, FVector(DOCA_BRACO_L2 * 100.f, 0.f, 0.f));
		// Lampada: corpo cilindrico deitado no X local (para onde a luz aponta) e lente na frente.
		Peca(CabecaLuz, 1, Aco, FVector(-4.f, 0.f, 0.f), FVector(0.22f, 0.22f, 0.18f), FRotator(-90.f, 0.f, 0.f));
		LentesDoca.Add(Peca(CabecaLuz, 1, MatLedApagado, FVector(5.5f, 0.f, 0.f), FVector(0.19f, 0.19f, 0.01f), FRotator(-90.f, 0.f, 0.f)));
		LuzesDoca.Add(NovoSpot(CabecaLuz, FVector(7.f, 0.f, 0.f), FRotator::ZeroRotator, DOCA_LUZDOCA_LM_REAL * DOCA_LUX_JOGO,
			DOCA_LUZDOCA_CONE_INT, DOCA_LUZDOCA_CONE_EXT, DOCA_LUZDOCA_RAIO, FLinearColor(1.f, 0.95f, 0.9f), true));
		Ombros.Add(Ombro);
		Cotovelos.Add(Cotovelo);
		Cabecas.Add(CabecaLuz);
	}
}

void ADoca::PosicionarBraco(int32 Baia, float Alfa)
{
	if (!Ombros.IsValidIndex(Baia) || !Cotovelos.IsValidIndex(Baia) || !Cabecas.IsValidIndex(Baia)) return;
	if (!Ombros[Baia] || !Cotovelos[Baia] || !Cabecas[Baia]) return;
	const float Fora = Baia == 0 ? -1.f : 1.f;
	const float Suave = Alfa * Alfa * (3.f - 2.f * Alfa);
	// Yaw 90 = +x da Unity. O braco passa por tras do poste (yaw 180, lado da plataforma), nunca pelo patio.
	const float YawRecolhido = Fora > 0.f ? 90.f : 270.f;
	const float YawAberto = Fora > 0.f ? 270.f : 90.f;
	Ombros[Baia]->SetRelativeRotation(FRotator(0.f, FMath::Lerp(YawRecolhido, YawAberto, Suave), 0.f));
	Cotovelos[Baia]->SetRelativeRotation(FRotator(0.f, Fora * DOCA_BRACO_COTOVELO * Suave, 0.f));
	// A lampada recolhida aponta para baixo; aberta, mira o fundo do bau encostado.
	const FVector PosLampada = Cabecas[Baia]->GetComponentLocation();
	const FVector Alvo = GetActorTransform().TransformPosition(AMundoFlor::U(DOCA_BAIA_X[Baia], DOCA_LUZDOCA_MIRA_Y, DOCA_FACE_Z + DOCA_LUZDOCA_MIRA_Z));
	const FQuat Fechada = FRotator(-85.f, Cotovelos[Baia]->GetComponentRotation().Yaw, 0.f).Quaternion();
	const FQuat Aberta = (Alvo - PosLampada).Rotation().Quaternion();
	Cabecas[Baia]->SetWorldRotation(FQuat::Slerp(Fechada, Aberta, Suave));
}

void ADoca::Sinalizacao()
{
	UMaterialInterface* Aco = M->Cor(TEXT("#6c7680"), 0.5f, 0.6f);
	UMaterialInterface* Verde = M->Cor(TEXT("#2f7a3a"), 0.6f);
	UMaterialInterface* Vermelho = M->Cor(TEXT("#c8161d"), 0.5f);
	UMaterialInterface* Branco = M->Cor(TEXT("#f6f6f6"), 0.5f);
	// Entrada (virada para a rua): ao lado da estrada de cascalho, fora do giro do caminhao.
	const float XE = 21.8f, ZE = 11.5f;
	M->Tubo(AMundoFlor::U(XE, 0.f, ZE), AMundoFlor::U(XE, 2.5f, ZE), 0.04f, Aco, true);
	Solido(Verde, XE, 2.15f, ZE + 0.03f, 1.9f, 0.7f, 0.04f);
	M->Texto(TEXT("DOCA - ATACADO\nENTRADA DE CAMINHOES"), AMundoFlor::U(XE, 2.15f, ZE + 0.06f), 0.f, 13.f, FColor::White);
	// PARE na saida (para quem vai para a rua) e velocidade maxima no patio (para quem desce o cascalho).
	const float XP = 46.4f, ZPl = 13.6f;
	M->Tubo(AMundoFlor::U(XP, 0.f, ZPl), AMundoFlor::U(XP, 2.0f, ZPl), 0.035f, Aco, true);
	for (const float Giro : { 0.f, 45.f })
		Solido(Vermelho, XP, 2.0f, ZPl - 0.03f, 0.6f, 0.6f, 0.03f, FRotator(0.f, 0.f, Giro), false, false);
	M->Texto(TEXT("PARE"), AMundoFlor::U(XP, 2.0f, ZPl - 0.06f), 180.f, 17.f, FColor::White);
	const float XV = 20.9f, ZV = 6.f;
	M->Tubo(AMundoFlor::U(XV, 0.f, ZV), AMundoFlor::U(XV, 2.1f, ZV), 0.035f, Aco, true);
	Solido(Vermelho, XV, 2.1f, ZV + 0.03f, 0.62f, 0.03f, 0.62f, FRotator(90.f, 0.f, 0.f), false, false, 1);
	Solido(Branco, XV, 2.1f, ZV + 0.05f, 0.48f, 0.03f, 0.48f, FRotator(90.f, 0.f, 0.f), false, false, 1);
	M->Texto(TEXT("10"), AMundoFlor::U(XV, 2.13f, ZV + 0.07f), 0.f, 20.f, FColor(20, 20, 20));
	M->Texto(TEXT("km/h"), AMundoFlor::U(XV, 1.98f, ZV + 0.07f), 0.f, 6.f, FColor(20, 20, 20));
}

USpotLightComponent* ADoca::NovoSpot(USceneComponent* Pai, const FVector& PosCm, const FRotator& Giro, float LumensJogo, float ConeInt, float ConeExt, float RaioCm, const FLinearColor& CorLuz, bool bSombra)
{
	// Intensidade em lumens: num spot a Unreal espalha o fluxo so dentro do cone externo (2 pi (1 - cos)), entao
	// o mesmo fluxo de catalogo da a iluminancia certa no chao. Nasce apagada (AtualizarNoite/AtualizarBaias acendem).
	USpotLightComponent* L = NewObject<USpotLightComponent>(this);
	L->SetMobility(EComponentMobility::Movable);
	L->SetupAttachment(Pai ? Pai : RootComponent.Get());
	L->SetRelativeLocationAndRotation(PosCm, Giro);
	L->SetIntensityUnits(ELightUnits::Lumens);
	L->SetIntensity(LumensJogo);
	L->SetAttenuationRadius(RaioCm);
	L->SetInnerConeAngle(ConeInt);
	L->SetOuterConeAngle(ConeExt);
	L->SetSourceRadius(10.f);
	L->SetLightColor(CorLuz);
	L->SetCastShadows(bSombra);
	L->SetVisibility(false);
	L->RegisterComponent();
	return L;
}

void ADoca::Iluminacao()
{
	UMaterialInterface* Aco = M->Cor(TEXT("#6c7680"), 0.5f, 0.6f);
	UMaterialInterface* Carcaca = M->Cor(TEXT("#3c4147"), 0.45f, 0.6f);
	UMaterialInterface* Concreto = M->Cor(TEXT("#bdb6aa"), 0.9f);

	// High bays LED sob o telhado: carcaca redonda (dissipador), lente emissiva e uma luz real apontando para baixo,
	// sem sombra. Ficam acesas no expediente; de madrugada so a fileira da frente (vigia).
	const FLinearColor Cor4500K(1.f, 0.92f, 0.84f);
	for (int32 f = 0; f < DOCA_HB_FILAS; f++)
		for (const float XL : DOCA_HB_X)
		{
			const float ZL = DOCA_HB_Z[f];
			M->Tubo(AMundoFlor::U(XL, DOCA_HB_Y + 0.12f, ZL), AMundoFlor::U(XL, DocaYTelhado(ZL), ZL), 0.012f, Aco, false);
			Solido(Carcaca, XL, DOCA_HB_Y + 0.07f, ZL, 0.42f, 0.12f, 0.42f, FRotator::ZeroRotator, false, false, 1);
			Solido(Carcaca, XL, DOCA_HB_Y + 0.17f, ZL, 0.16f, 0.08f, 0.16f, FRotator::ZeroRotator, false, false, 1);
			LentesGalpao.Add(Peca(nullptr, 1, MatLedApagado, AMundoFlor::U(XL, DOCA_HB_Y, ZL), FVector(0.36f, 0.36f, 0.02f)));
			GalpaoVigia.Add(f == 0);
			USpotLightComponent* Luz = NovoSpot(nullptr, AMundoFlor::U(XL, DOCA_HB_Y - 0.03f, ZL), FRotator(-90.f, 0.f, 0.f), DOCA_HB_LM_REAL * DOCA_LUX_JOGO,
				DOCA_HB_CONE_INT, DOCA_HB_CONE_EXT, DOCA_HB_RAIO, Cor4500K, false);
			LuzesGalpao.Add(Luz);
		}

	// Faixa de LED na face da plataforma (perfil de aluminio abaixo dos para-choques): marca a borda para quem da re
	// a noite. So emissiva: quem ilumina o patio sao os postes.
	const float MeioX = (DOCA_X0 + DOCA_X1) * 0.5f, LargFaixa = DOCA_X1 - DOCA_X0 - 0.4f;
	Solido(Aco, MeioX, DOCA_FAIXA_Y, DOCA_FACE_Z + 0.015f, LargFaixa + 0.04f, 0.06f, 0.03f, FRotator::ZeroRotator, false, false);
	FaixaFace = Peca(nullptr, 0, MatFaixaApagada, AMundoFlor::U(MeioX, DOCA_FAIXA_Y, DOCA_FACE_Z + 0.032f), AMundoFlor::UT(LargFaixa, 0.025f, 0.006f));

	// Postes do patio (8 m) com projetores LED mirando o patio: so a noite, sem sombra. O primeiro e o poste antigo
	// perto da cerca; o segundo cobre a saida; o terceiro, do lado do cascalho, cobre o recuo das baias.
	struct FDocaPoste { float X, Z, Lado, AlvoX, AlvoZ; };
	// O terceiro estava em (20,7; -14), onde agora fica o patamar de retorno da rampa: foi 3,6 m para o norte.
	const FDocaPoste Postes[] = { { 47.3f, -12.f, -1.f, 37.f, -6.f }, { 47.3f, 4.f, -1.f, 36.f, 8.f }, { 21.2f, -10.4f, 1.f, 30.f, -6.f } };
	const FLinearColor Cor4000K(1.f, 0.88f, 0.76f);
	for (const FDocaPoste& P : Postes)
	{
		Solido(Concreto, P.X, 0.15f, P.Z, 0.45f, 0.3f, 0.45f);
		M->Tubo(AMundoFlor::U(P.X, 0.f, P.Z), AMundoFlor::U(P.X, DOCA_POSTE_ALT, P.Z), 0.09f, Aco, true);
		M->Tubo(AMundoFlor::U(P.X, DOCA_POSTE_ALT - 0.1f, P.Z), AMundoFlor::U(P.X + P.Lado * 0.7f, DOCA_POSTE_ALT - 0.1f, P.Z), 0.04f, Aco, false);
		const FVector Cabeca = AMundoFlor::U(P.X + P.Lado * 0.75f, DOCA_POSTE_ALT - 0.3f, P.Z);
		const FRotator Mira = (AMundoFlor::U(P.AlvoX, 0.f, P.AlvoZ) - Cabeca).Rotation();
		const FVector Frente = Mira.Vector();
		Peca(nullptr, 0, Carcaca, Cabeca, FVector(0.14f, 0.62f, 0.46f), Mira);
		Luminarias.Add(Peca(nullptr, 0, MatLampadaApagada, Cabeca + Frente * 7.5f, FVector(0.01f, 0.56f, 0.4f), Mira));
		LuzesNoite.Add(NovoSpot(nullptr, Cabeca + Frente * 10.f, Mira, DOCA_PROJ_LM_REAL * DOCA_LUX_JOGO,
			DOCA_PROJ_CONE_INT, DOCA_PROJ_CONE_EXT, DOCA_PROJ_RAIO, Cor4000K, false));
	}
}

void ADoca::PosProcesso()
{
	// Volume de pos-processo so na doca coberta (plataforma + telhado), com borda de transicao. Quem esta fora
	// (patio, rua, loja) continua com o pos-processo do mundo; quem entra ganha 0,7 stop de abertura e a exposicao
	// local comprime o patio ao sol visto de dentro, para ele nao estourar.
	const float ZBeiral = DOCA_FUNDO_Z - 0.3f;
	const float AltVolume = DOCA_TELHADO_Y_FRENTE + 0.4f;
	VolumeDoca = NewObject<UBoxComponent>(this);
	VolumeDoca->SetupAttachment(RootComponent);
	VolumeDoca->SetRelativeLocation(AMundoFlor::U((DOCA_X0 + DOCA_X1) * 0.5f, AltVolume * 0.5f, (DOCA_TELHADO_FRENTE_Z + ZBeiral) * 0.5f));
	VolumeDoca->SetBoxExtent(AMundoFlor::UT(DOCA_X1 - DOCA_X0 + 1.f, AltVolume, DOCA_TELHADO_FRENTE_Z - ZBeiral) * 50.f, false);
	VolumeDoca->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VolumeDoca->SetGenerateOverlapEvents(false);
	VolumeDoca->SetCanEverAffectNavigation(false);
	VolumeDoca->SetHiddenInGame(true);
	VolumeDoca->RegisterComponent();

	PosDoca = NewObject<UPostProcessComponent>(this);
	PosDoca->SetupAttachment(VolumeDoca);
	PosDoca->bEnabled = true;
	PosDoca->bUnbound = false;          // usa a caixa pai como volume
	PosDoca->BlendRadius = DOCA_PP_BLEND;
	PosDoca->BlendWeight = 1.f;
	PosDoca->Priority = DOCA_PP_PRIORIDADE;
	FPostProcessSettings& Ajustes = PosDoca->Settings;
	Ajustes.bOverride_AutoExposureMinBrightness = true;
	Ajustes.AutoExposureMinBrightness = DOCA_PP_EV_MIN;
	Ajustes.bOverride_LocalExposureShadowContrastScale = true;
	Ajustes.LocalExposureShadowContrastScale = DOCA_PP_CONTRASTE_SOMBRA;
	Ajustes.bOverride_LocalExposureHighlightContrastScale = true;
	Ajustes.LocalExposureHighlightContrastScale = DOCA_PP_CONTRASTE_LUZ;
	PosDoca->RegisterComponent();
}

void ADoca::Expositor()
{
	// Os racks de enfeite (vasos de mentira que apareciam conforme os prontos da estufa) sairam: os carrinhos de flores
	// agora sao de verdade (Carrinho.cpp, agente LOGISTICA) e nascem nestas marcas. Carrinho deixado na plataforma =
	// vasos para o atacado (o caminhao leva esses primeiro). ExpoVasos fica vazio (AtualizarExpositor nao faz nada).
	UMaterialInterface* Amarelo = M->Cor(TEXT("#f2c200"), 0.6f);
	const float YMarca = DOCA_ALTURA + 0.004f, Linha = 0.05f;
	const float MeiaC = CarrinhoPlanta::Comprimento * 0.5f + 0.1f, MeiaL = CarrinhoPlanta::Largura * 0.5f + 0.08f;
	const float Z = CarrinhoPlanta::PlataformaZ;
	for (const float X : CarrinhoPlanta::PlataformaX)
		for (const float Lado : { -1.f, 1.f })
		{
			M->Piso(X + Lado * MeiaL, Z, Linha, 2.f * MeiaC, Amarelo, YMarca);
			M->Piso(X, Z + Lado * MeiaC, 2.f * MeiaL + Linha, Linha, Amarelo, YMarca);
		}
	const float XOeste = (CarrinhoPlanta::PlataformaX[0] + CarrinhoPlanta::PlataformaX[2]) * 0.5f;
	const float XLeste = (CarrinhoPlanta::PlataformaX[3] + CarrinhoPlanta::PlataformaX[5]) * 0.5f;
	for (const float XT : { XOeste, XLeste })
		TextoChao(TEXT("ATACADO"), XT, Z + MeiaC + 0.35f, 0.f, 34.f, FColor(242, 194, 0), DOCA_ALTURA + 0.01f);
}

void ADoca::CriarPaleteira()
{
	// Paleteira eletrica com plataforma para o operador em pe (frente = garfos em +X).
	UMaterialInterface* Laranja = M->Cor(TEXT("#f08a12"), 0.45f, 0.1f);
	UMaterialInterface* Preto = M->Cor(TEXT("#1e1f21"), 0.6f);
	UMaterialInterface* Cinza = M->Cor(TEXT("#5a5e63"), 0.6f, 0.3f);
	UMaterialInterface* Aco = M->Cor(TEXT("#8a9096"), 0.4f, 0.7f);
	UMaterialInterface* Borracha = M->Cor(TEXT("#151515"), 0.95f);
	const FRotator Deitada(0.f, 0.f, 90.f);
	Paleteira = Pivo(nullptr, FVector::ZeroVector);
	Peca(Paleteira, 0, Laranja, FVector(15.f, 0.f, 50.f), FVector(0.5f, 0.74f, 0.84f));
	Peca(Paleteira, 0, Preto, FVector(15.f, 0.f, 93.f), FVector(0.52f, 0.76f, 0.04f));
	Peca(Paleteira, 0, Cinza, FVector(-38.f, 0.f, 10.f), FVector(0.55f, 0.72f, 0.08f));
	for (const float Lado : { -1.f, 1.f })
		Peca(Paleteira, 0, Preto, FVector(-50.f, Lado * 35.f, 62.f), FVector(0.04f, 0.04f, 1.f));
	Peca(Paleteira, 0, Preto, FVector(-50.f, 0.f, 110.f), FVector(0.04f, 0.74f, 0.04f));
	const FVector TimaoA(22.f, 0.f, 95.f), TimaoB(-6.f, 0.f, 120.f);
	const FVector Timao = TimaoB - TimaoA;
	Peca(Paleteira, 1, Preto, (TimaoA + TimaoB) * 0.5f, FVector(0.05f, 0.05f, Timao.Size() / 100.f), FRotationMatrix::MakeFromZ(Timao.GetSafeNormal()).Rotator());
	Peca(Paleteira, 0, Preto, FVector(-8.f, 0.f, 121.f), FVector(0.08f, 0.42f, 0.05f));
	Peca(Paleteira, 1, Borracha, FVector(15.f, 0.f, 11.f), FVector(0.22f, 0.22f, 0.09f), Deitada);
	Peca(Paleteira, 1, Preto, FVector(30.f, 30.f, 106.f), FVector(0.03f, 0.03f, 0.2f));
	Giroflex = Peca(Paleteira, 2, MatGiroApagado, FVector(30.f, 30.f, 118.f), FVector(0.09f, 0.09f, 0.11f));
	Garfos = Pivo(Paleteira, FVector::ZeroVector);
	Peca(Garfos, 0, Aco, FVector(42.f, 0.f, 45.f), FVector(0.06f, 0.7f, 0.7f));
	for (const float Lado : { -1.f, 1.f })
	{
		Peca(Garfos, 0, Aco, FVector(102.5f, Lado * 20.f, 4.f), FVector(1.15f, 0.17f, 0.06f));
		Peca(Garfos, 1, Borracha, FVector(150.f, Lado * 20.f, 3.5f), FVector(0.07f, 0.07f, 0.12f), Deitada);
	}
	// Rack que vai nos garfos: armacao fixa, vasos trocados a cada viagem.
	RackMovel = Pivo(Garfos, FVector(DOCA_RACK_DIST * 100.f, 0.f, 7.f));
	for (int32 i = 0; i < 2; i++)
	{
		UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
		G->SetMobility(EComponentMobility::Movable);
		G->SetupAttachment(RackMovel);
		G->SetStaticMesh(M->MalhaBasica(0));
		G->SetMaterial(0, i == 0 ? M->Cor(TEXT("#9aa1a6"), 0.45f, 0.7f) : Borracha);
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->SetCastShadow(false);
		G->RegisterComponent();
		(i == 0 ? RackMovelMetal : RackMovelPreto) = G;
	}
	DocaArmacaoRack(RackMovelMetal, RackMovelPreto, FTransform::Identity);
	RackMovel->SetVisibility(false, true);
	SomPaleteira = DocaSom(this, Paleteira, M, TEXT("empilhadeira"), FVector(0.f, 0.f, 60.f), 0.45f, 1800.f);

	// Operador (funcionario da floricultura) em pe na plataforma.
	FActorSpawnParameters P;
	P.Owner = this;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Operador = GetWorld()->SpawnActor<ACliente>(ACliente::StaticClass(), FTransform::Identity, P);
	if (Operador)
	{
		Operador->Montar(M, 4242, true);
		Operador->AttachToComponent(Paleteira, FAttachmentTransformRules::KeepRelativeTransform);
		Operador->SetActorRelativeLocation(FVector(-36.f, 0.f, 14.f));
		Operador->SetActorRelativeRotation(FRotator::ZeroRotator);
	}
	Pal.Pos = FVector2f(DOCA_MEIO_X, DOCA_PAL_CASA_Z);
	Pal.Frente = FVector2f(0.f, -1.f);
	for (FDocaRota& R : Pal.Etapas) R.Trechos.Reserve(4);
	PousarPaleteira();
}

void ADoca::CriarFrota()
{
	// Dois de cada tipo, cada um de uma transportadora; ficam escondidos ate serem chamados.
	FActorSpawnParameters P;
	P.Owner = this;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 t = 0; t < DOCA_N_TIPOS; t++)
		for (int32 k = 0; k < 2; k++)
		{
			ACaminhao* C = GetWorld()->SpawnActor<ACaminhao>(ACaminhao::StaticClass(), FTransform(FVector(0.f, 0.f, DOCA_OCULTO_CM)), P);
			if (!C) continue;
			C->Montar(M, t, t * 2 + k, 1000 + t * 17 + k * 5);
			C->Ativar(false);
			Frota.Add(C);
		}
}

void ADoca::CriarRotas()
{
	// Caminhos de cada tipo para cada baia (metros). Mao unica: rua -> cascalho -> patio -> re na baia;
	// saida pela lateral do patio -> PARE -> rua. As curvas cabem no patio e nao passam nos postes nem nas placas.
	Rotas.SetNum(DOCA_N_TIPOS * DOCA_BAIAS * DOCA_PERNAS);
	const FVector2f Leste(1.f, 0.f), Norte(0.f, 1.f), Sul(0.f, -1.f);
	const float XC = DOCA_CASCALHO_X, XS = DOCA_SAIDA_X, ZF = DOCA_PATIO_FAIXA_Z, ZSai = DOCA_PATIO_SAI_Z;
	const float RaioRua = 7.f, RaioPatio = 6.f, RaioSaida = 5.5f, RaioRuaSaida = 8.5f, ZViraRua = 13.5f;
	for (int32 t = 0; t < DOCA_N_TIPOS; t++)
		for (int32 b = 0; b < DOCA_BAIAS; b++)
		{
			const FDocaTipo& T = DOCA_TIPOS[t];
			const float Bx = DOCA_BAIA_X[b];
			const float ZEncosto = DOCA_ENCOSTO_Z + T.Tras;
			const float ZPortas = ZEncosto + DOCA_FOLGA_PORTAS;
			const float ZPare = FMath::Min(DOCA_PARE_Z - T.Frente, ZViraRua - 0.5f);
			const float ZVira = ZF + RaioPatio;

			FDocaRota& RRua = Rota(t, b, DOCA_P_RUA);
			RRua.Limpar(false);
			RRua.Reta(FVector2f(DOCA_SURGE_X, DOCA_RUA_Z), FVector2f(-50.f, DOCA_RUA_Z), DOCA_VEL_RUA, 0);
			RRua.Reta(FVector2f(-50.f, DOCA_RUA_Z), FVector2f(XC - RaioRua, DOCA_RUA_Z), DOCA_VEL_RUA, 1);

			FDocaRota& REntrada = Rota(t, b, DOCA_P_ENTRADA);
			REntrada.Limpar(false);
			REntrada.Curva(FVector2f(XC - RaioRua, DOCA_RUA_Z), Leste, FVector2f(XC, DOCA_RUA_Z - RaioRua), Sul, DOCA_VEL_CURVA, 1);
			REntrada.Reta(FVector2f(XC, DOCA_RUA_Z - RaioRua), FVector2f(XC, ZVira), DOCA_VEL_PATIO, -1);
			REntrada.Curva(FVector2f(XC, ZVira), Sul, FVector2f(XC + RaioPatio, ZF), Leste, DOCA_VEL_CURVA, -1);
			if (Bx - RaioPatio > XC + RaioPatio + 0.05f)
				REntrada.Reta(FVector2f(XC + RaioPatio, ZF), FVector2f(Bx - RaioPatio, ZF), DOCA_VEL_PATIO, -1);
			REntrada.Curva(FVector2f(Bx - RaioPatio, ZF), Leste, FVector2f(Bx, ZF + RaioPatio), Norte, DOCA_VEL_CURVA * 0.85f, -1);

			FDocaRota& RRe = Rota(t, b, DOCA_P_RE);
			RRe.Limpar(true);
			RRe.Reta(FVector2f(Bx, ZF + RaioPatio), FVector2f(Bx, ZPortas), DOCA_VEL_RE, 2);
			FDocaRota& REncosto = Rota(t, b, DOCA_P_ENCOSTO);
			REncosto.Limpar(true);
			REncosto.Reta(FVector2f(Bx, ZPortas), FVector2f(Bx, ZEncosto), DOCA_VEL_ENCOSTO, 2);
			FDocaRota& RDesencosto = Rota(t, b, DOCA_P_DESENCOSTO);
			RDesencosto.Limpar(false);
			RDesencosto.Reta(FVector2f(Bx, ZEncosto), FVector2f(Bx, ZPortas), DOCA_VEL_SAIR_DOCA, 0);

			FDocaRota& RPatio = Rota(t, b, DOCA_P_PATIO);
			RPatio.Limpar(false);
			RPatio.Reta(FVector2f(Bx, ZPortas), FVector2f(Bx, ZSai), DOCA_VEL_PATIO, 0);
			const float ZSaida = ZSai + RaioPatio + RaioSaida;
			if (XS - Bx > RaioPatio + RaioSaida)
			{
				// Baia longe da saida: direita no patio, depois esquerda para a saida.
				RPatio.Curva(FVector2f(Bx, ZSai), Norte, FVector2f(Bx + RaioPatio, ZSai + RaioPatio), Leste, DOCA_VEL_CURVA, 1);
				RPatio.Reta(FVector2f(Bx + RaioPatio, ZSai + RaioPatio), FVector2f(XS - RaioSaida, ZSai + RaioPatio), DOCA_VEL_PATIO, -1);
				RPatio.Curva(FVector2f(XS - RaioSaida, ZSai + RaioPatio), Leste, FVector2f(XS, ZSaida), Norte, DOCA_VEL_CURVA, -1);
			}
			else
				RPatio.Bezier(FVector2f(Bx, ZSai), FVector2f(Bx, ZSai + 6.5f), FVector2f(XS, ZSai + 5.f), FVector2f(XS, ZSaida), DOCA_VEL_CURVA, 1);
			if (ZPare > ZSaida + 0.05f) RPatio.Reta(FVector2f(XS, ZSaida), FVector2f(XS, ZPare), DOCA_VEL_CURVA, 0);

			FDocaRota& RSaida = Rota(t, b, DOCA_P_SAIDA);
			RSaida.Limpar(false);
			const float ZInicioSaida = FMath::Max(ZPare, ZSaida);
			RSaida.Reta(FVector2f(XS, ZInicioSaida), FVector2f(XS, ZViraRua), DOCA_VEL_CURVA, 1);
			RSaida.Curva(FVector2f(XS, ZViraRua), Norte, FVector2f(XS + RaioRuaSaida, DOCA_RUA_Z), Leste, DOCA_VEL_CURVA + 0.5f, 1);
			RSaida.Reta(FVector2f(XS + RaioRuaSaida, DOCA_RUA_Z), FVector2f(DOCA_SOME_X, DOCA_RUA_Z), DOCA_VEL_RUA, 0);
		}
}

void ADoca::AcharCarros()
{
	// Os carros da Paisagem sao USceneComponent soltos presos na raiz dela, cada um com ~17 pecas filhas.
	// So lemos posicao e visibilidade para nao passar por cima deles.
	CarrosRua.Reset();
	if (!M->Paisagem) return;
	const USceneComponent* RaizPaisagem = M->Paisagem->GetRootComponent();
	TInlineComponentArray<USceneComponent*> Componentes(M->Paisagem);
	for (USceneComponent* C : Componentes)
		if (C && C->GetClass() == USceneComponent::StaticClass() && C != RaizPaisagem && C->GetAttachParent() == RaizPaisagem && C->GetNumChildrenComponents() >= 10)
			CarrosRua.Add(C);
	UE_LOG(LogTemp, Display, TEXT("Floricultura: doca acompanha %d carros da rua."), CarrosRua.Num());
}

// ======================= logistica: agenda e despacho =======================

void ADoca::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bMontada || !M) return;
	const float Passo = FMath::Min(Dt, 0.1f);
	const int32 Vel = FMath::Max(1, M->VelocidadeTempo());
	// Na rua tudo anda em tempo real (os carros tambem); patio e manobra aceleram ate 3x, a paleteira ate 5x.
	const float DtMov = Passo * FMath::Min(float(Vel), DOCA_ACELERA_MANOBRA);
	const float DtCarga = Passo * FMath::Min(float(Vel), DOCA_ACELERA_CARGA);
	Relogio += Passo;
	if (Relogio >= ProximaLeitura)
	{
		ProximaLeitura = Relogio + 1.f;
		ProntosCache = M->ProntosNaEstufa();
		AtualizarNoite(false);
	}
	Agenda(Passo, Vel);
	Despachar();
	for (int32 i = 0; i < Viagens.Num(); i++) AtualizarViagem(i, Passo, DtMov);
	AtualizarBaias(DtMov);
	AtualizarPaleteira(Passo, DtCarga);
	if (Relogio >= ProximaDica)
	{
		ProximaDica = Relogio + 0.5f;
		AtualizarDicas();
	}
	if (Relogio >= ProximoExpo)
	{
		ProximoExpo = Relogio + 2.f;
		AtualizarExpositor();
	}
}

void ADoca::Agenda(float Dt, int32 Vel)
{
	// Caminhoes do atacado as 7h, 10h, 13h e 16h (se o relogio pular, entram na fila; no maximo dois).
	const float H = M->HoraDoDia();
	if (HoraAnterior >= 0.f && H != HoraAnterior)
	{
		const bool bVirou = H < HoraAnterior;
		for (const float Hs : DOCA_HORARIOS)
		{
			const bool bPassou = bVirou ? (Hs > HoraAnterior || Hs <= H) : (Hs > HoraAnterior && Hs <= H);
			if (!bPassou) continue;
			if (PendentesHora.Num() >= DOCA_MAX_PENDENTES)
				M->Avisar(FlorUI::Aviso(EFlorIcone::Caminhao, FString::Printf(TEXT("Doca cheia: o caminhao das %dh nao vai passar"), FMath::RoundToInt(Hs))));
			else
			{
				PendentesHora.Add(Hs);
				PendentesIdade.Add(0.f);
			}
		}
	}
	HoraAnterior = H;
	const float Minutos = Dt * Vel * DOCA_MIN_POR_SEG;
	for (int32 i = PendentesIdade.Num() - 1; i >= 0; i--)
	{
		PendentesIdade[i] += Minutos;
		if (PendentesIdade[i] <= DOCA_ATRASO_MAX) continue;
		M->Avisar(FlorUI::Aviso(EFlorIcone::Caminhao, FString::Printf(TEXT("O caminhao das %dh nao encostou e remarcou"), FMath::RoundToInt(PendentesHora[i]))));
		PendentesHora.RemoveAt(i);
		PendentesIdade.RemoveAt(i);
	}
}

int32 ADoca::Disponiveis() const
{
	// Vasos prontos que ainda nao estao prometidos a um caminhao a caminho ou esperando.
	int32 N = ProntosCache;
	for (const FDocaViagem& V : Viagens)
		if (V.bAtiva && !V.bCarregou) N -= DocaTipo(V.Tipo).Capacidade;
	return FMath::Max(0, N);
}

int32 ADoca::EscolherTipo() const
{
	// O tamanho do caminhao acompanha a quantidade de vasos prontos.
	const int32 D = Disponiveis();
	if (D >= 200) return 2;
	return D >= 70 ? 1 : 0;
}

void ADoca::Despachar()
{
	// Um caminhao sai para a rua quando: ha horario pendente, o patio esta livre (uma manobra por vez), ha baia livre
	// e nenhum carro acabou de entrar na faixa perto de onde ele aparece.
	if (PendentesHora.Num() == 0 || DonoPatio != INDEX_NONE) return;
	int32 Slot = INDEX_NONE;
	for (int32 i = 0; i < Viagens.Num() && Slot == INDEX_NONE; i++)
		if (!Viagens[i].bAtiva) Slot = i;
	int32 BaiaLivre = INDEX_NONE;
	for (int32 b = 0; b < DOCA_BAIAS && BaiaLivre == INDEX_NONE; b++)
		if (Baias[b].Viagem == INDEX_NONE) BaiaLivre = b;
	if (Slot == INDEX_NONE || BaiaLivre == INDEX_NONE || Frota.Num() == 0) return;
	if (!FaixaLivre(0, DOCA_SURGE_LIVRE_X0, DOCA_SURGE_LIVRE_X1)) return;
	// Nao aparece em cima do jogador (o caminhao e teleportado para o comeco da rua).
	FVector Jog;
	if (PosJogador(Jog) && FVector::Dist2D(Jog, AMundoFlor::U(DOCA_SURGE_X, 0.f, DOCA_RUA_Z)) < DOCA_JOG_SURGE * 100.f) return;
	const int32 Desejado = EscolherTipo();
	ACaminhao* Escolhido = nullptr;
	const int32 Sorteio = FMath::RandHelper(Frota.Num());
	for (int32 Tentativa = 0; Tentativa < DOCA_N_TIPOS && !Escolhido; Tentativa++)
	{
		const int32 TipoTeste = (Desejado + Tentativa) % DOCA_N_TIPOS;
		for (int32 k = 0; k < Frota.Num() && !Escolhido; k++)
		{
			ACaminhao* C = Frota[(k + Sorteio) % Frota.Num()];
			if (C && !C->bEmUso && C->Tipo == TipoTeste) Escolhido = C;
		}
	}
	if (!Escolhido) return;

	FDocaViagem& V = Viagens[Slot];
	V.bAtiva = true;
	V.Caminhao = Escolhido;
	V.Tipo = Escolhido->Tipo;
	V.Baia = BaiaLivre;
	V.Perna = DOCA_P_RUA;
	V.ProximaPerna = DOCA_P_RUA;
	V.Fase = EDocaFase::Rodando;
	V.S = 0.f;
	V.Vel = DOCA_VEL_CHEGA;
	V.Acel = 0.f;
	V.Curv = 0.f;
	V.Timer = 0.f;
	V.Portas = 0.f;
	V.Espera = 0.f;
	V.bAvisouEspera = false;
	V.bCarregou = false;
	V.bReservouFaixa = false;
	V.ProximoAvisoJogador = 0.f;
	V.Vasos = 0;
	V.Racks = 0;
	V.Valor = 0.f;
	V.Seta = 0;
	V.Malhas.Reset();
	FDocaBaia& B = Baias[BaiaLivre];
	B.Viagem = Slot;
	B.RacksPedidos = 0;
	B.ProximoRack = 0;
	B.RacksEntregues = 0;
	B.NivelAlvo = 0.f;
	DonoPatio = Slot;
	DicasCaminhao[Slot].Reset();
	Escolhido->Ativar(true);
	ReservarFaixa(V, true);
	Posicionar(V, 0.f, 0.f);
	M->Avisar(FlorUI::Aviso(EFlorIcone::Caminhao, FString::Printf(TEXT("Caminhao %s a caminho: baia %d, ate %d vasos"), *Escolhido->Nome(), BaiaLivre + 1, DocaTipo(V.Tipo).Capacidade)));
	PendentesHora.RemoveAt(0);
	PendentesIdade.RemoveAt(0);
}

// ======================= logistica: viagem do caminhao =======================

void ADoca::AtualizarViagem(int32 Idx, float Dt, float DtMov)
{
	FDocaViagem& V = Viagens[Idx];
	if (!V.bAtiva || !V.Caminhao) return;
	const bool bNaRua = V.Perna == DOCA_P_RUA || V.Perna == DOCA_P_SAIDA;
	const float DtP = bNaRua ? Dt : DtMov;
	switch (V.Fase)
	{
	case EDocaFase::Rodando:
		Andar(Idx, DtP, Dt);
		break;
	case EDocaFase::EsperaFaixa:
		// Parado antes da curva de entrada: a frente do caminhao invade a contramao, espera ela ficar livre.
		if (FaixaLivre(1, DOCA_CURVA_LIVRE_X0, DOCA_CURVA_LIVRE_X1)) IniciarPerna(Idx, DOCA_P_ENTRADA);
		break;
	case EDocaFase::Pausa:
		V.Timer -= DtMov;
		if (V.Timer <= 0.f) IniciarPerna(Idx, V.ProximaPerna);
		break;
	case EDocaFase::AbrindoPortas:
		V.Portas = FMath::Min(1.f, V.Portas + DtMov / DOCA_TEMPO_PORTAS);
		V.Caminhao->Portas(V.Portas);
		if (V.Portas >= 1.f)
		{
			V.Fase = EDocaFase::Pausa;
			V.Timer = 0.5f;
			V.ProximaPerna = DOCA_P_ENCOSTO;
		}
		break;
	case EDocaFase::Encostado:
		Encostado(Idx, Dt * FMath::Max(1, M->VelocidadeTempo()));
		break;
	case EDocaFase::Carregando:
		if (Baias[V.Baia].RacksEntregues >= V.Racks) V.Fase = EDocaFase::Pronto;
		break;
	case EDocaFase::Pronto:
	{
		// Recolhe a niveladora e sai quando o patio estiver livre.
		FDocaBaia& B = Baias[V.Baia];
		B.NivelAlvo = 0.f;
		if (B.Nivel <= 0.01f && (DonoPatio == INDEX_NONE || DonoPatio == Idx))
		{
			// Com o jogador dentro do bau (ou na soleira) o motorista nao sai: fecharia as portas com ele dentro.
			if (JogadorNoBau(V)) AvisarJogador(V, FString::Printf(TEXT("%s quer sair: desca do bau"), *V.Caminhao->Nome()));
			else
			{
				DonoPatio = Idx;
				IniciarPerna(Idx, DOCA_P_DESENCOSTO);
			}
		}
		break;
	}
	case EDocaFase::FechandoPortas:
		// Pula para dentro do bau enquanto as portas fecham: elas param abertas ate ele descer.
		if (JogadorNoBau(V))
		{
			AvisarJogador(V, FString::Printf(TEXT("%s quer fechar as portas: desca do bau"), *V.Caminhao->Nome()));
			break;
		}
		V.Portas = FMath::Max(0.f, V.Portas - DtMov / DOCA_TEMPO_PORTAS);
		V.Caminhao->Portas(V.Portas);
		if (V.Portas <= 0.f)
		{
			V.Fase = EDocaFase::Pausa;
			V.Timer = 0.6f;
			V.ProximaPerna = DOCA_P_PATIO;
		}
		break;
	case EDocaFase::EsperaSaida:
		// No PARE: espera a faixa de ida (quem vem por tras) e a contramao (a frente abre na curva) livres.
		V.Timer -= DtMov;
		if (V.Timer <= 0.f && FaixaLivre(0, DOCA_SAIDA_IDA_X0, DOCA_SAIDA_IDA_X1) && FaixaLivre(1, DOCA_SAIDA_VOLTA_X0, DOCA_SAIDA_VOLTA_X1))
			IniciarPerna(Idx, DOCA_P_SAIDA);
		break;
	default:
		break;
	}
	if (!V.bAtiva || !V.Caminhao) return;

	// Marcha, pisca e animacao (sempre, para o motor, as luzes e a fumaca).
	const FDocaRota& R = Rota(V.Tipo, V.Baia, V.Perna);
	const bool bPreparaRe = (V.Fase == EDocaFase::Pausa && (V.ProximaPerna == DOCA_P_RE || V.ProximaPerna == DOCA_P_ENCOSTO)) || V.Fase == EDocaFase::AbrindoPortas;
	const bool bDeRe = (V.Fase == EDocaFase::Rodando && R.bRe) || bPreparaRe;
	int32 ModoSeta = 0;
	if (V.Fase == EDocaFase::Rodando) ModoSeta = V.Seta;
	else if (bPreparaRe) ModoSeta = 2;
	else if (V.Fase == EDocaFase::EsperaFaixa || V.Fase == EDocaFase::EsperaSaida) ModoSeta = 1;
	const float Escala = (V.Fase == EDocaFase::Rodando && !bNaRua) ? DtMov / FMath::Max(Dt, 1e-4f) : 1.f;
	const float Sentido = (V.Fase == EDocaFase::Rodando && R.bRe) ? -1.f : 1.f;
	const float VelReal = V.Fase == EDocaFase::Rodando ? V.Vel * Sentido * Escala : 0.f;
	V.Caminhao->Animar(Dt, VelReal, V.Curv, V.Acel * Escala, bDeRe, ModoSeta, NoiteAplicada == 1);
}

void ADoca::Andar(int32 Idx, float DtP, float Dt)
{
	FDocaViagem& V = Viagens[Idx];
	const FDocaRota& R = Rota(V.Tipo, V.Baia, V.Perna);
	const FDocaTipo& T = DocaTipo(V.Tipo);
	const float Rest = FMath::Max(0.f, R.Total - V.S);
	// No fim da rua o caminhao so vira sem parar se a contramao estiver livre (ou se ja nao da para parar).
	bool bSegue = false;
	if (V.Perna == DOCA_P_RUA)
		bSegue = FaixaLivre(1, DOCA_CURVA_LIVRE_X0, DOCA_CURVA_LIVRE_X1) || V.Vel * V.Vel / (2.f * DOCA_FREIO_MAX) > Rest - 0.5f;
	const float VFim = bSegue ? DOCA_VEL_CURVA : 0.f;
	float Alvo = FMath::Min(R.Limite(V.S, DOCA_FREIO), FMath::Sqrt(VFim * VFim + 2.f * DOCA_FREIO * Rest));
	// Na rua segue o carro da frente com folga (nunca passa por cima dele).
	if (V.Perna == DOCA_P_RUA || (V.Perna == DOCA_P_SAIDA && V.Pos.Y > DOCA_RUA_Z - 1.f))
		Alvo = FMath::Min(Alvo, VelSeguindo(V.Pos.X + T.Frente));
	// Jogador na frente (ou atras, de re): o motorista freia e espera ele sair. O caminhao e teleportado sem sweep,
	// entao parar e o que garante que ele nao passa por cima nem encurrala o jogador contra a doca.
	if (JogadorNaFrente(V, R.bRe))
	{
		Alvo = 0.f;
		AvisarJogador(V, FString::Printf(TEXT("%s parou: saia do caminho do caminhao"), *V.Caminhao->Nome()));
	}
	const float Antes = V.Vel;
	V.Vel = V.Vel < Alvo ? FMath::Min(Alvo, V.Vel + DOCA_ACEL * DtP) : FMath::Max(Alvo, V.Vel - DOCA_FREIO_MAX * DtP);
	if (Alvo > DOCA_VEL_MIN && Rest > 0.01f) V.Vel = FMath::Max(V.Vel, DOCA_VEL_MIN);
	const float Sentido = R.bRe ? -1.f : 1.f;
	V.Acel = DtP > 0.f ? (V.Vel - Antes) / DtP * Sentido : 0.f;
	V.S += V.Vel * DtP;
	if (V.S >= R.Total - 0.005f)
	{
		if (bSegue)
		{
			V.S = FMath::Max(0.f, V.S - R.Total);
			V.Perna = DOCA_P_ENTRADA;
		}
		else
		{
			V.S = R.Total;
			Posicionar(V, DtP, Dt);
			V.Vel = 0.f;
			V.Acel = 0.f;
			FimDaPerna(Idx);
			return;
		}
	}
	Posicionar(V, DtP, Dt);
	if (V.bReservouFaixa && V.Perna == DOCA_P_ENTRADA && V.Pos.Y < DOCA_SAI_DA_RUA_Z) ReservarFaixa(V, false);
}

void ADoca::Posicionar(FDocaViagem& V, float DtP, float Dt)
{
	// Pivo no eixo traseiro sobre o caminho, frente na tangente (de re, ao contrario): as rodas nao derrapam.
	const FDocaRota& R = Rota(V.Tipo, V.Baia, V.Perna);
	FVector2f Dir;
	const int32 J = R.Avaliar(V.S, V.Pos, Dir);
	V.Frente = R.bRe ? -Dir : Dir;
	V.Seta = R.Trechos.IsValidIndex(J) ? R.Trechos[J].Seta : 0;
	const float NovoRumo = FMath::Atan2(V.Frente.X, V.Frente.Y);
	const float Andado = V.Vel * DtP * (R.bRe ? -1.f : 1.f);
	if (FMath::Abs(Andado) > 1e-3f)
	{
		const float K = FMath::FindDeltaAngleRadians(V.Rumo, NovoRumo) / Andado;
		V.Curv = FMath::FInterpTo(V.Curv, FMath::Clamp(K, -0.5f, 0.5f), Dt, 10.f);
	}
	else if (V.Vel <= 0.f) V.Curv = FMath::FInterpTo(V.Curv, 0.f, Dt, 2.f);
	V.Rumo = NovoRumo;
	if (V.Caminhao) V.Caminhao->Pousar(V.Pos, V.Frente);
}

void ADoca::IniciarPerna(int32 Idx, int32 Perna)
{
	FDocaViagem& V = Viagens[Idx];
	V.Perna = Perna;
	V.S = 0.f;
	V.Vel = 0.f;
	V.Acel = 0.f;
	V.Fase = EDocaFase::Rodando;
	// Saiu da frente da baia: ela fica livre para o proximo. Chegou na rua: o patio fica livre.
	if (Perna == DOCA_P_PATIO && Baias[V.Baia].Viagem == Idx) Baias[V.Baia].Viagem = INDEX_NONE;
	if (Perna == DOCA_P_SAIDA && DonoPatio == Idx) DonoPatio = INDEX_NONE;
	Posicionar(V, 0.f, 0.f);
}

void ADoca::FimDaPerna(int32 Idx)
{
	FDocaViagem& V = Viagens[Idx];
	switch (V.Perna)
	{
	case DOCA_P_RUA:
		V.Fase = EDocaFase::EsperaFaixa;
		break;
	case DOCA_P_ENTRADA:
		// Para, engata a re (pisca-alerta, bipe) e da re ate perto da baia.
		V.Fase = EDocaFase::Pausa;
		V.Timer = DOCA_PAUSA_MARCHA;
		V.ProximaPerna = DOCA_P_RE;
		break;
	case DOCA_P_RE:
		// Freio a ar e abre as portas do bau antes de encostar (depois a plataforma nao deixa).
		V.Caminhao->FreioAr();
		V.Fase = EDocaFase::AbrindoPortas;
		break;
	case DOCA_P_ENCOSTO:
		V.Caminhao->FreioAr();
		Encostar(Idx);
		break;
	case DOCA_P_DESENCOSTO:
		V.Fase = EDocaFase::FechandoPortas;
		break;
	case DOCA_P_PATIO:
		V.Fase = EDocaFase::EsperaSaida;
		V.Timer = DOCA_PAUSA_PARE;
		break;
	default:
		Terminar(Idx);
		break;
	}
}

void ADoca::Encostar(int32 Idx)
{
	FDocaViagem& V = Viagens[Idx];
	FDocaBaia& B = Baias[V.Baia];
	V.Fase = EDocaFase::Encostado;
	V.Espera = 0.f;
	V.bAvisouEspera = false;
	B.NivelAlvo = 1.f;
	B.PisoCaminhao = DocaTipo(V.Tipo).Piso;
	if (DonoPatio == Idx) DonoPatio = INDEX_NONE;
}

void ADoca::Encostado(int32 Idx, float DtJogo)
{
	FDocaViagem& V = Viagens[Idx];
	FDocaBaia& B = Baias[V.Baia];
	if (B.Nivel < 0.99f) return;
	const FDocaTipo& T = DocaTipo(V.Tipo);
	V.Espera += DtJogo * DOCA_MIN_POR_SEG;
	// Sem vasos prontos para encher o bau: espera um pouco (os vasos podem ficar prontos), depois leva o que tiver.
	if (ProntosCache < T.Capacidade && V.Espera < DOCA_ESPERA_VASOS)
	{
		if (!V.bAvisouEspera)
		{
			V.bAvisouEspera = true;
			M->Avisar(FlorUI::Aviso(EFlorIcone::Caminhao, FString::Printf(TEXT("%s na baia %d: espera vasos (%d de %d)"), *V.Caminhao->Nome(), V.Baia + 1, ProntosCache, T.Capacidade)));
		}
		return;
	}
	V.Malhas.Reset();
	float Pago = 0.f;
	const int32 N = M->CarregarAtacado(T.Capacidade, Pago, &V.Malhas);
	V.bCarregou = true;
	V.Vasos = N;
	V.Valor = Pago;
	ProntosCache = FMath::Max(0, ProntosCache - N);
	if (N <= 0)
	{
		M->Avisar(FlorUI::Aviso(EFlorIcone::Alerta, FString::Printf(TEXT("%s foi embora vazio: nenhum vaso pronto"), *V.Caminhao->Nome())));
		V.Fase = EDocaFase::Pronto;
		return;
	}
	// Os vasos ja sairam da estufa (pagos); a paleteira leva os racks da camara fria ate o bau.
	V.Racks = FMath::DivideAndRoundUp(N, DOCA_VASOS_RACK);
	B.RacksPedidos = V.Racks;
	B.ProximoRack = 0;
	B.RacksEntregues = 0;
	B.PedidoDesde = Relogio;
	V.Caminhao->PrepararCarga(V.Malhas);
	for (UStaticMesh* Ma : V.Malhas)
		if (Ma) GrupoRackMovel(Ma);
	V.Fase = EDocaFase::Carregando;
}

void ADoca::Terminar(int32 Idx)
{
	FDocaViagem& V = Viagens[Idx];
	ReservarFaixa(V, false);
	if (V.Caminhao) V.Caminhao->Ativar(false);
	if (DonoPatio == Idx) DonoPatio = INDEX_NONE;
	if (Baias.IsValidIndex(V.Baia) && Baias[V.Baia].Viagem == Idx) Baias[V.Baia].Viagem = INDEX_NONE;
	V.bAtiva = false;
	V.Caminhao = nullptr;
	V.Fase = EDocaFase::Livre;
}

void ADoca::ReservarFaixa(FDocaViagem& V, bool bReservar)
{
	if (V.bReservouFaixa == bReservar) return;
	V.bReservouFaixa = bReservar;
	if (!PropFaixaReservada || !M->Paisagem) return;
	bool bAlguma = false;
	for (const FDocaViagem& Outra : Viagens)
		bAlguma = bAlguma || (Outra.bAtiva && Outra.bReservouFaixa);
	PropFaixaReservada->SetPropertyValue(PropFaixaReservada->ContainerPtrToValuePtr<void>(M->Paisagem), bAlguma);
}

bool ADoca::FaixaLivre(int32 Faixa, float X0, float X1) const
{
	for (const USceneComponent* C : CarrosRua)
	{
		if (!C || !C->IsVisible()) continue;
		const FVector P = C->GetComponentLocation();
		const int32 FaixaCarro = P.X < DOCA_LIMITE_FAIXAS_CM ? 0 : 1;
		const float X = float(P.Y) / 100.f;
		if (FaixaCarro == Faixa && X >= X0 && X <= X1) return false;
	}
	return true;
}

float ADoca::VelSeguindo(float XFrente) const
{
	// Velocidade que mantem distancia do carro da frente na faixa de ida (tempo de seguimento de 1,6 s).
	float Folga = BIG_NUMBER;
	for (const USceneComponent* C : CarrosRua)
	{
		if (!C || !C->IsVisible()) continue;
		const FVector P = C->GetComponentLocation();
		if (P.X >= DOCA_LIMITE_FAIXAS_CM) continue;
		const float X = float(P.Y) / 100.f;
		if (X < XFrente - 1.f) continue;
		Folga = FMath::Min(Folga, X - DOCA_MEIO_CARRO - XFrente);
	}
	if (Folga > 1000.f) return BIG_NUMBER;
	return FMath::Max(0.f, (Folga - DOCA_FOLGA_CARRO) / DOCA_TEMPO_SEGUIR);
}

// ======================= logistica: jogador perto do caminhao =======================

bool ADoca::PosJogador(FVector& Pos) const
{
	const APawn* Jogador = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Jogador) return false;
	Pos = Jogador->GetActorLocation();
	return true;
}

bool ADoca::JogadorNaFrente(const FDocaViagem& V, bool bDeRe) const
{
	// Corredor do tamanho da distancia de parada (reacao + frenagem forte) mais uma folga fixa.
	FVector Jog;
	if (!V.Caminhao || !PosJogador(Jog)) return false;
	const float Parada = DOCA_JOG_FOLGA + V.Vel * DOCA_JOG_REACAO + V.Vel * V.Vel / (2.f * DOCA_FREIO_MAX);
	return V.Caminhao->NoCaminho(Jog, DOCA_JOG_RAIO, Parada * 100.f, bDeRe);
}

bool ADoca::JogadorNoBau(const FDocaViagem& V) const
{
	FVector Jog;
	return V.Caminhao && PosJogador(Jog) && V.Caminhao->NoBau(Jog);
}

void ADoca::AvisarJogador(FDocaViagem& V, const FString& Texto)
{
	if (Relogio < V.ProximoAvisoJogador) return;
	V.ProximoAvisoJogador = Relogio + DOCA_JOG_AVISO;
	M->Avisar(FlorUI::Aviso(EFlorIcone::Caminhao, Texto));
}

// ======================= baias =======================

void ADoca::AtualizarBaias(float DtMov)
{
	for (int32 b = 0; b < Baias.Num(); b++)
	{
		FDocaBaia& B = Baias[b];
		const FDocaViagem* V = B.Viagem != INDEX_NONE ? &Viagens[B.Viagem] : nullptr;
		if (DtMov > 0.f) B.Nivel = FMath::FInterpConstantTo(B.Nivel, B.NivelAlvo, DtMov, 1.f / DOCA_TEMPO_NIVELADORA);
		if (B.Nivel != B.NivelAplicado && Niveladoras.IsValidIndex(b) && Labios.IsValidIndex(b))
		{
			// Niveladora: sobe a chapa, estende o labio, desce ate apoiar no piso do bau (e o inverso ao recolher).
			B.NivelAplicado = B.Nivel;
			const float N = B.Nivel;
			const float Final = FMath::RadiansToDegrees(FMath::Atan2(B.PisoCaminhao + 0.02f - DOCA_ALTURA, DOCA_NIVELADORA_COMP + DOCA_LABIO * 0.8f));
			float AngChapa = 6.f, AngLabio = 0.f;
			if (N < 0.35f)
			{
				AngChapa = 6.f * N / 0.35f;
				AngLabio = -90.f;
			}
			else if (N < 0.7f) AngLabio = -90.f + 90.f * (N - 0.35f) / 0.35f;
			else AngChapa = FMath::Lerp(6.f, Final, (N - 0.7f) / 0.3f);
			Niveladoras[b]->SetRelativeRotation(FRotator(AngChapa, 0.f, 0.f));
			Labios[b]->SetRelativeRotation(FRotator(AngLabio, 0.f, 0.f));
		}
		const bool bParado = V && (V->Fase == EDocaFase::Encostado || V->Fase == EDocaFase::Carregando || V->Fase == EDocaFase::Pronto);
		const bool bVermelho = V && (V->Fase == EDocaFase::Encostado || V->Fase == EDocaFase::Carregando);
		// Luz de doca: o braco abre quando o caminhao encosta (portas abertas) e a lampada so acende com ele aberto.
		if (DtMov > 0.f) B.Braco = FMath::FInterpConstantTo(B.Braco, bParado ? 1.f : 0.f, DtMov, 1.f / DOCA_BRACO_TEMPO);
		if (B.Braco != B.BracoAplicado)
		{
			B.BracoAplicado = B.Braco;
			PosicionarBraco(b, B.Braco);
		}
		const bool bLuz = bParado && B.Braco > 0.98f;
		const bool bCalco = bParado && B.Nivel > 0.5f;
		if (B.bAplicado && bVermelho == B.bVermelho && bLuz == B.bLuzDoca && bCalco == B.bCalco) continue;
		B.bAplicado = true;
		B.bVermelho = bVermelho;
		B.bLuzDoca = bLuz;
		B.bCalco = bCalco;
		if (Semaforos.IsValidIndex(b * 2 + 1))
		{
			Semaforos[b * 2]->SetMaterial(0, bVermelho ? MatVermelhoAceso : MatVermelhoApagado);
			Semaforos[b * 2 + 1]->SetMaterial(0, bVermelho ? MatVerdeApagado : MatVerdeAceso);
		}
		if (LuzesDoca.IsValidIndex(b) && LuzesDoca[b]) LuzesDoca[b]->SetVisibility(bLuz);
		if (LentesDoca.IsValidIndex(b) && LentesDoca[b]) LentesDoca[b]->SetMaterial(0, bLuz ? MatLedAceso : MatLedApagado);
		if (Calcos.IsValidIndex(b))
		{
			// Calco na frente da roda traseira esquerda do caminhao encostado; senao pendurado na plataforma.
			const float Bx = DOCA_BAIA_X[b];
			const float Fora = b == 0 ? -1.f : 1.f;
			if (bCalco && V)
			{
				const FDocaTipo& T = DocaTipo(V->Tipo);
				const float XRoda = Bx - (T.Largura * 0.5f - T.LargDuplo * 0.5f - 0.03f);
				const float ZRoda = DOCA_ENCOSTO_Z + T.Tras + FMath::Max(T.EixoA, T.EixoB) + T.RaioRoda + 0.12f;
				Calcos[b]->SetRelativeLocationAndRotation(AMundoFlor::U(XRoda, 0.09f, ZRoda), FRotator(-28.f, 0.f, 0.f));
			}
			else Calcos[b]->SetRelativeLocationAndRotation(AMundoFlor::U(Bx + Fora * 1.45f, 0.55f, DOCA_FACE_Z + 0.1f), FRotator::ZeroRotator);
		}
	}
}

// ======================= paleteira, dicas, expositor e noite =======================
// (completado na integracao: a paleteira anda em linhas retas entre pontos fixos, com giro suave)

namespace
{
	constexpr float DOCA_PAL_GIRO = 2.4f;          // rad/s para virar a frente
	constexpr float DOCA_PAL_TEMPO_GARFO = 1.1f;   // s para subir ou descer os garfos
	constexpr float DOCA_PAL_DENTRO_BAU = -19.6f;  // z do pivo quando o rack fica dentro do bau
}

float ADoca::AlturaPaleteira(float X, float Z) const
{
	// Na plataforma fica em DOCA_ALTURA; sobre a niveladora vai inclinando ate o piso do bau.
	const int32 B = Pal.Baia;
	if (!Baias.IsValidIndex(B)) return DOCA_ALTURA;
	const float Z0 = DOCA_FACE_Z - DOCA_NIVELADORA_COMP, Z1 = DOCA_FACE_Z + DOCA_LABIO;
	if (Z <= Z0 || FMath::Abs(X - DOCA_BAIA_X[B]) > DOCA_NIVELADORA_LARG) return DOCA_ALTURA;
	const float Piso = Baias[B].PisoCaminhao + 0.02f;
	if (Z >= Z1) return Piso;
	return FMath::Lerp(DOCA_ALTURA, Piso, (Z - Z0) / (Z1 - Z0));
}

void ADoca::PousarPaleteira()
{
	if (!Paleteira) return;
	const float Y = AlturaPaleteira(Pal.Pos.X, Pal.Pos.Y);
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Pal.Frente.X, Pal.Frente.Y));
	Paleteira->SetRelativeLocationAndRotation(AMundoFlor::U(Pal.Pos.X, Y, Pal.Pos.Y), FRotator(0.f, Yaw, 0.f));
	if (Garfos) Garfos->SetRelativeLocation(FVector(0.f, 0.f, Pal.Garfo * 12.f));
}

UInstancedStaticMeshComponent* ADoca::GrupoRackMovel(UStaticMesh* Malha)
{
	if (!Malha || !RackMovel) return nullptr;
	if (UInstancedStaticMeshComponent** Achado = RackMovelVasos.Find(Malha)) return *Achado;
	UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
	G->SetMobility(EComponentMobility::Movable);
	G->SetupAttachment(RackMovel);
	G->SetStaticMesh(Malha);
	G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	G->SetCastShadow(false);
	G->SetNumCustomDataFloats(1);
	G->RegisterComponent();
	RackMovelVasos.Add(Malha, G);
	return G;
}

void ADoca::EncherRackMovel(const TArray<UStaticMesh*>& Malhas, int32 Inicio, int32 Num)
{
	for (auto& Par : RackMovelVasos)
		if (Par.Value) Par.Value->ClearInstances();
	for (int32 j = 0; j < Num; j++)
	{
		UStaticMesh* Ma = Malhas.IsValidIndex(Inicio + j) ? Malhas[Inicio + j] : nullptr;
		if (UInstancedStaticMeshComponent* G = GrupoRackMovel(Ma))
			G->AddInstance(FTransform(FRotator(0.f, float(((Inicio + j) * 47) % 360), 0.f), DocaPosNoRack(j), FVector(DocaEscalaVaso(Ma))));
	}
}

void ADoca::PlanejarViagemPaleteira(int32 Baia)
{
	Pal.Baia = Baia;
	Pal.Rack = Baias[Baia].ProximoRack;
	Pal.Etapa = 0;
	Pal.Estado = EDocaPal::Andando;
}

void ADoca::AtualizarPaleteira(float Dt, float DtCarga)
{
	if (!Paleteira) return;
	// Pontos de cada etapa: 0 camara (de frente), 1 sai de re, 2 alinha na baia, 3 entra no bau, 4 sai de re, 5 volta para casa.
	auto Alvo = [this](int32 Etapa, bool& bRe) -> FVector2f
	{
		const float Bx = Baias.IsValidIndex(Pal.Baia) ? DOCA_BAIA_X[Pal.Baia] : DOCA_MEIO_X;
		bRe = Etapa == 1 || Etapa == 4;
		switch (Etapa)
		{
		case 0: return FVector2f(DOCA_MEIO_X, DOCA_PAL_PEGA_Z);
		case 1: return FVector2f(DOCA_MEIO_X, DOCA_PAL_CASA_Z);
		case 2: return FVector2f(Bx, DOCA_PAL_LABIO_Z - 0.6f);
		case 3: return FVector2f(Bx, DOCA_PAL_DENTRO_BAU);
		case 4: return FVector2f(Bx, DOCA_PAL_LABIO_Z - 0.6f);
		default: return FVector2f(DOCA_MEIO_X, DOCA_PAL_CASA_Z);
		}
	};

	if (Pal.Estado == EDocaPal::Parada)
	{
		for (int32 b = 0; b < Baias.Num(); b++)
		{
			const FDocaBaia& B = Baias[b];
			const bool bCarregando = B.Viagem != INDEX_NONE && Viagens.IsValidIndex(B.Viagem) && Viagens[B.Viagem].Fase == EDocaFase::Carregando;
			if (bCarregando && B.ProximoRack < B.RacksPedidos && B.Nivel >= 0.99f)
			{
				PlanejarViagemPaleteira(b);
				break;
			}
		}
	}

	bool bAndando = false;
	switch (Pal.Estado)
	{
	case EDocaPal::Andando:
	case EDocaPal::Manobra:
	{
		bool bRe = false;
		const FVector2f Dest = Alvo(Pal.Etapa, bRe);
		const FVector2f Falta = Dest - Pal.Pos;
		const float Dist = Falta.Size();
		const float VelMax = (Pal.Etapa == 0 || Pal.Etapa == 1 || Pal.Etapa == 3) ? DOCA_PAL_VEL_CAMARA : DOCA_PAL_VEL;
		Pal.Vel = FMath::Min(VelMax, FMath::Min(Pal.Vel + DOCA_PAL_ACEL * DtCarga, FMath::Sqrt(2.f * DOCA_PAL_ACEL * Dist) + 0.05f));
		const float Anda = Pal.Vel * DtCarga;
		if (Dist > 1e-3f)
		{
			const FVector2f Dir = Falta / Dist;
			const FVector2f Quer = bRe ? -Dir : Dir;
			// Vira primeiro (no lugar) se a frente estiver muito torta; depois anda virando aos poucos.
			const float Ang = FMath::Atan2(Pal.Frente.X * Quer.Y - Pal.Frente.Y * Quer.X, Pal.Frente.X * Quer.X + Pal.Frente.Y * Quer.Y);
			const float Gira = FMath::Clamp(Ang, -DOCA_PAL_GIRO * DtCarga, DOCA_PAL_GIRO * DtCarga);
			const float C = FMath::Cos(Gira), S = FMath::Sin(Gira);
			Pal.Frente = FVector2f(Pal.Frente.X * C - Pal.Frente.Y * S, Pal.Frente.X * S + Pal.Frente.Y * C).GetSafeNormal();
			if (FMath::Abs(Ang) < 0.5f) Pal.Pos += Dir * FMath::Min(Anda, Dist);
			bAndando = true;
		}
		if (Dist <= 0.02f)
		{
			Pal.Pos = Dest;
			Pal.Vel = 0.f;
			if (Pal.Etapa == 0 || Pal.Etapa == 3)
			{
				Pal.Estado = Pal.Etapa == 0 ? EDocaPal::Pegando : EDocaPal::Soltando;
				Pal.Timer = DOCA_PAL_TEMPO_GARFO;
			}
			else if (Pal.Etapa >= 5)
			{
				Pal.Estado = EDocaPal::Parada;
				Pal.Etapa = 0;
				Pal.Frente = FVector2f(0.f, -1.f);
			}
			else Pal.Etapa++;
		}
		break;
	}
	case EDocaPal::Pegando:
	{
		// Encaixa no rack da camara fria e levanta com os vasos do caminhao encostado.
		if (Pal.Timer == DOCA_PAL_TEMPO_GARFO && Baias.IsValidIndex(Pal.Baia) && Viagens.IsValidIndex(Baias[Pal.Baia].Viagem))
		{
			const FDocaViagem& V = Viagens[Baias[Pal.Baia].Viagem];
			const int32 Inicio = Pal.Rack * DOCA_VASOS_RACK;
			EncherRackMovel(V.Malhas, Inicio, FMath::Clamp(V.Vasos - Inicio, 0, DOCA_VASOS_RACK));
			if (RackMovel) RackMovel->SetVisibility(true, true);
		}
		Pal.Timer -= DtCarga;
		Pal.Garfo = FMath::Clamp(1.f - Pal.Timer / DOCA_PAL_TEMPO_GARFO, 0.f, 1.f);
		if (Pal.Timer <= 0.f)
		{
			Pal.Estado = EDocaPal::Andando;
			Pal.Etapa = 1;
		}
		break;
	}
	case EDocaPal::Soltando:
	{
		Pal.Timer -= DtCarga;
		Pal.Garfo = FMath::Clamp(Pal.Timer / DOCA_PAL_TEMPO_GARFO, 0.f, 1.f);
		if (Pal.Timer <= 0.f)
		{
			// Deixa o rack no bau: os vasos passam para o caminhao e a baia conta a entrega.
			if (Baias.IsValidIndex(Pal.Baia))
			{
				FDocaBaia& B = Baias[Pal.Baia];
				if (Viagens.IsValidIndex(B.Viagem))
				{
					FDocaViagem& V = Viagens[B.Viagem];
					const int32 Inicio = Pal.Rack * DOCA_VASOS_RACK;
					if (V.Caminhao) V.Caminhao->PorRack(Pal.Rack, V.Racks, V.Malhas, Inicio, FMath::Clamp(V.Vasos - Inicio, 0, DOCA_VASOS_RACK));
				}
				B.ProximoRack++;
				B.RacksEntregues++;
			}
			if (RackMovel) RackMovel->SetVisibility(false, true);
			Pal.Estado = EDocaPal::Andando;
			Pal.Etapa = 4;
		}
		break;
	}
	default:
		break;
	}

	// Pisca o giroflex e liga o motor enquanto anda.
	const bool bAtiva = Pal.Estado != EDocaPal::Parada;
	Pal.Pisca += Dt;
	const bool bGiro = bAtiva && FMath::Fmod(Pal.Pisca, 0.8f) < 0.4f;
	if (Giroflex && bGiro != Pal.bGiroAceso)
	{
		Pal.bGiroAceso = bGiro;
		Giroflex->SetMaterial(0, bGiro ? MatGiroAceso : MatGiroApagado);
	}
	if (SomPaleteira && bAndando != Pal.bSom)
	{
		Pal.bSom = bAndando;
		if (bAndando) SomPaleteira->Play();
		else SomPaleteira->Stop();
	}
	if (bAtiva) PousarPaleteira();
}

void ADoca::AtualizarDicas()
{
	for (int32 k = 0; k < AlvosBaia.Num(); k++)
	{
		const int32 b = AlvosBaiaIndice.IsValidIndex(k) ? AlvosBaiaIndice[k] : INDEX_NONE;
		if (!AlvosBaia[k] || !Baias.IsValidIndex(b)) continue;
		const FDocaBaia& B = Baias[b];
		// Cartao (FlorUI, agente UI): baia com selo de estado, barra de carga e vasos prontos.
		FFlorCartao Cart;
		Cart.Titulo(EFlorIcone::Caminhao, FString::Printf(TEXT("Doca - baia %d"), b + 1));
		if (B.Viagem != INDEX_NONE && Viagens.IsValidIndex(B.Viagem) && Viagens[B.Viagem].Caminhao)
		{
			const FDocaViagem& V = Viagens[B.Viagem];
			Cart.Linha(EFlorIcone::Caminhao, V.Caminhao->Nome());
			if (V.Fase == EDocaFase::Carregando)
			{
				Cart.Selo(TEXT("CARREGANDO"), FlorUI::Verde);
				Cart.Barra(EFlorIcone::Caixa, TEXT("Racks"), V.Racks > 0 ? static_cast<float>(B.RacksEntregues) / V.Racks : 0.f, FlorUI::VerdeClaro);
				Cart.Valor(EFlorIcone::Vaso, FString::Printf(TEXT("%d vasos"), V.Vasos));
			}
			else if (V.Fase == EDocaFase::Encostado)
			{
				Cart.Passo(ProntosCache > 0 ? EFlorSemaforo::Bom : EFlorSemaforo::Atencao, ProntosCache > 0 ? TEXT("Carregando os vasos prontos") : TEXT("Faltam vasos prontos na estufa"), EFlorIcone::Vaso);
				Cart.Valor(EFlorIcone::Estufa, FString::Printf(TEXT("%d prontos"), ProntosCache));
			}
			else Cart.Selo(TEXT("MANOBRANDO"), FlorUI::Azul);
		}
		else
		{
			Cart.Selo(TEXT("LIVRE"), FlorUI::Verde, EFlorIcone::Check);
			Cart.Valor(EFlorIcone::Estufa, FString::Printf(TEXT("%d prontos"), ProntosCache));
		}
		M->AdicionarDica(AlvosBaia[k], Cart.ToString());
	}
	for (int32 i = 0; i < Viagens.Num(); i++)
	{
		const FDocaViagem& V = Viagens[i];
		if (!V.bAtiva || !V.Caminhao) continue;
		if (UPrimitiveComponent* Alvo = V.Caminhao->AlvoDica())
		{
			FFlorCartao Cart;
			Cart.Titulo(EFlorIcone::Caminhao, V.Caminhao->Nome());
			if (V.bCarregou) Cart.Valor(EFlorIcone::Vaso, FString::Printf(TEXT("%d vasos"), V.Vasos)).Valor(EFlorIcone::Moeda, FlorUI::Reais(V.Valor), FlorUI::Amarelo);
			else Cart.Linha(EFlorIcone::Vaso, TEXT("Atacado: vem buscar vasos prontos"));
			M->AdicionarDica(Alvo, Cart.ToString());
		}
	}
}

void ADoca::AtualizarExpositor()
{
	// Os racks da plataforma mostram ate DOCA_EXPO_RACKS x DOCA_VASOS_RACK vasos prontos da estufa.
	const int32 Visiveis = FMath::Clamp(ProntosCache, 0, ExpoVasos.Num());
	if (Visiveis == ExpoVisiveis) return;
	ExpoVisiveis = Visiveis;
	for (int32 i = 0; i < ExpoVasos.Num(); i++)
	{
		const FDocaVasoExpo& V = ExpoVasos[i];
		if (!ExpoGrupos.IsValidIndex(V.Grupo) || !ExpoGrupos[V.Grupo] || V.Inst == INDEX_NONE) continue;
		const FTransform T = i < Visiveis ? V.Lugar : FTransform(V.Lugar.GetRotation(), V.Lugar.GetLocation(), FVector(0.001f));
		ExpoGrupos[V.Grupo]->UpdateInstanceTransform(V.Inst, T, false, false, true);
	}
	for (UInstancedStaticMeshComponent* G : ExpoGrupos)
		if (G) G->MarkRenderStateDirty();
}

void ADoca::AtualizarNoite(bool bForcar)
{
	const float HoraAgora = M->HoraDoDia();
	const bool bNoite = EhNoite(HoraAgora);
	const bool bExpediente = HoraAgora >= DOCA_EXPEDIENTE_INI && HoraAgora < DOCA_EXPEDIENTE_FIM;
	const int32 N = bNoite ? 1 : 0;
	const int32 E = bExpediente ? 1 : 0;
	if (bForcar || N != NoiteAplicada || E != ExpedienteAplicado)
	{
		NoiteAplicada = N;
		ExpedienteAplicado = E;
		// Patio (projetores dos postes) e faixa da face: so a noite; de dia o sol basta e as luzes ficam desligadas.
		for (UPointLightComponent* L : LuzesNoite)
			if (L) L->SetVisibility(bNoite);
		for (UStaticMeshComponent* L : Luminarias)
			if (L) L->SetMaterial(0, bNoite ? MatLampadaAcesa : MatLampadaApagada);
		if (FaixaFace) FaixaFace->SetMaterial(0, bNoite ? MatFaixaAcesa : MatFaixaApagada);
		// High bays: todas acesas no expediente (de dia tambem: debaixo do telhado o ceu nao basta); de madrugada
		// so a fileira da frente, de vigia.
		for (int32 i = 0; i < LuzesGalpao.Num(); i++)
		{
			const bool bAcesa = bExpediente || (GalpaoVigia.IsValidIndex(i) && GalpaoVigia[i]);
			if (LuzesGalpao[i]) LuzesGalpao[i]->SetVisibility(bAcesa);
			if (LentesGalpao.IsValidIndex(i) && LentesGalpao[i]) LentesGalpao[i]->SetMaterial(0, bAcesa ? MatLedAceso : MatLedApagado);
		}
	}
	// Claraboias: o painel difusor acompanha a altura do sol (nasce as 6, se poe as 18); muda so de 0,1 em 0,1 cd/m2.
	if (MatClaraboia)
	{
		const float Dia = FMath::Clamp(FMath::Sin((HoraAgora - 6.f) / 12.f * UE_PI), 0.f, 1.f);
		const float NitsClaraboia = DOCA_CLARABOIA_NITS * FMath::Sqrt(Dia);
		if (bForcar || FMath::Abs(NitsClaraboia - ClaraboiaAplicada) >= 0.1f)
		{
			ClaraboiaAplicada = NitsClaraboia;
			MatClaraboia->SetScalarParameterValue(TEXT("Forca"), NitsClaraboia);
		}
	}
}
