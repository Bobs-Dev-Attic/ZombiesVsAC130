#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvACombat.generated.h"

/** Flies shells, detonates them, and sweeps the blast outwards so things fall in order of distance. */
UCLASS()
class AZvACombat : public AActor
{
	GENERATED_BODY()
public:
	AZvACombat();
	virtual void Tick(float Dt) override;
	void Fire(EZvAWeapon W, const FVector& Muzzle, const FVector& Aim, int32 Type = 0);
	void Detonate(const FVector& P, EZvAWeapon W, int32 Type = 0);
	/** The laser: burns whatever the line to Aim meets first. Called for each pulse while the trigger is held. */
	void Beam(const FVector& Muzzle, const FVector& Aim);
	struct FHeld { FVector P; EZvAWeapon W; int32 Type; };
	TArray<FHeld> Held;   // shells that hit in the same frame as another big one, for the next frame
	uint64 LastBig = 0;   // frame of the last one
	int32 InFlight(EZvAWeapon W) const;
	/** Missiles and bombs on their way: where each is and the seconds it has left. */
	void Guided(TArray<TPair<FVector, float>>& Out, bool bLaserOnly = false) const;
	/** Seconds until the next shell of this type lands, or -1. */
	float TimeToImpact(EZvAWeapon W) const;
	int32 Fired[(int32)EZvAWeapon::Count] = {};
	int32 Detonations = 0;
private:
	struct FShell { FVector P, V; EZvAWeapon W; float Age, Eta; int32 Type; float Fuze = -1; int32 Walls = 0; FVector Goal = FVector::ZeroVector; FVector Push = FVector::ZeroVector; };
	void Steer(FShell& S, float Dt);
	void Scatter(const FVector& P, int32 Type); // a cluster bomb opens
	void Flood(const FVector& P, int32 Type);   // napalm spreads
	FVector BeamEnd = FVector::ZeroVector;
	float BeamFor = 0;
	struct FShock { FVector P; EZvAWeapon W; double R; float Scale; };
	TArray<FShell> Shells;
	TArray<FShock> Shocks;
};
