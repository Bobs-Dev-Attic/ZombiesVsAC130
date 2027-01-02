#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvAUnits.generated.h"

class UPhysicsConstraintComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UAnimSequenceBase;
struct FZvACharacterArt;

enum class EZvAUnit : uint8 { Zombie, Runner, Brute, Civilian, Soldier, Dummy };

/** Box bodies joined by joints; built when a unit dies, turned into a cheap corpse once it settles. */
USTRUCT()
struct FZvARagdoll
{
	GENERATED_BODY()
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Bodies;
	UPROPERTY() TArray<TObjectPtr<UPhysicsConstraintComponent>> Joints;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Skel;
	TArray<FLinearColor> Cols;
	struct FStump { int32 Body; FVector Local; double Size; };
	TArray<FStump> Stumps;
	bool bBleeds = false;
	float Age = 0;
	float Heat = .5f;
};

UCLASS()
class AZvAUnits : public AActor
{
	GENERATED_BODY()
public:
	static constexpr int32 NumParts = 10;
	enum class EState : uint8 { Move, Hold, Attack, Down };
	struct FUnit
	{
		int32 Id = 0;
		EZvAUnit Type = EZvAUnit::Zombie;
		EState State = EState::Move;
		FVector P = FVector::ZeroVector, V = FVector::ZeroVector;
		double Yaw = 0;
		float Girth = 1.f; // thin below 1, fat above
		uint8 Age = 0;     // civilians: 0 young, 1 middle-aged, 2 old
		bool bWalk = false; // getting its breath back
		float Walk = 0, Run = 0, Stamina = 1e9f, Rest = 0, Breath = 0; // civilians: two paces, and how long each lasts
		float Hp = 40, Phase = 0, Speed = 200, Scale = 1.3f, Timer = 0, Down = 0, Seed = 0;
		int32 Group = 0;
		float Fire = 0;    // seconds left burning
		uint16 Gone = 0;   // body parts blown off, one bit each
		bool bCrawl = false;
		bool bRun = false; // a soldier who has been told to leave
		uint8 Goal = 0;    // which walking route it follows
		FVector Post = FVector::ZeroVector; // where a soldier has been told to stand
		bool bPost = false;
		FVector Trod = FVector::ZeroVector; // where its last mark in the snow ends
		FLinearColor Skin, Shirt, Pants, Hair;
		USkeletalMeshComponent* Skel = nullptr;
		int32 AnimState = -1;
		uint8 Look = 0, Gait = 0; // which imported model it wears, and which of its walks
		bool IsFriendly() const { return Type == EZvAUnit::Civilian || Type == EZvAUnit::Soldier; }
		bool IsZombie() const { return Type <= EZvAUnit::Brute; }
	};

	AZvAUnits();
	/** Gives a civilian an age, a height, a weight and two paces. */
	static void Live(FUnit& U, FRandomStream& R);
	int32 Sunk = 0, SunkOurs = 0; // went through the ice: the dead, and our own people
	void Setup();
	virtual void Tick(float Dt) override;

	int32 Spawn(EZvAUnit T, const FVector& P, int32 Group = 0, bool bHold = false, int32 Goal = 0);
	/** A live wire: kills everyone within R of P. Returns how many of the dead, and how many of ours. */
	FIntPoint Shock(const FVector& P, double R);
	int32 Fried = 0;
	/** Something heavy landed on this spot. */
	void CrushAt(const FVector& P, double Radius, const FVector& Vel);
	/** A flying piece of wreckage passed through here. */
	void StrikeAt(const FVector& P, double Radius, const FVector& Vel, float Mass);
	/** One shot from someone on the ground at the nearest zombie. False if there is none in range. */
	bool Shoot(const FVector& From, double Range, float Dmg, float Chance);
	/** One shot at a particular unit. False if it is gone. */
	bool ShootAt(const FVector& From, int32 Id, float Dmg, float Chance);
	/** Id of the nearest zombie in range, within Arc degrees of Yaw and with no wall in between; 0 for none. */
	int32 Pick(const FVector& From, double Min, double Range, double Yaw, double Arc) const;
	/** A vehicle driving through. */
	void RunOver(const FVector& P, double Radius, const FVector& Vel);
	/** Sends a squad to a new position, by way of a walking route if it is far off. */
	void Order(int32 Group, const FVector& Post, int32 Goal);
	/** Sends everyone friendly towards a goal. */
	void Evacuate(int32 Goal);
	float Gnaw[4] = {};                          // damage done at each goal since the mission last looked
	bool bOpen[4] = {true, true, true, true};    // whether people can get in there
	uint8 TurnGoal = 0;                          // where the newly dead go
	float LastCrush = -100;  // when falling rubble last killed one of ours
	bool bTheirs = false;    // the blast being dealt with is from the ground forces, not the gunship
	int32 TheirKills = 0;    // the dead put down by the ground forces
	int32 Boarded[4] = {};   // people who have got in at each goal
	int32 Crushed = 0, Severed = 0, Crawlers = 0, Burst = 0;
	void ShockPass(const FVector& P, double R0, double R1, EZvAWeapon W, float Scale = 1.f);
	/** Sets light to anyone standing in a fire. */
	void Burn(const FVector& P, double Radius);
	TArray<TPair<FVector, float>> Burning; // where to draw flames this frame
	int32 Burnt = 0;
	/** Height above the ground of each body near a spot, for staged tests. */
	TArray<double> BodyHeights(const FVector& P, double Radius) const;
	int32 NextLook = -1, FirstLook = 0; // staged pictures choose the model
	int32 Settled = 0, OnRubble = 0; // bodies that have come to rest, and those lying on rubble
	bool SegmentHit(const FVector& A, const FVector& B, FVector& Out) const;
	int32 CountZombies() const;
	int32 CountGroup(int32 Group) const;
	int32 CountType(EZvAUnit T) const;
	double NearestFriendly(const FVector& P) const;
	void Clear(bool bCorpses);
	void SetThermal(bool bOn);
	int32 LiveRagdolls() const { return Ragdolls.Num(); }

	TArray<FUnit> Units;
	int32 Kills[(int32)EZvAWeapon::Count] = {};
	int32 CiviliansSaved = 0, CiviliansLost = 0, FriendlyFire = 0, SoldiersLost = 0, SoldiersSent = 0, BiggestBlast = 0;
	float BunkerHp = 100;

private:
	struct FPart { FTransform T; FVector Joint; };
	struct FPendingDeath { FUnit U; FVector Vel; float Tear; };
	struct FTurn { FVector P; float T; };
	struct FHurt { int32 Id; FVector Dir; float Dmg; };
	TArray<FHurt> Shots;
	void Pose(const FUnit& U, FPart (&Out)[NumParts]) const;
	static constexpr int32 ByCrush = 100; // killed by wreckage the player brought down
	static constexpr int32 ByFire = 101;
	static constexpr int32 ByWire = 102;
	void Kill(int32 I, const FVector& Vel, int32 Weapon, float Tear = 0.f);
	void Sever(FUnit& U, int32 Part, const FVector& Vel);
	/** Marks a limb as gone and hides it. */
	void Lose(FUnit& U, int32 Part);
	/** Gives one of the dead its own height, build, speed and old injuries. */
	void Vary(FUnit& U);
	void Maim(FUnit& U);
	void Stand(FUnit& U);
	int32 Aim(const FVector& From, double Range) const;
	void MakeRagdoll(const FUnit& U, const FVector& Vel, float Tear);
	void RetireRagdoll(int32 I);
	void AttachArt(FUnit& U);
	void PlayArt(FUnit& U);
	void PickStride(FUnit& U);
	const TArray<FZvACharacterArt>* ArtFor(EZvAUnit T) const;
	const FZvACharacterArt* ArtOf(const FUnit& U) const;
	static float HeatOf(EZvAUnit T);
	UPROPERTY() TArray<FZvARagdoll> Ragdolls;
	UPROPERTY() TArray<TObjectPtr<UObject>> ArtRefs;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> Fallen; // imported bodies left lying where they settled
	TArray<FPendingDeath> Dying;
	TArray<FTurn> Turning;
	FZvAInstances Bodies;
	UInstancedStaticMeshComponent* Corpses = nullptr;
	int32 NextCorpse = 0, NextId = 1, Blast = 0;
	bool bThermal = false;
};
