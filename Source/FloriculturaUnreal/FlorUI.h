#pragma once

// FlorUI: linguagem visual unica do jogo (agente UI). Paleta, tamanhos, cartoes arredondados, barras, selos,
// teclas desenhadas, icones (PNG em /Game/Floricultura/UI/T_UI_<nome>, com desenho de reserva no Canvas),
// cartao de mira por marcacao (FFlorCartao) e toasts. Telas em render target para murais 3D: UFlorTela (FlorTela.h).
// Tudo desenha num UCanvas qualquer: o do HUD ou o de um render target. Contrato: /home/claude/ue/API_UI.md.

#include "CoreMinimal.h"
#include "FlorTela.h"   // UFlorTela (render target dos murais): continua vindo junto com o FlorUI.h

class UCanvas;
class UObject;
class APlayerController;

/** Icones do jogo (arquivo Importar/ui/<nome>.png; nome em FlorUI::NomeIcone). Nunca mude a ordem: so acrescente no fim. */
enum class EFlorIcone : uint8
{
	Nenhum,
	Moeda,        // dinheiro, saldo, preco
	Gasto,        // saida de dinheiro (seta para baixo)
	Faturamento,  // entrada de dinheiro (seta para cima)
	Gota,         // agua
	Raio,         // energia / luz
	Flor,
	Folha,
	Vaso,
	Caminhao,     // entrega, encomenda, doca
	Relogio,
	Alerta,
	Check,
	Lixeira,      // desperdicio
	Estufa,
	Termometro,
	Sol,
	Lua,
	Caixa,        // estoque / caixote
	Carrinho,     // venda
	Estrela,      // nota / reputacao / qualidade
	Pessoa,       // cliente / ajudante
	RostoFeliz,
	RostoNeutro,
	RostoTriste,
	Buque,
	Regador,
	Calendario,
	Tesoura,
	Muda,         // broto / crescimento
	Coracao,      // saude
	Velocidade,   // tempo acelerado
	Cartao,       // pagamento no cartao
	Nota,         // dinheiro vivo (cedula)
	Telefone,
	Info,
	Grafico,
	Neve,         // camara fria / refrigerado
	Mao,          // pegar
	Porta,
	Lista,        // pedidos / post-its
	Num
};

/** Acao do E/R de um objeto com dica registrada (troca os testes por substring do MundoJogo.cpp). */
enum class EFlorAcao : uint8 { Nenhuma, Caixa, Buque, Lote, Irrigacao, Mural, Num };

/** Cor semaforo do "o que fazer agora": verde tudo bem, amarelo atencao, vermelho agir ja. */
enum class EFlorSemaforo : uint8 { Bom, Atencao, Urgente };

/**
 * Proximo passo para o jogador (assistente/onboarding): o FlorHUD desenha este cartao embaixo do status e destaca o
 * alvo no mundo (anel pulsando ou seta na borda da tela) ate alguem trocar ou limpar. Ver FlorUI::ProximoPasso.
 */
struct FFlorPasso
{
	EFlorIcone Icone = EFlorIcone::Info;
	FString Titulo;                 // curto, imperativo: "Regue as plantas"
	FString Texto;                  // uma frase simples (opcional)
	FString Tecla;                  // tecla da acao ("E", "R"...), opcional
	FString Verbo;                  // verbo da tecla ("Regar"), opcional
	EFlorSemaforo Cor = EFlorSemaforo::Bom;
	bool bTemAlvo = false;          // destacar um lugar no mundo
	FVector Alvo = FVector::ZeroVector;   // cm (coordenadas da Unreal)
	FString RotuloAlvo;             // texto curto em cima do destaque ("Bancada 3")
	float Progresso = -1.f;         // 0..1 mostra barra (ex.: objetivo do dia); < 0 sem barra
};

/** Alinhamento horizontal do texto. */
enum class EFlorAlinha : uint8 { Esquerda, Centro, Direita };

namespace FlorUI
{
	// ---------- paleta (cores sRGB convertidas para linear; use estas e nao invente outras) ----------
	FLinearColor Hex(const TCHAR* Codigo, float Alfa = 1.f);
	FLinearColor ComAlfa(const FLinearColor& C, float Alfa);
	extern const FLinearColor Verde;        // #2e8b57 verde da floricultura (marca, positivo, botoes)
	extern const FLinearColor VerdeEscuro;  // #1f5e43 fundos de cartao escuros, lousa
	extern const FLinearColor VerdeClaro;   // #8fd19e barras de crescimento, detalhes
	extern const FLinearColor Creme;        // #fff6e3 fundo dos cartoes claros, texto sobre escuro
	extern const FLinearColor CremeEscuro;  // #efe0c2 bordas e trilhos das barras em cartao claro
	extern const FLinearColor Coral;        // #ff6f61 destaque, alerta suave, negativo
	extern const FLinearColor Vermelho;     // #e5484d erro, falta, gasto
	extern const FLinearColor Amarelo;      // #ffc93c moeda, estrela, atencao
	extern const FLinearColor Laranja;      // #ff9f43
	extern const FLinearColor Azul;         // #3fa9f5 agua
	extern const FLinearColor Roxo;         // #9b7fd1
	extern const FLinearColor Rosa;         // #f78fb3
	extern const FLinearColor Tinta;        // #23302a texto escuro
	extern const FLinearColor Cinza;        // #8a948f texto secundario
	extern const FLinearColor Branco;
	extern const FLinearColor Painel;       // fundo escuro translucido dos cartoes do HUD (#16231d, 86%)
	extern const FLinearColor Sombra;       // sombra dos cartoes (preto 35%)

	// ---------- tipografia (altura em px numa tela de 1080 linhas; multiplique por Escala) ----------
	constexpr float TAM_NUMERO = 30.f;      // numeros grandes (saldo)
	constexpr float TAM_TITULO = 24.f;      // titulo de cartao
	constexpr float TAM_TEXTO = 19.f;       // texto normal
	constexpr float TAM_PEQUENO = 15.f;     // rotulos, selos
	constexpr float RAIO_CARTAO = 12.f;     // canto arredondado dos cartoes
	constexpr float ICONE = 26.f;           // icone padrao

	/** Escala da interface: altura da tela / 1080 (min 0,6). */
	float Escala(const UCanvas* Canvas);

	// ---------- formas ----------
	void Retangulo(UCanvas* Canvas, float X, float Y, float W, float H, const FLinearColor& Cor);
	void Circulo(UCanvas* Canvas, float CX, float CY, float Raio, const FLinearColor& Cor, int32 Lados = 24);
	void Anel(UCanvas* Canvas, float CX, float CY, float Raio, float Espessura, const FLinearColor& Cor, float Fracao = 1.f, int32 Lados = 32);
	void RetanguloRedondo(UCanvas* Canvas, float X, float Y, float W, float H, float Raio, const FLinearColor& Cor);
	void Triangulo(UCanvas* Canvas, const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Cor);
	void Linha(UCanvas* Canvas, const FVector2D& A, const FVector2D& B, float Espessura, const FLinearColor& Cor);
	/** Cartao: sombra + borda opcional + fundo arredondado. */
	void Cartao(UCanvas* Canvas, float X, float Y, float W, float H, const FLinearColor& Fundo, const FLinearColor& Borda = FLinearColor::Transparent, float Raio = RAIO_CARTAO, bool bSombra = true);
	/** Barra de progresso arredondada (Valor 0..1). bMarcas desenha tracinhos a cada 25%. */
	void Barra(UCanvas* Canvas, float X, float Y, float W, float H, float Nivel, const FLinearColor& Cheia, const FLinearColor& Trilho, bool bMarcas = false);

	// ---------- texto ----------
	/** Desenha texto com sombra; Tamanho em px (ja escalado). Devolve a largura. */
	float Texto(UCanvas* Canvas, const FString& T, float X, float Y, float Tamanho, const FLinearColor& Cor, EFlorAlinha Alinha = EFlorAlinha::Esquerda, bool bSombra = true);
	FVector2D Medir(UCanvas* Canvas, const FString& T, float Tamanho);
	/** So a largura (px) do texto. */
	float Largura(UCanvas* Canvas, const FString& T, float Tamanho);
	/** Quebra em linhas que cabem em Largura (por palavras). */
	TArray<FString> Quebrar(UCanvas* Canvas, const FString& T, float Tamanho, float LargMax);
	/** Corta com "..." para caber em Largura. */
	FString Caber(UCanvas* Canvas, const FString& T, float Tamanho, float LargMax);
	/** "R$ 1.234,50" (bSinal: "+R$ 12,00" / "-R$ 3,00"). */
	FString Reais(float Valor, bool bSinal = false);
	/** Compacto para numeros grandes: "R$ 15,2 mil". */
	FString ReaisCurto(float Valor);
	/** "07:30" a partir do minuto do dia (0..1439) ou absoluto. */
	FString Hora(int32 Minuto);

	// ---------- icones e componentes ----------
	const TCHAR* NomeIcone(EFlorIcone I);
	EFlorIcone IconePorNome(const FString& Nome);
	/** Cor tipica do icone (para o desenho de reserva e para selos). */
	FLinearColor CorIcone(EFlorIcone I);
	/** Icone centrado em (CX, CY) com Tamanho px. Usa a textura se existir; senao desenha formas simples. */
	void Icone(UCanvas* Canvas, EFlorIcone I, float CX, float CY, float Tamanho, const FLinearColor& Tom = FLinearColor::White);
	/** Tecla desenhada (keycap) com a letra; devolve a largura. */
	float Tecla(UCanvas* Canvas, const FString& Letra, float X, float Y, float Tamanho);
	/** Tecla + verbo curto ("[E] Pegar"); devolve a largura. */
	float Acao(UCanvas* Canvas, const FString& Letra, const FString& Verbo, float X, float Y, float Tamanho, const FLinearColor& Cor = FLinearColor::White);
	/** Selo/pilula colorida com icone opcional; devolve a largura. Y e o topo. */
	float Selo(UCanvas* Canvas, const FString& T, float X, float Y, float Tamanho, const FLinearColor& Fundo, const FLinearColor& CorTexto = FLinearColor::White, EFlorIcone I = EFlorIcone::Nenhum);
	float LarguraSelo(UCanvas* Canvas, const FString& T, float Tamanho, EFlorIcone I = EFlorIcone::Nenhum);
	/** Icone + valor (ex.: moeda + "R$ 45,00"); devolve a largura. Y e o topo da linha (altura = Tamanho * 1,3). */
	float Valor(UCanvas* Canvas, EFlorIcone I, const FString& T, float X, float Y, float Tamanho, const FLinearColor& Cor = FLinearColor::White);
	/** Rostinho pelo humor -1..1. */
	EFlorIcone IconeHumor(float Humor);
	/** Cor de barra por nivel (0 vermelho, 0,5 amarelo, 1 verde). */
	FLinearColor CorNivel(float Nivel);
	/** Cor e icone padrao do semaforo (Bom verde/check, Atencao amarelo/alerta, Urgente vermelho/alerta). */
	FLinearColor CorSemaforo(EFlorSemaforo S);
	EFlorIcone IconeSemaforo(EFlorSemaforo S);

	// ---------- proximo passo e destaque no mundo (para o assistente/onboarding) ----------
	/** Mostra (ou troca) o cartao "proximo passo" no HUD deste mundo ate LimparProximoPasso. Barato: so guarda. */
	void ProximoPasso(const UObject* ContextoMundo, const FFlorPasso& Passo);
	void LimparProximoPasso();
	/** Passo atual do mundo (nullptr se nao tem); usado pelo FlorHUD. */
	const FFlorPasso* PassoAtual(const UObject* ContextoMundo);
	/** Desenha um cartao de passo em (X, Y) (canto de cima a esquerda); Agora (s) anima a borda. Devolve o tamanho. */
	FVector2D DesenharPasso(UCanvas* Canvas, const FFlorPasso& Passo, float X, float Y, float Agora);
	/**
	 * Destaca um ponto do mundo (cm): anel pulsando + rotulo quando esta na tela; seta na borda quando esta fora ou
	 * atras da camera. Chame dentro do DrawHUD (precisa do PlayerController para projetar).
	 */
	void DestacarNoMundo(UCanvas* Canvas, APlayerController* PC, const FVector& PosMundo, const FString& Rotulo, const FLinearColor& Cor, float Agora);

	// ---------- toasts (avisos) ----------
	/** Monta texto de aviso com icone explicito: M->Avisar(FlorUI::Aviso(EFlorIcone::Caminhao, TEXT("Encomenda chegou"))). */
	FString Aviso(EFlorIcone I, const FString& Msg);
	/** Separa o icone do texto (explicito ou adivinhado por palavras: venda, saldo, encomenda...). */
	EFlorIcone LerAviso(const FString& Bruto, FString& Saida);

	// ---------- acoes por tag (no lugar de substring) ----------
	/** Acao da dica registrada: tag "A|..." do cartao; sem tag, os testes antigos ("Caixa", "buque", "Lote", "rrigacao"). */
	EFlorAcao AcaoDaDica(const FString& Dica);
	/** Nome da tag de acao (para FFlorCartao::Acao). */
	const TCHAR* NomeAcao(EFlorAcao A);

	/** Desenha o cartao de mira (marcacao FFlorCartao ou texto antigo, que vira cartao automaticamente). X, Y: canto de cima a esquerda. */
	float DesenharDica(UCanvas* Canvas, const FString& Dica, float X, float Y);
}

/**
 * Cartao de informacao (mira, telas): monte com os metodos e devolva ToString() como dica (DicaMira, AdicionarDica,
 * DicaInterativa...). O HUD desenha o cartao; o texto e uma marcacao simples que comeca com "@UI".
 * Ex.: return FFlorCartao().Titulo(EFlorIcone::Flor, TEXT("Rosa")).Barra(EFlorIcone::Gota, TEXT("Agua"), 0.4f, FlorUI::Azul)
 *          .Valor(EFlorIcone::Moeda, TEXT("R$ 30,00")).Tecla(TEXT("E"), TEXT("Pegar")).ToString();
 */
struct FLORICULTURAUNREAL_API FFlorCartao
{
	/** Linha do cartao (tipo: T titulo, P passo, S subtitulo, B barra, V valor, G selo, L linha, K tecla, A acao). */
	struct FItem
	{
		TCHAR Tipo = 'L';
		EFlorIcone Icone = EFlorIcone::Nenhum;
		FString Texto;
		FString Extra;     // rotulo da barra / verbo da tecla
		float Numero = 0.f;
		FLinearColor Cor = FLinearColor::White;
		bool bCor = false;
	};
	TArray<FItem> Itens;

	FFlorCartao& Titulo(EFlorIcone I, const FString& T);
	FFlorCartao& Sub(const FString& T);
	/**
	 * Faixa "faca agora" (primeira coisa depois do titulo): cor semaforo, icone e frase curta no imperativo.
	 * Ex.: Passo(EFlorSemaforo::Urgente, TEXT("Com sede: regue agora")). Use uma por cartao.
	 */
	FFlorCartao& Passo(EFlorSemaforo Cor, const FString& T, EFlorIcone I = EFlorIcone::Nenhum);
	/** Barra 0..1 com icone, rotulo curto e cor (sem cor: pelo nivel). Sem numero: a barra ja diz. */
	FFlorCartao& Barra(EFlorIcone I, const FString& Rotulo, float Valor01, const FLinearColor& Cor);
	FFlorCartao& Barra(EFlorIcone I, const FString& Rotulo, float Valor01);
	/** Chip icone + valor na linha de chips. */
	FFlorCartao& Valor(EFlorIcone I, const FString& T);
	FFlorCartao& Valor(EFlorIcone I, const FString& T, const FLinearColor& Cor);
	/** Selo colorido (estado: "PRONTA", "COM SEDE"...). */
	FFlorCartao& Selo(const FString& T, const FLinearColor& Cor, EFlorIcone I = EFlorIcone::Nenhum);
	/** Linha de texto curta com icone. */
	FFlorCartao& Linha(EFlorIcone I, const FString& T);
	FFlorCartao& Linha(EFlorIcone I, const FString& T, const FLinearColor& Cor);
	/** Tecla + verbo ("E", "Pegar"). */
	FFlorCartao& Tecla(const FString& Letra, const FString& Verbo);
	/** Tag de acao (nao desenhada): o E/R do AMundoFlor age por ela. */
	FFlorCartao& Acao(EFlorAcao A);

	FString ToString() const;
	bool IsEmpty() const { return Itens.Num() == 0; }
	/** Le a marcacao; texto antigo (sem "@UI") vira cartao: 1a linha titulo, "a  |  b" chips, "E: verbo" teclas. */
	static FFlorCartao Ler(const FString& Dica);
	static bool EhCartao(const FString& Dica) { return Dica.StartsWith(TEXT("@UI")); }
	/** Mede (W, H) em px com a escala dada; LarguraMax 0 = automatico. */
	FVector2D Medir(UCanvas* Canvas, float Escala, float LarguraMax = 0.f) const;
	/** Desenha com o canto de cima a esquerda em (X, Y); devolve o tamanho usado. */
	FVector2D Desenhar(UCanvas* Canvas, float X, float Y, float Escala, float LarguraMax = 0.f) const;
};
