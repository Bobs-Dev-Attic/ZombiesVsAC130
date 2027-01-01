// Friendly tanks and armoured carriers: they go where they are sent, pick their own targets and can be lost.
#include "ZvARides.h"
#include "ZvAAudio.h"
#include "ZvACombat.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAMission.h"
#include "ZvATerrain.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"

static double LengthOf(const TArray<FVector2D>& Way)
{
	double L = 0;
	for (int32 i = 0; i + 1 < Way.Num(); ++i) L += FVector2D::Distance(Way[i], Way[i + 1]);
	return L;
}

int32 AZvARides::SendAlly(EZvARide Type, const TCHAR* Call, int32 Crew, const TArray<FVector2D>& Way)
{
	FRide& R = Rides.AddDefaulted_GetRef();
	R.Id = NextId++;
	R.Type = Type;
	R.bAlly = true;
	R.Call = Call;
	R.Crew = Crew;
	R.Way = Way;
	R.P = FVector(Way[0], 0);
	R.P.Z = AZvAGameMode::Get(this)->WorldGen->StandAt(R.P.X, R.P.Y);
	if (Way.Num() > 1) R.R.Yaw = FVector(Way[1] - Way[0], 0).Rotation().Yaw;
	R.bThere = LengthOf(Way) < 100;
	Assemble(R);
	AZvAGameMode::Get(this)->Units->SoldiersSent += Crew;
	return R.Id;
}

void AZvARides::OrderAlly(int32 Id, const TArray<FVector2D>& Way)
{
	FRide* R = Find(Id);
	if (!R) return;
	R->Way = Way;
	R->Way.Insert(FVector2D(R->P), 0);
	R->Along = 0;
	R->bThere = false;
}

void AZvARides::DriveAlly(FRide& R, float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FZvAKit& Kit = R.Kit();
	const bool bTank = R.Type == EZvARide::Tank;
	R.HitCd -= Dt;
	const double Full = LengthOf(R.Way), Togo = Full - R.Along;
	const double Pace = (bTank ? 5.5 : 7.5) * M * FMath::Max(.35, 1 - .09 * (Kit.Count(EZvARole::Wheel) - R.Has(EZvARole::Wheel)) - (R.Has(EZvARole::Engine) ? 0 : .4));
	FVector Dir = Togo > 50 ? (PathAt(R.Way, R.Along + 500) - R.P).GetSafeNormal2D() : FRotator(0, R.R.Yaw, 0).Vector();
	if (Dir.IsNearlyZero()) Dir = FRotator(0, R.R.Yaw, 0).Vector();
	const double Turn = FMath::FindDeltaAngleDegrees(R.R.Yaw, Dir.Rotation().Yaw), Now = R.V.Size2D();
	// It turns on the spot, then drives.
	const double Want = R.bThere || FMath::Abs(Turn) > 50 ? 0 : FMath::Min(Pace, Togo * .9 + 40);
	const double Speed = FMath::FInterpConstantTo(Now, Want, Dt, Want < Now ? 600. : 200.);
	if (!R.bThere) R.R.Yaw += FMath::Clamp(Turn, -55. * Dt, 55. * Dt);
	R.Along = FMath::Min(R.Along + Speed * Dt, Full);
	if (Togo < 60) R.bThere = true;
	const FVector Was = R.P;
	R.P = (PathAt(R.Way, R.Along - 250) + PathAt(R.Way, FMath::Min(R.Along + 250, Full))) / 2;
	if (R.Along < 250 || Togo < 250) R.P = PathAt(R.Way, R.Along);
	R.P = FVector(FMath::VInterpTo(Was * FVector(1, 1, 0), R.P, Dt, 6.f)); // no jump where the two rules meet
	R.P.Z = Was.Z;
	R.V = Dir * Speed;
	Settle(R, Dt);
	if (Speed > 120) Plough(R, Dir);
	if (Speed > 60) G->Audio->KeepLoop(TEXT("truck_engine"), .1f, .25f);

	// The turret follows whatever it is shooting at.
	const FVector Top = R.P + R.R.RotateVector(Kit.Mount);
	if ((R.LookIn -= Dt) <= 0)
	{
		R.LookIn = .5f;
		R.Target = G->Units->Pick(Top, 3 * M, 58 * M, 0, 180);
	}
	const AZvAUnits::FUnit* T = R.Target ? G->Units->Units.FindByPredicate([&](const AZvAUnits::FUnit& U) { return U.Id == R.Target; }) : nullptr;
	FVector Shell;
	const bool bShell = bTank && R.Has(EZvARole::Gun) >= 2 && (R.Reload -= Dt) <= 0 && FindShellTarget(R, Shell);
	if (!bShell && R.Reload <= 0) R.Reload = .5f;
	const double Aim = bShell ? (Shell - Top).Rotation().Yaw : T ? (T->P - Top).Rotation().Yaw : R.R.Yaw;
	const double Off = FMath::FindDeltaAngleDegrees(R.R.Yaw + R.Turret, Aim);
	R.Turret = FRotator::NormalizeAxis(R.Turret + FMath::Clamp(Off, -70. * Dt, 70. * Dt));
	if (bShell)
	{
		if (FMath::Abs(Off) > 3) R.Reload = 0; // still swinging round
		else { FireShell(R, Shell); R.Reload = FMath::FRandRange(10.f, 13.f); }
	}
	else if (T && FMath::Abs(Off) < 9 && R.Has(EZvARole::Gun) >= 1 && (R.Timer -= Dt) <= 0)
	{
		G->Units->ShootAt(Top + FRotator(0, R.R.Yaw + R.Turret, 0).Vector() * 190 + FVector(0, 0, 10), R.Target, 14, .27f);
		G->Audio->PlaySparse(TEXT("gun25"), .2f, .08f, 1.2f);
		// Short bursts with a pause between them.
		R.Timer = ++R.Rounds % 7 ? .16f : FMath::FRandRange(1.1f, 1.8f);
	}
	if ((R.Hp < R.MaxHp * .45f || !R.Has(EZvARole::Engine)) && FMath::FRand() < Dt * 7) G->Fx->SmokePuff(R.Middle() + FVector(0, 0, 120), FLinearColor(.07f, .065f, .06f), 140);
}

/** A group worth a shell, with nobody of ours near it and nothing in the way. */
bool AZvARides::FindShellTarget(const FRide& R, FVector& Out) const
{
	const AZvAGameMode* G = AZvAGameMode::Get(this);
	const FVector Top = R.P + FVector(0, 0, 215);
	int32 Best = 2;
	bool bGot = false;
	for (int32 n = 0; n < 10; ++n)
	{
		const TArray<AZvAUnits::FUnit>& All = G->Units->Units;
		if (All.IsEmpty()) return false;
		const AZvAUnits::FUnit& U = All[FMath::RandRange(0, All.Num() - 1)];
		const double D = FVector::Dist2D(U.P, R.P);
		if (!U.IsZombie() || D < 17 * M || D > 110 * M) continue;
		int32 Crowd = U.Type == EZvAUnit::Brute ? 3 : 0;
		for (const AZvAUnits::FUnit& Z : All) Crowd += Z.IsZombie() && FVector::Dist2D(Z.P, U.P) < 6 * M;
		if (Crowd <= Best || G->Units->NearestFriendly(U.P) < 14 * M || G->Mission->NearSite(U.P, 9 * M)) continue;
		FHitResult H;
		const FVector To = U.P + FVector(0, 0, 110);
		if (GetWorld()->LineTraceSingleByObjectType(H, Top, To, FCollisionObjectQueryParams(ECC_WorldStatic)) && FVector::Dist(H.ImpactPoint, To) > 250) continue;
		Best = Crowd;
		Out = U.P + U.V * .1;
		bGot = true;
	}
	return bGot;
}

void AZvARides::FireShell(FRide& R, const FVector& At)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FVector Dir = FRotator(0, R.R.Yaw + R.Turret, 0).Vector(), Muzzle = R.P + R.R.RotateVector(R.Kit().Mount) + Dir * 580 + FVector(0, 0, 10);
	const FVector P(At.X, At.Y, G->WorldGen->StandAt(At.X, At.Y) + 40);
	++R.Shells;
	G->Fx->Muzzle(Muzzle, Dir, EZvAWeapon::Gun40);
	G->Fx->SmokePuff(Muzzle + Dir * 120, FLinearColor(.45f, .42f, .37f), 260);
	G->Fx->Streak(Muzzle, P, 22, FLinearColor(1.f, .5f, .15f), 10, .08f);
	G->Fx->Explosion(P, EZvAWeapon::Gun40, G->WorldGen->Terrain->SurfaceAt(P), true, 1.25f);
	G->Units->bTheirs = true; // not the player's kills
	G->Units->ShockPass(P, 0, 9 * M, EZvAWeapon::Gun40, 1.2f);
	G->Units->bTheirs = false;
	G->WorldGen->Damage(P, EZvAWeapon::Gun40, .6f);
	G->WorldGen->Terrain->Crater(P, EZvAWeapon::Gun40, 1.1f);
	G->Sound(TEXT("gun40"), .45f, .62f);
	G->Sound(TEXT("hit40"), .5f, .85f, .25f);
}
