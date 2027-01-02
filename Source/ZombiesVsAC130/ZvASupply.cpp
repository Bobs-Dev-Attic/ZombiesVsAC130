#include "ZvASupply.h"
#include "ZvAAudio.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvAWorld.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AZvASupply::AZvASupply()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void AZvASupply::Setup(const FVector& InOnto)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	Onto = InOnto;
	Floor = G->WorldGen->HeightAt(Onto.X, Onto.Y);
	X = Onto.X - 820 * M;
	G->Gunship->MakeTransport(this, Spinning);
	auto Make = [&](const FZvASoup& S)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(RootComponent);
		C->SetUsingAbsoluteLocation(true);
		C->SetUsingAbsoluteRotation(true);
		C->SetStaticMesh(S.Build(this, ZvAMaterial(TEXT("M_Vert"))));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->RegisterComponent();
		C->SetVisibility(false);
		return C;
	};
	FZvASoup B;
	const FLinearColor Wood(.34f, .24f, .12f), Strap(.07f, .07f, .05f);
	B.Box(FVector(0, 0, 12), FVector(150, 130, 12), Wood * .6f);
	for (int32 i = -1; i <= 1; i += 2) { for (int32 j = -1; j <= 1; j += 2) if (!B.Model(TEXT("crate"), FTransform(FRotator::ZeroRotator, FVector(i * 70, j * 58, 24), FVector(1.28, 1.1, 1.58)))) B.Box(FVector(i * 70, j * 58, 84), FVector(62, 54, 60), Wood); B.Box(FVector(i * 70, 0, 86), FVector(8, 116, 63), Strap); }
	B.Box(FVector(0, 0, 170), FVector(90, 80, 28), Wood * 1.15f);
	Box = Make(B);
	FZvASoup C;
	const FLinearColor Silk(.46f, .48f, .36f);
	C.Frustum(FVector(0, 0, 900), FVector(0, 0, 1130), 640, 470, 12, Silk);
	C.Frustum(FVector(0, 0, 1130), FVector(0, 0, 1260), 470, 120, 12, Silk * 1.12f);
	for (int32 i = 0; i < 6; ++i) { const double A = i * UE_DOUBLE_PI / 3; C.Frustum(FVector(0, 0, 190), FVector(FMath::Cos(A) * 620, FMath::Sin(A) * 620, 905), 3, 3, 4, Strap); }
	Canopy = Make(C);
	G->Sound(TEXT("plane_pass"), .45f, 1, 8);
	SetActorLocation(FVector(X, Onto.Y, Floor + High));
}

void AZvASupply::Tick(float Dt)
{
	Super::Tick(Dt);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (X < Onto.X + 1500 * M)
	{
		X += Speed * Dt;
		SetActorLocation(FVector(X, Onto.Y, Floor + High + FMath::Max(0., X - Onto.X) * .08));
		for (UStaticMeshComponent* C : Spinning) C->AddLocalRotation(FRotator(0, 0, FMath::Min(Dt, .05f) * 1300));
		if (G->Audio) G->Audio->KeepLoop(TEXT("truck_engine"), .14f, .3f);
		if (X >= Onto.X + 1500 * M) SetActorHiddenInGame(!bGone && !bDown);
	}
	if (!bOut && X > Onto.X - 25 * M)
	{
		bOut = true;
		Crate = FVector(X, Onto.Y, Floor + High - 4 * M);
		Box->SetVisibility(true);
		Canopy->SetVisibility(true);
		if (G->Audio->Has(TEXT("chute_open"))) G->Sound(TEXT("chute_open"), .4f);
	}
	if (!bOut || bGone) return;
	Age += Dt;
	if (!bDown)
	{
		// It keeps some of the aircraft's speed at first, then hangs straight down and swings.
		Crate.X = FMath::FInterpTo(Crate.X, Onto.X, Dt, 1.1f);
		Crate.Z -= Fall * Dt;
		if (Crate.Z <= Floor)
		{
			Crate = FVector(Onto.X, Onto.Y, Floor);
			bDown = true;
			Age = 0;
			G->Fx->Dust(Crate + FVector(0, 0, 40), 300, FLinearColor(.34f, .17f, .10f));
			if (G->Audio->Has(TEXT("crate_land"))) G->Sound(TEXT("crate_land"), .6f);
		}
	}
	const double Swing = bDown ? 0 : 7 * FMath::Sin(Age * 1.7f);
	Box->SetWorldLocationAndRotation(Crate, FRotator(Swing, 24, 0));
	// On the ground the canopy sinks down beside the crate.
	const double Sag = bDown ? FMath::SmoothStep(0.f, 1.f, Age / 2.5f) : 0;
	Canopy->SetWorldLocationAndRotation(Crate + FVector(840, 260, 0) * Sag + FVector(0, 0, 8 * Sag), FRotator(Swing, 24, 0));
	Canopy->SetWorldScale3D(FVector(1, 1, FMath::Lerp(1., .035, Sag)));
}

void AZvASupply::Take()
{
	bGone = true;
	Box->SetVisibility(false);
}

void AZvASupply::Smash()
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	Take();
	Canopy->SetVisibility(false);
	const FRandomStream R(7);
	for (int32 i = 0; i < 14; ++i) G->WorldGen->SpawnDebris(EZvAMat::Plywood, FTransform(FRotator(R.FRandRange(-60.f, 60.f), R.FRandRange(0.f, 360.f), 0), Crate + FVector(R.FRandRange(-90.f, 90.f), R.FRandRange(-90.f, 90.f), 60 + i * 9)), FVector(90, 40, 6), FVector(R.FRandRange(-500.f, 500.f), R.FRandRange(-500.f, 500.f), R.FRandRange(300.f, 800.f)), FLinearColor(.34f, .24f, .12f));
}
