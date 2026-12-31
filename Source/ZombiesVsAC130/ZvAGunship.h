#pragma once
#include "GameFramework/Pawn.h"
#include "ZvACommon.h"
#include "ZvAGunship.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UMaterialParameterCollection;

enum class EZvASensor : uint8 { Day, WhiteHot, BlackHot };

/** The aircraft: flies a left-hand pylon turn and carries the three guns and their cameras. */
UCLASS()
class AZvAGunship : public APawn
{
	GENERATED_BODY()
public:
	AZvAGunship();
	void Setup();
	virtual void Tick(float Dt) override;

	void SetOrbit(const FVector& Centre, bool bSnap);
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
	FVector MuzzlePos(EZvAWeapon W) const;

	EZvAWeapon Weapon = EZvAWeapon::Gun25;
	EZvASensor Sensor = EZvASensor::Day;
	bool bExternal = false, bZoom = false, // bZoom: right mouse held for the closest view
		 bInputOn = false, bWeaponsFree = false;
	uint8 Unlocked = 1;
	FVector Aim = FVector::ZeroVector;
	float Cooldown[(int32)EZvAWeapon::Count] = {};
	int32 Ammo[(int32)EZvAWeapon::Count] = {};
	int32 AmmoType[(int32)EZvAWeapon::Count] = {};
	static constexpr int32 ZoomSteps = 6;
	int32 ZoomLevel = 1;
	float Heat = 0;       // 25 mm barrel, 0-1
	bool bJammedHot = false;
	float SinceShot = 10;
	float CurrentFov() const;
	double SlantRange() const { return FVector::Dist(GetActorLocation(), Aim); }

private:
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USceneComponent> Hull;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Props;
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> Mpc;
	struct FKick { float Amount, Delay; };
	TArray<FKick> Kicks;
	FVector OrbitCentre = FVector::ZeroVector, OrbitGoal = FVector::ZeroVector;
	double Theta = 1.2, ShakeAmt = 0, Clock = 0;
	FVector2D Look = FVector2D(35, -14);
	FVector ClampAim(const FVector& P) const;
	void Fly(float Dt);
	void ReadInput(float Dt);
	void PlaceCamera(float Dt);
	void BuildHull();
	bool bReady = false;
};
