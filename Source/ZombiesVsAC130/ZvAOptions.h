#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** What the player can set for themselves. Kept in the user's own settings file, so it outlives updates of the game. */
struct FZvAOptions
{
	float Aim = 1, ZoomAim = 1, Shake = 1, Effects = 1, Voices = 1, Engine = 1;
	bool bInvert = false;
	bool bSoftFlash = false; // gentler lightning
	bool bFlight = true; // the opening flight from the menu to the mission
	int32 Subs = 1; // 0 off, 1 normal, 2 large
	int32 Weather = 0; // 0 as planned for the mission, 1 random, 2 clear
	int32 View = 0; // view a mission starts in: 0 the mission's own, 1 day, 2 white hot, 3 black hot
	FKey Fire = EKeys::LeftMouseButton, Zoom = EKeys::RightMouseButton, Shell = EKeys::F, Sensor = EKeys::T, Outside = EKeys::V, Lower = EKeys::C;

	static FZvAOptions& Get();
	/** Test runs use the built-in settings and save nothing, so results do not depend on who played last. */
	static bool IsTest();
	void Load(const FString& File);
	bool Save(const FString& File) const;
	void Save() const;
	/** Gives a key to one of the six actions. If another has it, the two swap. */
	void Bind(FKey FZvAOptions::* Action, const FKey& K);
	static bool CanBind(const FKey& K);
	/** The key as the screen texts write it: LEFT MOUSE, F. */
	static FString Label(const FKey& K);
};

/** Fun mode: rules the player may bend. Scores made with it are kept apart from the real ones. */
struct FZvAFun
{
	bool bOn = false;
	bool bAmmo = true, bCool = true, bHorde = false, bLowG = false, bSlow = false, bFlimsy = false;
	int32 Rate = 1, Blast = 1, Size = 0, Pace = 0;

	/** What the player has picked. */
	static FZvAFun& Get();
	/** What this mission is being flown with. All ordinary unless fun mode is on. */
	static const FZvAFun& Now();
	/** Fixes the rules for the mission that is starting. Training is always flown straight. */
	static void Begin(class UWorld* W, bool bMission);
	void Load(const FString& File);
	bool Save(const FString& File) const;
	void Save() const;
	float FireRate() const { return bOn ? 1.f + Rate : 1.f; }            // 1, 2 or 3 times
	float BlastSize() const { return bOn ? 1.f + Blast * .75f : 1.f; }   // 1, 1.75 or 2.5 times
	float Speed() const { return bOn ? 1.f + Pace * .5f : 1.f; }         // 1, 1.5 or 2 times
	float Gravity() const { return bOn && bLowG ? .25f : 1.f; }
	bool Has(bool FZvAFun::* Rule) const { return bOn && this->*Rule; }
	/** How tall the next zombie is, against an ordinary one. Roll is 0 to 1. */
	float Height(float Roll) const;
};

/** The options page: a list of lines, worked with the arrow keys from the main menu or while paused. */
class FZvAOptionsPage
{
public:
	struct FRow
	{
		FString Group, Name, Value, Help;
		TFunction<void(int32)> Nudge; // -1 or 1
		FKey FZvAOptions::* Key = nullptr;
		TFunction<void()> Do;
	};
	bool bOpen = false, bListening = false, bFun = false, bHangar = false, bScene = false; // bFun, bHangar, bScene: those pages instead of the options
	int32 Line = 0;
	/** Handles this frame's keys. True when the page had them, so nothing else should. */
	bool Tick(class APlayerController* PC);
	void Open(bool bInFun = false, bool bInHangar = false, bool bInScene = false) { bOpen = true; bScene = bInScene; bFun = bInFun; bHangar = bInHangar; bListening = false; Line = 0; }
	TArray<FRow> Rows() const;
private:
	TArray<FRow> FunRows() const;
	TArray<FRow> HangarRows() const; // in ZvAHangar.cpp
	TArray<FRow> SceneRows() const;  // in ZvAScene.cpp
};
