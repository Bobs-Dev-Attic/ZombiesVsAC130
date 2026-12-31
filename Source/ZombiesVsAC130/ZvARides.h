#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvARides.generated.h"

enum class EZvARide : uint8 { GunTruck, Bus, Fuel, Ambulance, Helo };

/** Friendly vehicles: a convoy that drives a route, and rescue helicopters. Built from boxes like the people are. */
UCLASS()
class AZvARides : public AActor
{
	GENERATED_BODY()
public:
	enum class EFly : uint8 { Inbound, Landed, Outbound, Gone };
	struct FRide
	{
		int32 Id = 0;
		EZvARide Type = EZvARide::Bus;
		FVector P = FVector::ZeroVector, V = FVector::ZeroVector;
		FRotator R = FRotator::ZeroRotator;
		float Hp = 100, MaxHp = 100, Timer = 0, Heat = 0;
		double Along = 0;                // metres driven, in cm
		EFly Fly = EFly::Inbound;
		FVector Pad = FVector::ZeroVector, From = FVector::ZeroVector;
		float T = 0, Stay = 0;           // seconds in this state, longest wait on the ground
		bool bGo = false;                // told to leave
		bool Near() const { return Type != EZvARide::Helo || Fly == EFly::Landed; } // can be reached from the ground
		const TCHAR* Name() const;
	};

	AZvARides();
	void Setup();
	virtual void Tick(float Dt) override;

	/** Corner points of the road, in cm. The column starts with its first vehicle Lead cm along. */
	void StartConvoy(const TArray<FVector2D>& Road, const TArray<EZvARide>& Order, double Lead);
	int32 SendHelo(const FVector& Pad, const FVector& From, float Stay);
	FRide* Find(int32 Id) { return Rides.FindByPredicate([Id](const FRide& R) { return R.Id == Id; }); }
	/** Nearest vehicle that can be reached from the ground, closer than D. Updates D to the distance to its side. */
	int32 Nearest(const FVector& P, double& D, FVector& At) const;
	void Bite(int32 Id, float Dmg) { Hurt(Id, Dmg, false); }
	void Blast(const FVector& P, EZvAWeapon W, float Scale);
	double RoadLength() const { return Length; }
	FVector RoadAt(double S) const;
	double LeadAlong() const;
	FVector ConvoyCentre() const;
	int32 Trucks() const;
	bool bHeld = false; // the lead vehicle has something it cannot push in front of it

	TArray<FRide> Rides;
	TArray<int32> Roadblocks; // building ids the column stops for
	int32 Lost = 0, LostToYou = 0, Arrived = 0;

private:
	TArray<FVector2D> Road;
	double Length = 0;
	int32 NextId = 1;
	double Clock = 0;
	FZvAInstances Boxes;
	void Hurt(int32 Id, float Dmg, bool bYou);
	void Wreck(int32 I);
	void Drive(FRide& R, FRide* Ahead, float Dt);
	void FlyHelo(FRide& R, float Dt);
	void Draw(const FRide& R);
};
