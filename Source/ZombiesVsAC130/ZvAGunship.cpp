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

void AZvAGunship::SetAircraft(bool bInGhost, bool bStandard, EZvAPlane InEra)
{
	const bool bInOld = InEra == EZvAPlane::AC47;
	Eyes = InEra;
	bOwn = bMaxAmmo = bTracker = false;
	bInGhost &= InEra == EZvAPlane::Pick;
	const FZvAHangar Plain, &H = bStandard ? Plain : FZvAHangar::Get();
	Rate = H.FireRate();
	Heating = H.Heating();
	Spread = H.Spread();
	TopZoom = H.Zoom();
	const TArray<EZvAWeapon> Was = Load;
	Rig = H.Rig[bInGhost];
	Load = Rig.Carried(bInGhost);
	if (bInOld)
	{
		Rig = FZvARig::Standard(false);
		Rig.Guns = {EZvAWeapon::Mini};
		Load = {EZvAWeapon::Mini, EZvAWeapon::Flare};
	}
	else if (InEra == EZvAPlane::AC130A)
	{
		// The refit of late 1969: two of each, no miniguns, and no howitzer until 1972
		Rig = FZvARig::Standard(false);
		Rig.Guns = Load = {EZvAWeapon::Gun20, EZvAWeapon::Gun40};
	}
	else if (ZvAHasTube(InEra)) // the E had one 40mm taken out to make room for the 105
	{
		Rig = FZvARig::Standard(false);
		Rig.Guns = Load = {EZvAWeapon::Gun20, EZvAWeapon::Gun40, EZvAWeapon::Gun105};
	}
	for (int32 i = 0; i < (int32)EZvAWeapon::Count; ++i) Full[i] = Load.Contains((EZvAWeapon)i) ? Rig.Rounds[i] : 0;
	if (bGhost == bInGhost && Era == InEra && Load == Was && HullParts.Num()) return;
	bGhost = bInGhost;
	Era = InEra;
	bOld = bInOld;
	Weapon = Load[0];
	for (UStaticMeshComponent* C : HullParts) if (C) C->DestroyComponent();
	HullParts.Reset();
	Props.Reset();
	if (bOld) BuildOldHull(); else BuildHull();
	Hull->SetVisibility(bExternal, true);
}

void AZvAGunship::Arm(const TArray<EZvAWeapon>& W, int32 Times, bool bEndless, EZvAPlane Cameras, bool bTracking)
{
	Load = W;
	Weapon = Load[0];
	Eyes = Cameras;
	bOwn = true;
	bMaxAmmo = bEndless;
	bTracker = bTracking;
	for (int32 i = 0; i < (int32)EZvAWeapon::Count; ++i) Full[i] = Load.Contains((EZvAWeapon)i) ? ZvASpec((EZvAWeapon)i).Ammo * Times : 0;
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
	const bool bCargo = bUnarmed && Era == EZvAPlane::AC130E; // a transport of 1972, in jungle colours
	const bool bFirst = !bCargo && (Era == EZvAPlane::AC130A || Era == EZvAPlane::AC130E); // painted near black
	const int32 Blades = Era == EZvAPlane::AC130A ? 3 : ZvAHasTube(Era) ? 4 : 6;
	const FLinearColor Grey = bCargo ? FLinearColor(.15f, .145f, .085f) : bFirst ? FLinearColor(.085f, .09f, .085f) : bGhost ? FLinearColor(.215f, .225f, .245f) : FLinearColor(.36f, .38f, .42f), Dark(.13f, .135f, .15f), Mid = bCargo ? FLinearColor(.085f, .11f, .055f) : bFirst ? FLinearColor(.065f, .07f, .065f) : bGhost ? FLinearColor(.18f, .19f, .21f) : FLinearColor(.30f, .32f, .355f), Glass(.05f, .07f, .10f), Steel(.09f, .09f, .10f);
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
		if (bUnarmed) return;
		if (W == EZvAWeapon::Gun20) { Gun(X + 40, Z, 110, 11, 44); Gun(X - 130, Z, 110, 11, 44); return; }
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
	for (int32 b = 0; b < Blades; ++b)
	{
		const double Turn = b * 360.0 / Blades;
		const FRotator R(0, 0, Turn);
		P.Box(R.RotateVector(FVector(0, 0, 112)), FVector(4, 15, 92), Dark, FRotator(0, 24, Turn));
		P.Box(R.RotateVector(FVector(0, 0, 200)), FVector(4.4, 14, 5), FLinearColor(.62f, .52f, .18f), FRotator(0, 24, Turn));
	}
	UStaticMesh* Prop = P.Build(this, Mat);
	for (double Y : {-1010.0, -500.0, 500.0, 1010.0}) Props.Add(AddPart(Prop, FVector(470, Y, 176)));
}

void AZvAGunship::MakeTransport(AActor* For, TArray<UStaticMeshComponent*>& Spinning)
{
	TArray<TObjectPtr<UStaticMeshComponent>> Mine = MoveTemp(HullParts), MyProps = MoveTemp(Props);
	HullParts.Reset();
	Props.Reset();
	TGuardValue<bool> Plain(bUnarmed, true), NotGhost(bGhost, false);
	BuildHull();
	for (UStaticMeshComponent* C : HullParts)
	{
		UStaticMeshComponent* To = NewObject<UStaticMeshComponent>(For);
		To->SetMobility(EComponentMobility::Movable);
		To->SetupAttachment(For->GetRootComponent());
		To->SetStaticMesh(C->GetStaticMesh());
		To->SetRelativeLocation(C->GetRelativeLocation());
		To->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		To->RegisterComponent();
		if (Props.Contains(C)) Spinning.Add(To);
		C->DestroyComponent();
	}
	HullParts = MoveTemp(Mine);
	Props = MoveTemp(MyProps);
}

/** AC-47: a twin-engine transport of the 1930s, 19.4 m long with a 29 m span, three miniguns in the left side. */
void AZvAGunship::BuildOldHull()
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
	const FLinearColor Skin(.40f, .41f, .41f), Mid(.31f, .32f, .33f), Dark(.11f, .115f, .12f), Glass(.05f, .07f, .10f), Steel(.07f, .07f, .08f), Rubber(.03f, .03f, .03f);
	FZvASoup S;
	S.Loft({{785, 0, -22, 14, 14}, {755, 0, -20, 48, 46}, {680, 0, -12, 84, 84}, {600, 0, 0, 106, 116}}, 12, Skin);
	S.Loft({{600, 0, 0, 106, 116}, {520, 0, 12, 120, 142}, {400, 0, 12, 125, 146}, {-320, 0, 12, 125, 146}, {-650, 0, 34, 98, 112}, {-950, 0, 66, 50, 62}, {-1150, 0, 92, 12, 20}}, 12, Skin);
	S.Box(FVector(664, 0, 74), FVector(44, 50, 4), Dark, FRotator(-16, 0, 0)); // no glare off the nose
	for (int32 s = -1; s <= 1; s += 2)
	{
		const double Y = s;
		S.Box(FVector(596, Y * 34, 112), FVector(8, 31, 22), Glass, FRotator(-34, Y * 12, 0));
		S.Box(FVector(560, Y * 92, 104), FVector(34, 8, 22), Glass, FRotator(0, Y * -12, Y * -22));
		for (int32 i = 0; i < 6; ++i) S.Box(FVector(330 - i * 105, Y * 122, 46), FVector(20, 6, 17), Glass);
		auto Wing = [&](double X0, double X1, double X2, double X3, double Y0, double Y1, double Z0, double T0, double Z1, double T1, const FLinearColor& C)
		{
			const FVector P[8] = {{X0, Y * Y0, Z0}, {X1, Y * Y0, Z0 + T0 * .35}, {X3, Y * Y1, Z1 + T1 * .35}, {X2, Y * Y1, Z1},
				{X0 - 30, Y * Y0, Z0 + T0}, {X1, Y * Y0, Z0 + T0 * .5}, {X3, Y * Y1, Z1 + T1 * .5}, {X2 - 20, Y * Y1, Z1 + T1}};
			S.Hex(P, C);
		};
		// Low wing: flat between the engines, then swept back at the front only and rising
		Wing(250, -215, 250, -215, 0, 390, -122, 62, -122, 58, Skin);
		Wing(250, -215, 5, -165, 390, 1400, -122, 58, 4, 20, Skin);
		Wing(5, -165, -85, -150, 1400, 1450, 4, 20, 10, 10, Skin);
		Wing(-145, -222, -110, -172, 420, 1360, -98, 10, 6, 7, Mid);
		// Round engines, with the wheels showing underneath
		S.Loft({{-190, Y * 285, -92, 12, 12}, {-20, Y * 285, -84, 52, 50}, {270, Y * 285, -74, 64, 66}, {405, Y * 285, -72, 66, 68}, {425, Y * 285, -72, 52, 54}}, 10, Mid);
		S.Frustum(FVector(424, Y * 285, -72), FVector(428, Y * 285, -72), 50, 46, 10, Dark);
		S.Frustum(FVector(425, Y * 285, -72), FVector(468, Y * 285, -72), 15, 6, 8, Steel);
		S.Frustum(FVector(245, Y * 285 - 14, -142), FVector(245, Y * 285 + 14, -142), 44, 44, 10, Rubber);
		Wing(-905, -1120, -1010, -1105, 0, 405, 78, 24, 88, 9, Skin);
	}
	const FVector Fin[8] = {{-760, -12, 128}, {-1120, -8, 110}, {-1120, 8, 110}, {-760, 12, 128}, {-1040, -5, 430}, {-1150, -4, 410}, {-1150, 4, 410}, {-1040, 5, 430}};
	S.Hex(Fin, Skin);
	S.Box(FVector(-1150, 0, 262), FVector(34, 5, 150), Mid);
	S.Frustum(FVector(-1040, -6, 2), FVector(-1040, 6, 2), 20, 20, 8, Rubber);
	// The cargo door is off, with a gun in it and one in each of the two windows ahead of it
	S.Box(FVector(-395, -112, 8), FVector(92, 16, 84), Dark);
	for (const FVector& At : {FVector(15, -112, 40), FVector(-195, -112, 40), FVector(-395, -112, 6)})
	{
		S.Ico(At, 26, 1, Dark);
		for (int32 b = 0; b < 6; ++b)
		{
			const double A = b * UE_DOUBLE_PI / 3;
			const FVector O(FMath::Cos(A) * 7, 0, FMath::Sin(A) * 7);
			S.Frustum(At + O, At + O + FVector(0, -92, -22), 2.6, 2.6, 4, Steel);
		}
		S.Frustum(At + FVector(0, -58, -14), At + FVector(0, -64, -15.5), 11, 11, 8, Steel);
	}
	AddPart(S.Build(this, Mat), FVector::ZeroVector);

	FZvASoup P;
	for (int32 b = 0; b < 3; ++b)
	{
		const FRotator R(0, 0, b * 120);
		P.Box(R.RotateVector(FVector(0, 0, 92)), FVector(4, 12, 80), Dark, FRotator(0, 24, b * 120));
		P.Box(R.RotateVector(FVector(0, 0, 168)), FVector(4.4, 11, 5), FLinearColor(.62f, .52f, .18f), FRotator(0, 24, b * 120));
	}
	UStaticMesh* Prop = P.Build(this, Mat);
	for (double Y : {-285.0, 285.0}) Props.Add(AddPart(Prop, FVector(448, Y, -72)));
}

FVector AZvAGunship::ClampAim(const FVector& P) const
{
	FVector D = P - OrbitGoal;
	D.Z = 0;
	D = D.GetClampedToMaxSize(Reach());
	FVector R = OrbitGoal + D;
	R.Z = AZvAGameMode::Get(this)->WorldGen->HeightAt(R.X, R.Y);
	return R;
}

void AZvAGunship::SetOrbit(const FVector& C, bool bSnap)
{
	OrbitGoal = C;
	if (bSnap) { OrbitCentre = C; bLow = false; Sunk = 0; FindLow(true); }
	Aim = ClampAim(C);
}

double AZvAGunship::Reach() const { return FMath::Lerp(AimLimit, 185 * M, (double)Sunk); }
double AZvAGunship::TurnR() const { return (OrbitR - Tuck) * FMath::Lerp(1., .58, (double)FMath::SmoothStep(0.f, 1.f, Sunk)); }
double AZvAGunship::TurnZ() const { return FMath::Lerp(OrbitAlt + Climb, LowZ, (double)FMath::SmoothStep(0.f, 1.f, Sunk)); }

void AZvAGunship::FindLow(bool bNow)
{
	// Well clear of the hills and of anything tall that still stands.
	const double Top = AZvAGameMode::Get(this)->WorldGen->Highest(OrbitGoal, (OrbitR - Tuck) * .58, 45 * M), Usual = OrbitAlt + Climb;
	const double Z = FMath::Clamp(Top + 45 * M, Usual * .56, Usual - 75 * M);
	LowZ = bNow ? Z : FMath::FInterpConstantTo(LowZ, Z, 1., 12 * M);
	if (bNow) UE_LOG(LogZvA, Display, TEXT("ZVA_ORBIT usual %.0f m, low %.0f m, tallest on the way round %.0f m"), Usual / M, LowZ / M, Top / M);
}

void AZvAGunship::SetLow(bool bOn)
{
	if (bOn == bLow || InLeft > 0) return;
	bLow = bOn;
	AZvAGameMode::Get(this)->Mission->OnOrbit(bOn);
}

FVector AZvAGunship::JoinPoint(FVector& Out, FVector& Fwd) const
{
	Out = FVector(FMath::Cos(Theta), FMath::Sin(Theta), 0);
	Fwd = Out ^ FVector::UpVector;
	return OrbitCentre + Out * TurnR() + FVector(0, 0, TurnZ());
}

void AZvAGunship::Fly(float Dt)
{
	OrbitCentre = FMath::VInterpConstantTo(OrbitCentre, OrbitGoal, Dt, 55 * M);
	// Theta falls so the left wing always points at the target.
	// On the way in the turn waits; whatever is left of the frame that arrives goes into it.
	const float Spare = FMath::Max(Dt - InLeft, 0.f);
	InLeft = FMath::Max(InLeft - Dt, 0.f);
	if ((LookIn -= Dt) <= 0) { LookIn = 1; FindLow(false); }
	if (const float Want = bLow ? 1.f : 0.f; Sunk != Want) { Sunk = FMath::FInterpConstantTo(Sunk, Want, Dt, 1 / 7.f); Aim = ClampAim(Aim); }
	const double Round = FMath::Lerp(OrbitSeconds, 78., (double)Sunk);
	Theta -= Spare * 2 * UE_DOUBLE_PI / Round;
	Clock += Dt;
	const FVector Out(FMath::Cos(Theta), FMath::Sin(Theta), 0), Fwd = Out ^ FVector::UpVector;
	FVector P = OrbitCentre + Out * TurnR() + FVector(0, 0, TurnZ() + FMath::Sin(Clock * .35) * 180);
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
	if (W == EZvAWeapon::Griffin || W == EZvAWeapon::SmallGlide || (W >= EZvAWeapon::Cluster && W <= EZvAWeapon::Moab)) return GetActorTransform().TransformPosition(FVector(-1110, Rack * 2, -60));
	if (W == EZvAWeapon::Flare) return GetActorTransform().TransformPosition(FVector(-420, -180, -40));
	if (bOld && W != EZvAWeapon::Mini) return GetActorTransform().TransformPosition(FVector(-395, -210, -18));
	if (W == EZvAWeapon::Laser) return GetActorTransform().TransformPosition(FVector(560, -165, -215)); // out of the sensor ball
	if (W == EZvAWeapon::Mini && !bOld) return GetActorTransform().TransformPosition(FVector(760, -335, -75));
	if (W == EZvAWeapon::Mini)
	{
		static const FVector Guns[] = {FVector(15, -210, 16), FVector(-195, -210, 16), FVector(-395, -210, -18)}; // in turn
		return GetActorTransform().TransformPosition(Guns[Ammo[(int32)W] / ZvARoundsPer(W) % 3]);
	}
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

float AZvAGunship::Wait(EZvAWeapon W) const { return ZvASpec(W).Interval() * (W == EZvAWeapon::Mini && AmmoType[(int32)W] == 1 ? 2 : W == EZvAWeapon::Gun40 && Era == EZvAPlane::AC130A ? .6f : 1) / (FZvAFun::Now().FireRate() * Rate); }

void AZvAGunship::ZoomBy(int32 Steps)
{
	const int32 Was = ZoomLevel;
	ZoomLevel = FMath::Clamp(ZoomLevel + Steps, 0, ZoomSteps - 1);
	if (Was != ZoomLevel) AZvAGameMode::Get(this)->Sound(TEXT("click"), .25f, 1.f + ZoomLevel * .08f);
}

void AZvAGunship::CycleAmmo()
{
	int32& T = AmmoType[(int32)Weapon];
	if (ZvAAmmoCount(Weapon) < 2) return;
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
	if (Eyes == EZvAPlane::AC47 || (Eyes == EZvAPlane::AC130A && S == EZvASensor::BlackHot)) S = EZvASensor::Day; // nothing else aboard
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
	if (!bWeaponsFree || Cooldown[I] > 0 || Ammo[I] <= 0 || (ZvARunsHot(Weapon) && bJammedHot)) return false;
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FZvAWeaponSpec& S = ZvASpec(Weapon);
	const FVector P = MuzzlePos(Weapon);
	const int32 Per = ZvARoundsPer(Weapon);
	if (Weapon == EZvAWeapon::Flare) G->Fx->AddFlare(P, Aim); else if (Weapon == EZvAWeapon::Laser) G->Combat->Beam(P, Aim); else G->Combat->Fire(Weapon, P, Aim, AmmoType[I]);
	Ammo[I] = FMath::Max(Ammo[I] - Per, 0);
	const FZvAFun& Fun = FZvAFun::Now();
	if ((bMaxAmmo || Fun.Has(&FZvAFun::bAmmo)) && Ammo[I] <= FMath::Max(Full[I] - 2 * Per, 0)) Ammo[I] += 2 * Per; // down and up by one, because the racks take turns by it
	if (S.Guide != EZvAGuide::None) G->Mission->OnGuidedAway(Weapon);
	// += keeps the true rate when a frame is longer than one shot.
	const float Rest = Wait(Weapon);
	Cooldown[I] += Rest;
	SinceShot = 0;
	if (bExternal && S.Guide == EZvAGuide::None && Weapon != EZvAWeapon::Flare && Weapon != EZvAWeapon::Laser) G->Fx->Muzzle(P, (Aim - P).GetSafeNormal(), Weapon);
	if (Weapon == EZvAWeapon::Flare)
	{
		G->Sound(TEXT("bomb_release"), .6f, 1.3f);
		G->Mission->OnFlare();
	}
	else if (Weapon == EZvAWeapon::Mini)
	{
		if (!Fun.Has(&FZvAFun::bCool)) Heat += .0024f * Heating * (1 + .35f * G->Weather.Now.Heat - .25f * G->Weather.Now.Cold);
		if (Heat >= 1) { bJammedHot = true; G->Sound(TEXT("warn"), .5f); }
		if (G->Audio->Has(TEXT("minigun_loop"))) G->Audio->KeepLoop(TEXT("minigun_loop"), .6f, .1f, TEXT("minigun_tail"));
		else if (Ammo[I] / Per % 3 == 0) G->Sound(TEXT("gun25"), .4f, FMath::FRandRange(1.5f, 1.6f));
		ShakeAmt = FMath::Max(ShakeAmt, .07);
	}
	else if (Weapon == EZvAWeapon::Gun25 || Weapon == EZvAWeapon::Gun20)
	{
		if (!Fun.Has(&FZvAFun::bCool)) Heat += .0062f * Heating * (1 + .35f * G->Weather.Now.Heat - .25f * G->Weather.Now.Cold);
		if (Heat >= 1) { bJammedHot = true; G->Sound(TEXT("warn"), .5f); }
		if (G->Audio->Has(TEXT("gun25_loop"))) G->Audio->KeepLoop(TEXT("gun25_loop"), .6f, .1f, TEXT("gun25_tail"));
		else if (Ammo[I] % 2 == 0) G->Sound(TEXT("gun25"), .5f, FMath::FRandRange(.95f, 1.05f));
		ShakeAmt = FMath::Max(ShakeAmt, .10);
	}
	else if (Weapon == EZvAWeapon::Laser)
	{
		if (!Fun.Has(&FZvAFun::bCool)) Heat += .0085f * Heating * (1 + .35f * G->Weather.Now.Heat - .25f * G->Weather.Now.Cold); // six seconds
		if (Heat >= 1) { bJammedHot = true; G->Sound(TEXT("warn"), .5f); }
		G->Audio->KeepLoop(TEXT("laser_beam"), .5f, .12f);
		if (G->Audio->Has(TEXT("laser_hit"))) G->Audio->KeepLoop(TEXT("laser_hit"), .35f, .25f);
		ShakeAmt = FMath::Max(ShakeAmt, .03);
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
		if (Eyes == EZvAPlane::AC47) AZvAGameMode::Get(this)->Mission->OnNoSensor(); else
		SetSensor((EZvASensor)(((int32)Sensor + 1) % 3));
		AZvAGameMode::Get(this)->Sound(TEXT("click"), .6f, .8f);
	}
	if (PC->WasInputKeyJustPressed(Opt.Lower) || PC->WasInputKeyJustPressed(EKeys::Gamepad_RightThumbstick)) SetLow(!bLow);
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
		// The closer the zoom, the slower the sight, but by less than the picture grows: in full step it felt stuck.
		const double K = CurrentFov() / 62.0 * FMath::Pow((double)FMath::Max(1.f, Magnification()), .55);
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
	// A green tube, 1972 to 1994: no colour, plenty of grain, and bright things smear.
	const bool bTube = ZvAHasTube(Eyes) && !bExternal;
	if (bTube) PP.ColorSaturation = FVector4(0, 0, 0, 1);
	PP.bOverride_ColorGain = true;
	PP.ColorGain = bTube ? bTh ? FVector4(.86, 1.04, .88, 1) : FVector4(.66, 1.12, .70, 1) : FVector4(1, 1, 1, 1);
	const bool bEarly = Eyes == EZvAPlane::AC130A && !bExternal, bScope = bEarly && !bTh;
	// Shells bursting in view wash the telescope out. It swells and fades slowly, so steady fire does not flicker.
	Flash *= FMath::Exp(-Dt * 1.6f);
	Glare = FMath::FInterpTo(Glare, Flash, Dt, 4);
	PP.bOverride_ColorContrast = true;
	// Warm ground or very thick fog leaves everything nearly the same grey on thermal.
	const double Flat = (bEarly && bTh ? .72 : 1) * (bTh && !bExternal ? FMath::Lerp(.42, 1.0, (double)AZvAGameMode::Get(this)->Weather.See(true)) : 1);
	PP.ColorContrast = FVector4(Flat, Flat, Flat, 1);
	// Wet ground is darker and a little blue. Lightning whites thermal out for a moment.
	const FZvAWeather& Sky = AZvAGameMode::Get(this)->Weather;
	if (!bTh && !bTube && !bScope && Sky.Mud > .01f) { const double U = Sky.Mud; PP.ColorGain = FVector4(1 - .24 * U, 1 - .17 * U, 1 - .08 * U, 1); PP.ColorSaturation = FVector4(1.08 - .22 * U, 1.08 - .22 * U, 1.08 - .22 * U, 1); }
	if (bTh && !bExternal && Sky.Flash() > .01f) { const double U = Sky.Flash(); PP.ColorGain = PP.ColorGain * (1 + 5 * U); PP.ColorGain.W = 1; const double Pale = FMath::Lerp(Flat, .35, U); PP.ColorContrast = FVector4(Pale, Pale, Pale, 1); }
	if (bScope) { PP.ColorSaturation = FVector4(0, 0, 0, 1); PP.ColorGain = FVector4(.75, 1.9, .70, 1) * (1 + Glare * .9); PP.ColorGain.W = 1; }
	PP.bOverride_FilmGrainIntensity = true;
	PP.FilmGrainIntensity = bExternal ? 0.f : bEarly || (bTube && Eyes == EZvAPlane::AC130E) ? 1.f : bTube ? .8f : bTh ? .45f : .12f;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = bExternal ? .3f : .75f;
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = bTube || bScope ? 1.5f : bTh ? .5f : .8f;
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
	// Storm gusts push the aircraft about, and the sight with it.
	const FZvAWeather& Sky = AZvAGameMode::Get(this)->Weather;
	if (Sky.Now.Storm > .05f && !bExternal && bInputOn)
	{
		const double T = GetWorld()->GetTimeSeconds(), Push = Sky.Now.Storm * (Sky.IsGusting() ? 5 : 1.6) * M * Dt;
		Aim += FVector(FMath::PerlinNoise1D(T * .8), FMath::PerlinNoise1D(T * .8 + 70), 0) * Push;
	}
	PlaceCamera(Dt);
}
