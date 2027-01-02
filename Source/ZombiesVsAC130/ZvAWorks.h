#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvAWorks.generated.h"

/** The last six are what people put up from whatever they had. */
enum class EZvAWork : uint8 { Bags, Block, Wire, Planks, Pallets, Doors, Mesh, Junk, Wreck, Count };

/** One length of sandbags, concrete or barbed wire. The dead stop at it, or wade through it, until it gives way. */
struct FZvABarrier
{
	EZvAWork Kind = EZvAWork::Bags;
	FVector P = FVector::ZeroVector; // on the ground, in the middle
	double Yaw = 0;                  // the way it runs
	FVector2D H = FVector2D(100, 30); // half length and half depth
	float Hp = 100, MaxHp = 100;
	float Mend = 0; // how far people have got with putting it up again
	bool IsMakeshift() const { return Kind >= EZvAWork::Planks; }
	bool Burns() const { return Kind == EZvAWork::Planks || Kind == EZvAWork::Pallets || Kind == EZvAWork::Doors || Kind == EZvAWork::Junk; }
	bool CanMend() const { return Kind != EZvAWork::Block && Kind != EZvAWork::Wreck; }
	static FZvABarrier Make(EZvAWork Kind, const FVector& P, double Yaw);
	/** Seconds one pair of hands needs to get through. */
	float Lasts() const { return Hp / 2; }
	/**
	 * Someone has just walked Step and is now at P. Moves them back to where they can be, and wears the barrier down by
	 * Work for each second. True if they touched it.
	 */
	bool Meet(FVector& P, const FVector& Step, double Girth, float Work, float Dt);
};

/** A dug ditch. The dead fall in, climb out slowly, and fill it with their own. */
struct FZvADitch
{
	FVector2D A = FVector2D::ZeroVector, B = FVector2D::ZeroVector;
	double Half = 160, Depth = 210; // half width, and depth in the middle
	bool bStakes = false;           // dug by soldiers
	static constexpr double Bay = 400;
	TArray<float> Fill;             // share of each 4 m length that is full, 0 to 1
	static FZvADitch Make(const FVector2D& A, const FVector2D& B, bool bStakes);
	/** Which length P is over, or -1. */
	int32 BayAt(const FVector& P) const;
	/** Share of its speed something keeps in there. */
	static float Pace(float Full, bool bBrute) { return FMath::Lerp(bBrute ? .42f : .15f, .92f, FMath::Clamp(Full, 0.f, 1.f)); }
	/** What one body adds. */
	float PerBody() const { return bStakes ? .09f : .13f; }
};

/** What the ground forces have built: barriers, and machine guns behind sandbags. */
UCLASS()
class AZvAWorks : public AActor
{
	GENERATED_BODY()
public:
	/** A machine gun that covers one direction. It needs at least one of its crew alive. */
	struct FNest
	{
		FVector P = FVector::ZeroVector;
		double Yaw = 0, Gun = 0;    // the way it faces, and where the barrel points now
		int32 Group = 0, Size = 0, Left = 0;
		int32 Target = 0;           // id of a unit
		float Burst = 0, Rest = 0, Next = 0, Look = 0;
		int32 Rounds = 0;
		bool bContact = false, bGone = false;
	};
	AZvAWorks();
	void Setup();
	virtual void Tick(float Dt) override;
	/** A straight line of them. Every Gap-th length is left out, for people to get through; 0 for none. */
	void Line(EZvAWork Kind, const FVector& From, const FVector& To, int32 Gap = 0);
	void AddNest(const FVector& P, double Yaw);
	/** A fence of odds and ends. Nothing is put where a wall or a car is, nor within 4 m of the way from Gate to GateTo. */
	void Fence(const FVector& From, const FVector& To, const FVector& Gate = FVector::ZeroVector, const FVector& GateTo = FVector::ZeroVector);
	/** One all the way round a building, Off outside its walls, with a gate towards Out. */
	void Yard(const FVector& C, const FVector2D& Half, double Off, const FVector& Out);
	/** Digs a ditch. Roads are left alone, so they are the way through. */
	void Dig(const FVector& From, const FVector& To, bool bStakes);
	/** Share of its speed one of the dead keeps at P, 1 outside any ditch. Lift is how far bodies underneath raise it. */
	float Ditched(const FVector& P, bool bBrute, double& Lift, bool& bStakes) const;
	void Bury(const FVector& P);
	void Burn(const FVector& P, double Radius, float Dmg);
	TArray<FZvADitch> Ditches;
	int32 Mended = 0, Ours = 0, Caved = 0, Buried = 0, Breached = 0; // put up again; broken and caved in by heavy rounds; bodies in ditches; fences the dead got through
	float Fullest = 0;
	int32 Held = 0;                 // the dead at a fence just now
	/** See FZvABarrier::Meet. */
	bool Meet(FVector& P, const FVector& Step, double Girth, float Work, float Dt);
	void Blast(const FVector& P, double Radius, float Dmg, float Throw);
	/** A big shell brings the sides of a ditch down, and the dead walk over. */
	void Cave(const FVector& P, double Radius);
	TArray<FZvABarrier> Barriers;
	TArray<FNest> Nests;
	int32 Broken = 0;
	static constexpr double NestRange = 62 * M, NestArc = 65; // degrees to either side

private:
	FZvAInstances Boxes, Guns, Walls;
	FLinearColor BagCol;
	bool bBags = false;
	bool bStale = true;
	float MendIn = 0;
	int32 HeldNow = 0;
	FRandomStream Rng{6021};
	void Break(FZvABarrier& B, const FVector& Push);
	void Draw(const FZvABarrier& B);
};
