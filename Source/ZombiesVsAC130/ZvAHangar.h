#pragma once
#include "CoreMinimal.h"
#include "ZvACommon.h"

/** What one aircraft is loaded with. */
struct FZvARig
{
	static constexpr int32 MaxGuns = 3;
	TArray<EZvAWeapon> Guns;                         // by position, front to back
	int32 Rounds[(int32)EZvAWeapon::Count] = {};     // kept for guns that are not fitted too, so swapping back finds them
	static FZvARig Standard(bool bGhost);
	/** In the order of the number keys: guns front to back, then any missiles and bombs aboard. */
	TArray<EZvAWeapon> Carried(bool bGhost) const;
	float Weight(bool bGhost) const;
};

/** Loadouts, upgrades and the points that buy them. Kept in a file of its own between games. */
struct FZvAHangar
{
	enum EUpgrade : uint8 { Reload, Cooling, Racks, Aim, Optics, NumUpgrades };
	FZvARig Rig[2] = {FZvARig::Standard(false), FZvARig::Standard(true)}; // Spooky, Ghostrider
	int32 Level[NumUpgrades] = {};
	int32 Points = 0;
	bool bGhost = false;  // which aircraft the page is showing; the mission owns the choice
	bool bFound = false;  // there was a file to read

	static FZvAHangar& Get();
	void Load(const FString& File);
	bool Save(const FString& File) const;
	void Save() const;

	static int32 Top(int32 Upgrade) { return Upgrade == Optics ? 2 : 3; }
	/** Points for the next level, 0 when there is none. */
	int32 Cost(int32 Upgrade) const;
	bool Buy(int32 Upgrade);
	float Limit(bool bInGhost) const; // kilograms of ammunition

	static TArrayView<const EZvAWeapon> Choices(bool bInGhost, int32 Slot);
	void NextGun(bool bInGhost, int32 Slot, int32 Dir);
	/** Adds or takes away one step. False if it will not fit. */
	bool AddRounds(bool bInGhost, EZvAWeapon W, int32 Dir);
	static int32 StepOf(EZvAWeapon W);
	static int32 MostOf(EZvAWeapon W);
	static float KgOf(EZvAWeapon W);
	/** Brings anything out of range back to what the aircraft can carry. */
	void Tidy();

	/** What a grade is worth, given the best one before it: most for doing better, a little for flying again. */
	static int32 Worth(const FString& Grade, const FString& Before);

	float FireRate() const { return 1 + .12f * Level[Reload]; }
	float Heating() const { return 1 - .2f * Level[Cooling]; }
	float Spread() const { return 1 - .25f * Level[Aim]; }
	float Zoom() const { return 1 + .25f * Level[Optics]; }
};
