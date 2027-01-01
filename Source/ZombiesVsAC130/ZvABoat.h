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
	bool IsAway() const { return P.X > Berth.X + 90 * M; }

private:
	FVector P = FVector::ZeroVector, Berth = FVector::ZeroVector;
	double V = 0;
	float T = 0;
	bool bLeaving = false;
};
