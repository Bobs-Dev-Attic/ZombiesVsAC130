#pragma once
#include "ZvACommon.h"

/** The air at one moment. */
struct FZvASky
{
	float Wind = 1.4f;  // metres a second
	float Yaw = 23;     // the way it blows, as a world angle: 0 east, 90 south
	float Gusts = 0;    // how much a gust adds, as a share of the wind
	float Fog = 0;      // 0 clear to 1 blind
	float Heat = 0;     // how warm the ground is, 0 to 1. Warm ground hides warm bodies
	float Rain = 0;     // 0 dry to 1 a downpour. It cools everything to the same grey on thermal
	float Storm = 0;    // how often lightning comes, and how hard the gusts shake the aircraft
	float Cloud = 0;    // how much of the ground low cloud hides from above, 0 to 1. At 1 it is about half
	float Snow = 0;     // 0 none to 1 heavy. Hides the ground by day and hardly at all on thermal
	float Cold = 0;     // 1 is hard frost: guns overheat later, and rivers stay frozen
	FVector Blow() const { return FRotator(0, Yaw, 0).Vector() * Wind * M; }
};

/** Wind, fog and heat over the map. One for the whole world, kept by the game mode. */
struct FZvAWeather
{
	enum EMode { Planned, Random, Clear };
	struct FChange { float At; FZvASky To; const TCHAR* Call; }; // starts At seconds in; the call comes 15 seconds before
	struct FForecast { FZvASky From; TArray<FChange> Changes; };

	/** The weather a mission is planned with. */
	static const FForecast& Plan(int32 Mission);
	/** Something else that could happen in that place. The same seed gives the same weather. */
	static FForecast Roll(int32 Mission, int32 Seed);
	/** Metres a 10 m/s wind carries a shell sideways by the time it lands. Guided weapons: 0. */
	static float Drift10(EZvAWeapon W);
	/** How much of a steady wind the aircraft's computer takes out of the aim. */
	static float ComputerHelp(EZvAPlane P);
	/** For the menu: light wind from the north-west, fog. */
	static FString Words(const FZvASky& S);
	/** Weather as the player has chosen it in the options. -ZvASky=0/1/2 for tests. */
	static int32 Mode();

	/** Takes up the forecast for a mission. The roll stays the same until a mission has begun with it. */
	void Load(int32 Mission);
	void Begin(int32 Mission, EZvAPlane Plane);
	void Tick(float Dt, float LiveTime);

	FZvASky Now;
	FForecast Cast;
	float Help = 1;
	/** Moving air in cm/s, for smoke and dust, and what shells feel, which follows a moment later so a gust can be seen coming. */
	FVector Air() const { return Now.Blow() * (1 + Now.Gusts * GustAt(0)); }
	FVector ShellAir() const { return Now.Blow() * (1 + Now.Gusts * GustAt(.9f)); }
	bool IsGusting() const { return Now.Gusts * Now.Wind * GustAt(0) > 1.5f; }
	/** Sideways push on a shell over its flight, where the computer aims off for it, and what is left for the gunner. All in cm. */
	FVector Drift(EZvAWeapon W) const { return ShellAir() * Drift10(W) / 10; }
	FVector Lead(EZvAWeapon W) const { return Now.Blow() * (-Help * Drift10(W) / 10); }
	FVector Left(EZvAWeapon W) const { return Drift(W) + Lead(W); }
	FVector LeftSteady(EZvAWeapon W) const { return Now.Blow() * ((1 - Help) * Drift10(W) / 10); }
	/** How well a camera sees the ground, 0 to 1. */
	static float See(const FZvASky& S, bool bThermal);
	float See(bool bThermal) const { return See(Now, bThermal); }

	int32 Flown = Planned; // the setting in use, which a change in the options does not touch until the next mission
	float Mud = 0;      // soft ground, 0 to 1. Builds up in rain and dries slowly
	/** Light from the last lightning, 0 to 1. */
	float Flash() const;
	/** How fast anything moves over soft ground compared with dry ground. */
	float Going() const { return 1 - .28f * Mud; }
	float White = 0;    // snow lying on everything, 0 to 1
	float Trudge() const { return 1 - .2f * White; }
	/** Banks of low cloud lie on a square that repeats, drift with the wind and never touch the ground. */
	struct FBank { FVector2D At, Half; double Yaw; float Size; }; // Size 0 to 1 while it forms or thins out
	static constexpr int32 Banks = 16;
	static constexpr double Field = 700 * M;
	FVector2D Mid = FVector2D::ZeroVector; // what the field of banks is centred on
	double Ceiling = 238 * M;              // height of the cloud
	FBank Bank(int32 I) const;
	/** True when cloud lies between two points. */
	bool Hides(const FVector& From, const FVector& To) const;
	int32 Bolts = 0;    // flashes so far, so that others can tell a new one
	int32 Called = 0; // changes announced so far
private:
	float GustAt(float Late) const;
	FVector2D Blown = FVector2D::ZeroVector; // how far the cloud has drifted
	float Clock = 0, GustFrom = 9, GustFor = 3, BoltAt = -100, NextBolt = 6;
	static int32 Dice;
};
