#include "ZvAUnits.h"
#include "ZvAOptions.h"
#include "ZvABody.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAMission.h"
#include "ZvASettings.h"
#include "ZvATerrain.h"
#include "ZvARides.h"
#include "ZvAStreet.h"
#include "ZvAWorks.h"
#include "ZvAWorld.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"

enum { Pelvis, Torso, Head, Hair, ArmL, ArmR, ThighL, ThighR, ShinL, ShinR };
static constexpr int32 MaxUnits = 260, MaxRagdolls = 32, MaxFallen = 48, MaxCorpseParts = 2400, RagdollsPerFrame = 5;
static const int32 PartParent[AZvAUnits::NumParts] = {-1, Pelvis, Torso, Head, Torso, Torso, Pelvis, Pelvis, ThighL, ThighR};
static const FLinearColor Flesh(.24f, .015f, .012f);
static float Rnd(float A, float B) { return FMath::FRandRange(A, B); }

AZvAUnits::AZvAUnits()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void AZvAUnits::Setup()
{
	UMaterialInterface* Inst = ZvAMaterial(TEXT("M_Inst"));
	Bodies.Init(this, ZvACube(), Inst, MaxUnits * (NumParts + 1) + 400, true);
	Corpses = FZvAInstances::MakeComponent(this, ZvACube(), Inst, true, false);
	// Load art up front so nothing hitches when the horde arrives.
	auto Keep = [this](UObject* O) { if (O) ArtRefs.AddUnique(O); };
	for (EZvAUnit T : {EZvAUnit::Zombie, EZvAUnit::Runner, EZvAUnit::Brute, EZvAUnit::Civilian, EZvAUnit::Soldier, EZvAUnit::Dummy})
		if (const TArray<FZvACharacterArt>* List = ArtFor(T))
			for (const FZvACharacterArt& A : *List)
			{
				Keep(A.Mesh.LoadSynchronous());
				Keep(A.Idle.LoadSynchronous());
				Keep(A.Crawl.Clip.LoadSynchronous());
				for (const FZvAStride& G : A.Moves) Keep(G.Clip.LoadSynchronous());
				for (const TSoftObjectPtr<UAnimSequenceBase>& C : A.Attacks) Keep(C.LoadSynchronous());
			}
}

float AZvAUnits::HeatOf(EZvAUnit T)
{
	// The dead run cooler than the living, so thermal helps tell them apart.
	return T == EZvAUnit::Civilian || T == EZvAUnit::Soldier ? 1.f : T == EZvAUnit::Dummy ? .55f : .62f;
}

const TArray<FZvACharacterArt>* AZvAUnits::ArtFor(EZvAUnit T) const
{
	static const bool bBlocky = FParse::Param(FCommandLine::Get(), TEXT("ZvABlocky")); // what a copy without the models shows
	if (bBlocky) return nullptr;
	const UZvASettings* S = GetDefault<UZvASettings>();
	const TArray<FZvACharacterArt>* A = nullptr;
	switch (T)
	{
	case EZvAUnit::Zombie: A = &S->Zombies; break;
	case EZvAUnit::Runner: A = S->Runners.Num() ? &S->Runners : &S->Zombies; break;
	case EZvAUnit::Brute: A = S->Brutes.Num() ? &S->Brutes : &S->Zombies; break;
	case EZvAUnit::Civilian: A = &S->Civilians; break;
	case EZvAUnit::Soldier: A = &S->Soldiers; break;
	case EZvAUnit::Dummy: A = &S->Dummies; break;
	default: return nullptr;
	}
	// Only the models that are on this PC: the repository leaves some of them out, and a list with gaps would mix in blocky figures.
	static TArray<FZvACharacterArt> Have[16];
	static uint32 Looked = 0;
	const int32 I = (int32)T & 15;
	if (!(Looked & 1u << I))
	{
		Looked |= 1u << I;
		static const bool bPublic = FParse::Param(FCommandLine::Get(), TEXT("ZvAPublic")); // what a copy from the repository shows
		for (const FZvACharacterArt& X : *A) if (!(bPublic && X.Mesh.ToString().Contains(TEXT("/Zombie"))) && X.Mesh.LoadSynchronous()) Have[I].Add(X);
	}
	return Have[I].Num() ? &Have[I] : nullptr;
}

const FZvACharacterArt* AZvAUnits::ArtOf(const FUnit& U) const
{
	const TArray<FZvACharacterArt>* A = ArtFor(U.Type);
	return A ? &(*A)[U.Look % A->Num()] : nullptr;
}

void AZvAUnits::AttachArt(FUnit& U)
{
	U.Look = NextLook >= 0 ? (uint8)(FirstLook + NextLook) : (uint8)FMath::RandRange(0, 251);
	U.Gait = (uint8)FMath::RandRange(0, 251);
	const FZvACharacterArt* A = ArtOf(U);
	USkeletalMesh* Mesh = A ? A->Mesh.LoadSynchronous() : nullptr; // missing files fall back to the blocky figure
	if (!Mesh) return;
	UZvABody* C = NewObject<UZvABody>(this);
	C->SetupAttachment(RootComponent);
	C->SetSkeletalMeshAsset(Mesh);
	C->SetGirth(U.Girth);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	C->bEnableUpdateRateOptimizations = true; // small on screen, so fewer pose updates
	C->SetWorldScale3D(FVector(A->Scale * U.Scale / 1.3f));
	C->RegisterComponent();
	if (bThermal)
		for (int32 m = 0; m < C->GetNumMaterials(); ++m) C->SetMaterial(m, AZvAGameMode::Get(this)->WorldGen->Paint(FLinearColor::Gray, HeatOf(U.Type)));
	U.Skel = C;
	PickStride(U);
	if (U.IsZombie()) { U.Skin = FLinearColor(.40f, .31f, .25f); U.Shirt = FLinearColor(.13f, .07f, .05f); U.Pants = FLinearColor(.17f, .11f, .08f); } // for the limbs that come off
}

/** Finds the clips made for about this pace, so a slow one shuffles and a quick one does not moonwalk. */
void AZvAUnits::PickStride(FUnit& U)
{
	const FZvACharacterArt* A = U.Skel ? ArtOf(U) : nullptr;
	if (!A || A->Moves.Num() < 2) return;
	auto Off = [&](int32 i)
	{
		const FZvAStride& G = A->Moves[i];
		if (!G.Clip.LoadSynchronous()) return 1e6f; // not on this PC
		return G.Speed > 0 ? FMath::Abs(FMath::Loge(FMath::Max(U.Speed, 1.f) / (G.Speed * (float)U.Skel->GetComponentScale().X))) : 9.f;
	};
	float Best = 1e9f;
	for (int32 i = 0; i < A->Moves.Num(); ++i) Best = FMath::Min(Best, Off(i));
	TArray<int32> Fit;
	for (int32 i = 0; i < A->Moves.Num(); ++i) if (Off(i) < Best + .1f) Fit.Add(i);
	U.Gait = (uint8)Fit[U.Gait % Fit.Num()];
}

void AZvAUnits::PlayArt(FUnit& U)
{
	const FZvACharacterArt* A = U.Skel ? ArtOf(U) : nullptr;
	if (!A) return;
	enum { Moving, Waiting, Attacking, Crawling };
	const int32 Want = U.bCrawl && !A->Crawl.Clip.IsNull() ? Crawling : U.State == EState::Attack && A->Attacks.Num() ? Attacking : U.State == EState::Hold && !A->Idle.IsNull() ? Waiting : Moving;
	const FZvAStride* Step = Want == Crawling ? &A->Crawl : Want == Moving && A->Moves.Num() ? &A->Moves[U.Gait % A->Moves.Num()] : nullptr;
	if (Want != U.AnimState)
	{
		U.AnimState = Want;
		UAnimSequenceBase* Seq = Step ? Step->Clip.LoadSynchronous() : Want == Attacking ? A->Attacks[U.Id % A->Attacks.Num()].LoadSynchronous() : Want == Waiting ? A->Idle.LoadSynchronous() : nullptr;
		if (!Seq && Want == Moving && A->Moves.Num()) { U.Gait = 0; Step = &A->Moves[0]; Seq = Step->Clip.LoadSynchronous(); } // that clip is not on this PC
		if (Seq)
		{
			U.Skel->PlayAnimation(Seq, true);
			U.Skel->SetPosition(U.Seed * Seq->GetPlayLength()); // so a crowd does not move in step
		}
	}
	U.Skel->SetPlayRate(Step && Step->Speed > 0 ? FMath::Clamp(U.V.Size2D() / (Step->Speed * U.Skel->GetComponentScale().X), .25, 2.2) : 1.f);
	const double Lean = U.Down > 0 ? 85 * FMath::Min(U.Down, 1.f) : 0;
	U.Skel->SetWorldLocationAndRotation(U.P, FRotator(Lean, U.Yaw, 0).Quaternion() * FRotator(0, A->YawOffset, 0).Quaternion());
}

void AZvAUnits::Vary(FUnit& U)
{
	const float Build = FMath::FRand(), Pace = FMath::FRand();
	if (U.Type == EZvAUnit::Brute)
	{
		U.Scale = Rnd(2.05f, 2.55f);
		U.Girth = Rnd(1.15f, 1.55f);
		U.Hp *= U.Scale / 2.3f;
		return;
	}
	const bool bFast = U.Type == EZvAUnit::Runner;
	U.Scale *= bFast ? Rnd(.88f, 1.12f) : Rnd(.80f, 1.20f);
	U.Girth = Build < .28f ? Rnd(.62f, .78f) : Build < (bFast ? .28f : .48f) ? Rnd(1.4f, 1.8f) : Rnd(.9f, 1.12f);
	U.Hp *= FMath::Clamp(U.Girth, .8f, 1.5f);
	if (bFast) { U.Speed = Rnd(520, 720); return; }
	// These average out at the pace the missions were timed for, about 270.
	if (Pace < .06f) { U.bCrawl = true; U.Speed = Rnd(70, 105); }
	else if (Pace < .18f) U.Speed = Rnd(95, 125);  // shuffling
	else if (Pace < .75f) U.Speed = Rnd(220, 340); // limping or staggering
	else U.Speed = Rnd(360, 460);                  // hurrying
	if (U.Girth > 1.25f) U.Speed *= .88f;
}

/** No children among them: the guns do not spare anyone. */
void AZvAUnits::Live(FUnit& U, FRandomStream& R)
{
	const float K = R.FRand(), W = R.FRand();
	U.Age = K < .36f ? 0 : K < .76f ? 1 : 2;
	U.Scale *= (.925f + .075f * (R.FRand() + R.FRand())) * (U.Age == 2 ? .965f : 1.f); // most are near the middle
	U.Girth = W < .24f ? R.FRandRange(.72f, .86f) : W < (U.Age == 0 ? .84f : .66f) ? R.FRandRange(.9f, 1.1f) : R.FRandRange(1.2f, 1.6f);
	// Together these cover ground at the pace the missions were timed for, about 325.
	const float Run[] = {R.FRandRange(390.f, 470.f), R.FRandRange(330.f, 410.f), R.FRandRange(225.f, 290.f)}, Walk[] = {R.FRandRange(135.f, 165.f), R.FRandRange(115.f, 145.f), R.FRandRange(65.f, 90.f)};
	const float Far[] = {R.FRandRange(18.f, 30.f), R.FRandRange(13.f, 20.f), R.FRandRange(9.f, 14.f)}, Rest[] = {2, 3, 3.5f};
	const float Heavy = U.Girth > 1.15f ? .92f : 1;
	U.Run = Run[U.Age] * Heavy; U.Walk = Walk[U.Age]; U.Stamina = Far[U.Age] * Heavy; U.Rest = Rest[U.Age] / Heavy;
	U.Breath = R.FRandRange(0.f, U.Stamina);
	U.Speed = U.Run;
	U.Hp *= (U.Age == 2 ? .8f : 1.f) * FMath::Clamp(U.Girth, .9f, 1.2f);
}

/** Old wounds: most have none, some have lost an arm, and the crawlers have lost legs. */
void AZvAUnits::Maim(FUnit& U)
{
	const float R = FMath::FRand();
	const bool bLeft = FMath::RandBool();
	if (U.bCrawl)
	{
		Lose(U, R < .4f ? (bLeft ? ShinL : ShinR) : bLeft ? ThighL : ThighR);
		if (R > .6f) Lose(U, bLeft ? ShinR : ShinL);
	}
	else if (U.Type != EZvAUnit::Brute && R < .14f)
	{
		Lose(U, bLeft ? ArmL : ArmR);
		if (R < .03f) Lose(U, bLeft ? ArmR : ArmL);
	}
}

int32 AZvAUnits::Spawn(EZvAUnit T, const FVector& P, int32 Group, bool bHold, int32 Goal)
{
	// A doubled horde must leave room for the people it is chasing.
	const bool bFriend = T == EZvAUnit::Civilian || T == EZvAUnit::Soldier;
	if (Units.Num() + Dying.Num() >= MaxUnits - (!bFriend && FZvAFun::Now().Has(&FZvAFun::bHorde) ? 60 : 0)) return 0;
	FUnit& U = Units.AddDefaulted_GetRef();
	U.Id = NextId++;
	U.Type = T;
	U.P = FVector(P.X, P.Y, AZvAGameMode::Get(this)->WorldGen->StandAt(P.X, P.Y));
	U.Group = Group;
	U.Goal = (uint8)Goal;
	U.State = bHold ? EState::Hold : EState::Move;
	U.Yaw = Rnd(0, 360);
	U.Phase = Rnd(0, 6);
	U.Seed = Rnd(0, 1);
	const FLinearColor Dead[] = {{.30f, .38f, .22f}, {.36f, .40f, .28f}, {.25f, .33f, .25f}};
	const FLinearColor Rags[] = {{.22f, .17f, .14f}, {.16f, .18f, .20f}, {.30f, .25f, .19f}, {.25f, .10f, .08f}};
	const FLinearColor Human[] = {{.72f, .50f, .36f}, {.42f, .26f, .16f}, {.82f, .62f, .47f}, {.27f, .16f, .10f}};
	const FLinearColor Bright[] = {{.10f, .35f, .62f}, {.75f, .55f, .10f}, {.70f, .20f, .22f}, {.75f, .74f, .70f}, {.20f, .50f, .35f}};
	U.Hair = FLinearColor(.07f, .05f, .04f) * Rnd(.6f, 3.f);
	switch (T)
	{
	case EZvAUnit::Runner: U.Hp = 26; U.Speed = Rnd(560, 680); break;
	case EZvAUnit::Brute: U.Hp = 420; U.Speed = Rnd(170, 210); U.Scale = 2.3f; break;
	case EZvAUnit::Civilian: { U.Hp = 30; FRandomStream R(FMath::Rand()); Live(U, R); break; }
	case EZvAUnit::Soldier: U.Hp = 60; U.Speed = 400; break;
	case EZvAUnit::Dummy: U.Hp = 20; U.Speed = 0; U.State = EState::Hold; break;
	default: U.Hp = 40; U.Speed = Rnd(210, 320); break;
	}
	if (U.IsZombie()) { U.Skin = Dead[FMath::RandRange(0, 2)]; U.Shirt = Rags[FMath::RandRange(0, 3)]; U.Pants = Rags[FMath::RandRange(0, 3)] * .7f; }
	else if (T == EZvAUnit::Civilian) { U.Skin = Human[FMath::RandRange(0, 3)]; U.Shirt = Bright[FMath::RandRange(0, 4)]; U.Pants = FLinearColor(.13f, .16f, .24f); }
	else if (T == EZvAUnit::Soldier) { U.Skin = Human[FMath::RandRange(0, 3)]; U.Shirt = FLinearColor(.24f, .27f, .17f); U.Pants = FLinearColor(.22f, .23f, .16f); U.Hair = FLinearColor(.18f, .20f, .13f); }
	else { U.Skin = FLinearColor(.75f, .60f, .35f); U.Shirt = FLinearColor(.75f, .18f, .08f); U.Pants = U.Skin * .8f; U.Hair = U.Skin; }
	if (T == EZvAUnit::Soldier) { ++SoldiersSent; U.Post = U.P; U.bPost = Group >= 20; }
	const int32 Id = U.Id;
	if (U.IsZombie())
	{
		Vary(U);
		const FZvAFun& Fun = FZvAFun::Now();
		if (const float Tall = Fun.Height(FMath::FRand()); Tall != 1) { U.Scale *= Tall; U.Hp *= Tall > 1 ? 3.f : .5f; }
		U.Speed *= Fun.Speed();
	}
	AttachArt(U);
	if (U.IsZombie()) Maim(U);
	return Id;
}

void AZvAUnits::Pose(const FUnit& U, FPart (&Out)[NumParts]) const
{
	const double S = U.Scale, Move = FMath::Clamp(U.V.Size2D() / 200.0, 0.0, 1.6), W = FMath::Sin(U.Phase);
	const bool bZ = U.IsZombie();
	const double G = U.Girth, Lg = FMath::Sqrt(G);
	const double Lie = U.bCrawl ? -80 : U.Down <= 0 ? 0 : FMath::SmoothStep(0.0, 1.0, FMath::Min((double)U.Down, 1.0)) * 84;
	const FTransform Root(FRotator(Lie, U.Yaw, 0), U.P + FVector(0, 0, Lie != 0 ? 16 * S : 0), FVector(S));
	const double Bob = FMath::Abs(FMath::Cos(U.Phase)) * 4 * Move;
	// Boxes are hung from their joint. Pitch swings them forward.
	auto Limb = [&](int32 I, const FVector& Joint, double Pitch, double Roll, const FVector& Size, double Dir)
	{
		const FQuat Q = FRotator(Pitch, 0, Roll).Quaternion();
		const FVector C = Joint + Q.RotateVector(FVector(0, 0, Dir * Size.Z / 2));
		Out[I].T = FTransform(Q, C, Size / 100.0) * Root;
		Out[I].Joint = Root.TransformPosition(Joint);
		return Joint + Q.RotateVector(FVector(0, 0, Dir * Size.Z));
	};
	const FVector Hip(0, 0, 88 + Bob);
	Limb(Pelvis, Hip + FVector(0, 0, -8), 0, 0, FVector(24 * G, 34 * G, 20), 1);
	const double Lean = bZ ? -14 - 8 * U.Seed : U.Type == EZvAUnit::Dummy ? 0 : -9 * Move;
	const FVector Neck = Limb(Torso, Hip + FVector(0, 0, 8), Lean, bZ ? W * 5 : 0, FVector(26 * G, (U.Type == EZvAUnit::Brute ? 50 : 44) * Lg, 50), 1);
	const double Tilt = bZ ? (U.Seed - .5) * 40 : 0;
	const FVector Crown = Limb(Head, Neck + FVector(2, 0, 2), Lean * .4, Tilt, FVector(24, 22, 27), 1);
	Limb(Hair, Crown + FVector(-2, 0, -7), Lean * .4, Tilt, FVector(27, 25, 10), 1);
	for (int32 s = 0; s < 2; ++s)
	{
		const double Side = s ? 1 : -1, Sw = W * Side;
		const FVector Sh = Neck + FVector(0, Side * (6 + (U.Type == EZvAUnit::Brute ? 25 : 22) * Lg), -7);
		double Arm = -Sw * 48 * Move, Out2 = Side * -5;
		if (U.bCrawl) Arm = 150 + 26 * FMath::Sin(U.Phase + s * UE_PI); // hauling itself along
		else if (bZ) Arm = (U.State == EState::Attack ? 95 + 28 * FMath::Sin(U.Phase * 2 + s) : 68 + 16 * Sw + 18 * (s ? U.Seed : 1 - U.Seed));
		else if (U.Type == EZvAUnit::Dummy) { Arm = 0; Out2 = Side * -78; }
		else if (U.Type == EZvAUnit::Soldier) Arm = 72;
		Limb(s ? ArmR : ArmL, Sh, Arm, Out2, FVector(12 * Lg, 12 * Lg, 60), -1);
		const double Th = Sw * (bZ ? 26 : 42) * Move;
		const FVector Knee = Limb(s ? ThighR : ThighL, Hip + FVector(0, Side * 10, -4), Th, 0, FVector(16 * Lg, 15 * Lg, 43), -1);
		Limb(s ? ShinR : ShinL, Knee, Th - FMath::Max(0.0, -FMath::Cos(U.Phase) * Side) * 46 * Move, 0, FVector(13, 13, 43), -1);
	}
}

bool AZvAUnits::SegmentHit(const FVector& A, const FVector& B, FVector& Out) const
{
	double Best = 1e18;
	for (const FUnit& U : Units)
	{
		const FVector C = U.P + FVector(0, 0, 90 * U.Scale);
		if (FMath::Abs(C.X - B.X) > 6000 || FMath::Abs(C.Y - B.Y) > 6000) continue;
		const FVector Q = FMath::ClosestPointOnSegment(C, A, B);
		if (FVector::Dist(Q, C) > 62 * U.Scale) continue;
		const double D = FVector::DistSquared(A, Q);
		if (D < Best) { Best = D; Out = Q; }
	}
	return Best < 1e18;
}

int32 AZvAUnits::CountZombies() const { int32 N = 0; for (const FUnit& U : Units) N += U.IsZombie(); return N; }
int32 AZvAUnits::CountGroup(int32 G) const { int32 N = 0; for (const FUnit& U : Units) N += U.Group == G; return N; }
int32 AZvAUnits::CountType(EZvAUnit T) const { int32 N = 0; for (const FUnit& U : Units) N += U.Type == T; return N; }

double AZvAUnits::NearestFriendly(const FVector& P) const
{
	double D = 1e12;
	for (const FUnit& U : Units) if (U.IsFriendly()) D = FMath::Min(D, FVector::Dist2D(P, U.P));
	FVector At;
	AZvAGameMode::Get(this)->Rides->Nearest(P, D, At);
	return D;
}

int32 AZvAUnits::Aim(const FVector& From, double Range) const
{
	int32 T = INDEX_NONE;
	for (int32 j = 0; j < Units.Num(); ++j)
		if (Units[j].IsZombie()) { const double D = FVector::Dist2D(From, Units[j].P); if (D < Range) { Range = D; T = j; } }
	return T;
}

bool AZvAUnits::Shoot(const FVector& From, double Range, float Dmg, float Chance)
{
	const int32 T = Aim(From, Range);
	return T != INDEX_NONE && ShootAt(From, Units[T].Id, Dmg, Chance);
}

int32 AZvAUnits::Pick(const FVector& From, double Min, double Range, double Yaw, double Arc) const
{
	TArray<TPair<double, int32>, TInlineAllocator<64>> Near;
	for (int32 j = 0; j < Units.Num(); ++j)
	{
		if (!Units[j].IsZombie()) continue;
		const double D = FVector::Dist2D(From, Units[j].P);
		if (D > Min && D < Range && (Arc >= 180 || FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, (Units[j].P - From).Rotation().Yaw)) < Arc)) Near.Emplace(D, j);
	}
	Near.Sort();
	for (int32 n = 0; n < FMath::Min(Near.Num(), 4); ++n)
	{
		const FVector To = Units[Near[n].Value].P + FVector(0, 0, 130);
		FHitResult H;
		if (!GetWorld()->LineTraceSingleByObjectType(H, From, To, FCollisionObjectQueryParams(ECC_WorldStatic)) || FVector::Dist(H.ImpactPoint, To) < 200) return Units[Near[n].Value].Id;
	}
	return 0;
}

bool AZvAUnits::ShootAt(const FVector& From, int32 Id, float Dmg, float Chance)
{
	const int32 T = Units.IndexOfByPredicate([Id](const FUnit& U) { return U.Id == Id; });
	if (T == INDEX_NONE) return false;
	const FVector B = Units[T].P + FVector(0, 0, 130) + FMath::VRand() * 90, D = (B - From).GetSafeNormal();
	AZvAGameMode::Get(this)->Fx->Streak(From + D * 90, B, 7, FLinearColor(1.f, .75f, .25f), 8, .05f);
	if (FMath::FRand() < Chance) Shots.Add({Units[T].Id, D, Dmg});
	return true;
}

void AZvAUnits::RunOver(const FVector& P, double Radius, const FVector& Vel)
{
	for (int32 i = Units.Num() - 1; i >= 0; --i)
	{
		FUnit& U = Units[i];
		if (!U.IsZombie() || FVector::Dist2D(U.P, P) > Radius) continue;
		if (U.Type == EZvAUnit::Brute) { U.Hp -= 25; U.Down = 1.5f; U.V = Vel * .4; if (U.Hp > 0) continue; }
		Kill(i, Vel * 1.1 + FVector(0, 0, 180), -1, .35f);
	}
}

void AZvAUnits::Order(int32 Group, const FVector& Post, int32 Goal)
{
	const AZvAWorld* World = AZvAGameMode::Get(this)->WorldGen;
	int32 n = 0;
	for (FUnit& U : Units)
	{
		if (U.Group != Group || U.Type != EZvAUnit::Soldier) continue;
		const double A = n++ * 2.4; // spreads any number of them evenly
		U.Post = World->FindOpen(Post + FVector(FMath::Cos(A), FMath::Sin(A), 0) * (2.5 + n * .6) * M, 0, 1.5 * M);
		U.bPost = true;
		U.Goal = (uint8)Goal;
	}
}

void AZvAUnits::Evacuate(int32 Goal)
{
	for (FUnit& U : Units)
		if (U.IsFriendly()) { U.Goal = (uint8)Goal; U.bRun = true; U.State = EState::Move; if (U.Type == EZvAUnit::Soldier) U.Speed = 360; }
}

void AZvAUnits::ShockPass(const FVector& P, double R0, double R1, EZvAWeapon W, float Scale)
{
	FZvAWeaponSpec S = ZvASpec(W);
	S.LethalRadius *= FMath::Sqrt(Scale);
	S.Damage *= Scale;
	if (R0 <= 0) Blast = 0;
	for (int32 i = Units.Num() - 1; i >= 0; --i)
	{
		FUnit& U = Units[i];
		const FVector D = U.P + FVector(0, 0, 90) - P;
		const double R = FMath::Max(D.Size() - 60 * U.Scale, 0.0);
		if (R < R0 || R > R1 || (R == R0 && R0 > 0)) continue;
		// Falls to nothing at the edge of the shockwave; the outer half only knocks people over.
		const double F = R <= S.LethalRadius ? 1 - .45 * R / S.LethalRadius : FMath::Max(0.0, .3 * (1 - (R - S.LethalRadius) / (S.ShockRadius - S.LethalRadius)) - .08);
		const FVector Vel = (D.GetSafeNormal2D() + FVector(0, 0, .55) + FMath::VRand() * .2) * S.Throw * (.25 + F) * Rnd(.8f, 1.2f);
		U.Hp -= S.Damage * F * (U.IsFriendly() && R > S.LethalRadius ? 0 : 1);
		// How badly it comes apart depends on how close it was and how big the shell.
		const float Tear = FMath::Clamp((S.Punch == EZvAPunch::Large ? 1.35f : S.Punch == EZvAPunch::Medium ? 1.0f : .75f) * (float)F * Rnd(.75f, 1.15f), 0.f, 1.f);
		if (U.Hp <= 0) Kill(i, Vel, bTheirs ? -1 : (int32)W, Tear);
		else if (U.IsZombie() && S.Damage * F > 6 && FMath::FRand() < .55f && (U.Type != EZvAUnit::Brute || U.Hp < 200))
		{
			const int32 Limbs[] = {ArmL, ArmR, ThighL, ThighR, ShinL, ShinR};
			Sever(U, Limbs[FMath::RandRange(0, 5)], Vel);
			U.Down = FMath::Max(U.Down, 1.f);
		}
		else if (S.Punch != EZvAPunch::Small && U.Type != EZvAUnit::Brute) { U.Down = FMath::Max(U.Down, Rnd(1.4f, 2.6f)); U.V = Vel * .25; }
	}
	if (R0 > 0)
		for (FZvARagdoll& G : Ragdolls)
		{
			const float Push = S.Throw * FMath::Square(1 - R0 / S.ShockRadius) * .7f;
			auto Hit = [&](const FVector& C) { const double R = FVector::Dist(C, P); return R >= R0 && R < R1; };
			for (UStaticMeshComponent* B : G.Bodies) if (B && Hit(B->GetComponentLocation())) B->AddImpulse(((B->GetComponentLocation() - P).GetSafeNormal() + FVector(0, 0, .5)) * Push, NAME_None, true);
			if (G.Skel && Hit(G.Skel->GetComponentLocation())) G.Skel->AddImpulseToAllBodiesBelow(((G.Skel->GetComponentLocation() - P).GetSafeNormal() + FVector(0, 0, .5)) * Push, NAME_None, true);
		}
}

void AZvAUnits::Burn(const FVector& P, double Radius)
{
	for (FUnit& U : Units)
		if (U.Type != EZvAUnit::Dummy && !U.IsFriendly() && FVector::Dist2D(U.P, P) < Radius && FMath::Abs(U.P.Z - P.Z) < 260 && !AZvAGameMode::Get(this)->WorldGen->IsWading(U.P.X, U.P.Y)) U.Fire = FMath::Max(U.Fire, Rnd(3, 5));
}

void AZvAUnits::Stand(FUnit& U) { U.P.Z = AZvAGameMode::Get(this)->WorldGen->StandAt(U.P.X, U.P.Y); }

/** Takes a limb off something that is still moving. Losing a leg leaves it crawling. */
void AZvAUnits::Sever(FUnit& U, int32 Part, const FVector& Vel)
{
	if (U.Gone & (1 << Part)) return;
	FPart Parts[NumParts];
	Pose(U, Parts);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FLinearColor Col = Part == ArmL || Part == ArmR ? U.Skin : U.Pants;
	for (int32 p = 0; p < NumParts; ++p)
	{
		if ((p != Part && PartParent[p] != Part) || (U.Gone & (1 << p))) continue;
		U.Gone |= 1 << p;
		G->Fx->Limb(Parts[p].T, Parts[p].T.GetScale3D() * 100, Vel * Rnd(.6f, 1.1f) + FVector(0, 0, 250), Col);
	}
	if (U.Type != EZvAUnit::Dummy) { G->Fx->Gore(Parts[Part].Joint, Vel * .5, 3, 7); ++Severed; }
	if (Part >= ThighL && !U.bCrawl) { U.bCrawl = true; U.Speed = FMath::Max(U.Speed * .34f, 60.f); ++Crawlers; }
	Lose(U, Part);
}

void AZvAUnits::Lose(FUnit& U, int32 Part)
{
	for (int32 p = 0; p < NumParts; ++p) if (p == Part || PartParent[p] == Part) U.Gone |= 1 << p;
	if (U.Skel)
	{
		// Imported characters: hide the limb if its bone has one of the usual names.
		static const TCHAR* Names[NumParts][3] = {{}, {}, {}, {}, {TEXT("upperarm_l"), TEXT("LeftArm"), TEXT("mixamorig:LeftArm")}, {TEXT("upperarm_r"), TEXT("RightArm"), TEXT("mixamorig:RightArm")},
			{TEXT("thigh_l"), TEXT("LeftUpLeg"), TEXT("mixamorig:LeftUpLeg")}, {TEXT("thigh_r"), TEXT("RightUpLeg"), TEXT("mixamorig:RightUpLeg")}, {TEXT("calf_l"), TEXT("LeftLeg"), TEXT("mixamorig:LeftLeg")}, {TEXT("calf_r"), TEXT("RightLeg"), TEXT("mixamorig:RightLeg")}};
		for (const TCHAR* Bone : Names[Part]) if (Bone && U.Skel->GetBoneIndex(Bone) != INDEX_NONE) { U.Skel->HideBoneByName(Bone, PBO_Term); break; }
	}
}

void AZvAUnits::Kill(int32 I, const FVector& Vel, int32 Weapon, float Tear)
{
	FUnit U = Units[I];
	Units.RemoveAtSwap(I);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (U.IsFriendly())
	{
		// A building that comes down on a group is one mistake, however many were under it. They still count as lost.
		const bool bSame = Weapon == ByCrush && G->Mission->LiveTime >= LastCrush && G->Mission->LiveTime < LastCrush + 6;
		if (Weapon == ByCrush && !bSame) LastCrush = G->Mission->LiveTime;
		if (Weapon >= 0 && !bSame) { ++FriendlyFire; UE_LOG(LogZvA, Display, TEXT("ZVA_FF %.1f s: type %d group %d by %d at (%.0f, %.0f)"), G->Mission->LiveTime, (int32)U.Type, U.Group, Weapon, U.P.X / M, U.P.Y / M); }
		if (U.Type == EZvAUnit::Civilian) ++CiviliansLost; else ++SoldiersLost;
		if (Weapon < 0) Turning.Add({U.P, 5.f});
		Tear = 0;
	}
	else if (Weapon >= 0)
	{
		if (U.IsZombie()) { if (Weapon == ByCrush) ++Crushed; else if (Weapon == ByFire) ++Burnt; else if (Weapon == ByWire) ++Fried; else ++Kills[Weapon == (int32)EZvAWeapon::Bomblet ? (int32)EZvAWeapon::Cluster : Weapon]; }
		BiggestBlast = FMath::Max(BiggestBlast, ++Blast);
		if (Blast == 6 && Weapon < (int32)EZvAWeapon::Count && ZvASpec((EZvAWeapon)Weapon).Punch == EZvAPunch::Large) G->BigHit();
	}
	else ++TheirKills;
	G->Mission->OnUnitDied(U.Type, U.Group, Weapon);
	if (!U.IsZombie()) { Dying.Add({U, Vel, U.Type == EZvAUnit::Dummy ? Tear : 0.f}); return; }
	G->Works->Bury(U.P);
	const FVector Mid = U.P + FVector(0, 0, (U.bCrawl ? 25 : 110) * U.Scale);
	G->Fx->Gore(Mid, Vel, 2 + FMath::RoundToInt32(Tear * 9), 6 + FMath::RoundToInt32(Tear * 12));
	G->WorldGen->Terrain->Decal(U.P, Rnd(55, 95) * (.7f + Tear) * U.Scale, FLinearColor(.12f, .006f, .005f), .33f);
	if (Tear > .93f && U.Type != EZvAUnit::Brute)
	{
		// Right under it: nothing left to fall over.
		++Burst;
		G->Fx->Gore(Mid, Vel * .6, 12, 10);
		for (int32 n = 0; n < 4; ++n) G->WorldGen->Terrain->Decal(U.P + FMath::VRand() * 230, Rnd(35, 90), FLinearColor(.13f, .007f, .006f), .33f);
		if (U.Skel) U.Skel->DestroyComponent();
		return;
	}
	Dying.Add({U, Vel, Tear});
}

FIntPoint AZvAUnits::Shock(const FVector& P, double R)
{
	FIntPoint Hit(0, 0);
	for (int32 i = Units.Num() - 1; i >= 0; --i)
	{
		FUnit& U = Units[i];
		if (FVector::DistSquared2D(U.P, P) > R * R || FMath::Abs(U.P.Z - P.Z) > 300) continue;
		if (U.Type == EZvAUnit::Brute && U.Hp > 60) { U.Hp -= 25; U.Down = FMath::Max(U.Down, .4f); continue; } // it takes a few seconds
		++(U.IsFriendly() ? Hit.Y : Hit.X);
		Kill(i, FVector(Rnd(-120, 120), Rnd(-120, 120), 210), U.IsFriendly() ? -1 : ByWire);
	}
	return Hit;
}

void AZvAUnits::CrushAt(const FVector& P, double Radius, const FVector& Vel)
{
	for (int32 i = Units.Num() - 1; i >= 0; --i)
	{
		FUnit& U = Units[i];
		if (FVector::Dist2D(U.P, P) > Radius + 30 * U.Scale || FMath::Abs(U.P.Z - P.Z) > 400) continue;
		if (U.Type == EZvAUnit::Brute && U.Hp > 150) { U.Hp -= 150; U.Down = 1.5f; continue; }
		Kill(i, Vel + FMath::VRand() * 120, ByCrush, Rnd(.45f, .92f));
	}
}

void AZvAUnits::StrikeAt(const FVector& P, double Radius, const FVector& Vel, float Mass)
{
	for (int32 i = Units.Num() - 1; i >= 0; --i)
	{
		FUnit& U = Units[i];
		const double Top = (U.bCrawl || U.Down > 0 ? 50 : 180) * U.Scale;
		if (FVector::Dist2D(U.P, P) > Radius + 38 * U.Scale || P.Z < U.P.Z - 30 || P.Z > U.P.Z + Top + Radius) continue;
		const float Hit = FMath::Sqrt(Mass) * Vel.Size() / 95.f;
		U.Hp -= Hit;
		if (U.Hp <= 0) Kill(i, Vel * FMath::Clamp(Mass / 120.f, .2f, .8f), ByCrush, FMath::Clamp(Hit / 260.f, .15f, .9f));
		else if (U.Type != EZvAUnit::Brute) { if (U.IsZombie() && Hit > 12) Sever(U, FMath::RandBool() ? ArmL : ArmR, Vel * .4); U.Down = FMath::Max(U.Down, 1.4f); }
	}
}

void AZvAUnits::MakeRagdoll(const FUnit& U, const FVector& Vel, float Tear)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAWorld* World = G->WorldGen;
	if (Ragdolls.Num() >= MaxRagdolls) RetireRagdoll(0);
	FZvARagdoll R;
	R.Heat = HeatOf(U.Type);
	R.bBleeds = U.IsZombie();
	if (U.Skel)
	{
		if (!U.Skel->GetPhysicsAsset()) { U.Skel->DestroyComponent(); return; }
		U.Skel->SetCollisionProfileName(TEXT("Ragdoll"));
		U.Skel->SetCollisionObjectType(ZvABodyChannel);
		U.Skel->SetCollisionResponseToChannel(ZvABodyChannel, ECR_Ignore);
		U.Skel->SetCollisionResponseToChannel(ECC_PhysicsBody, ZvASoftBodies() ? ECR_Ignore : ECR_Block);
		U.Skel->SetCollisionResponseToChannel(ZvARubbleChannel, ECR_Block);
		U.Skel->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		U.Skel->SetSimulatePhysics(true);
		// One that dies half inside a wreck is eased out, not fired out.
		for (FBodyInstance* Bi : U.Skel->Bodies) if (Bi) Bi->SetMaxDepenetrationVelocity(250.f);
		U.Skel->SetAllPhysicsLinearVelocity(U.V + Vel);
		R.Skel = U.Skel;
		if (Tear > .3f)
		{
			FUnit Tmp = U;
			for (int32 Limb : {ArmL, ArmR, ThighL, ThighR}) if (FMath::FRand() < Tear * .8f) Sever(Tmp, Limb, Vel);
		}
		Ragdolls.Add(MoveTemp(R));
		return;
	}
	FPart Parts[NumParts];
	Pose(U, Parts);
	const FLinearColor Cols[NumParts] = {U.Pants, U.Shirt, U.Skin, U.Hair, U.Skin, U.Skin, U.Pants, U.Pants, U.Pants * .8f, U.Pants * .8f};
	const float Mass[NumParts] = {14, 26, 6, 0, 5, 5, 9, 9, 5, 5};
	const float Weak[NumParts] = {0, .45f, .95f, 0, 1.1f, 1.1f, .8f, .8f, .9f, .9f}; // how easily each joint lets go
	R.Bodies.SetNum(NumParts);
	for (int32 i = 0; i < NumParts; ++i)
	{
		R.Cols.Add(Cols[i]);
		if (i == Hair || (U.Gone & (1 << i))) continue;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(ZvACube());
		C->SetMaterial(0, World->Paint(Cols[i], R.Heat));
		C->SetCollisionProfileName(TEXT("PhysicsActor"));
		C->SetCollisionObjectType(ZvABodyChannel);
		C->SetCollisionResponseToChannel(ZvABodyChannel, ECR_Ignore);
		C->SetCollisionResponseToChannel(ECC_PhysicsBody, ZvASoftBodies() ? ECR_Ignore : ECR_Block);
		C->SetCollisionResponseToChannel(ZvARubbleChannel, ECR_Block);
		C->SetWorldTransform(Parts[i].T);
		C->RegisterComponent();
		C->SetMassOverrideInKg(NAME_None, Mass[i] * U.Scale, true);
		C->SetLinearDamping(.12f);
		C->SetAngularDamping(.9f);
		C->SetSimulatePhysics(true);
		if (FBodyInstance* Bi = C->GetBodyInstance()) Bi->SetMaxDepenetrationVelocity(250.f);
		R.Bodies[i] = C;
	}
	bool bLoose[NumParts] = {};
	for (int32 i = 0; i < NumParts; ++i)
	{
		const int32 Pa = PartParent[i];
		if (Pa < 0 || i == Hair || !R.Bodies[Pa]) continue;
		const bool bMissing = !R.Bodies[i];
		if (bMissing || FMath::FRand() < Tear * Weak[i])
		{
			// Torn through: raw ends on both sides and a spray from the joint.
			const double Sz = (i == Torso ? 30 : i == Head ? 15 : 12) * U.Scale;
			if (R.bBleeds) R.Stumps.Add({Pa, R.Bodies[Pa]->GetComponentTransform().InverseTransformPosition(Parts[i].Joint), Sz});
			if (bMissing) continue;
			if (R.bBleeds) { R.Stumps.Add({i, R.Bodies[i]->GetComponentTransform().InverseTransformPosition(Parts[i].Joint), Sz}); G->Fx->Gore(Parts[i].Joint, Vel * .5, 1, 4); ++Severed; }
			bLoose[i] = true;
			continue;
		}
		UPhysicsConstraintComponent* J = NewObject<UPhysicsConstraintComponent>(this);
		J->SetWorldLocationAndRotation(Parts[i].Joint, Parts[i].T.GetRotation());
		const bool bKnee = i == ShinL || i == ShinR, bTrunk = i == Torso || i == Head;
		J->SetAngularSwing1Limit(ACM_Limited, bTrunk ? 28 : bKnee ? 8 : 60);
		J->SetAngularSwing2Limit(ACM_Limited, bTrunk ? 32 : 70);
		J->SetAngularTwistLimit(ACM_Limited, bTrunk ? 25 : bKnee ? 5 : 40);
		J->SetDisableCollision(true);
		J->RegisterComponent();
		J->SetConstrainedComponents(R.Bodies[Pa], NAME_None, R.Bodies[i], NAME_None);
		R.Joints.Add(J);
	}
	for (int32 i = 0; i < NumParts; ++i)
	{
		if (!R.Bodies[i]) continue;
		const FVector Fly = bLoose[i] ? FMath::VRand() * Vel.Size() * .4 + FVector(0, 0, 180) : FVector::ZeroVector;
		// Upper body catches more of the blast, which starts the tumble.
		R.Bodies[i]->SetPhysicsLinearVelocity(U.V + Fly + Vel * (i == Torso || i == Head ? 1.12 : i >= ThighL ? .82 : 1.0));
		R.Bodies[i]->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * FMath::Min(Vel.Size() * (bLoose[i] ? .8 : .35), 760.0));
	}
	Ragdolls.Add(MoveTemp(R));
}

/** Where a body lies, from the physics itself: the drawn bones are not kept up to date off screen. */
static FVector HipOf(const FZvARagdoll& R)
{
	if (R.Skel && R.Skel->Bodies.Num() && R.Skel->Bodies[0]) return R.Skel->Bodies[0]->GetUnrealWorldTransform().GetLocation();
	return R.Bodies.Num() && R.Bodies[0] ? R.Bodies[0]->GetComponentLocation() : FVector(1e9);
}

TArray<double> AZvAUnits::BodyHeights(const FVector& P, double Radius) const
{
	TArray<double> Out;
	for (const FZvARagdoll& R : Ragdolls)
	{
		const FVector L = HipOf(R);
		if (FVector::Dist2D(L, P) < Radius) Out.Add(L.Z - AZvAGameMode::Get(this)->WorldGen->HeightAt(L.X, L.Y));
	}
	return Out;
}

void AZvAUnits::RetireRagdoll(int32 I)
{
	FZvARagdoll& R = Ragdolls[I];
	for (UPhysicsConstraintComponent* J : R.Joints) if (J) J->DestroyComponent();
	++Settled;
	FHitResult H;
	const FVector Hip = HipOf(R);
	if (GetWorld()->LineTraceSingleByObjectType(H, Hip + FVector(0, 0, 20), Hip - FVector(0, 0, 110), FCollisionObjectQueryParams(ZvARubbleChannel))) ++OnRubble;
	auto Keep = [&](const FTransform& T, const FLinearColor& C)
	{
		const FVector L = T.GetLocation();
		if (L.Z < AZvAGameMode::Get(this)->WorldGen->HeightAt(L.X, L.Y) - 200) return;
		const float D[] = {C.R * .7f, C.G * .7f, C.B * .7f, .27f, 0.f, 0.f};
		int32 K = NextCorpse++ % MaxCorpseParts;
		if (NextCorpse <= MaxCorpseParts) K = Corpses->AddInstance(T, true);
		else Corpses->UpdateInstanceTransform(K, T, true, true, true);
		Corpses->SetCustomData(K, MakeArrayView(D), true);
	};
	for (const FZvARagdoll::FStump& S : R.Stumps)
		if (R.Bodies[S.Body]) Keep(FTransform(R.Bodies[S.Body]->GetComponentQuat(), R.Bodies[S.Body]->GetComponentTransform().TransformPosition(S.Local), FVector(S.Size / 100)), Flesh * 1.3f);
	for (int32 i = 0; i < R.Bodies.Num(); ++i)
	{
		if (!R.Bodies[i]) continue;
		const FTransform T = R.Bodies[i]->GetComponentTransform();
		Keep(T, R.Cols[i]);
		if (i == Head) Keep(FTransform(T.GetRotation(), T.TransformPosition(FVector(0, 0, 40)), T.GetScale3D() * FVector(1.12, 1.12, .37)), R.Cols[Hair]);
		R.Bodies[i]->DestroyComponent();
	}
	if (R.Skel)
	{
		// Freeze it in the pose it landed in. The oldest goes once there are enough.
		R.Skel->SetComponentTickEnabled(false);
		R.Skel->bNoSkeletonUpdate = true;
		R.Skel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Fallen.Add(R.Skel);
		if (Fallen.Num() > MaxFallen) { Fallen[0]->DestroyComponent(); Fallen.RemoveAt(0); }
	}
	Ragdolls.RemoveAt(I);
}

void AZvAUnits::Clear(bool bCorpses)
{
	for (FUnit& U : Units) if (U.Skel) U.Skel->DestroyComponent();
	for (FPendingDeath& D : Dying) if (D.U.Skel) D.U.Skel->DestroyComponent();
	Units.Reset();
	Shots.Reset();
	for (float& F : Gnaw) F = 0;
	Dying.Reset();
	Turning.Reset();
	while (Ragdolls.Num()) RetireRagdoll(0);
	if (bCorpses) { for (USkeletalMeshComponent* C : Fallen) if (C) C->DestroyComponent(); Fallen.Reset(); Corpses->ClearInstances(); NextCorpse = 0; }
}

void AZvAUnits::SetThermal(bool bOn)
{
	bThermal = bOn;
	AZvAWorld* World = AZvAGameMode::Get(this)->WorldGen;
	auto Swap = [&](USkeletalMeshComponent* C, float Heat)
	{
		if (!C) return;
		if (!bOn) { C->EmptyOverrideMaterials(); return; }
		for (int32 m = 0; m < C->GetNumMaterials(); ++m) C->SetMaterial(m, World->Paint(FLinearColor::Gray, Heat));
	};
	for (FUnit& U : Units) Swap(U.Skel, HeatOf(U.Type));
	for (FZvARagdoll& R : Ragdolls) Swap(R.Skel, R.Heat);
	for (USkeletalMeshComponent* C : Fallen) Swap(C, .27f);
}

void AZvAUnits::Tick(float Dt)
{
	Super::Tick(Dt);
	FZvATimer Timer(TEXT("units tick"));
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAWorld* World = G->WorldGen;
	TArray<FVector> Sparks;
	G->Street->Hot(Sparks);

	for (int32 n = 0; n < RagdollsPerFrame && Dying.Num(); ++n)
	{
		const FPendingDeath D = Dying[0];
		Dying.RemoveAt(0);
		MakeRagdoll(D.U, D.Vel, D.Tear);
	}
	for (int32 i = Ragdolls.Num() - 1; i >= 0; --i)
		if ((Ragdolls[i].Age += Dt) > 7.f) RetireRagdoll(i);
	for (int32 i = Turning.Num() - 1; i >= 0; --i)
	{
		if ((Turning[i].T -= Dt) > 0) continue;
		const FVector P = Turning[i].P;
		Turning.RemoveAtSwap(i);
		Spawn(EZvAUnit::Runner, P, 0, false, TurnGoal);
	}

	Burning.Reset();
	for (int32 i = Units.Num() - 1; i >= 0; --i)
	{
		FUnit& U = Units[i];
		if (U.Fire <= 0) continue;
		U.Fire -= Dt;
		U.Hp -= 15 * Dt;
		for (FLinearColor* C : {&U.Skin, &U.Shirt, &U.Pants, &U.Hair}) *C = FMath::Lerp(*C, FLinearColor(.025f, .02f, .018f), FMath::Min(1.f, Dt * .5f));
		if (World->IsWading(U.P.X, U.P.Y)) U.Fire = 0;
		Burning.Add({U.P + FVector(0, 0, (U.bCrawl || U.Down > 0 ? 15 : 80) * U.Scale), .42f * U.Scale});
		if (U.Hp <= 0) Kill(i, U.V * .5 + FVector(0, 0, 40), ByFire);
	}

	TArray<int32> Eaten, Saved, Under, Staked;
	for (int32 i = 0; i < Units.Num(); ++i)
	{
		FUnit& U = Units[i];
		if (U.Down > 0)
		{
			U.Down -= Dt;
			U.V *= FMath::Exp(-4 * Dt);
			const FVector N = U.P + U.V * Dt;
			if (!World->IsBlocked(N)) { U.P = N; Stand(U); }
			continue;
		}
		FVector Want = FVector::ZeroVector;
		if (U.IsZombie() && U.State != EState::Hold)
		{
			int32 Prey = INDEX_NONE;
			double Best = 38 * M;
			for (int32 j = 0; j < Units.Num(); ++j)
			{
				if (!Units[j].IsFriendly()) continue;
				const double D = FVector::Dist2D(U.P, Units[j].P);
				if (D < Best && (Units[j].Group < 60 || D < 15 * M)) { Best = D; Prey = j; } // a gun nest does not draw them off
			}
			FVector RideP;
			const int32 Ride = G->Rides->Nearest(U.P, Best, RideP, 9 * M);
			if (Ride != INDEX_NONE) Prey = INDEX_NONE;
			U.State = EState::Move;
			const double Reach = 110 * U.Scale;
			if (Ride != INDEX_NONE)
			{
				Want = (RideP - U.P).GetSafeNormal2D();
				if (Best < 60 + 40 * U.Scale)
				{
					U.State = EState::Attack;
					if ((U.Timer += Dt) > .9f) { U.Timer = 0; G->Rides->Bite(Ride, U.Type == EZvAUnit::Brute ? 15.f : 2.2f); }
				}
				if (World->IsBlocked(U.P + Want * 5 * M)) Want = World->FlowDir(U.P, U.Goal);
			}
			else
			if (Prey != INDEX_NONE)
			{
				Want = (Units[Prey].P - U.P).GetSafeNormal2D();
				if (Best < Reach)
				{
					U.State = EState::Attack;
					if ((U.Timer += Dt) > .9f) { U.Timer = 0; Units[Prey].Hp -= 20; if (Units[Prey].Hp <= 0) Eaten.AddUnique(Units[Prey].Id); }
				}
				// Walls in the way: take the street route instead.
				if (World->IsBlocked(U.P + Want * 5 * M)) Want = World->FlowDir(U.P, U.Goal);
			}
			else if (World->FlowDistance(U.P, U.Goal) <= 1)
			{
				U.State = EState::Attack;
				Want = (World->GoalAt(U.Goal) - U.P).GetSafeNormal2D();
				Gnaw[U.Goal] += Dt * (U.Type == EZvAUnit::Brute ? 3.f : .5f);
			}
			else Want = World->FlowDir(U.P, U.Goal);
		}
		else if ((U.Type == EZvAUnit::Civilian && U.State != EState::Hold) || U.bRun)
		{
			U.State = EState::Move;
			const bool bThere = World->FlowDistance(U.P, U.Goal) <= 1;
			Want = bThere ? FVector::ZeroVector : World->FlowDir(U.P, U.Goal);
			FVector Flee = FVector::ZeroVector;
			double Close = 1e9;
			for (const FUnit& Z : Units)
				if (Z.IsZombie())
				{
					const FVector D = U.P - Z.P;
					const double L = D.Size2D();
					Close = FMath::Min(Close, L);
					if (L < 14 * M && L > 1) Flee += D / L * (1 - L / (14 * M));
				}
			Want = (Want + Flee.GetClampedToMaxSize(1.2) * .8).GetSafeNormal2D();
			if (bThere && bOpen[U.Goal]) { Saved.Add(U.Id); continue; }
			if (U.Type == EZvAUnit::Civilian && U.Run > 0)
			{
				// They run, then walk until they have their breath back. Nobody stops for breath with the dead close behind.
				U.Breath = FMath::Fmod(U.Breath + Dt, U.Stamina + U.Rest);
				if (const bool bWalk = !U.bRun && Close > 30 * M && U.Breath > U.Stamina; bWalk != U.bWalk) { U.bWalk = bWalk; U.Speed = bWalk ? U.Walk : U.Run; PickStride(U); U.AnimState = -1; }
			}
		}
		else if (U.Type == EZvAUnit::Soldier)
		{
			U.State = EState::Hold;
			if ((U.Timer -= Dt) <= 0)
			{
				U.Timer = Rnd(.6f, 1.3f);
				const int32 T = Aim(U.P, 42 * M);
				if (T != INDEX_NONE) { U.Yaw = (Units[T].P - U.P).Rotation().Yaw; Shoot(U.P + FVector(0, 0, 175), 42 * M, 14, G->Mission->Index ? .22f : .35f); }
			}
			if (U.bPost)
			{
				// Give ground when they get close, then come back. Nobody strays far from the post.
				const FVector Home = (U.Post - U.P) * FVector(1, 1, 0);
				const double Off = Home.Size();
				const int32 T = Aim(U.P, 9 * M);
				if (T != INDEX_NONE && Off < 13 * M) Want = ((U.P - Units[T].P).GetSafeNormal2D() * .8 + Home.GetSafeNormal() * Off / (30 * M)).GetSafeNormal() * .5; // a walk: most of the dead are faster
				else if (Off > (U.V.SizeSquared2D() > 900 ? 1 : 3) * M)
				{
					Want = Home / Off;
					if (Off > 12 * M && (Off > 45 * M || World->IsBlocked(U.P + Want * 5 * M)) && World->FlowDistance(U.P, U.Goal) > 1) Want = World->FlowDir(U.P, U.Goal);
				}
				if (!Want.IsZero()) U.State = EState::Move;
			}
		}

		// Sparks and noise draw the dead. Everybody else keeps away from a live wire.
		if (U.State == EState::Move)
			for (const FVector& E : Sparks)
			{
				const FVector D = E - U.P;
				const double L = D.Size2D();
				if (!U.IsZombie()) { if (L < 9 * M && L > 1) Want = (Want - D.GetSafeNormal2D() * 1.6 * (1 - L / (9 * M))).GetSafeNormal2D(); }
				else if (U.Type != EZvAUnit::Brute && U.Seed < .75f && L < AZvAStreet::Lure && !World->IsBlocked(U.P + D.GetSafeNormal2D() * 3 * M)) { Want = D.GetSafeNormal2D(); break; }
			}
		for (int32 j = 0; j < Units.Num(); ++j)
		{
			if (j == i || U.State == EState::Hold) continue;
			const FVector D = U.P - Units[j].P;
			const double L2 = D.SizeSquared2D(), Gap = 55 * (U.Scale + Units[j].Scale) / 1.5;
			if (L2 < Gap * Gap && L2 > 1) Want += D / FMath::Sqrt(L2) * .8;
		}
		const double Mud = G->Weather.Going();
		const bool bSnowy = G->Weather.White > .5f;
		const bool bWade = U.State != EState::Hold && World->IsWading(U.P.X, U.P.Y);
		const double Spd = (U.State == EState::Attack ? U.Speed * .15 : U.State == EState::Hold ? 0 : U.Speed) * (bWade ? .45 : Mud < 1 && World->Terrain->SurfaceAt(U.P) <= EZvASurf::Grass ? Mud : bSnowy && World->Terrain->SurfaceAt(U.P) != EZvASurf::Cement && World->Terrain->IceTop(U.P.X, U.P.Y) <= AZvATerrain::NoWater ? G->Weather.Trudge() : 1);
		if (bWade && FMath::FRand() < Dt * 2.5f) G->Fx->Splash(FVector(U.P.X, U.P.Y, World->Terrain->WaterAt(U.P.X, U.P.Y)), .22f);
		double Lift = 0;
		bool bStakes = false;
		const float Climb = U.IsZombie() && G->Works->Ditches.Num() ? G->Works->Ditched(U.P, U.Type == EZvAUnit::Brute, Lift, bStakes) : 1.f;
		if (bStakes && U.Type != EZvAUnit::Brute && (U.Hp -= 4 * Dt) <= 0) { Staked.Add(U.Id); continue; }
		U.V = FMath::VInterpTo(U.V, Want.GetClampedToMaxSize2D(1) * Spd * Climb, Dt, Climb < 1 ? 12 : 5);
		U.V.Z = 0;
		const FVector N = U.P + U.V * Dt;
		if (!World->IsBlocked(N) || World->IsBlocked(U.P)) U.P = N;
		else if (!World->IsBlocked(FVector(N.X, U.P.Y, 0))) U.P.X = N.X;
		else if (!World->IsBlocked(FVector(U.P.X, N.Y, 0))) U.P.Y = N.Y;
		if (U.State != EState::Hold) G->Rides->PushOut(U.P, 32 * U.Scale);
		if (U.IsZombie() && U.State != EState::Hold && G->Works->Meet(U.P, U.V * Dt, 24 * U.Scale, U.Type == EZvAUnit::Brute ? 40.f : 2.f, Dt)) U.State = EState::Attack;
		if (World->Terrain->IsHole(U.P.X, U.P.Y)) { Under.Add(U.Id); continue; }
		Stand(U);
		U.P.Z += Lift;
		if (bSnowy)
			if (const double Went = FVector::DistSquared2D(U.P, U.Trod); Went > FMath::Square(2.4 * M))
			{
				if (Went < FMath::Square(5 * M) && World->Terrain->SurfaceAt(U.P) != EZvASurf::Cement) World->Terrain->Track(U.Trod, U.P, (U.bCrawl ? 75 : 48) * U.Scale / 1.3);
				U.Trod = U.P;
			}
		if (U.Gone && FMath::FRand() < Dt * 3) G->Fx->BloodPuff(U.P + FVector(0, 0, U.bCrawl ? 20 : 120));
		if (U.bCrawl && FMath::FRand() < Dt * 1.1f) World->Terrain->Decal(U.P, Rnd(18, 34), FLinearColor(.13f, .007f, .006f), .28f);
		if (U.V.SizeSquared2D() > 400) U.Yaw += FMath::FindDeltaAngleDegrees(U.Yaw, U.V.Rotation().Yaw) * FMath::Min(1.f, Dt * 8);
		U.Phase += Dt * (U.State == EState::Attack ? 7 : FMath::Clamp(U.V.Size2D() / (34 * U.Scale), 0.6, 13.0));
	}
	const AZvAWorld* Map = G->WorldGen;
	auto Find = [&](int32 Id) { return Units.IndexOfByPredicate([&](const FUnit& U) { return U.Id == Id; }); };
	for (const FHurt& S : Shots)
	{
		const int32 I = Find(S.Id);
		if (I != INDEX_NONE && (Units[I].Hp -= S.Dmg) <= 0) Kill(I, S.Dir * 260 + FVector(0, 0, 90), -1);
	}
	Shots.Reset();
	for (int32 Id : Under)
	{
		const int32 I = Find(Id);
		if (I == INDEX_NONE) continue;
		const FVector P = Units[I].P;
		++(Units[I].IsZombie() ? Sunk : SunkOurs);
		G->Fx->Splash(FVector(P.X, P.Y, Map->Terrain->WaterAt(P.X, P.Y)), .6f);
		Kill(I, FVector(0, 0, -150), -1);
	}
	for (int32 Id : Staked) { const int32 I = Find(Id); if (I != INDEX_NONE) Kill(I, FVector(0, 0, -60), -1); }
	for (int32 Id : Eaten) { const int32 I = Find(Id); if (I != INDEX_NONE) Kill(I, FMath::VRand() * 120, -1); }
	for (int32 Id : Saved)
	{
		const int32 I = Find(Id);
		if (I == INDEX_NONE) continue;
		const int32 Went = Units[I].Goal;
		if (Units[I].Skel) Units[I].Skel->DestroyComponent();
		Units.RemoveAtSwap(I);
		++CiviliansSaved;
		++Boarded[Went];
	}

	Bodies.Begin();
	auto Draw = [&](const FUnit& U)
	{
		if (U.Skel)
		{
			if (U.Type != EZvAUnit::Soldier) return;
			// The clips hold the hands where a rifle would be: trigger hand, then the one under the barrel.
			static const FName Trigger(TEXT("hand_r")), Barrel(TEXT("hand_l"));
			const FVector At = U.Skel->GetBoneLocation(Trigger), To = U.Skel->GetBoneLocation(Barrel), Dir = (To - At).GetSafeNormal();
			if (Dir.IsZero()) return;
			const double Sc = U.Skel->GetComponentScale().X;
			const FQuat Q = FRotationMatrix::MakeFromXZ(Dir, FVector::UpVector).ToQuat();
			Bodies.Add(FTransform(Q, At + (Dir * 18 + Q.GetUpVector() * 5) * Sc, FVector(.85, .05, .085) * Sc), FLinearColor(.04f, .04f, .045f), .3f, 0);
			Bodies.Add(FTransform(Q, At + (Dir * 12 - Q.GetUpVector() * 6) * Sc, FVector(.07, .035, .17) * Sc), FLinearColor(.04f, .04f, .045f), .3f, 0);
			return;
		}
		FPart Parts[NumParts];
		Pose(U, Parts);
		const FLinearColor* Cols[NumParts] = {&U.Pants, &U.Shirt, &U.Skin, &U.Hair, &U.Skin, &U.Skin, &U.Pants, &U.Pants, &U.Pants, &U.Pants};
		const float H = HeatOf(U.Type);
		for (int32 p = 0; p < NumParts; ++p) if (U.Gone & (1 << p)) { if (!(U.Gone & (1 << PartParent[p]))) Bodies.Add(FTransform(Parts[p].T.GetRotation(), Parts[p].Joint, FVector(.13) * U.Scale), Flesh, .7f, 0); } else Bodies.Add(Parts[p].T, *Cols[p], p == Head || p == ArmL || p == ArmR ? H : H * .82f, 0);
		if (U.Type == EZvAUnit::Soldier)
		{
			const FTransform R(FRotator(0, U.Yaw, 0), U.P, FVector(U.Scale));
			Bodies.Add(FTransform(FQuat::Identity, FVector(62, 0, 128), FVector(.85, .06, .1)) * R, FLinearColor(.04f, .04f, .045f), .3f, 0);
		}
	};
	for (FUnit& U : Units) { PlayArt(U); Draw(U); }
	for (const FPendingDeath& D : Dying) Draw(D.U);
	// The box ragdolls share this buffer for hair, which has no body of its own.
	for (const FZvARagdoll& R : Ragdolls)
		for (const FZvARagdoll::FStump& St : R.Stumps)
			if (UStaticMeshComponent* B = R.Bodies[St.Body])
			{
				const FVector At = B->GetComponentTransform().TransformPosition(St.Local);
				Bodies.Add(FTransform(B->GetComponentQuat(), At, FVector(St.Size / 100)), Flesh, .8f, 0);
				if (R.Age < 2.2f && FMath::FRand() < Dt * 14 * (1 - R.Age / 2.4f)) G->Fx->BloodPuff(At);
			}
	for (const FZvARagdoll& R : Ragdolls)
		if (R.Bodies.Num() && R.Bodies[Head])
		{
			const FTransform T = R.Bodies[Head]->GetComponentTransform();
			Bodies.Add(FTransform(T.GetRotation(), T.TransformPosition(FVector(0, 0, 40)), T.GetScale3D() * FVector(1.12, 1.12, .37)), R.Cols[Hair], R.Heat, 0);
		}
	Bodies.Flush();
}
