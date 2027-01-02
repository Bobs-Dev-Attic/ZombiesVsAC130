#include "ZvAOptions.h"
#include "ZvAHangar.h"
#include "ZvAScene.h"
#include "ZvAMission.h"
#include "ZvAAudio.h"
#include "ZvAGameMode.h"
#include "ZvACommon.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealEngine.h"

static FString OptionsFile() { return FZvAStore::Path(TEXT("ZvAOptions.txt")); }

bool FZvAOptions::IsTest()
{
	static const bool b = FZvAStore::TestDir().IsEmpty() && (FApp::IsBenchmarking() || FApp::IsUnattended() || FParse::Param(FCommandLine::Get(), TEXT("ZvABot")) || FParse::Param(FCommandLine::Get(), TEXT("ZvAMenuTest")));
	return b;
}

FZvAOptions& FZvAOptions::Get()
{
	static FZvAOptions O = [] { FZvAOptions N; if (!IsTest()) N.Load(OptionsFile()); return N; }();
	return O;
}

void FZvAOptions::Load(const FString& File)
{
	const TMap<FString, FString> In = FZvAStore::Load(File);
	auto F = [&](const TCHAR* Name, float& V, float Lo, float Hi) { float X; if (const FString* S = In.Find(Name); S && LexTryParseString(X, **S) && FMath::IsFinite(X)) V = FMath::Clamp(X, Lo, Hi); };
	auto I = [&](const TCHAR* Name, int32& V, int32 Hi) { int32 X; if (const FString* S = In.Find(Name); S && LexTryParseString(X, **S)) V = FMath::Clamp(X, 0, Hi); };
	F(TEXT("Aim"), Aim, .2f, 3); F(TEXT("ZoomAim"), ZoomAim, .2f, 5); F(TEXT("Shake"), Shake, 0, 1.5f);
	F(TEXT("Effects"), Effects, 0, 1.5f); F(TEXT("Voices"), Voices, 0, 1.5f); F(TEXT("Engine"), Engine, 0, 1.5f);
	int32 Inv = bInvert;
	I(TEXT("Invert"), Inv, 1); bInvert = Inv != 0;
	int32 Fl = bFlight;
	I(TEXT("OpeningFlight"), Fl, 1); bFlight = Fl != 0;
	int32 Soft = bSoftFlash;
	I(TEXT("SoftFlash"), Soft, 1); bSoftFlash = Soft != 0;
	I(TEXT("Subtitles"), Subs, 2); I(TEXT("View"), View, 3); I(TEXT("Weather"), Weather, 2);
	auto Key = [&](const TCHAR* Name, FKey FZvAOptions::* A) { if (const FString* S = In.Find(Name); S && CanBind(FKey(**S))) Bind(A, FKey(**S)); };
	// A file from before there was a lower orbit may have given its key to something else, so that one is settled last.
	if (!In.Contains(TEXT("KeyLower"))) Lower = EKeys::Invalid;
	Key(TEXT("KeyFire"), &FZvAOptions::Fire); Key(TEXT("KeyZoom"), &FZvAOptions::Zoom); Key(TEXT("KeyShell"), &FZvAOptions::Shell);
	Key(TEXT("KeySensor"), &FZvAOptions::Sensor); Key(TEXT("KeyOutside"), &FZvAOptions::Outside);
	Key(TEXT("KeyLower"), &FZvAOptions::Lower);
	auto Used = [&](const FKey& K) { return !K.IsValid() || K == Fire || K == Zoom || K == Shell || K == Sensor || K == Outside; };
	for (const FKey& K : {EKeys::C, EKeys::X, EKeys::L, EKeys::B, EKeys::G, EKeys::Z}) if (Used(Lower)) Lower = K;
}

bool FZvAOptions::Save(const FString& File) const
{
	TMap<FString, FString> Out;
	auto F = [&](const TCHAR* Name, float V) { Out.Add(Name, FString::SanitizeFloat(V)); };
	F(TEXT("Aim"), Aim); F(TEXT("ZoomAim"), ZoomAim); F(TEXT("Shake"), Shake); F(TEXT("Effects"), Effects); F(TEXT("Voices"), Voices); F(TEXT("Engine"), Engine);
	Out.Add(TEXT("Invert"), bInvert ? TEXT("1") : TEXT("0")); Out.Add(TEXT("Subtitles"), FString::FromInt(Subs)); Out.Add(TEXT("View"), FString::FromInt(View)); Out.Add(TEXT("Weather"), FString::FromInt(Weather));
	Out.Add(TEXT("SoftFlash"), bSoftFlash ? TEXT("1") : TEXT("0"));
	Out.Add(TEXT("OpeningFlight"), bFlight ? TEXT("1") : TEXT("0"));
	Out.Add(TEXT("KeyFire"), Fire.ToString()); Out.Add(TEXT("KeyZoom"), Zoom.ToString()); Out.Add(TEXT("KeyShell"), Shell.ToString());
	Out.Add(TEXT("KeySensor"), Sensor.ToString()); Out.Add(TEXT("KeyOutside"), Outside.ToString()); Out.Add(TEXT("KeyLower"), Lower.ToString());
	return FZvAStore::Save(File, Out);
}

void FZvAOptions::Save() const { if (!IsTest()) Save(OptionsFile()); }

static FKey FZvAOptions::* const Actions[] = {&FZvAOptions::Fire, &FZvAOptions::Zoom, &FZvAOptions::Shell, &FZvAOptions::Sensor, &FZvAOptions::Outside, &FZvAOptions::Lower};

void FZvAOptions::Bind(FKey FZvAOptions::* Action, const FKey& K)
{
	const FKey Was = this->*Action;
	for (FKey FZvAOptions::* A : Actions) if (A != Action && this->*A == K) this->*A = Was;
	this->*Action = K;
}

bool FZvAOptions::CanBind(const FKey& K)
{
	// These already do something in a mission or in the menus.
	static const TArray<FKey> Taken = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::MouseScrollUp, EKeys::MouseScrollDown, EKeys::Escape, EKeys::P, EKeys::AnyKey, EKeys::F11, EKeys::SpaceBar, EKeys::O, EKeys::R, EKeys::M, EKeys::N, EKeys::Tilde};
	return K.IsValid() && !K.IsAxis1D() && !K.IsAxis2D() && !K.IsAxis3D() && !K.IsGamepadKey() && !K.IsTouch() && !K.IsModifierKey() && !Taken.Contains(K);
}

FString FZvAOptions::Label(const FKey& K)
{
	return K == EKeys::LeftMouseButton ? TEXT("LEFT MOUSE") : K == EKeys::RightMouseButton ? TEXT("RIGHT MOUSE") : K.GetDisplayName().ToString().ToUpper();
}

TArray<FZvAOptionsPage::FRow> FZvAOptionsPage::Rows() const
{
	if (bScene) return SceneRows();
	if (bHangar) return HangarRows();
	if (bFun) return FunRows();
	FZvAOptions& O = FZvAOptions::Get();
	TArray<FRow> R;
	auto Share = [&](const TCHAR* Group, const TCHAR* Name, float FZvAOptions::* V, float Lo, float Hi, const TCHAR* Help)
	{
		R.Add({Group, Name, FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(O.*V * 100)), Help, [V, Lo, Hi](int32 D) { float& X = FZvAOptions::Get().*V; X = FMath::Clamp(FMath::RoundToFloat((X + D * .1f) * 10) / 10, Lo, Hi); }});
	};
	auto Key = [&](const TCHAR* Name, FKey FZvAOptions::* V, const TCHAR* Help)
	{
		R.Add({TEXT("Keys"), Name, bListening && Line == R.Num() ? FString(TEXT("press a key")) : (O.*V).GetDisplayName().ToString(), Help, nullptr, V});
	};
	const TCHAR* C = TEXT("Aiming");
	Share(C, TEXT("Aim speed"), &FZvAOptions::Aim, .2f, 3, TEXT("How fast the sight moves with the mouse."));
	Share(C, TEXT("Aim speed when zoomed"), &FZvAOptions::ZoomAim, .2f, 5, TEXT("Applies on top of the aim speed above 1x zoom."));
	R.Add({C, TEXT("Up and down"), O.bInvert ? TEXT("Inverted") : TEXT("Normal"), TEXT("Inverted: pull the mouse back to look up."), [](int32) { bool& b = FZvAOptions::Get().bInvert; b = !b; }});
	Key(TEXT("Fire"), &FZvAOptions::Fire, TEXT("ENTER, then press the new key. A key that is in use swaps places."));
	Key(TEXT("Closest zoom"), &FZvAOptions::Zoom, TEXT("ENTER, then press the new key. Hold it in a mission to zoom right in."));
	Key(TEXT("Change shell or fuze"), &FZvAOptions::Shell, TEXT("ENTER, then press the new key."));
	Key(TEXT("Day or thermal view"), &FZvAOptions::Sensor, TEXT("ENTER, then press the new key."));
	Key(TEXT("Outside view"), &FZvAOptions::Outside, TEXT("ENTER, then press the new key."));
	Key(TEXT("Lower orbit"), &FZvAOptions::Lower, TEXT("ENTER, then press the new key. It takes the aircraft down under low cloud, and back up."));
	C = TEXT("Sound");
	Share(C, TEXT("Weapons and explosions"), &FZvAOptions::Effects, 0, 1.5f, TEXT("Guns, blasts, debris and fire."));
	Share(C, TEXT("Radio and crew"), &FZvAOptions::Voices, 0, 1.5f, TEXT("Changes with the next line spoken."));
	Share(C, TEXT("Aircraft engines"), &FZvAOptions::Engine, 0, 1.5f, TEXT("The steady hum in the background."));
	C = TEXT("Picture");
	static const TCHAR* const SubNames[] = {TEXT("Off"), TEXT("Normal"), TEXT("Large")};
	R.Add({C, TEXT("Subtitles"), SubNames[O.Subs], TEXT("Off still shows lines that have no recording yet."), [](int32 D) { int32& S = FZvAOptions::Get().Subs; S = FMath::Clamp(S + D, 0, 2); }});
	Share(C, TEXT("Camera shake"), &FZvAOptions::Shake, 0, 1.5f, TEXT("The kick from your guns and from big blasts."));
	R.Add({C, TEXT("Lightning"), O.bSoftFlash ? TEXT("Soft") : TEXT("Full"), TEXT("Soft: no sharp flashes. Each one is dimmer and lasts longer, so you can find as much by it."), [](int32) { bool& b = FZvAOptions::Get().bSoftFlash; b = !b; }});
	R.Add({C, TEXT("Opening flight"), O.bFlight ? TEXT("On") : TEXT("Off"), TEXT("The view from space down to the aircraft before a mission. SPACE skips it at any time."), [](int32) { bool& b = FZvAOptions::Get().bFlight; b = !b; }});
	static const TCHAR* const Views[] = {TEXT("Set by mission"), TEXT("Day"), TEXT("White hot"), TEXT("Black hot")};
	R.Add({C, TEXT("Missions start in"), Views[O.View], TEXT("Applies from the next mission. Training always starts in day view."), [](int32 D) { int32& V = FZvAOptions::Get().View; V = FMath::Clamp(V + D, 0, 3); }});
	if (UGameUserSettings* S = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		static const TCHAR* const Levels[] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Very high"), TEXT("Highest")};
		auto Level = [S] { const int32 L = S->GetOverallScalabilityLevel(); return FMath::Clamp(L < 0 ? S->GetShadowQuality() : L, 0, 4); };
		const bool bWindowed = GSystemResolution.WindowMode == EWindowMode::Windowed;
		R.Add({C, TEXT("Graphics quality"), Levels[Level()], TEXT("Lower it if the game does not run smoothly."), [S, Level](int32 D)
		{
			S->SetOverallScalabilityLevel(FMath::Clamp(Level() + D, 0, 4));
			if (FZvAOptions::IsTest()) return;
			S->ApplyNonResolutionSettings();
			S->SaveSettings();
		}});
		R.Add({C, TEXT("Window"), bWindowed ? TEXT("In a window") : TEXT("Full screen"), TEXT("ALT + ENTER also switches."), [S, bFull = bWindowed](int32)
		{
			if (FZvAOptions::IsTest()) return;
			S->SetFullscreenMode(bFull ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
			S->SetScreenResolution(bFull ? S->GetDesktopResolution() : FIntPoint(1600, 900));
			S->ApplySettings(false);
		}});
	}
	static const TCHAR* const Skies[] = {TEXT("As planned"), TEXT("Random"), TEXT("Clear")};
	R.Add({TEXT("Game"), TEXT("Weather"), Skies[O.Weather], TEXT("Applies from the next mission. Best grades are kept apart for each setting."), [](int32 D) { int32& X = FZvAOptions::Get().Weather; X = (X + D + 3) % 3; }});
	R.Add({TEXT(""), TEXT("Put everything back"), TEXT(""), TEXT("ENTER sets aiming, keys, sound, subtitles, shake, weather and starting view to how they came."), nullptr, nullptr, [] { FZvAOptions::Get() = FZvAOptions(); }});
	return R;
}

bool FZvAOptionsPage::Tick(APlayerController* PC)
{
	if (!bOpen) return false;
	AZvAGameMode* G = AZvAGameMode::Get(PC);
	auto Hit = [PC](std::initializer_list<FKey> Keys) { for (const FKey& K : Keys) if (PC->WasInputKeyJustPressed(K)) return true; return false; };
	const TArray<FRow> R = Rows();
	Line = FMath::Clamp(Line, 0, R.Num() - 1);
	bool bChanged = false;
	if (bListening)
	{
		if (Hit({EKeys::Escape})) { bListening = false; return true; }
		TArray<FKey> All;
		EKeys::GetAllKeys(All);
		for (const FKey& K : All)
			if (FZvAOptions::CanBind(K) && PC->WasInputKeyJustPressed(K)) { FZvAOptions::Get().Bind(R[Line].Key, K); bListening = false; bChanged = true; break; }
	}
	else if (Hit({EKeys::Escape, bScene ? EKeys::B : bHangar ? EKeys::H : bFun ? EKeys::F : EKeys::O, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right})) bOpen = false;
	else if (Hit({EKeys::Up, EKeys::Gamepad_DPad_Up})) Line = (Line + R.Num() - 1) % R.Num();
	else if (Hit({EKeys::Down, EKeys::Gamepad_DPad_Down})) Line = (Line + 1) % R.Num();
	else if (const int32 D = Hit({EKeys::Right, EKeys::Gamepad_DPad_Right}) - Hit({EKeys::Left, EKeys::Gamepad_DPad_Left}); D && R[Line].Nudge) { R[Line].Nudge(D); bChanged = true; }
	else if (Hit({EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom}))
	{
		if (R[Line].Key) bListening = true;
		else if (R[Line].Do) { R[Line].Do(); bChanged = true; }
	}
	if (bChanged)
	{
		if (bScene)
		{
			FZvAScene& Sc = FZvAScene::Get();
			Sc.Save();
			if (G && G->Mission->Phase == EZvAPhase::Title) G->Mission->Choose((int32)EZvAJob::Custom); // the light, the sky and the aircraft change behind the page
			if (Sc.bGo) { Sc.bGo = false; bOpen = false; if (G && G->Mission->Phase == EZvAPhase::Title) G->Mission->Depart(); }
		}
		else if (bHangar)
		{
			FZvAHangar::Get().Save();
			if (G && G->Mission->Phase == EZvAPhase::Title) G->Mission->PickAircraft(FZvAHangar::Get().bGhost); // shows the guns behind the page
		}
		else if (bFun) FZvAFun::Get().Save(); else FZvAOptions::Get().Save();
		if (G && G->Audio) G->Audio->ApplyVolumes();
		if (G) G->Sound(TEXT("click"), .5f);
	}
	return true;
}

static FZvAFun GFunNow;

FZvAFun& FZvAFun::Get()
{
	static FZvAFun F = []
	{
		FZvAFun N;
		if (!FZvAOptions::IsTest()) N.Load(FZvAStore::Path(TEXT("ZvAFun.txt")));
		// -ZvAFun=Ammo,Cool,Horde,LowG,Slow,Flimsy,Rate2,Blast2,Size1,Pace2 turns it on with just these.
		FString List;
		if (FParse::Value(FCommandLine::Get(), TEXT("ZvAFun="), List, false))
		{
			N = FZvAFun();
			N.bOn = true;
			auto Has = [&](const TCHAR* W) { return List.Contains(W); };
			auto Num = [&](const TCHAR* W, int32 Hi) { const int32 I = List.Find(W); return I < 0 ? 0 : FMath::Clamp(FCString::Atoi(*List.Mid(I + FCString::Strlen(W))), 0, Hi); };
			N.bAmmo = Has(TEXT("Ammo")); N.bCool = Has(TEXT("Cool")); N.bHorde = Has(TEXT("Horde")); N.bLowG = Has(TEXT("LowG")); N.bSlow = Has(TEXT("Slow")); N.bFlimsy = Has(TEXT("Flimsy"));
			N.Rate = Num(TEXT("Rate"), 2); N.Blast = Num(TEXT("Blast"), 2); N.Size = Num(TEXT("Size"), 3); N.Pace = Num(TEXT("Pace"), 2);
		}
		return N;
	}();
	return F;
}

const FZvAFun& FZvAFun::Now() { return GFunNow; }

void FZvAFun::Begin(UWorld* W, bool bMission)
{
	GFunNow = bMission && Get().bOn ? Get() : FZvAFun();
	if (AWorldSettings* S = W ? W->GetWorldSettings() : nullptr)
	{
		// Loose bodies only. Shells keep the gravity the gunners aim with.
		S->bWorldGravitySet = S->bGlobalGravitySet = true;
		S->WorldGravityZ = S->GlobalGravityZ = ZvAGravity * GFunNow.Gravity();
	}
}

float FZvAFun::Height(float Roll) const
{
	if (!bOn || Size == 0) return 1;
	const int32 Kind = Size < 3 ? Size : Roll < .3f ? 1 : Roll < .65f ? 2 : 0;
	return Kind == 1 ? 2.f : Kind == 2 ? .5f : 1.f;
}

void FZvAFun::Load(const FString& File)
{
	const TMap<FString, FString> In = FZvAStore::Load(File);
	auto I = [&](const TCHAR* Name, int32& V, int32 Hi) { int32 X; if (const FString* S = In.Find(Name); S && LexTryParseString(X, **S)) V = FMath::Clamp(X, 0, Hi); };
	auto B = [&](const TCHAR* Name, bool& V) { int32 X = V; I(Name, X, 1); V = X != 0; };
	B(TEXT("On"), bOn); B(TEXT("Ammo"), bAmmo); B(TEXT("Cool"), bCool); B(TEXT("Horde"), bHorde); B(TEXT("LowGravity"), bLowG); B(TEXT("SlowMotion"), bSlow); B(TEXT("Flimsy"), bFlimsy);
	I(TEXT("Rate"), Rate, 2); I(TEXT("Blast"), Blast, 2); I(TEXT("Size"), Size, 3); I(TEXT("Pace"), Pace, 2);
}

bool FZvAFun::Save(const FString& File) const
{
	TMap<FString, FString> Out;
	auto I = [&](const TCHAR* Name, int32 V) { Out.Add(Name, FString::FromInt(V)); };
	I(TEXT("On"), bOn); I(TEXT("Ammo"), bAmmo); I(TEXT("Cool"), bCool); I(TEXT("Horde"), bHorde); I(TEXT("LowGravity"), bLowG); I(TEXT("SlowMotion"), bSlow); I(TEXT("Flimsy"), bFlimsy);
	I(TEXT("Rate"), Rate); I(TEXT("Blast"), Blast); I(TEXT("Size"), Size); I(TEXT("Pace"), Pace);
	return FZvAStore::Save(File, Out);
}

void FZvAFun::Save() const { if (!FZvAOptions::IsTest()) Save(FZvAStore::Path(TEXT("ZvAFun.txt"))); }

TArray<FZvAOptionsPage::FRow> FZvAOptionsPage::FunRows() const
{
	const FZvAFun& F = FZvAFun::Get();
	TArray<FRow> R;
	auto Flag = [&](const TCHAR* Group, const TCHAR* Name, bool FZvAFun::* V, const TCHAR* Help)
	{
		R.Add({Group, Name, F.*V ? TEXT("On") : TEXT("Off"), Help, [V](int32) { bool& b = FZvAFun::Get().*V; b = !b; }});
	};
	auto Pick = [&](const TCHAR* Group, const TCHAR* Name, int32 FZvAFun::* V, std::initializer_list<const TCHAR*> Names, const TCHAR* Help)
	{
		const int32 Top = (int32)Names.size() - 1;
		R.Add({Group, Name, Names.begin()[FMath::Clamp(F.*V, 0, Top)], Help, [V, Top](int32 D) { int32& X = FZvAFun::Get().*V; X = FMath::Clamp(X + D, 0, Top); }});
	};
	Flag(TEXT(""), TEXT("Fun mode"), &FZvAFun::bOn, TEXT("On: every mission but training uses the rules below. Fun grades are kept apart from your real ones."));
	const TCHAR* C = TEXT("Weapons");
	Flag(C, TEXT("Unlimited ammo"), &FZvAFun::bAmmo, TEXT("Missiles and bombs too."));
	Pick(C, TEXT("Rate of fire"), &FZvAFun::Rate, {TEXT("Normal"), TEXT("Twice"), TEXT("Three times")}, TEXT("Every gun reloads faster."));
	Flag(C, TEXT("No barrel heating"), &FZvAFun::bCool, TEXT("Hold the 25mm down for as long as you like."));
	Pick(C, TEXT("Explosions"), &FZvAFun::Blast, {TEXT("Normal"), TEXT("Big"), TEXT("Huge")}, TEXT("More damage over more ground. That goes for your own people as well."));
	C = TEXT("Zombies");
	Pick(C, TEXT("Size"), &FZvAFun::Size, {TEXT("Normal"), TEXT("Giant"), TEXT("Tiny"), TEXT("Mixed")}, TEXT("Giants take far more killing. Tiny ones are hard to see."));
	Pick(C, TEXT("Speed"), &FZvAFun::Pace, {TEXT("Normal"), TEXT("Fast"), TEXT("Very fast")}, TEXT("How quickly they come."));
	Flag(C, TEXT("Double the horde"), &FZvAFun::bHorde, TEXT("Twice as many, up to what the game can draw at once."));
	C = TEXT("World");
	Flag(C, TEXT("Low gravity"), &FZvAFun::bLowG, TEXT("Bodies and wreckage sail through the air. Your shells fly as usual."));
	Flag(C, TEXT("Slow motion"), &FZvAFun::bSlow, TEXT("Time slows when one big shell takes out six or more."));
	Flag(C, TEXT("Flimsy buildings"), &FZvAFun::bFlimsy, TEXT("Walls come down far more easily. So do the ones you are defending."));
	return R;
}
