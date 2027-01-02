// The five missions built round a landmark. Each has one rule of its own:
// Giza, a dust storm halfway; the Great Wall, breaches to close; Tibet, snow to bring down; Sydney, a ferry to sink; Seattle, an elevator that needs power.
#include "ZvAMission.h"
#include "ZvAAudio.h"
#include "ZvABoat.h"
#include "ZvACities.h"
#include "ZvACombat.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvARides.h"
#include "ZvATerrain.h"
#include "ZvAWorks.h"

static const FLinearColor MkAmber(1.f, .72f, .2f), MkRed(1.f, .25f, .18f), MkGreen(.35f, 1.f, .5f), MkBlue(.3f, .7f, 1.f);
static FVector Pt(double X, double Y) { return FVector(X, Y, 0) * M; }
static const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;

static FVector Above(const AZvAWorld* W, const FVector& P, double Up) { return FVector(P.X, P.Y, W->HeightAt(P.X, P.Y) + Up); }

void AZvAMission::Bring(const TCHAR* Line, int32 N, double X, double Y, double Spread)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (Line) Say({Line});
	const FVector C = G->WorldGen->FindOpen(Pt(X, Y), 0, 6 * M);
	for (int32 i = 0; i < N; ++i) if (G->Units->Spawn(EZvAUnit::Civilian, G->WorldGen->FindOpen(C, 0, Spread * M), 11, false, 1)) ++CivTotal;
}

bool AZvAMission::EndFar(int32 Left, int32 MaxLost, float Health, const TCHAR* Well, const TCHAR* Badly, const TCHAR* Last)
{
	AZvAUnits* U = AZvAGameMode::Get(this)->Units;
	U->CiviliansLost += Left;
	if (Casualties() >= MaxLost) { Fail(TEXT("Too many people were left behind")); return false; }
	Finish((float)U->CiviliansSaved / FMath::Max(CivTotal, 1), Health);
	Go(EZvAPhase::Debrief);
	Say({U->CiviliansSaved >= CivTotal * .8f ? Well : Badly, Last});
	return true;
}

void AZvAMission::StartFar()
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAWorld* World = G->WorldGen;
	AZvAUnits* U = G->Units;
	AZvAWorks* Wk = G->Works;
	AZvARides* Rd = G->Rides;
	U->TurnGoal = 1;
	CivTotal = AtDoor = Shut = Cleared = 0;
	Work = CarIn = 0;
	UpTop = 0;
	bTrucksOff = false;
	SpanAt = 0;
	Boats.Reset();
	Silent = nullptr;
	switch ((EZvAJob)Index)
	{
	case EZvAJob::Giza:
		World->SetGoal(1, FVector::ZeroVector, 9 * M);
		World->SetGoal(2, Pt(138, 64), 6 * M);
		World->Fortify(World->Sphinx, 2.5f);
		Sites.Add({TEXT("CAMP"), FVector::ZeroVector, 100, -1, 1, 10 * M});
		Sites.Add({TEXT("SPHINX"), World->Buildings[World->Sphinx].Centre, 100, World->Sphinx, 2, 24 * M});
		AddSquad(Locals(), Pt(14, -2), Pt(26, -2), 1, 10);
		AddSquad(TEXT("ANVIL"), Pt(112, 54), Pt(128, 54), 2, 8);
		Wk->AddNest(Pt(34, -12), 0);
		Wk->AddNest(Pt(30, 30), 30);
		Wk->Line(EZvAWork::Bags, Pt(40, -6), Pt(40, 6));
		Wk->Dig(Pt(56, -40), Pt(56, 0), true);
		Wk->Dig(Pt(56, 32), Pt(56, 70), true);
		Rd->StartConvoy({FVector2D(70, 12) * M, FVector2D(-60, 22) * M, FVector2D(-128, 130) * M, FVector2D(-300, 205) * M}, {EZvARide::ArmyTruck, EZvARide::ArmyTruck, EZvARide::ArmyTruck, EZvARide::ArmyTruck}, 60 * M);
		Rd->StopAt = 69 * M;
		Say({TEXT("GIZ_001"), TEXT("GIZ_002"), TEXT("GIZ_003"), TEXT("GIZ_004")});
		break;
	case EZvAJob::Wall:
		World->SetGoal(1, Pt(0, 118), 9 * M);
		World->SetGoal(2, World->Avenues[0].At + Pt(0, 7), 6 * M);
		Sites.Add({TEXT("VILLAGE"), Pt(0, 118), 100, -1, 1, 10 * M});
		CivTotal = 30;
		AddSquad(Locals(), Pt(-120, 40), World->Avenues[0].At + Pt(0, 9), 2, 14);
		AddSquad(TEXT("ANVIL"), Pt(8, 92), Pt(4, 82), 1, 8);
		for (int32 s = -1; s <= 1; s += 2) Wk->AddNest(Pt(s * 40, 92), -90);
		Wk->Line(EZvAWork::Bags, Pt(-14, 72), Pt(14, 72));
		Wk->Fence(Pt(-90, 84), Pt(90, 84), Pt(0, 70), Pt(0, 96));
		Say({TEXT("WAL_001"), TEXT("WAL_002"), TEXT("WAL_003"), TEXT("WAL_004")});
		break;
	case EZvAJob::Tibet:
		World->SetGoal(1, AZvAWorld::LiftAt(), 6 * M);
		World->SetGoal(2, Pt(0, -60), 6 * M);
		World->Fortify(World->Temple, 3);
		U->bOpen[1] = false;
		Sites.Add({TEXT("MONASTERY"), World->Buildings[World->Temple].Centre, 100, World->Temple, 2, 30 * M});
		AddSquad(Locals(), Pt(50, 40), Pt(46, 52), 1, 10);
		AddSquad(TEXT("ANVIL"), Pt(8, -46), Pt(-8, -40), 2, 8);
		Wk->AddNest(Pt(84, 46), 0);
		Wk->Line(EZvAWork::Bags, Pt(94, 36), Pt(94, 62));
		Say({TEXT("TIB_001"), TEXT("TIB_002"), TEXT("TIB_003"), TEXT("TIB_004")});
		break;
	case EZvAJob::Sydney:
		World->SetGoal(1, AZvAWorld::WharfAt(), 6 * M);
		World->SetGoal(2, Pt(-20, 2), 6 * M);
		World->Fortify(World->Opera, 3);
		U->bOpen[1] = false;
		Sites.Add({TEXT("WHARF"), AZvAWorld::WharfAt(), 100, -1, 1, 9 * M});
		Sites.Add({TEXT("OPERA HOUSE"), World->Buildings[World->Opera].Centre, 100, World->Opera, 2, 30 * M});
		AddSquad(Locals(), Pt(6, 4), Pt(6, 18), 1, 12);
		Wk->AddNest(Pt(-30, 6), 130);
		Wk->AddNest(Pt(14, 26), 80);
		Wk->Line(EZvAWork::Bags, Pt(-10, 28), Pt(12, 30));
		Say({TEXT("SYD_001"), TEXT("SYD_002"), TEXT("SYD_003"), TEXT("SYD_004")});
		break;
	default:
		World->SetGoal(1, AZvAWorld::LiftAt(), 6 * M);
		World->SetGoal(2, Pt(0, 14), 5 * M);
		World->SetGoal(3, Pt(8, -56), 5 * M);
		World->Fortify(World->Needle, 4);
		World->Fortify(World->Power, 2);
		U->bOpen[1] = false;
		UpTop = 42;
		Sites.Add({TEXT("NEEDLE"), FVector(0, 0, World->Buildings[World->Needle].Centre.Z), 100, World->Needle, 2, 16 * M});
		Sites.Add({TEXT("POWER"), World->Buildings[World->Power].Centre, 100, World->Power, 3, 10 * M});
		AddSquad(Locals(), Pt(-30, 10), Pt(-36, 22), 1, 10);
		AddSquad(TEXT("ANVIL"), Pt(14, -28), Pt(20, -54), 3, 7);
		Wk->AddNest(Pt(-64, -4), 180);
		Wk->AddNest(Pt(24, 18), 40);
		Wk->Line(EZvAWork::Bags, Pt(-72, -8), Pt(-72, 18));
		Say({TEXT("SEA_001"), TEXT("SEA_002"), TEXT("SEA_003"), TEXT("SEA_004")});
		break;
	}
}

/** Giza: everyone hiding among the tombs has to reach the trucks. At half time the dust comes in, and only heat shows through it. */
void AZvAMission::TickGiza(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	constexpr int32 MaxLost = 18;
	constexpr float Off = 212;
	const FEvent Events[] = {
		{4,   [&] { Bring(TEXT("GIZ_010"), 12, -94, -96); Wave(Z, 16, 220, -20, 16, 1); }},
		{18,  [&] { Wave(Z, 14, 226, 104, 14, 2); }},
		{34,  [&] { Wave(Z, 14, 90, -190, 14, 1); Wave(Rn, 6, 214, -40, 12, 1); }},
		{50,  [&] { Bring(TEXT("GIZ_011"), 12, -150, 124); Wave(Z, 16, 224, 40, 18, 1); }},
		{66,  [&] { Wave(Br, 2, 222, 100, 10, 2); Wave(Z, 14, 60, 170, 16, 1); }},
		{84,  [&] { Wave(Z, 18, 224, -50, 18, 1); Wave(Rn, 7, 226, 110, 12, 2); }},
		{104, [&] { Wave(Z, 20, 220, 20, 20, 1); }},
		{116, [&] { Bring(TEXT("GIZ_012"), 14, 168, 44); Wave(Z, 12, 90, -200, 14, 1); }},
		{132, [&] { Wave(Z, 20, 226, 110, 18, 2); Wave(Rn, 8, 100, 170, 14, 1); }},
		{148, [&] { Say({TEXT("GIZ_013")}); Wave(Z, 36, 226, 0, 34, 1); Wave(Br, 3, 230, 20, 14, 1); }},
		{170, [&] { Wave(Z, 22, 80, -200, 18, 1); Wave(Rn, 9, 220, 60, 14, 1); }},
		{190, [&] { Wave(Z, 24, 224, 30, 24, 1); Wave(Z, 14, 40, 180, 16, 1); }},
	};
	Run(Events);
	const int32 Left = U->CountType(EZvAUnit::Civilian), Dead = Casualties();
	FSite &Camp = Sites[0], &Lion = Sites[1];
	if (!bTrucksOff && LiveTime > Off && (Left == 0 || LiveTime > Off + 20)) { bTrucksOff = true; SpanAt = LiveTime; G->Rides->StopAt = 1e12; Say({TEXT("GIZ_020")}); }
	if (Camp.Hp < 60) Bark(TEXT("GIZ_031"), 40);
	if (Lion.Hp < 60 && !Lion.bLost) Bark(TEXT("GIZ_032"), 45);
	if (Lion.Hp <= 0 && !Lion.bLost) { Lion.bLost = true; Say({TEXT("GIZ_033")}); }
	Progress = FString::Printf(TEXT("%s   ON THE TRUCKS %d/38   LOST %d/%d   CAMP %.0f%%   SPHINX %.0f%%"), bTrucksOff ? TEXT("TRUCKS ARE ROLLING") : *FString::Printf(TEXT("TRUCKS LEAVE IN %d s"), FMath::Max(0, FMath::CeilToInt32(Off - LiveTime))), U->CiviliansSaved, Dead, MaxLost, Camp.Hp, Lion.Hp);
	Markers.Add({Above(G->WorldGen, Camp.P, 300), FString::Printf(TEXT("CAMP %.0f%%"), Camp.Hp), Camp.Hp < 40 ? MkRed : MkGreen});
	if (!Lion.bLost) Markers.Add({Above(G->WorldGen, Lion.P, 1700), FString::Printf(TEXT("SPHINX %.0f%%"), Lion.Hp), Lion.Hp < 40 ? MkRed : MkGreen});
	Results = {{TEXT("People on the trucks"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("The Sphinx"), Lion.bLost ? FString(TEXT("lost")) : FString::Printf(TEXT("%.0f%%"), Lion.Hp)}, {TEXT("Our people lost"), FString::FromInt(Dead)}};
	if (Camp.Hp <= 0) Fail(TEXT("The camp was overrun"));
	if (G->Rides->Lost >= 3) Fail(TEXT("The trucks were lost"));
	if (Dead >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && bTrucksOff && LiveTime > SpanAt + 9) EndFar(Left, MaxLost, (Camp.Hp + Lion.Hp) / 2, TEXT("GIZ_090"), TEXT("GIZ_091"), TEXT("GIZ_092"));
}

/** The Great Wall: three breaches. The squad closes them one after another, as long as nothing is on top of it. */
void AZvAMission::TickWall(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvAWorld* World = G->WorldGen;
	static const TCHAR* const Names[] = {TEXT("WEST BREACH"), TEXT("MIDDLE BREACH"), TEXT("EAST BREACH")};
	constexpr float Need = 16;
	// They head for whichever breach is still open.
	auto North = [&](EZvAUnit T, int32 N, double X) { if (Cleared < 3 || HeldFor < 1) Wave(T, N, X, AZvATerrain::WallY(X * M) / M - 130, 16, 1); };
	const FEvent Events[] = {
		{4,   [&] { North(Z, 16, -170); }},
		{16,  [&] { North(Z, 14, 20); }},
		{30,  [&] { North(Z, 14, 150); North(Rn, 6, -130); }},
		{46,  [&] { Say({TEXT("WAL_010")}); North(Z, 18, -40); }},
		{62,  [&] { North(Br, 2, 20); North(Z, 14, 180); }},
		{78,  [&] { North(Z, 20, 10); North(Rn, 7, 130); }},
		{96,  [&] { North(Z, 20, 160); }},
		{112, [&] { Say({TEXT("WAL_013")}); North(Z, 26, 60); North(Br, 2, 170); }},
		{130, [&] { North(Rn, 10, 160); North(Z, 20, 200); }},
		{150, [&] { North(Z, 28, 150); North(Br, 2, 120); }},
		{172, [&] { North(Z, 26, 20); North(Rn, 10, 190); }},
		{196, [&] { North(Z, 30, 170); North(Br, 3, 150); }},
		{220, [&] { North(Z, 30, 130); North(Rn, 12, -100); }},
		{245, [&] { North(Z, 30, 180); }},
		{270, [&] { North(Z, 34, 100); North(Br, 3, 170); }},
	};
	Run(Events);
	FSquad& Masons = Squads[0];
	int32 South = 0, Close = 0, Hands = 0;
	const FVector Now_ = Cleared < 3 ? World->Avenues[Cleared].At : FVector::ZeroVector;
	for (const AZvAUnits::FUnit& X : U->Units)
	{
		const double D = Cleared < 3 ? FVector::Dist2D(X.P, Now_) : 1e9;
		South += X.IsZombie() && X.P.Y > AZvATerrain::WallY(X.P.X) + 3 * M;
		Close += X.IsZombie() && D < 22 * M;
		Hands += X.Group == Masons.Group && D < 24 * M;
	}
	FString Doing = TEXT("THE WALL IS CLOSED: CLEAR THE SOUTH SIDE");
	if (Cleared < 3)
	{
		if (Hands >= 2 && Work == 0) { Bark(TEXT("WAL_011"), 20); Work = .01f; }
		if (Hands >= 2 && Close < 4) Work += Dt;
		else if (Hands >= 2) Bark(TEXT("WAL_012"), 25);
		Doing = Work <= 0 ? FString::Printf(TEXT("%s IS MOVING UP"), *Masons.Name) : Close >= 4 ? FString(TEXT("TOO MANY DEAD NEARBY")) : FString::Printf(TEXT("CLOSING THE GAP %.0f%%"), FMath::Min(100.f, 100 * Work / Need));
		if (Work >= Need)
		{
			World->ShutAvenue(Cleared);
			G->Fx->Dust(Above(World, Now_, 200), 5, FLinearColor(.33f, .31f, .27f));
			UE_LOG(LogZvA, Display, TEXT("ZVA_WALL %s closed at %.0f s"), Names[Cleared], LiveTime);
			Work = 0;
			if (++Cleared < 3)
			{
				Say({Cleared == 1 ? TEXT("WAL_020") : TEXT("WAL_021")});
				const FVector Next = World->Avenues[Cleared].At;
				U->Order(Masons.Group, Next + Pt(0, 9), 2);
				World->SetGoal(2, Next + Pt(0, 7), 6 * M, false);
			}
			else { Say({TEXT("WAL_022")}); SpanAt = LiveTime; HeldFor = 1; }
		}
	}
	FSite& Village = Sites[0];
	if (Village.Hp < 60) Bark(TEXT("WAL_031"), 40);
	const int32 Dead = Casualties();
	Progress = FString::Printf(TEXT("BREACHES CLOSED %d/3   %s   DEAD INSIDE THE WALL %d   VILLAGE %.0f%%   LOST %d"), Cleared, *Doing, South, Village.Hp, Dead);
	for (int32 k = Cleared; k < 3; ++k) Markers.Add({Above(World, World->Avenues[k].At, 900), Names[k], k == Cleared ? MkAmber : MkRed});
	Markers.Add({Above(World, Village.P, 500), FString::Printf(TEXT("VILLAGE %.0f%%"), Village.Hp), Village.Hp < 40 ? MkRed : MkGreen});
	Results = {{TEXT("Breaches closed"), FString::Printf(TEXT("%d of 3"), Cleared)}, {TEXT("The village"), FString::Printf(TEXT("%.0f%%"), Village.Hp)}, {TEXT("Soldiers lost"), FString::FromInt(Dead)}};
	if (Village.Hp <= 0) Fail(TEXT("The village was overrun"));
	if (Cleared < 3 && Masons.Left < 2) Fail(TEXT("There is nobody left to close the wall"));
	if (Cleared < 3 && LiveTime > 330) Fail(TEXT("The wall could not be closed"));
	if (FailReason.IsEmpty() && Cleared == 3 && (South < 3 ? LiveTime > SpanAt + 6 : LiveTime > SpanAt + 60))
	{
		Finish(Village.Hp / 100, 100);
		Go(EZvAPhase::Debrief);
		Say({Village.Hp >= 70 ? TEXT("WAL_090") : TEXT("WAL_091"), TEXT("WAL_092")});
	}
}

/** Tibet: a long walk down to a small landing place. Four shelves of snow hang over the valley, and a big shell brings one down. */
void AZvAMission::TickTibet(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvAWorld* World = G->WorldGen;
	constexpr int32 MaxLost = 15, Runs = 6;
	const FEvent Events[] = {
		{5,   [&] { Bring(TEXT("TIB_010"), 10, 0, -58); Wave(Z, 24, -234, 30, 14, 1); }},
		{22,  [&] { Wave(Z, 24, 234, 30, 14, 1); }},
		{34,  [&] { CallLift(TEXT("TIB_020")); }},
		{40,  [&] { Wave(Rn, 10, -228, 50, 12, 1); Wave(Z, 18, -234, 10, 12, 2); }},
		{58,  [&] { Bring(TEXT("TIB_011"), 12, 0, -58); Wave(Z, 30, 236, 40, 16, 1); }},
		{78,  [&] { Wave(Br, 3, -234, 30, 8, 2); Wave(Z, 27, -234, 20, 14, 1); }},
		{96,  [&] { Wave(Rn, 12, 234, 20, 12, 1); Wave(Z, 21, 236, 50, 14, 2); }},
		{112, [&] { Bring(TEXT("TIB_012"), 12, 0, -58); Wave(Z, 30, -236, 40, 16, 1); }},
		{132, [&] { Say({TEXT("TIB_013")}); Wave(Z, 51, 240, 30, 20, 1); Wave(Br, 3, 234, 30, 8, 1); }},
		{152, [&] { Wave(Z, 48, -240, 30, 20, 1); }},
		{172, [&] { Wave(Rn, 15, 234, 40, 12, 1); Wave(Z, 24, -234, 20, 14, 2); }},
	};
	Run(Events);
	for (int32 k = 0; k < World->Shelves.Num(); ++k)
	{
		AZvAWorld::FShelf& S = World->Shelves[k];
		if (S.T >= 1) continue;
		if (S.T < 0)
		{
			if (World->Buildings[S.Building].Integrity() > .72f) { Markers.Add({World->Buildings[S.Building].Centre + FVector(0, 0, 700), TEXT("SNOW SHELF"), MkBlue}); continue; }
			S.T = 0;
			++Shut;
			G->Sound(TEXT("cloud_rush"), 1.f, .7f);
			G->Sound(TEXT("collapse"), .8f, .6f);
			Say({Shut == 1 ? TEXT("TIB_030") : TEXT("TIB_031")});
			UE_LOG(LogZvA, Display, TEXT("ZVA_SNOW shelf %d let go at %.0f s"), k, LiveTime);
		}
		const FVector Way = (S.To - S.Top).GetSafeNormal2D(), Side(-Way.Y, Way.X, 0);
		S.T = FMath::Min(1.f, S.T + Dt / 5.5f);
		const FVector Front = FMath::Lerp(S.Top, S.To, S.T);
		for (int32 s = -1; s <= 1; ++s)
		{
			const FVector P = Above(World, Front + Side * s * 13 * M, 60);
			U->CrushAt(P, 10 * M, Way * 1900 + FVector(0, 0, 350));
			if (FMath::FRand() < Dt * 16) G->Fx->SmokePuff(P + FVector(0, 0, 200) + FMath::VRand() * 300, FLinearColor(.72f, .76f, .82f), FMath::FRandRange(5.f, 9.f));
		}
		if (S.T >= 1) { World->LaySnow(k); UE_LOG(LogZvA, Display, TEXT("ZVA_SNOW shelf %d stopped at %.0f s"), k, LiveTime); }
	}
	const int32 Left = TickLift(10, TEXT("TIB_023"), TEXT("TIB_024"));
	const AZvARides::FRide* H = Helo ? G->Rides->Find(Helo) : nullptr;
	if (LiveTime > 40 && !H && Left > 0 && Lift < Runs) CallLift(Lift & 1 ? TEXT("TIB_021") : TEXT("TIB_022"));
	FSite& House = Sites[0];
	if (House.Hp < 60) Bark(TEXT("TIB_032"), 40);
	const int32 Dead = Casualties();
	Progress = FString::Printf(TEXT("FLOWN OUT %d/34   ON THE GROUND %d   LOST %d/%d   MONASTERY %.0f%%   SNOW LEFT %d/4"), U->CiviliansSaved, Left, Dead, MaxLost, House.Hp, 4 - Shut);
	Markers.Add({House.P + FVector(0, 0, 22 * M), FString::Printf(TEXT("MONASTERY %.0f%%"), House.Hp), House.Hp < 50 ? MkRed : MkGreen});
	Results = {{TEXT("People flown out"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("The monastery"), FString::Printf(TEXT("%.0f%%"), House.Hp)}, {TEXT("Our people lost"), FString::FromInt(Dead)}};
	if (House.Hp <= 0) Fail(TEXT("The monastery fell"));
	if (Dead >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && bDone && !H && (Left == 0 || Lift >= Runs)) EndFar(Left, MaxLost, House.Hp, TEXT("TIB_090"), TEXT("TIB_091"), TEXT("TIB_092"));
}

AZvABoat* AZvAMission::SendBoat(bool bDead)
{
	AZvABoat* B = GetWorld()->SpawnActor<AZvABoat>();
	B->Setup(Pt(330, bDead ? -210 : -150) + FVector(0, 0, -100), bDead ? FLinearColor(.07f, .075f, .07f) : FLinearColor(.04f, .17f, .10f));
	B->Sail({Pt(150, -70), Pt(92, AZvAWorld::WharfAt().Y / M - 2), FVector(AZvAWorld::WharfAt().X + 40 * M, AZvAWorld::WharfAt().Y, 0)}, bDead ? 9.5 : 14);
	Boats.Add(B);
	return B;
}

/** Sydney: ferries from the far shore take people off the point. One that does not answer its radio must never reach the wharf. */
void AZvAMission::TickSydney(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvAWorld* World = G->WorldGen;
	constexpr int32 MaxLost = 17, Most = 14;
	if (G->Audio && G->Audio->Has(TEXT("surf"))) G->Audio->KeepLoop(TEXT("surf"), .06f, 1.f);
	auto Call_ = [&](const TCHAR* Line) { SendBoat(false); ++Lift; Say({Line}); };
	const FEvent Events[] = {
		{4,   [&] { Bring(TEXT("SYD_010"), 11, -14, 2); Wave(Z, 14, -60, 150, 14, 1); }},
		{12,  [&] { Call_(TEXT("SYD_020")); }},
		{24,  [&] { Wave(Z, 14, 30, 150, 16, 1); }},
		{42,  [&] { Bring(TEXT("SYD_011"), 12, -112, 110); Wave(Rn, 6, 60, 140, 12, 1); }},
		{58,  [&] { Wave(Z, 16, -20, 170, 18, 1); }},
		{72,  [&] { Silent = SendBoat(true); Say({TEXT("SYD_030"), TEXT("SYD_034")}); }},
		{88,  [&] { Wave(Z, 16, 40, 160, 16, 1); Wave(Br, 2, -40, 150, 8, 1); }},
		{108, [&] { Bring(TEXT("SYD_012"), 13, 24, 104); Wave(Z, 12, -110, 190, 14, 1); }},
		{126, [&] { Wave(Z, 20, 70, 160, 18, 1); Wave(Rn, 8, -60, 130, 12, 1); }},
		{146, [&] { Say({TEXT("SYD_013")}); Wave(Z, 34, 20, 175, 30, 1); Wave(Br, 2, 20, 170, 12, 1); }},
		{168, [&] { Silent = SendBoat(true); Say({TEXT("SYD_035")}); Wave(Z, 16, -60, 160, 16, 1); }},
		{186, [&] { Wave(Z, 20, 60, 150, 18, 1); Wave(Rn, 8, 0, 160, 12, 1); }},
	};
	Run(Events);

	AZvABoat* Ferry = nullptr;
	int32 Close = 0;
	for (const AZvAUnits::FUnit& X : U->Units) Close += X.Type == EZvAUnit::Civilian && FVector::Dist2D(X.P, AZvAWorld::WharfAt()) < 45 * M;
	for (int32 i = Boats.Num() - 1; i >= 0; --i)
	{
		AZvABoat* B = Boats[i];
		const bool bDead = B == Silent;
		if (B->IsSinking())
		{
			if (bDead) { Silent = nullptr; ++Shut; Say({TEXT("SYD_031")}); UE_LOG(LogZvA, Display, TEXT("ZVA_FERRY sunk at %.0f s, %.0f m out"), LiveTime, (B->Where().X - AZvAWorld::WharfAt().X) / M); }
			else Fail(TEXT("You sank a ferry full of our people"));
			Boats.RemoveAt(i); // it goes under by itself
			continue;
		}
		if (bDead)
		{
			if (B->IsIn())
			{
				Silent = nullptr;
				Boats.RemoveAt(i);
				Say({TEXT("SYD_032")});
				UE_LOG(LogZvA, Display, TEXT("ZVA_FERRY the dead landed at %.0f s"), LiveTime);
				for (int32 n = 0; n < 34; ++n) U->Spawn(n % 11 == 10 ? Br : n % 3 == 2 ? Rn : Z, World->FindOpen(AZvAWorld::WharfAt(), 0, 11 * M), 10, false, 1);
				continue;
			}
			Markers.Add({B->Where() + FVector(0, 0, 900), FString::Printf(TEXT("NO ANSWER: %.0f m"), FMath::Max(0., (B->Where().X - AZvAWorld::WharfAt().X) / M - 40)), MkRed});
			continue;
		}
		if (B->IsGone()) { B->Destroy(); Boats.RemoveAt(i); continue; }
		if (!B->IsLeaving()) Ferry = B;
		Markers.Add({B->Where() + FVector(0, 0, 900), B->IsIn() && !B->IsLeaving() ? TEXT("FERRY: BOARDING") : TEXT("FERRY"), MkBlue});
	}
	const int32 Left = U->CountType(EZvAUnit::Civilian);
	const bool bIn = Ferry && Ferry->IsIn();
	if (bIn && Called < Lift) { Called = Lift; AtDoor = U->CiviliansSaved; SpanAt = LiveTime; Say({TEXT("SYD_023")}); }
	const int32 On = U->CiviliansSaved - AtDoor;
	U->bOpen[1] = bIn && On < Most;
	if (bIn && LiveTime > SpanAt + 6 && (On >= Most || Close == 0)) { Ferry->Sail({Pt(120, -60), Pt(420, -190)}, 14); Ferry->Leave(); Say({TEXT("SYD_024")}); U->bOpen[1] = false; }
	if (!Ferry && Left > 0 && Lift > 0 && Lift < 6) Call_(TEXT("SYD_021"));
	FSite &Wharf = Sites[0], &House = Sites[1];
	if (Wharf.Hp < 60) Bark(TEXT("SYD_033"), 40);
	const int32 Dead = Casualties();
	Progress = FString::Printf(TEXT("ABOARD %d/36   ON THE POINT %d   LOST %d/%d   WHARF %.0f%%   OPERA HOUSE %.0f%%"), U->CiviliansSaved, Left, Dead, MaxLost, Wharf.Hp, House.Hp);
	Markers.Add({Above(World, Wharf.P, 400), FString::Printf(TEXT("WHARF %.0f%%"), Wharf.Hp), Wharf.Hp < 40 ? MkRed : MkGreen});
	Results = {{TEXT("People on the ferries"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("Silent ferries sunk"), FString::Printf(TEXT("%d of 2"), Shut)}, {TEXT("The Opera House"), FString::Printf(TEXT("%.0f%%"), House.Hp)}, {TEXT("Our people lost"), FString::FromInt(Dead)}};
	if (Wharf.Hp <= 0) Fail(TEXT("The wharf was overrun"));
	if (House.Hp <= 0) Fail(TEXT("The Opera House was brought down"));
	if (Dead >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && bDone && !Silent && !Ferry && (Left == 0 || Lift >= 6)) EndFar(Left, MaxLost, (Wharf.Hp + House.Hp) / 2, TEXT("SYD_090"), TEXT("SYD_091"), TEXT("SYD_092"));
}

/** Shells that land on a ferry. */
void AZvAMission::HitBoats(const FVector& P, EZvAWeapon W, float Scale)
{
	for (AZvABoat* B : Boats)
	{
		if (!B || B->IsSinking() || B->IsLeaving()) continue;
		const double Off = B->Miss(P);
		const EZvAPunch K = ZvASpec(W).Punch;
		if (Off < (K == EZvAPunch::Large ? 7 : K == EZvAPunch::Medium ? 3.5 : 1.5) * M) B->Hurt((K == EZvAPunch::Large ? 62 : K == EZvAPunch::Medium ? 15 : .9f) * Scale);
	}
}

/** Seattle: the elevator brings them down five at a time, and stops while the dead are round the power station. */
void AZvAMission::TickNeedle(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvAWorld* World = G->WorldGen;
	constexpr int32 MaxLost = 17, Runs = 6, Load = 5;
	constexpr float Ride = 15;
	const FEvent Events[] = {
		{5,   [&] { Wave(Z, 14, 52, -118, 14, 3); }},
		{20,  [&] { Wave(Z, 14, -150, 30, 14, 1); }},
		{34,  [&] { Wave(Z, 12, 70, 40, 12, 2); Wave(Rn, 6, 60, -100, 10, 3); }},
		{52,  [&] { Wave(Z, 18, -30, -130, 16, 3); }},
		{70,  [&] { Say({TEXT("SEA_010")}); Wave(Br, 1, 72, 30, 8, 2); Wave(Z, 16, -70, 110, 16, 1); }},
		{90,  [&] { Wave(Z, 20, 120, -40, 18, 3); Wave(Rn, 7, -150, 0, 12, 1); }},
		{110, [&] { Wave(Z, 18, -150, 60, 16, 1); Wave(Br, 2, 60, -110, 8, 3); }},
		{130, [&] { Wave(Z, 20, 74, 50, 18, 2); }},
		{150, [&] { Say({TEXT("SEA_013")}); Wave(Z, 30, 20, -140, 28, 3); Wave(Z, 24, -150, 10, 20, 1); }},
		{172, [&] { Wave(Rn, 11, 80, 20, 14, 2); Wave(Br, 2, -150, 20, 8, 1); }},
		{192, [&] { Wave(Z, 20, -60, 120, 18, 1); }},
	};
	Run(Events);
	FSite &Tower = Sites[0], &Plant = Sites[1];
	if (Plant.Hp <= 0 && !Plant.bLost) { Plant.bLost = true; Say({TEXT("SEA_031")}); for (AZvAUnits::FUnit& X : U->Units) if (X.Goal == 3) X.Goal = X.Type == EZvAUnit::Soldier ? 1 : 2; }
	int32 Round = 0;
	for (const AZvAUnits::FUnit& X : U->Units) Round += X.IsZombie() && FVector::Dist2D(X.P, Plant.P) < 19 * M;
	const bool bStopped = !Plant.bLost && Round >= 5;
	if (bStopped && UpTop > 0) Bark(TEXT("SEA_030"), 30);
	if (UpTop > 0 && !bStopped && (CarIn += Dt) > (Plant.bLost ? Ride * 2.2f : Ride))
	{
		CarIn = 0;
		const int32 N = FMath::Min(Load, UpTop);
		if (UpTop == 42) Say({TEXT("SEA_011")});
		UpTop -= N;
		Bring(UpTop ? nullptr : TEXT("SEA_012"), N, -10, 6, 4);
	}
	const int32 Left = TickLift(13, TEXT("SEA_023"), TEXT("SEA_024"));
	const AZvARides::FRide* H = Helo ? G->Rides->Find(Helo) : nullptr;
	if (!H && Lift < Runs && LiveTime > 24 && (Left >= (Lift ? 9 : 4) || (UpTop == 0 && Left > 0))) CallLift(Lift ? Lift & 1 ? TEXT("SEA_021") : TEXT("SEA_022") : TEXT("SEA_020"));
	if (Tower.Hp < 60) Bark(TEXT("SEA_032"), 40);
	const int32 Dead = Casualties();
	Progress = FString::Printf(TEXT("FLOWN OUT %d/42   STILL UP THE NEEDLE %d   LOST %d/%d   %s"), U->CiviliansSaved, UpTop, Dead, MaxLost, Plant.bLost ? TEXT("POWER LOST: USING THE STAIRS") : bStopped ? TEXT("ELEVATOR STOPPED: CLEAR THE POWER STATION") : TEXT("ELEVATOR RUNNING"));
	Markers.Add({FVector(0, 0, World->HeightAt(0, 0) + 30 * M), FString::Printf(TEXT("NEEDLE %.0f%%"), Tower.Hp), Tower.Hp < 50 ? MkRed : MkGreen});
	if (!Plant.bLost) Markers.Add({Above(World, Plant.P, 800), FString::Printf(TEXT("POWER %.0f%%"), Plant.Hp), bStopped || Plant.Hp < 50 ? MkRed : MkGreen});
	Results = {{TEXT("People flown out"), FString::Printf(TEXT("%d of 42"), U->CiviliansSaved)}, {TEXT("The Space Needle"), FString::Printf(TEXT("%.0f%%"), Tower.Hp)}, {TEXT("Power station"), Plant.bLost ? FString(TEXT("lost")) : FString::Printf(TEXT("%.0f%%"), Plant.Hp)}, {TEXT("Our people lost"), FString::FromInt(Dead)}};
	if (Tower.Hp <= 0) { Fail(TEXT("The Space Needle came down")); }
	if (Dead >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && !H && Lift > 0 && ((UpTop == 0 && Left == 0) || Lift >= Runs)) { CivTotal = 42; EndFar(Left + UpTop, MaxLost, Tower.Hp, TEXT("SEA_090"), TEXT("SEA_091"), TEXT("SEA_092")); }
}

/** What the test pilot does about each mission's own rule. */
void AZvAMission::BotFar(FVector& T, EZvAWeapon& W, bool& bGot, double Near)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAGunship* S = G->Gunship;
	AZvAWorld* World = G->WorldGen;
	auto Ready = [&](EZvAWeapon E) { return S->Load.Contains(E) && S->Ammo[(int32)E] > 0 && S->Cooldown[(int32)E] <= 0; };
	const bool bBig = bGot && ZvASpec(W).Punch == EZvAPunch::Large;
	if (Index == (int32)EZvAJob::Wall && bBig && FMath::Abs(T.Y - AZvATerrain::WallY(T.X)) < 16 * M) W = Ready(EZvAWeapon::Gun40) ? EZvAWeapon::Gun40 : S->Load[0];
	if (Index == (int32)EZvAJob::Giza && bBig && FVector::Dist2D(T, Sites[1].P) < 34 * M) W = S->Load[0];
	if (Index == (int32)EZvAJob::Seattle && bBig && (T.Size2D() < 26 * M || FVector::Dist2D(T, Sites[1].P) < 20 * M)) W = S->Load[0];
	if (Index == (int32)EZvAJob::Sydney && Silent && (!bGot || Near > 12 * M) && Silent->Where().X < 230 * M)
	{
		T = Silent->Ahead(1.2f);
		W = Ready(EZvAWeapon::Gun105) ? EZvAWeapon::Gun105 : Ready(EZvAWeapon::Gun40) ? EZvAWeapon::Gun40 : S->Load[0];
		bGot = true;
	}
	if (Index == (int32)EZvAJob::Tibet && Ready(EZvAWeapon::Gun105) && (!bGot || Near > 16 * M))
		for (const AZvAWorld::FShelf& V : World->Shelves)
		{
			if (V.T >= 0) continue;
			int32 Under = 0, Ours = 0;
			for (const AZvAUnits::FUnit& X : G->Units->Units) if (FMath::Abs(X.P.X - V.Top.X) < 26 * M && X.P.Y > -60 * M && X.P.Y < 84 * M) { Under += X.IsZombie(); Ours += X.IsFriendly(); }
			if (Under < 9 || Ours) continue;
			T = World->Buildings[V.Building].Centre;
			W = EZvAWeapon::Gun105;
			bGot = true;
			break;
		}
}
