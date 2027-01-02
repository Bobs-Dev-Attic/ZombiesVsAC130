#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvATerrain.generated.h"

class UProceduralMeshComponent;

enum class EZvASurf : uint8 { Dirt, Grass, Sand, Rock, Snow, Cement, Water };

/** Low-poly ground that can be dug into, with water, pavement and plants. */
UCLASS()
class AZvATerrain : public AActor
{
	GENERATED_BODY()
public:
	static constexpr int32 N = 320;              // cells per side
	static constexpr double Cell = 4 * M;        // coarse cell
	static constexpr int32 Sub = 4;              // fine steps per cell where the ground is dug
	static constexpr double Half = N / 2 * Cell;
	static constexpr int32 ChunkCells = 20;
	static constexpr double NoWater = -1e9;

	struct FCraterSpec { double Radius, Depth; };
	static FCraterSpec CraterFor(EZvASurf S, EZvAWeapon W);

	AZvATerrain();
	void Generate();
	virtual void Tick(float Dt) override;

	double HeightAt(double X, double Y) const;
	FVector NormalAt(double X, double Y) const;
	/** Water level here, or NoWater. */
	double WaterAt(double X, double Y) const;
	EZvASurf SurfaceAt(const FVector& P) const;
	/** Top of the ice here, or NoWater where there is none or it is broken. */
	double IceTop(double X, double Y) const;
	bool HasIce() const { return Ice.Num() > 0; }
	/** True where somebody would go under: open water too deep to stand in, on a river that is otherwise frozen. */
	bool IsHole(double X, double Y) const;
	/** Breaks the ice round P. Light rounds only wear it down. Returns the squares opened. */
	int32 BreakIce(const FVector& P, double Radius, float Harm);
	int32 IceOpened = 0, IceMended = 0;
	static constexpr float Refreeze = 46; // seconds until a hole can be walked on again
	/** A trodden line in the snow from A to B. */
	void Track(const FVector& A, const FVector& B, double Width);
	/** Too deep or too steep to walk. */
	bool IsImpassable(double X, double Y) const;
	double StreamDistance(double X, double Y) const;

	/** Digs the hole this shell makes in whatever it landed on. */
	EZvASurf Crater(const FVector& P, EZvAWeapon W, float Scale = 1.f);
	/** Cuts a ditch with sloping sides, and throws the earth up beside it. */
	void Trench(const FVector2D& A, const FVector2D& B, double HalfWide, double Depth);
	/** Shreds, topples or burns plants near a blast. */
	void BlastPlants(const FVector& P, EZvAWeapon W);
	void Decal(const FVector& P, double Radius, const FLinearColor& Col, float Heat);
	void Pave(const FVector2D& From, const FVector2D& To, double Width, double TileLen, const FLinearColor& Col);
	void PaintMark(const FVector& P, const FVector& Size, double Yaw, const FLinearColor& Col);
	/** Middle of the road through the mountain pass. */
	static double PassX(double Y);
	/** The line of the Great Wall along its ridge. */
	static double WallY(double X) { return -40 * M + 26 * M * FMath::Sin(X / (110 * M)); }
	/** How far outside the delta camp's three walls a spot is; inside it is negative. */
	static double CampEdge(double X, double Y) { return FMath::Max3(-X, X * .5 + Y * .866, X * .5 - Y * .866) - 32 * M; }
	/** How far inland a spot on the island is. Negative at sea. */
	static double Inland(double X, double Y);
	/** Kinds 0 to 3 are a bare tree, a pine, a boulder and a bush. These two are put up by people, so they can stand on a road. */
	enum : int32 { StreetLight = 4, WaterTower = 5, NumPlants = 6 };
	void Plant(int32 Kind, const FVector2D& P, double Scale, double Yaw = -1);
	int32 PlantsNear(const FVector& P, double R) const { int32 K = 0; for (const FPlant& X : Plants) K += FVector::DistSquared2D(X.P, P) < R * R; return K; }
	int32 CratersDug = 0, PlantsBroken = 0, TilesBroken = 0;
	double DeepestDig() const;

private:
	struct FTile { FVector P, Size; FQuat Q; FLinearColor Col; int32 Inst; bool bAlive; bool bMark; };
	struct FPlant { FVector P; double Yaw, Scale, Wide; int32 Kind, Shape, Inst; FLinearColor Col; uint8 State; float Hp, T, Delay; FVector Dir; };
	TArray<float> Base;      // (N+1)^2 heights
	TArray<uint8> CellSurf;  // N^2
	TArray<float> WaterLvl;  // N^2
	TArray<float> Dig;       // fine (N*Sub+1)^2 offsets
	TBitArray<> Refined, Paved;
	TArray<FTile> Tiles;
	TArray<FPlant> Plants;
	TArray<double> StreamLvl;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Chunks;
	UInstancedStaticMeshComponent *TileIsm = nullptr, *DecalIsm = nullptr;
	/** One look of a kind of plant. All the looks of a kind fall, break and burn alike. */
	struct FShape { int32 Kind; FLinearColor Tint; float Share; UInstancedStaticMeshComponent* Ism; };
	TArray<FShape> Shapes;
	FLinearColor PlantCol[NumPlants];
	int32 NextDecal = 0;
	FRandomStream Rng{4471}, Kin{9127}; // looks have their own dice, so the places stay as they were

	double Raw(double X, double Y) const;
	double Shaped(double X, double Y) const;
	double StreamX(double Y) const;
	double StreamLevel(double Y) const;
	double CoarseAt(double X, double Y) const;
	float FineDig(int32 I, int32 J) const { return Dig[J * (N * Sub + 1) + I]; }
	FLinearColor SurfColor(EZvASurf S, int32 X, int32 Y) const;
	void BuildChunk(int32 CX, int32 CY);
	void BuildFar();
	void BuildWater();
	void BuildIce();
	double LevelAt(double X, double Y) const; // of the river, also just under its banks
	void DrawIce(int32 Section);
	TArray<float> Ice;       // thickness of each 2 m square, 0 to 1; under a half it is open water
	TArray<int32> Thin;      // squares that are freezing over
	TSet<int32> IceDirty;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> IceMesh;
	UInstancedStaticMeshComponent* TrackIsm = nullptr;
	TArray<FVector> TrackAt;
	int32 NextTrack = 0;
	float IceIn = 0;
	void BuildPlants();
	void SetPlant(FPlant& T, const FQuat& Lean);
	void BreakPlant(FPlant& T, const FVector& From, float Force);
	int32 AddInst(UInstancedStaticMeshComponent* C, const FTransform& T, const FLinearColor& Col, float Heat, float Pattern = 0);
};
