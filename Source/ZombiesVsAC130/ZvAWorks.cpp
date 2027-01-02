// Sandbags, concrete blocks, barbed wire and machine gun nests.
#include "ZvAWorks.h"
#include "ZvAAudio.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvAUnits.h"
#include "ZvATerrain.h"
#include "ZvAWorld.h"

FZvABarrier FZvABarrier::Make(EZvAWork Kind, const FVector& P, double Yaw)
{
	FZvABarrier B;
	B.Kind = Kind;
	B.P = P;
	B.Yaw = Yaw;
	struct FKind { double Long, Deep; float Hp; };
	static const FKind K[] = {{105, 32, 160}, {150, 34, 340}, {150, 60, 70}, {150, 14, 55}, {150, 20, 85}, {150, 14, 70}, {150, 10, 105}, {150, 55, 95}, {215, 75, 300}};
	static_assert(UE_ARRAY_COUNT(K) == (int32)EZvAWork::Count);
	B.H = FVector2D(K[(int32)Kind].Long, K[(int32)Kind].Deep);
	B.Hp = B.MaxHp = K[(int32)Kind].Hp;
	return B;
}

bool FZvABarrier::Meet(FVector& At, const FVector& Step, double Girth, float Work, float Dt)
{
	if (Hp <= 0) return false;
	const FVector X = FRotator(0, Yaw, 0).Vector(), Y(-X.Y, X.X, 0), D = At - P;
	const double Lx = D | X, Ly = D | Y, Ox = H.X + Girth - FMath::Abs(Lx), Oy = H.Y + Girth - FMath::Abs(Ly);
	if (Ox <= 0 || Oy <= 0 || FMath::Abs(D.Z) > 250) return false;
	// Wire holds them back; the rest stops them where they are.
	if (Kind == EZvAWork::Wire) At -= FVector(Step.X, Step.Y, 0) * .8;
	else At += Oy < Ox ? Y * (Ly < 0 ? -Oy : Oy) : X * (Lx < 0 ? -Ox : Ox);
	Hp -= Work * Dt;
	return true;
}

FZvADitch FZvADitch::Make(const FVector2D& A, const FVector2D& B, bool bStakes)
{
	FZvADitch D;
	D.A = A; D.B = B; D.bStakes = bStakes;
	if (bStakes) { D.Half = 210; D.Depth = 270; }
	D.Fill.Init(0, FMath::Max(1, FMath::CeilToInt32(FVector2D::Distance(A, B) / Bay)));
	return D;
}

int32 FZvADitch::BayAt(const FVector& P) const
{
	const FVector2D Dir = (B - A).GetSafeNormal(), D = FVector2D(P) - A;
	const double L = D | Dir;
	if (L < 0 || L >= FVector2D::Distance(A, B) || FMath::Abs(D ^ Dir) > Half) return -1;
	return FMath::Min((int32)(L / Bay), Fill.Num() - 1);
}

AZvAWorks::AZvAWorks()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AZvAWorks::Setup()
{
	Boxes.Init(this, ZvACube(), ZvAMaterial(TEXT("M_Inst")), 5200, true);
	FZvASoup S;
	bBags = S.Model(TEXT("sandbag_wall"), FTransform::Identity, &BagCol);
	if (bBags) Walls.Init(this, S.Build(this, ZvAMaterial(TEXT("M_Prop"))), ZvAMaterial(TEXT("M_Prop")), 400, true);
	Guns.Init(this, ZvACube(), ZvAMaterial(TEXT("M_Inst")), 60, true);
}

void AZvAWorks::Line(EZvAWork Kind, const FVector& From, const FVector& To, int32 Gap)
{
	const AZvAWorld* World = AZvAGameMode::Get(this)->WorldGen;
	const FVector D = (To - From).GetSafeNormal2D();
	const double Yaw = D.Rotation().Yaw, Long = FZvABarrier::Make(Kind, From, 0).H.X * 2;
	const int32 N = FMath::Max(1, FMath::RoundToInt32(FVector::Dist2D(From, To) / Long));
	for (int32 i = 0; i < N; ++i)
	{
		if (Gap && i % Gap == Gap - 1) continue;
		const FVector P = From + D * (i + .5) * Long;
		Barriers.Add(FZvABarrier::Make(Kind, FVector(P.X, P.Y, World->StandAt(P.X, P.Y)), Yaw));
	}
	bStale = true;
}

/** -ZvANoFence: leaves them all out, to measure what they cost. */
static bool NoFence() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZvANoFence")); return b; }

void AZvAWorks::Fence(const FVector& From, const FVector& To, const FVector& Gate, const FVector& GateTo)
{
	if (NoFence()) return;
	const AZvAWorld* World = AZvAGameMode::Get(this)->WorldGen;
	const FVector D = (To - From).GetSafeNormal2D();
	const int32 N = FMath::Max(1, FMath::RoundToInt32(FVector::Dist2D(From, To) / 300)), Before = Barriers.Num();
	EZvAWork Kind = EZvAWork::Planks;
	int32 Run = 0;
	for (int32 i = 0; i < N; ++i)
	{
		if (Run-- <= 0)
		{
			static const EZvAWork Pick[] = {EZvAWork::Planks, EZvAWork::Planks, EZvAWork::Pallets, EZvAWork::Pallets, EZvAWork::Doors, EZvAWork::Mesh, EZvAWork::Mesh, EZvAWork::Junk, EZvAWork::Wreck};
			Kind = Pick[Rng.RandRange(0, UE_ARRAY_COUNT(Pick) - 1)];
			Run = Kind == EZvAWork::Wreck ? 0 : Rng.RandRange(1, 3);
		}
		const FVector P = From + D * (i + .5) * 300;
		if (World->IsBlocked(P) || (!Gate.Equals(GateTo) && FMath::PointDistToSegment(P * FVector(1, 1, 0), Gate * FVector(1, 1, 0), GateTo * FVector(1, 1, 0)) < 4 * M)) continue;
		Barriers.Add(FZvABarrier::Make(Kind, FVector(P.X, P.Y, World->StandAt(P.X, P.Y)), D.Rotation().Yaw + Rng.FRandRange(-4.f, 4.f)));
	}
	UE_LOG(LogZvA, Display, TEXT("ZVA_FENCE %d of %d from (%.0f, %.0f) to (%.0f, %.0f)"), Barriers.Num() - Before, N, From.X / M, From.Y / M, To.X / M, To.Y / M);
	bStale = true;
}

void AZvAWorks::Yard(const FVector& C, const FVector2D& Half, double Off, const FVector& Out)
{
	const double X = Half.X + Off, Y = Half.Y + Off;
	const FVector K[4] = {C + FVector(-X, -Y, 0), C + FVector(X, -Y, 0), C + FVector(X, Y, 0), C + FVector(-X, Y, 0)};
	for (int32 i = 0; i < 4; ++i) Fence(K[i], K[(i + 1) % 4], C, Out);
}

void AZvAWorks::Dig(const FVector& From, const FVector& To, bool bStakes)
{
	if (NoFence()) return;
	AZvAWorld* World = AZvAGameMode::Get(this)->WorldGen;
	const FVector D = (To - From).GetSafeNormal2D();
	// Cut it into the stretches that can be dug.
	const double Long = FVector::Dist2D(From, To);
	double Start = -1;
	for (double s = 0; s <= Long + 1; s += 100)
	{
		const FVector P = From + D * FMath::Min(s, Long), Side(-D.Y, D.X, 0);
		bool bFree = s < Long;
		for (int32 k = -1; k <= 1; ++k) { const FVector Q = P + Side * k * 220; bFree &= !World->IsBlocked(Q) && World->Terrain->SurfaceAt(Q) != EZvASurf::Cement && World->Terrain->WaterAt(Q.X, Q.Y) <= AZvATerrain::NoWater; }
		if (bFree && Start < 0) Start = s;
		if (bFree || Start < 0) continue;
		if (s - Start >= 500)
		{
			const FZvADitch& N = Ditches.Add_GetRef(FZvADitch::Make(FVector2D(From + D * Start), FVector2D(From + D * (s - 100)), bStakes));
			UE_LOG(LogZvA, Display, TEXT("ZVA_DITCH from (%.0f, %.0f) to (%.0f, %.0f)"), N.A.X / M, N.A.Y / M, N.B.X / M, N.B.Y / M);
			World->Terrain->Trench(N.A, N.B, N.Half, N.Depth);
		}
		Start = -1;
	}
	bStale = true;
}

float AZvAWorks::Ditched(const FVector& P, bool bBrute, double& Lift, bool& bStakes) const
{
	for (const FZvADitch& D : Ditches)
		if (const int32 i = D.BayAt(P); i >= 0)
		{
			Lift = D.Fill[i] * D.Depth * .75;
			bStakes = D.bStakes && D.Fill[i] < .6f;
			return FZvADitch::Pace(D.Fill[i], bBrute);
		}
	return 1;
}

void AZvAWorks::Bury(const FVector& P)
{
	for (FZvADitch& D : Ditches)
		if (const int32 i = D.BayAt(P); i >= 0 && D.Fill[i] < 1)
		{
			D.Fill[i] = FMath::Min(1.f, D.Fill[i] + D.PerBody());
			Fullest = FMath::Max(Fullest, D.Fill[i]);
			++Buried;
			bStale = true;
			return;
		}
}

void AZvAWorks::Burn(const FVector& P, double Radius, float Dmg)
{
	for (FZvABarrier& B : Barriers)
	{
		if (B.Hp <= 0 || !B.Burns() || FVector::Dist2D(P, B.P) > Radius + 120) continue;
		const int32 Was = FMath::CeilToInt32(B.Hp / B.MaxHp * 6);
		if ((B.Hp -= Dmg) <= 0) Break(B, FVector::ZeroVector); else bStale |= FMath::CeilToInt32(B.Hp / B.MaxHp * 6) != Was;
	}
}

void AZvAWorks::AddNest(const FVector& At, double Yaw)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	FNest& N = Nests.AddDefaulted_GetRef();
	N.P = FVector(At.X, At.Y, G->WorldGen->StandAt(At.X, At.Y));
	N.Yaw = N.Gun = Yaw;
	N.Group = 60 + Nests.Num();
	const FRotator R(0, Yaw, 0);
	// A horseshoe of sandbags, open at the back.
	const FVector Ring[] = {{190, -108, 90}, {190, 108, 90}, {95, -225, 0}, {95, 225, 0}, {-115, -225, 0}, {-115, 225, 0}};
	for (const FVector& K : Ring)
	{
		const FVector P = N.P + R.RotateVector(FVector(K.X, K.Y, 0));
		Barriers.Add(FZvABarrier::Make(EZvAWork::Bags, FVector(P.X, P.Y, G->WorldGen->StandAt(P.X, P.Y)), Yaw + K.Z));
	}
	for (int32 s = -1; s <= 1; s += 2)
		if (const int32 Id = G->Units->Spawn(EZvAUnit::Soldier, N.P + R.RotateVector(FVector(-25, s * 75, 0)), N.Group, true))
		{
			++N.Size;
			if (AZvAUnits::FUnit* U = G->Units->Units.FindByPredicate([Id](const AZvAUnits::FUnit& X) { return X.Id == Id; })) U->Yaw = Yaw;
		}
	N.Left = N.Size;
	bStale = true;
}

bool AZvAWorks::Meet(FVector& P, const FVector& Step, double Girth, float Work, float Dt)
{
	bool bMet = false;
	for (FZvABarrier& B : Barriers)
	{
		if (FMath::Abs(P.X - B.P.X) > 300 || FMath::Abs(P.Y - B.P.Y) > 300) continue;
		const int32 Was = FMath::CeilToInt32(B.Hp / B.MaxHp * 6);
		if (!B.Meet(P, Step, Girth, Work, Dt)) continue;
		bMet = true;
		HeldNow += B.IsMakeshift();
		Breached += B.Hp <= 0 && B.IsMakeshift();
		if (B.Hp <= 0) Break(B, Step.GetSafeNormal2D() * 160);
		else if (FMath::CeilToInt32(B.Hp / B.MaxHp * 6) != Was) bStale = true;
	}
	return bMet;
}

void AZvAWorks::Cave(const FVector& P, double Radius)
{
	for (FZvADitch& D : Ditches)
		for (int32 i = 0; i < D.Fill.Num(); ++i)
		{
			const FVector2D C = D.A + (D.B - D.A).GetSafeNormal() * FMath::Min((i + .5) * FZvADitch::Bay, FVector2D::Distance(D.A, D.B));
			if (D.Fill[i] >= 1 || FVector2D::Distance(C, FVector2D(P)) > Radius) continue;
			D.Fill[i] = 1;
			++Caved;
			bStale = true;
		}
}

void AZvAWorks::Blast(const FVector& P, double Radius, float Dmg, float Throw)
{
	for (FZvABarrier& B : Barriers)
	{
		const double D = FMath::Max(FVector::Dist(P, B.P + FVector(0, 0, 50)) - B.H.X * .6, 0.0);
		if (B.Hp <= 0 || D >= Radius) continue;
		const double Near = 1 - D / Radius;
		B.Hp -= Dmg * 1.5f * (float)FMath::Pow(Near, 1.5);
		bStale = true;
		if (B.Hp <= 0) { Ours += B.IsMakeshift(); Break(B, ((B.P - P).GetSafeNormal2D() + FVector(0, 0, .6)) * Throw * Near); }
	}
}

void AZvAWorks::Break(FZvABarrier& B, const FVector& Push)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	B.Hp = B.Mend = 0;
	bStale = true;
	++Broken;
	const FRotator R(0, B.Yaw, 0);
	if (B.Kind == EZvAWork::Block)
		for (int32 s = -1; s <= 1; s += 2) G->WorldGen->SpawnDebris(EZvAMat::Concrete, FTransform(R, B.P + R.RotateVector(FVector(s * 75, 0, 50))), FVector(140, 45, 80), Push + FVector(0, 0, 60), FLinearColor(.34f, .33f, .31f));
	else if (B.IsMakeshift())
	{
		// It breaks up into what it was made of.
		struct FBit { EZvAMat Mat; FVector Size; FLinearColor Col; int32 N; };
		static const FBit Bits[] = {{EZvAMat::Wood, {150, 15, 4}, {.27f, .19f, .11f}, 4}, {EZvAMat::Wood, {110, 12, 9}, {.33f, .25f, .15f}, 4}, {EZvAMat::Plywood, {90, 190, 5}, {.36f, .30f, .22f}, 3}, {EZvAMat::Metal, {5, 5, 170}, {.25f, .26f, .27f}, 3}, {EZvAMat::Wood, {80, 60, 50}, {.24f, .15f, .10f}, 4}, {EZvAMat::Metal, {150, 90, 8}, {.22f, .12f, .08f}, 4}};
		const FBit& K = Bits[(int32)B.Kind - (int32)EZvAWork::Planks];
		for (int32 n = 0; n < K.N; ++n) G->WorldGen->SpawnDebris(K.Mat, FTransform(R + FRotator(Rng.FRandRange(-40.f, 40.f), Rng.FRandRange(-60.f, 60.f), Rng.FRandRange(-40.f, 40.f)), B.P + R.RotateVector(FVector((n - (K.N - 1) / 2.) * 65, 0, 80))), K.Size, Push * Rng.FRandRange(.6f, 1.2f) + FVector(0, 0, 90), K.Col * Rng.FRandRange(.8f, 1.15f), B.Kind == EZvAWork::Wreck ? 40 : 0);
	}
	else if (B.Kind == EZvAWork::Bags)
		for (int32 n = 0; n < 3; ++n) G->Fx->SmokePuff(B.P + R.RotateVector(FVector((n - 1) * 70., 0, 45)), FLinearColor(.42f, .36f, .25f), 120);
	G->Audio->PlaySparse(B.Kind == EZvAWork::Wire || B.Kind == EZvAWork::Mesh || B.Kind == EZvAWork::Wreck ? TEXT("hit_metal") : B.IsMakeshift() ? TEXT("hit_wood") : TEXT("debris_stone"), .3f, .4f, FMath::FRandRange(.8f, 1.1f));
}

void AZvAWorks::Draw(const FZvABarrier& B)
{
	const FRotator R(0, B.Yaw, 0);
	const float Left = B.Hp / B.MaxHp;
	FRandomStream Own(GetTypeHash(FIntPoint((int32)B.P.X, (int32)B.P.Y))); // the same pile every time it is drawn
	const float Warm = B.IsMakeshift() ? .3f : .15f; // so that thermal shows the fence, faintly
	auto Put = [&](const FVector& L, const FRotator& Q, const FVector& S, const FLinearColor& C, float Heat = -1) { Boxes.Add(FTransform(R.Quaternion() * Q.Quaternion(), B.P + R.RotateVector(L), S / 100), C, Heat < 0 ? Warm : Heat, 0); };
	if (B.Kind == EZvAWork::Block)
	{
		const FLinearColor C = FLinearColor(.36f, .35f, .33f) * (.7f + .3f * Left);
		const double Lean = (1 - Left) * 9;
		Put({0, 0, 20}, FRotator::ZeroRotator, {296, 66, 40}, C * .9f);
		Put({0, 0, 70}, FRotator(0, 0, Lean), {292, 30, 72}, C);
		Put({0, 0, 84}, FRotator(0, 0, Lean), {60, 33, 18}, FLinearColor(.62f, .45f, .06f) * (.6f + .4f * Left));
	}
	else if (B.Kind == EZvAWork::Bags && bBags && Left > .65f && Walls.Num < 400)
	{
		// A whole wall is one model. Once it is hit hard it becomes loose bags, which go one at a time.
		Walls.Add(FTransform(FRotator(0, B.Yaw + (Own.FRand() < .5f ? 180 : 0), 0), B.P, FVector(1, 1, Own.FRandRange(.94f, 1.04f))), BagCol * Own.FRandRange(.88f, 1.1f), .15f, 0);
	}
	else if (B.Kind == EZvAWork::Bags)
	{
		for (int32 z = 0; z < 4; ++z)
			for (int32 n = 0; n < 3 - (z == 3); ++n)
			{
				const float Pick = Own.FRand(), Turn = Own.FRandRange(-7.f, 7.f), Shade = Own.FRandRange(.82f, 1.12f);
				if (Pick * (z + 1) * .5f > Left + .35f) continue; // the top goes first
				Put({(n - 1 + (z & 1 ? .32 : 0) + (z == 3 ? .2 : 0)) * 70, 0, 15 + z * 26.}, FRotator(0, Turn, 0), {74, 48, 28}, FLinearColor(.35f, .29f, .18f) * Shade);
			}
	}
	else if (B.Kind == EZvAWork::Planks)
	{
		const FLinearColor Wood(.27f, .19f, .11f);
		for (int32 s = -1; s <= 1; ++s) Put({s * 138., 0, 75}, FRotator(Own.FRandRange(-4.f, 4.f), 0, 0), {12, 12, 170}, Wood * .7f);
		for (int32 n = 0; n < 7; ++n)
			if (const float Pick = Own.FRand(), Lean = Own.FRandRange(-5.f, 5.f), High = Own.FRandRange(135.f, 190.f), Shade = Own.FRandRange(.75f, 1.25f); Pick < Left + .15f) Put({-130 + n * 43.5, 9, High / 2}, FRotator(Lean, 0, 0), {37, 5, High}, Wood * Shade);
		Put({0, 0, 120}, FRotator(Own.FRandRange(-3.f, 3.f), 0, 0), {290, 7, 13}, Wood * .8f);
	}
	else if (B.Kind == EZvAWork::Pallets)
	{
		const FLinearColor Wood(.34f, .25f, .15f);
		for (int32 s = -1; s <= 1; ++s)
		{
			const float Lean = Own.FRandRange(-4.f, 9.f) + (1 - Left) * 30, Turn = Own.FRandRange(-5.f, 5.f), Shade = Own.FRandRange(.8f, 1.15f);
			const FRotator Q(0, Turn, Lean);
			for (int32 k = 0; k < 4; ++k) Put(FVector(s * 100., 0, 2) + Q.RotateVector(FVector(0, 0, 15 + k * 33.)), Q, {96, 5, 15}, Wood * Shade);
			for (int32 k = -1; k <= 1; ++k) Put(FVector(s * 100., 0, 2) + Q.RotateVector(FVector(k * 42., -8, 62)), Q, {9, 10, 120}, Wood * Shade * .8f);
		}
		Put({0, -42, 55}, FRotator(0, 0, -38), {9, 9, 130}, Wood * .6f);
	}
	else if (B.Kind == EZvAWork::Doors)
	{
		static const FLinearColor Paint[] = {{.42f, .40f, .36f}, {.14f, .22f, .30f}, {.30f, .09f, .07f}, {.20f, .28f, .18f}, {.30f, .21f, .12f}};
		for (int32 s = -1; s <= 1; ++s)
		{
			const FRotator Q(Own.FRandRange(-3.f, 3.f), Own.FRandRange(-4.f, 4.f), Own.FRandRange(-3.f, 7.f) + (1 - Left) * 24);
			const FLinearColor C = Paint[Own.RandRange(0, 4)] * Own.FRandRange(.8f, 1.1f);
			const FVector At(s * 99., 0, 0);
			Put(At + Q.RotateVector(FVector(0, 0, 100)), Q, {94, 6, 200}, C);
			for (int32 k = 0; k < 2; ++k) Put(At + Q.RotateVector(FVector(0, 0, 55 + k * 88.)), Q, {62, 9, 66}, C * .75f);
			Put(At + Q.RotateVector(FVector(38, 7, 98)), Q, {7, 8, 7}, FLinearColor(.5f, .4f, .15f));
		}
		Put({0, -9, 130}, FRotator(Own.FRandRange(-4.f, 4.f), 0, 0), {292, 6, 14}, FLinearColor(.27f, .19f, .11f));
	}
	else if (B.Kind == EZvAWork::Mesh)
	{
		const FLinearColor Iron(.33f, .35f, .36f);
		const float Sag = (1 - Left) * 32;
		for (int32 s = -1; s <= 1; s += 2) Put({s * 147., 0, 105}, FRotator(0, 0, Sag * .5f), {7, 7, 215}, Iron * .8f);
		Put({0, Sag, 208 - Sag}, FRotator::ZeroRotator, {294, 5, 5}, Iron);
		const FRotator Q(0, 0, Sag);
		for (int32 n = 0; n < 9; ++n) for (int32 k = -1; k <= 1; k += 2) if (Own.FRand() < Left + .35f) Put(FVector(-132 + n * 33., 0, 0) + Q.RotateVector(FVector(0, 0, 103)), (Q.Quaternion() * FRotator(k * 24, 0, 0).Quaternion()).Rotator(), {5, 5, 218}, Iron * 1.25f);
	}
	else if (B.Kind == EZvAWork::Junk)
	{
		const FLinearColor Cloth[] = {{.24f, .10f, .08f}, {.13f, .17f, .22f}, {.27f, .23f, .15f}};
		const FLinearColor C = Cloth[Own.RandRange(0, 2)], Wood(.24f, .15f, .09f);
		Put({-72, 0, 30}, FRotator(0, 5, 0), {150, 78, 42}, C);          // a sofa
		Put({-72, 34, 68}, FRotator(0, 5, 0), {150, 18, 60}, C * .9f);
		Put({78, 0, 82}, FRotator(0, -8, 4 + (1 - Left) * 20), {98, 48, 165}, Wood); // a wardrobe
		Put({78, -26, 82}, FRotator(0, -8, 4 + (1 - Left) * 20), {4, 4, 150}, Wood * .5f);
		if (Left > .5f) { Put({-70, 0, 92}, FRotator(8, 24, 0), {120, 66, 8}, Wood * 1.3f); Put({-104, 8, 122}, FRotator(20, 40, 65), {46, 46, 6}, Wood * 1.5f); Put({-88, 2, 118}, FRotator(-30, 12, 0), {6, 6, 62}, Wood * 1.5f); } // a table and a chair
		if (Left > .3f) Put({14, -14, 38}, FRotator(0, 14, 0), {56, 60, 78}, FLinearColor(.46f, .46f, .44f)); // a washing machine
	}
	else if (B.Kind == EZvAWork::Wreck)
	{
		// A car pushed over on its side
		static const FLinearColor Paint[] = {{.25f, .05f, .04f}, {.10f, .14f, .20f}, {.30f, .29f, .26f}, {.19f, .17f, .08f}};
		const FLinearColor C = Paint[Own.RandRange(0, 3)] * (.55f + .45f * Left), Black(.03f, .03f, .03f);
		const FRotator Q(0, Own.FRandRange(-5.f, 5.f), Own.FRandRange(-6.f, 6.f));
		auto Car = [&](const FVector& L, const FVector& S, const FLinearColor& K) { Put(FVector(0, 0, 88) + Q.RotateVector(L), Q, S, K); };
		Car({0, 12, 0}, {415, 62, 172}, C);
		Car({-18, -42, 0}, {215, 56, 152}, C * .9f);
		Car({-18, -52, 0}, {196, 40, 156}, Black * 2);
		Car({0, 45, 0}, {380, 12, 120}, Black);
		for (int32 a = -1; a <= 1; a += 2) for (int32 b = -1; b <= 1; b += 2) Car({a * 128., 42, b * 72.}, {64, 64, 20}, Black);
	}
	else
	{
		// Stakes, and a coil drawn as a zigzag.
		const FLinearColor Iron(.17f, .15f, .13f);
		for (int32 s = -1; s <= 1; ++s) for (int32 k = -1; k <= 1; k += 2) Put({s * 140., 0, 48}, FRotator(0, 0, k * 34), {7, 7, 120}, FLinearColor(.20f, .14f, .09f));
		for (int32 n = 0; n < 12; ++n)
		{
			if (Own.FRand() > Left + .3f) continue;
			const double X = -137 + n * 25.;
			Put({X, 0, 46}, FRotator(0, 24, n & 1 ? 38 : -38), {4, 4, 104}, Iron);
			Put({X, n & 1 ? 26. : -26., 46}, FRotator(0, n & 1 ? 30 : -30, 0), {5, 5, 62}, Iron);
		}
		for (int32 k = -1; k <= 1; ++k) Put({0, k * 24., 40 + (k == 0 ? 46. : 0)}, FRotator::ZeroRotator, {296, 3.5, 3.5}, Iron * 1.2f);
	}
}

void AZvAWorks::Tick(float Dt)
{
	Super::Tick(Dt);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	for (FNest& N : Nests)
	{
		N.Left = G->Units->CountGroup(N.Group);
		N.bGone = N.Left == 0;
		if (N.bGone) continue;
		const FVector Muzzle = N.P + FVector(0, 0, 118);
		if ((N.Look -= Dt) <= 0)
		{
			N.Look = .5f;
			// In the dark they only see what is nearly on them, unless a flare is up.
			const bool bBlind = G->Gunship->bOld && G->Weather.Flash() < .3f && !G->Fx->IsLit(N.P + FRotator(0, N.Yaw, 0).Vector() * 40 * M);
			N.Target = G->Units->Pick(Muzzle, 2.5 * M, bBlind ? NestRange * .35 : NestRange * (G->Gunship->bOld ? 1.3 : 1.), N.Yaw, NestArc);
		}
		const AZvAUnits::FUnit* T = N.Target ? G->Units->Units.FindByPredicate([&](const AZvAUnits::FUnit& U) { return U.Id == N.Target; }) : nullptr;
		if (!T) { N.Target = 0; N.Burst = FMath::Max(N.Burst, .5f); continue; }
		N.bContact = true;
		const double Want = (T->P - N.P).Rotation().Yaw, Off = FMath::FindDeltaAngleDegrees(N.Gun, Want);
		N.Gun += FMath::Clamp(Off, -90. * Dt, 90. * Dt);
		if (N.Rest > 0) { if ((N.Rest -= Dt) <= 0) N.Burst = FMath::FRandRange(.9f, 1.7f); continue; }
		if (FMath::Abs(Off) > 4) continue;
		if ((N.Burst -= Dt) <= 0) { N.Rest = FMath::FRandRange(.9f, 1.6f); continue; }
		if ((N.Next -= Dt) > 0) continue;
		N.Next = .13f;
		++N.Rounds;
		G->Units->ShootAt(Muzzle + FRotator(0, N.Gun, 0).Vector() * 110, N.Target, 12, .27f);
		G->Audio->PlaySparse(TEXT("gun25"), .13f, .1f, FMath::FRandRange(1.25f, 1.4f));
	}
	Held = HeldNow;
	HeldNow = 0;
	// When it is quiet, anyone near a broken fence puts it right.
	if ((MendIn -= Dt) <= 0)
	{
		MendIn += .5f;
		for (FZvABarrier& B : Barriers)
		{
			if (B.Hp >= B.MaxHp || !B.CanMend()) continue;
			bool bHands = false, bQuiet = true;
			for (const AZvAUnits::FUnit& U : G->Units->Units)
			{
				const double D = FVector::DistSquared2D(U.P, B.P);
				bHands |= U.IsFriendly() && D < FMath::Square(8 * M);
				if (U.IsZombie() && D < FMath::Square(24 * M)) { bQuiet = false; break; }
			}
			if (!bHands || !bQuiet) continue;
			const int32 Was = FMath::CeilToInt32(B.Hp / B.MaxHp * 6);
			if (B.Hp > 0) { B.Hp = FMath::Min(B.MaxHp, B.Hp + B.MaxHp * .02f); bStale |= FMath::CeilToInt32(B.Hp / B.MaxHp * 6) != Was; }
			else if ((B.Mend += .5f) >= 14)
			{
				B.Hp = B.MaxHp * .45f;
				B.P.Z = G->WorldGen->StandAt(B.P.X, B.P.Y);
				B.Mend = 0;
				++Mended;
				bStale = true;
			}
		}
	}
	Guns.Begin();
	for (const FNest& N : Nests)
	{
		const FRotator R(0, N.Gun, 0);
		const FLinearColor Iron(.05f, .055f, .05f);
		const float Hot = N.Target && N.Burst > 0 ? .75f : .3f, Dip = N.bGone ? -16 : 0;
		auto Put = [&](const FVector& L, const FRotator& Q, const FVector& S, const FLinearColor& C, float Heat) { Guns.Add(FTransform(R.Quaternion() * Q.Quaternion(), N.P + R.RotateVector(L), S / 100), C, Heat, 0); };
		Put({70, 0, 112}, FRotator(Dip, 0, 0), {86, 13, 17}, Iron, Hot);
		Put({148, 0, 114}, FRotator(Dip, 0, 0), {80, 6, 6}, Iron, Hot);
		Put({62, 22, 104}, FRotator::ZeroRotator, {28, 22, 22}, FLinearColor(.17f, .19f, .115f), .2f);
		Put({94, 0, 56}, FRotator(-24, 0, 0), {7, 7, 104}, Iron, .2f);
		for (int32 s = -1; s <= 1; s += 2) Put({48, s * 24., 56}, FRotator(24, 0, s * 20), {7, 7, 108}, Iron, .2f);
	}
	Guns.Flush();
	if (!bStale) return;
	bStale = false;
	Boxes.Begin();
	if (bBags) Walls.Begin();
	for (const FZvABarrier& B : Barriers) if (B.Hp > 0) Draw(B);
	for (const FZvADitch& D : Ditches)
	{
		const FVector2D Dir = (D.B - D.A).GetSafeNormal(), Side(-Dir.Y, Dir.X);
		const double Long = FVector2D::Distance(D.A, D.B), Yaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
		const AZvAWorld* World = G->WorldGen;
		FRandomStream Own(GetTypeHash(FIntPoint((int32)D.A.X, (int32)D.A.Y)));
		for (int32 i = 0; i < D.Fill.Num(); ++i)
		{
			auto At = [&](double L, double S) { const FVector2D P = D.A + Dir * FMath::Min((i + L) * FZvADitch::Bay, Long) + Side * S; return FVector(P, World->HeightAt(P.X, P.Y)); };
			if (D.bStakes)
				for (int32 k = 0; k < 4; ++k) { const FVector P = At((k + .5) / 4, k & 1 ? 45 : -45); Boxes.Add(FTransform(FRotator(Own.FRandRange(-9.f, 9.f), Yaw, k & 1 ? 32 : -32), P + FVector(0, 0, 45), FVector(.08, .08, 1.35)), FLinearColor(.30f, .22f, .13f), .15f, 0); }
			// Bodies, layer on layer
			const int32 N = FMath::RoundToInt32(D.Fill[i] / D.PerBody());
			for (int32 n = 0; n < FMath::Min(N, 12); ++n)
			{
				const FVector P = At(.1 + .8 * Own.FRand(), Own.FRandRange(-70.f, 70.f)) + FVector(0, 0, 18 + n * D.Depth * .065);
				const FQuat Q = FRotator(Own.FRandRange(-16.f, 16.f), Own.FRandRange(0.f, 360.f), Own.FRandRange(-20.f, 20.f)).Quaternion();
				const FLinearColor Shirt = FLinearColor(.16f, .15f, .12f) * Own.FRandRange(.6f, 1.5f);
				Boxes.Add(FTransform(Q, P, FVector(.75, .48, .28)), Shirt, .3f, 0);
				Boxes.Add(FTransform(Q, P + Q.RotateVector(FVector(-78, 8, 0)), FVector(.85, .34, .2)), FLinearColor(.08f, .08f, .10f), .3f, 0);
				Boxes.Add(FTransform(Q, P + Q.RotateVector(FVector(52, 0, 2)), FVector(.25)), FLinearColor(.22f, .24f, .17f), .32f, 0);
			}
		}
	}
	Boxes.Flush();
	if (bBags) Walls.Flush();
}
