#include "ZvABody.h"

void UZvABody::SetGirth(float Girth)
{
	// Most of it goes on the belly, less on the limbs, none on the head, hands and feet.
	static const TPair<const TCHAR*, float> Share[] = {{TEXT("pelvis"), 1.05f}, {TEXT("spine_01"), 1.3f}, {TEXT("spine_02"), 1.3f}, {TEXT("spine_03"), 1.15f}, {TEXT("spine_04"), .85f}, {TEXT("spine_05"), .7f}, {TEXT("neck_01"), .5f},
		{TEXT("thigh_l"), .85f}, {TEXT("thigh_r"), .85f}, {TEXT("calf_l"), .55f}, {TEXT("calf_r"), .55f}, {TEXT("upperarm_l"), .75f}, {TEXT("upperarm_r"), .75f}, {TEXT("lowerarm_l"), .5f}, {TEXT("lowerarm_r"), .5f}};
	Thick.Reset();
	if (FMath::IsNearlyEqual(Girth, 1.f, .02f)) return;
	for (const auto& S : Share)
	{
		const int32 B = GetBoneIndex(S.Key);
		if (B != INDEX_NONE) Thick.Add({B, FMath::Pow(Girth, S.Value)});
	}
}

void UZvABody::FinalizeBoneTransform()
{
	if (bNeedToFlipSpaceBaseBuffers)
	{
		// These bones point along X. Set, not multiplied, so a pose that is used twice does not grow twice.
		TArray<FTransform>& Pose = GetEditableComponentSpaceTransforms();
		for (const auto& T : Thick) if (Pose.IsValidIndex(T.Key)) Pose[T.Key].SetScale3D(FVector(1, T.Value, T.Value));
	}
	Super::FinalizeBoneTransform();
}
