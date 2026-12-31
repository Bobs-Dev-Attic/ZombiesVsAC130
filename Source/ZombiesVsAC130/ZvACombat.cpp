#include "ZvACombat.h"
#include "ZvAAudio.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvAMission.h"
#include "ZvAUnits.h"
#include "ZvATerrain.h"
#include "ZvAWorld.h"
#include "Engine/World.h"

AZvACombat::AZvACombat() { PrimaryActorTick.bCanEverTick = true; }

void AZvACombat::Fire(EZvAWeapon W, const FVector& Muzzle, const FVector& Aim, int32 Type)
{
	const FZvAWeaponSpec& S = ZvASpec(W);
	const FVector V0 = ZvALaunchVelocity(Muzzle, Aim, S.Speed, ZvAGravity);
	const FVector V = FMath::VRandCone(V0.GetSafeNormal(), FMath::DegreesToRadians(S.SpreadDeg)) * V0.Size();
	Shells.Add({Muzzle, V, W, 0, (float)(FVector::Dist(Muzzle, Aim) / S.Speed), Type});
	++Fired[(int32)W];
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
	const FZvAAmmoSpec& Am = ZvAAmmo(W, Type);
	++Detonations;
	AZvATerrain* Land = G->WorldGen->Terrain;
	const double Wl = Land->WaterAt(P.X, P.Y);
	const bool bGround = P.Z < FMath::Max(Land->HeightAt(P.X, P.Y), Wl) + 160;
	// Read the surface before the crater changes it.
	const EZvASurf Surf = Land->SurfaceAt(P);
	{ FZvATimer T(TEXT("explosion")); G->Fx->Explosion(P, W, Surf, bGround, FMath::Sqrt(Am.Blast)); }
	{ FZvATimer T(TEXT("damage")); G->WorldGen->Damage(P, W, Am.Block); }
	if (bGround && Am.Crater > 0) { FZvATimer T(TEXT("crater")); Land->Crater(P, W, Am.Crater); }
	{ FZvATimer T(TEXT("plants")); Land->BlastPlants(P, W); }
	Shocks.Add({P, W, 0, Am.Blast});
	if (Am.Fire > 0 && Surf != EZvASurf::Water)
	{
		const FVector At(P.X, P.Y, Land->HeightAt(P.X, P.Y));
		if (Surf != EZvASurf::Snow || W == EZvAWeapon::Gun40) G->Fx->AddFire(At, W == EZvAWeapon::Gun105 ? 1.2f : .9f, Am.Fire * FMath::FRandRange(.8f, 1.3f));
		if (W == EZvAWeapon::Gun40) for (int32 n = 0; n < 4; ++n) { const FVector Q = P + FVector(FMath::FRandRange(-520., 520.), FMath::FRandRange(-520., 520.), 0); if (Land->WaterAt(Q.X, Q.Y) <= AZvATerrain::NoWater) G->Fx->AddFire(FVector(Q.X, Q.Y, Land->HeightAt(Q.X, Q.Y)), .5f, Am.Fire * .7f); }
		// Fire catches in the rooms the blast opened up.
		for (int32 n = 0; n < (W == EZvAWeapon::Gun105 ? 3 : 2); ++n)
		{
			FVector Room;
			int32 B, I;
			if (G->WorldGen->FindFuel(P, S.BlockRadius * 1.5, Room, B, I)) G->Fx->AddFire(Room, .8f, Am.Fire * FMath::FRandRange(1.2f, 2.2f), B, I);
		}
	}
	G->Mission->OnImpact(P, W, Am.Blast);
	// The bang climbs to the aircraft a moment after the flash.
	const float Lag = FMath::Clamp((float)FVector::Dist(P, G->Gunship->GetActorLocation()) / 34300.f, 0.f, 3.f) * .45f;
	if (bGround && Surf == EZvASurf::Water && W != EZvAWeapon::Gun25) G->Sound(TEXT("splash"), W == EZvAWeapon::Gun105 ? 1.1f : .6f, 1.f, Lag);
	const bool bWet = Surf == EZvASurf::Water;
	if (W == EZvAWeapon::Gun25) { if (Detonations % 3 == 0) G->Sound(TEXT("hit25"), .35f, FMath::FRandRange(.85f, 1.15f), Lag); }
	else if (W == EZvAWeapon::Gun40)
	{
		G->Sound(TEXT("hit40"), Am.Fire > 0 ? .5f : .75f, FMath::FRandRange(.9f, 1.1f), Lag);
		if (Am.Fire > 0 && !bWet) G->Sound(TEXT("ignite"), .7f, FMath::FRandRange(.9f, 1.1f), Lag + .05f);
		if (bGround && !bWet) G->Audio->PlaySparse(TEXT("dirt_rain"), .8f, .22f, FMath::FRandRange(1.f, 1.2f), Lag + .6f);
	}
	else
	{
		G->Sound(Am.bAirburst ? TEXT("burst_air") : Am.bDelay ? TEXT("burst_inside") : TEXT("hit105"), 1.2f, FMath::FRandRange(.94f, 1.04f), Lag);
		if (!Am.bAirburst && !bWet) G->Sound(TEXT("smoke_whoosh"), .35f, FMath::FRandRange(.9f, 1.05f), Lag + .9f);
		if (bGround && !bWet) G->Sound(TEXT("dirt_rain"), .5f, FMath::FRandRange(.85f, 1.f), Lag + 1.3f); // what went up comes down
	}
	G->Gunship->Shake(W == EZvAWeapon::Gun105 ? .55f : W == EZvAWeapon::Gun40 ? .08f : 0.f, Lag);
}

void AZvACombat::Tick(float Dt)
{
	Super::Tick(Dt);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (!G || !G->Units) return;
	FZvATimer Timer(TEXT("combat tick"));
	for (int32 i = Shells.Num() - 1; i >= 0; --i)
	{
		FShell& S = Shells[i];
		const FVector A = S.P;
		FVector B = A + S.V * Dt + FVector(0, 0, .5 * ZvAGravity * Dt * Dt);
		S.V.Z += ZvAGravity * Dt;
		S.Age += Dt;
		bool bHit = false;
		FHitResult H;
		if (GetWorld()->LineTraceSingleByObjectType(H, A, B, FCollisionObjectQueryParams(ECC_WorldStatic))) { B = H.ImpactPoint; bHit = true; }
		else if (B.Z < G->WorldGen->HeightAt(B.X, B.Y)) { B.Z = G->WorldGen->HeightAt(B.X, B.Y); bHit = true; }
		const double Wl = G->WorldGen->Terrain->WaterAt(B.X, B.Y);
		if (Wl > AZvATerrain::NoWater && B.Z < Wl && A.Z > Wl) { B = FMath::Lerp(A, B, (A.Z - Wl) / (A.Z - B.Z)); bHit = true; }
		FVector U;
		if (G->Units->SegmentHit(A, B, U)) { B = U; bHit = true; }
		const FVector Dir = (B - A).GetSafeNormal();
		const float Len = S.W == EZvAWeapon::Gun105 ? 900.f : 1500.f, Wd = S.W == EZvAWeapon::Gun25 ? 16.f : S.W == EZvAWeapon::Gun40 ? 34.f : 60.f;
		// Only some 25 mm rounds carry tracer.
		if (S.Age > .03f && (S.W != EZvAWeapon::Gun25 || ((int32)(S.Eta * 1e5f) % 2) == 0)) G->Fx->Streak(B - Dir * Len, B, Wd, FLinearColor(1.f, .42f, .12f), 12);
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
		if (!bHit && S.Age < 6) continue;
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
