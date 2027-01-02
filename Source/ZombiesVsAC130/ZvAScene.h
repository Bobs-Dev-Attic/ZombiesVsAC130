#pragma once
#include "ZvACommon.h"
#include "ZvAWeather.h"

struct FZvAMissionDef;

/** A mission the player puts together: where, when, in what, with what, and against how many. Kept in a file of its own. */
struct FZvAScene
{
	enum EYear : uint8 { Y1965, Y1970, Y1972, Y1983, Y1995, Y2017, NumYears };
	enum ESky : uint8 { Calm, Windy, Fog, Rain, Storm, Snow, LowCloud, Hot, AnySky, NumSkies };
	enum EEyes : uint8 { Gunsight, Telescope, Tube, Modern, Tracker, NumEyes };
	static constexpr int32 MaxArms = 6, NumLooks = 7;

	int32 Place = 0; // line in the table of places, not an EZvAPlace
	int32 Look = 0, Sky = Calm, Year = Y1995, Eyes = Modern;
	EZvAWeapon Arms[MaxArms] = {EZvAWeapon::Gun25, EZvAWeapon::Gun40, EZvAWeapon::Gun105, EZvAWeapon::Count, EZvAWeapon::Count, EZvAWeapon::Count}; // Count: nothing there
	int32 Ammo = 0;   // 0 as usual, 1 double, 2 never runs out
	int32 Horde = 1, Kind = 0, Length = 1, Help = 1;
	bool bLose = true;
	bool bGo = false; // the page has asked to fly it

	static FZvAScene& Get();
	struct FPlace { EZvAPlace Land; const TCHAR *Name, *Mark; double X, Y; }; // Mark: what is held, at X, Y metres
	static TArrayView<const FPlace> Places();
	const FPlace& Where() const { return Places()[Place]; }
	/** The year's own weapons and cameras. */
	void SetYear(int32 Y);
	/** Steps a rack to the next weapon that is not fitted yet. The first rack always holds something that can kill. */
	void NextArm(int32 Slot, int32 Dir);
	void Shuffle();
	void Tidy();
	TArray<EZvAWeapon> Load() const;
	bool Has(EZvAWeapon W) const { return Load().Contains(W); }
	EZvAPlane Plane() const;
	EZvAPlane EyesOf() const;
	bool IsGhost() const { return Year == Y2017; }
	float Seconds() const; // 0: no end
	FZvAWeather::FForecast Forecast(int32 Seed) const;
	void Read(const FString& File);
	bool Write(const FString& File) const;
	void Save() const;
};
/** What the menu and the briefing say about it. */
const FZvAMissionDef& ZvASceneDef();
