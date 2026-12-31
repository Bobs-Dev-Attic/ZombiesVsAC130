// Test reel (-ZvADemo): one close-up per surface, plus a building brought down on a crowd.
#include "ZvAGameMode.h"
#include "ZvACombat.h"
#include "ZvAFx.h"
#include "ZvAGunship.h"
#include "ZvATerrain.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HighResScreenshot.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

void AZvAGameMode::Demo(float Dt)
{
	static const TCHAR* Names[] = {TEXT("brick"), TEXT("siding"), TEXT("concrete"), TEXT("dirt"), TEXT("cement"), TEXT("snow"), TEXT("water"), TEXT("trees"), TEXT("tower"), TEXT("fire"), TEXT("domino"), TEXT("shells"), TEXT("debris"), TEXT("burning"), TEXT("cast")};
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
	const FVector Range(AZvAWorld::RangeX, S == 11 ? 70 * M : S == 12 ? -70 * M : S == 13 ? 35 * M : S == 14 ? 110 * M : 0, 0);
	if (T0 <= 0 && S >= 10 && S != 14)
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
		const double D = S == 10 ? 48 * M : S == 14 ? 15 * M : S >= 11 ? 46 * M : S == 8 ? 62 * M : bB ? 34 * M : 21 * M;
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
		Eye.Z = FMath::Max(Land->HeightAt(Eye.X, Eye.Y), DemoP.Z) + (S == 14 ? 5 : S >= 10 ? 16 : S == 8 ? 18 : bB ? 13 : 8) * M;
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
		}
		DemoCount = FIntVector4(Units->Crushed, Units->Severed, Units->Burst, WorldGen->PiecesBroken);
	}
	// Small shells first, so the parts show, then the howitzer.
	const FVector Off = DemoCam->GetActorRightVector().GetSafeNormal2D() * 350;
	if (S == 14) { if (At(2.3f)) Combat->Detonate(DemoP + FVector(0, -5 * M, 0), EZvAWeapon::Gun40); }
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
