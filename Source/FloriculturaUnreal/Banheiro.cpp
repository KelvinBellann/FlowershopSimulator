// Lavabo da floricultura atras do deposito (agente ARQUITETURA). Contrato em /home/claude/ue/API_BANHEIRO.md.
#include "Banheiro.h"
#include "MundoFlor.h"
#include "PartesMoveis.h"
#include "FlorUI.h"
#include "BuqueGeo.h"
#include "HastesCorte.h"
#include "ProceduralMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

// >>> BANHEIRO_GEO (trecho compilado tambem fora da engine pelo teste de render: so usa FBuqueGeo, HastesCorte e M->Caixa)
namespace
{
	// ---------- planta (metros Unity: x direita, y cima, z frente/rua) ----------
	constexpr float BAN_PAREDE = 0.2f, BAN_REV = 0.015f;                    // parede de alvenaria e revestimento (lambri/papel)
	constexpr float BAN_VASINHO_FURO = 1.3f, BAN_VASINHO_ALT = 12.3f;       // vasinho de barro da bancada: furo do gargalo e boca (cm)
	constexpr float BAN_XI0 = BanheiroPlanta::X0 + BAN_PAREDE, BAN_XI1 = BanheiroPlanta::X1 - BAN_PAREDE;   // -2,4 / -0,5
	constexpr float BAN_ZI0 = BanheiroPlanta::Z0 + BAN_PAREDE, BAN_ZI1 = BanheiroPlanta::Z1;               // -6,3 / -4,1
	constexpr float BAN_FX0 = BAN_XI0 + BAN_REV, BAN_FX1 = BAN_XI1 - BAN_REV;   // faces acabadas das paredes
	constexpr float BAN_FZ0 = BAN_ZI0 + BAN_REV, BAN_FZ1 = BAN_ZI1 - BAN_REV;
	constexpr float BAN_PISO = 0.04f;                                        // topo do ladrilho
	constexpr float BAN_ALTURA = 3.1f, BAN_LAJE = 0.2f, BAN_BEIRAL = 0.15f;  // pe-direito e laje iguais aos do deposito
	constexpr float BAN_EMBASAMENTO = 0.35f;
	constexpr float BAN_FORRO = 3.07f, BAN_FORRO_ESP = 0.02f;                // forro de gesso (face de baixo)
	constexpr float BAN_LAMBRI = 1.15f, BAN_TESTEIRA = 0.04f;                // meia parede de lambri e moldura de madeira em cima
	constexpr float BAN_RODAPE = 0.10f;
	constexpr float BAN_FRISO_PASSO = 0.09f;                                 // tabuas do lambri
	constexpr float BAN_LADRILHO = 0.2f, BAN_JUNTA = 0.003f;                 // ladrilho hidraulico 20 x 20
	constexpr float BAN_RAMO_PASSO_H = 0.135f, BAN_RAMO_PASSO_V = 0.125f;      // estampa do papel de parede

	// ---------- porta (parede sul do deposito) ----------
	constexpr float BAN_PORTA_X0 = BanheiroPlanta::PortaX0, BAN_PORTA_X1 = BanheiroPlanta::PortaX1, BAN_PORTA_ALT = BanheiroPlanta::PortaAltura;
	constexpr float BAN_FORRA = 0.02f;                                       // forra (batente) dentro do vao
	constexpr float BAN_FOLHA_L = 0.74f, BAN_FOLHA_ESP = 0.04f;              // folha de freijo
	constexpr float BAN_PORTA_PIVO_X = BAN_PORTA_X1 - 0.025f;                 // dobradica do lado leste, face do lavabo
	constexpr float BAN_PORTA_GIRO = -85.f;                                  // abre para dentro, quase encostada na parede leste

	// ---------- pia (parede oeste) ----------
	constexpr float BAN_PIA_Z0 = -5.42f, BAN_PIA_Z1 = -4.52f, BAN_PIA_PROF = 0.46f;
	constexpr float BAN_PIA_ZC = (BAN_PIA_Z0 + BAN_PIA_Z1) * 0.5f;
	constexpr float BAN_PIA_Y = 0.86f, BAN_PIA_ESP = 0.04f;                  // tampo de freijo
	constexpr float BAN_PRATELEIRA_Y = 0.22f;
	constexpr float BAN_CUBA_X = BAN_FX0 + 0.24f;
	constexpr float BAN_BICA_X = BAN_FX0 + 0.055f, BAN_BICA_Y = 1.13f, BAN_BICA_R = 0.09f;   // torneira alta de latao (pescoco de cisne)
	constexpr float BAN_ESPELHO_Y = 1.62f, BAN_ESPELHO_R = 0.29f, BAN_RATTAN_R = 0.36f;
	constexpr float BAN_ARANDELA_Y = 2.18f;

	// ---------- vaso (parede sul) ----------
	constexpr float BAN_VASO_X = -1.40f;
	constexpr float BAN_TAMPA_CAIXA = 0.801f;                                // topo da tampa da caixa acoplada (acima do piso)
	constexpr float BAN_PAPEL_X = -0.95f, BAN_PAPEL_Y = 0.68f;
	constexpr float BAN_PRAT_VASO_X0 = -1.75f, BAN_PRAT_VASO_X1 = -1.05f, BAN_PRAT_VASO_Y = 1.58f;
	constexpr float BAN_LIXEIRA_X = -0.80f, BAN_LIXEIRA_Z = -5.95f;

	// ---------- parede norte, teto e plantas ----------
	constexpr float BAN_INTERRUPTOR_X = -1.50f, BAN_INTERRUPTOR_Y = 1.10f;
	constexpr float BAN_ARGOLA_X = -1.75f, BAN_ARGOLA_Y = 1.33f, BAN_ARGOLA_R = 0.085f;
	constexpr float BAN_PENDENTE_X = -1.45f, BAN_PENDENTE_Z = -5.2f, BAN_PENDENTE_Y = 2.45f;   // boca da cupula de rattan
	struct FBanPendurada { const TCHAR* Especie; float X; float Z; float AltPote; float Escala; int32 Semente; };
	const FBanPendurada BAN_PENDURADAS[] = {
		{ TEXT("jiboia"), -2.10f, -5.95f, 1.95f, 0.9f, 81 },                 // canto sudoeste, ao lado do vaso
		{ TEXT("hera"), -0.80f, -5.95f, 2.20f, 0.8f, 82 },                   // canto sudeste, em cima da lixeira
	};
	constexpr float BAN_ORQ_X = -2.20f, BAN_ORQ_Z = -4.64f;                  // vasinho de flores de corte na bancada

	/** Materiais do lavabo (criados no ator; no teste de render, falsos). */
	struct FBanMats
	{
		UMaterialInterface* Externa = nullptr;     // pintura de fora (a mesma do deposito)
		UMaterialInterface* Embasamento = nullptr;
		UMaterialInterface* Laje = nullptr;
		UMaterialInterface* Rufo = nullptr;
		UMaterialInterface* Gesso = nullptr;
		UMaterialInterface* Laca = nullptr;        // guarnicoes e forras da porta
		UMaterialInterface* Lambri = nullptr;      // verde-salvia
		UMaterialInterface* Friso = nullptr;       // juntas das tabuas
		UMaterialInterface* Rodape = nullptr;
		UMaterialInterface* Madeira = nullptr;     // freijo: tampo, prateleiras, moldura do lambri
		UMaterialInterface* Papel = nullptr;       // fundo do papel de parede
		UMaterialInterface* FolhaA = nullptr;      // estampa: tres verdes, flor terracota e miolo
		UMaterialInterface* FolhaB = nullptr;
		UMaterialInterface* FolhaC = nullptr;
		UMaterialInterface* FlorPapel = nullptr;
		UMaterialInterface* Miolo = nullptr;
		UMaterialInterface* Rejunte = nullptr;
		UMaterialInterface* Ladrilho = nullptr;    // creme
		UMaterialInterface* LadVerde = nullptr;
		UMaterialInterface* LadTerracota = nullptr;
		UMaterialInterface* Loica = nullptr;
		UMaterialInterface* Ceramica = nullptr;    // cuba esmaltada artesanal
		UMaterialInterface* Barro = nullptr;       // borda da cuba e vasinho
		UMaterialInterface* Latao = nullptr;
		UMaterialInterface* Escuro = nullptr;
		UMaterialInterface* Espelho = nullptr;
		UMaterialInterface* Vime = nullptr;
		UMaterialInterface* VimeEscuro = nullptr;
		UMaterialInterface* Corda = nullptr;       // macrame
		UMaterialInterface* Toalha = nullptr;
		UMaterialInterface* Toalha2 = nullptr;
		UMaterialInterface* PapelHig = nullptr;
		UMaterialInterface* Ambar = nullptr;
		UMaterialInterface* Cristal = nullptr;
		UMaterialInterface* Lixeira = nullptr;
		UMaterialInterface* LedGlobo = nullptr;    // globo leitoso da arandela
		UMaterialInterface* LedLampada = nullptr;  // lampada do pendente
	};

	FVector BanU(float X, float Y, float Z) { return AMundoFlor::U(X, Y, Z); }

	/** Caixa da malha procedural: centro e medidas inteiras em metros Unity. */
	void BanCubo(FBuqueGeo& G, UMaterialInterface* Mat, float CX, float CY, float CZ, float SX, float SY, float SZ)
	{
		G.Caixa(Mat, BanU(CX, CY, CZ), AMundoFlor::UT(SX, SY, SZ) * 50.f);
	}

	/** Caixa girada (metros Unity) em volta do proprio centro. */
	void BanCuboGiro(FBuqueGeo& G, UMaterialInterface* Mat, float CX, float CY, float CZ, float SX, float SY, float SZ, const FRotator& Giro)
	{
		G.Caixa(Mat, BanU(CX, CY, CZ), AMundoFlor::UT(SX, SY, SZ) * 50.f, Giro.Quaternion());
	}

	/** Ponto da superelipse (|x/A|^N + |y/B|^N = 1) no angulo T (0..1 da volta). N diferente na frente (+X) e atras. */
	FVector2D BanSuper(float T, float A, float B, float NFrente, float NTras)
	{
		const float Ang = T * 2.f * UE_PI;
		const float Co = FMath::Cos(Ang), Se = FMath::Sin(Ang);
		const float Ex = 2.f / (Co >= 0.f ? NFrente : NTras);
		return FVector2D(FMath::Sign(Co) * FMath::Pow(FMath::Abs(Co), Ex) * A, FMath::Sign(Se) * FMath::Pow(FMath::Abs(Se), Ex) * B);
	}

	/** Anel de uma casca: centro em X (cm), semi-eixos A (X) e B (Y) e altura Z (cm), no espaco local. */
	struct FBanAnel
	{
		float CX;
		float A;
		float B;
		float Z;
	};

	/** Casca de superelipses empilhadas (banheira, vaso sanitario, toalhas dobradas): "de baixo, por fora, para dentro". */
	void BanCasca(FBuqueGeo& G, UMaterialInterface* Mat, const FTransform& Lugar, const TArray<FBanAnel>& Aneis, float NFrente, float NTras, int32 NU)
	{
		const int32 NV = Aneis.Num() - 1;
		if (NV < 1) return;
		G.Xf = Lugar;
		G.Grade(Mat, NU, NV, [&Aneis, NV, NFrente, NTras](float Su, float Sv)
		{
			const FBanAnel& An = Aneis[FMath::Clamp(FMath::RoundToInt(Sv * NV), 0, NV)];
			const FVector2D Q = BanSuper(Su, An.A, An.B, NFrente, NTras);
			return FVector(An.CX + Q.X, Q.Y, An.Z);
		}, true);
		G.Xf = FTransform::Identity;
	}

	/** Solido de revolucao (perfil em cm: raio, altura) com o eixo Z local em Lugar. */
	void BanTorno(FBuqueGeo& G, UMaterialInterface* Mat, const FTransform& Lugar, const TArray<FVector2D>& Perfil, int32 Lados, float Quebra = 40.f)
	{
		G.Xf = Lugar;
		G.Torno(Mat, Perfil, Lados, Quebra);
		G.Xf = FTransform::Identity;
	}

	/** Lugar com o eixo Z local apontando para Dir (Unreal) em Pos (cm). */
	FTransform BanEixo(const FVector& Pos, const FVector& Dir)
	{
		return FTransform(FRotationMatrix::MakeFromZ(Dir).ToQuat(), Pos);
	}

	/** Disco fino (tampa, canopla, ralo) de raio R (cm) e espessura E (cm), face para Dir. */
	void BanDisco(FBuqueGeo& G, UMaterialInterface* Mat, const FVector& Pos, const FVector& Dir, float R, float E, int32 Lados = 24)
	{
		BanTorno(G, Mat, BanEixo(Pos, Dir), { FVector2D(0.f, 0.f), FVector2D(R, 0.f), FVector2D(R, E), FVector2D(0.f, E) }, Lados);
	}

	void BanTubo(FBuqueGeo& G, UMaterialInterface* Mat, const TArray<FVector>& Pts, float RaioCm, int32 Lados = 12)
	{
		G.Tubo(Mat, Pts, RaioCm, RaioCm, Lados);
	}


	void BanToalhaPendurada(FBuqueGeo& G, UMaterialInterface* Mat, UMaterialInterface* Barra, float X0, float X1, float YV, float ZV, float RaioVarao,
		float QuedaTras, float QuedaFrente, float Lado)
	{
		const float R = RaioVarao + 0.004f;
		auto Caminho = [YV, ZV, R, QuedaTras, QuedaFrente, Lado](float S, float& OZ, float& OY)
		{
			// S: 0 ponta de tras (baixo) -> 0,4 topo de tras -> meia volta no varao -> 0,6 topo da frente -> 1 ponta da frente.
			if (S < 0.4f) { OZ = ZV - Lado * R; OY = FMath::Lerp(YV - QuedaTras, YV, S / 0.4f); return; }
			if (S < 0.6f)
			{
				const float A = UE_PI * (S - 0.4f) / 0.2f;
				OZ = ZV - Lado * R * FMath::Cos(A);
				OY = YV + R * FMath::Sin(A);
				return;
			}
			OZ = ZV + Lado * R;
			OY = FMath::Lerp(YV, YV - QuedaFrente, (S - 0.6f) / 0.4f);
		};
		G.Grade(Mat, 12, 20, [&Caminho, X0, X1, Lado](float Su, float Sv)
		{
			float OZ = 0.f, OY = 0.f;
			Caminho(Sv, OZ, OY);
			const float Ponta = FMath::Max(FMath::Abs(Sv - 0.5f) * 2.f - 0.5f, 0.f);   // ondas so perto das pontas
			const float Onda = 0.006f * FMath::Sin(Su * 6.f * UE_PI) * Ponta * (Sv > 0.5f ? Lado : -Lado);
			return BanU(FMath::Lerp(X0, X1, Su), OY, OZ + Onda);
		});
		G.Grade(Barra, 12, 1, [YV, ZV, R, QuedaFrente, Lado, X0, X1](float Su, float Sv)
		{
			return BanU(FMath::Lerp(X0, X1, Su), YV - QuedaFrente * 0.75f - Sv * 0.035f, ZV + Lado * (R + 0.0015f));
		});
	}

	// ======================= predio: paredes, lambri, papel, piso, forro e porta (M->Caixa: ISM) =======================
	// O kit junta as caixas do mesmo material num grupo so e a colisao do grupo e a da primeira caixa: aqui tudo que
	// encosta nas paredes usa colisao (o padrao), menos o forro e os rufos.

	void BanEstrutura(AMundoFlor* Mundo, const FBanMats& Mt)
	{
		const float H = BAN_ALTURA;
		const float XA = BanheiroPlanta::X0, XB = BanheiroPlanta::X1, ZA = BanheiroPlanta::Z0, ZB = BanheiroPlanta::Z1;
		const float XC = (BAN_XI0 + BAN_XI1) * 0.5f, ZC = (BAN_ZI0 + BAN_ZI1) * 0.5f;
		const float LX = BAN_XI1 - BAN_XI0, LZ = BAN_ZI1 - BAN_ZI0;
		// Contrapiso com a cor do rejunte (os ladrilhos sao da malha procedural, 3 mm acima) e paredes pintadas por fora.
		Mundo->Caixa(XC, (BAN_PISO - 0.006f) * 0.5f, ZC, LX, BAN_PISO - 0.006f, LZ, Mt.Rejunte);
		Mundo->Caixa(XA + BAN_PAREDE * 0.5f, H * 0.5f, (ZA + ZB) * 0.5f, BAN_PAREDE, H, ZB - ZA, Mt.Externa);
		Mundo->Caixa(XB - BAN_PAREDE * 0.5f, H * 0.5f, (ZA + ZB) * 0.5f, BAN_PAREDE, H, ZB - ZA, Mt.Externa);
		Mundo->Caixa(XC, H * 0.5f, ZA + BAN_PAREDE * 0.5f, LX, H, BAN_PAREDE, Mt.Externa);
		// Laje na mesma altura da do deposito (continua a dele a partir do beiral, z -4,45), beiral e rufo; embasamento.
		const float LajeX0 = XA - BAN_BEIRAL, LajeX1 = XB + 0.1f, LajeZ0 = ZA - BAN_BEIRAL, LajeZ1 = ZB - 0.35f;
		Mundo->Caixa((LajeX0 + LajeX1) * 0.5f, H + BAN_LAJE * 0.5f, (LajeZ0 + LajeZ1) * 0.5f, LajeX1 - LajeX0, BAN_LAJE, LajeZ1 - LajeZ0, Mt.Laje);
		Mundo->Caixa((LajeX0 + LajeX1) * 0.5f, H + BAN_LAJE + 0.03f, LajeZ0 + 0.03f, LajeX1 - LajeX0, 0.06f, 0.06f, Mt.Rufo, TEXT(""), false);
		for (float XR : { LajeX0 + 0.03f, LajeX1 - 0.03f })
			Mundo->Caixa(XR, H + BAN_LAJE + 0.03f, (LajeZ0 + LajeZ1) * 0.5f, 0.06f, 0.06f, LajeZ1 - LajeZ0, Mt.Rufo, TEXT(""), false);
		Mundo->Caixa(XA - 0.01f, BAN_EMBASAMENTO * 0.5f, (ZA + ZB) * 0.5f, 0.02f, BAN_EMBASAMENTO, ZB - ZA, Mt.Embasamento, TEXT(""), false);
		Mundo->Caixa(XB + 0.01f, BAN_EMBASAMENTO * 0.5f, (ZA + ZB) * 0.5f, 0.02f, BAN_EMBASAMENTO, ZB - ZA, Mt.Embasamento, TEXT(""), false);
		Mundo->Caixa((XA + XB) * 0.5f, BAN_EMBASAMENTO * 0.5f, ZA - 0.01f, XB - XA + 0.04f, BAN_EMBASAMENTO, 0.02f, Mt.Embasamento, TEXT(""), false);

		// Revestimento: lambri ate 1,15 m, moldura de madeira e papel de parede ate o forro; rodape mais escuro.
		const float YL = BAN_LAMBRI, YT = BAN_LAMBRI + BAN_TESTEIRA;
		auto Parede = [Mundo, &Mt, YL, YT](float CX, float CZ, float SX, float SZ, bool bLambri, float YTopo)
		{
			if (bLambri)
			{
				Mundo->Caixa(CX, (BAN_PISO + YL) * 0.5f, CZ, SX, YL - BAN_PISO, SZ, Mt.Lambri);
				Mundo->Caixa(CX, (YL + YT) * 0.5f, CZ, SX + (SX < 0.05f ? 0.05f : 0.f), YT - YL, SZ + (SZ < 0.05f ? 0.05f : 0.f), Mt.Madeira);
				Mundo->Caixa(CX, BAN_PISO + BAN_RODAPE * 0.5f, CZ, SX + (SX < 0.05f ? 0.024f : 0.f), BAN_RODAPE, SZ + (SZ < 0.05f ? 0.024f : 0.f), Mt.Rodape);
			}
			const float Y0 = bLambri ? YT : BAN_PORTA_ALT;
			Mundo->Caixa(CX, (Y0 + YTopo) * 0.5f, CZ, SX, YTopo - Y0, SZ, Mt.Papel);
		};
		const float ZN = BAN_ZI1 - BAN_REV * 0.5f, ZS = BAN_ZI0 + BAN_REV * 0.5f;
		const float XW = BAN_XI0 + BAN_REV * 0.5f, XE = BAN_XI1 - BAN_REV * 0.5f;
		const float Ate = BAN_FORRO;
		Parede((BAN_FX0 + BAN_PORTA_X0) * 0.5f, ZN, BAN_PORTA_X0 - BAN_FX0, BAN_REV, true, Ate);   // norte (parede do deposito)
		Parede((BAN_PORTA_X0 + BAN_FX1) * 0.5f, ZN, BAN_FX1 - BAN_PORTA_X0, BAN_REV, false, Ate);   // em cima da porta
		Parede((BAN_XI0 + BAN_XI1) * 0.5f, ZS, BAN_XI1 - BAN_XI0, BAN_REV, true, Ate);             // sul
		Parede(XW, (BAN_FZ0 + BAN_FZ1) * 0.5f, BAN_REV, BAN_FZ1 - BAN_FZ0, true, Ate);             // oeste
		Parede(XE, (BAN_FZ0 + BAN_FZ1) * 0.5f, BAN_REV, BAN_FZ1 - BAN_FZ0, true, Ate);             // leste

		// Forro de gesso com moldura (sanca de canto em dois degraus).
		const float FXC = (BAN_FX0 + BAN_FX1) * 0.5f, FZC = (BAN_FZ0 + BAN_FZ1) * 0.5f, FLX = BAN_FX1 - BAN_FX0, FLZ = BAN_FZ1 - BAN_FZ0;
		Mundo->Caixa(FXC, BAN_FORRO + BAN_FORRO_ESP * 0.5f, FZC, FLX, BAN_FORRO_ESP, FLZ, Mt.Gesso, TEXT(""), false);
		for (int32 Degrau = 0; Degrau < 2; Degrau++)
		{
			const float A = Degrau ? 0.035f : 0.07f, P = Degrau ? 0.07f : 0.035f, Y = BAN_FORRO - A * 0.5f;
			Mundo->Caixa(FXC, Y, BAN_FZ1 - P * 0.5f, FLX, A, P, Mt.Gesso, TEXT(""), false);
			Mundo->Caixa(FXC, Y, BAN_FZ0 + P * 0.5f, FLX, A, P, Mt.Gesso, TEXT(""), false);
			Mundo->Caixa(BAN_FX0 + P * 0.5f, Y, FZC, P, A, FLZ, Mt.Gesso, TEXT(""), false);
			Mundo->Caixa(BAN_FX1 - P * 0.5f, Y, FZC, P, A, FLZ, Mt.Gesso, TEXT(""), false);
		}

		// ---- Porta: soleira, forras no vao e guarnicoes laqueadas dos dois lados ----
		const float PX0 = BAN_PORTA_X0, PX1 = BAN_PORTA_X1, PXC = (PX0 + PX1) * 0.5f, PL = PX1 - PX0;
		Mundo->Caixa(PXC, 0.0225f, BAN_ZI1 + 0.1f, PL, 0.045f, 0.21f, Mt.Madeira);
		Mundo->Caixa(PX0 + BAN_FORRA * 0.5f, (0.045f + BAN_PORTA_ALT) * 0.5f, BAN_ZI1 + 0.1f, BAN_FORRA, BAN_PORTA_ALT - 0.045f, 0.2f, Mt.Laca);
		Mundo->Caixa(PX1 - BAN_FORRA * 0.5f, (0.045f + BAN_PORTA_ALT) * 0.5f, BAN_ZI1 + 0.1f, BAN_FORRA, BAN_PORTA_ALT - 0.045f, 0.2f, Mt.Laca);
		Mundo->Caixa(PXC, BAN_PORTA_ALT - BAN_FORRA * 0.5f, BAN_ZI1 + 0.1f, PL, BAN_FORRA, 0.2f, Mt.Laca);
		const float GL = 0.06f, GE = 0.025f;
		Mundo->Caixa(PX0 - GL * 0.5f, (BAN_PISO + BAN_PORTA_ALT + GL) * 0.5f, BAN_FZ1 - GE * 0.5f, GL, BAN_PORTA_ALT + GL - BAN_PISO, GE, Mt.Laca);
		Mundo->Caixa((PX0 - GL + BAN_FX1) * 0.5f, BAN_PORTA_ALT + GL * 0.5f, BAN_FZ1 - GE * 0.5f, BAN_FX1 - PX0 + GL, GL, GE, Mt.Laca);
		// Lado do deposito (a esquerda o painel da camara fria fica a 3 cm: guarnicao estreita) e placa da porta.
		const float ZD = BAN_ZI1 + BAN_PAREDE + 0.01f + GE * 0.5f, GLE = 0.025f;
		Mundo->Caixa(PX0 - GLE * 0.5f, (0.035f + BAN_PORTA_ALT + GL) * 0.5f, ZD, GLE, BAN_PORTA_ALT + GL - 0.035f, GE, Mt.Laca);
		Mundo->Caixa(PX1 + GL * 0.5f, (0.035f + BAN_PORTA_ALT + GL) * 0.5f, ZD, GL, BAN_PORTA_ALT + GL - 0.035f, GE, Mt.Laca);
		Mundo->Caixa((PX0 - GLE + PX1 + GL) * 0.5f, BAN_PORTA_ALT + GL * 0.5f, ZD, PL + GLE + GL, GL, GE, Mt.Laca);
		Mundo->Caixa(PXC, BAN_PORTA_ALT + 0.24f, ZD + 0.005f, 0.42f, 0.11f, 0.012f, Mt.Lambri);
	}

	// ======================= ladrilho hidraulico, frisos do lambri e papel de parede (malha procedural) =======================

	/** Ladrilho hidraulico 20 x 20: quartos de circulo verdes nos cantos (formam circulos com os vizinhos) e flor terracota. */
	void BanLadrilhosGeo(FBuqueGeo& G, const FBanMats& Mt)
	{
		const float Topo = BAN_PISO * 100.f, Esp = 0.6f, Relevo = 0.05f;
		const float Meio = BAN_LADRILHO * 50.f - BAN_JUNTA * 50.f;           // cm
		const float RC = 4.8f;                                              // raio do quarto de circulo (cm)
		for (float X = BAN_XI0 + BAN_LADRILHO * 0.5f; X - BAN_LADRILHO * 0.5f < BAN_XI1; X += BAN_LADRILHO)
			for (float Z = BAN_ZI1 - BAN_LADRILHO * 0.5f; Z + BAN_LADRILHO * 0.5f > BAN_ZI0; Z -= BAN_LADRILHO)
			{
				const FVector C = AMundoFlor::U(X, 0.f, Z);
				G.Caixa(Mt.Ladrilho, FVector(C.X, C.Y, Topo - Esp * 0.5f), FVector(Meio, Meio, Esp * 0.5f));
				for (float SX : { -1.f, 1.f })
					for (float SY : { -1.f, 1.f })
					{
						TArray<FVector2D> Contorno;
						Contorno.Add(FVector2D(0.f, 0.f));
						for (int32 k = 0; k <= 6; k++)
						{
							const float A = 0.5f * UE_PI * k / 6.f;
							Contorno.Add(FVector2D(SX * RC * FMath::Cos(A), SY * RC * FMath::Sin(A)));
						}
						if (SX * SY < 0.f)
						{
							TArray<FVector2D> Inv;
							for (int32 k = Contorno.Num() - 1; k >= 0; k--) Inv.Add(Contorno[k]);
							Contorno = Inv;
						}
						G.Xf = FTransform(FVector(C.X - SX * Meio, C.Y - SY * Meio, 0.f));
						G.Placa(Mt.LadVerde, Contorno, Topo, Topo + Relevo);
					}
				G.Xf = FTransform::Identity;
				const FVector Centro(C.X, C.Y, Topo + Relevo);
				for (int32 k = 0; k < 4; k++)
				{
					const FVector Dir = FRotator(0.f, 90.f * k, 0.f).Vector();
					const FVector Diag = FRotator(0.f, 90.f * k + 45.f, 0.f).Vector();
					G.Petala(Mt.LadTerracota, Centro, Dir, FVector::CrossProduct(FVector::UpVector, Dir), 5.2f, 3.6f, 0.9f, 0.f, 0.f, 3);
					G.Petala(Mt.LadVerde, Centro + Diag * 1.2f, Diag, FVector::CrossProduct(FVector::UpVector, Diag), 4.f, 1.7f, 0.3f, 0.f, 0.f, 3);
				}
				BanDisco(G, Mt.Miolo, Centro + FVector(0.f, 0.f, 0.02f), FVector::UpVector, 1.3f, 0.03f, 12);
			}
	}

	/** Juntas verticais das tabuas do lambri (frisos um pouco mais escuros). */
	void BanFrisosGeo(FBuqueGeo& G, const FBanMats& Mt)
	{
		const float Y0 = BAN_PISO + BAN_RODAPE, Y1 = BAN_LAMBRI, YC = (Y0 + Y1) * 0.5f, A = Y1 - Y0;
		for (float X = BAN_FX0 + BAN_FRISO_PASSO; X < BAN_FX1 - 0.02f; X += BAN_FRISO_PASSO)
		{
			BanCubo(G, Mt.Friso, X, YC, BAN_FZ0 + 0.0005f, 0.004f, A, 0.001f);
			if (X < BAN_PORTA_X0 - 0.08f) BanCubo(G, Mt.Friso, X, YC, BAN_FZ1 - 0.0005f, 0.004f, A, 0.001f);
		}
		for (float Z = BAN_FZ0 + BAN_FRISO_PASSO; Z < BAN_FZ1 - 0.02f; Z += BAN_FRISO_PASSO)
		{
			BanCubo(G, Mt.Friso, BAN_FX0 + 0.0005f, YC, Z, 0.001f, A, 0.004f);
			BanCubo(G, Mt.Friso, BAN_FX1 - 0.0005f, YC, Z, 0.001f, A, 0.004f);
		}
	}

	/** Raminho da estampa: talo, tres pares de folhas e uma na ponta (no plano da parede). */
	void BanRaminho(FBuqueGeo& G, UMaterialInterface* Mat, const FVector& Base, const FVector& Dir, const FVector& Normal, float Comp)
	{
		const FVector Lado = FVector::CrossProduct(Normal, Dir);
		G.Petala(Mat, Base, Dir, Lado, Comp, 0.3f, 0.2f, 0.f, 0.f, 2);
		for (int32 k = 0; k < 3; k++)
		{
			const FVector P = Base + Dir * (Comp * (0.25f + k * 0.25f));
			for (float S : { -1.f, 1.f })
			{
				const FVector D = (Dir * 0.8f + Lado * S).GetSafeNormal();
				G.Petala(Mat, P, D, FVector::CrossProduct(Normal, D), Comp * (0.42f - k * 0.07f), Comp * 0.2f, 0.4f, 0.f, 0.f, 3);
			}
		}
		G.Petala(Mat, Base + Dir * Comp, Dir, Lado, Comp * 0.3f, Comp * 0.16f, 0.4f, 0.f, 0.f, 3);
	}

	/** Papel de parede botanico: raminhos em tres verdes e florzinhas terracota, em grade desencontrada com sorteio fixo. */
	void BanPapelGeo(FBuqueGeo& G, const FBanMats& Mt)
	{
		struct FBanPano { float X, Z, HX, HZ, Largura, NX, NZ; bool bNorte; };
		const FBanPano Panos[] = {
			{ BAN_FX0, BAN_FZ1, 1.f, 0.f, BAN_FX1 - BAN_FX0, 0.f, -1.f, true },
			{ BAN_FX0, BAN_FZ0, 1.f, 0.f, BAN_FX1 - BAN_FX0, 0.f, 1.f, false },
			{ BAN_FX0, BAN_FZ0, 0.f, 1.f, BAN_FZ1 - BAN_FZ0, 1.f, 0.f, false },
			{ BAN_FX1, BAN_FZ0, 0.f, 1.f, BAN_FZ1 - BAN_FZ0, -1.f, 0.f, false } };
		UMaterialInterface* const Verdes[] = { Mt.FolhaA, Mt.FolhaB, Mt.FolhaC };
		FRandomStream R(5150);
		const float V0 = BAN_LAMBRI + BAN_TESTEIRA + 0.12f, V1 = BAN_FORRO - 0.2f;
		for (const FBanPano& Pn : Panos)
		{
			const FVector Hd(Pn.HZ, Pn.HX, 0.f), Nd(Pn.NZ, Pn.NX, 0.f);
			int32 Linha = 0;
			for (float V = V0; V <= V1; V += BAN_RAMO_PASSO_V, Linha++)
				for (float Hh = 0.08f + (Linha % 2) * BAN_RAMO_PASSO_H * 0.5f; Hh < Pn.Largura - 0.08f; Hh += BAN_RAMO_PASSO_H)
				{
					const float HJ = Hh + R.FRandRange(-0.02f, 0.02f), VJ = V + R.FRandRange(-0.02f, 0.02f);
					const float PX = Pn.X + Pn.HX * HJ, PZ = Pn.Z + Pn.HZ * HJ;
					const float Giro = R.FRandRange(0.f, 2.f * UE_PI);
					const float Sorte = R.FRand();
					// Nada atras do espelho redondo e em volta do vao da porta.
					if (Pn.bNorte && PX > BAN_PORTA_X0 - 0.14f && VJ < BAN_PORTA_ALT + 0.2f) continue;
					if (Pn.HZ > 0.5f && Pn.NX > 0.f && FMath::Square(PZ - BAN_PIA_ZC) + FMath::Square(VJ - BAN_ESPELHO_Y) < FMath::Square(BAN_RATTAN_R)) continue;
					const FVector Base = AMundoFlor::U(PX, VJ, PZ) + Nd * 0.15f;
					const FVector Dir = Hd * FMath::Cos(Giro) + FVector::UpVector * FMath::Sin(Giro);
					if (Sorte < 0.14f)
					{
						// Florzinha de cinco petalas com miolo.
						for (int32 p = 0; p < 5; p++)
						{
							const FVector Dp = Hd * FMath::Cos(Giro + p * 1.2566f) + FVector::UpVector * FMath::Sin(Giro + p * 1.2566f);
							G.Petala(Mt.FlorPapel, Base, Dp, FVector::CrossProduct(Nd, Dp), 2.1f, 1.6f, 0.9f, 0.f, 0.f, 3);
						}
						G.Petala(Mt.Miolo, Base + Nd * 0.05f - Dir * 0.5f, Dir, FVector::CrossProduct(Nd, Dir), 1.f, 1.f, 1.f, 0.f, 0.f, 3);
					}
					else BanRaminho(G, Verdes[FMath::Min(2, FMath::FloorToInt(Sorte * 3.f))], Base, Dir, Nd, R.FRandRange(6.5f, 9.f));
				}
		}
	}

	// ======================= pia: bancada de freijo, cuba de ceramica, torneira de latao, espelho de rattan =======================

	void BanPiaGeo(FBuqueGeo& G, const FBanMats& Mt)
	{
		const float XF = BAN_FX0 + BAN_PIA_PROF;                       // frente da bancada
		const float ZC = BAN_PIA_ZC, L = BAN_PIA_Z1 - BAN_PIA_Z0;
		// Tampo e prateleira de baixo de freijo, pes de latao na frente e mao-francesa de latao na parede.
		BanCubo(G, Mt.Madeira, (BAN_FX0 + XF) * 0.5f, BAN_PIA_Y - BAN_PIA_ESP * 0.5f, ZC, BAN_PIA_PROF, BAN_PIA_ESP, L);
		BanCubo(G, Mt.Madeira, (BAN_FX0 + XF - 0.03f) * 0.5f, BAN_PRATELEIRA_Y, ZC, BAN_PIA_PROF - 0.03f, 0.025f, L - 0.06f);
		for (float S : { -1.f, 1.f })
		{
			const float ZP = ZC + S * (L * 0.5f - 0.04f);
			BanTubo(G, Mt.Latao, { BanU(XF - 0.04f, BAN_PISO, ZP), BanU(XF - 0.04f, BAN_PIA_Y - BAN_PIA_ESP, ZP) }, 1.1f, 12);
			BanDisco(G, Mt.Latao, BanU(XF - 0.04f, BAN_PISO, ZP), FVector::UpVector, 1.6f, 0.4f, 12);
			BanTubo(G, Mt.Latao, { BanU(BAN_FX0, BAN_PIA_Y - 0.3f, ZP), BanU(BAN_FX0 + 0.02f, BAN_PIA_Y - 0.3f, ZP), BanU(BAN_FX0 + 0.25f, BAN_PIA_Y - BAN_PIA_ESP - 0.005f, ZP) }, 0.6f, 8);
		}
		// Cuba de apoio de ceramica esmaltada (creme) com a borda cor de barro e ralo de latao.
		const FVector Base = BanU(BAN_CUBA_X, BAN_PIA_Y, ZC);
		BanTorno(G, Mt.Ceramica, FTransform(Base), { FVector2D(0.f, 0.f), FVector2D(7.f, 0.f), FVector2D(8.f, 0.8f), FVector2D(12.5f, 3.f), FVector2D(17.f, 7.5f),
			FVector2D(19.2f, 12.f), FVector2D(19.5f, 13.f), FVector2D(18.6f, 12.4f), FVector2D(16.f, 8.f), FVector2D(11.f, 4.f), FVector2D(4.f, 2.2f), FVector2D(0.f, 2.f) }, 40, 50.f);
		BanTorno(G, Mt.Barro, FTransform(Base + FVector(0.f, 0.f, 12.6f)), { FVector2D(19.35f, 0.f), FVector2D(19.6f, 0.5f), FVector2D(19.2f, 0.95f), FVector2D(18.5f, 0.6f) }, 40, 60.f);
		BanDisco(G, Mt.Latao, Base + FVector(0.f, 0.f, 2.05f), FVector::UpVector, 2.f, 0.25f, 16);
		BanDisco(G, Mt.Escuro, Base + FVector(0.f, 0.f, 2.32f), FVector::UpVector, 1.1f, 0.02f, 12);
		// Torneira de mesa alta de latao: canopla, corpo, pescoco de cisne e arejador (a alavanca e peca do ator).
		const float BX = BAN_BICA_X, BY = BAN_BICA_Y, BR = BAN_BICA_R;
		BanTorno(G, Mt.Latao, FTransform(BanU(BX, BAN_PIA_Y, ZC)), { FVector2D(0.f, 0.f), FVector2D(2.8f, 0.f), FVector2D(2.8f, 0.6f), FVector2D(1.9f, 1.4f),
			FVector2D(1.9f, 16.f), FVector2D(1.4f, 17.f), FVector2D(0.f, 17.f) }, 20);
		TArray<FVector> Cano = { BanU(BX, BAN_PIA_Y + 0.16f, ZC), BanU(BX, BY, ZC) };
		for (int32 k = 1; k <= 12; k++)
		{
			const float A = UE_PI * k / 12.f;
			Cano.Add(BanU(BX + BR - BR * FMath::Cos(A), BY + BR * FMath::Sin(A), ZC));
		}
		Cano.Add(BanU(BX + 2.f * BR, BY - 0.035f, ZC));
		BanTubo(G, Mt.Latao, Cano, 1.05f, 14);
		BanTorno(G, Mt.Latao, FTransform(BanU(BX + 2.f * BR, BY - 0.045f, ZC)), { FVector2D(0.f, 0.f), FVector2D(1.2f, 0.f), FVector2D(1.2f, 1.f), FVector2D(0.f, 1.f) }, 14);
		BanDisco(G, Mt.Escuro, BanU(BX + 2.f * BR, BY - 0.0455f, ZC), -FVector::UpVector, 0.85f, 0.02f, 10);

		// Espelho redondo com moldura de rattan (duas voltas de trama, uma mais escura), afastado 2 cm da parede.
		const FVector Fora(0.f, 1.f, 0.f);                                       // +x da Unity: para dentro do lavabo
		const FVector CE = BanU(BAN_FX0, BAN_ESPELHO_Y, ZC);
		BanDisco(G, Mt.Escuro, CE, Fora, BAN_ESPELHO_R * 100.f - 1.f, 2.f, 40);
		BanDisco(G, Mt.Espelho, CE + Fora * 2.f, Fora, BAN_ESPELHO_R * 100.f + 0.5f, 0.4f, 48);
		const float R0 = BAN_ESPELHO_R * 100.f, R1 = BAN_RATTAN_R * 100.f, RM = (R0 + R1) * 0.5f;
		BanTorno(G, Mt.Vime, BanEixo(CE, Fora), { FVector2D(R0 - 0.5f, 1.5f), FVector2D(RM, 0.5f), FVector2D(RM, 4.f), FVector2D(R0 - 0.5f, 3.6f), FVector2D(R0 - 0.5f, 1.5f) }, 64, 30.f);
		BanTorno(G, Mt.VimeEscuro, BanEixo(CE, Fora), { FVector2D(RM, 0.5f), FVector2D(R1, 0.5f), FVector2D(R1 + 0.4f, 2.f), FVector2D(R1, 3.4f), FVector2D(RM, 4.f), FVector2D(RM, 0.5f) }, 64, 30.f);
		// Amarrações da trama (pontinhos em volta).
		for (int32 k = 0; k < 36; k++)
		{
			const float A = 2.f * UE_PI * k / 36.f;
			const FVector P = CE + Fora * 4.1f + FVector(FMath::Cos(A) * RM, 0.f, FMath::Sin(A) * RM);
			G.Elipsoide(Mt.VimeEscuro, P, FQuat::Identity, FVector(0.9f, 0.4f, 0.9f), 6, 3);
		}

		// Arandela de latao em cima do espelho: espelho de parede, braco e globo leitoso (aceso).
		const FVector Pa = BanU(BAN_FX0, BAN_ARANDELA_Y, ZC);
		BanDisco(G, Mt.Latao, Pa - FVector(0.f, 0.f, 4.f), Fora, 3.5f, 1.2f, 24);
		BanTubo(G, Mt.Latao, { Pa - FVector(0.f, -1.f, 4.f), Pa + Fora * 8.f - FVector(0.f, 0.f, 4.f), Pa + Fora * 14.f - FVector(0.f, 0.f, 1.5f), Pa + Fora * 15.f }, 0.7f, 10);
		BanTorno(G, Mt.Latao, FTransform(Pa + Fora * 15.f), { FVector2D(0.f, 0.f), FVector2D(3.2f, 0.f), FVector2D(3.4f, 1.5f), FVector2D(2.6f, 1.8f) }, 24);
		G.Elipsoide(Mt.LedGlobo, Pa + Fora * 15.f + FVector(0.f, 0.f, 7.2f), FQuat::Identity, FVector(6.5f), 18, 12);

		// Em cima da bancada: sabonete liquido (vidro ambar, valvula de latao), difusor de varetas e toalhinhas na prateleira.
		const FVector Sab = BanU(BAN_FX0 + 0.12f, BAN_PIA_Y, BAN_PIA_Z0 + 0.1f);
		BanTorno(G, Mt.Ambar, FTransform(Sab), { FVector2D(0.f, 0.f), FVector2D(3.3f, 0.f), FVector2D(3.4f, 0.6f), FVector2D(3.4f, 11.f), FVector2D(1.4f, 13.f),
			FVector2D(1.4f, 14.f), FVector2D(0.f, 14.f) }, 24);
		BanTorno(G, Mt.Latao, FTransform(Sab + FVector(0.f, 0.f, 14.f)), { FVector2D(0.f, 0.f), FVector2D(1.5f, 0.f), FVector2D(1.5f, 1.2f), FVector2D(0.6f, 1.2f),
			FVector2D(0.6f, 3.f), FVector2D(1.3f, 3.f), FVector2D(1.3f, 4.2f), FVector2D(0.f, 4.2f) }, 14);
		BanTubo(G, Mt.Latao, { Sab + FVector(0.f, 0.f, 17.6f), Sab + FVector(0.f, 4.f, 17.6f), Sab + FVector(0.f, 4.6f, 17.f) }, 0.4f, 8);
		const FVector Dif = BanU(BAN_FX0 + 0.08f, BAN_PIA_Y, BAN_PIA_Z0 + 0.2f);
		BanTorno(G, Mt.Cristal, FTransform(Dif), { FVector2D(0.f, 0.f), FVector2D(3.f, 0.f), FVector2D(3.2f, 0.6f), FVector2D(3.2f, 6.5f), FVector2D(1.1f, 7.8f),
			FVector2D(1.f, 9.f), FVector2D(0.f, 9.f) }, 20);
		BanTorno(G, Mt.Ambar, FTransform(Dif + FVector(0.f, 0.f, 0.3f)), { FVector2D(0.f, 0.f), FVector2D(2.9f, 0.f), FVector2D(2.9f, 3.6f), FVector2D(0.f, 3.6f) }, 16);
		for (int32 k = 0; k < 6; k++)
		{
			const float A = k * 2.f * UE_PI / 6.f;
			BanTubo(G, Mt.Madeira, { Dif + FVector(0.f, 0.f, 3.f), Dif + FVector(0.f, 0.f, 9.f), Dif + FVector(FMath::Cos(A) * 5.5f, FMath::Sin(A) * 5.5f, 25.f + (k % 3) * 1.5f) }, 0.16f, 5);
		}
		for (int32 k = 0; k < 2; k++)
		{
			const FVector C = BanU(BAN_FX0 + 0.06f + k * 0.075f, BAN_PRATELEIRA_Y + 0.0125f + 0.036f, ZC - 0.22f);
			BanTorno(G, k ? Mt.Toalha2 : Mt.Toalha, BanEixo(C - FVector(0.f, 11.f, 0.f), FVector(0.f, 1.f, 0.f)), { FVector2D(0.f, 0.f), FVector2D(3.f, 0.f),
				FVector2D(3.6f, 0.6f), FVector2D(3.6f, 21.4f), FVector2D(3.f, 22.f), FVector2D(0.f, 22.f) }, 18);
		}
		// Cesto de vime na prateleira (papel de reserva).
		const FVector Ce = BanU(BAN_FX0 + 0.2f, BAN_PRATELEIRA_Y + 0.0125f, ZC + 0.16f);
		for (int32 k = 0; k < 6; k++)
			BanTorno(G, k % 2 ? Mt.VimeEscuro : Mt.Vime, FTransform(Ce + FVector(0.f, 0.f, k * 2.6f)), { FVector2D(10.f + k * 0.3f, 0.f), FVector2D(10.3f + k * 0.3f, 2.6f) }, 32);
		BanDisco(G, Mt.Vime, Ce, FVector::UpVector, 10.f, 0.4f, 32);
		for (int32 k = 0; k < 2; k++)
			BanTorno(G, Mt.PapelHig, FTransform(Ce + FVector(k ? 3.f : -3.f, k ? 2.f : -1.5f, 0.4f + k * 5.f)), { FVector2D(2.f, 0.f), FVector2D(5.3f, 0.f), FVector2D(5.6f, 0.4f),
				FVector2D(5.6f, 9.6f), FVector2D(5.3f, 10.f), FVector2D(2.f, 10.f), FVector2D(2.f, 0.f) }, 20, 30.f);
	}

	// ======================= vaso com caixa acoplada, porta-papel, prateleira, lixeira e argola =======================

	void BanVasoGeo(FBuqueGeo& G, const FBanMats& Mt)
	{
		// Espaco local: origem na face da parede sul, no piso; +X sai da parede (Unity +z), Z para cima (cm).
		const FTransform Lugar(FRotator::ZeroRotator, BanU(BAN_VASO_X, BAN_PISO, BAN_FZ0));
		// Bacia: pe estreito, bojo, borda e o fundo de dentro (a tampa fica fechada).
		BanCasca(G, Mt.Loica, Lugar, {
			{ 31.f, 12.5f, 10.5f, 0.f }, { 31.5f, 13.f, 11.f, 6.f }, { 32.5f, 14.5f, 12.5f, 18.f }, { 35.f, 19.f, 15.5f, 30.f }, { 37.5f, 22.5f, 17.5f, 37.f },
			{ 39.f, 23.5f, 18.2f, 40.5f }, { 39.5f, 23.f, 17.8f, 41.5f }, { 40.5f, 20.f, 15.f, 41.6f }, { 41.f, 18.f, 13.f, 39.f }, { 41.f, 14.f, 9.5f, 31.f },
			{ 39.f, 7.f, 5.f, 22.f }, { 38.f, 0.5f, 0.5f, 20.f } }, 2.2f, 2.6f, 48);
		// Assento e tampa fechada.
		BanCasca(G, Mt.Loica, Lugar, {
			{ 41.f, 21.2f, 17.4f, 41.7f }, { 41.f, 21.6f, 17.8f, 42.5f }, { 41.f, 21.2f, 17.4f, 43.2f }, { 42.5f, 15.f, 11.5f, 43.2f }, { 42.5f, 14.5f, 11.f, 42.4f },
			{ 42.5f, 15.f, 11.5f, 41.7f }, { 41.f, 21.2f, 17.4f, 41.7f } }, 2.2f, 2.6f, 48);
		BanCasca(G, Mt.Loica, Lugar, {
			{ 41.f, 0.3f, 0.3f, 43.4f }, { 41.f, 21.f, 17.2f, 43.4f }, { 41.f, 21.5f, 17.6f, 44.1f }, { 41.f, 21.f, 17.2f, 45.f }, { 41.f, 14.f, 11.f, 45.5f },
			{ 41.f, 0.3f, 0.3f, 45.6f } }, 2.2f, 2.6f, 48);
		// Caixa acoplada (caixote de cantos arredondados) com tampa um pouco maior; o botao e peca do ator.
		BanCasca(G, Mt.Loica, Lugar, {
			{ 10.f, 7.5f, 17.5f, 41.5f }, { 10.f, 9.f, 19.5f, 44.f }, { 10.f, 9.f, 19.5f, 76.f }, { 10.f, 8.3f, 18.8f, 77.6f }, { 10.f, 0.5f, 0.5f, 77.8f } }, 7.f, 7.f, 40);
		BanCasca(G, Mt.Loica, Lugar, {
			{ 10.f, 0.5f, 0.5f, 77.9f }, { 10.f, 9.4f, 20.f, 77.9f }, { 10.f, 9.8f, 20.4f, 78.8f }, { 10.f, 9.4f, 20.f, BAN_TAMPA_CAIXA * 100.f },
			{ 10.f, 0.5f, 0.5f, BAN_TAMPA_CAIXA * 100.f + 0.1f } }, 7.f, 7.f, 40);
		BanDisco(G, Mt.Latao, Lugar.TransformPosition(FVector(10.f, 0.f, BAN_TAMPA_CAIXA * 100.f)), FVector::UpVector, 3.4f, 0.15f, 24);
		// Registro de parede e engate flexivel de latao ate a caixa.
		const FVector Reg = Lugar.TransformPosition(FVector(0.f, -15.f, 18.f));
		BanDisco(G, Mt.Latao, Reg, FVector(1.f, 0.f, 0.f), 2.6f, 0.6f, 16);
		BanTubo(G, Mt.Latao, { Reg + FVector(0.5f, 0.f, 0.f), Reg + FVector(4.f, 0.f, 0.f), Reg + FVector(5.f, 0.f, 4.f), Lugar.TransformPosition(FVector(8.f, -14.f, 41.f)) }, 0.6f, 8);
		BanTubo(G, Mt.Latao, { Reg + FVector(4.f, 0.f, 0.f), Reg + FVector(4.f, 0.f, 3.f) }, 0.9f, 8);

		// Porta-papel de latao na parede sul (a direita do vaso).
		const FVector Parede = BanU(BAN_PAPEL_X, BAN_PAPEL_Y, BAN_FZ0);
		const FVector Fora(1.f, 0.f, 0.f);
		BanDisco(G, Mt.Latao, Parede, Fora, 3.f, 1.f, 24);
		BanTubo(G, Mt.Latao, { Parede + Fora * 0.5f, Parede + Fora * 14.f }, 0.65f, 12);
		BanTorno(G, Mt.Latao, BanEixo(Parede + Fora * 14.f, Fora), { FVector2D(0.f, 0.f), FVector2D(0.9f, 0.f), FVector2D(0.9f, 1.2f), FVector2D(0.f, 1.4f) }, 12);
		BanTorno(G, Mt.PapelHig, BanEixo(Parede + Fora * 2.5f, Fora), { FVector2D(2.f, 0.f), FVector2D(5.3f, 0.f), FVector2D(5.6f, 0.4f), FVector2D(5.6f, 9.6f),
			FVector2D(5.3f, 10.f), FVector2D(2.f, 10.f), FVector2D(2.f, 0.f) }, 24, 30.f);
		BanCubo(G, Mt.PapelHig, BAN_PAPEL_X + 0.0565f, BAN_PAPEL_Y - 0.06f, BAN_FZ0 + 0.075f, 0.0015f, 0.12f, 0.098f);

		// Prateleira de freijo em cima do vaso (as plantinhas sao do Enfeitar) com mao-francesa de latao e uma vela.
		const float PZ = BAN_FZ0 + 0.08f, PXC = (BAN_PRAT_VASO_X0 + BAN_PRAT_VASO_X1) * 0.5f;
		BanCubo(G, Mt.Madeira, PXC, BAN_PRAT_VASO_Y - 0.0125f, PZ, BAN_PRAT_VASO_X1 - BAN_PRAT_VASO_X0, 0.025f, 0.16f);
		for (float XM : { BAN_PRAT_VASO_X0 + 0.08f, BAN_PRAT_VASO_X1 - 0.08f })
			BanTubo(G, Mt.Latao, { BanU(XM, BAN_PRAT_VASO_Y - 0.16f, BAN_FZ0), BanU(XM, BAN_PRAT_VASO_Y - 0.03f, BAN_FZ0 + 0.13f), BanU(XM, BAN_PRAT_VASO_Y - 0.025f, BAN_FZ0 + 0.13f) }, 0.5f, 8);
		const FVector Vela = BanU(PXC, BAN_PRAT_VASO_Y, PZ);
		BanTorno(G, Mt.Barro, FTransform(Vela), { FVector2D(0.f, 0.f), FVector2D(3.6f, 0.f), FVector2D(3.8f, 0.5f), FVector2D(3.8f, 7.f), FVector2D(3.4f, 7.f),
			FVector2D(3.4f, 0.8f), FVector2D(0.f, 0.8f) }, 24, 50.f);
		BanTorno(G, Mt.PapelHig, FTransform(Vela + FVector(0.f, 0.f, 0.8f)), { FVector2D(0.f, 0.f), FVector2D(3.35f, 0.f), FVector2D(3.35f, 5.f), FVector2D(0.f, 4.8f) }, 24);
		BanTubo(G, Mt.Escuro, { Vela + FVector(0.f, 0.f, 5.6f), Vela + FVector(0.f, 0.f, 6.5f) }, 0.12f, 5);

		// Lixeira de pedal creme com tampa de latao.
		const FVector Lx = BanU(BAN_LIXEIRA_X, BAN_PISO, BAN_LIXEIRA_Z);
		BanTorno(G, Mt.Escuro, FTransform(Lx), { FVector2D(0.f, 0.f), FVector2D(11.6f, 0.f), FVector2D(11.8f, 2.f), FVector2D(0.f, 2.f) }, 32);
		BanTorno(G, Mt.Lixeira, FTransform(Lx), { FVector2D(11.2f, 2.f), FVector2D(11.6f, 26.8f), FVector2D(11.8f, 27.2f) }, 40);
		BanTorno(G, Mt.Latao, FTransform(Lx + FVector(0.f, 0.f, 27.2f)), { FVector2D(11.9f, 0.f), FVector2D(12.f, 0.8f), FVector2D(10.f, 2.2f), FVector2D(5.f, 3.f),
			FVector2D(0.f, 3.2f) }, 40);
		BanCuboGiro(G, Mt.Latao, BAN_LIXEIRA_X - 0.13f, BAN_PISO + 0.02f, BAN_LIXEIRA_Z, 0.05f, 0.01f, 0.07f, FRotator(-8.f, 0.f, 0.f));

		// Argola de latao na parede norte (entre a pia e a porta) com a toalha de rosto.
		const FVector Fixa = BanU(BAN_ARGOLA_X, BAN_ARGOLA_Y + BAN_ARGOLA_R + 0.02f, BAN_FZ1);
		const FVector ParaDentro(-1.f, 0.f, 0.f);
		BanDisco(G, Mt.Latao, Fixa, ParaDentro, 2.5f, 1.f, 20);
		BanTubo(G, Mt.Latao, { Fixa + ParaDentro * 1.f, Fixa + ParaDentro * 5.f, Fixa + ParaDentro * 5.f - FVector(0.f, 0.f, 2.f) }, 0.6f, 8);
		BanTorno(G, Mt.Latao, BanEixo(BanU(BAN_ARGOLA_X, BAN_ARGOLA_Y, BAN_FZ1 - 0.05f), FVector(0.f, 1.f, 0.f)), { FVector2D(BAN_ARGOLA_R * 100.f - 0.5f, -0.5f),
			FVector2D(BAN_ARGOLA_R * 100.f + 0.5f, -0.5f), FVector2D(BAN_ARGOLA_R * 100.f + 0.5f, 0.5f), FVector2D(BAN_ARGOLA_R * 100.f - 0.5f, 0.5f),
			FVector2D(BAN_ARGOLA_R * 100.f - 0.5f, -0.5f) }, 40, 30.f);
		BanToalhaPendurada(G, Mt.Toalha, Mt.Toalha2, BAN_ARGOLA_X - 0.11f, BAN_ARGOLA_X + 0.11f, BAN_ARGOLA_Y - BAN_ARGOLA_R, BAN_FZ1 - 0.05f, 0.005f, 0.28f, 0.34f, -1.f);
	}

	// ======================= teto, plantas penduradas, interruptor, ventilacao e flores =======================

	void BanDetalhesGeo(FBuqueGeo& G, const FBanMats& Mt)
	{
		// Pendente de rattan: canopla, fio, cupula em faixas de trama clara e escura e a lampada aparecendo por baixo.
		const FVector Teto = BanU(BAN_PENDENTE_X, BAN_FORRO, BAN_PENDENTE_Z);
		const FVector Boca = BanU(BAN_PENDENTE_X, BAN_PENDENTE_Y, BAN_PENDENTE_Z);
		BanDisco(G, Mt.Latao, Teto, -FVector::UpVector, 5.f, 1.6f, 24);
		BanTubo(G, Mt.Escuro, { Teto, Boca + FVector(0.f, 0.f, 19.f) }, 0.35f, 6);
		BanTorno(G, Mt.Latao, FTransform(Boca + FVector(0.f, 0.f, 12.f)), { FVector2D(0.f, 0.f), FVector2D(2.f, 0.f), FVector2D(2.f, 7.f), FVector2D(0.f, 7.f) }, 16);
		const int32 Faixas = 7;
		for (int32 k = 0; k < Faixas; k++)
		{
			// Cupula: raio 21 cm na boca, fechando ate 5 cm em cima (perfil de sino).
			auto Raio = [](float T) { return 5.f + 16.f * FMath::Sqrt(1.f - T); };
			const float T0 = static_cast<float>(k) / Faixas, T1 = static_cast<float>(k + 1) / Faixas;
			BanTorno(G, k % 2 ? Mt.VimeEscuro : Mt.Vime, FTransform(Boca), { FVector2D(Raio(T0), T0 * 18.f), FVector2D(Raio(T1), T1 * 18.f) }, 40);
		}
		G.Elipsoide(Mt.LedLampada, Boca + FVector(0.f, 0.f, 7.f), FQuat::Identity, FVector(4.f, 4.f, 5.f), 14, 10);

		// Macrame das plantas penduradas: gancho no forro, argola e tres cordas ate a boca do vaso (vaso e planta: Enfeitar).
		for (const FBanPendurada& Pd : BAN_PENDURADAS)
		{
			const FVector Gancho = BanU(Pd.X, BAN_FORRO, Pd.Z), Argola = BanU(Pd.X, Pd.AltPote + 0.75f, Pd.Z);
			BanDisco(G, Mt.Latao, Gancho, -FVector::UpVector, 1.5f, 0.6f, 12);
			BanTubo(G, Mt.Corda, { Gancho, Argola }, 0.4f, 6);
			G.Elipsoide(Mt.Latao, Argola, FQuat::Identity, FVector(1.8f), 10, 6);
			const float Raio = 13.f * Pd.Escala;
			for (int32 k = 0; k < 3; k++)
			{
				const float A = 2.f * UE_PI * k / 3.f + 0.4f;
				const FVector Pe = BanU(Pd.X, Pd.AltPote + 0.18f * Pd.Escala, Pd.Z) + FVector(FMath::Cos(A) * Raio, FMath::Sin(A) * Raio, 0.f);
				BanTubo(G, Mt.Corda, { Argola, (Argola + Pe) * 0.5f + FVector(0.f, 0.f, -2.f), Pe }, 0.3f, 5);
				G.Elipsoide(Mt.Corda, FMath::Lerp(Argola, Pe, 0.55f), FQuat::Identity, FVector(0.9f), 6, 4);
			}
		}

		// Interruptor (placa creme; a tecla de latao e peca do ator).
		BanCubo(G, Mt.Papel, BAN_INTERRUPTOR_X, BAN_INTERRUPTOR_Y, BAN_FZ1 - 0.004f, 0.08f, 0.12f, 0.008f);
		// Grelha de ventilacao no alto da parede sul (por dentro e por fora).
		for (float Z : { BAN_FZ0 + 0.004f, BanheiroPlanta::Z0 - 0.01f })
		{
			BanCubo(G, Mt.Latao, -0.85f, 2.75f, Z, 0.2f, 0.12f, 0.008f);
			for (int32 k = 0; k < 4; k++)
				BanCubo(G, Mt.Escuro, -0.85f, 2.71f + k * 0.027f, Z + (Z > -6.4f ? 0.0045f : -0.0045f), 0.17f, 0.006f, 0.002f);
		}

		// Vasinho de barro com flores de corte (hastes realistas) na bancada.
		const FVector Fundo = BanU(BAN_ORQ_X, BAN_PIA_Y, BAN_ORQ_Z);
		BanTorno(G, Mt.Barro, FTransform(Fundo), { FVector2D(0.f, 0.f), FVector2D(3.f, 0.f), FVector2D(4.4f, 3.f), FVector2D(4.6f, 6.f), FVector2D(3.4f, 9.5f),
			FVector2D(1.8f, 11.5f), FVector2D(2.2f, 12.3f), FVector2D(1.5f, 12.3f), FVector2D(1.3f, 11.f), FVector2D(0.f, 11.f) }, 24, 40.f);
		// Furo do gargalo (raio 1,3 cm ate a boca): as hastes saem por ele, nao pela parede de barro.
		HastesCorte::FRecipienteHaste Gargalo;
		Gargalo.Centro = Fundo;
		Gargalo.RaioFundo = Gargalo.RaioBoca = BAN_VASINHO_FURO;
		Gargalo.Altura = BAN_VASINHO_ALT;
		TArray<HastesCorte::FHastePosta> Postas;
		if (HastesCorte::Leque(TEXT("alstroemeria"), Fundo + FVector(0.f, 0.f, 2.f), 30.f, 1.4f, 3, 91, 18.f, 0.2f, Postas, &Gargalo))
			for (const HastesCorte::FHastePosta& Pp : Postas) G.Instancia(Pp.Malha, Pp.Xf);
		Postas.Reset();
		if (HastesCorte::Leque(TEXT("gipsofila"), Fundo + FVector(0.f, 0.f, 2.f), 26.f, 1.4f, 2, 92, 24.f, 0.f, Postas, &Gargalo))
			for (const HastesCorte::FHastePosta& Pp : Postas) G.Instancia(Pp.Malha, Pp.Xf);
	}

	/** Tudo o que e da malha procedural do lavabo. */
	void BanheiroGeo(FBuqueGeo& G, const FBanMats& Mt)
	{
		BanLadrilhosGeo(G, Mt);
		BanFrisosGeo(G, Mt);
		BanPapelGeo(G, Mt);
		BanPiaGeo(G, Mt);
		BanVasoGeo(G, Mt);
		BanDetalhesGeo(G, Mt);
	}
}
// <<< BANHEIRO_GEO

namespace
{
	// ---------- interacoes ----------
	enum EBanAlvo : int32 { BAN_ALVO_LUZ, BAN_ALVO_DESCARGA, BAN_ALVO_TORNEIRA };
	constexpr float BAN_ALAVANCA_GIRO = 25.f;        // graus que a alavanca da torneira sobe aberta
	constexpr float BAN_TECLA_GIRO = 7.f;            // graus da tecla do interruptor
	constexpr float BAN_BOTAO_CURSO = 0.35f;         // cm que o botao da descarga afunda
	constexpr float BAN_BOTAO_TEMPO = 0.35f;         // s afundado
	constexpr float BAN_DESCARGA_SOM = 3.f;          // s de agua correndo (quando falta o som "descarga")
	constexpr float BAN_JATO_DIAM = 0.7f;            // cm: filete da torneira
	constexpr float BAN_JATO_ONDA = 0.12f;           // variacao do filete (tremor da agua)

	// ---------- luzes (2700 K; o pendente faz sombra, a arandela nao e tem raio curto) ----------
	constexpr float BAN_LUZ_K = 2700.f;
	constexpr float BAN_LUZ_TETO_CD = 55.f, BAN_LUZ_TETO_RAIO = 330.f;
	constexpr float BAN_LUZ_ARANDELA_CD = 11.f, BAN_LUZ_ARANDELA_RAIO = 110.f;
	constexpr float BAN_LED_GLOBO = 6.f, BAN_LED_LAMPADA = 25.f;

	// ---------- sons ----------
	constexpr float BAN_SOM_TORNEIRA = 0.3f, BAN_SOM_ALCANCE = 1000.f, BAN_SOM_DESCARGA = 0.8f;
}

ABanheiro::ABanheiro()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // so anda com agua correndo (AtualizarTick)
	USceneComponent* RaizBan = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	RaizBan->SetMobility(EComponentMobility::Static);
	RootComponent = RaizBan;
	PartesBan = CreateDefaultSubobject<UPartesMoveis>(TEXT("Partes"));
}

FVector ABanheiro::PontoPorta() const
{
	return AMundoFlor::U((BAN_PORTA_X0 + BAN_PORTA_X1) * 0.5f, BAN_PISO, BAN_ZI1 + BAN_PAREDE + 0.6f);
}

FVector ABanheiro::CentroPiso() const
{
	return AMundoFlor::U((BAN_XI0 + BAN_XI1) * 0.5f, BAN_PISO, (BAN_ZI0 + BAN_ZI1) * 0.5f);
}

// ======================= montagem =======================

void ABanheiro::Montar(AMundoFlor* Mundo)
{
	M = Mundo;
	if (!M) return;
	FBanMats Mt;
	Mt.Externa = M->Cor(TEXT("#f8f0e2"), 0.9f);
	Mt.Embasamento = M->Cor(TEXT("#b9b3a8"), 0.9f);
	Mt.Laje = M->Cor(TEXT("#cfc9bf"), 0.9f);
	Mt.Rufo = M->Cor(TEXT("#fffaf0"), 0.8f);
	Mt.Gesso = M->Cor(TEXT("#f6f3ec"), 0.9f);
	Mt.Laca = M->Cor(TEXT("#f3efe6"), 0.4f);
	Mt.Lambri = M->Cor(TEXT("#8fa58a"), 0.6f);
	Mt.Friso = M->Cor(TEXT("#74896f"), 0.7f);
	Mt.Rodape = M->Cor(TEXT("#6c8167"), 0.55f);
	Mt.Madeira = M->Cor(TEXT("#9a6a3e"), 0.5f);
	Mt.Papel = M->Cor(TEXT("#efe7d3"), 0.85f);
	Mt.FolhaA = M->Cor(TEXT("#3f6b4f"), 0.8f);
	Mt.FolhaB = M->Cor(TEXT("#5f8763"), 0.8f);
	Mt.FolhaC = M->Cor(TEXT("#8aa682"), 0.8f);
	Mt.FlorPapel = M->Cor(TEXT("#c97b5d"), 0.8f);
	Mt.Miolo = M->Cor(TEXT("#d9a441"), 0.7f);
	Mt.Rejunte = M->Cor(TEXT("#c9bda6"), 0.9f);
	Mt.Ladrilho = M->Cor(TEXT("#eee4cf"), 0.45f);
	Mt.LadVerde = M->Cor(TEXT("#88a281"), 0.45f);
	Mt.LadTerracota = M->Cor(TEXT("#b8644a"), 0.45f);
	Mt.Loica = M->Cor(TEXT("#f7f7f4"), 0.08f);
	Mt.Ceramica = M->Cor(TEXT("#e7ddc9"), 0.3f);
	Mt.Barro = M->Cor(TEXT("#a5603f"), 0.6f);
	Mt.Latao = M->Cor(TEXT("#b8893f"), 0.35f, 1.f);
	Mt.Escuro = M->Cor(TEXT("#141210"), 0.8f);
	Mt.Espelho = M->Cor(TEXT("#e9eef0"), 0.03f, 1.f);
	Mt.Vime = M->Cor(TEXT("#c49a62"), 0.8f);
	Mt.VimeEscuro = M->Cor(TEXT("#9c7444"), 0.85f);
	Mt.Corda = M->Cor(TEXT("#e9dcc3"), 0.95f);
	Mt.Toalha = M->Cor(TEXT("#ece5d8"), 1.f);
	Mt.Toalha2 = M->Cor(TEXT("#9aa88f"), 1.f);
	Mt.PapelHig = M->Cor(TEXT("#f8f6f0"), 0.95f);
	Mt.Ambar = M->Cor(TEXT("#7a4a1e"), 0.15f);
	Mt.Cristal = M->Filme(TEXT("#e8f3f1"), 0.3f);
	Mt.Lixeira = M->Cor(TEXT("#e4dbc6"), 0.4f, 0.3f);
	Mt.LedGlobo = Led(TEXT("#fff0d6"), BAN_LED_GLOBO);
	Mt.LedLampada = Led(TEXT("#ffe2b0"), BAN_LED_LAMPADA);

	BanEstrutura(M, Mt);
	FBuqueGeo G;
	BanheiroGeo(G, Mt);
	MalhaBan = NewObject<UProceduralMeshComponent>(this);
	MalhaBan->SetupAttachment(RootComponent);
	MalhaBan->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MalhaBan->SetCastShadow(true);
	MalhaBan->RegisterComponent();
	G.Aplicar(MalhaBan);

	Porta();
	Interativos();
	Iluminacao();
	Plantas();
	Colisoes();
	Placas();
}

UMaterialInterface* ABanheiro::Led(const TCHAR* CorHex, float Forca)
{
	// Instancia propria (nao a do cache do kit): o interruptor apaga mudando a Forca.
	UMaterialInterface* Pai = M->MaterialBase(3);
	if (!Pai) Pai = M->MaterialBase(0);
	UMaterialInstanceDynamic* D = Pai ? UMaterialInstanceDynamic::Create(Pai, this) : nullptr;
	if (!D) return M->Emissivo(CorHex, Forca);
	const FLinearColor C = AMundoFlor::HexCor(CorHex);
	D->SetVectorParameterValue(TEXT("Cor"), C);
	D->SetVectorParameterValue(TEXT("Color"), C);
	D->SetScalarParameterValue(TEXT("Forca"), Forca);
	Leds.Add(D);
	LedsForca.Add(Forca);
	return D;
}

UMaterialInterface* ABanheiro::Agua(const TCHAR* Nome, const TCHAR* CorHex, float Opacidade)
{
	// Material da etapa da agua (etapa_agua.py) se existir; senao o filme translucido do kit.
	UMaterialInterface* Pai = M->MaterialPorNome(Nome);
	if (!Pai) Pai = M->MaterialBase(2);
	if (!Pai) return M->Filme(CorHex, Opacidade);
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Pai, this);
	if (!D) return M->Filme(CorHex, Opacidade);
	const FLinearColor C = AMundoFlor::HexCor(CorHex);
	D->SetVectorParameterValue(TEXT("Cor"), C);
	D->SetVectorParameterValue(TEXT("Color"), C);
	D->SetScalarParameterValue(TEXT("Opacidade"), Opacidade);
	MatsProprios.Add(D);
	return D;
}

UStaticMeshComponent* ABanheiro::Peca(USceneComponent* Pai, int32 Forma, const FVector& PosCm, const FRotator& Giro, const FVector& Escala, UMaterialInterface* Mat)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(Pai ? Pai : GetRootComponent());
	C->SetStaticMesh(M->MalhaBasica(Forma));
	C->SetRelativeLocationAndRotation(PosCm, Giro);
	C->SetRelativeScale3D(Escala);
	if (Mat) C->SetMaterial(0, Mat);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->RegisterComponent();
	return C;
}

USceneComponent* ABanheiro::Pivo(const FVector& PosCm, const FRotator& Giro)
{
	USceneComponent* P = NewObject<USceneComponent>(this);
	P->SetMobility(EComponentMobility::Movable);
	P->SetupAttachment(RootComponent);
	P->SetRelativeLocationAndRotation(PosCm, Giro);
	P->RegisterComponent();
	return P;
}

UBoxComponent* ABanheiro::Alvo(const FVector& CentroCm, const FVector& MeiaCm, int32 Tipo)
{
	// Caixa invisivel que o jogador mira (so o canal Visibility): a malha procedural nao tem colisao.
	UBoxComponent* B = NewObject<UBoxComponent>(this);
	B->SetupAttachment(RootComponent);
	B->SetRelativeLocation(CentroCm);
	B->SetBoxExtent(MeiaCm);
	B->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	B->SetCollisionResponseToAllChannels(ECR_Ignore);
	B->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	B->SetCanEverAffectNavigation(false);
	B->RegisterComponent();
	Alvos.Add(B, Tipo);
	return B;
}

void ABanheiro::Bloqueio(float CX, float CY, float CZ, float SX, float SY, float SZ)
{
	// Volume invisivel que so barra o jogador (loucas e moveis da malha procedural, que nao tem colisao).
	UBoxComponent* B = NewObject<UBoxComponent>(this);
	B->SetupAttachment(RootComponent);
	B->SetRelativeLocation(AMundoFlor::U(CX, CY, CZ));
	B->SetBoxExtent(AMundoFlor::UT(SX, SY, SZ) * 50.f);
	B->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	B->SetCollisionResponseToAllChannels(ECR_Ignore);
	B->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	B->SetCanEverAffectNavigation(false);
	B->RegisterComponent();
}

ULocalLightComponent* ABanheiro::NovaLuz(const FVector& PosCm, float Candelas, float RaioCm, bool bSombra)
{
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(RootComponent);
	L->SetMobility(EComponentMobility::Movable);
	L->SetRelativeLocation(PosCm);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Candelas);
	L->SetAttenuationRadius(RaioCm);
	L->SetSourceRadius(3.f);
	L->SetUseTemperature(true);
	L->SetTemperature(BAN_LUZ_K);
	L->SetCastShadows(bSombra);
	L->RegisterComponent();
	Luzes.Add(L);
	return L;
}

// ======================= porta =======================

void ABanheiro::Porta()
{
	if (!PartesBan) return;
	// Folha de freijo na face do lavabo, dobradica no lado leste; abre para dentro e fica junto da parede leste.
	const float HF = BAN_PORTA_ALT - BAN_FORRA - 0.045f - 0.01f;
	USceneComponent* Dob = PartesBan->NovoPivo(AMundoFlor::U(BAN_PORTA_PIVO_X, 0.045f, BAN_ZI1), FRotator::ZeroRotator);
	if (!Dob) return;
	UMaterialInterface* Madeira = M->Cor(TEXT("#8a5a36"), 0.5f);
	UMaterialInterface* Calha = M->Cor(TEXT("#7a4e2e"), 0.55f);
	UMaterialInterface* Ouro = M->Cor(TEXT("#b8893f"), 0.35f, 1.f);
	const float YC = -BAN_FOLHA_L * 50.f, ZC = HF * 50.f + 0.5f, XC = BAN_FOLHA_ESP * 50.f;
	UStaticMeshComponent* Folha = PartesBan->NovaPeca(Dob, M->MalhaBasica(0), FVector(XC, YC, ZC), FRotator::ZeroRotator, FVector(BAN_FOLHA_ESP, BAN_FOLHA_L, HF), Madeira);
	UPartesMoveis::Miravel(Folha, true);
	Folha->SetCastShadow(true);
	// Almofadas (dois quadros rebaixados de cada lado) e macaneta de alavanca de latao dos dois lados.
	const float YM = -(BAN_FOLHA_L - 0.065f) * 100.f;
	for (float Lado : { -0.1f, BAN_FOLHA_ESP * 100.f + 0.1f })
	{
		for (const FVector2D& Q : { FVector2D(55.f, 70.f), FVector2D(148.f, 90.f) })
			for (float S : { -1.f, 1.f })
			{
				PartesBan->NovaPeca(Dob, M->MalhaBasica(0), FVector(Lado, YC, static_cast<float>(Q.X) + S * static_cast<float>(Q.Y) * 0.5f), FRotator::ZeroRotator,
					FVector(0.002f, BAN_FOLHA_L - 0.16f, 0.012f), Calha);
				PartesBan->NovaPeca(Dob, M->MalhaBasica(0), FVector(Lado, YC + S * (BAN_FOLHA_L * 50.f - 8.f), static_cast<float>(Q.X)), FRotator::ZeroRotator,
					FVector(0.002f, 0.012f, static_cast<float>(Q.Y) / 100.f), Calha);
			}
		const float Fora = Lado < 0.f ? -1.f : 1.f, XF = Lado + Fora * 1.f;
		PartesBan->NovaPeca(Dob, M->MalhaBasica(1), FVector(XF, YM, 100.f), FRotator(90.f, 0.f, 0.f), FVector(0.055f, 0.055f, 0.012f), Ouro);
		PartesBan->NovaPeca(Dob, M->MalhaBasica(1), FVector(XF + Fora * 2.5f, YM, 100.f), FRotator(90.f, 0.f, 0.f), FVector(0.016f, 0.016f, 0.05f), Ouro);
		PartesBan->NovaPeca(Dob, M->MalhaBasica(0), FVector(XF + Fora * 5.f, YM + 5.5f, 100.f), FRotator::ZeroRotator, FVector(0.014f, 0.12f, 0.014f), Ouro);
	}
	const int32 I = PartesBan->Adicionar(TEXT("Porta do banheiro"), ETipoParte::Porta, Dob, FVector::ZeroVector, FRotator(0.f, BAN_PORTA_GIRO, 0.f), 0.8f);
	PartesBan->Alvo(I, Folha);
	PartesBan->DefinirSons(I, M->CarregarSom(TEXT("porta_armario")), M->CarregarSom(TEXT("porta_armario")), 0.35f);
}

// ======================= torneira, descarga e interruptor =======================

void ABanheiro::Interativos()
{
	UMaterialInterface* Latao = M->Cor(TEXT("#b8893f"), 0.35f, 1.f);
	UMaterialInterface* LataoPolido = M->Cor(TEXT("#c99a4a"), 0.22f, 1.f);
	UMaterialInterface* Loica = M->Cor(TEXT("#f7f7f4"), 0.08f);

	// ---- Torneira: alavanca na lateral do corpo (levanta aberta), filete d'agua e som ----
	Alavanca = Pivo(AMundoFlor::U(BAN_BICA_X, BAN_PIA_Y + 0.12f, BAN_PIA_ZC + 0.018f));
	Peca(Alavanca, 1, FVector(0.8f, 0.f, 0.f), FRotator(90.f, 0.f, 0.f), FVector(0.022f, 0.022f, 0.02f), Latao);
	Peca(Alavanca, 0, FVector(5.f, 0.f, 0.8f), FRotator(-10.f, 0.f, 0.f), FVector(0.07f, 0.007f, 0.007f), LataoPolido);
	const float XJ = BAN_BICA_X + 2.f * BAN_BICA_R, YTopo = BAN_BICA_Y - 0.047f, YFundo = BAN_PIA_Y + 0.022f;
	Jato = Peca(nullptr, 1, AMundoFlor::U(XJ, (YTopo + YFundo) * 0.5f, BAN_PIA_ZC), FRotator::ZeroRotator,
		FVector(BAN_JATO_DIAM / 100.f, BAN_JATO_DIAM / 100.f, (YTopo - YFundo)), Agua(TEXT("M_AguaGota"), TEXT("#d6ebff"), 0.55f));
	Jato->SetVisibility(false);
	Alvo(AMundoFlor::U(BAN_BICA_X + BAN_BICA_R, BAN_BICA_Y - 0.03f, BAN_PIA_ZC), FVector(6.f, 13.f, 13.f), BAN_ALVO_TORNEIRA);
	SomTorneira = M->Som(TEXT("agua_corrente"), AMundoFlor::U(BAN_CUBA_X, BAN_PIA_Y + 0.05f, BAN_PIA_ZC), BAN_SOM_TORNEIRA, BAN_SOM_ALCANCE, false);

	// ---- Descarga: botao duplo em cima da caixa acoplada (afunda) ----
	BotaoDescarga = Pivo(AMundoFlor::U(BAN_VASO_X, BAN_PISO + BAN_TAMPA_CAIXA + 0.0015f, BAN_FZ0 + 0.1f));
	Peca(BotaoDescarga, 1, FVector(0.f, -1.5f, 0.3f), FRotator::ZeroRotator, FVector(0.028f, 0.028f, 0.006f), LataoPolido);
	Peca(BotaoDescarga, 1, FVector(0.f, 1.6f, 0.3f), FRotator::ZeroRotator, FVector(0.018f, 0.018f, 0.006f), LataoPolido);
	Alvo(AMundoFlor::U(BAN_VASO_X, BAN_PISO + BAN_TAMPA_CAIXA, BAN_FZ0 + 0.1f), FVector(10.f, 20.f, 4.f), BAN_ALVO_DESCARGA);
	if (!M->CarregarSom(TEXT("descarga")))
		SomDescargaLoop = M->Som(TEXT("agua_corrente"), AMundoFlor::U(BAN_VASO_X, 0.5f, BAN_FZ0 + 0.3f), BAN_SOM_DESCARGA, BAN_SOM_ALCANCE, false);

	// ---- Interruptor: tecla que vira ----
	Tecla = Pivo(AMundoFlor::U(BAN_INTERRUPTOR_X, BAN_INTERRUPTOR_Y, BAN_FZ1 - 0.009f), FRotator(-BAN_TECLA_GIRO, 0.f, 0.f));
	Peca(Tecla, 0, FVector(-0.3f, 0.f, 0.f), FRotator::ZeroRotator, AMundoFlor::UT(0.045f, 0.07f, 0.006f), Loica);
	Peca(Tecla, 0, FVector(-0.65f, 0.f, 0.f), FRotator::ZeroRotator, AMundoFlor::UT(0.012f, 0.012f, 0.002f), LataoPolido);
	Alvo(AMundoFlor::U(BAN_INTERRUPTOR_X, BAN_INTERRUPTOR_Y, BAN_FZ1 - 0.02f), FVector(2.f, 5.f, 7.f), BAN_ALVO_LUZ);
}

// ======================= luzes, plantas, colisoes e placa =======================

void ABanheiro::Iluminacao()
{
	// Duas luzes de raio curto (2700 K): a do pendente de rattan faz sombra (a cupula recorta a luz no teto);
	// a da arandela nao faz sombra e quase nao passa da pia.
	NovaLuz(AMundoFlor::U(BAN_PENDENTE_X, BAN_PENDENTE_Y + 0.05f, BAN_PENDENTE_Z), BAN_LUZ_TETO_CD, BAN_LUZ_TETO_RAIO, true);
	NovaLuz(AMundoFlor::U(BAN_FX0 + 0.15f, BAN_ARANDELA_Y + 0.07f, BAN_PIA_ZC), BAN_LUZ_ARANDELA_CD, BAN_LUZ_ARANDELA_RAIO, false);
}

void ABanheiro::Plantas()
{
	for (const FBanPendurada& Pd : BAN_PENDURADAS)
		M->Enfeitar(Pd.Especie, AMundoFlor::U(Pd.X, Pd.AltPote, Pd.Z), FMath::Fmod(Pd.Semente * 47.f, 360.f), Pd.Escala, Pd.Semente);
	M->Enfeitar(TEXT("peperomia"), AMundoFlor::U(BAN_PRAT_VASO_X0 + 0.13f, BAN_PRAT_VASO_Y, BAN_FZ0 + 0.08f), 30.f, 0.8f, 83);
	M->Enfeitar(TEXT("suculenta"), AMundoFlor::U(BAN_PRAT_VASO_X1 - 0.12f, BAN_PRAT_VASO_Y, BAN_FZ0 + 0.08f), 70.f, 1.1f, 84);
}

void ABanheiro::Colisoes()
{
	Bloqueio(BAN_FX0 + BAN_PIA_PROF * 0.5f, BAN_PIA_Y * 0.5f, BAN_PIA_ZC, BAN_PIA_PROF, BAN_PIA_Y, BAN_PIA_Z1 - BAN_PIA_Z0);
	Bloqueio(BAN_VASO_X, 0.4f, BAN_FZ0 + 0.31f, 0.4f, 0.8f, 0.62f);
	Bloqueio(BAN_LIXEIRA_X, 0.16f, BAN_LIXEIRA_Z, 0.25f, 0.32f, 0.25f);
}

void ABanheiro::Placas()
{
	// Placa da porta (lado do deposito; a placa verde e do BanEstrutura).
	const float ZD = BAN_ZI1 + BAN_PAREDE + 0.01f + 0.025f + 0.0145f;
	M->Texto(TEXT("BANHEIRO"), AMundoFlor::U((BAN_PORTA_X0 + BAN_PORTA_X1) * 0.5f, BAN_PORTA_ALT + 0.24f, ZD), 0.f, 6.f, FColor(246, 240, 224));
}

// ======================= mira e tecla E =======================

FString ABanheiro::DicaInterativa(const UPrimitiveComponent* Comp) const
{
	if (!Comp) return FString();
	if (PartesBan)
	{
		const FString DaParte = PartesBan->DicaDe(Comp);
		if (!DaParte.IsEmpty()) return DaParte;
	}
	const int32* Tipo = Alvos.Find(Comp);
	if (!Tipo) return FString();
	FFlorCartao C;
	if (*Tipo == BAN_ALVO_LUZ) C.Titulo(EFlorIcone::Raio, TEXT("Luz do banheiro")).Tecla(TEXT("E"), bLuz ? TEXT("Apagar") : TEXT("Acender"));
	else if (*Tipo == BAN_ALVO_DESCARGA) C.Titulo(EFlorIcone::Gota, TEXT("Descarga")).Tecla(TEXT("E"), TEXT("Apertar"));
	else C.Titulo(EFlorIcone::Gota, TEXT("Torneira")).Tecla(TEXT("E"), bTorneira ? TEXT("Fechar") : TEXT("Abrir"));
	return C.ToString();
}

bool ABanheiro::UsarInterativo(const UPrimitiveComponent* Comp)
{
	if (!Comp) return false;
	if (PartesBan && PartesBan->UsarPeca(Comp)) return true;
	const int32* Tipo = Alvos.Find(Comp);
	if (!Tipo) return false;
	if (*Tipo == BAN_ALVO_LUZ) TrocarLuz();
	else if (*Tipo == BAN_ALVO_DESCARGA) DarDescarga();
	else TrocarTorneira();
	return true;
}

void ABanheiro::TrocarLuz()
{
	bLuz = !bLuz;
	for (ULocalLightComponent* L : Luzes)
		if (L) L->SetVisibility(bLuz);
	for (int32 i = 0; i < Leds.Num(); i++)
		if (Leds[i]) Leds[i]->SetScalarParameterValue(TEXT("Forca"), bLuz ? LedsForca[i] : 0.f);
	if (Tecla) Tecla->SetRelativeRotation(FRotator(bLuz ? -BAN_TECLA_GIRO : BAN_TECLA_GIRO, 0.f, 0.f));
	if (USoundBase* S = M ? M->CarregarSom(TEXT("interruptor")) : nullptr)
		UGameplayStatics::PlaySoundAtLocation(this, S, AMundoFlor::U(BAN_INTERRUPTOR_X, BAN_INTERRUPTOR_Y, BAN_FZ1), 0.5f);
}

void ABanheiro::TrocarTorneira()
{
	bTorneira = !bTorneira;
	if (Alavanca) Alavanca->SetRelativeRotation(FRotator(bTorneira ? BAN_ALAVANCA_GIRO : 0.f, 0.f, 0.f));
	if (Jato) Jato->SetVisibility(bTorneira);
	if (SomTorneira)
	{
		if (bTorneira) SomTorneira->Play();
		else SomTorneira->Stop();
	}
	AtualizarTick();
}

void ABanheiro::DarDescarga()
{
	const UWorld* W = GetWorld();
	if (!W || !M) return;
	const float Agora = W->GetTimeSeconds();
	DescargaAte = Agora + BAN_BOTAO_TEMPO;
	if (BotaoDescarga) BotaoDescarga->SetRelativeLocation(AMundoFlor::U(BAN_VASO_X, BAN_PISO + BAN_TAMPA_CAIXA + 0.0015f, BAN_FZ0 + 0.1f) - FVector(0.f, 0.f, BAN_BOTAO_CURSO));
	if (USoundBase* S = M->CarregarSom(TEXT("descarga")))
		UGameplayStatics::PlaySoundAtLocation(this, S, AMundoFlor::U(BAN_VASO_X, 0.5f, BAN_FZ0 + 0.3f), BAN_SOM_DESCARGA);
	else if (SomDescargaLoop)
	{
		SomDescargaLoop->Play();
		FimSomDescarga = Agora + BAN_DESCARGA_SOM;
	}
	AtualizarTick();
}

void ABanheiro::AtualizarTick()
{
	SetActorTickEnabled(bTorneira || DescargaAte > 0.f || FimSomDescarga > 0.f);
}

void ABanheiro::Tick(float Dt)
{
	Super::Tick(Dt);
	const UWorld* W = GetWorld();
	if (!W) return;
	const float Agora = W->GetTimeSeconds();
	Relogio += Dt;
	// Botao da descarga volta; agua do plano B para.
	if (DescargaAte > 0.f && Agora >= DescargaAte)
	{
		DescargaAte = -1.f;
		if (BotaoDescarga) BotaoDescarga->SetRelativeLocation(AMundoFlor::U(BAN_VASO_X, BAN_PISO + BAN_TAMPA_CAIXA + 0.0015f, BAN_FZ0 + 0.1f));
	}
	if (FimSomDescarga > 0.f && Agora >= FimSomDescarga)
	{
		FimSomDescarga = -1.f;
		if (SomDescargaLoop) SomDescargaLoop->FadeOut(0.6f, 0.f);
	}
	// Filete da torneira: treme um pouco (agua correndo).
	if (bTorneira && Jato)
	{
		const float D = (BAN_JATO_DIAM + BAN_JATO_ONDA * FMath::Sin(Relogio * 37.f)) / 100.f;
		Jato->SetRelativeScale3D(FVector(D, D, Jato->GetRelativeScale3D().Z));
	}
	AtualizarTick();
}
