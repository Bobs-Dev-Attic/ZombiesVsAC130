#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvAWorks.generated.h"

enum class EZvAWork : uint8 { Bags, Block, Wire };

/** One length of sandbags, concrete or barbed wire. The dead stop at it, or wade through it, until it gives way. */
struct FZvABarrier
{
	EZvAWork Kind = EZvAWork::Bags;
	FVector P = FVector::ZeroVector; // on the ground, in the middle
	double Yaw = 0;                  // the way it runs
	FVector2D H = FVector2D(100, 30); // half length and half depth
	float Hp = 100, MaxHp = 100;
	static FZvABarrier Make(EZvAWork Kind, const FVector& P, double Yaw);
	/** Seconds one pair of hands needs to get through. */
	float Lasts() const { return Hp / 2; }
	/**
	 * Someone has just walked Step and is now at P. Moves them back to where they can be, and wears the barrier down by
	 * Work for each second. True if they touched it.
	 */
	bool Meet(FVector& P, const FVector& Step, double Girth, float Work, float Dt);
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
	/** See FZvABarrier::Meet. */
	bool Meet(FVector& P, const FVector& Step, double Girth, float Work, float Dt);
	void Blast(const FVector& P, double Radius, float Dmg, float Throw);
	TArray<FZvABarrier> Barriers;
	TArray<FNest> Nests;
	int32 Broken = 0;
	static constexpr double NestRange = 62 * M, NestArc = 65; // degrees to either side

private:
	FZvAInstances Boxes, Guns, Walls;
	FLinearColor BagCol;
	bool bBags = false;
	bool bStale = true;
	void Break(FZvABarrier& B, const FVector& Push);
	void Draw(const FZvABarrier& B);
};
