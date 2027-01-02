#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvABoat.generated.h"

/** A river ferry that waits at the quay with its lights on, then goes away downstream. */
UCLASS()
class AZvABoat : public AActor
{
	GENERATED_BODY()
public:
	AZvABoat();
	void Setup(const FVector& At, const FLinearColor& Hull);
	virtual void Tick(float Dt) override;
	void Leave() { bLeaving = true; }
	bool IsLeaving() const { return bLeaving; }
	/** Steers through these points one after another, Speed in m/s. */
	void Sail(const TArray<FVector>& Points, double Speed) { Way = Points; Knots = Speed * M; bSails = true; }
	bool IsIn() const { return bSails && Way.IsEmpty() && !bLeaving; }
	bool IsGone() const { return bSails && Way.IsEmpty() && bLeaving; }
	bool IsSinking() const { return Under > 0; }
	FVector Where() const { return P; }
	FVector Ahead(float Seconds) const { return P + FRotator(0, Yaw, 0).Vector() * (Way.Num() ? V * Seconds : 0); }
	/** How far P is from the hull, 0 on it. */
	double Miss(const FVector& Q) const;
	void Hurt(float Dmg);
	bool IsAway() const { return P.X > Berth.X + 90 * M; }

private:
	void Steer(float Dt);
	FVector P = FVector::ZeroVector, Berth = FVector::ZeroVector;
	double V = 0, Yaw = 0, Knots = 0;
	TArray<FVector> Way;
	bool bSails = false;
	float Hp = 130, Under = 0;
	float T = 0;
	bool bLeaving = false;
};
