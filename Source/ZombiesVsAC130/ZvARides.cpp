#include "ZvARides.h"
#include "ZvAAudio.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAMission.h"
#include "ZvATerrain.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "PhysicsEngine/BodyInstance.h"

static constexpr double Cruise = 5.2 * M, Spacing = 15 * M, InSeconds = 13, OutSeconds = 11;

const TCHAR* AZvARides::FRide::Name() const { return Kit().Name; }

AZvARides::AZvARides()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AZvARides::Setup()
{
	Boxes.Init(this, ZvACube(), ZvAMaterial(TEXT("M_Inst")), 1800, true);
	Still.Init(this, ZvACube(), ZvAMaterial(TEXT("M_Inst")), 4000, true);
	for (const AZvAWorld::FParked& K : AZvAGameMode::Get(this)->WorldGen->Parked) Park(K.Type, K.At, K.Yaw, K.Paint, .16f);
}

/** Gives a vehicle its parts and its hull. */
void AZvARides::Assemble(FRide& R)
{
	const FZvAKit& K = R.Kit();
	R.Parts.Reset();
	for (const FZvAPart& P : K.Parts) R.Parts.Add(P.Hp);
	R.Hp = R.MaxHp = K.Hp;
	R.Paint = K.Paint;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(ZvACube());
	C->SetCollisionProfileName(TEXT("PhysicsActor"));
	C->SetCollisionObjectType(ECC_Vehicle);
	C->SetCollisionResponseToAllChannels(ECR_Block);
	C->SetGenerateOverlapEvents(false);
	C->SetCanEverAffectNavigation(false);
	C->OnComponentHit.AddDynamic(this, &AZvARides::OnHullHit);
	C->SetVisibility(false);
	C->SetWorldTransform(FTransform(R.R, R.Middle(), K.HullH / 50));
	C->RegisterComponent();
	C->SetMassOverrideInKg(NAME_None, K.Mass, true);
	R.Body = C;
}

int32 AZvARides::Park(EZvARide Type, const FVector2D& At, double Yaw, const FLinearColor& Paint, float Warm)
{
	const AZvAWorld* World = AZvAGameMode::Get(this)->WorldGen;
	FRide R;
	R.Id = NextId++;
	R.Type = Type;
	R.P = FVector(At, World->StandAt(At.X, At.Y) + 4);
	R.R = FRotationMatrix::MakeFromZX(World->StandAt(At.X, At.Y) > World->HeightAt(At.X, At.Y) + 20 ? FVector::UpVector : World->Terrain->NormalAt(At.X, At.Y), FRotator(0, Yaw, 0).Vector()).Rotator();
	R.Warm = Warm;
	Assemble(R);
	R.Paint = Paint;
	Mark(R, true);
	Hulks.Add(R);
	bStale = true;
	return R.Id;
}

void AZvARides::Clear(const FVector& P, double Radius)
{
	for (int32 i = Hulks.Num() - 1; i >= 0; --i)
	{
		if (FVector::Dist2D(Hulks[i].P, P) > Radius) continue;
		Mark(Hulks[i], false);
		Hulks[i].Body->DestroyComponent();
		Hulks.RemoveAt(i);
	}
	bStale = true;
}

float AZvARides::Integrity(int32 Id) const
{
	const FRide* R = Hulks.FindByPredicate([Id](const FRide& X) { return X.Id == Id; });
	return R ? FMath::Clamp(R->Hp / R->MaxHp, 0.f, 1.f) : 0.f;
}

void AZvARides::DriveOff(int32 Id, const FVector2D& To)
{
	FRide* R = Hulks.FindByPredicate([Id](const FRide& X) { return X.Id == Id; });
	if (!R) return;
	Mark(*R, false);
	R->bDriven = true;
	R->To = To;
}

bool AZvARides::Steer(int32 Id, const FVector2D& To)
{
	FRide* R = Hulks.FindByPredicate([Id](const FRide& X) { return X.Id == Id; });
	if (!R || R->bBurnt || R->Hp <= 0 || !R->Has(EZvARole::Engine) || R->Has(EZvARole::Wheel) * 2 < R->Kit().Count(EZvARole::Wheel)) return false;
	if (R->bLoose) return true; // let it come down first
	if (R->R.Quaternion().GetAxisZ().Z < .6) return false;
	Mark(*R, false);
	R->bDriven = true;
	R->To = To;
	return true;
}

void AZvARides::Toughen(int32 Id, float Times, float Pace)
{
	FRide* R = Hulks.FindByPredicate([Id](const FRide& X) { return X.Id == Id; });
	if (!R) return;
	R->Pace = Pace;
	R->Hp *= Times;
	R->MaxHp *= Times;
	for (float& P : R->Parts) P *= Times;
}

void AZvARides::Halt(int32 Id)
{
	FRide* R = Hulks.FindByPredicate([Id](const FRide& X) { return X.Id == Id; });
	if (!R) return;
	const bool bWas = R->bDriven;
	R->bDriven = false;
	if (bWas && !R->bLoose) Mark(*R, true);
}

bool AZvARides::LaneClear(int32 Id, int32 Way, double Y, double Look) const
{
	const FRide* Me = Hulks.FindByPredicate([Id](const FRide& X) { return X.Id == Id; });
	if (!Me) return true;
	for (const FRide& R : Hulks)
	{
		if (R.Id == Id) continue;
		const FVector H = R.Kit().HullH, P = R.Middle();
		const double A = FMath::DegreesToRadians(R.R.Yaw), C = FMath::Abs(FMath::Cos(A)), S = FMath::Abs(FMath::Sin(A));
		const double Ahead = (P.X - Me->P.X) * Way - (C * H.X + S * H.Y) - Me->Kit().HullH.X;
		if (Ahead > -2 * M && Ahead < Look && FMath::Abs(P.Y - Y) < S * H.X + C * H.Y + Me->Kit().HullH.Y) return false;
	}
	return true;
}

FVector AZvARides::Where(int32 Id) const
{
	const FRide* R = Hulks.FindByPredicate([Id](const FRide& X) { return X.Id == Id; });
	return R ? R->Middle() : FVector::ZeroVector;
}

/** People walk round a standing vehicle. */
void AZvARides::Mark(FRide& R, bool bOn)
{
	if (R.bMarked == bOn) return;
	if (bOn) { R.MarkP = R.Middle(); R.MarkQ = R.R.Quaternion(); }
	AZvAGameMode::Get(this)->WorldGen->Obstruct(R.MarkP, R.Kit().HullH * 2, R.MarkQ, bOn ? 1 : -1);
	R.bMarked = bOn;
}

FTransform AZvARides::PartAt(const FRide& R, int32 I) const
{
	const FZvAKit& K = R.Kit();
	const FZvAPart& P = K.Parts[I];
	FTransform T(P.Q, P.L);
	FRotator Q = FRotator::ZeroRotator;
	FVector About = K.Mount;
	const bool bRuns = R.Hp > 0;
	if (P.Swing == EZvASwing::Mount) Q.Yaw = R.bAlly ? R.Turret : bRuns && !R.bMarked ? FMath::Sin(Clock * .7 + R.Id) * 60 : FMath::Sin(R.Id * 2.4) * 50;
	else if (P.Swing == EZvASwing::Rotor) { Q.Yaw = Clock * (bRuns ? 1500 : 0); About = K.Rotor; }
	else if (P.Swing == EZvASwing::TailRotor) { Q.Pitch = Clock * (bRuns ? 2550 : 0); About = K.TailRotor; }
	if (!Q.IsZero()) T = FTransform(Q.Quaternion() * P.Q.Quaternion(), About + Q.RotateVector(P.L - About));
	return T * FTransform(R.R, R.P);
}

bool AZvARides::Lose(FRide& R, int32 I, const FVector& From, float Throw)
{
	const FZvAPart& P = R.Kit().Parts[I];
	if (R.Parts[I] <= -1e8f || P.Role == EZvARole::Frame) return false;
	R.Parts[I] = -1e9f;
	++PartsLost;
	bStale = true;
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FTransform T = PartAt(R, I);
	const FVector At = T.GetLocation(), Out = ((At - From).GetSafeNormal() + (At - R.Middle()).GetSafeNormal() * .7 + FVector(0, 0, .55)).GetSafeNormal();
	if (P.Role == EZvARole::Glass) { G->Fx->Glass(At, Out); return false; }
	// A door flies, an engine block does not.
	const FVector V = R.V + Out * Throw * FMath::Clamp(FMath::Sqrt(45.f / P.Mass), .2f, 1.1f) * FMath::FRandRange(.6f, 1.2f);
	const FLinearColor C = (P.bPaint ? P.C * R.Paint : P.C) * (R.bBurnt ? .3f : .85f);
	G->WorldGen->SpawnDebris(P.Role == EZvARole::Wheel ? EZvAMat::Wood : EZvAMat::Metal, FTransform(T.GetRotation(), At), P.S, V, C, P.Mass);
	if (P.Role == EZvARole::Engine) G->Fx->SmokePuff(At, FLinearColor(.07f, .065f, .06f), 180);
	if (P.Role == EZvARole::Tank) return true;
	return R.Type == EZvARide::Helo && R.Hp > 0 && (P.Role == EZvARole::Rotor || P.Role == EZvARole::Tail);
}

bool AZvARides::HurtParts(FRide& R, const FVector& P, double Radius, float Dmg, float Throw)
{
	bool bGoes = false;
	const FZvAKit& K = R.Kit();
	for (int32 i = 0; i < K.Parts.Num(); ++i)
	{
		if (R.Parts[i] <= 0 || K.Parts[i].Role == EZvARole::Frame) continue;
		const FTransform T = PartAt(R, i);
		const FVector L = T.InverseTransformPosition(P), H = K.Parts[i].S / 2;
		const double D = FVector(FMath::Max(FMath::Abs(L.X) - H.X, 0.0), FMath::Max(FMath::Abs(L.Y) - H.Y, 0.0), FMath::Max(FMath::Abs(L.Z) - H.Z, 0.0)).Size();
		if (D >= Radius) continue;
		R.Parts[i] -= Dmg * (float)FMath::Pow(1 - D / Radius, 1.5);
		if (R.Parts[i] <= 0) bGoes |= Lose(R, i, P, Throw);
	}
	return bGoes;
}

/** Burns out: black, half its bodywork gone, and on fire once it lies still. */
void AZvARides::Burst(FRide& R, bool bBang)
{
	if (R.bBurnt) return;
	AZvAGameMode* G = AZvAGameMode::Get(this);
	R.Hp = 0;
	R.bBurnt = true;
	R.Warm = .8f;
	R.bFire = true;
	bStale = true;
	++BlownUp;
	const FVector C = R.Middle();
	for (int32 i = 0; i < R.Parts.Num(); ++i) if (R.Parts[i] > 0 && (R.Kit().Parts[i].Role == EZvARole::Glass || FMath::FRand() < .42f)) Lose(R, i, C - FVector(0, 0, 60), 900);
	if (bBang) Bangs.Add({C, .02f, R.Type == EZvARide::Fuel || R.Type == EZvARide::Helo ? 2.f : 1.f, R.bTheirs});
	G->Sound(TEXT("metal_bend"), .5f, FMath::FRandRange(.85f, 1.1f), .6f);
}

/** Hands a vehicle over to the physics. */
void AZvARides::Loosen(FRide& R, const FVector& V, const FVector& SpinDeg)
{
	Mark(R, false);
	R.Age = R.Still = 0;
	if (!R.bLoose)
	{
		++Thrown;
		R.bLoose = bStale = true;
		R.P.Z += 6;
		R.Body->SetWorldLocationAndRotation(R.Middle(), R.R, false, nullptr, ETeleportType::TeleportPhysics);
		R.Body->SetSimulatePhysics(true);
		R.Body->SetNotifyRigidBodyCollision(true); // only while it is thrown about
		R.Body->SetMassOverrideInKg(NAME_None, R.Kit().Mass, true);
		if (FBodyInstance* B = R.Body->GetBodyInstance()) { B->SetMaxDepenetrationVelocity(200.f); B->SetUseCCD(true); }
		R.Body->SetAngularDamping(.6f);
		R.Body->SetLinearDamping(.05f);
	}
	R.Body->SetPhysicsLinearVelocity(V, true);
	R.Body->SetPhysicsAngularVelocityInDegrees(SpinDeg, true);
	R.LastV = R.V = R.Body->GetPhysicsLinearVelocity();
}

/** Air between the hull and whatever is under it. */
static double GapUnder(const AZvAWorld* World, const AZvARides::FRide& R)
{
	const FVector C = R.Middle(), H = R.Kit().HullH;
	const FQuat Q = R.R.Quaternion();
	double Deep = 1e9;
	for (int32 a = 0; a < 3; ++a) Deep = FMath::Min(Deep, H[a] / FMath::Max(FMath::Abs((a == 0 ? Q.GetAxisX() : a == 1 ? Q.GetAxisY() : Q.GetAxisZ()).Z), .01));
	return C.Z - Deep - World->SurfaceUnder(C);
}

void AZvARides::Rest(FRide& R)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	R.Body->SetSimulatePhysics(false);
	R.Body->SetNotifyRigidBodyCollision(false);
	R.bLoose = false;
	bStale = true;
	R.V = FVector::ZeroVector;
	const FVector C = R.Middle();
	const double Floor = G->WorldGen->HeightAt(C.X, C.Y);
	if (C.Z < Floor) R.P.Z += Floor - C.Z + 40; // never leave one buried
	R.Body->SetWorldLocationAndRotation(R.Middle(), R.R, false, nullptr, ETeleportType::TeleportPhysics);
	R.RestGap = FMath::Max(0.0, GapUnder(G->WorldGen, R));
	if (R.R.Quaternion().GetAxisZ().Z > -2) Mark(R, true);
	if (!R.bFire) return;
	R.bFire = false;
	if (G->WorldGen->Terrain->WaterAt(C.X, C.Y) > C.Z) return;
	G->Fx->AddFire(C, 1.1f, 45);
	G->Fx->AddSmolder(FVector(C.X, C.Y, C.Z - 60), 1.3f, 90);
}

void AZvARides::BlastHulks(const FVector& P, double Radius, float Dmg, float Throw, bool bTheirs)
{
	for (FRide& R : Hulks)
	{
		const FZvAKit& K = R.Kit();
		const FVector C = R.Middle(), L = R.R.UnrotateVector(P - C);
		const double D = FVector(FMath::Max(FMath::Abs(L.X) - K.HullH.X, 0.0), FMath::Max(FMath::Abs(L.Y) - K.HullH.Y, 0.0), FMath::Max(FMath::Abs(L.Z) - K.HullH.Z, 0.0)).Size();
		if (D > Radius) continue;
		R.bTheirs = bTheirs;
		const double Near = 1 - D / Radius;
		R.Hp -= Dmg * (float)FMath::Pow(Near, 1.5);
		const bool bTank = HurtParts(R, P, Radius, Dmg, Throw);
		if (R.Hp <= 0 || bTank) Burst(R, bTank || R.Has(EZvARole::Tank) > 0);
		const double Go = Throw * Near * FMath::Clamp(1500.0 / K.Mass, .02, 1.1);
		if (Go < 90) continue;
		const FVector Dir = (C - P).GetSafeNormal2D();
		Loosen(R, R.V + Dir * Go + FVector(0, 0, Go * .6), (FVector::UpVector ^ Dir) * Go * .22 + FMath::VRand() * Go * .1);
	}
}

void AZvARides::Struck(const UPrimitiveComponent* Body, const FVector& P, float Power, const FVector& V, float Mass)
{
	if (Power < 6) return;
	if (FRide* R = Hulks.FindByPredicate([Body](const FRide& X) { return X.Body == Body; }))
	{
		R->Hp -= Power * .3f;
		const bool bTank = HurtParts(*R, P, 130, Power, 260);
		if (R->Hp <= 0 || bTank) Burst(*R, bTank);
		const FVector Go = V * Mass / (Mass + R->Kit().Mass);
		if (Go.Size() > 80) Loosen(*R, R->V + Go * .8 + FVector(0, 0, Go.Size() * .15), (FVector::UpVector ^ Go) * .08);
		return;
	}
	if (FRide* R = Rides.FindByPredicate([Body](const FRide& X) { return X.Body == Body; }))
	{
		// Only how fast it closes counts, and rubbing along something is not a string of crashes.
		const double Close = (V - R->V).Size(), Full = V.Size();
		if (R->HitCd > 0 || Close < 350) return;
		R->HitCd = .4f;
		Power = FMath::Min((float)(Power * Close / FMath::Max(Full, 1.0)), 70.f);
		const int32 Id = R->Id;
		const bool bGoes = HurtParts(*R, P, 130, Power * .6f, 260);
		Hurt(Id, bGoes ? 1e4f : FMath::Min(Power * .12f, 9.f), EBy::Debris);
	}
}

void AZvARides::CrushAt(const FVector& P, double Radius)
{
	for (FRide& R : Hulks)
	{
		if (FVector::Dist2D(R.P, P) > Radius + 120 || FMath::Abs(R.P.Z - P.Z) > 500) continue;
		R.Hp -= 60;
		const bool bTank = HurtParts(R, R.Middle() + FVector(0, 0, 160), 420, 90, 300);
		if (R.Hp <= 0 || bTank) Burst(R, bTank);
	}
	TArray<TPair<int32, bool>> Hit;
	for (FRide& R : Rides) if (R.Near() && FVector::Dist2D(R.P, P) < Radius + 120) Hit.Emplace(R.Id, HurtParts(R, R.Middle() + FVector(0, 0, 160), 420, 50, 300));
	for (const auto& H : Hit) Hurt(H.Key, H.Value ? 1e4f : 30.f, EBy::Rubble);
}

bool AZvARides::SegmentHit(const FVector& A, const FVector& B, FVector& Out) const
{
	double Best = 1e18;
	for (const TArray<FRide>* Set : {&Rides, &Hulks})
		for (const FRide& R : *Set)
		{
			const FVector C = R.Middle();
			if (FMath::PointDistToSegmentSquared(C, A, B) > FMath::Square(R.Kit().HullH.Size())) continue;
			FVector At, N;
			float T;
			if (!FMath::LineExtentBoxIntersection(FBox(-R.Kit().HullH, R.Kit().HullH), R.R.UnrotateVector(A - C), R.R.UnrotateVector(B - C), FVector::ZeroVector, At, N, T)) continue;
			At = C + R.R.RotateVector(At);
			const double D = FVector::DistSquared(A, At);
			if (D < Best) { Best = D; Out = At; }
		}
	return Best < 1e18;
}

void AZvARides::PushOut(FVector& P, double Margin) const
{
	for (const TArray<FRide>* Set : {&Rides, &Hulks})
		for (const FRide& R : *Set)
		{
			const double Far = FMath::Max(600., R.Kit().HullH.X + 200);
			if (R.Type == EZvARide::Helo || FMath::Abs(P.X - R.P.X) > Far || FMath::Abs(P.Y - R.P.Y) > Far || FMath::Abs(P.Z - R.P.Z) > 250) continue;
			const FVector C = R.Middle(), H = R.Kit().HullH, X = R.R.RotateVector(FVector::XAxisVector).GetSafeNormal2D(), Y(-X.Y, X.X, 0);
			const double Lx = (P - C) | X, Ly = (P - C) | Y, Ox = H.X + Margin - FMath::Abs(Lx), Oy = H.Y + Margin - FMath::Abs(Ly);
			if (Ox <= 0 || Oy <= 0) continue;
			const FVector To = Oy < Ox ? Y * (Ly < 0 ? -Oy : Oy) : X * (Lx < 0 ? -Ox : Ox);
			P.X += To.X;
			P.Y += To.Y;
		}
}

void AZvARides::OnHullHit(UPrimitiveComponent* Me, AActor* Other, UPrimitiveComponent* OtherComp, FVector Impulse, const FHitResult& Hit)
{
	if (Bumps.Num() > 30 || (OtherComp && OtherComp->GetCollisionObjectType() == ZvABodyChannel)) return; // a body does not dent a car
	const FRide* R = Hulks.FindByPredicate([Me](const FRide& X) { return X.Body == Me; });
	// Handled in Tick: this arrives in the middle of the physics step.
	if (R && R->bLoose && R->HitCd <= 0 && R->LastV.Size() > 300) Bumps.Add({R->Id, FVector(Hit.ImpactPoint), OtherComp});
}

void AZvARides::TickHulks(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	for (FRide& R : Hulks)
	{
		if (!R.bDriven || R.bLoose) continue;
		const FVector2D D = R.To - FVector2D(R.P);
		const double Step = (R.bBurnt || !R.Has(EZvARole::Wheel) ? 2.2 : R.Pace) * M * Dt, L = D.Size();
		R.bDriven = L > Step;
		const FVector2D At = R.bDriven ? FVector2D(R.P) + D / L * Step : R.To;
		R.P = FVector(At, G->WorldGen->StandAt(At.X, At.Y) + 4);
		if (R.bDriven) R.R = FRotator(0, FMath::FixedTurn(R.R.Yaw, FVector(D, 0).Rotation().Yaw, 70. * Dt), 0);
		R.Body->SetWorldTransform(FTransform(R.R, R.Middle(), R.Kit().HullH / 50), false, nullptr, ETeleportType::TeleportPhysics);
		if (!R.bDriven) Mark(R, true);
		bStale = true;
	}
	const TArray<FBump> Now = MoveTemp(Bumps);
	Bumps.Reset();
	for (const FBump& B : Now)
	{
		FRide* R = Hulks.FindByPredicate([&](const FRide& X) { return X.Id == B.Id; });
		if (!R || R->HitCd > 0) continue;
		R->HitCd = .35f;
		const FVector V = R->LastV;
		const float Mass = R->Kit().Mass, Power = (float)FMath::Min(FMath::Sqrt(Mass) * V.Size() / 260, 260.0);
		++Rammed;
		G->Audio->PlaySparse(TEXT("hit_metal"), .15f, .5f, FMath::FRandRange(.6f, .85f), .2f);
		// A car thrown at a house goes some way into it.
		if (B.Other.IsValid()) { G->WorldGen->Knock(B.Other.Get(), B.P, Power); if (B.Other->GetCollisionObjectType() == ECC_Vehicle) { Struck(B.Other.Get(), B.P, Power, V, Mass); R = Hulks.FindByPredicate([&](const FRide& X) { return X.Id == B.Id; }); } }
		if (!R) continue;
		const bool bTank = HurtParts(*R, B.P, 190, Power * .5f, 380);
		if (!R->bBurnt) { R->Hp -= Power * .15f; if (bTank || R->Hp <= 0) Burst(*R, bTank); }
		// A helicopter goes up when it comes down.
		if (R->bFell) { R->bFell = false; Bangs.Add({B.P + FVector(0, 0, 80), .01f, 1.6f, R->bTheirs}); for (int32 i = 0; i < R->Parts.Num(); ++i) if (R->Parts[i] > 0 && FMath::FRand() < .4f) Lose(*R, i, B.P, 1000); }
	}
	for (int32 i = Bangs.Num() - 1; i >= 0; --i)
	{
		if ((Bangs[i].Delay -= Dt) > 0) continue;
		const FBang B = Bangs[i];
		Bangs.RemoveAtSwap(i);
		const bool bBig = B.Power > 1.5f;
		G->Fx->Explosion(B.P, bBig ? EZvAWeapon::Gun105 : EZvAWeapon::Gun40, G->WorldGen->Terrain->SurfaceAt(B.P), true, bBig ? .7f : 1.2f);
		G->Units->bTheirs = B.bTheirs;
		G->Units->ShockPass(B.P, 0, (bBig ? 13 : 7) * M, EZvAWeapon::Gun40, bBig ? 1.4f : 1.f);
		G->Units->bTheirs = false;
		G->WorldGen->Damage(B.P, EZvAWeapon::Gun40, .5f * B.Power);
		G->Sound(bBig ? TEXT("hit105") : TEXT("hit40"), bBig ? .8f : .8f, FMath::FRandRange(.85f, 1.f), .4f);
		// The next car along may follow a moment later.
		BlastHulks(B.P, 480 * FMath::Sqrt(B.Power), 75 * B.Power, 620, B.bTheirs);
		TArray<TPair<int32, float>> Hit;
		for (const FRide& R : Rides) if (const double D = FVector::Dist(R.Middle(), B.P) - 300, Reach = 600 * B.Power; D < Reach && R.Near()) Hit.Emplace(R.Id, 22 * B.Power * (float)FMath::Square(1 - FMath::Max(D, 0.0) / Reach));
		for (const auto& H : Hit) Hurt(H.Key, H.Value, EBy::Fire);
	}
	for (FRide& R : Hulks)
	{
		R.HitCd -= Dt;
		if (!R.bLoose) continue;
		R.LastV = R.V;
		R.Age += Dt;
		R.R = R.Body->GetComponentRotation();
		R.P = R.Body->GetComponentLocation() - R.R.RotateVector(R.Kit().HullC);
		R.V = R.Body->GetPhysicsLinearVelocity();
		const double Sp = R.V.Size();
		const FVector C = R.Middle();
		if (Sp > 260) G->Units->StrikeAt(C - FVector(0, 0, 40), R.Kit().HullH.X * .75, R.V, R.Kit().Mass * .2f);
		if (R.bBurnt && FMath::FRand() < Dt * 16) G->Fx->SmokePuff(C, FLinearColor(.07f, .065f, .06f), 150);
		R.Still = Sp < 22 && R.Body->GetPhysicsAngularVelocityInDegrees().Size() < 12 ? R.Still + Dt : 0;
		if (R.Still > .7f || R.Age > 14 || C.Z < G->WorldGen->HeightAt(C.X, C.Y) - 250) Rest(R);
	}
	// One standing vehicle a frame: is the ground, bridge or roof under it still there?
	if (Hulks.Num())
	{
		FRide& R = Hulks[NextLook++ % Hulks.Num()];
		if (!R.bLoose && GapUnder(G->WorldGen, R) > R.RestGap + 35) Loosen(R, FVector(0, 0, -40), FMath::VRand() * 8);
	}
}

FVector AZvARides::RoadAt(double S) const { return PathAt(Road, FMath::Min(S, Length)); }

FVector AZvARides::PathAt(const TArray<FVector2D>& Road, double S)
{
	S = FMath::Max(S, 0.0);
	if (Road.Num() == 1) return FVector(Road[0], 0);
	for (int32 i = 0; i + 1 < Road.Num(); ++i)
	{
		const double L = FVector2D::Distance(Road[i], Road[i + 1]);
		if (S <= L || i + 2 == Road.Num()) return FVector(FMath::Lerp(Road[i], Road[i + 1], L > 0 ? FMath::Min(S / L, 1.0) : 0), 0);
		S -= L;
	}
	return FVector::ZeroVector;
}

void AZvARides::StartConvoy(const TArray<FVector2D>& InRoad, const TArray<EZvARide>& Order, double Lead, bool bMore)
{
	Road = InRoad;
	Length = 0;
	for (int32 i = 0; i + 1 < Road.Num(); ++i) Length += FVector2D::Distance(Road[i], Road[i + 1]);
	if (!bMore) { Lost = LostToYou = Arrived = 0; StopAt = 1e12; }
	for (int32 i = 0; i < Order.Num(); ++i)
	{
		FRide& R = Rides.AddDefaulted_GetRef();
		R.Id = NextId++;
		R.Type = Order[i];
		R.Along = Lead - i * Spacing;
		R.P = RoadAt(R.Along);
		R.R.Yaw = (RoadAt(R.Along + 500) - R.P).Rotation().Yaw;
		R.P.Z = AZvAGameMode::Get(this)->WorldGen->StandAt(R.P.X, R.P.Y);
		Assemble(R);
	}
}

int32 AZvARides::SendHelo(const FVector& Pad, const FVector& From, float Stay)
{
	FRide& R = Rides.AddDefaulted_GetRef();
	R.Id = NextId++;
	R.Type = EZvARide::Helo;
	R.Pad = FVector(Pad.X, Pad.Y, AZvAGameMode::Get(this)->WorldGen->HeightAt(Pad.X, Pad.Y) + 25);
	R.From = From;
	R.Stay = Stay;
	R.P = From;
	R.R.Yaw = (Pad - From).Rotation().Yaw;
	Assemble(R);
	return R.Id;
}

int32 AZvARides::Nearest(const FVector& P, double& D, FVector& At, double Armour) const
{
	int32 Best = INDEX_NONE;
	for (const FRide& R : Rides)
	{
		if (!R.Near()) continue;
		const FVector L = R.R.UnrotateVector(P - R.Middle());
		const double HX = R.Kit().HullH.X, HY = R.Kit().HullH.Y;
		const FVector Side(FMath::Clamp(L.X, -HX, HX), FMath::Clamp(L.Y, -HY, HY), 0);
		const double Dist = (FVector(L.X, L.Y, 0) - Side).Size();
		if (Dist < D && (!R.bAlly || Dist < Armour)) { D = Dist; Best = R.Id; At = R.P; }
	}
	return Best;
}

double AZvARides::LeadAlong() const
{
	double S = 0;
	for (const FRide& R : Rides) if (R.InConvoy()) S = FMath::Max(S, R.Along);
	return S;
}

int32 AZvARides::Trucks() const { int32 N = 0; for (const FRide& R : Rides) N += R.InConvoy(); return N; }

void AZvARides::Sink()
{
	const AZvAWorld* World = AZvAGameMode::Get(this)->WorldGen;
	for (int32 i = Rides.Num() - 1; i >= 0; --i)
		if (Rides[i].Type != EZvARide::Helo && World->Terrain->WaterAt(Rides[i].P.X, Rides[i].P.Y) > World->StandAt(Rides[i].P.X, Rides[i].P.Y) + 1.2 * M) Hurt(Rides[i].Id, 1e6, EBy::You);
}

FVector AZvARides::ConvoyCentre() const
{
	FVector C = FVector::ZeroVector;
	int32 N = 0;
	for (const FRide& R : Rides) if (R.InConvoy()) { C += R.P; ++N; }
	return N ? C / N : RoadAt(Length);
}

void AZvARides::Blast(const FVector& P, EZvAWeapon W, float Scale)
{
	const FZvAWeaponSpec& S = ZvASpec(W);
	const bool bLarge = S.Punch == EZvAPunch::Large, bMedium = S.Punch == EZvAPunch::Medium;
	const double Reach = (bLarge ? 22 * M : bMedium ? 5.5 * M : 2 * M) * S.Size;
	const float Dmg = (bLarge ? 150.f : bMedium ? 34.f : 3.f) * S.Size * Scale;
	TArray<TPair<int32, float>> Hit;
	for (FRide& R : Rides)
	{
		const FVector L = R.R.UnrotateVector(P - R.P);
		const double D = FVector(FMath::Max(FMath::Abs(L.X) - 350, 0.0), FMath::Max(FMath::Abs(L.Y) - 125, 0.0), FMath::Max(L.Z - 300, 0.0)).Size();
		if (D >= Reach) continue;
		// Losing the fuel tank or a rotor is the end of it, whatever else still holds.
		const bool bGoes = HurtParts(R, P, Reach, Dmg * 1.6f, S.Throw * .4f);
		Hit.Emplace(R.Id, bGoes ? 1e4f : Dmg * (float)FMath::Pow(1 - D / Reach, 1.4));
	}
	for (const auto& H : Hit) Hurt(H.Key, H.Value, EBy::You);
}

void AZvARides::Bite(int32 Id, float Dmg)
{
	if (FRide* R = Find(Id))
	{
		// Hands pull at whatever is within reach: glass first, then doors and trim.
		const int32 I = FMath::RandRange(0, R->Parts.Num() - 1);
		const FZvAPart& P = R->Kit().Parts[I];
		if (R->Parts[I] > 0 && (P.Role == EZvARole::Panel || P.Role == EZvARole::Glass) && P.L.Z < 230 && (R->Parts[I] -= Dmg * 5) <= 0) Lose(*R, I, R->Middle(), 160);
	}
	if (const FRide* R = Find(Id)) Hurt(Id, Dmg * R->Kit().Teeth, EBy::Teeth);
}

void AZvARides::Hurt(int32 Id, float Dmg, EBy By)
{
	const bool bYou = By == EBy::You;
	const int32 I = Rides.IndexOfByPredicate([Id](const FRide& R) { return R.Id == Id; });
	if (I == INDEX_NONE) return;
	FRide& R = Rides[I];
	const float Was = R.Hp / R.MaxHp;
	R.Hp -= Dmg;
	R.Took[(int32)By] += Dmg;
	if (R.Hp <= 0) UE_LOG(LogZvA, Display, TEXT("ZVA_RIDELOST %s at %.0f s: your fire %.0f, zombies %.0f, debris %.0f, explosions %.0f, falling walls %.0f"), R.Name(), GetWorld()->GetTimeSeconds(), R.Took[0], R.Took[1], R.Took[2], R.Took[3], R.Took[4]);
	AZvAMission* Mission = AZvAGameMode::Get(this)->Mission;
	if (R.bAlly) Mission->OnAllyHurt(R.Id, R.Type == EZvARide::Tank, Was, R.Hp / R.MaxHp, bYou);
	else Mission->OnRideHurt(Was, R.Hp / R.MaxHp, bYou);
	if (R.Hp > 0) return;
	if (R.bAlly) AZvAGameMode::Get(this)->Units->SoldiersLost += R.Crew;
	else ++Lost;
	LostToYou += bYou;
	R.bTheirs = !bYou;
	Wreck(I);
}

/** A friendly vehicle is lost: it becomes a burning hulk where it is, or falls out of the sky. */
void AZvARides::Wreck(int32 I)
{
	FRide R = Rides[I];
	Rides.RemoveAt(I);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const bool bAir = R.P.Z > G->WorldGen->HeightAt(R.P.X, R.P.Y) + 4 * M;
	Burst(R, true);
	R.bFell = bAir;
	if (R.Type == EZvARide::Fuel) for (int32 n = 0; n < 5; ++n) { const FVector Q = R.P + FVector(FMath::FRandRange(-600., 600.), FMath::FRandRange(-600., 600.), 0); G->Fx->AddFire(FVector(Q.X, Q.Y, G->WorldGen->HeightAt(Q.X, Q.Y)), 1.f, 18); }
	FRide& H = Hulks.Add_GetRef(R);
	const FVector Side = FRotator(0, H.R.Yaw, 0).RotateVector(FVector::YAxisVector) * (FMath::RandBool() ? 1 : -1);
	Loosen(H, H.V * (bAir ? .8 : .5) + Side * (bAir ? 200 : 260) + FVector(0, 0, bAir ? 0 : 330), bAir ? FVector(FMath::FRandRange(-40., 40.), FMath::FRandRange(-40., 40.), 190) : (H.V.GetSafeNormal2D() * 25 + FMath::VRand() * 20));
}

bool AZvARides::InRoad(const FVector& P, double Gap) const
{
	for (int32 i = 0; i + 1 < Road.Num(); ++i) if (FMath::PointDistToSegment(FVector(P.X, P.Y, 0), FVector(Road[i], 0), FVector(Road[i + 1], 0)) < Gap) return true;
	return false;
}

void AZvARides::Settle(FRide& R, float Dt)
{
	const AZvAGameMode* G = AZvAGameMode::Get(this);
	const FZvAKit& Kit = R.Kit();
	const double WasZ = R.P.Z;
	const FVector F = FRotator(0, R.R.Yaw, 0).Vector() * 260;
	const double Zf = G->WorldGen->StandAt(R.P.X + F.X, R.P.Y + F.Y), Zb = G->WorldGen->StandAt(R.P.X - F.X, R.P.Y - F.Y);
	const double Z = FMath::Max((Zf + Zb) / 2, G->WorldGen->StandAt(R.P.X, R.P.Y) - 30);
	R.P.Z = WasZ == 0 ? Z : FMath::FInterpTo(WasZ, Z, Dt, 9.f);
	R.R.Pitch = FMath::FInterpTo(R.R.Pitch, FMath::RadiansToDegrees(FMath::Atan2(Zf - Zb, 520.0)), Dt, 7.f);
	int32 Low = 0;
	for (int32 i = 0; i < R.Parts.Num(); ++i) if (Kit.Parts[i].Role == EZvARole::Wheel && R.Parts[i] <= 0) Low += Kit.Parts[i].L.Y > 0 ? 1 : -1;
	R.R.Roll = FMath::FInterpTo(R.R.Roll, Low * 2.4, Dt, 3.f); // sits down on the side with wheels missing
}

void AZvARides::Plough(FRide& R, const FVector& Dir)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FZvAKit& Kit = R.Kit();
	const FVector Nose = R.P + Dir * 380;
	G->Units->RunOver(Nose, 190, R.V);
	// Anything left in the road is shoved aside.
	for (FRide& H : Hulks)
	{
		if (H.HitCd > 0 || FVector::Dist2D(H.P, R.P) > 13 * M || FMath::Abs(H.P.Z - R.P.Z) > 400) continue;
		const FVector To = H.Middle() - R.P;
		const double Ahead_ = (To | Dir) - Kit.HullH.X, Off = To | FVector(-Dir.Y, Dir.X, 0), Reach = H.Kit().HullH.X;
		if (Ahead_ < -Kit.HullH.X || Ahead_ > Reach + 60 || FMath::Abs(Off) > Kit.HullH.Y + Reach * .8) continue;
		H.HitCd = .3f;
		H.bTheirs = true;
		const double Give = FMath::Clamp(Kit.Mass / (Kit.Mass + H.Kit().Mass), .25, .95);
		HurtParts(H, H.Middle() - Dir * Reach, 220, 30, 260);
		Loosen(H, (Dir * R.V.Size() * 1.1 + FVector(-Dir.Y, Dir.X, 0) * (Off < 0 ? -430 : 430)) * Give + FVector(0, 0, 90), FVector(0, 0, Off < 0 ? -50 : 50));
		G->Audio->PlaySparse(TEXT("metal_bend"), .8f, .4f, FMath::FRandRange(.85f, 1.1f), .2f);
	}
	if (FMath::FRand() < GetWorld()->GetDeltaSeconds() * 5) G->Fx->SmokePuff(R.P - Dir * 380 + FVector(0, 0, 30), FLinearColor(.36f, .31f, .25f), 90);
}

void AZvARides::Drive(FRide& R, FRide* Ahead, float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	// Flat tyres and a dead engine slow it down; nothing short of losing it stops it.
	const FZvAKit& Kit = R.Kit();
	const double Pace = Cruise * FMath::Max(.4, 1 - .1 * (Kit.Count(EZvARole::Wheel) - R.Has(EZvARole::Wheel)) - (R.Has(EZvARole::Engine) ? 0 : .4));
	double Want = Pace * (G->WorldGen->Terrain->SurfaceAt(R.P) <= EZvASurf::Grass ? G->Weather.Going() : 1); // dirt roads turn to mud
	R.HitCd -= Dt;
	if (Ahead) Want = FMath::Clamp((Ahead->Along - R.Along - Spacing * .72) * 1.1, 0.0, Pace * 1.25);
	else
	{
		bHeld = false;
		for (int32 B : Roadblocks)
		{
			if (Integrity(B) < .5f) continue;
			const FVector At = Where(B);
			const double D = FVector::Dist2D(At, R.P);
			if (D < 30 * M && InRoad(At, 7.5 * M) && ((At - R.P) | R.R.Vector()) > 0) { bHeld = true; Want = FMath::Min(Want, FMath::Max(0.0, (D - 20 * M) * .8)); }
		}
	}
	if (R.Along < StopAt) Want = FMath::Min(Want, FMath::Max(0.0, (StopAt - R.Along - 9 * M) * .8));
	const double Now = R.V.Size2D();
	const double Speed = FMath::FInterpConstantTo(Now, Want, Dt, Want < Now ? 700. : 220.);
	R.Along += Speed * Dt;
	// Cutting the corner a little keeps the turns round.
	const FVector Was = R.P;
	R.P = (RoadAt(R.Along - 420) + RoadAt(R.Along + 420)) / 2;
	const FVector Dir = (RoadAt(R.Along + 700) - RoadAt(R.Along - 200)).GetSafeNormal2D();
	if (!Dir.IsNearlyZero()) R.R.Yaw += FMath::FindDeltaAngleDegrees(R.R.Yaw, Dir.Rotation().Yaw) * FMath::Min(1.0, Dt * 4.0);
	R.P.Z = Was.Z;
	R.V = Dir * Speed;
	Settle(R, Dt);
	if (Speed > 120) Plough(R, Dir);
	if (R.Type == EZvARide::GunTruck && R.Has(EZvARole::Gun) >= 2 && (R.Timer -= Dt) <= 0) R.Timer = G->Units->Shoot(R.P + FVector(0, 0, 330), 48 * M, 16, .42f) ? FMath::FRandRange(.35f, .6f) : .5f;
	if ((R.Hp < R.MaxHp * .45f || !R.Has(EZvARole::Engine)) && FMath::FRand() < Dt * 7) G->Fx->SmokePuff(R.P + Dir * 220 + FVector(0, 0, 250), FLinearColor(.07f, .065f, .06f), 130);
}

void AZvARides::FlyHelo(FRide& R, float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	R.T += Dt;
	const FVector Was = R.P, In = (R.Pad - R.From) * FVector(1, 1, 0);
	double Pitch = 0;
	if (R.Fly == EFly::Inbound)
	{
		const double U = FMath::Min(R.T / InSeconds, 1.0), Flat = 1 - FMath::Square(1 - FMath::Min(U / .82, 1.0)), Drop = FMath::SmoothStep(.45, 1.0, U);
		R.P = FMath::Lerp(R.From, R.Pad, Flat);
		R.P.Z = FMath::Lerp(R.From.Z, R.Pad.Z, Drop);
		Pitch = 11 * FMath::Sin(UE_DOUBLE_PI * FMath::Clamp((U - .3) / .6, 0.0, 1.0));
		if (U >= 1) { R.Fly = EFly::Landed; R.T = 0; }
	}
	else if (R.Fly == EFly::Landed) { if (R.bGo || R.T > R.Stay) { R.Fly = EFly::Outbound; R.T = 0; } }
	else
	{
		const double U = FMath::Min(R.T / OutSeconds, 1.0);
		R.P = R.Pad + In.GetSafeNormal() * 700 * M * U * U + FVector(0, 0, FMath::SmoothStep(0.0, .7, U) * 110 * M);
		Pitch = -13 * FMath::SmoothStep(.05, .35, U);
		if (U >= 1) R.Fly = EFly::Gone;
	}
	R.V = Dt > 0 ? (R.P - Was) / Dt : FVector::ZeroVector;
	R.R.Pitch = FMath::FInterpTo(R.R.Pitch, Pitch, Dt, 3.f);
	const double Up = R.P.Z - G->WorldGen->HeightAt(R.P.X, R.P.Y);
	if (Up < 28 * M && FMath::FRand() < Dt * 22)
	{
		// Rotor wash
		const double A = FMath::FRandRange(0., 2 * UE_DOUBLE_PI), Rr = FMath::FRandRange(5., 9.) * M;
		G->Fx->SmokePuff(FVector(R.P.X + FMath::Cos(A) * Rr, R.P.Y + FMath::Sin(A) * Rr, G->WorldGen->HeightAt(R.P.X, R.P.Y) + 60), FLinearColor(.42f, .37f, .30f), 170);
	}
	if (Up < 45 * M && R.Has(EZvARole::Gun) && (R.Timer -= Dt) <= 0) R.Timer = G->Units->Shoot(R.P + FVector(0, 0, 150), 60 * M, 22, .45f) ? FMath::FRandRange(.12f, .25f) : .4f;
	const double Far = FVector::Dist2D(R.P, R.Pad);
	G->Audio->KeepLoop(TEXT("rotor"), (float)FMath::Clamp(.5 * (1 - Far / (650 * M)), .02, .5), .25f);
}

void AZvARides::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	FZvATimer Timer(TEXT("rides tick"));
	int32 Ahead = INDEX_NONE;
	for (int32 i = 0; i < Rides.Num(); ++i)
	{
		if (Rides[i].Type == EZvARide::Helo) { FlyHelo(Rides[i], Dt); continue; }
		if (Rides[i].bAlly) { DriveAlly(Rides[i], Dt); continue; }
		Drive(Rides[i], Ahead == INDEX_NONE ? nullptr : &Rides[Ahead], Dt);
		Ahead = i;
	}
	if (Ahead != INDEX_NONE) AZvAGameMode::Get(this)->Audio->KeepLoop(TEXT("truck_engine"), .13f, .25f);
	for (int32 i = Rides.Num() - 1; i >= 0; --i)
	{
		if (Rides[i].bAlly) continue;
		if (Rides[i].Type == EZvARide::Helo ? Rides[i].Fly == EFly::Gone : Rides[i].Along >= Length - 100)
		{
			if (Rides[i].Type != EZvARide::Helo) ++Arrived;
			Rides[i].Body->DestroyComponent();
			Rides.RemoveAt(i);
		}
	}
	TickHulks(Dt);
	// Moved as solid bodies, so loose wreckage and ragdolls are pushed along rather than driven through.
	for (const FRide& R : Rides) R.Body->SetWorldLocationAndRotation(R.Middle(), R.R, false, nullptr, ETeleportType::None);
	// Wrecks cool over most of a minute, a step at a time so the still ones are seldom redrawn.
	if ((CoolIn -= Dt) <= 0)
	{
		CoolIn = 2;
		for (FRide& R : Hulks) if (R.bBurnt && R.Warm > .3f) { R.Warm = FMath::Max(R.Warm - .02f, .3f); bStale = true; }
	}
	Boxes.Begin();
	for (const FRide& R : Rides) Draw(R, Boxes);
	for (const FRide& R : Hulks) if (R.bLoose) Draw(R, Boxes);
	Boxes.Flush();
	if (!bStale) return;
	bStale = false;
	Still.Begin();
	for (const FRide& R : Hulks) if (!R.bLoose) Draw(R, Still);
	Still.Flush();
}

void AZvARides::Draw(const FRide& R, FZvAInstances& To)
{
	const FZvAKit& K = R.Kit();
	const bool bLive = R.MaxHp > 0 && !R.bBurnt && !R.bMarked && !R.bLoose;
	const float Worn = bLive ? .6f * (1 - FMath::Clamp(R.Hp / R.MaxHp, 0.f, 1.f)) : 0;
	for (int32 i = 0; i < K.Parts.Num(); ++i)
	{
		if (R.Parts[i] <= 0) continue;
		const FZvAPart& P = K.Parts[i];
		FLinearColor C = P.bPaint ? P.C * R.Paint : P.C;
		if (R.bBurnt) C = C * .16f + FLinearColor(.022f, .014f, .009f);
		else
		{
			if (P.Role != EZvARole::Frame) C *= .55f + .45f * FMath::Clamp(R.Parts[i] / P.Hp, 0.f, 1.f); // dents and soot
			if (P.Swing == EZvASwing::Beacon && bLive) C = FMath::Fmod(Clock * 3, 1.0) < .5 ? C * 1.6f : FLinearColor(.05f, .12f, .6f);
		}
		const float Heat = bLive ? P.Heat : P.Role == EZvARole::Engine ? R.Warm + .12f : R.Warm;
		const FTransform T = PartAt(R, i);
		if (P.Role != EZvARole::Wheel) { To.Add(FTransform(T.GetRotation(), T.GetLocation(), P.S / 100), C * (1 - Worn), Heat, 0); continue; }
		// Two flat boxes across each other look round enough.
		To.Add(FTransform(T.GetRotation(), T.GetLocation(), P.S * FVector(1, 1, .7) / 100), C, Heat, 0);
		To.Add(FTransform(T.GetRotation(), T.GetLocation(), P.S * FVector(.7, .97, 1) / 100), C, Heat, 0);
	}
}
