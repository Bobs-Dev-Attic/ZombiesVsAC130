#pragma once
#include "CoreMinimal.h"

/** Every vehicle in the game. To add one: a name here, and its list of parts in ZvAVehicle.cpp. The rest comes by itself. */
enum class EZvARide : uint8 { GunTruck, Bus, Fuel, Ambulance, Helo, Car, Pickup, BoxTruck, ArmyTruck, Humvee, Tank, Carrier, Semi, Airliner, Decker, Count };

/** What a part does, and so what is lost with it. The frame never comes off. */
enum class EZvARole : uint8 { Frame, Panel, Glass, Wheel, Engine, Tank, Gun, Rotor, Tail };

/** Parts that turn: with the gun mount, with the rotors, or a flashing light. */
enum class EZvASwing : uint8 { None, Mount, Rotor, TailRotor, Beacon };

struct FZvAPart
{
	EZvARole Role;
	FVector L, S;                       // centre and size in cm; +X is forward and the ground is at 0
	FLinearColor C;                     // multiplies the paint if bPaint
	bool bPaint = false;
	FRotator Q = FRotator::ZeroRotator;
	float Heat = .3f;                   // on the thermal camera, while in use
	float Hp = 40, Mass = 20;           // Hp in the same units as FZvAWeaponSpec::BlockDamage
	EZvASwing Swing = EZvASwing::None;
};

struct FZvAKit
{
	const TCHAR* Name = TEXT("");
	float Mass = 1500, Hp = 50;
	float Teeth = 1;                    // how much hands and teeth do to it; armour shrugs most of it off
	FLinearColor Paint = FLinearColor::White;
	FVector Mount = FVector::ZeroVector, Rotor = FVector::ZeroVector, TailRotor = FVector::ZeroVector;
	TArray<FZvAPart> Parts;
	FVector HullC = FVector::ZeroVector, HullH = FVector::OneVector; // box that hits things: centre and half size
	int32 Count(EZvARole R) const { int32 N = 0; for (const FZvAPart& P : Parts) N += P.Role == R; return N; }
};

const FZvAKit& ZvAKit(EZvARide R);
