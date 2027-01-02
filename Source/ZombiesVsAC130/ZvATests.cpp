#include "ZvAAudio.h"
#include "ZvACommon.h"
#include "ZvAHangar.h"
#include "ZvAMission.h"
#include "ZvAScene.h"
#include "ZvAOptions.h"
#include "ZvAVehicle.h"
#include "ZvARides.h"
#include "ZvAStreet.h"
#include "ZvAWorks.h"
#include "ZvAWorld.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS
#define ZVA_TEST(Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(FZvA##Name, "ZvA." #Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

ZVA_TEST(Weapons)
bool FZvAWeapons::RunTest(const FString&)
{
	TestEqual(TEXT("25mm rate"), ZvASpec(EZvAWeapon::Gun25).Rpm, 1800.f);
	TestEqual(TEXT("40mm rate"), ZvASpec(EZvAWeapon::Gun40).Rpm, 120.f);
	const float R = ZvASpec(EZvAWeapon::Gun105).Rpm;
	TestTrue(TEXT("105mm rate is 6-10"), R >= 6 && R <= 10);
	TestEqual(TEXT("30mm rate"), ZvASpec(EZvAWeapon::Gun30).Rpm, 200.f);
	auto N = [](EZvAWeapon W) { return ZvASpec(W).Ammo; };
	TestEqual(TEXT("ten in the ramp tubes"), N(EZvAWeapon::Griffin) + N(EZvAWeapon::SmallGlide), 10);
	TestEqual(TEXT("eight under the wings"), N(EZvAWeapon::Hellfire) + N(EZvAWeapon::SmallBomb), 8);
	return true;
}

ZVA_TEST(WindAndSight)
bool FZvAWindAndSight::RunTest(const FString&)
{
	// A shell pushed by the wind lands as far off as the table says, and where it was aimed once the computer has helped.
	FZvAWeather Sky;
	Sky.Now = FZvASky{10, 0, 0, 0, 0};
	const FVector From(0, -40000, 35000), To(0, 0, 0);
	for (EZvAWeapon W : {EZvAWeapon::Mini, EZvAWeapon::Gun20, EZvAWeapon::Gun25, EZvAWeapon::Gun40, EZvAWeapon::Gun105})
		for (float Help : {0.f, .5f, 1.f})
		{
			Sky.Help = Help;
			const FVector Mark = To + Sky.Lead(W);
			const double T = FVector::Dist(From, Mark) / ZvASpec(W).Speed, Dt = T / 400;
			FVector P = From, V = ZvALaunchVelocity(From, Mark, ZvASpec(W).Speed, ZvAGravity);
			const FVector A = FVector(0, 0, ZvAGravity) + Sky.Drift(W) * (2 / (T * T));
			for (int32 i = 0; i < 400; ++i) { P += V * Dt + A * .5 * Dt * Dt; V += A * Dt; }
			TestTrue(ZvASpec(W).Short, FMath::IsNearlyEqual(P.X, FZvAWeather::Drift10(W) * M * (1 - Help), 5.) && FMath::Abs(P.Y) < 5 && FMath::Abs(P.Z) < 5);
		}
	TestEqual(TEXT("missiles hold their course"), FZvAWeather::Drift10(EZvAWeapon::Hellfire), 0.f);
	TestTrue(TEXT("newer aircraft help more"), FZvAWeather::ComputerHelp(EZvAPlane::AC47) == 0 && FZvAWeather::ComputerHelp(EZvAPlane::AC130H) == .5f && FZvAWeather::ComputerHelp(EZvAPlane::Pick) == 1);
	const FZvASky Foggy{1, 0, 0, .65f, 0}, Hot{1, 0, 0, 0, .8f}, Blind{1, 0, 0, 1, 0};
	TestTrue(TEXT("thermal is the answer to fog"), FZvAWeather::See(Foggy, true) > FZvAWeather::See(Foggy, false) + .3f);
	TestTrue(TEXT("day is the answer to heat"), FZvAWeather::See(Hot, false) > FZvAWeather::See(Hot, true) + .3f);
	TestTrue(TEXT("the thickest fog dulls both"), FZvAWeather::See(Blind, true) < .5f && FZvAWeather::See(Blind, false) < .5f);
	const FZvASky Wet{3, 0, 0, 0, 0, 1, 0};
	TestTrue(TEXT("day is the answer to rain"), FZvAWeather::See(Wet, false) > FZvAWeather::See(Wet, true) + .2f);
	FZvASky Snowy, Frost;
	Snowy.Snow = 1; Frost.Cold = 1;
	TestTrue(TEXT("thermal is the answer to snow"), FZvAWeather::See(Snowy, true) > FZvAWeather::See(Snowy, false) + .2f);
	TestTrue(TEXT("frost hides nothing"), FZvAWeather::See(Frost, true) == 1 && FZvAWeather::See(Frost, false) == 1);
	FZvAWeather Lying;
	TestTrue(TEXT("no snow on the ground at first"), Lying.Trudge() == 1);
	Lying.Cast.From = Snowy;
	for (int32 n = 0; n < 900; ++n) Lying.Tick(.1f, n * .1f);
	TestTrue(TEXT("snow settles and slows walkers"), Lying.White > .95f && Lying.Trudge() < .85f);
	Lying.Cast.From = FZvASky();
	for (int32 n = 0; n < 2500; ++n) Lying.Tick(.1f, n * .1f);
	TestTrue(TEXT("and thaws once it stops"), Lying.White < .05f);
	bool bTropicSnow = false, bFrozen = true;
	for (int32 s = 1; s < 200; ++s)
	{
		for (const EZvAJob J : {EZvAJob::Delta, EZvAJob::Pass, EZvAJob::Field, EZvAJob::AnLoc, EZvAJob::Pacora}) { const auto F = FZvAWeather::Roll((int32)J, s); bTropicSnow |= F.From.Snow > 0 || (F.Changes.Num() && F.Changes[0].To.Snow > 0); }
		const auto F = FZvAWeather::Roll((int32)EZvAJob::Moscow, s);
		bFrozen &= F.From.Cold == 1 && F.From.Rain == 0 && (F.Changes.IsEmpty() || F.Changes[0].To.Cold == 1);
	}
	TestFalse(TEXT("no snow in the tropics"), bTropicSnow);
	TestTrue(TEXT("the river at Moscow always stays frozen"), bFrozen);
	FZvAWeather Gale;
	Gale.Cast.From = FZvASky{7, 0, .8f, 0, 0, 1, 1};
	float Top = 0;
	for (int32 i = 0; i < 1800; ++i) { Gale.Tick(1 / 30.f, i / 30.f); Top = FMath::Max(Top, Gale.Flash()); }
	TestTrue(FString::Printf(TEXT("a minute of storm: %d bolts, flash %.2f, mud %.2f"), Gale.Bolts, Top, Gale.Mud), Gale.Bolts >= 3 && Gale.Bolts <= 10 && Top > .8f && Gale.Mud > .95f && FMath::IsNearlyEqual(Gale.Going(), .72f, .02f));
	int32 Calm = 0, Windy = 0, Foggy2 = 0, Rainy = 0;
	bool bFair = true, bSame = true;
	auto Ok = [](const FZvASky& S) { return S.Wind >= 0 && S.Wind <= 12 && S.Fog >= 0 && S.Fog <= .8f && S.Heat >= 0 && S.Heat <= 1 && FMath::Max(FZvAWeather::See(S, true), FZvAWeather::See(S, false)) >= .55f; };
	for (int32 m = 0; m < AZvAMission::NumMissions; ++m)
		for (int32 s = 0; s < 300; ++s)
		{
			const FZvAWeather::FForecast F = s ? FZvAWeather::Roll(m, s) : FZvAWeather::Plan(m);
			bFair &= Ok(F.From) && (m < 1 || ZvAMissionDef(m).Plane == EZvAPlane::Pick || F.From.Fog < .35f) && (m > 0 || F.From.Wind < 2);
			for (const FZvAWeather::FChange& C : F.Changes) bFair &= Ok(C.To) && C.At >= 30 && C.Call;
			if (s && m) { Calm += F.From.Wind < 2; Windy += F.From.Wind > 6; Foggy2 += F.From.Fog > .15f; Rainy += F.From.Rain > 0; }
			if (s) bSame &= FZvAWeather::Roll(m, s).From.Wind == F.From.Wind;
		}
	TestTrue(TEXT("one camera can always see"), bFair);
	TestTrue(TEXT("a seed repeats"), bSame);
	// Low cloud: seen from the usual turn it comes and goes; from the low one it is never in the way.
	for (float Cover : {.4f, .7f, 1.f})
	{
		FZvAWeather Grey;
		Grey.Cast.From = FZvASky{6, 70, .5f, 0, 0, 0, 0, Cover};
		int32 Hid = 0, Under = 0, All = 0, Spells = 0;
		float Long = 0, Spell[9] = {};
		for (int32 i = 0; i < 9000; ++i)
		{
			Grey.Tick(.1f, i * .1f);
			const double A = -i * .1 * 2 * UE_DOUBLE_PI / 105;
			const FVector Out(FMath::Cos(A), FMath::Sin(A), 0), High = Out * 400 * M + FVector(0, 0, 350 * M), Down = Out * 232 * M + FVector(0, 0, 196 * M);
			for (int32 k = 0; k < 9; ++k)
			{
				const FVector At((k % 3 - 1) * 90 * M, (k / 3 - 1) * 90 * M, 0);
				const bool b = Grey.Hides(High, At);
				++All; Hid += b; Under += Grey.Hides(Down, At);
				if (b) { Spells += Spell[k] == 0; Spell[k] += .1f; Long = FMath::Max(Long, Spell[k]); } else Spell[k] = 0;
			}
		}
		const float Share = Hid / (float)All, Mean = Hid * .1f / FMath::Max(1, Spells);
		TestTrue(FString::Printf(TEXT("cover %.1f hides %.0f%%, %.1f s at a time, %.1f s at most, %d from below"), Cover, Share * 100, Mean, Long, Under), Under == 0 && Share > Cover * .2f && Share < Cover * .65f && Mean > 2.5f && Mean < 15 && Long < 30);
		UE_LOG(LogZvA, Display, TEXT("ZVA_CLOUD cover %.1f hides %.0f%%, %.1f s at a time, %.1f s at most"), Cover, Share * 100, Mean, Long);
	}
	TestFalse(TEXT("a clear sky hides nothing"), FZvAWeather().Hides(FVector(0, 0, 350 * M), FVector::ZeroVector));
	const int32 Rolls = 299 * (AZvAMission::NumMissions - 1);
	TestTrue(FString::Printf(TEXT("random weather varies: %d calm, %d windy, %d foggy, %d rainy of %d"), Calm, Windy, Foggy2, Rainy, Rolls), Calm < Rolls * .4f && Windy > Rolls * .15f && Foggy2 > Rolls * .12f && Rainy > Rolls * .12f);
	return true;
}

ZVA_TEST(Loadouts)
bool FZvALoadouts::RunTest(const FString&)
{
	using EW = EZvAWeapon;
	FZvAHangar H;
	auto Fits = [&](bool g)
	{
		const FZvARig& R = H.Rig[g];
		bool b = R.Weight(g) <= H.Limit(g) && (R.Guns.Contains(EW::Gun40) || R.Guns.Contains(EW::Gun105)) && R.Carried(g).Num() <= 6;
		for (int32 i = 0; i < R.Guns.Num(); ++i) b &= R.Guns.Find(R.Guns[i]) == i;
		if (g) b &= R.Rounds[(int32)EW::Griffin] + R.Rounds[(int32)EW::SmallGlide] <= 10 && R.Rounds[(int32)EW::Hellfire] + R.Rounds[(int32)EW::SmallBomb] <= 8;
		return b;
	};
	TestTrue(TEXT("both aircraft fly as built"), Fits(false) && Fits(true));
	TestEqual(TEXT("no upgrades change nothing"), H.FireRate() * H.Heating() * H.Spread() * H.Zoom(), 1.f);
	// Any way of pressing the keys must end in something that flies.
	FRandomStream Rand(7);
	bool bAll = true, bSwapped = false;
	for (int32 n = 0; n < 4000; ++n)
	{
		const bool g = Rand.RandRange(0, 1) > 0;
		if (Rand.RandRange(0, 9) == 0) H.NextGun(g, Rand.RandRange(0, H.Rig[g].Guns.Num() - 1), Rand.RandRange(0, 1) * 2 - 1);
		else H.AddRounds(g, (EW)Rand.RandRange(0, (int32)EW::Count - 1), Rand.RandRange(0, 3) ? 1 : -1);
		bAll &= Fits(false) && Fits(true);
		bSwapped |= H.Rig[0].Guns[1] == EW::Gun30;
	}
	TestTrue(TEXT("no loadout is too heavy or lacks a big gun"), bAll);
	TestTrue(TEXT("the 30mm fits the Spooky's middle"), bSwapped);

	FZvAHangar U;
	TestFalse(TEXT("no points, no upgrade"), U.Buy(FZvAHangar::Aim));
	U.Points = 20;
	TestTrue(TEXT("three levels for 19"), U.Buy(FZvAHangar::Aim) && U.Buy(FZvAHangar::Aim) && U.Buy(FZvAHangar::Aim));
	TestEqual(TEXT("one left"), U.Points, 1);
	U.Points = 50;
	TestFalse(TEXT("no fourth level"), U.Buy(FZvAHangar::Aim));
	TestEqual(TEXT("a first S"), FZvAHangar::Worth(TEXT("S"), TEXT("")), 9);
	TestEqual(TEXT("from B to S"), FZvAHangar::Worth(TEXT("S"), TEXT("B")), 5);
	TestEqual(TEXT("S again"), FZvAHangar::Worth(TEXT("S"), TEXT("S")), 1);
	TestEqual(TEXT("worse than before"), FZvAHangar::Worth(TEXT("C"), TEXT("A")), 1);

	// Kept between games, and a spoilt file does no harm.
	const FString File = FPaths::ProjectSavedDir() / TEXT("ZvAHangarTest.txt");
	H.Points = 12; H.Level[FZvAHangar::Racks] = 2;
	TestTrue(TEXT("saved"), H.Save(File));
	FZvAHangar Back;
	Back.Load(File);
	bool bSame = Back.bFound && Back.Points == 12 && Back.Level[FZvAHangar::Racks] == 2;
	for (int32 g = 0; g < 2; ++g) { bSame &= Back.Rig[g].Guns == H.Rig[g].Guns; for (EW W : H.Rig[g].Carried(g > 0)) bSame &= Back.Rig[g].Rounds[(int32)W] == H.Rig[g].Rounds[(int32)W]; }
	TestTrue(TEXT("read back the same"), bSame);
	TMap<FString, FString> Bad = FZvAStore::Load(File);
	for (auto& P : Bad) P.Value = TEXT("99999");
	FZvAStore::Save(File, Bad);
	H = FZvAHangar();
	H.Load(File);
	TestTrue(TEXT("nonsense is brought into range"), Fits(false) && Fits(true) && H.Level[FZvAHangar::Aim] == 3);
	IFileManager::Get().Delete(*File);
	return true;
}

ZVA_TEST(Compass)
bool FZvACompass::RunTest(const FString&)
{
	auto To = [](double X, double Y) { return ZvAHeading(FVector(X, Y, 0).Rotation().Yaw); };
	TestEqual(TEXT("north is -Y"), To(0, -1), 0);
	TestEqual(TEXT("east is +X"), To(1, 0), 90);
	TestEqual(TEXT("south is +Y"), To(0, 1), 180);
	TestEqual(TEXT("west is -X"), To(-1, 0), 270);
	return true;
}

ZVA_TEST(Ballistics)
bool FZvABallistics::RunTest(const FString&)
{
	for (int32 w = 0; w < 4; ++w)
	{
		const FVector From(40000, 1000, 35000), To(-3000, 9000, 0);
		FVector P = From, V = ZvALaunchVelocity(From, To, ZvASpec((EZvAWeapon)w).Speed, ZvAGravity);
		const double Dt = 1 / 60.0;
		double Miss = 1e9;
		for (int32 i = 0; i < 600; ++i)
		{
			const FVector N = P + V * Dt + FVector(0, 0, .5 * ZvAGravity * Dt * Dt);
			V.Z += ZvAGravity * Dt;
			Miss = FMath::Min(Miss, FMath::PointDistToSegment(To, P, N));
			P = N;
		}
		TestTrue(FString::Printf(TEXT("gun %d lands within 20 cm (missed by %.1f)"), w, Miss), Miss < 20);
	}
	return true;
}

ZVA_TEST(FencesAndDitches)
bool FZvAFencesAndDitches::RunTest(const FString&)
{
	auto Hp = [](EZvAWork K) { return FZvABarrier::Make(K, FVector::ZeroVector, 0).Hp; };
	TestTrue(TEXT("every kind stands for a while"), [&] { for (int32 k = 0; k < (int32)EZvAWork::Count; ++k) if (Hp((EZvAWork)k) < 50) return false; return true; }());
	TestTrue(TEXT("planks go before chain-link, and that before a car"), Hp(EZvAWork::Planks) < Hp(EZvAWork::Mesh) && Hp(EZvAWork::Mesh) < Hp(EZvAWork::Wreck));
	TestTrue(TEXT("sandbags outlast what people make, but for a car"), Hp(EZvAWork::Junk) < Hp(EZvAWork::Bags) && Hp(EZvAWork::Mesh) < Hp(EZvAWork::Bags));
	TestTrue(TEXT("wood burns, metal does not"), FZvABarrier::Make(EZvAWork::Pallets, FVector::ZeroVector, 0).Burns() && !FZvABarrier::Make(EZvAWork::Mesh, FVector::ZeroVector, 0).Burns());
	FZvADitch D = FZvADitch::Make(FVector2D(0, 0), FVector2D(20, 0) * M, true);
	TestEqual(TEXT("five lengths of 4 m"), D.Fill.Num(), 5);
	TestTrue(TEXT("knows who is in it"), D.BayAt(FVector(9, 1, 0) * M) == 2 && D.BayAt(FVector(9, 4, 0) * M) == -1 && D.BayAt(FVector(-1, 0, 0) * M) == -1 && D.BayAt(FVector(21, 0, 0) * M) == -1);
	TestTrue(TEXT("brutes climb out faster"), FZvADitch::Pace(0, true) > FZvADitch::Pace(0, false) * 2);
	TestTrue(TEXT("a full ditch hardly slows anyone"), FZvADitch::Pace(1, false) > .9f);
	TestTrue(TEXT("soldiers dig deeper, and it takes more bodies to fill"), D.Depth > FZvADitch::Make(FVector2D::ZeroVector, FVector2D(5 * M, 0), false).Depth && D.PerBody() < FZvADitch::Make(FVector2D::ZeroVector, FVector2D(5 * M, 0), false).PerBody());
	return true;
}

ZVA_TEST(PowerLines)
bool FZvAPowerLines::RunTest(const FString&)
{
	TestTrue(TEXT("a wire hangs lowest in the middle and meets both poles"), AZvAStreet::Sag(0, 3000) == 0 && AZvAStreet::Sag(1, 3000) == 0 && AZvAStreet::Sag(.5, 3000) < AZvAStreet::Sag(.2, 3000));
	TestTrue(TEXT("it clears a bus"), AZvAStreet::Tall - 20 + AZvAStreet::Sag(.5, 4800) > 450);
	TestTrue(TEXT("rain carries the current further"), AZvAStreet::Reach(1) > AZvAStreet::Reach(0) + 100);
	TestTrue(TEXT("but never across a road"), AZvAStreet::Reach(5) < 6 * M);
	return true;
}

ZVA_TEST(VoiceSheet)
bool FZvAVoiceSheet::RunTest(const FString&)
{
	TArray<FZvALine> L;
	FString Err;
	TestTrue(TEXT("shipped sheets load"), AZvAMission::LoadSheets(L, Err));
	TestEqual(TEXT("error"), Err, FString());
	TestEqual(TEXT("line count"), L.Num(), 717);
	for (const FZvALine& X : L)
	{
		TestFalse(X.Id.ToString() + TEXT(" has text"), X.Text.IsEmpty());
		TestTrue(X.Id.ToString() + TEXT(" goes through the right workflow"), X.bRadio == !(!X.File.Contains(TEXT("_1")) && !X.File.Contains(TEXT("gunner")) && (X.Speaker == TEXT("Pilot") || X.Speaker == TEXT("Sensor") || X.Speaker == TEXT("Loadmaster") || X.Speaker == TEXT("Fire Control"))));
	}
	L.Reset();
	TestTrue(TEXT("other column order and quoted commas"), AZvAMission::ParseLines(TEXT("Quote,Seconds,Id\n\"Two, three\",3,vo_trn_010_fire_control\n"), L, Err) && L.Num() == 1 && L[0].Text == TEXT("Two, three") && L[0].Id == TEXT("TRN_010") && L[0].Speaker == TEXT("Fire Control"));
	TestFalse(TEXT("duplicate ids rejected"), AZvAMission::ParseLines(TEXT("Id,Quote\nvo_trn_010_sensor,x\n"), L, Err));
	return true;
}

ZVA_TEST(Pauses)
bool FZvAPauses::RunTest(const FString&)
{
	// One second of tone, two of near silence, one of tone.
	FZvAClip C;
	for (int32 i = 0; i < C.Rate * 4; ++i) { const float T = (float)i / C.Rate; C.Pcm.Add((int16)(FMath::Sin(T * 2000) * (T < 1 || T >= 3 ? 9000 : 40))); }
	FZvAClip D = C;
	C.CapPauses(.45f);
	TestTrue(FString::Printf(TEXT("long pause shortened, words kept: %.2f s"), C.Seconds()), FMath::IsNearlyEqual(C.Seconds(), 2.45f, .06f));
	D.CapPauses(2.5f);
	TestEqual(TEXT("short pauses untouched"), D.Pcm.Num(), D.Rate * 4);
	return true;
}

ZVA_TEST(Punch)
bool FZvAPunch::RunTest(const FString&)
{
	auto Mass = [](EZvAMat Mt, const FVector& S) { return S.X * S.Y * S.Z * 1e-6 * ZvAMat(Mt).Density; };
	const FVector Slab(32, 132, 169), Stud(20, 13, 336), Sheet(6, 192, 166), Brick(22, 131, 84);
	const FQuat Q = FQuat::Identity;
	const double SlabM = Mass(EZvAMat::Concrete, Slab), StudM = Mass(EZvAMat::Stud, Stud), SheetM = Mass(EZvAMat::Drywall, Sheet), BrickM = Mass(EZvAMat::Brick, Brick);
	const double Left = ZvAPunch(EZvAMat::Brick, SlabM, 1500, ZvAFrontArea(Q, Slab, FVector::XAxisVector));
	TestTrue(TEXT("concrete slab goes through brick and slows down"), Left > 0 && Left < 1500);
	TestTrue(TEXT("brick bounces off concrete"), ZvAPunch(EZvAMat::Concrete, BrickM, 1500, ZvAFrontArea(Q, Brick, FVector::XAxisVector)) < 0);
	TestTrue(TEXT("drywall sheet bounces off brick"), ZvAPunch(EZvAMat::Brick, SheetM, 1500, ZvAFrontArea(Q, Sheet, FVector::XAxisVector)) < 0);
	TestTrue(TEXT("stud flying end-on spears brick"), ZvAPunch(EZvAMat::Brick, StudM, 1500, ZvAFrontArea(Q, Stud, FVector::ZAxisVector)) > 0);
	TestTrue(TEXT("the same stud side-on does not"), ZvAPunch(EZvAMat::Brick, StudM, 1500, ZvAFrontArea(Q, Stud, FVector::XAxisVector)) < 0);
	TestTrue(TEXT("slow slab bounces"), ZvAPunch(EZvAMat::Brick, SlabM, 300, ZvAFrontArea(Q, Slab, FVector::XAxisVector)) < 0);
	return true;
}

ZVA_TEST(Barriers)
bool FZvABarriers::RunTest(const FString&)
{
	for (EZvAWork Kind : {EZvAWork::Bags, EZvAWork::Block, EZvAWork::Wire})
		for (double Yaw : {0., 37., 90.})
		{
			// Someone walks straight at it from six metres away, for as long as it takes.
			FZvABarrier B = FZvABarrier::Make(Kind, FVector(1000, 500, 0), Yaw);
			const FVector Side = FRotator(0, Yaw + 90, 0).Vector();
			FVector P = B.P - Side * 600;
			const float Lasts = B.Lasts();
			float T = 0, Through = 0;
			for (; T < 400 && !Through; T += .05f)
			{
				const FVector Step = Side * 250 * .05;
				P += Step;
				B.Meet(P, Step, 30, 2, .05f);
				if (((P - B.P) | Side) > B.H.Y + 40) Through = T;
			}
			TestTrue(TEXT("it holds them up"), Through > (Kind == EZvAWork::Wire ? 3.5f : Lasts * .9f));
			TestTrue(TEXT("but not for ever"), Through > 0 && Through < Lasts + 12);
			FVector Q = B.P - FRotator(0, Yaw, 0).Vector() * 900;
			B.Hp = 50;
			TestFalse(TEXT("nobody is stopped beside it"), B.Meet(Q, Side, 30, 2, .05f));
			B.Hp = 0;
			Q = B.P;
			TestFalse(TEXT("nor once it is down"), B.Meet(Q, Side, 30, 2, .05f));
		}
	const TArray<FVector2D> Way = {{0, 0}, {1000, 0}, {1000, 500}};
	TestTrue(TEXT("halfway along a route"), AZvARides::PathAt(Way, 1200).Equals(FVector(1000, 200, 0), .1));
	TestTrue(TEXT("a route stops at its end"), AZvARides::PathAt(Way, 9000).Equals(FVector(1000, 500, 0), .1));
	return true;
}

ZVA_TEST(Vehicles)
bool FZvAVehicles::RunTest(const FString&)
{
	for (int32 r = 0; r < (int32)EZvARide::Count; ++r)
	{
		const FZvAKit& K = ZvAKit((EZvARide)r);
		const FString N = K.Name;
		TestTrue(N + TEXT(" has a frame that never comes off"), K.Count(EZvARole::Frame) > 0);
		TestTrue(N + TEXT(" has an engine"), K.Count(EZvARole::Engine) >= 1);
		TestTrue(N + TEXT(" has fuel"), K.Count(EZvARole::Tank) >= 1);
		TestTrue(N + TEXT(" stands on wheels"), K.Count(EZvARole::Wheel) >= 2);
		TestTrue(N + TEXT(" has bodywork to lose"), K.Count(EZvARole::Panel) >= 4);
		TestTrue(N + TEXT(" has a sensible hull"), K.HullH.GetMin() > 40 && K.HullH.GetMax() < 1500 && K.HullC.Z - K.HullH.Z >= 0);
		for (const FZvAPart& P : K.Parts) TestTrue(N + TEXT(" parts have size and weight"), P.S.GetMin() > 0 && P.Mass > 0 && P.Hp > 0);
	}
	return true;
}

ZVA_TEST(SceneTest)
bool FZvASceneTest::RunTest(const FString&)
{
	using EW = EZvAWeapon;
	FZvAScene S;
	auto Fair = [](const FZvAScene& X) { const TArray<EW> L = X.Load(); return L.Num() > 0 && TSet<EW>(L).Num() == L.Num() && X.Arms[0] != EW::Count && X.Arms[0] != EW::Flare && !L.Contains(EW::Bomblet); };
	for (int32 y = 0; y < FZvAScene::NumYears; ++y) { S.SetYear(y); TestTrue(TEXT("each year has weapons"), Fair(S)); }
	TestEqual(TEXT("the last year is the Ghostrider's"), S.Load().Num(), 6);
	S.SetYear(0);
	TestTrue(TEXT("1965 has flares and no camera"), S.Has(EW::Flare) && S.EyesOf() == EZvAPlane::AC47);
	FMath::RandInit(7);
	TSet<EW> Seen;
	bool bFair = true;
	for (int32 n = 0; n < 600; ++n) { S.NextArm(FMath::RandRange(0, 5), FMath::RandBool() ? 1 : -1); bFair &= Fair(S); Seen.Append(S.Load()); }
	TestTrue(TEXT("no weapon is ever fitted twice"), bFair);
	TestEqual(TEXT("every weapon can be reached"), Seen.Num(), 15);
	for (int32 n = 0; n < 200; ++n) { S.Shuffle(); bFair &= Fair(S) && S.Where().Name; }
	TestTrue(TEXT("a surprise can always be flown"), bFair);
	S.Horde = 3; S.bLose = false;
	const FString File = FPaths::CreateTempFilename(*FPaths::ProjectSavedDir(), TEXT("Scene"), TEXT(".txt"));
	TestTrue(TEXT("it is kept"), S.Write(File));
	FZvAScene T;
	T.Read(File);
	IFileManager::Get().Delete(*File);
	TestTrue(TEXT("and comes back the same"), T.Load() == S.Load() && T.Place == S.Place && T.Horde == 3 && !T.bLose && T.Year == S.Year && T.Eyes == S.Eyes);
	T.Place = 99; T.Arms[0] = EW::Flare; T.Arms[1] = T.Arms[2] = EW::Gun40; T.Look = -4;
	T.Tidy();
	TestTrue(TEXT("nonsense is put right"), Fair(T) && T.Place < FZvAScene::Places().Num() && T.Look == 0);
	return true;
}

ZVA_TEST(Loads)
bool FZvALoads::RunTest(const FString&)
{
	// A 3 x 1 frame, three storeys high.
	TArray<FZvALoadBlock> B;
	for (int32 z = 0; z < 3; ++z) for (int32 x = 0; x < 3; ++x) B.Add({FIntVector(x, 0, z)});
	ZvASolveLoads(B);
	TestEqual(TEXT("ground wall carries its own column"), B[0].Load, 3.f);
	TestEqual(TEXT("roof carries itself"), B[8].Load, 1.f);
	B[0].bAlive = false;
	ZvASolveLoads(B);
	TestTrue(TEXT("rooms over the hole hang on"), B[3].Overhang == 1 && B[6].Overhang >= 0);
	TestTrue(TEXT("the wall beside the hole carries more"), B[1].Load > 5);
	TestEqual(TEXT("the far wall does not"), B[2].Load, 3.f);
	B[1].bAlive = B[2].bAlive = false;
	ZvASolveLoads(B);
	TestTrue(TEXT("nothing left holding it up"), B[3].Overhang < 0 && B[8].Overhang < 0);
	for (int32 w = 0; w < (int32)EZvAWeapon::Count; ++w) TestEqual(TEXT("first shell is the standard one"), ZvAAmmo((EZvAWeapon)w, 0).Blast, 1.f);
	return true;
}

ZVA_TEST(Takes)
bool FZvATakes::RunTest(const FString&)
{
	const TArray<FString> F = {TEXT("a/gun25_00001_.mp3"), TEXT("a/gun25_00002_.mp3"), TEXT("gun25_loop_00001_.mp3"), TEXT("gun25.wav"), TEXT("gun250_00001_.mp3")};
	TestEqual(TEXT("numbered and plain takes"), FZvAClip::FindTakes(F, TEXT("gun25")).Num(), 3);
	TestEqual(TEXT("longer Id is separate"), FZvAClip::FindTakes(F, TEXT("gun25_loop")).Num(), 1);
	// Quiet hiss, a shot at half a second, a second shot at 1.2 s.
	FZvAClip Shot;
	Shot.Rate = 1000 * 16;
	Shot.Pcm.Init(300, Shot.Rate * 2);
	for (int32 At : {8000, 19200}) for (int32 i = 0; i < 1600; ++i) Shot.Pcm[At + i] = i % 2 ? 28000 : -28000;
	Shot.Trim(.5f);
	TestTrue(TEXT("starts at the shot"), FMath::Abs((int32)Shot.Pcm[200]) > 20000);
	TestTrue(TEXT("stops before the second"), FMath::IsNearlyEqual(Shot.Seconds(), .5f, .01f) && FMath::Abs((int32)Shot.Pcm.Last()) < 50);
	// Point -ZvAMp3=<file> at a one-second 1 kHz tone to check real decoding.
	FString Mp3;
	if (FParse::Value(FCommandLine::Get(), TEXT("ZvAMp3="), Mp3))
	{
		FZvAClip C;
		TestTrue(TEXT("mp3 decodes"), FZvAClip::Load(Mp3, C));
		C.Tidy();
		int32 Cross = 0;
		for (int32 i = 1; i < C.Pcm.Num(); ++i) Cross += (C.Pcm[i - 1] < 0) != (C.Pcm[i] < 0);
		TestTrue(FString::Printf(TEXT("one second long (%.3f)"), C.Seconds()), FMath::Abs(C.Seconds() - 1.f) < .08f);
		// Rate over the clip, since MP3 pads its ends
		const float Hz = Cross / 2.f / C.Seconds();
		TestTrue(FString::Printf(TEXT("1 kHz tone (%.0f Hz)"), Hz), FMath::Abs(Hz - 1000) < 25);
	}
	return true;
}

ZVA_TEST(Wav)
bool FZvAWav::RunTest(const FString&)
{
	auto Make = [](uint16 Fmt, uint16 Ch, uint16 Bits, const TArray<uint8>& Data)
	{
		TArray<uint8> B;
		auto Str = [&](const char* S) { B.Append((const uint8*)S, 4); };
		auto U32 = [&](uint32 V) { for (int32 i = 0; i < 4; ++i) B.Add((uint8)(V >> (8 * i))); };
		auto U16 = [&](uint16 V) { B.Add((uint8)V); B.Add((uint8)(V >> 8)); };
		Str("RIFF"); U32(36 + Data.Num()); Str("WAVE"); Str("fmt "); U32(16); U16(Fmt); U16(Ch); U32(44100); U32(44100 * Ch * Bits / 8); U16(Ch * Bits / 8); U16(Bits); Str("data"); U32(Data.Num());
		B.Append(Data);
		return B;
	};
	FZvAClip C;
	TestTrue(TEXT("16-bit stereo"), FZvAClip::ParseWav(Make(1, 2, 16, {0, 0x40, 0, 0x40, 0, 0xC0, 0, 0xC0}), C) && C.Pcm.Num() == 2 && FMath::Abs(C.Pcm[0] - 16383) < 3 && FMath::Abs(C.Pcm[1] + 16383) < 3);
	TestTrue(TEXT("24-bit mono"), FZvAClip::ParseWav(Make(1, 1, 24, {0, 0, 0xC0}), C) && C.Pcm.Num() == 1 && FMath::Abs(C.Pcm[0] + 16383) < 3);
	TestTrue(TEXT("float mono"), FZvAClip::ParseWav(Make(3, 1, 32, {0, 0, 0, 0x3F}), C) && FMath::Abs(C.Pcm[0] - 16383) < 3);
	TestFalse(TEXT("junk rejected"), FZvAClip::ParseWav({1, 2, 3}, C));
	return true;
}

ZVA_TEST(Settings)
bool FZvASettings::RunTest(const FString&)
{
	const FString Ini = FZvAStore::Path(TEXT("ZvATestOptions.txt"));
	IFileManager::Get().Delete(*Ini, false, true, true);
	FZvAOptions A, B, Fresh;
	A.Aim = 1.7f; A.Voices = .4f; A.bInvert = true; A.Subs = 2; A.View = 3; A.Weather = 2; A.bSoftFlash = true; A.bFlight = false;
	A.Bind(&FZvAOptions::Fire, EKeys::G);
	A.Bind(&FZvAOptions::Sensor, EKeys::V);
	TestTrue(TEXT("a key in use swaps places"), A.Sensor == EKeys::V && A.Outside == EKeys::T);
	TestTrue(TEXT("a first save makes the file"), A.Save(Ini) && IFileManager::Get().FileExists(*Ini));
	TestTrue(TEXT("and a second replaces it"), A.Save(Ini));
	B.Load(Ini);
	TestTrue(TEXT("numbers come back"), FMath::IsNearlyEqual(B.Aim, 1.7f, .001f) && FMath::IsNearlyEqual(B.Voices, .4f, .001f) && B.bInvert && !B.bFlight && B.Subs == 2 && B.View == 3 && B.Weather == 2 && B.bSoftFlash);
	TestTrue(TEXT("keys come back"), B.Fire == EKeys::G && B.Sensor == EKeys::V && B.Outside == EKeys::T && B.Zoom == Fresh.Zoom && B.Shell == Fresh.Shell);
	// A file somebody has edited badly must not make the game unplayable.
	FZvAFun Off, Fun, Again;
	Off.Rate = Off.Blast = Off.Pace = 2; Off.Size = 1; Off.bLowG = true;
	TestTrue(TEXT("nothing changes while fun mode is off"), Off.FireRate() == 1 && Off.BlastSize() == 1 && Off.Speed() == 1 && Off.Gravity() == 1 && Off.Height(.1f) == 1 && !Off.Has(&FZvAFun::bAmmo));
	Fun = Off; Fun.bOn = true; Fun.bAmmo = false;
	TestTrue(TEXT("and it does when it is on"), Fun.FireRate() == 3 && Fun.BlastSize() == 2.5f && Fun.Speed() == 2 && Fun.Gravity() < 1 && Fun.Height(.9f) == 2);
	TestTrue(TEXT("fun rules are saved"), Fun.Save(Ini));
	Again.Load(Ini);
	TestTrue(TEXT("fun rules come back"), Again.bOn && !Again.bAmmo && Again.bLowG && Again.Rate == 2 && Again.Blast == 2 && Again.Size == 1 && Again.Pace == 2);
	FZvAStore::Save(Ini, {{TEXT("Aim"), TEXT("900")}, {TEXT("Shake"), TEXT("lots")}, {TEXT("Subtitles"), TEXT("-4")}, {TEXT("KeyFire"), TEXT("Nonsense")}});
	FZvAOptions C;
	C.Load(Ini);
	TestTrue(TEXT("bad values are put right"), C.Aim == 3 && C.Shake == 1 && C.Subs == 0 && C.Fire == Fresh.Fire);
	FZvAStore::Save(Ini, {{TEXT("KeyFire"), TEXT("C")}});
	FZvAOptions Older;
	Older.Load(Ini);
	TestTrue(TEXT("an older file keeps its keys, and the new one finds room"), Older.Fire == EKeys::C && Older.Lower == EKeys::X && Older.Zoom == Fresh.Zoom && C.Lower == EKeys::C);
	TestFalse(TEXT("weapon and pause keys are kept"), FZvAOptions::CanBind(EKeys::One) || FZvAOptions::CanBind(EKeys::P) || FZvAOptions::CanBind(EKeys::Escape) || FZvAOptions::CanBind(EKeys::SpaceBar) || FZvAOptions::CanBind(EKeys::MouseX));
	IFileManager::Get().Delete(*Ini, false, true, true);
	return true;
}

ZVA_TEST(Models)
bool FZvAModels::RunTest(const FString&)
{
	for (const TCHAR* Name : {TEXT("tree_pine"), TEXT("tree_dead"), TEXT("bush"), TEXT("boulder"), TEXT("streetlight"), TEXT("water_tower"), TEXT("crate"), TEXT("sandbag_wall")})
	{
		FZvASoup S;
		FLinearColor Base(0, 0, 0);
		if (!TestTrue(FString(Name) + TEXT(" loads"), S.Model(Name, FTransform::Identity, &Base) && S.Tris.Num() > 50)) continue;
		double Inside = 0;
		FBox Box(ForceInit);
		for (const FZvASoup::FTri& T : S.Tris) { Inside += T.A | ((T.B - T.C) ^ (T.A - T.C)); Box += T.A; Box += T.B; Box += T.C; }
		TestTrue(FString(Name) + TEXT(" faces outwards"), Inside > 0);
		TestTrue(FString(Name) + TEXT(" stands on the ground and has a colour"), FMath::Abs(Box.Min.Z) < 2 && FMath::Max3(Base.R, Base.G, Base.B) > .03f && FMath::Max3(Base.R, Base.G, Base.B) < .8f);
	}
	FZvASoup None;
	AddExpectedError(TEXT("is missing"), EAutomationExpectedErrorFlags::Contains, 1);
	TestFalse(TEXT("a missing model says so"), None.Model(TEXT("no_such_model")) || None.Tris.Num());
	return true;
}

ZVA_TEST(People)
bool FZvAPeople::RunTest(const FString&)
{
	FRandomStream R(7);
	int32 Ages[3] = {};
	double Pace[3] = {}, All = 0, Low = 9, High = 0, Thin = 9, Fat = 0;
	constexpr int32 N = 3000;
	for (int32 i = 0; i < N; ++i)
	{
		AZvAUnits::FUnit U;
		U.Type = EZvAUnit::Civilian; U.Hp = 30;
		AZvAUnits::Live(U, R);
		const double Mean = (U.Run * U.Stamina + U.Walk * U.Rest) / (U.Stamina + U.Rest);
		++Ages[U.Age]; Pace[U.Age] += Mean; All += Mean / N;
		Low = FMath::Min(Low, (double)U.Scale); High = FMath::Max(High, (double)U.Scale); Thin = FMath::Min(Thin, (double)U.Girth); Fat = FMath::Max(Fat, (double)U.Girth);
		if (U.Walk >= U.Run || U.Hp < 20 || U.Hp > 40) { AddError(TEXT("somebody makes no sense")); return true; }
	}
	TestTrue(TEXT("all three ages turn up"), FMath::Min3(Ages[0], Ages[1], Ages[2]) > N / 6);
	TestTrue(TEXT("heights and weights differ"), High / Low > 1.15 && Fat / Thin > 1.8);
	TestTrue(TEXT("the old are slower than the young"), Pace[2] / Ages[2] < Pace[0] / Ages[0] * .7);
	TestTrue(FString::Printf(TEXT("the crowd keeps the missions' pace, %.0f"), All), All > 305 && All < 345);
	return true;
}
#endif
