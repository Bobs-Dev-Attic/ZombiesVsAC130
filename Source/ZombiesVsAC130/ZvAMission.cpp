#include "ZvAMission.h"
#include "ZvABoat.h"
#include "ZvAOptions.h"
#include "ZvAAudio.h"
#include "ZvACombat.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvARides.h"
#include "ZvASupply.h"
#include "ZvAWorld.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"

static const FVector RangeC(AZvAWorld::RangeX, 0, 0);
static const FLinearColor Amber(1.f, .72f, .2f), Red(1.f, .25f, .18f), Green(.35f, 1.f, .5f);

static FString ProgressFile() { return FZvAStore::Path(TEXT("ZvAProgress.txt")); }
static FString GradeKey(int32 Set, int32 Mission)
{
	static const TCHAR* const Names[] = {TEXT(""), TEXT("Random"), TEXT("Clear"), TEXT("Fun"), TEXT("FunRandom"), TEXT("FunClear")};
	return FString::Printf(TEXT("%sMission%d"), Names[Set], Mission);
}

AZvAMission::AZvAMission() { PrimaryActorTick.bCanEverTick = true; }

/** Columns are found by name. Ids look like vo_trn_010_fire_control: mission line TRN_010, spoken by Fire Control. */
bool AZvAMission::ParseLines(const FString& Csv, TArray<FZvALine>& Out, FString& Error)
{
	const FCsvParser Parser(Csv);
	const FCsvParser::FRows& Rows = Parser.GetRows();
	if (Rows.Num() < 2) { Error = TEXT("no rows"); return false; }
	int32 Id = -1, Tx = -1, So = -1;
	for (int32 i = 0; i < Rows[0].Num(); ++i)
	{
		const FString H = FString(Rows[0][i]).TrimStartAndEnd();
		if (H.Equals(TEXT("Id"), ESearchCase::IgnoreCase)) Id = i;
		if (H.Equals(TEXT("Quote"), ESearchCase::IgnoreCase)) Tx = i;
		if (H.Equals(TEXT("Sound"), ESearchCase::IgnoreCase)) So = i;
	}
	if (Id < 0 || Tx < 0) { Error = TEXT("needs Id and Quote columns"); return false; }
	TSet<FName> Seen;
	for (const FZvALine& L : Out) Seen.Add(L.Id);
	for (int32 r = 1; r < Rows.Num(); ++r)
	{
		if (Rows[r].Num() <= FMath::Max(Id, Tx)) continue;
		FZvALine L;
		L.File = FString(Rows[r][Id]).TrimStartAndEnd();
		L.Text = FString(Rows[r][Tx]).TrimStartAndEnd();
		L.bRadio = Rows[r].IsValidIndex(So) && FString(Rows[r][So]).Contains(TEXT("radio"));
		TArray<FString> Bits;
		L.File.ParseIntoArray(Bits, TEXT("_"));
		if (Bits.Num() < 4 || Bits[0] != TEXT("vo")) { Error = FString::Printf(TEXT("Id '%s' should look like vo_trn_010_sensor"), *L.File); return false; }
		L.Id = *(Bits[1] + TEXT("_") + Bits[2]).ToUpper();
		for (int32 b = 3; b < Bits.Num(); ++b) L.Speaker += (b > 3 ? TEXT(" ") : TEXT("")) + Bits[b].Left(1).ToUpper() + Bits[b].Mid(1);
		if (Seen.Contains(L.Id)) { Error = FString::Printf(TEXT("duplicate line %s"), *L.Id.ToString()); return false; }
		Seen.Add(L.Id);
		Out.Add(MoveTemp(L));
	}
	return Out.Num() > 0;
}

bool AZvAMission::LoadSheets(TArray<FZvALine>& Out, FString& Error)
{
	// One sheet for everything that is said. Its Sound column tells radio from crew voices.
	const TCHAR* Name = TEXT("all-voice-lines.csv");
	FString Csv;
	if (!FFileHelper::LoadFileToString(Csv, *(FPaths::ProjectContentDir() / TEXT("Data") / Name))) { Error = FString(Name) + TEXT(" is missing"); return false; }
	if (!ParseLines(Csv, Out, Error)) { Error = FString(Name) + TEXT(": ") + Error; return false; }
	return true;
}

void AZvAMission::Setup(int32 InMission, int32 StartPhase, bool bInBot)
{
	Index = Choice = FMath::Clamp(InMission, 0, NumMissions - 1);
	const TMap<FString, FString> Kept = FZvAStore::Load(ProgressFile());
	for (int32 s = 0; s < 6; ++s) for (int32 i = 0; i < NumMissions; ++i) Tops[s][i] = Kept.FindRef(GradeKey(s, i));
	bBot = bInBot;
	// -ZvAPlane=0/1 forces an aircraft. The last pick also lives here, because every mission reloads the map.
	static int32 Picked = -1;
	LastPick = &Picked;
	int32 Plane = Picked;
	if (Plane < 0 && !FParse::Value(FCommandLine::Get(), TEXT("ZvAPlane="), Plane)) Plane = Kept.FindRef(TEXT("Ghostrider")) == TEXT("1");
	FZvAHangar& Hangar = FZvAHangar::Get();
	Hangar.bGhost = bPickGhost = Plane > 0;
	// Grades from before there was a hangar count towards it.
	if (!Hangar.bFound && !FZvAOptions::IsTest()) { for (const FString& Was : Tops[0]) Hangar.Points += FZvAHangar::Worth(Was, TEXT("")); Hangar.bFound = true; Hangar.Save(); }
	FString Error;
	TArray<FZvALine> All;
	if (!LoadSheets(All, Error)) UE_LOG(LogZvA, Error, TEXT("Voice sheets: %s"), *Error);
	TArray<TPair<FString, bool>> Want;
	for (FZvALine& L : All) { Lines.Add(L.Id, L); Want.Emplace(L.File, !L.bRadio); }
	const int32 Recorded = AZvAGameMode::Get(this)->Audio->PrepareVoices(Want);
	UE_LOG(LogZvA, Display, TEXT("ZVA_VOICES %d lines, %d recorded"), Lines.Num(), Recorded);
	bStarted = true;
	Go(InMission < 0 ? EZvAPhase::Title : InMission > 0 ? EZvAPhase::Live : (EZvAPhase)FMath::Max(StartPhase, 1));
}

void AZvAMission::PickAircraft(bool bGhost)
{
	FZvAHangar::Get().bGhost = bPickGhost = bGhost;
	*LastPick = bGhost;
	Dress();
	if (FZvAOptions::IsTest()) return;
	TMap<FString, FString> Kept = FZvAStore::Load(ProgressFile());
	Kept.Add(TEXT("Ghostrider"), bGhost ? TEXT("1") : TEXT("0"));
	FZvAStore::Save(ProgressFile(), Kept);
}

void AZvAMission::Dress()
{
	Fit(Choice, true);
	AZvAGameMode::Get(this)->Gunship->Rearm();
}

void AZvAMission::Say(std::initializer_list<const TCHAR*> Ids) 
{
	// A few mission lines name the Spooky's guns; the Ghostrider crew say it their way.
	static const TMap<FName, FName> Ghost = {{TEXT("TWN_003"), TEXT("GST_030")}, {TEXT("TWN_020"), TEXT("GST_031")}, {TEXT("CVY_021"), TEXT("GST_032")}};
	const bool bGh = AZvAGameMode::Get(this)->Gunship->bGhost;
	for (const TCHAR* I : Ids) { const FName* Alt = bGh ? Ghost.Find(I) : nullptr; Queue.Add(Alt ? *Alt : FName(I)); }
}

void AZvAMission::Bark(const TCHAR* Id, float Cd)
{
	const double T = GetWorld()->GetTimeSeconds();
	const double* L = LastSaid.Find(Id);
	if (L && T - *L < Cd) return;
	LastSaid.Add(Id, T);
	if (Queue.Num() < 2) Queue.Add(Id);
}

bool AZvAMission::Pressed(std::initializer_list<FKey> Keys) const
{
	const AZvAPlayerController* PC = Cast<AZvAPlayerController>(GetWorld()->GetFirstPlayerController());
	if (PC && PC->bPageHadKeys) return false;
	for (const FKey& K : Keys) if (PC && PC->WasInputKeyJustPressed(K)) return true;
	return false;
}

void AZvAMission::TickTalk(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (bTalking)
	{
		const bool bSkip = Phase != EZvAPhase::Title && Pressed({EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom});
		if ((TalkLeft -= Dt) <= 0 || bSkip) { bTalking = false; Gap = .3f; G->Audio->StopVoice(); }
		return;
	}
	const double T = GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < Chatter.Num();)
	{
		if (Chatter[i].Until >= T) { ++i; continue; }
		Chatter.RemoveAt(i);
		while (Chatter.IsValidIndex(i) && Chatter[i].bReply) Chatter.RemoveAt(i);
	}
	if ((Gap -= Dt) > 0 || (Queue.IsEmpty() && Chatter.IsEmpty())) return;
	const FName Id = Queue.Num() ? Queue[0] : Chatter[0].Id;
	if (Queue.Num()) Queue.RemoveAt(0); else Chatter.RemoveAt(0);
	++Said.FindOrAdd(Id);
	// Remarks about guns and cameras that the AC-47 has never had
	static const TMap<FName, FName> Old = {{TEXT("SQD_015"), TEXT("DLT_015")}, {TEXT("CTK_043"), TEXT("DLT_028")}, {TEXT("CTK_062"), TEXT("CTK_060")}};
	static const TMap<FName, FName> First = {{TEXT("CTK_062"), TEXT("CTK_060")}, {TEXT("CTK_063"), TEXT("LAO_008")}};
	const FName* Alt = G->Gunship->bOld ? Old.Find(Id) : G->Gunship->Era == EZvAPlane::AC130A ? First.Find(Id) : nullptr;
	// Squads from the country itself have their own voices for what every squad calls in: SQD_014 is LON_114 in London.
	FName Ours = Alt ? *Alt : Id;
	if (const FString Name = Id.ToString(); Name.StartsWith(TEXT("SQD_01")) || Name.StartsWith(TEXT("SQD_02")))
		if (const TCHAR* City = ZvAPlace() == EZvAPlace::London ? TEXT("LON_1") : ZvAPlace() == EZvAPlace::Moscow ? TEXT("MOS_1") : ZvAPlace() == EZvAPlace::Giza ? TEXT("GIZ_1") : ZvAPlace() == EZvAPlace::Wall ? TEXT("WAL_1") : ZvAPlace() == EZvAPlace::Tibet ? TEXT("TIB_1") : ZvAPlace() == EZvAPlace::Sydney ? TEXT("SYD_1") : nullptr) Ours = *(City + Name.Right(2));
	const FZvALine* L = Lines.Find(Ours);
	if (!L) { ++MissingLines; UE_LOG(LogZvA, Error, TEXT("Voice line %s is not in the sheet"), *Id.ToString()); return; }
	Now = *L;
	bTalking = true;
	const float Voice = G->Audio->PlayVoice(L->File);
	bVoiced = Voice > 0;
	TalkLeft = Voice > 0 ? Voice + .25f : 1.1f + L->Text.Len() / 15.5f;
	if (!L->bRadio || Voice <= 0) G->Sound(TEXT("squelch"), .5f);
	UE_LOG(LogZvA, Verbose, TEXT("[%s] %s"), *L->Speaker, *L->Text);
}

void AZvAMission::Go(EZvAPhase P)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAGunship* S = G->Gunship;
	UE_LOG(LogZvA, Display, TEXT("ZVA_PHASE %d at %.1f s"), (int32)P, GetWorld()->GetTimeSeconds());
	Phase = P;
	if (P <= EZvAPhase::Intro || P == EZvAPhase::Live) FZvAFun::Begin(GetWorld(), P == EZvAPhase::Live && Index > 0);
	PhaseTime = 0;
	Step = 0;
	HoldFrac = 0;
	Markers.Reset();
	Progress.Reset();
	Hint.Reset();
	Queue.Reset();
	Chatter.Reset();
	Watch = FWatch();
	SaidLow = SaidEmpty = 0;
	StillFor = 0;
	WasNext = 99;
	bGreenAsked = false;
	Targets.Reset();
	Points.Reset();
	bTalking = false;
	G->Audio->StopVoice();
	S->bInputOn = P != EZvAPhase::Title && P != EZvAPhase::Debrief && P != EZvAPhase::Failed;
	S->bWeaponsFree = P >= EZvAPhase::Gun25 && P <= EZvAPhase::Live && P != EZvAPhase::Transit;
	S->SetExternal(!S->bInputOn);
	// The lessons are about the Spooky's three guns, so training is always flown in it.
	Fit(P == EZvAPhase::Title ? Choice : Index, P == EZvAPhase::Title);
	S->Rearm();
	const uint8 Unlock[] = {1, 1, 1, 1, 3, 7, 7, 7, 7, 7, 7};
	S->Unlocked = Index > 0 ? S->LoadMask() : Unlock[(int32)P];
	if (P == EZvAPhase::Live && Index > 0)
	{
		StartSortie();
		if (const int32 V = FZvAOptions::Get().View; V > 0) S->SetSensor((EZvASensor)(V - 1));
		return;
	}
	auto Truck = [&](double X, double Y, double Yaw) { Targets.Add(G->Rides->Park(EZvARide::ArmyTruck, FVector2D(RangeC) + FVector2D(X, Y) * M, Yaw, FLinearColor(.42f, .30f, .16f), .42f)); };
	if (P >= EZvAPhase::Intro && P <= EZvAPhase::Thermal) S->SetOrbit(RangeC, P == EZvAPhase::Intro || S->Aim.X < 100 * M);
	switch (P)
	{
	case EZvAPhase::Title: S->SetOrbit(FVector::ZeroVector, true); break;
	case EZvAPhase::Intro:
		Objective = TEXT("Listen to the brief");
		Hint = TEXT("SPACE skips a line");
		Say({TEXT("TRN_001"), TEXT("TRN_002"), TEXT("TRN_003"), TEXT("TRN_004")});
		break;
	case EZvAPhase::Slew:
		Objective = TEXT("Hold the crosshair on each marker");
		Hint = TEXT("MOUSE slews the camera    MOUSE WHEEL zooms    ") + FZvAOptions::Label(FZvAOptions::Get().Outside) + TEXT(" outside view");
		Points = {RangeC + FVector(-45, 40, 0) * M, RangeC + FVector(60, 25, 0) * M, RangeC + FVector(5, -65, 0) * M};
		Say({TEXT("TRN_010")});
		break;
	case EZvAPhase::Gun25:
		Objective = TEXT("Cut down the dummies with the 25mm");
		Hint = TEXT("HOLD ") + FZvAOptions::Label(FZvAOptions::Get().Fire) + TEXT(" to fire. Short bursts keep the barrels cool.  1 again loads armour piercing");
		S->Select(EZvAWeapon::Gun25);
		for (int32 i = 0; i < 12; ++i) G->Units->Spawn(EZvAUnit::Dummy, RangeC + FVector(-30 + (i % 4) * 6 + (i / 4) * 22, -30 + (i / 4) * 28, 0) * M, 1, true);
		Say({TEXT("TRN_020"), TEXT("TRN_021")});
		break;
	case EZvAPhase::Gun40:
		Objective = TEXT("Destroy the trucks with the 40mm");
		Hint = TEXT("2 selects the Bofors.  2 again loads incendiary");
		Truck(-40, 10, 20); Truck(15, 50, 80); Truck(55, -10, 140); Truck(0, -50, 0);
		Say({TEXT("TRN_030"), TEXT("TRN_031")});
		break;
	case EZvAPhase::Gun105:
		Objective = TEXT("Level the condemned block with the 105mm");
		Hint = TEXT("3 selects the howitzer. One shell every 7.5 seconds, so make it count.  3 again: DELAY bursts inside, AIR bursts overhead");
		Targets.Add(G->WorldGen->AddBuilding(FVector2D(RangeC), 12, FIntVector(5, 4, 5), FLinearColor(.36f, .16f, .10f), .1f, EZvAMat::Brick));
		for (int32 i = 0; i < 14; ++i) G->Units->Spawn(EZvAUnit::Dummy, RangeC + FVector(FMath::Cos(i * .45) * 19, FMath::Sin(i * .45) * 19, 0) * M, 2, true);
		Say({TEXT("TRN_040"), TEXT("TRN_041")});
		break;
	case EZvAPhase::Thermal:
		Objective = TEXT("Switch to thermal and clear the infected");
		Hint = FZvAOptions::Label(FZvAOptions::Get().Sensor) + TEXT(" cycles DAY, WHITE HOT, BLACK HOT");
		for (int32 i = 0; i < 9; ++i) G->Units->Spawn(i % 3 ? EZvAUnit::Zombie : EZvAUnit::Runner, G->WorldGen->FindOpen(RangeC, 25 * M, 85 * M), 3, true);
		for (int32 i = 0; i < 3; ++i) G->Units->Spawn(EZvAUnit::Soldier, RangeC + FVector(-92, -6 + i * 6, 0) * M, 4, true);
		Say({TEXT("TRN_050"), TEXT("TRN_051")});
		break;
	case EZvAPhase::Transit:
		Objective = TEXT("Exercise cancelled. Break for Shelter Echo");
		S->SetOrbit(FVector::ZeroVector, false);
		Say({TEXT("TRN_060"), TEXT("TRN_061"), TEXT("TRN_062"), TEXT("TRN_063")});
		break;
	case EZvAPhase::Live:
	{
		G->Units->Clear(false);
		G->Units->CiviliansSaved = G->Units->CiviliansLost = G->Units->FriendlyFire = G->Units->SoldiersLost = G->Units->SoldiersSent = 0;
		G->Units->BunkerHp = 100;
		for (int32& K : G->Units->Kills) K = 0;
		for (int32& F : G->Combat->Fired) F = 0;
		G->Units->BiggestBlast = 0;
		ShotHits = 0;
		CivTotal = 0;
		NextEvent = 0;
		LiveTime = 0;
		Objective = TEXT("Cover the civilians until they reach the shelter");
		Hint = TEXT("BLUE boxes are friendly. Keep the 105 well away from them");
		S->SetOrbit(FVector::ZeroVector, S->GetActorLocation().Size2D() > 480 * M);
		for (int32 i = 0; i < 8; ++i)
		{
			const double A = i * UE_DOUBLE_PI / 4 + .39;
			G->Units->Spawn(EZvAUnit::Soldier, FVector(FMath::Cos(A), FMath::Sin(A), 0) * 24 * M, 5, true);
		}
		Say({TEXT("TRN_070")});
		break;
	}
	case EZvAPhase::Debrief:
	{
		const AZvAUnits* U = G->Units;
		S->SetSensor(EZvASensor::Day);
		if (Index == 0)
		{
			const float Save = CivTotal ? (float)U->CiviliansSaved / CivTotal : 0;
			Results = {{TEXT("Civilians safe"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("Shelter"), FString::Printf(TEXT("%.0f%%"), U->BunkerHp)}};
			Finish(Save, U->BunkerHp);
			Say({Save > .85f ? TEXT("TRN_090") : TEXT("TRN_091"), TEXT("TRN_092")});
		}
		if (U->SoldiersSent) Results.Add({TEXT("Allied soldiers lost"), FString::Printf(TEXT("%d of %d"), U->SoldiersLost, U->SoldiersSent)});
		SaveGrade();
		UE_LOG(LogZvA, Display, TEXT("ZVA_RESULT mission=%d pass grade=%s score=%.0f time=%.0f saved=%d/%d lost=%d soldiers=%d ff=%d bunker=%.0f trucks=%d kills=%d/%d/%d missing=%d"), Index, *Grade, Score, LiveTime, U->CiviliansSaved, CivTotal, U->CiviliansLost,
			U->SoldiersLost, U->FriendlyFire, U->BunkerHp, G->Rides->Arrived, U->Kills[0], U->Kills[1], U->Kills[2], MissingLines);
		break;
	}
	case EZvAPhase::Failed:
		S->SetSensor(EZvASensor::Day);
		if (Index == 0) { Say({TEXT("TRN_095")}); Results = {{TEXT("Civilians safe"), FString::Printf(TEXT("%d of %d"), G->Units->CiviliansSaved, CivTotal)}, {TEXT("Shelter"), FString::Printf(TEXT("%.0f%%"), G->Units->BunkerHp)}}; }
		else
		{
			switch ((EZvAJob)Index)
			{
			case EZvAJob::Rescue: if (Sites[0].Hp <= 0) Say({TEXT("RSQ_110")}); break;
			case EZvAJob::Bridge: Say({TEXT("BRG_108")}); break;
			case EZvAJob::Convoy: Say({TEXT("CVY_108")}); break;
			case EZvAJob::Pass: if (Sites[0].Hp <= 0) Say({TEXT("LAO_095")}); break;
			case EZvAJob::Delta: if (Sites[0].Hp <= 0) Say({TEXT("DLT_095")}); break;
			case EZvAJob::Field: if (RunwayLeft() <= 0) Say({TEXT("GRN_095")}); break;
			case EZvAJob::AnLoc: if (Sites[0].Hp <= 0) Say({TEXT("ANL_095")}); break;
			case EZvAJob::Pacora: Say({AZvAGameMode::Get(this)->WorldGen->BridgeHealth(AZvAGameMode::Get(this)->WorldGen->Bridges[1]) <= 0 ? TEXT("PAN_096") : TEXT("PAN_095")}); break;
			case EZvAJob::London: if (Sites[1].Hp <= 0 || Sites[2].Hp <= 0) Say({TEXT("LON_095")}); else if (Sites[0].Hp <= 0) Say({TEXT("LON_096")}); break;
			case EZvAJob::School: if (AZvAGameMode::Get(this)->Rides->Lost) Say({TEXT("SCH_095")}); break;
			case EZvAJob::Moscow: if (Sites[0].Hp <= 0) Say({TEXT("MOS_095")}); break;
			case EZvAJob::Custom: if (Sites[0].Hp <= 0) Say({TEXT("CST_095")}); break;
			default: break;
			}
			Say({TEXT("MIS_095"), TEXT("CTK_108")});
		}
		if (G->Units->SoldiersSent) Results.Add({TEXT("Allied soldiers lost"), FString::Printf(TEXT("%d of %d"), G->Units->SoldiersLost, G->Units->SoldiersSent)});
		UE_LOG(LogZvA, Display, TEXT("ZVA_RESULT mission=%d fail reason=%s time=%.0f saved=%d/%d lost=%d ff=%d bunker=%.0f"), Index, *FailReason, LiveTime, G->Units->CiviliansSaved, CivTotal, G->Units->CiviliansLost, G->Units->FriendlyFire, G->Units->BunkerHp);
		break;
	default: break;
	}
}

void AZvAMission::Finish(float Main, float Health)
{
	const AZvAUnits* U = AZvAGameMode::Get(this)->Units;
	Score = Main * 70 + Health * .2f + Accuracy() * 10 - U->FriendlyFire * 8 - FMath::Min(U->SoldiersLost * 1.5f, 20.f);
	Grade = Score >= 90 ? TEXT("S") : Score >= 78 ? TEXT("A") : Score >= 62 ? TEXT("B") : TEXT("C");
}

void AZvAMission::SaveGrade()
{
	if (Index == (int32)EZvAJob::Custom) return; // anyone could build themselves an easy one
	auto Rank = [](const FString& S) { int32 I = -1; FString(TEXT("CBAS")).FindChar(S.IsEmpty() ? TEXT('?') : S[0], I); return I; };
	const bool bFun = FZvAFun::Now().bOn;
	const int32 Set = Index > 0 ? TopSet(bFun, AZvAGameMode::Get(this)->Weather.Flown) : bFun ? 3 : 0;
	FString& Top = Tops[Set][Index];
	if (!bFun)
	{
		// The same mission pays once, whatever the weather was.
		FString Had;
		for (int32 s = 0; s < 3; ++s) if (Rank(Tops[s][Index]) > Rank(Had)) Had = Tops[s][Index];
		const int32 Won = FZvAHangar::Worth(Grade, Had);
		FZvAHangar::Get().Points += Won;
		FZvAHangar::Get().Save();
		Results.Add({TEXT("Hangar points"), FString::Printf(TEXT("+%d"), Won)});
	}
	if (FZvAOptions::IsTest() || Rank(Grade) <= Rank(Top)) return;
	Top = Grade;
	TMap<FString, FString> Kept = FZvAStore::Load(ProgressFile());
	Kept.Add(GradeKey(Set, Index), Grade);
	FZvAStore::Save(ProgressFile(), Kept);
}

float AZvAMission::Accuracy() const
{
	const AZvACombat* C = AZvAGameMode::Get(this)->Combat;
	int32 Shots = 0;
	for (int32 i = 0; i < (int32)EZvAWeapon::Count; ++i) Shots += C->Fired[i] / (i == (int32)EZvAWeapon::Gun25 ? 20 : i == (int32)EZvAWeapon::Gun30 ? 4 : i == (int32)EZvAWeapon::Mini ? 45 : i == (int32)EZvAWeapon::Gun20 ? 26 : i == (int32)EZvAWeapon::Laser ? 30 : 1);
	return Shots ? FMath::Min(1.f, (float)ShotHits / Shots) : 0;
}

void AZvAMission::OnUnitDied(EZvAUnit T, int32 Group, int32 Weapon)
{
	if (Weapon >= 0 && T <= EZvAUnit::Brute) ++ShotHits;
	if (Phase != EZvAPhase::Live && Phase != EZvAPhase::Thermal) return;
	if (Weapon >= 0 && (T == EZvAUnit::Civilian || T == EZvAUnit::Soldier)) UE_LOG(LogZvA, Display, TEXT("ZVA_FRIENDLY group %d hit by weapon %d at %.0f s"), Group, Weapon, LiveTime);
	if (Weapon >= 0 && (T == EZvAUnit::Civilian || T == EZvAUnit::Soldier)) Bark(Index ? TEXT("MIS_082") : TEXT("TRN_082"), 8);
	else if (T == EZvAUnit::Civilian) Bark(TEXT("TRN_083"), 20);
	if (T == EZvAUnit::Brute && Weapon >= 0) Bark(TEXT("TRN_085"), 15);
}

void AZvAMission::OnImpact(const FVector& P, EZvAWeapon W, float Scale)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (Phase == EZvAPhase::Live) { G->Rides->Blast(P, W, Scale); if (Boats.Num()) HitBoats(P, W, Scale); }
	const FZvAWeaponSpec& Sp = ZvASpec(W);
	if (Phase == EZvAPhase::Live && Sp.Punch != EZvAPunch::Small && (Watch.In <= 0 || W != EZvAWeapon::Gun40))
	{
		Watch = {.9f, (int32)W, G->Units->Kills[(int32)W], G->WorldGen->Collapses, G->Units->Crawlers, P};
		for (const FSite& K : Sites) Watch.bOurs |= !K.bLost && K.Building >= 0 && FVector::Dist2D(P, K.P) < K.Radius + Sp.BlockRadius;
		if (Watch.bOurs && Index == (int32)EZvAJob::Rescue) Bark(TEXT("RSQ_103"), 25);
		if (Index == (int32)EZvAJob::Bridge && Sp.Punch == EZvAPunch::Large && FVector::Dist2D(P, G->WorldGen->GoalAt(2)) < 22 * M && G->Units->NearestFriendly(P) < 45 * M) Bark(TEXT("BRG_105"), 20);
	}
	if (Sp.Punch == EZvAPunch::Large || Sp.Guide != EZvAGuide::None)
	{
		if (Index == 0 && Phase == EZvAPhase::Live && P.Size2D() < 14 * M) G->Units->BunkerHp = FMath::Max(0.f, G->Units->BunkerHp - 22);
		if (Phase == EZvAPhase::Live && G->Units->NearestFriendly(P) < Sp.Danger) Bark(TEXT("TRN_081"), 14);
	}
}

void AZvAMission::SpawnZombies(EZvAUnit T, int32 N, double Angle, double Spread, double R)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const double A = FMath::DegreesToRadians(Angle);
	const FVector C = FVector(FMath::Cos(A), FMath::Sin(A), 0) * R;
	for (int32 i = 0; i < N; ++i) G->Units->Spawn(T, G->WorldGen->FindOpen(C, 0, Spread), 10);
}

void AZvAMission::SpawnCivs(int32 N, double Angle, double R)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const double A = FMath::DegreesToRadians(Angle);
	const FVector C = G->WorldGen->FindOpen(FVector(FMath::Cos(A), FMath::Sin(A), 0) * R, 0, 20 * M);
	for (int32 i = 0; i < N; ++i) if (G->Units->Spawn(EZvAUnit::Civilian, G->WorldGen->FindOpen(C, 0, 6 * M), 11)) ++CivTotal;
	Points.Add(C);
}

void AZvAMission::TickLive(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	LiveTime += Dt;
	U->BunkerHp = FMath::Max(0.f, U->BunkerHp - U->Gnaw[0]);
	U->Gnaw[0] = 0;
	const FEvent Events[] = {
		{2,   [&] { SpawnCivs(5, 45, 150 * M);  SpawnZombies(EZvAUnit::Zombie, 14, 48, 22 * M, 215 * M); SpawnZombies(EZvAUnit::Zombie, 7, 70, 14 * M, 105 * M); }},
		{17,  [&] { SpawnZombies(EZvAUnit::Zombie, 16, 180, 40 * M, 205 * M); }},
		{28,  [&] { Say({TEXT("TRN_071")}); SpawnCivs(6, 135, 155 * M); SpawnZombies(EZvAUnit::Zombie, 14, 130, 25 * M, 215 * M); SpawnZombies(EZvAUnit::Zombie, 8, 112, 14 * M, 105 * M); SpawnZombies(EZvAUnit::Runner, 4, 150, 15 * M, 235 * M); }},
		{44,  [&] { SpawnZombies(EZvAUnit::Zombie, 18, 270, 40 * M, 205 * M); }},
		{56,  [&] { Say({TEXT("TRN_072")}); SpawnCivs(6, 225, 155 * M); SpawnZombies(EZvAUnit::Runner, 9, 222, 20 * M, 245 * M); SpawnZombies(EZvAUnit::Zombie, 9, 250, 16 * M, 110 * M); }},
		{74,  [&] { Say({TEXT("TRN_073")}); SpawnZombies(EZvAUnit::Brute, 3, 90, 15 * M, 160 * M); SpawnZombies(EZvAUnit::Zombie, 16, 90, 30 * M, 180 * M); }},
		{88,  [&] { Say({TEXT("TRN_074")}); SpawnCivs(7, 315, 150 * M); SpawnZombies(EZvAUnit::Zombie, 14, 312, 25 * M, 215 * M); SpawnZombies(EZvAUnit::Zombie, 9, 292, 15 * M, 105 * M); SpawnZombies(EZvAUnit::Runner, 5, 330, 15 * M, 235 * M); }},
		{108, [&] { Say({TEXT("TRN_075"), TEXT("TRN_076")}); SpawnZombies(EZvAUnit::Zombie, 60, 0, 38 * M, 215 * M); SpawnZombies(EZvAUnit::Brute, 2, 0, 10 * M, 215 * M); }},
	};
	if (NextEvent < UE_ARRAY_COUNT(Events) && LiveTime >= Events[NextEvent].T) Events[NextEvent++].Do();
	if (U->BunkerHp < 55) Bark(TEXT("TRN_084"), 40);
	const int32 Left = U->CountType(EZvAUnit::Civilian);
	Progress = FString::Printf(TEXT("SAFE %d   RUNNING %d   LOST %d/%d   SHELTER %.0f%%"), U->CiviliansSaved, Left, U->CiviliansLost, MaxCivLost, U->BunkerHp);
	Markers.Reset();
	Markers.Add({FVector(0, 0, 500), TEXT("SHELTER ECHO"), Green});
	if (LiveTime > 108 && LiveTime < 135) Markers.Add({FVector(FMath::Max(60.0, 225 - (LiveTime - 108) * 2.4) * M, 0, 0), TEXT("HORDE"), Red});

	FailReason.Reset();
	if (U->CiviliansLost >= MaxCivLost) FailReason = TEXT("Too many civilians were lost");
	else if (U->BunkerHp <= 0) FailReason = TEXT("Shelter Echo was overrun");
	else if (U->FriendlyFire >= 6) FailReason = TEXT("Too many friendlies hit by your guns");
	if (!FailReason.IsEmpty()) { Go(EZvAPhase::Failed); return; }
	if (NextEvent == UE_ARRAY_COUNT(Events) && LiveTime > 118 && Left == 0 && (U->CountZombies() <= 5 || LiveTime > LiveLength + 40)) Go(EZvAPhase::Debrief);
}

void AZvAMission::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bStarted) return;
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAGunship* S = G->Gunship;
	PhaseTime += Dt;
	TickTalk(Dt);
	const EZvAPhase Was = Phase;
	auto Next = [&](const TCHAR* Praise)
	{
		// Let the last hit play out, say well done, then move on.
		if (Step == 100) { if (Quiet() && PhaseTime > 1.5f) Go((EZvAPhase)((int32)Phase + 1)); return; }
		Step = 100;
		PhaseTime = 0;
		Queue.Reset();
		Markers.Reset();
		if (Praise) Say({Praise});
		G->Sound(TEXT("good"), .5f);
	};
	switch (Phase)
	{
	case EZvAPhase::Title:
		TickMenu();
		break;
	case EZvAPhase::Intro:
	case EZvAPhase::Transit:
		if (Quiet() && PhaseTime > 2) Go((EZvAPhase)((int32)Phase + 1));
		break;
	case EZvAPhase::Slew:
		if (Step >= Points.Num()) { Next(TEXT("TRN_011")); break; }
		Markers.Reset();
		Markers.Add({Points[Step], FString::Printf(TEXT("MARK %d"), Step + 1), Amber});
		HoldFrac = FVector::Dist2D(S->Aim, Points[Step]) < 7 * M ? HoldFrac + Dt / .9f : FMath::Max(0.f, HoldFrac - Dt * 2);
		if (HoldFrac >= 1) { HoldFrac = 0; ++Step; G->Sound(TEXT("good"), .4f); }
		Progress = FString::Printf(TEXT("%d / %d"), FMath::Min(Step, 3), Points.Num());
		break;
	case EZvAPhase::Gun25:
	{
		const int32 Left = G->Units->CountGroup(1);
		Progress = FString::Printf(TEXT("%d / 12"), 12 - Left);
		if (Step != 100) { Markers.Reset(); for (const AZvAUnits::FUnit& U : G->Units->Units) if (U.Group == 1) Markers.Add({U.P + FVector(0, 0, 110), TEXT(""), Amber}); }
		if (S->bJammedHot) Bark(TEXT("TRN_022"), 25);
		if (Left == 0 || Step == 100) Next(TEXT("TRN_023"));
		break;
	}
	case EZvAPhase::Gun40:
	{
		int32 Done = 0;
		if (Step != 100) Markers.Reset();
		for (int32 T : Targets)
		{
			if (G->Rides->Integrity(T) < .5f) ++Done; else if (Step != 100) Markers.Add({G->Rides->Where(T), TEXT("TRUCK"), Amber});
		}
		Progress = FString::Printf(TEXT("%d / %d"), Done, Targets.Num());
		if (Done == Targets.Num() || Step == 100) Next(TEXT("TRN_032"));
		break;
	}
	case EZvAPhase::Gun105:
	{
		const AZvAWorld::FBuilding& B = G->WorldGen->Buildings[Targets[0]];
		Progress = FString::Printf(TEXT("STRUCTURE %d%%"), FMath::RoundToInt32(B.Integrity() * 100));
		if (Step != 100) { Markers.Reset(); Markers.Add({B.Centre, TEXT("CONDEMNED"), Amber}); }
		if (B.Integrity() < .25f || Step == 100) Next(TEXT("TRN_042"));
		break;
	}
	case EZvAPhase::Thermal:
	{
		const int32 Left = G->Units->CountGroup(3);
		Progress = FString::Printf(TEXT("%d / 9"), 9 - Left);
		if (Left == 0 || Step == 100) Next(TEXT("TRN_052"));
		break;
	}
	case EZvAPhase::Live: if (Index > 0) TickSortie(Dt); else TickLive(Dt); if (Phase == EZvAPhase::Live) { TickCrewTalk(Dt); TickWeather(); } break;
	case EZvAPhase::Debrief:
	case EZvAPhase::Failed:
		if (PhaseTime < 1) break;
		if (Pressed({EKeys::R, EKeys::Gamepad_FaceButton_Bottom})) G->Restart(Index, (int32)EZvAPhase::Live);
		else if (Pressed({EKeys::M, EKeys::Gamepad_FaceButton_Right})) G->Restart(-1);
		else if (Phase == EZvAPhase::Debrief && Pressed({EKeys::N, EKeys::Gamepad_FaceButton_Left})) G->Restart((Index + 1) % (int32)EZvAJob::Custom, 0, FZvAOptions::Get().bFlight);
		break;
	}
	// -ZvAGaze=X -ZvAGazeY=Y: just looks at that spot, in metres, for pictures
	static const FVector Gaze = [] { float X = 1e6, Y = 0; FParse::Value(FCommandLine::Get(), TEXT("ZvAGaze="), X); FParse::Value(FCommandLine::Get(), TEXT("ZvAGazeY="), Y); return FVector(X, Y, 0) * M; }();
	if (bBot && Gaze.X < 1e7 && Phase != EZvAPhase::Title) AZvAGameMode::Get(this)->Gunship->AimAt(Gaze);
	else if (bBot && Phase == Was) Bot(Dt);
}

/** Plays the mission on its own for automated checks (-ZvABot). It reacts late and misses a little, like a person. */
/** -ZvASlop=6: a test player who aims that many metres off. */
static float BotSlop()
{
	static const float S = [] { float V = 0; FParse::Value(FCommandLine::Get(), TEXT("ZvASlop="), V); return V; }();
	return S;
}

void AZvAMission::Bot(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAGunship* S = G->Gunship;
	if (!S->bInputOn) return;
	FVector T = FVector::ZeroVector;
	EZvAWeapon W = EZvAWeapon::Gun25;
	bool bGot = false;
	if (Phase == EZvAPhase::Live || Phase == EZvAPhase::Thermal)
	{
		if (Phase == EZvAPhase::Thermal && S->Sensor == EZvASensor::Day && PhaseTime > 2) S->SetSensor(EZvASensor::WhiteHot);
		if (Phase == EZvAPhase::Live && Index == 0 && S->Sensor != EZvASensor::Day && !FCString::Stristr(FCommandLine::Get(), TEXT("ZvALook="))) S->SetSensor(EZvASensor::Day);
		if (Index == (int32)EZvAJob::Pass) { const EZvASensor Use = FMath::Fmod(LiveTime, 60.f) < 30 ? EZvASensor::Day : EZvASensor::WhiteHot; if (S->Sensor != Use) S->SetSensor(Use); }
		// Takes the camera that sees best, if it has the choice.
		if (S->Eyes == EZvAPlane::Pick && Phase == EZvAPhase::Live && Index > 0 && !FCString::Stristr(FCommandLine::Get(), TEXT("ZvALook=")))
			if (const EZvASensor Use = G->Weather.See(true) > G->Weather.See(false) + .2f ? EZvASensor::WhiteHot : EZvASensor::Day; Index < (int32)EZvAJob::Crash || Index >= (int32)EZvAJob::London) if (S->Sensor != Use) S->SetSensor(Use);
		const float Sight = FMath::Max(.45f, G->Weather.See(S->Sensor != EZvASensor::Day));
		// Goes under the cloud once it is thick, and back up when it thins or nothing is left in reach. -ZvAHigh: never does.
		static const bool bHigh = FParse::Param(FCommandLine::Get(), TEXT("ZvAHigh"));
		if (!bHigh && Phase == EZvAPhase::Live && !S->bLow && LiveTime > BotUp && G->Weather.Now.Cloud > .35f) S->SetLow(true);
		if (S->bLow && G->Weather.Now.Cloud < .25f) S->SetLow(false);
		// Prefer zombies close to people, and lead them by the shell's flight time.
		double Near = 1e12;
		const EZvAWeapon* Gun = S->Load.FindByPredicate([](EZvAWeapon E) { return ZvASpec(E).Punch == EZvAPunch::Small && E != EZvAWeapon::Flare; });
		const EZvAWeapon Light = S->bOwn && Gun ? *Gun : S->Load[0];
		auto Close = [&](const FVector& P) { double D = FMath::Min(G->Units->NearestFriendly(P), 250.0 * M); for (const FSite& K : Sites) if (!K.bLost) D = FMath::Min(D, FMath::Max(FVector::Dist2D(P, K.P) - K.Radius, 0.0)); return D; };
		for (const AZvAUnits::FUnit& U : G->Units->Units)
		{
			if (!U.IsZombie() || FVector::Dist2D(U.P, S->Aim) > (Index == (int32)EZvAJob::Pass ? 420 : 290) * M * Sight) continue;
			if (FVector::Dist2D(U.P, S->TurnCentre()) > S->Reach() - 2 * M || G->Weather.Hides(S->GetActorLocation(), U.P)) continue;
			const double D = Close(U.P) + FVector::Dist2D(U.P, S->Aim) * .35;
			if (D < Near) { Near = D; T = U.P + U.V * .5; bGot = true; }
		}
		if (bGot)
		{
			const double F = Close(T);
			int32 Crowd = 0;
			for (const AZvAUnits::FUnit& U : G->Units->Units) Crowd += U.IsZombie() && FVector::Dist2D(U.P, T) < 16 * M;
			if (S->bOwn)
			{
				// Whatever the player hung on it: the biggest the crowd is worth, or the light gun.
				static const TPair<EZvAWeapon, int32> Any[] = {{EZvAWeapon::Moab, 16}, {EZvAWeapon::Cluster, 9}, {EZvAWeapon::Napalm, 8}, {EZvAWeapon::SmallBomb, 11}, {EZvAWeapon::Gun105, 7}, {EZvAWeapon::SmallGlide, 7}, {EZvAWeapon::Hellfire, 6}, {EZvAWeapon::Griffin, 4}, {EZvAWeapon::Gun40, 1}};
				W = Light;
				for (const auto& C : Any) if (Crowd >= C.Value && S->Ammo[(int32)C.Key] > 0 && S->Cooldown[(int32)C.Key] <= 0 && F > ZvASpec(C.Key).Danger + 4 * M) { W = C.Key; break; }
				if (S->Eyes == EZvAPlane::AC47 && S->Ammo[(int32)EZvAWeapon::Flare] > 0 && S->Cooldown[(int32)EZvAWeapon::Flare] <= 0 && !G->Fx->IsLit(T)) W = EZvAWeapon::Flare;
			}
			else if (S->bGhost)
			{
				// Biggest thing the crowd is worth that is loaded and safe to drop there.
				static const TPair<EZvAWeapon, int32> Heavy[] = {{EZvAWeapon::SmallBomb, 11}, {EZvAWeapon::Gun105, 7}, {EZvAWeapon::SmallGlide, 7}, {EZvAWeapon::Hellfire, 6}, {EZvAWeapon::Griffin, 4}};
				W = F > 16 * M && S->Load.Contains(EZvAWeapon::Gun40) ? EZvAWeapon::Gun40 : Light;
				const bool bComing = G->Combat->InFlight(EZvAWeapon::Gun105) > 0;
				for (const auto& C : Heavy) if (!bComing && Crowd >= C.Value && S->Ammo[(int32)C.Key] > 0 && S->Cooldown[(int32)C.Key] <= 0 && F > ZvASpec(C.Key).Danger + 8 * M) { W = C.Key; break; }
			}
			else if (S->bOld) W = S->Cooldown[(int32)EZvAWeapon::Flare] <= 0 && S->Ammo[(int32)EZvAWeapon::Flare] > 0 && !G->Fx->IsLit(T) ? EZvAWeapon::Flare : EZvAWeapon::Mini;
			else if (F > 45 * M && Crowd >= 7 && S->Cooldown[2] <= 0 && S->Ammo[2] > 0) W = EZvAWeapon::Gun105;
			else if (F > 16 * M && S->Ammo[1] > 0) W = EZvAWeapon::Gun40;
			else W = Light;
		}
		if (Index >= (int32)EZvAJob::Giza && Index <= (int32)EZvAJob::Seattle) BotFar(T, W, bGot, Near);
		// Nothing that leaves a hole may land on the runway.
		if (Index == (int32)EZvAJob::Field && FMath::Abs(T.Y) < 27 * M) W = Light;
		if (Index == (int32)EZvAJob::AnLoc)
		{
			if (bGot && CrateNear(T, 15 * M)) W = Light;
			// The howitzer goes on the strongpoints whenever nothing is close to our people.
			if (S->Cooldown[2] <= 1.5f && S->Ammo[2] > 0 && Near > 22 * M)
				for (int32 h = 0; h < 3; ++h) if (bHiveUp[h]) { T = G->WorldGen->Buildings[G->WorldGen->Hives[h]].Centre; T.Z = 0; W = EZvAWeapon::Gun105; bGot = true; break; }
		}
		if (Index == (int32)EZvAJob::Pacora)
		{
			const double DeckEnd = 46 * M;
			if (bGot && W == EZvAWeapon::Gun105 && FMath::Abs(T.X) < DeckEnd) W = EZvAWeapon::Gun40;
			// Whichever truck is furthest along, unless something is already among our people.
			double Best_ = 1e12;
			if (!bGot || Near > 14 * M)
				for (const FHauler& H : Haulers)
				{
					if (H.bDone) continue;
					const FVector P = G->Rides->Where(H.Id) + FVector(H.Way * 650. * .9, 0, 0);
					const double D = FVector::Dist2D(P, Sites[0].P);
					if (D > Best_ || D > (BotSlop() > 0 ? 190 : 250) * M) continue; // about when a person would have spotted it
					Best_ = D; T = P; T.Z = 0; bGot = true;
					const double F = G->Units->NearestFriendly(P);
					W = F > 45 * M && FMath::Abs(P.X) > DeckEnd && S->Cooldown[2] <= 0 && S->Ammo[2] > 0 ? EZvAWeapon::Gun105 : F > 14 * M && S->Ammo[1] > 0 ? EZvAWeapon::Gun40 : Light;
				}
		}
		if (Index == (int32)EZvAJob::London)
		{
			// Nothing heavy on the bridge until the word is given, and then only on the middle of it.
			const bool bNear = FMath::Abs(T.Y) < 62 * M && FMath::Abs(T.X) < 30 * M;
			if (bGot && bNear && ZvASpec(W).Punch != EZvAPunch::Small) W = Light;
			const bool bHeavy = S->Load.Contains(EZvAWeapon::Gun105) && S->Ammo[(int32)EZvAWeapon::Gun105] > 0;
			if (RoadStep == ESpan::Drop && (!bGot || Near > 12 * M)) { T = FVector(0, 0, 0); W = bHeavy ? EZvAWeapon::Gun105 : EZvAWeapon::Gun40; bGot = true; }
		}
		// Sees no further than a person could through fog or over hot ground, and allows for most of a steady wind, as a person would after a few rounds.
		if (bGot) T -= G->Weather.LeftSteady(W) * .7;
		// A person is never dead on, and drifts round the target.
		if (bGot && BotSlop() > 0) { const double Sw = LiveTime * 1.3; T += FVector(FMath::Sin(Sw) + .5 * FMath::Sin(Sw * 2.7), FMath::Cos(Sw * .8) + .5 * FMath::Cos(Sw * 2.1), 0) * BotSlop() * M; }
		// -ZvAHoles: a careless gunner, to check that a wrecked runway loses the mission
		static const bool bHoles = FParse::Param(FCommandLine::Get(), TEXT("ZvAHoles"));
		if (bHoles && Index == (int32)EZvAJob::Field) { T = FVector(60 * M, 0, 0); W = S->Cooldown[2] <= 0 ? EZvAWeapon::Gun105 : EZvAWeapon::Gun40; bGot = true; }
		if (bHoles && Index == (int32)EZvAJob::Pacora) { T = FVector(4 * M, 0, 0); W = S->Cooldown[2] <= 0 ? EZvAWeapon::Gun105 : EZvAWeapon::Gun40; bGot = true; }
		if (Index == (int32)EZvAJob::London)
		{
			// -ZvAHoles shells a tower, -ZvAEarly drops the road at once, -ZvANever does not drop it at all
			static const bool bEarly = FParse::Param(FCommandLine::Get(), TEXT("ZvAEarly")), bNever = FParse::Param(FCommandLine::Get(), TEXT("ZvANever"));
			if (bHoles || (bEarly && RoadStep != ESpan::Cut)) { T = FVector(0, bHoles ? -22 * M : 0, 0); W = S->Cooldown[2] <= 0 ? EZvAWeapon::Gun105 : EZvAWeapon::Gun40; bGot = true; }
			if (bNever && FMath::Abs(T.Y) < 62 * M && FMath::Abs(T.X) < 30 * M) { if (RoadStep == ESpan::Drop && T.IsNearlyZero()) bGot = false; W = Light; }
		}
		if (G->Rides->bHeld && (!bGot || Near > 30 * M))
			for (int32 B : G->Rides->Roadblocks) if (G->Rides->Integrity(B) >= .5f) { T = G->Rides->Where(B); T.Z = 0; W = S->bOld ? Light : S->Load.Contains(EZvAWeapon::Gun40) ? EZvAWeapon::Gun40 : S->Ammo[(int32)EZvAWeapon::Griffin] > 0 ? EZvAWeapon::Griffin : S->bGhost ? Light : EZvAWeapon::Gun105; bGot = true; break; }
		// With nothing close, go by the truck finder.
		if (Index == (int32)EZvAJob::Pass && (!bGot || Near > 75 * M))
			for (int32 E : Engines) if (G->Rides->Integrity(E) >= .5f) { T = G->Rides->Where(E); T.Z = 0; W = EZvAWeapon::Gun40; bGot = true; break; }
		// Something is riding the laser: keep it where it is, with the light gun meanwhile.
		TArray<TPair<FVector, float>> Air;
		G->Combat->Guided(Air, true);
		if (Air.Num())
		{
			// Keep the crosshair on the group as it walks.
			FVector Sum = FVector::ZeroVector;
			int32 N = 0;
			for (const AZvAUnits::FUnit& U : G->Units->Units) if (U.IsZombie() && FVector::Dist2D(U.P, BotHold) < 15 * M) { Sum += U.P; ++N; }
			if (N) BotHold = Sum / N;
			T = BotHold; W = Light; bGot = true; }
		else BotHold = T;
	}
	else if (Step != 100 && Markers.Num())
	{
		T = Markers[0].P;
		T.Z = 0;
		W = Phase == EZvAPhase::Gun40 ? EZvAWeapon::Gun40 : Phase == EZvAPhase::Gun105 ? EZvAWeapon::Gun105 : EZvAWeapon::Gun25;
		bGot = true;
	}
	// Nothing in reach from down here: climb, and stay up for a while.
	if (S->bLow && (!bGot || FVector::Dist2D(T, S->TurnCentre()) > S->Reach())) { if ((BotIdle += Dt) > 5) { S->SetLow(false); BotUp = LiveTime + 30; BotIdle = 0; } }
	else BotIdle = 0;
	if (!bGot) return;
	S->Select(W);
	S->AimAt(FMath::VInterpConstantTo(S->Aim, T, Dt, 95 * M));
	if (FVector::Dist2D(S->Aim, T) < 3 * M && S->bWeaponsFree) for (int32 n = 0; n < 4 && S->TryFire(); ++n) {}
}
