// Etapa 9: pedidos de buque, quadro de post-its, prateleira de prontos e montagem 3D com avaliacao do cliente.
// Design: Puni the Florist (painel de celular com abas e grade de itens, buque grande no centro, pedido do cliente
// ao lado, reacao no fim) + tecnica real do buque em espiral (hastes cruzando no amarrio, flor principal no centro,
// folhagem na borda, papel em camadas e laco no amarrio). Contrato com os outros agentes: /home/claude/ue/API_BUQUE.md.
#include "Buques.h"
#include "BuqueGeo.h"
#include "BuqueCatalogo.h"
#include "BuqueSalvo.h"
#include "MundoFlor.h"
#include "JogadorFP.h"
#include "Cliente.h"
#include "FlorUI.h"
#include "Precos.h"
#include "Manuseaveis.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/InputComponent.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "InputCoreTypes.h"

namespace
{
	// ---------- estudio da montagem (fora do mapa, sala fechada: luz e fundo controlados a qualquer hora) ----------
	const FVector BQ_ESTUDIO(0.f, 0.f, 60000.f);   // 600 m acima da loja
	constexpr float BQ_AMARRIO_ALT = 22.f;          // amarrio acima da bancada do estudio (cm)
	constexpr float BQ_DOMO = 30.f;                 // raio da esfera onde o jogador mira a cabeca da flor (cm)
	constexpr float BQ_PHI_MAX = 62.f;              // inclinacao maxima de uma haste (graus)
	constexpr int32 BQ_MAX_HASTES = 45;
	constexpr float BQ_TEMPO_MONTAGEM = 0.15f;      // o relogio do jogo anda a 15% durante a montagem
	constexpr float BQ_FADE = 0.35f;
	constexpr float BQ_CAM_FOV = 40.f;              // tele curta: buque sem distorcao
	constexpr float BQ_CAM_DIST = 120.f, BQ_CAM_DIST_MIN = 70.f, BQ_CAM_DIST_MAX = 190.f, BQ_CAM_ZOOM = 12.f;
	constexpr float BQ_CAM_PITCH = -16.f, BQ_CAM_PITCH_MIN = -70.f, BQ_CAM_PITCH_MAX = -2.f;
	constexpr float BQ_CAM_ALVO = 14.f;             // a camera olha um pouco acima do amarrio (cm)
	constexpr float BQ_GIRO_TECLA = 120.f;          // graus por segundo (A/D, setas)
	constexpr float BQ_GIRO_MOUSE = 0.45f;          // graus por pixel (botao direito arrastando)
	constexpr float BQ_PITCH_MOUSE = 0.25f;
	constexpr float BQ_GIRO_VITRINE = 18.f;         // giro lento do buque na tela de resultado
	constexpr float BQ_EV100 = 4.8f;                // exposicao fixa do estudio (as luzes abaixo foram pensadas para ela)
	constexpr float BQ_LUZ_CHAVE = 55.f, BQ_LUZ_PREENCHE = 16.f, BQ_LUZ_CONTRA = 40.f, BQ_LUZ_FUNDO = 22.f;   // candelas
	constexpr float BQ_DOF_FSTOP = 2.8f;

	// ---------- pedidos ----------
	constexpr int32 BQ_MAX_POSTITS = 16;
	constexpr int32 BQ_MAX_PRONTOS = 4;
	constexpr float BQ_MANUTENCAO = 1.f;            // segundos reais entre as checagens de prazo
	constexpr int32 BQ_ESPERA_LOJA = 40;            // min: quem espera na loja quer o buque logo
	constexpr int32 BQ_TOLERA_LOJA = 180;           // min de atraso ate quem espera na loja desistir
	constexpr int32 BQ_TOLERA = 24 * 60;            // min de atraso ate uma encomenda ser cancelada
	constexpr int32 BQ_ESQUECIDO = 24 * 60;         // pronto ha um dia sem retirada: sai sozinho
	constexpr int32 BQ_GUARDA = 24 * 60;            // retirados/cancelados ficam na lista um dia (para consultas)

	// ---------- post-its e pontos do ajudante (metros Unity, combinados no API_DEPOSITO.md; o resto em BUQUES_GEO) ----------
	constexpr float BQ_POSTIT = 0.10f, BQ_POSTIT_PASSO_X = 0.125f, BQ_POSTIT_PASSO_Y = 0.14f;
	constexpr int32 BQ_POSTIT_COLUNAS = 8;
	constexpr float BQ_PONTO_QUADRO_X = 5.0f, BQ_PONTO_QUADRO_Z = 5.25f;
	constexpr float BQ_PONTO_PRONTOS_X = 4.95f, BQ_PONTO_PRONTOS_Z = 6.5f;

	// ---------- avaliacao (pesos somam 100) ----------
	constexpr float BQ_P_FLORES = 20.f, BQ_P_CORES = 15.f, BQ_P_QTD = 12.f, BQ_P_EQUILIBRIO = 15.f;
	constexpr float BQ_P_FOLHAGEM = 10.f, BQ_P_EMBRULHO = 13.f, BQ_P_PRECO = 5.f, BQ_P_PRAZO = 10.f;
	constexpr float BQ_ATRASO_ZERA = 180.f;         // min de atraso que zeram o criterio de prazo
	constexpr float BQ_GORJETA_MAX = 0.15f;         // gorjeta com 100% (comeca acima de 90%)
	constexpr float BQ_PAGA_MIN = 0.35f;            // fracao do preco paga com nota 0
	constexpr float BQ_TETO_PRECO = 1.1f;           // o cliente paga no maximo 10% acima da faixa

	const TCHAR* BQ_NOMES[] = { TEXT("Dona Marta"), TEXT("Seu Ivo"), TEXT("Carla"), TEXT("Juliana"), TEXT("Roberto"), TEXT("Dona Iracema"),
		TEXT("Patricia"), TEXT("Marcos"), TEXT("Leticia"), TEXT("Seu Valdir"), TEXT("Fernanda"), TEXT("Gustavo") };

	/** Ocasioes: flores tipicas, cores, papeis e fitas que combinam (null = sem mais itens). */
	struct FBQOcasiao
	{
		const TCHAR* Nome;
		const TCHAR* Titulo;
		const TCHAR* Flores[4];
		const TCHAR* Cores[4];
		const TCHAR* Papeis[3];
		const TCHAR* Fitas[3];
	};
	const FBQOcasiao BQ_OCASIOES[] = {
		{ TEXT("aniversario"), TEXT("Aniversario"), { TEXT("girassol"), TEXT("gerbera_laranja"), TEXT("gerbera_rosa"), TEXT("rosa_amarela") },
			{ TEXT("amarelo"), TEXT("laranja"), TEXT("rosa"), nullptr }, { TEXT("papel_kraft"), TEXT("papel_coreano_rosa"), TEXT("celofane") },
			{ TEXT("fita_juta"), TEXT("fita_cetim_rosa"), TEXT("fita_cetim_vermelha") } },
		{ TEXT("namoro"), TEXT("Namoro"), { TEXT("rosa_vermelha"), TEXT("tulipa_vermelha"), TEXT("rosa_rosa"), nullptr },
			{ TEXT("vermelho"), TEXT("rosa"), nullptr, nullptr }, { TEXT("papel_coreano_preto"), TEXT("papel_kraft"), TEXT("papel_coreano_rosa") },
			{ TEXT("fita_cetim_vermelha"), TEXT("fita_cetim_branca"), nullptr } },
		{ TEXT("casamento"), TEXT("Casamento"), { TEXT("rosa_branca"), TEXT("lirio_branco"), TEXT("lisianthus_branco"), nullptr },
			{ TEXT("branco"), nullptr, nullptr, nullptr }, { TEXT("papel_seda_branco"), TEXT("celofane"), nullptr },
			{ TEXT("fita_cetim_branca"), nullptr, nullptr } },
		{ TEXT("formatura"), TEXT("Formatura"), { TEXT("girassol"), TEXT("rosa_amarela"), TEXT("gerbera_laranja"), nullptr },
			{ TEXT("amarelo"), TEXT("laranja"), nullptr, nullptr }, { TEXT("papel_kraft"), TEXT("celofane"), nullptr },
			{ TEXT("fita_juta"), TEXT("fita_cetim_vermelha"), nullptr } },
		{ TEXT("condolencias"), TEXT("Condolencias"), { TEXT("crisantemo_branco"), TEXT("lirio_branco"), TEXT("rosa_branca"), nullptr },
			{ TEXT("branco"), nullptr, nullptr, nullptr }, { TEXT("papel_seda_branco"), TEXT("papel_kraft"), nullptr },
			{ TEXT("fita_cetim_branca"), nullptr, nullptr } },
		{ TEXT("maes"), TEXT("Dia das maes"), { TEXT("rosa_rosa"), TEXT("gerbera_rosa"), TEXT("lisianthus_branco"), TEXT("alstroemeria") },
			{ TEXT("rosa"), TEXT("branco"), nullptr, nullptr }, { TEXT("papel_coreano_rosa"), TEXT("papel_seda_branco"), nullptr },
			{ TEXT("fita_cetim_rosa"), TEXT("fita_cetim_branca"), nullptr } },
		{ TEXT("agradecimento"), TEXT("Agradecimento"), { TEXT("alstroemeria"), TEXT("girassol"), TEXT("gerbera_laranja"), nullptr },
			{ TEXT("laranja"), TEXT("amarelo"), nullptr, nullptr }, { TEXT("papel_kraft"), nullptr, nullptr },
			{ TEXT("fita_juta"), nullptr, nullptr } },
		{ TEXT("desculpas"), TEXT("Pedido de desculpas"), { TEXT("tulipa_vermelha"), TEXT("rosa_branca"), TEXT("lisianthus_roxo"), TEXT("rosa_rosa") },
			{ TEXT("branco"), TEXT("rosa"), TEXT("roxo"), nullptr }, { TEXT("papel_coreano_rosa"), TEXT("papel_seda_branco"), TEXT("celofane") },
			{ TEXT("fita_cetim_branca"), TEXT("fita_cetim_rosa"), nullptr } },
		{ TEXT("melhoras"), TEXT("Melhoras"), { TEXT("gerbera_laranja"), TEXT("girassol"), TEXT("gerbera_rosa"), TEXT("alstroemeria") },
			{ TEXT("amarelo"), TEXT("laranja"), TEXT("rosa"), nullptr }, { TEXT("celofane"), TEXT("papel_kraft"), nullptr },
			{ TEXT("fita_juta"), TEXT("fita_cetim_rosa"), nullptr } },
		{ TEXT("so porque sim"), TEXT("So porque sim"), { TEXT("lisianthus_roxo"), TEXT("rosa_rosa"), TEXT("girassol"), TEXT("alstroemeria") },
			{ TEXT("roxo"), TEXT("rosa"), TEXT("amarelo"), TEXT("vermelho") }, { TEXT("papel_kraft"), TEXT("papel_coreano_rosa"), TEXT("papel_coreano_preto") },
			{ TEXT("fita_juta"), TEXT("fita_cetim_rosa"), TEXT("fita_cetim_vermelha") } },
	};
	constexpr int32 BQ_NUM_OCASIOES = static_cast<int32>(UE_ARRAY_COUNT(BQ_OCASIOES));
	constexpr int32 BQ_NUM_NOMES = static_cast<int32>(UE_ARRAY_COUNT(BQ_NOMES));

	const TCHAR* BQ_CORES_VALIDAS[] = { TEXT("vermelho"), TEXT("branco"), TEXT("rosa"), TEXT("amarelo"), TEXT("laranja"), TEXT("roxo") };
	/** Papeis e fitas neutros combinam com tudo. */
	const TCHAR* BQ_NEUTROS[] = { TEXT("papel_kraft"), TEXT("papel_seda_branco"), TEXT("celofane"), TEXT("fita_juta"), TEXT("fita_cetim_branca") };

	int32 BQ_IndiceOcasiao(const FString& Nome)
	{
		for (int32 i = 0; i < BQ_NUM_OCASIOES; i++)
			if (Nome.Equals(BQ_OCASIOES[i].Nome, ESearchCase::IgnoreCase)) return i;
		return INDEX_NONE;
	}

	FString BQ_TituloOcasiao(const FString& Nome)
	{
		const int32 I = BQ_IndiceOcasiao(Nome);
		return I == INDEX_NONE ? Nome : FString(BQ_OCASIOES[I].Titulo);
	}

	bool BQ_CorValida(const FString& Cor)
	{
		for (const TCHAR* C : BQ_CORES_VALIDAS)
			if (Cor == C) return true;
		return false;
	}

	bool BQ_Neutro(const TCHAR* Id)
	{
		for (const TCHAR* N : BQ_NEUTROS)
			if (FCString::Strcmp(N, Id) == 0) return true;
		return false;
	}

	/** Familia de cor pelo matiz (HSV da cor sRGB): vermelho, rosa, laranja, amarelo, verde, azul, roxo, branco, preto. */
	FString BQ_Familia(const TCHAR* CorHexItem)
	{
		const FColor C = FColor::FromHex(CorHexItem);
		const float Rr = C.R / 255.f, Gg = C.G / 255.f, Bb = C.B / 255.f;
		const float Mx = FMath::Max3(Rr, Gg, Bb), Mn = FMath::Min3(Rr, Gg, Bb), Dl = Mx - Mn;
		const float Sat = Mx > 0.f ? Dl / Mx : 0.f;
		if (Sat < 0.15f) return Mx > 0.6f ? TEXT("branco") : TEXT("preto");
		float Hue;
		if (Mx == Rr) Hue = 60.f * FMath::Fmod((Gg - Bb) / Dl + 6.f, 6.f);
		else if (Mx == Gg) Hue = 60.f * ((Bb - Rr) / Dl + 2.f);
		else Hue = 60.f * ((Rr - Gg) / Dl + 4.f);
		if (Hue < 15.f || Hue >= 320.f) return (Sat < 0.65f && Mx > 0.8f) ? TEXT("rosa") : TEXT("vermelho");
		if (Hue < 40.f) return TEXT("laranja");
		if (Hue < 70.f) return TEXT("amarelo");
		if (Hue < 170.f) return TEXT("verde");
		if (Hue < 260.f) return TEXT("azul");
		return TEXT("roxo");
	}

	bool BQ_Vizinhas(const FString& A, const FString& B)
	{
		auto Par = [&A, &B](const TCHAR* X, const TCHAR* Y) { return (A == X && B == Y) || (A == Y && B == X); };
		return Par(TEXT("vermelho"), TEXT("rosa")) || Par(TEXT("rosa"), TEXT("roxo")) || Par(TEXT("laranja"), TEXT("amarelo"))
			|| Par(TEXT("laranja"), TEXT("vermelho"));
	}

	/** Quanto um papel ou fita combina com as cores das flores (0..1). */
	float BQ_Combina(const FItemBuque& It, const TSet<FString>& Familias)
	{
		if (BQ_Neutro(It.Id) || Familias.Num() == 0) return 1.f;
		const FString F = BQ_Familia(It.CorHex);
		if (F == TEXT("preto"))
		{
			for (const FString& Fa : Familias)
				if (Fa != TEXT("vermelho") && Fa != TEXT("branco") && Fa != TEXT("roxo") && Fa != TEXT("rosa")) return 0.6f;
			return 1.f;
		}
		if (Familias.Contains(F)) return 1.f;
		for (const FString& Fa : Familias)
			if (BQ_Vizinhas(F, Fa)) return 0.75f;
		return 0.4f;
	}

	FString BQ_Reais(float Valor)
	{
		return FString::Printf(TEXT("R$ %.2f"), Valor).Replace(TEXT("."), TEXT(","));
	}

	float BQ_Centavos(float Valor) { return FMath::RoundToFloat(Valor * 100.f) / 100.f; }
	float BQ_Arred5(float Valor) { return FMath::Max(5.f, FMath::RoundToFloat(Valor / 5.f) * 5.f); }

	/** Cores do papel e das flores (para o cliente segurar o buque). */
	void BQ_CoresDoBuque(FPedidoBuque& P)
	{
		const TArray<FItemBuque>& Cat = CatalogoBuque();
		P.CorPapel = Cat.IsValidIndex(P.EmbrulhoUsado) ? AMundoFlor::HexCor(Cat[P.EmbrulhoUsado].CorHex) : AMundoFlor::HexCor(TEXT("#c79a66"));
		P.CoresFlores.Reset();
		for (const FHasteBuque& H : P.Montado)
			if (Cat.IsValidIndex(H.Item) && Cat[H.Item].Cat == ECatBuque::Flor && P.CoresFlores.Num() < 12)
				P.CoresFlores.Add(AMundoFlor::HexCor(Cat[H.Item].CorHex));
	}
}

// >>> BUQUES_GEO (trecho compilado tambem fora da engine pelo teste de render: so usa FBuqueGeo e o kit de cores)
namespace
{
	// ---------- quadro de cortica e prateleira de prontos: acabamento (metros Unity; lugares no API_DEPOSITO.md) ----------
	constexpr float BQ_QUADRO_X = 5.3f, BQ_QUADRO_Y = 1.6f, BQ_QUADRO_Z = 4.1f;   // centro e face da parede
	constexpr float BQ_QUADRO_LARG = 1.04f, BQ_QUADRO_ALT = 0.74f;
	constexpr float BQ_MOLDURA = 0.045f, BQ_MOLDURA_FUNDO = 0.03f;                 // largura e profundidade da moldura
	constexpr int32 BQ_PINTAS_CORTICA = 320;                                        // pintinhas da cortica
	constexpr float BQ_PRONTOS_X = 5.57f, BQ_PRONTOS_Y = 0.93f, BQ_PRONTOS_Z0 = 5.7f, BQ_PRONTOS_Z1 = 7.3f;
	constexpr float BQ_PRONTOS_PAREDE = 5.9f;                                       // face da parede direita
	constexpr float BQ_BANDEJA_X0 = 5.44f, BQ_BANDEJA_Z0 = 5.42f, BQ_BANDEJA_Z1 = 7.58f;
	constexpr float BQ_PRONTO_BASE = 0.016f;                                        // fundo da bandeja: os baldes ficam em cima
	constexpr float BQ_BALDE_RAIO = 0.11f, BQ_BALDE_ALT = 0.22f, BQ_PRONTO_AMARRIO = 0.24f;
	constexpr float BQ_RIPADO_Y1 = 1.875f;                                          // topo do painel ripado atras dos baldes
	constexpr float BQ_RIPADO_FUNDO = 0.054f;                                       // as ripas ficam na frente da meia-cana do lambri
	constexpr float BQ_PRATELEIRA_Y = 1.875f, BQ_LETREIRO_Y = 2.1f;                 // prateleirinha de cima e meio do letreiro
	constexpr float BQ_LETREIRO_LARG = 1.3f, BQ_LETREIRO_ALT = 0.2f;

	/** Papel retangular colado no quadro (Unity: centro x, y; medidas em cm; giro no plano da parede, graus). */
	void BQ_Papelzinho(FBuqueGeo& G, UMaterialInterface* Mat, float X, float Y, float Larg, float Alt, float Giro, float Camada)
	{
		const FVector C = AMundoFlor::U(X, Y, BQ_QUADRO_Z + 0.02f) + FVector(0.06f + 0.05f * Camada, 0.f, 0.f);
		G.Caixa(Mat, C, FVector(0.025f, Larg * 0.5f, Alt * 0.5f), FQuat(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(Giro)));
	}

	/** Moldura, parafusos, pintas da cortica e enfeites do quadro de pedidos (os post-its sao componentes a parte). */
	void BQ_QuadroGeo(FBuqueGeo& G, AMundoFlor* M)
	{
		const float FX = BQ_QUADRO_X, FY = BQ_QUADRO_Y, ZW = BQ_QUADRO_Z;
		UMaterialInterface* Moldura = M->Cor(TEXT("#8a5a36"), 0.55f);
		UMaterialInterface* Filete = M->Cor(TEXT("#6b4127"), 0.5f);
		const float Prof = BQ_MOLDURA_FUNDO * 100.f, Larg = BQ_MOLDURA * 100.f;
		const float LargTotal = BQ_QUADRO_LARG * 100.f + 2.f * Larg;
		// Moldura de 4,5 cm com um filete mais escuro por dentro (a cortica fica rebaixada).
		for (float S : { -1.f, 1.f })
		{
			const FVector Horiz = AMundoFlor::U(FX, FY + S * (BQ_QUADRO_ALT + BQ_MOLDURA) * 0.5f, ZW) + FVector(Prof * 0.5f, 0.f, 0.f);
			G.Caixa(Moldura, Horiz, FVector(Prof * 0.5f, LargTotal * 0.5f, Larg * 0.5f));
			G.Caixa(Filete, Horiz + FVector(Prof * 0.5f + 0.15f, 0.f, -S * (Larg * 0.5f - 0.5f)), FVector(0.15f, BQ_QUADRO_LARG * 50.f, 0.5f));
			const FVector Vert = AMundoFlor::U(FX + S * (BQ_QUADRO_LARG + BQ_MOLDURA) * 0.5f, FY, ZW) + FVector(Prof * 0.5f, 0.f, 0.f);
			// As verticais ficam entre as horizontais (sem pecas sobrepostas nos cantos).
			G.Caixa(Moldura, Vert, FVector(Prof * 0.5f - 0.05f, Larg * 0.5f, BQ_QUADRO_ALT * 50.f));
			G.Caixa(Filete, Vert + FVector(Prof * 0.5f + 0.1f, -S * (Larg * 0.5f - 0.5f), 0.f), FVector(0.15f, 0.5f, BQ_QUADRO_ALT * 50.f - 1.f));
		}
		// Parafusos de latao nos quatro cantos (presa na parede).
		const FQuat ParaFora = GeoGiro(FVector(0.f, 1.f, 0.f), FVector(0.f, 0.f, 1.f));
		UMaterialInterface* Latao = M->Cor(TEXT("#b08d57"), 0.35f, 0.8f);
		for (float SX : { -1.f, 1.f })
			for (float SY : { -1.f, 1.f })
			{
				G.Xf = FTransform(ParaFora, AMundoFlor::U(FX + SX * (BQ_QUADRO_LARG + BQ_MOLDURA) * 0.5f, FY + SY * (BQ_QUADRO_ALT + BQ_MOLDURA) * 0.5f, ZW) + FVector(Prof, 0.f, 0.f));
				G.Torno(Latao, { FVector2D(0.f, 0.f), FVector2D(0.65f, 0.f), FVector2D(0.55f, 0.25f), FVector2D(0.f, 0.32f) }, 10, 50.f);
				G.Xf = FTransform::Identity;
			}
		// Cortica: pintas claras e escuras (a placa lisa com a dica e um M->Caixa em ConstruirQuadro).
		FRandomStream R(4242);
		UMaterialInterface* Pintas[] = { M->Cor(TEXT("#a5754a"), 0.95f), M->Cor(TEXT("#e0b98c"), 0.95f), M->Cor(TEXT("#8f633d"), 0.95f) };
		for (int32 i = 0; i < BQ_PINTAS_CORTICA; i++)
		{
			const float X = FX + R.FRandRange(-0.5f, 0.5f) * (BQ_QUADRO_LARG - 0.01f);
			const float Y = FY + R.FRandRange(-0.5f, 0.5f) * (BQ_QUADRO_ALT - 0.01f);
			const float T = R.FRandRange(0.12f, 0.35f);
			G.Caixa(Pintas[i % 3], AMundoFlor::U(X, Y, ZW + 0.02f) + FVector(0.02f, 0.f, 0.f), FVector(0.02f, T, T * R.FRandRange(0.6f, 1.4f)),
				FQuat(FVector(1.f, 0.f, 0.f), R.FRandRange(0.f, UE_PI)));
		}
		// Enfeites na faixa de baixo (os post-its dos pedidos ocupam as duas fileiras de cima).
		UMaterialInterface* Branco = M->Cor(TEXT("#fbfaf6"), 0.8f);
		UMaterialInterface* Kraft = M->Cor(TEXT("#cda57a"), 0.9f);
		// Foto polaroide de um buque: moldura branca, foto com fundo rosado e "flores" (pintas coloridas).
		BQ_Papelzinho(G, Branco, 4.93f, 1.42f, 9.f, 10.5f, -6.f, 0.f);
		BQ_Papelzinho(G, M->Cor(TEXT("#f3d9d3"), 0.7f), 4.932f, 1.432f, 7.6f, 7.4f, -6.f, 1.f);
		const TCHAR* CoresFoto[] = { TEXT("#d81b60"), TEXT("#f48fb1"), TEXT("#fff3e0"), TEXT("#ffb300"), TEXT("#4f8a3a"), TEXT("#4f8a3a") };
		for (int32 i = 0; i < 16; i++)
		{
			const float A = i * 2.4f, Rr = 0.026f * FMath::Sqrt((i + 0.5f) / 16.f);
			BQ_Papelzinho(G, M->Cor(CoresFoto[i % 6], 0.7f), 4.932f + Rr * FMath::Cos(A), 1.445f + Rr * FMath::Sin(A) * 0.8f, 1.4f, 1.3f, 0.f, 2.f);
		}
		BQ_Papelzinho(G, Kraft, 4.932f, 1.40f, 1.4f, 2.2f, 0.f, 2.f);
		// Cartao-postal de kraft com raminho desenhado, calendario de parede e cartoes de visita.
		BQ_Papelzinho(G, Kraft, 5.13f, 1.37f, 14.f, 9.f, 4.f, 0.f);
		for (int32 i = 0; i < 5; i++)
			BQ_Papelzinho(G, M->Cor(TEXT("#5f8f74"), 0.8f), 5.09f + 0.016f * i, 1.36f + 0.012f * (i % 2), 1.2f, 2.4f, 30.f - 15.f * i, 1.f);
		BQ_Papelzinho(G, M->Cor(TEXT("#c2185b"), 0.7f), 5.17f, 1.39f, 2.2f, 2.2f, 10.f, 1.f);
		BQ_Papelzinho(G, Branco, 5.38f, 1.40f, 13.f, 17.f, -2.f, 0.f);
		BQ_Papelzinho(G, M->Cor(TEXT("#c62828"), 0.6f), 5.381f, 1.455f, 12.6f, 3.2f, -2.f, 1.f);
		UMaterialInterface* Grade = M->Cor(TEXT("#b9b4aa"), 0.8f);
		for (int32 i = 0; i < 5; i++) BQ_Papelzinho(G, Grade, 5.38f + 0.0004f * i, 1.425f - 0.024f * i, 11.f, 0.12f, -2.f, 1.f);
		for (int32 i = 0; i < 6; i++) BQ_Papelzinho(G, Grade, 5.335f + 0.018f * i, 1.375f, 0.12f, 10.f, -2.f, 1.f);
		BQ_Papelzinho(G, M->Cor(TEXT("#2e6b4f"), 0.6f), 5.6f, 1.33f, 8.5f, 5.f, 7.f, 0.f);
		BQ_Papelzinho(G, Branco, 5.66f, 1.46f, 8.5f, 5.f, -5.f, 0.f);
		// Mostruario de fitas: tira de kraft com retalhos colados.
		BQ_Papelzinho(G, Kraft, 5.8f, 1.42f, 4.f, 17.f, 0.f, 0.f);
		const TCHAR* Retalhos[] = { TEXT("#e2477e"), TEXT("#c4161c"), TEXT("#d4a64a"), TEXT("#b39ddb"), TEXT("#fbf8f1") };
		for (int32 i = 0; i < 5; i++) BQ_Papelzinho(G, M->Cor(Retalhos[i], 0.3f), 5.8f, 1.48f - 0.03f * i, 5.4f, 1.6f, 0.f, 1.f);
		// Flor prensada (cinco petalas) presa no canto.
		UMaterialInterface* Prensada = M->Cor(TEXT("#e07a9a"), 0.8f);
		const FVector FlorC = AMundoFlor::U(5.52f, 1.53f, ZW + 0.02f) + FVector(0.12f, 0.f, 0.f);
		for (int32 i = 0; i < 5; i++)
		{
			const float A = i * 2.f * UE_PI / 5.f;
			const FVector D(0.f, FMath::Cos(A), FMath::Sin(A));
			G.Petala(Prensada, FlorC + D * 0.3f, D, FVector::CrossProduct(FVector(1.f, 0.f, 0.f), D), 1.8f, 1.5f, 1.f, 0.f, 0.f, 3);
		}
		G.Tubo(M->Cor(TEXT("#6d8a4a"), 0.8f), { FlorC - FVector(0.f, 0.f, 0.5f), FlorC + FVector(0.08f, -0.8f, -4.5f) }, 0.12f, 0.1f, 4);
		// Percevejos coloridos segurando os papeis.
		const TCHAR* CoresPino[] = { TEXT("#d32f2f"), TEXT("#1e88e5"), TEXT("#fdd835"), TEXT("#43a047"), TEXT("#8e24aa"), TEXT("#fb8c00"), TEXT("#d32f2f") };
		const FVector2f Pinos[] = { FVector2f(4.935f, 1.465f), FVector2f(5.08f, 1.405f), FVector2f(5.38f, 1.475f), FVector2f(5.6f, 1.345f),
			FVector2f(5.665f, 1.475f), FVector2f(5.8f, 1.5f), FVector2f(5.52f, 1.53f) };
		for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Pinos)); i++)
			ObjPercevejo(G, M->Cor(CoresPino[i], 0.35f), FTransform(ParaFora, AMundoFlor::U(Pinos[i].X, Pinos[i].Y, ZW + 0.02f) + FVector(0.25f, 0.f, 0.f)));
	}

	/**
	 * Aparador de buques prontos em cima do armario baixo: bandeja de madeira, painel ripado na parede, prateleirinha,
	 * letreiro pendurado e quatro baldes de inox com agua (os buques e os cartoes sao componentes a parte).
	 */
	void BQ_PrateleiraGeo(FBuqueGeo& G, AMundoFlor* M)
	{
		const float XW = BQ_PRONTOS_PAREDE, Y0 = BQ_PRONTOS_Y;
		const float ZC = (BQ_BANDEJA_Z0 + BQ_BANDEJA_Z1) * 0.5f, Comp = BQ_BANDEJA_Z1 - BQ_BANDEJA_Z0;
		UMaterialInterface* Madeira = M->Cor(TEXT("#b07a4a"), 0.6f);
		UMaterialInterface* Ripa = M->Cor(TEXT("#d9b98e"), 0.7f);
		UMaterialInterface* Inox = M->Cor(TEXT("#d6dbde"), 0.2f, 0.95f);
		UMaterialInterface* Agua = M->Filme(TEXT("#bcd9e2"), 0.45f);
		auto Bloco = [&G](UMaterialInterface* Mat, float X0, float X1, float Ya, float Yb, float Za, float Zb)
		{
			// Caixa de canto a canto em metros Unity.
			G.Caixa(Mat, AMundoFlor::U((X0 + X1) * 0.5f, (Ya + Yb) * 0.5f, (Za + Zb) * 0.5f), FVector((Zb - Za) * 50.f, (X1 - X0) * 50.f, (Yb - Ya) * 50.f));
		};
		// Bandeja rasa com bordas (os baldes ficam dentro, a agua que pinga fica nela).
		Bloco(Madeira, BQ_BANDEJA_X0, XW - 0.01f, Y0, Y0 + BQ_PRONTO_BASE, BQ_BANDEJA_Z0, BQ_BANDEJA_Z1);
		Bloco(Madeira, BQ_BANDEJA_X0, BQ_BANDEJA_X0 + 0.018f, Y0, Y0 + 0.055f, BQ_BANDEJA_Z0, BQ_BANDEJA_Z1);
		for (float Z : { BQ_BANDEJA_Z0, BQ_BANDEJA_Z1 - 0.018f })
			Bloco(Madeira, BQ_BANDEJA_X0, XW - 0.01f, Y0, Y0 + 0.055f, Z, Z + 0.018f);
		// Painel ripado: duas travessas na parede (acima do lambri) e ripas verticais com fresta na frente da meia-cana do
		// lambri (que sai 5 cm da parede); a prateleirinha de cima apoia no topo das ripas.
		const int32 NRipas = 15;
		const float Passo = Comp / NRipas;
		const float XR = XW - BQ_RIPADO_FUNDO;
		UMaterialInterface* Travessa = M->Cor(TEXT("#8a5a36"), 0.7f);
		for (float Yt : { 1.13f, BQ_RIPADO_Y1 - 0.1f })
			Bloco(Travessa, XR, XW, Yt, Yt + 0.045f, BQ_BANDEJA_Z0 + 0.03f, BQ_BANDEJA_Z1 - 0.03f);
		for (int32 i = 0; i < NRipas; i++)
		{
			const float Za = BQ_BANDEJA_Z0 + i * Passo + 0.004f;
			Bloco(Ripa, XR - 0.016f, XR, Y0 + 0.02f, BQ_RIPADO_Y1, Za, Za + Passo - 0.008f);
		}
		Bloco(Madeira, XW - 0.21f, XR - 0.016f, BQ_PRATELEIRA_Y, BQ_PRATELEIRA_Y + 0.025f, BQ_BANDEJA_Z0 - 0.02f, BQ_BANDEJA_Z1 + 0.02f);
		Bloco(Madeira, XR - 0.016f, XW - 0.004f, BQ_PRATELEIRA_Y, BQ_PRATELEIRA_Y + 0.025f, BQ_BANDEJA_Z0 - 0.02f, BQ_BANDEJA_Z1 + 0.02f);
		// Letreiro de madeira pintada pendurado por dois cordoes num prego (o texto e um componente).
		{
			const float XL = XW - 0.025f;
			const float LZ0 = ZC - BQ_LETREIRO_LARG * 0.5f, LZ1 = ZC + BQ_LETREIRO_LARG * 0.5f;
			const float LY0 = BQ_LETREIRO_Y - BQ_LETREIRO_ALT * 0.5f, LY1 = BQ_LETREIRO_Y + BQ_LETREIRO_ALT * 0.5f;
			Bloco(M->Cor(TEXT("#4f7f63"), 0.65f), XL - 0.018f, XL, LY0, LY1, LZ0, LZ1);
			Bloco(M->Cor(TEXT("#3c634c"), 0.6f), XL - 0.016f, XL + 0.002f, LY0 - 0.008f, LY0, LZ0 - 0.008f, LZ1 + 0.008f);
			Bloco(M->Cor(TEXT("#3c634c"), 0.6f), XL - 0.016f, XL + 0.002f, LY1, LY1 + 0.008f, LZ0 - 0.008f, LZ1 + 0.008f);
			UMaterialInterface* Creme = M->Cor(TEXT("#f3ead3"), 0.7f);
			const float XF = XL - 0.0185f;   // face pintada
			Bloco(Creme, XF - 0.001f, XF, LY0 + 0.022f, LY0 + 0.027f, LZ0 + 0.03f, LZ1 - 0.03f);
			Bloco(Creme, XF - 0.001f, XF, LY1 - 0.027f, LY1 - 0.022f, LZ0 + 0.03f, LZ1 - 0.03f);
			Bloco(Creme, XF - 0.001f, XF, LY0 + 0.022f, LY1 - 0.022f, LZ0 + 0.03f, LZ0 + 0.035f);
			Bloco(Creme, XF - 0.001f, XF, LY0 + 0.022f, LY1 - 0.022f, LZ1 - 0.035f, LZ1 - 0.03f);
			// Florzinhas pintadas nas pontas.
			for (float Zf : { LZ0 + 0.075f, LZ1 - 0.075f })
			{
				const FVector Cf = AMundoFlor::U(XF - 0.0012f, BQ_LETREIRO_Y, Zf);
				for (int32 i = 0; i < 5; i++)
				{
					const float A = i * 2.f * UE_PI / 5.f;
					const FVector D(0.f, FMath::Cos(A), FMath::Sin(A));
					G.Petala(M->Cor(TEXT("#f6b8c8"), 0.7f), Cf + D * 0.4f, D, FVector::CrossProduct(FVector(-1.f, 0.f, 0.f), D), 3.f, 2.4f, 1.f, 0.f, 0.f, 3);
				}
				G.Elipsoide(M->Cor(TEXT("#f2c230"), 0.6f), Cf, FQuat::Identity, FVector(0.6f, 0.9f, 0.9f), 8, 5);
			}
			// Cordoes do prego ate as argolas nas pontas de cima.
			UMaterialInterface* Corda = M->Cor(TEXT("#e9dcc3"), 0.95f);
			UMaterialInterface* Latao = M->Cor(TEXT("#b08d57"), 0.35f, 0.8f);
			const FVector Prego = AMundoFlor::U(XL - 0.004f, LY1 + 0.17f, ZC);
			for (float S : { -1.f, 1.f })
			{
				const FVector Argola = AMundoFlor::U(XL - 0.009f, LY1 + 0.006f, ZC + S * (BQ_LETREIRO_LARG * 0.5f - 0.1f));
				G.Tubo(Corda, { Prego, FMath::Lerp(Prego, Argola, 0.5f) + FVector(0.f, 0.3f, -0.4f), Argola }, 0.2f, 0.2f, 5);
				G.Tubo(Latao, { Argola + FVector(-0.6f, 0.f, 0.f), Argola + FVector(0.f, 0.f, 0.6f), Argola + FVector(0.6f, 0.f, 0.f) }, 0.15f, 0.15f, 4);
			}
			// Cabeca do prego (eixo saindo da parede direita, para -x).
			G.Xf = FTransform(GeoGiro(FVector(1.f, 0.f, 0.f), FVector(0.f, 0.f, 1.f)), Prego);
			G.Torno(Latao, { FVector2D(0.f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.5f, 0.2f), FVector2D(0.f, 0.25f) }, 10, 50.f);
			G.Xf = FTransform::Identity;
		}
		// Baldes de inox com agua e duas alcas de lado.
		for (int32 k = 0; k < 4; k++)
		{
			const float Z = FMath::Lerp(BQ_PRONTOS_Z0, BQ_PRONTOS_Z1, k / 3.f);
			const FVector Pe = AMundoFlor::U(BQ_PRONTOS_X, Y0 + BQ_PRONTO_BASE, Z);
			const float RB = BQ_BALDE_RAIO * 100.f - 2.f, RT = BQ_BALDE_RAIO * 100.f, H = BQ_BALDE_ALT * 100.f;
			ObjBalde(G, Inox, Agua, FTransform(Pe), RB, RT, H, H * 0.68f, false);
			for (float S : { -1.f, 1.f })
			{
				TArray<FVector> Alca;
				for (int32 i = 0; i <= 8; i++)
				{
					const float A = UE_PI * i / 8.f;
					Alca.Add(Pe + FVector(S * (RT + 0.2f + 1.6f * FMath::Sin(A)), 2.4f * FMath::Cos(A), H - 4.f));
				}
				G.Tubo(Inox, Alca, 0.3f, 0.3f, 6);
			}
		}
	}
}
// <<< BUQUES_GEO

// ======================= montagem do ator =======================

ABuques::ABuques()
{
	PrimaryActorTick.bCanEverTick = true;
	Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	RootComponent = Raiz;
	// Na montagem o componente de entrada deste ator fica no topo da pilha e bloqueia o do jogador.
	bBlockInput = true;
}

void ABuques::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	SomTesoura = M->CarregarSom(TEXT("tesoura"));
	SomPapel = M->CarregarSom(TEXT("papel_buque"));
	SomCaixa = M->CarregarSom(TEXT("caixa_registradora"));
	ConstruirEstudio();
	ConstruirQuadro();
	ConstruirPrateleira();
	AtualizarQuadro(true);
	AtualizarPrateleira();
}

UStaticMeshComponent* ABuques::Peca(USceneComponent* Pai, int32 Forma, const FVector& Pos, const FRotator& Rot, const FVector& Escala, UMaterialInterface* Mat, bool bSombra)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Pai ? Pai : Raiz);
	C->SetStaticMesh(M->MalhaBasica(Forma));
	C->SetRelativeLocationAndRotation(Pos, Rot);
	C->SetRelativeScale3D(Escala);
	if (Mat) C->SetMaterial(0, Mat);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bSombra);
	C->RegisterComponent();
	return C;
}

void ABuques::ConstruirEstudio()
{
	// Sala fechada (bloqueia o sol e o ceu) com bancada de madeira, fundo rosado, prateleira desfocada e luz de estudio
	// em tres pontos (principal, preenchimento e contraluz). Fica escondida fora da montagem.
	Estudio = NewObject<USceneComponent>(this, TEXT("Estudio"));
	Estudio->SetupAttachment(Raiz);
	Estudio->SetRelativeLocation(BQ_ESTUDIO);
	Estudio->RegisterComponent();

	UMaterialInterface* Parede = M->Cor(TEXT("#f3e7da"), 0.95f);
	UMaterialInterface* Fundo = M->Cor(TEXT("#f4ddd2"), 0.95f);
	UMaterialInterface* Rodape = M->Cor(TEXT("#cfe0cc"), 0.9f);
	UMaterialInterface* Madeira = M->Chao(TEXT("madeira_cor"), 1.f, AMundoFlor::HexCor(TEXT("#f0d7b4")));
	UMaterialInterface* MadeiraEscura = M->Cor(TEXT("#9b6b43"), 0.7f);
	// Sala: piso, teto e quatro paredes (o fundo fica 2,5 m atras do buque).
	Peca(Estudio, 0, FVector(-100.f, 0.f, -95.f), FRotator::ZeroRotator, FVector(7.4f, 9.4f, 0.2f), M->Cor(TEXT("#c9b29a"), 0.9f));
	Peca(Estudio, 0, FVector(-100.f, 0.f, 355.f), FRotator::ZeroRotator, FVector(7.4f, 9.4f, 0.2f), Parede);
	Peca(Estudio, 0, FVector(260.f, 0.f, 130.f), FRotator::ZeroRotator, FVector(0.2f, 9.4f, 4.6f), Fundo);
	Peca(Estudio, 0, FVector(248.f, 0.f, -35.f), FRotator::ZeroRotator, FVector(0.04f, 9.2f, 1.2f), Rodape, false);
	Peca(Estudio, 0, FVector(-460.f, 0.f, 130.f), FRotator::ZeroRotator, FVector(0.2f, 9.4f, 4.6f), Parede);
	Peca(Estudio, 0, FVector(-100.f, 470.f, 130.f), FRotator::ZeroRotator, FVector(7.4f, 0.2f, 4.6f), Parede);
	Peca(Estudio, 0, FVector(-100.f, -470.f, 130.f), FRotator::ZeroRotator, FVector(7.4f, 0.2f, 4.6f), Parede);
	// Bancada (tampo em z 0) com saia e pes.
	Peca(Estudio, 0, FVector(0.f, 0.f, -3.f), FRotator::ZeroRotator, FVector(1.3f, 2.4f, 0.06f), Madeira);
	Peca(Estudio, 0, FVector(0.f, 0.f, -12.f), FRotator::ZeroRotator, FVector(1.2f, 2.3f, 0.12f), MadeiraEscura, false);
	for (float SX : { -1.f, 1.f })
		for (float SY : { -1.f, 1.f })
			Peca(Estudio, 0, FVector(SX * 58.f, SY * 112.f, -52.f), FRotator::ZeroRotator, FVector(0.07f, 0.07f, 0.86f), MadeiraEscura, false);
	// Vaso de vidro que segura o buque em pe (o talo vai ate o fundo) e a agua.
	Peca(Estudio, 1, FVector(0.f, 0.f, 9.f), FRotator::ZeroRotator, FVector(0.155f, 0.155f, 0.18f), M->Filme(TEXT("#e6f4fb"), 0.22f), false);
	Peca(Estudio, 1, FVector(0.f, 0.f, 6.f), FRotator::ZeroRotator, FVector(0.145f, 0.145f, 0.12f), M->Filme(TEXT("#cde7ef"), 0.25f), false);
	Peca(Estudio, 1, FVector(0.f, 0.f, 0.4f), FRotator::ZeroRotator, FVector(0.16f, 0.16f, 0.008f), M->Filme(TEXT("#dff1f8"), 0.4f), false);
	// Na bancada, fora do centro: carreteis de fita deitados, tesoura de florista, folhas de papel cortadas e fita floral
	// (os mesmos objetos da bancada da loja; ficam desfocados).
	{
		FBuqueGeo Props;
		const TCHAR* CoresRolos[] = { TEXT("#e2477e"), TEXT("#c4161c"), TEXT("#d4a64a"), TEXT("#fbf8f1") };
		UMaterialInterface* Disco = M->Cor(TEXT("#f3f1ec"), 0.35f);
		for (int32 i = 0; i < 4; i++)
			ObjCarretel(Props, Disco, M->Cor(CoresRolos[i], 0.3f), FTransform(FRotator(0.f, 20.f * i, 0.f), FVector(25.f + i * 4.f, -62.f - i * 11.f, 2.f)),
				4.2f, 3.2f, 3.f, 0.f, 60 + i);
		UMaterialInterface* Inox = M->Cor(TEXT("#cfd5d8"), 0.3f, 0.8f);
		ObjTesoura(Props, Inox, M->Cor(TEXT("#3f8f5a"), 0.4f), FTransform(FRotator(0.f, 25.f, 0.f), FVector(-18.f, -52.f, 0.f)), 16.f, true);
		ObjFitaFloral(Props, M->Cor(TEXT("#5b8c3e"), 0.6f), M->Cor(TEXT("#a8835a"), 0.95f), FTransform(FVector(-8.f, -78.f, 0.7f)));
		const TCHAR* Papeis[] = { TEXT("papel_kraft"), TEXT("papel_coreano_rosa"), TEXT("papel_seda_branco") };
		for (int32 i = 0; i < 3; i++)
		{
			const int32 Idx = IndiceItemBuque(Papeis[i]);
			if (!CatalogoBuque().IsValidIndex(Idx)) continue;
			ObjFolhaPapel(Props, BuqueMatPapel(M, CatalogoBuque()[Idx]), FTransform(FRotator(0.f, 12.f - 20.f * i, 0.f), FVector(18.f - 2.f * i, 72.f + 2.f * i, 0.3f * i)),
				34.f, 42.f, 1.5f, 70 + i);
		}
		NovaMalhaDecor(Props, Estudio, false);
	}
	// Prateleira no fundo com potes de vidro e plantas (desfocadas pela profundidade de campo).
	Peca(Estudio, 0, FVector(236.f, 0.f, 92.f), FRotator::ZeroRotator, FVector(0.3f, 3.2f, 0.04f), MadeiraEscura);
	for (int32 i = 0; i < 4; i++)
		Peca(Estudio, 1, FVector(236.f, -40.f + i * 28.f, 104.f), FRotator::ZeroRotator, FVector(0.12f, 0.12f, 0.2f + 0.04f * (i % 2)),
			M->Filme(i % 2 ? TEXT("#e9f6ee") : TEXT("#fdf1e6"), 0.35f), false);
	const TCHAR* Plantas[] = { TEXT("samambaia_a"), TEXT("violeta_a"), TEXT("kalanchoe_a") };
	const float PlantaY[] = { -120.f, 85.f, 130.f };
	for (int32 i = 0; i < 3; i++)
		if (UStaticMesh* Malha = M->MalhaPlanta(Plantas[i]))
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetupAttachment(Estudio);
			C->SetStaticMesh(Malha);
			C->SetRelativeLocationAndRotation(FVector(236.f, PlantaY[i], 94.f), FRotator(0.f, 40.f * i, 0.f));
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->RegisterComponent();
		}

	// Luzes de estudio (candelas; exposicao fixa BQ_EV100 na camera).
	auto Spot = [this](const FVector& De, const FVector& Para, float Cd, float Alcance, const FLinearColor& Tom, bool bSombra, float Interno, float Externo)
	{
		USpotLightComponent* Luz = NewObject<USpotLightComponent>(this);
		Luz->SetupAttachment(Estudio);
		Luz->SetMobility(EComponentMobility::Movable);
		Luz->SetRelativeLocationAndRotation(De, (Para - De).Rotation());
		Luz->SetIntensityUnits(ELightUnits::Candelas);
		Luz->SetIntensity(Cd);
		Luz->SetAttenuationRadius(Alcance);
		Luz->SetLightColor(Tom);
		Luz->SetInnerConeAngle(Interno);
		Luz->SetOuterConeAngle(Externo);
		Luz->SetSourceRadius(14.f);
		Luz->SetCastShadows(bSombra);
		Luz->RegisterComponent();
	};
	auto Ponto = [this](const FVector& Onde, float Cd, float Alcance, const FLinearColor& Tom)
	{
		UPointLightComponent* Luz = NewObject<UPointLightComponent>(this);
		Luz->SetupAttachment(Estudio);
		Luz->SetMobility(EComponentMobility::Movable);
		Luz->SetRelativeLocation(Onde);
		Luz->SetIntensityUnits(ELightUnits::Candelas);
		Luz->SetIntensity(Cd);
		Luz->SetAttenuationRadius(Alcance);
		Luz->SetLightColor(Tom);
		Luz->SetCastShadows(false);
		Luz->RegisterComponent();
	};
	const FVector Centro(0.f, 0.f, BQ_AMARRIO_ALT + 12.f);
	Spot(FVector(-95.f, -75.f, 115.f), Centro, BQ_LUZ_CHAVE, 500.f, FLinearColor(1.f, 0.96f, 0.9f), true, 20.f, 42.f);
	Ponto(FVector(-120.f, 95.f, 55.f), BQ_LUZ_PREENCHE, 450.f, FLinearColor(0.92f, 0.95f, 1.f));
	Spot(FVector(80.f, 45.f, 140.f), Centro + FVector(0.f, 0.f, 8.f), BQ_LUZ_CONTRA, 450.f, FLinearColor(1.f, 0.97f, 0.92f), false, 18.f, 38.f);
	Ponto(FVector(170.f, 0.f, 130.f), BQ_LUZ_FUNDO, 350.f, FLinearColor(1.f, 0.9f, 0.86f));

	// Pivo do buque (gira com o mouse), malha do buque, fantasma da haste escolhida e ponto de mira.
	Pivo = NewObject<USceneComponent>(this, TEXT("PivoBuque"));
	Pivo->SetupAttachment(Estudio);
	Pivo->SetRelativeLocation(FVector(0.f, 0.f, BQ_AMARRIO_ALT));
	Pivo->RegisterComponent();
	MalhaBuque = NewObject<UProceduralMeshComponent>(this, TEXT("MalhaBuque"));
	MalhaBuque->SetupAttachment(Pivo);
	MalhaBuque->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MalhaBuque->RegisterComponent();
	MalhaFantasma = NewObject<UProceduralMeshComponent>(this, TEXT("MalhaFantasma"));
	MalhaFantasma->SetupAttachment(Pivo);
	MalhaFantasma->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MalhaFantasma->SetCastShadow(false);
	MalhaFantasma->RegisterComponent();
	Mira = Peca(Pivo, 2, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.022f), M->Emissivo(TEXT("#fff6e0"), 6.f), false);

	// Camera dedicada: tele curta, exposicao fixa, profundidade de campo rasa e vinheta leve.
	Camera = NewObject<UCameraComponent>(this, TEXT("CameraBuque"));
	Camera->SetupAttachment(Estudio);
	Camera->SetFieldOfView(BQ_CAM_FOV);
	Camera->bConstrainAspectRatio = false;
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_AutoExposureMinBrightness = true;
	PP.AutoExposureMinBrightness = BQ_EV100;
	PP.bOverride_AutoExposureMaxBrightness = true;
	PP.AutoExposureMaxBrightness = BQ_EV100;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = 0.f;
	PP.bOverride_DepthOfFieldFstop = true;
	PP.DepthOfFieldFstop = BQ_DOF_FSTOP;
	PP.bOverride_DepthOfFieldFocalDistance = true;
	PP.DepthOfFieldFocalDistance = BQ_CAM_DIST;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.35f;
	Camera->PostProcessBlendWeight = 1.f;
	Camera->RegisterComponent();
	Camera->Activate();
	AtualizarCamera(0.f);

	Estudio->SetVisibility(false, true);
}

UProceduralMeshComponent* ABuques::NovaMalhaDecor(const FBuqueGeo& G, USceneComponent* Pai, bool bSombra)
{
	UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(this);
	P->SetupAttachment(Pai ? Pai : Raiz);
	P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P->SetCastShadow(bSombra);
	P->RegisterComponent();
	G.Aplicar(P);
	return P;
}

void ABuques::ConstruirQuadro()
{
	// Quadro de cortica de verdade: placa (com a dica), moldura de madeira presa na parede com parafusos, pintas da
	// cortica, enfeites (foto, cartao-postal, calendario, cartoes de visita, mostruario de fitas, flor prensada) e um
	// conjunto fixo de post-its (mostrados/escondidos conforme a fila).
	const float FX = BQ_QUADRO_X, FY = BQ_QUADRO_Y, ZW = BQ_QUADRO_Z;
	M->Caixa(FX, FY, ZW + 0.01f, BQ_QUADRO_LARG, BQ_QUADRO_ALT, 0.02f, M->Cor(TEXT("#c9a06f"), 0.97f), TEXT("Quadro de pedidos de buque"));
	FBuqueGeo G;
	BQ_QuadroGeo(G, M);
	NovaMalhaDecor(G, Raiz, true);
	M->Texto(TEXT("PEDIDOS DE BUQUE"), AMundoFlor::U(FX, FY + BQ_QUADRO_ALT / 2.f - 0.04f, ZW + 0.022f), 0.f, 3.4f, FColor(92, 52, 28));

	UMaterialInterface* Vermelho = M->Cor(TEXT("#d32f2f"), 0.4f);
	for (int32 i = 0; i < BQ_MAX_POSTITS; i++)
	{
		UStaticMeshComponent* Papel = NewObject<UStaticMeshComponent>(this);
		Papel->SetupAttachment(Raiz);
		Papel->SetStaticMesh(M->MalhaBasica(0));
		Papel->SetRelativeScale3D(FVector(0.003f, BQ_POSTIT, BQ_POSTIT));
		Papel->SetCastShadow(false);
		Papel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Papel->SetCollisionResponseToAllChannels(ECR_Ignore);
		Papel->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Papel->SetVisibility(false);
		Papel->RegisterComponent();
		PostItPapel.Add(Papel);
		UStaticMeshComponent* Pino = NewObject<UStaticMeshComponent>(this);
		Pino->SetupAttachment(Raiz);
		Pino->SetStaticMesh(M->MalhaBasica(2));
		Pino->SetRelativeScale3D(FVector(0.012f));
		Pino->SetMaterial(0, Vermelho);
		Pino->SetCastShadow(false);
		Pino->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pino->SetVisibility(false);
		Pino->RegisterComponent();
		PostItPino.Add(Pino);
		UTextRenderComponent* Texto = NewObject<UTextRenderComponent>(this);
		Texto->SetupAttachment(Raiz);
		Texto->SetWorldSize(1.12f);
		Texto->SetHorizontalAlignment(EHTA_Left);
		Texto->SetVerticalAlignment(EVRTA_TextTop);
		Texto->SetTextRenderColor(FColor(38, 38, 70));
		Texto->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Texto->SetVisibility(false);
		Texto->RegisterComponent();
		PostItTexto.Add(Texto);
		PostItPedido.Add(INDEX_NONE);
		PostItCache.Add(FString());
	}
}

void ABuques::ConstruirPrateleira()
{
	// Aparador de prontos em cima do armario baixo: bandeja, painel ripado, prateleirinha, letreiro pendurado e baldes de
	// inox com agua (BQ_PrateleiraGeo). Por balde: o buque em pe (malha refeita quando muda), a etiqueta de kraft com o
	// nome e a hora presa por um barbante na borda, e a caixa de mira com a dica.
	FBuqueGeo G;
	BQ_PrateleiraGeo(G, M);
	NovaMalhaDecor(G, Raiz, true);
	const float ZMeio = (BQ_BANDEJA_Z0 + BQ_BANDEJA_Z1) * 0.5f;
	M->Texto(TEXT("PRONTOS PARA RETIRADA"), AMundoFlor::U(BQ_PRONTOS_PAREDE - 0.046f, BQ_LETREIRO_Y, ZMeio), -90.f, 6.6f, FColor(246, 238, 216));
	M->Enfeitar(TEXT("peperomia"), AMundoFlor::U(BQ_PRONTOS_PAREDE - 0.1f, BQ_PRATELEIRA_Y + 0.025f, BQ_BANDEJA_Z0 + 0.12f), 30.f, 0.7f, 91);
	M->Enfeitar(TEXT("suculenta"), AMundoFlor::U(BQ_PRONTOS_PAREDE - 0.1f, BQ_PRATELEIRA_Y + 0.025f, BQ_BANDEJA_Z1 - 0.12f), 70.f, 0.8f, 92);
	UMaterialInterface* Kraft = M->Cor(TEXT("#cda57a"), 0.9f);
	UMaterialInterface* Barbante = M->Cor(TEXT("#e9dcc3"), 0.95f);
	for (int32 k = 0; k < BQ_MAX_PRONTOS; k++)
	{
		const float Z = FMath::Lerp(BQ_PRONTOS_Z0, BQ_PRONTOS_Z1, static_cast<float>(k) / FMath::Max(1, BQ_MAX_PRONTOS - 1));
		const FVector Base = AMundoFlor::U(BQ_PRONTOS_X, BQ_PRONTOS_Y + BQ_PRONTO_BASE, Z);
		// Etiqueta de kraft pendurada na frente do balde (virada para dentro da loja, -x) e o barbante ate a borda.
		const FVector PosCartao = Base + FVector(0.f, -BQ_BALDE_RAIO * 100.f - 0.9f, BQ_BALDE_ALT * 52.f);
		UStaticMeshComponent* Cartao = Peca(Raiz, 0, PosCartao, FRotator::ZeroRotator, FVector(0.075f, 0.003f, 0.05f), Kraft, false);
		const FVector Furo = PosCartao + FVector(0.f, 0.f, 2.f);
		const FVector Borda = Base + FVector(0.f, -BQ_BALDE_RAIO * 100.f + 0.3f, BQ_BALDE_ALT * 100.f + 0.4f);
		const FVector DFio = Borda - Furo;
		UStaticMeshComponent* Fio = Peca(Raiz, 1, (Furo + Borda) * 0.5f, FRotationMatrix::MakeFromZ(DFio).Rotator(),
			FVector(0.0025f, 0.0025f, static_cast<float>(DFio.Size()) / 100.f), Barbante, false);
		Cartao->SetVisibility(false);
		Fio->SetVisibility(false);
		ProntoCartao.Add(Cartao);
		ProntoFio.Add(Fio);
		UTextRenderComponent* Etiqueta = NewObject<UTextRenderComponent>(this);
		Etiqueta->SetupAttachment(Raiz);
		Etiqueta->SetRelativeLocationAndRotation(PosCartao + FVector(0.f, -0.3f, -0.4f), FRotator(0.f, -90.f, 0.f));
		Etiqueta->SetWorldSize(1.4f);
		Etiqueta->SetHorizontalAlignment(EHTA_Center);
		Etiqueta->SetVerticalAlignment(EVRTA_TextCenter);
		Etiqueta->SetTextRenderColor(FColor(70, 42, 24));
		Etiqueta->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Etiqueta->SetText(FText::GetEmpty());
		Etiqueta->RegisterComponent();
		ProntoEtiqueta.Add(Etiqueta);
		UProceduralMeshComponent* Malha = NewObject<UProceduralMeshComponent>(this);
		Malha->SetupAttachment(Raiz);
		// Frente do buque (-X local) virada para dentro da loja (-Y da Unreal).
		Malha->SetRelativeLocationAndRotation(Base + FVector(0.f, 0.f, BQ_PRONTO_AMARRIO * 100.f), FRotator(0.f, 90.f, 0.f));
		Malha->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Malha->RegisterComponent();
		ProntoMalha.Add(Malha);
		UBoxComponent* Toque = NewObject<UBoxComponent>(this);
		Toque->SetupAttachment(Raiz);
		Toque->SetRelativeLocation(Base + FVector(0.f, 0.f, 45.f));
		Toque->SetBoxExtent(FVector(22.f, 22.f, 40.f));
		Toque->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Toque->SetCollisionResponseToAllChannels(ECR_Ignore);
		Toque->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Toque->RegisterComponent();
		ProntoToque.Add(Toque);
		ProntoPedido.Add(INDEX_NONE);
	}
}

// ======================= quadro de post-its e prateleira =======================

void ABuques::AtualizarQuadro(bool bForcar)
{
	if (!M || PostItPapel.Num() == 0) return;
	TArray<int32> Ordem;
	for (int32 Id : FilaPrioridade())
		if (const FPedidoBuque* P = Pedido(Id))
			if (P->bNoQuadro) Ordem.Add(Id);
	const int32 Agora = M->MinutoAbsoluto();
	for (int32 k = 0; k < PostItPapel.Num(); k++)
	{
		const FPedidoBuque* P = Ordem.IsValidIndex(k) ? Pedido(Ordem[k]) : nullptr;
		UStaticMeshComponent* Papel = PostItPapel[k];
		if (!P)
		{
			if (PostItPedido[k] != INDEX_NONE || bForcar)
			{
				Papel->SetVisibility(false);
				Papel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				PostItPino[k]->SetVisibility(false);
				PostItTexto[k]->SetVisibility(false);
				PostItPedido[k] = INDEX_NONE;
				PostItCache[k].Reset();
			}
			continue;
		}
		const FString Texto = TextoPostIt(*P, k + 1);
		const bool bMudouPedido = PostItPedido[k] != P->Id;
		if (!bForcar && !bMudouPedido && Texto == PostItCache[k]) continue;
		PostItPedido[k] = P->Id;
		PostItCache[k] = Texto;
		// Lugar: da esquerda para a direita de quem olha (x Unity decrescente), de cima para baixo.
		const int32 Col = k % BQ_POSTIT_COLUNAS, Lin = k / BQ_POSTIT_COLUNAS;
		const float PX = BQ_QUADRO_X + BQ_QUADRO_LARG / 2.f - 0.07f - Col * BQ_POSTIT_PASSO_X;
		const float PY = BQ_QUADRO_Y + BQ_QUADRO_ALT / 2.f - 0.13f - Lin * BQ_POSTIT_PASSO_Y;
		const FVector Centro = AMundoFlor::U(PX, PY, BQ_QUADRO_Z + 0.0215f);
		const float Inclina = static_cast<float>(((P->Id * 37) % 9) - 4);   // cada post-it meio torto, sempre igual
		const FRotator Torto(0.f, 0.f, Inclina);
		const FQuat QG = Torto.Quaternion();
		Papel->SetRelativeLocationAndRotation(Centro, Torto);
		const bool bAtrasado = Agora > P->Prazo;
		const TCHAR* CorPapel = P->Quem.IsValid() ? TEXT("#ffb3c7") : (bAtrasado ? TEXT("#ffab91") : (P->bTelefone ? TEXT("#b3e5fc") : TEXT("#fff27a")));
		Papel->SetMaterial(0, M->Cor(CorPapel, 0.9f));
		Papel->SetVisibility(true);
		Papel->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		PostItPino[k]->SetRelativeLocation(Centro + QG.RotateVector(FVector(0.6f, 0.f, BQ_POSTIT * 40.f)));
		PostItPino[k]->SetVisibility(true);
		UTextRenderComponent* T = PostItTexto[k];
		T->SetRelativeLocationAndRotation(Centro + QG.RotateVector(FVector(0.35f, BQ_POSTIT * 44.f, BQ_POSTIT * 33.f)), Torto);
		T->SetText(FText::FromString(Texto));
		T->SetVisibility(true);
		M->AdicionarDica(Papel, TextoDica(*P));
	}
}

void ABuques::AtualizarPrateleira()
{
	if (!M || ProntoMalha.Num() == 0) return;
	TArray<int32> Prontos;
	for (int32 i = 0; i < Lista.Num(); i++)
		if (Lista[i].Estado == EEstadoPedido::Pronto) Prontos.Add(i);
	Prontos.Sort([this](int32 A, int32 B) { return Lista[A].Prazo < Lista[B].Prazo; });
	for (int32 k = 0; k < ProntoMalha.Num(); k++)
	{
		const FPedidoBuque* P = Prontos.IsValidIndex(k) ? &Lista[Prontos[k]] : nullptr;
		if (!P)
		{
			if (ProntoPedido[k] != INDEX_NONE)
			{
				FBuqueGeo GeoVazio;   // limpa secoes e as hastes instanciadas (filhas)
				GeoVazio.Aplicar(ProntoMalha[k]);
				ProntoEtiqueta[k]->SetText(FText::GetEmpty());
				ProntoCartao[k]->SetVisibility(false);
				ProntoFio[k]->SetVisibility(false);
				ProntoToque[k]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				ProntoPedido[k] = INDEX_NONE;
			}
			continue;
		}
		M->AdicionarDica(ProntoToque[k], TextoProntoDica(*P));
		if (ProntoPedido[k] == P->Id) continue;
		ProntoPedido[k] = P->Id;
		FBuqueGeo G;
		BuqueMontarGeo(G, M, P->Montado, P->EmbrulhoUsado, P->FitaUsada, P->Id);
		G.Aplicar(ProntoMalha[k]);
		const int32 Mi = P->Prazo % 1440;
		ProntoEtiqueta[k]->SetText(FText::FromString(FString::Printf(TEXT("%s<br>%02d:%02d"), *P->Cliente.Left(12), Mi / 60, Mi % 60)));
		ProntoCartao[k]->SetVisibility(true);
		ProntoFio[k]->SetVisibility(true);
		ProntoToque[k]->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
}

// ======================= textos =======================

FString ABuques::TextoPrazo(int32 Minuto) const
{
	const int32 Agora = M ? M->MinutoAbsoluto() : 0;
	const int32 DiaP = Minuto / 1440, DiaA = Agora / 1440, Mi = Minuto % 1440;
	const FString HoraTxt = FString::Printf(TEXT("%02d:%02d"), Mi / 60, Mi % 60);
	if (DiaP == DiaA) return TEXT("hoje ") + HoraTxt;
	if (DiaP == DiaA + 1) return TEXT("amanha ") + HoraTxt;
	return FString::Printf(TEXT("dia %d %s"), DiaP + 1, *HoraTxt);
}

FString ABuques::TextoPostIt(const FPedidoBuque& P, int32 Ordem) const
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	TArray<FString> L;
	L.Add(FString::Printf(TEXT("%d. %s"), Ordem, *P.Cliente.Left(14)));
	L.Add(BQ_TituloOcasiao(P.Ocasiao).Left(16));
	int32 HMin = P.Hastes, HMax = P.Hastes;
	if (P.Tamanho != INDEX_NONE) APrecos::FaixaHastes(P.Tamanho, HMin, HMax);
	if (P.Tamanho != INDEX_NONE) L.Add(FString::Printf(TEXT("%s %d-%d %s"), APrecos::LetraTamanho(P.Tamanho), HMin, HMax, P.Cores.Num() > 0 ? *P.Cores[0] : TEXT("")));
	else L.Add(FString::Printf(TEXT("%d flores %s"), P.Hastes, P.Cores.Num() > 0 ? *P.Cores[0] : TEXT("")));
	const int32 I = P.Flores.Num() > 0 ? IndiceItemBuque(P.Flores[0]) : INDEX_NONE;
	L.Add(Cat.IsValidIndex(I) ? FString(Cat[I].Nome).Left(16) : FString(TEXT("flores a escolha")));
	if (P.PrecoTabela > 0.f) L.Add(FString::Printf(TEXT("%s R$ %.0f"), APrecos::NomeTamanho(P.Tamanho), P.PrecoTabela));
	else L.Add(FString::Printf(TEXT("R$ %.0f-%.0f"), P.PrecoMin, P.PrecoMax));
	const int32 Agora = M ? M->MinutoAbsoluto() : 0;
	L.Add(P.Quem.IsValid() ? FString(TEXT("ESPERANDO")) : (Agora > P.Prazo ? FString(TEXT("ATRASADO")) : TextoPrazo(P.Prazo)));
	return FString::Join(L, TEXT("<br>"));
}

FString ABuques::TextoDica(const FPedidoBuque& P) const
{
	// Cartao de mira do post-it (FlorUI, agente UI). A tag Acao(Buque) faz o E abrir a montagem para este pedido
	// (o AMundoFlor nao testa mais as palavras do texto).
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	TArray<FString> Nomes;
	for (const FString& F : P.Flores)
	{
		const int32 I = IndiceItemBuque(F);
		if (Cat.IsValidIndex(I)) Nomes.Add(Cat[I].Nome);
	}
	auto NomeItem = [&Cat](const FString& Id) -> FString
	{
		const int32 I = IndiceItemBuque(Id);
		return Cat.IsValidIndex(I) ? FString(Cat[I].Nome) : FString(TEXT("tanto faz"));
	};
	const int32 Agora = M ? M->MinutoAbsoluto() : 0;
	FFlorCartao Cart;
	Cart.Titulo(EFlorIcone::Lista, FString::Printf(TEXT("#%d  %s"), P.Id, *P.Cliente));
	if (P.Quem.IsValid()) Cart.Passo(EFlorSemaforo::Urgente, TEXT("Cliente esperando: monte agora"), EFlorIcone::Buque);
	else if (Agora > P.Prazo) Cart.Passo(EFlorSemaforo::Urgente, TEXT("Atrasado: monte agora"), EFlorIcone::Buque);
	else if (P.Prazo - Agora < 90) Cart.Passo(EFlorSemaforo::Atencao, TEXT("Falta pouco: monte logo"), EFlorIcone::Buque);
	else Cart.Passo(EFlorSemaforo::Bom, TEXT("Monte quando puder"), EFlorIcone::Buque);
	if (P.Quem.IsValid()) Cart.Selo(TEXT("NA LOJA"), FlorUI::Rosa, EFlorIcone::Pessoa);
	else if (P.bTelefone) Cart.Selo(TEXT("TELEFONE"), FlorUI::Azul, EFlorIcone::Telefone);
	if (Agora > P.Prazo) Cart.Selo(TEXT("ATRASADO"), FlorUI::Vermelho, EFlorIcone::Alerta);
	// Cores como selos da propria cor.
	for (const FString& Cor : P.Cores)
	{
		const FLinearColor CS = Cor == TEXT("vermelho") ? FlorUI::Vermelho : Cor == TEXT("branco") ? FlorUI::Cinza : Cor == TEXT("rosa") ? FlorUI::Rosa
			: Cor == TEXT("amarelo") ? FlorUI::Hex(TEXT("#e0a419")) : Cor == TEXT("laranja") ? FlorUI::Laranja : Cor == TEXT("roxo") ? FlorUI::Roxo : FlorUI::Verde;
		Cart.Selo(Cor.ToUpper(), CS);
	}
	Cart.Linha(EFlorIcone::Buque, BQ_TituloOcasiao(P.Ocasiao));
	int32 HMin = P.Hastes, HMax = P.Hastes;
	if (P.Tamanho != INDEX_NONE) APrecos::FaixaHastes(P.Tamanho, HMin, HMax);
	Cart.Linha(EFlorIcone::Flor, FString::Printf(TEXT("%s (%d a %d)"), Nomes.Num() > 0 ? *FString::Join(Nomes, TEXT(", ")) : TEXT("flores a escolha"), HMin, HMax));
	Cart.Linha(EFlorIcone::Caixa, NomeItem(P.Embrulho) + TEXT(" + ") + NomeItem(P.Fita));
	if (P.PrecoTabela > 0.f) Cart.Valor(EFlorIcone::Moeda, FString::Printf(TEXT("%s  %s"), APrecos::NomeTamanho(P.Tamanho), *FlorUI::Reais(P.PrecoTabela)), FlorUI::Amarelo);
	else Cart.Valor(EFlorIcone::Moeda, FString::Printf(TEXT("R$ %.0f a %.0f"), P.PrecoMin, P.PrecoMax), FlorUI::Amarelo);
	Cart.Valor(EFlorIcone::Relogio, TextoPrazo(P.Prazo), Agora > P.Prazo ? FlorUI::Coral : FlorUI::Creme);
	Cart.Tecla(TEXT("E"), TEXT("Montar"));
	Cart.Acao(EFlorAcao::Buque);
	return Cart.ToString();
}

FString ABuques::TextoProntoDica(const FPedidoBuque& P) const
{
	// Sem tag de acao: E aqui nao abre a montagem.
	FFlorCartao Cart;
	Cart.Titulo(EFlorIcone::Check, P.Cliente);
	Cart.Passo(EFlorSemaforo::Bom, TEXT("Pronto: o cliente vem buscar"), EFlorIcone::Check);
	Cart.Valor(EFlorIcone::Relogio, TextoPrazo(P.Prazo));
	Cart.Valor(EFlorIcone::Estrela, FString::Printf(TEXT("%d%%"), FMath::RoundToInt(P.Nota)), FlorUI::Amarelo);
	Cart.Valor(EFlorIcone::Moeda, BQ_Reais(P.Preco), FlorUI::Amarelo);
	if (P.Gorjeta > 0.f) Cart.Valor(EFlorIcone::Nota, TEXT("+") + BQ_Reais(P.Gorjeta), FlorUI::VerdeClaro);
	return Cart.ToString();
}

FString ABuques::ResumoPedido(int32 Id) const
{
	const FPedidoBuque* P = Pedido(Id);
	if (!P) return FString();
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	FString T = FString::Printf(TEXT("Buque de %s"), *BQ_TituloOcasiao(P->Ocasiao).ToLower());
	if (P->Cores.Num() > 0) T += FString::Printf(TEXT(", tons de %s"), *FString::Join(P->Cores, TEXT(" e ")));
	if (P->Flores.Num() > 0)
	{
		const int32 I = IndiceItemBuque(P->Flores[0]);
		if (Cat.IsValidIndex(I)) T += FString::Printf(TEXT(", com %s"), *FString(Cat[I].Nome).ToLower());
	}
	if (P->Tamanho != INDEX_NONE && P->PrecoTabela > 0.f)
	{
		int32 HMin = 0, HMax = 0;
		APrecos::FaixaHastes(P->Tamanho, HMin, HMax);
		T += FString::Printf(TEXT(", buque %s (%d a %d flores), %s."), *FString(APrecos::NomeTamanho(P->Tamanho)).ToLower(), HMin, HMax, *FlorUI::Reais(P->PrecoTabela));
	}
	else T += FString::Printf(TEXT(", umas %d flores, ate R$ %.0f."), P->Hastes, P->PrecoMax);
	T += P->bEsperaNaLoja ? FString(TEXT(" Espero aqui.")) : FString::Printf(TEXT(" Retiro %s."), *TextoPrazo(P->Prazo));
	return T;
}

FString ABuques::TextoResumo() const
{
	int32 NaFila = 0, Prontos = 0;
	for (const FPedidoBuque& P : Lista)
	{
		if (P.Estado == EEstadoPedido::NaFila) NaFila++;
		else if (P.Estado == EEstadoPedido::Pronto) Prontos++;
	}
	if (NaFila + Prontos == 0) return FString();
	FString T = FString::Printf(TEXT("Buques: %d na fila, %d prontos"), NaFila, Prontos);
	const TArray<int32> Fila = FilaPrioridade();
	if (Fila.Num() > 0)
		if (const FPedidoBuque* P = Pedido(Fila[0]))
			T += FString::Printf(TEXT("  |  proximo: %s, %s"), *P->Cliente, P->Quem.IsValid() ? TEXT("esperando") : *TextoPrazo(P->Prazo));
	return T;
}

// ======================= pedidos =======================

FPedidoBuque* ABuques::AcharPedido(int32 Id)
{
	for (FPedidoBuque& P : Lista)
		if (P.Id == Id) return &P;
	return nullptr;
}

const FPedidoBuque* ABuques::Pedido(int32 Id) const
{
	for (const FPedidoBuque& P : Lista)
		if (P.Id == Id) return &P;
	return nullptr;
}

bool ABuques::PedidoExiste(int32 Id) const
{
	const FPedidoBuque* P = Pedido(Id);
	return P && (P->Estado == EEstadoPedido::NaFila || P->Estado == EEstadoPedido::Pronto);
}

bool ABuques::PedidoPronto(int32 Id) const
{
	const FPedidoBuque* P = Pedido(Id);
	return P && P->Estado == EEstadoPedido::Pronto;
}

TArray<int32> ABuques::FilaPrioridade() const
{
	// Quem esta esperando na loja primeiro; depois o prazo mais proximo; empate pelo pedido mais antigo.
	TArray<int32> Idx;
	for (int32 i = 0; i < Lista.Num(); i++)
		if (Lista[i].Estado == EEstadoPedido::NaFila) Idx.Add(i);
	Idx.Sort([this](int32 A, int32 B)
	{
		const FPedidoBuque& PA = Lista[A];
		const FPedidoBuque& PB = Lista[B];
		const bool bA = PA.Quem.IsValid(), bB = PB.Quem.IsValid();
		if (bA != bB) return bA;
		if (PA.Prazo != PB.Prazo) return PA.Prazo < PB.Prazo;
		return PA.Id < PB.Id;
	});
	TArray<int32> Ids;
	for (int32 i : Idx) Ids.Add(Lista[i].Id);
	return Ids;
}

int32 ABuques::NovoPedido(ACliente* C, int32 MinutoRetirada, bool bEsperaNaLoja, bool bColarJa)
{
	if (!C) return NovoPedidoDados(FString(), FMath::Rand(), 0.f, FString(), FString(), MinutoRetirada, bEsperaNaLoja, nullptr, bColarJa);
	return NovoPedidoDados(C->Nome, C->Semente, C->Orcamento, C->Ocasiao, C->CorPreferida, MinutoRetirada, bEsperaNaLoja, C, bColarJa);
}

int32 ABuques::NovoPedidoDados(const FString& Nome, int32 Semente, float Orcamento, const FString& OcasiaoPedida, const FString& Cor,
	int32 MinutoRetirada, bool bEsperaNaLoja, ACliente* C, bool bColarJa)
{
	if (!M) return INDEX_NONE;
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	FPedidoBuque P;
	P.Id = ProximoId++;
	FRandomStream R(static_cast<int32>(static_cast<uint32>(Semente) * 31u + static_cast<uint32>(P.Id) * 7919u + 17u));
	P.Cliente = Nome.IsEmpty() ? FString(BQ_NOMES[R.RandRange(0, BQ_NUM_NOMES - 1)]) : Nome;
	P.SementeCliente = Semente;
	P.bEsperaNaLoja = bEsperaNaLoja;
	P.Quem = bEsperaNaLoja ? C : nullptr;
	P.Criado = M->MinutoAbsoluto();
	P.bNoQuadro = bColarJa;

	// Ocasiao (a do cliente, se conhecida).
	int32 Oc = BQ_IndiceOcasiao(OcasiaoPedida);
	if (Oc == INDEX_NONE) Oc = R.RandRange(0, BQ_NUM_OCASIOES - 1);
	const FBQOcasiao& O = BQ_OCASIOES[Oc];
	P.Ocasiao = O.Nome;

	// Cores: a preferida do cliente se combina com a ocasiao (ou se a ocasiao e livre); as vezes uma segunda.
	TArray<FString> CoresOc;
	for (const TCHAR* Co : O.Cores)
		if (Co) CoresOc.Add(Co);
	const FString CorPref = Cor.ToLower();
	const bool bLivre = Oc == BQ_NUM_OCASIOES - 1;
	if (BQ_CorValida(CorPref) && (bLivre || CoresOc.Contains(CorPref))) P.Cores.Add(CorPref);
	else if (CoresOc.Num() > 0) P.Cores.Add(CoresOc[R.RandRange(0, CoresOc.Num() - 1)]);
	if (CoresOc.Num() > 1 && R.FRand() < 0.3f)
	{
		const FString Outra = CoresOc[R.RandRange(0, CoresOc.Num() - 1)];
		if (!P.Cores.Contains(Outra)) P.Cores.Add(Outra);
	}

	// Flores pedidas: as tipicas da ocasiao que sao das cores pedidas (0 a 2).
	TArray<FString> Cand;
	for (const TCHAR* F : O.Flores)
	{
		const int32 I = F ? IndiceItemBuque(F) : INDEX_NONE;
		if (Cat.IsValidIndex(I) && P.Cores.Contains(BQ_Familia(Cat[I].CorHex))) Cand.Add(F);
	}
	if (Cand.Num() == 0)
		for (const FItemBuque& It : Cat)
			if (It.Cat == ECatBuque::Flor && P.Cores.Contains(BQ_Familia(It.CorHex))) Cand.Add(It.Id);
	const float Sorte = R.FRand();
	const int32 NFlores = FMath::Min(Cand.Num(), Sorte < 0.15f ? 0 : (Sorte < 0.75f ? 1 : 2));
	for (int32 i = 0; i < NFlores; i++)
	{
		const int32 Esc = R.RandRange(0, Cand.Num() - 1);
		P.Flores.Add(Cand[Esc]);
		Cand.RemoveAt(Esc);
	}

	// Orcamento, faixa de preco e quantidade (numero impar de flores, como os floristas fazem).
	const float Orc = Orcamento > 1.f ? Orcamento : R.FRandRange(45.f, 160.f);
	P.PrecoMin = BQ_Arred5(Orc * 0.8f);
	P.PrecoMax = FMath::Max(P.PrecoMin + 10.f, BQ_Arred5(Orc * 1.25f));
	float ValorMedio = 8.5f;
	if (P.Flores.Num() > 0)
	{
		float Soma = 0.f;
		for (const FString& F : P.Flores)
		{
			const int32 I = IndiceItemBuque(F);
			Soma += Cat.IsValidIndex(I) ? Cat[I].ValorBuque : 8.5f;
		}
		ValorMedio = Soma / P.Flores.Num();
	}
	int32 Qtd = FMath::Clamp(FMath::RoundToInt((Orc - 10.f) / (ValorMedio + 0.9f)), 3, 21);
	if (Qtd % 2 == 0) Qtd += (R.FRand() < 0.5f && Qtd > 3) ? -1 : 1;
	P.Hastes = Qtd;
	// Tamanho P/M/G (agente PRECOS): o cliente pede um tamanho; o preco e o da tabela do jogador e as flores ficam na faixa.
	if (M->Precos)
	{
		P.Tamanho = M->Precos->TamanhoDoCliente(Orc, Semente);
		P.PrecoTabela = M->Precos->PrecoBuque(P.Tamanho);
		int32 HMin = 0, HMax = 0;
		APrecos::FaixaHastes(P.Tamanho, HMin, HMax);
		P.Hastes = (HMin + HMax + 1) / 2;
		// Criterio "Preco": o conteudo do buque (ValorBuque) nao pode ficar pobre perto do preco cobrado.
		P.PrecoMin = BQ_Arred5(P.PrecoTabela * 0.6f);
		P.PrecoMax = FMath::Max(P.PrecoMin + 10.f, BQ_Arred5(P.PrecoTabela * 1.2f));
	}

	// Papel e fita preferidos (as vezes "tanto faz").
	TArray<FString> Papeis, Fitas;
	for (const TCHAR* Pp : O.Papeis)
		if (Pp) Papeis.Add(Pp);
	for (const TCHAR* Fi : O.Fitas)
		if (Fi) Fitas.Add(Fi);
	if (Papeis.Num() > 0 && R.FRand() < 0.5f) P.Embrulho = Papeis[R.RandRange(0, Papeis.Num() - 1)];
	if (Fitas.Num() > 0 && R.FRand() < 0.4f) P.Fita = Fitas[R.RandRange(0, Fitas.Num() - 1)];

	// Prazo: quem espera quer logo; os outros retiram numa hora cheia dentro do horario (ou amanha de manha).
	const int32 Agora = M->MinutoAbsoluto();
	if (MinutoRetirada >= 0) P.Prazo = MinutoRetirada;
	else if (bEsperaNaLoja) P.Prazo = Agora + BQ_ESPERA_LOJA;
	else
	{
		int32 Alvo = (Agora / 60 + R.RandRange(2, 4)) * 60;
		const int32 HoraAlvo = (Alvo % 1440) / 60;
		if (HoraAlvo >= 18) Alvo = (Alvo / 1440 + 1) * 1440 + (10 + R.RandRange(0, 3)) * 60;
		else if (HoraAlvo < 9) Alvo = (Alvo / 1440) * 1440 + (10 + R.RandRange(0, 3)) * 60;
		P.Prazo = Alvo;
	}
	const int32 IdNovo = P.Id;
	Lista.Add(P);
	AtualizarQuadro(true);
	if (bAtivo) AtualizarFaltas();
	return IdNovo;
}

int32 ABuques::PedidoTelefone()
{
	const int32 Sem = FMath::Rand();
	FRandomStream R(Sem);
	const FString Nome = FString(BQ_NOMES[R.RandRange(0, BQ_NUM_NOMES - 1)]);
	const int32 Prazo = (M->MinutoAbsoluto() / 30 + R.RandRange(4, 6)) * 30;   // daqui a 2-3 h, em meia hora cheia
	const int32 Id = NovoPedidoDados(Nome, Sem, 0.f, FString(), FString(), Prazo, false, nullptr, true);
	if (FPedidoBuque* P = AcharPedido(Id)) P->bTelefone = true;
	AtualizarQuadro(true);
	M->Avisar(FlorUI::Aviso(EFlorIcone::Telefone, FString::Printf(TEXT("%s encomendou um buque: %s"), *Nome, *TextoPrazo(Prazo))));
	return Id;
}

void ABuques::ColarPostIt(int32 Id)
{
	if (FPedidoBuque* P = AcharPedido(Id))
	{
		P->bNoQuadro = true;
		AtualizarQuadro(true);
	}
}

void ABuques::ClienteNaLoja(int32 Id, ACliente* C)
{
	if (FPedidoBuque* P = AcharPedido(Id))
	{
		P->Quem = C;
		AtualizarQuadro(true);
	}
}

bool ABuques::ResultadoDoPedido(int32 Id, FResultadoBuque& Saida) const
{
	const FPedidoBuque* P = Pedido(Id);
	if (!P || (P->Estado != EEstadoPedido::Pronto && P->Estado != EEstadoPedido::Retirado)) return false;
	Saida = FResultadoBuque();
	Saida.Pedido = P->Id;
	Saida.Cliente = P->Cliente;
	Saida.Quem = P->Quem;
	Saida.Nota = P->Nota;
	Saida.Preco = P->Preco;
	Saida.Gorjeta = P->Gorjeta;
	Saida.Reputacao = (P->Nota - 70.f) / 10.f;
	Saida.Mensagem = P->Mensagem;
	Saida.Comentario = P->Comentario;
	Saida.Reacao = P->Reacao;
	Saida.bTelefone = P->bTelefone;
	return true;
}

bool ABuques::RetirarPedido(int32 Id, float& Preco, float& Nota, FLinearColor& CorPapel, TArray<FLinearColor>& CoresFlores)
{
	const FPedidoBuque* P = Pedido(Id);
	if (!P || P->Estado != EEstadoPedido::Pronto) return false;
	Preco = P->Preco + P->Gorjeta;
	Nota = P->Nota;
	CorPapel = P->CorPapel;
	CoresFlores = P->CoresFlores;
	FinalizarRetirada(Id, false);   // pedido de NPC: quem cobra e a Clientela (M->Receber)
	return true;
}

void ABuques::FinalizarRetirada(int32 Id, bool bCobrar)
{
	FPedidoBuque* P = AcharPedido(Id);
	if (!P || P->Estado != EEstadoPedido::Pronto || !M) return;
	P->Estado = EEstadoPedido::Retirado;
	const float Rep = (P->Nota - 70.f) / 10.f;
	M->MudarReputacao(Rep);
	const int32 Nota = FMath::RoundToInt(P->Nota);
	if (bCobrar)
	{
		M->Receber(P->Preco + P->Gorjeta, FString::Printf(TEXT("%s retirou o buque (%d%%)"), *P->Cliente, Nota));
		Tocar(SomCaixa, 0.4f);
	}
	else M->Avisar(FlorUI::Aviso(EFlorIcone::Estrela, FString::Printf(TEXT("%s recebeu o buque: %d%%"), *P->Cliente, Nota)));
	FResultadoBuque R;
	ResultadoDoPedido(Id, R);
	R.Reputacao = Rep;
	AtualizarPrateleira();
	AoRetirar.Broadcast(R);
}

void ABuques::CancelarPedido(int32 Id)
{
	FPedidoBuque* P = AcharPedido(Id);
	if (!P || !M || P->Estado == EEstadoPedido::Retirado || P->Estado == EEstadoPedido::Cancelado) return;
	const bool bEraPronto = P->Estado == EEstadoPedido::Pronto;
	P->Estado = EEstadoPedido::Cancelado;
	M->MudarReputacao(-1.f);
	M->Avisar(FlorUI::Aviso(EFlorIcone::RostoTriste, FString::Printf(TEXT("%s cancelou o pedido de buque"), *P->Cliente)));
	if (PedidoAtual == Id && !bResultado)
	{
		const TArray<int32> Fila = FilaPrioridade();
		PedidoAtual = Fila.Num() > 0 ? Fila[0] : INDEX_NONE;
	}
	AtualizarQuadro(true);
	if (bEraPronto) AtualizarPrateleira();
	if (bAtivo) AtualizarFaltas();
}

FVector ABuques::PontoQuadro() const { return AMundoFlor::U(BQ_PONTO_QUADRO_X, 0.02f, BQ_PONTO_QUADRO_Z); }
FVector ABuques::PontoPrateleira() const { return AMundoFlor::U(BQ_PONTO_PRONTOS_X, 0.02f, BQ_PONTO_PRONTOS_Z); }
FVector ABuques::PosPrateleira() const { return AMundoFlor::U(BQ_PRONTOS_X, BQ_PRONTOS_Y + 0.3f, (BQ_PRONTOS_Z0 + BQ_PRONTOS_Z1) / 2.f); }

void ABuques::Manutencao()
{
	if (!M || Lista.Num() == 0) return;
	const int32 Agora = M->MinutoAbsoluto();
	TArray<int32> Retirar, Desistir;
	for (const FPedidoBuque& P : Lista)
	{
		if (P.Estado == EEstadoPedido::Pronto)
		{
			// Encomenda por telefone (ou jogo sem a Clientela ligada): o buque sai sozinho no prazo.
			const bool bAuto = P.bAutoRetirada || P.bTelefone || !AoPronto.IsBound();
			if ((bAuto && Agora >= P.Prazo) || Agora > P.Prazo + BQ_ESQUECIDO) Retirar.Add(P.Id);
		}
		else if (P.Estado == EEstadoPedido::NaFila)
		{
			const int32 Tolera = P.Quem.IsValid() ? BQ_TOLERA_LOJA : BQ_TOLERA;
			const bool bEmUso = bAtivo && P.Id == PedidoAtual;
			if (!bEmUso && Agora > P.Prazo + Tolera) Desistir.Add(P.Id);
		}
	}
	for (int32 Id : Retirar) FinalizarRetirada(Id, true);
	for (int32 Id : Desistir) CancelarPedido(Id);
	Lista.RemoveAll([Agora](const FPedidoBuque& Q)
	{
		return (Q.Estado == EEstadoPedido::Retirado || Q.Estado == EEstadoPedido::Cancelado) && Agora > Q.Prazo + BQ_GUARDA;
	});
	// Textos dos post-its (ATRASADO, "hoje"/"amanha") a cada 10 minutos de jogo.
	if (Agora / 10 != UltimoMinutoQuadro)
	{
		UltimoMinutoQuadro = Agora / 10;
		AtualizarQuadro(false);
	}
}

// ======================= avaliacao =======================

float ABuques::ValorDosItens(const TArray<FHasteBuque>& Hastes, int32 Papel, int32 Laco) const
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	float V = 0.f;
	for (const FHasteBuque& H : Hastes)
		if (Cat.IsValidIndex(H.Item)) V += Cat[H.Item].ValorBuque;
	if (Cat.IsValidIndex(Papel)) V += Cat[Papel].ValorBuque;
	if (Cat.IsValidIndex(Laco)) V += Cat[Laco].ValorBuque;
	return V;
}

void ABuques::Avaliar(const FPedidoBuque& P, const TArray<FHasteBuque>& Hastes, int32 Papel, int32 Laco, int32 Agora, FResultadoBuque& R, float* EquilibrioSaida) const
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	R = FResultadoBuque();
	R.Pedido = P.Id;
	R.Cliente = P.Cliente;
	R.Quem = P.Quem;
	R.bTelefone = P.bTelefone;

	// ---- contagens e geometria das cabecas ----
	int32 NFlores = 0, NFolhas = 0;
	TMap<FString, int32> PorFamilia;
	TSet<FString> Familias;
	TSet<FString> IdsPresentes;
	FVector2D Centro = FVector2D::ZeroVector;
	float SomaPeso = 0.f, SomaSin = 0.f, SomaPhi = 0.f;
	TArray<float> Angulos;
	TArray<FVector> Direcoes;
	TArray<float> Raios;
	for (const FHasteBuque& H : Hastes)
	{
		if (!Cat.IsValidIndex(H.Item)) continue;
		const FItemBuque& It = Cat[H.Item];
		const float Ph = FMath::DegreesToRadians(H.Phi), Th = FMath::DegreesToRadians(H.Theta);
		const float Peso = BuqueRaioCabeca(It);
		Centro += FVector2D(FMath::Sin(Ph) * FMath::Cos(Th), FMath::Sin(Ph) * FMath::Sin(Th)) * Peso;
		SomaPeso += Peso;
		SomaSin += FMath::Sin(Ph) * Peso;
		IdsPresentes.Add(It.Id);
		if (H.Phi > 12.f) Angulos.Add(FMath::Fmod(H.Theta + 720.f, 360.f));
		if (It.Cat == ECatBuque::Flor)
		{
			NFlores++;
			const FString F = BQ_Familia(It.CorHex);
			PorFamilia.FindOrAdd(F)++;
			Familias.Add(F);
			SomaPhi += H.Phi;
			Direcoes.Add(FVector(FMath::Sin(Ph) * FMath::Cos(Th), FMath::Sin(Ph) * FMath::Sin(Th), FMath::Cos(Ph)));
			Raios.Add(Peso);
		}
		else NFolhas++;
	}
	const int32 NTotal = NFlores + NFolhas;

	// 1) Flores pedidas presentes.
	FString FaltaNome;
	float VFlores = 1.f;
	if (P.Flores.Num() > 0)
	{
		int32 Achou = 0;
		for (const FString& F : P.Flores)
		{
			if (IdsPresentes.Contains(F)) Achou++;
			else if (FaltaNome.IsEmpty())
			{
				const int32 I = IndiceItemBuque(F);
				FaltaNome = Cat.IsValidIndex(I) ? FString(Cat[I].Nome) : F;
			}
		}
		VFlores = static_cast<float>(Achou) / P.Flores.Num();
	}
	// 2) Cores.
	float VCores = 0.f;
	if (NFlores > 0)
	{
		if (P.Cores.Num() > 0)
		{
			int32 NaCor = 0;
			for (const FString& C : P.Cores) NaCor += PorFamilia.FindRef(C);
			VCores = FMath::Clamp((static_cast<float>(NaCor) / NFlores) / 0.7f, 0.f, 1.f);
		}
		else VCores = Familias.Num() <= 3 ? 1.f : (Familias.Num() == 4 ? 0.7f : 0.45f);
	}
	// 3) Quantidade (tolerancia de 15%).
	const int32 Alvo = FMath::Max(1, P.Hastes);
	const int32 Tol = FMath::Max(1, FMath::RoundToInt(Alvo * 0.15f));
	// Com tamanho (agente PRECOS) vale a faixa do tamanho: P 5-7, M 9-12, G 15-20 flores.
	int32 QMin = Alvo - Tol, QMax = Alvo + Tol;
	if (P.Tamanho != INDEX_NONE) APrecos::FaixaHastes(P.Tamanho, QMin, QMax);
	const int32 Fora = NFlores < QMin ? QMin - NFlores : (NFlores > QMax ? NFlores - QMax : 0);
	const float VQtd = FMath::Clamp(1.f - Fora / (Alvo * 0.6f), 0.f, 1.f);
	// 4) Equilibrio: centro de massa das cabecas, buracos na volta, volume (inclinacao media) e cabecas amontoadas.
	float B1 = 0.5f, B2 = 0.5f, B3 = 0.f, B4 = 1.f;
	if (NTotal >= 3 && SomaPeso > 0.f)
	{
		const float Desvio = Centro.Size() / SomaPeso;
		const float Abertura = FMath::Max(SomaSin / SomaPeso, 0.2f);
		B1 = FMath::Clamp(1.f - (Desvio / Abertura) * 1.4f, 0.f, 1.f);
	}
	if (Angulos.Num() >= 3)
	{
		Angulos.Sort();
		float Maior = Angulos[0] + 360.f - Angulos.Last();
		for (int32 i = 1; i < Angulos.Num(); i++) Maior = FMath::Max(Maior, Angulos[i] - Angulos[i - 1]);
		B2 = FMath::Clamp(1.f - (Maior - 110.f) / 150.f, 0.f, 1.f);
	}
	else if (NTotal >= 3) B2 = 0.3f;
	const float PhiMedio = NFlores > 0 ? SomaPhi / NFlores : 0.f;
	if (NFlores > 0)
	{
		if (PhiMedio < 18.f) B3 = NFlores <= 2 ? 1.f : PhiMedio / 18.f;
		else if (PhiMedio <= 42.f) B3 = 1.f;
		else B3 = FMath::Clamp(1.f - (PhiMedio - 42.f) / 30.f, 0.f, 1.f);
	}
	int32 Encostadas = 0;
	for (int32 i = 0; i < Direcoes.Num(); i++)
		for (int32 j = i + 1; j < Direcoes.Num(); j++)
		{
			const float Ang = FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(Direcoes[i], Direcoes[j])), -1.f, 1.f));
			if (Ang * BQ_DOMO < (Raios[i] + Raios[j]) * 0.55f) Encostadas++;
		}
	if (NFlores > 0) B4 = FMath::Clamp(1.f - 1.5f * Encostadas / NFlores, 0.f, 1.f);
	const float VEquilibrio = NTotal == 0 ? 0.f : 0.35f * B1 + 0.25f * B2 + 0.2f * B3 + 0.2f * B4;
	if (EquilibrioSaida) *EquilibrioSaida = VEquilibrio;
	// 5) Folhagem: de 20% a 100% das flores.
	const float Razao = static_cast<float>(NFolhas) / FMath::Max(1, NFlores);
	const float VFolhagem = Razao < 0.2f ? Razao / 0.2f : (Razao <= 1.f ? 1.f : FMath::Max(0.4f, 1.f - (Razao - 1.f)));
	// 6) Embrulho e fita: pedidos pelo cliente ou combinando com as cores.
	float VPapel = 0.f, VLaco = 0.f;
	if (Cat.IsValidIndex(Papel))
	{
		const float Comb = BQ_Combina(Cat[Papel], Familias);
		VPapel = P.Embrulho.IsEmpty() ? Comb : (P.Embrulho == Cat[Papel].Id ? 1.f : 0.6f * Comb);
	}
	if (Cat.IsValidIndex(Laco))
	{
		const float Comb = BQ_Combina(Cat[Laco], Familias);
		VLaco = P.Fita.IsEmpty() ? Comb : (P.Fita == Cat[Laco].Id ? 1.f : 0.6f * Comb);
	}
	const float VEmbrulho = 0.55f * VPapel + 0.45f * VLaco;
	// 7) Preco dentro da faixa.
	const float Valor = ValorDosItens(Hastes, Papel, Laco);
	float VPreco = 1.f;
	if (P.PrecoTabela <= 0.f && Valor > P.PrecoMax * 1.05f) VPreco = FMath::Clamp(1.f - (Valor - P.PrecoMax * 1.05f) / (P.PrecoMax * 0.5f), 0.f, 1.f);
	else if (Valor < P.PrecoMin) VPreco = FMath::Square(Valor / FMath::Max(P.PrecoMin, 1.f));
	// 8) Prazo.
	const int32 Atraso = Agora - P.Prazo;
	const float VPrazo = Atraso <= 0 ? 1.f : FMath::Clamp(1.f - Atraso / BQ_ATRASO_ZERA, 0.f, 1.f);

	const float Valores[] = { VFlores, VCores, VQtd, VEquilibrio, VFolhagem, VEmbrulho, VPreco, VPrazo };
	const float Pesos[] = { BQ_P_FLORES, BQ_P_CORES, BQ_P_QTD, BQ_P_EQUILIBRIO, BQ_P_FOLHAGEM, BQ_P_EMBRULHO, BQ_P_PRECO, BQ_P_PRAZO };
	const TCHAR* Nomes[] = { TEXT("Flores pedidas"), TEXT("Cores"), TEXT("Quantidade"), TEXT("Equilibrio e volume"), TEXT("Folhagem"),
		TEXT("Embrulho e fita"), TEXT("Preco"), TEXT("Prazo") };
	float Nota = 0.f, PiorPerda = 0.f;
	int32 Pior = INDEX_NONE;
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Valores)); i++)
	{
		FCriterioBuque Crit;
		Crit.Nome = Nomes[i];
		Crit.Valor = FMath::Clamp(Valores[i], 0.f, 1.f);
		Crit.Peso = Pesos[i];
		R.Criterios.Add(Crit);
		Nota += Crit.Valor * Crit.Peso;
		const float Perda = (1.f - Crit.Valor) * Crit.Peso;
		if (Perda > PiorPerda)
		{
			PiorPerda = Perda;
			Pior = i;
		}
	}
	R.Nota = FMath::Clamp(static_cast<float>(FMath::RoundToInt(Nota)), 0.f, 100.f);

	// ---- pagamento e reputacao ----
	// Com tamanho (agente PRECOS): o preco da tabela do jogador, ajustado pela nota; sem tamanho (save antigo): o valor dos itens.
	const float Base = P.PrecoTabela > 0.f ? P.PrecoTabela : FMath::Min(Valor, P.PrecoMax * BQ_TETO_PRECO);
	R.Preco = BQ_Centavos(Base * (BQ_PAGA_MIN + (1.f - BQ_PAGA_MIN) * R.Nota / 100.f));
	R.Gorjeta = R.Nota > 90.f ? BQ_Centavos(R.Preco * BQ_GORJETA_MAX * (R.Nota - 90.f) / 10.f) : 0.f;
	R.Reputacao = (R.Nota - 70.f) / 10.f;

	// ---- fala do cliente ----
	const int32 N = FMath::RoundToInt(R.Nota);
	if (N >= 98) R.Mensagem = TEXT("100%, perfeito! Ficou exatamente como eu queria!");
	else if (N >= 90) R.Mensagem = FString::Printf(TEXT("Ficou %d%% do que eu esperava. Lindo demais!"), N);
	else if (N >= 75) R.Mensagem = FString::Printf(TEXT("Ficou %d%% do que eu esperava. Gostei!"), N);
	else if (N >= 55) R.Mensagem = FString::Printf(TEXT("Ficou %d%% do que eu esperava... da para o gasto."), N);
	else R.Mensagem = FString::Printf(TEXT("So %d%% do que eu esperava. Nao era bem isso."), N);
	R.Reacao = N >= 90 ? 2 : (N >= 75 ? 1 : (N >= 55 ? 0 : -1));
	if (PiorPerda < 2.f || Pior == INDEX_NONE) R.Comentario = TEXT("Nao mudaria nada!");
	else switch (Pior)
	{
	case 0: R.Comentario = FString::Printf(TEXT("Faltou %s."), *FaltaNome.ToLower()); break;
	case 1: R.Comentario = P.Cores.Num() > 0 ? FString::Printf(TEXT("Queria mais tons de %s."), *P.Cores[0]) : FString(TEXT("Muitas cores misturadas.")); break;
	case 2:
		if (P.Tamanho != INDEX_NONE && NFlores < QMin) R.Comentario = FString::Printf(TEXT("Achei pequeno para um buque %s."), *FString(APrecos::NomeTamanho(P.Tamanho)).ToLower());
		else R.Comentario = NFlores < Alvo ? FString::Printf(TEXT("Achei pequeno, pedi umas %d flores."), Alvo) : FString(TEXT("Flores demais, ficou exagerado."));
		break;
	case 3:
	{
		const float Menor = FMath::Min(FMath::Min(B1, B2), FMath::Min(B3, B4));
		if (Menor == B1) R.Comentario = TEXT("Ficou torto, tudo de um lado so.");
		else if (Menor == B2) R.Comentario = TEXT("Ficou com um buraco de um lado.");
		else if (Menor == B3) R.Comentario = PhiMedio < 18.f ? TEXT("Ficou apertado, tudo no meio.") : TEXT("Ficou achatado, sem volume.");
		else R.Comentario = TEXT("As flores ficaram amontoadas.");
		break;
	}
	case 4: R.Comentario = Razao < 0.2f ? TEXT("Senti falta de folhagem.") : TEXT("Folhagem demais, as flores sumiram."); break;
	case 5:
		if (!Cat.IsValidIndex(Papel)) R.Comentario = TEXT("Veio sem embrulho?");
		else if (!Cat.IsValidIndex(Laco)) R.Comentario = TEXT("Faltou o laco.");
		else R.Comentario = VPapel < VLaco ? TEXT("O papel nao combinou.") : TEXT("A fita nao combinou.");
		break;
	case 6: R.Comentario = Valor > P.PrecoMax ? TEXT("Ficou caro para mim.") : TEXT("Achei simples demais para o preco."); break;
	default: R.Comentario = TEXT("Demorou demais!"); break;
	}
}

void ABuques::AtualizarFaltas()
{
	Faltas.Reset();
	ValorAtual = ValorDosItens(Bancada, EmbrulhoSel, FitaSel);
	const FPedidoBuque* P = Pedido(PedidoAtual);
	if (!P || !M) return;
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	FResultadoBuque Tmp;
	Avaliar(*P, Bancada, EmbrulhoSel, FitaSel, M->MinutoAbsoluto(), Tmp, &Equilibrio);
	int32 NFlores = 0, NFolhas = 0;
	TMap<FString, int32> PorFamilia;
	TSet<FString> Ids;
	for (const FHasteBuque& H : Bancada)
	{
		if (!Cat.IsValidIndex(H.Item)) continue;
		Ids.Add(Cat[H.Item].Id);
		if (Cat[H.Item].Cat == ECatBuque::Flor)
		{
			NFlores++;
			PorFamilia.FindOrAdd(BQ_Familia(Cat[H.Item].CorHex))++;
		}
		else NFolhas++;
	}
	auto Linha = [this](const FString& Texto, bool bOk)
	{
		FBuqueFalta F;
		F.Texto = Texto;
		F.bOk = bOk;
		Faltas.Add(F);
	};
	for (const FString& F : P->Flores)
	{
		const int32 I = IndiceItemBuque(F);
		Linha(Cat.IsValidIndex(I) ? FString(Cat[I].Nome) : F, Ids.Contains(F));
	}
	for (const FString& C : P->Cores)
		Linha(FString::Printf(TEXT("Tons de %s"), *C), PorFamilia.FindRef(C) >= FMath::Max(1, FMath::RoundToInt(NFlores * 0.3f)));
	const int32 Tol = FMath::Max(1, FMath::RoundToInt(P->Hastes * 0.15f));
	int32 QMin = P->Hastes - Tol, QMax = P->Hastes + Tol;
	if (P->Tamanho != INDEX_NONE) APrecos::FaixaHastes(P->Tamanho, QMin, QMax);
	Linha(P->Tamanho != INDEX_NONE ? FString::Printf(TEXT("Buque %s: %d a %d flores (tem %d)"), *FString(APrecos::NomeTamanho(P->Tamanho)).ToLower(), QMin, QMax, NFlores)
		: FString::Printf(TEXT("Umas %d flores (tem %d)"), P->Hastes, NFlores), NFlores >= QMin && NFlores <= QMax);
	Linha(FString::Printf(TEXT("Folhagem (tem %d)"), NFolhas), NFolhas >= FMath::Max(1, FMath::RoundToInt(NFlores * 0.2f)) && NFolhas <= FMath::Max(1, NFlores));
	Linha(TEXT("Buque equilibrado"), Bancada.Num() >= 3 && Equilibrio >= 0.7f);
	const int32 IE = IndiceItemBuque(P->Embrulho), IFi = IndiceItemBuque(P->Fita);
	Linha(Cat.IsValidIndex(IE) ? FString::Printf(TEXT("Embrulho: %s"), Cat[IE].Nome) : FString(TEXT("Embrulho (papel)")),
		EmbrulhoSel != INDEX_NONE && (!Cat.IsValidIndex(IE) || IE == EmbrulhoSel));
	Linha(Cat.IsValidIndex(IFi) ? FString::Printf(TEXT("Laco: %s"), Cat[IFi].Nome) : FString(TEXT("Laco de fita")),
		FitaSel != INDEX_NONE && (!Cat.IsValidIndex(IFi) || IFi == FitaSel));
	if (P->PrecoTabela > 0.f) Linha(FString::Printf(TEXT("Preco %s (flores valem %s)"), *BQ_Reais(P->PrecoTabela), *BQ_Reais(ValorAtual)), ValorAtual >= P->PrecoMin);
	else Linha(FString::Printf(TEXT("Valor R$ %.0f a %.0f (agora %s)"), P->PrecoMin, P->PrecoMax, *BQ_Reais(ValorAtual)),
		ValorAtual >= P->PrecoMin && ValorAtual <= P->PrecoMax * 1.05f);
}

// ======================= entrar e sair da montagem =======================

void ABuques::Entrar(AJogadorFP* Quem)
{
	if (bAtivo || !Quem || !M || !Estudio) return;
	APlayerController* PC = Cast<APlayerController>(Quem->GetController());
	if (!PC) return;
	// Mirando num post-it: monta para aquele pedido.
	int32 Escolhido = INDEX_NONE;
	if (Quem->Camera)
	{
		FHitResult Hit;
		const FVector Ini = Quem->Camera->GetComponentLocation();
		const FVector Fim = Ini + Quem->Camera->GetForwardVector() * 350.f;
		FCollisionQueryParams Params(TEXT("MiraPostIt"), true, Quem);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Ini, Fim, ECC_Visibility, Params))
			for (int32 i = 0; i < PostItPapel.Num(); i++)
				if (Hit.GetComponent() == PostItPapel[i] && PostItPedido.IsValidIndex(i) && PostItPedido[i] != INDEX_NONE)
					Escolhido = PostItPedido[i];
	}
	if (Escolhido != INDEX_NONE) PedidoAtual = Escolhido;
	const FPedidoBuque* Atual = Pedido(PedidoAtual);
	if (!Atual || Atual->Estado != EEstadoPedido::NaFila)
	{
		const TArray<int32> Fila = FilaPrioridade();
		PedidoAtual = Fila.Num() > 0 ? Fila[0] : PedidoTelefone();
	}
	JogadorAtivo = Quem;
	bAtivo = true;
	bResultado = false;
	bArrastando = false;
	bGirando = false;
	GiroTecla = 0.f;
	bConfirmarEntrega = false;
	CamDist = CamDistAlvo = BQ_CAM_DIST;
	CamPitch = BQ_CAM_PITCH;
	FantasmaItem = INDEX_NONE;
	Estudio->SetVisibility(true, true);
	MalhaFantasma->SetVisibility(false, true);   // true: as hastes instanciadas sao filhas
	Mira->SetVisibility(false);
	AtualizarCamera(0.f);
	PC->SetViewTargetWithBlend(this, 0.f);
	if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, BQ_FADE, FLinearColor::Black, false, false);
	EnableInput(PC);
	LigarTeclas();
	Quem->ModoMontagem(true);
	M->CustomTimeDilation = BQ_TEMPO_MONTAGEM;
	// Papel e fita que o jogador deixou na mesa de montagem ja entram escolhidos (Manuseaveis.h).
	if (AManuseaveis* Man = AManuseaveis::Do(this)) Man->AoEntrarNaMontagem(this);
	ReconstruirBuque();
	AtualizarFaltas();
	Tocar(SomPapel, 0.5f);
}

void ABuques::PreSelecionar(int32 Embrulho, int32 Fita)
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	if (!bAtivo || bResultado || !M) return;
	// EscolherItem tira 1 do estoque e reconstroi o buque (como clicar no item do painel).
	if (EmbrulhoSel == INDEX_NONE && Cat.IsValidIndex(Embrulho) && Cat[Embrulho].Cat == ECatBuque::Embrulho && M->Estoque(Cat[Embrulho].Id) > 0)
		EscolherItem(Embrulho);
	if (FitaSel == INDEX_NONE && Cat.IsValidIndex(Fita) && Cat[Fita].Cat == ECatBuque::Fita && M->Estoque(Cat[Fita].Id) > 0)
		EscolherItem(Fita);
}

void ABuques::Sair()
{
	if (!bAtivo) return;
	if (bResultado)
	{
		bResultado = false;
		ResultadoHastes.Reset();
		ResultadoPapel = ResultadoFita = INDEX_NONE;
	}
	bAtivo = false;
	bArrastando = false;
	bGirando = false;
	GiroTecla = 0.f;
	APlayerController* PC = JogadorAtivo ? Cast<APlayerController>(JogadorAtivo->GetController()) : nullptr;
	if (PC)
	{
		DisableInput(PC);
		PC->SetViewTargetWithBlend(JogadorAtivo, 0.f);
		if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, BQ_FADE, FLinearColor::Black, false, false);
	}
	if (JogadorAtivo) JogadorAtivo->ModoMontagem(false);
	if (M) M->CustomTimeDilation = 1.f;
	Estudio->SetVisibility(false, true);
	ReconstruirBuque();
	JogadorAtivo = nullptr;
}

void ABuques::LigarTeclas()
{
	if (bTeclasLigadas || !InputComponent) return;
	bTeclasLigadas = true;
	UInputComponent* E = InputComponent;
	E->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ABuques::CliqueIni);
	E->BindKey(EKeys::LeftMouseButton, IE_Released, this, &ABuques::CliqueFim);
	E->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ABuques::DireitoIni);
	E->BindKey(EKeys::RightMouseButton, IE_Released, this, &ABuques::DireitoFim);
	E->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ABuques::RodaCima);
	E->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ABuques::RodaBaixo);
	E->BindKey(EKeys::Z, IE_Pressed, this, &ABuques::TeclaDesfazer);
	E->BindKey(EKeys::BackSpace, IE_Pressed, this, &ABuques::TeclaDesfazer);
	E->BindKey(EKeys::Enter, IE_Pressed, this, &ABuques::TeclaEntregar);
	E->BindKey(EKeys::Escape, IE_Pressed, this, &ABuques::TeclaSair);
	E->BindKey(EKeys::Q, IE_Pressed, this, &ABuques::TeclaSair);
	E->BindKey(EKeys::Tab, IE_Pressed, this, &ABuques::TeclaProximo);
	E->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ABuques::TeclaEspiral);
	E->BindKey(EKeys::One, IE_Pressed, this, &ABuques::TeclaAba1);
	E->BindKey(EKeys::Two, IE_Pressed, this, &ABuques::TeclaAba2);
	E->BindKey(EKeys::Three, IE_Pressed, this, &ABuques::TeclaAba3);
	E->BindKey(EKeys::Four, IE_Pressed, this, &ABuques::TeclaAba4);
	E->BindKey(EKeys::A, IE_Pressed, this, &ABuques::GiroEsqIni);
	E->BindKey(EKeys::A, IE_Released, this, &ABuques::GiroEsqFim);
	E->BindKey(EKeys::Left, IE_Pressed, this, &ABuques::GiroEsqIni);
	E->BindKey(EKeys::Left, IE_Released, this, &ABuques::GiroEsqFim);
	E->BindKey(EKeys::D, IE_Pressed, this, &ABuques::GiroDirIni);
	E->BindKey(EKeys::D, IE_Released, this, &ABuques::GiroDirFim);
	E->BindKey(EKeys::Right, IE_Pressed, this, &ABuques::GiroDirIni);
	E->BindKey(EKeys::Right, IE_Released, this, &ABuques::GiroDirFim);
}

// ======================= quadro a quadro =======================

void ABuques::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!M) return;
	Relogio += Dt;
	if (Relogio >= BQ_MANUTENCAO)
	{
		Relogio = 0.f;
		Manutencao();
	}
	if (!bAtivo || !Pivo) return;
	FVector2D Pos = FVector2D::ZeroVector;
	const bool bTemMouse = PosMouse(Pos);
	BotaoSobre = bTemMouse ? BotaoEm(Pos) : INDEX_NONE;
	if (bGirando && bTemMouse)
	{
		const FVector2D Delta = Pos - MouseAnterior;
		Giro += static_cast<float>(Delta.X) * BQ_GIRO_MOUSE;
		CamPitch = FMath::Clamp(CamPitch - static_cast<float>(Delta.Y) * BQ_PITCH_MOUSE, BQ_CAM_PITCH_MIN, BQ_CAM_PITCH_MAX);
		MouseAnterior = Pos;
	}
	Giro += GiroTecla * BQ_GIRO_TECLA * Dt;
	if (bResultado) Giro += BQ_GIRO_VITRINE * Dt;
	Giro = FMath::UnwindDegrees(Giro);
	Pivo->SetRelativeRotation(FRotator(0.f, Giro, 0.f));
	AtualizarCamera(Dt);
	bMira = false;
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	const bool bHaste = Cat.IsValidIndex(ItemSel) && (Cat[ItemSel].Cat == ECatBuque::Flor || Cat[ItemSel].Cat == ECatBuque::Folhagem);
	if (!bResultado && !bGirando && bTemMouse && BotaoSobre == INDEX_NONE && bHaste)
		bMira = PontoNoDomo(MiraTheta, MiraPhi);
	AtualizarFantasma();
}

void ABuques::AtualizarCamera(float Dt)
{
	if (!Camera) return;
	CamDist = Dt > 0.f ? FMath::FInterpTo(CamDist, CamDistAlvo, Dt, 8.f) : CamDistAlvo;
	const FVector Alvo(0.f, 0.f, BQ_AMARRIO_ALT + BQ_CAM_ALVO);
	const FRotator Rot(CamPitch, 0.f, 0.f);
	Camera->SetRelativeLocationAndRotation(Alvo - Rot.Vector() * CamDist, Rot);
	Camera->PostProcessSettings.DepthOfFieldFocalDistance = CamDist;
}

void ABuques::ReconstruirBuque()
{
	if (!MalhaBuque || !M) return;
	FBuqueGeo G;
	if (bResultado) BuqueMontarGeo(G, M, ResultadoHastes, ResultadoPapel, ResultadoFita, FMath::Max(0, PedidoAtual));
	else BuqueMontarGeo(G, M, Bancada, EmbrulhoSel, FitaSel, FMath::Max(0, PedidoAtual));
	G.Aplicar(MalhaBuque);
}

void ABuques::AtualizarFantasma()
{
	if (!MalhaFantasma || !Mira) return;
	if (!bMira)
	{
		MalhaFantasma->SetVisibility(false, true);
		Mira->SetVisibility(false);
		return;
	}
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	if (!Cat.IsValidIndex(ItemSel)) return;
	// So refaz a malha quando a mira anda (meio grau) ou o item muda.
	if (FantasmaItem != ItemSel || FMath::Abs(FantasmaTheta - MiraTheta) > 0.5f || FMath::Abs(FantasmaPhi - MiraPhi) > 0.5f)
	{
		FBuqueGeo G;
		BuqueHaste(G, M, Cat[ItemSel], MiraTheta, MiraPhi, SementeHaste(ItemSel));
		G.Aplicar(MalhaFantasma);
		FantasmaItem = ItemSel;
		FantasmaTheta = MiraTheta;
		FantasmaPhi = MiraPhi;
	}
	const float Th = FMath::DegreesToRadians(MiraTheta), Ph = FMath::DegreesToRadians(MiraPhi);
	const float L = BuqueComprimento(Cat[ItemSel]) - 1.5f;
	Mira->SetRelativeLocation(FVector(FMath::Sin(Ph) * FMath::Cos(Th), FMath::Sin(Ph) * FMath::Sin(Th), FMath::Cos(Ph)) * L);
	MalhaFantasma->SetVisibility(true, true);
	Mira->SetVisibility(true);
}

FString ABuques::NomeOcasiao(const FString& Ocasiao) const
{
	return BQ_TituloOcasiao(Ocasiao);
}

int32 ABuques::SementeHaste(int32 Item) const
{
	return 1009 + Bancada.Num() * 7919 + Item * 131 + FMath::Max(0, PedidoAtual) * 17;
}

void ABuques::Tocar(USoundBase* Som, float Volume) const
{
	if (Som) UGameplayStatics::PlaySound2D(this, Som, Volume);
}

// ======================= entrada =======================

bool ABuques::PosMouse(FVector2D& Pos) const
{
	const APlayerController* PC = JogadorAtivo ? Cast<APlayerController>(JogadorAtivo->GetController()) : nullptr;
	if (!PC) return false;
	float X = 0.f, Y = 0.f;
	if (!PC->GetMousePosition(X, Y)) return false;
	Pos = FVector2D(X, Y);
	return true;
}

int32 ABuques::BotaoEm(const FVector2D& Pos) const
{
	// Do ultimo para o primeiro: o que foi desenhado por cima ganha.
	for (int32 i = Botoes.Num() - 1; i >= 0; i--)
	{
		const FBuqueBotao& B = Botoes[i];
		if (Pos.X >= B.Min.X && Pos.X <= B.Max.X && Pos.Y >= B.Min.Y && Pos.Y <= B.Max.Y) return i;
	}
	return INDEX_NONE;
}

bool ABuques::PontoNoDomo(float& Theta, float& Phi) const
{
	// Raio do mouse contra uma esfera em volta do amarrio (no espaco do pivo, que gira com o buque).
	const APlayerController* PC = JogadorAtivo ? Cast<APlayerController>(JogadorAtivo->GetController()) : nullptr;
	if (!PC || !Pivo) return false;
	FVector Ori, Dir;
	if (!PC->DeprojectMousePositionToWorld(Ori, Dir)) return false;
	const FTransform T = Pivo->GetComponentTransform();
	const FVector O = T.InverseTransformPosition(Ori);
	const FVector D = T.InverseTransformVectorNoScale(Dir).GetSafeNormal();
	const double B = FVector::DotProduct(O, D);
	const double C = O.SizeSquared() - static_cast<double>(BQ_DOMO) * BQ_DOMO;
	const double Disc = B * B - C;
	FVector P;
	if (Disc >= 0.0)
	{
		double Tt = -B - FMath::Sqrt(Disc);
		if (Tt < 0.0) Tt = -B + FMath::Sqrt(Disc);
		P = O + D * Tt;
	}
	else P = O + D * (-B);   // fora da silhueta: ponto do raio mais perto do centro (vai para a borda)
	if (!P.Normalize()) return false;
	const float PhiGraus = FMath::RadiansToDegrees(static_cast<float>(FMath::Acos(FMath::Clamp(P.Z, -1.0, 1.0))));
	Theta = FMath::RadiansToDegrees(static_cast<float>(FMath::Atan2(P.Y, P.X)));
	Phi = FMath::Min(PhiGraus, BQ_PHI_MAX);
	return true;
}

void ABuques::CliqueIni()
{
	if (!bAtivo) return;
	FVector2D Pos = FVector2D::ZeroVector;
	if (!PosMouse(Pos)) return;
	const int32 B = BotaoEm(Pos);
	if (B != INDEX_NONE)
	{
		const FBuqueBotao Copia = Botoes[B];
		ExecutarBotao(Copia);
		return;
	}
	if (bResultado)
	{
		Continuar();
		return;
	}
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	if (Cat.IsValidIndex(ItemSel) && (Cat[ItemSel].Cat == ECatBuque::Flor || Cat[ItemSel].Cat == ECatBuque::Folhagem)) bArrastando = true;
}

void ABuques::CliqueFim()
{
	if (!bAtivo || !bArrastando) return;
	bArrastando = false;
	float Th = 0.f, Ph = 0.f;
	if (PontoNoDomo(Th, Ph)) ColocarHaste(ItemSel, Th, Ph);
}

void ABuques::DireitoIni()
{
	if (!bAtivo) return;
	bGirando = PosMouse(MouseAnterior);
}

void ABuques::DireitoFim() { bGirando = false; }
void ABuques::RodaCima() { CamDistAlvo = FMath::Clamp(CamDistAlvo - BQ_CAM_ZOOM, BQ_CAM_DIST_MIN, BQ_CAM_DIST_MAX); }
void ABuques::RodaBaixo() { CamDistAlvo = FMath::Clamp(CamDistAlvo + BQ_CAM_ZOOM, BQ_CAM_DIST_MIN, BQ_CAM_DIST_MAX); }
void ABuques::TeclaDesfazer() { if (bAtivo && !bResultado) Desfazer(); }
void ABuques::TeclaEntregar()
{
	if (!bAtivo) return;
	if (bResultado) Continuar();
	else Entregar();
}
void ABuques::TeclaSair() { Sair(); }
void ABuques::TeclaProximo() { if (bAtivo && !bResultado) ProximoPedido(); }
void ABuques::TeclaAba1() { Aba = 0; }
void ABuques::TeclaAba2() { Aba = 1; }
void ABuques::TeclaAba3() { Aba = 2; }
void ABuques::TeclaAba4() { Aba = 3; }
void ABuques::GiroEsqIni() { GiroTecla = -1.f; }
void ABuques::GiroEsqFim() { if (GiroTecla < 0.f) GiroTecla = 0.f; }
void ABuques::GiroDirIni() { GiroTecla = 1.f; }
void ABuques::GiroDirFim() { if (GiroTecla > 0.f) GiroTecla = 0.f; }

void ABuques::TeclaEspiral()
{
	if (!bAtivo || bResultado) return;
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	if (!Cat.IsValidIndex(ItemSel) || (Cat[ItemSel].Cat != ECatBuque::Flor && Cat[ItemSel].Cat != ECatBuque::Folhagem))
	{
		M->Avisar(TEXT("Escolha uma flor ou folhagem no painel primeiro."));
		return;
	}
	float Th = 0.f, Ph = 0.f;
	PosicaoEspiral(ItemSel, Th, Ph);
	ColocarHaste(ItemSel, Th, Ph);
}

void ABuques::ExecutarBotao(const FBuqueBotao& B)
{
	switch (B.Acao)
	{
	case EBuqueAcao::Aba: Aba = FMath::Clamp(B.Valor, 0, 3); break;
	case EBuqueAcao::Item: if (!bResultado) EscolherItem(B.Valor); break;
	case EBuqueAcao::Desfazer: TeclaDesfazer(); break;
	case EBuqueAcao::Entregar: TeclaEntregar(); break;
	case EBuqueAcao::Sair: Sair(); break;
	case EBuqueAcao::Proximo: TeclaProximo(); break;
	case EBuqueAcao::Continuar: Continuar(); break;
	case EBuqueAcao::Espiral: TeclaEspiral(); break;
	case EBuqueAcao::Pedido:
		if (!bResultado && PedidoExiste(B.Valor) && !PedidoPronto(B.Valor))
		{
			PedidoAtual = B.Valor;
			bConfirmarEntrega = false;
			AtualizarFaltas();
		}
		break;
	default: break;
	}
}

// ======================= acoes da montagem =======================

void ABuques::EscolherItem(int32 Item)
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	if (!Cat.IsValidIndex(Item) || !M) return;
	const FItemBuque& It = Cat[Item];
	if (It.Cat == ECatBuque::Flor || It.Cat == ECatBuque::Folhagem)
	{
		if (ItemSel == Item)
		{
			ItemSel = INDEX_NONE;
			return;
		}
		ItemSel = Item;
		if (M->Estoque(It.Id) <= 0) M->Avisar(FString::Printf(TEXT("Sem %s no estoque. Encomende no quadro do deposito."), It.Nome));
		return;
	}
	// Papel e fita entram direto (clicar de novo tira e devolve ao estoque).
	int32& Atual = It.Cat == ECatBuque::Embrulho ? EmbrulhoSel : FitaSel;
	if (Atual == Item)
	{
		M->MudarEstoque(It.Id, 1);
		Atual = INDEX_NONE;
	}
	else
	{
		if (!M->MudarEstoque(It.Id, -1))
		{
			M->Avisar(FString::Printf(TEXT("Sem %s no estoque. Encomende no quadro do deposito."), It.Nome));
			return;
		}
		if (Cat.IsValidIndex(Atual)) M->MudarEstoque(Cat[Atual].Id, 1);
		Atual = Item;
		Tocar(SomPapel, 0.6f);
	}
	bConfirmarEntrega = false;
	ReconstruirBuque();
	AtualizarFaltas();
}

bool ABuques::ColocarHaste(int32 Item, float Theta, float Phi)
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	if (!Cat.IsValidIndex(Item) || bResultado || !M) return false;
	const FItemBuque& It = Cat[Item];
	if (It.Cat != ECatBuque::Flor && It.Cat != ECatBuque::Folhagem) return false;
	if (Bancada.Num() >= BQ_MAX_HASTES)
	{
		M->Avisar(TEXT("O buque nao comporta mais hastes."));
		return false;
	}
	if (!M->MudarEstoque(It.Id, -1))
	{
		M->Avisar(FString::Printf(TEXT("Acabou %s. Encomende mais no quadro do deposito."), It.Nome));
		return false;
	}
	FHasteBuque H;
	H.Item = Item;
	H.Theta = Theta;
	H.Phi = Phi;
	H.Semente = SementeHaste(Item);
	Bancada.Add(H);
	bConfirmarEntrega = false;
	FantasmaItem = INDEX_NONE;   // a proxima haste tem outra semente
	ReconstruirBuque();
	AtualizarFaltas();
	Tocar(SomTesoura, 0.35f);
	return true;
}

void ABuques::Desfazer()
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	if (!M) return;
	if (Bancada.Num() == 0)
	{
		// Sem hastes: tira a fita e depois o papel.
		int32& Ultimo = FitaSel != INDEX_NONE ? FitaSel : EmbrulhoSel;
		if (!Cat.IsValidIndex(Ultimo)) return;
		M->MudarEstoque(Cat[Ultimo].Id, 1);
		Ultimo = INDEX_NONE;
	}
	else
	{
		const FHasteBuque H = Bancada.Pop();
		if (Cat.IsValidIndex(H.Item)) M->MudarEstoque(Cat[H.Item].Id, 1);
	}
	bConfirmarEntrega = false;
	FantasmaItem = INDEX_NONE;
	ReconstruirBuque();
	AtualizarFaltas();
}

void ABuques::PosicaoEspiral(int32 Item, float& Theta, float& Phi) const
{
	// Filotaxia (angulo de ouro): cada flor nova entra girada 137,5 graus da anterior e um pouco mais para fora;
	// folhagem fica na borda, intercalada. Comeca pela frente (180 graus).
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	int32 NFlores = 0, NFolhas = 0;
	for (const FHasteBuque& H : Bancada)
		if (Cat.IsValidIndex(H.Item)) (Cat[H.Item].Cat == ECatBuque::Flor ? NFlores : NFolhas)++;
	const FPedidoBuque* P = Pedido(PedidoAtual);
	const float Alvo = static_cast<float>(P ? FMath::Max(P->Hastes, 3) : 9);
	if (Cat.IsValidIndex(Item) && Cat[Item].Cat == ECatBuque::Folhagem)
	{
		Theta = FMath::Fmod(180.f + 68.75f + NFolhas * 137.508f, 360.f);
		Phi = FMath::Min(BQ_PHI_MAX, 50.f + 6.f * FMath::Sin(NFolhas * 1.7f));
	}
	else
	{
		Theta = FMath::Fmod(180.f + NFlores * 137.508f, 360.f);
		Phi = FMath::Min(BQ_PHI_MAX * 0.85f, BQ_PHI_MAX * 0.85f * FMath::Sqrt((NFlores + 0.35f) / (Alvo + 0.35f)));
	}
}

void ABuques::Entregar()
{
	if (bResultado || !M) return;
	FPedidoBuque* P = AcharPedido(PedidoAtual);
	if (!P || P->Estado != EEstadoPedido::NaFila)
	{
		M->Avisar(TEXT("Escolha um pedido (Tab) antes de entregar."));
		return;
	}
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	int32 NFlores = 0;
	for (const FHasteBuque& H : Bancada)
		if (Cat.IsValidIndex(H.Item) && Cat[H.Item].Cat == ECatBuque::Flor) NFlores++;
	if (NFlores == 0)
	{
		M->Avisar(TEXT("Coloque pelo menos uma flor no buque."));
		return;
	}
	if ((EmbrulhoSel == INDEX_NONE || FitaSel == INDEX_NONE) && !bConfirmarEntrega)
	{
		bConfirmarEntrega = true;
		M->Avisar(EmbrulhoSel == INDEX_NONE ? TEXT("Falta o embrulho! Entregar de novo para mandar assim mesmo.")
			: TEXT("Falta o laco de fita! Entregar de novo para mandar assim mesmo."));
		return;
	}
	const int32 Agora = M->MinutoAbsoluto();
	Avaliar(*P, Bancada, EmbrulhoSel, FitaSel, Agora, Resultado);
	P->Estado = EEstadoPedido::Pronto;
	P->ProntoEm = Agora;
	P->Nota = Resultado.Nota;
	P->Preco = Resultado.Preco;
	P->Gorjeta = Resultado.Gorjeta;
	P->Mensagem = Resultado.Mensagem;
	P->Comentario = Resultado.Comentario;
	P->Reacao = Resultado.Reacao;
	P->Montado = Bancada;
	P->EmbrulhoUsado = EmbrulhoSel;
	P->FitaUsada = FitaSel;
	P->bNoQuadro = false;
	P->bAutoRetirada = P->bTelefone;
	BQ_CoresDoBuque(*P);
	const int32 IdPronto = P->Id;
	// O buque entregue fica na tela de resultado; a bancada fica livre para o proximo.
	ResultadoHastes = Bancada;
	ResultadoPapel = EmbrulhoSel;
	ResultadoFita = FitaSel;
	Bancada.Reset();
	EmbrulhoSel = INDEX_NONE;
	FitaSel = INDEX_NONE;
	bConfirmarEntrega = false;
	bArrastando = false;
	bResultado = true;
	ReconstruirBuque();
	AtualizarQuadro(true);
	AtualizarPrateleira();
	AtualizarFaltas();
	Tocar(SomPapel, 0.7f);
	AoPronto.Broadcast(IdPronto);
}

void ABuques::Continuar()
{
	if (!bResultado) return;
	bResultado = false;
	ResultadoHastes.Reset();
	ResultadoPapel = INDEX_NONE;
	ResultadoFita = INDEX_NONE;
	const TArray<int32> Fila = FilaPrioridade();
	if (Fila.Num() == 0)
	{
		Sair();
		return;
	}
	PedidoAtual = Fila[0];
	ReconstruirBuque();
	AtualizarFaltas();
}

void ABuques::ProximoPedido()
{
	const TArray<int32> Fila = FilaPrioridade();
	if (Fila.Num() == 0)
	{
		if (M) M->Avisar(TEXT("Nenhum pedido na fila."));
		return;
	}
	const int32 Onde = Fila.Find(PedidoAtual);
	PedidoAtual = Fila[(Onde + 1) % Fila.Num()];
	bConfirmarEntrega = false;
	AtualizarFaltas();
}

// ======================= save =======================

void ABuques::Salvar(FBuquesSalvos& S) const
{
	const TArray<FItemBuque>& Cat = CatalogoBuque();
	auto IdDe = [&Cat](int32 I) { return Cat.IsValidIndex(I) ? FString(Cat[I].Id) : FString(); };
	auto Hastes = [&IdDe](const TArray<FHasteBuque>& De, TArray<FHasteSalva>& Para)
	{
		for (const FHasteBuque& H : De)
		{
			FHasteSalva HS;
			HS.Item = IdDe(H.Item);
			HS.Theta = H.Theta;
			HS.Phi = H.Phi;
			HS.Semente = H.Semente;
			Para.Add(HS);
		}
	};
	S = FBuquesSalvos();
	S.ProximoId = ProximoId;
	for (const FPedidoBuque& P : Lista)
	{
		if (P.Estado != EEstadoPedido::NaFila && P.Estado != EEstadoPedido::Pronto) continue;
		FPedidoBuqueSalvo O;
		O.Id = P.Id;
		O.Cliente = P.Cliente;
		O.SementeCliente = P.SementeCliente;
		O.Ocasiao = P.Ocasiao;
		O.Flores = P.Flores;
		O.Cores = P.Cores;
		O.Hastes = P.Hastes;
		O.Embrulho = P.Embrulho;
		O.Fita = P.Fita;
		O.PrecoMin = P.PrecoMin;
		O.PrecoMax = P.PrecoMax;
		O.Tamanho = P.Tamanho;
		O.PrecoTabela = P.PrecoTabela;
		O.Prazo = P.Prazo;
		O.Criado = P.Criado;
		O.bTelefone = P.bTelefone;
		O.bNoQuadro = P.bNoQuadro;
		O.Estado = static_cast<uint8>(P.Estado);
		O.ProntoEm = P.ProntoEm;
		O.Nota = P.Nota;
		O.Preco = P.Preco;
		O.Gorjeta = P.Gorjeta;
		O.Mensagem = P.Mensagem;
		O.Comentario = P.Comentario;
		O.EmbrulhoUsado = IdDe(P.EmbrulhoUsado);
		O.FitaUsada = IdDe(P.FitaUsada);
		Hastes(P.Montado, O.Montado);
		S.Pedidos.Add(O);
	}
	Hastes(Bancada, S.Bancada);
	S.BancadaEmbrulho = IdDe(EmbrulhoSel);
	S.BancadaFita = IdDe(FitaSel);
	S.BancadaPedido = PedidoAtual;
}

void ABuques::Carregar(const FBuquesSalvos& S)
{
	auto Hastes = [](const TArray<FHasteSalva>& De, TArray<FHasteBuque>& Para)
	{
		Para.Reset();
		for (const FHasteSalva& HS : De)
		{
			FHasteBuque H;
			H.Item = IndiceItemBuque(HS.Item);
			if (H.Item == INDEX_NONE) continue;
			H.Theta = HS.Theta;
			H.Phi = HS.Phi;
			H.Semente = HS.Semente;
			Para.Add(H);
		}
	};
	Lista.Reset();
	ProximoId = FMath::Max(1, S.ProximoId);
	for (const FPedidoBuqueSalvo& O : S.Pedidos)
	{
		FPedidoBuque P;
		P.Id = O.Id;
		P.Cliente = O.Cliente;
		P.SementeCliente = O.SementeCliente;
		P.Ocasiao = O.Ocasiao;
		P.Flores = O.Flores;
		P.Cores = O.Cores;
		P.Hastes = O.Hastes;
		P.Embrulho = O.Embrulho;
		P.Fita = O.Fita;
		P.PrecoMin = O.PrecoMin;
		P.PrecoMax = O.PrecoMax;
		P.Tamanho = O.Tamanho >= 0 && O.Tamanho <= 2 ? O.Tamanho : INDEX_NONE;
		P.PrecoTabela = P.Tamanho != INDEX_NONE ? O.PrecoTabela : 0.f;
		P.Prazo = O.Prazo;
		P.Criado = O.Criado;
		P.bTelefone = O.bTelefone;
		P.bNoQuadro = O.bNoQuadro;
		P.bEsperaNaLoja = false;   // ninguem fica esperando atraves do save; a Clientela traz o cliente de volta no prazo
		P.Estado = O.Estado == static_cast<uint8>(EEstadoPedido::Pronto) ? EEstadoPedido::Pronto : EEstadoPedido::NaFila;
		P.ProntoEm = O.ProntoEm;
		P.Nota = O.Nota;
		P.Preco = O.Preco;
		P.Gorjeta = O.Gorjeta;
		P.Mensagem = O.Mensagem;
		P.Comentario = O.Comentario;
		P.Reacao = P.Nota >= 90.f ? 2 : (P.Nota >= 75.f ? 1 : (P.Nota >= 55.f ? 0 : -1));
		P.bAutoRetirada = P.bTelefone;
		P.EmbrulhoUsado = IndiceItemBuque(O.EmbrulhoUsado);
		P.FitaUsada = IndiceItemBuque(O.FitaUsada);
		Hastes(O.Montado, P.Montado);
		BQ_CoresDoBuque(P);
		ProximoId = FMath::Max(ProximoId, P.Id + 1);
		Lista.Add(P);
	}
	Hastes(S.Bancada, Bancada);
	EmbrulhoSel = IndiceItemBuque(S.BancadaEmbrulho);
	FitaSel = IndiceItemBuque(S.BancadaFita);
	PedidoAtual = S.BancadaPedido;
	for (int32& Id : ProntoPedido) Id = INDEX_NONE;   // refaz os buques da prateleira
	AtualizarQuadro(true);
	AtualizarPrateleira();
	ReconstruirBuque();
}
