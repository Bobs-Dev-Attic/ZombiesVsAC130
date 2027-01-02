#pragma once

#include "CoreMinimal.h"

// Layouts taken from real street maps by Tools/city.py. Metres; X east, Y south, turned and squeezed to fit the game.
// Map data (c) OpenStreetMap contributors, available under the Open Database License: https://www.openstreetmap.org/copyright

struct FCityRoad { double W; TArray<FVector2D> P; };
/** One building: where, which way, 4 m cells across and deep, floors, skin (0 brick, 1 concrete, 2 old stone, 3 a keep), and which cells it fills. */
struct FCityBlock { double X, Y; int32 Yaw, W, D, H, Skin; const TCHAR* Bits; };

struct FZvACity
{
	TArray<FCityRoad> Roads;
	TArray<FCityBlock> Blocks;
	TArray<TArray<FVector2D>> Water;
	double Big = 1; // size of a building cell: 1 is 4 m
	/** How far inside a dock or pond this is, in cm; 0 on land. */
	double Dock(double X, double Y) const;
	/** The layout of the place being played. Empty where there is none. */
	static const FZvACity& Now();
};
