#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvATransport.generated.h"

class UStaticMeshComponent;

/** A Hercules that lands from the west, waits with its ramp down, turns round and leaves the way it came. */
UCLASS()
class AZvATransport : public AActor
{
	GENERATED_BODY()
public:
	enum class EStep : uint8 { Final, Rolling, Waiting, Turning, Leaving, Gone };
	static constexpr double StopX = 112 * M, TouchX = -236 * M;
	AZvATransport();
	void Setup();
	virtual void Tick(float Dt) override;
	/** Foot of the ramp once it has stopped. */
	static FVector Ramp() { return FVector(StopX - 19 * M, 0, 0); }
	void Depart() { if (Step == EStep::Waiting) { Step = EStep::Turning; T = 0; } }
	bool OnGround() const { return Step == EStep::Rolling || Step == EStep::Waiting || Step == EStep::Turning; }
	EStep Step = EStep::Final;

private:
	float T = 0;
	double X = -900 * M, Z = 95 * M, V = 62 * M, Yaw = 0, Pitch = 0;
	TArray<UStaticMeshComponent*> Spinning;
};
