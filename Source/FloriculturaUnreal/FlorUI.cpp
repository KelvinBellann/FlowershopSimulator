// FlorUI: helpers de desenho em Canvas, icones, cartao de mira e toasts (agente UI). Telas 3D: FlorTela.cpp.
// Contrato: /home/claude/ue/API_UI.md. Tudo aqui desenha num UCanvas (HUD ou render target), sem estado por quadro.
#include "FlorUI.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "CanvasItem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
	// ---------- medidas internas (px numa tela de 1080 linhas) ----------
	constexpr float UI_PAD = 14.f;              // margem de dentro do cartao
	constexpr float UI_ESPACO = 8.f;            // espaco entre linhas do cartao
	constexpr float UI_ICONE_TITULO = 32.f;
	constexpr float UI_ICONE_LINHA = 22.f;
	constexpr float UI_BARRA_ALT = 12.f;
	constexpr float UI_ROTULO_BARRA = 84.f;     // coluna do rotulo das barras
	constexpr float UI_CARTAO_MIN = 250.f, UI_CARTAO_MAX = 470.f;
	constexpr float UI_FAIXA = 5.f;             // faixa verde do lado esquerdo do cartao
	constexpr int32 UI_LADOS_CANTO = 6;         // segmentos de cada canto arredondado
	const TCHAR* UI_PREFIXO = TEXT("@UI");
	const TCHAR* UI_AVISO_INI = TEXT("[[");
	const TCHAR* UI_AVISO_FIM = TEXT("]]");

	/** Nomes dos icones (arquivo Importar/ui/<nome>.png e textura T_UI_<nome>), na ordem do enum. */
	const TCHAR* UI_NOMES[] = {
		TEXT(""), TEXT("moeda"), TEXT("gasto"), TEXT("faturamento"), TEXT("gota"), TEXT("raio"), TEXT("flor"), TEXT("folha"),
		TEXT("vaso"), TEXT("caminhao"), TEXT("relogio"), TEXT("alerta"), TEXT("check"), TEXT("lixeira"), TEXT("estufa"),
		TEXT("termometro"), TEXT("sol"), TEXT("lua"), TEXT("caixa"), TEXT("carrinho"), TEXT("estrela"), TEXT("pessoa"),
		TEXT("rosto_feliz"), TEXT("rosto_neutro"), TEXT("rosto_triste"), TEXT("buque"), TEXT("regador"), TEXT("calendario"),
		TEXT("tesoura"), TEXT("muda"), TEXT("coracao"), TEXT("velocidade"), TEXT("cartao"), TEXT("nota"), TEXT("telefone"),
		TEXT("info"), TEXT("grafico"), TEXT("neve"), TEXT("mao"), TEXT("porta"), TEXT("lista")
	};
	static_assert(UE_ARRAY_COUNT(UI_NOMES) == static_cast<int32>(EFlorIcone::Num), "UI_NOMES fora de ordem com EFlorIcone");

	/** Proximo passo atual (so dados; o mundo guardado como ponteiro fraco para nao valer em outra partida). */
	FFlorPasso UI_Passo;
	TWeakObjectPtr<UWorld> UI_PassoMundo;
	bool UI_bPasso = false;

	/** Texturas carregadas (raiz: nunca coletadas) e se ja tentou carregar. */
	UTexture2D* UI_Texturas[static_cast<int32>(EFlorIcone::Num)] = {};
	bool UI_Tentou[static_cast<int32>(EFlorIcone::Num)] = {};

	UFont* UI_Fonte()
	{
		return GEngine ? GEngine->GetLargeFont() : nullptr;
	}

	/** Altura da fonte em escala 1 (para converter px em escala). */
	float UI_AlturaFonte(UCanvas* Canvas, UFont* Fonte)
	{
		static float Altura = 0.f;
		static const UFont* Medida = nullptr;
		if (Medida != Fonte || Altura <= 0.f)
		{
			const FVector2D T = Canvas->K2_TextSize(Fonte, TEXT("Ag"), FVector2D(1.f, 1.f));
			Altura = FMath::Max(1.f, static_cast<float>(T.Y));
			Medida = Fonte;
		}
		return Altura;
	}

	/** Triangulos coloridos (textura branca, mistura translucida). */
	void UI_Desenhar(UCanvas* Canvas, const TArray<FCanvasUVTri>& Tris)
	{
		if (!Canvas || Tris.Num() == 0) return;
		const FTexture* Branca = Canvas->DefaultTexture ? Canvas->DefaultTexture->GetResource() : nullptr;
		if (Branca)
		{
			FCanvasTriangleItem Item(Tris, Branca);
			Item.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Item);
		}
		else Canvas->K2_DrawTriangle(nullptr, Tris);
	}

	void UI_Tri(TArray<FCanvasUVTri>& Tris, const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Cor)
	{
		FCanvasUVTri T;
		T.V0_Pos = A;
		T.V1_Pos = B;
		T.V2_Pos = C;
		T.V0_UV = FVector2D(0.5f, 0.5f);
		T.V1_UV = FVector2D(0.5f, 0.5f);
		T.V2_UV = FVector2D(0.5f, 0.5f);
		T.V0_Color = Cor;
		T.V1_Color = Cor;
		T.V2_Color = Cor;
		Tris.Add(T);
	}

	/** Poligono convexo (ou estrelado em relacao ao centro) em leque a partir do Centro. */
	void UI_Leque(UCanvas* Canvas, const FVector2D& Centro, const TArray<FVector2D>& Borda, const FLinearColor& Cor)
	{
		TArray<FCanvasUVTri> Tris;
		Tris.Reserve(Borda.Num());
		for (int32 i = 0; i < Borda.Num(); i++)
			UI_Tri(Tris, Centro, Borda[i], Borda[(i + 1) % Borda.Num()], Cor);
		UI_Desenhar(Canvas, Tris);
	}

	void UI_PontosRedondos(TArray<FVector2D>& P, float X, float Y, float W, float H, float R)
	{
		R = FMath::Clamp(R, 0.f, FMath::Min(W, H) * 0.5f);
		const FVector2D Centros[4] = { FVector2D(X + W - R, Y + R), FVector2D(X + W - R, Y + H - R), FVector2D(X + R, Y + H - R), FVector2D(X + R, Y + R) };
		for (int32 c = 0; c < 4; c++)
		{
			const float A0 = -0.5f * UE_PI + c * 0.5f * UE_PI;
			for (int32 k = 0; k <= UI_LADOS_CANTO; k++)
			{
				const float A = A0 + 0.5f * UE_PI * k / UI_LADOS_CANTO;
				P.Add(Centros[c] + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R);
			}
		}
	}

	/** Icone de reserva: formas simples da mesma cor quando a textura nao carregou. */
	void UI_IconeReserva(UCanvas* Canvas, EFlorIcone I, float CX, float CY, float T, const FLinearColor& Tom)
	{
		const float R = T * 0.5f;
		const FLinearColor Base = FlorUI::CorIcone(I) * Tom;
		const FLinearColor Contorno = FLinearColor(0.05f, 0.08f, 0.06f, 0.9f * Tom.A);
		const FLinearColor Claro = FLinearColor(1.f, 1.f, 1.f, Tom.A);
		const FVector2D C(CX, CY);
		switch (I)
		{
		case EFlorIcone::Gota:
		{
			FlorUI::Circulo(Canvas, CX, CY + R * 0.22f, R * 0.62f, Base, 18);
			FlorUI::Triangulo(Canvas, FVector2D(CX, CY - R * 0.95f), FVector2D(CX + R * 0.55f, CY + R * 0.05f), FVector2D(CX - R * 0.55f, CY + R * 0.05f), Base);
			FlorUI::Circulo(Canvas, CX - R * 0.22f, CY + R * 0.18f, R * 0.14f, FLinearColor(1.f, 1.f, 1.f, 0.6f * Tom.A), 10);
			return;
		}
		case EFlorIcone::Alerta:
		{
			FlorUI::Triangulo(Canvas, FVector2D(CX, CY - R * 0.95f), FVector2D(CX + R * 0.95f, CY + R * 0.8f), FVector2D(CX - R * 0.95f, CY + R * 0.8f), Base);
			FlorUI::Retangulo(Canvas, CX - R * 0.09f, CY - R * 0.35f, R * 0.18f, R * 0.6f, Contorno);
			FlorUI::Circulo(Canvas, CX, CY + R * 0.5f, R * 0.1f, Contorno, 8);
			return;
		}
		case EFlorIcone::Estrela:
		{
			TArray<FVector2D> P;
			for (int32 k = 0; k < 10; k++)
			{
				const float A = -0.5f * UE_PI + k * UE_PI / 5.f;
				const float Rk = (k % 2 == 0) ? R : R * 0.45f;
				P.Add(C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Rk);
			}
			UI_Leque(Canvas, C, P, Base);
			return;
		}
		case EFlorIcone::Check:
		{
			FlorUI::Circulo(Canvas, CX, CY, R, Base, 20);
			FlorUI::Linha(Canvas, FVector2D(CX - R * 0.45f, CY), FVector2D(CX - R * 0.1f, CY + R * 0.35f), R * 0.2f, Claro);
			FlorUI::Linha(Canvas, FVector2D(CX - R * 0.1f, CY + R * 0.35f), FVector2D(CX + R * 0.5f, CY - R * 0.35f), R * 0.2f, Claro);
			return;
		}
		case EFlorIcone::RostoFeliz:
		case EFlorIcone::RostoNeutro:
		case EFlorIcone::RostoTriste:
		{
			FlorUI::Circulo(Canvas, CX, CY, R, Base, 20);
			FlorUI::Circulo(Canvas, CX - R * 0.33f, CY - R * 0.2f, R * 0.11f, Contorno, 8);
			FlorUI::Circulo(Canvas, CX + R * 0.33f, CY - R * 0.2f, R * 0.11f, Contorno, 8);
			const float Curva = I == EFlorIcone::RostoFeliz ? 0.18f : (I == EFlorIcone::RostoTriste ? -0.18f : 0.f);
			FlorUI::Linha(Canvas, FVector2D(CX - R * 0.4f, CY + R * 0.3f), FVector2D(CX, CY + R * (0.3f + Curva)), R * 0.12f, Contorno);
			FlorUI::Linha(Canvas, FVector2D(CX, CY + R * (0.3f + Curva)), FVector2D(CX + R * 0.4f, CY + R * 0.3f), R * 0.12f, Contorno);
			return;
		}
		case EFlorIcone::Gasto:
		case EFlorIcone::Faturamento:
		{
			FlorUI::Circulo(Canvas, CX, CY, R, Base, 20);
			const float S = I == EFlorIcone::Faturamento ? -1.f : 1.f;
			FlorUI::Triangulo(Canvas, FVector2D(CX, CY + S * R * 0.6f), FVector2D(CX + R * 0.45f, CY), FVector2D(CX - R * 0.45f, CY), Claro);
			FlorUI::Retangulo(Canvas, CX - R * 0.15f, S > 0.f ? CY - R * 0.5f : CY, R * 0.3f, R * 0.5f, Claro);
			return;
		}
		case EFlorIcone::Raio:
		{
			FlorUI::Triangulo(Canvas, FVector2D(CX + R * 0.35f, CY - R), FVector2D(CX - R * 0.5f, CY + R * 0.15f), FVector2D(CX + R * 0.1f, CY + R * 0.1f), Base);
			FlorUI::Triangulo(Canvas, FVector2D(CX - R * 0.35f, CY + R), FVector2D(CX + R * 0.5f, CY - R * 0.15f), FVector2D(CX - R * 0.1f, CY - R * 0.1f), Base);
			return;
		}
		case EFlorIcone::Flor:
		{
			for (int32 k = 0; k < 5; k++)
			{
				const float A = -0.5f * UE_PI + k * 2.f * UE_PI / 5.f;
				FlorUI::Circulo(Canvas, CX + FMath::Cos(A) * R * 0.5f, CY + FMath::Sin(A) * R * 0.5f, R * 0.42f, Base, 12);
			}
			FlorUI::Circulo(Canvas, CX, CY, R * 0.3f, FlorUI::Amarelo * Tom, 12);
			return;
		}
		default:
			break;
		}
		// Generico: moeda e o resto viram um disco da cor do icone com a inicial (ou "$").
		FlorUI::Circulo(Canvas, CX, CY, R, Contorno, 20);
		FlorUI::Circulo(Canvas, CX, CY, R * 0.86f, Base, 20);
		FString Letra = I == EFlorIcone::Moeda ? FString(TEXT("$")) : FString(FlorUI::NomeIcone(I)).Left(1).ToUpper();
		FlorUI::Texto(Canvas, Letra, CX, CY - T * 0.36f, T * 0.66f, Claro, EFlorAlinha::Centro, false);
	}

	/** Icone adivinhado por palavras (texto antigo e avisos). */
	EFlorIcone UI_IconeDoTexto(const FString& T)
	{
		struct FUIPalavra { const TCHAR* Palavra; EFlorIcone Icone; };
		static const FUIPalavra Palavras[] = {
			{ TEXT("insuficiente"), EFlorIcone::Alerta }, { TEXT("Saldo"), EFlorIcone::Moeda }, { TEXT("R$"), EFlorIcone::Moeda },
			{ TEXT("Venda"), EFlorIcone::Carrinho }, { TEXT("vendeu"), EFlorIcone::Carrinho }, { TEXT("Atacado"), EFlorIcone::Caminhao },
			{ TEXT("ncomenda"), EFlorIcone::Caminhao }, { TEXT("aminhao"), EFlorIcone::Caminhao }, { TEXT("chegou"), EFlorIcone::Caminhao },
			{ TEXT("rrigacao"), EFlorIcone::Gota }, { TEXT("gua"), EFlorIcone::Gota }, { TEXT("umidade"), EFlorIcone::Gota },
			{ TEXT("Hidrometro"), EFlorIcone::Gota }, { TEXT("Reservatorio"), EFlorIcone::Gota }, { TEXT("Valvula"), EFlorIcone::Gota },
			{ TEXT("Filtro"), EFlorIcone::Gota }, { TEXT("Chafariz"), EFlorIcone::Gota }, { TEXT("Torneira"), EFlorIcone::Gota },
			{ TEXT("Motobomba"), EFlorIcone::Raio }, { TEXT("Exaustor"), EFlorIcone::Raio }, { TEXT("kWh"), EFlorIcone::Raio },
			{ TEXT("mudas"), EFlorIcone::Muda }, { TEXT("Muda"), EFlorIcone::Muda }, { TEXT("Substrato"), EFlorIcone::Muda },
			{ TEXT("judante"), EFlorIcone::Pessoa }, { TEXT("tendente"), EFlorIcone::Pessoa }, { TEXT("fila"), EFlorIcone::Pessoa },
			{ TEXT("Cliente"), EFlorIcone::Pessoa }, { TEXT("alvo"), EFlorIcone::Check }, { TEXT("carregado"), EFlorIcone::Check },
			{ TEXT("Velocidade"), EFlorIcone::Velocidade }, { TEXT("morta"), EFlorIcone::Lixeira }, { TEXT("compostagem"), EFlorIcone::Lixeira },
			{ TEXT("uque"), EFlorIcone::Buque }, { TEXT("Lote"), EFlorIcone::Estufa }, { TEXT("stufa"), EFlorIcone::Estufa },
			{ TEXT("Bancada"), EFlorIcone::Estufa }, { TEXT("Vitrine"), EFlorIcone::Vaso }, { TEXT("vaso"), EFlorIcone::Vaso },
			{ TEXT("Caixa"), EFlorIcone::Carrinho }, { TEXT("Geladeira"), EFlorIcone::Neve }, { TEXT("amara"), EFlorIcone::Neve },
			{ TEXT("Porta"), EFlorIcone::Porta }, { TEXT("Gaveta"), EFlorIcone::Caixa }, { TEXT("Engradado"), EFlorIcone::Caixa },
			{ TEXT("Caixote"), EFlorIcone::Caixa }, { TEXT("estoque"), EFlorIcone::Caixa }, { TEXT("Armario"), EFlorIcone::Caixa },
			{ TEXT("Regador"), EFlorIcone::Regador }, { TEXT("folhage"), EFlorIcone::Folha }, { TEXT("Flores"), EFlorIcone::Flor },
			{ TEXT("Mesa"), EFlorIcone::Buque }, { TEXT("Quadro"), EFlorIcone::Lista }, { TEXT("Mural"), EFlorIcone::Lista },
			{ TEXT("Controlador"), EFlorIcone::Termometro }, { TEXT(" C,"), EFlorIcone::Termometro }, { TEXT("graus"), EFlorIcone::Termometro },
			{ TEXT("Saude"), EFlorIcone::Coracao }, { TEXT("Qualidade"), EFlorIcone::Estrela }, { TEXT("Reputacao"), EFlorIcone::Estrela },
			{ TEXT("sede"), EFlorIcone::Alerta }, { TEXT("dias"), EFlorIcone::Relogio }, { TEXT("hora"), EFlorIcone::Relogio },
			{ TEXT("Bem-vindo"), EFlorIcone::Flor }, { TEXT("carregado"), EFlorIcone::Check }, { TEXT("Mire"), EFlorIcone::Info },
		};
		for (const FUIPalavra& P : Palavras)
			if (T.Contains(P.Palavra, ESearchCase::CaseSensitive)) return P.Icone;
		return EFlorIcone::Nenhum;
	}

	/** Tecla de acao valida no texto antigo ("E", "R", "Tab", "Enter", "F5"...). Numero sozinho nao ("Lote 3: ..."). */
	bool UI_EhTecla(const FString& W)
	{
		if (W.Len() == 1) return FChar::IsUpper(W[0]);
		static const TCHAR* Nomes[] = { TEXT("Tab"), TEXT("Enter"), TEXT("Esc"), TEXT("Espaco"), TEXT("Shift"), TEXT("F5"), TEXT("Mouse") };
		for (const TCHAR* N : Nomes)
			if (W == N) return true;
		return false;
	}

	/** Separa "texto  E: verbo   R: outro" em texto + pares (tecla, verbo). */
	FString UI_SepararTeclas(const FString& Linha, TArray<TPair<FString, FString>>& Teclas)
	{
		FString Resto = Linha;
		FString Antes;
		// Procura ": " precedido de uma palavra de tecla.
		TArray<int32> Marcas;   // posicao do inicio da tecla
		for (int32 i = 1; i + 1 < Resto.Len(); i++)
		{
			if (Resto[i] != TEXT(':') || Resto[i + 1] != TEXT(' ')) continue;
			int32 j = i - 1;
			while (j >= 0 && (FChar::IsAlnum(Resto[j]) || Resto[j] == TEXT('-'))) j--;
			const FString Palavra = Resto.Mid(j + 1, i - j - 1);
			if (!Palavra.IsEmpty() && UI_EhTecla(Palavra) && (j < 0 || Resto[j] == TEXT(' '))) Marcas.Add(j + 1);
		}
		if (Marcas.Num() == 0) return Linha;
		Antes = Resto.Left(Marcas[0]).TrimStartAndEnd();
		for (int32 k = 0; k < Marcas.Num(); k++)
		{
			const int32 Fim = (k + 1 < Marcas.Num()) ? Marcas[k + 1] : Resto.Len();
			const FString Pedaco = Resto.Mid(Marcas[k], Fim - Marcas[k]).TrimStartAndEnd();
			FString Tecla, Verbo;
			if (Pedaco.Split(TEXT(": "), &Tecla, &Verbo))
			{
				Verbo.TrimStartAndEndInline();
				if (Verbo.Len() > 0) Verbo[0] = FChar::ToUpper(Verbo[0]);
				Teclas.Add(TPair<FString, FString>(Tecla, Verbo));
			}
		}
		return Antes;
	}

	FString UI_Limpo(const FString& T)
	{
		return T.Replace(TEXT("|"), TEXT("/")).Replace(TEXT("\n"), TEXT(" "));
	}

	FString UI_CorHex(const FLinearColor& C)
	{
		return C.ToFColor(true).ToHex();
	}

	FLinearColor UI_LerCor(const FString& H)
	{
		return FLinearColor(FColor::FromHex(H));
	}

	TArray<FString> UI_Quebrar(UCanvas* Canvas, const FString& T, float Tam, float LargMax)
	{
		TArray<FString> Linhas;
		TArray<FString> Palavras;
		T.ParseIntoArray(Palavras, TEXT(" "), true);
		FString Atual;
		for (const FString& P : Palavras)
		{
			const FString Teste = Atual.IsEmpty() ? P : Atual + TEXT(" ") + P;
			if (!Atual.IsEmpty() && FlorUI::Largura(Canvas, Teste, Tam) > LargMax)
			{
				Linhas.Add(Atual);
				Atual = P;
			}
			else Atual = Teste;
		}
		if (!Atual.IsEmpty()) Linhas.Add(Atual);
		return Linhas;
	}
}

// ======================= paleta =======================

namespace FlorUI
{
	FLinearColor Hex(const TCHAR* Codigo, float Alfa)
	{
		FLinearColor C(FColor::FromHex(Codigo));
		C.A = Alfa;
		return C;
	}

	FLinearColor ComAlfa(const FLinearColor& C, float Alfa)
	{
		return FLinearColor(C.R, C.G, C.B, Alfa);
	}

	const FLinearColor Verde = Hex(TEXT("#2e8b57"));
	const FLinearColor VerdeEscuro = Hex(TEXT("#1f5e43"));
	const FLinearColor VerdeClaro = Hex(TEXT("#8fd19e"));
	const FLinearColor Creme = Hex(TEXT("#fff6e3"));
	const FLinearColor CremeEscuro = Hex(TEXT("#efe0c2"));
	const FLinearColor Coral = Hex(TEXT("#ff6f61"));
	const FLinearColor Vermelho = Hex(TEXT("#e5484d"));
	const FLinearColor Amarelo = Hex(TEXT("#ffc93c"));
	const FLinearColor Laranja = Hex(TEXT("#ff9f43"));
	const FLinearColor Azul = Hex(TEXT("#3fa9f5"));
	const FLinearColor Roxo = Hex(TEXT("#9b7fd1"));
	const FLinearColor Rosa = Hex(TEXT("#f78fb3"));
	const FLinearColor Tinta = Hex(TEXT("#23302a"));
	const FLinearColor Cinza = Hex(TEXT("#8a948f"));
	const FLinearColor Branco = FLinearColor::White;
	const FLinearColor Painel = Hex(TEXT("#16231d"), 0.86f);
	const FLinearColor Sombra = FLinearColor(0.f, 0.f, 0.f, 0.35f);

	float Escala(const UCanvas* Canvas)
	{
		return Canvas ? FMath::Max(0.6f, Canvas->ClipY / 1080.f) : 1.f;
	}

	// ======================= formas =======================

	void Retangulo(UCanvas* Canvas, float X, float Y, float W, float H, const FLinearColor& Cor)
	{
		if (!Canvas || W <= 0.f || H <= 0.f) return;
		TArray<FCanvasUVTri> Tris;
		UI_Tri(Tris, FVector2D(X, Y), FVector2D(X + W, Y), FVector2D(X + W, Y + H), Cor);
		UI_Tri(Tris, FVector2D(X, Y), FVector2D(X + W, Y + H), FVector2D(X, Y + H), Cor);
		UI_Desenhar(Canvas, Tris);
	}

	void Circulo(UCanvas* Canvas, float CX, float CY, float Raio, const FLinearColor& Cor, int32 Lados)
	{
		if (!Canvas || Raio <= 0.f) return;
		TArray<FVector2D> P;
		Lados = FMath::Max(6, Lados);
		for (int32 i = 0; i < Lados; i++)
		{
			const float A = 2.f * UE_PI * i / Lados;
			P.Add(FVector2D(CX + FMath::Cos(A) * Raio, CY + FMath::Sin(A) * Raio));
		}
		UI_Leque(Canvas, FVector2D(CX, CY), P, Cor);
	}

	void Anel(UCanvas* Canvas, float CX, float CY, float Raio, float Espessura, const FLinearColor& Cor, float Fracao, int32 Lados)
	{
		if (!Canvas || Raio <= 0.f || Fracao <= 0.f) return;
		Fracao = FMath::Min(Fracao, 1.f);
		const int32 N = FMath::Max(2, FMath::CeilToInt(Lados * Fracao));
		const float R0 = FMath::Max(0.f, Raio - Espessura);
		TArray<FCanvasUVTri> Tris;
		for (int32 i = 0; i < N; i++)
		{
			const float A0 = -0.5f * UE_PI + 2.f * UE_PI * Fracao * i / N;
			const float A1 = -0.5f * UE_PI + 2.f * UE_PI * Fracao * (i + 1) / N;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			const FVector2D C(CX, CY);
			UI_Tri(Tris, C + D0 * R0, C + D0 * Raio, C + D1 * Raio, Cor);
			UI_Tri(Tris, C + D0 * R0, C + D1 * Raio, C + D1 * R0, Cor);
		}
		UI_Desenhar(Canvas, Tris);
	}

	void RetanguloRedondo(UCanvas* Canvas, float X, float Y, float W, float H, float Raio, const FLinearColor& Cor)
	{
		if (!Canvas || W <= 0.f || H <= 0.f) return;
		TArray<FVector2D> P;
		UI_PontosRedondos(P, X, Y, W, H, Raio);
		UI_Leque(Canvas, FVector2D(X + W * 0.5f, Y + H * 0.5f), P, Cor);
	}

	void Triangulo(UCanvas* Canvas, const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Cor)
	{
		TArray<FCanvasUVTri> Tris;
		UI_Tri(Tris, A, B, C, Cor);
		UI_Desenhar(Canvas, Tris);
	}

	void Linha(UCanvas* Canvas, const FVector2D& A, const FVector2D& B, float Espessura, const FLinearColor& Cor)
	{
		const FVector2D D = B - A;
		const float L = D.Size();
		if (!Canvas || L < 0.01f) return;
		const FVector2D N = FVector2D(-D.Y, D.X) / L * (Espessura * 0.5f);
		TArray<FCanvasUVTri> Tris;
		UI_Tri(Tris, A + N, B + N, B - N, Cor);
		UI_Tri(Tris, A + N, B - N, A - N, Cor);
		UI_Desenhar(Canvas, Tris);
		// Pontas redondas (tracos grossos de icone ficam mais bonitos).
		if (Espessura > 3.f)
		{
			Circulo(Canvas, A.X, A.Y, Espessura * 0.5f, Cor, 8);
			Circulo(Canvas, B.X, B.Y, Espessura * 0.5f, Cor, 8);
		}
	}

	void Cartao(UCanvas* Canvas, float X, float Y, float W, float H, const FLinearColor& Fundo, const FLinearColor& Borda, float Raio, bool bSombra)
	{
		const float S = Escala(Canvas);
		const float R = Raio * S;
		if (bSombra) RetanguloRedondo(Canvas, X + 2.f * S, Y + 4.f * S, W, H, R, ComAlfa(Sombra, Sombra.A * Fundo.A));
		if (Borda.A > 0.f)
		{
			const float B = 2.f * S;
			RetanguloRedondo(Canvas, X - B, Y - B, W + 2.f * B, H + 2.f * B, R + B, Borda);
		}
		RetanguloRedondo(Canvas, X, Y, W, H, R, Fundo);
	}

	void Barra(UCanvas* Canvas, float X, float Y, float W, float H, float Nivel, const FLinearColor& Cheia, const FLinearColor& Trilho, bool bMarcas)
	{
		Nivel = FMath::Clamp(Nivel, 0.f, 1.f);
		RetanguloRedondo(Canvas, X, Y, W, H, H * 0.5f, Trilho);
		if (Nivel > 0.f)
		{
			const float WC = FMath::Max(H, W * Nivel);
			RetanguloRedondo(Canvas, X, Y, WC, H, H * 0.5f, Cheia);
			// Brilho em cima (aspecto de "pilula" de jogo).
			RetanguloRedondo(Canvas, X + H * 0.3f, Y + H * 0.15f, FMath::Max(0.f, WC - H * 0.6f), H * 0.28f, H * 0.14f, FLinearColor(1.f, 1.f, 1.f, 0.28f * Cheia.A));
		}
		if (bMarcas)
			for (int32 k = 1; k < 4; k++)
				Retangulo(Canvas, X + W * k / 4.f - 0.75f, Y + H * 0.2f, 1.5f, H * 0.6f, FLinearColor(0.f, 0.f, 0.f, 0.25f));
	}

	// ======================= texto =======================

	FVector2D Medir(UCanvas* Canvas, const FString& T, float Tamanho)
	{
		UFont* Fonte = UI_Fonte();
		if (!Canvas || !Fonte || T.IsEmpty()) return FVector2D(0.f, Tamanho);
		const float E = Tamanho / UI_AlturaFonte(Canvas, Fonte);
		const FVector2D R = Canvas->K2_TextSize(Fonte, T, FVector2D(E, E));
		return FVector2D(R.X, Tamanho);
	}

	float Largura(UCanvas* Canvas, const FString& T, float Tamanho)
	{
		return static_cast<float>(Medir(Canvas, T, Tamanho).X);
	}

	float Texto(UCanvas* Canvas, const FString& T, float X, float Y, float Tamanho, const FLinearColor& Cor, EFlorAlinha Alinha, bool bSombra)
	{
		UFont* Fonte = UI_Fonte();
		if (!Canvas || !Fonte || T.IsEmpty()) return 0.f;
		const float E = Tamanho / UI_AlturaFonte(Canvas, Fonte);
		const float W = static_cast<float>(Canvas->K2_TextSize(Fonte, T, FVector2D(E, E)).X);
		const float X0 = Alinha == EFlorAlinha::Centro ? X - W * 0.5f : (Alinha == EFlorAlinha::Direita ? X - W : X);
		FCanvasTextItem Item(FVector2D(X0, Y), FText::FromString(T), Fonte, Cor);
		Item.Scale = FVector2D(E, E);
		Item.BlendMode = SE_BLEND_Translucent;
		if (bSombra)
		{
			const float D = FMath::Max(1.f, Tamanho * 0.07f);
			Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.6f * Cor.A), FVector2D(D, D));
		}
		Canvas->DrawItem(Item);
		return W;
	}

	TArray<FString> Quebrar(UCanvas* Canvas, const FString& T, float Tamanho, float LargMax)
	{
		return UI_Quebrar(Canvas, T, Tamanho, LargMax);
	}

	FString Caber(UCanvas* Canvas, const FString& T, float Tamanho, float LargMax)
	{
		if (Largura(Canvas, T, Tamanho) <= LargMax) return T;
		FString R = T;
		while (R.Len() > 1 && Largura(Canvas, R + TEXT("..."), Tamanho) > LargMax) R.LeftChopInline(1);
		return R.TrimEnd() + TEXT("...");
	}

	FString Reais(float Valor, bool bSinal)
	{
		const int64 Centavos = FMath::RoundToInt64(FMath::Abs(Valor) * 100.0);
		const int64 Inteiro = Centavos / 100;
		FString Milhar = FString::Printf(TEXT("%lld"), Inteiro);
		for (int32 i = Milhar.Len() - 3; i > 0; i -= 3) Milhar.InsertAt(i, TEXT('.'));
		const FString T = FString::Printf(TEXT("R$ %s,%02lld"), *Milhar, Centavos % 100);
		if (Valor < 0.f && Centavos > 0) return TEXT("-") + T;
		return bSinal ? TEXT("+") + T : T;
	}

	FString ReaisCurto(float Valor)
	{
		const float A = FMath::Abs(Valor);
		const TCHAR* Sinal = Valor < 0.f ? TEXT("-") : TEXT("");
		if (A >= 1000000.f) return FString::Printf(TEXT("%sR$ %.1f mi"), Sinal, A / 1000000.f).Replace(TEXT("."), TEXT(","));
		if (A >= 10000.f) return FString::Printf(TEXT("%sR$ %.1f mil"), Sinal, A / 1000.f).Replace(TEXT("."), TEXT(","));
		return FString::Printf(TEXT("%sR$ %d"), Sinal, FMath::RoundToInt(A));
	}

	FString Hora(int32 Minuto)
	{
		const int32 M = ((Minuto % 1440) + 1440) % 1440;
		return FString::Printf(TEXT("%02d:%02d"), M / 60, M % 60);
	}

	// ======================= icones e componentes =======================

	const TCHAR* NomeIcone(EFlorIcone I)
	{
		const int32 K = static_cast<int32>(I);
		return (K >= 0 && K < static_cast<int32>(EFlorIcone::Num)) ? UI_NOMES[K] : TEXT("");
	}

	EFlorIcone IconePorNome(const FString& Nome)
	{
		for (int32 k = 1; k < static_cast<int32>(EFlorIcone::Num); k++)
			if (Nome == UI_NOMES[k]) return static_cast<EFlorIcone>(k);
		return EFlorIcone::Nenhum;
	}

	FLinearColor CorIcone(EFlorIcone I)
	{
		switch (I)
		{
		case EFlorIcone::Moeda: case EFlorIcone::Estrela: case EFlorIcone::Sol: case EFlorIcone::Raio:
		case EFlorIcone::RostoFeliz: case EFlorIcone::RostoNeutro: return Amarelo;
		case EFlorIcone::RostoTriste: return Laranja;
		case EFlorIcone::Gota: case EFlorIcone::Regador: case EFlorIcone::Neve: case EFlorIcone::Termometro: return Azul;
		case EFlorIcone::Gasto: case EFlorIcone::Alerta: return Vermelho;
		case EFlorIcone::Faturamento: case EFlorIcone::Check: case EFlorIcone::Folha: case EFlorIcone::Muda:
		case EFlorIcone::Estufa: return Verde;
		case EFlorIcone::Flor: case EFlorIcone::Buque: case EFlorIcone::Coracao: return Rosa;
		case EFlorIcone::Lixeira: return Coral;
		case EFlorIcone::Vaso: case EFlorIcone::Caixa: case EFlorIcone::Porta: return Hex(TEXT("#c98a5a"));
		case EFlorIcone::Caminhao: case EFlorIcone::Velocidade: return Laranja;
		case EFlorIcone::Lua: case EFlorIcone::Telefone: case EFlorIcone::Grafico: return Roxo;
		case EFlorIcone::Nota: case EFlorIcone::Cartao: case EFlorIcone::Carrinho: return Hex(TEXT("#5fbf7f"));
		default: return Hex(TEXT("#9fb3a8"));
		}
	}

	void Icone(UCanvas* Canvas, EFlorIcone I, float CX, float CY, float Tamanho, const FLinearColor& Tom)
	{
		const int32 K = static_cast<int32>(I);
		if (!Canvas || K <= 0 || K >= static_cast<int32>(EFlorIcone::Num) || Tamanho <= 0.f) return;
		if (!UI_Tentou[K])
		{
			UI_Tentou[K] = true;
			const FString Caminho = FString::Printf(TEXT("/Game/Floricultura/UI/T_UI_%s.T_UI_%s"), UI_NOMES[K], UI_NOMES[K]);
			UI_Texturas[K] = LoadObject<UTexture2D>(nullptr, *Caminho, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (UI_Texturas[K]) UI_Texturas[K]->AddToRoot();   // pequeno e usado o jogo todo: nunca coleta
		}
		UTexture2D* Tex = UI_Texturas[K];
		if (Tex && Tex->GetResource())
		{
			FCanvasTileItem Item(FVector2D(CX - Tamanho * 0.5f, CY - Tamanho * 0.5f), Tex->GetResource(), FVector2D(Tamanho, Tamanho), Tom);
			Item.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Item);
			return;
		}
		UI_IconeReserva(Canvas, I, CX, CY, Tamanho, Tom);
	}

	float Tecla(UCanvas* Canvas, const FString& Letra, float X, float Y, float Tamanho)
	{
		const float H = Tamanho * 1.5f;
		const float TL = Largura(Canvas, Letra, Tamanho);
		const float W = FMath::Max(H, TL + Tamanho * 0.9f);
		const float R = H * 0.22f;
		RetanguloRedondo(Canvas, X, Y + H * 0.1f, W, H, R, Hex(TEXT("#b8a98c")));    // lado de baixo (3D)
		RetanguloRedondo(Canvas, X, Y, W, H * 0.92f, R, Creme);
		RetanguloRedondo(Canvas, X + H * 0.08f, Y + H * 0.06f, W - H * 0.16f, H * 0.3f, R * 0.6f, FLinearColor(1.f, 1.f, 1.f, 0.6f));
		Texto(Canvas, Letra, X + W * 0.5f, Y + (H * 0.92f - Tamanho) * 0.5f - Tamanho * 0.06f, Tamanho, Tinta, EFlorAlinha::Centro, false);
		return W;
	}

	float Acao(UCanvas* Canvas, const FString& Letra, const FString& Verbo, float X, float Y, float Tamanho, const FLinearColor& Cor)
	{
		const float WT = Tecla(Canvas, Letra, X, Y, Tamanho);
		const float H = Tamanho * 1.5f;
		const float Gap = Tamanho * 0.4f;
		const float TV = Texto(Canvas, Verbo, X + WT + Gap, Y + (H - Tamanho) * 0.5f - Tamanho * 0.05f, Tamanho, Cor);
		return WT + Gap + TV;
	}

	float LarguraSelo(UCanvas* Canvas, const FString& T, float Tamanho, EFlorIcone I)
	{
		const float H = Tamanho * 1.5f;
		const float WI = I != EFlorIcone::Nenhum ? H * 0.85f : 0.f;
		return Largura(Canvas, T, Tamanho) + H * 0.8f + WI;
	}

	float Selo(UCanvas* Canvas, const FString& T, float X, float Y, float Tamanho, const FLinearColor& Fundo, const FLinearColor& CorTexto, EFlorIcone I)
	{
		const float H = Tamanho * 1.5f;
		const float W = LarguraSelo(Canvas, T, Tamanho, I);
		RetanguloRedondo(Canvas, X, Y, W, H, H * 0.5f, Fundo);
		float XT = X + H * 0.4f;
		if (I != EFlorIcone::Nenhum)
		{
			Icone(Canvas, I, XT + H * 0.32f, Y + H * 0.5f, H * 0.78f);
			XT += H * 0.85f;
		}
		Texto(Canvas, T, XT, Y + (H - Tamanho) * 0.5f - Tamanho * 0.05f, Tamanho, CorTexto, EFlorAlinha::Esquerda, false);
		return W;
	}

	float Valor(UCanvas* Canvas, EFlorIcone I, const FString& T, float X, float Y, float Tamanho, const FLinearColor& Cor)
	{
		const float H = Tamanho * 1.3f;
		float XT = X;
		if (I != EFlorIcone::Nenhum)
		{
			Icone(Canvas, I, X + H * 0.5f, Y + H * 0.5f, H);
			XT += H + Tamanho * 0.25f;
		}
		return XT - X + Texto(Canvas, T, XT, Y + (H - Tamanho) * 0.5f - Tamanho * 0.05f, Tamanho, Cor);
	}

	EFlorIcone IconeHumor(float Humor)
	{
		return Humor > 0.25f ? EFlorIcone::RostoFeliz : (Humor < -0.25f ? EFlorIcone::RostoTriste : EFlorIcone::RostoNeutro);
	}

	FLinearColor CorNivel(float Nivel)
	{
		Nivel = FMath::Clamp(Nivel, 0.f, 1.f);
		return Nivel < 0.5f ? FLinearColor::LerpUsingHSV(Vermelho, Amarelo, Nivel * 2.f) : FLinearColor::LerpUsingHSV(Amarelo, Verde, (Nivel - 0.5f) * 2.f);
	}

	FLinearColor CorSemaforo(EFlorSemaforo S)
	{
		return S == EFlorSemaforo::Urgente ? Vermelho : (S == EFlorSemaforo::Atencao ? Amarelo : Verde);
	}

	EFlorIcone IconeSemaforo(EFlorSemaforo S)
	{
		return S == EFlorSemaforo::Bom ? EFlorIcone::Check : EFlorIcone::Alerta;
	}

	// ======================= proximo passo e destaque =======================

	void ProximoPasso(const UObject* ContextoMundo, const FFlorPasso& Passo)
	{
		UI_Passo = Passo;
		UI_PassoMundo = ContextoMundo ? ContextoMundo->GetWorld() : nullptr;
		UI_bPasso = true;
	}

	void LimparProximoPasso()
	{
		UI_bPasso = false;
		UI_PassoMundo = nullptr;
	}

	const FFlorPasso* PassoAtual(const UObject* ContextoMundo)
	{
		if (!UI_bPasso || !ContextoMundo) return nullptr;
		const UWorld* W = ContextoMundo->GetWorld();
		return (W && UI_PassoMundo.Get() == W) ? &UI_Passo : nullptr;
	}

	FVector2D DesenharPasso(UCanvas* Canvas, const FFlorPasso& Passo, float X, float Y, float Agora)
	{
		if (!Canvas) return FVector2D::ZeroVector;
		const float S = Escala(Canvas);
		FFlorCartao C;
		C.Titulo(EFlorIcone::Estrela, TEXT("Proximo passo"));
		C.Passo(Passo.Cor, Passo.Titulo, Passo.Icone);
		if (!Passo.Texto.IsEmpty()) C.Sub(Passo.Texto);
		if (Passo.Progresso >= 0.f) C.Barra(EFlorIcone::Check, TEXT("Feito"), Passo.Progresso, VerdeClaro);
		if (!Passo.Tecla.IsEmpty()) C.Tecla(Passo.Tecla, Passo.Verbo.IsEmpty() ? FString(TEXT("Fazer")) : Passo.Verbo);
		const float LargMax = 380.f * S;
		const FVector2D Tam = C.Medir(Canvas, S, LargMax);
		// Borda pulsando na cor do semaforo: chama o olho sem piscar a tela toda.
		const float Onda = 0.5f + 0.5f * FMath::Sin(Agora * 4.f);
		const float B = (3.f + 2.f * Onda) * S;
		RetanguloRedondo(Canvas, X - B, Y - B, static_cast<float>(Tam.X) + 2.f * B, static_cast<float>(Tam.Y) + 2.f * B, (RAIO_CARTAO + 4.f) * S, ComAlfa(CorSemaforo(Passo.Cor), 0.35f + 0.35f * Onda));
		return C.Desenhar(Canvas, X, Y, S, LargMax);
	}

	void DestacarNoMundo(UCanvas* Canvas, APlayerController* PC, const FVector& PosMundo, const FString& Rotulo, const FLinearColor& Cor, float Agora)
	{
		if (!Canvas || !PC) return;
		const float S = Escala(Canvas);
		const float W = Canvas->ClipX, H = Canvas->ClipY;
		FVector Olho;
		FRotator Giro;
		PC->GetPlayerViewPoint(Olho, Giro);
		const FVector Dir = PosMundo - Olho;
		const bool bFrente = FVector::DotProduct(Dir, Giro.Vector()) > 1.f;
		FVector2D Tela(0.f, 0.f);
		const bool bProjetou = bFrente && PC->ProjectWorldLocationToScreen(PosMundo, Tela, false);
		const float Margem = 50.f * S;
		const float Onda = 0.5f + 0.5f * FMath::Sin(Agora * 5.f);
		if (bProjetou && Tela.X > Margem && Tela.X < W - Margem && Tela.Y > Margem && Tela.Y < H - Margem)
		{
			// Na tela: anel que pulsa, ponto no meio e o rotulo em cima.
			const float CX = static_cast<float>(Tela.X), CY = static_cast<float>(Tela.Y);
			Anel(Canvas, CX, CY, (22.f + 8.f * Onda) * S, 4.f * S, ComAlfa(Cor, 0.5f + 0.5f * Onda));
			Anel(Canvas, CX, CY, 12.f * S, 3.f * S, ComAlfa(Branco, 0.9f));
			Circulo(Canvas, CX, CY, 4.f * S, Cor, 12);
			if (!Rotulo.IsEmpty())
			{
				const float Tam = TAM_PEQUENO * S;
				const float WS = LarguraSelo(Canvas, Rotulo, Tam);
				Selo(Canvas, Rotulo, CX - WS * 0.5f, CY - 34.f * S - Tam * 1.5f - 6.f * S * Onda, Tam, ComAlfa(Painel, 0.95f), Creme);
			}
			return;
		}
		// Fora da tela ou atras: seta na borda apontando para o lado do alvo (no plano da camera).
		const FQuat Q = Giro.Quaternion();
		const FVector Direita = Q.GetRightVector();
		const FVector Cima = Q.GetUpVector();
		FVector2D D(FVector::DotProduct(Dir, Direita), -FVector::DotProduct(Dir, Cima));
		if (bProjetou && !bFrente) D = -D;
		if (bProjetou && bFrente) D = FVector2D(Tela.X - W * 0.5f, Tela.Y - H * 0.5f);
		if (D.Size() < 0.001f) D = FVector2D(0.f, 1.f);
		D = D / D.Size();
		const float RX = W * 0.5f - Margem, RY = H * 0.5f - Margem;
		const float Fator = FMath::Min(RX / FMath::Max(0.001f, static_cast<float>(FMath::Abs(D.X))), RY / FMath::Max(0.001f, static_cast<float>(FMath::Abs(D.Y))));
		const FVector2D P(W * 0.5f + D.X * Fator, H * 0.5f + D.Y * Fator);
		const FVector2D N(-D.Y, D.X);
		const float L = (26.f + 6.f * Onda) * S;
		Circulo(Canvas, static_cast<float>(P.X - D.X * L * 0.4f), static_cast<float>(P.Y - D.Y * L * 0.4f), L * 0.75f, ComAlfa(Painel, 0.9f), 20);
		Triangulo(Canvas, P + D * (L * 0.5), P - D * (L * 0.5) + N * (L * 0.45), P - D * (L * 0.5) - N * (L * 0.45), Cor);
		if (!Rotulo.IsEmpty())
		{
			const float Tam = TAM_PEQUENO * S;
			const float WS = LarguraSelo(Canvas, Rotulo, Tam);
			const float XS = FMath::Clamp(static_cast<float>(P.X - D.X * L * 2.2f) - WS * 0.5f, 8.f * S, W - WS - 8.f * S);
			const float YS = FMath::Clamp(static_cast<float>(P.Y - D.Y * L * 2.2f) - Tam * 0.75f, 8.f * S, H - Tam * 1.5f - 8.f * S);
			Selo(Canvas, Rotulo, XS, YS, Tam, ComAlfa(Painel, 0.95f), Creme);
		}
	}

	// ======================= avisos =======================

	FString Aviso(EFlorIcone I, const FString& Msg)
	{
		return FString(UI_AVISO_INI) + NomeIcone(I) + UI_AVISO_FIM + Msg;
	}

	EFlorIcone LerAviso(const FString& Bruto, FString& Saida)
	{
		if (Bruto.StartsWith(UI_AVISO_INI))
		{
			const int32 Fim = Bruto.Find(UI_AVISO_FIM, ESearchCase::CaseSensitive, ESearchDir::FromStart, 2);
			if (Fim != INDEX_NONE)
			{
				Saida = Bruto.Mid(Fim + 2);
				const EFlorIcone I = IconePorNome(Bruto.Mid(2, Fim - 2));
				return I != EFlorIcone::Nenhum ? I : EFlorIcone::Info;
			}
		}
		Saida = Bruto;
		const EFlorIcone I = UI_IconeDoTexto(Bruto);
		return I != EFlorIcone::Nenhum ? I : EFlorIcone::Info;
	}

	// ======================= acoes por tag =======================

	const TCHAR* NomeAcao(EFlorAcao A)
	{
		switch (A)
		{
		case EFlorAcao::Caixa: return TEXT("caixa");
		case EFlorAcao::Buque: return TEXT("buque");
		case EFlorAcao::Lote: return TEXT("lote");
		case EFlorAcao::Irrigacao: return TEXT("irrigacao");
		case EFlorAcao::Mural: return TEXT("mural");
		default: return TEXT("");
		}
	}

	EFlorAcao AcaoDaDica(const FString& Dica)
	{
		if (FFlorCartao::EhCartao(Dica))
		{
			// So a tag conta (o texto do cartao pode ter qualquer palavra).
			int32 Pos = Dica.Find(TEXT("\nA|"), ESearchCase::CaseSensitive);
			if (Pos == INDEX_NONE) return EFlorAcao::Nenhuma;
			FString Tag = Dica.Mid(Pos + 3);
			int32 Fim = INDEX_NONE;
			if (Tag.FindChar(TEXT('\n'), Fim)) Tag = Tag.Left(Fim);
			for (int32 k = 1; k < static_cast<int32>(EFlorAcao::Num); k++)
				if (Tag == NomeAcao(static_cast<EFlorAcao>(k))) return static_cast<EFlorAcao>(k);
			return EFlorAcao::Nenhuma;
		}
		// Texto antigo: os mesmos testes de antes, na mesma ordem.
		if (Dica.Contains(TEXT("Caixa"))) return EFlorAcao::Caixa;
		if (Dica.Contains(TEXT("buque"))) return EFlorAcao::Buque;
		if (Dica.Contains(TEXT("Lote"))) return EFlorAcao::Lote;
		if (Dica.Contains(TEXT("rrigacao"))) return EFlorAcao::Irrigacao;
		return EFlorAcao::Nenhuma;
	}

	float DesenharDica(UCanvas* Canvas, const FString& Dica, float X, float Y)
	{
		if (!Canvas || Dica.IsEmpty()) return 0.f;
		const FFlorCartao C = FFlorCartao::Ler(Dica);
		return static_cast<float>(C.Desenhar(Canvas, X, Y, Escala(Canvas)).Y);
	}
}

// ======================= cartao =======================

FFlorCartao& FFlorCartao::Titulo(EFlorIcone I, const FString& T)
{
	FItem It;
	It.Tipo = 'T';
	It.Icone = I;
	It.Texto = T;
	Itens.Add(It);
	return *this;
}

FFlorCartao& FFlorCartao::Sub(const FString& T)
{
	FItem It;
	It.Tipo = 'S';
	It.Texto = T;
	Itens.Add(It);
	return *this;
}

FFlorCartao& FFlorCartao::Passo(EFlorSemaforo Cor, const FString& T, EFlorIcone I)
{
	FItem It;
	It.Tipo = 'P';
	It.Icone = I != EFlorIcone::Nenhum ? I : FlorUI::IconeSemaforo(Cor);
	It.Texto = T;
	It.Cor = FlorUI::CorSemaforo(Cor);
	It.bCor = true;
	Itens.Add(It);
	return *this;
}

FFlorCartao& FFlorCartao::Barra(EFlorIcone I, const FString& Rotulo, float Valor01, const FLinearColor& Cor)
{
	FItem It;
	It.Tipo = 'B';
	It.Icone = I;
	It.Extra = Rotulo;
	It.Numero = FMath::Clamp(Valor01, 0.f, 1.f);
	It.Cor = Cor;
	It.bCor = true;
	Itens.Add(It);
	return *this;
}

FFlorCartao& FFlorCartao::Barra(EFlorIcone I, const FString& Rotulo, float Valor01)
{
	Barra(I, Rotulo, Valor01, FlorUI::CorNivel(Valor01));
	return *this;
}

FFlorCartao& FFlorCartao::Valor(EFlorIcone I, const FString& T)
{
	FItem It;
	It.Tipo = 'V';
	It.Icone = I;
	It.Texto = T;
	Itens.Add(It);
	return *this;
}

FFlorCartao& FFlorCartao::Valor(EFlorIcone I, const FString& T, const FLinearColor& Cor)
{
	Valor(I, T);
	Itens.Last().Cor = Cor;
	Itens.Last().bCor = true;
	return *this;
}

FFlorCartao& FFlorCartao::Selo(const FString& T, const FLinearColor& Cor, EFlorIcone I)
{
	FItem It;
	It.Tipo = 'G';
	It.Icone = I;
	It.Texto = T;
	It.Cor = Cor;
	It.bCor = true;
	Itens.Add(It);
	return *this;
}

FFlorCartao& FFlorCartao::Linha(EFlorIcone I, const FString& T)
{
	FItem It;
	It.Tipo = 'L';
	It.Icone = I;
	It.Texto = T;
	Itens.Add(It);
	return *this;
}

FFlorCartao& FFlorCartao::Linha(EFlorIcone I, const FString& T, const FLinearColor& Cor)
{
	Linha(I, T);
	Itens.Last().Cor = Cor;
	Itens.Last().bCor = true;
	return *this;
}

FFlorCartao& FFlorCartao::Tecla(const FString& Letra, const FString& Verbo)
{
	FItem It;
	It.Tipo = 'K';
	It.Texto = Letra;
	It.Extra = Verbo;
	Itens.Add(It);
	return *this;
}

FFlorCartao& FFlorCartao::Acao(EFlorAcao A)
{
	FItem It;
	It.Tipo = 'A';
	It.Texto = FlorUI::NomeAcao(A);
	Itens.Add(It);
	return *this;
}

FString FFlorCartao::ToString() const
{
	FString S = UI_PREFIXO;
	for (const FItem& It : Itens)
	{
		S += FString::Printf(TEXT("\n%c|%s|%s|%s|%.3f|%s"), It.Tipo, FlorUI::NomeIcone(It.Icone), *UI_Limpo(It.Texto), *UI_Limpo(It.Extra),
			It.Numero, It.bCor ? *UI_CorHex(It.Cor) : TEXT(""));
	}
	return S;
}

FFlorCartao FFlorCartao::Ler(const FString& Dica)
{
	FFlorCartao C;
	TArray<FString> Linhas;
	Dica.ParseIntoArrayLines(Linhas, true);
	if (EhCartao(Dica))
	{
		for (int32 i = 1; i < Linhas.Num(); i++)
		{
			TArray<FString> P;
			Linhas[i].ParseIntoArray(P, TEXT("|"), false);
			if (P.Num() < 6 || P[0].Len() != 1) continue;
			FItem It;
			It.Tipo = P[0][0];
			It.Icone = FlorUI::IconePorNome(P[1]);
			It.Texto = P[2];
			It.Extra = P[3];
			It.Numero = FCString::Atof(*P[4]);
			It.bCor = !P[5].IsEmpty();
			if (It.bCor) It.Cor = UI_LerCor(P[5]);
			C.Itens.Add(It);
		}
		return C;
	}
	// Texto antigo: 1a linha = titulo (+ chips separados por "|"), demais = linhas, "X: verbo" = teclas.
	TArray<TPair<FString, FString>> Teclas;
	bool bTitulo = false;
	for (const FString& Bruta : Linhas)
	{
		const FString Limpa = UI_SepararTeclas(Bruta, Teclas);
		if (Limpa.IsEmpty()) continue;
		TArray<FString> Partes;
		Limpa.ParseIntoArray(Partes, TEXT("|"), true);
		for (int32 k = 0; k < Partes.Num(); k++)
		{
			const FString P = Partes[k].TrimStartAndEnd();
			if (P.IsEmpty()) continue;
			if (!bTitulo)
			{
				C.Titulo(UI_IconeDoTexto(P), P);
				bTitulo = true;
			}
			else if (Partes.Num() > 1) C.Valor(UI_IconeDoTexto(P), P);
			else C.Linha(UI_IconeDoTexto(P), P);
		}
	}
	for (const TPair<FString, FString>& T : Teclas) C.Tecla(T.Key, T.Value);
	return C;
}

namespace
{
	/** Largura do cartao: o maior conteudo (titulo, linhas, fila de chips/selos/teclas) + margens. */
	float UI_LarguraCartao(const FFlorCartao& C, UCanvas* Canvas, float S, float LarguraMax)
	{
		const float Pad = UI_PAD * S;
		float W = 0.f;
		for (const FFlorCartao::FItem& It : C.Itens)
		{
			switch (It.Tipo)
			{
			case 'T': W = FMath::Max(W, UI_ICONE_TITULO * S + 10.f * S + FlorUI::Largura(Canvas, It.Texto, FlorUI::TAM_TITULO * S)); break;
			case 'S': W = FMath::Max(W, FlorUI::Largura(Canvas, It.Texto, FlorUI::TAM_PEQUENO * S)); break;
			case 'B': W = FMath::Max(W, 300.f * S); break;
			case 'P': W = FMath::Max(W, 50.f * S + FlorUI::Largura(Canvas, It.Texto, FlorUI::TAM_TEXTO * S)); break;
			case 'L': W = FMath::Max(W, UI_ICONE_LINHA * S + 8.f * S + FlorUI::Largura(Canvas, It.Texto, FlorUI::TAM_TEXTO * S)); break;
			default: break;
			}
		}
		// Linhas de itens lado a lado (chips, selos, teclas): soma ate quebrar no maximo.
		float Fila = 0.f;
		TCHAR TipoFila = 0;
		for (const FFlorCartao::FItem& It : C.Itens)
		{
			float WI = 0.f;
			if (It.Tipo == 'V') WI = (It.Icone != EFlorIcone::Nenhum ? FlorUI::TAM_TEXTO * S * 1.55f : 0.f) + FlorUI::Largura(Canvas, It.Texto, FlorUI::TAM_TEXTO * S) + 16.f * S;
			else if (It.Tipo == 'G') WI = FlorUI::LarguraSelo(Canvas, It.Texto, FlorUI::TAM_PEQUENO * S, It.Icone) + 8.f * S;
			else if (It.Tipo == 'K') WI = FlorUI::TAM_TEXTO * S * 2.2f + FlorUI::Largura(Canvas, It.Extra, FlorUI::TAM_TEXTO * S) + 18.f * S;
			else
			{
				TipoFila = 0;
				Fila = 0.f;
				continue;
			}
			if (It.Tipo != TipoFila) Fila = 0.f;
			TipoFila = It.Tipo;
			Fila += WI;
			W = FMath::Max(W, Fila);
		}
		const float Max = LarguraMax > 0.f ? LarguraMax : UI_CARTAO_MAX * S;
		W = FMath::Clamp(W + 2.f * Pad + UI_FAIXA * S, UI_CARTAO_MIN * S, Max);
		return W;
	}

	/** Monta o cartao; bDesenhar false so mede. Devolve (largura, altura). */
	FVector2D UI_Layout(const FFlorCartao& C, UCanvas* Canvas, float X, float Y, float S, float LarguraMax, bool bDesenhar)
	{
		if (!Canvas || C.Itens.Num() == 0) return FVector2D::ZeroVector;
		const float W = UI_LarguraCartao(C, Canvas, S, LarguraMax);
		const float Pad = UI_PAD * S;
		const float X0 = X + Pad + UI_FAIXA * S;
		const float XF = X + W - Pad;
		const float LargUtil = XF - X0;
		const FLinearColor TextoClaro = FlorUI::Creme;
		const FLinearColor TextoSuave = FlorUI::Hex(TEXT("#b9c9bf"));

		// Duas passadas: 0 mede a altura (o fundo precisa dela antes do conteudo), 1 desenha. So medir: uma passada.
		float AlturaTotal = 0.f;
		for (int32 Passo = bDesenhar ? 0 : 1; Passo < 2; Passo++)
		{
			const bool bDesenha = bDesenhar && Passo == 1;
			if (bDesenha)
			{
				FlorUI::Cartao(Canvas, X, Y, W, AlturaTotal, FlorUI::Painel, FLinearColor(1.f, 1.f, 1.f, 0.06f));
				FlorUI::RetanguloRedondo(Canvas, X, Y, UI_FAIXA * S * 2.f, AlturaTotal, FlorUI::RAIO_CARTAO * S * 0.5f, FlorUI::Verde);
				FlorUI::Retangulo(Canvas, X + UI_FAIXA * S, Y, UI_FAIXA * S, AlturaTotal, FlorUI::Painel);
			}
			float YY = Y + Pad;
			float XFila = X0;
			float AltFila = 0.f;
			TCHAR TipoFila = 0;
			bool bTeclasSeparadas = false;
			auto FecharFila = [&]()
			{
				if (TipoFila != 0)
				{
					YY += AltFila + UI_ESPACO * S;
					TipoFila = 0;
					AltFila = 0.f;
					XFila = X0;
				}
			};
			for (const FFlorCartao::FItem& It : C.Itens)
			{
				const bool bEmFila = It.Tipo == 'V' || It.Tipo == 'G' || It.Tipo == 'K';
				if (!bEmFila || It.Tipo != TipoFila) FecharFila();
				switch (It.Tipo)
				{
				case 'T':
				{
					const float H = UI_ICONE_TITULO * S;
					float XT = X0;
					if (It.Icone != EFlorIcone::Nenhum)
					{
						if (bDesenha) FlorUI::Icone(Canvas, It.Icone, X0 + H * 0.5f, YY + H * 0.5f, H);
						XT += H + 10.f * S;
					}
					const float Tam = FlorUI::TAM_TITULO * S;
					if (bDesenha)
						FlorUI::Texto(Canvas, FlorUI::Caber(Canvas, It.Texto, Tam, XF - XT), XT, YY + (H - Tam) * 0.5f - Tam * 0.05f, Tam, It.bCor ? It.Cor : TextoClaro);
					YY += H + UI_ESPACO * S;
					break;
				}
				case 'P':
				{
					// Faixa "faca agora": fundo da cor do semaforo, icone num circulo branco e a frase em destaque.
					const float Tam = FlorUI::TAM_TEXTO * S;
					const float Ic = 26.f * S, PadP = 8.f * S;
					const float XT = X0 + PadP + Ic + 8.f * S;
					const TArray<FString> Ls = UI_Quebrar(Canvas, It.Texto, Tam, XF - XT - PadP);
					const float HP = FMath::Max(Ic + 2.f * PadP, Ls.Num() * Tam * 1.2f + 2.f * PadP);
					if (bDesenha)
					{
						const FLinearColor Fundo = It.bCor ? It.Cor : FlorUI::Verde;
						FlorUI::RetanguloRedondo(Canvas, X0, YY, LargUtil, HP, 8.f * S, Fundo);
						FlorUI::Circulo(Canvas, X0 + PadP + Ic * 0.5f, YY + HP * 0.5f, Ic * 0.62f, FLinearColor(1.f, 1.f, 1.f, 0.92f), 18);
						FlorUI::Icone(Canvas, It.Icone, X0 + PadP + Ic * 0.5f, YY + HP * 0.5f, Ic * 0.9f);
						const bool bClaro = Fundo.G > 0.45f && Fundo.R > 0.45f;   // amarelo: texto escuro
						for (int32 k = 0; k < Ls.Num(); k++)
							FlorUI::Texto(Canvas, Ls[k], XT, YY + (HP - Ls.Num() * Tam * 1.2f) * 0.5f + k * Tam * 1.2f, Tam, bClaro ? FlorUI::Tinta : FlorUI::Branco, EFlorAlinha::Esquerda, !bClaro);
					}
					YY += HP + UI_ESPACO * S;
					break;
				}
				case 'S':
				{
					const float Tam = FlorUI::TAM_PEQUENO * S;
					for (const FString& L : UI_Quebrar(Canvas, It.Texto, Tam, LargUtil))
					{
						if (bDesenha) FlorUI::Texto(Canvas, L, X0, YY, Tam, TextoSuave);
						YY += Tam * 1.25f;
					}
					YY += UI_ESPACO * S * 0.5f;
					break;
				}
				case 'B':
				{
					const float H = UI_ICONE_LINHA * S;
					const float Tam = FlorUI::TAM_PEQUENO * S;
					float XB = X0;
					if (It.Icone != EFlorIcone::Nenhum)
					{
						if (bDesenha) FlorUI::Icone(Canvas, It.Icone, X0 + H * 0.5f, YY + H * 0.5f, H);
						XB += H + 6.f * S;
					}
					if (!It.Extra.IsEmpty())
					{
						if (bDesenha) FlorUI::Texto(Canvas, FlorUI::Caber(Canvas, It.Extra, Tam, UI_ROTULO_BARRA * S - 6.f * S), XB, YY + (H - Tam) * 0.5f, Tam, TextoSuave);
						XB += UI_ROTULO_BARRA * S;
					}
					// Sem porcentagem (jogador leigo): a barra colorida ja diz se esta bom.
					if (bDesenha)
						FlorUI::Barra(Canvas, XB, YY + (H - UI_BARRA_ALT * S) * 0.5f, XF - XB, UI_BARRA_ALT * S, It.Numero, It.bCor ? It.Cor : FlorUI::CorNivel(It.Numero), FLinearColor(1.f, 1.f, 1.f, 0.12f), true);
					YY += H + UI_ESPACO * S * 0.6f;
					break;
				}
				case 'L':
				{
					const float H = UI_ICONE_LINHA * S;
					const float Tam = FlorUI::TAM_TEXTO * S;
					const float XT = X0 + (It.Icone != EFlorIcone::Nenhum ? H + 8.f * S : 0.f);
					const TArray<FString> Ls = UI_Quebrar(Canvas, It.Texto, Tam, XF - XT);
					if (bDesenha && It.Icone != EFlorIcone::Nenhum) FlorUI::Icone(Canvas, It.Icone, X0 + H * 0.5f, YY + H * 0.5f, H);
					for (int32 k = 0; k < Ls.Num(); k++)
					{
						if (bDesenha) FlorUI::Texto(Canvas, Ls[k], XT, YY + (H - Tam) * 0.5f + k * Tam * 1.2f, Tam, It.bCor ? It.Cor : TextoClaro);
					}
					YY += FMath::Max(H, (H - Tam) * 0.5f + Ls.Num() * Tam * 1.2f) + UI_ESPACO * S * 0.6f;
					break;
				}
				case 'V':
				case 'G':
				case 'K':
				{
					float WI = 0.f, HI = 0.f;
					if (It.Tipo == 'V')
					{
						const float Tam = FlorUI::TAM_TEXTO * S;
						WI = (It.Icone != EFlorIcone::Nenhum ? Tam * 1.55f : 0.f) + FlorUI::Largura(Canvas, It.Texto, Tam);
						HI = Tam * 1.3f;
					}
					else if (It.Tipo == 'G')
					{
						WI = FlorUI::LarguraSelo(Canvas, It.Texto, FlorUI::TAM_PEQUENO * S, It.Icone);
						HI = FlorUI::TAM_PEQUENO * S * 1.5f;
					}
					else
					{
						const float Tam = FlorUI::TAM_TEXTO * S;
						WI = Tam * 2.2f + FlorUI::Largura(Canvas, It.Extra, Tam);
						HI = Tam * 1.5f;
						if (!bTeclasSeparadas && TipoFila != 'K')
						{
							// Linha fina separando as acoes do resto do cartao.
							if (bDesenha) FlorUI::Retangulo(Canvas, X0, YY, LargUtil, FMath::Max(1.f, S), FLinearColor(1.f, 1.f, 1.f, 0.1f));
							YY += 7.f * S;
							bTeclasSeparadas = true;
						}
					}
					const float Gap = (It.Tipo == 'G' ? 8.f : 16.f) * S;
					if (TipoFila == It.Tipo && XFila + WI > XF)
					{
						YY += AltFila + UI_ESPACO * S * 0.6f;
						XFila = X0;
						AltFila = 0.f;
					}
					TipoFila = It.Tipo;
					if (bDesenha)
					{
						if (It.Tipo == 'V') FlorUI::Valor(Canvas, It.Icone, It.Texto, XFila, YY, FlorUI::TAM_TEXTO * S, It.bCor ? It.Cor : TextoClaro);
						else if (It.Tipo == 'G') FlorUI::Selo(Canvas, It.Texto, XFila, YY, FlorUI::TAM_PEQUENO * S, It.bCor ? It.Cor : FlorUI::Verde, FlorUI::Branco, It.Icone);
						else FlorUI::Acao(Canvas, It.Texto, It.Extra, XFila, YY, FlorUI::TAM_TEXTO * S, TextoClaro);
					}
					XFila += WI + Gap;
					AltFila = FMath::Max(AltFila, HI);
					break;
				}
				default:
					break;
				}
			}
			FecharFila();
			AlturaTotal = YY - Y - UI_ESPACO * S + Pad;
		}
		return FVector2D(W, AlturaTotal);
}
}

FVector2D FFlorCartao::Medir(UCanvas* Canvas, float Escala, float LarguraMax) const
{
	return UI_Layout(*this, Canvas, 0.f, 0.f, Escala, LarguraMax, false);
}

FVector2D FFlorCartao::Desenhar(UCanvas* Canvas, float X, float Y, float Escala, float LarguraMax) const
{
	return UI_Layout(*this, Canvas, X, Y, Escala, LarguraMax, true);
}
