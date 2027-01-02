#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvAStreet.generated.h"

/**
 * Power lines and street clutter. A pole that breaks takes its wires down with it. The ends hang to the ground, and
 * for as long as the power lasts they spark, kill whoever comes close, living or dead, and set things alight.
 */
UCLASS()
class AZvAStreet : public AActor
{
	GENERATED_BODY()
public:
	struct FPole { FVector P; double Yaw; float Hp; int32 Line; int32 Next; bool bWire; bool bBox; bool bUp; }; // Next: the pole its wires run to, or -1
	struct FLive { FVector P, Top; int32 Line; bool bHot; float Zap; };
	struct FProp { EZvAProp Kind; FVector P; double Yaw; float Hp; FLinearColor Col; bool bDown; };

	AZvAStreet();
	/** Puts up what the place calls for. */
	void Setup();
	virtual void Tick(float Dt) override;
	/** Poles and wires along one side of a road. Nothing goes where a wall, a car or water is. */
	void Poles(const FVector2D& A, const FVector2D& B, double Off, bool bDead = false);
	void Place(EZvAProp Kind, const FVector2D& P, double Yaw);
	void Blast(const FVector& P, double Radius, float Dmg, float Throw);
	/** Test aid: breaks the pole nearest to P. */
	void Fell(const FVector& P);
	/** How near a live end kills. Wet ground carries it further. */
	static double Reach(float Rain) { return (3.2 + 2.2 * FMath::Clamp(Rain, 0.f, 1.f)) * M; }
	/** Height of a wire T of the way along, when its ends are Long cm apart. */
	static double Sag(double T, double Long) { return -4 * T * (1 - T) * FMath::Min(Long * .045, 190.); }

	/** How many of a kind are still whole. */
	int32 CountOf(EZvAProp K) const { int32 N = 0; for (const FProp& P : Props) N += P.Kind == K && P.Hp > 0; return N; }

	static constexpr float PowerFor = 28; // seconds from the first break until the line trips
	static constexpr int32 MaxHot = 6;    // live ends sparking at one time
	static constexpr double Tall = 820;
	static constexpr double Lure = 30 * M; // how far off the dead notice the sparks

	TArray<FPole> AllPoles;
	TArray<FLive> Ends;
	TArray<FProp> Props;
	TArray<float> Power;                  // for each line: seconds left once it has been broken, or -1 while whole
	TArray<FVector4> Glows;               // rubbish that burns all the time; the effects code draws the flames
	int32 Snapped = 0, Shocked = 0, ShockedOurs = 0, Lit = 0, PropsBroken = 0, Shoved = 0;
	FVector LastShock = FVector::ZeroVector;
	void Hot(TArray<FVector>& Out) const { Out.Reset(); for (const FLive& E : Ends) if (E.bHot && Power[E.Line] > 0) Out.Add(E.P); }
	int32 HotEnds() const { int32 N = 0; for (const FLive& E : Ends) N += E.bHot && Power[E.Line] > 0; return N; }

private:
	FZvAInstances Boxes, Wires;
	bool bStale = true, bWireStale = true;
	float DrawIn = 0, ShockIn = 0, FireIn = 0, BuzzIn = 0, SmokeIn = 0, FellAt = -1;
	int32 NextProp = 0;
	double Clock = 0;
	FRandomStream Rng{5150};
	int32 BoxesIn() const;
	void Snap(int32 Pole);
	void Topple(int32 Pole, const FVector& Push);
	void Smash(FProp& K, const FVector& Push);
	void Draw();
	void DrawWires();
	FVector TopOf(const FPole& K, int32 Wire) const;
};
