#include "ZvAGameMode.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "RHIStats.h"
#include "ZvAAudio.h"
#include "ZvABody.h"
#include "ZvACombat.h"
#include "ZvAFlight.h"
#include "ZvAFx.h"
#include "ZvAGunship.h"
#include "ZvAHUD.h"
#include "ZvAMission.h"
#include "ZvARides.h"
#include "ZvAUnits.h"
#include "ZvATerrain.h"
#include "ZvAWorks.h"
#include "ZvAStreet.h"
#include "ZvAWorld.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

AZvAPlayerController::AZvAPlayerController() { bShouldPerformFullTickWhenPaused = true; }

void AZvAPlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	MenuTest();
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if ((bPageHadKeys = Page.Tick(this))) return;
	const bool bMenu = G && G->bReady && !G->IsLeaving() && !IsPaused() && !G->Flight && G->Mission->Phase == EZvAPhase::Title;
	if (WasInputKeyJustPressed(EKeys::O) && G && G->bReady && !G->IsLeaving() && (IsPaused() || bMenu)) { Page.Open(); bPageHadKeys = true; return; }
	if (WasInputKeyJustPressed(EKeys::F) && bMenu) { Page.Open(true); bPageHadKeys = true; return; }
	if (WasInputKeyJustPressed(EKeys::B) && bMenu) { G->Mission->Choose((int32)EZvAJob::Custom); Page.Open(false, false, true); bPageHadKeys = true; return; }
	if (WasInputKeyJustPressed(EKeys::H) && bMenu) { Page.Open(false, true); bPageHadKeys = true; return; }
	if (WasInputKeyJustPressed(EKeys::P) || WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right)) SetPause(!IsPaused());
	else if (IsPaused() && (WasInputKeyJustPressed(EKeys::BackSpace) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right))) { SetPause(false); AZvAGameMode::Get(this)->Restart(-1); }
	else if (IsPaused() && WasInputKeyJustPressed(EKeys::Q)) UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

/** -ZvAMenuTest: presses real keys to walk through the menus, across map reloads, and logs where that led. */
void AZvAPlayerController::MenuTest()
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("ZvAMenuTest"));
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (!bOn || !G || !G->bReady || G->IsLeaving()) return;
	struct FStep { FKey Key; int32 Mission; EZvAPhase Phase; const TCHAR* What; bool bLose; int32 Option = -1; }; // Option: line of the options page, -1 when it is shut
	static const FStep Steps[] = {
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("a click does not start a mission"), false},
		{EKeys::Down, -1, EZvAPhase::Title, TEXT("menu moves down"), false},
		{EKeys::O, -1, EZvAPhase::Title, TEXT("O opens the options"), false, 0},
		{EKeys::Right, -1, EZvAPhase::Title, TEXT("right turns the aim speed up"), false, 0},
		{EKeys::Down, -1, EZvAPhase::Title, TEXT("down moves in the options only"), false, 1},
		{EKeys::Down, -1, EZvAPhase::Title, TEXT("down again"), false, 2},
		{EKeys::Down, -1, EZvAPhase::Title, TEXT("down to the fire key"), false, 3},
		{EKeys::Enter, -1, EZvAPhase::Title, TEXT("enter waits for a key and flies nothing"), false, 3},
		{EKeys::G, -1, EZvAPhase::Title, TEXT("G is now the fire key"), false, 3},
		{EKeys::Escape, -1, EZvAPhase::Title, TEXT("escape shuts the options without pausing"), false},
		{EKeys::F, -1, EZvAPhase::Title, TEXT("F opens fun mode"), false, 0},
		{EKeys::Right, -1, EZvAPhase::Title, TEXT("right turns fun mode on"), false, 0},
		{EKeys::F, -1, EZvAPhase::Title, TEXT("F shuts it"), false},
		{EKeys::H, -1, EZvAPhase::Title, TEXT("H opens the hangar"), false, 0},
		{EKeys::Down, -1, EZvAPhase::Title, TEXT("down to the front gun"), false, 1},
		{EKeys::Right, -1, EZvAPhase::Title, TEXT("right fits the 30mm"), false, 1},
		{EKeys::H, -1, EZvAPhase::Title, TEXT("H shuts it"), false},
		{EKeys::Enter, -1, EZvAPhase::Title, TEXT("enter starts the opening flight"), false},
		{EKeys::O, -1, EZvAPhase::Title, TEXT("O does nothing during the flight"), false},
		{EKeys::P, -1, EZvAPhase::Title, TEXT("P pauses the flight"), false},
		{EKeys::P, -1, EZvAPhase::Title, TEXT("P lets it go on"), false},
		{EKeys::SpaceBar, 1, EZvAPhase::Live, TEXT("space skips to the rescue, 30mm aboard"), true},
		{EKeys::R, 1, EZvAPhase::Live, TEXT("R tries again"), true},
		{EKeys::M, -1, EZvAPhase::Title, TEXT("M returns to the menu"), false},
		{EKeys::Six, -1, EZvAPhase::Title, TEXT("6 picks the crash site"), false},
		{EKeys::Right, -1, EZvAPhase::Title, TEXT("right changes the aircraft"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space starts the flight to the crash site"), false},
		{EKeys::SpaceBar, 5, EZvAPhase::Live, TEXT("space again flies the crash site"), false},
		{EKeys::P, 5, EZvAPhase::Live, TEXT("P pauses"), false},
		{EKeys::O, 5, EZvAPhase::Live, TEXT("O opens the options while paused"), false, 0},
		{EKeys::BackSpace, 5, EZvAPhase::Live, TEXT("backspace goes back to the pause"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves to the menu"), false},
		{EKeys::Seven, -1, EZvAPhase::Title, TEXT("7 picks the pass"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for the pass"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("the mountains load during the flight"), false},
		{EKeys::Enter, 6, EZvAPhase::Live, TEXT("enter skips to the pass"), false},
		{EKeys::P, 6, EZvAPhase::Live, TEXT("P pauses over the pass"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves to the menu again"), false},
		{EKeys::Eight, -1, EZvAPhase::Title, TEXT("8 picks the delta and its old aircraft"), false},
		{EKeys::Right, -1, EZvAPhase::Title, TEXT("right cannot change that aircraft"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for the delta"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("the delta loads during the flight"), false},
		{EKeys::Enter, 7, EZvAPhase::Live, TEXT("enter skips to the camp"), false},
		{EKeys::T, 7, EZvAPhase::Live, TEXT("T finds no night camera"), false},
		{EKeys::P, 7, EZvAPhase::Live, TEXT("P pauses over the camp"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves to the menu once more"), false},
		{EKeys::Nine, -1, EZvAPhase::Title, TEXT("9 picks the airfield and its Spectre"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for the island"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("the island loads during the flight"), false},
		{EKeys::Enter, 8, EZvAPhase::Live, TEXT("enter skips to the airfield"), false},
		{EKeys::P, 8, EZvAPhase::Live, TEXT("P pauses over the airfield"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves the island"), false},
		{EKeys::Zero, -1, EZvAPhase::Title, TEXT("0 picks An Loc and its Spectre"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for An Loc"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("An Loc loads during the flight"), false},
		{EKeys::Enter, 9, EZvAPhase::Live, TEXT("enter skips to An Loc"), false},
		{EKeys::P, 9, EZvAPhase::Live, TEXT("P pauses over An Loc"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves An Loc"), false},
		{EKeys::Hyphen, -1, EZvAPhase::Title, TEXT("- picks the Pacora bridge and its Spectre"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for Panama"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("Panama loads during the flight"), false},
		{EKeys::Enter, 10, EZvAPhase::Live, TEXT("enter skips to the bridge"), false},
		{EKeys::P, 10, EZvAPhase::Live, TEXT("P pauses over the bridge"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves Panama"), false},
		{EKeys::Equals, -1, EZvAPhase::Title, TEXT("= picks London"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for London"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("London loads during the flight"), false},
		{EKeys::Enter, 11, EZvAPhase::Live, TEXT("enter skips to Tower Bridge"), false},
		{EKeys::P, 11, EZvAPhase::Live, TEXT("P pauses over Tower Bridge"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves London"), false},
		{EKeys::LeftBracket, -1, EZvAPhase::Title, TEXT("[ picks Moscow"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for Moscow"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("Moscow loads during the flight"), false},
		{EKeys::Enter, 12, EZvAPhase::Live, TEXT("enter skips to Red Square"), false},
		{EKeys::P, 12, EZvAPhase::Live, TEXT("P pauses over Red Square"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves Moscow"), false},
		{EKeys::RightBracket, -1, EZvAPhase::Title, TEXT("] picks Maple Falls"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for Maple Falls"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("Maple Falls loads during the flight"), false},
		{EKeys::Enter, 13, EZvAPhase::Live, TEXT("enter skips to the school bus"), false},
		{EKeys::P, 13, EZvAPhase::Live, TEXT("P pauses over Maple Falls"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves Maple Falls"), false},
		{EKeys::Semicolon, -1, EZvAPhase::Title, TEXT("; picks Washington"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for Washington"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("Washington loads during the flight"), false},
		{EKeys::Enter, 14, EZvAPhase::Live, TEXT("enter skips to Washington"), false},
		{EKeys::P, 14, EZvAPhase::Live, TEXT("P pauses over Washington"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves Washington"), false},
		{EKeys::Apostrophe, -1, EZvAPhase::Title, TEXT("' picks New York"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for New York"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("New York loads during the flight"), false},
		{EKeys::Enter, 15, EZvAPhase::Live, TEXT("enter skips to New York"), false},
		{EKeys::P, 15, EZvAPhase::Live, TEXT("P pauses over New York"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves New York"), false},
		{EKeys::Comma, -1, EZvAPhase::Title, TEXT(", picks Giza"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for Giza"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("Giza loads during the flight"), false},
		{EKeys::Enter, 16, EZvAPhase::Live, TEXT("enter skips to Giza"), false},
		{EKeys::P, 16, EZvAPhase::Live, TEXT("P pauses over Giza"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves Giza"), false},
		{EKeys::Period, -1, EZvAPhase::Title, TEXT(". picks the Great Wall"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for the Great Wall"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("the Great Wall loads during the flight"), false},
		{EKeys::Enter, 17, EZvAPhase::Live, TEXT("enter skips to the Great Wall"), false},
		{EKeys::P, 17, EZvAPhase::Live, TEXT("P pauses over the Great Wall"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves the Great Wall"), false},
		{EKeys::Slash, -1, EZvAPhase::Title, TEXT("/ picks Tibet"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for Tibet"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("Tibet loads during the flight"), false},
		{EKeys::Enter, 18, EZvAPhase::Live, TEXT("enter skips to Tibet"), false},
		{EKeys::P, 18, EZvAPhase::Live, TEXT("P pauses over Tibet"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves Tibet"), false},
		{EKeys::Backslash, -1, EZvAPhase::Title, TEXT("\\ picks Sydney"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for Sydney"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("Sydney loads during the flight"), false},
		{EKeys::Enter, 19, EZvAPhase::Live, TEXT("enter skips to Sydney"), false},
		{EKeys::P, 19, EZvAPhase::Live, TEXT("P pauses over Sydney"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves Sydney"), false},
		{EKeys::Tilde, -1, EZvAPhase::Title, TEXT("` picks Seattle"), false},
		{EKeys::SpaceBar, -1, EZvAPhase::Title, TEXT("space climbs away for Seattle"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("Seattle loads during the flight"), false},
		{EKeys::Enter, 20, EZvAPhase::Live, TEXT("enter skips to Seattle"), false},
		{EKeys::P, 20, EZvAPhase::Live, TEXT("P pauses over Seattle"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves Seattle"), false},
		{EKeys::B, -1, EZvAPhase::Title, TEXT("B opens the scene builder"), false, 0},
		{EKeys::Right, -1, EZvAPhase::Title, TEXT("right moves the scene to Maple Falls"), false, 0},
		{EKeys::Up, -1, EZvAPhase::Title, TEXT("up goes round to the last line"), false, 18},
		{EKeys::Enter, -1, EZvAPhase::Title, TEXT("enter there takes off"), false},
		{EKeys::LeftMouseButton, -1, EZvAPhase::Title, TEXT("Maple Falls loads for the scene"), false},
		{EKeys::Enter, 21, EZvAPhase::Live, TEXT("enter skips to the scene"), false},
		{EKeys::P, 21, EZvAPhase::Live, TEXT("P pauses the scene"), false},
		{EKeys::BackSpace, -1, EZvAPhase::Title, TEXT("backspace leaves the scene"), false},
		{EKeys::One, -1, EZvAPhase::Title, TEXT("1 picks training"), false},
		{EKeys::Enter, -1, EZvAPhase::Title, TEXT("enter starts the flight to the range"), false},
		{EKeys::SpaceBar, 0, EZvAPhase::Intro, TEXT("space skips to training"), false},
	};
	static int32 Step = 0, Wait = 0;
	static bool bDown = false;
	if (Step >= (int32)UE_ARRAY_COUNT(Steps)) return;
	const FStep& K = Steps[Step];
	if (++Wait == 60) { InputKey(FInputKeyEventArgs::CreateSimulated(K.Key, IE_Pressed, 1.f)); bDown = true; }
	if (Wait == 62 || (bDown && Wait < 5)) { InputKey(FInputKeyEventArgs::CreateSimulated(K.Key, IE_Released, 0.f)); bDown = false; }
	if (Wait < 90) return;
	Wait = 0;
	const AZvAMission* Ms = G->Mission;
	int32 Broken = 0;
	for (const auto& B : G->WorldGen->Buildings) Broken += B.Blocks.Num() - B.Alive;
	static const TArray<int32> Flying = {17, 18, 19, 20, 26, 33, 34, 40, 41, 47, 48, 53, 54, 59, 60, 65, 66, 71, 72, 77, 78, 83, 84, 89, 90, 95, 96, 101, 102, 107, 108, 113, 114, 119, 120, 127, 128, 133}; // steps that end in the opening flight
	const bool bOk = Ms->Phase == K.Phase && Flying.Contains(Step) == (G->Flight != nullptr) && (Step != 34 || ZvAPlace() == EZvAPlace::Pass) && (Step != 41 || ZvAPlace() == EZvAPlace::Delta) && (Step != 48 || ZvAPlace() == EZvAPlace::Island) && (Step != 54 || ZvAPlace() == EZvAPlace::AnLoc) && (Step != 60 || ZvAPlace() == EZvAPlace::Panama) && (Step != 66 || ZvAPlace() == EZvAPlace::London) && (Step != 78 || ZvAPlace() == EZvAPlace::Suburb) && (Step != 72 || ZvAPlace() == EZvAPlace::Moscow) && (K.Mission != 9 || G->Gunship->Load.Contains(EZvAWeapon::Gun105)) && AZvAMission::PlaneOf(Ms->Phase == EZvAPhase::Title ? Ms->Choice : Ms->Index) == G->Gunship->Era && (K.Mission != 8 || G->Gunship->Load[0] == EZvAWeapon::Gun20) && (K.Mission != 7 || G->Gunship->Sensor == EZvASensor::Day) && (K.Mission < 0 || Ms->Index == K.Mission) && (Page.bOpen ? Page.Line : -1) == K.Option && (FZvAFun::Now().bOn == (FZvAFun::Get().bOn && Ms->Phase == EZvAPhase::Live && Ms->Index > 0)) && (Step < 11 || FZvAFun::Get().bOn) && (K.Mission != 1 || G->Gunship->Load[0] == EZvAWeapon::Gun30) && (K.Mission != 0 || (G->Gunship->Load[0] == EZvAWeapon::Gun25 && !G->Gunship->bGhost)) && (Step != 8 + 1 || (!IsPaused() && Ms->Choice == 1 && FZvAOptions::Get().Aim > 1.05f && FZvAOptions::Get().Fire == EKeys::G));
	UE_LOG(LogZvA, Display, TEXT("ZVA_MENU %s: %s (mission %d, line %d, phase %d, paused %d, broken blocks %d, %s)"), bOk ? TEXT("ok") : TEXT("WRONG"), K.What, Ms->Index, Ms->Choice, (int32)Ms->Phase, IsPaused(), Broken, G->Gunship->bGhost ? TEXT("Ghostrider") : TEXT("Spooky"));
	++Step;
	if (K.bLose) { G->WorldGen->Undermine(G->WorldGen->Clinic, FVector::XAxisVector); G->Mission->Sites[0].Hp = 0; }
	if (Step == UE_ARRAY_COUNT(Steps)) FPlatformMisc::RequestExit(false);
}

AZvAGameMode::AZvAGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PlayerControllerClass = AZvAPlayerController::StaticClass();
	HUDClass = AZvAHUD::StaticClass();
	DefaultPawnClass = nullptr;
	bStartPlayersAsSpectators = true;
}

AZvAGameMode* AZvAGameMode::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	return W ? W->GetAuthGameMode<AZvAGameMode>() : nullptr;
}

void AZvAGameMode::Sound(const TCHAR* Name, float Volume, float Pitch, float Delay)
{
	if (Audio) Audio->Play(Name, Volume, Pitch, Delay);
}

void AZvAGameMode::InitGame(const FString& Map, const FString& Options, FString& Error)
{
	Super::InitGame(Map, Options, Error);
	const TCHAR* Cmd = FCommandLine::Get();
	if (UGameplayStatics::HasOption(Options, TEXT("Mission")))
	{
		StartMission = UGameplayStatics::GetIntOption(Options, TEXT("Mission"), -1);
		StartPhase = UGameplayStatics::GetIntOption(Options, TEXT("Phase"), 0);
		bStartFly = UGameplayStatics::GetIntOption(Options, TEXT("Fly"), 0) > 0;
	}
	else
	{
		FParse::Value(Cmd, TEXT("ZvAPhase="), StartPhase);
		if (StartPhase > 0) StartMission = 0;
		FParse::Value(Cmd, TEXT("ZvAMission="), StartMission);
	}
}

void AZvAGameMode::StartFlight(int32 InMission, bool bFromSpace)
{
	if (Flight) return;
	Flight = GetWorld()->SpawnActor<AZvAFlight>();
	Flight->Begin(InMission, bFromSpace);
}

void AZvAGameMode::Restart(int32 InMission, int32 Phase, bool bFly)
{
	if (Leaving) return;
	NextOptions = FString::Printf(TEXT("Mission=%d?Phase=%d?Fly=%d"), InMission, Phase, bFly);
	NextMission = InMission;
	Leaving = 1; // one more frame, so the loading notice is on screen while the map loads
}

// Seconds for each step of Boot. Every load corrects them, so from the second one on they fit this computer.
static float BootTook[] = {3.f, .7f, .5f, .05f, .05f, .1f, .05f, 2.5f, .05f, 1.f}, BootNow[UE_ARRAY_COUNT(BootTook)];

int32 AZvAGameMode::Loaded() const
{
	if (bReady) return 100;
	float Done = 0, All = 0;
	for (int32 i = 0; i < UE_ARRAY_COUNT(BootTook); ++i) { All += BootTook[i]; if (i < BootStep) Done += BootTook[i]; }
	if (BootStep == 0 && Audio) Done += BootTook[0] * Audio->Read();
	return FMath::Clamp(FMath::RoundToInt32(100 * Done / All), 0, 99);
}

FString AZvAGameMode::Going() const
{
	const int32 I = bReady ? NextMission : StartMission;
	return I < 0 ? FString(TEXT("Zombies vs AC130")) : FString(ZvAMissionDef(I).Name);
}

/** One step per frame, with the loading screen drawn in between. */
void AZvAGameMode::Boot(APlayerController* PC)
{
	if (BootStep < 0) { BootStep = 0; BootAt = FPlatformTime::Seconds(); return; }
	if (StepAt <= 0) StepAt = FPlatformTime::Seconds();
	UWorld* W = GetWorld();
	auto Crew = [&] { return TArray<AActor*>{WorldGen, Fx, Units, Rides, Works, Street, Combat, Gunship, Mission}; };
	switch (BootStep)
	{
	case 0:
	{
		if (!Audio) Audio = NewObject<UZvAAudio>(this);
		if (!Audio->Init(W)) return;
		int32 Seed = 0;
		if (FParse::Value(FCommandLine::Get(), TEXT("ZvASeed="), Seed)) { FMath::RandInit(Seed); FMath::SRandInit(Seed); } // -benchmark runs are otherwise all alike
		int32 Place = (int32)ZvAMissionDef(FMath::Max(StartMission, 0)).Land;
		FParse::Value(FCommandLine::Get(), TEXT("ZvAPlace="), Place); // test aid
		ZvAPlace() = (EZvAPlace)FMath::Clamp(Place, 0, (int32)EZvAPlace::Count - 1);
		WorldGen = W->SpawnActor<AZvAWorld>();
		Fx = W->SpawnActor<AZvAFx>();
		Units = W->SpawnActor<AZvAUnits>();
		Rides = W->SpawnActor<AZvARides>();
		Works = W->SpawnActor<AZvAWorks>();
		Street = W->SpawnActor<AZvAStreet>();
		Combat = W->SpawnActor<AZvACombat>();
		Gunship = W->SpawnActor<AZvAGunship>();
		Mission = W->SpawnActor<AZvAMission>();
		for (AActor* A : Crew()) A->SetActorTickEnabled(false); // nothing may run until all of it is there
		break;
	}
	case 1: case 2: case 3: case 4: case 5: WorldGen->Generate(BootStep - 1); break;
	case 6:
		if (StartMission < 0 || bStartFly) AZvAFlight::Warm(W);
		Fx->Setup();
		break;
	case 7: Units->Setup(); break;
	case 8:
		Rides->Setup();
		Works->Setup();
		Street->Setup();
		break;
	default:
		Gunship->Setup();
		PC->Possess(Gunship);
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
		for (AActor* A : Crew()) A->SetActorTickEnabled(true);
		bReady = true;
		Begin();
	}
	BootNow[BootStep++] = FMath::Max(.01f, (float)(FPlatformTime::Seconds() - StepAt));
	StepAt = 0;
	if (!bReady) return;
	// Only now, or the percentage would jump halfway. The sounds are kept, so no later load waits for them.
	FMemory::Memcpy(BootTook, BootNow, sizeof(BootTook));
	BootTook[0] = .05f;
	FString Each;
	for (const float S : BootNow) Each += FString::Printf(TEXT(" %.2f"), S);
	UE_LOG(LogZvA, Display, TEXT("ZVA_BOOT mission %d ready in %.2f s, steps%s"), StartMission, FPlatformTime::Seconds() - BootAt, *Each);
}

void AZvAGameMode::Begin()
{
	const TCHAR* Cmd = FCommandLine::Get();
	FParse::Value(Cmd, TEXT("ZvAShots="), ShotEvery);
	FParse::Value(Cmd, TEXT("ZvAQuitAt="), QuitAt);
	bCinematic = FParse::Param(Cmd, TEXT("ZvAOutside"));
	bDemo = FParse::Param(Cmd, TEXT("ZvADemo"));
	ShotIn = ShotEvery;
	Mission->Setup(bStartFly ? -1 : StartMission, StartPhase, FParse::Param(Cmd, TEXT("ZvABot")));
	if (bStartFly) { Mission->Choice = StartMission; StartFlight(StartMission, true); }
}

void AZvAGameMode::TestHooks(float Dt)
{
	Clock += Dt;
	// -ZvASlow: what our own code spent in each frame that ran long.
	if (FZvATimer::Keeps())
	{
		static double Was = FPlatformTime::Seconds();
		const double Now = FPlatformTime::Seconds(), Ms = (Now - Was) * 1000;
		Was = Now;
		if (Ms > 28 && Clock > 1)
		{
			FString Line;
			for (const auto& T : FZvATimer::Lately()) if (T.Value.Sum > .5) Line += FString::Printf(TEXT(" | %s %.1f x%d"), *T.Key, T.Value.Sum, T.Value.N);
			UE_LOG(LogZvA, Display, TEXT("ZVA_SLOW at %.1f frame %.1f ms, game %.1f draw %.1f gpu %.1f%s"), Clock, Ms, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), *Line);
		}
		FZvATimer::Lately().Reset();
	}
	// -ZvAFly=N: picks mission N in the menu and watches the whole opening flight.
	static int32 Fly = [] { int32 N = -1; FParse::Value(FCommandLine::Get(), TEXT("ZvAFly="), N); return N; }();
	if (Fly >= 0 && Clock > 2) { Mission->Choice = FMath::Min(Fly, AZvAMission::NumMissions - 1); WorldGen->SetLook(ZvAMissionDef(Fly).Look); Weather.Load(Fly); Fly = -1; StartFlight(Mission->Choice, false); }
	if (bDemo && Clock > 2) Demo(Dt);
	const double Ms = FApp::GetDeltaTime() * 1000;
	static double GameMs = 0, DrawMs = 0, GpuMs = 0;
	if (Clock > 3) { GameMs += FPlatformTime::ToMilliseconds(GGameThreadTime); DrawMs += FPlatformTime::ToMilliseconds(GRenderThreadTime); GpuMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); ++Frames; SumMs += Ms; WorstMs = FMath::Max(WorstMs, Ms); SlowFrames += Ms > 40; }
	// Presses real keys through the player's input, one every half second, and reports what the gunner's station did.
	static const bool bKeys = FParse::Param(FCommandLine::Get(), TEXT("ZvAKeys"));
	if (bKeys && Clock > 3)
	{
		static const FKey Seq[] = {EKeys::Two, EKeys::Three, EKeys::Three, EKeys::Three, EKeys::Three, EKeys::One, EKeys::One, EKeys::F, EKeys::Four, EKeys::Four, EKeys::Six, EKeys::Six, EKeys::One, EKeys::MouseScrollUp, EKeys::MouseScrollUp, EKeys::MouseScrollUp, EKeys::MouseScrollUp, EKeys::MouseScrollUp, EKeys::MouseScrollDown, EKeys::MouseScrollDown, EKeys::MouseScrollDown, EKeys::MouseScrollDown, EKeys::MouseScrollDown, EKeys::MouseScrollDown};
		static int32 Step = -1;
		static double Next = 0;
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (Clock > Next && Step < (int32)UE_ARRAY_COUNT(Seq))
		{
			if (Step >= 0)
			{
				const int32 W = (int32)Gunship->Weapon;
				UE_LOG(LogZvA, Display, TEXT("ZVA_KEY %s -> %s, shell %s, zoom %.1fx, fov %.1f"), *Seq[Step].ToString(), ZvASpec(Gunship->Weapon).Short, ZvAAmmo(Gunship->Weapon, Gunship->AmmoType[W]).Short, Gunship->Magnification(), Gunship->CurrentFov());
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(Seq[Step], IE_Released, 0.f));
			}
			if (++Step < (int32)UE_ARRAY_COUNT(Seq)) PC->InputKey(FInputKeyEventArgs::CreateSimulated(Seq[Step], IE_Pressed, 1.f));
			Next = Clock + .5;
		}
	}
	// -ZvAOptionsPage=N: opens the options at line N, for pictures.
	static int32 PageLine = [] { int32 L = -1; FParse::Value(FCommandLine::Get(), TEXT("ZvAOptionsPage="), L); return L; }();
	if (AZvAPlayerController* PC = PageLine >= 0 && Clock > 3 ? Cast<AZvAPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr) { PC->Page.Open(FParse::Param(FCommandLine::Get(), TEXT("ZvAFunPage")), FParse::Param(FCommandLine::Get(), TEXT("ZvAHangarPage")), FParse::Param(FCommandLine::Get(), TEXT("ZvAScenePage"))); PC->Page.Line = PageLine; PageLine = -1; }
	// -ZvALook=1 white hot, 2 black hot, 3 both by turns: holds the thermal view for pictures.
	static const int32 Look = [] { int32 L = 0; FParse::Value(FCommandLine::Get(), TEXT("ZvALook="), L); return L; }();
	if (Look && (int32)Mission->Phase > 0)
	{
		const EZvASensor Want = (Look == 3 ? FMath::FloorToInt32(Clock / 2) % 2 == 0 : Look == 1) ? EZvASensor::WhiteHot : EZvASensor::BlackHot;
		if (Gunship->Sensor != Want) Gunship->SetSensor(Want);
	}
	// -ZvATalk: brings about the moments that the rarer crew lines are for.
	static const bool bTalk = FParse::Param(FCommandLine::Get(), TEXT("ZvATalk"));
	if (bTalk && Mission->Sites.Num())
	{
		static int32 Done = 0;
		auto When = [&](int32 I, float X) { if (Done != I || Clock < X) return false; ++Done; return true; };
		auto Shoot = [&](EZvAWeapon W, int32 Left, const FVector& P) { Gunship->Select(W); Gunship->AimAt(P); Gunship->Ammo[(int32)W] = Left; Gunship->Cooldown[(int32)W] = 0; Gunship->TryFire(); };
		const FVector Away = Mission->Sites[0].P + FVector(110, 60, 0) * M;
		if (When(0, 32)) Gunship->SetSensor(EZvASensor::WhiteHot);
		if (When(1, 49)) Shoot(EZvAWeapon::Gun105, 50, Mission->Sites[0].P + FVector(19, 0, 0) * M);
		if (When(2, 60)) Gunship->Ammo[(int32)Gunship->Load[0]] = 20;
		if (When(3, 72)) Gunship->Ammo[(int32)Gunship->Load[0]] = 0;
		for (int32 i = 2; i < Gunship->Load.Num(); ++i) if (When(2 + i, 60 + i * 11)) Shoot(Gunship->Load[i], 1, Away);
	}
	// -ZvAArms: fires every weapon aboard at its own standing crowd on the open range and counts who is left.
	static const bool bArms = FParse::Param(FCommandLine::Get(), TEXT("ZvAArms"));
	if (bArms && Clock > 3)
	{
		constexpr double Len = 11;
		const int32 N = (int32)((Clock - 3) / Len), Kinds = Gunship->Load.Num();
		const double T = (Clock - 3) - N * Len;
		static int32 On = -1, Stage = 0;
		if (N >= Kinds * 2) QuitAt = .01f;
		else
		{
			const EZvAWeapon W = Gunship->Load[N / 2];
			const FVector At = FVector(AZvAWorld::RangeX + (N % 3 - 1) * 60 * M, (N / 3 - 2) * 55 * M, 0);
			if (On != N) { On = N; Stage = 0; Gunship->SetOrbit(At, true); for (int32 i = 0; i < 16; ++i) Units->Spawn(EZvAUnit::Zombie, WorldGen->FindOpen(At, 0, 9 * M), 100 + N, true); Gunship->Select(W); Gunship->AmmoType[(int32)W] = N % 2; }
			if (T > 1.5 && Stage == 0) { Gunship->AimAt(At); if (Gunship->TryFire()) Stage = 1; }
			if (Stage == 1 && ZvASpec(W).Punch == EZvAPunch::Small && T < 5) Gunship->TryFire();
			if (T > Len - .5 && Stage < 2) { UE_LOG(LogZvA, Display, TEXT("ZVA_ARMS %s %s: %d of 16 down, %d fired"), ZvASpec(W).Name, ZvAAmmo(W, N % 2).Short, 16 - Units->CountGroup(100 + N), Combat->Fired[(int32)W]); Stage = 2; }
		}
	}
	// -ZvACrowd: walks a mixed crowd past a camera on the ground and lists who is in it.
	static const bool bCrowd = FParse::Param(FCommandLine::Get(), TEXT("ZvACrowd")), bBuilds = FParse::Param(FCommandLine::Get(), TEXT("ZvABuilds"));
	if (bCrowd && Clock > 3)
	{
		static ACameraActor* Cam = nullptr;
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const FVector At(AZvAWorld::RangeX, 0, 0);
		if (!Cam)
		{
			// -ZvABuilds: five standing side by side instead, thin to fat, all the same model, from the front and the side.
			static const float Builds[] = {.62f, .78f, 1.f, 1.4f, 1.8f};
			if (bBuilds) for (int32 i = 0; i < 10;)
			{
				const float B = Builds[i % 5];
				Units->Spawn(EZvAUnit::Zombie, At + FVector(i / 5 * 3, (i % 5 - 2) * 1.9 + i / 5 * .95, 0) * M, 100, true);
				AZvAUnits::FUnit& U = Units->Units.Last();
				if (U.Gone || !U.Skel) { if (!U.Skel) break; U.Skel->DestroyComponent(); Units->Units.Pop(); continue; }
				++i;
				U.Yaw = i > 5 ? 90 : 180;
				U.Skel->SetWorldScale3D(FVector(1.3));
				U.Skel->SetSkeletalMeshAsset(Units->Units[0].Skel->GetSkeletalMeshAsset()); CastChecked<UZvABody>(U.Skel)->SetGirth(B);
				U.AnimState = -1;
			}
			else for (int32 i = 0; i < 33; ++i) Units->Spawn(i % 11 == 9 ? EZvAUnit::Runner : i % 11 == 10 ? EZvAUnit::Brute : EZvAUnit::Zombie, At + FVector(i / 11 * 4.5, (i % 11 - 5) * 2.6, 0) * M, 100, false, 1);
			for (const AZvAUnits::FUnit& U : Units->Units) UE_LOG(LogZvA, Display, TEXT("ZVA_CROWD type=%d height=%.2f girth=%.2f speed=%.0f hp=%.0f crawl=%d gone=%x clip=%d"), (int32)U.Type, U.Scale / 1.3f, U.Girth, U.Speed, U.Hp, U.bCrawl, U.Gone, U.Gait);
			Cam = GetWorld()->SpawnActor<ACameraActor>();
			Cam->GetCameraComponent()->SetConstraintAspectRatio(false);
			Cam->GetCameraComponent()->SetFieldOfView(62);
			if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
			PC->SetViewTarget(Cam);
		}
		static bool bHit = false;
		if (bBuilds && !bHit && Clock > 6) { bHit = true; Units->ShockPass(At + FVector(-2, 0, 0) * M, 0, 9 * M, EZvAWeapon::Gun40); } // and then how each build falls
		if (!bHit)
		{
			FVector Mid = FVector::ZeroVector, Go = FVector::ZeroVector;
			for (const AZvAUnits::FUnit& U : Units->Units) { Mid += U.P / Units->Units.Num(); Go += U.V; }
			const FVector Ahead = Go.IsNearlyZero() ? FVector(-1, 0, 0) : Go.GetSafeNormal2D(), Eye = Mid + (Ahead + FVector(0, 0, bBuilds ? .3 : .42)) * (bBuilds ? 9 : 17) * M;
			Cam->SetActorLocationAndRotation(Eye, (Mid + FVector(0, 0, 90) - Eye).Rotation());
		}
	}
	static const bool bRuin = FParse::Param(FCommandLine::Get(), TEXT("ZvARuin"));
	static const bool bBodies = FParse::Param(FCommandLine::Get(), TEXT("ZvABodies"));
	if (bBodies) Bodies();
	static const bool bWrecks = FParse::Param(FCommandLine::Get(), TEXT("ZvAWrecks"));
	static const bool bTour = FParse::Param(FCommandLine::Get(), TEXT("ZvATour"));
	if (bTour && Clock > 4) Tour();
	if (bRuin && Clock > 3) Ruin();
	if (bWrecks && Clock > 3) Wrecks();
	if (bCinematic && !Gunship->bExternal) Gunship->SetExternal(true);
	if (ShotEvery > 0 && (ShotIn -= Dt) <= 0)
	{
		ShotIn = ShotEvery;
		FString ShotDir = FPaths::ProjectSavedDir() / TEXT("ZvAShots"); // -ZvAShotDir= keeps runs side by side apart
		if (FString Own; FParse::Value(FCommandLine::Get(), TEXT("ZvAShotDir="), Own)) ShotDir = FPaths::ProjectDir() / Own;
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(ShotDir / FString::Printf(TEXT("m%dp%d_%03d.png"), Flight ? 90 + (int32)Flight->Stage : Mission->Index, (int32)Mission->Phase, Shot++)), true, false);
	}
	const bool bOver = Mission->Phase >= EZvAPhase::Debrief && Mission->PhaseTime > 6;
	if (QuitAt > 0 && (Clock > QuitAt || bOver))
	{
		UE_LOG(LogZvA, Display, TEXT("ZVA_PERF frames=%d avg=%.1fms worst=%.1fms over40ms=%d | shells=%d/%d/%d blasts=%d ragdolls=%d particles=%d phase=%d | opened=%d pieces=%d knocks=%d punched=%d bounced=%d craters=%d deepest=%.1fm tiles=%d plants=%d | crushed=%d severed=%d crawlers=%d burst=%d burnt=%d | falls=%d toppled=%d overload=%d collateral=%d fires=%d smolders=%d"), Frames, SumMs / FMath::Max(Frames, 1), WorstMs, SlowFrames,
			Combat->Fired[0], Combat->Fired[1], Combat->Fired[2], Combat->Detonations, Units->LiveRagdolls(), Fx->LiveParticles(), (int32)Mission->Phase,
			WorldGen->BlocksOpened, WorldGen->PiecesBroken, WorldGen->DebrisHits, WorldGen->Punched, WorldGen->Bounced, WorldGen->Terrain->CratersDug, WorldGen->Terrain->DeepestDig() / 100, WorldGen->Terrain->TilesBroken, WorldGen->Terrain->PlantsBroken,
			Units->Crushed, Units->Severed, Units->Crawlers, Units->Burst, Units->Burnt, WorldGen->Collapses, WorldGen->Toppled, WorldGen->Overloads, WorldGen->Collateral, Fx->LiveFires(), Fx->LiveSmolders());
		{ const FIntPoint N = WorldGen->CountFloating(); UE_LOG(LogZvA, Display, TEXT("ZVA_CARS standing=%d lost parts=%d thrown=%d rammed=%d blown up=%d | floating: pieces=%d rubble=%d, dropped=%d slipped=%d | debris: hit reports=%d handed over=%d caught=%d crossed walls=%d"), Rides->Hulks.Num(), Rides->PartsLost, Rides->Thrown, Rides->Rammed, Rides->BlownUp, N.X, N.Y, WorldGen->Hung, WorldGen->Slipped, WorldGen->HitReports, WorldGen->Demoted, WorldGen->Caught, WorldGen->Tunnelled); }
		{ FString Fd; for (EZvAWeapon E : Gunship->Load) Fd += FString::Printf(TEXT(" %s=%d/%d"), ZvASpec(E).Short, Combat->Fired[(int32)E], Units->Kills[(int32)E]); UE_LOG(LogZvA, Display, TEXT("ZVA_LOAD %s fired/kills%s"), Gunship->bGhost ? TEXT("Ghostrider") : TEXT("Spooky"), *Fd); }
		{ FString Q; for (const auto& P : Mission->Said) Q += FString::Printf(TEXT(" %s=%d"), *P.Key.ToString(), P.Value); UE_LOG(LogZvA, Display, TEXT("ZVA_SAID%s"), *Q); }
		UE_LOG(LogZvA, Display, TEXT("ZVA_SPLIT game=%.1fms draw=%.1fms gpu=%.1fms"), GameMs / FMath::Max(Frames, 1), DrawMs / FMath::Max(Frames, 1), GpuMs / FMath::Max(Frames, 1));
		if (Audio) { FString Heard; for (const auto& P : Audio->Plays) Heard += FString::Printf(TEXT(" %s=%d"), *P.Key.ToString(), P.Value); UE_LOG(LogZvA, Display, TEXT("ZVA_HEARD%s"), *Heard); }
		UE_LOG(LogZvA, Display, TEXT("ZVA_BODIES struck by wreckage=%d | limbs=%d bounced=%d off vehicles=%d | settled=%d on rubble=%d | solid rubble=%d"), WorldGen->BodyHits, Fx->Limbs, Fx->LimbHits, Fx->LimbCars, Units->Settled, Units->OnRubble, WorldGen->NumSolid());
		for (const auto& T : FZvATimer::All()) UE_LOG(LogZvA, Display, TEXT("ZVA_TIME %s n=%d avg=%.2f max=%.1f ms"), *T.Key, T.Value.N, T.Value.Sum / T.Value.N, T.Value.Max);
		QuitAt = 0;
		FPlatformMisc::RequestExit(false);
	}
}

void AZvAGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bReady)
	{
		if (FString Own; FParse::Param(FCommandLine::Get(), TEXT("ZvALoadShots")) && FParse::Value(FCommandLine::Get(), TEXT("ZvAShotDir="), Own)) // test aid: one picture per loading step
			FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / Own / FString::Printf(TEXT("a_load_%02d_%d.png"), BootStep + 1, Loaded())), true, false);
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) Boot(PC);
		return;
	}
	if (Leaving && ++Leaving > 3) { UGameplayStatics::OpenLevel(this, *UGameplayStatics::GetCurrentLevelName(this), true, NextOptions); return; }
	if (bSlowed)
	{
		// Real seconds: one and a half slow, then half a second back up to speed.
		const float Up = FMath::Clamp((float)(GetWorld()->GetRealTimeSeconds() - SlowFrom - 1.5) * 2, 0.f, 1.f);
		UGameplayStatics::SetGlobalTimeDilation(this, FMath::Lerp(.25f, 1.f, Up));
		bSlowed = Up < 1;
	}
	Weather.Tick(Dt, Mission->Phase == EZvAPhase::Title ? 0 : Mission->LiveTime);
	WorldGen->SetAir(FMath::Max3(Weather.Now.Fog, .16f * Weather.Now.Rain, .26f * Weather.Now.Snow));
	// Lying snow is a colour on whatever faces up. Not during the flight, or the aircraft would wear it.
	if (const float White = Flight ? 0.f : Weather.White; FMath::Abs(White - ShownWhite) > .01f || (White != ShownWhite && (White == 0 || White == 1)))
	{
		ShownWhite = White;
		static const TCHAR* const Set = TEXT("/Game/Materials/MPC_Sensor.MPC_Sensor");
		if (UMaterialParameterCollection* C = LoadObject<UMaterialParameterCollection>(nullptr, Set)) UKismetMaterialLibrary::SetScalarParameterValue(this, C, TEXT("White"), White);
	}
	WorldGen->SetStorm(FMath::Max(Weather.Now.Rain, .3f * Weather.Now.Snow), Weather.Flash());
	Weather.Mid = FVector2D(Gunship->TurnCentre());
	Weather.Ceiling = Gunship->CloudBase();
	WorldGen->ShowCloud(Weather, !Flight && Mission->Phase != EZvAPhase::Title);
	Audio->Tick(Dt);
	TestHooks(Dt);
}

void AZvAGameMode::BigHit()
{
	const double T = GetWorld()->GetRealTimeSeconds();
	if (!FZvAFun::Now().Has(&FZvAFun::bSlow) || T - SlowFrom < 8) return;
	SlowFrom = T;
	bSlowed = true;
	UE_LOG(LogZvA, Display, TEXT("ZVA_SLOWMO at %.1f s"), GetWorld()->GetTimeSeconds());
}

void AZvAGameMode::EndPlay(const EEndPlayReason::Type Why)
{
	if (Audio) Audio->Shutdown();
	Super::EndPlay(Why);
}
