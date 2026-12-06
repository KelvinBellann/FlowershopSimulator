#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PainelEstufas.generated.h"

class AMundoFlor;
class AHUD;
class UCanvas;
class UFlorTela;
class UMaterialInterface;
class UStaticMesh;
class UInstancedStaticMeshComponent;
class UPrimitiveComponent;
class UProceduralMeshComponent;
class UTextRenderComponent;
class UPointLightComponent;

/** Numeros de uma estufa no painel (contados nas bancadas e varais dela). */
struct FPestEstufa
{
	int32 Numero = 0;        // numero da estufa (de "Estufa N" em M->EstufasInfo)
	FString Tipo;            // rotulo curto: "ROSAS", "LOTE"...
	int32 Total = 0;         // lugares de vaso (furos das bancadas e ganchos dos varais)
	int32 Ocupados = 0;      // vasos nas bancadas/varais agora
	int32 Prontos = 0;       // vendaveis (botao, florida, passada)
	int32 Crescendo = 0;     // muda e vegetativo
	int32 Sede = 0;          // vivos com agua abaixo do minimo da especie
	int32 Murchos = 0;       // vivos com saude baixa
	int32 Mortos = 0;
	float Valor = 0.f;       // soma do preco de venda dos prontos (R$)
	int32 Irrig = 0;         // irrigacao da estufa: 0 automatica, 1 regando agora, 2 desligada
	int32 ProximaMin = -1;   // minutos de jogo ate o proximo vaso crescendo ficar pronto (-1 = nenhum; ACrescimento)
	int32 ProntasDia = 0;    // vasos crescendo que ficam prontos nas proximas 24 h de jogo

	/** Minutos em baldes de 10 (a tela so redesenha quando o tempo mostrado muda). */
	static int32 BaldeMin(int32 Min) { return Min < 0 ? -1 : (Min + 9) / 10; }

	bool operator==(const FPestEstufa& O) const
	{
		return Numero == O.Numero && Total == O.Total && Ocupados == O.Ocupados && Prontos == O.Prontos && Crescendo == O.Crescendo
			&& Sede == O.Sede && Murchos == O.Murchos && Mortos == O.Mortos && Irrig == O.Irrig && FMath::IsNearlyEqual(Valor, O.Valor, 0.5f) && Tipo == O.Tipo
			&& BaldeMin(ProximaMin) == BaldeMin(O.ProximaMin) && ProntasDia == O.ProntasDia;
	}
	bool operator!=(const FPestEstufa& O) const { return !(*this == O); }
};

/** Resumo geral mostrado no painel e no alto da tela de detalhe. */
struct FPestResumo
{
	int32 Prontos = 0;
	float Valor = 0.f;           // R$ estimado dos prontos de todas as estufas
	float LitrosHoje = 0.f;      // agua gasta hoje (Gestao, ou o contador do AMundoFlor)
	float Reservatorio = -1.f;   // nivel das caixas d'agua 0..1 (-1 = sem dado)
	bool bAutomatica = true;     // alguma estufa com a irrigacao automatica (7h, 11h e 15h) ligada
	int32 Ligadas = 0;           // estufas com a irrigacao ligada
	int32 NEstufas = 0;
	bool bRegando = false;       // pulso acontecendo agora
	int32 Sede = 0;
	int32 Problemas = 0;         // murchos + mortos
	int32 ProximaMin = -1;       // minutos de jogo ate o proximo vaso de qualquer estufa ficar pronto (-1 = nenhum)
};

/**
 * Painel das estufas (agente ESTUFAS-PAINEL): totem de LED de fazenda moderna do lado de fora, no patio, junto do
 * passeio e da entrada do caminho dos lotes (estrutura metalica, tela digital, cobertura contra chuva, luz a noite).
 * Mostra por estufa (as compradas nos lotes aparecem quando construidas) vasos ocupados/total, prontos, crescendo,
 * com sede e murchos/mortos, uma barrinha de composicao e o LED da irrigacao; e o resumo geral (prontos, valor
 * estimado em R$, agua gasta hoje, nivel do reservatorio e estado da irrigacao).
 * A tela e um UFlorTela (render target desenhado com FlorUI) redesenhado so quando os numeros mudam; sem o material
 * M_UI_Tela vira texto 3D (plano B). Conta os vasos so com o jogador perto, a cada poucos segundos.
 * Mirar + E abre a tela cheia no HUD (cartoes com barras por estufa) com o botao da irrigacao de cada estufa e o geral.
 *
 * Integracao: o AMundoFlor cria e chama Montar() no IniciarJogo; Usar/DicaMira chamam UsarInterativo/DicaInterativa
 * antes dos outros testes; o FlorHUD chama DesenharTela() quando TelaAberta(). Contrato: API_PAINEL_ESTUFAS.md.
 */
UCLASS()
class FLORICULTURAUNREAL_API APainelEstufas : public AActor
{
	GENERATED_BODY()

public:
	APainelEstufas();
	virtual void Tick(float Dt) override;
	void Montar(AMundoFlor* Mundo);

	/** Cartao da mira (FFlorCartao) quando o alvo e o painel; vazio se nao e. */
	FString DicaInterativa(const UPrimitiveComponent* Alvo) const;
	/** E: abre a tela se o alvo e o painel; com a tela aberta, fecha (com qualquer alvo). true = tratou o E. */
	bool UsarInterativo(const UPrimitiveComponent* Alvo);
	bool TelaAberta() const { return bTela; }
	void AbrirTela();
	void FecharTela();
	/** Tela cheia de detalhe (Canvas), chamada pelo FlorHUD a cada quadro enquanto TelaAberta(). */
	void DesenharTela(AHUD* Hud, UCanvas* Canvas);

	/** Ultimos numeros calculados (podem ter alguns segundos; so contam com o jogador perto ou a tela aberta). */
	const TArray<FPestEstufa>& DadosEstufas() const { return Dados; }
	const FPestResumo& DadosResumo() const { return Resumo; }
	/** Recalcula agora (ex.: um mural que quer os numeros frescos). */
	void Atualizar();

private:
	UPROPERTY()
	AMundoFlor* M = nullptr;

	// ---------- pecas ----------
	/** Estrutura com colisao: a mira reconhece o painel por estes componentes (e pela Face). */
	UPROPERTY()
	TArray<UInstancedStaticMeshComponent*> PecasSolidas;
	UPROPERTY()
	TMap<FString, UInstancedStaticMeshComponent*> Grupos;
	/** Tela digital (render target desenhado com FlorUI) e o quad onde ela aparece. */
	UPROPERTY()
	UFlorTela* Tela = nullptr;
	UPROPERTY()
	UProceduralMeshComponent* Face = nullptr;
	UPROPERTY()
	UPointLightComponent* LuzNoite = nullptr;

	// ---------- plano B (sem o material M_UI_Tela): texto 3D ----------
	UPROPERTY()
	TArray<UTextRenderComponent*> TxtFixos;    // [0] hora, [1] irrigacao, [2] resumo
	UPROPERTY()
	TArray<UTextRenderComponent*> TxtCabecalho;   // titulos das colunas (PEST_CAMPOS por coluna)
	UPROPERTY()
	TArray<UTextRenderComponent*> TxtLinhas;   // PEST_CAMPOS por estufa (nome, vasos, prontos, crescendo, sede, murchos)
	TMap<const UTextRenderComponent*, FString> TextoAtual;
	TMap<const UTextRenderComponent*, FColor> CorAtual;
	int32 LinhasReserva = -1;

	// ---------- estado ----------
	TArray<FPestEstufa> Dados;
	TArray<FPestEstufa> DadosDesenhados;
	FPestResumo Resumo;
	FPestResumo ResumoDesenhado;
	TArray<int32> EstufaDoModulo;   // indice em M->EstufasInfo de cada modulo (INDEX_NONE = loja/vitrine)
	int32 ModulosMapeados = -1;
	int32 EstufasMapeadas = -1;
	int32 RelogioDesenhado = -1;
	int32 Noite = -1;
	float ProximaAtualizacao = 0.f;

	// ---------- tela cheia ----------
	bool bTela = false;
	bool bMouseAntes = true;
	FString Mensagem;
	float MensagemAte = 0.f;

	// ---------- montagem ----------
	void MontarEstrutura();
	void MontarReserva();
	void MontarLinhasReserva(int32 N);
	UInstancedStaticMeshComponent* NovaIsm(UStaticMesh* Malha, UMaterialInterface* Mat, bool bColisao, bool bSombra);
	void PecaPainel(float U, float V, float Frente, float SU, float SV, float SD, UMaterialInterface* Mat, int32 Malha = 0, bool bColisao = true, const FRotator& Giro = FRotator::ZeroRotator);
	UTextRenderComponent* NovoTexto(float U, float V, float Tamanho, const FColor& Cor, int32 Alinhamento);
	bool EhDoPainel(const UPrimitiveComponent* Alvo) const;

	// ---------- dados e atualizacao ----------
	void MapearModulos();
	void Calcular();
	void AtualizarPainel(bool bForcar);
	void AtualizarReserva();
	void AtualizarNoite(bool bForcar);
	void PorTexto(UTextRenderComponent* T, const FString& Novo, const FColor& Cor);
	void DesenharFace(UCanvas* C, float W, float H);
	void TrocarIrrigacao();
	void TrocarIrrigacaoEstufa(int32 Estufa);
	void PulsoAgora();
	float AguaHoje() const;
	int32 EstadoIrrigacao() const;   // geral: 0 todas automaticas, 1 regando, 2 todas desligadas, 3 parte ligada
};
