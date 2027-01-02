#include "ZvAStreet.h"
#include "ZvAAudio.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvARides.h"
#include "ZvATerrain.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"

#include "ZvAThings.inl"

static constexpr double PickLong = 300; // one length of picket fence

AZvAStreet::AZvAStreet()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AZvAStreet::Setup()
{
	Boxes.Init(this, ZvACube(), ZvAMaterial(TEXT("M_Inst")), 9500, true);
	Wires.Init(this, ZvACube(), ZvAMaterial(TEXT("M_Inst")), 1400, false);
	if (FParse::Param(FCommandLine::Get(), TEXT("ZvANoStreet"))) return; // to measure what it costs
	FParse::Value(FCommandLine::Get(), TEXT("ZvAFell="), FellAt);
	AZvAWorld* World = AZvAGameMode::Get(this)->WorldGen;
	for (const AZvAWorld::FStreet& S : World->Streets)
	{
		Poles(S.A, S.B, S.Off, S.bDead);
		if (S.bDead) continue;
		// Rubbish blown along the road
		for (double D = 0; D < FVector2D::Distance(S.A, S.B); D += Rng.FRandRange(5.f, 13.f) * M) Place(Rng.FRand() < .8f ? EZvAProp::Paper : EZvAProp::Bag, S.A + (S.B - S.A).GetSafeNormal() * D + FVector2D(Rng.FRandRange(-6.f, 6.f), Rng.FRandRange(-6.f, 6.f)) * M, Rng.FRandRange(0.f, 360.f));
	}
	for (const AZvAWorld::FLot& L : World->Lots)
	{
		const FVector2D Out(FMath::Cos(FMath::DegreesToRadians(L.Yaw)), FMath::Sin(FMath::DegreesToRadians(L.Yaw))), Side(-Out.Y, Out.X); // Out points at the road
		auto At = [&](double F, double S) { return L.P + Out * F * M + Side * S * M; };
		if (Rng.FRand() < .8f) Place(EZvAProp::Mailbox, At(1.2, -2.6), L.Yaw);
		const int32 Cans = Rng.RandRange(0, 2);
		for (int32 n = 0; n < Cans; ++n) Place(EZvAProp::Can, At(.6, 3.4 + n * .95), L.Yaw + Rng.FRandRange(-20.f, 20.f));
		for (int32 n = Rng.RandRange(0, 3); n > 0; --n) Place(EZvAProp::Bag, At(Rng.FRandRange(-.4f, 1.6f), 3 + Rng.FRandRange(0.f, 3.5f)), Rng.FRandRange(0.f, 360.f));
		for (int32 n = Rng.RandRange(1, 4); n > 0; --n) Place(EZvAProp::Paper, At(Rng.FRandRange(-6.f, 5.f), Rng.FRandRange(-9.f, 9.f)), Rng.FRandRange(0.f, 360.f));
		const float K = Rng.FRand();
		if (K < .28f) Place(EZvAProp::Bike, At(-2.2, Rng.FRandRange(-6.f, 6.f)), Rng.FRandRange(0.f, 360.f));
		else if (K < .38f) Place(EZvAProp::Moto, At(-1.5, 5.5), L.Yaw + 180 + Rng.FRandRange(-25.f, 25.f));
		else if (K < .46f) Place(EZvAProp::Tyres, At(-3, 7), 0);
		if (L.bFence)
			for (double S = -L.Half; S < L.Half - .5; S += PickLong / M)
				if (FMath::Abs(S + 1.5) > 2 && Rng.FRand() < .84f) Place(EZvAProp::Picket, At(-.4, S + 1.5), L.Yaw + 90);
	}
	for (const AZvAWorld::FThing& T : World->Things) Place(T.Kind, T.P, T.Yaw);
	for (const FVector2D& P : World->Piles) Place(EZvAProp::Pile, P, Rng.FRandRange(0.f, 360.f));
	UE_LOG(LogZvA, Display, TEXT("ZVA_STREET %d poles on %d lines, %d props, %d boxes"), AllPoles.Num(), Power.Num(), Props.Num(), BoxesIn());
}

int32 AZvAStreet::BoxesIn() const
{
	int32 N = AllPoles.Num() * 3;
	for (const FProp& K : Props) N += K.Kind >= EZvAProp::PhoneBox ? ThingKind(K.Kind).Boxes.Num() : K.Kind == EZvAProp::Picket ? 9 : 6;
	return N;
}

void AZvAStreet::Place(EZvAProp Kind, const FVector2D& P, double Yaw)
{
	const AZvAWorld* World = AZvAGameMode::Get(this)->WorldGen;
	if (World->IsBlocked(FVector(P, 0)) || World->Terrain->WaterAt(P.X, P.Y) > AZvATerrain::NoWater || Props.Num() >= 1700) return;
	if (Kind >= EZvAProp::PhoneBox)
	{
		const FThingKind& T = ThingKind(Kind);
		if (T.Side > 60) for (int32 k = 0; k < 4; ++k) if (World->IsBlocked(FVector(P, 0) + FRotator(0, k * 90 + Yaw, 0).Vector() * 170)) return;
		Props.Add({Kind, FVector(P, World->StandAt(P.X, P.Y)), Yaw, T.Hp, T.Cols[Rng.RandRange(0, T.Cols.Num() - 1)] * Rng.FRandRange(.82f, 1.12f), T.bTips && Rng.FRand() < .16f});
		bStale = true;
		return;
	}
	static const float Hp[] = {30, 22, 8, 26, 60, 24, 1e9f, 90, 160};
	static_assert(UE_ARRAY_COUNT(Hp) == (int32)EZvAProp::PhoneBox);
	static const FLinearColor Cans[] = {{.10f, .17f, .11f}, {.25f, .26f, .27f}, {.08f, .12f, .22f}}, Bikes[] = {{.40f, .05f, .04f}, {.05f, .16f, .38f}, {.45f, .33f, .05f}, {.07f, .07f, .07f}};
	FLinearColor C(.45f, .44f, .41f);
	if (Kind == EZvAProp::Can) C = Cans[Rng.RandRange(0, 2)];
	else if (Kind == EZvAProp::Bag) C = FLinearColor(.035f, .037f, .04f);
	else if (Kind == EZvAProp::Bike || Kind == EZvAProp::Moto) C = Bikes[Rng.RandRange(0, 3)];
	else if (Kind == EZvAProp::Mailbox) C = Rng.FRand() < .7f ? FLinearColor(.30f, .31f, .33f) : FLinearColor(.12f, .20f, .34f);
	else if (Kind == EZvAProp::Paper) C = Rng.FRand() < .5f ? FLinearColor(.5f, .49f, .44f) : FLinearColor(.30f, .22f, .13f);
	const bool bDown = Kind != EZvAProp::Picket && Kind != EZvAProp::Pile ? Rng.FRand() < .35f : Rng.FRand() < .1f;
	Props.Add({Kind, FVector(P, World->StandAt(P.X, P.Y)), Yaw, Hp[(int32)Kind], C * Rng.FRandRange(.8f, 1.15f), bDown});
	bStale = true;
}

void AZvAStreet::Poles(const FVector2D& A, const FVector2D& B, double Off, bool bDead)
{
	const AZvAWorld* World = AZvAGameMode::Get(this)->WorldGen;
	const FVector2D D = (B - A).GetSafeNormal(), Side(-D.Y, D.X);
	const double Long = FVector2D::Distance(A, B), Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	constexpr double Gap = 30 * M;
	const int32 Line = Power.Add(bDead ? 0 : -1);
	int32 Was = -1;
	for (double s = 6 * M; s < Long; s += Gap)
		for (const double Nudge : {0., 3., -3., 6., -6.})
		{
			const FVector2D P = A + D * (s + Nudge * M) + Side * Off;
			if (World->IsBlocked(FVector(P, 0)) || World->Terrain->SurfaceAt(FVector(P, 0)) == EZvASurf::Cement || World->Terrain->WaterAt(P.X, P.Y) > AZvATerrain::NoWater) continue;
			const int32 I = AllPoles.Add({FVector(P, World->HeightAt(P.X, P.Y)), Yaw, 70, Line, -1, false, AllPoles.Num() % 4 == 1, true});
			if (Was >= 0 && FVector::Dist2D(AllPoles[Was].P, AllPoles[I].P) < Gap * 1.6) { AllPoles[Was].Next = I; AllPoles[Was].bWire = true; }
			Was = I;
			break;
		}
	bStale = bWireStale = true;
}

FVector AZvAStreet::TopOf(const FPole& K, int32 Wire) const
{
	return K.P + FRotator(0, K.Yaw, 0).RotateVector(FVector(0, (Wire - 1) * 95., Tall - 20));
}

void AZvAStreet::Snap(int32 I)
{
	FPole& A = AllPoles[I];
	if (!A.bWire) return;
	A.bWire = false;
	bWireStale = true;
	++Snapped;
	const FPole& B = AllPoles[A.Next];
	if (Power[A.Line] < -.5f) Power[A.Line] = PowerFor;
	AZvAGameMode* G = AZvAGameMode::Get(this);
	for (int32 s = 0; s < 2; ++s)
	{
		const FPole &Here = s ? B : A, &There = s ? A : B;
		const FVector Dir = (There.P - Here.P).GetSafeNormal2D();
		const double Long = FMath::Min(FVector::Dist2D(A.P, B.P) * .42, 11. * M);
		FVector P = Here.P + Dir * Long + FVector(-Dir.Y, Dir.X, 0) * Rng.FRandRange(-250.f, 250.f);
		P.Z = G->WorldGen->StandAt(P.X, P.Y) + 12;
		// If its own pole is down too, the wire just lies there, joined to nothing.
		Ends.Add({P, Here.bUp ? TopOf(Here, 1) : Here.P + FVector(0, 0, 20), A.Line, Here.bUp && Power[A.Line] > 0 && HotEnds() < MaxHot, 0});
	}
	G->Sound(G->Audio && G->Audio->Has(TEXT("power_snap")) ? TEXT("power_snap") : TEXT("hit_metal"), .9f, Rng.FRandRange(.9f, 1.1f));
}

void AZvAStreet::Topple(int32 I, const FVector& Push)
{
	FPole& K = AllPoles[I];
	if (!K.bUp) return;
	K.bUp = false;
	K.Hp = 0;
	bStale = true;
	for (FLive& E : Ends) if (E.bHot && FVector::DistSquared(E.Top, TopOf(K, 1)) < 100) E.bHot = false; // it hung from here
	Snap(I);
	for (int32 k = 0; k < AllPoles.Num(); ++k) if (AllPoles[k].Next == I) Snap(k);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FQuat Lean = FQuat(FVector::UpVector ^ Push.GetSafeNormal2D(), .22);
	G->WorldGen->SpawnDebris(EZvAMat::Wood, FTransform(Lean, K.P + Lean.RotateVector(FVector(0, 0, Tall / 2 + 60))), FVector(26, 26, Tall - 120), Push * .5 + FVector(0, 0, 30), FLinearColor(.16f, .115f, .075f), 260);
	G->Fx->Shards(K.P + FVector(0, 0, 90), Push * .6 + FVector(0, 0, 200), FLinearColor(.34f, .25f, .15f), true, 8);
	if (K.bBox) { G->Fx->AddFire(K.P, .5f, 14); ++Lit; }
}

void AZvAStreet::Fell(const FVector& P)
{
	int32 Best = -1;
	double D = 1e18;
	for (int32 i = 0; i < AllPoles.Num(); ++i) if (const double E = FVector::DistSquared2D(AllPoles[i].P, P); AllPoles[i].bUp && E < D) { D = E; Best = i; }
	if (Best >= 0) Topple(Best, FVector(0, 150, 0));
}

void AZvAStreet::Smash(FProp& K, const FVector& Push)
{
	AZvAFx* Fx = AZvAGameMode::Get(this)->Fx;
	K.Hp = 0;
	++PropsBroken;
	bStale = true;
	const FVector Mid = K.P + FVector(0, 0, 50);
	auto Bit = [&](const FVector& Size, float Mass) { Fx->Shard(FTransform(FRotator(0, K.Yaw, 0), Mid), Size, Push * Rng.FRandRange(.7f, 1.3f) + FVector(0, 0, 160), K.Col, Mass, (uint8)EZvAMat::Metal); };
	switch (K.Kind)
	{
	case EZvAProp::Mailbox: Bit({48, 20, 24}, 4); Fx->Shards(Mid, Push, FLinearColor(.3f, .22f, .13f), true, 3); break;
	case EZvAProp::Can: Bit({56, 56, 84}, 9); Bit({60, 60, 5}, 2); break;
	case EZvAProp::Bike: Bit({58, 5, 58}, 3); Bit({58, 5, 58}, 3); Bit({90, 5, 40}, 5); break;
	case EZvAProp::Moto: Bit({62, 14, 62}, 12); Bit({110, 34, 52}, 40); Fx->AddFire(K.P, .35f, 9); ++Lit; break;
	case EZvAProp::Picket: Fx->Shards(Mid, Push, FLinearColor(.5f, .49f, .45f), true, 6); break;
	case EZvAProp::Tyres: for (int32 n = 0; n < 3; ++n) Bit({64, 64, 20}, 9); break;
	case EZvAProp::Bag: case EZvAProp::Paper: case EZvAProp::Pile: Fx->Shards(Mid, Push, K.Col * 2, false, 5); break;
	default:
	{
		// Its three biggest pieces fly, and splinters.
		TArray<FThingBox> Big = ThingKind(K.Kind).Boxes;
		Big.Sort([](const FThingBox& A, const FThingBox& B) { return A.S.X * A.S.Y * A.S.Z > B.S.X * B.S.Y * B.S.Z; });
		const FQuat Q = FRotator(0, K.Yaw, 0).Quaternion();
		const bool bHard = K.Kind == EZvAProp::Barrier || K.Kind == EZvAProp::Hedgehog || K.Kind == EZvAProp::Pipes;
		for (int32 n = 0; n < FMath::Min(3, Big.Num()); ++n) Fx->Shard(FTransform(Q * Big[n].R.Quaternion(), K.P + Q.RotateVector(Big[n].L)), Big[n].S * .8, Push * (bHard ? .3 : 1) * Rng.FRandRange(.6f, 1.2f) + FVector(0, 0, 130), Big[n].bTint ? K.Col : Big[n].C, bHard ? 220 : 14, (uint8)EZvAMat::Metal);
		Fx->Shards(Mid, Push, K.Col, K.Kind != EZvAProp::PhoneBox, 6);
		if (K.Kind == EZvAProp::Hay || (K.Kind == EZvAProp::Drum && Rng.FRand() < .3f)) { Fx->AddFire(K.P, K.Kind == EZvAProp::Hay ? .8f : .6f, 12); ++Lit; }
	}
	}
}

void AZvAStreet::Blast(const FVector& P, double Radius, float Dmg, float Throw)
{
	if (Radius <= 0) return;
	for (FProp& K : Props)
	{
		const double D = FVector::Dist(P, K.P + FVector(0, 0, 50));
		if (K.Hp <= 0 || D > Radius) continue;
		const double Near = 1 - D / Radius;
		if (K.Kind == EZvAProp::Paper) { if (Near > .3) { K.Hp = 0; bStale = true; } continue; }
		K.Hp -= Dmg * (float)FMath::Pow(Near, 1.3);
		const FVector Push = ((K.P - P).GetSafeNormal2D() + FVector(0, 0, .5)) * Throw * Near;
		if (K.Hp <= 0) Smash(K, Push); else if (!K.bDown) { K.bDown = true; bStale = true; }
	}
	for (int32 i = 0; i < AllPoles.Num(); ++i)
	{
		if (AllPoles[i].bUp)
		{
			const double D = FVector::Dist(P, FMath::ClosestPointOnSegment(P, AllPoles[i].P, AllPoles[i].P + FVector(0, 0, Tall)));
			if (D < Radius && (AllPoles[i].Hp -= Dmg * (float)(1 - D / Radius)) <= 0) Topple(i, (AllPoles[i].P - P).GetSafeNormal2D() * FMath::Max(Throw * (1 - D / Radius), 120.));
		}
		const FPole& A = AllPoles[i];
		if (A.bWire && Dmg > 60 && FVector::Dist(P, FMath::ClosestPointOnSegment(P, TopOf(A, 1), TopOf(AllPoles[A.Next], 1))) < Radius * .5) Snap(i);
	}
}

void AZvAStreet::Tick(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (!G || (!Props.Num() && !AllPoles.Num())) return;
	FZvATimer Timer(TEXT("street"));
	Clock += Dt;
	for (float& L : Power) if (L > 0 && (L -= Dt) <= 0) { L = 0; bWireStale = true; G->Sound(TEXT("click"), .5f); }

	const float Rain = G->Weather.Now.Rain;
	ShockIn -= Dt;
	FireIn -= Dt;
	BuzzIn -= Dt;
	const bool bShock = ShockIn <= 0;
	if (bShock) ShockIn = .15f;
	bool bAny = false;
	for (FLive& E : Ends)
	{
		if (!E.bHot || Power[E.Line] <= 0) continue;
		bAny = true;
		// Sparks that jump and go out. Each end flickers in its own time.
		if ((E.Zap -= Dt) <= 0)
		{
			E.Zap = Rng.FRandRange(.05f, .32f);
			const FLinearColor Blue(.55f, .75f, 1.f);
			for (int32 n = Rng.RandRange(2, 5); n > 0; --n)
			{
				FVector Dir = Rng.GetUnitVector();
				Dir.Z = FMath::Abs(Dir.Z);
				const FVector Mid = E.P + Dir * Rng.FRandRange(30.f, 110.f);
				G->Fx->Streak(E.P, Mid, 5, Blue, 9, .07f);
				G->Fx->Streak(Mid, Mid + (Dir + Rng.GetUnitVector() * .8) * 70, 4, Blue, 9, .07f);
			}
			if (Rng.FRand() < .25f) G->Fx->Streak(E.P, E.P + FVector(Rng.FRandRange(-160.f, 160.f), Rng.FRandRange(-160.f, 160.f), 10), 6, FLinearColor(1.f, .7f, .3f), 8, .2f);
		}
		if (bShock)
		{
			const double R = Reach(Rain);
			const FIntPoint Hit = G->Units->Shock(E.P, R);
			if (Hit.X + Hit.Y)
			{
				LastShock = E.P;
				Shocked += Hit.X;
				ShockedOurs += Hit.Y;
				for (int32 n = 0; n < 5; ++n) { const FVector Q = E.P + FVector(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f), .5) * R * .8; G->Fx->Streak(E.P, Q, 9, FLinearColor(.6f, .8f, 1.f), 12, .12f); }
				G->Sound(G->Audio && G->Audio->Has(TEXT("power_zap")) ? TEXT("power_zap") : TEXT("squelch"), .6f, Rng.FRandRange(.8f, 1.2f));
			}
		}
		if (FireIn <= 0 && Rng.FRand() < .3f && Rain < .4f && G->Fx->LiveFires() < 9) { G->Fx->AddFire(E.P + FVector(Rng.FRandRange(-150.f, 150.f), Rng.FRandRange(-150.f, 150.f), 0), .45f, 12); ++Lit; }
	}
	if (FireIn <= 0) FireIn = 3.5f;
	if (bAny && BuzzIn <= 0) { BuzzIn = .9f; G->Sound(G->Audio && G->Audio->Has(TEXT("power_zap")) ? TEXT("power_zap") : TEXT("ignite"), .18f, Rng.FRandRange(1.3f, 1.7f)); }

	// Rubbish heaps and houses that have been burning for days
	if ((SmokeIn -= Dt) <= 0)
	{
		SmokeIn = 12;
		Glows.Reset();
		int32 Smokes = 0;
		for (int32 i = 0; i < Props.Num(); ++i) if (Props[i].Kind == EZvAProp::Pile && Props[i].Hp > 0) { Glows.Add(FVector4(Props[i].P.X, Props[i].P.Y, Props[i].P.Z + 45, i * 1.7)); if (++Smokes <= 4) G->Fx->AddSmolder(Props[i].P, .5f, 30); }
		const TArray<FVector2D>& Embers = G->WorldGen->Embers;
		for (int32 i = 0; i < FMath::Min(Embers.Num(), 7); ++i) G->Fx->AddSmolder(FVector(Embers[i], G->WorldGen->HeightAt(Embers[i].X, Embers[i].Y) + 120), .9f, 30);
	}
	// -ZvAFell=T: breaks the pole nearest to -ZvAGaze at that second, for pictures and tests
	if (FellAt > 0 && Clock > FellAt)
	{
		FVector At = FVector::ZeroVector;
		FParse::Value(FCommandLine::Get(), TEXT("ZvAGaze="), At.X);
		FParse::Value(FCommandLine::Get(), TEXT("ZvAGazeY="), At.Y);
		FellAt = -1;
		Fell(At * M);
	}

	// The dead walk straight through a garden fence and kick the cans over. A few are looked at each frame.
	const int32 Few = FMath::Min(Props.Num(), 32);
	for (int32 n = 0; n < Few; ++n)
	{
		FProp& K = Props[NextProp = (NextProp + 1) % Props.Num()];
		if (K.Hp <= 0 || K.bDown || K.Kind == EZvAProp::Pile || K.Kind == EZvAProp::Tyres || K.Kind == EZvAProp::Paper) continue;
		// A moving vehicle goes straight over it.
		for (const AZvARides::FRide& V : G->Rides->Rides) if (V.V.SizeSquared2D() > 1e4 && FVector::DistSquared2D(V.P, K.P) < FMath::Square(2.4 * M)) { Smash(K, V.V * .5); break; }
		if (K.Hp <= 0 || (K.Kind >= EZvAProp::PhoneBox && !ThingKind(K.Kind).bTips)) continue;
		const double R = K.Kind == EZvAProp::Picket ? 1.6 * M : .9 * M;
		for (const AZvAUnits::FUnit& U : G->Units->Units) if (U.IsZombie() && FVector::DistSquared2D(U.P, K.P) < R * R) { K.bDown = true; bStale = true; break; }
	}
	// A brute does not walk round a pole.
	if (bShock)
		for (const AZvAUnits::FUnit& U : G->Units->Units)
		{
			if (U.Type != EZvAUnit::Brute) continue;
			for (int32 i = 0; i < AllPoles.Num(); ++i) if (AllPoles[i].bUp && FVector::DistSquared2D(AllPoles[i].P, U.P) < FMath::Square(2.6 * M)) { const FVector Push = (AllPoles[i].P - U.P).GetSafeNormal2D() * 260; G->Sound(TEXT("hit_wood"), .8f); Topple(i, Push); ++Shoved; break; }
		}
	if ((DrawIn -= Dt) > 0) return;
	DrawIn = .25f;
	if (bStale) Draw();
	if (bWireStale) DrawWires();
}

void AZvAStreet::Draw()
{
	bStale = false;
	Boxes.Begin();
	for (const FPole& K : AllPoles)
	{
		const FRotator R(0, K.Yaw, 0);
		const FLinearColor Wood(.16f, .115f, .075f);
		if (!K.bUp) { Boxes.Add(FTransform(R, K.P + FVector(0, 0, 45), FVector(.26, .26, .9)), Wood * 1.3f, .16f, 0); continue; }
		Boxes.Add(FTransform(R, K.P + FVector(0, 0, Tall / 2), FVector(.26, .26, Tall / 100)), Wood, .16f, 0);
		Boxes.Add(FTransform(R, K.P + FVector(0, 0, Tall - 50), FVector(.14, 2.3, .16)), Wood * .9f, .16f, 0);
		if (K.bBox) Boxes.Add(FTransform(R, K.P + R.RotateVector(FVector(38, 0, Tall - 190)), FVector(.5, .5, .95)), FLinearColor(.28f, .30f, .30f), .34f, 0);
	}
	for (const FProp& K : Props)
	{
		if (K.Hp <= 0) continue;
		const FQuat Q = FRotator(0, K.Yaw, 0).Quaternion();
		auto Put = [&](const FVector& L, const FRotator& T, const FVector& S, const FLinearColor& C, float Heat = .16f) { Boxes.Add(FTransform(Q * T.Quaternion(), K.P + Q.RotateVector(L), S / 100), C, Heat, 0); };
		// Knocked over: the whole thing on its side
		auto Lie = [&](const FVector& L, const FRotator& T, const FVector& S, const FLinearColor& C, double Up) { const FQuat F = FRotator(0, 0, 90).Quaternion(); Boxes.Add(FTransform(Q * F * T.Quaternion(), K.P + Q.RotateVector(F.RotateVector(L) + FVector(0, 0, Up)), S / 100), C, .16f, 0); };
		auto Both = [&](const FVector& L, const FRotator& T, const FVector& S, const FLinearColor& C, double Up) { if (K.bDown) Lie(L, T, S, C, Up); else Put(L, T, S, C); };
		const FLinearColor Dark(.03f, .03f, .032f);
		switch (K.Kind)
		{
		case EZvAProp::Mailbox:
			Both({0, 0, 52}, FRotator::ZeroRotator, {10, 10, 104}, FLinearColor(.24f, .17f, .10f), 10);
			Both({0, 0, 116}, FRotator::ZeroRotator, {52, 24, 26}, K.Col, 12);
			Both({8, 15, 128}, FRotator::ZeroRotator, {5, 4, 22}, FLinearColor(.5f, .04f, .03f), 12);
			break;
		case EZvAProp::Can:
			Both({0, 0, 44}, FRotator(0, 20, 0), {58, 58, 88}, K.Col, 29);
			Both({0, 0, 91}, FRotator(0, 20, 0), {66, 66, 7}, K.Col * 1.25f, 33);
			break;
		case EZvAProp::Bag:
			Put({0, 0, 22}, FRotator(10, 0, 8), {62, 52, 46}, K.Col);
			break;
		case EZvAProp::Bike:
			for (int32 s = -1; s <= 1; s += 2) for (int32 k = 0; k < 2; ++k) Both({s * 52., 0, 33}, FRotator(k * 45, 0, 0), {60, 4, 60}, Dark * 2, 5);
			Both({0, 0, 62}, FRotator::ZeroRotator, {76, 6, 6}, K.Col, 5);
			Both({-8, 0, 46}, FRotator(40, 0, 0), {62, 6, 6}, K.Col, 5);
			Both({-26, 0, 84}, FRotator::ZeroRotator, {26, 13, 6}, Dark, 5);
			Both({42, 0, 92}, FRotator::ZeroRotator, {6, 50, 5}, Dark, 5);
			break;
		case EZvAProp::Moto:
			for (int32 s = -1; s <= 1; s += 2) for (int32 k = 0; k < 2; ++k) Both({s * 70., 0, 33}, FRotator(k * 45, 0, 0), {62, 15, 62}, Dark, 22);
			Both({0, 0, 48}, FRotator::ZeroRotator, {78, 34, 42}, FLinearColor(.2f, .2f, .21f), 22);
			Both({22, 0, 84}, FRotator(-6, 0, 0), {62, 34, 28}, K.Col, 22);
			Both({-42, 0, 84}, FRotator(6, 0, 0), {72, 32, 12}, Dark, 22);
			Both({60, 0, 106}, FRotator::ZeroRotator, {8, 76, 7}, Dark * 2, 22);
			break;
		case EZvAProp::Picket:
		{
			const double Tip = K.bDown ? 78 : 0;
			const FQuat F = Q * FRotator(0, 0, Tip).Quaternion();
			auto Pale = [&](const FVector& L, const FVector& S) { Boxes.Add(FTransform(F, K.P + FVector(0, 0, 4) + F.RotateVector(L), S / 100), K.Col * 1.1f, .2f, 0); };
			for (int32 n = 0; n < 7; ++n) Pale({-129 + n * 43., 0, 52}, {14, 4, 104});
			for (const double Z : {30., 78.}) Pale({0, 5, Z}, {PickLong, 5, 9});
			break;
		}
		case EZvAProp::Paper:
			Put({0, 0, 5}, FRotator(3, 0, 4), {78, 56, 3}, K.Col);
			Put({95, 60, 5}, FRotator(-4, 50, 0), {52, 38, 3}, K.Col * .8f);
			Put({-60, 90, 7}, FRotator(8, 120, 5), {44, 40, 9}, K.Col * .6f);
			break;
		case EZvAProp::Tyres:
			for (int32 n = 0; n < 4; ++n) for (int32 k = 0; k < 2; ++k) Put({n * 4. - 6, n & 1 ? 5. : -4., 12 + n * 23.}, FRotator(0, k * 45, 0), {62, 62, 21}, Dark);
			break;
		case EZvAProp::Pile:
			Put({0, 0, 18}, FRotator(4, 0, 3), {230, 200, 44}, Dark * 1.6f, .55f);
			Put({-40, 30, 44}, FRotator(20, 30, 8), {120, 80, 40}, FLinearColor(.10f, .07f, .05f), .7f);
			Put({50, -30, 50}, FRotator(-25, 70, 0), {150, 12, 9}, FLinearColor(.08f, .055f, .04f), .7f);
			Put({10, 50, 42}, FRotator(30, 130, 0), {130, 12, 9}, FLinearColor(.08f, .055f, .04f), .7f);
			break;
		default: for (const FThingBox& B : ThingKind(K.Kind).Boxes) Both(B.L, B.R, B.S, B.bTint ? K.Col : B.C, ThingKind(K.Kind).Side); break;
		}
	}
	Boxes.Flush();
}

void AZvAStreet::DrawWires()
{
	bWireStale = false;
	Wires.Begin();
	const FLinearColor Black(.02f, .02f, .022f);
	auto Seg = [&](const FVector& A, const FVector& B, double W, float Heat) { Wires.Add(FTransform((B - A).ToOrientationQuat(), (A + B) / 2, FVector(FVector::Dist(A, B), W, W) / 100), Black, Heat, 0); };
	for (const FPole& K : AllPoles)
	{
		if (!K.bWire) continue;
		const FPole& N = AllPoles[K.Next];
		const double Long = FVector::Dist2D(K.P, N.P);
		for (int32 w = 0; w < 3; ++w)
		{
			const FVector A = TopOf(K, w), B = TopOf(N, w);
			FVector Was = A;
			for (int32 i = 1; i <= 5; ++i) { const FVector P = FMath::Lerp(A, B, i / 5.) + FVector(0, 0, Sag(i / 5., Long)); Seg(Was, P, 6, .2f); Was = P; }
		}
	}
	for (const FLive& E : Ends)
	{
		// Down from the pole to the ground, then along it to the loose end
		const bool bHot = E.bHot && Power[E.Line] > 0;
		const FVector Mid = FMath::Lerp(E.Top, E.P, .45), Low(Mid.X, Mid.Y, E.P.Z);
		Seg(E.Top, FMath::Lerp(E.Top, Low, .5) + (E.Top - Low).GetSafeNormal2D() * 60, 7, bHot ? .8f : .2f);
		Seg(FMath::Lerp(E.Top, Low, .5) + (E.Top - Low).GetSafeNormal2D() * 60, Low, 7, bHot ? .8f : .2f);
		Seg(Low, E.P, 7, bHot ? .9f : .2f);
	}
	Wires.Flush();
}
