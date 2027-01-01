#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvAVehicle.h"
#include "ZvARides.generated.h"

class UPrimitiveComponent;
class UStaticMeshComponent;

/**
 * Every vehicle. Rides are friendly and moving: a convoy that drives a route, and rescue helicopters. Hulks are
 * everything else: parked, abandoned or wrecked. Both are made of the parts in ZvAVehicle.cpp, which are damaged one
 * by one and come off as loose metal, and both have a solid hull that knocks into buildings, wreckage and each other.
 */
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
		TArray<float> Parts;             // Hp left in each part of the kit; gone at 0
		UStaticMeshComponent* Body = nullptr;
		FLinearColor Paint = FLinearColor::White;
		bool bBurnt = false, bLoose = false, bMarked = false, bFire = false, bFell = false; // Loose: physics is moving it
		FVector MarkP = FVector::ZeroVector, LastV = FVector::ZeroVector;
		FQuat MarkQ = FQuat::Identity;
		bool bTheirs = false;            // last hurt by something other than the gunship, so what it does next is not the player's doing
		float Took[5] = {};              // damage by cause, for the test log
		float Still = 0, Age = 0, HitCd = 0, Warm = .16f;
		// Tanks and carriers sent to help, in ZvAAllies.cpp
		bool bAlly = false, bThere = false;   // There: has got to where it was sent
		FString Call;
		int32 Crew = 0, Target = 0, Rounds = 0, Shells = 0; // the crew are lost with it
		TArray<FVector2D> Way;
		double Turret = 0;               // degrees from straight ahead
		float Reload = 4, LookIn = 0;
		bool bDriven = false; FVector2D To = FVector2D::ZeroVector; float Pace = 6.5f; // see DriveOff; metres a second
		double RestGap = 0;              // air under it when it came to rest, if it lies on something odd
		const FZvAKit& Kit() const { return ZvAKit(Type); }
		FVector Middle() const { return P + R.RotateVector(Kit().HullC); }
		int32 Has(EZvARole What) const { int32 N = 0; for (int32 i = 0; i < Parts.Num(); ++i) N += Parts[i] > 0 && Kit().Parts[i].Role == What; return N; }
		bool InConvoy() const { return Type != EZvARide::Helo && !bAlly; }
		bool Near() const { return Type != EZvARide::Helo || Fly == EFly::Landed; } // can be reached from the ground
		const TCHAR* Name() const;
	};

	AZvARides();
	void Setup();
	virtual void Tick(float Dt) override;

	/** Corner points of the road, in cm. The column starts with its first vehicle Lead cm along. More: another group on the same road, behind the first. */
	void StartConvoy(const TArray<FVector2D>& Road, const TArray<EZvARide>& Order, double Lead, bool bMore = false);
	/** The road ends here, this far along. Whatever has not got past it stops short. */
	double StopAt = 1e12;
	/** Anything driving where the bridge has gone from under it is lost. */
	void Sink();
	/** Sends a tank or a carrier along a way, in cm. It stops at the end and fights from there. */
	int32 SendAlly(EZvARide Type, const TCHAR* Call, int32 Crew, const TArray<FVector2D>& Way);
	/** From where it is now. */
	void OrderAlly(int32 Id, const TArray<FVector2D>& Way);
	static FVector PathAt(const TArray<FVector2D>& Way, double S);
	int32 SendHelo(const FVector& Pad, const FVector& From, float Stay);
	FRide* Find(int32 Id) { return Rides.FindByPredicate([Id](const FRide& R) { return R.Id == Id; }); }
	/** Nearest vehicle that can be reached from the ground, closer than D. Updates D to the distance to its side. Tanks and carriers count only within Armour. */
	int32 Nearest(const FVector& P, double& D, FVector& At, double Armour = 1e12) const;
	void Bite(int32 Id, float Dmg);
	void Blast(const FVector& P, EZvAWeapon W, float Scale);
	double RoadLength() const { return Length; }
	FVector RoadAt(double S) const;
	double LeadAlong() const;
	FVector ConvoyCentre() const;
	int32 Trucks() const;
	bool bHeld = false; // the lead vehicle has something it cannot push in front of it

	/** Leaves a vehicle standing. Warm is what the thermal camera sees of it. Returns its id. */
	int32 Park(EZvARide Type, const FVector2D& At, double Yaw, const FLinearColor& Paint, float Warm);
	/** Takes parked vehicles away, for the start of a mission. */
	void Clear(const FVector& P, double Radius);
	/** 1 as parked, 0 for a burnt-out wreck. */
	float Integrity(int32 Hulk) const;
	/** Somebody has got in and moves it to a new place. A wreck is pushed there, slowly. */
	void DriveOff(int32 Hulk, const FVector2D& To);
	FVector Where(int32 Hulk) const;
	/** Keeps a parked one rolling towards To. Call it every frame. False once it can no longer drive. */
	bool Steer(int32 Hulk, const FVector2D& To);
	/** Makes it take this many times the punishment. */
	void Toughen(int32 Hulk, float Times, float Pace);
	/** Stops it where it is. */
	void Halt(int32 Hulk);
	/** Whether anything stands in its way along the X axis on the line Y, within Look ahead. Way: 1 or -1. */
	bool LaneClear(int32 Hulk, int32 Way, double Y, double Look) const;
	/** Explosion among the parked and wrecked ones: tears parts off, throws them about, sets fuel off. */
	void BlastHulks(const FVector& P, double Radius, float Dmg, float Throw, bool bTheirs = false);
	/** Something hit a hull at P. Power is in the units walls are hurt in. */
	void Struck(const UPrimitiveComponent* Body, const FVector& P, float Power, const FVector& V, float Mass);
	/** A storey came down here. */
	void CrushAt(const FVector& P, double Radius);
	/** First hull a shell meets on its way. */
	bool SegmentHit(const FVector& A, const FVector& B, FVector& Out) const;
	/** Keeps feet out of the bodywork. */
	void PushOut(FVector& P, double Margin) const;

	TArray<FRide> Rides, Hulks;
	TArray<int32> Roadblocks; // hulks the column stops for
	int32 PartsLost = 0, Thrown = 0, Rammed = 0, BlownUp = 0;
	int32 Lost = 0, LostToYou = 0, Arrived = 0;

private:
	TArray<FVector2D> Road;
	double Length = 0;
	int32 NextId = 1;
	double Clock = 0;
	struct FBang { FVector P; float Delay, Power; bool bTheirs; };
	struct FBump { int32 Id; FVector P; TWeakObjectPtr<UPrimitiveComponent> Other; };
	FZvAInstances Boxes, Still;             // moving ones are drawn afresh every frame, standing ones only when they change
	bool bStale = true;
	float CoolIn = 0;
	TArray<FBang> Bangs;                    // fuel tanks about to go
	TArray<FBump> Bumps;
	int32 NextLook = 0;
	enum class EBy : uint8 { You, Teeth, Debris, Fire, Rubble };
	void Hurt(int32 Id, float Dmg, EBy By);
	void Wreck(int32 I);
	void Assemble(FRide& R);
	FTransform PartAt(const FRide& R, int32 I) const;
	/** Damage falling off from P. Loses parts, and says whether a fuel tank or, in the air, a rotor went. */
	bool HurtParts(FRide& R, const FVector& P, double Radius, float Dmg, float Throw);
	/** Takes a part off and throws it. */
	bool Lose(FRide& R, int32 I, const FVector& From, float Throw);
	void Burst(FRide& R, bool bBang);
	void Loosen(FRide& R, const FVector& V, const FVector& SpinDeg);
	void Rest(FRide& R);
	void Mark(FRide& R, bool bOn);
	void TickHulks(float Dt);
	bool InRoad(const FVector& P, double Gap) const;
	UFUNCTION() void OnHullHit(UPrimitiveComponent* Me, AActor* Other, UPrimitiveComponent* OtherComp, FVector Impulse, const FHitResult& Hit);
	void Drive(FRide& R, FRide* Ahead, float Dt);
	void DriveAlly(FRide& R, float Dt);
	bool FindShellTarget(const FRide& R, FVector& Out) const;
	void FireShell(FRide& R, const FVector& At);
	/** Sits it on the ground, leaning where wheels are missing. */
	void Settle(FRide& R, float Dt);
	/** Runs over the dead and shoves wrecks out of the way. */
	void Plough(FRide& R, const FVector& Dir);
	void FlyHelo(FRide& R, float Dt);
	void Draw(const FRide& R, FZvAInstances& To);
};
