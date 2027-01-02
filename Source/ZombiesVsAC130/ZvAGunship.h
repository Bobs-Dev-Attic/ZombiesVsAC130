#pragma once
#include "GameFramework/Pawn.h"
#include "ZvACommon.h"
#include "ZvAHangar.h"
#include "ZvAGunship.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UMaterialParameterCollection;

enum class EZvASensor : uint8 { Day, WhiteHot, BlackHot };

/** The aircraft, AC-130U Spooky, AC-130J Ghostrider or, for one mission, the AC-47: flies a left-hand pylon turn and carries the weapons and their cameras. */
UCLASS()
class AZvAGunship : public APawn
{
	GENERATED_BODY()
public:
	AZvAGunship();
	void Setup();
	virtual void Tick(float Dt) override;

	/** Swaps between the two aircraft, with their looks and weapons. */
	void SetAircraft(bool bInGhost, bool bStandard = false, EZvAPlane InEra = EZvAPlane::Pick); // bStandard: as built, whatever the hangar says
	/** Swaps the weapons and cameras for the player's own pick. Times: how much of the usual load. Call after SetAircraft, which undoes it. */
	void Arm(const TArray<EZvAWeapon>& W, int32 Times, bool bEndless, EZvAPlane Cameras, bool bTracking);
	EZvAPlane Eyes = EZvAPlane::Pick; // whose cameras are aboard. The year's own, except in a scene the player built
	bool bOwn = false, bMaxAmmo = false, bTracker = false; // bTracker: marks every one of the dead
	EZvAPlane Era = EZvAPlane::Pick;
	bool bOld = false; // the AC-47 of 1965: miniguns and flares, and no camera for the dark
	/** A plain Hercules, without the guns, for another actor to fly. */
	void MakeTransport(AActor* For, TArray<UStaticMeshComponent*>& Spinning);
	FZvARig Rig;
	int32 Full[(int32)EZvAWeapon::Count] = {}; // rounds aboard at the start
	float Rate = 1, Heating = 1, Spread = 1, TopZoom = 1; // upgrades
	/** Seconds between shots as the aircraft is now. */
	float Wait(EZvAWeapon W) const;
	bool bGhost = false;
	/** What this aircraft carries, in the order of the number keys. */
	TArray<EZvAWeapon> Load = {EZvAWeapon::Gun25, EZvAWeapon::Gun40, EZvAWeapon::Gun105};
	int32 LoadMask() const { int32 B = 0; for (EZvAWeapon W : Load) B |= 1 << (int32)W; return B; }

	double Climb = 0, Tuck = 0; // flies this much higher and closer in, to see down between mountains
	void SetOrbit(const FVector& Centre, bool bSnap);
	/** Goes down to a smaller turn under low cloud, or back up. Closer to see, with less ground in reach. */
	void SetLow(bool bOn);
	bool bLow = false;
	/** How far from the middle of the turn the sight can be laid. */
	double Reach() const;
	double CloudBase() const { return LowZ + 42 * M; } // the cloud lies between the two turns
	const FVector& TurnCentre() const { return OrbitGoal; }
	/** Moves the orbit along with something without disturbing the gunner's aim. */
	void Follow(const FVector& Centre) { OrbitGoal = Centre; Aim = ClampAim(Aim); }
	void Select(EZvAWeapon W);
	/** Next kind of shell for the gun in use. */
	void CycleAmmo();
	void ZoomBy(int32 Steps);
	float Magnification() const;
	void SetSensor(EZvASensor S);
	void SetExternal(bool bOn);
	bool TryFire();
	void AimAt(const FVector& P) { Aim = ClampAim(P); }
	void Shake(float Amount, float Delay = 0.f);
	void Rearm();
	/** Comes in straight and level from Dist away and slides into the turn after Seconds. */
	void Arrive(float Seconds, double Dist) { InFor = InLeft = Seconds; InDist = Dist; }
	/** Where it joins the turn. Out points away from the target, which is its right-hand side. */
	FVector JoinPoint(FVector& Out, FVector& Fwd) const;
	const TArray<TObjectPtr<UStaticMeshComponent>>& Parts() const { return HullParts; }
	bool IsProp(const UStaticMeshComponent* C) const { return Props.Contains(C); }
	FVector MuzzlePos(EZvAWeapon W) const;

	EZvAWeapon Weapon = EZvAWeapon::Gun25;
	EZvASensor Sensor = EZvASensor::Day;
	bool bExternal = false, bZoom = false, // bZoom: right mouse held for the closest view
		 bInputOn = false, bWeaponsFree = false;
	int32 Unlocked = 1;
	FVector Aim = FVector::ZeroVector;
	float Cooldown[(int32)EZvAWeapon::Count] = {};
	int32 Ammo[(int32)EZvAWeapon::Count] = {};
	int32 AmmoType[(int32)EZvAWeapon::Count] = {};
	static constexpr int32 ZoomSteps = 6;
	int32 ZoomLevel = 1;
	float Flash = 0;      // light in the telescope from big shells close to the aim
	float Heat = 0;       // 25 mm barrel, 0-1
	bool bJammedHot = false;
	float SinceShot = 10;
	float CurrentFov() const;
	double SlantRange() const { return FVector::Dist(GetActorLocation(), Aim); }

private:
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USceneComponent> Hull;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Props;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> HullParts;
	bool bTrigger = false;
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> Mpc;
	struct FKick { float Amount, Delay; };
	TArray<FKick> Kicks;
	FVector OrbitCentre = FVector::ZeroVector, OrbitGoal = FVector::ZeroVector;
	float InFor = 0, InLeft = 0, Sunk = 0, LookIn = 0; // Sunk: 0 in the usual turn, 1 in the low one
	double LowZ = 196 * M;
	double TurnR() const;
	double TurnZ() const;
	void FindLow(bool bNow);
	double InDist = 0;
	float Glare = 0;
	double Theta = 1.2, ShakeAmt = 0, Clock = 0;
	FVector2D Look = FVector2D(35, -14);
	FVector ClampAim(const FVector& P) const;
	void Fly(float Dt);
	void ReadInput(float Dt);
	void PlaceCamera(float Dt);
	void BuildHull();
	void BuildOldHull();
	bool bUnarmed = false;
	bool bReady = false;
};
