#pragma once
#include "GameFramework/Actor.h"
#include "Async/Future.h"
#include "ZvACommon.h"
#include "ZvAVehicle.h"
#include "ZvAWorld.generated.h"

class AZvATerrain;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class UStaticMeshComponent;

/** What things are built from. Order matches the table in ZvAWorld.cpp. */
enum class EZvAMat : uint8 { Brick, Plywood, Stud, Drywall, Concrete, Metal, Glass, Roofing, Wood, Count };

struct FZvAMatSpec
{
	const TCHAR* Name;
	FLinearColor Col, Dust;
	float Hp;        // blast damage a piece shrugs off
	float Density;   // kg per cubic metre; decides how hard falling pieces hit
	float Drag;      // light sheets flutter
	int32 Shards;    // extra visual fragments when it breaks
	bool bBearing;   // holds up what is above
	bool bSolid;     // stops shells once exposed
	float Tough;     // joules needed to punch through one square metre of it
	float Bounce, Grip;
};
const FZvAMatSpec& ZvAMat(EZvAMat M);
/** Time of day and weather. */
enum class EZvALook : uint8 { Dusk, Dawn, Overcast, Noon, Night, Moon, Mist };
/** Speed (cm/s) left after a piece goes through a wall layer, or -1 when it cannot. Area is its leading face in square metres. */
double ZvAPunch(EZvAMat Wall, double MassKg, double Speed, double Area);
/** Leading face of a box flying along Dir, in square metres. */
double ZvAFrontArea(const FQuat& Q, const FVector& Size, const FVector& Dir);

/** One storey-sized block as the load solver sees it. */
struct FZvALoadBlock { FIntVector Cell; float Weight = 1, Strength = 1; bool bAlive = true; float Load = 0; int32 Overhang = -1; };
/**
 * Works out what every block is carrying. Weight goes straight down; blocks with nothing under them hang off
 * neighbours up to two bays away, which then carry it too. Overhang stays -1 for anything nothing holds up.
 */
void ZvASolveLoads(TArray<FZvALoadBlock>& Blocks);

/**
 * Structures. Each storey-sized block is one solid textured box until something hurts it. Then it opens
 * into the bricks, plywood, studs and drywall it is made of, and each piece breaks and falls on its own.
 */
UCLASS()
class AZvAWorld : public AActor
{
	GENERATED_BODY()
public:
	struct FPiece { EZvAMat Mat; FVector L, Size; FLinearColor Col; float Hp; int32 Inst = -1; bool bAlive = true; };
	struct FBlock
	{
		FVector P, Size;
		FLinearColor Col;
		FIntVector Cell;
		EZvAMat Skin = EZvAMat::Concrete;
		float Hp = 90.f, Heat = .14f;
		int32 Inst = -1;
		uint8 Faces = 0;       // which sides are outside walls: +X -X +Y -Y
		uint8 Windowed = 0;
		bool bAlive = true, bOpen = false, bRoof = false;
		float Strength = 1e9f; // load it was built to carry
		float Char = 0;        // how far fire has eaten into it
		TArray<int32, TInlineAllocator<5>> Trim;
		TArray<FPiece> Pieces;
	};
	struct FBuilding
	{
		TArray<FBlock> Blocks;
		TMap<FIntVector, int32> Map;
		FQuat Rot = FQuat::Identity;
		FVector Centre = FVector::ZeroVector;
		double Radius = 0;
		int32 Alive = 0;
		bool bIndestructible = false, bBridge = false;
		float Thick = 1; // divides the damage it takes
		TArray<int32, TInlineAllocator<4>> Feet; // or on these lengths only, if it has any
		int32 Seam = -1; // a drawbridge: the two halves meet after this length, and neither holds the other
		int32 Piers = 0; // a long bridge stands on a pier under every this many lengths
		// Coming down as one piece: tips over an edge or drops, breaking up from the first contact.
		bool bFalling = false, bTopple = false;
		FVector Vel = FVector::ZeroVector, Axis = FVector::XAxisVector, Pivot = FVector::ZeroVector;
		double Rate = 0, Tilt = 0, Tall = 1;
		float FallAge = 0, DustIn = 0;
		FVector VelAt(const FVector& P) const { return Vel + (Axis * Rate ^ (P - Pivot)); }
		float Integrity() const { return Blocks.Num() ? (float)Alive / Blocks.Num() : 0.f; }
	};

	static constexpr double RangeX = 430 * M;
	static constexpr int32 GridN = 300;
	static constexpr double CellSize = 4 * M;

	AZvAWorld();
	/** Builds the place in Parts steps, so a loading screen can be drawn in between. */
	static constexpr int32 Parts = 5;
	void Generate(int32 Part);
	virtual void Tick(float Dt) override;

	UPROPERTY() TObjectPtr<AZvATerrain> Terrain;
	double HeightAt(double X, double Y) const;
	/** Where feet go: ground, or the deck of a bridge that is still standing. */
	double StandAt(double X, double Y) const;
	bool IsWading(double X, double Y) const;

	int32 Damage(const FVector& P, EZvAWeapon W, float Scale = 1.f);
	/** Test aid: knocks out the ground floor on one side. */
	void Undermine(int32 B, const FVector& Side);
	/** Fire eats wood, board and roofing near P. */
	void Burn(const FVector& P, double Radius, float Dmg);
	/** Finds a damaged, still standing room near P for a fire to take hold in. */
	bool FindFuel(const FVector& P, double Radius, FVector& Out, int32& B, int32& I);
	bool IsStanding(int32 B, int32 I) const { return Buildings.IsValidIndex(B) && Buildings[B].Blocks[I].bAlive && !Buildings[B].bFalling; }
	/** Moves a flying fragment into whatever wall is in its way: through it, or off it. True if it touched one. */
	bool Collide(FVector& P, FVector& V, float Dt, float Mass, const FVector& Size, const FQuat& Q, EZvAMat Mat);
	/** Armour-piercing shot: makes a hole and says whether it kept going. */
	bool Pierce(const FHitResult& H, const FVector& Dir);
	void ShockPass(const FVector& P, double R0, double R1, float Speed);
	void TerrainChanged(const FVector& P, double Radius);
	/** Works out again where people can walk, round P. */
	void Rewet(const FVector& P, double Radius);
	/** Throws a loose piece. Big ones are physical and crush what they land on. */
	/** MassKg is for hollow things like a car door; 0 works it out from the size. Those are always physical. */
	void SpawnDebris(EZvAMat Mat, const FTransform& T, const FVector& Size, const FVector& Vel, const FLinearColor& Col, float MassKg = 0);
	/** Something heavy ran into one of our walls at P. */
	void Knock(const UPrimitiveComponent* Wall, const FVector& P, float Dmg) { if (IsWall(Wall) && Knocks.Num() < 40) Knocks.Add({P, Dmg}); }
	/** Makes people walk round a box standing here, or lets them through again. */
	void Obstruct(const FVector& P, const FVector& Size, const FQuat& Rot, int32 Delta);
	struct FParked { EZvARide Type; FVector2D At; double Yaw; FLinearColor Paint; };
	/** A road with a power line down one side, Off from its middle. */
	struct FStreet { FVector2D A, B; double Off; bool bDead = false; }; // bDead: no power in it
	/** The middle of a front garden's edge. Yaw faces the road, and the garden runs Half metres each way. */
	struct FLot { FVector2D P; double Yaw, Half; bool bFence; };
	TArray<FStreet> Streets;
	TArray<FLot> Lots;
	/** Street objects that belong to this place and its year. */
	struct FThing { EZvAProp Kind; FVector2D P; double Yaw; };
	TArray<FThing> Things;
	void Furnish();
	/** Streets and buildings from a real map. */
	void BuildCity(const TArray<FLinearColor>& Walls, const TArray<FLinearColor>& Offices, const FLinearColor& Stone, const FLinearColor& Tile, float Ruin);
	TArray<FVector2D> Piles; // burning rubbish
	TArray<FVector2D> Embers; // houses that have nearly burnt out
	static constexpr double StopsAt[4][2] = {{-130, 0}, {0, -64}, {64, 32}, {130, 64}}; // where the school bus calls
	TArray<FParked> Parked; // where the town has cars; AZvARides puts them there

	int32 AddBuilding(const FVector2D& At, double Yaw, FIntVector Dim, const FLinearColor& Col, float Ruin, EZvAMat Skin);
	TArray<FBuilding> Buildings;

	bool IsBlocked(const FVector& P) const;
	FVector FindOpen(const FVector& Near, double MinR, double MaxR) const;
	/** Walking routes. Each field leads everywhere on the map to its own goal; field 0 is Shelter Echo. */
	static constexpr int32 MaxFields = 4;
	/** bNow waits for the new routes; otherwise they are worked out in the background and arrive a frame or two later. */
	void SetGoal(int32 Field, const FVector& P, double Half, bool bNow = true);
	FVector GoalAt(int32 Field) const { return Fields[Field].P; }
	double GoalHalf(int32 Field) const { return Fields[Field].Half; }
	FVector FlowDir(const FVector& P, int32 Field = 0) const;
	double FlowDistance(const FVector& P, int32 Field = 0) const;
	/** The walking route from a spot, stopping Short cells from its goal. */
	TArray<FVector2D> Route(const FVector& From, int32 Field, double Short) const;

	void SetLook(EZvALook L);
	/** Nothing but black around the camera, for the view from space. */
	void HideSky(bool bHide);
	/** Hands tearing at a wall near P. */
	void Claw(const FVector& P) { Hurt(P, 260, 24, 90); }
	/** A building of any outline: Has says which cells are there. Floor puts it on something other than the ground. Glassy is the share of outside walls with a window. */
	int32 AddShape(const FVector2D& At, double Yaw, FIntVector Dim, const FLinearColor& Col, EZvAMat Skin, TFunctionRef<bool(int32, int32, int32)> Has, float Glassy = .78f, double Floor = 1e9, double Big = 1);
	// Big structures, in ZvAPlaces.cpp
	int32 AddGreatBridge(double X0, double X1, double Y);
	/** Tower Bridge, from south to north across X = 0. Its towers go in TowerN and TowerS. */
	int32 AddTowerBridge(double Reach);
	int32 TowerN = -1, TowerS = -1;
	int32 Basil = -1; // the cathedral on Red Square
	static FVector SquareAt() { return FVector(28, -172, 0) * M; }
	static FVector QuayAt() { return FVector(74, -64, 0) * M; }
	/** Where a broken bridge has its first gap, going south to north, or false if it can be crossed. */
	bool FindGap(int32 B, FVector& Out) const;
	int32 AddStadium(const FVector2D& At, double Yaw);
	int32 AddControlTower(const FVector2D& At);
	/** Drops any stretch of a long bridge left with neither a pier nor a bank. */
	void DropSpans(int32 B, const FVector& From);
	void AddRadioMast(const FVector2D& At, double High);
	int32 Bunker = -1; // the command bunker in the delta camp
	static FVector CampusAt() { return FVector(196, -66, 0) * M; }
	static FVector HamletAt() { return FVector(-196, 0, 0) * M; }
	int32 Hives[3] = {-1, -1, -1}; // the strongpoints in the north half of An Loc
	static FVector DropAt() { return FVector(-52, 146, 0) * M; }
	int32 Relay = -1; // the building at the top of the pass
	static constexpr double PassEnd = 300 * 100.;
	TArray<FVector2D> PassRoad() const; // south to north
	int32 Terminal = -1, Tower = -1, Mall = -1, Stadium = -1;
	int32 AddCrash(const FVector2D& At, double Yaw);
	/** Strength left in the weakest span, 0 to 1. */
	float BridgeHealth(int32 B) const;
	void ReinforceBridge(int32 B, float Hp);
	/** Makes a building take this many times the punishment. */
	void Fortify(int32 B, float Times) { Buildings[B].Thick *= Times; for (FBlock& K : Buildings[B].Blocks) K.Strength *= Times; }
	void PoundBridge(int32 B, const FVector& P, float Dmg);
	int32 Clinic = -1, School = -1, Station = -1, Bridges[3] = {-1, -1, -1};
	static FVector PadAt() { return FVector(81, 81, 0) * M; }

	UMaterialInstanceDynamic* Paint(const FLinearColor& Col, float Heat);
	/** Fog between the aircraft and the ground, 0 clear to 1 blind, on top of the haze each light has. */
	void SetAir(float Thick);
	/** Rain dims the light. Lightning fills the whole map with it. */
	void SetStorm(float Rain, float Flash);
	/** Draws the banks of low cloud where the weather has them. */
	void ShowCloud(const struct FZvAWeather& Sky, bool bShow);
	/** The highest ground or building on a ring round C. */
	double Highest(const FVector& C, double R, double Wide) const;
	FLinearColor LookFogCol = FLinearColor::Gray;
	float AirFog = -1, LookFog = .006f, LookPower = 1, LookAmb = 1, StormRain = 0, StormFlash = 0;
	void SetSensorLook(bool bThermal);

	int32 BlocksOpened = 0, PiecesBroken = 0, DebrisHits = 0, Punched = 0, Bounced = 0, Collapses = 0, Toppled = 0, Overloads = 0, Collateral = 0;
	int32 HitReports = 0, Demoted = 0, Caught = 0, Tunnelled = 0; // debris counters; Tunnelled is only counted with -ZvATunnel
	int32 LiveDebris() const;
	/** Test aid: standing wall pieces that touch nothing holding them up, and rubble lying on thin air. */
	FIntPoint CountFloating() const;
	int32 Hung = 0, Slipped = 0; // pieces dropped, and rubble that fell again, because nothing held them any more
	/** Height of whatever is right below P: ground, bridge, roof or floor. */
	double SurfaceUnder(const FVector& P) const;

private:
	struct FDebris { UStaticMeshComponent* C = nullptr; EZvAMat Mat = EZvAMat::Brick; FVector Size, LastV, LastP = FVector::ZeroVector; FLinearColor Col; float Age = 0, Mass = 1, Still = 0, SoundCd = 0; bool bOn = false, bTells = false; };
	struct FLate { EZvAMat Mat; FTransform T; FVector Size, Vel; FLinearColor Col; float Mass; bool bMust; float Wait; }; // a piece whose body is made in a coming frame
	struct FRef { int32 B = -1, I = -1; };
	struct FFall { int32 B, I; float Delay; FVector From; float Push; };
	struct FGroan { int32 B, I; float Left, Next; };
	struct FCrush { FVector P; double R; float Delay; };
	struct FKnock { FVector P; float Dmg; };
	struct FDent { FVector P, V; TWeakObjectPtr<UPrimitiveComponent> C; float Mass; }; // debris that hit a vehicle
	struct FDeck { int32 B, I; };
	struct FHang { int32 B, I, N; };                                             // N is -1 for a whole block
	struct FRest { FVector P = FVector::ZeroVector, Size = FVector::ZeroVector; FQuat Q = FQuat::Identity; bool bHigh = false; int32 Solid = -1; }; // one lying piece of rubble; Solid is its shape for bodies to land on
	struct FSlip { int32 I; double Z; float V; FQuat Q; };                       // rubble on its way down again
	UPROPERTY() TMap<uint32, TObjectPtr<UMaterialInstanceDynamic>> Paints;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> DebrisComps;
	UPROPERTY() TObjectPtr<class UExponentialHeightFogComponent> Fog;
	UPROPERTY() TObjectPtr<class UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<class USkyLightComponent> Amb;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Dome;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> CloudBanks;
	float CloudIn = 0;
	UInstancedStaticMeshComponent *BlockIsm = nullptr, *TrimIsm = nullptr, *HardIsm = nullptr, *SoftIsm = nullptr, *RubbleIsm = nullptr, *BaseIsm = nullptr;
	TArray<int32> FreeHard, FreeSoft;
	TArray<FRef> BlockRef, HardRef; // which block an instance belongs to
	UPROPERTY() TArray<TObjectPtr<class UPhysicalMaterial>> PhysMats;
	TArray<FDebris> Debris;
	TArray<FFall> Falling;
	TArray<FGroan> Groans;
	TMap<int32, FVector> Unsettled; // buildings to re-check, and where they were hit
	int32 Traces = 0;
	float CollapseCd = 0;
	TArray<FCrush> Crushes;
	TArray<FKnock> Knocks;
	TArray<FDent> Dents;
	TArray<FDeck> Decks;
	TMap<int32, float> Hanging;             // buildings whose loose pieces are to be looked at, and when
	TArray<FHang> Drops;
	TArray<FRest> Rests;                    // by rubble instance
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> RubbleSolid; // never drawn
	TArray<int32> SolidOf;                  // which rubble each solid shape belongs to
	int32 NextSolid = 0;
	void Solidify(int32 Rest);
public:
	int32 BodyHits = 0;                     // heavy pieces that struck a body
	int32 NumSolid() const { return SolidOf.Num(); }
	void LayRubble(const FTransform& T) { Rubble(T, FLinearColor(.4f, .4f, .4f)); } // for staged tests
private:
	TArray<FSlip> Slips;
	TArray<TPair<FVector, double>> Shaken;  // where the ground or a floor has just gone
	TArray<uint8> Solid, Wet;
	struct FField { FVector P = FVector::ZeroVector; double Half = 0; TArray<uint16> D; bool bDirty = false; };
	FField Fields[MaxFields];
	float DeckHp = 150.f;
	float FlowTimer = 0;
	bool bFlowDirty = true;
	FDebris* FreeDebris(float Mass, bool bMust);
	void Wake(const FLate& L);
	static void Tell(FDebris& D, double Speed);
	void Catch(FDebris& D, FVector& P, FVector& V);
	int32 NextRubble = 0, NextRest = 0, PhysicsBudget = 0, Woken = 0;
	TArray<FLate> Late;
	FRandomStream Rng{1130};

	int32 AddInst(UInstancedStaticMeshComponent* C, const FTransform& T, const FLinearColor& Col, float Heat = .14f, float Pattern = 0.f);
	void SetInst(UInstancedStaticMeshComponent* C, int32 I, const FLinearColor& Col, float Heat, float Pattern);
	int32 AddBlock(FBuilding& B, FIntVector Cell, const FVector& P, const FVector& Size, const FLinearColor& Col, float Hp, EZvAMat Skin, float Heat = .14f);
	void Finish(FBuilding& B);
	void Open(FBuilding& B, FBlock& K);
	void MakePieces(FBlock& K);
	void ShowPieces(int32 BI, int32 I);
	/** Drops the block if too little of it is left to stand. */
	bool Weaken(int32 BI, int32 I, const FVector& From, float Push);
	/** Lets fast, heavy pieces go through what is in their way. Physics handles the ones that bounce. */
	void Punch(FDebris& D, float Dt);
	void DropPiece(FBuilding& B, FBlock& K, FPiece& Pc, const FVector& From, float Push);
	void Break(int32 B, int32 I, const FVector& From, float Push);
	void CheckSupport(int32 B, const FVector& From);
	float Sound(const FBlock& K) const; // share of the load-bearing parts still standing
	void Solve(int32 B, const FVector& From);
	int32 Detach(int32 B, const TArray<int32>& Which);
	void Release(int32 B, const FVector& Lean, bool bTopple);
	void Descend(int32 B, float Dt, int32& Budget);
	/** Drives something into a wall. Returns the speed it comes out with, or -1 if the wall stopped it. */
	double Ram(const FHitResult& H, const FVector& P, const FVector& Dir, double Speed, double Mass, double Area, double Reach);
	int32 Hurt(const FVector& P, double Radius, float Dmg, float Push, bool bScorch = false);
	void Settle(FDebris& D, bool bLeave = true);
	void Rubble(const FTransform& T, const FLinearColor& Col, bool bSettled = false);
	bool IsHeld(const FRest& R, bool bAtRest) const;
	void TickRubble(float Dt);
	void FindHanging(int32 B, TArray<FHang>& Out) const;
	bool IsWall(const UPrimitiveComponent* C) const;
	void MarkSolid(const FBlock& B, const FQuat& Rot, int32 Delta);
	void RebuildWet();
	void RebuildFlow(int32 Field);
	static TArray<uint16> SolveFlow(const TArray<uint8>& Solid, const TArray<uint8>& Wet, const FVector& P, double Half);
	TFuture<TArray<uint16>> Solving;
	int32 SolvingField = -1;
	static int32 CellAt(double V) { return FMath::FloorToInt32(V / CellSize) + GridN / 2; }
	void BuildTown();
	/** Street lights down both sides of a road in turn, most of them still standing. */
	void Lamps(const FVector2D& A, const FVector2D& B, double Half);
	/** A water tower at the nearest clear ground. */
	void AddWaterTower(const FVector2D& P);
	void BuildValley();
	void BuildPass();
	void BuildDelta();
	void BuildIsland();
	void BuildAnLoc();
	void BuildPanama();
	void BuildLondon();
	void BuildMoscow();
	void BuildSuburb();
	void BuildCapitol();
	void BuildMidtown();
	// In ZvALandmarks.cpp
	void BuildGiza();
	void BuildGreatWall();
	void BuildTibet();
	void BuildSydney();
	void BuildSeattle();
	void MakeDebris();
	/** Decoration that goes when its block does. L and Size are in metres, L from the middle of the block. */
	void OnBlock(FBuilding& B, FBlock& K, const FVector& L, const FVector& Size, const FLinearColor& Col, const FRotator& Turn = FRotator::ZeroRotator);
	void PaintPad(const FVector& P, double R);
public:
	static FVector LiftAt(); // where the helicopters land
	static FVector WharfAt() { return FVector(18, -8, 0) * M; }
	int32 Sphinx = -1, Temple = -1, Opera = -1, Needle = -1, Power = -1;
	/** Snow hanging over the valley. T runs from 0 to 1 while it comes down. */
	struct FShelf { FVector Top, To; int32 Building = -1; float T = -1; };
	TArray<FShelf> Shelves;
	void LaySnow(int32 I);
	int32 Capitol = -1;
	/** In Midtown, towers that will block an avenue if they come down. */
	struct FBlockade { FVector At; double Wide; TArray<int32> Towers; bool bShut = false; };
	TArray<FBlockade> Avenues;
	void ShutAvenue(int32 I);
private:
	/** One of seven kinds of house, its front towards Yaw. */
	int32 AddHouse(const FVector2D& At, double Yaw, int32 Kind, bool bBurnt);
	/** A pitched roof in two slabs over a building two rooms wide. It goes with the rooms under it. */
	void Gable(int32 B, const FLinearColor& Col, float Gaps = 0);
	/** Something too solid to break. */
	void Fixed(const FVector& P, const FVector& Size, const FRotator& R, const FLinearColor& Col);
	void BuildLights();
	UFUNCTION() void OnDebrisHit(UPrimitiveComponent* Me, AActor* Other, UPrimitiveComponent* OtherComp, FVector Impulse, const FHitResult& Hit);
};
