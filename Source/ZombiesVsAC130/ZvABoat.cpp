#include "ZvABoat.h"
#include "ZvAAudio.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "Components/StaticMeshComponent.h"

AZvABoat::AZvABoat()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void AZvABoat::Setup(const FVector& At, const FLinearColor& Hull)
{
	P = Berth = At;
	FZvASoup S;
	const FLinearColor White(.62f, .62f, .58f), Deck(.24f, .17f, .11f), Lamp(1.5f, 1.05f, .5f), Dark(.05f, .055f, .06f);
	S.Box(FVector(-100, 0, 20), FVector(1000, 300, 120), Hull);
	// The bow comes to a point.
	const FVector Bow[8] = {{900, -300, -100}, {1350, -25, -100}, {1350, 25, -100}, {900, 300, -100}, {900, -300, 140}, {1500, -25, 190}, {1500, 25, 190}, {900, 300, 140}};
	S.Hex(Bow, Hull);
	S.Box(FVector(-100, 0, 143), FVector(990, 285, 5), Deck);
	S.Box(FVector(-250, 0, 260), FVector(620, 220, 115), White);
	S.Box(FVector(-250, 0, 382), FVector(660, 250, 8), Deck);
	S.Box(FVector(230, 0, 470), FVector(130, 170, 85), White);
	S.Box(FVector(-500, 0, 480), FVector(80, 80, 95), Dark);
	for (int32 s = -1; s <= 1; s += 2)
	{
		for (int32 n = 0; n < 7; ++n) S.Box(FVector(-760 + n * 170., s * 222, 285), FVector(55, 5, 38), Lamp);
		S.Box(FVector(-100, s * 292, 215), FVector(990, 5, 6), White);
	}
	S.Box(FVector(362, 0, 495), FVector(5, 140, 34), Lamp);
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(RootComponent);
	C->SetStaticMesh(S.Build(this, ZvAMaterial(TEXT("M_Vert"))));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->RegisterComponent();
	SetActorLocation(P);
}

double AZvABoat::Miss(const FVector& Q) const
{
	const FVector L = FRotator(0, Yaw, 0).UnrotateVector(Q - P);
	return FVector2D(FMath::Max(0., FMath::Abs(L.X) - 13 * M), FMath::Max(0., FMath::Abs(L.Y) - 3.5 * M)).Size();
}

void AZvABoat::Hurt(float Dmg)
{
	if (Under > 0 || (Hp -= Dmg) > 0) return;
	Under = .01f;
	AZvAGameMode* G = AZvAGameMode::Get(this);
	G->Sound(TEXT("metal_bend"), 1.f, .7f);
	for (int32 n = 0; n < 4; ++n) G->Fx->AddFire(P + FVector(FMath::FRandRange(-600., 600.), 0, 250), 1.3f, 7);
}

/** Turns towards the next point, and slows down in the turn and on the last stretch. */
void AZvABoat::Steer(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (Under > 0)
	{
		Under += Dt;
		V = FMath::Max(0., V - 300 * Dt);
		P += FRotator(0, Yaw, 0).Vector() * V * Dt - FVector(0, 0, 75 * Dt * FMath::Min(Under, 3.f));
		if (FMath::FRand() < Dt * 10) G->Fx->Splash(FVector(P.X, P.Y, Berth.Z) + FMath::VRand().GetSafeNormal2D() * FMath::FRandRange(0., 1100.), .8f);
		SetActorLocationAndRotation(P, FRotator(FMath::Min(Under * 3, 24.f), Yaw, FMath::Min(Under * 7, 65.f)));
		if (Under > 11) Destroy();
		return;
	}
	if (Way.Num())
	{
		const FVector D = (Way[0] - P) * FVector(1, 1, 0);
		const double Off = FMath::FindDeltaAngleDegrees(Yaw, D.Rotation().Yaw), Want = Knots * (FMath::Abs(Off) > 60 ? .25 : 1) * (Way.Num() == 1 && !bLeaving ? FMath::Clamp(D.Size() / (40 * M), .2, 1.) : 1);
		Yaw += FMath::Clamp(Off, -24. * Dt, 24. * Dt);
		V = FMath::FInterpConstantTo(V, Want, Dt, 350);
		P += FRotator(0, Yaw, 0).Vector() * V * Dt;
		if (D.Size() < (Way.Num() == 1 && !bLeaving ? 2.5 : 14) * M) Way.RemoveAt(0);
		if (G->Audio) G->Audio->KeepLoop(TEXT("truck_engine"), .10f, .3f);
		if (FMath::FRand() < Dt * 7) G->Fx->Splash(P - FRotator(0, Yaw, 0).Vector() * 11 * M, .5f);
	}
	else V = 0;
	SetActorLocationAndRotation(P + FVector(0, 0, 9 * FMath::Sin(T * 1.1)), FRotator(.5 * FMath::Sin(T * .9), Yaw, 1.2 * FMath::Sin(T * .7)));
}

void AZvABoat::Tick(float Dt)
{
	Super::Tick(Dt);
	T += Dt;
	if (bSails) { if (T - Dt <= 0) Yaw = (Way.Num() ? Way[0] - P : FVector::XAxisVector).Rotation().Yaw; Steer(Dt); return; }
	if (bLeaving)
	{
		V = FMath::Min(V + 120 * Dt, 9. * M);
		P.X += V * Dt;
		P.Y += FMath::Min(V * .35, 180.) * Dt * (P.Y < 0 ? 1 : 0); // out to the middle
		AZvAGameMode* G = AZvAGameMode::Get(this);
		if (G->Audio && P.X < Berth.X + 300 * M) G->Audio->KeepLoop(TEXT("truck_engine"), .12f, .3f);
		if (FMath::FRand() < Dt * 9) G->Fx->Splash(P - FVector(11 * M, FMath::FRandRange(-250., 250.), 0), .5f);
	}
	SetActorLocationAndRotation(P + FVector(0, 0, 9 * FMath::Sin(T * 1.1)), FRotator(.5 * FMath::Sin(T * .9), bLeaving ? 8 * FMath::Exp(-FMath::Square((V - 500) / 300)) : 0, 1.2 * FMath::Sin(T * .7)));
}
