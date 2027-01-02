#include "ZvACombat.h"
#include "ZvAOptions.h"
#include "ZvAAudio.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvAMission.h"
#include "ZvARides.h"
#include "ZvAUnits.h"
#include "ZvATerrain.h"
#include "ZvAWorks.h"
#include "ZvAStreet.h"
#include "ZvAWorld.h"
#include "Engine/World.h"

AZvACombat::AZvACombat() { PrimaryActorTick.bCanEverTick = true; }

void AZvACombat::Fire(EZvAWeapon W, const FVector& Muzzle, const FVector& Aim, int32 Type)
{
	const FZvAWeaponSpec& S = ZvASpec(W);
	if (S.Guide != EZvAGuide::None)
	{
		// Wing stores drop off forwards; the ramp tubes push theirs out behind. Then they turn in.
		const AActor* Plane = AZvAGameMode::Get(this)->Gunship;
		const bool bRamp = W == EZvAWeapon::Griffin || W == EZvAWeapon::SmallGlide;
		FShell& N = Shells.Add_GetRef({Muzzle, Plane->GetActorForwardVector() * (bRamp ? -2500 : 5500) + FVector(0, 0, -1800), W, 0, (float)(FVector::Dist(Muzzle, Aim) / S.Speed) + 1, Type});
		N.Goal = Aim;
		++Fired[(int32)W];
		return;
	}
	// The wind pushes evenly all the way down. The computer, if there is one, aims off for the steady part of it.
	const FZvAWeather& Sky = AZvAGameMode::Get(this)->Weather;
	const FVector Lead = Sky.Lead(W), Drift = Sky.Drift(W);
	const double Flight = FMath::Max(FVector::Dist(Muzzle, Aim + Lead) / S.Speed, .05);
	const FVector V0 = ZvALaunchVelocity(Muzzle, Aim + Lead, S.Speed, ZvAGravity);
	const FVector V = FMath::VRandCone(V0.GetSafeNormal(), FMath::DegreesToRadians(S.SpreadDeg * AZvAGameMode::Get(this)->Gunship->Spread)) * V0.Size();
	Shells.Add_GetRef({Muzzle, V, W, 0, (float)Flight, Type}).Push = Drift * (2 / (Flight * Flight));
	if (S.Punch != EZvAPunch::Small && (Drift + Lead).Size2D() > 1.3 * M) AZvAGameMode::Get(this)->Mission->OnDrifted();
	++Fired[(int32)W];
}

/** Turns a missile or bomb towards its target. The turn tightens with age so it can never circle for ever. */
void AZvACombat::Steer(FShell& S, float Dt)
{
	const FZvAWeaponSpec& Sp = ZvASpec(S.W);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (Sp.Guide == EZvAGuide::Laser) S.Goal = G->Gunship->Aim;
	FVector To = S.Goal;
	if (ZvAAmmo(S.W, S.Type).bAirburst) To.Z += 8.5 * M; // aim at the burst height, not through it to the ground beyond
	// Bombs stay high and come down steeply, over the rooftops.
	if (!Sp.bPowered) To.Z = FMath::Min(To.Z + FVector::Dist2D(S.P, S.Goal) * .8, FMath::Max(S.P.Z - 1500, S.Goal.Z));
	const double Speed = FMath::FInterpConstantTo((float)S.V.Size(), Sp.Speed, Dt, Sp.Speed * (Sp.bPowered ? 1.1f : .8f));
	const double Turn = S.Age < .25f ? 0 : (2.4 + S.Age * 1.6) * Dt;
	const FVector Dir = S.V.GetSafeNormal(), Want = (To - S.P).GetSafeNormal();
	const double Off = FMath::Acos(FMath::Clamp(Dir | Want, -1.0, 1.0));
	S.V = (Off < 1e-3 ? Want : FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Dir, Want), FMath::Min(1.0, Turn / Off)).RotateVector(Dir)) * Speed;
	S.Eta = S.Age + FVector::Dist(S.P, S.Goal) / Sp.Speed;
}

void AZvACombat::Guided(TArray<TPair<FVector, float>>& Out, bool bLaserOnly) const
{
	for (const FShell& S : Shells)
		if (const EZvAGuide K = ZvASpec(S.W).Guide; K == EZvAGuide::Laser || (K == EZvAGuide::Fixed && !bLaserOnly)) Out.Emplace(S.P, FMath::Max(S.Eta - S.Age, 0.f));
}

int32 AZvACombat::InFlight(EZvAWeapon W) const
{
	int32 N = 0;
	for (const FShell& S : Shells) N += S.W == W;
	return N;
}

float AZvACombat::TimeToImpact(EZvAWeapon W) const
{
	float T = -1;
	for (const FShell& S : Shells)
		if (S.W == W && (T < 0 || S.Eta - S.Age < T)) T = FMath::Max(S.Eta - S.Age, 0.f);
	return T;
}

void AZvACombat::Detonate(const FVector& P, EZvAWeapon W, int32 Type)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FZvAWeaponSpec& S = ZvASpec(W);
	FZvAAmmoSpec Am = ZvAAmmo(W, Type);
	const FZvAFun& Fun = FZvAFun::Now();
	Am.Blast *= Fun.BlastSize();
	Am.Block *= Fun.BlastSize() * (Fun.Has(&FZvAFun::bFlimsy) ? 2.5f : 1.f);
	Am.Crater *= FMath::Sqrt(Fun.BlastSize());
	const bool bLarge = S.Punch == EZvAPunch::Large, bSmall = S.Punch == EZvAPunch::Small;
	static const bool bAtOnce = FParse::Param(FCommandLine::Get(), TEXT("ZvAAtOnce"));
	if (!bSmall && !bAtOnce)
	{
		if (LastBig == GFrameCounter && Held.Num() < 12) { Held.Add({P, W, Type}); return; }
		LastBig = GFrameCounter;
	}
	G->Mission->OnBlast(P, W);
	++Detonations;
	FZvATimer Whole(TEXT("shot"));
	AZvATerrain* Land = G->WorldGen->Terrain;
	const double Wl = Land->WaterAt(P.X, P.Y);
	const bool bGround = P.Z < FMath::Max(Land->HeightAt(P.X, P.Y), Wl) + 160;
	// Read the surface before the crater changes it.
	const EZvASurf Surf = Land->SurfaceAt(P);
	const bool bIce = Land->IceTop(P.X, P.Y) > AZvATerrain::NoWater;
	{ FZvATimer T(TEXT("explosion")); G->Fx->Explosion(P, W, Surf, bGround, FMath::Sqrt(Am.Blast)); }
	{ FZvATimer T(TEXT("damage")); G->WorldGen->Damage(P, W, Am.Block); }
	{ FZvATimer T(TEXT("vehicles")); G->Rides->BlastHulks(P, S.BlockRadius * FMath::Sqrt(Am.Block), S.BlockDamage * Am.Block, S.Throw * (bLarge ? .55f : bSmall ? .12f : .32f)); }
	G->Works->Blast(P, S.BlockRadius * FMath::Sqrt(Am.Block), S.BlockDamage * Am.Block, S.Throw * .3f);
	G->Street->Blast(P, S.BlockRadius * FMath::Sqrt(Am.Block), S.BlockDamage * Am.Block, S.Throw * .3f);
	if (bGround && (Am.Crater > 0 || bIce)) { FZvATimer T(TEXT("crater")); Land->Crater(P, W, (Am.Crater > 0 ? Am.Crater : 1) * S.Size); }
	if (bGround && bLarge) G->Works->Cave(P, 6.5 * M * FMath::Sqrt(S.Size));
	{ FZvATimer T(TEXT("plants")); Land->BlastPlants(P, W); }
	Shocks.Add({P, W, 0, Am.Blast});
	if (Am.Fire > 0 && Surf != EZvASurf::Water && !bIce)
	{
		const FVector At(P.X, P.Y, Land->HeightAt(P.X, P.Y));
		if (Surf != EZvASurf::Snow || W == EZvAWeapon::Gun40) G->Fx->AddFire(At, bLarge ? 1.2f : .9f, Am.Fire * FMath::FRandRange(.8f, 1.3f));
		if (W == EZvAWeapon::Gun40) for (int32 n = 0; n < 4; ++n) { const FVector Q = P + FVector(FMath::FRandRange(-520., 520.), FMath::FRandRange(-520., 520.), 0); if (Land->WaterAt(Q.X, Q.Y) <= AZvATerrain::NoWater) G->Fx->AddFire(FVector(Q.X, Q.Y, Land->HeightAt(Q.X, Q.Y)), .5f, Am.Fire * .7f); }
		// Fire catches in the rooms the blast opened up.
		for (int32 n = 0; n < (bLarge ? 3 : 2); ++n)
		{
			FVector Room;
			int32 B, I;
			if (G->WorldGen->FindFuel(P, S.BlockRadius * 1.5, Room, B, I)) G->Fx->AddFire(Room, .8f, Am.Fire * FMath::FRandRange(1.2f, 2.2f), B, I);
		}
	}
	G->Mission->OnImpact(P, W, Am.Blast);
	// The bang climbs to the aircraft a moment after the flash.
	const float Lag = FMath::Clamp((float)FVector::Dist(P, G->Gunship->GetActorLocation()) / 34300.f, 0.f, 3.f) * .45f;
	if (bGround && Surf == EZvASurf::Water && !bSmall) G->Sound(TEXT("splash"), bLarge ? 1.1f : .6f, 1.f, Lag);
	const bool bWet = Surf == EZvASurf::Water;
	if (W == EZvAWeapon::Mini) { if (Detonations % 6 == 0) G->Sound(TEXT("hit25"), .22f, FMath::FRandRange(1.3f, 1.6f), Lag); }
	else if (W == EZvAWeapon::Gun25 || W == EZvAWeapon::Gun20) { if (Detonations % 3 == 0) G->Sound(TEXT("hit25"), .35f, FMath::FRandRange(.85f, 1.15f), Lag); }
	else if (bSmall) G->Sound(TEXT("hit25"), .55f, FMath::FRandRange(.68f, .82f), Lag);
	else if (S.Punch == EZvAPunch::Medium)
	{
		G->Sound(TEXT("hit40"), W != EZvAWeapon::Gun40 ? 1.f : Am.Fire > 0 ? .5f : .75f, FMath::FRandRange(.9f, 1.1f) / FMath::Sqrt(S.Size), Lag);
		if (Am.Fire > 0 && W == EZvAWeapon::Gun40 && !bWet) G->Sound(TEXT("ignite"), .7f, FMath::FRandRange(.9f, 1.1f), Lag + .05f);
		if (bGround && !bWet) G->Audio->PlaySparse(TEXT("dirt_rain"), .8f, .22f, FMath::FRandRange(1.f, 1.2f), Lag + .6f);
	}
	else
	{
		G->Sound(Am.bAirburst ? TEXT("burst_air") : Am.bDelay ? TEXT("burst_inside") : TEXT("hit105"), 1.2f, FMath::FRandRange(.94f, 1.04f) / FMath::Sqrt(S.Size), Lag);
		if (!Am.bAirburst && !bWet) G->Sound(TEXT("smoke_whoosh"), .35f, FMath::FRandRange(.9f, 1.05f), Lag + .9f);
		if (bGround && !bWet) G->Sound(TEXT("dirt_rain"), .5f, FMath::FRandRange(.85f, 1.f), Lag + 1.3f); // what went up comes down
	}
	G->Gunship->Shake((bLarge ? .55f : S.Punch == EZvAPunch::Medium ? .08f : 0.f) * S.Size, Lag);
}

void AZvACombat::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Held.Num())
	{
		const FHeld H = Held[0];
		Held.RemoveAt(0);
		Detonate(H.P, H.W, H.Type);
	}
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (!G || !G->Units) return;
	FZvATimer Timer(TEXT("combat tick"));
	for (int32 i = Shells.Num() - 1; i >= 0; --i)
	{
		FShell& S = Shells[i];
		const FVector A = S.P;
		const FZvAWeaponSpec& Sp = ZvASpec(S.W);
		const bool bGuided = Sp.Guide != EZvAGuide::None;
		if (bGuided) Steer(S, Dt);
		FVector B = A + S.V * Dt + (bGuided ? FVector::ZeroVector : (FVector(0, 0, ZvAGravity) + S.Push) * .5 * Dt * Dt);
		if (!bGuided) S.V += (FVector(0, 0, ZvAGravity) + S.Push) * Dt;
		S.Age += Dt;
		bool bHit = false;
		FHitResult H;
		if (GetWorld()->LineTraceSingleByObjectType(H, A, B, FCollisionObjectQueryParams(ECC_WorldStatic))) { B = H.ImpactPoint; bHit = true; }
		else if (B.Z < G->WorldGen->HeightAt(B.X, B.Y)) { B.Z = G->WorldGen->HeightAt(B.X, B.Y); bHit = true; }
		const double Wl = G->WorldGen->Terrain->WaterAt(B.X, B.Y);
		if (Wl > AZvATerrain::NoWater && B.Z < Wl && A.Z > Wl) { B = FMath::Lerp(A, B, (A.Z - Wl) / (A.Z - B.Z)); bHit = true; }
		FVector U;
		if (G->Units->SegmentHit(A, B, U)) { B = U; bHit = true; }
		if (G->Rides->SegmentHit(A, B, U)) { B = U; bHit = true; }
		const FVector Dir = (B - A).GetSafeNormal();
		if (bGuided)
		{
			G->Fx->Streak(B - Dir * 260, B, 26, FLinearColor(.75f, .77f, .8f), .6f);
			if (Sp.bPowered && S.Age > .2f) G->Fx->Exhaust(B - Dir * 280, Dir, A);
		}
		const float Len = S.W == EZvAWeapon::Gun105 ? 900.f : 1500.f, Wd = S.W == EZvAWeapon::Gun25 ? 16.f : S.W == EZvAWeapon::Gun20 ? 13.f : S.W == EZvAWeapon::Mini ? 11.f : S.W == EZvAWeapon::Gun30 ? 24.f : S.W == EZvAWeapon::Gun40 ? 34.f : 60.f;
		// Only some 25 mm rounds carry tracer.
		if (!bGuided && S.Age > .03f && (!(S.W == EZvAWeapon::Gun25 || S.W == EZvAWeapon::Gun20) || ((int32)(S.Eta * 1e5f) % 2) == 0)) G->Fx->Streak(B - Dir * Len, B, Wd, S.W == EZvAWeapon::Mini ? FLinearColor(1.f, .09f, .035f) : FLinearColor(1.f, .42f, .12f), S.W == EZvAWeapon::Mini ? 5 : 12);
		const FZvAAmmoSpec& Am = ZvAAmmo(S.W, S.Type);
		if (Am.bAirburst && Dir.Z < 0 && !bHit)
		{
			// Proximity fuze: goes off nine metres up.
			const double Up = B.Z - G->WorldGen->HeightAt(B.X, B.Y);
			if (Up < 9 * M) { B -= Dir * FMath::Min((9 * M - Up) / -Dir.Z, FVector::Dist(A, B)); bHit = true; }
		}
		if (Am.bPierce && bHit && S.Walls < 5)
		{
			++S.Walls;
			const bool bBody = G->Units->SegmentHit(A, B + Dir * 30, U);
			if (bBody) G->Units->StrikeAt(U, 10, Dir * 5200, 2.2f);
			else G->Fx->Explosion(B, S.W, EZvASurf::Rock, false);
			if (bBody || (H.bBlockingHit && G->WorldGen->Pierce(H, Dir))) { S.P = B + Dir * 45; continue; }
		}
		if (Am.bDelay)
		{
			// The fuze starts on the first thing it hits, so it goes off several metres inside.
			if (S.Fuze < 0 && bHit) { S.Fuze = 7 * M; if (H.bBlockingHit) G->Fx->Dust(B, 260, FLinearColor(.4f, .37f, .33f)); }
			if (S.Fuze >= 0)
			{
				double Go = S.Fuze;
				while (Go > 0 && B.Z > G->WorldGen->HeightAt(B.X, B.Y) + 40) { B += Dir * 50; Go -= 50; }
				bHit = true;
			}
		}
		S.P = B;
		if (!bHit && S.Age < (bGuided ? 16 : 6)) continue;
		if (bGuided) UE_LOG(LogZvA, Display, TEXT("ZVA_GUIDED %s %.1f s, %.1f m from the mark, hit %d"), Sp.Short, S.Age, FVector::Dist2D(B, S.Goal) / 100, bHit);
		const EZvAWeapon W = S.W;
		const int32 Type = S.Type;
		Shells.RemoveAtSwap(i);
		if (bHit) Detonate(B, W, Type);
	}
	for (int32 i = Shocks.Num() - 1; i >= 0; --i)
	{
		FShock& K = Shocks[i];
		const FZvAWeaponSpec& S = ZvASpec(K.W);
		const double R0 = K.R, R1 = FMath::Min(K.R + S.ShockSpeed * Dt, (double)S.ShockRadius);
		K.R = R1;
		G->Units->ShockPass(K.P, R0, R1, K.W, K.Scale);
		G->WorldGen->ShockPass(K.P, R0, R1, S.Throw * FMath::Square(1 - R0 / S.ShockRadius) * .6f);
		if (R1 >= S.ShockRadius) Shocks.RemoveAtSwap(i);
	}
}
