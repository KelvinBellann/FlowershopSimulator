#include "EncaixePlanta.h"
#include "PlantasEnvelope.h"
#include "MundoFlor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"

// Encaixe de plantas em recipientes: regra e ordem das tentativas em EncaixePlanta.h. Um espelho em Python deste
// arquivo (mesma conta) faz o teste numerico e os renders: /tmp/encaixe/encaixe_cpp.py.

namespace EncaixePlantaDetalhe
{
	/** Uma muda planejada num caminho (anel ou fileira) do Preencher. */
	struct FEncMuda
	{
		int32 Esp = 0;
		float Escala = 1.f, Yaw = 0.f, Raio = 10.f;
		int32 Semente = 0;
	};

	/** Distancias (cm) do ponto ate a face de dentro e a de fora da parede, por setor (ja girado pelo Yaw pedido). */
	struct FEncFaixas
	{
		float Dentro[PlantasEnvelope::NS];
		float Fora[PlantasEnvelope::NS];
		float DentroMin = 0.f;
	};
}

namespace
{
	constexpr float EPL_MARGEM = 1.f;              // cm: folga horizontal das faces da parede
	constexpr float EPL_FOLGA_BORDA = 1.f;         // cm: folhagem que cruza a parede passa ao menos isso acima da borda
	constexpr float EPL_FOLGA_CHAO = 0.5f;         // cm: pontas caidas por fora ficam acima do chao
	constexpr float EPL_FOLGA_FUNDO = 0.5f;        // cm: vaso apoiado: nada cai por dentro abaixo do fundo/prateleira
	constexpr float EPL_ENTERRAR = 1.f;            // cm: a boca do vaso enterrado fica isso abaixo da terra (nao aparece)
	constexpr float EPL_MONTE = 1.5f;              // cm: ...e pode subir ate isso acima da terra (monte, sob as folhas)
	constexpr float EPL_PASSO_ESCALA = 0.03f;      // fracao da escala pedida tirada a cada tentativa
	constexpr float EPL_ACHATAR[] = { 1.f, 0.95f, 0.9f, 0.85f };   // X/Y sobre Z: no maximo 15% de diferenca
	constexpr int32 EPL_AMOSTRAS = 5;              // raios por setor para medir a parede
	constexpr float EPL_RECUO = 15.f;              // cm: primeira fileira a partir da parede
	constexpr float EPL_PASSO_FILEIRA = 30.f;      // cm entre aneis de mudas
	constexpr float EPL_FILEIRA_MIN = 20.f;        // cm: meia medida minima de um anel (menos: fileira unica no meio)
	constexpr float EPL_ESPACO = 0.65f;            // centro a centro = EPL_ESPACO x (raio + raio): so as pontas se cruzam
	constexpr float EPL_ESPACO_MIN = 18.f;         // cm
	constexpr int32 EPL_MUDAS_MAX = 400;           // trava de seguranca por caminho
	constexpr float EPL_ALT_VASO_PADRAO = 14.f;    // cm: vaso das malhas sem envelope (nunca deveria acontecer)

	constexpr int32 EPL_NS = PlantasEnvelope::NS;
	constexpr int32 EPL_NR = PlantasEnvelope::NR;

	using FEncFaixas = EncaixePlantaDetalhe::FEncFaixas;

	/** Distancia de (PX, PY) dentro do retangulo |x| <= HX, |y| <= HY ate a borda dele, na direcao (C, S). */
	float EplRaioRet(float PX, float PY, float HX, float HY, float C, float S)
	{
		float T = 1.e7f;
		if (C > 1.e-6f) T = FMath::Min(T, (HX - PX) / C);
		if (C < -1.e-6f) T = FMath::Min(T, (-HX - PX) / C);
		if (S > 1.e-6f) T = FMath::Min(T, (HY - PY) / S);
		if (S < -1.e-6f) T = FMath::Min(T, (-HY - PY) / S);
		return FMath::Max(T, 0.f);
	}

	/** Distancia de (PX, PY) ate o circulo de raio R (centro na origem), na direcao (C, S). */
	float EplRaioCirc(float PX, float PY, float R, float C, float S)
	{
		const float B = PX * C + PY * S;
		const float Q = PX * PX + PY * PY - R * R;
		return FMath::Max(-B + FMath::Sqrt(FMath::Max(B * B - Q, 0.f)), 0.f);
	}

	void EplMedirFaixas(const FEncaixeRecipiente& Rec, const FVector2D& P, float YawGraus, FEncFaixas& F)
	{
		const float Px = static_cast<float>(P.X), Py = static_cast<float>(P.Y);
		const float Base = FMath::DegreesToRadians(YawGraus) - UE_PI;
		const float Largura = 2.f * UE_PI / EPL_NS;
		F.DentroMin = 1.e7f;
		for (int32 c = 0; c < EPL_NS; c++)
		{
			float DMin = 1.e7f, DMax = 0.f;
			for (int32 a = 0; a < EPL_AMOSTRAS; a++)
			{
				const float Ang = Base + Largura * (c + static_cast<float>(a) / (EPL_AMOSTRAS - 1));
				const float Co = FMath::Cos(Ang), Se = FMath::Sin(Ang);
				const float Di = Rec.bRedondo ? EplRaioCirc(Px, Py, Rec.MeioX, Co, Se) : EplRaioRet(Px, Py, Rec.MeioX, Rec.MeioY, Co, Se);
				const float Do = Rec.bRedondo ? EplRaioCirc(Px, Py, Rec.MeioX + Rec.Parede, Co, Se)
					: EplRaioRet(Px, Py, Rec.MeioX + Rec.Parede, Rec.MeioY + Rec.Parede, Co, Se);
				DMin = FMath::Min(DMin, Di);
				DMax = FMath::Max(DMax, Do);
			}
			F.Dentro[c] = DMin;
			F.Fora[c] = DMax;
			F.DentroMin = FMath::Min(F.DentroMin, DMin);
		}
	}

	/**
	 * Quanto (cm) o vaso precisa subir, a partir de ZB0, para a folhagem cruzar a parede acima da borda e as pontas
	 * caidas por fora ficarem acima do chao (negativo = sobra). Giro = setores somados ao pedido (16 = volta).
	 * Vaso apoiado (bEnterrado false): o que fica por dentro das paredes nao desce abaixo de ZTerra (fundo ou tampo
	 * da prateleira), senao atravessaria o apoio.
	 */
	float EplPrecisaSubir(const FPlantaEnvelope& E, const FEncaixeRecipiente& Rec, const FEncFaixas& F, int32 Giro, float S, float K, float ZB0)
	{
		const float Faixa = FMath::Max(E.RaioMax / EPL_NR * S * K, 0.01f);   // largura de uma faixa de raio no mundo
		float Precisa = -1.e6f;
		for (int32 m = 0; m < EPL_NS; m++)
		{
			const int32 c = (m + Giro) % EPL_NS;
			const int32 I0 = FMath::Clamp(FMath::FloorToInt((F.Dentro[c] - EPL_MARGEM) / Faixa), 0, EPL_NR);
			const int32 I1 = FMath::Clamp(FMath::FloorToInt((F.Fora[c] + EPL_MARGEM) / Faixa), -1, EPL_NR);
			for (int32 i = I0; i < EPL_NR; i++)
			{
				const int16 H = E.H[m * EPL_NR + i];
				if (H == PlantasEnvelope::VAZIO) continue;
				const float Z = ZB0 + S * H;
				Precisa = FMath::Max(Precisa, i <= I1 ? Rec.ZBorda + EPL_FOLGA_BORDA - Z : Rec.ZChao + EPL_FOLGA_CHAO - Z);
			}
			if (Rec.bEnterrado) continue;
			for (int32 i = 0; i < FMath::Min(I0, EPL_NR); i++)
			{
				const int16 H = E.H[m * EPL_NR + i];
				if (H != PlantasEnvelope::VAZIO) Precisa = FMath::Max(Precisa, Rec.ZTerra + EPL_FOLGA_FUNDO - (ZB0 + S * H));
			}
		}
		return Precisa;
	}

	/** Preenche a saida com a planta na posicao/escala/giro dados. */
	void EplMontar(const FEncaixeRecipiente& Rec, const FVector2D& PosLocal, float YawGraus, float S, float K, float ZB, float Sobe,
		float RaioMax, FEncaixeResultado& Saida)
	{
		const FRotator Giro(0.f, Rec.Yaw, 0.f);
		FVector Pos = FVector(Rec.Centro.X, Rec.Centro.Y, 0.f) + Giro.RotateVector(FVector(PosLocal.X, PosLocal.Y, 0.f));
		Pos.Z = ZB;
		Saida.Xf = FTransform(FRotator(0.f, Rec.Yaw + YawGraus, 0.f), Pos, FVector(S * K, S * K, S));
		Saida.Escala = S;
		Saida.Achatar = K;
		Saida.Raio = RaioMax * S * K;
		Saida.ZTerra = Rec.bEnterrado ? Rec.ZTerra + FMath::Max(0.f, Sobe - EPL_ENTERRAR - EPL_MONTE) : Rec.ZTerra + Sobe;
	}

	void EplInstancia(AMundoFlor* M, UStaticMesh* Malha, const FTransform& Xf)
	{
		// Mesmo grupo e dados do AMundoFlor::Enfeitar (0 murcha, 1 molhado: sempre 0 no enfeite).
		UInstancedStaticMeshComponent* G = M->Grupo(Malha, nullptr, TEXT("planta"), false, true, true);
		if (!G) return;
		if (G->NumCustomDataFloats < 2) G->SetNumCustomDataFloats(2);
		G->AddInstance(Xf);
	}

	/** Ponto a uma distancia T ao longo do contorno do retangulo (meias medidas AX, AY), a partir de (-AX, -AY). */
	FVector2D EplNoRetangulo(float AX, float AY, float T)
	{
		const float Lados[4] = { 2.f * AX, 2.f * AY, 2.f * AX, 2.f * AY };
		if (T < Lados[0]) return FVector2D(-AX + T, -AY);
		T -= Lados[0];
		if (T < Lados[1]) return FVector2D(AX, -AY + T);
		T -= Lados[1];
		if (T < Lados[2]) return FVector2D(AX - T, AY);
		T -= Lados[2];
		return FVector2D(-AX, AY - FMath::Min(T, Lados[3]));
	}
}

FString EncaixePlanta::MalhaDaEspecie(AMundoFlor* M, const FString& Especie, int32 Semente)
{
	if (!M) return FString();
	FRandomStream R(Semente);
	const FString Sorteada = Especie + (R.FRand() < 0.5f ? TEXT("_a") : TEXT("_b"));
	if (M->MalhaPlanta(Sorteada)) return Sorteada;
	const FString A = Especie + TEXT("_a");
	return M->MalhaPlanta(A) ? A : FString();
}

bool EncaixePlanta::Ajustar(const FEncaixeRecipiente& Rec, const FString& Malha, const FVector2D& PosLocal, float Yaw, float Escala,
	float EscalaMinFrac, FEncaixeResultado& Saida, const TArray<FEncaixeRecipiente>* Obstaculos)
{
	Saida = FEncaixeResultado();
	Saida.Malha = Malha;
	FEncFaixas F;
	EplMedirFaixas(Rec, PosLocal, Yaw, F);
	// Obstaculos (parede atras, prateleira de cima...): a mesma conta no sistema de cada um.
	TArray<FEncFaixas> FObs;
	float Teto = Rec.ZTeto;
	if (Obstaculos)
	{
		const FVector Mundo = FVector(Rec.Centro.X, Rec.Centro.Y, 0.f) + FRotator(0.f, Rec.Yaw, 0.f).RotateVector(FVector(PosLocal.X, PosLocal.Y, 0.f));
		for (const FEncaixeRecipiente& O : *Obstaculos)
		{
			const FVector L = FRotator(0.f, O.Yaw, 0.f).UnrotateVector(FVector(Mundo.X - O.Centro.X, Mundo.Y - O.Centro.Y, 0.f));
			EplMedirFaixas(O, FVector2D(L.X, L.Y), Rec.Yaw + Yaw - O.Yaw, FObs.AddDefaulted_GetRef());
			Teto = FMath::Min(Teto, O.ZTeto);
		}
	}
	const FPlantaEnvelope* E = PlantasEnvelope::Achar(Malha);
	if (!E)
	{
		// Sem envelope (malha nova, tabela nao regerada): enterra com a escala pedida; quem chama decide.
		EplMontar(Rec, PosLocal, Yaw, Escala, 1.f, Rec.bEnterrado ? Rec.ZTerra - Escala * EPL_ALT_VASO_PADRAO - EPL_ENTERRAR : Rec.ZTerra, 0.f, 0.f, Saida);
		Saida.bCabe = true;
		return true;
	}
	const float SubirMax = FMath::Max(0.f, Rec.ZTerraMax - Rec.ZTerra) + (Rec.bEnterrado ? EPL_ENTERRAR + EPL_MONTE : 0.f);
	const float SMin = Escala * FMath::Clamp(EscalaMinFrac, 0.05f, 1.f);
	// Melhor tentativa (menor invasao) para devolver se nada couber.
	float MelhorInv = 1.e9f, MS = SMin, MK = 1.f, MZB = Rec.ZTerra, MSobe = 0.f;
	int32 MG = 0;
	for (int32 Passo = 0; Passo < 1000; Passo++)
	{
		const float S = FMath::Max(SMin, Escala * (1.f - EPL_PASSO_ESCALA * Passo));
		const float ZB0 = Rec.bEnterrado ? Rec.ZTerra - S * E->AltVaso - EPL_ENTERRAR : Rec.ZTerra;
		const float Folga = Teto - (ZB0 + S * E->HMax);   // quanto ainda sobe sem bater em cima
		for (const float K : EPL_ACHATAR)
		{
			const bool bVasoCabe = S * K * E->RaioVaso <= F.DentroMin - 0.5f * EPL_MARGEM;
			// Giro: primeiro o pedido, depois os vizinhos (0, 15, 1, 14...); fica com o primeiro que cabe.
			int32 GiroBom = 0;
			float PrecisaBom = 1.e9f;
			for (int32 g = 0; g < EPL_NS; g++)
			{
				const int32 Giro = (g % 2 == 0) ? g / 2 : EPL_NS - (g + 1) / 2;
				float P = EplPrecisaSubir(*E, Rec, F, Giro, S, K, ZB0);
				for (int32 o = 0; o < FObs.Num(); o++) P = FMath::Max(P, EplPrecisaSubir(*E, (*Obstaculos)[o], FObs[o], Giro, S, K, ZB0));
				if (P < PrecisaBom)
				{
					PrecisaBom = P;
					GiroBom = Giro;
				}
				if (P <= 0.f) break;
			}
			const float Sobe = FMath::Max(0.f, PrecisaBom);
			const float Inv = FMath::Max(Sobe - FMath::Min(SubirMax, Folga), bVasoCabe ? 0.f : 1.f) + (Folga < 0.f ? -Folga : 0.f);
			const float YawFinal = Yaw + GiroBom * 360.f / EPL_NS;
			if (Inv <= 0.f)
			{
				EplMontar(Rec, PosLocal, YawFinal, S, K, ZB0 + Sobe, Sobe, E->RaioMax, Saida);
				Saida.Invasao = PrecisaBom - Sobe;
				Saida.bCabe = true;
				return true;
			}
			if (Inv < MelhorInv)
			{
				MelhorInv = Inv;
				MS = S;
				MK = K;
				MG = GiroBom;
				MSobe = FMath::Min(Sobe, FMath::Max(0.f, FMath::Min(SubirMax, Folga)));
				MZB = ZB0 + MSobe;
			}
		}
		if (S <= SMin) break;
	}
	EplMontar(Rec, PosLocal, Yaw + MG * 360.f / EPL_NS, MS, MK, MZB, MSobe, E->RaioMax, Saida);
	Saida.Invasao = MelhorInv;
	Saida.bCabe = false;
	return false;
}

float EncaixePlanta::EscalaQueCabe(const FEncaixeRecipiente& Rec, const FString& Malha, const FVector2D& PosLocal, float Escala)
{
	FEncaixeResultado R;
	Ajustar(Rec, Malha, PosLocal, 0.f, Escala, 0.05f, R);
	return R.Escala;
}

bool EncaixePlanta::Plantar(AMundoFlor* M, const FEncaixeRecipiente& Rec, const FString& Especie, const FVector2D& PosLocal, float Yaw,
	float Escala, int32 Semente, float EscalaMinFrac, FEncaixeResultado* Saida, const TArray<FEncaixeRecipiente>* Obstaculos)
{
	const FString Nome = MalhaDaEspecie(M, Especie, Semente);
	UStaticMesh* Malha = Nome.IsEmpty() ? nullptr : M->MalhaPlanta(Nome);
	if (!Malha) return false;
	FEncaixeResultado R;
	Ajustar(Rec, Nome, PosLocal, Yaw, Escala, EscalaMinFrac, R, Obstaculos);
	if (Saida) *Saida = R;
	if (!R.bCabe) return false;
	EplInstancia(M, Malha, R.Xf);
	return true;
}

int32 EncaixePlanta::Preencher(AMundoFlor* M, const FEncaixeRecipiente& RecPedido, const TArray<FString>& Especies, int32 Semente,
	float EscalaMin, float EscalaMax, bool bCentroLivre)
{
	if (!M || Especies.Num() == 0) return 0;
	// Todas as mudas na mesma terra (a terra ja foi desenhada por quem chama): so o monte de cada vaso.
	FEncaixeRecipiente Rec = RecPedido;
	Rec.ZTerraMax = Rec.ZTerra;
	const float HX = Rec.MeioX, HY = Rec.bRedondo ? Rec.MeioX : Rec.MeioY;
	FRandomStream R(Semente);
	int32 Cont = 0, Plantadas = 0;
	for (int32 Anel = 0; Anel < 64; Anel++)
	{
		const float D = EPL_RECUO + EPL_PASSO_FILEIRA * Anel;
		const float AX = HX - D, AY = HY - D;
		// Caminho deste anel: contorno fechado, fileira unica no meio (recipiente estreito) ou o ponto do meio.
		const bool bFechado = AX >= EPL_FILEIRA_MIN && AY >= EPL_FILEIRA_MIN;
		const bool bFileira = !bFechado && FMath::Max(AX, AY) >= EPL_FILEIRA_MIN && !Rec.bRedondo;
		const bool bAoLongoX = HX >= HY;
		float Comprimento = 0.f;
		FVector2D Ref(0.f, 0.f);
		if (bFechado)
		{
			Comprimento = Rec.bRedondo ? 2.f * UE_PI * AX : 4.f * (AX + AY);
			Ref = Rec.bRedondo ? FVector2D(AX, 0.f) : (AX >= AY ? FVector2D(0.f, -AY) : FVector2D(-AX, 0.f));
		}
		else if (bFileira)
		{
			Comprimento = 2.f * FMath::Max(AX, AY);
		}
		else if (bCentroLivre)
		{
			break;
		}
		// 1) Sequencia de mudas com o raio que cada uma tera (ajustada no ponto de referencia do caminho).
		TArray<EncaixePlantaDetalhe::FEncMuda> Mudas;
		TArray<float> Posicoes;   // distancia ao longo do caminho
		float Soma = 0.f;
		for (int32 n = 0; n < EPL_MUDAS_MAX; n++)
		{
			EncaixePlantaDetalhe::FEncMuda Md;
			Md.Esp = R.RandHelper(Especies.Num());
			Md.Escala = R.FRandRange(EscalaMin, EscalaMax);
			Md.Yaw = R.FRandRange(0.f, 360.f);
			Md.Semente = Semente * 131 + Cont++;
			FEncaixeResultado Est;
			Ajustar(Rec, MalhaDaEspecie(M, Especies[Md.Esp], Md.Semente), Ref, Md.Yaw, Md.Escala, 0.35f, Est);
			Md.Raio = FMath::Max(Est.Raio, 0.5f * EPL_ESPACO_MIN / EPL_ESPACO);
			const float Passo = Mudas.Num() == 0 ? 0.f : FMath::Max(EPL_ESPACO_MIN, EPL_ESPACO * (Mudas.Last().Raio + Md.Raio));
			// Fechado: o passo de volta (ultima -> primeira) tambem tem de caber.
			const float Fecha = bFechado && Mudas.Num() > 0 ? FMath::Max(EPL_ESPACO_MIN, EPL_ESPACO * (Mudas[0].Raio + Md.Raio)) : 0.f;
			if (Mudas.Num() > 0 && Soma + Passo + Fecha > Comprimento + 0.01f) break;
			Soma += Passo;
			Mudas.Add(Md);
			Posicoes.Add(Soma);
			if (!bFechado && !bFileira) break;   // ponto do meio: uma so
		}
		// 2) Distribui a sobra: fileira centralizada; contorno com passos esticados ate fechar a volta.
		if (bFechado && Mudas.Num() > 1)
		{
			const float Total = Soma + FMath::Max(EPL_ESPACO_MIN, EPL_ESPACO * (Mudas[0].Raio + Mudas.Last().Raio));
			for (float& P : Posicoes) P *= Comprimento / Total;
		}
		const float Desloca = bFileira ? (Comprimento - Soma) * 0.5f - Comprimento * 0.5f : 0.f;
		// 3) Planta cada uma no lugar final (a ponta e o canto apertam mais); se nao couber, tenta as outras especies.
		for (int32 i = 0; i < Mudas.Num(); i++)
		{
			const EncaixePlantaDetalhe::FEncMuda& Md = Mudas[i];
			FVector2D P(0.f, 0.f);
			if (bFechado && Rec.bRedondo)
			{
				const float Ang = Posicoes[i] / FMath::Max(AX, 1.f);
				P = FVector2D(AX * FMath::Cos(Ang), AX * FMath::Sin(Ang));
			}
			else if (bFechado) P = EplNoRetangulo(AX, AY, Posicoes[i]);
			else if (bFileira) P = bAoLongoX ? FVector2D(Posicoes[i] + Desloca, 0.f) : FVector2D(0.f, Posicoes[i] + Desloca);
			for (int32 k = 0; k < Especies.Num(); k++)
				if (Plantar(M, Rec, Especies[(Md.Esp + k) % Especies.Num()], P, Md.Yaw, Md.Escala, Md.Semente))
				{
					Plantadas++;
					break;
				}
		}
		if (!bFechado) break;
	}
	return Plantadas;
}
