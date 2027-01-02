// Sandbags, concrete blocks, barbed wire and machine gun nests.
#include "ZvAWorks.h"
#include "ZvAAudio.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"

FZvABarrier FZvABarrier::Make(EZvAWork Kind, const FVector& P, double Yaw)
{
	FZvABarrier B;
	B.Kind = Kind;
	B.P = P;
	B.Yaw = Yaw;
	B.H = Kind == EZvAWork::Bags ? FVector2D(105, 32) : Kind == EZvAWork::Block ? FVector2D(150, 34) : FVector2D(150, 60);
	B.Hp = B.MaxHp = Kind == EZvAWork::Bags ? 160.f : Kind == EZvAWork::Block ? 340.f : 70.f;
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

AZvAWorks::AZvAWorks()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AZvAWorks::Setup()
{
	Boxes.Init(this, ZvACube(), ZvAMaterial(TEXT("M_Inst")), 3600, true);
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
		if (B.Hp <= 0) Break(B, Step.GetSafeNormal2D() * 160);
		else if (FMath::CeilToInt32(B.Hp / B.MaxHp * 6) != Was) bStale = true;
	}
	return bMet;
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
		if (B.Hp <= 0) Break(B, ((B.P - P).GetSafeNormal2D() + FVector(0, 0, .6)) * Throw * Near);
	}
}

void AZvAWorks::Break(FZvABarrier& B, const FVector& Push)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	B.Hp = 0;
	bStale = true;
	++Broken;
	const FRotator R(0, B.Yaw, 0);
	if (B.Kind == EZvAWork::Block)
		for (int32 s = -1; s <= 1; s += 2) G->WorldGen->SpawnDebris(EZvAMat::Concrete, FTransform(R, B.P + R.RotateVector(FVector(s * 75, 0, 50))), FVector(140, 45, 80), Push + FVector(0, 0, 60), FLinearColor(.34f, .33f, .31f));
	else if (B.Kind == EZvAWork::Bags)
		for (int32 n = 0; n < 3; ++n) G->Fx->SmokePuff(B.P + R.RotateVector(FVector((n - 1) * 70., 0, 45)), FLinearColor(.42f, .36f, .25f), 120);
	G->Audio->PlaySparse(B.Kind == EZvAWork::Wire ? TEXT("hit_metal") : TEXT("debris_stone"), .3f, .4f, FMath::FRandRange(.8f, 1.1f));
}

void AZvAWorks::Draw(const FZvABarrier& B)
{
	const FRotator R(0, B.Yaw, 0);
	const float Left = B.Hp / B.MaxHp;
	FRandomStream Own(GetTypeHash(FIntPoint((int32)B.P.X, (int32)B.P.Y))); // the same pile every time it is drawn
	auto Put = [&](const FVector& L, const FRotator& Q, const FVector& S, const FLinearColor& C, float Heat = .15f) { Boxes.Add(FTransform(R.Quaternion() * Q.Quaternion(), B.P + R.RotateVector(L), S / 100), C, Heat, 0); };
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
	Boxes.Flush();
	if (bBags) Walls.Flush();
}
