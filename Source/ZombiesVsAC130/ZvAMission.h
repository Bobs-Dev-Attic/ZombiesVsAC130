#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvAWeather.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"
#include "ZvAMission.generated.h"

/** One row of the voice-line sheet. */
struct FZvALine
{
	FName Id;
	FString Speaker, Text, File; // File is the sheet Id, which the recordings are named after
	bool bRadio = true;          // recording already has the radio sound
};

enum class EZvAPhase : uint8 { Title, Intro, Slew, Gun25, Gun40, Gun105, Thermal, Transit, Live, Debrief, Failed };

enum class EZvAJob : uint8 { Training, Rescue, Bridge, Town, Convoy, Crash, Pass, Delta, Field, AnLoc, Pacora, London, Moscow, School, Capitol, Midtown, Giza, Wall, Tibet, Sydney, Seattle, Custom, Count }; // Custom: the scene the player built, always last

/** What the menu, the briefing and the results say about a mission. */
struct FZvAMissionDef
{
	const TCHAR *Name, *Place, *Brief, *Objective, *Hint, *Win, *WinSub;
	EZvALook Look;
	EZvAPlace Land = EZvAPlace::Town;
	EZvAPlane Plane = EZvAPlane::Pick; // the gunship of that year
};
const FZvAMissionDef& ZvAMissionDef(int32 Index);

/** Runs the missions and all radio traffic. */
UCLASS()
class AZvAMission : public AActor
{
	GENERATED_BODY()
public:
	/** A big shell was fired that the wind will carry well off the mark. */
	void OnDrifted() { bDrifted = true; }
	/** Lightning came down in view. */
	void OnStruck() { bStruck = true; }
	/** The aircraft starts down to the low orbit, or back up. */
	void OnOrbit(bool bDown);
	struct FMarker { FVector P; FString Label; FLinearColor Col; };

	AZvAMission();
	void Setup(int32 InMission, int32 StartPhase, bool bInBot);
	virtual void Tick(float Dt) override;
	void OnUnitDied(EZvAUnit T, int32 Group, int32 Weapon);
	void OnImpact(const FVector& P, EZvAWeapon W, float Scale = 1.f);
	void OnGuidedAway(EZvAWeapon W);
	void OnFlare();
	/** The player asked for a night camera that this aircraft does not have. */
	void OnNoSensor() { Bark(TEXT("DLT_024"), 12); }
	/** The gunship of the mission's year, or Pick when the choice is the player's. */
	static EZvAPlane PlaneOf(int32 I) { return ZvAMissionDef(I).Plane; }
	/** A shell of the player's burst here. */
	void OnBlast(const FVector& P, EZvAWeapon W);
	/** Moves the menu to a mission and shows its light, weather and aircraft. */
	void Choose(int32 I);
	/** Puts up the aircraft for the mission picked in the menu. */
	void Dress();
	void OnAllyHurt(int32 Id, bool bTank, float Was, float Now, bool bYou);
	/** Within Margin of a building that is being defended. */
	bool NearSite(const FVector& P, double Margin) const;
	void OnRideHurt(float Was, float Now, bool bYou);

	/** Reads the voice sheet. Columns are matched by header name, so order does not matter. */
	static bool ParseLines(const FString& Csv, TArray<FZvALine>& Out, FString& Error);

	static bool LoadSheets(TArray<FZvALine>& Out, FString& Error);

	int32 Index = 0;  // mission being flown
	int32 Choice = 0; // line picked in the menu
	static constexpr int32 NumMissions = (int32)EZvAJob::Count;
	FString Tops[6][NumMissions]; // best grades so far: planned, random and clear weather, then the same three in fun mode
	static int32 TopSet(bool bFun, int32 Sky) { return Sky + (bFun ? 3 : 0); }
	bool bPickGhost = false;   // aircraft picked in the menu
	void PickAircraft(bool bGhost);
	/** Middle of a mission's ground. Also sets the gunship's height for it. */
	FVector Ground(int32 Mission) const;
	/** The two lines that explain a mission during the opening flight. */
	void Brief(int32 Mission);
	bool IsBriefed() const { return Quiet(); }
	/** Leaves the menu for the mission picked there: by the opening flight if the player wants it, or at once. */
	void Depart();
	void Launch();
	TArray<TPair<FString, FString>> Results;
	/** A place that is lost when its health runs out. Building -1 is just a spot on the ground. */
	struct FSite { FString Name; FVector P; float Hp = 100; int32 Building = -1, Field = 0; double Radius = 0, Clawed = 0; bool bLost = false; };
	TArray<FSite> Sites;

	EZvAPhase Phase = EZvAPhase::Title;
	FString Objective, Progress, Hint, FailReason, Grade;
	TArray<FMarker> Markers;
	const FZvALine* Current() const { return bTalking ? &Now : nullptr; }
	float Crow = 0; // how strongly the truck finder hears an engine near the aim, 0-1
	bool bVoiced = false; // the line being said has a recording
	float PhaseTime = 0, LiveTime = 0, HoldFrac = 0;
	int32 CivTotal = 0;
	int32 MissingLines = 0;
	TMap<FName, int32> Said;
	static constexpr float LiveLength = 150.f;
	static constexpr int32 MaxCivLost = 10;
	float Accuracy() const;

private:
	TMap<FName, FZvALine> Lines;
	TArray<FName> Queue;
	FZvALine Now;
	int32* LastPick = nullptr;
	bool bTalking = false, bBot = false, bStarted = false;
	float TalkLeft = 0, Gap = 0, WarnCd = 0, BotWait = 0;
	int32 Step = 0, NextEvent = 0, ShotHits = 0;
	TArray<int32> Targets; // ids of parked trucks, or of a building
	TArray<FVector> Points;
	TMap<FName, double> LastSaid;
	FVector BotHold = FVector::ZeroVector;

	void Say(std::initializer_list<const TCHAR*> Ids);
	void Bark(const TCHAR* Id, float Cooldown);
	void TickWeather();
	bool bDrifted = false, bWindTold = false, bStruck = false;
	float BotUp = 0, BotIdle = 0;
	float Blind = 0; // seconds the aim has been behind cloud
	bool Quiet() const { return !bTalking && Queue.IsEmpty() && Chatter.IsEmpty(); }
	// Crew talk, in ZvACrewTalk.cpp
	struct FRemark { FName Id; double Until; bool bReply = false; }; // a reply goes unsaid if what it answers did
	struct FWatch { float In = 0; int32 W = 0, Kills = 0, Fallen = 0, Crawlers = 0; FVector P = FVector::ZeroVector; bool bOurs = false; };
	TArray<FRemark> Chatter;
	FWatch Watch;
	float ChatRest = 0, WasBig = 0, WasNext = 99, LookIn = 0, StillFor = 0;
	double LastMovers = -100, LastOurs = -100;
	int32 SaidLow = 0, SaidEmpty = 0, Movers = 0;
	bool bWasIr = false, bGreenAsked = false;
	bool Chat(std::initializer_list<const TCHAR*> Pick, float Cd, float Rest = 4.f);
	void Talk(std::initializer_list<const TCHAR*> Ids, float Patience);
	void TickCrewTalk(float Dt);
	void TickTalk(float Dt);
	void Go(EZvAPhase P);
	void TickLive(float Dt);
	void SpawnZombies(EZvAUnit T, int32 N, double Angle, double Spread, double R);
	void SpawnCivs(int32 N, double Angle, double R);

	// The support missions, in ZvASorties.cpp
	struct FEvent { float T; TFunction<void()> Do; };
	int32 Lift = 0, Seats = 0, Helo = 0, Called = 0;
	int32 HeldWaves = 0;
	float DoorCd = 0, HeldFor = 0;
	FVector Tracked = FVector::ZeroVector;
	TArray<int32> Roadblock[2];
	void StartSortie();
	void TickSortie(float Dt);
	void Run(TArrayView<const FEvent> Events);
	/** Zombies in a cluster at X, Y (metres), walking to the goal of a route. */
	void Wave(EZvAUnit T, int32 N, double X, double Y, double Spread, int32 Goal);
	/** Soldiers who move, call out targets and can be lost. */
	struct FSquad { FString Name; int32 Group = 0, Size = 0, Left = 0; FVector P = FVector::ZeroVector; float Clear = 0; bool bContact = false, bGone = false; };
	TArray<FSquad> Squads;
	float SquadIn = 0;
	int32 Told = 0; // how far a mission has got with its running commentary
	void AddSquad(const TCHAR* Name, const FVector& From, const FVector& Post, int32 Goal, int32 N);
	void TickSquads(float Dt);
	// Tanks, carriers, gun nests and barriers
	int32 Tank = 0, Carrier = 0, Trips = 0, Aboard = 0, WasShells = 0, WasBroken = 0, Joined = 0;
	float RampFor = 0;
	enum class ERun : uint8 { Idle, Out, Load, Home } CarrierRun = ERun::Idle;
	TArray<FVector2D> WayOut;
	void TickAllies(float Dt);
	void TickCarrier(float Dt);
	void TickFences();
	int32 WasOurs = 0, WasCaved = 0, WasBreached = 0, WasMended = 0;
	int32 Casualties() const;
	/** Radio call that is dropped if it cannot be said soon. */
	bool Call(const TCHAR* Id, float Cooldown, float Patience = 5);
	int32 AddSite(const TCHAR* Name, int32 Building, int32 Field);
	void Guard(const FVector& P, double R, int32 N);
	void TickSites(float Dt);
	void Fail(const TCHAR* Why) { if (FailReason.IsEmpty()) FailReason = Why; }
	void TickRescue(float Dt);
	void TickBridge(float Dt);
	void TickTown(float Dt);
	void TickConvoy(float Dt);
	void TickCrash(float Dt);
	void TickPass(float Dt);
	void TickDelta(float Dt);
	void TickField(float Dt);
	void TickAnLoc(float Dt);
	void TickPacora(float Dt);
	// Tower Bridge: bring everyone over, pull the rearguard back, drop the road, hold the quay until the boats are away.
	enum class ESpan : uint8 { Crossing, PullBack, Drop, Cut };
	ESpan RoadStep = ESpan::Crossing;
	float SpanAt = 0;                       // when that step began
	int32 BusesIn = 0, BusesLost = 0, Pushes = 0;
	double CutY = 0;
	UPROPERTY() TArray<TObjectPtr<class AZvABoat>> Boats;
	void TickLondon(float Dt);
	/** People and the dead cross the same frozen river. Break the ice behind the last of the people, and keep it broken. */
	void TickMoscow(float Dt);
	/** The school bus drives round and stops at four houses. Nobody gets on while it is moving. */
	void TickSchool(float Dt);
	void TickCapitol(float Dt);
	void TickMidtown(float Dt);
	// Five places built round a landmark, in ZvAFarMissions.cpp
	void StartFar();
	void TickGiza(float Dt);
	void TickWall(float Dt);
	void TickTibet(float Dt);
	void TickSydney(float Dt);
	void TickNeedle(float Dt);
	/** People who set out for goal 1 from about X, Y (metres). */
	void Bring(const TCHAR* Line, int32 N, double X, double Y, double Spread = 5);
	bool EndFar(int32 Left, int32 MaxLost, float Health, const TCHAR* Well, const TCHAR* Badly, const TCHAR* Last);
	class AZvABoat* SendBoat(bool bDead);
	void HitBoats(const FVector& P, EZvAWeapon W, float Scale);
	void BotFar(FVector& T, EZvAWeapon& W, bool& bGot, double Near);
	UPROPERTY() TObjectPtr<class AZvABoat> Silent; // the ferry that does not answer
	int32 UpTop = 0;                        // people still at the top of the Space Needle
	float CarIn = 0;
	// The player's own scene, in ZvAScene.cpp
	void Fit(int32 For, bool bMenu);
	/** What the soldiers on the ground call themselves: our own, or whoever still holds the city. */
	static const TCHAR* Locals();
	void StartCustom();
	void TickCustom(float Dt);
	TArray<FVector> Gates; // where the dead come from
	float NextWave = 0;
	int32 WaveNo = 0, LastGate = -1;
	bool bHalf = false;
	/** Helicopters that come for whoever has reached the landing circle. Most go on each. Returns how many people are still waiting. */
	int32 TickLift(int32 Most, const TCHAR* Down, const TCHAR* Off);
	void CallLift(const TCHAR* Line);
	int32 AtDoor = 0, Shut = 0;
	int32 Calls = 0, OnBus = 0, Gathered = 0;            // stops made, and people aboard when it last set off
	bool bBoarding = false;
	float CallAt = 0;
	int32 SchoolHouse[4] = {};
	FVector SchoolHome(int32 k, FVector& Side) const;
	void ComeOut(int32 k);
	void TickStreet();
	int32 WasSnapped = 0, WasFried = 0, WasOursFried = 0;
	int32 OursSunk = 0, Mended = 0;
	bool bAcross = false, bSankSome = false, bTrucksOff = false;
	/** A truck full of the dead. They climb out wherever it stops. */
	struct FHauler { int32 Id; int32 Way; double Lane; int32 Load; bool bArmour, bDone; };
	TArray<FHauler> Haulers;
	void SendTrucks(int32 N, int32 Way, int32 Armoured = 0);
	void Unload(FHauler& H, float Share);
	int32 Halted = 0, GotBy = 0, Laws = 3; // trucks stopped, trucks across, rockets left
	float LawIn = 0;
	bool bRelief = false;
	UPROPERTY() TArray<TObjectPtr<class AZvASupply>> Drops;
	float HiveNext[3] = {};                 // when each strongpoint sends its next crowd
	bool bHiveUp[3] = {};
	int32 Carried = 0, Broken = 0, Sent = 0; // supply crates: brought in, destroyed, dropped
	int32 Fetching = -1;                    // the crate the ground team is going for
	class AZvASupply* CrateNear(const FVector& P, double Within) const;
	UPROPERTY() TObjectPtr<class AZvATransport> Transport;
	TArray<int32> Engines;                  // trucks left running in the trees beside the Trail
	int32 EnginesOn = 0;
	float NextDraw = 0, Tick_ = 0;
	TArray<int32> Blocks[3];                // vehicles left across the runway
	int32 Cleared = 0;
	float Work = 0, LandIn = 0, Waited = 0, Holed = 0; // Holed: what big shells have taken off the runway, 0-100
	float RunwayLeft() const;               // 0-100
	float DarkFor = 0;
	void Wake(int32 Group);
	float RolledAt = -1; // when the trucks set off over the pass
	bool bDone = false;
	float Score = 0;
	void Finish(float Main, float Health);
	void SaveGrade();
	void TickMenu();
	void Bot(float Dt);
	bool Pressed(std::initializer_list<FKey> Keys) const;
};
