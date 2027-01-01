#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvASupply.generated.h"

class UStaticMeshComponent;

/** A Hercules that runs in low from the west and lets a crate go under a parachute. The crate stays where it lands until somebody carries it off. */
UCLASS()
class AZvASupply : public AActor
{
	GENERATED_BODY()
public:
	AZvASupply();
	void Setup(const FVector& InOnto);
	virtual void Tick(float Dt) override;
	bool IsLying() const { return bDown && !bGone; }
	bool IsOver() const { return bGone; }
	/** Carried away. */
	void Take();
	/** Blown to pieces. */
	void Smash();

	FVector Crate = FVector::ZeroVector;
	float Hp = 100;
	bool bOut = false, bTold = false; // out of the aircraft; the crew have mentioned it

private:
	static constexpr double Speed = 64 * M, High = 180 * M, Fall = 15 * M;
	FVector Onto = FVector::ZeroVector;
	double X = 0, Floor = 0;
	float Age = 0;
	bool bDown = false, bGone = false;
	TArray<UStaticMeshComponent*> Spinning;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Box;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Canopy;
};
