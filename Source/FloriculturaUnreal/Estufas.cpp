// Etapa 5: estufas de producao (Estufa 1 principal/mista, cinco estufas especializadas e os lotes de estufas novas).
#include "Estufas.h"
#include "MundoFlor.h"
#include "FlorUI.h"
#include "EncaixePlanta.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/CollisionProfile.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"

namespace
{
	// Medidas da estufa: vao de 8 m e modulo de 3 m (vindos da Unity).
	// Altura (pedido do dono: "mais alto verticalmente"): pe-direito 6 m e flecha do arco 2,5 m, cumeeira a 8,5 m.
	// E a faixa das estufas comerciais modernas de flores (calha a 5-7 m; 6 m = 20 pes, a classe "alta" dos
	// fabricantes): mais volume de ar segura a temperatura (o calor sobe e sai pela janela zenital, longe das
	// plantas), sobra altura para o sombrite e a tela termica correrem acima de tudo e cabem dois niveis de
	// vasos pendentes sobre o corredor. A flecha cresce junto (2,5/8 = 0,31 do vao, arco alto e escorrido para
	// a chuva) sem deixar o oitao desproporcional. Os lotes tem uma estufa pequena (5 m) e uma grande (7 m).
	constexpr float EST_VAO = 8.f, EST_MODULO = 3.f, EST_CORREDOR = 2.4f, EST_MARGEM = 0.9f;
	constexpr float EST_PE = 6.f, EST_FLECHA = 2.5f;
}

/** Tipo de bancada de uma estufa. */
enum class EEstBancada : uint8
{
	Galvanizada,   // tampo de tela soldada galvanizada a 0,8 m (padrao)
	Alta,          // tela galvanizada a 1,0 m (orquideas: trabalho sem curvar e mais ar embaixo)
	Madeira,       // ripas de madeira a 0,8 m (suculentas e cactos)
	Chao           // canteiro no chao com rafia preta e borda de tabua (girassois e flores de corte)
};

/** Uma linha de bancada: especie, placa e a grade de lugares de cada modulo de 3 m. */
struct FEstLinha
{
	const TCHAR* Especie;   // id da especie (tabela do jogo)
	const TCHAR* Nome;      // texto da placa e do modulo
	const TCHAR* CorPlaca;
	int32 NI, NK;           // furos na largura (x) e no comprimento (z) do modulo
	float EspI, EspK;       // distancia entre furos (m)
	int32 PassoI, PassoK;   // usa um furo a cada Passo (na Estufa 1 os vasos maiores pulam furos)
};

/** Plano de uma estufa (metros, coordenadas Unity). */
struct FEstPlano
{
	int32 Numero = 1;
	FString Titulo;
	float MinX = 0.f;
	int32 Vaos = 1;                     // vaos de 8 m
	float FrenteZ = 0.f;                // frente (porta); a estufa vai de FrenteZ - Comprimento ate FrenteZ
	float Comprimento = 30.f;           // multiplo de 3 m (um portico a cada 3 m)
	int32 VaoPorta = 0;                 // vao com a porta de correr
	EEstBancada Bancada = EEstBancada::Galvanizada;
	TArray<FEstLinha> Linhas;           // uma por linha de bancada (4 por vao), na ordem de x
	int32 VaraisPorVao = 0;             // 0, 1 (corredor central) ou 3 (corredor e passagens laterais)
	int32 VasosPorVaral = 5;            // por modulo de 3 m
	TArray<FString> Pendentes;
	float Sombrite = 0.45f;             // opacidade do sombrite (0 = recolhido junto da calha)
	FString CorSombrite = TEXT("#141614");
	bool bAluminizada = false;          // tela termorrefletora brilhante no lugar do sombrite preto
	bool bNebulizacao = false;
	FString CorPlaca = TEXT("#2e8b57");
	FColor CorTextoPlaca = FColor::White;
	FString PisoTextura = TEXT("terra_cor");
	FString PisoHex = TEXT("#9a8a78");
	float CaminhoAteZ = 0.f;            // caminho de concreto da porta ate este z (0 = sem caminho proprio)
	TArray<FString> CanteiroFrente;     // canteiro ao lado da porta (vazio = sem canteiro)
	FVector2D Clima = FVector2D(24.f, 70.f);   // temperatura e umidade medias (termo-higrometro)
	int32 Semente = 11;
	bool bEstufa1 = false;              // desenho antigo da Estufa 1 (mesma ordem de lugares, placas e nomes)
	float Pe = EST_PE;                  // pe-direito (altura da calha)
	float Flecha = EST_FLECHA;          // quanto o arco sobe acima da calha
	int32 NiveisVaral = 2;              // 1 = so o varal baixo (a mao); 2 = mais o varal alto (roldana, gotejo)
	bool bZenital = true;               // janela zenital na cumeeira de cada vao
};

namespace
{
	constexpr int32 EST_SEGMENTOS_ARCO = 14, EST_SEGMENTOS_FILME = 24, EST_SEGMENTOS_SOMBRITE = 12;
	constexpr float EST_PILAR_R = 0.055f;                 // pilar de 4 pol (mais alto, um pouco mais grosso)
	constexpr float EST_SAIA = 0.45f;                     // saia preta fixa embaixo da tela
	constexpr float EST_FAIXA_FILME = 1.5f;               // faixa de filme fixa entre o alto da cortina e a calha
	constexpr float EST_ROLO_ACIMA = 0.2f;                // rolo da cortina enrolada, logo acima da abertura
	constexpr float EST_TRAVESSA_MEIO = 2.5f;             // travessa intermediaria das paredes altas
	constexpr float EST_MAO_FRANCESA = 1.0f;              // mao-francesa pilar-tirante (cada perna)
	constexpr float EST_TIRANTE_DY = 0.05f;               // tirante logo abaixo da calha
	constexpr float EST_LINHAS_VAO[] = { 1.0f, 2.9f, EST_VAO - 2.9f, EST_VAO - 1.0f };   // x das 4 linhas dentro do vao

	// Janela zenital: aba de filme com quadro de aluminio articulada na cumeeira, do lado +x de cada vao,
	// aberta por cremalheiras num eixo motorizado (fica entreaberta: o ar quente sai pelo alto).
	constexpr int32 EST_ZENITAL_SEG0 = EST_SEGMENTOS_FILME / 2, EST_ZENITAL_NSEG = 3;   // vao do filme (u 0,5 a 0,625)
	constexpr float EST_ZENITAL_ANG = 24.f;               // graus de abertura
	constexpr float EST_ZENITAL_BEIRAL = 0.12f;           // a aba passa um pouco da abertura
	constexpr float EST_CREMALHEIRA_U = 0.57f, EST_EIXO_ZENITAL_DY = 0.35f;

	// Sombrite / tela termorrefletora: corre sobre arames-trilho logo abaixo da calha, puxada por um motorredutor.
	constexpr float EST_SOMBRITE_DY = 0.15f;
	constexpr float EST_TRILHO_DY = 0.09f;                // arames-trilho abaixo da tela
	constexpr float EST_TRILHO_U[] = { 0.12f, 0.37f, 0.63f, 0.88f };
	constexpr float EST_EIXO_TELA_DY = 0.32f;             // eixo do motorredutor ao longo da frente

	// Varais de pendentes: nivel baixo ao alcance da mao e nivel alto (pe-direito - 1,8 m) so com irrigacao por gotejo.
	constexpr float EST_VARAL_BAIXO_Y = 2.4f;             // base dos vasos do varal baixo (como antes)
	constexpr float EST_VARAL_ALTO_DY = 1.8f;             // varal alto: 4,2 m na estufa de 6 m
	constexpr float EST_VARAL_ALTO_MAX = 4.2f;            // teto do varal alto: quem fica embaixo ainda alcanca (mira 3,5 m)
	constexpr float EST_VARAL_BARRA = 0.26f;              // barra galvanizada acima da base do vaso
	constexpr float EST_VARAL_BARRA_R = 0.012f;
	constexpr float EST_VARAL_MODULO_DY = -0.2f;          // centro do modulo (caixa da mira) abaixo da base
	constexpr float EST_GOTEJO_DY = 0.07f;                // linha de gotejo acima da barra
	// Alturas da irrigacao de Encanamentos.cpp (ENC_BARRILETE_Y, ENC_DENTRO, ENC_CABO_Y): o gotejo dos varais
	// sai do barrilete e os cabos dos microaspersores ganham pendurais no tirante.
	constexpr float EST_BARRILETE_Y = 3.25f, EST_BARRILETE_DENTRO = 0.3f, EST_CABO_IRRIG_Y = 2.45f;

	// Nebulizacao (alta pressao): acima do barrilete, pendurada no tirante.
	constexpr float EST_NEBUL_Y = 3.6f;

	// Luminarias de fotoperiodo (crisantemo e kalanchoe florescem pelo comprimento do dia): eletrocalha e refletores
	// sobre as passagens laterais. So emissivo, sem luz de verdade (desempenho).
	constexpr float EST_LUZ_CALHA_DY = 0.35f, EST_LUZ_DY = 0.7f, EST_LUZ_FORCA = 2.5f;
	constexpr float EST_LUZ_OFFS[] = { 1.95f, EST_VAO - 1.95f };

	// Portas de correr (duas folhas que correm para a direita, longe da subida da irrigacao em PortaX - 2,4 m).
	constexpr float EST_PORTA_MEIA = 1.4f, EST_PORTA_ALTURA = 3.f, EST_FOLHA_LARG = 1.42f, EST_FOLHA_ALT = 2.9f;
	constexpr float EST_PORTA_RAIO = 450.f;               // cm: abre com o jogador a menos disso
	constexpr float EST_PORTA_VEL = 0.9f;                 // fracao do curso por segundo

	// Exaustores no fundo (um por vao).
	constexpr float EST_EXAUSTOR_LADO = 1.3f, EST_EXAUSTOR_Y = 2.6f, EST_EXAUSTOR_FUNDO = 0.45f;
	constexpr float EST_HELICE_VEL = 720.f;               // graus por segundo ligado
	constexpr float EST_HELICE_ACEL = 1.4f;               // rapidez para acelerar e parar
	constexpr float EST_HELICE_RAIO = 4500.f;             // cm: longe disso a helice nao e atualizada
	constexpr float EST_LIGA_EXAUSTOR = 9.5f, EST_DESLIGA_EXAUSTOR = 17.5f;
	constexpr float EST_SOM_RAIO = 3500.f;

	// Termo-higrometros.
	constexpr float EST_VISOR_RAIO = 2500.f, EST_VISOR_INTERVALO = 1.f, EST_VISOR_AMPLITUDE = 6.f;

	// Caminhos de fora (a Paisagem faz o passeio de concreto em z -24 a -20,8 e a estrada de cascalho x 14 a 20).
	// A rua de servico do leste fica entre o tronco leste da irrigacao (z -30) e a doca (que vai ate z -28).
	constexpr float EST_PASSEIO_Z = -24.f;
	constexpr float EST_SERVICO_Z0 = -29.8f, EST_SERVICO_Z1 = -28.2f, EST_SERVICO_X0 = 13.f, EST_SERVICO_X1 = 40.5f;
	constexpr float EST_ESTRADA_X0 = 14.f, EST_ESTRADA_X1 = 20.f, EST_ESTRADA_FIM_Z = -26.f;
	constexpr float EST_CORREDOR_X = 22.75f, EST_CORREDOR_LARG = 1.5f, EST_CORREDOR_FIM_Z = -72.8f;

	// Frente de cada estufa nova: calcada na porta, canteiro e placa grande a direita (a irrigacao sobe a esquerda).
	constexpr float EST_CALCADA_LARG = 3.6f, EST_CALCADA_FUNDO = 1.2f, EST_CAMINHO_LARG = 2.4f;
	// Canteiro de 0,8 m de fundo (parede de 8 cm): cabe samambaia sem as folhas passarem pela parede (EncaixePlanta).
	constexpr float EST_CANTEIRO_DX = 3.1f, EST_CANTEIRO_W = 2.4f, EST_CANTEIRO_D = 0.8f, EST_CANTEIRO_DZ = 1.0f;
	constexpr float EST_PLACA_DX = 3.0f, EST_PLACA_DZ = 2.2f, EST_PLACA_W = 2.8f, EST_PLACA_H = 1.1f, EST_PLACA_Y = 1.8f;

	const TCHAR* const EST_GALV = TEXT("#c4c8c6");      // aco galvanizado
	constexpr float EST_TABUA_CHAO_ALT = 0.08f;         // m: borda de tabua do canteiro no chao (era 0,14: folhas passavam)

	// Lotes para estufas novas no fundo do terreno (x -40 a 46, z -118 a -226): 3 colunas de 28 m e 2 filas.
	// Cada fila tem na frente uma faixa de 3,4 m (calcada, canteiro, cavalete da irrigacao e placa) e uma avenida
	// de cascalho de 3,6 m; um caminho desce do passeio entre a Estufa 1 e a Estufa 4 ate a primeira avenida e
	// outro liga as duas avenidas entre as colunas 2 e 3. Encanamentos.cpp usa as mesmas medidas (ENC_LOTE_*).
	constexpr int32 EST_LOTES_COLUNAS = 3, EST_LOTES_FILAS = 2, EST_N_LOTES = EST_LOTES_COLUNAS * EST_LOTES_FILAS;
	constexpr float EST_LOTE_X0 = -40.f, EST_LOTE_LARG = 28.f;
	constexpr float EST_LOTE_FRENTE_Z[] = { -125.f, -170.5f };   // frente (porta) das estufas de cada fila
	static_assert(static_cast<int32>(UE_ARRAY_COUNT(EST_LOTE_FRENTE_Z)) == EST_LOTES_FILAS, "EST_LOTE_FRENTE_Z");
	constexpr float EST_LOTE_FAIXA = 3.4f;                // da frente da estufa ate a avenida
	constexpr float EST_AVENIDA_LARG = 3.6f;
	constexpr float EST_AVENIDA_X0 = -41.f, EST_AVENIDA_X1 = 47.f;
	constexpr float EST_ACESSO_X = 10.f, EST_CONECTOR_X = 16.f, EST_ACESSO_LARG = 1.4f;
	constexpr float EST_LOTE_FITA_MEIA = 13.2f;           // meia largura da area demarcada
	constexpr float EST_LOTE_FUNDO = 37.5f;               // a fita vai ate isso atras da frente
	constexpr float EST_ESTACA_PASSO = 4.f, EST_FITA_PASSO = 0.5f, EST_FITA_Y = 0.85f;
	constexpr float EST_PLACA_LOTE_DZ = 2.4f, EST_PLACA_LOTE_Y = 1.6f, EST_PLACA_LOTE_W = 2.6f, EST_PLACA_LOTE_H = 1.4f;

	/** Tipos de estufa que o jogador pode construir num lote (R troca na placa). */
	struct FEstTipoLote
	{
		const TCHAR* Nome;       // texto da dica e dos avisos
		const TCHAR* Titulo;     // texto da placa da estufa
		int32 Vaos;
		float Comprimento;
		float Pe, Flecha;
		int32 NiveisVaral;
		bool bNebulizacao;
		float Preco;
		const TCHAR* CorPlaca;
		int32 NK;                // vasos no comprimento do modulo (3 na largura)
	};
	const FEstTipoLote EST_TIPOS_LOTE[] = {
		{ TEXT("pequena"), TEXT("PEQUENA"), 1, 24.f, 5.f, 2.f, 1, false, 9000.f, TEXT("#00897b"), 5 },
		{ TEXT("padrao"), TEXT("PADRAO"), 2, 30.f, EST_PE, EST_FLECHA, 2, false, 18000.f, TEXT("#2e7d32"), 5 },
		{ TEXT("grande e alta"), TEXT("GRANDE E ALTA"), 3, 36.f, 7.f, 2.8f, 2, true, 32000.f, TEXT("#1565c0"), 4 },
	};
	constexpr int32 EST_N_TIPOS = static_cast<int32>(UE_ARRAY_COUNT(EST_TIPOS_LOTE));
	constexpr int32 EST_TIPO_INICIAL = 1;

	float EstAlturaArco(const FEstPlano& P, float T01) { return P.Pe + P.Flecha * FMath::Sin(UE_PI * T01); }
	float EstCortinaTopo(const FEstPlano& P) { return P.Pe - EST_FAIXA_FILME; }
	float EstRoloY(const FEstPlano& P) { return EstCortinaTopo(P) + EST_ROLO_ACIMA; }

	FVector EstU(float X, float Y, float Z) { return AMundoFlor::U(X, Y, Z); }

	/** Cilindro basico (1 m) esticado de A ate B (cm). */
	FTransform EstCilindro(const FVector& A, const FVector& B, float RaioM)
	{
		const FVector D = B - A;
		const double Comp = D.Size();
		const FQuat Giro = Comp > KINDA_SMALL_NUMBER ? FRotationMatrix::MakeFromZ(D / Comp).ToQuat() : FQuat::Identity;
		return FTransform(Giro, (A + B) * 0.5, FVector(RaioM * 2.f, RaioM * 2.f, static_cast<float>(Comp / 100.0)));
	}

	bool EstLoteValido(int32 Lote) { return Lote >= 0 && Lote < EST_N_LOTES; }
	float EstLoteCentroX(int32 Lote) { return EST_LOTE_X0 + EST_LOTE_LARG * (Lote % EST_LOTES_COLUNAS + 0.5f); }
	float EstLoteFrenteZ(int32 Lote) { return EST_LOTE_FRENTE_Z[FMath::Clamp(Lote / EST_LOTES_COLUNAS, 0, EST_LOTES_FILAS - 1)]; }
	float EstAvenidaZ(float FrenteZ) { return FrenteZ + EST_LOTE_FAIXA + EST_AVENIDA_LARG * 0.5f; }

	/** R$ 18.000 */
	FString EstReais(float Valor)
	{
		const int32 V = FMath::RoundToInt(Valor);
		return V >= 1000 ? FString::Printf(TEXT("R$ %d.%03d"), V / 1000, V % 1000) : FString::Printf(TEXT("R$ %d"), V);
	}

	/** Altura onde o vaso apoia (topo do tampo) para cada tipo de bancada. */
	float EstTampo(EEstBancada B)
	{
		switch (B)
		{
		case EEstBancada::Alta: return 1.0f;
		case EEstBancada::Madeira: return 0.8f;
		case EEstBancada::Chao: return 0.045f;
		default: return 0.815f;
		}
	}

	/** Inicio das bancadas (z) e quantos modulos de 3 m cabem ate o corredor da frente. */
	void EstFaixa(const FEstPlano& P, float& Z0, int32& NMod)
	{
		Z0 = P.FrenteZ - P.Comprimento + EST_MARGEM;
		NMod = FMath::FloorToInt((P.FrenteZ - EST_CORREDOR - Z0) / EST_MODULO);
	}

	/** Tamanho de letra (cm) para o texto caber na largura (m). */
	float EstTamanhoTexto(const FString& T, float LarguraM, float Maximo)
	{
		return FMath::Min(Maximo, LarguraM * 100.f / (FMath::Max(1, T.Len()) * 0.62f));
	}

	/** As seis estufas. A Estufa 1 vem primeiro (o save guarda os vasos pelo indice do lugar). */
	TArray<FEstPlano> EstPlanos()
	{
		TArray<FEstPlano> Lista;

		// Estufa 1: principal e mista (a de sempre: 8 linhas de bancada e varais no corredor central).
		{
			FEstPlano E;
			E.Numero = 1;
			E.Titulo = TEXT("PRINCIPAL - MISTA");
			E.MinX = -8.f;
			E.Vaos = 2;
			E.FrenteZ = -24.f;
			E.Comprimento = 36.f;
			E.VaoPorta = 1;
			E.bEstufa1 = true;
			E.Semente = 11;
			E.Linhas = {
				{ TEXT("rosa"), TEXT("Rosa"), TEXT("#d7263d"), 4, 10, 0.29f, 0.29f, 1, 2 },
				{ TEXT("gerbera"), TEXT("Gerbera"), TEXT("#f46036"), 4, 10, 0.29f, 0.29f, 1, 2 },
				{ TEXT("crisantemo"), TEXT("Crisantemo"), TEXT("#f2c12e"), 4, 10, 0.29f, 0.29f, 1, 2 },
				{ TEXT("orquidea"), TEXT("Orquidea"), TEXT("#8e44ad"), 4, 10, 0.29f, 0.29f, 1, 2 },
				{ TEXT("kalanchoe"), TEXT("Kalanchoe"), TEXT("#e86fa6"), 4, 10, 0.29f, 0.29f, 1, 1 },
				{ TEXT("samambaia_media"), TEXT("Samambaia media"), TEXT("#2e8b57"), 4, 10, 0.29f, 0.29f, 1, 2 },
				{ TEXT("violeta"), TEXT("Violeta"), TEXT("#6a4c93"), 4, 10, 0.29f, 0.29f, 1, 1 },
				{ TEXT("girassol"), TEXT("Girassol"), TEXT("#e0a800"), 4, 10, 0.29f, 0.29f, 1, 2 },
			};
			E.VaraisPorVao = 1;
			E.VasosPorVaral = 5;
			E.Pendentes = { TEXT("samambaia"), TEXT("renda_portuguesa"), TEXT("hera"), TEXT("fucsia") };
			E.Clima = FVector2D(24.f, 72.f);
			Lista.Add(E);
		}
		// Estufa 2: rosas de vaso (oeste, vao duplo).
		{
			FEstPlano E;
			E.Numero = 2;
			E.Titulo = TEXT("ROSAS");
			E.MinX = -40.f;
			E.Vaos = 2;
			E.FrenteZ = -34.f;
			E.Comprimento = 36.f;
			E.VaoPorta = 1;
			E.Semente = 21;
			const TCHAR* Cores[] = { TEXT("#c2185b"), TEXT("#d7263d"), TEXT("#e65100"), TEXT("#ad1457"), TEXT("#c62828"), TEXT("#880e4f"), TEXT("#d84315"), TEXT("#b71c1c") };
			for (const TCHAR* Tom : Cores) E.Linhas.Add(FEstLinha{ TEXT("rosa"), TEXT("Rosa"), Tom, 3, 5, 0.36f, 0.58f, 1, 1 });
			E.Sombrite = 0.35f;
			E.CorPlaca = TEXT("#c2185b");
			E.PisoHex = TEXT("#4a4c48");
			E.CaminhoAteZ = EST_PASSEIO_Z;
			E.CanteiroFrente = { TEXT("rosa"), TEXT("kalanchoe"), TEXT("begonia") };
			E.Clima = FVector2D(23.f, 68.f);
			Lista.Add(E);
		}
		// Estufa 3: orquideas, anturios e violetas (mais sombra, tela aluminizada, bancadas altas, nebulizacao).
		{
			FEstPlano E;
			E.Numero = 3;
			E.Titulo = TEXT("ORQUIDEAS");
			E.MinX = -20.f;
			E.Vaos = 1;
			E.FrenteZ = -34.f;
			E.Comprimento = 30.f;
			E.VaoPorta = 0;
			E.Bancada = EEstBancada::Alta;
			E.Semente = 31;
			E.Linhas = {
				{ TEXT("orquidea"), TEXT("Orquidea"), TEXT("#8e44ad"), 4, 5, 0.29f, 0.58f, 1, 1 },
				{ TEXT("anturio"), TEXT("Anturio"), TEXT("#c62828"), 4, 5, 0.29f, 0.58f, 1, 1 },
				{ TEXT("orquidea"), TEXT("Orquidea"), TEXT("#7b1fa2"), 4, 5, 0.29f, 0.58f, 1, 1 },
				{ TEXT("violeta"), TEXT("Violeta"), TEXT("#6a4c93"), 4, 10, 0.29f, 0.29f, 1, 1 },
			};
			E.Sombrite = 0.6f;
			E.CorSombrite = TEXT("#c5cacd");
			E.bAluminizada = true;
			E.bNebulizacao = true;
			E.CorPlaca = TEXT("#7b1fa2");
			E.PisoHex = TEXT("#4a4c48");
			E.CaminhoAteZ = EST_PASSEIO_Z;
			E.CanteiroFrente = { TEXT("begonia"), TEXT("kalanchoe"), TEXT("gerbera") };
			E.Clima = FVector2D(22.f, 80.f);
			Lista.Add(E);
		}
		// Estufa 4: folhagens e samambaias (bancadas e tres varais de pendentes por vao).
		{
			FEstPlano E;
			E.Numero = 4;
			E.Titulo = TEXT("FOLHAGENS E SAMAMBAIAS");
			E.MinX = 12.f;
			E.Vaos = 1;
			E.FrenteZ = -34.f;
			E.Comprimento = 30.f;
			E.VaoPorta = 0;
			E.Semente = 41;
			E.Linhas = {
				{ TEXT("samambaia_media"), TEXT("Samambaia media"), TEXT("#2e7d32"), 4, 5, 0.29f, 0.58f, 1, 1 },
				{ TEXT("begonia"), TEXT("Begonia"), TEXT("#d81b60"), 4, 8, 0.29f, 0.36f, 1, 1 },
				{ TEXT("samambaia_media"), TEXT("Samambaia media"), TEXT("#388e3c"), 4, 5, 0.29f, 0.58f, 1, 1 },
				{ TEXT("begonia"), TEXT("Begonia"), TEXT("#c2185b"), 4, 8, 0.29f, 0.36f, 1, 1 },
			};
			E.VaraisPorVao = 3;
			E.VasosPorVaral = 5;
			E.Pendentes = { TEXT("samambaia"), TEXT("renda_portuguesa"), TEXT("hera"), TEXT("fucsia") };
			E.Sombrite = 0.6f;
			E.CorPlaca = TEXT("#2e7d32");
			E.PisoHex = TEXT("#4a4c48");
			E.CaminhoAteZ = EST_SERVICO_Z0;
			E.CanteiroFrente = { TEXT("begonia"), TEXT("samambaia_media") };
			E.Clima = FVector2D(22.f, 82.f);
			Lista.Add(E);
		}
		// Estufa 5: girassois e flores de corte em canteiros no chao (vao duplo, porta do lado da estrada).
		{
			FEstPlano E;
			E.Numero = 5;
			E.Titulo = TEXT("GIRASSOIS E FLORES DE CORTE");
			E.MinX = 24.f;
			E.Vaos = 2;
			E.FrenteZ = -34.f;
			E.Comprimento = 36.f;
			E.VaoPorta = 0;
			E.Bancada = EEstBancada::Chao;
			E.Semente = 51;
			const FEstLinha Girassol = { TEXT("girassol"), TEXT("Girassol"), TEXT("#e0a800"), 3, 4, 0.38f, 0.75f, 1, 1 };
			const FEstLinha Gerbera = { TEXT("gerbera"), TEXT("Gerbera"), TEXT("#f46036"), 3, 5, 0.36f, 0.58f, 1, 1 };
			const FEstLinha Crisantemo = { TEXT("crisantemo"), TEXT("Crisantemo"), TEXT("#d4a017"), 3, 5, 0.36f, 0.58f, 1, 1 };
			E.Linhas = { Girassol, Gerbera, Crisantemo, Girassol, Girassol, Crisantemo, Gerbera, Girassol };
			E.Sombrite = 0.25f;
			E.CorPlaca = TEXT("#f9a825");
			E.CorTextoPlaca = FColor(62, 39, 35);
			E.PisoHex = TEXT("#5a5048");
			E.CaminhoAteZ = EST_SERVICO_Z0;
			E.CanteiroFrente = { TEXT("girassol"), TEXT("gerbera"), TEXT("crisantemo") };
			E.Clima = FVector2D(25.f, 65.f);
			Lista.Add(E);
		}
		// Estufa 6: suculentas e cactos (atras, entre as estufas 4 e 5; mais sol, bancadas de madeira, brita).
		{
			FEstPlano E;
			E.Numero = 6;
			E.Titulo = TEXT("SUCULENTAS E CACTOS");
			E.MinX = 20.f;
			E.Vaos = 1;
			E.FrenteZ = -74.f;
			E.Comprimento = 30.f;
			E.VaoPorta = 0;
			E.Bancada = EEstBancada::Madeira;
			E.Semente = 61;
			E.Linhas = {
				{ TEXT("suculenta"), TEXT("Suculentas"), TEXT("#00897b"), 4, 6, 0.27f, 0.48f, 1, 1 },
				{ TEXT("kalanchoe"), TEXT("Kalanchoe"), TEXT("#e86fa6"), 4, 6, 0.29f, 0.48f, 1, 1 },
				{ TEXT("suculenta"), TEXT("Suculentas"), TEXT("#00796b"), 4, 6, 0.27f, 0.48f, 1, 1 },
				{ TEXT("kalanchoe"), TEXT("Kalanchoe"), TEXT("#d81b60"), 4, 6, 0.29f, 0.48f, 1, 1 },
			};
			E.Sombrite = 0.f;
			E.CorPlaca = TEXT("#00897b");
			E.PisoTextura = TEXT("cascalho_cor");
			E.PisoHex = TEXT("#e6e2d8");
			E.CanteiroFrente = { TEXT("kalanchoe"), TEXT("suculenta") };
			E.Clima = FVector2D(27.f, 50.f);
			Lista.Add(E);
		}
		return Lista;
	}

	/** Estufa mista construida pelo jogador num lote (mesmos construtores das fixas). Numero = ordem geral. */
	FEstPlano EstPlanoLote(int32 Lote, int32 Tipo, int32 Numero)
	{
		const FEstTipoLote& T = EST_TIPOS_LOTE[FMath::Clamp(Tipo, 0, EST_N_TIPOS - 1)];
		FEstPlano E;
		E.Numero = Numero;
		E.Titulo = FString::Printf(TEXT("LOTE %d - %s"), Lote + 1, T.Titulo);
		E.Vaos = T.Vaos;
		E.MinX = EstLoteCentroX(Lote) - T.Vaos * EST_VAO * 0.5f;
		E.FrenteZ = EstLoteFrenteZ(Lote);
		E.Comprimento = T.Comprimento;
		E.VaoPorta = T.Vaos / 2;
		E.Pe = T.Pe;
		E.Flecha = T.Flecha;
		E.NiveisVaral = T.NiveisVaral;
		E.bNebulizacao = T.bNebulizacao;
		E.Semente = 700 + Lote * 10 + Tipo;
		const FEstLinha Mistura[] = {
			{ TEXT("rosa"), TEXT("Rosa"), TEXT("#d7263d"), 3, T.NK, 0.36f, 2.9f / T.NK, 1, 1 },
			{ TEXT("gerbera"), TEXT("Gerbera"), TEXT("#f46036"), 3, T.NK, 0.36f, 2.9f / T.NK, 1, 1 },
			{ TEXT("crisantemo"), TEXT("Crisantemo"), TEXT("#f2c12e"), 3, T.NK, 0.36f, 2.9f / T.NK, 1, 1 },
			{ TEXT("orquidea"), TEXT("Orquidea"), TEXT("#8e44ad"), 3, T.NK, 0.36f, 2.9f / T.NK, 1, 1 },
			{ TEXT("kalanchoe"), TEXT("Kalanchoe"), TEXT("#e86fa6"), 3, T.NK, 0.36f, 2.9f / T.NK, 1, 1 },
			{ TEXT("begonia"), TEXT("Begonia"), TEXT("#d81b60"), 3, T.NK, 0.36f, 2.9f / T.NK, 1, 1 },
			{ TEXT("anturio"), TEXT("Anturio"), TEXT("#c62828"), 3, T.NK, 0.36f, 2.9f / T.NK, 1, 1 },
			{ TEXT("violeta"), TEXT("Violeta"), TEXT("#6a4c93"), 3, T.NK, 0.36f, 2.9f / T.NK, 1, 1 },
		};
		const int32 NMistura = static_cast<int32>(UE_ARRAY_COUNT(Mistura));
		for (int32 l = 0; l < T.Vaos * 4; l++) E.Linhas.Add(Mistura[(l + Lote) % NMistura]);
		E.VaraisPorVao = 1;
		E.VasosPorVaral = 5;
		E.Pendentes = { TEXT("samambaia"), TEXT("renda_portuguesa"), TEXT("hera"), TEXT("fucsia") };
		E.CorPlaca = T.CorPlaca;
		E.PisoHex = TEXT("#4a4c48");
		E.CaminhoAteZ = E.FrenteZ + EST_LOTE_FAIXA;
		E.CanteiroFrente = { TEXT("gerbera"), TEXT("kalanchoe"), TEXT("begonia") };
		E.Clima = FVector2D(24.f, 70.f);
		return E;
	}
}

AEstufas::AEstufas()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	M = nullptr;
	BaseFilme = nullptr;
	BaseTela = nullptr;
}

void AEstufas::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	BaseFilme = M->MaterialPorNome(TEXT("M_EstFilme"));
	BaseTela = M->MaterialPorNome(TEXT("M_EstTela"));
	for (const FEstPlano& P : EstPlanos()) CriarEstufa(P);
	CriarRuaServico();
	CriarLotes();
}

// ======================= animacao (so portas, helices e visores perto do jogador) =======================

void AEstufas::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M) return;
	const APawn* Jog = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Jog) return;
	const FVector Onde = Jog->GetActorLocation();
	AnimarPortas(Onde, Dt);
	AnimarExaustores(Onde, Dt);
	AtualizarVisores(Onde, Dt);
}

void AEstufas::AnimarPortas(const FVector& Jogador, float Dt)
{
	for (int32 p = 0; p < PortaCentro.Num(); p++)
	{
		const bool bPerto = FVector::DistSquared2D(Jogador, PortaCentro[p]) < FMath::Square(EST_PORTA_RAIO);
		const float Alvo = bPerto ? 1.f : 0.f;
		float& Ab = PortaAbertura[p];
		if (Ab == Alvo) continue;
		Ab = FMath::FInterpConstantTo(Ab, Alvo, Dt, EST_PORTA_VEL);
		const float Suave = FMath::InterpEaseInOut(0.f, 1.f, Ab, 2.f);
		for (int32 f = 0; f < 2; f++)
		{
			const int32 i = p * 2 + f;
			if (FolhasPorta.IsValidIndex(i) && FolhasPorta[i])
				FolhasPorta[i]->SetRelativeLocation(FolhaFechada[i] + FVector(0.f, FolhaCurso[i] * Suave, 0.f));
		}
	}
}

void AEstufas::AnimarExaustores(const FVector& Jogador, float Dt)
{
	const float Hora = M->HoraDoDia();
	const bool bLigado = Hora >= EST_LIGA_EXAUSTOR && Hora < EST_DESLIGA_EXAUSTOR;
	const float Alvo = bLigado ? EST_HELICE_VEL : 0.f;
	for (int32 i = 0; i < Helices.Num(); i++)
	{
		USceneComponent* Eixo = Helices[i];
		if (!Eixo || FVector::DistSquared(Jogador, Eixo->GetComponentLocation()) > FMath::Square(EST_HELICE_RAIO)) continue;
		HeliceVel[i] = FMath::FInterpTo(HeliceVel[i], Alvo, Dt, EST_HELICE_ACEL);
		if (HeliceVel[i] < 1.f) continue;
		HeliceAngulo[i] = FMath::Fmod(HeliceAngulo[i] + HeliceVel[i] * Dt, 360.f);
		Eixo->SetRelativeRotation(FRotator(0.f, 0.f, HeliceAngulo[i]));
	}
	for (int32 s = 0; s < SonsExaustor.Num(); s++)
	{
		UAudioComponent* A = SonsExaustor[s];
		if (!A) continue;
		const bool bTocar = bLigado && FVector::DistSquared(Jogador, PosSomExaustor[s]) < FMath::Square(EST_SOM_RAIO);
		if (bTocar && !A->IsPlaying()) A->Play();
		else if (!bTocar && A->IsPlaying()) A->Stop();
	}
}

void AEstufas::AtualizarVisores(const FVector& Jogador, float Dt)
{
	ProxVisor -= Dt;
	if (ProxVisor > 0.f) return;
	ProxVisor = EST_VISOR_INTERVALO;
	// Dia quente as 14h e madrugada fria; umidade sobe quando esfria. Um tremor pequeno para parecer medido.
	const float Onda = FMath::Cos((M->HoraDoDia() - 14.f) / 24.f * 2.f * UE_PI);
	const float Agora = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	for (int32 i = 0; i < Visores.Num(); i++)
	{
		UTextRenderComponent* V = Visores[i];
		if (!V || FVector::DistSquared(Jogador, V->GetComponentLocation()) > FMath::Square(EST_VISOR_RAIO)) continue;
		const float Fase = static_cast<float>(i);
		const float Temp = static_cast<float>(VisorClima[i].X) + EST_VISOR_AMPLITUDE * Onda + 0.3f * FMath::Sin(Agora * 0.13f + Fase);
		const float Umid = FMath::Clamp(static_cast<float>(VisorClima[i].Y) - 2.4f * EST_VISOR_AMPLITUDE * Onda + 1.5f * FMath::Sin(Agora * 0.11f + Fase * 2.f), 30.f, 98.f);
		V->SetText(FText::FromString(FString::Printf(TEXT("%.1f C\n%d%% UR"), Temp, FMath::RoundToInt(Umid))));
	}
}

// ======================= utilitarios =======================

UMaterialInterface* AEstufas::FilmeEst(const FString& Tom, float Opacidade, float Brilho, float Rug)
{
	if (!BaseFilme) return M->Filme(Tom, Opacidade);
	const FString K = FString::Printf(TEXT("filme|%s|%.2f|%.2f|%.2f"), *Tom, Opacidade, Brilho, Rug);
	if (UMaterialInterface** Achado = CacheEst.Find(K)) return *Achado;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(BaseFilme, this);
	D->SetVectorParameterValue(TEXT("Cor"), AMundoFlor::HexCor(Tom));
	D->SetScalarParameterValue(TEXT("Opacidade"), Opacidade);
	D->SetScalarParameterValue(TEXT("Brilho"), Brilho);
	D->SetScalarParameterValue(TEXT("Rugosidade"), Rug);
	MateriaisEst.Add(D);
	CacheEst.Add(K, D);
	return D;
}

UMaterialInterface* AEstufas::TelaEst(const FString& Tom, float Passo)
{
	if (!BaseTela) return M->Cor(Tom, 0.55f, 0.55f);
	const FString K = FString::Printf(TEXT("tela|%s|%.2f"), *Tom, Passo);
	if (UMaterialInterface** Achado = CacheEst.Find(K)) return *Achado;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(BaseTela, this);
	D->SetVectorParameterValue(TEXT("Cor"), AMundoFlor::HexCor(Tom));
	D->SetScalarParameterValue(TEXT("Passo"), Passo);
	D->SetScalarParameterValue(TEXT("Rugosidade"), 0.45f);
	D->SetScalarParameterValue(TEXT("Metalico"), 0.75f);
	MateriaisEst.Add(D);
	CacheEst.Add(K, D);
	return D;
}

void AEstufas::Detalhe(float CX, float CY, float CZ, float SX, float SY, float SZ, UMaterialInterface* Mat, bool bSombra)
{
	// Peca sem colisao (e, por padrao, sem sombra): parafusos, etiquetas, perfis finos.
	M->Grupo(M->MalhaBasica(0), Mat, bSombra ? TEXT("est-det-s") : TEXT("est-det"), false, bSombra)
		->AddInstance(FTransform(FRotator::ZeroRotator, AMundoFlor::U(CX, CY, CZ), AMundoFlor::UT(SX, SY, SZ)));
}

void AEstufas::Peca(const FVector& CentroCm, const FRotator& Rot, const FVector& Escala, UMaterialInterface* Mat, int32 Malha, bool bSombra)
{
	M->Grupo(M->MalhaBasica(Malha), Mat, bSombra ? TEXT("est-peca-s") : TEXT("est-peca"), false, bSombra)
		->AddInstance(FTransform(Rot, CentroCm, Escala));
}

void AEstufas::Fio(const FVector& A, const FVector& B, float Raio, UMaterialInterface* Mat)
{
	// Como M->Tubo, mas sem sombra nem colisao (cabos, arames, mangueiras finas, contraventamentos).
	const FVector D = B - A;
	const float Comp = static_cast<float>(D.Size());
	if (Comp < 0.5f) return;
	const FRotator Rot = FRotationMatrix::MakeFromZ(D / Comp).Rotator();
	M->Grupo(M->MalhaBasica(1), Mat, TEXT("est-fio"), false, false)
		->AddInstance(FTransform(Rot, (A + B) * 0.5f, FVector(Raio * 2.f, Raio * 2.f, Comp / 100.f)));
}

UStaticMeshComponent* AEstufas::PecaMovel(USceneComponent* Pai, UStaticMesh* Malha, UMaterialInterface* Mat, const FVector& PosRel, const FRotator& RotRel, const FVector& Escala, bool bColisao, bool bSombra)
{
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->SetupAttachment(Pai ? Pai : RootComponent.Get());
	Comp->SetStaticMesh(Malha);
	if (Mat) Comp->SetMaterial(0, Mat);
	Comp->SetRelativeTransform(FTransform(RotRel, PosRel, Escala));
	Comp->SetCollisionProfileName(bColisao ? UCollisionProfile::BlockAllDynamic_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	Comp->SetGenerateOverlapEvents(false);
	Comp->SetCastShadow(bSombra);
	Comp->RegisterComponent();
	return Comp;
}

// ======================= estufa =======================

int32 AEstufas::CriarEstufa(const FEstPlano& P)
{
	const float MaxZ = P.FrenteZ, MinZ = P.FrenteZ - P.Comprimento;
	TArray<float> Xs, Zs;
	for (int32 k = 0; k <= P.Vaos; k++) Xs.Add(P.MinX + k * EST_VAO);
	for (float Z = MinZ; Z <= MaxZ + 0.01f; Z += EST_MODULO) Zs.Add(Z);
	const float PortaX = Xs[FMath::Clamp(P.VaoPorta, 0, P.Vaos - 1)] + EST_VAO / 2.f;
	float Z0 = 0.f;
	int32 NMod = 0;
	EstFaixa(P, Z0, NMod);
	const float ZFim = Z0 + NMod * EST_MODULO;
	// Estufa 1: placas logo atras do corredor da frente (como antes); nas outras, na ponta das bancadas.
	const float ZPlacas = P.bEstufa1 ? MaxZ - EST_CORREDOR + 0.2f : ZFim + 0.3f;

	CriarEstrutura(P, Xs, Zs, ZFim);
	CriarCobertura(P, Xs, PortaX);
	CriarZenital(P, Xs);
	CriarPorta(P, PortaX);
	CriarManivela(Xs[0], -1.f, MaxZ, EstRoloY(P));
	CriarManivela(Xs.Last(), 1.f, MaxZ, EstRoloY(P));
	for (int32 k = 0; k < P.Vaos; k++) CriarExaustor(Xs[k] + EST_VAO / 2.f, MinZ, EST_EXAUSTOR_Y);
	if (M->CarregarSom(TEXT("exaustor")))
	{
		const FVector PosSom = EstU((Xs[0] + Xs.Last()) / 2.f, EST_EXAUSTOR_Y, MinZ + 0.5f);
		if (UAudioComponent* A = M->Som(TEXT("exaustor"), PosSom, 0.45f, EST_SOM_RAIO, false))
		{
			SonsExaustor.Add(A);
			PosSomExaustor.Add(PosSom);
		}
	}

	// Lugares dos vasos: bancadas e depois varais (baixo e alto). Na Estufa 1 os lugares das bancadas e do
	// varal baixo saem na mesma ordem e com o mesmo sorteio de antes; os do varal alto vem depois.
	FRandomStream R(P.Semente);
	TArray<float> LinhasX;
	CriarBancadas(P, Xs, Z0, NMod, ZPlacas, R, LinhasX);
	CriarVarais(P, Xs, Z0, NMod, R);

	CriarPendurais(P, LinhasX);
	CriarLuminarias(P, Xs, Z0, ZFim);
	CriarAreaServico(P, PortaX, ZPlacas);
	CriarTermometro(P, PortaX);
	CriarArmadilhas(P, Xs, Z0, ZFim);
	CriarNebulizacao(P, Xs, Z0, ZFim);
	if (!P.bEstufa1) CriarFrente(P, PortaX);

	// Publica a estufa para a rede de irrigacao (Encanamentos) e outras etapas.
	FEstufaInfo Info;
	Info.Nome = FString::Printf(TEXT("Estufa %d"), P.Numero);
	Info.MinX = Xs[0];
	Info.MaxX = Xs.Last();
	Info.FrenteZ = MaxZ;
	Info.Comprimento = P.Comprimento;
	Info.PortaX = PortaX;
	Info.Linhas = LinhasX;
	Info.Z0 = Z0;
	Info.Z1 = P.bEstufa1 ? MaxZ - EST_CORREDOR : ZFim;
	return M->EstufasInfo.Add(Info);
}

void AEstufas::CriarEstrutura(const FEstPlano& P, const TArray<float>& Xs, const TArray<float>& Zs, float ZFim)
{
	const float MinX = Xs[0], MaxX = Xs.Last(), MinZ = Zs[0], MaxZ = Zs.Last();
	const float CX = (MinX + MaxX) / 2.f, CZ = (MinZ + MaxZ) / 2.f, W = MaxX - MinX, L = MaxZ - MinZ;
	const int32 Vaos = Xs.Num() - 1;
	const float Pe = P.Pe, YTirante = P.Pe - EST_TIRANTE_DY, Cortina = EstCortinaTopo(P);
	UMaterialInterface* Aco = M->Cor(EST_GALV, 0.4f, 0.8f);
	UMaterialInterface* Concreto = M->Cor(TEXT("#b9b5ad"), 0.9f);
	UMaterialInterface* Pvc = M->Cor(TEXT("#e9e7df"), 0.6f);

	// Piso: terra (ou rafia/brita) entre as bancadas, concreto na frente e nos corredores centrais.
	const float Frente = P.bEstufa1 ? EST_CORREDOR : MaxZ - ZFim;
	M->Piso(CX, CZ, W, L, M->Chao(P.PisoTextura, 1.5f, AMundoFlor::HexCor(P.PisoHex)), 0.025f);
	M->Piso(CX, MaxZ - Frente / 2.f, W, Frente, M->Chao(TEXT("concreto_cor"), 3.f), 0.03f);
	for (int32 k = 0; k < Vaos; k++)
		M->Piso(Xs[k] + EST_VAO / 2.f, MinZ + (L - Frente) / 2.f, 0.9f, L - Frente, M->Chao(TEXT("concreto_cor"), 3.f, AMundoFlor::HexCor(TEXT("#d8d4cc"))), 0.03f);

	// Pilares galvanizados sobre sapatas de concreto.
	for (float X : Xs)
		for (float Z : Zs)
		{
			M->Tubo(EstU(X, 0, Z), EstU(X, Pe, Z), EST_PILAR_R, Aco, true);
			Detalhe(X, 0.05f, Z, 0.3f, 0.1f, 0.3f, Concreto);
		}
	// Porticos: arco de 14 segmentos, tirante, trelica (montantes e diagonais entre tirante e arco)
	// e maos-francesas (pilar-tirante).
	for (float Z : Zs)
		for (int32 k = 0; k < Vaos; k++)
		{
			FVector Ant = EstU(Xs[k], Pe, Z);
			for (int32 i = 1; i <= EST_SEGMENTOS_ARCO; i++)
			{
				const float Uu = static_cast<float>(i) / EST_SEGMENTOS_ARCO;
				const FVector Pt = EstU(Xs[k] + Uu * EST_VAO, EstAlturaArco(P, Uu), Z);
				M->Tubo(Ant, Pt, 0.035f, Aco);
				Ant = Pt;
			}
			M->Tubo(EstU(Xs[k], YTirante, Z), EstU(Xs[k + 1], YTirante, Z), 0.022f, Aco);
			for (float Uu : { 0.25f, 0.5f, 0.75f })
				M->Tubo(EstU(Xs[k] + Uu * EST_VAO, YTirante, Z), EstU(Xs[k] + Uu * EST_VAO, EstAlturaArco(P, Uu) - 0.03f, Z), 0.016f, Aco);
			for (int32 Lado = 0; Lado < 2; Lado++)
			{
				const float UPe = Lado == 0 ? 0.25f : 0.75f, UTopo = Lado == 0 ? 0.4f : 0.6f;
				M->Tubo(EstU(Xs[k] + UPe * EST_VAO, YTirante, Z), EstU(Xs[k] + UTopo * EST_VAO, EstAlturaArco(P, UTopo) - 0.03f, Z), 0.014f, Aco);
			}
			M->Tubo(EstU(Xs[k], Pe - EST_MAO_FRANCESA, Z), EstU(Xs[k] + EST_MAO_FRANCESA, YTirante, Z), 0.02f, Aco);
			M->Tubo(EstU(Xs[k + 1], Pe - EST_MAO_FRANCESA, Z), EstU(Xs[k + 1] - EST_MAO_FRANCESA, YTirante, Z), 0.02f, Aco);
		}
	// Tercas no telhado (cumeeira e meia-agua) e travessas das paredes laterais (embaixo, no meio e onde a cortina encosta).
	for (int32 k = 0; k < Vaos; k++)
		for (float Uu : { 0.25f, 0.5f, 0.75f })
			M->Tubo(EstU(Xs[k] + Uu * EST_VAO, EstAlturaArco(P, Uu) - 0.03f, MinZ), EstU(Xs[k] + Uu * EST_VAO, EstAlturaArco(P, Uu) - 0.03f, MaxZ), 0.022f, Aco);
	for (float X : { MinX, MaxX })
		for (float Y : { EST_SAIA, EST_TRAVESSA_MEIO, Cortina })
			M->Tubo(EstU(X, Y, MinZ), EstU(X, Y, MaxZ), 0.022f, Aco);

	// Contraventamento nos dois vaos das pontas: X de cabo de aco nas paredes laterais e diagonais no telhado.
	if (Zs.Num() >= 2)
		for (int32 Ponta = 0; Ponta < 2; Ponta++)
		{
			const float Za = Ponta == 0 ? Zs[0] : Zs.Last();
			const float Zb = Ponta == 0 ? Zs[1] : Zs[Zs.Num() - 2];
			for (int32 Lado = -1; Lado <= 1; Lado += 2)
			{
				const float X = (Lado < 0 ? MinX : MaxX) - Lado * 0.06f;
				Fio(EstU(X, 0.5f, Za), EstU(X, Pe - 0.1f, Zb), 0.01f, Aco);
				Fio(EstU(X, 0.5f, Zb), EstU(X, Pe - 0.1f, Za), 0.01f, Aco);
			}
			for (int32 k = 0; k < Vaos; k++)
				for (float Ua : { 0.12f, 0.88f })
					Fio(EstU(Xs[k] + Ua * EST_VAO, EstAlturaArco(P, Ua) - 0.06f, Za), EstU(Xs[k] + 0.5f * EST_VAO, EstAlturaArco(P, 0.5f) - 0.06f, Zb), 0.012f, Aco);
		}

	// Calhas em U sobre cada linha de pilares, com condutor de PVC descendo nos fundos.
	UMaterialInterface* MatCalha = M->Cor(TEXT("#b8bcb9"), 0.35f, 0.85f);
	for (float X : Xs)
	{
		Detalhe(X, Pe + 0.02f, CZ - 0.15f, 0.32f, 0.025f, L + 0.3f, MatCalha, true);
		for (float S : { -0.15f, 0.15f }) Detalhe(X + S, Pe + 0.09f, CZ - 0.15f, 0.02f, 0.14f, L + 0.3f, MatCalha, true);
		M->Tubo(EstU(X, Pe + 0.02f, MinZ - 0.25f), EstU(X, 0.2f, MinZ - 0.25f), 0.05f, Pvc);
		M->Tubo(EstU(X, 0.2f, MinZ - 0.25f), EstU(X, 0.05f, MinZ - 0.5f), 0.05f, Pvc);
	}

	// Paredes laterais: saia preta, tela anti-inseto ate o alto da abertura, faixa de filme fixa ate a calha
	// e a cortina enrolada por fora logo acima da abertura.
	UMaterialInterface* Preto = M->Cor(TEXT("#1c1e1c"), 0.95f);
	UMaterialInterface* Tela = M->Filme(TEXT("#606460"), 0.18f);
	UMaterialInterface* FilmeParede = FilmeEst(TEXT("#eef0ea"), 0.5f, 0.5f, 0.3f);
	for (int32 Lado = -1; Lado <= 1; Lado += 2)
	{
		const float X = Lado < 0 ? MinX : MaxX;
		M->Tubo(EstU(X + Lado * 0.12f, EstRoloY(P), MinZ), EstU(X + Lado * 0.12f, EstRoloY(P), MaxZ), 0.11f, Preto);
		M->Grupo(M->MalhaBasica(0), Tela, TEXT("tela"), true, false)->AddInstance(FTransform(FRotator::ZeroRotator, EstU(X, Cortina / 2.f, CZ), AMundoFlor::UT(0.01f, Cortina, L)));
		M->Caixa(X, EST_SAIA / 2.f, CZ, 0.02f, EST_SAIA, L, Preto, TEXT(""), false);
		M->Grupo(M->MalhaBasica(0), FilmeParede, TEXT("oitao"), false, true)->AddInstance(FTransform(FRotator::ZeroRotator, EstU(X, Cortina + EST_FAIXA_FILME / 2.f, CZ), AMundoFlor::UT(0.015f, EST_FAIXA_FILME, L)));
	}
}

void AEstufas::CriarCobertura(const FEstPlano& P, const TArray<float>& Xs, float PortaX)
{
	const float MaxZ = P.FrenteZ, MinZ = P.FrenteZ - P.Comprimento;
	const float MinX = Xs[0], MaxX = Xs.Last(), CX = (MinX + MaxX) / 2.f, W = MaxX - MinX;
	const int32 Vaos = Xs.Num() - 1;
	const float Pe = P.Pe;

	// Filme difusor (procedural, um arco por vao, com o vao da janela zenital) e oitoes em leque.
	UMaterialInterface* MFilmeTeto = FilmeEst(TEXT("#f6f7f2"), 0.42f, 0.65f, 0.25f);
	{
		TArray<FVector> V, N;
		TArray<int32> T;
		for (int32 k = 0; k < Vaos; k++)
		{
			const int32 B = V.Num();
			for (int32 i = 0; i <= EST_SEGMENTOS_FILME; i++)
			{
				const float Uu = static_cast<float>(i) / EST_SEGMENTOS_FILME;
				const float Dy = P.Flecha * UE_PI * FMath::Cos(UE_PI * Uu) / EST_VAO;
				const FVector Nn = EstU(-Dy, 1.f, 0.f).GetSafeNormal();
				V.Add(EstU(Xs[k] + Uu * EST_VAO, EstAlturaArco(P, Uu) + 0.04f, MinZ));
				V.Add(EstU(Xs[k] + Uu * EST_VAO, EstAlturaArco(P, Uu) + 0.04f, MaxZ));
				N.Add(Nn);
				N.Add(Nn);
			}
			for (int32 i = 0; i < EST_SEGMENTOS_FILME; i++)
			{
				if (P.bZenital && i >= EST_ZENITAL_SEG0 && i < EST_ZENITAL_SEG0 + EST_ZENITAL_NSEG) continue;   // abertura da janela
				const int32 a = B + i * 2, b = a + 1, c = a + 2, d = a + 3;
				T.Append({ a, b, c, b, d, c });
			}
		}
		M->Procedural(V, T, N, MFilmeTeto, false, true);
	}
	for (float Z : { MinZ, MaxZ })
	{
		TArray<FVector> V, N;
		TArray<int32> T;
		for (int32 k = 0; k < Vaos; k++)
		{
			const int32 B = V.Num();
			V.Add(EstU(Xs[k] + EST_VAO / 2.f, Pe, Z));
			N.Add(FVector(1, 0, 0));
			for (int32 i = 0; i <= EST_SEGMENTOS_FILME; i++)
			{
				const float Uu = static_cast<float>(i) / EST_SEGMENTOS_FILME;
				V.Add(EstU(Xs[k] + Uu * EST_VAO, EstAlturaArco(P, Uu), Z));
				N.Add(FVector(1, 0, 0));
			}
			for (int32 i = 0; i < EST_SEGMENTOS_FILME; i++) T.Append({ B, B + 1 + i, B + 2 + i });
		}
		M->Procedural(V, T, N, MFilmeTeto, false, true);
	}

	// Parede da frente com o vao da porta (3 m; o oitao acima dela sobe ate a calha); fundo fechado (exaustores).
	UMaterialInterface* FilmeParede = FilmeEst(TEXT("#eef0ea"), 0.5f, 0.5f, 0.3f);
	UInstancedStaticMeshComponent* Oitao = M->Grupo(M->MalhaBasica(0), FilmeParede, TEXT("oitao"), true, true);
	const float Esq = PortaX - EST_PORTA_MEIA - MinX, Dir = MaxX - (PortaX + EST_PORTA_MEIA);
	Oitao->AddInstance(FTransform(FRotator::ZeroRotator, EstU(MinX + Esq / 2.f, Pe / 2.f, MaxZ), AMundoFlor::UT(Esq, Pe, 0.02f)));
	Oitao->AddInstance(FTransform(FRotator::ZeroRotator, EstU(MaxX - Dir / 2.f, Pe / 2.f, MaxZ), AMundoFlor::UT(Dir, Pe, 0.02f)));
	Oitao->AddInstance(FTransform(FRotator::ZeroRotator, EstU(CX, Pe / 2.f, MinZ), AMundoFlor::UT(W, Pe, 0.02f)));
	M->Grupo(M->MalhaBasica(0), FilmeParede, TEXT("oitao"), false, true)->AddInstance(FTransform(FRotator::ZeroRotator, EstU(PortaX, EST_PORTA_ALTURA + (Pe - EST_PORTA_ALTURA) / 2.f, MaxZ), AMundoFlor::UT(EST_PORTA_MEIA * 2.f, Pe - EST_PORTA_ALTURA, 0.02f)));

	// Sombrite (ou tela aluminizada) ondulado abaixo da calha; sem sombrite, ele fica recolhido junto da calha.
	const float YSombra = Pe - EST_SOMBRITE_DY;
	if (P.Sombrite > 0.f)
	{
		TArray<FVector> V, N;
		TArray<int32> T;
		for (int32 k = 0; k < Vaos; k++)
		{
			const int32 B = V.Num();
			for (int32 i = 0; i <= EST_SEGMENTOS_SOMBRITE; i++)
			{
				const float Uu = static_cast<float>(i) / EST_SEGMENTOS_SOMBRITE;
				const float Y = YSombra - 0.06f * FMath::Sin(Uu * UE_PI * 6.f);
				V.Add(EstU(Xs[k] + 0.1f + Uu * (EST_VAO - 0.2f), Y, MinZ + 0.1f));
				V.Add(EstU(Xs[k] + 0.1f + Uu * (EST_VAO - 0.2f), Y, MaxZ - 0.1f));
				N.Add(FVector(0, 0, 1));
				N.Add(FVector(0, 0, 1));
			}
			for (int32 i = 0; i < EST_SEGMENTOS_SOMBRITE; i++)
			{
				const int32 a = B + i * 2, b = a + 1, c = a + 2, d = a + 3;
				T.Append({ a, b, c, b, d, c });
			}
		}
		UMaterialInterface* MatSombra = P.bAluminizada ? FilmeEst(P.CorSombrite, P.Sombrite, 1.f, 0.2f) : M->Filme(P.CorSombrite, P.Sombrite);
		M->Procedural(V, T, N, MatSombra, false, true);
	}
	else
	{
		UMaterialInterface* Rolo = M->Cor(TEXT("#1a1c1a"), 0.95f);
		for (int32 k = 0; k < Vaos; k++)
			for (float O : { 0.35f, EST_VAO - 0.35f })
				M->Tubo(EstU(Xs[k] + O, Pe - 0.12f, MinZ + 0.1f), EstU(Xs[k] + O, Pe - 0.12f, MaxZ - 0.1f), 0.06f, Rolo);
	}
	// Trilho da tela: arames esticados de fundo a frente logo abaixo dela e o eixo do motorredutor na frente.
	UMaterialInterface* Arame = M->Cor(TEXT("#9a9e9c"), 0.45f, 0.7f);
	for (int32 k = 0; k < Vaos; k++)
		for (float Ut : EST_TRILHO_U)
			Fio(EstU(Xs[k] + Ut * EST_VAO, YSombra - EST_TRILHO_DY, MinZ + 0.05f), EstU(Xs[k] + Ut * EST_VAO, YSombra - EST_TRILHO_DY, MaxZ - 0.05f), 0.004f, Arame);
	UMaterialInterface* Aco = M->Cor(EST_GALV, 0.4f, 0.8f);
	const float ZEixo = MaxZ - 0.25f, YEixo = Pe - EST_EIXO_TELA_DY;
	Fio(EstU(MinX + 0.1f, YEixo, ZEixo), EstU(MaxX - 0.1f, YEixo, ZEixo), 0.02f, Aco);
	Detalhe(MinX + 0.25f, YEixo, ZEixo, 0.3f, 0.26f, 0.22f, M->Cor(TEXT("#3a3d3b"), 0.6f, 0.4f), true);   // motorredutor
}

void AEstufas::CriarZenital(const FEstPlano& P, const TArray<float>& Xs)
{
	// Aba de filme num quadro de aluminio, articulada na cumeeira, aberta por cremalheiras num eixo motorizado.
	if (!P.bZenital) return;
	const float MaxZ = P.FrenteZ, MinZ = P.FrenteZ - P.Comprimento;
	UMaterialInterface* MFilmeTeto = FilmeEst(TEXT("#f6f7f2"), 0.42f, 0.65f, 0.25f);
	UMaterialInterface* Alu = M->Cor(TEXT("#d9dcdc"), 0.35f, 0.85f);
	UMaterialInterface* Aco = M->Cor(EST_GALV, 0.4f, 0.8f);
	UMaterialInterface* Motor = M->Cor(TEXT("#3a3d3b"), 0.6f, 0.4f);
	const float U0 = static_cast<float>(EST_ZENITAL_SEG0) / EST_SEGMENTOS_FILME;
	const float U1 = static_cast<float>(EST_ZENITAL_SEG0 + EST_ZENITAL_NSEG) / EST_SEGMENTOS_FILME;
	const float Ang = FMath::DegreesToRadians(EST_ZENITAL_ANG);
	const float Cs = FMath::Cos(Ang), Sn = FMath::Sin(Ang);
	TArray<FVector> V, N;
	TArray<int32> T;
	for (int32 k = 0; k + 1 < Xs.Num(); k++)
	{
		// Dobradica na cumeeira; a aba fechada iria ate a borda da abertura (e um beiral), girada para cima.
		const float HX = Xs[k] + U0 * EST_VAO, HY = EstAlturaArco(P, U0) + 0.06f;
		const float BX = Xs[k] + U1 * EST_VAO, BY = EstAlturaArco(P, U1) + 0.04f;
		const float DX = BX - HX + EST_ZENITAL_BEIRAL, DY = BY - HY;
		const float OX = DX * Cs - DY * Sn, OY = DX * Sn + DY * Cs;
		const float EX = HX + OX, EY = HY + OY;
		const FVector Nn = EstU(-OY, OX, 0.f).GetSafeNormal();
		const int32 B = V.Num();
		V.Add(EstU(HX, HY, MinZ));
		V.Add(EstU(HX, HY, MaxZ));
		V.Add(EstU(EX, EY, MinZ));
		V.Add(EstU(EX, EY, MaxZ));
		for (int32 i = 0; i < 4; i++) N.Add(Nn);
		T.Append({ B, B + 1, B + 2, B + 1, B + 3, B + 2 });
		// Bochechas nas duas pontas (triangulo dobradica - borda do arco - borda da aba), nas duas faces.
		for (float Z : { MinZ, MaxZ })
		{
			const int32 C = V.Num();
			V.Add(EstU(HX, HY, Z));
			V.Add(EstU(BX, BY, Z));
			V.Add(EstU(EX, EY, Z));
			for (int32 i = 0; i < 3; i++) N.Add(FVector(1, 0, 0));
			T.Append({ C, C + 1, C + 2, C, C + 2, C + 1 });
		}
		// Quadro: perfil da dobradica e da borda livre.
		Fio(EstU(HX, HY, MinZ), EstU(HX, HY, MaxZ), 0.025f, Alu);
		Fio(EstU(EX, EY, MinZ), EstU(EX, EY, MaxZ), 0.02f, Alu);
		// Eixo de acionamento sob a cumeeira e uma cremalheira com pinhao em cada portico.
		const float EixoX = Xs[k] + EST_CREMALHEIRA_U * EST_VAO, EixoY = EstAlturaArco(P, EST_CREMALHEIRA_U) - EST_EIXO_ZENITAL_DY;
		Fio(EstU(EixoX, EixoY, MinZ + 0.2f), EstU(EixoX, EixoY, MaxZ - 0.2f), 0.02f, Aco);
		for (float ZP = MinZ + EST_MODULO; ZP < MaxZ - 0.1f; ZP += EST_MODULO)
		{
			Fio(EstU(EixoX, EixoY - 0.05f, ZP), EstU(HX + OX * 0.6f, HY + OY * 0.6f, ZP), 0.012f, Aco);
			Detalhe(EixoX, EixoY, ZP, 0.08f, 0.12f, 0.08f, Motor);
		}
		Detalhe(EixoX, EixoY, MaxZ - 0.45f, 0.22f, 0.22f, 0.3f, Motor, true);   // motorredutor da janela
	}
	M->Procedural(V, T, N, MFilmeTeto, false, true);
}

void AEstufas::CriarPorta(const FEstPlano& P, float PortaX)
{
	const float Z = P.FrenteZ;
	UMaterialInterface* Aco = M->Cor(EST_GALV, 0.4f, 0.8f);
	UMaterialInterface* Alu = M->Cor(TEXT("#d9dcdc"), 0.35f, 0.85f);
	UMaterialInterface* Escuro = M->Cor(TEXT("#2a2a2a"), 0.5f, 0.3f);

	// Batentes, verga, trilho por fora (do vao ate a parede da direita) e guia no chao.
	for (float S : { -EST_PORTA_MEIA, EST_PORTA_MEIA }) M->Caixa(PortaX + S, EST_PORTA_ALTURA / 2.f, Z, 0.08f, EST_PORTA_ALTURA, 0.08f, Aco);
	M->Caixa(PortaX, EST_PORTA_ALTURA, Z, EST_PORTA_MEIA * 2.f + 0.1f, 0.1f, 0.1f, Aco);
	const float TrilhoIni = PortaX - EST_PORTA_MEIA - 0.1f, TrilhoFim = PortaX + EST_PORTA_MEIA + EST_FOLHA_LARG + 0.15f;
	Detalhe((TrilhoIni + TrilhoFim) / 2.f, EST_PORTA_ALTURA + 0.03f, Z + 0.16f, TrilhoFim - TrilhoIni, 0.05f, 0.07f, Aco, true);
	for (float X : { TrilhoIni + 0.05f, TrilhoFim - 0.05f }) Detalhe(X, EST_PORTA_ALTURA + 0.03f, Z + 0.08f, 0.04f, 0.04f, 0.16f, Aco);
	Detalhe((TrilhoIni + TrilhoFim) / 2.f, 0.012f, Z + 0.16f, TrilhoFim - TrilhoIni, 0.024f, 0.05f, M->Cor(TEXT("#555a58"), 0.6f, 0.6f));

	// Placa sobre a porta.
	M->Caixa(PortaX, 3.52f, Z + 0.07f, 3.6f, 0.72f, 0.04f, M->Cor(P.CorPlaca, 0.6f), TEXT(""), false);
	Detalhe(PortaX, 3.52f, Z + 0.06f, 3.7f, 0.8f, 0.02f, M->Cor(TEXT("#f4f4ef"), 0.6f));
	M->Texto(FString::Printf(TEXT("ESTUFA %d"), P.Numero), EstU(PortaX, 3.67f, Z + 0.1f), 0.f, 26.f, P.CorTextoPlaca);
	M->Texto(P.Titulo, EstU(PortaX, 3.34f, Z + 0.1f), 0.f, EstTamanhoTexto(P.Titulo, 3.3f, 17.f), P.CorTextoPlaca);

	// Duas folhas (filme em quadro de aluminio) que correm por fora para a direita e se empilham na parede:
	// a de fora anda o vao todo, a de dentro so meio vao (porta telescopica).
	UMaterialInterface* Painel = FilmeEst(TEXT("#e8eae4"), 0.55f, 0.6f, 0.3f);
	UStaticMesh* Cubo = M->MalhaBasica(0);
	UStaticMesh* Cilindro = M->MalhaBasica(1);
	PortaCentro.Add(EstU(PortaX, 0.f, Z));
	PortaAbertura.Add(0.f);
	const float Meia = EST_FOLHA_LARG * 50.f, Alt = EST_FOLHA_ALT * 100.f;   // cm
	for (int32 f = 0; f < 2; f++)
	{
		const bool bFora = f == 0;
		const float XFechada = PortaX + (bFora ? -EST_PORTA_MEIA / 2.f : EST_PORTA_MEIA / 2.f);
		const float Curso = bFora ? EST_PORTA_MEIA * 2.f + 0.05f : EST_PORTA_MEIA + 0.05f;
		const FVector Base = EstU(XFechada, 0.f, Z + (bFora ? 0.2f : 0.12f));
		USceneComponent* Folha = NewObject<USceneComponent>(this);
		Folha->SetMobility(EComponentMobility::Movable);
		Folha->SetupAttachment(RootComponent);
		Folha->SetRelativeLocation(Base);
		Folha->RegisterComponent();
		FolhasPorta.Add(Folha);
		FolhaFechada.Add(Base);
		FolhaCurso.Add(Curso * 100.f);

		UStaticMeshComponent* Vidro = PecaMovel(Folha, Cubo, Painel, FVector(0.f, 0.f, Alt / 2.f + 3.f), FRotator::ZeroRotator, FVector(0.02f, EST_FOLHA_LARG - 0.04f, EST_FOLHA_ALT - 0.06f), true, false);
		M->AdicionarDica(Vidro, TEXT("Porta de correr (abre sozinha quando voce chega perto)"));
		for (float S : { -1.f, 1.f })
			PecaMovel(Folha, Cubo, Alu, FVector(0.f, S * (Meia - 2.f), Alt / 2.f + 3.f), FRotator::ZeroRotator, FVector(0.04f, 0.04f, EST_FOLHA_ALT), false, false);
		for (float H : { 5.f, 110.f, Alt })
			PecaMovel(Folha, Cubo, Alu, FVector(0.f, 0.f, H), FRotator::ZeroRotator, FVector(0.04f, EST_FOLHA_LARG, 0.05f), false, false);
		// Puxador na borda que encontra a outra folha; roldanas penduradas no trilho.
		PecaMovel(Folha, Cubo, Escuro, FVector(bFora ? 3.f : -3.f, (bFora ? 1.f : -1.f) * (Meia - 12.f), 105.f), FRotator::ZeroRotator, FVector(0.03f, 0.03f, 0.32f), false, false);
		for (float S : { -1.f, 1.f })
			PecaMovel(Folha, Cilindro, Escuro, FVector(0.f, S * (Meia - 20.f), Alt + 12.f), FRotator(90.f, 0.f, 0.f), FVector(0.07f, 0.07f, 0.03f), false, false);
	}
}

void AEstufas::CriarManivela(float X, float Lado, float FrenteZ, float RoloY)
{
	// Catraca da cortina lateral: caixa de reducao no pilar da frente, eixo cardan ate o rolo e manivela.
	UMaterialInterface* Aco = M->Cor(EST_GALV, 0.4f, 0.8f);
	UMaterialInterface* Redutor = M->Cor(TEXT("#3a3d3b"), 0.6f, 0.4f);
	UMaterialInterface* Punho = M->Cor(TEXT("#c0282b"), 0.5f);
	const float GX = X + Lado * 0.16f, GY = 1.15f, GZ = FrenteZ - 0.7f;
	Detalhe(GX, GY, GZ, 0.12f, 0.2f, 0.16f, Redutor, true);
	Detalhe(X + Lado * 0.06f, GY, GZ, 0.12f, 0.06f, 0.06f, Aco);   // abracadeira no pilar
	Fio(EstU(GX, GY + 0.1f, GZ), EstU(X + Lado * 0.12f, RoloY, FrenteZ - 0.15f), 0.018f, Aco);
	const FVector A0 = EstU(GX + Lado * 0.06f, GY, GZ);
	const FVector A1 = EstU(GX + Lado * 0.12f, GY, GZ);
	const FVector A2 = EstU(GX + Lado * 0.12f, GY - 0.2f, GZ + 0.08f);
	const FVector A3 = EstU(GX + Lado * 0.24f, GY - 0.2f, GZ + 0.08f);
	Fio(A0, A1, 0.014f, Aco);
	Fio(A1, A2, 0.012f, Aco);
	Fio(A2, A3, 0.02f, Punho);
}

void AEstufas::CriarExaustor(float VX, float MinZ, float Y)
{
	UMaterialInterface* Aco = M->Cor(EST_GALV, 0.4f, 0.8f);
	UMaterialInterface* Escuro = M->Cor(TEXT("#2a2c2b"), 0.7f, 0.3f);
	const float Lado = EST_EXAUSTOR_LADO, Fundo = EST_EXAUSTOR_FUNDO, ZC = MinZ + Fundo / 2.f;
	const FString Dica = TEXT("Exaustor axial 50 pol (liga das 9h30 as 17h30)");
	// Moldura galvanizada.
	for (float S : { -1.f, 1.f })
	{
		M->Caixa(VX, Y + S * (Lado / 2.f - 0.03f), ZC, Lado, 0.06f, Fundo, Aco, Dica);
		M->Caixa(VX + S * (Lado / 2.f - 0.03f), Y, ZC, 0.06f, Lado - 0.12f, Fundo, Aco, Dica);
	}
	// Venezianas por fora (fecham com o exaustor parado; aqui ficam entreabertas).
	for (int32 i = 0; i < 6; i++)
		Peca(EstU(VX, Y - Lado / 2.f + 0.12f + i * 0.21f, MinZ - 0.06f), FRotator(-35.f, 0.f, 0.f), FVector(0.012f, Lado - 0.14f, 0.19f), Aco);
	for (float S : { -1.f, 1.f }) Detalhe(VX + S * (Lado / 2.f - 0.03f), Y, MinZ - 0.06f, 0.05f, Lado, 0.1f, Aco);
	// Grade de protecao por dentro.
	for (int32 i = 1; i < 6; i++)
	{
		const float O = -Lado / 2.f + i * Lado / 6.f;
		Detalhe(VX + O, Y, MinZ + Fundo + 0.01f, 0.012f, Lado - 0.1f, 0.012f, Escuro);
		Detalhe(VX, Y + O, MinZ + Fundo + 0.01f, Lado - 0.1f, 0.012f, 0.012f, Escuro);
	}
	// Motor no centro, preso por quatro bracos.
	Peca(EstU(VX, Y, MinZ + 0.1f), FRotator(90.f, 0.f, 0.f), FVector(0.26f, 0.26f, 0.18f), Escuro, 1);
	for (float SX : { -1.f, 1.f })
		for (float SY : { -1.f, 1.f })
			Fio(EstU(VX, Y, MinZ + 0.1f), EstU(VX + SX * (Lado / 2.f - 0.08f), Y + SY * (Lado / 2.f - 0.08f), MinZ + 0.1f), 0.012f, Aco);

	// Helice de 6 pas (gira no Tick).
	USceneComponent* Eixo = NewObject<USceneComponent>(this);
	Eixo->SetMobility(EComponentMobility::Movable);
	Eixo->SetupAttachment(RootComponent);
	Eixo->SetRelativeLocation(EstU(VX, Y, MinZ + 0.3f));
	Eixo->RegisterComponent();
	UMaterialInterface* Pa = M->Cor(TEXT("#8d9295"), 0.35f, 0.85f);
	UStaticMesh* Cubo = M->MalhaBasica(0);
	const FQuat Torcao(FVector::UpVector, FMath::DegreesToRadians(28.f));
	for (int32 b = 0; b < 6; b++)
	{
		const FQuat Giro(FVector::ForwardVector, FMath::DegreesToRadians(b * 60.f));
		PecaMovel(Eixo, Cubo, Pa, Giro.RotateVector(FVector(0.f, 0.f, 31.f)), (Giro * Torcao).Rotator(), FVector(0.012f, 0.2f, 0.5f), false, false);
	}
	PecaMovel(Eixo, M->MalhaBasica(1), Escuro, FVector::ZeroVector, FRotator(90.f, 0.f, 0.f), FVector(0.14f, 0.14f, 0.1f), false, false);
	Helices.Add(Eixo);
	HeliceAngulo.Add(0.f);
	HeliceVel.Add(0.f);
}

// ======================= bancadas e varais (lugares dos vasos) =======================

void AEstufas::CriarBancadas(const FEstPlano& P, const TArray<float>& Xs, float Z0, int32 NMod, float ZPlacas, FRandomStream& R, TArray<float>& LinhasX)
{
	const int32 Vaos = Xs.Num() - 1;
	for (int32 k = 0; k < Vaos; k++)
		for (float O : EST_LINHAS_VAO) LinhasX.Add(Xs[k] + O);
	if (P.Linhas.Num() == 0) return;
	const float Topo = EstTampo(P.Bancada);
	const float MeiaAltura = P.Bancada == EEstBancada::Chao ? 0.2f : 0.45f;
	const float ZFim = Z0 + NMod * EST_MODULO;
	for (int32 l = 0; l < LinhasX.Num(); l++)
	{
		const float LX = LinhasX[l];
		const FEstLinha& Ln = P.Linhas[l % P.Linhas.Num()];
		const FString Dica = FString::Printf(TEXT("Bancada de %s"), Ln.Nome);
		// Placa colorida na cabeceira de cada linha, na cor da flor.
		M->Placa(Ln.Nome, LX, ZPlacas, Ln.CorPlaca);
		if (P.Bancada == EEstBancada::Alta)
		{
			// Bancada movel: volante na cabeceira para abrir o corredor.
			Peca(EstU(LX, 0.6f, ZFim + 0.1f), FRotator(90.f, 0.f, 0.f), FVector(0.34f, 0.34f, 0.025f), M->Cor(TEXT("#c0282b"), 0.5f), 1, true);
			Fio(EstU(LX, 0.6f, ZFim - 0.05f), EstU(LX, 0.6f, ZFim + 0.12f), 0.015f, M->Cor(EST_GALV, 0.4f, 0.8f));
		}
		for (int32 m = 0; m < NMod; m++)
		{
			const float BZ = Z0 + EST_MODULO * (m + 0.5f);
			const FString NomeMod = P.bEstufa1
				? FString::Printf(TEXT("Bancada de %s (%d)"), Ln.Nome, m + 1)
				: FString::Printf(TEXT("Estufa %d - %s, linha %d (%d)"), P.Numero, Ln.Nome, l + 1, m + 1);
			const int32 Mod = M->NovoModulo(NomeMod, EstU(LX, Topo + 0.035f, BZ), AMundoFlor::UT(0.62f, MeiaAltura, 1.52f), false);
			CriarBancadaModulo(P, LX, BZ, Dica, Ln.CorPlaca);
			for (int32 i = 0; i < Ln.NI; i += Ln.PassoI)
				for (int32 kk = 0; kk < Ln.NK; kk += Ln.PassoK)
				{
					const float PX = LX + (i - (Ln.NI - 1) * 0.5f) * Ln.EspI + R.FRandRange(-0.02f, 0.02f);
					const float PZ = BZ + (kk - (Ln.NK - 1) * 0.5f) * Ln.EspK + R.FRandRange(-0.02f, 0.02f);
					M->Plantar(Ln.Especie, EstU(PX, Topo, PZ), R.FRandRange(0.f, 360.f), R.FRandRange(0.92f, 1.05f), Mod);
				}
		}
	}
}

void AEstufas::CriarBancadaModulo(const FEstPlano& P, float LX, float BZ, const FString& Dica, const TCHAR* CorLinha)
{
	UMaterialInterface* Aco = M->Cor(EST_GALV, 0.4f, 0.8f);
	UMaterialInterface* Branco = M->Cor(TEXT("#f4f4ef"), 0.6f);
	UMaterialInterface* Faixa = M->Cor(CorLinha, 0.7f);
	const float Topo = EstTampo(P.Bancada);
	if (P.Bancada == EEstBancada::Madeira)
	{
		// Ripas de madeira sobre vigas, com tela preta por baixo (a mira acha o modulo mesmo entre as ripas).
		UMaterialInterface* Ripa = M->Chao(TEXT("madeira_cor"), 0.6f, AMundoFlor::HexCor(TEXT("#d2a874")));
		UMaterialInterface* Viga = M->Cor(TEXT("#8a5a32"), 0.85f);
		M->Caixa(LX, Topo - 0.04f, BZ, 1.16f, 0.01f, 2.98f, M->Cor(TEXT("#1f201e"), 0.95f), Dica);
		UInstancedStaticMeshComponent* Ripas = M->Grupo(M->MalhaBasica(0), Ripa, TEXT("est-ripa"), false, true);
		for (int32 j = 0; j < 6; j++)
			Ripas->AddInstance(FTransform(FRotator::ZeroRotator, EstU(LX + (j - 2.5f) * 0.2f, Topo - 0.0125f, BZ), AMundoFlor::UT(0.16f, 0.025f, 2.98f)));
		for (float S : { -0.57f, 0.57f }) M->Caixa(LX + S, Topo - 0.08f, BZ, 0.05f, 0.11f, 3.f, Viga, TEXT(""), false);
		for (float SZ : { -1.4f, 0.f, 1.4f }) Detalhe(LX, Topo - 0.05f, BZ + SZ, 1.1f, 0.04f, 0.06f, Viga, true);
		for (float SX : { -0.52f, 0.52f })
		{
			for (float SZ : { -1.38f, 1.38f }) M->Caixa(LX + SX, (Topo - 0.1f) / 2.f, BZ + SZ, 0.07f, Topo - 0.1f, 0.07f, Viga);
			Detalhe(LX + SX, 0.25f, BZ, 0.04f, 0.08f, 2.7f, Viga, true);
		}
		Detalhe(LX + 0.6f, Topo - 0.08f, BZ + 1.15f, 0.006f, 0.05f, 0.09f, Branco);
		Detalhe(LX + 0.603f, Topo - 0.065f, BZ + 1.15f, 0.006f, 0.012f, 0.09f, Faixa);
		return;
	}
	if (P.Bancada == EEstBancada::Chao)
	{
		// Canteiro no chao: rafia preta (anti-mato) com borda de tabua; os vasos ficam direto no chao.
		UMaterialInterface* Tabua = M->Cor(TEXT("#8a6a45"), 0.9f);
		M->Caixa(LX, 0.03f, BZ, 1.2f, 0.02f, 3.f, M->Cor(TEXT("#232422"), 0.95f), Dica);
		// Tabua baixa (EST_TABUA_CHAO_ALT): as folhas de baixo das gerberas e girassois passam por cima, nao por dentro.
		for (float S : { -0.63f, 0.63f }) Detalhe(LX + S, EST_TABUA_CHAO_ALT / 2.f, BZ, 0.03f, EST_TABUA_CHAO_ALT, 3.f, Tabua, true);
		for (float S : { -1.5f, 1.5f }) Detalhe(LX, EST_TABUA_CHAO_ALT / 2.f, BZ + S, 1.29f, EST_TABUA_CHAO_ALT, 0.03f, Tabua, true);
		// Estaca com a etiqueta do lote.
		Detalhe(LX + 0.66f, 0.1f, BZ + 1.2f, 0.012f, 0.2f, 0.012f, Branco);
		Detalhe(LX + 0.66f, 0.22f, BZ + 1.2f, 0.008f, 0.07f, 0.1f, Branco);
		Detalhe(LX + 0.665f, 0.245f, BZ + 1.2f, 0.006f, 0.015f, 0.1f, Faixa);
		return;
	}
	// Galvanizada (normal ou alta): tampo de tela soldada, longarinas, travessas, pes com sapata e travamento.
	const float YT = Topo - 0.015f;
	M->Caixa(LX, YT, BZ, 1.2f, 0.03f, 3.f, TelaEst(TEXT("#a8ada8"), 5.f), Dica);
	for (float S : { -0.6f, 0.6f }) M->Caixa(LX + S, YT - 0.02f, BZ, 0.04f, 0.06f, 3.f, Aco, TEXT(""), false);
	for (float SZ : { -1.45f, 0.f, 1.45f }) Detalhe(LX, YT - 0.035f, BZ + SZ, 1.16f, 0.035f, 0.035f, Aco);
	for (float SX : { -0.55f, 0.55f })
	{
		for (float SZ : { -1.4f, 1.4f })
		{
			M->Tubo(EstU(LX + SX, 0, BZ + SZ), EstU(LX + SX, YT - 0.02f, BZ + SZ), 0.022f, Aco);
			Detalhe(LX + SX, 0.005f, BZ + SZ, 0.08f, 0.01f, 0.08f, Aco);
		}
		Fio(EstU(LX + SX, 0.22f, BZ - 1.4f), EstU(LX + SX, 0.22f, BZ + 1.4f), 0.013f, Aco);
	}
	// Etiqueta do lote presa na longarina.
	Detalhe(LX + 0.625f, YT - 0.04f, BZ + 1.15f, 0.006f, 0.05f, 0.09f, Branco);
	Detalhe(LX + 0.628f, YT - 0.025f, BZ + 1.15f, 0.006f, 0.012f, 0.09f, Faixa);
}

void AEstufas::CriarVarais(const FEstPlano& P, const TArray<float>& Xs, float Z0, int32 NMod, FRandomStream& R)
{
	// Varais de pendentes sobre os corredores, em ate dois niveis: o baixo (vasos a 2,4 m, a mao alcanca) e o alto
	// (pe-direito - 1,8 m, varal de roldana), com barra galvanizada pendurada no tirante e gotejo em cada vaso.
	if (P.VaraisPorVao <= 0 || P.Pendentes.Num() == 0 || P.VasosPorVaral <= 0) return;
	UMaterialInterface* Cabo = M->Cor(TEXT("#888888"), 0.5f, 0.6f);
	UMaterialInterface* Gotejo = M->Cor(TEXT("#1e1f1e"), 0.7f);
	UMaterialInterface* Pvc = M->Cor(TEXT("#ecebe4"), 0.55f);
	// Barra com colisao (fina e acima da cabeca): a mira bate nela e acha o modulo do varal para plantar.
	UInstancedStaticMeshComponent* Barras = M->Grupo(M->MalhaBasica(1), M->Cor(EST_GALV, 0.4f, 0.8f), TEXT("est-varal-barra"), true, false);
	const int32 Vaos = Xs.Num() - 1;
	// Na Estufa 1 o varal vai ate o corredor da frente (como antes); nas outras, ate a ponta das bancadas.
	const float ZCabo = P.bEstufa1 ? P.FrenteZ - EST_CORREDOR : Z0 + NMod * EST_MODULO;
	const float MinZ = P.FrenteZ - P.Comprimento;
	TArray<float> Offs;
	if (P.VaraisPorVao >= 3) Offs = { 1.95f, EST_VAO / 2.f, EST_VAO - 1.95f };
	else Offs = { EST_VAO / 2.f };
	TArray<float> Niveis = { EST_VARAL_BAIXO_Y };
	if (P.NiveisVaral >= 2) Niveis.Add(FMath::Min(P.Pe - EST_VARAL_ALTO_DY, EST_VARAL_ALTO_MAX));
	const float Passo = EST_MODULO / P.VasosPorVaral;
	for (int32 n = 0; n < Niveis.Num(); n++)
	{
		const float YBase = Niveis[n], YBarra = YBase + EST_VARAL_BARRA;
		// Pendurais: o nivel mais alto pende do tirante; cada nivel de baixo pende do de cima.
		const float YAcima = n + 1 < Niveis.Num() ? Niveis[n + 1] + EST_VARAL_BARRA : P.Pe - EST_TIRANTE_DY;
		for (int32 k = 0; k < Vaos; k++)
			for (int32 v = 0; v < Offs.Num(); v++)
			{
				const float VX = Xs[k] + Offs[v];
				Barras->AddInstance(EstCilindro(EstU(VX, YBarra, Z0), EstU(VX, YBarra, ZCabo), EST_VARAL_BARRA_R));
				Fio(EstU(VX, YBarra + EST_GOTEJO_DY, Z0), EstU(VX, YBarra + EST_GOTEJO_DY, ZCabo), 0.006f, Gotejo);
				for (float ZP = MinZ + EST_MODULO; ZP < ZCabo; ZP += EST_MODULO)
					if (ZP > Z0) Fio(EstU(VX, YAcima, ZP), EstU(VX, YBarra, ZP), 0.004f, Cabo);
				for (int32 m = 0; m < NMod; m++)
				{
					FString Nome;
					if (n == 0)
						Nome = P.bEstufa1
							? FString::Printf(TEXT("Varal de pendentes (%d)"), m + 1)
							: FString::Printf(TEXT("Estufa %d - varal %d (%d)"), P.Numero, k * Offs.Num() + v + 1, m + 1);
					else
						Nome = P.bEstufa1
							? FString::Printf(TEXT("Varal alto de pendentes, gotejo automatico (%d)"), m + 1)
							: FString::Printf(TEXT("Estufa %d - varal alto %d, gotejo automatico (%d)"), P.Numero, k * Offs.Num() + v + 1, m + 1);
					const int32 Mod = M->NovoModulo(Nome, EstU(VX, YBase + EST_VARAL_MODULO_DY, Z0 + EST_MODULO * m + 1.5f), AMundoFlor::UT(0.6f, 0.6f, 1.5f), false);
					for (int32 i = 0; i < P.VasosPorVaral; i++)
					{
						const float PZ = Z0 + EST_MODULO * m + Passo * (i + 0.5f);
						// Vasos pendurados alto e menores, para as folhas nao ficarem na altura dos olhos.
						const FVector Base = EstU(VX, YBase, PZ);
						M->Plantar(P.Pendentes[(k * 3 + v * 7 + m + i + n * 5) % P.Pendentes.Num()], Base, R.FRandRange(0.f, 360.f), 0.72f, Mod);
						for (int32 c = 0; c < 3; c++)
						{
							const float A = c / 3.f * 2.f * UE_PI;
							Fio(Base + FVector(FMath::Sin(A) * 9.f, FMath::Cos(A) * 9.f, 10.f), EstU(VX, YBarra - 0.04f, PZ), 0.004f, Cabo);
						}
						// Microtubo do gotejo ate a borda do vaso.
						Fio(EstU(VX, YBarra + EST_GOTEJO_DY, PZ + 0.04f), Base + FVector(4.f, 7.f, 13.f), 0.0025f, Gotejo);
					}
				}
			}
	}
	// Alimentacao do gotejo: sai do barrilete (acima da porta), corre por cima ate a ponta do varal e desce ate
	// o nivel de baixo (nada fica abaixo da porta de 3 m perto da entrada).
	const float ZB = P.FrenteZ - EST_BARRILETE_DENTRO;
	const float YTopo = FMath::Max(Niveis.Last() + EST_VARAL_BARRA + EST_GOTEJO_DY, EST_BARRILETE_Y);
	const float YFundo = Niveis[0] + EST_VARAL_BARRA + EST_GOTEJO_DY;
	for (int32 k = 0; k < Vaos; k++)
		for (float O : Offs)
		{
			const float VX = Xs[k] + O;
			Detalhe(VX, EST_BARRILETE_Y, ZB, 0.075f, 0.075f, 0.075f, Pvc);                     // te no barrilete
			if (YTopo > EST_BARRILETE_Y + 0.3f)
			{
				Fio(EstU(VX, EST_BARRILETE_Y, ZB), EstU(VX, YTopo, ZB), 0.01f, Gotejo);
				Detalhe(VX, EST_BARRILETE_Y + 0.22f, ZB, 0.05f, 0.1f, 0.05f, Gotejo);      // filtro e valvula do gotejo
			}
			else Detalhe(VX, EST_BARRILETE_Y, ZB - 0.25f, 0.05f, 0.05f, 0.1f, Gotejo);
			Fio(EstU(VX, YTopo, ZB), EstU(VX, YTopo, ZCabo), 0.01f, Gotejo);
			Fio(EstU(VX, YTopo, ZCabo), EstU(VX, YFundo, ZCabo), 0.008f, Gotejo);
		}
}

// ======================= area de servico, instrumentos e detalhes de dentro =======================

void AEstufas::CriarAreaServico(const FEstPlano& P, float PortaX, float ZPlacas)
{
	const float MinX = P.MinX, MaxX = P.MinX + P.Vaos * EST_VAO, Z = P.FrenteZ;
	TArray<FString> Plantas;
	for (const FEstLinha& Ln : P.Linhas)
		if (Plantas.Num() < 2) Plantas.AddUnique(FString(Ln.Especie));
	const int32 S0 = P.Semente * 100;
	if (P.bEstufa1)
	{
		// Frente rasa (as placas ficam em z -26,2): tudo encostado na parede da frente, longe da porta e da irrigacao.
		BancadaMudas(-5.1f, Z - 0.65f, false, S0 + 1);
		Engradados(-2.55f, Z - 0.55f, 2, S0 + 2);
		PaleteSubstrato(-0.95f, Z - 0.75f);
		CarrinhoDinamarques(MaxX - 0.75f, Z - 1.f, true, Plantas, S0 + 3);
		return;
	}
	// Bancada de mudas ao longo da parede da esquerda; carrinho, engradados e substrato na direita.
	BancadaMudas(MinX + 0.65f, Z - 2.7f, true, S0 + 1);
	CarrinhoDinamarques(MaxX - 0.55f, Z - 1.1f, true, Plantas, S0 + 3);
	Engradados(MaxX - 0.45f, Z - 2.45f, 2, S0 + 2);
	if (ZPlacas < Z - 4.75f) PaleteSubstrato(MaxX - 0.75f, Z - 4.05f);
	if (P.Vaos >= 2)
	{
		// Segundo carrinho no vao sem porta, de frente para as bancadas.
		const int32 Vao = P.VaoPorta == 0 ? P.Vaos - 1 : 0;
		CarrinhoDinamarques(MinX + Vao * EST_VAO + EST_VAO / 2.f, Z - 1.3f, false, Plantas, S0 + 4);
	}
	if (P.Bancada == EEstBancada::Madeira)
	{
		// Prateleira de exposicao com matrizes de cactos e rosas-do-deserto ao lado da porta.
		UMaterialInterface* Viga = M->Cor(TEXT("#8a5a32"), 0.85f);
		const float EX = PortaX - 1.9f;
		for (float Y : { 0.45f, 0.95f })
		{
			Detalhe(EX, Y, Z - 0.35f, 0.5f, 0.03f, 0.4f, Viga, true);
			const TCHAR* Matrizes[] = { TEXT("cacto"), TEXT("rosa_do_deserto") };
			for (int32 j = 0; j < 2; j++)
				M->Enfeitar(Matrizes[(j + (Y > 0.5f ? 1 : 0)) % 2], EstU(EX - 0.12f + j * 0.24f, Y + 0.015f, Z - 0.35f), j * 70.f, 0.8f, S0 + 10 + j);
		}
		for (float S : { -0.22f, 0.22f }) Detalhe(EX + S, 0.5f, Z - 0.35f, 0.04f, 1.f, 0.36f, Viga, true);
	}
}

void AEstufas::CriarTermometro(const FEstPlano& P, float PortaX)
{
	const float Z = P.FrenteZ, X = PortaX + 1.62f;
	// Termo-higrometro digital na parede, logo depois da porta (o visor mostra a hora do dia do jogo).
	Detalhe(X, 1.57f, Z - 0.035f, 0.2f, 0.28f, 0.02f, M->Cor(TEXT("#b08a5a"), 0.8f), true);
	M->Caixa(X, 1.57f, Z - 0.06f, 0.13f, 0.19f, 0.03f, M->Cor(TEXT("#f4f4f0"), 0.5f), TEXT("Termo-higrometro digital (temperatura e umidade do ar)"));
	Detalhe(X, 1.6f, Z - 0.0755f, 0.11f, 0.085f, 0.002f, M->Cor(TEXT("#b9c4a6"), 0.4f));
	UTextRenderComponent* Txt = NewObject<UTextRenderComponent>(this);
	Txt->SetupAttachment(RootComponent);
	Txt->SetText(FText::FromString(TEXT("--.- C")));
	Txt->SetWorldSize(2.6f);
	Txt->SetHorizontalAlignment(EHTA_Center);
	Txt->SetVerticalAlignment(EVRTA_TextCenter);
	Txt->SetTextRenderColor(FColor(24, 28, 22));
	Txt->SetRelativeLocationAndRotation(EstU(X, 1.6f, Z - 0.078f), FRotator(0.f, 180.f, 0.f));
	Txt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Txt->SetCastShadow(false);
	Txt->RegisterComponent();
	Visores.Add(Txt);
	VisorClima.Add(P.Clima);

	// Quadro de comando dos exaustores e das cortinas, com lampada de "ligado" e eletroduto subindo.
	const float QX = PortaX + 2.25f;
	M->Caixa(QX, 1.45f, Z - 0.1f, 0.4f, 0.5f, 0.16f, M->Cor(TEXT("#c9cdd0"), 0.5f, 0.3f), TEXT("Quadro de comando dos exaustores e das cortinas"));
	Detalhe(QX + 0.1f, 1.58f, Z - 0.182f, 0.05f, 0.05f, 0.005f, M->Emissivo(TEXT("#3cff5a"), 4.f));
	Detalhe(QX - 0.08f, 1.58f, Z - 0.182f, 0.08f, 0.08f, 0.005f, M->Cor(TEXT("#d63a2f"), 0.5f));
	Fio(EstU(QX, 1.7f, Z - 0.1f), EstU(QX, P.Pe - 0.1f, Z - 0.1f), 0.012f, M->Cor(TEXT("#d8d8d8"), 0.6f));
}

void AEstufas::CriarArmadilhas(const FEstPlano& P, const TArray<float>& Xs, float Z0, float ZFim)
{
	// Armadilhas adesivas amarelas (monitoramento de mosca-branca e tripes) nas passagens laterais.
	if (P.VaraisPorVao >= 3) return;   // passagens ocupadas pelos varais
	UMaterialInterface* Amarelo = M->Cor(TEXT("#f4e01c"), 0.55f);
	UMaterialInterface* Arame = M->Cor(TEXT("#9a9a9a"), 0.5f, 0.6f);
	const float MinZ = P.FrenteZ - P.Comprimento;
	for (int32 k = 0; k + 1 < Xs.Num(); k++)
		for (float O : { 1.95f, EST_VAO - 1.95f })
			for (float ZP = MinZ + 2.f * EST_MODULO; ZP < ZFim; ZP += 3.f * EST_MODULO)
			{
				if (ZP < Z0) continue;
				const float X = Xs[k] + O;
				Detalhe(X, 1.75f, ZP, 0.1f, 0.25f, 0.004f, Amarelo);
				Fio(EstU(X, 1.875f, ZP), EstU(X, P.Pe - EST_TIRANTE_DY, ZP), 0.002f, Arame);
			}
}

void AEstufas::CriarNebulizacao(const FEstPlano& P, const TArray<float>& Xs, float Z0, float ZFim)
{
	if (!P.bNebulizacao) return;
	// Linhas de nebulizacao (alta pressao) nos corredores, a 3,6 m (acima do barrilete, penduradas no tirante),
	// com bicos a cada metro e bomba na frente.
	UMaterialInterface* Mangueira = M->Cor(TEXT("#1e1e1e"), 0.7f);
	UMaterialInterface* Branco = M->Cor(TEXT("#e8e8e8"), 0.5f);
	UMaterialInterface* Arame = M->Cor(TEXT("#9a9a9a"), 0.5f, 0.6f);
	const float Y = EST_NEBUL_Y;
	const float ZCab = P.FrenteZ - 0.5f;
	const float MinX = Xs[0], MinZ = P.FrenteZ - P.Comprimento;
	TArray<float> Linhas;
	for (int32 k = 0; k + 1 < Xs.Num(); k++)
		for (float O : { 1.95f, EST_VAO / 2.f, EST_VAO - 1.95f }) Linhas.Add(Xs[k] + O);
	for (float X : Linhas)
	{
		Fio(EstU(X, Y, Z0), EstU(X, Y, ZCab), 0.009f, Mangueira);
		for (float ZB = Z0 + 0.5f; ZB < ZFim; ZB += 1.f) Detalhe(X, Y - 0.035f, ZB, 0.025f, 0.05f, 0.025f, Branco);
		for (float ZP = MinZ + EST_MODULO; ZP < ZCab; ZP += EST_MODULO)
			if (ZP > Z0) Fio(EstU(X, P.Pe - EST_TIRANTE_DY, ZP), EstU(X, Y, ZP), 0.002f, Arame);
	}
	Fio(EstU(Linhas[0], Y, ZCab), EstU(Linhas.Last(), Y, ZCab), 0.012f, Mangueira);
	M->Caixa(MinX + 0.45f, 0.3f, P.FrenteZ - 0.5f, 0.45f, 0.6f, 0.4f, M->Cor(TEXT("#1f5fa8"), 0.5f, 0.3f), TEXT("Bomba de nebulizacao (alta pressao, liga com o ar seco)"));
	Fio(EstU(MinX + 0.45f, 0.6f, P.FrenteZ - 0.5f), EstU(MinX + 0.45f, Y, P.FrenteZ - 0.5f), 0.012f, Mangueira);
	Fio(EstU(MinX + 0.45f, Y, P.FrenteZ - 0.5f), EstU(Linhas[0], Y, ZCab), 0.012f, Mangueira);
}

void AEstufas::CriarPendurais(const FEstPlano& P, const TArray<float>& LinhasX)
{
	// Com a estufa alta, o cabo de aco das linhas de microaspersores (Encanamentos, a 2,45 m) pende do tirante
	// em cada portico, em vez de vencer os 30 m so preso nas pontas.
	UMaterialInterface* Arame = M->Cor(TEXT("#a9adb0"), 0.4f, 0.8f);
	const float MinZ = P.FrenteZ - P.Comprimento, ZB = P.FrenteZ - EST_BARRILETE_DENTRO;
	for (float X : LinhasX)
		for (float ZP = MinZ + EST_MODULO; ZP < ZB - 0.2f; ZP += EST_MODULO)
			Fio(EstU(X, P.Pe - EST_TIRANTE_DY, ZP), EstU(X, EST_CABO_IRRIG_Y, ZP), 0.0025f, Arame);
}

void AEstufas::CriarLuminarias(const FEstPlano& P, const TArray<float>& Xs, float Z0, float ZFim)
{
	// Luminarias de fotoperiodo sobre as passagens laterais: eletrocalha pendurada no tirante e um refletor
	// a cada 3 m (entre os porticos). So material emissivo fraco, sem luz de verdade.
	if (ZFim - Z0 < EST_MODULO) return;
	UMaterialInterface* Calha = M->Cor(TEXT("#d0d3d4"), 0.4f, 0.7f);
	UMaterialInterface* Corpo = M->Cor(TEXT("#3c4043"), 0.5f, 0.5f);
	UMaterialInterface* Lampada = M->Emissivo(TEXT("#ffd8a0"), EST_LUZ_FORCA);
	const float MinZ = P.FrenteZ - P.Comprimento;
	const float YTirante = P.Pe - EST_TIRANTE_DY, YCalha = P.Pe - EST_LUZ_CALHA_DY, YLuz = P.Pe - EST_LUZ_DY;
	for (int32 k = 0; k + 1 < Xs.Num(); k++)
		for (float O : EST_LUZ_OFFS)
		{
			const float X = Xs[k] + O;
			Detalhe(X, YCalha, (Z0 + ZFim) * 0.5f, 0.06f, 0.04f, ZFim - Z0, Calha);
			for (float ZP = MinZ + EST_MODULO; ZP < ZFim; ZP += EST_MODULO)
				if (ZP > Z0) Fio(EstU(X, YTirante, ZP), EstU(X, YCalha, ZP), 0.003f, Calha);
			for (float ZL = Z0 + EST_MODULO * 0.5f; ZL < ZFim; ZL += EST_MODULO)
			{
				Fio(EstU(X, YCalha, ZL), EstU(X, YLuz + 0.08f, ZL), 0.003f, Corpo);
				Detalhe(X, YLuz + 0.04f, ZL, 0.22f, 0.08f, 0.42f, Corpo);
				Detalhe(X, YLuz - 0.005f, ZL, 0.12f, 0.02f, 0.3f, Lampada);
			}
		}
}

// ======================= pecas da area de servico =======================

void AEstufas::CarrinhoDinamarques(float X, float Z, bool bAoLongoDeZ, const TArray<FString>& Plantas, int32 Semente)
{
	// Carrinho dinamarques (CC) de transporte de vasos: base com rodizios, quatro colunas e duas prateleiras.
	UMaterialInterface* Aco = M->Cor(EST_GALV, 0.4f, 0.8f);
	UMaterialInterface* Roda = M->Cor(TEXT("#202020"), 0.8f);
	constexpr float Comp = 1.28f, Larg = 0.56f;
	// Ponto e tamanho no sistema do movel: LA ao longo do comprimento, LB atravessado, LY altura (metros).
	auto Ponto = [&](float LA, float LB, float LY) { return bAoLongoDeZ ? EstU(X + LB, LY, Z + LA) : EstU(X + LA, LY, Z + LB); };
	auto Tam = [&](float LA, float LB, float LY) { return bAoLongoDeZ ? AMundoFlor::UT(LB, LY, LA) : AMundoFlor::UT(LA, LY, LB); };
	UInstancedStaticMeshComponent* Solido = M->Grupo(M->MalhaBasica(0), Aco, TEXT("est-solido"), true, true);
	Solido->AddInstance(FTransform(FRotator::ZeroRotator, Ponto(0.f, 0.f, 0.2f), Tam(Comp, Larg, 0.04f)));
	const FRotator GiroRoda = bAoLongoDeZ ? FRotator(0.f, 0.f, 90.f) : FRotator(90.f, 0.f, 0.f);
	for (float A : { -1.f, 1.f })
		for (float B : { -1.f, 1.f })
		{
			Peca(Ponto(A * (Comp / 2.f - 0.08f), B * (Larg / 2.f - 0.07f), 0.06f), GiroRoda, FVector(0.11f, 0.11f, 0.04f), Roda, 1);
			Fio(Ponto(A * (Comp / 2.f - 0.08f), B * (Larg / 2.f - 0.07f), 0.1f), Ponto(A * (Comp / 2.f - 0.08f), B * (Larg / 2.f - 0.07f), 0.18f), 0.015f, Aco);
			M->Tubo(Ponto(A * (Comp / 2.f - 0.02f), B * (Larg / 2.f - 0.02f), 0.22f), Ponto(A * (Comp / 2.f - 0.02f), B * (Larg / 2.f - 0.02f), 1.9f), 0.014f, Aco, true);
		}
	for (float B : { -1.f, 1.f }) Fio(Ponto(-Comp / 2.f + 0.02f, B * (Larg / 2.f - 0.02f), 1.9f), Ponto(Comp / 2.f - 0.02f, B * (Larg / 2.f - 0.02f), 1.9f), 0.014f, Aco);
	const float Niveis[] = { 0.22f, 0.88f, 1.52f };
	for (int32 n = 1; n < 3; n++) Peca(Ponto(0.f, 0.f, Niveis[n] - 0.01f), FRotator::ZeroRotator, Tam(Comp - 0.04f, Larg - 0.02f, 0.02f), Aco, 0, true);
	if (Plantas.Num() == 0) return;
	FRandomStream R(Semente);
	int32 Cont = 0;
	const FVector Centro0 = Ponto(0.f, 0.f, 0.f);
	const float GiroCarrinho = bAoLongoDeZ ? 0.f : 90.f;   // X do recipiente = comprimento do carrinho
	for (int32 n = 0; n < 3; n++)
	{
		// Cada prateleira e o recipiente dos vasos (EncaixePlanta): nada desce por dentro do tampo (o que cai, cai pela
		// beira), nada passa da prateleira de cima; o que nao couber nem menor da lugar a outra especie.
		FEncaixeRecipiente Prat;
		Prat.Centro = Centro0;
		Prat.Yaw = GiroCarrinho;
		Prat.MeioX = (Comp - 0.04f) * 50.f;
		Prat.MeioY = (Larg - 0.02f) * 50.f;
		Prat.Parede = 1.f;
		Prat.ZBorda = Niveis[n] * 100.f;
		Prat.ZTerra = Prat.ZTerraMax = (Niveis[n] + 0.005f) * 100.f;
		Prat.ZChao = 1.f;
		Prat.ZTeto = n + 1 < 3 ? (Niveis[n + 1] - 0.02f) * 100.f - 1.f : 1.e6f;
		Prat.bEnterrado = false;
		for (float A : { -0.42f, 0.f, 0.42f })
		{
			if (R.FRand() < 0.15f) continue;   // um lugar vazio aqui e ali
			const float B = R.FRandRange(-0.06f, 0.06f);
			const float GiroVaso = R.FRandRange(0.f, 360.f);
			const FVector L = FRotator(0.f, GiroCarrinho, 0.f).UnrotateVector(Ponto(A, B, 0.f) - Centro0);
			for (int32 k = 0; k < Plantas.Num(); k++)
				if (EncaixePlanta::Plantar(M, Prat, Plantas[(Cont + k) % Plantas.Num()], FVector2D(L.X, L.Y), GiroVaso, 0.75f, Semente * 7 + Cont, 0.6f))
					break;
			Cont++;
		}
	}
}

void AEstufas::Engradados(float X, float Z, int32 Pilhas, int32 Semente)
{
	// Pilhas de engradados plasticos (verde, azul, preto, vermelho), a de cima aberta.
	const TCHAR* Tons[] = { TEXT("#2f8f3a"), TEXT("#2b5fb8"), TEXT("#262626"), TEXT("#c0392b") };
	UMaterialInterface* Fundo = M->Cor(TEXT("#121212"), 0.9f);
	FRandomStream R(Semente);
	for (int32 p = 0; p < Pilhas; p++)
	{
		const int32 N = 2 + R.RandHelper(3);
		const float PZ = Z - p * 0.64f;
		UMaterialInterface* Mat = M->Cor(Tons[R.RandHelper(UE_ARRAY_COUNT(Tons))], 0.7f);
		for (int32 c = 0; c < N; c++)
		{
			const float Y = 0.15f + c * 0.29f;
			M->Caixa(X, Y, PZ, 0.4f, 0.28f, 0.6f, Mat, TEXT("Engradados plasticos de transporte"));
			for (float S : { -1.f, 1.f }) Detalhe(X, Y + 0.08f, PZ + S * 0.302f, 0.12f, 0.04f, 0.006f, Fundo);
		}
		Detalhe(X, 0.15f + (N - 1) * 0.29f + 0.141f, PZ, 0.34f, 0.004f, 0.54f, Fundo);
	}
}

void AEstufas::PaleteSubstrato(float X, float Z)
{
	// Palete de madeira (1,0 x 1,2 m) com duas camadas de sacos de substrato.
	UMaterialInterface* MatPalete = M->Cor(TEXT("#b58b5a"), 0.9f);
	for (float S : { -0.42f, 0.f, 0.42f }) M->Caixa(X + S, 0.05f, Z, 0.1f, 0.1f, 1.2f, MatPalete);
	for (int32 t = 0; t < 5; t++) Detalhe(X, 0.1125f, Z - 0.5f + t * 0.25f, 1.f, 0.025f, 0.14f, MatPalete, true);
	UMaterialInterface* Saco = M->Cor(TEXT("#2e7d32"), 0.55f);
	UMaterialInterface* Faixa = M->Cor(TEXT("#f2f2ea"), 0.6f);
	for (int32 c = 0; c < 2; c++)
		for (int32 i = 0; i < 2; i++)
			for (int32 j = 0; j < 3; j++)
			{
				const float SacoX = X - 0.24f + i * 0.48f, SacoY = 0.2f + c * 0.15f, SacoZ = Z - 0.39f + j * 0.39f;
				M->Caixa(SacoX, SacoY, SacoZ, 0.46f, 0.14f, 0.37f, Saco, TEXT("Substrato para vasos (sacos de 25 kg)"));
				Detalhe(SacoX, SacoY, SacoZ, 0.465f, 0.05f, 0.375f, Faixa);
			}
	M->Texto(TEXT("SUBSTRATO"), EstU(X - 0.475f, 0.4f, Z), -90.f, 5.f, FColor::White);
}

void AEstufas::BancadaMudas(float X, float Z, bool bAoLongoDeZ, int32 Semente)
{
	// Bancada de propagacao: tela galvanizada a 0,85 m com bandejas pretas cheias de mudas e um regador.
	UMaterialInterface* Aco = M->Cor(EST_GALV, 0.4f, 0.8f);
	constexpr float Comp = 3.f, Larg = 0.9f, Topo = 0.85f;
	const float SX = bAoLongoDeZ ? Larg : Comp, SZ = bAoLongoDeZ ? Comp : Larg;
	// Ponto e tamanho no sistema do movel: LA ao longo do comprimento, LB atravessado, LY altura (metros).
	auto Ponto = [&](float LA, float LB, float LY) { return bAoLongoDeZ ? EstU(X + LB, LY, Z + LA) : EstU(X + LA, LY, Z + LB); };
	auto Tam = [&](float LA, float LB, float LY) { return bAoLongoDeZ ? AMundoFlor::UT(LB, LY, LA) : AMundoFlor::UT(LA, LY, LB); };
	M->Caixa(X, Topo - 0.015f, Z, SX, 0.03f, SZ, TelaEst(TEXT("#a8ada8"), 5.f), TEXT("Bancada de mudas (bandejas de propagacao)"));
	for (float A : { -1.f, 1.f })
	{
		for (float B : { -1.f, 1.f })
			M->Tubo(Ponto(A * (Comp / 2.f - 0.06f), B * (Larg / 2.f - 0.06f), 0.f), Ponto(A * (Comp / 2.f - 0.06f), B * (Larg / 2.f - 0.06f), Topo - 0.03f), 0.02f, Aco, true);
		Peca(Ponto(0.f, A * (Larg / 2.f - 0.02f), Topo - 0.04f), FRotator::ZeroRotator, Tam(Comp, 0.04f, 0.05f), Aco);
	}
	UMaterialInterface* Bandeja = M->Cor(TEXT("#1b1b1b"), 0.8f);
	UInstancedStaticMeshComponent* Mudas[2] = {
		M->Grupo(M->MalhaBasica(2), M->Cor(TEXT("#4caf50"), 0.8f), TEXT("est-muda"), false, false),
		M->Grupo(M->MalhaBasica(2), M->Cor(TEXT("#7cb342"), 0.8f), TEXT("est-muda"), false, false) };
	FRandomStream R(Semente);
	for (int32 b = 0; b < 7; b++)
	{
		const float Ao = -Comp / 2.f + 0.3f + b * 0.38f;
		Peca(Ponto(Ao, 0.f, Topo + 0.025f), FRotator::ZeroRotator, Tam(0.34f, 0.66f, 0.05f), Bandeja, 0, true);
		if (b == 4) continue;   // uma bandeja recem-semeada, ainda sem muda aparecendo
		for (int32 i = 0; i < 3; i++)
			for (int32 j = 0; j < 6; j++)
			{
				const float S = R.FRandRange(0.035f, 0.06f);
				Mudas[R.RandHelper(2)]->AddInstance(FTransform(FRotator::ZeroRotator, Ponto(Ao + (i - 1) * 0.1f, (j - 2.5f) * 0.1f, Topo + 0.05f + S * 0.3f), FVector(S, S, S * 0.8f)));
			}
	}
	// Regador verde na ponta da bancada.
	UMaterialInterface* Verde = M->Cor(TEXT("#2e8b57"), 0.5f);
	const FVector Corpo = Ponto(Comp / 2.f - 0.22f, 0.f, Topo + 0.12f);
	Peca(Corpo, FRotator::ZeroRotator, FVector(0.2f, 0.2f, 0.22f), Verde, 1, true);
	Fio(Corpo + FVector(0.f, 0.f, -2.f), Corpo + (bAoLongoDeZ ? FVector(-26.f, 0.f, 16.f) : FVector(0.f, -26.f, 16.f)), 0.012f, Verde);
	Fio(Corpo + FVector(0.f, 0.f, 11.f), Corpo + (bAoLongoDeZ ? FVector(6.f, 0.f, 20.f) : FVector(0.f, 6.f, 20.f)), 0.01f, Verde);
}

// ======================= por fora: calcada, caminho, canteiro e placa grande =======================

void AEstufas::CriarFrente(const FEstPlano& P, float PortaX)
{
	UMaterialInterface* Concreto = M->Chao(TEXT("concreto_cor"), 3.f);
	const float Z = P.FrenteZ;
	// Calcada na porta (o cavalete da irrigacao fica em PortaX - 2,4 m, fora dela) e caminho ate o patio ou a rua de servico.
	M->Piso(PortaX, Z + EST_CALCADA_FUNDO / 2.f, EST_CALCADA_LARG, EST_CALCADA_FUNDO, Concreto, 0.021f);
	const float ZCaminho = Z + EST_CALCADA_FUNDO;
	if (P.CaminhoAteZ > ZCaminho) M->Piso(PortaX, (ZCaminho + P.CaminhoAteZ) / 2.f, EST_CAMINHO_LARG, P.CaminhoAteZ - ZCaminho, Concreto, 0.021f);
	if (P.CanteiroFrente.Num() > 0) M->Canteiro(PortaX + EST_CANTEIRO_DX, Z + EST_CANTEIRO_DZ, EST_CANTEIRO_W, EST_CANTEIRO_D, P.CanteiroFrente, P.Semente * 13);

	// Placa grande em dois postes, atras do canteiro.
	const float PX = PortaX + EST_PLACA_DX, PZ = Z + EST_PLACA_DZ, PY = EST_PLACA_Y;
	UMaterialInterface* Poste = M->Cor(TEXT("#5d4037"), 0.8f);
	for (float S : { -1.f, 1.f }) M->Caixa(PX + S * (EST_PLACA_W / 2.f - 0.25f), (PY + EST_PLACA_H / 2.f + 0.1f) / 2.f, PZ, 0.1f, PY + EST_PLACA_H / 2.f + 0.1f, 0.1f, Poste);
	Detalhe(PX, PY, PZ + 0.05f, EST_PLACA_W + 0.12f, EST_PLACA_H + 0.12f, 0.03f, M->Cor(TEXT("#f4f4ef"), 0.6f), true);
	M->Caixa(PX, PY, PZ + 0.06f, EST_PLACA_W, EST_PLACA_H, 0.05f, M->Cor(P.CorPlaca, 0.6f), TEXT(""));
	Detalhe(PX, PY + EST_PLACA_H / 2.f + 0.13f, PZ + 0.04f, EST_PLACA_W + 0.3f, 0.05f, 0.26f, Poste, true);
	M->Texto(FString::Printf(TEXT("ESTUFA %d"), P.Numero), EstU(PX, PY + 0.26f, PZ + 0.09f), 0.f, 30.f, P.CorTextoPlaca);
	M->Texto(P.Titulo, EstU(PX, PY - 0.1f, PZ + 0.09f), 0.f, EstTamanhoTexto(P.Titulo, EST_PLACA_W - 0.2f, 22.f), P.CorTextoPlaca);
	M->Texto(TEXT("PRODUCAO PROPRIA"), EstU(PX, PY - 0.38f, PZ + 0.09f), 0.f, 9.f, P.CorTextoPlaca);
}

void AEstufas::CriarRuaServico()
{
	// Rua de servico de cascalho na frente das estufas 4 e 5 (atras da doca), ligada a estrada de cascalho,
	// e corredor de cascalho entre as estufas 4 e 5 ate a Estufa 6.
	UMaterialInterface* Cascalho = M->Chao(TEXT("cascalho_cor"), 2.f);
	M->Piso((EST_SERVICO_X0 + EST_SERVICO_X1) / 2.f, (EST_SERVICO_Z0 + EST_SERVICO_Z1) / 2.f, EST_SERVICO_X1 - EST_SERVICO_X0, EST_SERVICO_Z1 - EST_SERVICO_Z0, Cascalho, 0.016f);
	M->Piso((EST_ESTRADA_X0 + EST_ESTRADA_X1) / 2.f, (EST_SERVICO_Z1 + EST_ESTRADA_FIM_Z) / 2.f, EST_ESTRADA_X1 - EST_ESTRADA_X0, EST_ESTRADA_FIM_Z - EST_SERVICO_Z1, Cascalho, 0.016f);
	M->Piso(EST_CORREDOR_X, (EST_SERVICO_Z0 + EST_CORREDOR_FIM_Z) / 2.f, EST_CORREDOR_LARG, EST_SERVICO_Z0 - EST_CORREDOR_FIM_Z, Cascalho, 0.017f);
}

// ======================= lotes para estufas novas (comprados pelo jogador) =======================

void AEstufas::CriarLotes()
{
	// Caminho de acesso (do passeio, entre a Estufa 1 e a Estufa 4), avenidas de cascalho na frente de cada fila,
	// ligacao entre as avenidas, placa na entrada e os lotes vazios demarcados.
	UMaterialInterface* Cascalho = M->Chao(TEXT("cascalho_cor"), 2.f);
	const float MeiaAv = EST_AVENIDA_LARG * 0.5f;
	const float ZPrimeira = EstAvenidaZ(EST_LOTE_FRENTE_Z[0]);
	const float ZUltima = EstAvenidaZ(EST_LOTE_FRENTE_Z[EST_LOTES_FILAS - 1]);
	const float ZAcessoFim = ZPrimeira + MeiaAv;
	M->Piso(EST_ACESSO_X, (EST_PASSEIO_Z + ZAcessoFim) * 0.5f, EST_ACESSO_LARG, EST_PASSEIO_Z - ZAcessoFim, Cascalho, 0.014f);
	for (float FZ : EST_LOTE_FRENTE_Z)
		M->Piso((EST_AVENIDA_X0 + EST_AVENIDA_X1) * 0.5f, EstAvenidaZ(FZ), EST_AVENIDA_X1 - EST_AVENIDA_X0, EST_AVENIDA_LARG, Cascalho, 0.015f);
	const float ZLigaIni = ZPrimeira - MeiaAv, ZLigaFim = ZUltima + MeiaAv;
	if (ZLigaIni - ZLigaFim > 0.1f)
		M->Piso(EST_CONECTOR_X, (ZLigaIni + ZLigaFim) * 0.5f, EST_ACESSO_LARG, ZLigaIni - ZLigaFim, Cascalho, 0.014f);

	// Placa na entrada do caminho, virada para o passeio.
	{
		const float PX = EST_ACESSO_X + 1.3f, PZ = EST_PASSEIO_Z - 0.9f;
		M->Caixa(PX, 0.85f, PZ - 0.05f, 0.08f, 1.7f, 0.08f, M->Cor(TEXT("#5d4037"), 0.8f));
		M->Caixa(PX, 1.55f, PZ, 1.7f, 0.62f, 0.04f, M->Cor(TEXT("#2e7d32"), 0.6f), TEXT("Placa: estufas novas a venda no fundo do terreno"));
		M->Texto(TEXT("LOTES PARA ESTUFAS"), EstU(PX, 1.64f, PZ + 0.03f), 0.f, 11.f, FColor::White);
		M->Texto(TEXT("venda e construcao na hora"), EstU(PX, 1.43f, PZ + 0.03f), 0.f, 7.f, FColor(255, 236, 179));
	}

	TipoEscolhido.Init(EST_TIPO_INICIAL, EST_N_LOTES);
	TextoTipoLote.Init(nullptr, EST_N_LOTES);
	for (int32 L = 0; L < EST_N_LOTES; L++) CriarLoteVazio(L);
}

void AEstufas::CriarLoteVazio(int32 Lote)
{
	// Terreno terraplanado, estacas com fita zebrada em volta e placa "LOTE n - VENDE-SE" com o tipo e o preco.
	// Tudo em componentes proprios do lote, para sumir quando ele e comprado.
	const float CX = EstLoteCentroX(Lote), FZ = EstLoteFrenteZ(Lote);
	const float X0 = CX - EST_LOTE_FITA_MEIA, X1 = CX + EST_LOTE_FITA_MEIA;
	const float ZF = FZ + EST_LOTE_FAIXA - 0.25f, ZT = FZ - EST_LOTE_FUNDO;
	// Cartao com tag de acao (FlorUI): o E/R do AMundoFlor reconhece o lote pela tag, nao pela palavra "Lote".
	const FString Dica = FFlorCartao().Titulo(EFlorIcone::Estufa, FString::Printf(TEXT("Lote %d"), Lote + 1))
		.Selo(TEXT("A VENDA"), FlorUI::Laranja).Acao(EFlorAcao::Lote).ToString();

	// Chao de terra batida sem colisao (a grama embaixo segura o jogador).
	UInstancedStaticMeshComponent* Terra = NovaPecaLote(Lote, 4, M->Chao(TEXT("terra_cor"), 1.5f, AMundoFlor::HexCor(TEXT("#b8a07a"))), false, false, FString());
	Terra->AddInstance(FTransform(FRotator::ZeroRotator, EstU(CX, 0.012f, (ZF + ZT) * 0.5f), FVector(ZF - ZT, X1 - X0, 1.f)));

	UInstancedStaticMeshComponent* Estacas = NovaPecaLote(Lote, 0, M->Cor(TEXT("#a0784c"), 0.85f), true, true, Dica);
	UInstancedStaticMeshComponent* FitaVermelha = NovaPecaLote(Lote, 0, M->Cor(TEXT("#e53935"), 0.6f), false, false, FString());
	UInstancedStaticMeshComponent* FitaBranca = NovaPecaLote(Lote, 0, M->Cor(TEXT("#f5f5f0"), 0.6f), false, false, FString());
	const FVector2D Cantos[] = { FVector2D(X0, ZF), FVector2D(X1, ZF), FVector2D(X1, ZT), FVector2D(X0, ZT) };
	for (int32 Lado = 0; Lado < 4; Lado++)
	{
		const FVector2D Ini = Cantos[Lado], Fim = Cantos[(Lado + 1) % 4];
		const float Comp = static_cast<float>(FVector2D::Distance(Ini, Fim));
		const bool bEmX = FMath::Abs(Fim.X - Ini.X) > 0.1;
		const int32 NE = FMath::Max(1, FMath::RoundToInt(Comp / EST_ESTACA_PASSO));
		for (int32 e = 0; e < NE; e++)
		{
			const FVector2D Pt = Ini + (Fim - Ini) * (static_cast<double>(e) / NE);
			Estacas->AddInstance(FTransform(FRotator::ZeroRotator, EstU(static_cast<float>(Pt.X), 0.55f, static_cast<float>(Pt.Y)), AMundoFlor::UT(0.06f, 1.1f, 0.06f)));
		}
		const int32 NF = FMath::Max(1, FMath::FloorToInt(Comp / EST_FITA_PASSO));
		const float Pedaco = Comp / NF;
		const FVector Tam = bEmX ? AMundoFlor::UT(Pedaco, 0.05f, 0.006f) : AMundoFlor::UT(0.006f, 0.05f, Pedaco);
		for (int32 f = 0; f < NF; f++)
		{
			const FVector2D Pt = Ini + (Fim - Ini) * ((f + 0.5) / NF);
			(f % 2 == 0 ? FitaVermelha : FitaBranca)->AddInstance(FTransform(FRotator::ZeroRotator, EstU(static_cast<float>(Pt.X), EST_FITA_Y, static_cast<float>(Pt.Y)), Tam));
		}
	}

	// Placa em dois postes na frente do lote, virada para a avenida.
	const float PZ = FZ + EST_PLACA_LOTE_DZ, YTopo = EST_PLACA_LOTE_Y + EST_PLACA_LOTE_H * 0.5f;
	UInstancedStaticMeshComponent* Placa = NovaPecaLote(Lote, 0, M->Cor(TEXT("#fafaf5"), 0.6f), true, true, Dica);
	Placa->AddInstance(FTransform(FRotator::ZeroRotator, EstU(CX, EST_PLACA_LOTE_Y, PZ), AMundoFlor::UT(EST_PLACA_LOTE_W, EST_PLACA_LOTE_H, 0.05f)));
	for (float S : { -1.f, 1.f })
		Estacas->AddInstance(FTransform(FRotator::ZeroRotator, EstU(CX + S * (EST_PLACA_LOTE_W * 0.5f - 0.25f), YTopo * 0.5f, PZ - 0.075f), AMundoFlor::UT(0.1f, YTopo, 0.1f)));
	UInstancedStaticMeshComponent* Faixa = NovaPecaLote(Lote, 0, M->Cor(TEXT("#c62828"), 0.6f), false, false, FString());
	Faixa->AddInstance(FTransform(FRotator::ZeroRotator, EstU(CX, YTopo - 0.15f, PZ + 0.03f), AMundoFlor::UT(EST_PLACA_LOTE_W, 0.3f, 0.01f)));
	TextoLote(Lote, FString::Printf(TEXT("LOTE %d"), Lote + 1), EstU(CX, YTopo - 0.15f, PZ + 0.045f), 20.f, FColor::White);
	TextoLote(Lote, TEXT("VENDE-SE"), EstU(CX, EST_PLACA_LOTE_Y + 0.12f, PZ + 0.035f), 30.f, FColor(198, 40, 40));
	TextoTipoLote[Lote] = TextoLote(Lote, FString(), EstU(CX, EST_PLACA_LOTE_Y - 0.3f, PZ + 0.035f), 8.f, FColor(40, 44, 42));
	AtualizarPlacaLote(Lote);
}

UInstancedStaticMeshComponent* AEstufas::NovaPecaLote(int32 Lote, int32 Malha, UMaterialInterface* Mat, bool bColisao, bool bSombra, const FString& Dica)
{
	UInstancedStaticMeshComponent* G = NewObject<UInstancedStaticMeshComponent>(this);
	G->SetupAttachment(RootComponent);
	G->SetMobility(EComponentMobility::Movable);
	G->SetStaticMesh(M->MalhaBasica(Malha));
	if (Mat) G->SetMaterial(0, Mat);
	G->SetCollisionEnabled(bColisao ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	G->SetGenerateOverlapEvents(false);
	G->SetCastShadow(bSombra);
	G->RegisterComponent();
	if (!Dica.IsEmpty()) M->AdicionarDica(G, Dica);
	PecasLote.Add(G);
	DonoPeca.Add(Lote);
	return G;
}

UTextRenderComponent* AEstufas::TextoLote(int32 Lote, const FString& Texto, const FVector& Pos, float Tamanho, const FColor& Cor)
{
	UTextRenderComponent* Txt = NewObject<UTextRenderComponent>(this);
	Txt->SetupAttachment(RootComponent);
	Txt->SetText(FText::FromString(Texto));
	Txt->SetWorldSize(Tamanho);
	Txt->SetHorizontalAlignment(EHTA_Center);
	Txt->SetVerticalAlignment(EVRTA_TextCenter);
	Txt->SetTextRenderColor(Cor);
	Txt->SetRelativeLocation(Pos);
	Txt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Txt->SetCastShadow(false);
	Txt->RegisterComponent();
	PecasLote.Add(Txt);
	DonoPeca.Add(Lote);
	return Txt;
}

int32 AEstufas::LoteDe(const UPrimitiveComponent* Alvo) const
{
	if (!Alvo) return INDEX_NONE;
	for (int32 i = 0; i < PecasLote.Num(); i++)
		if (PecasLote[i] == Alvo)
		{
			const int32 Lote = DonoPeca.IsValidIndex(i) ? DonoPeca[i] : INDEX_NONE;
			return EstLoteValido(Lote) && !Construidos.Contains(Lote) ? Lote : INDEX_NONE;
		}
	return INDEX_NONE;
}

void AEstufas::AtualizarPlacaLote(int32 Lote)
{
	if (!TextoTipoLote.IsValidIndex(Lote) || !TextoTipoLote[Lote] || !TipoEscolhido.IsValidIndex(Lote)) return;
	const FEstTipoLote& T = EST_TIPOS_LOTE[FMath::Clamp(TipoEscolhido[Lote], 0, EST_N_TIPOS - 1)];
	TextoTipoLote[Lote]->SetText(FText::FromString(FString::Printf(TEXT("Estufa %s\n%.0f x %.0f m, pe-direito %.0f m\n%s - E compra, R troca"),
		T.Nome, T.Vaos * EST_VAO, T.Comprimento, T.Pe, *EstReais(T.Preco))));
}

void AEstufas::EsconderLote(int32 Lote)
{
	for (int32 i = 0; i < PecasLote.Num(); i++)
		if (DonoPeca.IsValidIndex(i) && DonoPeca[i] == Lote && PecasLote[i])
		{
			PecasLote[i]->SetVisibility(false);
			PecasLote[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
}

void AEstufas::ConstruirLote(int32 Lote, int32 Tipo, bool bAvisar)
{
	if (!M || !EstLoteValido(Lote) || Construidos.Contains(Lote)) return;
	const int32 TipoOk = FMath::Clamp(Tipo, 0, EST_N_TIPOS - 1);
	if (TipoEscolhido.IsValidIndex(Lote)) TipoEscolhido[Lote] = TipoOk;
	EsconderLote(Lote);
	Construidos.Add(Lote);
	TiposLote.Add(TipoOk);
	// Numero da estufa: depois das fixas e das ja construidas (Estufa 7, 8...), na ordem do save.
	const int32 Indice = CriarEstufa(EstPlanoLote(Lote, TipoOk, M->EstufasInfo.Num() + 1));
	// O mundo liga a irrigacao (Encanamentos->LigarEstufa), recarrega os bicos da agua e redesenha os grupos.
	M->AoConstruirEstufa(Indice, bAvisar);
}

bool AEstufas::UsarLote(const UPrimitiveComponent* Alvo, bool bTrocarTipo)
{
	if (!M) return false;
	const int32 Lote = LoteDe(Alvo);
	if (Lote == INDEX_NONE || !TipoEscolhido.IsValidIndex(Lote)) return false;
	if (bTrocarTipo)
	{
		TipoEscolhido[Lote] = (TipoEscolhido[Lote] + 1) % EST_N_TIPOS;
		AtualizarPlacaLote(Lote);
		const FEstTipoLote& Novo = EST_TIPOS_LOTE[TipoEscolhido[Lote]];
		M->Avisar(FlorUI::Aviso(EFlorIcone::Estufa, FString::Printf(TEXT("Lote %d: estufa %s (%s)"), Lote + 1, Novo.Nome, *EstReais(Novo.Preco))));
		return true;
	}
	const FEstTipoLote& Escolha = EST_TIPOS_LOTE[FMath::Clamp(TipoEscolhido[Lote], 0, EST_N_TIPOS - 1)];
	if (!M->Pagar(Escolha.Preco, FString::Printf(TEXT("o Lote %d"), Lote + 1))) return true;   // Pagar ja avisa a falta de saldo
	M->Avisar(FlorUI::Aviso(EFlorIcone::Estufa, FString::Printf(TEXT("Lote %d comprado (%s): estufa %s"), Lote + 1, *EstReais(Escolha.Preco), Escolha.Nome)));
	ConstruirLote(Lote, TipoEscolhido[Lote], true);
	return true;
}

FString AEstufas::DicaLote(const UPrimitiveComponent* Alvo) const
{
	const int32 Lote = LoteDe(Alvo);
	if (Lote == INDEX_NONE || !TipoEscolhido.IsValidIndex(Lote)) return FString();
	const FEstTipoLote& T = EST_TIPOS_LOTE[FMath::Clamp(TipoEscolhido[Lote], 0, EST_N_TIPOS - 1)];
	// Cartao (FlorUI, agente UI): tipo da estufa, medidas em chips, preco com moeda e as duas teclas.
	FFlorCartao Cart;
	Cart.Titulo(EFlorIcone::Estufa, FString::Printf(TEXT("Lote %d"), Lote + 1));
	// Evita erro por padrao: avisa antes se o dinheiro nao da.
	if (M->SaldoAtual() >= T.Preco) Cart.Passo(EFlorSemaforo::Bom, TEXT("Compre para ter mais estufa"), EFlorIcone::Estufa);
	else Cart.Passo(EFlorSemaforo::Atencao, FString::Printf(TEXT("Falta dinheiro: %s"), *EstReais(T.Preco - M->SaldoAtual())), EFlorIcone::Moeda);
	Cart.Linha(EFlorIcone::Estufa, FString::Printf(TEXT("Estufa %s: %d %s de 8 m"), T.Nome, T.Vaos, T.Vaos > 1 ? TEXT("vaos") : TEXT("vao")));
	Cart.Valor(EFlorIcone::Info, FString::Printf(TEXT("%.0f x %.0f m"), T.Vaos * EST_VAO, T.Comprimento));
	Cart.Valor(EFlorIcone::Info, FString::Printf(TEXT("pe-direito %.0f m"), T.Pe));
	Cart.Valor(EFlorIcone::Gota, TEXT("com irrigacao"));
	Cart.Valor(EFlorIcone::Moeda, EstReais(T.Preco), FlorUI::Amarelo);
	Cart.Tecla(TEXT("E"), TEXT("Comprar")).Tecla(TEXT("R"), TEXT("Trocar tipo"));
	return Cart.ToString();
}

void AEstufas::ConstruirLotesSalvos(const TArray<int32>& Lotes, const TArray<int32>& Tipos)
{
	// Carregamento: mesma ordem do save, sem cobrar e sem aviso (os lugares dos vasos precisam bater com o save).
	for (int32 i = 0; i < Lotes.Num(); i++)
		ConstruirLote(Lotes[i], Tipos.IsValidIndex(i) ? Tipos[i] : EST_TIPO_INICIAL, false);
}
