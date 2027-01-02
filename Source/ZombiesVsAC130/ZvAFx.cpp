#include "ZvAFx.h"
#include "ZvAStreet.h"
#include "ZvAMission.h"
#include "ZvAOptions.h"
#include "ZvAAudio.h"
#include "ZvAGunship.h"
#include "ZvAGameMode.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"

static constexpr float FlarePower = 2.4f;
static float Rnd(float A, float B) { return FMath::FRandRange(A, B); }
static const FLinearColor Blood(.085f, .005f, .004f), Meat(.20f, .028f, .02f), Bone(.52f, .47f, .36f);
static const FLinearColor Hot(1.f, .82f, .42f), Flame(1.f, .36f, .06f), Ember(.55f, .10f, .02f), Soot(.055f, .05f, .048f), Smoke(.17f, .16f, .15f), Dirt(.40f, .33f, .24f);

/** Packs a colour into one float so a puff can carry a second one. Negative means the underside glows. */
static float Pack(const FLinearColor& C, bool bGlow)
{
	auto Q = [](float V) { return (float)FMath::Clamp(FMath::RoundToInt32(FMath::Sqrt(FMath::Max(V, 0.f)) * 255), 0, 255); };
	const float V = 1 + Q(C.R) + Q(C.G) * 256 + Q(C.B) * 65536;
	return bGlow ? -V : V;
}

AZvAFx::AZvAFx()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void AZvAFx::Setup()
{
	UMaterialInterface* Inst = ZvAMaterial(TEXT("M_Inst"));
	FZvASoup Ball;
	Ball.Ico(FVector::ZeroVector, 100, 2, FLinearColor::White, .12, 11);
	Ball.Shade = [](const FVector& P) { const FVector N = P.GetSafeNormal() * .5 + FVector(.5); return FLinearColor(N.X, N.Y, N.Z); }; // see M_Puff
	UMaterialInterface* Soft = ZvAMaterial(TEXT("M_Puff"));
	Puffs.Init(this, Ball.Build(this, Soft), Soft, 1700, false);
	Puffs.C->SetTranslucentSortPriority(2); // over the flames: seen from the air, smoke is above its fire
	Chunks.Init(this, ZvACube(), Inst, 2200, false);

	// Shock ring: a sloped collar, radius 100 at its outer edge.
	FZvASoup R;
	const int32 N = 40;
	for (int32 i = 0; i < N; ++i)
	{
		const double A = 2 * UE_DOUBLE_PI * i / N, B = 2 * UE_DOUBLE_PI * (i + 1) / N;
		const FVector U(FMath::Cos(A), FMath::Sin(A), 0), V(FMath::Cos(B), FMath::Sin(B), 0), Up(0, 0, 1), O(0, 0, -100);
		R.Quad(U * 80, V * 80, V * 95 + Up * 9, U * 95 + Up * 9, O, FLinearColor::White);
		R.Quad(U * 95 + Up * 9, V * 95 + Up * 9, V * 100, U * 100, O, FLinearColor::White);
	}
	UMaterialInterface* Ring = ZvAMaterial(TEXT("M_Shock"));
	RingInst.Init(this, R.Build(this, Ring), Ring, 40, false);
	FZvASoup D;
	D.Ico(FVector::ZeroVector, 100, 2, FLinearColor::White);
	UMaterialInterface* Dome = ZvAMaterial(TEXT("M_ShockDome"));
	DomeInst.Init(this, D.Build(this, Dome), Dome, 16, false);

	// A tongue of flame: a twisted five-sided spike, 100 high. Vertex red holds the height for the colour ramp.
	FZvASoup Fl;
	const double Hs[] = {0, 22, 50, 78, 100}, Rs[] = {30, 44, 31, 14, 0};
	auto Rim = [&](int32 k, int32 i) { const double A = 2 * UE_DOUBLE_PI * i / 5 + k * .5; return FVector(FMath::Cos(A) * Rs[k] + k * k * .8, FMath::Sin(A) * Rs[k], Hs[k]); };
	for (int32 k = 0; k < 4; ++k) for (int32 i = 0; i < 5; ++i) Fl.Quad(Rim(k, i), Rim(k, i + 1), Rim(k + 1, i + 1), Rim(k + 1, i), FVector(0, 0, (Hs[k] + Hs[k + 1]) / 2), FLinearColor::White);
	Fl.Shade = [](const FVector& P) { const FVector2D N = FVector2D(P.X, P.Y).GetSafeNormal() * .5 + FVector2D(.5); return FLinearColor(FMath::Clamp((float)P.Z / 100, 0.f, 1.f), N.X, N.Y); }; // and the way each side faces
	UMaterialInterface* FlameMat = ZvAMaterial(TEXT("M_Flame"));
	FlameInst.Init(this, Fl.Build(this, FlameMat), FlameMat, 420, false);
	FlameInst.C->SetTranslucentSortPriority(1);
	UMaterialInterface* HazeMat = ZvAMaterial(TEXT("M_Haze"));
	HazeInst.Init(this, D.Build(this, HazeMat), HazeMat, 48, false);

	for (int32 i = 0; i < 6; ++i)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent);
		L->SetMobility(EComponentMobility::Movable);
		L->SetCastShadows(false);
		L->SetIntensityUnits(ELightUnits::Unitless);
		L->SetUseInverseSquaredFalloff(false);
		L->SetLightFalloffExponent(2.5f);
		L->SetLightColor(FLinearColor(1.f, .55f, .2f));
		L->SetIntensity(0);
		L->RegisterComponent();
		L->SetVisibility(false);
		Lights.Add(L);
		LightPeak.Add(0);
		LightAge.Add(10);
	}
	for (int32 i = 0; i < MaxFlares; ++i)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent);
		L->SetMobility(EComponentMobility::Movable);
		L->SetCastShadows(false);
		L->SetIntensityUnits(ELightUnits::Unitless);
		L->SetUseInverseSquaredFalloff(false);
		L->SetLightFalloffExponent(2.2f);
		L->SetAttenuationRadius(235 * M);
		L->SetLightColor(FLinearColor(1.f, .80f, .52f));
		L->SetIntensity(0);
		L->RegisterComponent();
		L->SetVisibility(false);
		FlareLights.Add(L);
	}
}

void AZvAFx::Puff(const FVector& P, const FVector& V, float S0, float S1, float Life, FLinearColor C0, FLinearColor C1, float Glow, float Heat, float Drag, float Grav)
{
	if (Parts.Num() > 3400) return;
	FPart& X = Parts.AddDefaulted_GetRef();
	X.Under = C0 * .55f;
	X.P = P; X.V = V * FMath::Sqrt(PuffScale); X.S0 = S0 * PuffScale; X.S1 = S1 * PuffScale; X.Life = Life; X.C0 = C0; X.C1 = C1;
	X.G0 = Glow; X.H0 = Heat; X.H1 = FMath::Min(Heat, .3f); X.Drag = Drag; X.Grav = Grav;
	X.Q = FRotator(Rnd(0, 360), Rnd(0, 360), 0).Quaternion();
	X.Spin = FMath::VRand() * Rnd(.1f, .8f);
	X.Shape = FVector(Rnd(.85f, 1.15f), Rnd(.85f, 1.15f), Rnd(.75f, 1.f));
}

void AZvAFx::Chunk(const FVector& P, const FVector& V, const FVector& Shape, float Life, FLinearColor C, float Glow, bool bTrail)
{
	if (Parts.Num() > 3200) return;
	FPart& X = Parts.AddDefaulted_GetRef();
	X.P = P; X.V = V; X.Shape = Shape / 100.0; X.S0 = X.S1 = 1; X.Life = Life; X.C0 = X.C1 = C;
	X.G0 = Glow; X.H0 = Glow > 0 ? 1.f : .3f; X.Drag = .15f; X.Grav = ZvAGravity;
	X.Q = FRotator(Rnd(0, 360), Rnd(0, 360), 0).Quaternion();
	X.Spin = FMath::VRand() * Rnd(3, 14);
	X.bCube = true; X.Trail = bTrail;
}

void AZvAFx::Flash(const FVector& P, float Intensity, float Radius)
{
	const int32 I = NextLight++ % Lights.Num();
	Lights[I]->SetWorldLocation(P);
	Lights[I]->SetAttenuationRadius(Radius);
	Lights[I]->SetVisibility(true);
	LightPeak[I] = Intensity;
	LightAge[I] = 0;
}

void AZvAFx::Pop(const FVector& P)
{
	Flash(P, 8, 4000);
	Rings.Add({P, 700, 5000, 0, .35f, FLinearColor(.9f, .88f, .8f), true});
	Puff(P, FVector::ZeroVector, 90, 240, .14f, Hot, Flame, 9, 1, 0, 0);
	for (int32 i = 0; i < 8; ++i) Puff(P + FMath::VRand() * 80, FMath::VRand() * Rnd(300, 900), 60, Rnd(150, 260), Rnd(.8f, 1.6f), FLinearColor(.5f, .5f, .48f), FLinearColor(.35f, .35f, .34f), 0, .4f, 3, -120);
	for (int32 i = 0; i < 6; ++i) Chunk(P, FMath::VRand() * Rnd(400, 1400), FVector(Rnd(40, 120), Rnd(20, 50), 5), Rnd(1.6f, 2.6f), FLinearColor(.3f, .32f, .28f), 0, false);
}

void AZvAFx::Blaze(const FVector& P, const FVector& Along, float Late)
{
	if (Late < .12f) Flash(P + FVector(0, 0, 500), 26, 9000);
	const float Way = 1 - Late;
	for (int32 i = 0; i < 7; ++i) // low, fast, bright
		Puff(P + FVector(Rnd(-330, 330), Rnd(-330, 330), Rnd(30, 200)), Along * Rnd(300, 1500) + FVector(0, 0, Rnd(200, 900)), 130, Rnd(360, 620), Rnd(.7f, 1.5f), FMath::Lerp(Hot, Flame, Rnd(.2f, 1)), i % 3 ? Ember : Soot, Rnd(3, 8), 1, 2.2f, 300);
	for (int32 i = 0; i < 4; ++i) // then it climbs and goes black
	{
		Puff(P + FVector(Rnd(-260, 260), Rnd(-260, 260), Rnd(250, 500)), Along * Rnd(50, 350) + FVector(0, 0, Rnd(500, 1050) * Way), 220, Rnd(520, 820), Rnd(2.6f, 4.6f), i % 2 ? Ember : Soot, Soot, i % 2 ? 1.6f : 0, .8f, .8f, 110);
		if (Parts.Num()) { Last().Under = Flame; Last().UnderGlow = 2.4f; Last().Swirl = 240; Last().Turn = Rnd(0, 6.28f); }
	}
	for (int32 i = 0; i < 3; ++i) Chunk(P, Along * Rnd(300, 1600) + FVector(Rnd(-500, 500), Rnd(-500, 500), Rnd(500, 1500)), FVector(Rnd(14, 34)), Rnd(.9f, 1.8f), Flame, 8, true); // burning drops
	Haze(P + FVector(0, 0, 300), FVector(0, 0, 320), 350, 800, 2.4f, .7f);
}

void AZvAFx::Mushroom(const FVector& P)
{
	Flash(P + FVector(0, 0, 1800), 60, 22000);
	Rings.Add({P + FVector(0, 0, 90), 11000, 15000, 0, .8f, FLinearColor(1.f, .93f, .8f), false});
	Rings.Add({P, 9000, 13000, 0, 1.f, FLinearColor(.95f, .9f, .8f), true});
	const FLinearColor Dust(.44f, .36f, .27f), Pale(.55f, .48f, .4f);
	constexpr float Turn_ = 6.2832f;
	for (int32 i = 0; i < 56; ++i) // rolls outward along the ground
	{
		const float A = Turn_ * i / 56 + Rnd(-.05f, .05f);
		const FVector Out(FMath::Cos(A), FMath::Sin(A), 0);
		Puff(P + Out * Rnd(600, 1500) + FVector(0, 0, Rnd(80, 300)), Out * Rnd(4200, 7000) + FVector(0, 0, Rnd(80, 420)), 420, Rnd(950, 1500), Rnd(3.2f, 5.5f), i % 2 ? Dust : Pale, Dust, 0, .5f, 1.5f, 25);
	}
	for (int32 i = 0; i < 26; ++i) // the fireball
		Puff(P + FVector(Rnd(-900, 900), Rnd(-900, 900), Rnd(300, 1700)), FVector(Rnd(-900, 900), Rnd(-900, 900), Rnd(600, 2000)), 700, Rnd(1300, 1900), Rnd(.8f, 1.7f), FMath::Lerp(Hot, Flame, Rnd(0, 1)), Ember, Rnd(6, 12), 1, 1.6f, 200);
	for (int32 i = 0; i < 20; ++i) // the stem
		Puff(P + FVector(Rnd(-300, 300), Rnd(-300, 300), i * 130), FVector(Rnd(-60, 60), Rnd(-60, 60), 500 + i * 95), 420, Rnd(700, 950), Rnd(5.5f, 8), i % 3 ? Dust : Ember, Soot * 1.6f, i % 3 ? 0 : 2, .7f, .45f, 20);
	for (int32 i = 0; i < 30; ++i) // the cap, curling over at the edge
	{
		const float A = Turn_ * i / 15;
		const FVector Out(FMath::Cos(A), FMath::Sin(A), 0);
		Puff(P + Out * (i < 15 ? 900 : 350) + FVector(0, 0, i < 15 ? 1500 : 2000), Out * (i < 15 ? 620 : 240) + FVector(0, 0, i < 15 ? 2100 : 2600), 800, Rnd(1500, 2100), Rnd(6, 9), i % 2 ? Flame : Ember, Soot * 1.5f, i % 2 ? 2.2f : 1.f, .8f, .55f, 30);
		if (Parts.Num()) { Last().Under = Flame; Last().UnderGlow = 3; Last().Swirl = 300; Last().Turn = Rnd(0, Turn_); }
	}
	for (int32 i = 0; i < 24; ++i) Chunk(P + FVector(0, 0, 200), FVector(Rnd(-3500, 3500), Rnd(-3500, 3500), Rnd(2200, 5200)), FVector(Rnd(40, 130)), Rnd(3, 5), i % 2 ? Dust : Soot, 0, true);
	for (int32 i = 0; i < 3; ++i) Haze(P + FVector(0, 0, 400 + i * 900), FVector(0, 0, 700), 1200, 2800, 3.2f, 1);
}

void AZvAFx::Sear(const FVector& P, bool bWet)
{
	static int32 N = 0;
	++N;
	if (bWet) { if (N % 3 == 0) Puff(P, FVector(Rnd(-60, 60), Rnd(-60, 60), Rnd(300, 600)), 40, Rnd(160, 280), Rnd(.8f, 1.5f), FLinearColor(.7f, .74f, .76f), FLinearColor(.55f, .6f, .62f), 0, .7f, 2, 60); return; }
	if (N % 3 == 0) Flash(P + FVector(0, 0, 120), 7, 1900);
	Puff(P + FVector(0, 0, 20), FVector(0, 0, 60), 45, 95, .1f, FLinearColor(1, .8f, .7f), FLinearColor(1, .15f, .05f), 14, 1, 0, 0);
	Chunk(P, FVector(Rnd(-500, 500), Rnd(-500, 500), Rnd(300, 1100)), FVector(Rnd(5, 10)), Rnd(.3f, .7f), Flame, 9, false);
	if (N % 3 == 0) Puff(P + FVector(0, 0, 40), FVector(Rnd(-60, 60), Rnd(-60, 60), Rnd(200, 420)), 30, Rnd(110, 190), Rnd(.9f, 1.8f), Soot, Smoke, 0, .6f, 1.4f, 50);
	if (N % 2 == 0) AZvAGameMode::Get(this)->WorldGen->Terrain->Decal(P, Rnd(45, 75), FLinearColor(.025f, .02f, .018f), .9f);
}

void AZvAFx::Explosion(const FVector& P, EZvAWeapon W, EZvASurf Surf, bool bGround, float Scale)
{
	AZvATerrain* Land = AZvAGameMode::Get(this)->WorldGen->Terrain;
	const FVector G(P.X, P.Y, bGround ? P.Z : Land->HeightAt(P.X, P.Y));
	auto Up = [](float Spread, float Speed) { FVector D = FMath::VRand() * Spread; D.Z = FMath::Abs(D.Z) + 1; return D.GetSafeNormal() * Speed; };
	const bool bSnow = bGround && Surf == EZvASurf::Snow, bWater = bGround && Surf == EZvASurf::Water;
	// What gets thrown up is whatever the shell landed in.
	const FLinearColor Spray = bSnow ? FLinearColor(.66f, .70f, .76f) : bWater ? FLinearColor(.55f, .64f, .67f) : Surf == EZvASurf::Cement ? FLinearColor(.38f, .37f, .35f) : Surf == EZvASurf::Sand ? FLinearColor(.44f, .36f, .24f) : Surf == EZvASurf::Rock ? FLinearColor(.29f, .27f, .25f) : FLinearColor(.24f, .175f, .11f);
	const FLinearColor Clod = bSnow ? FLinearColor(.6f, .64f, .7f) : Surf == EZvASurf::Dirt || Surf == EZvASurf::Grass ? FLinearColor(.12f, .08f, .05f) : Spray * .8f;

	const FZvAWeaponSpec& Spec = ZvASpec(W);
	TGuardValue<float> Sized(PuffScale, Spec.Size);
	Scale *= Spec.Size;
	if (W == EZvAWeapon::Mini)
	{
		// Dozens of these land every second, so each is only a spark and a kick of dirt.
		if (bWater) { if (FMath::RandBool()) Splash(P, .22f); return; }
		if (FMath::RandBool()) Puff(P + FVector(0, 0, 25), FVector(0, 0, 90), 30, 80, .12f, Hot, Flame, 7, 1, 2, 0);
		Puff(P, Up(.5f, Rnd(300, 700)), 20, Rnd(70, 130), Rnd(.45f, .8f), Spray, Spray * .7f, 0, .35f, 3, -300);
		if (bGround && FMath::FRand() < .2f) Land->Decal(P, Rnd(30, 55), Clod * .55f, .34f);
		return;
	}
	if (Spec.Punch == EZvAPunch::Small)
	{
		if (bWater) { Splash(P, .45f); return; }
		Puff(P + FVector(0, 0, 40), FVector(0, 0, 120), 40, 130, .22f, Hot, Flame, 9, 1, 2, 0);
		for (int32 i = 0; i < 3; ++i) Puff(P + FMath::VRand() * 40, Up(.6f, Rnd(300, 800)), 25, Rnd(80, 150), Rnd(.5f, .95f), Spray, Spray * .7f, 0, .35f, 3, -300);
		for (int32 i = 0; i < 2; ++i) Chunk(P, Up(1.2f, Rnd(700, 1500)), FVector(Rnd(8, 18)), Rnd(.5f, .9f), i ? Clod : Flame, i ? 0 : 7, false);
		if (bGround && FMath::RandBool()) Land->Decal(P, Rnd(45, 80), Clod * .55f, .34f);
		return;
	}
	if (Spec.Punch == EZvAPunch::Medium)
	{
		Flash(P + FVector(0, 0, 250), bWater ? 6 : 14, 3500);
		Rings.Add({G + FVector(0, 0, 60), 1500, 9000, 0, .3f, FLinearColor(1.f, .9f, .75f), false});
		Rings.Add({P, 1300, 7500, 0, .55f, FLinearColor(.9f, .85f, .75f), true});
		if (!bWater) Haze(P + FVector(0, 0, 250), FVector(0, 0, 300), 250, 600, 1.8f, .7f);
		if (bWater) { Splash(P, 1.5f); return; }
		Puff(P + FVector(0, 0, 80), FVector::ZeroVector, 220, 420, .13f, FLinearColor(1, .95f, .8f), Hot, 16, 1, 0, 0);
		for (int32 i = 0; i < 9; ++i) Puff(P + FMath::VRand() * 90, Up(1.1f, Rnd(400, 1500)), 80, Rnd(150, 300), Rnd(.35f, .75f), FMath::Lerp(Hot, Flame, Rnd(0, 1)), i % 3 ? Ember : Soot, Rnd(2.5f, 8), 1, 4, 250);
		for (int32 i = 0; i < 9; ++i) Puff(P + FMath::VRand() * 120, Up(.7f, Rnd(250, 900)), 60, Rnd(200, 380), Rnd(1.3f, 2.6f), i % 2 ? Spray : Soot, i % 2 ? Spray * .8f : Smoke, 0, .5f, 2.4f, bSnow ? -150 : 130);
		for (int32 i = 0; i < 14; ++i) Chunk(P, Up(1.1f, Rnd(900, 2600)), FVector(Rnd(12, 40), Rnd(12, 34), Rnd(10, 24)), Rnd(1.f, 2.f), i % 3 ? Clod : Flame, i % 3 ? 0 : 6, i % 4 == 0);
		return;
	}
	// 105 mm
	Flash(P + FVector(0, 0, 700), bWater ? 16 : 40, 13000);
	Rings.Add({G + FVector(0, 0, 110), 6000 * Scale, 14000, 0, .4f, FLinearColor(1.f, .92f, .8f), false});
	Rings.Add({G + FVector(0, 0, 60), 3400, 6500, 0, .4f, Spray * 1.3f, false});
	Rings.Add({P, 5200 * Scale, 15000, 0, 1.f, FLinearColor(.9f, .85f, .75f), true});
	Rings.Add({P, 3000 * Scale, 7000, 0, .6f, FLinearColor(.9f, .85f, .75f), true});
	if (bWater) { Splash(P, 5.f); return; }
	Haze(P + FVector(0, 0, 500), FVector(0, 0, 420), 700, 1500, 3.4f, 1.f);
	for (int32 i = 0; i < 26; ++i) // smoke ring that rolls outwards as it climbs
	{
		Puff(P, FVector::ZeroVector, 190, Rnd(300, 440), Rnd(2.8f, 4.4f), FMath::Lerp(Smoke, Spray, Rnd(.1f, .6f)), Smoke, 0, .55f, 0, 0);
		if (Parts.IsEmpty()) break;
		FPart& X = Last();
		X.bRing = true; X.Hub = P + FVector(0, 0, 350); X.Turn = 2 * UE_PI * (i + Rnd(-.3f, .3f)) / 26; X.Swirl = Rnd(0, 6.28f); X.Under = Ember; X.UnderGlow = 1.6f;
	}
	Puff(P + FVector(0, 0, 200), FVector::ZeroVector, 700, 1300, .16f, FLinearColor(1, .97f, .88f), Hot, 24, 1, 0, 0);
	for (int32 i = 0; i < 26; ++i) Puff(P + FMath::VRand() * 260, Up(1.2f, Rnd(900, 4200)), 200, Rnd(330, 760), Rnd(.5f, 1.35f), FMath::Lerp(Hot, Flame, Rnd(0, 1)), i % 3 ? Ember : Soot, Rnd(2.5f, 9), 1, 3.2f, 420);
	for (int32 i = 0; i < 20; ++i) // rising column
	{
		const float T = i / 20.f;
		const FLinearColor C = i % 3 ? FMath::Lerp(Ember, Soot, .75f) : Spray * .8f;
		Puff(G + FVector(Rnd(-200, 200), Rnd(-200, 200), 200 + T * 900), FVector(Rnd(-110, 110), Rnd(-110, 110), 500 + T * 1150), 260, Rnd(480, 760) * (1 + T * .5f), Rnd(3.8f, 6.5f), C, i % 3 ? Smoke : Spray, 0, .6f, .85f, 60);
		if (Parts.Num()) { Last().Under = i < 13 ? Flame : Ember; Last().UnderGlow = i < 13 ? 2.4f : .9f; Last().Swirl = 420; Last().Turn = i * .75f; }
	}
	for (int32 i = 0; i < 34; ++i) // skirt racing out along the ground
	{
		const double A = 2 * UE_DOUBLE_PI * (i + Rnd(-.4f, .4f)) / 34;
		const FVector D(FMath::Cos(A), FMath::Sin(A), .06);
		Puff(G + D * 300, D * Rnd(3600, 5200), 130, Rnd(380, 560) * (bSnow ? 1.35f : 1.f), Rnd(1.5f, 2.5f) * (bSnow ? 1.4f : 1.f), Spray, Spray * .8f, 0, .3f, 2.3f, 30);
		if (Parts.Num()) { Last().Swirl = 330; Last().Turn = (float)A * 3; }
	}
	for (int32 i = 0; i < 52; ++i) Chunk(P + FVector(0, 0, 80), Up(1.f, Rnd(1500, 5200)), FVector(Rnd(20, 90), Rnd(20, 70), Rnd(16, 50)), Rnd(2.f, 4.2f), i % 4 ? Clod : Flame, i % 4 ? 0 : 7, i % 3 == 0);
	AddSmolder(FVector(G.X, G.Y, Land->HeightAt(G.X, G.Y)), 1.f, Rnd(30, 50));
}

void AZvAFx::Splash(const FVector& P, float Z)
{
	const FLinearColor Foam(.68f, .76f, .79f), Deep(.22f, .36f, .38f);
	const int32 N = FMath::Clamp(FMath::RoundToInt32(9 * Z), 4, 44);
	for (int32 i = 0; i < N; ++i) // column, tallest in the middle
	{
		const float R = Rnd(0, 1);
		const double A = Rnd(0, 6.28f);
		Puff(P + FVector(FMath::Cos(A), FMath::Sin(A), 0) * R * 70 * Z, FVector(FMath::Cos(A) * R * 260, FMath::Sin(A) * R * 260, (1.25f - R) * Rnd(700, 1250) * FMath::Sqrt(Z)), 22 * Z, Rnd(45, 95) * FMath::Sqrt(Z), Rnd(.9f, 1.5f) * FMath::Clamp(FMath::Sqrt(Z), .7f, 1.8f), Foam, Deep, 0, .1f, .3f, ZvAGravity);
	}
	for (int32 i = 0; i < N; ++i)
	{
		const double A = 2 * UE_DOUBLE_PI * i / N;
		Puff(P, FVector(FMath::Cos(A), FMath::Sin(A), .08) * 420 * FMath::Sqrt(Z), 18 * Z, Rnd(28, 44) * FMath::Sqrt(Z), Rnd(.6f, 1.1f), Foam, Foam * .8f, 0, .1f, 1.6f, -40);
		Chunk(P, FVector(FMath::Cos(A) * Rnd(150, 600), FMath::Sin(A) * Rnd(150, 600), Rnd(500, 1200)) * FMath::Sqrt(Z), FVector(Rnd(6, 16)), Rnd(.8f, 1.6f), Foam, 0, false);
	}
	for (int32 k = 0; k < 2; ++k) Rings.Add({P + FVector(0, 0, 12 + k * 4), 420 * FMath::Sqrt(Z) * (k + 1), 520.f * FMath::Sqrt(Z), 0, .55f, Foam, false});
}

void AZvAFx::Gore(const FVector& P, const FVector& Vel, int32 Bits, int32 Drops)
{
	for (int32 i = 0; i < Bits; ++i)
	{
		const bool bBone = i % 5 == 4;
		Chunk(P + FMath::VRand() * 30, Vel * Rnd(.35f, 1.15f) + FMath::VRand() * 330 + FVector(0, 0, Rnd(120, 480)), bBone ? FVector(8, 8, Rnd(20, 38)) : FVector(Rnd(10, 30), Rnd(9, 24), Rnd(8, 20)), Rnd(4, 8), bBone ? Bone : FMath::Lerp(Blood, Meat, Rnd(.2f, 1)), 0, false);
		if (Parts.Num()) { Parts.Last().Trail = 2; Parts.Last().bStain = true; Parts.Last().H0 = .6f; }
	}
	for (int32 i = 0; i < Drops; ++i)
	{
		Chunk(P + FMath::VRand() * 25, Vel * Rnd(.2f, .9f) + FMath::VRand() * 420 + FVector(0, 0, Rnd(60, 420)), FVector(Rnd(5, 12)), Rnd(.8f, 1.6f), Blood * Rnd(.8f, 1.6f), 0, false);
		if (Parts.Num()) { Parts.Last().bStain = true; Parts.Last().S0 = Parts.Last().S1 = .85f; }
	}
	for (int32 i = 0; i < 2 + Bits / 4; ++i) Puff(P + FMath::VRand() * 30, Vel * .25 + FMath::VRand() * 200, 14, Rnd(28, 55), Rnd(.2f, .4f), Blood * 1.3f, Blood, 0, .55f, 3, -200);
}

void AZvAFx::BloodPuff(const FVector& P) { Puff(P, FMath::VRand() * 60 + FVector(0, 0, 70), 4, 9, .5f, Blood, Blood, 0, .5f, 1, -500); }

void AZvAFx::Shard(const FTransform& T, const FVector& Size, const FVector& Vel, const FLinearColor& Col, float Mass, uint8 Mat)
{
	Chunk(T.GetLocation(), Vel, Size, Rnd(2.2f, 4.f), Col, 0, false);
	if (Parts.Num()) { Parts.Last().Q = T.GetRotation(); Parts.Last().Spin = FMath::VRand() * Rnd(1, 7); Parts.Last().Mass = Mass; Parts.Last().Mat = Mat; }
}

void AZvAFx::Limb(const FTransform& T, const FVector& Size, const FVector& Vel, const FLinearColor& Col)
{
	const int32 Was = Parts.Num();
	Shard(T, Size, Vel, Col);
	if (Parts.Num() > Was) { Parts.Last().bLimb = !ZvASoftBodies(); ++Limbs; }
}

void AZvAFx::Shards(const FVector& P, const FVector& Vel, const FLinearColor& Col, bool bSplinter, int32 Count)
{
	// Fewer crumbs when the air is already full of them.
	if (Parts.Num() > 1500) Count = Count > 1;
	for (int32 i = 0; i < Count; ++i)
		Chunk(P + FMath::VRand() * 50, Vel * Rnd(.4f, 1.4f) + FMath::VRand() * 230 + FVector(0, 0, 130), bSplinter ? FVector(Rnd(4, 8), Rnd(4, 8), Rnd(40, 110)) : FVector(Rnd(10, 34), Rnd(9, 28), Rnd(6, 20)), Rnd(1.f, 2.4f), Col * Rnd(.7f, 1.15f), 0, false);
}

void AZvAFx::Glass(const FVector& P, const FVector& Out)
{
	for (int32 i = 0; i < 6; ++i) Chunk(P + FMath::VRand() * 60, Out * Rnd(150, 700) + FMath::VRand() * 160, FVector(3, Rnd(10, 28), Rnd(10, 30)), Rnd(.8f, 1.6f), FLinearColor(.42f, .52f, .55f), 0, false);
}

void AZvAFx::Leaves(const FVector& P, const FVector& Vel, const FLinearColor& Col, int32 Count)
{
	for (int32 i = 0; i < Count; ++i)
	{
		Chunk(P + FMath::VRand() * 150, Vel * Rnd(.3f, 1.2f) + FMath::VRand() * 260, FVector(Rnd(12, 34), Rnd(10, 26), 4), Rnd(1.4f, 3.2f), Col * Rnd(.7f, 1.5f), 0, false);
		if (Parts.Num()) { Parts.Last().Drag = 2.4f; Parts.Last().Grav = -260; }
	}
}

void AZvAFx::Dust(const FVector& P, double Size, const FLinearColor& Col)
{
	for (int32 i = 0; i < 2; ++i)
		Puff(P + FMath::VRand() * Size * .5, FVector(Rnd(-350, 350), Rnd(-350, 350), Rnd(-50, 260)), Size * .4, Size * Rnd(.75f, 1.2f), Rnd(1.1f, 2.4f), Col * .85f, Col * .65f, 0, .22f, 1.6f, 20);
}

void AZvAFx::SmokePuff(const FVector& P, const FLinearColor& Col, double Size)
{
	Puff(P, FVector(140, 60, Rnd(260, 420)), Size * .4, Size, Rnd(2.5f, 4.f), Col, Col * .8f, 0, .3f, .25f, 0);
}

void AZvAFx::Exhaust(const FVector& P, const FVector& Dir, const FVector& Was)
{
	Streak(P - Dir * 420, P, 46, FLinearColor(1.f, .62f, .25f), 22);
	const int32 N = FMath::Clamp((int32)(FVector::Dist(P, Was) / 450), 1, 4);
	for (int32 i = 0; i < N; ++i) Puff(FMath::Lerp(Was, P, (i + Rnd(0, 1)) / N) - Dir * 350, FMath::VRand() * 90, 45, Rnd(120, 190), Rnd(1.1f, 1.9f), Smoke * 2.4f, Smoke * 1.8f, 0, .5f, 1.2f, 25);
}

void AZvAFx::Muzzle(const FVector& P, const FVector& Dir, EZvAWeapon W)
{
	const float S = W == EZvAWeapon::Gun105 ? 210 : W == EZvAWeapon::Gun40 ? 95 : ZvARunsHot(W) ? 42 : 60;
	for (int32 i = 0; i < 3; ++i) Puff(P + Dir * S * (.5 + i * .9), Dir * S * 5, S * (1 - i * .22f), S * (1.3f - i * .3f), .09f, Hot, Flame, 14, 1, 0, 0);
	if (!ZvARunsHot(W)) for (int32 i = 0; i < 5; ++i) Puff(P + Dir * S * 2, Dir * Rnd(500, 1900) + FMath::VRand() * 150, S * .5f, S * 1.5f, Rnd(.6f, 1.3f), Smoke * 2, Smoke * 1.5f, 0, .5f, 2.5f, 60);
	Flash(P, S * .06f, S * 12);
}

void AZvAFx::Streak(const FVector& A, const FVector& B, float Width, const FLinearColor& Col, float Glow, float Life)
{
	Lines.Add({A, B, Width, Glow, Life, Col});
}

void AZvAFx::AddFlare(const FVector& From, const FVector& At)
{
	if (Flares.Num() >= MaxFlares) Flares.RemoveAt(0);
	Flares.Add({From, From, At + FVector(0, 0, 125 * M)});
}

void AZvAFx::TickFlares(float Dt)
{
	for (int32 i = Flares.Num() - 1; i >= 0; --i)
	{
		FFlare& F = Flares[i];
		const bool bWas = F.IsLit();
		F.Age += Dt;
		if (F.Age < FallFor) { const double U = F.Age / FallFor; F.P = FMath::Lerp(F.From, F.Top, U) + FVector(0, 0, 25 * M * 4 * U * (1 - U) * .4); continue; }
		if (!F.IsLit()) { Flares.RemoveAt(i); continue; }
		if (!bWas) { AZvAGameMode* G = AZvAGameMode::Get(this); G->Sound(G->Audio->Has(TEXT("flare_pop")) ? TEXT("flare_pop") : TEXT("ignite"), .6f, 1.f, .3f); }
		F.P += (AZvAGameMode::Get(this)->Weather.Air() * .5 + FVector(0, 0, -165)) * Dt; // the wind takes it while it sinks
		// The lamp itself, and the canopy it hangs from, lit from below
		Streak(F.P - FVector(0, 0, 70), F.P + FVector(0, 0, 70), 150, FLinearColor(1.f, .93f, .78f), 60);
		Streak(F.P + FVector(-190, 0, 640), F.P + FVector(190, 0, 640), 330, FLinearColor(.8f, .76f, .66f), 1.2f);
		if ((F.Next -= Dt) <= 0) { F.Next = .22f; Puff(F.P + FVector(0, 0, 260), FVector(Rnd(-40, 40), Rnd(-40, 40), 130), 90, Rnd(260, 380), Rnd(4.f, 6.f), FLinearColor(.5f, .48f, .44f), FLinearColor(.3f, .3f, .3f), 0, .3f, .4f, 12); }
	}
	for (int32 i = 0; i < FlareLights.Num(); ++i)
	{
		const bool bOn = Flares.IsValidIndex(i) && Flares[i].IsLit();
		FlareLights[i]->SetVisibility(bOn);
		if (!bOn) continue;
		const FFlare& F = Flares[i];
		const float T = F.Age - FallFor, Beat = .93f + .07f * FMath::PerlinNoise1D(Clock * 9 + i * 31.7);
		FlareLights[i]->SetWorldLocation(F.P);
		FlareLights[i]->SetIntensity(FlarePower * Beat * FMath::Min3(T / .5f, (FlareFor - T) / 4.f, 1.f));
	}
}

void AZvAFx::AddFire(const FVector& P, float Size, float Seconds, int32 B, int32 I)
{
	// Two fires in the same place are one bigger fire.
	for (FFireSpot& F : Fires) if (FVector::Dist(F.P, P) < 260) { F.Left = FMath::Max(F.Left, Seconds); F.Total = FMath::Max(F.Total, F.Left); F.Size = FMath::Min(1.8f, F.Size + Size * .25f); return; }
	if (Fires.Num() >= 34) Fires.RemoveAt(0);
	Fires.Add({P, Size, Seconds, Seconds, 0, .5f, Rnd(0, 100), B, I});
}

void AZvAFx::AddSmolder(const FVector& P, float Size, float Seconds)
{
	for (FSmolder& S : Smolders) if (FVector::Dist(S.P, P) < 400) { S.Left = FMath::Max(S.Left, Seconds); return; }
	if (Smolders.Num() >= 26) Smolders.RemoveAt(0);
	Smolders.Add({P, Size, Seconds, Seconds, 0, Rnd(0, 100)});
}

void AZvAFx::Haze(const FVector& P, const FVector& V, float S0, float S1, float Life, float Strength)
{
	if (Hazes.Num() < 14) Hazes.Add({P, V, S0, S1, 0, Life, Strength});
}

void AZvAFx::Rumble(const FVector& P, float Size, const FLinearColor& Col)
{
	const int32 N = FMath::Clamp(FMath::RoundToInt32(Size / 42), 8, 20);
	for (int32 i = 0; i < N; ++i)
	{
		const double A = 2 * UE_DOUBLE_PI * (i + Rnd(-.4f, .4f)) / N;
		const FVector D(FMath::Cos(A), FMath::Sin(A), Rnd(.04f, .3f));
		Puff(P + D * Size * .5, D * Rnd(1.6f, 3.2f) * Size, Size * .2f, Size * Rnd(.38f, .62f), Rnd(1.6f, 3.2f), Col, Col * .8f, 0, .24f, 1.9f, 25);
		if (Parts.Num()) { Last().Swirl = Size * .5f; Last().Turn = (float)A * 2; Last().Under = Col * .4f; }
	}
}

void AZvAFx::Flames(const FVector& P, float Size, int32 Count, float Seed)
{
	const FVector Blow = AZvAGameMode::Get(this)->Weather.Air();
	const FQuat Bend = FQuat::FindBetweenNormals(FVector::UpVector, (FVector(0, 0, 1100) + Blow).GetSafeNormal()); // wind lays the flames over
	for (int32 k = 0; k < Count; ++k)
	{
		// Each tongue keeps its place but licks up and dies back on its own beat.
		const double S = Seed + k * 12.9898, A = S * 7.13, R = FMath::Frac(FMath::Sin(S) * 43758.5) * 150 * Size;
		const double Beat = FMath::Frac(Clock * (1.1 + .5 * FMath::Frac(S * .37)) + S), Up = FMath::Sin(Beat * UE_DOUBLE_PI);
		const double H = Size * (190 + 300 * FMath::Frac(S * .731)) * (.35 + .65 * Up) * (1.15 - R / (300 * Size)), Wd = Size * (72 + 60 * FMath::Frac(S * .519)) * (.55 + .45 * Up);
		const FQuat Lean = Bend * FRotator(6 + 9 * FMath::Sin(Clock * 3.1 + S), A * 57 + Clock * 70, 8 * FMath::Sin(Clock * 4.3 + S * 2)).Quaternion();
		FlameInst.Add(FTransform(Lean, P + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, -8), FVector(Wd, Wd, H) / 100), FLinearColor(1, 1, 1), 1, 3.2f + 1.2f * (float)Up);
	}
}

void AZvAFx::Strike()
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FVector Aim = G->Gunship->Aim;
	Bolt.Reset();
	// One in three comes down where the crew can see it, never near people.
	double Far = Rnd(700, 2600) * M;
	static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("ZvAStorm"));
	if (bAll || FMath::FRand() < .34f) for (int32 Try = 0; Try < 12; ++Try)
	{
		FVector P = Aim + FRotator(0, Rnd(0, 360), 0).Vector() * Rnd(45, 150) * M;
		if (FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) > 280 * M || G->Units->NearestFriendly(P) < 50 * M || G->WorldGen->Terrain->WaterAt(P.X, P.Y) > AZvATerrain::NoWater) continue;
		if (G->WorldGen->Buildings.ContainsByPredicate([&](const AZvAWorld::FBuilding& B) { return FVector::Dist2D(B.Centre, P) < 45 * M; })) continue;
		P.Z = G->WorldGen->HeightAt(P.X, P.Y);
		FVector Q = P;
		Bolt.Add(Q);
		for (int32 i = 0; i < 11; ++i) Bolt.Add(Q += FVector(Rnd(-1, 1) * 11 * M, Rnd(-1, 1) * 11 * M, Rnd(24, 38) * M));
		AddFire(P + FVector(0, 0, 20), 1.1f, 14);
		G->Units->Burn(P, 6 * M);
		Far = FVector::Dist(P, G->Gunship->GetActorLocation());
		G->Mission->OnStruck();
		break;
	}
	UE_LOG(LogZvA, Display, TEXT("ZVA_BOLT at %.1f s, %.0f m, %s"), G->Mission->LiveTime, Far / M, Bolt.Num() ? TEXT("in view") : TEXT("far off"));
	if (!G->Audio) return;
	const bool bNear = Far < 900 * M;
	G->Audio->Play(bNear ? TEXT("thunder_near") : TEXT("thunder_far"), bNear ? .9f : .55f, Rnd(.88f, 1.1f), (float)(Far / (340 * M)));
}

void AZvAFx::TickAir(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (!G->Gunship || !G->WorldGen->Terrain) return;
	const FVector Air = G->Weather.Air();
	const double Speed = Air.Size2D();
	auto Spot = [&](double R) { FVector P = G->Gunship->Aim + FVector(Rnd(-1, 1), Rnd(-1, 1), 0) * R; P.Z = G->WorldGen->HeightAt(P.X, P.Y); return P; };
	if (Speed > 4.5 * M && G->Weather.Mud < .3f && (NextGrit -= Dt) <= 0)
	{
		NextGrit = (float)FMath::Clamp(900 / Speed * .25, .09, .5);
		const FVector P = Spot(75 * M);
		if (G->WorldGen->Terrain->WaterAt(P.X, P.Y) <= AZvATerrain::NoWater)
		{
			Puff(P + FVector(0, 0, 40), Air * .45 + FVector(0, 0, 30), 12, Rnd(50, 105), Rnd(1.6f, 2.6f), Dirt * .8f, Dirt * .7f, 0, .22f, 0, 0);
			if (Parts.Num()) { Last().Shape = FVector(1.9, .8, .45); Last().Q = FRotator(0, G->Weather.Now.Yaw, 0).Quaternion(); Last().Spin = FVector::ZeroVector; }
		}
	}
	const FZvAWeather& Sky = G->Weather;
	if (Sky.Now.Rain > .1f && (NextDrop -= Dt) <= 0)
	{
		NextDrop = .05f / Sky.Now.Rain;
		const FVector P = Spot(45 * M);
		const double Wet = G->WorldGen->Terrain->WaterAt(P.X, P.Y);
		Puff(FVector(P.X, P.Y, FMath::Max(P.Z, Wet) + 15), FVector(0, 0, 90), 8, Rnd(26, 44), .28f, FLinearColor(.5f, .55f, .6f), FLinearColor(.32f, .36f, .4f), 0, 0, 2, -300);
	}
	if (Sky.Bolts > BoltsSeen) Strike();
	BoltsSeen = Sky.Bolts;
	if (const float Lit = Sky.Flash(); Lit > .12f) for (int32 i = 1; i < Bolt.Num(); ++i)
	{
		const FVector D = Bolt[i] - Bolt[i - 1];
		FlameInst.Add(FTransform(FRotationMatrix::MakeFromZ(D).ToQuat(), Bolt[i - 1], FVector(.9 * Lit, .9 * Lit, D.Size() / 100)), FLinearColor(1, 1, 1), 1, 9 * Lit, 1);
	}
	if (const float Warm = G->Weather.Now.Heat; Warm > .45f && (NextShimmer -= Dt) <= 0)
	{
		NextShimmer = .45f;
		Haze(Spot(55 * M) + FVector(0, 0, 250), Air * .3 + FVector(0, 0, 130), 350, 900, 2.6f, .55f * Warm);
	}
}

void AZvAFx::Tick(float Dt)
{
	Super::Tick(Dt);
	FZvATimer Timer(TEXT("fx tick"));
	Clock += Dt;
	Chunks.Begin();
	AZvAGameMode* Game = AZvAGameMode::Get(this);
	FlameInst.Begin();
	HazeInst.Begin();
	const FVector Air = Game->Weather.Air();
	TickAir(Dt);
	TickFlares(Dt);
	for (int32 i = Fires.Num() - 1; i >= 0; --i)
	{
		FFireSpot& F = Fires[i];
		F.Left -= Dt * (1 + 2 * Game->Weather.Now.Rain); // rain puts them out sooner
		if (F.B >= 0 && !Game->WorldGen->IsStanding(F.B, F.I)) { F.B = -1; F.P.Z = Game->WorldGen->HeightAt(F.P.X, F.P.Y) + 20; } // the floor it was on has gone
		const float Env = FMath::Min3(1.f, (F.Total - F.Left) * 1.2f + .25f, F.Left / 4), Sz = F.Size * FMath::Max(Env, .05f);
		Flames(F.P, Sz, 5 + FMath::RoundToInt32(F.Size * 5), F.Seed);
		HazeInst.Add(FTransform(FQuat::Identity, F.P + FVector(0, 0, 430 * Sz), FVector(2.5, 2.5, 5.2) * Sz), FLinearColor::White, .8f * Env, 0);
		if ((F.Next -= Dt) <= 0)
		{
			F.Next = .21f;
			const FVector O = F.P + FVector(Rnd(-90, 90), Rnd(-90, 90), 390) * Sz;
			Puff(O, FVector(0, 0, Rnd(380, 560)), 32 * Sz, Rnd(120, 215) * Sz, Rnd(2.6f, 4.4f), Soot, Smoke, 0, .5f, .22f, 0);
			if (Parts.Num()) { Last().Under = Flame; Last().UnderGlow = 1.3f; Last().Swirl = 170 * Sz; Last().Turn = (float)Clock * 2.4f + F.Seed; }
			if (FMath::FRand() < .5f) { Chunk(F.P + FVector(Rnd(-80, 80), Rnd(-80, 80), 120) * Sz, FVector(0, 0, Rnd(250, 600)) + FMath::VRand() * 120, FVector(Rnd(5, 9)), Rnd(.8f, 1.8f), Flame, 7, false); if (Parts.Num()) { Last().Grav = 60; Last().Drag = .6f; } }
		}
		if ((F.Bite -= Dt) <= 0)
		{
			F.Bite = .5f;
			Game->WorldGen->Burn(F.P, 230 * F.Size, 5);
			Game->Units->Burn(F.P, 210 * F.Size);
		}
		if (F.Left > 0) continue;
		const FFireSpot Out = F;
		Fires.RemoveAtSwap(i);
		AddSmolder(Out.P, Out.Size * .8f, Rnd(30, 55));
	}
	if (Fires.Num() && Game->Audio)
	{
		// Louder when the gunner is looking at the blaze, and when there is more of it.
		float Near = 0;
		for (const FFireSpot& F : Fires) Near += F.Size * FMath::Min(1.f, F.Left / 3) / (1 + FMath::Square(FVector::Dist2D(F.P, Game->Gunship->Aim) / 5000));
		Game->Audio->KeepLoop(TEXT("fire"), FMath::Clamp(.13f * FMath::Sqrt(Near), .01f, .4f), .4f);
	}
	for (int32 i = Smolders.Num() - 1; i >= 0; --i)
	{
		FSmolder& S = Smolders[i];
		S.Left -= Dt;
		const float Env = FMath::Clamp(S.Left / S.Total * 1.6f, .2f, 1.f);
		if ((S.Next -= Dt) <= 0)
		{
			// Emitting round a slow circle makes the thread of smoke twist as it rises.
			S.Next = .34f;
			const float T = (float)Clock * 1.5f + S.Seed;
			Puff(S.P + FVector(FMath::Cos(T), FMath::Sin(T), 0) * 45 * S.Size + FVector(0, 0, 20), FVector(0, 0, Rnd(190, 260)), 20 * S.Size, Rnd(85, 150) * S.Size * (.6f + .4f * Env), Rnd(3.6f, 5.4f), FLinearColor(.12f, .115f, .11f), FLinearColor(.27f, .26f, .25f), 0, .36f, .12f, 0);
			if (Parts.Num()) { Last().Swirl = 130 * S.Size; Last().Turn = T; Last().Under = Ember * .5f; Last().UnderGlow = .8f * Env; }
		}
		for (int32 k = 0; k < 4; ++k) // embers breathing in the ash
		{
			const double A = S.Seed + k * 1.9, R = (40 + 45 * k) * S.Size;
			const float Pulse = .5f + .5f * FMath::Sin((float)Clock * 2.1f + k * 1.7f + S.Seed);
			const FVector E = S.P + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0);
			Chunks.Add(FTransform(FRotator(20, A * 57, 15), FVector(E.X, E.Y, Game->WorldGen->HeightAt(E.X, E.Y) + 5), FVector(.26, .18, .12) * S.Size), Ember, .9f * Env, (1 + 3 * Pulse) * Env);
		}
		if (S.Left <= 0) Smolders.RemoveAtSwap(i);
	}
	for (int32 i = Hazes.Num() - 1; i >= 0; --i)
	{
		FHaze& Hz = Hazes[i];
		if ((Hz.Age += Dt) >= Hz.Life) { Hazes.RemoveAtSwap(i); continue; }
		Hz.P += Hz.V * Dt;
		const float T = Hz.Age / Hz.Life, S = FMath::Lerp(Hz.S0, Hz.S1, FMath::Sqrt(T)) / 100;
		HazeInst.Add(FTransform(FQuat::Identity, Hz.P, FVector(S, S, S * 1.3f)), FLinearColor::White, Hz.Strength * (1 - T), 0);
	}

	Puffs.Begin();
	Shown.Reset();
	FVector Eye = FVector::ZeroVector, Ahead = FVector::ForwardVector;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager) { Eye = PC->PlayerCameraManager->GetCameraLocation(); Ahead = PC->PlayerCameraManager->GetCameraRotation().Vector(); }
	TArray<FVector> Trails, Drips, Stains;
	AZvAWorld* World = Game->WorldGen;
	for (int32 i = Parts.Num() - 1; i >= 0; --i)
	{
		FPart& X = Parts[i];
		if ((X.Age += Dt) >= X.Life) { Parts.RemoveAtSwap(i, EAllowShrinking::No); continue; }
		X.V.Z += X.Grav * (X.Grav < -500 ? FZvAFun::Now().Gravity() : 1.f) * Dt;
		X.V *= FMath::Exp(-X.Drag * Dt);
		// Smoke and dust go with the wind once they have slowed down. Light scraps are carried a little.
		if (!X.bCube && X.Grav > -100) (X.bRing ? X.Hub : X.P) += Air * (.75 * FMath::Min(X.Age / 1.3f, 1.f) * Dt);
		else if (X.bCube && !X.bLanded && X.Mass < 1.5f) X.V += Air * (.3 * Dt);
		if (X.Mass > 0 && !X.bLanded && X.Age > .04f) World->Collide(X.P, X.V, Dt, X.Mass, X.Shape * 100, X.Q, (EZvAMat)X.Mat);
		if (X.bLimb && !X.bLanded && X.Age > .04f)
		{
			FCollisionObjectQueryParams Solid(ECC_WorldStatic);
			Solid.AddObjectTypesToQuery(ECC_Vehicle);
			Solid.AddObjectTypesToQuery(ZvARubbleChannel);
			const double Half = X.Shape.GetMin() * 50;
			FHitResult Hit;
			// The ground is left to the check below, which every drawn piece shares.
			if (GetWorld()->LineTraceSingleByObjectType(Hit, X.P, X.P + X.V * Dt + X.V.GetSafeNormal() * Half, Solid) && !Hit.bStartPenetrating && Hit.ImpactPoint.Z > World->HeightAt(Hit.ImpactPoint.X, Hit.ImpactPoint.Y) + 12)
			{
				++LimbHits;
				if (Hit.GetComponent() && Hit.GetComponent()->GetCollisionObjectType() == ECC_Vehicle) ++LimbCars;
				X.P = Hit.ImpactPoint + Hit.ImpactNormal * (Half + 1);
				X.V = (X.V - Hit.ImpactNormal * (X.V | Hit.ImpactNormal) * 1.25) * .6;
				X.Spin *= .6;
				if (Hit.ImpactNormal.Z > .7 && X.V.SizeSquared() < 220 * 220) { X.bLanded = true; X.V = FVector::ZeroVector; X.Spin = FVector::ZeroVector; X.Grav = 0; }
			}
		}
		if (X.bRing)
		{
			const float A = X.Age / X.Life, Ease = 1 - FMath::Square(1 - A), Rad = FMath::Lerp(250.f, 1150.f, Ease), Tube = Rad * .34f, Ph = X.Swirl - 9 * Ease;
			const double Out = Rad + FMath::Cos(Ph) * Tube;
			X.P = X.Hub + FVector(FMath::Cos(X.Turn + Ease * .7) * Out, FMath::Sin(X.Turn + Ease * .7) * Out, FMath::Sin(Ph) * Tube + 1500 * Ease);
		}
		else if (X.Swirl > 0)
		{
			const float A = X.Turn + X.Age * 2.3f;
			X.P += FVector(FMath::Cos(A), FMath::Sin(A), 0) * X.Swirl * Dt;
		}
		X.P += X.V * Dt;
		if (X.bCube && X.V.Z < 0)
		{
			const double Z = World->HeightAt(X.P.X, X.P.Y) + X.Shape.GetMin() * 50 + 1;
			if (X.P.Z < Z && !X.bLanded && X.Mass > 1.5f && X.V.Z < -250 && Game->Audio)
			{
				const bool bMetal = (EZvAMat)X.Mat == EZvAMat::Metal;
				Game->Audio->PlaySparse(bMetal ? TEXT("debris_metal") : TEXT("debris_stone"), bMetal ? .22f : .3f, FMath::Clamp(.1f + X.Mass * .004f, .12f, .3f), Rnd(.85f, 1.2f), .3f);
			}
			if (X.P.Z < Z) { X.P.Z = Z; X.V *= FVector(.45, .45, -.28); X.Spin *= .4; X.Trail = 0; X.bLanded = true;
				if (X.bStain) { X.bStain = false; if (Rnd(0, 1) < .3f) Stains.Add(X.P); if (X.S0 < .9f) X.Age = X.Life; } }
		}
		X.Q = FQuat::MakeFromRotationVector(X.Spin * Dt) * X.Q;
		if (X.bLanded) X.Q = FQuat::Slerp(X.Q, ZvALieFlat(X.Q, X.Shape, World->Terrain->NormalAt(X.P.X, X.P.Y)), 1 - FMath::Exp(-9 * Dt));
		const float T = X.Age / X.Life;
		// Solid bits shrink away at the end. Smoke swells and thins out; only what falls back down, like spray, shrinks as well.
		const float Grow = 1 - FMath::Pow(1 - FMath::Min(T * 1.6f, 1.f), 3.f);
		const float Fade = T > .55f ? FMath::Pow(1 - (T - .55f) / .45f, .7f) : 1.f;
		const bool bFalls = X.Grav < -100;
		const float S = FMath::Lerp(X.S0, X.S1, Grow) * (bFalls ? Fade : 1 + .3f * T);
		const float Glow = X.G0 * FMath::Square(1 - T), Heat = FMath::Lerp(X.H0, X.H1, FMath::Sqrt(T));
		if (X.bCube)
		{
			Chunks.Add(FTransform(X.Q, X.P, X.Shape * Fade), X.C0, Heat, Glow);
			if (X.Trail && FMath::FRand() < Dt * (X.Trail == 2 ? 14 : 26)) (X.Trail == 2 ? Drips : Trails).Add(X.P);
		}
		else
		{
			const float Thick = FMath::Clamp(.88f + Glow * .25f, .88f, 1.f) * (bFalls ? 1.25f : FMath::Min(1.f, .35f + T * 8 + Glow) * (1 - FMath::SmoothStep(.35f, 1.f, T)));
			const float Seen = 2 * FMath::RoundToFloat(31 * FMath::Clamp(Thick, 0.f, 1.f));
			if (Seen > 0) Shown.Add({(X.P - Eye) | Ahead, FTransform(X.Q, X.P, X.Shape * S / 100.0), FMath::Lerp(X.C0, X.C1, T), Seen + FMath::Min(Heat, 1.f), Glow, Pack(X.UnderGlow > 0 ? X.Under * X.UnderGlow * .35f * FMath::Square(1 - T) : FMath::Lerp(X.Under, X.C1 * .6f, T), X.UnderGlow > 0)});
		}
	}
	for (const FVector& P : Trails) Puff(P, FVector(0, 0, 60), 35, 85, .8f, Smoke, Smoke * 1.4f, 0, .4f, 1, 0);
	for (const FVector& P : Drips) Puff(P, FVector(0, 0, -40), 4, 8, .35f, Blood, Blood, 0, .45f, 1, -500);
	for (const FVector& P : Stains) AZvAGameMode::Get(this)->WorldGen->Terrain->Decal(P, Rnd(14, 42), Blood * Rnd(.35f, .7f), .3f);

	for (int32 i = Lines.Num() - 1; i >= 0; --i)
	{
		Chunks.Add(ZvAStreak(Lines[i].A, Lines[i].B, Lines[i].Width), Lines[i].Col, 1, Lines[i].Glow);
		if ((Lines[i].Life -= Dt) <= 0) Lines.RemoveAtSwap(i, EAllowShrinking::No);
	}
	for (const auto& B : Game->Units->Burning) Flames(B.Key, B.Value, 4, B.Value * 31 + (float)B.Key.X * .0001f);
	if (Game->Street) for (const FVector4& B : Game->Street->Glows) Flames(FVector(B.X, B.Y, B.Z), .8f, 4, (float)B.W);
	Shown.Sort([](const FShown& A, const FShown& B) { return A.Off > B.Off; });
	for (int32 i = FMath::Max(0, Shown.Num() - 1700); i < Shown.Num(); ++i) { const FShown& X = Shown[i]; Puffs.Add(X.T, X.Col, X.Heat, X.Glow, X.Pack); } // too many: leave out the farthest
	Puffs.Flush();
	FlameInst.Flush();
	HazeInst.Flush();
	Chunks.Flush();

	RingInst.Begin();
	DomeInst.Begin();
	for (int32 i = Rings.Num() - 1; i >= 0; --i)
	{
		FRing& R = Rings[i];
		R.Age += Dt;
		const double Rad = R.Age * R.Speed, T = Rad / R.Max;
		if (T >= 1) { Rings.RemoveAtSwap(i); continue; }
		const float A = R.Alpha * FMath::Pow(1 - T, 1.3);
		if (R.bDome) DomeInst.Add(FTransform(FQuat::Identity, R.P, FVector(Rad / 100)), R.Col, A, 0);
		else RingInst.Add(FTransform(FQuat::Identity, R.P, FVector(Rad / 100, Rad / 100, FMath::Min(Rad / 100, 14.0))), R.Col, A, 0);
	}
	RingInst.Flush();
	DomeInst.Flush();

	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		if (LightAge[i] > 1) continue;
		LightAge[i] += Dt * 2.4f;
		Lights[i]->SetIntensity(LightPeak[i] * FMath::Square(FMath::Max(0.f, 1 - LightAge[i])));
		if (LightAge[i] > 1) Lights[i]->SetVisibility(false);
	}
}
