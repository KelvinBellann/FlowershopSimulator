#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

class AMundoFlor;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;
struct FItemBuque;

/** Uma haste colocada no buque: item do CatalogoBuque() e direcao da cabeca em volta do amarrio (graus). */
struct FHasteBuque
{
	int32 Item = INDEX_NONE;
	float Theta = 0.f;     // volta em torno do eixo do buque (0 = atras, 180 = frente)
	float Phi = 0.f;       // inclinacao a partir do eixo (0 = no centro, em pe)
	int32 Semente = 0;
};

/**
 * Construtor de malha procedural: junta triangulos por material (uma secao por material) e cria tudo num
 * UProceduralMeshComponent. Unidades em cm. Serve para o buque (amarrio na origem, eixo +Z para cima, frente -X) e
 * para os objetos da bancada de florista (rolos de papel, carreteis, tesouras, baldes...), varios objetos numa malha so.
 * Os materiais do kit (M_Cor, M_Filme, M_PapelBuque) sao de duas faces: papel e fita podem ser superficies simples.
 */
class FBuqueGeo
{
public:
	/** Transformacao da peca sendo emitida (as funcoes do buque e dos objetos mexem nela). */
	FTransform Xf = FTransform::Identity;
	/** Lugar do objeto inteiro, aplicado depois de Xf (para por varios objetos na mesma malha). */
	FTransform Base = FTransform::Identity;

	struct FSecaoGeo
	{
		UMaterialInterface* Mat = nullptr;
		TArray<FVector> V;
		TArray<int32> T;
		TArray<FVector> N;
		TArray<FVector2D> UV;
	};
	struct FInstGeo
	{
		UStaticMesh* Malha = nullptr;
		FTransform Xf;
	};

	void Limpar();
	bool Vazio() const { return SecoesGeo.Num() == 0 && InstGeo.Num() == 0; }

	/** Superficie em grade (NU x NV quadrados); Pos recebe (u, v) em [0,1]. Normais = dP/du x dP/dv. UV = (u, v) x EscalaUV. */
	void Grade(UMaterialInterface* Mat, int32 NU, int32 NV, TFunctionRef<FVector(float, float)> Pos, bool bFecharU = false,
		const FVector2D& EscalaUV = FVector2D(1.f, 1.f));
	/** Tubo ao longo de uma linha de pontos (raio de R0 no inicio a R1 no fim). */
	void Tubo(UMaterialInterface* Mat, const TArray<FVector>& Pts, float R0, float R1, int32 Lados);
	/** Elipsoide com normais exatas. */
	void Elipsoide(UMaterialInterface* Mat, const FVector& Centro, const FQuat& Giro, const FVector& Raios, int32 NU = 8, int32 NV = 6);
	/**
	 * Petala/folha curva. Base: ponto de insercao; Dir: para onde cresce; Lado: largura. Arred 0 = ponta fina,
	 * 1 = ponta larga e redonda; Curva > 0 dobra a ponta para a face interna (Dir x Lado), < 0 para fora;
	 * Concha levanta as bordas para a face interna (colher).
	 */
	void Petala(UMaterialInterface* Mat, const FVector& Inicio, const FVector& Dir, const FVector& Lado, float Comp, float Larg,
		float Arred, float Curva, float Concha, int32 NU = 4);
	/** Fita chata ao longo de pontos; Lados = direcao da largura em cada ponto. */
	void Faixa(UMaterialInterface* Mat, const TArray<FVector>& Pts, const TArray<FVector>& Lados, float Larg);
	/**
	 * Fita com largura por ponto (Larguras, cm), secao levemente curva (Bojo, cm, para o lado Tangente x Lado) e
	 * ponta cortada em V no fim (CorteV, cm que o meio recua). Pts e Lados do mesmo tamanho que Larguras.
	 */
	void FitaLarga(UMaterialInterface* Mat, const TArray<FVector>& Pts, const TArray<FVector>& Lados, const TArray<float>& Larguras,
		float Bojo = 0.f, float CorteV = 0.f);
	/**
	 * Solido de revolucao em volta do eixo Z local. Perfil = pontos (raio, z); percorra "de baixo, para fora, para cima e
	 * para dentro" para as normais sairem do solido (casca: lado de fora de baixo para cima). Quinas mais fechadas que
	 * Quebra (graus) ficam vivas.
	 */
	void Torno(UMaterialInterface* Mat, const TArray<FVector2D>& Perfil, int32 Lados, float Quebra = 40.f);
	/** Caixa com faces chapadas (Meia = metade das medidas, cm). */
	void Caixa(UMaterialInterface* Mat, const FVector& Centro, const FVector& Meia, const FQuat& Giro = FQuat::Identity);
	/** Placa: contorno anti-horario no plano XY (visto de +Z, convexo ou estrelado a partir do centro) extrudado de Z0 a Z1. */
	void Placa(UMaterialInterface* Mat, const TArray<FVector2D>& Contorno, float Z0, float Z1);

	/**
	 * Malha pronta (haste de corte realista, HastesCorte.h) posta no espaco da geometria (Xf e Base aplicados por cima):
	 * vira uma instancia num componente de instancias filho do componente procedural, criado em Aplicar.
	 */
	void Instancia(UStaticMesh* Malha, const FTransform& T);
	/** Copia outra geometria (com as instancias) para esta, passando por T. */
	void Juntar(const FBuqueGeo& Outra, const FTransform& T);
	/**
	 * Menor projecao dos vertices na direcao Dir (cm). So conta vertices com Z entre ZMin e ZMax (no espaco em que
	 * foram emitidos); as instancias contam pelo pivo menos Folga. Serve para deitar um buque na mesa.
	 */
	float MinimoNaDirecao(const FVector& Dir, float Folga = 4.f, float ZMin = -1.e6f, float ZMax = 1.e6f) const;

	/**
	 * Cria as secoes no componente (apaga as antigas) e as instancias das malhas prontas em componentes filhos
	 * (reaproveitados; os que sobram ficam vazios). Para esconder o buque use SetVisibility(false, true).
	 */
	void Aplicar(UProceduralMeshComponent* P) const;

	const TArray<FSecaoGeo>& Secoes() const { return SecoesGeo; }
	const TArray<FInstGeo>& Instancias() const { return InstGeo; }
	TArray<FInstGeo>& InstanciasEditaveis() { return InstGeo; }

private:
	TArray<FSecaoGeo> SecoesGeo;
	TArray<FInstGeo> InstGeo;
	TMap<UMaterialInterface*, int32> IndicePorMat;
	FSecaoGeo& SecaoDe(UMaterialInterface* Mat);
	void Triangulos(FSecaoGeo& S, int32 Inicio, int32 NU, int32 NV);
	FTransform Total() const { return Xf * Base; }
};

// ======================= buque =======================

/** Distancia do amarrio ate a base da cabeca da flor (cm) e raio aparente da cabeca (cm), por Forma do catalogo. */
float BuqueComprimento(const FItemBuque& It);
float BuqueRaioCabeca(const FItemBuque& It);

/**
 * Uma haste completa (talo, folhas e cabeca) com a cabeca na direcao (Theta, Phi) em graus a partir do amarrio.
 * O talo cruza o amarrio e abaixo dele abre pouco, girando no sentido da espiral (tecnica do buque em espiral).
 */
void BuqueHaste(FBuqueGeo& G, AMundoFlor* M, const FItemBuque& It, float Theta, float Phi, int32 Semente);

/**
 * Embrulho em estilo coreano: varias folhas de papel sobrepostas em leque em volta das flores (as de tras mais altas e
 * pontudas, as dos lados mais baixas, uma saia baixa na frente), franzidas no amarrio, com dobras que abrem para cima e
 * a borda de cima virada para fora. MatB (opcional) e o tom das folhas alternadas.
 */
/** Envelope: raio minimo (cm) que o papel precisa ter em cada altura (indice = cm acima do amarrio) para cobrir hastes e folhagens. */
void BuquePapel(FBuqueGeo& G, UMaterialInterface* Mat, UMaterialInterface* MatB, float RaioTopo, float AlturaTopo, int32 Semente,
	const TArray<float>* Envelope = nullptr);

/** Laco de fita no amarrio: duas voltas, no, duas alcas largas viradas para a frente (-X local) e duas pontas em V. */
void BuqueLaco(FBuqueGeo& G, UMaterialInterface* Mat);

/** Barbante do amarrio (quando ainda nao ha fita). */
void BuqueAmarrio(FBuqueGeo& G, UMaterialInterface* Mat);

/** Buque inteiro (hastes, papel e laco) no espaco do amarrio. Papel e Laco: indices do CatalogoBuque (ou INDEX_NONE). */
void BuqueMontarGeo(FBuqueGeo& G, AMundoFlor* M, const TArray<FHasteBuque>& Hastes, int32 Papel, int32 Laco, int32 Semente);

/**
 * Hastes de um buque de enfeite (bancada, vitrine): flores em cupula cheia pela filotaxia (a primeira no centro, a
 * ultima a PhiMax graus do eixo) e folhagem logo depois da borda. Flores e Folhagens = Ids do CatalogoBuque.
 */
void BuqueHastesEnfeite(TArray<FHasteBuque>& Saida, const TArray<FString>& Flores, const TArray<FString>& Folhagens, int32 NFlores, int32 Semente,
	float PhiMax = 40.f);

/**
 * Material do papel de embrulho por tipo (kraft fosco e opaco, seda fina e translucida, coreano acetinado, celofane
 * brilhante e transparente). Usa M_PapelBuque / M_Celofane (Content/Python/etapa_bancada.py) se existirem; senao
 * M_Cor / M_Filme. Tom clareia (>1) ou escurece (<1) a cor do catalogo.
 */
UMaterialInterface* BuqueMatPapel(AMundoFlor* M, const FItemBuque& Papel, float Tom = 1.f);

// ======================= objetos da bancada de florista =======================
// Todos em cm, no espaco local descrito em cada um, postos por T (rotacao e posicao, sem escala).

/**
 * Carretel de fita: eixo Z local, +X para a frente (fora da parede), +Y para cima. Dois discos, a fita enrolada entre
 * eles e a ponta caindo pela frente com leve curva e corte em V (Ponta = cm que cai).
 */
void ObjCarretel(FBuqueGeo& G, UMaterialInterface* Disco, UMaterialInterface* Fita, const FTransform& T, float RaioDisco, float Largura,
	float RaioFita, float Ponta, int32 Semente);

/**
 * Rolo de papel num suporte: eixo Z local (ao longo da parede), +X para a frente, +Y para cima, centro do rolo na
 * origem. Rolo com tubo de papelao, laterais em camadas e a folha que desenrola por baixo, passa pela serrinha e cai na frente
 * com curva natural e ponta cortada (serrilhada). Caimento = cm que a folha desce abaixo da serrinha.
 */
void ObjRoloPapel(FBuqueGeo& G, UMaterialInterface* Papel, UMaterialInterface* Lateral, UMaterialInterface* Tubo, UMaterialInterface* Serra,
	const FTransform& T, float Largura, float Raio, float Caimento, int32 Semente);

/**
 * Tesoura deitada: plano XY, Z para cima (apoiada em Z 0), laminas para +X, pino na origem. bFlorista: laminas curtas
 * e largas com cabos grossos de plastico; senao tesoura de fita (laminas compridas e finas, argolas pretas).
 */
void ObjTesoura(FBuqueGeo& G, UMaterialInterface* Lamina, UMaterialInterface* Cabo, const FTransform& T, float Abertura, bool bFlorista);

/** Alicate de poda (tesoura de poda de bypass) deitado: plano XY, laminas curvas para +X, cabos compridos com empunhadura. */
void ObjAlicatePoda(FBuqueGeo& G, UMaterialInterface* Lamina, UMaterialInterface* Cabo, UMaterialInterface* Mola, const FTransform& T, float Abertura);

/** Estilete deitado: corpo ao longo de +X, lamina saindo em +X. */
void ObjEstilete(FBuqueGeo& G, UMaterialInterface* Corpo, UMaterialInterface* Lamina, UMaterialInterface* Trava, const FTransform& T);

/** Borrifador em pe (base em Z 0): frasco translucido com agua, gatilho e bico para +X. */
void ObjBorrifador(FBuqueGeo& G, UMaterialInterface* Frasco, UMaterialInterface* Agua, UMaterialInterface* Gatilho, const FTransform& T);

/** Rolo de fita floral (ou fita adesiva): eixo Z local, ponta solta. */
void ObjFitaFloral(FBuqueGeo& G, UMaterialInterface* Fita, UMaterialInterface* Miolo, const FTransform& T);

/** Carretel de barbante de juta: eixo Z local, com uma volta solta pendurada (para -Y local). */
void ObjBarbante(FBuqueGeo& G, UMaterialInterface* Juta, const FTransform& T);

/** Balde de zinco/inox (base em Z 0): parede conica com frisos, borda enrolada, orelhas, alca deitada e agua. */
void ObjBalde(FBuqueGeo& G, UMaterialInterface* Metal, UMaterialInterface* Agua, const FTransform& T, float RaioBaixo, float RaioTopo,
	float Altura, float NivelAgua, bool bAlca);

/** Vaso de vidro cilindrico com fundo grosso e agua ate NivelAgua (cm). */
void ObjVasoVidro(FBuqueGeo& G, UMaterialInterface* Vidro, UMaterialInterface* Agua, const FTransform& T, float Raio, float Altura, float NivelAgua);

/** Folha de papel cortada deitada (plano XY, Larg em X e Comp em Y), cantos levantando (Curva cm). */
void ObjFolhaPapel(FBuqueGeo& G, UMaterialInterface* Mat, const FTransform& T, float Larg, float Comp, float Curva, int32 Semente);

/** Folha de celofane amassada deitada (plano XY). */
void ObjCelofane(FBuqueGeo& G, UMaterialInterface* Mat, const FTransform& T, float Larg, float Comp, int32 Semente);

/** Luminaria pendente: cupula esmaltada (origem no topo, abre para -Z), dentro iluminado, lampada e canopla. */
void ObjLuminaria(FBuqueGeo& G, UMaterialInterface* Cupula, UMaterialInterface* Dentro, UMaterialInterface* Lampada, UMaterialInterface* Metal,
	const FTransform& T, float Raio);

/** Percevejo de quadro (cabeca para +Z local, ponta para -Z). */
void ObjPercevejo(FBuqueGeo& G, UMaterialInterface* Mat, const FTransform& T);

/** Base ortonormal: rotacao que leva X local para EixoX e Y local para o mais perto de EixoY (perpendicularizado). */
FQuat GeoGiro(const FVector& EixoX, const FVector& EixoY);
