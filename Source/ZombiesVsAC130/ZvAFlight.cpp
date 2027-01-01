// The opening flight, from the menu to the sensor seat by way of space.
#include "ZvAFlight.h"
#include "ZvAAudio.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvAMission.h"
#include "ZvAWorld.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PipelineStateCache.h"

void ZvAGlobeSoup(FZvASoup& S, double R, bool bCities); // in ZvAGlobe.cpp

// The globe hangs far above the landscape, which stays loaded below and out of sight. The cabin is off to one side of it.
static constexpr double GlobeR = 200 * M;
static const FVector GlobeC(0, 0, 100000 * M), CabinC(0, 20000 * M, 100000 * M);
static constexpr float RiseFor = 3, SpaceFor = 6.5f, DiveFor = 6, ArriveFor = 10, InFor = 8, SeatFor = 3.6f, CabinFor = 4;

static float Ease(float X) { return FMath::SmoothStep(0.f, 1.f, X); }
static bool IsDark(EZvALook L) { return L == EZvALook::Night || L == EZvALook::Moon || L == EZvALook::Mist; }

AZvAFlight::AZvAFlight()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // after the gunship has moved
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* AZvAFlight::Add(USceneComponent* To, const FZvASoup& S, UMaterialInterface* Mat)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(To);
	if (S.Tris.Num()) C->SetStaticMesh(S.Build(this, Mat));
	C->SetCastShadow(false);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->RegisterComponent();
	return C;
}

UMaterialInstanceDynamic* AZvAFlight::Lit(const FVector& Sun, float Power, const FLinearColor& Shade)
{
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(ZvAMaterial(TEXT("M_Space")), this);
	D->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Sun));
	D->SetVectorParameterValue(TEXT("Shade"), Shade);
	D->SetScalarParameterValue(TEXT("Power"), Power);
	return D;
}

void AZvAFlight::BuildSpace()
{
	const FZvATimer Time(TEXT("globe"));
	// At night the sun stands behind the mission's side of the world, so its cities are lit.
	const FVector Sun = IsDark(ZvAMissionDef(Mission).Look) ? FVector(.35, -.85, .40) : FVector(-.62, -.62, .42);
	UMaterialInstanceDynamic* Mat = Lit(Sun, 1.15f, FLinearColor(.06f, .075f, .12f));
	auto Scene = [this](USceneComponent* To) { USceneComponent* C = NewObject<USceneComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(To); C->RegisterComponent(); return C; };
	Globe = Scene(RootComponent);
	Globe->SetWorldLocation(GlobeC);
	FZvASoup Earth;
	ZvAGlobeSoup(Earth, GlobeR, IsDark(ZvAMissionDef(Mission).Look));
	Add(Globe, Earth, Mat);

	FRandomStream Rng(11);
	FZvASoup Cl;
	for (int32 i = 0; i < 70; ++i)
	{
		// Banks of cloud in rows, mostly where the weather is. None stand over the mission.
		const double Lat = Rng.FRandRange(-62.f, 66.f), Lon = Rng.FRandRange(-180.f, 180.f);
		const FVector N = ZvAOnGlobe(Lat, Lon);
		if ((N | ZvAOnGlobe(ZvAPin(Mission).Lat, ZvAPin(Mission).Lon)) > .965) continue;
		for (int32 k = 0, Num = Rng.RandRange(3, 7); k < Num; ++k)
		{
			const FVector C = ZvAOnGlobe(Lat + (k - Num / 2) * Rng.FRandRange(.5f, 1.6f), Lon + (k - Num / 2) * Rng.FRandRange(2.2f, 3.6f));
			const int32 From = Cl.Tris.Num();
			const double R = Rng.FRandRange(.018f, .042f);
			Cl.Ico(FVector::ZeroVector, R, 1, FLinearColor(.80f, .84f, .88f), .18, i * 9 + k);
			for (int32 t = From; t < Cl.Tris.Num(); ++t) for (FVector* P : {&Cl.Tris[t].A, &Cl.Tris[t].B, &Cl.Tris[t].C}) *P = (C * 1.035 + *P - C * (*P | C) * .72) * GlobeR; // flattened against the ground
		}
	}
	Add(Globe, Cl, Mat);

	UMaterialInstanceDynamic* Air = UMaterialInstanceDynamic::Create(ZvAMaterial(TEXT("M_Air")), this);
	Air->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Sun));
	FZvASoup Shell;
	Shell.Ico(FVector::ZeroVector, GlobeR * 1.065, 5, FLinearColor::White);
	UStaticMeshComponent* Glow = Add(RootComponent, Shell, Air);
	Glow->SetWorldLocation(GlobeC);

	// Stars and a small moon, far behind. Alpha 0 makes them shine by themselves.
	FZvASoup Sky;
	for (int32 i = 0; i < 1500; ++i)
	{
		const FVector N = Rng.VRand();
		const double B = FMath::Pow(Rng.FRand(), 4.f), Size = (.0016 + .0030 * B) * 60 * GlobeR;
		const FLinearColor Tint = FMath::Lerp(FLinearColor(1.f, .80f, .60f), FLinearColor(.66f, .80f, 1.f), Rng.FRand()) * (float)(.35 + .65 * B);
		FVector A, B2;
		N.FindBestAxisVectors(A, B2);
		const FVector C = N * 60 * GlobeR;
		Sky.Quad(C - A * Size, C - B2 * Size, C + A * Size, C + B2 * Size, C * 1.1, FLinearColor(Tint.R, Tint.G, Tint.B, 0));
	}
	Add(RootComponent, Sky, Mat)->SetWorldLocation(GlobeC);
	FZvASoup Moon;
	Moon.Ico(FVector(14, 7.5, 4.2) * GlobeR, .42 * GlobeR, 2, FLinearColor(.42f, .42f, .44f), .05);
	Add(RootComponent, Moon, Mat)->SetWorldLocation(GlobeC);

	// The aircraft's own model, so the picture matches the one picked in the menu.
	Toy = Scene(Globe);
	const AZvAGunship* S = AZvAGameMode::Get(this)->Gunship;
	UMaterialInstanceDynamic* Skin = Lit(FVector(-.75, -.4, .55), 2.6f, FLinearColor(.45f, .47f, .52f));
	for (const UStaticMeshComponent* Was : S->Parts())
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(Toy);
		C->SetStaticMesh(Was->GetStaticMesh());
		C->SetMaterial(0, Skin);
		C->SetRelativeLocation(Was->GetRelativeLocation());
		C->SetCastShadow(false);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->RegisterComponent();
		if (S->IsProp(Was)) ToyProps.Add(C);
	}
	// Its track across the map, and a ring on the mission
	const FLinearColor Amber(1.f, .55f, .10f, 0);
	FZvASoup Dash;
	Dash.Box(FVector::ZeroVector, FVector(.006, .0014, .0006) * GlobeR, Amber);
	for (int32 i = 0; i < 26; ++i)
	{
		UStaticMeshComponent* C = Add(Globe, i ? FZvASoup() : Dash, Mat);
		if (i) C->SetStaticMesh(Dashes[0]->GetStaticMesh());
		C->SetVisibility(false);
		Dashes.Add(C);
	}
	FZvASoup Rg;
	for (int32 i = 0; i < 24; ++i) { const double A = i * UE_DOUBLE_PI / 12; Rg.Box(FVector(0, FMath::Cos(A), FMath::Sin(A)) * .03 * GlobeR, FVector(.0006, .0016, .0042) * GlobeR, Amber, FRotator(0, 0, -FMath::RadiansToDegrees(A))); }
	Ring = Add(Globe, Rg, Mat);
	const FVector N = ZvAOnGlobe(ZvAPin(Mission).Lat, ZvAPin(Mission).Lon);
	Ring->SetRelativeLocationAndRotation(N * 1.022 * GlobeR, N.Rotation());
	Ring->SetVisibility(false);
}

/** The sensor station: a dark bay, racks of lamps, a seat, and a desk with three screens. X runs towards the screens. */
void AZvAFlight::BuildCabin()
{
	FZvASoup S;
	const FLinearColor Wall(.050f, .060f, .058f), Rib(.085f, .095f, .09f), Floor(.035f, .036f, .038f), Desk(.10f, .11f, .115f), Dark(.016f, .018f, .02f), Cloth(.07f, .085f, .05f);
	// Before the 1990s every screen was a green tube.
	const bool bTube = AZvAGameMode::Get(this)->Gunship->Era != EZvAPlane::Pick;
	auto Glow = [bTube](float R, float G, float B) { const float L = R * .35f + G * .55f + B * .25f; return bTube ? FLinearColor(L * .25f, L * 1.25f, L * .35f, 0) : FLinearColor(R, G, B, 0); };
	S.Box(FVector(-60, 0, -4), FVector(330, 190, 4), Floor);
	S.Box(FVector(-60, 0, 244), FVector(330, 190, 4), Wall);
	for (int32 s = -1; s <= 1; s += 2)
	{
		S.Box(FVector(-60, s * 184, 120), FVector(330, 4, 124), Wall);
		for (int32 i = 0; i < 6; ++i) { S.Box(FVector(-330 + i * 100, s * 176, 120), FVector(6, 8, 122), Rib); S.Box(FVector(-330 + i * 100, s * 120, 236), FVector(6, 60, 8), Rib, FRotator(0, 0, s * -14)); }
	}
	S.Box(FVector(196, 0, 120), FVector(6, 190, 124), Wall);
	// Equipment racks down the right, a red lamp overhead
	FRandomStream Rng(5);
	for (int32 i = 0; i < 4; ++i)
	{
		const double X = -290 + i * 92;
		S.Box(FVector(X, 148, 95), FVector(40, 24, 95), Desk);
		for (int32 r = 0; r < 6; ++r)
		{
			S.Box(FVector(X, 122.5, 28 + r * 28), FVector(35, 1.5, 11), Dark);
			for (int32 k = 0; k < 6; ++k) if (Rng.FRand() < .6f) S.Box(FVector(X - 26 + k * 10, 120.5, 28 + r * 28), FVector(1.5, .6, 1.5), k % 3 ? Glow(.15f, 1.f, .35f) : Glow(1.f, .5f, .08f));
		}
	}
	S.Box(FVector(-90, 0, 232), FVector(70, 7, 3), Glow(.85f, .08f, .04f));
	// Desk, keyboard, hand controllers
	S.Box(FVector(118, 0, 72), FVector(46, 150, 4), Desk);
	S.Box(FVector(150, 0, 36), FVector(14, 150, 36), Dark);
	S.Box(FVector(92, 0, 78), FVector(9, 26, 1.5), Dark, FRotator(6, 0, 0));
	for (int32 s = -1; s <= 1; s += 2) { S.Frustum(FVector(92, s * 42, 76), FVector(90, s * 42, 92), 3, 3.6, 6, Dark); S.Box(FVector(89, s * 42, 95), FVector(4, 3, 5), FLinearColor(.16f, .03f, .025f)); }
	// Screens: the middle one shows the ground through the gun camera
	auto Screen = [&](double Y, double Yaw, double Hw, double Hh, const FLinearColor& Col)
	{
		const FRotator R(0, Yaw, 0);
		const FVector C(140 - FMath::Abs(Y) * .18, Y, 122);
		S.Box(C + R.RotateVector(FVector(6, 0, 0)), FVector(5, Hw + 4, Hh + 4), Dark, R);
		S.Box(C, FVector(1, Hw, Hh), Col, R);
		return TPair<FVector, FRotator>(C, R);
	};
	const auto Mid = Screen(0, 0, 40, 22.5, Glow(.022f, .034f, .025f));
	auto On = [&](const TPair<FVector, FRotator>& Sc, double Y, double Z, double Hw, double Hh, const FLinearColor& C, double Out = 1.6) { S.Box(Sc.Key + Sc.Value.RotateVector(FVector(-Out, Y, Z)), FVector(.3, Hw, Hh), C, Sc.Value); };
	for (int32 i = 0; i < 34; ++i) { const float B = Rng.FRandRange(.06f, .20f); On(Mid, Rng.FRandRange(-34.f, 34.f), Rng.FRandRange(-18.f, 16.f), Rng.FRandRange(1.f, 4.5f), Rng.FRandRange(.8f, 3.f), Glow(B, B * 1.2f, B), 1.3); } // roofs
	const FLinearColor Ink = Glow(.75f, .85f, .75f);
	for (int32 s = -1; s <= 1; s += 2) { On(Mid, s * 8, 0, 5, .18, Ink, 2.2); On(Mid, 0, s * 7, .18, 4, Ink, 2.2); On(Mid, s * 30, 17, 5, .5, Ink, 2.2); On(Mid, s * 30, -18, 6, .4, Glow(1.f, .6f, .12f), 2.2); }
	const auto Lf = Screen(-92, 28, 30, 20, Glow(.012f, .045f, .07f)), Rt = Screen(92, -28, 30, 20, Glow(.05f, .035f, .01f));
	for (int32 i = 0; i < 7; ++i) { On(Lf, -6 + Rng.FRandRange(-4.f, 8.f), 14 - i * 4.6, Rng.FRandRange(8.f, 18.f), .7, Glow(.15f, .6f, .85f)); On(Rt, -22 + i * 7.4, -14 + 5 * FMath::Abs(FMath::Sin(i * 1.7)), 2, 2 + 7 * FMath::Abs(FMath::Sin(i * 1.7)), Glow(.95f, .5f, .08f)); }
	// The operator's seat, turned a little away as if someone had just left it
	const FRotator Q(0, -14, 0);
	const FVector St(20, -6, 0);
	auto Part = [&](const FVector& At, const FVector& Half, const FLinearColor& C, double Tilt = 0) { S.Box(St + Q.RotateVector(At), Half, C, FRotator(Tilt, -14, 0)); };
	Part(FVector(0, 0, 20), FVector(9, 9, 20), Dark); Part(FVector(0, 0, 46), FVector(25, 24, 6), Cloth); Part(FVector(-27, 0, 84), FVector(5, 23, 36), Cloth, 8); Part(FVector(-32, 0, 126), FVector(4.5, 13, 9), Cloth, 8);
	for (int32 s = -1; s <= 1; s += 2) { Part(FVector(0, s * 28, 66), FVector(20, 3.5, 2.5), Dark); Part(FVector(-21.5, s * 12, 84), FVector(1, 2.5, 34), FLinearColor(.20f, .19f, .14f), 8); }
	Cabin = Add(RootComponent, S, Lit(FVector(.55, -.25, .8), .75f, FLinearColor(.30f, .36f, .36f)));
	Cabin->SetWorldLocation(CabinC);
}

/** A broken layer of low-poly cloud over the mission, to fall through. */
void AZvAFlight::BuildClouds()
{
	FVector Out, Fwd;
	const FVector J = AZvAGameMode::Get(this)->Gunship->JoinPoint(Out, Fwd);
	FRandomStream Rng(23);
	FZvASoup S;
	const FVector Way = J + Out * 60 * M + Fwd * 120 * M;
	for (int32 i = 0; i < 46; ++i)
	{
		const double A = Rng.FRandRange(0.f, 6.283f), D = i < 9 ? 90 + 25 * i : Rng.FRandRange(260.f, 1500.f);
		const FVector C = Way + FVector(FMath::Cos(A) * D * M, FMath::Sin(A) * D * M, Rng.FRandRange(270.f, 400.f) * M);
		for (int32 k = 0; k < 4; ++k)
		{
			const int32 From = S.Tris.Num();
			const double R = Rng.FRandRange(24.f, 58.f) * M;
			S.Ico(FVector::ZeroVector, R, 1, FLinearColor(.74f, .77f, .80f), .16, i * 7 + k);
			const FVector At = C + FVector(Rng.FRandRange(-60.f, 60.f), Rng.FRandRange(-60.f, 60.f), Rng.FRandRange(-8.f, 8.f)) * M;
			for (int32 t = From; t < S.Tris.Num(); ++t) for (FVector* P : {&S.Tris[t].A, &S.Tris[t].B, &S.Tris[t].C}) { P->Z *= P->Z < 0 ? .25 : .5; *P += At; }
		}
	}
	Clouds = Add(RootComponent, S, ZvAMaterial(TEXT("M_Vert")));
}

void AZvAFlight::Begin(int32 InMission, bool bFromSpace)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	Mission = InMission;
	const EZvALook Look = ZvAMissionDef(Mission).Look;
	G->Mission->Choice = Mission;
	G->Mission->Dress();
	G->Weather.Load(Mission);
	G->WorldGen->SetLook(Look == EZvALook::Night ? EZvALook::Moon : Look); // or the aircraft would hardly show. The mission sets its own again
	Cam = GetWorld()->SpawnActor<ACameraActor>();
	Cam->GetCameraComponent()->SetConstraintAspectRatio(false);
	FPostProcessSettings& PP = Cam->GetCameraComponent()->PostProcessSettings;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = .35f;
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(1.08, 1.08, 1.08, 1);
	if (PC->PlayerCameraManager) { CamP = PC->PlayerCameraManager->GetCameraLocation(); CamR = PC->PlayerCameraManager->GetCameraRotation(); CamFov = PC->PlayerCameraManager->GetFOVAngle(); }
	if (G->Gunship->bExternal && !bFromSpace && CamP.IsNearlyZero()) CamP = G->Gunship->GetActorLocation() + FVector(0, 0, 60 * M);
	Put(CamP, CamP + CamR.Vector() * M, CamFov);
	PC->SetViewTarget(Cam);
	UE_LOG(LogZvA, Display, TEXT("ZVA_FLIGHT mission %d begins%s"), Mission, bFromSpace ? TEXT(" in space") : TEXT(""));
	Next(bFromSpace ? EStage::Space : EStage::Rise);
}

void AZvAFlight::Warm(UWorld* W)
{
	// Two specks far out of sight, made of the same stuff as the Earth and its air.
	AActor* A = W->SpawnActor<AActor>();
	USceneComponent* Root = NewObject<USceneComponent>(A);
	A->SetRootComponent(Root);
	Root->RegisterComponent();
	FZvASoup Speck;
	Speck.Box(FVector::ZeroVector, FVector(1), FLinearColor::Black);
	for (const TCHAR* Name : {TEXT("M_Space"), TEXT("M_Air")})
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->SetupAttachment(Root);
		UMaterialInterface* Mat = ZvAMaterial(Name);
		C->SetStaticMesh(Speck.Build(A, Mat));
		C->SetCastShadow(false);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->RegisterComponent();
	}
	A->SetActorLocation(GlobeC);
}

void AZvAFlight::Put(const FVector& P, const FVector& At, float Fov)
{
	Cam->SetActorLocationAndRotation(P, (At - P).Rotation());
	Cam->GetCameraComponent()->SetFieldOfView(Fov);
}

void AZvAFlight::Next(EStage S)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	Stage = S;
	T = 0;
	switch (S)
	{
	case EStage::Rise: G->Sound(TEXT("cloud_rush"), .6f); break;
	case EStage::Space:
		BuildSpace();
		G->WorldGen->HideSky(true);
		G->Audio->Hush = .12f;
		G->Audio->ApplyVolumes();
		G->Audio->KeepLoop(TEXT("space_drift"), .5f, SpaceFor + DiveFor - .5f);
		break;
	case EStage::Arrive:
	{
		for (USceneComponent* C : TArray<USceneComponent*>{Globe}) C->SetVisibility(false, true);
		G->WorldGen->HideSky(false);
		G->Audio->Hush = 1;
		G->Audio->ApplyVolumes();
		G->Sound(TEXT("cloud_rush"), .7f);
		G->Sound(TEXT("plane_pass"), .8f, 1, InFor - 3.5f);
		SiteAt = G->Mission->Ground(Mission);
		G->Gunship->SetOrbit(SiteAt, true);
		SiteAt.Z = G->WorldGen->HeightAt(SiteAt.X, SiteAt.Y);
		G->Gunship->Arrive(InFor, 950 * M);
		FVector Out, Fwd;
		Hover = G->Gunship->JoinPoint(Out, Fwd) + (Out * 60 + Fwd * 120) * M;
		Phi = FMath::RadiansToDegrees(FMath::Atan2(60., 120.));
		BuildClouds();
		break;
	}
	case EStage::Seat:
		SeatFrom = G->Gunship->GetActorTransform().InverseTransformPosition(Cam->GetActorLocation());
		break;
	case EStage::Cabin:
		BuildCabin();
		G->WorldGen->HideSky(true);
		G->Sound(TEXT("click"), .5f, .8f, CabinFor - .6f);
		break;
	default: break;
	}
}

void AZvAFlight::Turn(double Lat, double Lon)
{
	// This place towards the camera, which looks along +X, with north up.
	const FVector N = ZvAOnGlobe(Lat, Lon);
	Globe->SetWorldRotation(FRotationMatrix::MakeFromXZ(-FVector::XAxisVector, FVector::ZAxisVector).ToQuat() * FRotationMatrix::MakeFromXZ(N, FVector::ZAxisVector).ToQuat().Inverse());
}

FVector AZvAFlight::PinAt() const { return Globe ? Globe->GetComponentTransform().TransformPosition(ZvAOnGlobe(ZvAPin(Mission).Lat, ZvAPin(Mission).Lon) * 1.02 * GlobeR) : FVector::ZeroVector; }

void AZvAFlight::FlyToy(double Way)
{
	const FZvAPin& Pin = ZvAPin(Mission);
	const FVector N = ZvAOnGlobe(Pin.Lat, Pin.Lon), North = (FVector::ZAxisVector - N * N.Z).GetSafeNormal(), East = (ZvAOnGlobe(0, Pin.Lon + 90)).GetSafeNormal();
	const double B = FMath::DegreesToRadians(Pin.From);
	const FVector Side = North * FMath::Cos(B) + East * FMath::Sin(B);
	auto At = [&](double W) { const double A = FMath::DegreesToRadians(34) * (1 - W); return N * FMath::Cos(A) + Side * FMath::Sin(A); };
	const FVector P = At(Way), Fwd = (At(Way + .01) - P).GetSafeNormal();
	Toy->SetRelativeLocationAndRotation(P * 1.055 * GlobeR, FRotationMatrix::MakeFromXZ(Fwd, P).ToQuat());
	for (UStaticMeshComponent* C : ToyProps) C->AddLocalRotation(FRotator(0, 0, 41));
	for (int32 i = 0; i < Dashes.Num(); ++i)
	{
		const double W = (i + .5) / Dashes.Num();
		const FVector D = At(W);
		Dashes[i]->SetVisibility(W < Way - .035);
		Dashes[i]->SetRelativeLocationAndRotation(D * 1.05 * GlobeR, FRotationMatrix::MakeFromXZ((At(W + .01) - D).GetSafeNormal(), D).ToQuat());
	}
}

void AZvAFlight::Skip()
{
	if (bDone) return;
	UE_LOG(LogZvA, Display, TEXT("ZVA_FLIGHT skipped in stage %d"), (int32)Stage);
	Finish();
}

void AZvAFlight::Finish()
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	bDone = true;
	UE_LOG(LogZvA, Display, TEXT("ZVA_FLIGHT over after %.1f s, longest frame %.0f ms"), Took, Worst * 1000);
	G->WorldGen->HideSky(false);
	G->Audio->Hush = 1;
	G->Audio->ApplyVolumes();
	G->Gunship->Arrive(0, 0);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetViewTarget(G->Gunship);
	Cam->Destroy();
	G->Flight = nullptr;
	G->Mission->Choice = Mission;
	G->Mission->Launch();
	Destroy();
}

void AZvAFlight::Tick(float Dt)
{
	Super::Tick(Dt);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (bDone || !Cam || G->IsLeaving()) return;
	AZvAGunship* S = G->Gunship;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (Took > .5) Worst = FMath::Max(Worst, (double)Dt);
	Dt = FMath::Min(Dt, .1f); // a long frame, such as the one that builds the Earth, must not swallow part of the film
	T += Dt;
	Took += Dt;
	if (Took > .3) for (const FKey& K : {EKeys::SpaceBar, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom}) if (PC->WasInputKeyJustPressed(K)) { Skip(); return; }
	const bool bDark = IsDark(ZvAMissionDef(Mission).Look);
	const FLinearColor Cloud = bDark ? FLinearColor(.03f, .045f, .08f) : FLinearColor(.66f, .70f, .74f);
	auto Veil = [&](const FLinearColor& C, float A) { Cover = C; Cover.A = FMath::Clamp(A, 0.f, 1.f); };
	Veil(FLinearColor::Black, 0);
	// The bird: where it is when it goes round the aircraft, and what it looks at.
	const FVector Plane = S->GetActorLocation();
	const FRotator Level(0, S->GetActorRotation().Yaw, 0);
	auto Round = [&](double A) { const double R = FMath::DegreesToRadians(A); return Plane + Level.RotateVector(FVector(FMath::Cos(R) * 60 * M, FMath::Sin(R) * 60 * M, (17 + 27 * FMath::Max(FMath::Sin(R), 0.0)) * M)); };
	// Looks a little to the left of it, which leaves room for the words.
	auto Eyes = [&](const FVector& From, double Off) { return Plane - FVector(0, 0, 3 * M) + ((Plane - From) ^ FVector::UpVector).GetSafeNormal() * 10 * M * Off; };

	switch (Stage)
	{
	case EStage::Rise:
	{
		const float U = T / RiseFor;
		const FVector P = CamP + FVector(0, 0, 1500 * M * FMath::Pow(U, 2.6f));
		Cam->SetActorLocationAndRotation(P, FRotator(FMath::Lerp(CamR.Pitch, -82.0, (double)Ease(U * 1.15f)), CamR.Yaw, 0));
		Veil(FLinearColor::Black, (U - .62f) / .36f);
		if (U < 1) break;
		Veil(FLinearColor::Black, 1);
		if (ZvAMissionDef(Mission).Land != ZvAPlace()) G->Restart(Mission, 0, true); else Next(EStage::Space);
		break;
	}
	case EStage::Space:
	case EStage::Dive:
	{
		const FZvAPin& Pin = ZvAPin(Mission);
		const bool bDive = Stage == EStage::Dive;
		if (!bDive && T - Dt <= 0)
		{
			// The Earth has just been built. Stay dark until every part of it can be drawn, but never for long.
			bWaiting = Held < HoldMost && (Held < .1f || PipelineStateCache::NumActivePrecacheRequests() > 0);
			if (bWaiting) { Held += Dt; T = 0; }
			else if (Held > .2f) UE_LOG(LogZvA, Display, TEXT("ZVA_FLIGHT waited %.1f s for the Earth"), Held);
		}
		const float U = FMath::Min(T / (bDive ? DiveFor : SpaceFor), 1.f), All = (bDive ? SpaceFor : 0) + T;
		const double Back = bDive ? 0 : FMath::Square(1 - U);
		Turn(FMath::Lerp(Pin.Lat, 12.0, FMath::Min(Back * 2, 1.0)), Pin.Lon + 300 * Back);
		// Away from the Earth first, then down at the mission, leaning in from the south.
		const double Far = bDive ? FMath::Lerp(4.1, 1.34, (double)Ease(U)) : FMath::Lerp(1.5, 4.1, (double)Ease(U * 1.7f));
		const double Lean = bDive ? .30 * Ease(U) : 0;
		Put(GlobeC + FVector(-Far, 0, -Lean) * GlobeR, GlobeC - FVector(bDive ? Ease(U) : 0, 0, 0) * GlobeR, 45);
		const double Way = FMath::Clamp((All - 3.6) / (SpaceFor + DiveFor - 4.2), 0.0, 1.0);
		Toy->SetVisibility(Way > 0, true);
		FlyToy(Way);
		Toy->SetRelativeScale3D(FVector(FMath::Lerp(.26, 1.15, FMath::Clamp((Far - 1.3) / 2, 0.0, 1.0)) * FMath::Min(Way * 8, 1.0)));
		Ring->SetVisibility(All > 4.6f);
		Ring->SetRelativeScale3D(FVector(1, 1, 1) * (1 + .18 * FMath::Sin(All * 5)) * FMath::Lerp(.55, 1.5, FMath::Clamp((Far - 1.3) / 2, 0.0, 1.0)));
		if (bDive) Veil(Cloud, (T - DiveFor + .8f) / .7f); else Veil(FLinearColor::Black, 1 - T / .8f);
		if (U >= 1) Next(bDive ? EStage::Arrive : EStage::Dive);
		break;
	}
	case EStage::Arrive:
	{
		if (T - Dt < 1.5f && T >= 1.5f) G->Mission->Brief(Mission);
		const double Fall = 1 - FMath::Pow(1 - FMath::Clamp((double)T / 6.5, 0.0, 1.0), 3);
		const FVector Wait = Hover + FVector(0, 0, FMath::Lerp(560., 22., Fall) * M);
		const float Join = Ease((T - InFor + 1.5f) / 3.5f); // settles in beside the aircraft as it goes past
		if (Join > 0) Phi += Dt * 15 * Join;
		const FVector P = FMath::Lerp(Wait, Round(Phi), (double)Join);
		Put(P, Eyes(P, Join), FMath::Lerp(40.f, 52.f, Join));
		Veil(Cloud, 1 - (T - .25f) / 1.1f);
		Rate = 15 * Join;
		if (T >= ArriveFor) Next(EStage::Circle);
		break;
	}
	case EStage::Circle:
	{
		// Slowly round until the briefing is over, then quicker to the front left, where the window is.
		const double A = FMath::Fmod(Phi, 360.0);
		const bool bThere = A > 292 && A < 336, bSaid = G->Mission->IsBriefed();
		Rate = FMath::FInterpTo(Rate, bThere ? 4. : bSaid ? 42. : 17., Dt, 1.6f);
		Phi += Rate * Dt;
		Put(Round(Phi), Eyes(Round(Phi), 1), 52);
		if ((bThere && bSaid && T > 4) || T > 60) Next(EStage::Seat);
		break;
	}
	case EStage::Seat:
	{
		const float U = Ease(T / SeatFor);
		const bool bOld = S->bOld;
		const FVector Window = bOld ? FVector(560, -92, 104) : FVector(1150, -160, 138), B = bOld ? FVector(1500, -1500, 480) : FVector(2350, -2100, 620), C = bOld ? FVector(632, -180, 130) : FVector(1235, -262, 168);
		const FVector L = FMath::Lerp(FMath::Lerp(SeatFrom, B, U), FMath::Lerp(B, C, U), U);
		const FTransform X = S->GetActorTransform();
		Put(X.TransformPosition(L), FMath::Lerp(Eyes(X.TransformPosition(SeatFrom), 1), X.TransformPosition(Window), (double)Ease(U * 1.6f)), FMath::Lerp(52.f, 42.f, U));
		Veil(FLinearColor::Black, (T - SeatFor + .45f) / .4f);
		if (T >= SeatFor) { Veil(FLinearColor::Black, 1); if (bOld) Finish(); else Next(EStage::Cabin); } // the AC-47 was aimed through the pilot's own side window
		break;
	}
	case EStage::Cabin:
	{
		// Up behind the seat, over its shoulder, down into it, and on into the picture on the screen.
		const float U = FMath::Min(T / CabinFor, 1.f);
		static const FVector Path[] = {FVector(-250, -70, 178), FVector(-120, -46, 172), FVector(-8, -6, 142), FVector(62, 0, 126), FVector(103, 0, 122)};
		const float K = Ease(U) * 3.999f;
		const int32 I = (int32)K;
		const FVector P = FMath::CubicInterp(Path[I], (Path[I + 1] - Path[FMath::Max(I - 1, 0)]) * .5, Path[I + 1], (Path[FMath::Min(I + 2, 4)] - Path[I]) * .5, (double)(K - I));
		Put(CabinC + P, CabinC + FMath::Lerp(FVector(60, 20, 100), FVector(140, 0, 122), (double)Ease(U * 1.8f)), 62);
		if (T < .5f) Veil(FLinearColor::Black, 1 - T / .45f); else Veil(FLinearColor(.10f, .13f, .11f), (T - CabinFor + .35f) / .3f);
		if (U >= 1) Finish();
		break;
	}
	default: break;
	}
}
