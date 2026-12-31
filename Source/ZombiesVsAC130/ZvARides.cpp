#include "ZvARides.h"
#include "ZvAAudio.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAMission.h"
#include "ZvATerrain.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"

static constexpr double Cruise = 5.2 * M, Spacing = 15 * M, InSeconds = 13, OutSeconds = 11;

const TCHAR* AZvARides::FRide::Name() const
{
	static const TCHAR* N[] = {TEXT("GUN TRUCK"), TEXT("BUS"), TEXT("FUEL"), TEXT("AMBULANCE"), TEXT("DUSTOFF")};
	return N[(int32)Type];
}

AZvARides::AZvARides()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AZvARides::Setup() { Boxes.Init(this, ZvACube(), ZvAMaterial(TEXT("M_Inst")), 400, true); }

FVector AZvARides::RoadAt(double S) const
{
	S = FMath::Clamp(S, 0.0, Length);
	for (int32 i = 0; i + 1 < Road.Num(); ++i)
	{
		const double L = FVector2D::Distance(Road[i], Road[i + 1]);
		if (S <= L || i + 2 == Road.Num()) return FVector(FMath::Lerp(Road[i], Road[i + 1], L > 0 ? FMath::Min(S / L, 1.0) : 0), 0);
		S -= L;
	}
	return FVector::ZeroVector;
}

void AZvARides::StartConvoy(const TArray<FVector2D>& InRoad, const TArray<EZvARide>& Order, double Lead)
{
	Road = InRoad;
	Length = 0;
	for (int32 i = 0; i + 1 < Road.Num(); ++i) Length += FVector2D::Distance(Road[i], Road[i + 1]);
	Lost = LostToYou = Arrived = 0;
	for (int32 i = 0; i < Order.Num(); ++i)
	{
		FRide& R = Rides.AddDefaulted_GetRef();
		R.Id = NextId++;
		R.Type = Order[i];
		R.Hp = R.MaxHp = Order[i] == EZvARide::GunTruck ? 170.f : 120.f;
		R.Along = Lead - i * Spacing;
		R.P = RoadAt(R.Along);
		R.R.Yaw = (RoadAt(R.Along + 500) - R.P).Rotation().Yaw;
		R.P.Z = AZvAGameMode::Get(this)->WorldGen->StandAt(R.P.X, R.P.Y);
	}
}

int32 AZvARides::SendHelo(const FVector& Pad, const FVector& From, float Stay)
{
	FRide& R = Rides.AddDefaulted_GetRef();
	R.Id = NextId++;
	R.Type = EZvARide::Helo;
	R.Hp = R.MaxHp = 150;
	R.Pad = FVector(Pad.X, Pad.Y, AZvAGameMode::Get(this)->WorldGen->HeightAt(Pad.X, Pad.Y) + 25);
	R.From = From;
	R.Stay = Stay;
	R.P = From;
	R.R.Yaw = (Pad - From).Rotation().Yaw;
	return R.Id;
}

int32 AZvARides::Nearest(const FVector& P, double& D, FVector& At) const
{
	int32 Best = INDEX_NONE;
	for (const FRide& R : Rides)
	{
		if (!R.Near()) continue;
		const FVector L = R.R.UnrotateVector(P - R.P);
		const double HX = R.Type == EZvARide::Helo ? 420 : 350, HY = 125;
		const FVector Side(FMath::Clamp(L.X, -HX, HX), FMath::Clamp(L.Y, -HY, HY), 0);
		const double Dist = (FVector(L.X, L.Y, 0) - Side).Size();
		if (Dist < D) { D = Dist; Best = R.Id; At = R.P; }
	}
	return Best;
}

double AZvARides::LeadAlong() const
{
	double S = 0;
	for (const FRide& R : Rides) if (R.Type != EZvARide::Helo) S = FMath::Max(S, R.Along);
	return S;
}

int32 AZvARides::Trucks() const { int32 N = 0; for (const FRide& R : Rides) N += R.Type != EZvARide::Helo; return N; }

FVector AZvARides::ConvoyCentre() const
{
	FVector C = FVector::ZeroVector;
	int32 N = 0;
	for (const FRide& R : Rides) if (R.Type != EZvARide::Helo) { C += R.P; ++N; }
	return N ? C / N : RoadAt(Length);
}

void AZvARides::Blast(const FVector& P, EZvAWeapon W, float Scale)
{
	const FZvAWeaponSpec& S = ZvASpec(W);
	const bool bLarge = S.Punch == EZvAPunch::Large, bMedium = S.Punch == EZvAPunch::Medium;
	const double Reach = (bLarge ? 22 * M : bMedium ? 5.5 * M : 2 * M) * S.Size;
	const float Dmg = (bLarge ? 150.f : bMedium ? 34.f : 3.f) * S.Size * Scale;
	TArray<TPair<int32, float>> Hit;
	for (const FRide& R : Rides)
	{
		const FVector L = R.R.UnrotateVector(P - R.P);
		const double D = FVector(FMath::Max(FMath::Abs(L.X) - 350, 0.0), FMath::Max(FMath::Abs(L.Y) - 125, 0.0), FMath::Max(L.Z - 300, 0.0)).Size();
		if (D < Reach) Hit.Emplace(R.Id, Dmg * (float)FMath::Pow(1 - D / Reach, 1.4));
	}
	for (const auto& H : Hit) Hurt(H.Key, H.Value, true);
}

void AZvARides::Hurt(int32 Id, float Dmg, bool bYou)
{
	const int32 I = Rides.IndexOfByPredicate([Id](const FRide& R) { return R.Id == Id; });
	if (I == INDEX_NONE) return;
	FRide& R = Rides[I];
	const float Was = R.Hp / R.MaxHp;
	R.Hp -= Dmg;
	AZvAGameMode::Get(this)->Mission->OnRideHurt(Was, R.Hp / R.MaxHp, bYou);
	if (R.Hp > 0) return;
	++Lost;
	LostToYou += bYou;
	Wreck(I);
}

void AZvARides::Wreck(int32 I)
{
	const FRide R = Rides[I];
	Rides.RemoveAt(I);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const bool bBig = R.Type == EZvARide::Fuel || R.Type == EZvARide::Helo;
	const FVector C = R.P + FVector(0, 0, 150);
	G->Fx->Explosion(C, bBig ? EZvAWeapon::Gun105 : EZvAWeapon::Gun40, G->WorldGen->Terrain->SurfaceAt(R.P), true, bBig ? .8f : 1.4f);
	if (bBig) { G->Units->ShockPass(C, 0, 14 * M, EZvAWeapon::Gun40, 1.5f); for (int32 n = 0; n < 5; ++n) G->Fx->AddFire(R.P + FVector(FMath::FRandRange(-600., 600.), FMath::FRandRange(-600., 600.), 0), 1.f, 18); }
	G->Sound(bBig ? TEXT("hit105") : TEXT("hit40"), bBig ? .9f : 1.f, .95f, .4f);
	G->Sound(TEXT("metal_bend"), .6f, .9f, .7f);
	G->Fx->AddFire(R.P + FVector(0, 0, 120), 1.2f, 45);
	G->Fx->AddSmolder(R.P, 1.4f, 90);
	G->WorldGen->AddWreck(FVector2D(R.P), R.R.Yaw + FMath::FRandRange(-14., 14.), true, FLinearColor(.06f, .055f, .05f), .8f);
}

void AZvARides::Drive(FRide& R, FRide* Ahead, float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	double Want = Cruise;
	if (Ahead) Want = FMath::Clamp((Ahead->Along - R.Along - Spacing * .72) * 1.1, 0.0, Cruise * 1.25);
	else
	{
		bHeld = false;
		for (int32 B : Roadblocks)
		{
			const AZvAWorld::FBuilding& K = G->WorldGen->Buildings[B];
			if (K.Integrity() < .5f) continue;
			const double D = FVector::Dist2D(K.Centre, R.P);
			if (D < 30 * M && ((K.Centre - R.P) | R.R.Vector()) > 0) { bHeld = true; Want = FMath::Min(Want, FMath::Max(0.0, (D - 20 * M) * .8)); }
		}
	}
	const double Now = R.V.Size2D();
	const double Speed = FMath::FInterpConstantTo(Now, Want, Dt, Want < Now ? 700. : 220.);
	R.Along += Speed * Dt;
	// Cutting the corner a little keeps the turns round.
	const FVector Was = R.P;
	R.P = (RoadAt(R.Along - 420) + RoadAt(R.Along + 420)) / 2;
	const FVector Dir = (RoadAt(R.Along + 700) - RoadAt(R.Along - 200)).GetSafeNormal2D();
	if (!Dir.IsNearlyZero()) R.R.Yaw += FMath::FindDeltaAngleDegrees(R.R.Yaw, Dir.Rotation().Yaw) * FMath::Min(1.0, Dt * 4.0);
	const FVector F = FRotator(0, R.R.Yaw, 0).Vector() * 260;
	const double Zf = G->WorldGen->StandAt(R.P.X + F.X, R.P.Y + F.Y), Zb = G->WorldGen->StandAt(R.P.X - F.X, R.P.Y - F.Y);
	const double Z = FMath::Max((Zf + Zb) / 2, G->WorldGen->StandAt(R.P.X, R.P.Y) - 30);
	R.P.Z = Was.Z == 0 ? Z : FMath::FInterpTo(Was.Z, Z, Dt, 9.f);
	R.R.Pitch = FMath::FInterpTo(R.R.Pitch, FMath::RadiansToDegrees(FMath::Atan2(Zf - Zb, 520.0)), Dt, 7.f);
	R.V = Dir * Speed;
	if (Speed > 120)
	{
		const FVector Nose = R.P + Dir * 380;
		G->Units->RunOver(Nose, 190, R.V);
		G->WorldGen->Plow(Nose, 200, R.V, Roadblocks);
		if (FMath::FRand() < Dt * 5) G->Fx->SmokePuff(R.P - Dir * 380 + FVector(0, 0, 30), FLinearColor(.36f, .31f, .25f), 90);
	}
	if (R.Type == EZvARide::GunTruck && (R.Timer -= Dt) <= 0) R.Timer = G->Units->Shoot(R.P + FVector(0, 0, 330), 48 * M, 16, .42f) ? FMath::FRandRange(.35f, .6f) : .5f;
	if (R.Hp < R.MaxHp * .45f && FMath::FRand() < Dt * 7) G->Fx->SmokePuff(R.P + Dir * 220 + FVector(0, 0, 250), FLinearColor(.07f, .065f, .06f), 130);
}

void AZvARides::FlyHelo(FRide& R, float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	R.T += Dt;
	const FVector Was = R.P, In = (R.Pad - R.From) * FVector(1, 1, 0);
	double Pitch = 0;
	if (R.Fly == EFly::Inbound)
	{
		const double U = FMath::Min(R.T / InSeconds, 1.0), Flat = 1 - FMath::Square(1 - FMath::Min(U / .82, 1.0)), Drop = FMath::SmoothStep(.45, 1.0, U);
		R.P = FMath::Lerp(R.From, R.Pad, Flat);
		R.P.Z = FMath::Lerp(R.From.Z, R.Pad.Z, Drop);
		Pitch = 11 * FMath::Sin(UE_DOUBLE_PI * FMath::Clamp((U - .3) / .6, 0.0, 1.0));
		if (U >= 1) { R.Fly = EFly::Landed; R.T = 0; }
	}
	else if (R.Fly == EFly::Landed) { if (R.bGo || R.T > R.Stay) { R.Fly = EFly::Outbound; R.T = 0; } }
	else
	{
		const double U = FMath::Min(R.T / OutSeconds, 1.0);
		R.P = R.Pad + In.GetSafeNormal() * 700 * M * U * U + FVector(0, 0, FMath::SmoothStep(0.0, .7, U) * 110 * M);
		Pitch = -13 * FMath::SmoothStep(.05, .35, U);
		if (U >= 1) R.Fly = EFly::Gone;
	}
	R.V = Dt > 0 ? (R.P - Was) / Dt : FVector::ZeroVector;
	R.R.Pitch = FMath::FInterpTo(R.R.Pitch, Pitch, Dt, 3.f);
	const double Up = R.P.Z - G->WorldGen->HeightAt(R.P.X, R.P.Y);
	if (Up < 28 * M && FMath::FRand() < Dt * 22)
	{
		// Rotor wash
		const double A = FMath::FRandRange(0., 2 * UE_DOUBLE_PI), Rr = FMath::FRandRange(5., 9.) * M;
		G->Fx->SmokePuff(FVector(R.P.X + FMath::Cos(A) * Rr, R.P.Y + FMath::Sin(A) * Rr, G->WorldGen->HeightAt(R.P.X, R.P.Y) + 60), FLinearColor(.42f, .37f, .30f), 170);
	}
	if (Up < 45 * M && (R.Timer -= Dt) <= 0) R.Timer = G->Units->Shoot(R.P + FVector(0, 0, 150), 60 * M, 22, .45f) ? FMath::FRandRange(.12f, .25f) : .4f;
	const double Far = FVector::Dist2D(R.P, R.Pad);
	G->Audio->KeepLoop(TEXT("rotor"), (float)FMath::Clamp(.5 * (1 - Far / (650 * M)), .02, .5), .25f);
}

void AZvARides::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	FZvATimer Timer(TEXT("rides tick"));
	int32 Ahead = INDEX_NONE;
	for (int32 i = 0; i < Rides.Num(); ++i)
	{
		if (Rides[i].Type == EZvARide::Helo) { FlyHelo(Rides[i], Dt); continue; }
		Drive(Rides[i], Ahead == INDEX_NONE ? nullptr : &Rides[Ahead], Dt);
		Ahead = i;
	}
	if (Ahead != INDEX_NONE) AZvAGameMode::Get(this)->Audio->KeepLoop(TEXT("truck_engine"), .13f, .25f);
	for (int32 i = Rides.Num() - 1; i >= 0; --i)
	{
		if (Rides[i].Type == EZvARide::Helo ? Rides[i].Fly == EFly::Gone : Rides[i].Along >= Length - 100)
		{
			if (Rides[i].Type != EZvARide::Helo) ++Arrived;
			Rides.RemoveAt(i);
		}
	}
	Boxes.Begin();
	for (const FRide& R : Rides) Draw(R);
	Boxes.Flush();
}

void AZvARides::Draw(const FRide& R)
{
	const FTransform Root(R.R, R.P);
	const float Hurt = 1 - FMath::Clamp(R.Hp / R.MaxHp, 0.f, 1.f);
	// Centre and size in cm. Heat is what the thermal camera sees.
	auto Box = [&](const FVector& L, const FVector& S, const FLinearColor& C, float Heat = .3f, const FRotator& Q = FRotator::ZeroRotator) { Boxes.Add(FTransform(Q, L, S / 100) * Root, C * (1 - .6f * Hurt), Heat, 0); };
	const FLinearColor Drab(.17f, .19f, .115f), Dark(.045f, .05f, .05f), Tan(.36f, .30f, .19f), White(.62f, .62f, .58f), Red(.55f, .035f, .025f), Glass(.07f, .10f, .13f), Yellow(.62f, .38f, .05f);
	auto Wheels = [&](std::initializer_list<double> X, double Y) { for (double x : X) for (int32 s = -1; s <= 1; s += 2) { Box({x, s * Y, 52}, {104, 36, 74}, Dark, .55f); Box({x, s * Y, 52}, {74, 35, 104}, Dark, .55f); } };
	switch (R.Type)
	{
	case EZvARide::GunTruck:
		Wheels({230, -30, -210}, 112);
		Box({0, 0, 125}, {660, 230, 90}, Tan);
		Box({310, 0, 140}, {130, 200, 80}, Tan * .9f, .85f);
		Box({150, 0, 215}, {190, 215, 105}, Tan);
		Box({248, 0, 225}, {14, 190, 60}, Glass, .2f);
		Box({-160, 0, 200}, {320, 225, 70}, Tan * .85f);
		Box({380, 0, 95}, {50, 270, 110}, Dark, .25f, FRotator(-18, 0, 0)); // ram
		{
			const FRotator Turn(0, FMath::Sin(Clock * .7 + R.Id) * 60, 0);
			Box({-90, 0, 275}, {120, 120, 60}, Drab, .4f, Turn);
			Box(FVector(-90, 0, 290) + Turn.RotateVector(FVector(130, 0, 0)), {200, 16, 16}, Dark, .75f, Turn);
			Box({-120, 0, 330}, {45, 50, 60}, Drab, .95f, Turn); // gunner
		}
		break;
	case EZvARide::Bus:
		Wheels({270, -230}, 108);
		Box({0, 0, 185}, {850, 240, 210}, Yellow);
		Box({0, 0, 225}, {760, 246, 75}, Glass, .75f); // people inside
		Box({450, 0, 130}, {110, 220, 110}, Yellow * .9f, .9f);
		Box({0, 0, 296}, {820, 220, 16}, White, .25f);
		break;
	case EZvARide::Fuel:
		Wheels({270, -120, -260}, 108);
		Box({290, 0, 180}, {190, 225, 200}, Drab, .6f);
		Box({390, 0, 215}, {14, 195, 80}, Glass, .3f);
		Box({-110, 0, 95}, {620, 200, 40}, Dark);
		Box({-110, 0, 200}, {580, 215, 120}, FLinearColor(.40f, .41f, .40f), .12f);
		Box({-110, 0, 200}, {570, 140, 180}, FLinearColor(.43f, .44f, .43f), .12f);
		Box({-110, 0, 200}, {60, 219, 124}, Red, .12f);
		break;
	case EZvARide::Ambulance:
		Wheels({220, -190}, 106);
		Box({240, 0, 160}, {200, 215, 150}, White, .7f);
		Box({338, 0, 195}, {14, 185, 70}, Glass, .3f);
		Box({-90, 0, 205}, {460, 235, 230}, White, .45f);
		Box({-90, 0, 190}, {464, 239, 30}, Red, .45f);
		Box({-90, 0, 322}, {130, 40, 6}, Red); Box({-90, 0, 322}, {40, 130, 6}, Red);
		Box({200, 0, 245}, {40, 150, 22}, FMath::Fmod(Clock * 3, 1.0) < .5 ? Red * 1.6f : FLinearColor(.05f, .12f, .6f), .6f);
		break;
	case EZvARide::Helo:
	{
		Box({60, 0, 150}, {560, 230, 190}, Drab, .5f);
		Box({385, 0, 135}, {170, 200, 150}, Drab, .4f);
		Box({440, 0, 165}, {90, 180, 90}, Glass, .3f, FRotator(-24, 0, 0));
		Box({20, 0, 275}, {380, 150, 90}, Drab * .8f, .95f);
		Box({-140, 0, 285}, {120, 190, 60}, Dark, 1.f); // exhausts
		Box({-490, 0, 195}, {620, 70, 75}, Drab, .35f, FRotator(-4, 0, 0));
		Box({-790, 0, 290}, {110, 24, 250}, Drab, .25f, FRotator(18, 0, 0));
		Box({-760, 0, 215}, {90, 330, 14}, Drab, .25f);
		for (int32 s = -1; s <= 1; s += 2) { Box({190, s * 130., 35}, {70, 34, 70}, Dark, .3f); Box({60, s * 117., 150}, {170, 8, 140}, Dark, .9f); Box({60, s * 119., 215}, {60, 6, 20}, Red); Box({60, s * 119., 215}, {20, 6, 60}, Red); }
		Box({-700, 0, 40}, {50, 30, 70}, Dark, .3f);
		Box({20, 0, 345}, {40, 40, 60}, Dark, .8f);
		const double Spin = Clock * 1500;
		for (int32 b = 0; b < 4; ++b) { const FRotator Q(1.5, Spin + b * 90, 0); Box(FVector(20, 0, 370) + Q.RotateVector(FVector(410, 0, 0)), {800, 46, 7}, Dark, .25f, Q); }
		for (int32 b = 0; b < 2; ++b) { const FRotator Q(Spin * 1.7 + b * 90, 0, 0); Box({-835, 30, 385}, {300, 8, 20}, Dark, .25f, Q); }
		break;
	}
	}
}
