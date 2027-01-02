// The scene builder: a mission made of the player's own choices.
#include "ZvAScene.h"
#include "ZvACombat.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvAMission.h"
#include "ZvAOptions.h"
#include "ZvATerrain.h"
#include "ZvAWorks.h"
#include "ZvAWorld.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using EW = EZvAWeapon;
static const TCHAR* const LookNames[] = {TEXT("Dusk"), TEXT("Dawn"), TEXT("Overcast day"), TEXT("Noon"), TEXT("Dark night"), TEXT("Moonlit night"), TEXT("Misty night")};
static const TCHAR* const SkyNames[] = {TEXT("Calm"), TEXT("Strong wind"), TEXT("Fog"), TEXT("Rain"), TEXT("Thunderstorm"), TEXT("Snow"), TEXT("Low cloud"), TEXT("Hot ground"), TEXT("Surprise")};
static const TCHAR* const YearNames[] = {TEXT("1965, AC-47 Spooky"), TEXT("1970, AC-130A Spectre"), TEXT("1972, AC-130E Spectre"), TEXT("1983, AC-130H Spectre"), TEXT("1995, AC-130U Spooky"), TEXT("2017, AC-130J Ghostrider")};
static const TCHAR* const EyeNames[] = {TEXT("Gunsight only"), TEXT("Night telescope, early infrared"), TEXT("Low light TV, infrared"), TEXT("Colour TV, sharp thermal"), TEXT("Tracking computer")};
static const TCHAR* const EyeHelp[] = {
	TEXT("No camera at all. At night, take flares."), TEXT("1970. A green telescope for the dark, and a coarse infrared picture."), TEXT("1972 to 1994. A green television, and infrared both ways round."),
	TEXT("1995 and later. Day television, white hot and black hot."), TEXT("Not real yet. The modern cameras, with a box round every one of the dead, even behind walls and in fog.")};
static const TCHAR* const AmmoNames[] = {TEXT("Usual load"), TEXT("Double"), TEXT("Never runs out")};
static const TCHAR* const HordeNames[] = {TEXT("Small"), TEXT("Medium"), TEXT("Large"), TEXT("Overwhelming")};
static const TCHAR* const KindNames[] = {TEXT("Mixed"), TEXT("Walkers"), TEXT("Runners"), TEXT("Brutes")};
static const TCHAR* const LengthNames[] = {TEXT("2 minutes"), TEXT("4 minutes"), TEXT("6 minutes"), TEXT("No end")};
static const TCHAR* const HelpNames[] = {TEXT("None"), TEXT("One squad"), TEXT("Two squads and machine guns")};
static constexpr EW AllArms[] = {EW::Mini, EW::Gun20, EW::Gun25, EW::Gun30, EW::Gun40, EW::Gun105, EW::Griffin, EW::Hellfire, EW::SmallGlide, EW::SmallBomb, EW::Cluster, EW::Napalm, EW::Moab, EW::Laser, EW::Flare, EW::Count};

TArrayView<const FZvAScene::FPlace> FZvAScene::Places()
{
	static const FPlace P[] = {
		{EZvAPlace::Town, TEXT("Small town"), TEXT("SHELTER"), 0, 0},
		{EZvAPlace::Suburb, TEXT("Maple Falls, suburb"), TEXT("CROSSROADS"), 0, 0},
		{EZvAPlace::Midtown, TEXT("Midtown, New York City"), TEXT("BRYANT PARK"), -26, 0},
		{EZvAPlace::Capitol, TEXT("The Capitol, Washington DC"), TEXT("EAST PLAZA"), 68, 22},
		{EZvAPlace::London, TEXT("Tower Bridge, London"), TEXT("QUAY"), 74, -64},
		{EZvAPlace::Moscow, TEXT("Red Square, Moscow"), TEXT("RED SQUARE"), 28, -172},
		{EZvAPlace::Pass, TEXT("Mountain pass"), TEXT("ROAD"), 0, 0},
		{EZvAPlace::Delta, TEXT("River camp"), TEXT("CAMP"), -22, 4},
		{EZvAPlace::AnLoc, TEXT("Jungle market town"), TEXT("MARKET"), 0, 15},
		{EZvAPlace::Island, TEXT("Island airfield"), TEXT("RUNWAY"), 0, 0},
		{EZvAPlace::Panama, TEXT("Pacora River bridge"), TEXT("BRIDGEHEAD"), -58, 0},
		{EZvAPlace::Giza, TEXT("The Pyramids, Giza"), TEXT("CAMP"), 0, 0},
		{EZvAPlace::Wall, TEXT("The Great Wall, China"), TEXT("VILLAGE"), 0, 118},
		{EZvAPlace::Tibet, TEXT("Mountain monastery, Tibet"), TEXT("LANDING PLACE"), 62, 52},
		{EZvAPlace::Sydney, TEXT("Opera House, Sydney"), TEXT("FORECOURT"), -10, 2},
		{EZvAPlace::Seattle, TEXT("Space Needle, Seattle"), TEXT("LAWN"), -46, 6},
	};
	return P;
}

EZvAPlane FZvAScene::Plane() const { static const EZvAPlane P[] = {EZvAPlane::AC47, EZvAPlane::AC130A, EZvAPlane::AC130E, EZvAPlane::AC130H, EZvAPlane::Pick, EZvAPlane::Pick}; return P[Year]; }
EZvAPlane FZvAScene::EyesOf() const { return Eyes == Gunsight ? EZvAPlane::AC47 : Eyes == Telescope ? EZvAPlane::AC130A : Eyes == Tube ? EZvAPlane::AC130H : EZvAPlane::Pick; }
float FZvAScene::Seconds() const { static const float S[] = {120, 240, 360, 0}; return S[Length]; }

TArray<EW> FZvAScene::Load() const
{
	TArray<EW> L;
	for (EW W : Arms) if (W != EW::Count) L.Add(W);
	return L;
}

void FZvAScene::SetYear(int32 Y)
{
	static const TArray<EW> Std[NumYears] = {{EW::Mini, EW::Flare}, {EW::Gun20, EW::Gun40}, {EW::Gun20, EW::Gun40, EW::Gun105}, {EW::Gun20, EW::Gun40, EW::Gun105}, {EW::Gun25, EW::Gun40, EW::Gun105},
		{EW::Gun30, EW::Gun105, EW::Griffin, EW::Hellfire, EW::SmallGlide, EW::SmallBomb}};
	static const int32 Own[NumYears] = {Gunsight, Telescope, Tube, Tube, Modern, Modern};
	Year = FMath::Clamp(Y, 0, NumYears - 1);
	Eyes = Own[Year];
	for (int32 i = 0; i < MaxArms; ++i) Arms[i] = Std[Year].IsValidIndex(i) ? Std[Year][i] : EW::Count;
}

void FZvAScene::NextArm(int32 Slot, int32 Dir)
{
	const int32 N = UE_ARRAY_COUNT(AllArms), At = MakeArrayView(AllArms).Find(Arms[Slot]);
	for (int32 k = 1; k < N; ++k)
	{
		const EW W = AllArms[((At + Dir * k) % N + N) % N];
		if (W == EW::Count ? Slot == 0 : Has(W) || (Slot == 0 && W == EW::Flare)) continue;
		Arms[Slot] = W;
		return;
	}
}

void FZvAScene::Tidy()
{
	auto In = [](int32& V, int32 Num) { V = FMath::Clamp(V, 0, Num - 1); };
	In(Place, Places().Num()); In(Look, NumLooks); In(Sky, NumSkies); In(Year, NumYears); In(Eyes, NumEyes); In(Ammo, 3); In(Horde, 4); In(Kind, 4); In(Length, 4); In(Help, 3);
	for (int32 i = 0; i < MaxArms; ++i)
	{
		bool bOk = MakeArrayView(AllArms).Contains(Arms[i]);
		for (int32 j = 0; j < i; ++j) bOk &= Arms[j] != Arms[i] || Arms[i] == EW::Count;
		if (!bOk) Arms[i] = EW::Count;
	}
	if (Arms[0] == EW::Count || Arms[0] == EW::Flare) { Arms[0] = EW::Count; NextArm(0, 1); }
}

void FZvAScene::Shuffle()
{
	auto Any = [](int32 N) { return FMath::RandRange(0, N - 1); };
	Place = Any(Places().Num()); Look = Any(NumLooks); Sky = Any(AnySky);
	SetYear(Any(NumYears));
	for (int32 i = 1; i < MaxArms; ++i) for (int32 k = Any(UE_ARRAY_COUNT(AllArms)); k > 0; --k) NextArm(i, 1);
	Horde = Any(4); Kind = FMath::FRand() < .6f ? 0 : Any(4);
	// Nobody can aim at what they cannot see.
	if (Eyes == Gunsight && Look >= 4 && !Has(EW::Flare)) Arms[1] = EW::Flare;
	Tidy();
}

FZvAWeather::FForecast FZvAScene::Forecast(int32 Seed) const
{
	if (Sky == AnySky) return FZvAWeather::Roll((int32)EZvAJob::Custom, Seed);
	const float Thick = EyesOf() == EZvAPlane::Pick ? .62f : .3f; // older cameras cannot see through thick fog
	//                            wind yaw gusts fog heat rain storm cloud snow cold
	const FZvASky S[] = {{1.5f, 40, .1f}, {9.5f, 60, .9f}, {1.8f, 75, .2f, Thick}, {4, 50, .4f, .06f, 0, .8f}, {7, 55, .8f, .05f, 0, 1, 1}, {4, 65, .5f, .06f, 0, 0, 0, 0, .8f, 1}, {5, 70, .5f, .08f, 0, 0, 0, .9f}, {2, 130, .3f, 0, .85f}};
	FZvAWeather::FForecast F;
	F.From = S[Sky];
	if (Where().Land == EZvAPlace::Giza) F.From.Rain = F.From.Storm = F.From.Snow = F.From.Cold = 0; // never in that desert
	if (Where().Land == EZvAPlace::Moscow) { F.From.Cold = 1; F.From.Heat = 0; F.From.Snow = FMath::Max(F.From.Snow, F.From.Rain); F.From.Rain = F.From.Storm = 0; } // the river has to be frozen
	return F;
}

static const TCHAR* const FieldNames[] = {TEXT("Place"), TEXT("Time"), TEXT("Sky"), TEXT("Year"), TEXT("Eyes"), TEXT("Ammo"), TEXT("Horde"), TEXT("Kind"), TEXT("Length"), TEXT("Help")};
static int32 FZvAScene::* const Fields[] = {&FZvAScene::Place, &FZvAScene::Look, &FZvAScene::Sky, &FZvAScene::Year, &FZvAScene::Eyes, &FZvAScene::Ammo, &FZvAScene::Horde, &FZvAScene::Kind, &FZvAScene::Length, &FZvAScene::Help};

FZvAScene& FZvAScene::Get()
{
	static FZvAScene S = []
	{
		FZvAScene N;
		if (!FZvAOptions::IsTest()) N.Read(FZvAStore::Path(TEXT("ZvAScene.txt")));
		// -ZvAScene=Place4,Time3,Sky2,Year5,Eyes4,Ammo2,Horde3,Kind0,Length0,Help2,Arms:10:11:13,NoLose for tests. Arms are numbers of EZvAWeapon.
		FString List;
		if (FParse::Value(FCommandLine::Get(), TEXT("ZvAScene="), List, false))
		{
			N = FZvAScene();
			auto Num = [&](const TCHAR* W, int32 Else) { const int32 I = List.Find(W); return I < 0 ? Else : FCString::Atoi(*List.Mid(I + FCString::Strlen(W))); };
			N.SetYear(Num(TEXT("Year"), N.Year));
			for (int32 f = 0; f < UE_ARRAY_COUNT(Fields); ++f) N.*Fields[f] = Num(FieldNames[f], N.*Fields[f]);
			N.bLose = !List.Contains(TEXT("NoLose"));
			if (const int32 I = List.Find(TEXT("Arms:")); I >= 0)
			{
				TArray<FString> A;
				FString Part = List.Mid(I + 5);
				Part.Split(TEXT(","), &Part, nullptr);
				Part.ParseIntoArray(A, TEXT(":"));
				for (int32 i = 0; i < MaxArms; ++i) N.Arms[i] = A.IsValidIndex(i) ? (EW)FMath::Clamp(FCString::Atoi(*A[i]), 0, (int32)EW::Count) : EW::Count;
			}
			N.Tidy();
		}
		return N;
	}();
	return S;
}

void FZvAScene::Read(const FString& File)
{
	const TMap<FString, FString> In = FZvAStore::Load(File);
	auto I = [&](const FString& Name, int32& V) { int32 X; if (const FString* S = In.Find(Name); S && LexTryParseString(X, **S)) V = X; };
	for (int32 f = 0; f < UE_ARRAY_COUNT(Fields); ++f) I(FieldNames[f], this->*Fields[f]);
	int32 L = bLose;
	I(TEXT("CanLose"), L);
	bLose = L != 0;
	for (int32 i = 0; i < MaxArms; ++i) { int32 V = (int32)Arms[i]; I(FString::Printf(TEXT("Rack%d"), i), V); Arms[i] = (EW)FMath::Clamp(V, 0, (int32)EW::Count); }
	Tidy();
}

bool FZvAScene::Write(const FString& File) const
{
	TMap<FString, FString> Out;
	for (int32 f = 0; f < UE_ARRAY_COUNT(Fields); ++f) Out.Add(FieldNames[f], FString::FromInt(this->*Fields[f]));
	Out.Add(TEXT("CanLose"), FString::FromInt(bLose));
	for (int32 i = 0; i < MaxArms; ++i) Out.Add(FString::Printf(TEXT("Rack%d"), i), FString::FromInt((int32)Arms[i]));
	return FZvAStore::Save(File, Out);
}

void FZvAScene::Save() const { if (!FZvAOptions::IsTest()) Write(FZvAStore::Path(TEXT("ZvAScene.txt"))); }

const FZvAMissionDef& ZvASceneDef()
{
	static FZvAMissionDef D;
	static FString Place, Brief, Goal;
	static int32 Seen[5] = {-1, -1, -1, -1, -1};
	const FZvAScene& S = FZvAScene::Get();
	const int32 Is[5] = {S.Place, S.Look, S.Year, S.Length, S.Horde};
	if (FMemory::Memcmp(Seen, Is, sizeof(Is)) == 0) return D; // the texts must stay where they are while a page is being drawn
	FMemory::Memcpy(Seen, Is, sizeof(Is));
	const FZvAScene::FPlace& P = S.Where();
	Place = FString(P.Name) + TEXT(", ") + FString(LookNames[S.Look]).ToLower();
	Brief = FString::Printf(TEXT("Press B to choose the place, year, cameras, weapons and how many of the dead. Set now: a %s horde, %s."), *FString(HordeNames[S.Horde]).ToLower(), *FString(LengthNames[S.Length]).ToLower());
	const FString Mark = FString(P.Mark).ToLower();
	Goal = S.Seconds() > 0 ? FString::Printf(TEXT("Hold the %s for %s"), *Mark, LengthNames[S.Length]) : FString::Printf(TEXT("Hold the %s as long as you can"), *Mark);
	if (P.Land == EZvAPlace::Moscow || P.Land == EZvAPlace::Midtown) Goal = Goal.Replace(TEXT("the red square"), TEXT("Red Square")).Replace(TEXT("the bryant park"), TEXT("Bryant Park"));
	D = {TEXT("Your own scene"), *Place, *Brief, *Goal, TEXT("They come from every side. Keep them off the marked ground"), TEXT("GROUND HELD"), TEXT("They stopped coming"), (EZvALook)S.Look, P.Land, S.Plane()};
	return D;
}

TArray<FZvAOptionsPage::FRow> FZvAOptionsPage::SceneRows() const
{
	const FZvAScene& S = FZvAScene::Get();
	TArray<FRow> R;
	auto Pick = [&](const TCHAR* Group, const TCHAR* Name, int32 FZvAScene::* V, int32 Num, const TCHAR* Value, const TCHAR* Help)
	{
		R.Add({Group, Name, Value, Help, [V, Num](int32 D) { int32& X = FZvAScene::Get().*V; X = (X + D + Num) % Num; }});
	};
	const TCHAR* C = TEXT("Setting");
	Pick(C, TEXT("Place"), &FZvAScene::Place, FZvAScene::Places().Num(), S.Where().Name, TEXT("The ground you will defend. The map loads when you take off."));
	Pick(C, TEXT("Time of day"), &FZvAScene::Look, FZvAScene::NumLooks, LookNames[S.Look], TEXT("Early aircraft need a telescope, infrared or flares at night."));
	Pick(C, TEXT("Weather"), &FZvAScene::Sky, FZvAScene::NumSkies, SkyNames[S.Sky], TEXT("Wind pushes shells, fog hides the ground by day, hot ground hides the dead on thermal."));
	C = TEXT("Aircraft");
	R.Add({C, TEXT("Year"), YearNames[S.Year], TEXT("Puts in that year's own cameras and weapons. Change them below as you like."), [](int32 D) { FZvAScene& X = FZvAScene::Get(); X.SetYear((X.Year + D + FZvAScene::NumYears) % FZvAScene::NumYears); }});
	Pick(C, TEXT("Cameras"), &FZvAScene::Eyes, FZvAScene::NumEyes, EyeNames[S.Eyes], EyeHelp[S.Eyes]);
	static const TMap<EW, const TCHAR*> About = {
		{EW::Cluster, TEXT("Opens 45 m up and scatters 44 bomblets over the crowd. Keep it well away from our people.")}, {EW::Napalm, TEXT("Lays a wall of fire 70 m long that burns for half a minute and sets the dead alight.")},
		{EW::Moab, TEXT("One bomb, pushed out of the ramp. It levels a city block. Nobody friendly within 90 m.")}, {EW::Laser, TEXT("A steady beam at the crosshair. Cuts down one after another and sets fires. It has to cool.")},
		{EW::Flare, TEXT("Lights the ground under the crosshair. For dark nights and aircraft without cameras.")}, {EW::Count, TEXT("Nothing on this rack.")}};
	for (int32 i = 0; i < FZvAScene::MaxArms; ++i)
	{
		const TCHAR* const* H = About.Find(S.Arms[i]);
		R.Add({TEXT("Weapons"), FString::Printf(TEXT("Number key %d"), i + 1), S.Arms[i] == EW::Count ? TEXT("Empty") : ZvASpec(S.Arms[i]).Name, H ? *H : TEXT("Any weapon from any year. Each can be fitted once."), [i](int32 D) { FZvAScene::Get().NextArm(i, D); }});
	}
	Pick(TEXT("Weapons"), TEXT("Ammo"), &FZvAScene::Ammo, 3, AmmoNames[S.Ammo], TEXT("Barrels and the laser still have to cool."));
	C = TEXT("The dead");
	Pick(C, TEXT("Horde"), &FZvAScene::Horde, 4, HordeNames[S.Horde], S.Horde == 3 ? TEXT("More than the guns were made for. May run slowly on an older computer.") : TEXT("How many come at a time. It grows the longer you hold."));
	Pick(C, TEXT("Kind"), &FZvAScene::Kind, 4, KindNames[S.Kind], TEXT("Mixed is mostly walkers, with runners and brutes among them."));
	Pick(C, TEXT("Time to hold"), &FZvAScene::Length, 4, LengthNames[S.Length], TEXT("No end: see how long you last."));
	C = TEXT("Ground");
	Pick(C, TEXT("Friendly soldiers"), &FZvAScene::Help, 3, HelpNames[S.Help], TEXT("They hold the mark and shoot what comes close. None: drop whatever you like."));
	R.Add({C, TEXT("Can be lost"), S.bLose ? TEXT("Yes") : TEXT("No"), TEXT("No: the scene goes on whatever happens."), [](int32) { bool& b = FZvAScene::Get().bLose; b = !b; }});
	R.Add({TEXT(""), TEXT("Surprise me"), TEXT(""), TEXT("ENTER picks everything above at random."), nullptr, nullptr, [] { FZvAScene::Get().Shuffle(); }});
	R.Add({TEXT(""), TEXT("Fly this scene"), TEXT(""), TEXT("ENTER takes off. Your scene is kept for next time."), nullptr, nullptr, [] { FZvAScene::Get().bGo = true; }});
	return R;
}

void AZvAMission::Fit(int32 For, bool bMenu)
{
	AZvAGunship* S = AZvAGameMode::Get(this)->Gunship;
	if (For != (int32)EZvAJob::Custom) { S->SetAircraft(bPickGhost && (bMenu || For > 0), !bMenu && For == 0, PlaneOf(For)); return; }
	const FZvAScene& Sc = FZvAScene::Get();
	S->SetAircraft(Sc.IsGhost(), true, Sc.Plane());
	S->Arm(Sc.Load(), Sc.Ammo == 1 ? 2 : 1, Sc.Ammo == 2, Sc.EyesOf(), Sc.Eyes == FZvAScene::Tracker);
}

void AZvAMission::StartCustom()
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAWorld* World = G->WorldGen;
	AZvAUnits* U = G->Units;
	const FZvAScene& Sc = FZvAScene::Get();
	const FZvAScene::FPlace& P = Sc.Where();
	// The town has its shelter to walk to; everywhere else it is open ground.
	const bool bShelter = P.Land == EZvAPlace::Town;
	const FVector At = bShelter ? World->GoalAt(0) : P.Land == EZvAPlace::Pass ? FVector(AZvATerrain::PassX(0), 0, 0) : World->FindOpen(FVector(P.X, P.Y, 0) * M, 0, 10 * M);
	const double Half = bShelter ? World->GoalHalf(0) : 7 * M;
	Sites.Add({P.Mark, At, 100, -1, 1, 8 * M});
	World->SetGoal(1, At, Half);
	U->TurnGoal = 1;
	NextWave = 2;
	WaveNo = 0;
	LastGate = -1;
	bHalf = false;
	// Places the dead can walk in from, wherever there is a way through.
	Gates.Reset();
	for (const double R : {105., 125., 85., 65.})
	{
		for (int32 a = 0; a < 24; ++a)
		{
			const double A = a * UE_DOUBLE_PI / 12 + R;
			const FVector Q = At + FVector(FMath::Cos(A), FMath::Sin(A), 0) * R * M;
			if (World->IsBlocked(Q) || World->IsWading(Q.X, Q.Y) || World->FlowDistance(Q, 1) >= MAX_uint16) continue;
			if (!Gates.ContainsByPredicate([&](const FVector& O) { return FVector::Dist2D(O, Q) < 45 * M; })) Gates.Add(Q);
		}
		if (Gates.Num() >= 5) break;
	}
	if (Sc.Help > 0)
	{
		AddSquad(Locals(), At + FVector(8, 6, 0) * M, At + FVector(0, 10, 0) * M, 1, 8);
		if (Sc.Help > 1)
		{
			AddSquad(TEXT("ANVIL"), At + FVector(-8, -6, 0) * M, At + FVector(0, -10, 0) * M, 1, 8);
			for (int32 s = -1; s <= 1; s += 2) G->Works->AddNest(World->FindOpen(At + FVector(s * 15, 0, 0) * M, 0, 4 * M), s > 0 ? 0 : 180);
		}
	}
	UE_LOG(LogZvA, Display, TEXT("ZVA_SCENE %s at (%.0f, %.0f), %d ways in, %s, %d weapons, horde %d"), P.Name, At.X / M, At.Y / M, Gates.Num(), YearNames[Sc.Year], Sc.Load().Num(), Sc.Horde);
	Say({TEXT("CST_001")});
}

void AZvAMission::TickCustom(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	const FZvAScene& Sc = FZvAScene::Get();
	const float Len = Sc.Seconds();
	FSite& Home = Sites[0];
	if (LiveTime >= NextWave && Gates.Num() && (Len <= 0 || LiveTime < Len - 14))
	{
		static const float Base[] = {9, 17, 27, 40};
		static const int32 Most[] = {50, 90, 130, 165}; // more than this and the frame rate goes
		NextWave = LiveTime + 11;
		const int32 N = FMath::RoundToInt32(Base[Sc.Horde] * (1 + .6f * FMath::Min(LiveTime / 150, 1.8f)));
		int32 Gate = FMath::RandRange(0, Gates.Num() - 1);
		if (Gate == LastGate) Gate = (Gate + 1) % Gates.Num();
		LastGate = Gate;
		const FVector At = Gates[Gate] / M;
		auto Send = [&](EZvAUnit T, int32 Num) { Num = FMath::Min(Num, Most[Sc.Horde] - U->CountZombies()); if (Num > 0) Wave(T, Num, At.X, At.Y, 14, 1); };
		const int32 K = Sc.Kind > 0 ? Sc.Kind : WaveNo % 5 == 4 ? 3 : WaveNo % 3 == 2 ? 2 : 1;
		if (K == 1) Send(EZvAUnit::Zombie, N);
		else if (K == 2) Send(EZvAUnit::Runner, FMath::CeilToInt32(N * .6f));
		else { Send(EZvAUnit::Brute, FMath::Max(1, N / 7)); if (!Sc.Kind) Send(EZvAUnit::Zombie, N * 3 / 5); }
		++WaveNo;
	}
	if (!Sc.bLose) { Home.Hp = FMath::Max(Home.Hp, 1.f); FailReason.Reset(); }
	auto Clock = [](float T) { const int32 S = FMath::FloorToInt32(T); return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60); };
	int32 Down = U->Burnt + U->Crushed + U->Fried;
	for (int32 K : U->Kills) Down += K;
	Progress = FString::Printf(TEXT("HELD %s%s   DEAD STOPPED %d   %s %.0f%%"), *Clock(LiveTime), Len > 0 ? *(TEXT(" OF ") + Clock(Len)) : TEXT(""), Down, *Home.Name, Home.Hp);
	Markers.Add({Home.P + FVector(0, 0, 320), FString::Printf(TEXT("%s %.0f%%"), *Home.Name, Home.Hp), Home.Hp < 40 ? FLinearColor(1.f, .25f, .18f) : FLinearColor(.35f, 1.f, .5f)});
	Results = {{TEXT("Time held"), Clock(LiveTime)}, {TEXT("Dead stopped"), FString::FromInt(Down)}, {TEXT("Ground"), FString::Printf(TEXT("%.0f%%"), Home.Hp)}};
	if (Len > 0 && !bHalf && LiveTime > Len / 2) { bHalf = true; Say({TEXT("CST_010")}); }
	if (G->Combat->Fired[(int32)EW::Laser] > 0) Call(TEXT("CST_033"), 9999, 8);
	if (Home.Hp < 45) Bark(TEXT("CST_020"), 40);
	if (Sc.bLose && Home.Hp <= 0) Fail(*FString::Printf(TEXT("Overrun after %s"), *Clock(LiveTime)));
	if (FailReason.IsEmpty() && Len > 0 && LiveTime >= Len)
	{
		Finish(.55f + .45f * Home.Hp / 100, Home.Hp);
		Go(EZvAPhase::Debrief);
		Say({TEXT("CST_090")});
	}
}
