#include "ZvAGunship.h"
#include "ZvAOptions.h"
#include "ZvAAudio.h"
#include "ZvACombat.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAMission.h"
#include "ZvASettings.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Materials/MaterialParameterCollection.h"

static constexpr double OrbitR = 400 * M, OrbitAlt = 350 * M, OrbitSeconds = 105, AimLimit = 300 * M;

AZvAGunship::AZvAGunship()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Hull = CreateDefaultSubobject<USceneComponent>(TEXT("Hull"));
	Hull->SetupAttachment(RootComponent);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->bUsePawnControlRotation = false;
}

void AZvAGunship::Setup()
{
	Mpc = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Materials/MPC_Sensor.MPC_Sensor"));
	SetAircraft(false, true);
	Rearm();
	Fly(0);
	SetSensor(EZvASensor::Day);
	FParse::Value(FCommandLine::Get(), TEXT("ZvALookYaw="), Look.X); // for test pictures of the outside view
	bReady = true;
}

void AZvAGunship::SetAircraft(bool bInGhost, bool bStandard)
{
	const FZvAHangar Plain, &H = bStandard ? Plain : FZvAHangar::Get();
	Rate = H.FireRate();
	Heating = H.Heating();
	Spread = H.Spread();
	TopZoom = H.Zoom();
	const TArray<EZvAWeapon> Was = Load;
	Rig = H.Rig[bInGhost];
	Load = Rig.Carried(bInGhost);
	for (int32 i = 0; i < (int32)EZvAWeapon::Count; ++i) Full[i] = Load.Contains((EZvAWeapon)i) ? Rig.Rounds[i] : 0;
	if (bGhost == bInGhost && Load == Was && HullParts.Num()) return;
	bGhost = bInGhost;
	Weapon = Load[0];
	for (UStaticMeshComponent* C : HullParts) if (C) C->DestroyComponent();
	HullParts.Reset();
	Props.Reset();
	BuildHull();
	Hull->SetVisibility(bExternal, true);
}

void AZvAGunship::Rearm()
{
	for (int32 i = 0; i < (int32)EZvAWeapon::Count; ++i) { Ammo[i] = Full[i]; Cooldown[i] = 0; }
	Heat = 0;
	bJammedHot = false;
	for (int32& T : AmmoType) T = 0;
}

/** Built from the three-view drawing: 29.8 m long, 40.4 m span, guns on the left. */
void AZvAGunship::BuildHull()
{
	UMaterialInterface* Mat = ZvAMaterial(TEXT("M_Vert"));
	auto AddPart = [&](UStaticMesh* Mesh, const FVector& At) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(Hull);
		C->SetStaticMesh(Mesh);
		C->SetRelativeLocation(At);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->RegisterComponent();
		HullParts.Add(C);
		return C;
	};
	const UZvASettings* Art = GetDefault<UZvASettings>();
	if (UStaticMesh* Custom = (bGhost ? Art->Ghostrider : Art->Gunship).LoadSynchronous()) { AddPart(Custom, FVector::ZeroVector); return; }

	// The Ghostrider is one flat, darker grey.
	const FLinearColor Grey = bGhost ? FLinearColor(.215f, .225f, .245f) : FLinearColor(.36f, .38f, .42f), Dark(.13f, .135f, .15f), Mid = bGhost ? FLinearColor(.18f, .19f, .21f) : FLinearColor(.30f, .32f, .355f), Glass(.05f, .07f, .10f), Steel(.09f, .09f, .10f);
	FZvASoup S;
	S.Loft({{1500, 0, -62, 14, 14}, {1465, 0, -60, 55, 52}, {1395, 0, -52, 92, 84}, {1330, 0, -44, 112, 104}}, 12, Dark);
	S.Loft({{1330, 0, -44, 112, 104}, {1270, 0, -22, 145, 140}, {1190, 0, 6, 180, 188}, {1090, 0, 0, 212, 214}, {-330, 0, 0, 214, 214}, {-620, 0, 22, 204, 192},
		{-980, 0, 80, 150, 128}, {-1290, 0, 118, 88, 74}, {-1500, 0, 146, 26, 24}}, 12, Grey);
	for (int32 i = -2; i <= 2; ++i) S.Box(FVector(1232 - FMath::Abs(i) * 16, i * 52, 142), FVector(26, 23, 22), Glass, FRotator(38, i * 14, 0));
	for (int32 s = -1; s <= 1; s += 2)
	{
		const double Y = s;
		S.Box(FVector(1150, Y * 160, 138), FVector(38, 10, 26), Glass, FRotator(0, 0, Y * -36));
		S.Box(FVector(1215, Y * 142, 62), FVector(20, 10, 22), Glass, FRotator(0, Y * -20, 0));
		// Wing: constant centre section, tapered outer panel
		auto Wing = [&](double X0, double X1, double X2, double X3, double Y0, double Y1, double Z0, double T0, double Z1, double T1, const FLinearColor& C)
		{
			const FVector P[8] = {{X0, Y * Y0, Z0}, {X1, Y * Y0, Z0 + T0 * .35}, {X3, Y * Y1, Z1 + T1 * .35}, {X2, Y * Y1, Z1},
				{X0 - 30, Y * Y0, Z0 + T0}, {X1, Y * Y0, Z0 + T0 * .5}, {X3, Y * Y1, Z1 + T1 * .5}, {X2 - 20, Y * Y1, Z1 + T1}};
			S.Hex(P, C);
		};
		Wing(250, -240, 250, -240, 0, 700, 196, 58, 200, 54, Grey);
		Wing(250, -240, 205, -60, 700, 2020, 200, 54, 226, 18, Grey);
		Wing(-90, -245, -10, -70, 760, 1980, 205, 12, 226, 8, Mid);
		S.Box(FVector(70, Y * 2028, 236), FVector(125, 10, 9), Dark);
		// Engines, tanks, outboard pylons
		for (double E : {500.0, 1010.0})
		{
			S.Loft({{-60, Y * E, 200, 30, 22}, {60, Y * E, 178, 58, 58}, {330, Y * E, 172, 60, 66}, {440, Y * E, 176, 46, 48}}, 8, Mid);
			S.Box(FVector(385, Y * E, 118), FVector(52, 28, 20), Dark);
			S.Frustum(FVector(440, Y * E, 176), FVector(515, Y * E, 176), 40, 8, 8, Dark);
		}
		S.Loft({{440, Y * 755, 92, 8, 8}, {330, Y * 755, 92, 46, 46}, {40, Y * 755, 92, 54, 54}, {-190, Y * 755, 92, 34, 34}, {-300, Y * 755, 92, 5, 5}}, 8, Mid);
		S.Box(FVector(60, Y * 755, 165), FVector(80, 8, 38), Mid);
		if (bGhost)
		{
			// Outboard pylons: Hellfires on the left wing, small bombs on the right
			S.Box(FVector(90, Y * 1350, 172), FVector(85, 8, 36), Mid);
			S.Box(FVector(90, Y * 1350, 132), FVector(95, 34, 8), Dark);
			if (Full[(int32)(s < 0 ? EZvAWeapon::Hellfire : EZvAWeapon::SmallBomb)]) for (int32 a = -1; a <= 1; a += 2) for (int32 b = 0; b < 2; ++b)
			{
				const FVector At(90, Y * 1350 + a * 26, 108 - b * 34);
				const double L = s < 0 ? 82 : 92, R = s < 0 ? 9 : 11;
				S.Frustum(At - FVector(L, 0, 0), At + FVector(L * .8, 0, 0), R, R, 6, s < 0 ? FLinearColor(.16f, .17f, .12f) : FLinearColor(.34f, .35f, .37f));
				S.Frustum(At + FVector(L * .8, 0, 0), At + FVector(L, 0, 0), R, R * .3, 6, Dark);
				S.Box(At - FVector(L * .8, 0, 0), FVector(12, 2, 22), Dark); S.Box(At - FVector(L * .8, 0, 0), FVector(12, 22, 2), Dark);
			}
		}
		// Wheel sponsons
		S.Loft({{470, Y * 205, -118, 20, 34}, {330, Y * 222, -128, 62, 74}, {-300, Y * 222, -128, 62, 74}, {-420, Y * 205, -118, 18, 30}}, 8, Mid);
		// Tailplane
		Wing(-1160, -1470, -1290, -1450, 0, 800, 138, 34, 152, 12, Grey);
		S.Box(FVector(-700, Y * 215, 40), FVector(60, 28, 22), Dark);
	}
	{
		const FVector Fin[8] = {{-820, -22, 170}, {-1440, -14, 150}, {-1440, 14, 150}, {-820, 22, 170}, {-1265, -7, 930}, {-1440, -5, 930}, {-1440, 5, 930}, {-1265, 7, 930}};
		S.Hex(Fin, Grey);
		const FVector Fil[8] = {{-420, -4, 205}, {-900, -20, 185}, {-900, 20, 185}, {-420, 4, 205}, {-800, -3, 225}, {-950, -12, 370}, {-950, 12, 370}, {-800, 3, 225}};
		S.Hex(Fil, Grey);
		S.Box(FVector(-1455, 0, 520), FVector(22, 4, 380), Mid);
		S.Box(FVector(-1350, 0, 936), FVector(90, 9, 8), Dark);
	}
	// Left-hand battery: 25 mm forward, 40 mm and 105 mm aft, sensor balls
	auto Gun = [&](double X, double Z, double Len, double Rad, double Mount)
	{
		S.Ico(FVector(X, -196, Z), Mount, 1, Dark);
		S.Frustum(FVector(X, -200, Z), FVector(X, -200 - Len, Z - Len * .22), Rad, Rad * .8, 7, Steel);
		S.Frustum(FVector(X, -200 - Len * .9, Z - Len * .198), FVector(X, -200 - Len * 1.03, Z - Len * .2266), Rad * 1.5, Rad * 1.5, 7, Steel);
	};
	// Each kind has its own barrel: length, thickness, mount.
	auto Fit = [&](int32 Slot, double X, double Z)
	{
		const EZvAWeapon W = Rig.Guns[Slot];
		if (W == EZvAWeapon::Gun25) Gun(X, Z, 130, 13, 50);
		else if (W == EZvAWeapon::Gun30) Gun(X, Z, 190, 10, 56);
		else if (W == EZvAWeapon::Gun40) Gun(X, Z, 230, 8, 48);
		else Gun(X, Z, 235, 17, 66);
	};
	Fit(0, 760, -45);
	if (bGhost)
	{
		// Ten launch tubes in the cargo ramp
		for (int32 i = 0; i < 10; ++i) { const FVector T(-1010 - (i / 5) * 60, -88 + (i % 5) * 44, 10 + (i / 5) * 26); S.Frustum(T, T + FVector(-70, 0, -62), 17, 17, 7, Dark); }
	}
	else Fit(1, -480, -40);
	Fit(Rig.Guns.Num() - 1, -640, -10);
	S.Ico(FVector(1250, -70, -170), 34, 1, Steel);
	S.Ico(FVector(560, -165, -205), 46, 1, Steel);
	S.Box(FVector(560, -165, -165), FVector(80, 44, 30), Mid);
	for (double X : {900.0, 420.0, -150.0}) S.Box(FVector(X, 0, 226), FVector(26, 3, 16), Dark);
	S.Ico(FVector(620, 0, 212), 48, 1, Mid);
	S.Ico(FVector(-560, 0, -178), 34, 1, Steel);
	AddPart(S.Build(this, Mat), FVector::ZeroVector);

	FZvASoup P;
	for (int32 b = 0; b < 6; ++b)
	{
		const FRotator R(0, 0, b * 60);
		P.Box(R.RotateVector(FVector(0, 0, 112)), FVector(4, 15, 92), Dark, FRotator(0, 24, b * 60));
		P.Box(R.RotateVector(FVector(0, 0, 200)), FVector(4.4, 14, 5), FLinearColor(.62f, .52f, .18f), FRotator(0, 24, b * 60));
	}
	UStaticMesh* Prop = P.Build(this, Mat);
	for (double Y : {-1010.0, -500.0, 500.0, 1010.0}) Props.Add(AddPart(Prop, FVector(470, Y, 176)));
}

FVector AZvAGunship::ClampAim(const FVector& P) const
{
	FVector D = P - OrbitGoal;
	D.Z = 0;
	D = D.GetClampedToMaxSize(AimLimit);
	FVector R = OrbitGoal + D;
	R.Z = AZvAGameMode::Get(this)->WorldGen->HeightAt(R.X, R.Y);
	return R;
}

void AZvAGunship::SetOrbit(const FVector& C, bool bSnap)
{
	OrbitGoal = C;
	if (bSnap) OrbitCentre = C;
	Aim = ClampAim(C);
}

FVector AZvAGunship::JoinPoint(FVector& Out, FVector& Fwd) const
{
	Out = FVector(FMath::Cos(Theta), FMath::Sin(Theta), 0);
	Fwd = Out ^ FVector::UpVector;
	return OrbitCentre + Out * (OrbitR - Tuck) + FVector(0, 0, OrbitAlt + Climb);
}

void AZvAGunship::Fly(float Dt)
{
	OrbitCentre = FMath::VInterpConstantTo(OrbitCentre, OrbitGoal, Dt, 55 * M);
	// Theta falls so the left wing always points at the target.
	// On the way in the turn waits; whatever is left of the frame that arrives goes into it.
	const float Spare = FMath::Max(Dt - InLeft, 0.f);
	InLeft = FMath::Max(InLeft - Dt, 0.f);
	Theta -= Spare * 2 * UE_DOUBLE_PI / OrbitSeconds;
	Clock += Dt;
	const FVector Out(FMath::Cos(Theta), FMath::Sin(Theta), 0), Fwd = Out ^ FVector::UpVector;
	FVector P = OrbitCentre + Out * (OrbitR - Tuck) + FVector(0, 0, OrbitAlt + Climb + FMath::Sin(Clock * .35) * 180);
	double Lean = 1;
	if (InLeft > 0)
	{
		// Slows from a fast run in to the speed of the turn, so the join does not show.
		const double U = InLeft / InFor, V = 2 * UE_DOUBLE_PI * (OrbitR - Tuck) / OrbitSeconds * InFor;
		P -= Fwd * (V * U + (InDist - V) * U * U);
		Lean = 1 - FMath::SmoothStep(0.f, 3.5f, InLeft);
	}
	const double Bank = FMath::DegreesToRadians(24 + FMath::Sin(Clock * .5) * 1.6) * Lean;
	SetActorLocationAndRotation(P, FRotationMatrix::MakeFromXZ(Fwd, FVector::UpVector * FMath::Cos(Bank) - Out * FMath::Sin(Bank)).Rotator());
	for (UStaticMeshComponent* C : Props) if (C) C->AddLocalRotation(FRotator(0, 0, FMath::Min(Dt * 1900, 47.f)));
}

FVector AZvAGunship::MuzzlePos(EZvAWeapon W) const
{
	const double Rack = Ammo[(int32)W] % 2 ? 26 : -26;
	if (W == EZvAWeapon::Hellfire) return GetActorTransform().TransformPosition(FVector(170, -1350 + Rack, 80));
	if (W == EZvAWeapon::SmallBomb) return GetActorTransform().TransformPosition(FVector(170, 1350 + Rack, 80));
	if (W == EZvAWeapon::Griffin || W == EZvAWeapon::SmallGlide) return GetActorTransform().TransformPosition(FVector(-1110, Rack * 2, -60));
	const int32 Slot = Rig.Guns.Find(W);
	const FVector L = Slot == 0 ? W == EZvAWeapon::Gun30 ? FVector(760, -395, -88) : FVector(760, -335, -75) : Slot == 1 && !bGhost ? FVector(-480, -435, -92) : FVector(-640, -440, -63);
	return GetActorTransform().TransformPosition(L);
}

float AZvAGunship::CurrentFov() const
{
	if (bExternal) return 62;
	return ZvASpec(Weapon).Fov / Magnification();
}

static const float ZoomSteps_[AZvAGunship::ZoomSteps] = {.6f, 1.f, 1.5f, 2.2f, 3.2f, 4.5f};

float AZvAGunship::Magnification() const { const int32 L = bZoom ? ZoomSteps - 1 : ZoomLevel; return ZoomSteps_[L] * (L == ZoomSteps - 1 ? TopZoom : 1.f); }

float AZvAGunship::Wait(EZvAWeapon W) const { return ZvASpec(W).Interval() / (FZvAFun::Now().FireRate() * Rate); }

void AZvAGunship::ZoomBy(int32 Steps)
{
	const int32 Was = ZoomLevel;
	ZoomLevel = FMath::Clamp(ZoomLevel + Steps, 0, ZoomSteps - 1);
	if (Was != ZoomLevel) AZvAGameMode::Get(this)->Sound(TEXT("click"), .25f, 1.f + ZoomLevel * .08f);
}

void AZvAGunship::CycleAmmo()
{
	int32& T = AmmoType[(int32)Weapon];
	T = (T + 1) % ZvAAmmoCount(Weapon);
	AZvAGameMode::Get(this)->Sound(TEXT("click"), .6f, .7f);
}

void AZvAGunship::Select(EZvAWeapon W)
{
	if (W == Weapon) return;
	if (!(Unlocked & (1 << (int32)W))) { AZvAGameMode::Get(this)->Sound(TEXT("warn"), .25f); return; }
	Weapon = W;
	AZvAGameMode::Get(this)->Sound(TEXT("click"), .6f);
}

void AZvAGunship::SetExternal(bool bOn)
{
	bExternal = bOn;
	Hull->SetVisibility(bOn, true);
}

void AZvAGunship::SetSensor(EZvASensor S)
{
	Sensor = S;
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const bool bTh = S != EZvASensor::Day;
	if (Mpc)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, Mpc, TEXT("Thermal"), bTh ? 1.f : 0.f);
		UKismetMaterialLibrary::SetScalarParameterValue(this, Mpc, TEXT("BlackHot"), S == EZvASensor::BlackHot ? 1.f : 0.f);
	}
	G->WorldGen->SetSensorLook(bTh);
	G->Units->SetThermal(bTh);
}

void AZvAGunship::Shake(float Amount, float Delay)
{
	if (Amount > 0) Kicks.Add({Amount, Delay});
}

bool AZvAGunship::TryFire()
{
	const int32 I = (int32)Weapon;
	if (!bWeaponsFree || Cooldown[I] > 0 || Ammo[I] <= 0 || (Weapon == EZvAWeapon::Gun25 && bJammedHot)) return false;
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FZvAWeaponSpec& S = ZvASpec(Weapon);
	const FVector P = MuzzlePos(Weapon);
	G->Combat->Fire(Weapon, P, Aim, AmmoType[I]);
	--Ammo[I];
	const FZvAFun& Fun = FZvAFun::Now();
	if (Fun.Has(&FZvAFun::bAmmo) && Ammo[I] <= FMath::Max(Full[I] - 2, 0)) Ammo[I] += 2; // down and up by one, because the racks take turns by it
	if (S.Guide != EZvAGuide::None) G->Mission->OnGuidedAway(Weapon);
	// += keeps the true rate when a frame is longer than one shot.
	const float Rest = Wait(Weapon);
	Cooldown[I] += Rest;
	SinceShot = 0;
	if (bExternal && S.Guide == EZvAGuide::None) G->Fx->Muzzle(P, (Aim - P).GetSafeNormal(), Weapon);
	if (Weapon == EZvAWeapon::Gun25)
	{
		if (!Fun.Has(&FZvAFun::bCool)) Heat += .0062f * Heating;
		if (Heat >= 1) { bJammedHot = true; G->Sound(TEXT("warn"), .5f); }
		if (G->Audio->Has(TEXT("gun25_loop"))) G->Audio->KeepLoop(TEXT("gun25_loop"), .6f, .1f, TEXT("gun25_tail"));
		else if (Ammo[I] % 2 == 0) G->Sound(TEXT("gun25"), .5f, FMath::FRandRange(.95f, 1.05f));
		ShakeAmt = FMath::Max(ShakeAmt, .10);
	}
	else if (Weapon == EZvAWeapon::Gun30) { G->Sound(TEXT("gun30"), .7f, FMath::FRandRange(.95f, 1.05f)); ShakeAmt = FMath::Max(ShakeAmt, .26); }
	else if (S.Guide != EZvAGuide::None) { G->Sound(S.bPowered ? TEXT("missile_launch") : TEXT("bomb_release"), .9f, FMath::FRandRange(.95f, 1.05f)); ShakeAmt = FMath::Max(ShakeAmt, .35); }
	else if (Weapon == EZvAWeapon::Gun40) { G->Sound(TEXT("gun40"), .8f, FMath::FRandRange(.95f, 1.05f)); ShakeAmt = FMath::Max(ShakeAmt, .42); }
	else { G->Sound(TEXT("gun105"), 1.2f); G->Sound(TEXT("ready"), .8f, .7f, FMath::Max(Rest - .4f, .1f)); ShakeAmt = 1.5; }
	return true;
}

void AZvAGunship::ReadInput(float Dt)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !bInputOn) return;
	const FZvAOptions& Opt = FZvAOptions::Get();
	// Number keys pick the weapon; the same number again changes its shell or fuze.
	const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six};
	for (int32 i = 0; i < Load.Num(); ++i)
		if (PC->WasInputKeyJustPressed(Keys[i])) { if (Weapon == Load[i]) CycleAmmo(); else Select(Load[i]); }
	if (PC->WasInputKeyJustPressed(Opt.Shell) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right)) CycleAmmo();
	const bool bUp = PC->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder), bDn = PC->WasInputKeyJustPressed(EKeys::Gamepad_LeftShoulder);
	if (bUp || bDn)
		for (int32 k = 1; k < Load.Num(); ++k)
		{
			const EZvAWeapon W = Load[(Load.Find(Weapon) + (bUp ? k : Load.Num() - k)) % Load.Num()];
			if (Unlocked & (1 << (int32)W)) { Select(W); break; }
		}
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Up)) ZoomBy(1);
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Down)) ZoomBy(-1);
	if (PC->WasInputKeyJustPressed(Opt.Sensor) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))
	{
		SetSensor((EZvASensor)(((int32)Sensor + 1) % 3));
		AZvAGameMode::Get(this)->Sound(TEXT("click"), .6f, .8f);
	}
	if (PC->WasInputKeyJustPressed(Opt.Outside) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) SetExternal(!bExternal);
	bZoom = PC->IsInputKeyDown(Opt.Zoom) || PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > .4f;

	float MX = 0, MY = 0;
	PC->GetInputMouseDelta(MX, MY);
	auto Stick = [&](FKey K) { const float V = PC->GetInputAnalogKeyState(K); return FMath::Abs(V) < .16f ? 0.f : V * FMath::Abs(V); };
	const double Sens = Opt.Aim * (!bExternal && Magnification() > 1.01f ? Opt.ZoomAim : 1.f);
	const FVector2D Turn((MX * 1.6 + Stick(EKeys::Gamepad_RightX) * Dt * 75) * Sens, (MY * 1.6 + Stick(EKeys::Gamepad_RightY) * Dt * 75) * Sens * (Opt.bInvert ? -1 : 1));
	if (bExternal)
	{
		Look.X += Turn.X * 1.3;
		Look.Y = FMath::Clamp(Look.Y + Turn.Y * 1.3, -60.0, 35.0);
	}
	else if (!Turn.IsZero())
	{
		// Slew the gimbal, then drop the new line of sight onto the ground.
		const double K = CurrentFov() / 62.0;
		const FVector O = GetActorLocation();
		FRotator R = (Aim - O).Rotation();
		R.Yaw += Turn.X * K;
		R.Pitch = FMath::Clamp(R.Pitch + Turn.Y * K, -88.0, -14.0);
		const FVector D = R.Vector();
		AimAt(O + D * ((O.Z - Aim.Z) / -D.Z));
	}
	// Guns fire while the trigger is held. Missiles and bombs are few, so each one takes its own pull.
	const bool bPulled = PC->IsInputKeyDown(Opt.Fire) || PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > .4f, bNew = bPulled && !bTrigger;
	bTrigger = bPulled;
	if (bPulled && ZvASpec(Weapon).Guide != EZvAGuide::None) { if (bNew && !TryFire()) AZvAGameMode::Get(this)->Sound(TEXT("click"), .5f); }
	else if (bPulled)
	{
		for (int32 n = 0; n < 4 && TryFire(); ++n) {}
		if (Ammo[(int32)Weapon] <= 0 && PC->WasInputKeyJustPressed(Opt.Fire)) AZvAGameMode::Get(this)->Sound(TEXT("click"), .5f);
	}
}

void AZvAGunship::PlaceCamera(float Dt)
{
	for (int32 i = Kicks.Num() - 1; i >= 0; --i)
		if ((Kicks[i].Delay -= Dt) <= 0) { ShakeAmt = FMath::Max(ShakeAmt, (double)Kicks[i].Amount); Kicks.RemoveAtSwap(i); }
	ShakeAmt *= FMath::Exp(-Dt * 3.6);
	const double Jolt = ShakeAmt * FZvAOptions::Get().Shake;
	const FVector O = GetActorLocation();
	const double T = Clock * 23;
	const FVector N(FMath::PerlinNoise1D(T), FMath::PerlinNoise1D(T + 71.3), FMath::PerlinNoise1D(T + 139.7));
	const float Fov = FMath::FInterpTo(Camera->FieldOfView, CurrentFov(), Dt, bExternal ? 20.f : 9.f);
	if (bExternal)
	{
		const FRotator L(Look.Y, GetActorRotation().Yaw + Look.X, 0);
		const FVector P = O - L.Vector() * FMath::Clamp(5200 / Magnification(), 2600.f, 8600.f) + FVector(0, 0, 350);
		Camera->SetWorldLocationAndRotation(P, L + FRotator(N.X, N.Y, N.Z) * Jolt * 1.2);
	}
	else
	{
		FRotator R = (Aim - O).Rotation();
		const double K = Fov / 24.0 * Jolt * 1.5 + Fov * .0009;
		R += FRotator(N.X * K, N.Y * K, N.Z * Jolt * 2.2);
		Camera->SetWorldLocationAndRotation(O + FVector(0, 0, -420), R);
	}
	Camera->SetFieldOfView(Fov);

	const bool bTh = Sensor != EZvASensor::Day;
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = bTh ? FVector4(0, 0, 0, 1) : FVector4(1.08, 1.08, 1.08, 1);
	PP.bOverride_FilmGrainIntensity = true;
	PP.FilmGrainIntensity = bExternal ? 0.f : bTh ? .45f : .12f;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = bExternal ? .3f : .75f;
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = bTh ? .5f : .8f;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = bExternal ? 0.f : FMath::Min(4.f, .4f + (float)Jolt * 3);
	Camera->PostProcessBlendWeight = 1;
}

void AZvAGunship::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bReady) return;
	Fly(Dt);
	SinceShot += Dt;
	// Between -Dt and 0 carries the remainder so rapid fire holds its rate at any frame rate.
	for (float& C : Cooldown) C = C > 0 ? C - Dt : 0.f;
	Heat = FMath::Max(0.f, Heat - Dt * (SinceShot > .15f ? .24f : .03f));
	if (bJammedHot && Heat < .35f) bJammedHot = false;
	ReadInput(Dt);
	PlaceCamera(Dt);
}
