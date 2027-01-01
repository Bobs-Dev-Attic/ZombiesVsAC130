#include "ZvAOptions.h"
#include "ZvAAudio.h"
#include "ZvAGameMode.h"
#include "ZvACommon.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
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
	F(TEXT("Aim"), Aim, .2f, 3); F(TEXT("ZoomAim"), ZoomAim, .2f, 3); F(TEXT("Shake"), Shake, 0, 1.5f);
	F(TEXT("Effects"), Effects, 0, 1.5f); F(TEXT("Voices"), Voices, 0, 1.5f); F(TEXT("Engine"), Engine, 0, 1.5f);
	int32 Inv = bInvert;
	I(TEXT("Invert"), Inv, 1); bInvert = Inv != 0;
	I(TEXT("Subtitles"), Subs, 2); I(TEXT("View"), View, 3);
	auto Key = [&](const TCHAR* Name, FKey FZvAOptions::* A) { if (const FString* S = In.Find(Name); S && CanBind(FKey(**S))) Bind(A, FKey(**S)); };
	Key(TEXT("KeyFire"), &FZvAOptions::Fire); Key(TEXT("KeyZoom"), &FZvAOptions::Zoom); Key(TEXT("KeyShell"), &FZvAOptions::Shell);
	Key(TEXT("KeySensor"), &FZvAOptions::Sensor); Key(TEXT("KeyOutside"), &FZvAOptions::Outside);
}

bool FZvAOptions::Save(const FString& File) const
{
	TMap<FString, FString> Out;
	auto F = [&](const TCHAR* Name, float V) { Out.Add(Name, FString::SanitizeFloat(V)); };
	F(TEXT("Aim"), Aim); F(TEXT("ZoomAim"), ZoomAim); F(TEXT("Shake"), Shake); F(TEXT("Effects"), Effects); F(TEXT("Voices"), Voices); F(TEXT("Engine"), Engine);
	Out.Add(TEXT("Invert"), bInvert ? TEXT("1") : TEXT("0")); Out.Add(TEXT("Subtitles"), FString::FromInt(Subs)); Out.Add(TEXT("View"), FString::FromInt(View));
	Out.Add(TEXT("KeyFire"), Fire.ToString()); Out.Add(TEXT("KeyZoom"), Zoom.ToString()); Out.Add(TEXT("KeyShell"), Shell.ToString());
	Out.Add(TEXT("KeySensor"), Sensor.ToString()); Out.Add(TEXT("KeyOutside"), Outside.ToString());
	return FZvAStore::Save(File, Out);
}

void FZvAOptions::Save() const { if (!IsTest()) Save(OptionsFile()); }

static FKey FZvAOptions::* const Actions[] = {&FZvAOptions::Fire, &FZvAOptions::Zoom, &FZvAOptions::Shell, &FZvAOptions::Sensor, &FZvAOptions::Outside};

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
	Share(C, TEXT("Aim speed when zoomed"), &FZvAOptions::ZoomAim, .2f, 3, TEXT("Applies on top of the aim speed above 1x zoom."));
	R.Add({C, TEXT("Up and down"), O.bInvert ? TEXT("Inverted") : TEXT("Normal"), TEXT("Inverted: pull the mouse back to look up."), [](int32) { bool& b = FZvAOptions::Get().bInvert; b = !b; }});
	Key(TEXT("Fire"), &FZvAOptions::Fire, TEXT("ENTER, then press the new key. A key that is in use swaps places."));
	Key(TEXT("Closest zoom"), &FZvAOptions::Zoom, TEXT("ENTER, then press the new key. Hold it in a mission to zoom right in."));
	Key(TEXT("Change shell or fuze"), &FZvAOptions::Shell, TEXT("ENTER, then press the new key."));
	Key(TEXT("Day or thermal view"), &FZvAOptions::Sensor, TEXT("ENTER, then press the new key."));
	Key(TEXT("Outside view"), &FZvAOptions::Outside, TEXT("ENTER, then press the new key."));
	C = TEXT("Sound");
	Share(C, TEXT("Weapons and explosions"), &FZvAOptions::Effects, 0, 1.5f, TEXT("Guns, blasts, debris and fire."));
	Share(C, TEXT("Radio and crew"), &FZvAOptions::Voices, 0, 1.5f, TEXT("Changes with the next line spoken."));
	Share(C, TEXT("Aircraft engines"), &FZvAOptions::Engine, 0, 1.5f, TEXT("The steady hum in the background."));
	C = TEXT("Picture");
	static const TCHAR* const SubNames[] = {TEXT("Off"), TEXT("Normal"), TEXT("Large")};
	R.Add({C, TEXT("Subtitles"), SubNames[O.Subs], TEXT("Off still shows lines that have no recording yet."), [](int32 D) { int32& S = FZvAOptions::Get().Subs; S = FMath::Clamp(S + D, 0, 2); }});
	Share(C, TEXT("Camera shake"), &FZvAOptions::Shake, 0, 1.5f, TEXT("The kick from your guns and from big blasts."));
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
	R.Add({TEXT(""), TEXT("Put everything back"), TEXT(""), TEXT("ENTER sets aiming, keys, sound, subtitles, shake and starting view to how they came."), nullptr, nullptr, [] { FZvAOptions::Get() = FZvAOptions(); }});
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
	else if (Hit({EKeys::Escape, EKeys::O, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right})) bOpen = false;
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
		FZvAOptions::Get().Save();
		if (G && G->Audio) G->Audio->ApplyVolumes();
		if (G) G->Sound(TEXT("click"), .5f);
	}
	return true;
}
