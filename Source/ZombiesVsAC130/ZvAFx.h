#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvATerrain.h"
#include "ZvAFx.generated.h"

class UPointLightComponent;

/** Low-poly particles, shock rings and light flashes, all drawn as instances. */
UCLASS()
class AZvAFx : public AActor
{
	GENERATED_BODY()
public:
	AZvAFx();
	void Setup();
	virtual void Tick(float Dt) override;

	void Explosion(const FVector& P, EZvAWeapon W, EZvASurf Surf, bool bGround, float Scale = 1.f);
	void Dust(const FVector& P, double Size, const FLinearColor& Col);
	/** Rocket flame and the smoke it leaves between Was and P. */
	void Exhaust(const FVector& P, const FVector& Dir, const FVector& Was);
	void Muzzle(const FVector& P, const FVector& Dir, EZvAWeapon W);
	/** Blood and flesh. Drops leave stains where they land. */
	void Gore(const FVector& P, const FVector& Vel, int32 Meat, int32 Drops);
	void BloodPuff(const FVector& P);
	/** A torn-off limb: a drawn piece that bounces off walls, vehicles and rubble, and can come to rest on them. */
	void Limb(const FTransform& T, const FVector& Size, const FVector& Vel, const FLinearColor& Col);
	int32 Limbs = 0, LimbHits = 0, LimbCars = 0;
	void Shard(const FTransform& T, const FVector& Size, const FVector& Vel, const FLinearColor& Col, float Mass = 0, uint8 Mat = 0);
	void Shards(const FVector& P, const FVector& Vel, const FLinearColor& Col, bool bSplinter, int32 Count);
	void Glass(const FVector& P, const FVector& Out);
	void Leaves(const FVector& P, const FVector& Vel, const FLinearColor& Col, int32 Count);
	void Splash(const FVector& P, float Size);
	/** A cluster bomb comes apart in the air. */
	void Pop(const FVector& P);
	/** One stretch of napalm catching: a wave of flame that rolls up and turns to black smoke. Late: 0 to 1, how far it is from where it began. */
	void Blaze(const FVector& P, const FVector& Along, float Late);
	/** The biggest bomb there is: a ring of dust across the block, and a cloud that climbs out of it. P: on the ground. */
	void Mushroom(const FVector& P);
	/** Where the laser is biting. */
	void Sear(const FVector& P, bool bWet);
	void Streak(const FVector& A, const FVector& B, float Width, const FLinearColor& Col, float Glow, float Life = 0.f);
	void SmokePuff(const FVector& P, const FLinearColor& Col, double Size);
	/** Keeps smoke and flame coming from a spot. */
	void AddFire(const FVector& P, float Size, float Seconds, int32 Building = -1, int32 Block = -1);
	/** Thin twisting smoke and embers from something that has nearly burnt out. */
	void AddSmolder(const FVector& P, float Size, float Seconds);
	/** Draws a few tongues of flame for this frame only. */
	void Flames(const FVector& P, float Size, int32 Count, float Seed);
	/** Dust pushed out along the ground by something huge landing. */
	void Rumble(const FVector& P, float Size, const FLinearColor& Col);
	/** A patch of hot air that bends what is behind it. */
	void Haze(const FVector& P, const FVector& V, float S0, float S1, float Life, float Strength);
	/** A parachute flare: falls from From, lights up high over At and burns while it drifts down. */
	void AddFlare(const FVector& From, const FVector& At);
	/** Flares burning now. */
	int32 LitFlares() const { int32 K = 0; for (const FFlare& F : Flares) K += F.IsLit(); return K; }
	bool IsLit(const FVector& P) const { return Flares.ContainsByPredicate([&](const FFlare& F) { return F.IsLit() && FVector::Dist2D(F.P, P) < 130 * M; }); }
	static constexpr float FlareFor = 48;
	int32 LiveFires() const { return Fires.Num(); }
	int32 LiveSmolders() const { return Smolders.Num(); }
	int32 LiveParticles() const { return Parts.Num(); }

private:
	struct FPart
	{
		FVector P, V;
		FQuat Q = FQuat::Identity;
		FVector Spin = FVector::ZeroVector;
		FVector Shape = FVector::OneVector;
		float S0 = 0, S1 = 0, Age = 0, Life = 1, Drag = 0, Grav = 0;
		FLinearColor C0, C1;
		FLinearColor Under = FLinearColor::Black; // colour of the underside, so smoke and fire shade from hot to dark
		float UnderGlow = 0, Swirl = 0, Turn = 0;
		bool bRing = false; // rolls round a smoke ring instead of flying free
		FVector Hub = FVector::ZeroVector;
		float Mass = 0;
		bool bLimb = false;
		uint8 Mat = 0;
		float G0 = 0, G1 = 0, H0 = 0, H1 = .2f;
		bool bCube = false;
		uint8 Trail = 0;   // 1 smoke, 2 blood
		bool bStain = false, bLanded = false;
	};
	struct FRing { FVector P; double Max; float Speed, Age, Alpha; FLinearColor Col; bool bDome; };
	struct FLine { FVector A, B; float Width, Glow, Life; FLinearColor Col; };
	struct FFireSpot { FVector P; float Size, Left, Total, Next, Bite, Seed; int32 B, I; };
	struct FSmolder { FVector P; float Size, Left, Total, Next, Seed; };
	struct FHaze { FVector P, V; float S0, S1, Age, Life, Strength; };
	struct FFlare { FVector P, From, Top; float Age = 0, Next = 0; bool IsLit() const { return Age > FallFor && Age < FallFor + FlareFor; } };
	static constexpr float FallFor = 2.2f;
	static constexpr int32 MaxFlares = 5;
	TArray<FFlare> Flares;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> FlareLights;
	void TickFlares(float Dt);
	TArray<FPart> Parts;
	TArray<FRing> Rings;
	TArray<FLine> Lines;
	TArray<FFireSpot> Fires;
	TArray<FSmolder> Smolders;
	TArray<FHaze> Hazes;
	struct FShown { double Off; FTransform T; FLinearColor Col; float Heat, Glow, Pack; };
	TArray<FShown> Shown; // this frame's puffs, drawn from the far side forward because they are see-through
	FZvAInstances Puffs, Chunks, RingInst, DomeInst, FlameInst, HazeInst;
	double Clock = 0;
	float NextGrit = 0, NextShimmer = 0, NextDrop = 0;
	int32 BoltsSeen = 0;
	TArray<FVector> Bolt; // the last lightning that came down in view
	void Strike();
	/** Dust running along the ground in a strong wind, and shimmer over hot ground. */
	void TickAir(float Dt);
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	TArray<float> LightPeak, LightAge;
	int32 NextLight = 0;
	FPart& Last() { return Parts.Last(); }
	float PuffScale = 1.f; // sizes every puff of the explosion being built
	void Puff(const FVector& P, const FVector& V, float S0, float S1, float Life, FLinearColor C0, FLinearColor C1, float Glow, float Heat, float Drag, float Grav);
	void Chunk(const FVector& P, const FVector& V, const FVector& Shape, float Life, FLinearColor C, float Glow, bool bTrail);
	void Flash(const FVector& P, float Intensity, float Radius);
};
