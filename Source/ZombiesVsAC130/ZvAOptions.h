#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** What the player can set for themselves. Kept in the user's own settings file, so it outlives updates of the game. */
struct FZvAOptions
{
	float Aim = 1, ZoomAim = 1, Shake = 1, Effects = 1, Voices = 1, Engine = 1;
	bool bInvert = false;
	int32 Subs = 1; // 0 off, 1 normal, 2 large
	int32 View = 0; // view a mission starts in: 0 the mission's own, 1 day, 2 white hot, 3 black hot
	FKey Fire = EKeys::LeftMouseButton, Zoom = EKeys::RightMouseButton, Shell = EKeys::F, Sensor = EKeys::T, Outside = EKeys::V;

	static FZvAOptions& Get();
	/** Test runs use the built-in settings and save nothing, so results do not depend on who played last. */
	static bool IsTest();
	void Load(const FString& File);
	bool Save(const FString& File) const;
	void Save() const;
	/** Gives a key to one of the five actions. If another has it, the two swap. */
	void Bind(FKey FZvAOptions::* Action, const FKey& K);
	static bool CanBind(const FKey& K);
	/** The key as the screen texts write it: LEFT MOUSE, F. */
	static FString Label(const FKey& K);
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
	bool bOpen = false, bListening = false;
	int32 Line = 0;
	/** Handles this frame's keys. True when the page had them, so nothing else should. */
	bool Tick(class APlayerController* PC);
	void Open() { bOpen = true; bListening = false; Line = 0; }
	TArray<FRow> Rows() const;
};
