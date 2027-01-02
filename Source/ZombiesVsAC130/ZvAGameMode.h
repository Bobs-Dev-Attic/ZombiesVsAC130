#pragma once
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "ZvAOptions.h"
#include "ZvAWeather.h"
#include "ZvAGameMode.generated.h"

class AZvAWorld; class AZvAFx; class AZvAUnits; class AZvACombat; class AZvAGunship; class AZvAMission; class AZvARides; class AZvAWorks; class AZvAStreet; class UZvAAudio; class AZvAFlight;

UCLASS()
class AZvAPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	AZvAPlayerController();
	virtual void PlayerTick(float Dt) override;
	FZvAOptionsPage Page;
	bool bPageHadKeys = false; // this frame's keys went to the options page
private:
	void MenuTest();
};

/** Builds everything at start-up and holds the parts together. */
UCLASS()
class AZvAGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AZvAGameMode();
	static AZvAGameMode* Get(const UObject* Ctx);
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;
	void Sound(const TCHAR* Name, float Volume = 1.f, float Pitch = 1.f, float Delay = 0.f);

	UPROPERTY() TObjectPtr<AZvAWorld> WorldGen;
	UPROPERTY() TObjectPtr<AZvAFx> Fx;
	UPROPERTY() TObjectPtr<AZvAUnits> Units;
	UPROPERTY() TObjectPtr<AZvACombat> Combat;
	UPROPERTY() TObjectPtr<AZvAGunship> Gunship;
	UPROPERTY() TObjectPtr<AZvARides> Rides;
	UPROPERTY() TObjectPtr<AZvAWorks> Works;
	UPROPERTY() TObjectPtr<AZvAStreet> Street;
	UPROPERTY() TObjectPtr<AZvAMission> Mission;
	UPROPERTY() TObjectPtr<UZvAAudio> Audio;
	UPROPERTY() TObjectPtr<AZvAFlight> Flight; // only while the opening flight plays
	float ShownWhite = -1;
	FZvAWeather Weather;
	bool bReady = false;
	/** How much of the loading is done, 0 to 100, going by how long each step took last time. */
	int32 Loaded() const;
	/** The name of what is being loaded. */
	FString Going() const;
	/** One big shell took out a crowd. Slows time for a moment when fun mode asks for it. */
	void BigHit();
	bool IsLeaving() const { return Leaving > 0; }
	/** Rebuilds the world from scratch, then starts a mission in it (or shows the menu for -1). */
	void Restart(int32 InMission, int32 Phase = 0, bool bFly = false); // bFly: starts with the opening flight, from space
	void StartFlight(int32 InMission, bool bFromSpace);
	virtual void InitGame(const FString& Map, const FString& Options, FString& Error) override;
private:
	int32 StartMission = -1, StartPhase = 0, Leaving = 0;
	bool bStartFly = false;
	int32 BootStep = -1; // one frame with nothing but the loading screen comes first
	double BootAt = 0, StepAt = 0;
	FString NextOptions;
	int32 NextMission = -1;
	double SlowFrom = -100; // real time the last slow motion began
	bool bSlowed = false;
	void Begin();
	void Boot(APlayerController* PC);
	void TestHooks(float Dt);
	float ShotEvery = 0, ShotIn = 0, QuitAt = 0, Clock = 0;
	double WorstMs = 0, SumMs = 0;
	int32 Frames = 0, Shot = 0, SlowFrames = 0;
	bool bCinematic = false;
	void Demo(float Dt);
	void Ruin();
	void Tour(); // in ZvAPlaces.cpp
	void Wrecks();
	void Bodies();
	UPROPERTY() TObjectPtr<class ACameraActor> DemoCam;
	bool bDemo = false;
	float DemoTime = 0;
	int32 DemoB = -1, DemoN = -1;
	FVector DemoP = FVector::ZeroVector;
	FIntVector4 DemoCount = FIntVector4(0, 0, 0, 0);
};
