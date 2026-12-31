#pragma once
#include "Components/SkeletalMeshComponent.h"
#include "ZvABody.generated.h"

/** A character model that can be fat or thin: thickens the bones after each pose, so height and stride stay as they were. */
UCLASS()
class UZvABody : public USkeletalMeshComponent
{
	GENERATED_BODY()
public:
	void SetGirth(float Girth);
	virtual void FinalizeBoneTransform() override;
private:
	TArray<TPair<int32, float>> Thick;
};
