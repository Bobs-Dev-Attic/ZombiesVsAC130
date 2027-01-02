// Test reel (-ZvADemo): one close-up per surface, plus a building brought down on a crowd.
#include "ZvAGameMode.h"
#include "ZvACombat.h"
#include "ZvAFx.h"
#include "ZvAGunship.h"
#include "ZvARides.h"
#include "ZvATerrain.h"
#include "ZvAUnits.h"
#include "ZvAWorks.h"
#include "ZvAWorld.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HighResScreenshot.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

void AZvAGameMode::Demo(float Dt)
{
	static const TCHAR* Names[] = {TEXT("brick"), TEXT("siding"), TEXT("concrete"), TEXT("dirt"), TEXT("cement"), TEXT("snow"), TEXT("water"), TEXT("trees"), TEXT("tower"), TEXT("fire"), TEXT("domino"), TEXT("shells"), TEXT("debris"), TEXT("burning"), TEXT("cast"), TEXT("allies")};
	constexpr int32 Count = UE_ARRAY_COUNT(Names);
	constexpr float Len = 6.5f;
	int32 First = 0;
	FParse::Value(FCommandLine::Get(), TEXT("ZvAFrom="), First);
	if (DemoTime == 0) DemoTime = First * Len;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const float Was = DemoTime;
	DemoTime += Dt;
	const int32 S = (int32)(DemoTime / Len);
	const float T = DemoTime - S * Len, T0 = Was - S * Len;
	auto At = [&](float X) { return T0 < X && T >= X; };
	if (S >= Count) { QuitAt = .01f; bDemo = false; return; }
	AZvATerrain* Land = WorldGen->Terrain;
	const bool bB = S < 3 || S > 7;
	const FVector Range(AZvAWorld::RangeX, S == 11 ? 70 * M : S == 12 ? -70 * M : S == 13 ? 35 * M : S == 14 ? 110 * M : S == 15 ? 150 * M : 0, 0);
	if (T0 <= 0 && S >= 10 && S < 14)
	{
		// Built to order on the open range: a tower with a house ten metres away, or one block and a crowd.
		DemoB = WorldGen->AddBuilding(FVector2D(Range), 0, S == 10 ? FIntVector(3, 3, 6) : FIntVector(4, 4, 3), FLinearColor(.31f, .30f, .28f), 0, S == 10 ? EZvAMat::Concrete : EZvAMat::Brick);
		DemoN = WorldGen->AddBuilding(FVector2D(Range.X, Range.Y + 22 * M), 0, FIntVector(3, 3, 2), FLinearColor(.36f, .16f, .10f), 0, EZvAMat::Brick);
		if (S == 13) for (int32 i = 0; i < 14; ++i) Units->Spawn(EZvAUnit::Zombie, Range + FVector(FMath::FRandRange(-24., -18.), FMath::FRandRange(-5., 5.), 0) * M, 78, true);
		if (S == 11) for (int32 i = 0; i < 16; ++i) Units->Spawn(EZvAUnit::Zombie, Range + FVector(FMath::FRandRange(-8., 8.), FMath::FRandRange(-26., -18.), 0) * M, 77, true);
	}
	if (T0 <= 0)
	{
		if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
		if (S < 10) DemoB = -1;
		DemoP = FVector::ZeroVector;
		if (S >= 10) DemoP = Range;
		else if (bB)
		{
			const EZvAMat Want[] = {EZvAMat::Brick, EZvAMat::Plywood, EZvAMat::Concrete, {}, {}, {}, {}, {}, EZvAMat::Concrete, EZvAMat::Plywood};
			int32 Tallest = 0;
			for (int32 b = 0; b < WorldGen->Buildings.Num() && (DemoB < 0 || S == 8); ++b)
			{
				const AZvAWorld::FBuilding& B = WorldGen->Buildings[b];
				if (B.bBridge || B.bIndestructible || B.Blocks[0].Skin != Want[S] || B.bFalling || B.Alive < 18 || B.Integrity() < .95f) continue;
				const int32 Hi = B.Blocks.Last().Cell.Z;
				if (S == 8 && Hi <= Tallest) continue;
				Tallest = Hi;
				DemoB = b;
				DemoP = B.Centre;
			}
		}
		else
		{
			const EZvASurf Want[] = {EZvASurf::Grass, EZvASurf::Cement, EZvASurf::Snow, EZvASurf::Water, EZvASurf::Grass};
			double Best = 1e18;
			for (int32 i = 0; i < 40000; ++i)
			{
				const FVector P(FMath::FRandRange(-500., 500.) * M, FMath::FRandRange(-500., 500.) * M, 0);
				// Needs the same surface all around; trees go where the plants are thickest.
				bool bOk = P.Size() > 60 * M;
				for (int32 a = 0; a < 4 && bOk; ++a) bOk = Land->SurfaceAt(P + FVector(a & 1 ? 500 : -500, a & 2 ? 500 : -500, 0)) == Want[S - 3];
				if (!bOk || WorldGen->IsBlocked(P) != (S == 6)) continue;
				const double Cost = S == 7 ? -Land->PlantsNear(P, 16 * M) : P.Size();
				if (Cost < Best) { Best = Cost; DemoP = P; }
			}
		}
		DemoP.Z = FMath::Max(Land->HeightAt(DemoP.X, DemoP.Y), Land->WaterAt(DemoP.X, DemoP.Y));
		if (!DemoCam) DemoCam = GetWorld()->SpawnActor<ACameraActor>();
		const double D = S == 10 ? 48 * M : S == 14 ? 15 * M : S == 15 ? 25 * M : S >= 11 ? 46 * M : S == 8 ? 62 * M : bB ? 34 * M : 21 * M;
		FVector Eye = DemoP;
		double Low = 1e18;
		for (int32 a = 0; a < 12; ++a) // whichever side is most open
		{
			const FVector E = DemoP + FRotator(0, a * 30, 0).Vector() * D;
			double Cost = 0;
			for (int32 k = 4; k <= 10; ++k) { const FVector Q = FMath::Lerp(DemoP, E, k / 10.); Cost += WorldGen->IsBlocked(Q) * 10 + FMath::Max(Land->HeightAt(Q.X, Q.Y) - DemoP.Z, 0.) / M; }
			if (Cost < Low) { Low = Cost; Eye = E; }
		}
		if (S >= 10) Eye = DemoP + FVector(-D, 11 * M * (S == 10), 0);
		Eye.Z = FMath::Max(Land->HeightAt(Eye.X, Eye.Y), DemoP.Z) + (S == 14 ? 5 : S == 15 ? 9 : S >= 10 ? 16 : S == 8 ? 18 : bB ? 13 : 8) * M;
		DemoCam->SetActorLocationAndRotation(Eye, (DemoP + FVector(0, S == 10 ? 11 * M : 0, S == 10 ? 800 : S == 8 ? 900 : bB ? 350 : 120) - Eye).Rotation());
		DemoCam->GetCameraComponent()->SetFieldOfView(62);
		DemoCam->GetCameraComponent()->bConstrainAspectRatio = false;
		PC->SetViewTarget(DemoCam);
		const FVector Side = (Eye - DemoP).GetSafeNormal2D();
		if (S != 6 && S < 10)
			for (int32 i = 0; i < 18; ++i)
			{
				const FVector P = DemoP + (bB ? Side * (11 * M) : FVector::ZeroVector) + FVector(FMath::FRandRange(-5., 5.), FMath::FRandRange(-5., 5.), 0) * M;
				if (!WorldGen->IsBlocked(P)) Units->Spawn(i % 5 ? EZvAUnit::Zombie : EZvAUnit::Runner, P, 0, true);
			}
		if (S == 14)
		{
			// The whole cast: three rows, waiting ones in front, then walkers, a crawler, a brute and people running.
			auto Put = [&](EZvAUnit U, double X, double Y, bool bHold, bool bCrawl = false)
			{
				Units->Spawn(U, DemoP + FVector(X, Y, 0) * M, 79, bHold);
				Units->Units.Last().bCrawl = bCrawl;
				if (bCrawl) Units->Units.Last().Speed = 80;
			};
			for (int32 i = 0; i < 4; ++i) { Put(EZvAUnit::Zombie, -4, i * 2.6 - 8, true); Put(EZvAUnit::Civilian, -4, i * 2.4 + 2, true); Put(EZvAUnit::Zombie, 1, i * 3 - 8, false); Put(EZvAUnit::Civilian, 1, i * 3 + 3, false); Put(EZvAUnit::Runner, 5, i * 4 - 5, false); }
			Put(EZvAUnit::Zombie, -5.5, 0, false, true);
			Put(EZvAUnit::Brute, 6, -2, false);
			Put(EZvAUnit::Soldier, 6, 4, true);
			static const bool bCast = FParse::Param(FCommandLine::Get(), TEXT("ZvACast"));
			if (bCast)
			{
				// Only the living: every model once, side by side.
				for (AZvAUnits::FUnit& U : Units->Units) if (U.Skel) U.Skel->DestroyComponent();
				Units->Units.Reset();
				auto Row = [&](EZvAUnit U, int32 N, double X, bool bHold) { for (int32 i = 0; i < N; ++i) { Units->NextLook = i; Put(U, X, (i - (N - 1) * .5) * 2.1, bHold); Units->Units.Last().Yaw = 180; } };
				Row(EZvAUnit::Civilian, 9, 3, true);
				Units->FirstLook = 9; Row(EZvAUnit::Civilian, 9, 0, false); Units->FirstLook = 0;
				Row(EZvAUnit::Soldier, 7, -3, true);
				Units->FirstLook = 18; Row(EZvAUnit::Civilian, 7, -5.5, false); Units->FirstLook = 0;
				Units->NextLook = -1;
			}
			static const bool bDead = FParse::Param(FCommandLine::Get(), TEXT("ZvADead"));
			if (bDead)
			{
				// And only the dead: walking, and then attacking and crawling.
				for (AZvAUnits::FUnit& U : Units->Units) if (U.Skel) U.Skel->DestroyComponent();
				Units->Units.Reset();
				auto Row = [&](EZvAUnit U, double X, bool bCrawl, double Gap, bool bHit) { for (int32 i = 0; i < 4; ++i) { Units->NextLook = i; Put(U, X, (i - 1.5) * Gap, false, bCrawl); Units->Units.Last().Yaw = 180; if (bHit) Units->Units.Last().State = AZvAUnits::EState::Attack; } };
				Row(EZvAUnit::Zombie, 5, false, 2.4, false); Row(EZvAUnit::Runner, 2, false, 2.4, false); Row(EZvAUnit::Brute, -2, false, 4.5, false); Row(EZvAUnit::Zombie, -5, true, 2.6, false);
				Units->NextLook = -1;
			}
		}
		if (S == 15)
		{
			// Everything the ground forces have, and a crowd to try it on.
			Rides->SendAlly(EZvARide::Tank, TEXT("GRIZZLY"), 4, {FVector2D(DemoP) + FVector2D(-6, -11) * M, FVector2D(DemoP) + FVector2D(-3, -11) * M});
			Rides->SendAlly(EZvARide::Carrier, TEXT("MULE"), 3, {FVector2D(DemoP) + FVector2D(-5, 10) * M, FVector2D(DemoP) + FVector2D(-3, 10) * M});
			Works->AddNest(DemoP + FVector(-4, 0, 0) * M, 0);
			Works->Line(EZvAWork::Block, DemoP + FVector(5, -12, 0) * M, DemoP + FVector(5, -2, 0) * M);
			Works->Line(EZvAWork::Bags, DemoP + FVector(5, 1, 0) * M, DemoP + FVector(5, 8, 0) * M);
			Works->Line(EZvAWork::Wire, DemoP + FVector(11, -13, 0) * M, DemoP + FVector(11, 13, 0) * M);
			for (int32 k = 0; k < 6; ++k) Works->Line((EZvAWork)((int32)EZvAWork::Planks + k), DemoP + FVector(15, -13 + k * 4.4, 0) * M, DemoP + FVector(15, -10 + k * 4.4, 0) * M);
			Works->Dig(DemoP + FVector(20, -13, 0) * M, DemoP + FVector(20, 13, 0) * M, true);
			for (int32 i = 0; i < 40; ++i) Units->Spawn(EZvAUnit::Zombie, DemoP + FVector(FMath::FRandRange(14., 40.), FMath::FRandRange(-14., 14.), 0) * M, 80);
		}
		DemoCount = FIntVector4(Units->Crushed, Units->Severed, Units->Burst, WorldGen->PiecesBroken);
	}
	// Small shells first, so the parts show, then the howitzer.
	const FVector Off = DemoCam->GetActorRightVector().GetSafeNormal2D() * 350;
	if (S == 15)
	{
		if (At(.5f) || At(3.f) || At(6.3f))
		{
			FString Ally;
			for (const AZvARides::FRide& R : Rides->Rides) Ally += FString::Printf(TEXT(" %s hp=%.0f rounds=%d shells=%d"), *R.Call, R.Hp, R.Rounds, R.Shells);
			float Hp = 0;
			for (const FZvABarrier& B : Works->Barriers) Hp += B.Hp;
			UE_LOG(LogZvA, Display, TEXT("ZVA_ALLIES %.1f s: crowd=%d killed=%d nest rounds=%d barriers=%.0f broken=%d%s"), T, Units->CountGroup(80), Units->TheirKills, Works->Nests[0].Rounds, Hp, Works->Broken, *Ally);
		}
	}
	else if (S == 14) { if (At(2.3f)) Combat->Detonate(DemoP + FVector(0, -5 * M, 0), EZvAWeapon::Gun40); }
	else if (S == 10) { if (At(.8f)) WorldGen->Undermine(DemoB, FVector::YAxisVector); }
	else if (S == 13)
	{
		// Fire alone, no blast.
		if (At(.8f)) for (int32 i = -1; i <= 1; ++i) { const FVector Q = DemoP + FVector(-21, i * 3.5, 0) * M; Fx->AddFire(FVector(Q.X, Q.Y, Land->HeightAt(Q.X, Q.Y)), 1.f, 12); }
		if (At(.7f) || At(6.3f)) UE_LOG(LogZvA, Display, TEXT("ZVA_BURN alive=%d alight=%d burnt=%d"), Units->CountGroup(78), Units->Burning.Num(), Units->Burnt);
	}
	else if (S == 12)
	{
		// One howitzer round on the far side; only wreckage can reach the house.
		auto Left = [&] { int32 N = 0; for (const auto& K : WorldGen->Buildings[DemoN].Blocks) for (const auto& Pc : K.Pieces) N += Pc.bAlive; return N; };
		auto Shut = [&] { int32 N = 0; for (const auto& K : WorldGen->Buildings[DemoN].Blocks) N += !K.bOpen; return N; };
		if (At(.8f)) Combat->Detonate(DemoP + FVector(0, -5 * M, 5 * M), EZvAWeapon::Gun105);
		if (At(.7f) || At(6.3f)) UE_LOG(LogZvA, Display, TEXT("ZVA_DEBRIS neighbour: %d walls untouched, %.3f standing, %d loose parts left in opened walls"), Shut(), WorldGen->Buildings[DemoN].Integrity(), Left());
	}
	else if (S == 11)
	{
		// Real rounds from the aircraft, each kind in turn.
		const FVector From = DemoP + FVector(-400, 0, 350) * M;
		auto Say = [&](const TCHAR* What) { UE_LOG(LogZvA, Display, TEXT("ZVA_SHELL after %s: pieces=%d punched=%d crowd=%d block=%.2f craters=%d fires=%d blasts=%d"), What, WorldGen->PiecesBroken - DemoCount.W, WorldGen->Punched, Units->CountGroup(77), WorldGen->Buildings[DemoB].Integrity(), Land->CratersDug, Fx->LiveFires(), Combat->Detonations); };
		if (T0 <= 0) Say(TEXT("nothing"));
		if (T < .8f) Combat->Fire(EZvAWeapon::Gun25, From, DemoP + FVector(0, FMath::FRandRange(-500., 500.), 500), 1);
		if (At(1.4f)) { Say(TEXT("25 API")); Combat->Fire(EZvAWeapon::Gun40, From, DemoP + FVector(-300, 300, 500), 1); }
		if (At(2.4f)) { Say(TEXT("40 INC")); Combat->Fire(EZvAWeapon::Gun105, From, DemoP + FVector(0, -22, 0) * M, 2); }
		if (At(4.2f)) { Say(TEXT("105 AIR")); Combat->Fire(EZvAWeapon::Gun105, From, DemoP + FVector(0, 0, 9 * M), 1); }
		if (At(6.3f)) Say(TEXT("105 DELAY"));
	}
	else if (S == 8)
	{
		// Take the legs out on one side only.
		const FVector Rt = DemoCam->GetActorRightVector().GetSafeNormal2D();
		if (At(.8f)) Combat->Detonate(DemoP + Rt * 10 * M + FVector(0, 0, 170 - DemoP.Z + Land->HeightAt(DemoP.X, DemoP.Y)), EZvAWeapon::Gun105);
	}
	else if (S == 9) { if (At(.8f) || At(1.3f)) Combat->Detonate(DemoP + (DemoCam->GetActorLocation() - DemoP).GetSafeNormal2D() * 7 * M + (T > 1 ? Off : -Off) + FVector(0, 0, 200), EZvAWeapon::Gun40, 1); }
	else if (At(.8f)) Combat->Detonate(bB ? DemoP + (DemoCam->GetActorLocation() - DemoP).GetSafeNormal2D() * 7 * M + Off + FVector(0, 0, 250) : DemoP + Off, EZvAWeapon::Gun40);
	if (S < 8 && At(2.6f)) Combat->Detonate(DemoP - Off + FVector(0, 0, S < 3 ? 200 : 0), EZvAWeapon::Gun105);
	int32 k = 0;
	for (float X : {.7f, .9f, 1.f, 1.2f, 1.6f, 2.f, 2.5f, 2.7f, 2.95f, 3.3f, 3.7f, 4.7f, 6.2f})
	{
		if (At(X)) FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / FString::Printf(TEXT("ZvAShots/d%d%s_%02d.png"), S, Names[S], k)), false, false);
		++k;
	}
	if (At(6.2f) && S == 10) UE_LOG(LogZvA, Display, TEXT("ZVA_DOMINO tower=%.2f house=%.2f hits=%d toppled=%d"), WorldGen->Buildings[DemoB].Integrity(), WorldGen->Buildings[DemoN].Integrity(), WorldGen->Collateral, WorldGen->Toppled);
	if (At(5.8f))
		UE_LOG(LogZvA, Display, TEXT("ZVA_DEMO %s at (%.0f, %.0f, %.0f) m building=%d crushed=%d severed=%d burst=%d pieces=%d standing=%.2f hole=%.2f m"), Names[S], DemoP.X / M, DemoP.Y / M, DemoP.Z / M, DemoB,
			Units->Crushed - DemoCount.X, Units->Severed - DemoCount.Y, Units->Burst - DemoCount.Z, WorldGen->PiecesBroken - DemoCount.W, DemoB >= 0 ? WorldGen->Buildings[DemoB].Integrity() : 0.f, Land->HeightAt(DemoP.X - Off.X, DemoP.Y - Off.Y) / M - DemoP.Z / M);
}

/** -ZvARuin: shoots three buildings to pieces from all sides, photographs what is left and counts anything hanging in the air. */
void AZvAGameMode::Ruin()
{
	static ACameraActor* Cam = nullptr;
	static int32 Ids[3], Rounds = 0, Look = 0;
	static FRandomStream Rs(4);
	const EZvAMat Skins[3] = {EZvAMat::Brick, EZvAMat::Plywood, EZvAMat::Concrete};
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	auto Spot = [](int32 i) { return FVector(AZvAWorld::RangeX, (i - 1) * 42 * M, 0); };
	if (!Cam)
	{
		for (int32 i = 0; i < 3; ++i) Ids[i] = WorldGen->AddBuilding(FVector2D(Spot(i)), 0, FIntVector(4, 4, i == 2 ? 4 : 3), i == 0 ? FLinearColor(.36f, .16f, .10f) : i == 1 ? FLinearColor(.42f, .40f, .33f) : FLinearColor(.31f, .30f, .28f), 0, Skins[i]);
		Cam = GetWorld()->SpawnActor<ACameraActor>();
		Cam->GetCameraComponent()->SetConstraintAspectRatio(false);
		Cam->GetCameraComponent()->SetFieldOfView(58);
		if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
		PC->SetViewTarget(Cam);
	}
	if (Rounds < 12 && Clock > 4 + Rounds * .2f)
	{
		const int32 i = Rounds++ % 3;
		const double A = Rs.FRandRange(0.f, 2 * UE_PI);
		const FVector P = Spot(i) + FVector(FMath::Cos(A) * 7.6 * M, FMath::Sin(A) * 7.6 * M, Rs.FRandRange(1.f, i == 2 ? 13.f : 9.f) * M);
		Combat->Detonate(P, EZvAWeapon::Gun40);
	}
	// Three views of each, once the dust has cleared.
	const int32 V = FMath::Clamp((int32)((Clock - 21) / 1.2f), 0, 8);
	const FVector At = Spot(V / 3) + FVector(0, 0, 4 * M), Eye = At + FRotator(0, V % 3 * 120 + 25, 0).Vector() * 26 * M + FVector(0, 0, 5 * M);
	Cam->SetActorLocationAndRotation(Eye, (At - Eye).Rotation());
	if (Clock > 21.8f + Look * 1.2f && Look < 9)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / FString::Printf(TEXT("ZvAShots/ruin%s_%d.png"), FParse::Param(FCommandLine::Get(), TEXT("ZvAFloaty")) ? TEXT("old") : TEXT(""), Look)), false, false);
		if (Look++ == 0)
		{
			const FIntPoint N = WorldGen->CountFloating();
			UE_LOG(LogZvA, Display, TEXT("ZVA_RUIN hanging pieces=%d floating rubble=%d | dropped=%d slipped=%d | standing %.2f %.2f %.2f"), N.X, N.Y, WorldGen->Hung, WorldGen->Slipped, WorldGen->Buildings[Ids[0]].Integrity(), WorldGen->Buildings[Ids[1]].Integrity(), WorldGen->Buildings[Ids[2]].Integrity());
		}
	}
	if (Look == 9 && Clock > 33) QuitAt = .01f;
}

/** -ZvAWrecks: one of each vehicle on the range beside a house, photographed whole, shot at, and thrown about. */
void AZvAGameMode::Wrecks()
{
	static ACameraActor* Cam = nullptr;
	static TArray<int32> Ids;
	static int32 Pics = 0, House = -1, Round = 0;
	static float Was = 0;
	const FVector Mid(AZvAWorld::RangeX, 0, 0);
	const EZvARide Kinds[] = {EZvARide::GunTruck, EZvARide::Bus, EZvARide::Fuel, EZvARide::Ambulance, EZvARide::BoxTruck, EZvARide::Car, EZvARide::Pickup, EZvARide::ArmyTruck, EZvARide::Humvee, EZvARide::Tank};
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	auto Spot = [&](int32 i) { return Mid + FVector(i / 5 * 13 - 6.5, (i % 5 - 2) * 8, 0) * M; };
	if (!Cam)
	{
		for (int32 i = 0; i < 10; ++i) Ids.Add(Rides->Park(Kinds[i], FVector2D(Spot(i)), 205, i == 5 ? FLinearColor(.10f, .15f, .22f) : ZvAKit(Kinds[i]).Paint, .3f));
		House = WorldGen->AddBuilding(FVector2D(Mid) + FVector2D(2, 34) * M, 0, FIntVector(4, 4, 2), FLinearColor(.36f, .16f, .10f), 0, EZvAMat::Brick);
		for (int32 i = 0; i < 12; ++i) Units->Spawn(EZvAUnit::Zombie, Mid + FVector(FMath::FRandRange(-10., 10.), 22 + (i % 4), 0) * M, 77, true);
		Cam = GetWorld()->SpawnActor<ACameraActor>();
		Cam->GetCameraComponent()->SetConstraintAspectRatio(false);
		Cam->GetCameraComponent()->SetFieldOfView(60);
		if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
		PC->SetViewTarget(Cam);
	}
	const float T = Clock - 4;
	auto At = [&](float X) { return Was < X && T >= X; };
	const bool bNear = T > 9.4f && T < 12.4f;
	const FVector Eye = bNear ? Mid + FVector(-19, 6, 6) * M : Mid + FVector(-30, 0, 17) * M;
	Cam->SetActorLocationAndRotation(Eye, (Mid + (bNear ? FVector(0, 4, 1) : FVector(0, 4, 0)) * M - Eye).Rotation());
	auto Say = [&](const TCHAR* What) { UE_LOG(LogZvA, Display, TEXT("ZVA_WRECKS %s: parts lost=%d thrown=%d rammed=%d blown=%d crowd=%d house=%.2f walls opened=%d"), What, Rides->PartsLost, Rides->Thrown, Rides->Rammed, Rides->BlownUp, Units->CountGroup(77), WorldGen->Buildings[House].Integrity(), WorldGen->BlocksOpened); };
	if (At(1.f)) Say(TEXT("start"));
	// Light rounds into the car and the tank, then a 40 mm beside the front row, then the howitzer among them all.
	if (T > 2 && T < 3.5f && Round < 24) { ++Round; Combat->Detonate(Spot(Round & 1 ? 5 : 9) + FVector(FMath::FRandRange(-150., 150.), 0, 120), EZvAWeapon::Gun25); }
	if (At(4)) { Say(TEXT("after 25 mm")); for (int32 i = 0; i < 5; ++i) Combat->Detonate(Spot(i) + FVector(-420, 0, 60), EZvAWeapon::Gun40); }
	if (At(9)) Say(TEXT("after 40 mm"));
	if (At(12.5f)) Combat->Detonate(Mid + FVector(0, -2, .5) * M, EZvAWeapon::Gun105);
	if (At(13.3f)) if (const AZvARides::FRide* R = Rides->Hulks.FindByPredicate([](const AZvARides::FRide& X) { return X.Id == Ids[4]; })) UE_LOG(LogZvA, Display, TEXT("ZVA_WRECKS truck at %.1f m, %.0f cm/s"), R->P.Z / M, R->V.Size());
	if (At(21)) { Say(TEXT("after 105 mm")); for (int32 Id : Ids) for (const AZvARides::FRide& R : Rides->Hulks) if (R.Id == Id) UE_LOG(LogZvA, Display, TEXT("ZVA_WRECK %s moved %.1f m, hp %.0f%%, parts %d of %d, loose %d, burnt %d, gap %.0f"), R.Name(), FVector::Dist2D(R.P, Spot(Ids.IndexOfByKey(Id))) / M, 100 * Rides->Integrity(Id), R.Parts.FilterByPredicate([](float H) { return H > 0; }).Num(), R.Parts.Num(), R.bLoose, R.bBurnt, R.RestGap); }
	for (float X : {1.f, 3.6f, 4.25f, 4.8f, 10.f, 12.75f, 13.2f, 14.f, 20.f})
		if (At(X)) FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / FString::Printf(TEXT("ZvAShots/wreck_%d.png"), Pics++)), false, false);
	if (T > 22) QuitAt = .01f;
	Was = T;
}

/** -ZvABodies: drops bodies and limbs on bare ground, on a bed of rubble and on a parked truck, and logs how high they come to rest. */
void AZvAGameMode::Bodies()
{
	static int32 Stage = 0;
	const FVector C(AZvAWorld::RangeX, 110 * M, 0);
	const TCHAR* Names[] = {TEXT("bare ground"), TEXT("rubble"), TEXT("truck")};
	auto Lane = [&](int32 L) { FVector P = C + FVector(0, (L - 1) * 30 * M, 0); P.Z = WorldGen->HeightAt(P.X, P.Y); return P; };
	if (Stage == 0 && Clock > 3)
	{
		Stage = 1;
		for (int32 X = -4; X <= 4; ++X) for (int32 Y = -4; Y <= 4; ++Y) { FVector P = Lane(1) + FVector(X, Y, 0) * 120; P.Z = WorldGen->HeightAt(P.X, P.Y) + 40; WorldGen->LayRubble(FTransform(FQuat::Identity, P, FVector(1.2, 1.2, .8))); }
		Rides->Park(EZvARide::BoxTruck, FVector2D(Lane(2)), 0, FLinearColor(.2f, .3f, .4f), 0);
	}
	if (Stage == 1 && Clock > 5)
	{
		Stage = 2;
		for (int32 L = 0; L < 3; ++L)
		{
			for (int32 i = 0; i < 6; ++i)
			{
				const FVector P = Lane(L) + FVector(i * 70 - 175, 0, 0);
				if (!Units->Spawn(EZvAUnit::Zombie, P, 80, true)) continue;
				FVector& At = Units->Units.Last().P;
				At = P + FVector(0, 0, 420);
				if (USkeletalMeshComponent* Skel = Units->Units.Last().Skel) Skel->SetWorldLocation(At); // it is not placed until its first tick
				Units->CrushAt(FVector(At), 20, FVector(0, 0, -10));
				for (int32 n = 0; n < 3; ++n) Fx->Limb(FTransform(FMath::VRand().Rotation(), P + FVector(n * 20, 40, 600)), FVector(14, 14, 60), FVector(0, 0, -200), FLinearColor(.4f, .2f, .2f));
			}
		}
	}
	if (Stage == 2 && Clock > 9.5f)
	{
		Stage = 3;
		for (int32 L = 0; L < 3; ++L)
		{
			FString S;
			for (const double Z : Units->BodyHeights(Lane(L), 7 * M)) S += FString::Printf(TEXT(" %.0f"), Z);
			UE_LOG(LogZvA, Display, TEXT("ZVA_DROP on %s: bodies lie at%s cm"), Names[L], *S);
		}
	}
}
