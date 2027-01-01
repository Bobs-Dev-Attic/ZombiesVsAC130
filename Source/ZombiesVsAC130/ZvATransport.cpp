#include "ZvATransport.h"
#include "ZvAAudio.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

static constexpr double Sit = 3.3 * M; // from the wheels to the middle of the hull

AZvATransport::AZvATransport()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void AZvATransport::Setup()
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	G->Gunship->MakeTransport(this, Spinning);
	// Wheels down, and the ramp
	FZvASoup S;
	const FLinearColor Rubber(.03f, .03f, .03f), Grey(.2f, .21f, .22f);
	for (int32 s = -1; s <= 1; s += 2) for (double Wx : {-60.0, 130.0}) S.Frustum(FVector(Wx, s * 215 - 22, -268), FVector(Wx, s * 215 + 22, -268), 62, 62, 10, Rubber);
	S.Frustum(FVector(1120, -20, -284), FVector(1120, 20, -284), 46, 46, 10, Rubber);
	S.Box(FVector(1120, 0, -230), FVector(9, 9, 50), Grey);
	S.Box(FVector(-880, 0, -170), FVector(200, 130, 7), Grey, FRotator(32, 0, 0));
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(RootComponent);
	C->SetStaticMesh(S.Build(this, ZvAMaterial(TEXT("M_Vert"))));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->RegisterComponent();
	G->Sound(TEXT("plane_pass"), .5f);
	SetActorLocation(FVector(X, 0, Z));
}

void AZvATransport::Tick(float Dt)
{
	Super::Tick(Dt);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	T += Dt;
	const double Floor = G->WorldGen->HeightAt(FMath::Clamp(X, TouchX, 268 * M), 0) + Sit;
	double Dir = 1;
	switch (Step)
	{
	case EStep::Final:
	{
		X += V * Dt;
		const double U = FMath::Clamp((TouchX - X) / (664 * M), 0.0, 1.0);
		Z = Floor + U * U * .35 * 90 * M + U * .65 * 90 * M;
		Pitch = 3 - 5 * FMath::Min(U * 4, 1.0);
		if (X < TouchX) break;
		Step = EStep::Rolling;
		T = 0;
		if (G->Audio->Has(TEXT("transport_land"))) G->Sound(TEXT("transport_land"), .6f);
		for (int32 s = -1; s <= 1; s += 2) G->Fx->Dust(FVector(X, s * 2 * M, Floor - Sit + 30), 260, FLinearColor(.4f, .4f, .4f));
		break;
	}
	case EStep::Rolling:
		// Brakes evenly so that it stops on its mark.
		V = FMath::Sqrt(FMath::Max(0., 2 * (FMath::Square(62 * M) / (2 * (StopX - TouchX))) * (StopX - X)));
		X = FMath::Min(X + FMath::Max(V, 60.) * Dt, StopX);
		Z = Floor;
		Pitch = FMath::FInterpTo(Pitch, 0., Dt, 2);
		if (X >= StopX) { Step = EStep::Waiting; T = 0; V = 0; }
		break;
	case EStep::Waiting: break;
	case EStep::Turning:
		Yaw = 180 * FMath::SmoothStep(0.f, 1.f, T / 6);
		if (T > 6) { Step = EStep::Leaving; Yaw = 180; V = 0; }
		break;
	case EStep::Leaving:
		Dir = -1;
		V = FMath::Min(V + 7.5 * M * Dt, 75. * M);
		X -= V * Dt;
		if (X > -250 * M) { Z = Floor; Pitch = X < -190 * M ? 5 : 0; }
		else { Z += FMath::Min(V * .16, 11. * M) * Dt; Pitch = FMath::FInterpTo(Pitch, 9., Dt, 1); }
		if (X < -1300 * M) Step = EStep::Gone;
		break;
	default: return;
	}
	SetActorLocationAndRotation(FVector(X, 0, Z), FRotator(Pitch, Yaw, 0));
	for (UStaticMeshComponent* C : Spinning) C->AddLocalRotation(FRotator(0, 0, FMath::Min(Dt, .05f) * 1300));
	if (G->Audio && Step != EStep::Gone) G->Audio->KeepLoop(TEXT("truck_engine"), .28f, .3f);
	if (OnGround() || Step == EStep::Leaving) if (V > 300 && Z < Floor + M) G->Units->RunOver(FVector(X + Dir * 9 * M, 0, Floor - Sit), 420, FVector(Dir * V, 0, 0));
}
