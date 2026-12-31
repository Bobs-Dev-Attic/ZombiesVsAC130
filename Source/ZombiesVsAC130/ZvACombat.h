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
	int32 InFlight(EZvAWeapon W) const;
	/** Seconds until the next shell of this type lands, or -1. */
	float TimeToImpact(EZvAWeapon W) const;
	int32 Fired[(int32)EZvAWeapon::Count] = {};
	int32 Detonations = 0;
private:
	struct FShell { FVector P, V; EZvAWeapon W; float Age, Eta; int32 Type; float Fuze = -1; int32 Walls = 0; };
	struct FShock { FVector P; EZvAWeapon W; double R; float Scale; };
	TArray<FShell> Shells;
	TArray<FShock> Shocks;
};
