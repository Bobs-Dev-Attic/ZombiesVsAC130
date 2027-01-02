#include "ZvAWorld.h"
#include "ZvAWeather.h"
#include "Async/Async.h"
#include "ZvAAudio.h"
#include "Misc/Parse.h"
#include "Misc/CommandLine.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvARides.h"
#include "ZvATerrain.h"
#include "ZvAUnits.h"
#include "ZvAWorks.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

static const FVector Gone(0, 0, -300000);
static constexpr int32 MaxDebris = 140, MaxRubble = 3600, BodiesPerFrame = 100, WakesPerFrame = 24, MaxTraces = 140, MaxSpan = 2;
static constexpr double Safety = 2.2; // buildings are built to carry this many times their own load
static const FVector FaceDir[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};

const FZvAMatSpec& ZvAMat(EZvAMat Mt)
{
	static const FZvAMatSpec T[] = {
		//  name             colour               dust                   hp   kg/m3  drag  shards bear  solid  J/m2  bounce grip
		{ TEXT("Brick"),    {.33f, .125f, .075f}, {.36f, .20f, .14f},    60, 1900, .02f, 3, true,  true, 16000, .22f, .75f },
		{ TEXT("Plywood"),  {.42f, .29f, .155f},  {.38f, .30f, .19f},    30,  600, .7f,  2, false, true, 6000, .34f, .5f },
		{ TEXT("Stud"),     {.50f, .355f, .20f},  {.40f, .32f, .22f},    48,  550, .1f,  1, true,  false, 16000, .38f, .5f },
		{ TEXT("Drywall"),  {.60f, .59f, .55f},   {.66f, .65f, .62f},    11,  700, .5f,  3, false, false, 1200, .08f, .6f },
		{ TEXT("Concrete"), {.30f, .29f, .275f},  {.42f, .40f, .37f},   150, 2400, .01f, 3, true,  true, 60000, .16f, .8f },
		{ TEXT("Metal"),    {.17f, .165f, .165f}, {.20f, .18f, .16f},   130, 3000, .02f, 1, true,  false, 70000, .42f, .35f },
		{ TEXT("Glass"),    {.10f, .15f, .18f},   {.45f, .50f, .52f},     1, 2500, .02f, 7, false, false, 350, .15f, .3f },
		{ TEXT("Roofing"),  {.13f, .12f, .12f},   {.20f, .18f, .17f},    26,  900, .4f,  2, false, true, 5000, .18f, .8f },
		{ TEXT("Wood"),     {.24f, .15f, .085f},  {.30f, .22f, .14f},    30,  650, .05f, 2, false, false, 8000, .36f, .5f },
	};
	return T[(int32)Mt];
}
double ZvAPunch(EZvAMat Wall, double MassKg, double Speed, double Area)
{
	const double V = Speed / 100, Left = .5 * MassKg * V * V - ZvAMat(Wall).Tough * FMath::Max(Area, .004);
	return Left > 0 ? FMath::Sqrt(2 * Left / MassKg) * 100 : -1;
}

double ZvAFrontArea(const FQuat& Q, const FVector& Size, const FVector& Dir)
{
	const FVector D = Q.UnrotateVector(Dir).GetAbs(), S = Size / 100;
	return D.X * S.Y * S.Z + D.Y * S.X * S.Z + D.Z * S.X * S.Y;
}

void ZvASolveLoads(TArray<FZvALoadBlock>& Blocks)
{
	TMap<FIntVector, int32> Map;
	int32 Top = 0;
	for (int32 i = 0; i < Blocks.Num(); ++i)
	{
		FZvALoadBlock& B = Blocks[i];
		B.Load = 0;
		B.Overhang = -1;
		if (B.bAlive) { Map.Add(B.Cell, i); Top = FMath::Max(Top, B.Cell.Z); }
	}
	static const FIntVector Side[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
	auto At = [&](const FIntVector& C) { const int32* F = Map.Find(C); return F ? *F : -1; };
	TArray<TArray<int32>> Floor;
	Floor.SetNum(Top + 1);
	for (int32 z = 0; z <= Top; ++z) // who is held, from the ground up
	{
		TArray<int32>& Q = Floor[z];
		for (const auto& E : Map)
			if (E.Key.Z == z)
			{
				const int32 Below = z ? At(E.Key - FIntVector(0, 0, 1)) : -1;
				if (z == 0 || (Below >= 0 && Blocks[Below].Overhang >= 0)) { Blocks[E.Value].Overhang = 0; Q.Add(E.Value); }
			}
		for (int32 h = 0; h < Q.Num(); ++h)
			for (const FIntVector& D : Side)
			{
				const int32 N = At(Blocks[Q[h]].Cell + D);
				if (N < 0 || Blocks[N].Overhang >= 0 || Blocks[Q[h]].Overhang >= MaxSpan) continue;
				Blocks[N].Overhang = Blocks[Q[h]].Overhang + 1;
				Q.Add(N);
			}
	}
	for (int32 z = Top; z >= 0; --z) // what they carry, from the roof down, overhangs first
		for (int32 h = Floor[z].Num() - 1; h >= 0; --h)
		{
			FZvALoadBlock& B = Blocks[Floor[z][h]];
			B.Load += B.Weight;
			if (B.Overhang == 0)
			{
				const int32 Below = z ? At(B.Cell - FIntVector(0, 0, 1)) : -1;
				if (Below >= 0) Blocks[Below].Load += B.Load;
				continue;
			}
			TArray<int32, TInlineAllocator<4>> Arms;
			for (const FIntVector& D : Side) { const int32 N = At(B.Cell + D); if (N >= 0 && Blocks[N].Overhang == B.Overhang - 1) Arms.Add(N); }
			// Leverage: hanging weight strains its support more than weight sitting on it.
			for (int32 N : Arms) Blocks[N].Load += B.Load * 1.25f / Arms.Num();
		}
}

static float PatternOf(EZvAMat Mt) { return Mt == EZvAMat::Brick ? 1.f : Mt == EZvAMat::Plywood ? 2.f : Mt == EZvAMat::Concrete ? 3.f : 0.f; }

AZvAWorld::AZvAWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

double AZvAWorld::HeightAt(double X, double Y) const { return Terrain->HeightAt(X, Y); }

double AZvAWorld::StandAt(double X, double Y) const
{
	const double H = FMath::Max(Terrain->HeightAt(X, Y), Terrain->IceTop(X, Y));
	for (const FDeck& D : Decks)
	{
		const FBuilding& B = Buildings[D.B];
		const FBlock& K = B.Blocks[D.I];
		if (!K.bAlive) continue;
		const FVector L = B.Rot.UnrotateVector(FVector(X, Y, K.P.Z) - K.P);
		if (FMath::Abs(L.X) < K.Size.X / 2 + 40 && FMath::Abs(L.Y) < K.Size.Y / 2) return FMath::Max(H, K.P.Z + K.Size.Z / 2);
	}
	return H;
}

bool AZvAWorld::IsWading(double X, double Y) const
{
	const double W = Terrain->WaterAt(X, Y);
	return W > AZvATerrain::NoWater && StandAt(X, Y) < W - 30;
}

int32 AZvAWorld::AddInst(UInstancedStaticMeshComponent* C, const FTransform& T, const FLinearColor& Col, float Heat, float Pattern)
{
	const int32 I = C->AddInstance(T, true);
	SetInst(C, I, Col, Heat, Pattern);
	return I;
}

void AZvAWorld::SetInst(UInstancedStaticMeshComponent* C, int32 I, const FLinearColor& Col, float Heat, float Pattern)
{
	const float D[] = {Col.R, Col.G, Col.B, Heat, 0.f, Pattern};
	C->SetCustomData(I, MakeArrayView(D), true);
}

void AZvAWorld::Generate(int32 Part)
{
	if (Part == 0)
	{
		Terrain = GetWorld()->SpawnActor<AZvATerrain>();
		Terrain->Generate();
		return;
	}
	if (Part == 2) { Furnish(); return; }
	if (Part == 3) { MakeDebris(); return; }
	if (Part == 4)
	{
		RebuildWet();
		RebuildFlow(0);
		bFlowDirty = false;
		UE_LOG(LogZvA, Log, TEXT("World ready: %d structures, %d blocks"), Buildings.Num(), BlockIsm->GetInstanceCount());
		return;
	}
	UMaterialInterface* Inst = ZvAMaterial(TEXT("M_Inst"));
	Solid.Init(0, GridN * GridN);
	for (FField& F : Fields) F.D.Init(MAX_uint16, GridN * GridN);
	Fields[0].Half = 16 * M;
	BlockIsm = FZvAInstances::MakeComponent(this, ZvACube(), Inst, true, true);
	TrimIsm = FZvAInstances::MakeComponent(this, ZvACube(), Inst, false, false);
	HardIsm = FZvAInstances::MakeComponent(this, ZvACube(), Inst, true, true);
	SoftIsm = FZvAInstances::MakeComponent(this, ZvACube(), Inst, true, false);
	RubbleIsm = FZvAInstances::MakeComponent(this, ZvACube(), Inst, true, false);
	RubbleSolid = FZvAInstances::MakeComponent(this, ZvACube(), Inst, false, true);
	RubbleSolid->SetVisibility(false);
	RubbleSolid->SetCollisionObjectType(ZvARubbleChannel);
	RubbleSolid->SetCollisionResponseToAllChannels(ECR_Ignore);
	RubbleSolid->SetCollisionResponseToChannel(ZvABodyChannel, ECR_Block);
	RubbleSolid->SetCanEverAffectNavigation(false);
	BaseIsm = FZvAInstances::MakeComponent(this, ZvACube(), Inst, false, true);
	BuildLights();
	if (ZvAPlace() == EZvAPlace::Valley) BuildValley(); else if (ZvAPlace() == EZvAPlace::Pass) BuildPass(); else if (ZvAPlace() == EZvAPlace::Delta) BuildDelta(); else if (ZvAPlace() == EZvAPlace::Island) BuildIsland(); else if (ZvAPlace() == EZvAPlace::AnLoc) BuildAnLoc(); else if (ZvAPlace() == EZvAPlace::Panama) BuildPanama(); else if (ZvAPlace() == EZvAPlace::London) BuildLondon(); else if (ZvAPlace() == EZvAPlace::Moscow) BuildMoscow(); else if (ZvAPlace() == EZvAPlace::Suburb) BuildSuburb(); else if (ZvAPlace() == EZvAPlace::Capitol) BuildCapitol(); else if (ZvAPlace() == EZvAPlace::Midtown) BuildMidtown(); else if (ZvAPlace() == EZvAPlace::Giza) BuildGiza(); else if (ZvAPlace() == EZvAPlace::Wall) BuildGreatWall(); else if (ZvAPlace() == EZvAPlace::Tibet) BuildTibet(); else if (ZvAPlace() == EZvAPlace::Sydney) BuildSydney(); else if (ZvAPlace() == EZvAPlace::Seattle) BuildSeattle(); else BuildTown();
}

void AZvAWorld::MakeDebris()
{
	for (int32 i = 0; i < (int32)EZvAMat::Count; ++i)
	{
		UPhysicalMaterial* Pm = NewObject<UPhysicalMaterial>(this);
		Pm->Restitution = ZvAMat((EZvAMat)i).Bounce;
		Pm->Friction = Pm->StaticFriction = ZvAMat((EZvAMat)i).Grip;
		Pm->bOverrideRestitutionCombineMode = true;
		Pm->RestitutionCombineMode = EFrictionCombineMode::Max;
		PhysMats.Add(Pm);
	}
	const int32 Most = FParse::Param(FCommandLine::Get(), TEXT("ZvAOldDebris")) ? 230 : MaxDebris;
	for (int32 i = 0; i < Most; ++i)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(ZvACube());
		C->SetCollisionProfileName(TEXT("PhysicsActor"));
		C->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
		C->SetCollisionResponseToChannel(ZvABodyChannel, ECR_Ignore);
		C->SetNotifyRigidBodyCollision(false); // see Tell
		// Nothing listens for overlaps or walks a nav mesh, and both cost time on every move of every piece.
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->OnComponentHit.AddDynamic(this, &AZvAWorld::OnDebrisHit);
		C->SetWorldLocation(Gone);
		C->RegisterComponent();
		C->SetVisibility(false);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DebrisComps.Add(C);
		Debris.AddDefaulted_GetRef().C = C;
	}
	Paint(FLinearColor::Gray, .2f); // loads the paint now rather than at the first big hit
}

int32 AZvAWorld::LiveDebris() const { int32 N = 0; for (const FDebris& D : Debris) N += D.bOn; return N; }

void AZvAWorld::BuildLights()
{
	Sun = NewObject<UDirectionalLightComponent>(this);
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->DynamicShadowDistanceMovableLight = 160000.f;
	Sun->DynamicShadowCascades = 3;
	Sun->CascadeDistributionExponent = 1.6f;
	Sun->RegisterComponent();

	Dome = NewObject<UStaticMeshComponent>(this);
	Dome->SetupAttachment(RootComponent);
	Dome->SetCastShadow(false);
	Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dome->RegisterComponent();

	Fog = NewObject<UExponentialHeightFogComponent>(this);
	Fog->SetupAttachment(RootComponent);
	Fog->SetFogHeightFalloff(.05f);
	Fog->SetStartDistance(30000.f);
	Fog->RegisterComponent();

	Amb = NewObject<USkyLightComponent>(this);
	Amb->SetupAttachment(RootComponent);
	Amb->SetMobility(EComponentMobility::Movable);
	Amb->SkyDistanceThreshold = 500000.f;
	Amb->bLowerHemisphereIsBlack = false;
	Amb->RegisterComponent();
	SetLook(EZvALook::Dusk);
}

void AZvAWorld::SetLook(EZvALook L)
{
	static const bool bDay = FParse::Param(FCommandLine::Get(), TEXT("ZvADay")); // test aid: broad daylight everywhere
	if (bDay) L = EZvALook::Noon;
	struct FLook { FRotator Sun; float Power; FLinearColor SunCol; float Fog; FLinearColor FogCol, Low, High; float Amb; };
	static const FLook Looks[] = {
		/* Dusk     */ {FRotator(-36, 118, 0), 2.5f, {1.f, .74f, .48f}, .006f, {.52f, .36f, .26f}, {.93f, .60f, .38f}, {.30f, .37f, .46f}, .75f},
		/* Dawn     */ {FRotator(-24, -52, 0), 2.3f, {1.f, .66f, .52f}, .009f, {.55f, .40f, .38f}, {.98f, .62f, .50f}, {.36f, .42f, .60f}, .8f},
		/* Overcast */ {FRotator(-58, 60, 0), 1.5f, {.84f, .90f, 1.f}, .012f, {.40f, .43f, .46f}, {.60f, .63f, .66f}, {.38f, .42f, .47f}, 1.15f},
		/* Noon     */ {FRotator(-62, 150, 0), 3.0f, {1.f, .95f, .86f}, .004f, {.45f, .47f, .48f}, {.74f, .74f, .68f}, {.22f, .38f, .60f}, .8f},
		/* Night    */ {FRotator(-42, -120, 0), .28f, {.55f, .70f, 1.f}, .006f, {.018f, .026f, .045f}, {.045f, .06f, .10f}, {.008f, .013f, .03f}, .9f},
		/* Moon     */ {FRotator(-58, -140, 0), .95f, {.58f, .72f, 1.f}, .005f, {.03f, .045f, .075f}, {.08f, .11f, .18f}, {.018f, .03f, .065f}, 2.6f},
		/* Mist     */ {FRotator(-58, -140, 0), .85f, {.66f, .76f, .95f}, .006f, {.115f, .130f, .145f}, {.13f, .145f, .16f}, {.03f, .04f, .06f}, 2.9f},
	};
	const FLook& K = Looks[(int32)L];
	Sun->SetWorldRotation(K.Sun);
	Sun->SetIntensity(K.Power);
	Sun->SetLightColor(K.SunCol);
	LookFog = K.Fog;
	LookPower = K.Power;
	LookAmb = K.Amb;
	LookFogCol = K.FogCol;
	StormRain = StormFlash = 0;
	AirFog = -1;
	SetAir(0);
	Fog->SetFogInscatteringColor(K.FogCol);
	FZvASoup Sky;
	Sky.Ico(FVector::ZeroVector, 9000 * M, 3, FLinearColor::White);
	for (FZvASoup::FTri& T : Sky.Tris)
	{
		const double H = FMath::Clamp((T.A.Z + T.B.Z + T.C.Z) / 3 / (9000 * M), -1.0, 1.0);
		T.Col = FMath::Lerp(K.Low, K.High, (float)FMath::Pow(FMath::Max(H, 0.0), .45));
	}
	Dome->SetStaticMesh(Sky.Build(this, ZvAMaterial(TEXT("M_Sky"))));
	Amb->SetIntensity(K.Amb);
	Amb->RecaptureSky();
}

void AZvAWorld::HideSky(bool bHide)
{
	Fog->SetVisibility(!bHide);
	Dome->SetVisibility(!bHide);
}

void AZvAWorld::SetStorm(float Rain, float Flash)
{
	if (FMath::Abs(Rain - StormRain) < .01f && FMath::Abs(Flash - StormFlash) < .01f) return;
	StormRain = Rain;
	StormFlash = Flash;
	Sun->SetIntensity(LookPower * (1 - .55f * Rain) + 3.2f * Flash);
	Fog->SetFogInscatteringColor(LookFogCol * (1 - .55f * Rain) + FLinearColor(.16f, .18f, .22f) * Flash);
	Amb->SetIntensity(LookAmb * (1 - .15f * Rain) + 2.5f * Flash);
}

void AZvAWorld::ShowCloud(const FZvAWeather& Sky, bool bShow)
{
	CloudIn = bShow && Sky.Now.Cloud > .01f ? FMath::Min(1.f, CloudIn + GetWorld()->GetDeltaSeconds() / 3) : 0.f;
	if (CloudIn > 0 && !CloudBanks.Num())
	{
		// Four shapes, each a heap of flattened lumps that fills an ellipse one unit across.
		UStaticMesh* Shapes[4];
		for (int32 s = 0; s < 4; ++s)
		{
			FRandomStream R(61 + s);
			FZvASoup S;
			auto Lump = [&](double X, double Y, double Size, double Up, double Z, float Shade, int32 Seed)
			{
				const int32 From = S.Tris.Num();
				S.Ico(FVector::ZeroVector, Size, Size > 40 ? 2 : 1, FLinearColor(.40f, .43f, .47f) * Shade, .10, Seed);
				for (int32 t = From; t < S.Tris.Num(); ++t) for (FVector* P : {&S.Tris[t].A, &S.Tris[t].B, &S.Tris[t].C}) { P->Z *= P->Z < 0 ? .4 : Up; *P += FVector(X, Y, Z); }
			};
			// A dim sheet to close the gaps, then rounded heads that crowd together and get smaller towards the rim.
			Lump(0, 0, 80, .35, -6, .82f, s * 100);
			for (int32 k = 0; k < 54; ++k)
			{
				const double Far = FMath::Sqrt((k + .5) / 54), A = k * 2.39996 + R.FRandRange(-.2f, .2f), D = Far * 84;
				Lump(FMath::Cos(A) * D, FMath::Sin(A) * D, FMath::Lerp(21., 12., Far) * R.FRandRange(.8f, 1.25f), R.FRandRange(1.7f, 2.9f), 14 * (1 - Far * Far), R.FRandRange(.88f, 1.1f), s * 100 + k + 1);
			}
			Shapes[s] = S.Build(this, ZvAMaterial(TEXT("M_Vert")));
		}
		for (int32 i = 0; i < FZvAWeather::Banks; ++i)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetMobility(EComponentMobility::Movable);
			C->SetupAttachment(RootComponent);
			C->SetStaticMesh(Shapes[i % 4]);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->RegisterComponent();
			CloudBanks.Add(C);
		}
	}
	for (int32 i = 0; i < CloudBanks.Num(); ++i)
	{
		const FZvAWeather::FBank B = CloudIn > 0 ? Sky.Bank(i) : FZvAWeather::FBank{};
		const double Size = CloudIn > 0 ? B.Size * FMath::SmoothStep(0.f, 1.f, CloudIn) : 0;
		const bool bOn = Size > .02;
		if (CloudBanks[i]->IsVisible() != bOn) CloudBanks[i]->SetVisibility(bOn);
		if (bOn) CloudBanks[i]->SetWorldTransform(FTransform(FRotator(0, B.Yaw, 0), FVector(B.At, Sky.Ceiling), FVector(B.Half.X / 100, B.Half.Y / 100, 14 * M / 100) * FVector(Size, Size, .5 + .5 * Size)));
	}
}

double AZvAWorld::Highest(const FVector& C, double R, double Wide) const
{
	double Z = 0;
	for (int32 i = 0; i < 48; ++i)
		for (int32 k = -1; k <= 1; ++k) { const double A = i * UE_DOUBLE_PI / 24, D = R + k * Wide; Z = FMath::Max(Z, HeightAt(C.X + FMath::Cos(A) * D, C.Y + FMath::Sin(A) * D)); }
	for (const FBuilding& B : Buildings)
	{
		if (B.Alive <= 0 || FMath::Abs(FVector::Dist2D(B.Centre, C) - R) > Wide + B.Radius) continue;
		for (const FBlock& K : B.Blocks) if (K.Hp > 0) Z = FMath::Max(Z, K.P.Z + K.Size.Z / 2);
	}
	return Z;
}

void AZvAWorld::SetAir(float Thick)
{
	if (!Fog || FMath::Abs(Thick - AirFog) < .004f) return;
	AirFog = Thick;
	Fog->SetFogDensity(LookFog + .15f * FMath::Pow(Thick, 1.5f));
	Fog->SetStartDistance(FMath::Lerp(30000.f, 12000.f, FMath::Min(1.f, Thick * 2)));
}

void AZvAWorld::SetSensorLook(bool bThermal)
{
	if (Fog) Fog->SetVisibility(!bThermal);
}

int32 AZvAWorld::AddBlock(FBuilding& B, FIntVector Cell, const FVector& P, const FVector& Size, const FLinearColor& Col, float Hp, EZvAMat Skin, float Heat)
{
	FBlock K;
	K.Cell = Cell; K.P = P; K.Size = Size; K.Col = Col; K.Hp = Hp; K.Heat = Heat; K.Skin = Skin;
	K.Inst = AddInst(BlockIsm, FTransform(B.Rot, P, Size / 100.0), Col, Heat, PatternOf(Skin));
	const int32 I = B.Blocks.Add(MoveTemp(K));
	BlockRef.SetNum(FMath::Max(BlockRef.Num(), B.Blocks[I].Inst + 1));
	BlockRef[B.Blocks[I].Inst] = {(int32)(&B - Buildings.GetData()), I};
	B.Map.Add(Cell, I);
	if (Cell.Z == 0 && !B.bBridge) MarkSolid(B.Blocks[I], B.Rot, 1);
	return I;
}

void AZvAWorld::Finish(FBuilding& B)
{
	FBox Box(ForceInit);
	for (const FBlock& K : B.Blocks) Box += K.P;
	B.Centre = Box.GetCenter();
	B.Radius = Box.GetExtent().Size() + 6 * M;
	B.Alive = B.Blocks.Num();
	if (B.bBridge || B.bIndestructible || B.Blocks[0].Skin == EZvAMat::Metal) return;
	TArray<FZvALoadBlock> L;
	for (const FBlock& K : B.Blocks) L.Add({K.Cell});
	ZvASolveLoads(L);
	for (int32 i = 0; i < L.Num(); ++i) B.Blocks[i].Strength = L[i].Load * Safety + 1.2f;
}

int32 AZvAWorld::AddBuilding(const FVector2D& At, double Yaw, FIntVector Dim, const FLinearColor& Col, float Ruin, EZvAMat Skin)
{
	TArray<int32> Heights;
	for (int32 i = 0; i < Dim.X * Dim.Y; ++i) Heights.Add(Rng.FRand() < Ruin ? Rng.RandRange(FMath::Min(1, Dim.Z), Dim.Z) : Dim.Z);
	return AddShape(At, Yaw, Dim, Col, Skin, [&](int32 x, int32 y, int32 z) { return z < Heights[x * Dim.Y + y]; });
}

int32 AZvAWorld::AddShape(const FVector2D& At, double Yaw, FIntVector Dim, const FLinearColor& Col, EZvAMat Skin, TFunctionRef<bool(int32, int32, int32)> In, float Glassy, double Floor, double Big)
{
	auto Has = [&](int32 x, int32 y, int32 z) { return x >= 0 && y >= 0 && x < Dim.X && y < Dim.Y && z < Dim.Z && In(x, y, z); };
	const int32 Id = Buildings.AddDefaulted();
	FBuilding& B = Buildings[Id];
	B.Rot = FRotator(0, Yaw, 0).Quaternion();
	const FVector S = FVector(4 * M, 4 * M, 3.4 * M) * Big;
	// Stand on the highest corner, on a footing that reaches down to the lowest.
	double Lo = 1e9, Hi = -1e9;
	for (double x = -.5; x <= .51; x += .25)
		for (double y = -.5; y <= .51; y += .25)
		{
			const FVector G = FVector(At, 0) + B.Rot.RotateVector(FVector(x * Dim.X * S.X, y * Dim.Y * S.Y, 0));
			const double H = HeightAt(G.X, G.Y);
			Lo = FMath::Min(Lo, H); Hi = FMath::Max(Hi, H);
		}
	if (Floor < 1e8) Lo = Hi = Floor;
	const FVector Base(At, Hi + 18);
	AddInst(BaseIsm, FTransform(B.Rot, FVector(At, (Lo + Hi) / 2 - 40), FVector(Dim.X * S.X + 50, Dim.Y * S.Y + 50, Hi - Lo + 112) / 100.0), FLinearColor(.25f, .24f, .225f), .17f, 3);

	const bool bSnow = Terrain->SurfaceAt(Base) == EZvASurf::Snow;
	const FLinearColor Glass = ZvAMat(EZvAMat::Glass).Col * .45f, Roof = ZvAPlace() == EZvAPlace::Giza ? Col * .92f : bSnow ? FLinearColor(.6f, .64f, .7f) : ZvAMat(EZvAMat::Roofing).Col;
	for (int32 z = 0; z < Dim.Z; ++z)
		for (int32 x = 0; x < Dim.X; ++x)
			for (int32 y = 0; y < Dim.Y; ++y)
			{
				if (!Has(x, y, z)) continue;
				const FVector L((x - (Dim.X - 1) / 2.0) * S.X, (y - (Dim.Y - 1) / 2.0) * S.Y, (z + .5) * S.Z);
				const int32 I = AddBlock(B, FIntVector(x, y, z), Base + B.Rot.RotateVector(L), S, Col * Rng.FRandRange(.93f, 1.06f), 95.f, Skin);
				FBlock& K = B.Blocks[I];
				const bool Nb[4] = {Has(x + 1, y, z), Has(x - 1, y, z), Has(x, y + 1, z), Has(x, y - 1, z)};
				for (int32 f = 0; f < 4; ++f)
				{
					if (Nb[f]) continue;
					K.Faces |= 1 << f;
					if (Rng.FRand() < 1 - Glassy) continue;
					K.Windowed |= 1 << f;
					const FVector Sz = FaceDir[f].X != 0 ? FVector(14, 170 * Big * Big, 130 * Big) : FVector(170 * Big * Big, 14, 130 * Big);
					K.Trim.Add(AddInst(TrimIsm, FTransform(B.Rot, K.P + B.Rot.RotateVector(FaceDir[f] * 2 * M * Big + FVector(0, 0, 20)), Sz / 100.0), Glass, .2f));
				}
				if (!Has(x, y, z + 1))
				{
					K.bRoof = true;
					K.Trim.Add(AddInst(TrimIsm, FTransform(B.Rot, K.P + FVector(0, 0, S.Z / 2 + 8), FVector(4.14 * Big, 4.14 * Big, .24)), Roof * Rng.FRandRange(.9f, 1.1f), .16f, bSnow ? 0 : 4));
				}
			}
	Finish(B);
	return Id;
}

void AZvAWorld::Obstruct(const FVector& P, const FVector& Size, const FQuat& Rot, int32 Delta)
{
	FBlock K;
	K.P = P;
	K.Size = Size;
	MarkSolid(K, Rot, Delta);
}

bool AZvAWorld::IsWall(const UPrimitiveComponent* C) const { return C && (C == BlockIsm || C == HardIsm); }

void AZvAWorld::Lamps(const FVector2D& A, const FVector2D& B, double Half)
{
	FRandomStream Own(GetTypeHash(FIntPoint((int32)(A.X + B.X), (int32)(A.Y + B.Y))));
	const FVector2D D = (B - A).GetSafeNormal(), Side(-D.Y, D.X);
	int32 n = 0;
	for (double s = 16 * M; s < (B - A).Size() - 8 * M; s += 32 * M, ++n)
	{
		const double W = n & 1 ? 1 : -1;
		const FVector2D P = A + D * s + Side * W * (Half + 90);
		if (Own.FRand() < .22f || IsBlocked(FVector(P, 0)) || Terrain->WaterAt(P.X, P.Y) > AZvATerrain::NoWater) continue;
		Terrain->Plant(AZvATerrain::StreetLight, P, 1, FMath::Fmod(FVector(Side * -W, 0).Rotation().Yaw + 360 + Own.FRandRange(-6.f, 6.f), 360.));
	}
}

void AZvAWorld::AddWaterTower(const FVector2D& P)
{
	for (int32 n = 0; n < 60; ++n)
	{
		const double A = n * 2.4, R = n * 1.1 * M;
		const FVector2D Q = P + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
		bool bClear = Terrain->WaterAt(Q.X, Q.Y) <= AZvATerrain::NoWater && Terrain->SurfaceAt(FVector(Q, 0)) != EZvASurf::Cement;
		for (int32 k = 0; k < 8 && bClear; ++k) { const double B = k * UE_DOUBLE_PI / 4; bClear = !IsBlocked(FVector(Q + FVector2D(FMath::Cos(B), FMath::Sin(B)) * 4.5 * M, 0)); }
		if (bClear) { Terrain->Plant(AZvATerrain::WaterTower, Q, 1, 20); return; }
	}
}

void AZvAWorld::BuildTown()
{
	const FLinearColor Asphalt(.115f, .117f, .122f), Lines(.45f, .42f, .33f), Conc(.27f, .26f, .245f);
	const double Pitch = 64 * M, End = 3.5 * Pitch;
	Terrain->Pave(FVector2D(-52 * M, 0), FVector2D(52 * M, 0), 104 * M, 5.2 * M, Conc);
	for (int32 k = -3; k <= 3; ++k)
	{
		Terrain->Pave(FVector2D(-End, k * Pitch), FVector2D(End, k * Pitch), 11 * M, 5.5 * M, Asphalt);
		Terrain->Pave(FVector2D(k * Pitch, -End), FVector2D(k * Pitch, End), 11 * M, 5.5 * M, Asphalt);
		for (int32 d = -21; d <= 21; ++d)
		{
			if (k == 0 && FMath::Abs(d) < 6) continue;
			Terrain->PaintMark(FVector(d * 10 * M, k * Pitch, 17), FVector(400, 34, 8), 0, Lines);
			Terrain->PaintMark(FVector(k * Pitch, d * 10 * M, 17), FVector(400, 34, 8), 90, Lines);
		}
	}
	Terrain->Pave(FVector2D(End, 0), FVector2D(RangeX - 96 * M, 0), 11 * M, 5.5 * M, Asphalt);

	// Bridges where three of the streets cross the stream
	for (int32 k : {-2, 0, 2})
	{
		const double Y = k * Pitch;
		double X = -160 * M;
		for (double x = -200 * M; x < -120 * M; x += 50) if (Terrain->StreamDistance(x, Y) < Terrain->StreamDistance(X, Y)) X = x;
		const int32 Id = Buildings.AddDefaulted();
		FBuilding& B = Buildings[Id];
		Bridges[k / 2 + 1] = Id;
		B.bBridge = true;
		const double Z0 = HeightAt(X - 17 * M, Y), Z1 = HeightAt(X + 17 * M, Y);
		for (int32 n = 0; n < 4; ++n)
		{
			const double T = (n + .5) / 4;
			Decks.Add({Id, AddBlock(B, {n, 0, 0}, FVector(X + (T * 34 - 17) * M, Y, FMath::Lerp(Z0, Z1, T) - 18), FVector(8.6 * M, 11 * M, 70), Conc, 150.f, EZvAMat::Concrete)});
			for (int32 s = -1; s <= 1; s += 2)
				B.Blocks.Last().Trim.Add(AddInst(TrimIsm, FTransform(FQuat::Identity, B.Blocks.Last().P + FVector(0, s * 535, 75), FVector(8.6, .24, .9)), Conc * .8f, .15f));
		}
		Finish(B);
	}

	// Evacuation point: a bunker inside a blast wall with a gap on each side.
	{
		const int32 Id = Buildings.AddDefaulted();
		FBuilding& B = Buildings[Id];
		B.bIndestructible = true;
		AddBlock(B, {0, 0, 0}, FVector(0, 0, 210), FVector(1600, 1200, 420), FLinearColor(.19f, .21f, .165f), 1e9f, EZvAMat::Concrete);
		AddBlock(B, {0, 0, 1}, FVector(0, 0, 470), FVector(1100, 800, 110), FLinearColor(.16f, .18f, .145f), 1e9f, EZvAMat::Concrete);
		int32 n = 1;
		for (int32 s = -1; s <= 1; s += 2)
			for (int32 d = -4; d <= 4; ++d)
			{
				if (FMath::Abs(d) <= 1) continue;
				AddBlock(B, {n++, 0, 0}, FVector(s * 34 * M, d * 7.2 * M, 125), FVector(220, 700, 250), FLinearColor(.31f, .26f, .175f), 1e9f, EZvAMat::Drywall);
				AddBlock(B, {n++, 0, 0}, FVector(d * 7.2 * M, s * 34 * M, 125), FVector(700, 220, 250), FLinearColor(.31f, .26f, .175f), 1e9f, EZvAMat::Drywall);
			}
		Finish(B);
		AddInst(TrimIsm, FTransform(FQuat::Identity, FVector(0, 0, 530), FVector(6, 1.5, .1)), FLinearColor(.75f, .75f, .7f), .4f);
		AddInst(TrimIsm, FTransform(FQuat::Identity, FVector(0, 0, 532), FVector(1.5, 6, .1)), FLinearColor(.75f, .75f, .7f), .4f);
	}

	const FLinearColor Bricks[] = {{.33f, .125f, .075f}, {.27f, .15f, .10f}, {.38f, .23f, .15f}}, Sidings[] = {{.42f, .40f, .33f}, {.21f, .28f, .31f}, {.36f, .32f, .19f}, {.23f, .27f, .19f}}, Concs[] = {{.30f, .29f, .275f}, {.34f, .315f, .27f}};
	for (int32 i = -3; i < 3; ++i)
		for (int32 j = -3; j < 3; ++j)
		{
			if (i >= -1 && i <= 0 && j >= -1 && j <= 0) continue;
			const FVector2D C((i + .5) * Pitch, (j + .5) * Pitch);
			// Three blocks belong to buildings the missions are about.
			if (i == 1 && j == 1)
			{
				Clinic = AddBuilding(C + FVector2D(11, 12) * M, 0, FIntVector(5, 4, 3), FLinearColor(.50f, .51f, .49f), 0, EZvAMat::Concrete);
				if (const int32* K = Buildings[Clinic].Map.Find(FIntVector(2, 1, 2)))
				{
					FBlock& Top = Buildings[Clinic].Blocks[*K];
					for (const FVector& Sz : {FVector(3.6, 1.15, .14), FVector(1.15, 3.6, .14)}) Top.Trim.Add(AddInst(TrimIsm, FTransform(FQuat::Identity, Top.P + FVector(0, 0, 204), Sz), FLinearColor(.62f, .03f, .025f), .3f));
				}
				const FVector P = PadAt();
				Terrain->Pave(FVector2D(P) - FVector2D(8 * M, 0), FVector2D(P) + FVector2D(8 * M, 0), 16 * M, 4 * M, Conc);
				for (int32 a = 0; a < 24; ++a) { const double T = a * UE_DOUBLE_PI / 12; Terrain->PaintMark(P + FVector(FMath::Cos(T) * 670, FMath::Sin(T) * 670, 17), FVector(40, 130, 8), FMath::RadiansToDegrees(T), FLinearColor(.75f, .62f, .12f)); }
				for (const FVector4& H : {FVector4(-150, 0, 70, 460), FVector4(150, 0, 70, 460), FVector4(0, 0, 300, 70)}) Terrain->PaintMark(P + FVector(H.X, H.Y, 17), FVector(H.Z, H.W, 8), 0, FLinearColor(.8f, .8f, .76f));
				continue;
			}
			if (i == -2 && j == -2) { School = AddBuilding(C + FVector2D(2, 6) * M, 0, FIntVector(7, 4, 2), FLinearColor(.40f, .24f, .10f), 0, EZvAMat::Brick); continue; }
			if (i == 1 && j == -2) { Station = AddBuilding(C + FVector2D(2, -6) * M, 0, FIntVector(5, 4, 2), FLinearColor(.44f, .07f, .045f), 0, EZvAMat::Brick); continue; }
			for (int32 q = 0; q < 4; ++q)
			{
				if (Rng.FRand() > .66f) continue;
				const FVector2D L = C + FVector2D((q & 1 ? 1 : -1) * 13 * M, (q & 2 ? 1 : -1) * 13 * M);
				if (Terrain->StreamDistance(L.X, L.Y) < 30 * M) continue;
				const FIntVector D(Rng.RandRange(3, 5), Rng.RandRange(3, 4), Rng.RandRange(1, Rng.FRand() < .25f ? 6 : 3));
				const float Pick = Rng.FRand();
				const EZvAMat Skin = D.Z >= 4 ? EZvAMat::Concrete : Pick < .55f ? EZvAMat::Brick : EZvAMat::Plywood;
				const FLinearColor Col = Skin == EZvAMat::Concrete ? Concs[Rng.RandRange(0, 1)] : Skin == EZvAMat::Brick ? Bricks[Rng.RandRange(0, 2)] : Sidings[Rng.RandRange(0, 3)];
				AddBuilding(L, Rng.RandRange(0, 1) * 90 + Rng.FRandRange(-2.f, 2.f), D, Col, .28f, Skin);
				if (D.Z < 4) Lots.Add({L + FVector2D(0, (q & 2 ? 1 : -1) * 11.5 * M), q & 2 ? 90. : -90., 9, (i * 7 + j * 5 + q) % 3 == 0});
			}
		}
	const FLinearColor Cars[] = {{.30f, .085f, .06f}, {.10f, .15f, .22f}, {.31f, .30f, .28f}, {.21f, .13f, .075f}};
	FRandomStream Kinds(77); // of its own, so the town stays as it was
	for (int32 n = 0; n < 60; ++n)
	{
		const double Lane = Rng.RandRange(-3, 3) * Pitch + (Rng.FRand() < .5f ? 3 : -3) * M, Along = Rng.FRandRange(-210.f, 210.f) * M;
		const bool bX = Rng.FRand() < .5f;
		const FVector2D P = bX ? FVector2D(Along, Lane) : FVector2D(Lane, Along);
		if (P.Size() < 55 * M || IsBlocked(FVector(P, 0)) || Terrain->StreamDistance(P.X, P.Y) < 21 * M) continue;
		const double Yaw = (bX ? 0 : 90) + Rng.FRandRange(-35.f, 35.f);
		const bool bBig = Rng.FRand() < .15f;
		const float K = Kinds.FRand();
		const FLinearColor Col = Cars[Rng.RandRange(0, 3)];
		// Mostly what people drove, with a few that the army left behind.
		const EZvARide Type = bBig ? K < .5f ? EZvARide::BoxTruck : K < .75f ? EZvARide::ArmyTruck : EZvARide::Bus : K < .62f ? EZvARide::Car : K < .84f ? EZvARide::Pickup : K < .95f ? EZvARide::Humvee : EZvARide::Tank;
		Parked.Add({Type, P, Yaw, Type == EZvARide::Car || Type == EZvARide::Pickup || Type == EZvARide::BoxTruck ? Col : ZvAKit(Type).Paint * .8f});
		Obstruct(FVector(P, HeightAt(P.X, P.Y) + 60), ZvAKit(Type).HullH * 2, FRotator(0, Yaw, 0).Quaternion(), 1);
	}

	for (int32 r = 1; r <= 3; ++r)
		for (int32 a = 0; a < 40; ++a)
		{
			const double T = 2 * UE_DOUBLE_PI * a / 40;
			Terrain->PaintMark(FVector(RangeX + FMath::Cos(T) * r * 28 * M, FMath::Sin(T) * r * 28 * M, 6), FVector(60, 250, 10), FMath::RadiansToDegrees(T), FLinearColor(.55f, .52f, .44f));
		}

	// Plants: gardens and riverbanks in town, woods outside
	auto Try = [&](int32 Kind, const FVector2D& P, double Scale)
	{
		if (FVector2D::Distance(P, FVector2D(RangeX, 0)) < 118 * M || P.Size() < 58 * M || IsBlocked(FVector(P, 0))) return;
		Terrain->Plant(Kind, P, Scale);
	};
	for (int32 n = 0; n < 420; ++n) Try(Rng.FRand() < .7f ? 3 : Rng.RandRange(0, 1), FVector2D(Rng.FRandRange(-222.f, 222.f), Rng.FRandRange(-222.f, 222.f)) * M, Rng.FRandRange(.7f, 1.25f));
	for (int32 n = 0; n < 1500; ++n)
	{
		const double A = Rng.FRandRange(0.f, 2 * UE_PI), R = FMath::Sqrt(Rng.FRandRange(.055f, 1.f)) * 1050 * M;
		const float Pick = Rng.FRand();
		Try(Pick < .2f ? 0 : Pick < .68f ? 1 : Pick < .8f ? 2 : 3, FVector2D(FMath::Cos(A), FMath::Sin(A)) * R, Rng.FRandRange(.8f, 1.8f));
	}
	for (int32 k = -3; k <= 3; ++k)
	{
		// Each stretch between two crossings on its own, so no light stands in a junction.
		for (int32 j = -3; j < 3; ++j)
		{
			const double From = j * Pitch + 7 * M, To = (j + 1) * Pitch - 7 * M;
			if (k != 0 || FMath::Abs(j + .5) > 1) Lamps(FVector2D(From, k * Pitch), FVector2D(To, k * Pitch), 5.5 * M);
			if (k != 0 || FMath::Abs(j + .5) > 1) Lamps(FVector2D(k * Pitch, From), FVector2D(k * Pitch, To), 5.5 * M);
		}
	}
	for (int32 k : {-2, 1, 2}) Streets.Add({FVector2D(-3 * Pitch, k * Pitch), FVector2D(3 * Pitch, k * Pitch), 8.6 * M});
	AddWaterTower(FVector2D(-96, -98) * M);
	AddWaterTower(FVector2D(165, 165) * M);
	// Only held their places against the plants; each vehicle marks its own ground once it is there.
	for (const FParked& K : Parked) Obstruct(FVector(K.At, HeightAt(K.At.X, K.At.Y) + 60), ZvAKit(K.Type).HullH * 2, FRotator(0, K.Yaw, 0).Quaternion(), -1);
}

void AZvAWorld::MarkSolid(const FBlock& B, const FQuat& Rot, int32 Delta)
{
	const int32 CX = CellAt(B.P.X), CY = CellAt(B.P.Y), R = FMath::CeilToInt32(FMath::Max(B.Size.X, B.Size.Y) / 2 / CellSize) + 1;
	for (int32 x = CX - R; x <= CX + R; ++x)
		for (int32 y = CY - R; y <= CY + R; ++y)
		{
			if (x < 0 || y < 0 || x >= GridN || y >= GridN) continue;
			const FVector W((x - GridN / 2 + .5) * CellSize, (y - GridN / 2 + .5) * CellSize, B.P.Z);
			const FVector L = Rot.UnrotateVector(W - B.P);
			if (FMath::Abs(L.X) < B.Size.X / 2 + 50 && FMath::Abs(L.Y) < B.Size.Y / 2 + 50)
				Solid[y * GridN + x] = (uint8)FMath::Clamp(Solid[y * GridN + x] + Delta, 0, 250);
		}
	bFlowDirty = true;
}

bool AZvAWorld::IsBlocked(const FVector& P) const
{
	const int32 X = CellAt(P.X), Y = CellAt(P.Y);
	return X < 0 || Y < 0 || X >= GridN || Y >= GridN || Solid[Y * GridN + X] > 0 || (Wet.Num() && Wet[Y * GridN + X] == 255);
}

FVector AZvAWorld::FindOpen(const FVector& Near, double MinR, double MaxR) const
{
	for (int32 i = 0; i < 80; ++i)
	{
		const double A = FMath::FRandRange(0.0, 2 * UE_DOUBLE_PI), R = FMath::FRandRange(MinR, MaxR + i * 30);
		const FVector P = Near + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0);
		if (!IsBlocked(P) && FlowDistance(P) < MAX_uint16) return P;
	}
	return Near;
}

/** Walking cost per cell: 1 dry, 4 wading, 255 not at all. */
void AZvAWorld::RebuildWet()
{
	Wet.SetNum(GridN * GridN);
	for (int32 y = 0; y < GridN; ++y)
		for (int32 x = 0; x < GridN; ++x)
		{
			const double X = (x - GridN / 2 + .5) * CellSize, Y = (y - GridN / 2 + .5) * CellSize;
			const bool bDeck = StandAt(X, Y) > Terrain->HeightAt(X, Y) + 20;
			Wet[y * GridN + x] = bDeck ? 1 : Terrain->IsImpassable(X, Y) ? 255 : Terrain->WaterAt(X, Y) > AZvATerrain::NoWater ? 4 : 1;
		}
	bFlowDirty = true;
}

void AZvAWorld::TerrainChanged(const FVector& P, double Radius)
{
	Shaken.Emplace(P, Radius);
	Rewet(P, Radius);
}

void AZvAWorld::Rewet(const FVector& P, double Radius)
{
	if (Wet.IsEmpty()) return;
	const AZvAWorks* Works = AZvAGameMode::Get(this)->Works;
	const int32 R = FMath::CeilToInt32(Radius / CellSize) + 1, CX = CellAt(P.X), CY = CellAt(P.Y);
	for (int32 y = FMath::Max(0, CY - R); y <= FMath::Min(GridN - 1, CY + R); ++y)
		for (int32 x = FMath::Max(0, CX - R); x <= FMath::Min(GridN - 1, CX + R); ++x)
		{
			const double X = (x - GridN / 2 + .5) * CellSize, Y = (y - GridN / 2 + .5) * CellSize;
			// The dead do not think of going round a ditch.
			double Lift = 0;
			bool bStakes = false;
			const bool bDeck = StandAt(X, Y) > Terrain->HeightAt(X, Y) + 20 || Works->Ditched(FVector(X, Y, 0), false, Lift, bStakes) < 1;
			// Craters slow walkers down but never trap them.
			Wet[y * GridN + x] = bDeck ? 1 : (Terrain->IsHole(X - 1 * M, Y - 1 * M) || Terrain->IsHole(X + 1 * M, Y - 1 * M) || Terrain->IsHole(X - 1 * M, Y + 1 * M) || Terrain->IsHole(X + 1 * M, Y + 1 * M)) ? 255 : Terrain->HasIce() ? 2 : Wet[y * GridN + x] == 255 ? 255 : Terrain->WaterAt(X, Y) > AZvATerrain::NoWater ? 4 : 2;
		}
	bFlowDirty = true;
}

void AZvAWorld::SetGoal(int32 Field, const FVector& P, double Half, bool bNow)
{
	Fields[Field].P = FVector(P.X, P.Y, 0);
	Fields[Field].Half = Half;
	if (bNow) RebuildFlow(Field);
	else Fields[Field].bDirty = true;
}

void AZvAWorld::RebuildFlow(int32 Field)
{
	FZvATimer Timer(TEXT("flow map"));
	if (SolvingField == Field) { Solving.Wait(); SolvingField = -1; } // it was for the old goal
	Fields[Field].bDirty = false;
	Fields[Field].D = SolveFlow(Solid, Wet, Fields[Field].P, Fields[Field].Half);
}

TArray<uint16> AZvAWorld::SolveFlow(const TArray<uint8>& Solid, const TArray<uint8>& Wet, const FVector& P, double Half)
{
	TArray<uint16> Flow;
	Flow.Init(MAX_uint16, GridN * GridN);
	TArray<int32> Ring[8]; // costs are at most 4, so eight buckets in rotation are enough
	const int32 R = FMath::CeilToInt32(Half / CellSize) + 1, CX = CellAt(P.X), CY = CellAt(P.Y);
	for (int32 x = FMath::Max(CX - R, 0); x <= FMath::Min(CX + R, GridN - 1); ++x)
		for (int32 y = FMath::Max(CY - R, 0); y <= FMath::Min(CY + R, GridN - 1); ++y)
		{
			if (FMath::Abs((x - GridN / 2 + .5) * CellSize - P.X) > Half || FMath::Abs((y - GridN / 2 + .5) * CellSize - P.Y) > Half) continue;
			if (!Solid[y * GridN + x] && Wet[y * GridN + x] != 255) { Flow[y * GridN + x] = 0; Ring[0].Add(y * GridN + x); }
		}
	int32 Empty = 0;
	for (int32 D = 0; Empty < 8; ++D)
	{
		TArray<int32> Q = MoveTemp(Ring[D & 7]);
		Ring[D & 7].Reset();
		Empty = Q.Num() ? 0 : Empty + 1;
		for (int32 I : Q)
		{
			if (Flow[I] != D) continue;
			const int32 X = I % GridN, Y = I / GridN;
			const int32 NX[4] = {X + 1, X - 1, X, X}, NY[4] = {Y, Y, Y + 1, Y - 1};
			for (int32 k = 0; k < 4; ++k)
			{
				if (NX[k] < 0 || NY[k] < 0 || NX[k] >= GridN || NY[k] >= GridN) continue;
				const int32 J = NY[k] * GridN + NX[k];
				if (Solid[J] || Wet[J] == 255) continue;
				const int32 V = D + Wet[J];
				if (V >= Flow[J]) continue;
				Flow[J] = (uint16)V;
				Ring[V & 7].Add(J);
			}
		}
	}
	return Flow;
}

double AZvAWorld::FlowDistance(const FVector& P, int32 Field) const
{
	const TArray<uint16>& Flow = Fields[Field].D;
	const int32 X = CellAt(P.X), Y = CellAt(P.Y);
	return (X < 0 || Y < 0 || X >= GridN || Y >= GridN) ? MAX_uint16 : Flow[Y * GridN + X];
}

FVector AZvAWorld::FlowDir(const FVector& P, int32 Field) const
{
	const TArray<uint16>& Flow = Fields[Field].D;
	const int32 X = CellAt(P.X), Y = CellAt(P.Y);
	FVector Best = (Fields[Field].P - P).GetSafeNormal2D();
	double BestV = FlowDistance(P, Field);
	for (int32 dx = -2; dx <= 2; ++dx)
		for (int32 dy = -2; dy <= 2; ++dy)
		{
			const int32 x = X + dx, y = Y + dy;
			if ((!dx && !dy) || x < 0 || y < 0 || x >= GridN || y >= GridN) continue;
			// Do not cut across a solid corner.
			const int32 mx = X + FMath::Sign(dx), my = Y + FMath::Sign(dy);
			if (Solid[my * GridN + mx] || Solid[Y * GridN + mx] || Solid[my * GridN + X]) continue;
			const double V = Flow[y * GridN + x] + FMath::Sqrt((double)(dx * dx + dy * dy)) * .01;
			if (V >= BestV) continue;
			BestV = V;
			Best = (FVector((x - GridN / 2 + .5) * CellSize, (y - GridN / 2 + .5) * CellSize, 0) - FVector(P.X, P.Y, 0)).GetSafeNormal();
		}
	return Best;
}

TArray<FVector2D> AZvAWorld::Route(const FVector& From, int32 Field, double Short) const
{
	TArray<FVector2D> Way = {FVector2D(From)};
	FVector P = From;
	for (int32 n = 1; n < 400 && FlowDistance(P, Field) > Short; ++n)
	{
		P += FlowDir(P, Field) * CellSize;
		if (n % 3 == 0) Way.Add(FVector2D(P)); // every third step keeps it from zigzagging
	}
	Way.Add(FVector2D(P));
	return Way;
}

UMaterialInstanceDynamic* AZvAWorld::Paint(const FLinearColor& Col, float Heat)
{
	auto Q = [](float V) { return (uint32)FMath::Clamp(FMath::RoundToInt32(V * 20), 0, 31); };
	const uint32 Key = Q(Col.R) | Q(Col.G) << 5 | Q(Col.B) << 10 | Q(Heat) << 15;
	if (TObjectPtr<UMaterialInstanceDynamic>* F = Paints.Find(Key)) return *F;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(ZvAMaterial(TEXT("M_Param")), this);
	D->SetVectorParameterValue(TEXT("Color"), Col);
	D->SetScalarParameterValue(TEXT("Heat"), Heat);
	Paints.Add(Key, D);
	return D;
}

/** Test aid: -ZvAFloaty brings back the old behaviour, where loose pieces could stay in the air. */
static bool Floaty() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZvAFloaty")); return b; }

double AZvAWorld::SurfaceUnder(const FVector& P) const
{
	const double G = HeightAt(P.X, P.Y);
	FHitResult H;
	if (P.Z > G && GetWorld()->LineTraceSingleByObjectType(H, P, FVector(P.X, P.Y, G - 20), FCollisionObjectQueryParams(ECC_WorldStatic))) return FMath::Max(G, H.ImpactPoint.Z);
	return G;
}

/** Whether something is under a lying piece. One end is enough only for pieces that have just come to rest leaning on something. */
bool AZvAWorld::IsHeld(const FRest& R, bool bAtRest) const
{
	constexpr double Slack = 18;
	const FVector H = R.Size / 2, A[3] = {R.Q.GetAxisX(), R.Q.GetAxisY(), R.Q.GetAxisZ()};
	double Thick = 1e9;
	int32 Long = 0;
	for (int32 a = 0; a < 3; ++a)
	{
		Thick = FMath::Min(Thick, H[a] / FMath::Max(FMath::Abs(A[a].Z), .01));
		if (H[a] > H[Long]) Long = a;
	}
	if (R.P.Z - Thick - SurfaceUnder(R.P) < Slack) return true;
	const FVector E = A[Long] * H[Long] * .9;
	auto End = [&](const FVector& P) { return P.Z - H.GetMin() - SurfaceUnder(P) < Slack; };
	const bool b0 = End(R.P + E), b1 = End(R.P - E);
	return bAtRest ? b0 || b1 : b0 && b1;
}

void AZvAWorld::Rubble(const FTransform& T, const FLinearColor& Col, bool bSettled)
{
	const int32 I = NextRubble++ % MaxRubble;
	if (NextRubble <= MaxRubble) { AddInst(RubbleIsm, T, Col, .22f); Rests.SetNum(I + 1); }
	else { RubbleIsm->UpdateInstanceTransform(I, T, true, true, true); SetInst(RubbleIsm, I, Col, .22f, 0); }
	Slips.RemoveAll([I](const FSlip& S) { return S.I == I; });
	FRest& R = Rests[I];
	R.P = T.GetLocation();
	R.Q = T.GetRotation();
	R.Size = T.GetScale3D() * 100;
	R.bHigh = R.P.Z - R.Size.GetMax() * .5 > HeightAt(R.P.X, R.P.Y) + 15;
	Solidify(I);
	if (bSettled && !Floaty() && !IsHeld(R, true)) Slips.Add({I, 0, 0, FQuat::Identity});
}

/** Gives a large enough piece a solid shape where it lies. The newest few hundred have one; older ones lose theirs. */
void AZvAWorld::Solidify(int32 Rest)
{
	constexpr int32 Most = 250;
	FRest& R = Rests[Rest];
	const double Long = R.Size.GetMax(), Thin = R.Size.GetMin(), Mid = R.Size.X + R.Size.Y + R.Size.Z - Long - Thin;
	const bool bWant = !ZvASoftBodies() && Long > 90 && Mid > 45 && Thin > 12;
	if (!bWant && R.Solid < 0) return;
	const FTransform T = bWant ? FTransform(R.Q, R.P, R.Size / 100) : FTransform(FQuat::Identity, Gone, FVector(.1));
	if (R.Solid >= 0) { RubbleSolid->UpdateInstanceTransform(R.Solid, T, true, false, true); return; }
	if (SolidOf.Num() < Most) { R.Solid = SolidOf.Add(Rest); RubbleSolid->AddInstance(T, true); return; }
	R.Solid = NextSolid++ % Most;
	Rests[SolidOf[R.Solid]].Solid = -1;
	SolidOf[R.Solid] = Rest;
	RubbleSolid->UpdateInstanceTransform(R.Solid, T, true, false, true);
}

/** Rubble lies still until what it lies on goes; then it drops to the next thing down. */
void AZvAWorld::TickRubble(float Dt)
{
	if (Floaty()) { Shaken.Reset(); return; }
	for (const auto& S : Shaken)
		for (int32 i = 0; i < Rests.Num(); ++i)
		{
			FRest& R = Rests[i];
			if (FVector::DistSquared2D(R.P, S.Key) > FMath::Square(S.Value + 100) || Slips.ContainsByPredicate([i](const FSlip& X) { return X.I == i; })) continue;
			// Most of it lies on the ground, where the height map answers without a trace.
			if (!R.bHigh && R.P.Z - R.Size.GetMax() * .5 < HeightAt(R.P.X, R.P.Y)) continue;
			if (!IsHeld(R, false)) Slips.Add({i, 0, 0, FQuat::Identity});
		}
	Shaken.Reset();
	// Anything missed above, a few at a time: a lying piece whose lowest corner is well off the ground needs something under it.
	for (int32 n = FMath::Min(24, Rests.Num()); n > 0; --n)
	{
		const int32 i = NextRest++ % Rests.Num();
		const FRest& R = Rests[i];
		const FVector H = R.Size / 2;
		const double Low = R.P.Z - FMath::Abs(R.Q.GetAxisX().Z) * H.X - FMath::Abs(R.Q.GetAxisY().Z) * H.Y - FMath::Abs(R.Q.GetAxisZ().Z) * H.Z;
		if (Low < HeightAt(R.P.X, R.P.Y) + 25 || Slips.ContainsByPredicate([i](const FSlip& X) { return X.I == i; }) || IsHeld(R, true)) continue;
		Slips.Add({i, 0, 0, FQuat::Identity});
	}
	const int32 Was = Slips.Num();
	for (int32 n = Slips.Num() - 1; n >= 0; --n)
	{
		FSlip& S = Slips[n];
		FRest& R = Rests[S.I];
		if (S.V == 0)
		{
			++Slipped;
			S.Z = SurfaceUnder(R.P);
			const bool bGround = S.Z < HeightAt(R.P.X, R.P.Y) + 5;
			S.Q = ZvALieFlat(R.Q, R.Size, bGround ? Terrain->NormalAt(R.P.X, R.P.Y) : FVector::UpVector);
			S.Z += R.Size.GetMin() * .5;
			R.bHigh = !bGround;
		}
		S.V += 980 * Dt;
		R.P.Z -= S.V * Dt;
		R.Q = FQuat::Slerp(R.Q, S.Q, 1 - FMath::Exp(-7 * Dt));
		const bool bDown = R.P.Z <= S.Z;
		if (bDown) { R.P.Z = S.Z; R.Q = S.Q; }
		RubbleIsm->UpdateInstanceTransform(S.I, FTransform(R.Q, R.P, R.Size / 100), true, false, true);
		if (bDown) { Solidify(S.I); Slips.RemoveAtSwap(n); }
	}
	if (Was) RubbleIsm->MarkRenderInstancesDirty();
}

/**
 * Spreads out from the ground through everything that touches, and lists what it never reached. The load solver
 * only knows whole storeys; this is for the odd sheet or panel left in the air once its neighbours are gone.
 */
void AZvAWorld::FindHanging(int32 BI, TArray<FHang>& Out) const
{
	const FBuilding& B = Buildings[BI];
	if (B.bFalling || B.bBridge || B.bIndestructible || B.Alive <= 0 || !B.Blocks.ContainsByPredicate([](const FBlock& K) { return K.bAlive && K.bOpen; })) return;
	struct FNode { int32 N; FVector Lo, Hi; bool bHeld; };
	TArray<TArray<FNode>> Nodes;
	TArray<int32> Left;
	TArray<TPair<int32, int32>> Front;
	Nodes.SetNum(B.Blocks.Num());
	Left.SetNumZeroed(B.Blocks.Num());
	for (int32 i = 0; i < B.Blocks.Num(); ++i)
	{
		const FBlock& K = B.Blocks[i];
		if (!K.bAlive) continue;
		const FVector C = B.Rot.UnrotateVector(K.P - B.Blocks[0].P);
		const double Floor = C.Z - K.Size.Z / 2;
		auto Add = [&](int32 N, const FVector& L, const FVector& Size)
		{
			const bool bHeld = K.Cell.Z == 0 && C.Z + L.Z - Size.Z / 2 < Floor + 12;
			if (bHeld) Front.Emplace(i, Nodes[i].Num()); else ++Left[i];
			Nodes[i].Add({N, C + L - Size / 2, C + L + Size / 2, bHeld});
		};
		if (!K.bOpen) Add(-1, FVector::ZeroVector, K.Size);
		else for (int32 n = 0; n < K.Pieces.Num(); ++n) if (K.Pieces[n].bAlive) Add(n, K.Pieces[n].L, K.Pieces[n].Size);
	}
	// Box round each block's pieces, so whole neighbours can be skipped at once.
	TArray<FBox> Around;
	for (const TArray<FNode>& N : Nodes) { FBox& Bx = Around.Emplace_GetRef(ForceInit); for (const FNode& X : N) Bx += FBox(X.Lo, X.Hi); }
	auto Touch = [](const FNode& X, const FNode& Y)
	{
		// Side by side across a real edge, not just corner to corner. Wall layers have a hand's width of air between them.
		const FVector O = X.Hi.ComponentMin(Y.Hi) - X.Lo.ComponentMax(Y.Lo);
		return O.X > -24 && O.Y > -24 && O.Z > -9 && (O.X > 4) + (O.Y > 4) + (O.Z > 4) >= 2;
	};
	for (int32 f = 0; f < Front.Num(); ++f)
	{
		const int32 I = Front[f].Key;
		const FNode X = Nodes[I][Front[f].Value];
		for (const FIntVector& D : {FIntVector(0, 0, 0), FIntVector(1, 0, 0), FIntVector(-1, 0, 0), FIntVector(0, 1, 0), FIntVector(0, -1, 0), FIntVector(0, 0, 1), FIntVector(0, 0, -1)})
		{
			const int32* Nb = B.Map.Find(B.Blocks[I].Cell + D);
			if (!Nb || Left[*Nb] == 0 || !Around[*Nb].ExpandBy(25).Intersect(FBox(X.Lo, X.Hi))) continue;
			for (int32 n = 0; n < Nodes[*Nb].Num(); ++n)
			{
				FNode& Y = Nodes[*Nb][n];
				if (Y.bHeld || !Touch(X, Y)) continue;
				Y.bHeld = true;
				--Left[*Nb];
				Front.Emplace(*Nb, n);
			}
		}
	}
	for (int32 i = 0; i < Nodes.Num(); ++i) if (Left[i]) for (const FNode& X : Nodes[i]) if (!X.bHeld) Out.Add({BI, i, X.N});
}

FIntPoint AZvAWorld::CountFloating() const
{
	TArray<FHang> H;
	for (int32 b = 0; b < Buildings.Num(); ++b) FindHanging(b, H);
	int32 N = 0;
	for (int32 i = 0; i < Rests.Num(); ++i) N += !Slips.ContainsByPredicate([i](const FSlip& S) { return S.I == i; }) && !IsHeld(Rests[i], true);
	return {H.Num(), N};
}

void AZvAWorld::SpawnDebris(EZvAMat Mt, const FTransform& T, const FVector& Size, const FVector& Vel, const FLinearColor& Col, float MassKg)
{
	const FZvAMatSpec& S = ZvAMat(Mt);
	const float Mass = MassKg > 0 ? MassKg : (float)(Size.X * Size.Y * Size.Z * 1e-6 * S.Density);
	AZvAFx* Fx = AZvAGameMode::Get(this)->Fx;
	if (!Fx) return;
	// Small or surplus pieces are drawn flying but not simulated; some are left lying about.
	if (MassKg <= 0 && (PhysicsBudget <= 0 || Mass < 5 || (PhysicsBudget < 16 && Mass < 45)))
	{
		Fx->Shard(T, Size, Vel, Col, Mass, (uint8)Mt);
		if (Rng.FRand() < .3f)
		{
			const FVector P = T.GetLocation() + Vel.GetClampedToMaxSize2D(900) * Rng.FRandRange(.1f, .8f);
			if (Terrain->WaterAt(P.X, P.Y) <= AZvATerrain::NoWater)
				Rubble(FTransform(FRotator(Rng.FRandRange(-9.f, 9.f), 0, Rng.FRandRange(-9.f, 9.f)).Quaternion() * ZvALieFlat(FRotator(0, Rng.FRandRange(0.f, 360.f), 0).Quaternion(), Size, Terrain->NormalAt(P.X, P.Y)), FVector(P.X, P.Y, HeightAt(P.X, P.Y) + Size.GetMin() * .5), Size / 100.0), Col * .85f);
		}
		return;
	}
	// Starting a body is the dear part of a big hit, so a burst of them is shared out over the next few frames.
	static const bool bAtOnce = FParse::Param(FCommandLine::Get(), TEXT("ZvAAtOnce")); // test aid: as before, all in one frame
	--PhysicsBudget;
	const FLate L{Mt, T, Size, Vel, Col, Mass, MassKg > 0, 0};
	if (bAtOnce || (Woken < WakesPerFrame && Late.IsEmpty())) Wake(L);
	else Late.Add(L);
}

void AZvAWorld::Wake(const FLate& L)
{
	const EZvAMat Mt = L.Mat;
	const FVector Size = L.Size, Vel = L.Vel;
	const FLinearColor Col = L.Col;
	const float Mass = L.Mass;
	const FZvAMatSpec& S = ZvAMat(Mt);
	// It has been flying all along: start it where it would be by now. Catch sees to anything in between.
	const FTransform T(L.T.GetRotation(), L.T.GetLocation() + Vel * L.Wait);
	FDebris* Free = FreeDebris(Mass, L.bMust);
	if (!Free) { AZvAGameMode::Get(this)->Fx->Shard(T, Size, Vel, Col, Mass, (uint8)Mt); return; }
	++Woken;
	FZvATimer Timer(TEXT("debris body"));
	FDebris& D = *Free;
	D.LastP = L.T.GetLocation();
	D.bOn = true; D.Mat = Mt; D.Size = Size; D.Col = Col; D.Age = 0; D.Still = 0; D.Mass = Mass; D.LastV = Vel;
	D.C->SetWorldTransform(FTransform(T.GetRotation(), T.GetLocation(), Size / 100.0), false, nullptr, ETeleportType::TeleportPhysics);
	{ FZvATimer Tp(TEXT("debris paint")); D.C->SetMaterial(0, Paint(Col, .2f)); }
	D.C->SetPhysMaterialOverride(PhysMats[(int32)Mt]);
	// Heavy pieces also knock into each other.
	D.C->SetCollisionResponseToChannel(ECC_PhysicsBody, Mass > 150 ? ECR_Block : ECR_Ignore);
	D.C->SetCollisionResponseToChannel(ZvABodyChannel, Mass > 150 && !ZvASoftBodies() ? ECR_Block : ECR_Ignore);
	D.SoundCd = 0;
	D.C->SetVisibility(true);
	D.C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	D.C->SetMassOverrideInKg(NAME_None, FMath::Clamp(Mass, 4.f, 6000.f), true);
	if (FBodyInstance* Bi = D.C->GetBodyInstance()) Bi->SetMaxDepenetrationVelocity(250.f);
	D.C->SetLinearDamping(S.Drag);
	D.C->SetAngularDamping(S.Drag * .5f + .05f);
	D.C->SetSimulatePhysics(true);
	D.C->SetPhysicsLinearVelocity(Vel);
	Tell(D, Vel.Size());
	D.C->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * Rng.FRandRange(40.f, 420.f));
}

/** Test aid: 230 pieces, every touch reported and no wall catch, as before, to time the two against each other in one build. */
static bool OldDebris()
{
	static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZvAOldDebris"));
	return b;
}

/** Nothing reacts to a piece slower than 400, so only faster ones report what they touch: resting rubble sends a report every frame. */
void AZvAWorld::Tell(FDebris& D, double Speed)
{
	const bool bWant = OldDebris() || Speed > (D.bTells ? 340 : 380);
	if (bWant == D.bTells) return;
	D.bTells = bWant;
	D.C->SetNotifyRigidBodyCollision(bWant);
}

/** On a slow frame a piece can cover more than a wall's thickness in one physics step. If its middle went through something, it bounces off that instead. */
void AZvAWorld::Catch(FDebris& D, FVector& P, FVector& V)
{
	// Its middle stays half its thickness away from anything it only touches, so shorter moves cannot have crossed.
	const FVector Move = P - D.LastP;
	if (OldDebris() || Move.SizeSquared() < FMath::Square(D.Size.GetMin() * .5)) return;
	FHitResult H;
	if (!GetWorld()->LineTraceSingleByObjectType(H, D.LastP, P, FCollisionObjectQueryParams(ECC_WorldStatic)) || H.bStartPenetrating) return;
	++Caught;
	const double Speed = D.LastV.Size();
	if (Speed > 550 && IsWall(H.GetComponent()) && Knocks.Num() < 25) Knocks.Add({FVector(H.ImpactPoint), (float)(FMath::Sqrt(D.Mass) * Speed / 420)});
	P = H.ImpactPoint + H.ImpactNormal * (D.Size.GetMin() * .5 + 3);
	const double In = V | H.ImpactNormal;
	if (In < 0) V = (V - H.ImpactNormal * In * (1 + ZvAMat(D.Mat).Bounce)) * (1 - .45 * ZvAMat(D.Mat).Grip);
	D.C->SetWorldLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
	D.C->SetPhysicsLinearVelocity(V);
}

/** A body for a new piece. When all are busy the lightest one gives way, so the big pieces keep their physics. */
AZvAWorld::FDebris* AZvAWorld::FreeDebris(float Mass, bool bMust)
{
	FDebris* Light = nullptr;
	if (OldDebris())
	{
		static int32 Next = 0;
		FDebris& D = Debris[Next++ % Debris.Num()];
		if (D.bOn) Settle(D);
		return &D;
	}
	for (FDebris& D : Debris)
	{
		if (!D.bOn) return &D;
		if (!Light || D.Mass < Light->Mass) Light = &D;
	}
	if (!Light || (!bMust && Light->Mass >= Mass)) return nullptr;
	const FTransform T = Light->C->GetComponentTransform();
	const FVector V = Light->C->GetPhysicsLinearVelocity();
	// One still in flight carries on as a drawn piece; one that has all but stopped is left lying.
	const bool bFlying = V.SizeSquared() > FMath::Square(200.);
	if (bFlying) { ++Demoted; AZvAGameMode::Get(this)->Fx->Shard(T, Light->Size, V, Light->Col, Light->Mass, (uint8)Light->Mat); }
	Settle(*Light, !bFlying);
	return Light;
}

void AZvAWorld::Settle(FDebris& D, bool bLeave)
{
	const FTransform T = D.C->GetComponentTransform();
	const FVector P = T.GetLocation();
	if (bLeave && P.Z > HeightAt(P.X, P.Y) - 300 && Terrain->WaterAt(P.X, P.Y) <= AZvATerrain::NoWater) Rubble(T, D.Col, true);
	D.C->SetSimulatePhysics(false);
	D.C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	D.C->SetVisibility(false);
	D.C->SetWorldLocation(Gone, false, nullptr, ETeleportType::TeleportPhysics);
	D.bOn = false;
}

void AZvAWorld::OnDebrisHit(UPrimitiveComponent* Me, AActor* Other, UPrimitiveComponent* OtherComp, FVector Impulse, const FHitResult& Hit)
{
	++HitReports;
	const int32 I = DebrisComps.IndexOfByKey(Me);
	if (I == INDEX_NONE || !Debris[I].bOn || Knocks.Num() > 24) return;
	if (OtherComp && OtherComp->GetCollisionObjectType() == ZvABodyChannel) { ++BodyHits; return; }
	// Energy just before the hit decides what it does to a wall, a car or a floor below.
	const double V = Debris[I].LastV.Size();
	if (V > 450 && Debris[I].SoundCd <= 0)
	{
		Debris[I].SoundCd = .5f;
		const EZvAMat Mt = Debris[I].Mat;
		const TCHAR* Snd = Mt == EZvAMat::Brick || Mt == EZvAMat::Concrete ? TEXT("hit_stone") : Mt == EZvAMat::Metal ? TEXT("hit_metal") : TEXT("hit_wood");
		if (UZvAAudio* Au = AZvAGameMode::Get(this)->Audio; Au && Rng.FRand() < .2f) Au->PlaySparse(Snd, .1f, .22f, Rng.FRandRange(.8f, 1.2f), .2f);
		if (OtherComp == BlockIsm || OtherComp == HardIsm) ++Bounced;
	}
	if (V > 400 && Debris[I].Age > .3f && OtherComp && OtherComp->GetCollisionObjectType() == ECC_Vehicle)
	{
		const FVector Go = Debris[I].LastV;
		Debris[I].LastV *= .3;
		Dents.Add({FVector(Hit.ImpactPoint), Go, OtherComp, Debris[I].Mass});
		return;
	}
	if (V < 550 || !IsWall(OtherComp)) return;
	Knocks.Add({FVector(Hit.ImpactPoint), (float)(FMath::Sqrt(Debris[I].Mass) * V / 420)});
	Debris[I].LastV *= .3;
}

void AZvAWorld::MakePieces(FBlock& K)
{
	const FVector H = K.Size / 2;
	auto Add = [&](EZvAMat Mt, const FVector& L, const FVector& Sz, const FLinearColor& C)
	{
		K.Pieces.Add({Mt, L, Sz, C * Rng.FRandRange(.86f, 1.12f), (float)(ZvAMat(Mt).Hp * Rng.FRandRange(.7f, 1.3f))});
	};
	auto Col = [](EZvAMat Mt) { return ZvAMat(Mt).Col; };
	if (K.Skin == EZvAMat::Metal)
	{
		for (int32 f = 0; f < 4; ++f) Add(EZvAMat::Metal, FaceDir[f] * (FaceDir[f].X != 0 ? H.X : H.Y) * .92, FaceDir[f].X != 0 ? FVector(12, H.Y * 1.9, H.Z * 1.7) : FVector(H.X * 1.9, 12, H.Z * 1.7), K.Col);
		Add(EZvAMat::Metal, FVector(0, 0, H.Z * .9), FVector(H.X * 1.8, H.Y * 1.8, 12), K.Col);
		Add(EZvAMat::Metal, FVector(H.X * .3, 0, -H.Z * .4), FVector(H.X * .5, H.Y, H.Z * .7), FLinearColor(.06f, .055f, .05f));
		return;
	}
	if (K.Size.Z < 100) // bridge deck: slabs over steel
	{
		for (int32 a = -1; a <= 1; a += 2) for (int32 b = -1; b <= 1; ++b) Add(EZvAMat::Concrete, FVector(a * H.X * .5, b * H.Y * .66, 8), FVector(H.X * .98, H.Y * .65, 46), K.Col);
		for (int32 b = -1; b <= 1; ++b) Add(EZvAMat::Metal, FVector(0, b * H.Y * .7, -24), FVector(H.X * 1.96, 26, 26), Col(EZvAMat::Metal));
		return;
	}
	for (int32 f = 0; f < 4; ++f)
	{
		if (!(K.Faces & (1 << f))) continue;
		const FVector Nn = FaceDir[f], T(-Nn.Y, Nn.X, 0);
		const bool bX = Nn.X != 0, bWin = (K.Windowed >> f) & 1;
		auto At = [&](double Out, double Along, double Up) { return Nn * (H.X - Out) + T * Along + FVector(0, 0, Up); };
		auto Sz = [&](double Thick, double Along, double Up) { return bX ? FVector(Thick, Along, Up) : FVector(Along, Thick, Up); };
		if (K.Skin == EZvAMat::Brick)
			for (int32 r = 0; r < 4; ++r)
				for (int32 c = 0; c < 3; ++c)
					if (!(bWin && c == 1 && (r == 1 || r == 2))) Add(EZvAMat::Brick, At(11, (c - 1) * 133, (r - 1.5) * 85), Sz(22, 131, 84), K.Col);
		if (K.Skin == EZvAMat::Plywood)
			for (int32 r = 0; r < 4; ++r) Add(EZvAMat::Plywood, At(4, (r & 1 ? 1 : -1) * 100, (r < 2 ? -1 : 1) * 85), Sz(8, 198, 168), K.Col);
		if (K.Skin == EZvAMat::Concrete)
		{
			for (int32 r = 0; r < 2; ++r) for (int32 c = 0; c < 3; ++c) if (!(bWin && c == 1 && r == 1)) Add(EZvAMat::Concrete, At(16, (c - 1) * 133, (r ? 1 : -1) * 85), Sz(32, 132, 169), K.Col);
			for (int32 c = -1; c <= 1; ++c) Add(EZvAMat::Metal, At(22, c * 125, 0), Sz(9, 9, 330), FLinearColor(.16f, .085f, .05f)); // rusty rebar
		}
		else
		{
			for (int32 c = -1; c <= 1; c += 2) Add(EZvAMat::Plywood, At(27, c * 100, 0), Sz(7, 196, 336), Col(EZvAMat::Plywood));
			for (int32 c = -2; c <= 2; ++c) Add(EZvAMat::Stud, At(42, c * 93, 0), Sz(20, 13, 336), Col(EZvAMat::Stud));
		}
		for (int32 r = 0; r < 4; ++r) Add(EZvAMat::Drywall, At(57, (r & 1 ? 1 : -1) * 98, (r < 2 ? -1 : 1) * 84), Sz(6, 192, 166), Col(EZvAMat::Drywall));
	}
	// Floor above
	if (K.Skin == EZvAMat::Concrete)
		for (int32 q = 0; q < 4; ++q) Add(EZvAMat::Concrete, FVector((q & 1 ? 1 : -1) * 99, (q & 2 ? 1 : -1) * 99, H.Z - 14), FVector(196, 196, 26), Col(EZvAMat::Concrete) * .9f);
	else
	{
		for (int32 q = 0; q < 2; ++q) Add(EZvAMat::Plywood, FVector((q ? 1 : -1) * 99, 0, H.Z - 5), FVector(196, 394, 8), Col(EZvAMat::Plywood) * .85f);
		for (int32 c = -1; c <= 1; ++c) Add(EZvAMat::Stud, FVector(0, c * 130, H.Z - 22), FVector(394, 13, 24), Col(EZvAMat::Stud));
	}
	if (K.bRoof) for (int32 q = 0; q < 4; ++q) Add(EZvAMat::Roofing, FVector((q & 1 ? 1 : -1) * 101, (q & 2 ? 1 : -1) * 101, H.Z + 8), FVector(200, 200, 14), Col(EZvAMat::Roofing));
	if (Rng.FRand() < .5f) // somebody lived here
		Add(EZvAMat::Wood, FVector(Rng.FRandRange(-70.f, 70.f), Rng.FRandRange(-70.f, 70.f), -H.Z + 45), FVector(Rng.FRandRange(60.f, 150.f), Rng.FRandRange(50.f, 90.f), 84), Rng.FRand() < .5f ? FLinearColor(.30f, .09f, .075f) : Col(EZvAMat::Wood));
}

/** Swaps the solid textured box for the pieces inside it. */
void AZvAWorld::Open(FBuilding& B, FBlock& K)
{
	if (K.bOpen) return;
	K.bOpen = true;
	++BlocksOpened;
	FZvATimer Timer(TEXT("open block"));
	const FTransform Hide(FQuat::Identity, Gone, FVector(.01));
	BlockIsm->UpdateInstanceTransform(K.Inst, Hide, true, true, true);
	for (int32 W : K.Trim) TrimIsm->UpdateInstanceTransform(W, Hide, true, true, true);
	AZvAFx* Fx = AZvAGameMode::Get(this)->Fx;
	if (K.Windowed && Rng.FRand() < .25f) AZvAGameMode::Get(this)->Sound(TEXT("glass"), .3f, Rng.FRandRange(.9f, 1.1f), .3f);
	for (int32 f = 0; f < 4; ++f) if ((K.Windowed >> f) & 1) Fx->Glass(K.P + B.Rot.RotateVector(FaceDir[f] * 2.1 * M), B.Rot.RotateVector(FaceDir[f]));
	MakePieces(K);
}

void AZvAWorld::DropPiece(FBuilding& B, FBlock& K, FPiece& Pc, const FVector& From, float Push)
{
	if (!Pc.bAlive) return;
	FZvATimer Timer(TEXT("drop piece"));
	Pc.bAlive = false;
	++PiecesBroken;
	const FZvAMatSpec& S = ZvAMat(Pc.Mat);
	if (Pc.Inst >= 0)
	{
		FZvATimer Ti(TEXT("hide piece"));
		UInstancedStaticMeshComponent* C = S.bSolid ? HardIsm : SoftIsm;
		C->UpdateInstanceTransform(Pc.Inst, FTransform(FQuat::Identity, Gone, FVector(.01)), true, true, true);
		(S.bSolid ? FreeHard : FreeSoft).Add(Pc.Inst);
		Pc.Inst = -1;
	}
	const FVector P = K.P + B.Rot.RotateVector(Pc.L);
	const double D = FVector::Dist(P, From);
	FVector Dir = (P - From).GetSafeNormal();
	Dir.Z = FMath::Abs(Dir.Z) * .5 + .22;
	// Light sheets are thrown further than masonry.
	const double Sp = Push * FMath::Clamp(1.3 - D / (15 * M), .15, 1.0) * FMath::Clamp(900.0 / S.Density, .45, 1.35) * Rng.FRandRange(.5f, 1.25f);
	SpawnDebris(Pc.Mat, FTransform(B.Rot, P), Pc.Size, B.VelAt(P) * .8 + Dir * Sp + FMath::VRand() * 110, Pc.Col);
	AZvAFx* Fx = AZvAGameMode::Get(this)->Fx;
	Fx->Shards(P, Dir * Sp * .8, Pc.Col, Pc.Mat == EZvAMat::Stud || Pc.Mat == EZvAMat::Wood, S.Shards);
	if (Rng.FRand() < (Pc.Mat == EZvAMat::Drywall ? .35f : .12f)) Fx->Dust(P, 170, S.Dust);
}

void AZvAWorld::Break(int32 BI, int32 I, const FVector& From, float Push)
{
	FBuilding& B = Buildings[BI];
	FBlock& K = B.Blocks[I];
	if (!K.bAlive) return;
	Open(B, K);
	K.bAlive = false;
	if (K.Skin == EZvAMat::Metal || (K.Skin == EZvAMat::Concrete && Rng.FRand() < .3f)) if (UZvAAudio* Au = AZvAGameMode::Get(this)->Audio) Au->PlaySparse(TEXT("metal_bend"), 1.2f, .45f, Rng.FRandRange(.85f, 1.15f), .35f);
	--B.Alive;
	for (FPiece& Pc : K.Pieces) DropPiece(B, K, Pc, From, Push);
	if (K.Cell.Z == 0 && !B.bBridge && !B.bFalling) MarkSolid(K, B.Rot, -1);
	if (B.bBridge) TerrainChanged(K.P, K.Size.X);
	if (B.Piers || B.Feet.Num()) DropSpans(BI, From);
	// A storey coming down flattens whatever is under it when it lands.
	const double Drop = FMath::Max(K.P.Z - HeightAt(K.P.X, K.P.Y), 0.0);
	if (K.Skin != EZvAMat::Metal) Crushes.Add({FVector(K.P.X, K.P.Y, HeightAt(K.P.X, K.P.Y)), 270, (float)FMath::Sqrt(2 * Drop / 980) + .05f});
	Shaken.Emplace(K.P, K.Size.X);
	AZvAGameMode::Get(this)->Fx->Dust(K.P, K.Size.X * .8, ZvAMat(K.Skin).Dust);
}

float AZvAWorld::BridgeHealth(int32 B) const
{
	float H = 1;
	for (const FBlock& K : Buildings[B].Blocks) H = FMath::Min(H, K.bAlive ? K.Hp / DeckHp : 0.f);
	return H;
}

void AZvAWorld::ReinforceBridge(int32 B, float Hp) { DeckHp = Hp; for (FBlock& K : Buildings[B].Blocks) K.Hp = Hp; }

void AZvAWorld::PoundBridge(int32 BI, const FVector& P, float Dmg)
{
	int32 Best = 0;
	FBuilding& B = Buildings[BI];
	for (int32 i = 1; i < B.Blocks.Num(); ++i) if (FVector::DistSquared2D(B.Blocks[i].P, P) < FVector::DistSquared2D(B.Blocks[Best].P, P)) Best = i;
	if (!B.Blocks[Best].bAlive) return;
	if ((B.Blocks[Best].Hp -= Dmg) <= 0) Break(BI, Best, P, 200);
}

/** A shot-down helicopter lying on its side of the crater it made. */
int32 AZvAWorld::AddCrash(const FVector2D& At, double Yaw)
{
	const int32 Id = Buildings.AddDefaulted();
	FBuilding& B = Buildings[Id];
	B.bIndestructible = true;
	const FVector Base(At, HeightAt(At.X, At.Y));
	B.Rot = FRotator(-7, Yaw, 11).Quaternion();
	const FLinearColor Drab(.13f, .15f, .10f), Dark(.05f, .055f, .05f);
	auto Add = [&](FIntVector Cell, FVector L, FVector S, FLinearColor C, float Heat) { AddBlock(B, Cell, Base + B.Rot.RotateVector(L), S, C, 1e9f, EZvAMat::Metal, Heat); };
	Add({0, 0, 0}, {0, 0, 90}, {620, 230, 210}, Drab, .55f);
	Add({1, 0, 0}, {390, 0, 70}, {190, 200, 160}, Dark, .3f);
	Add({0, 0, 1}, {-40, 0, 225}, {340, 150, 80}, Dark, .9f);
	Add({2, 0, 1}, {-560, 60, 130}, {560, 70, 80}, Drab * .8f, .3f);
	Add({3, 0, 1}, {-820, 120, 210}, {90, 25, 240}, Drab, .2f);
	Finish(B);
	for (int32 n = 0; n < 4; ++n) AddInst(TrimIsm, FTransform(FRotator(n == 2 ? -14 : -3, Yaw + 25 + n * 90, 0), Base + FRotator(0, Yaw + 25 + n * 90, 0).RotateVector(FVector(420, 0, n == 2 ? 120 : 250)), FVector(7.4, .5, .07)), Dark, .2f);
	return Id;
}

void AZvAWorld::CheckSupport(int32 BI, const FVector& From)
{
	if (Buildings[BI].bBridge || Buildings[BI].bFalling) return;
	Unsettled.Add(BI, From);
	Hanging.FindOrAdd(BI, .22f); // a moment in the air, then it drops
}

float AZvAWorld::Sound(const FBlock& K) const
{
	if (!K.bOpen) return 1.f - .5f * FMath::Min(K.Char, 1.f);
	int32 All = 0, Up = 0;
	for (const FPiece& Pc : K.Pieces) if (ZvAMat(Pc.Mat).bBearing) { ++All; Up += Pc.bAlive; }
	return All ? (float)Up / All : 1.f;
}

/** Decides what still stands after a hit: overloaded walls groan and give way, and whatever they held comes down. */
void AZvAWorld::Solve(int32 BI, const FVector& From)
{
	FBuilding& B = Buildings[BI];
	if (B.bFalling || B.bBridge || B.bIndestructible || B.Alive <= 0) return;
	TArray<FZvALoadBlock> L;
	for (const FBlock& K : B.Blocks) L.Add({K.Cell, K.bAlive && K.bOpen ? .35f + .65f * Sound(K) : 1.f, K.Strength * Sound(K), K.bAlive});
	ZvASolveLoads(L);

	int32 Ground = 0, Up = 0, Storeys = 0;
	FVector Mass = FVector::ZeroVector, Feet = FVector::ZeroVector;
	double MassSum = 0;
	TArray<int32> Loose;
	for (int32 i = 0; i < L.Num(); ++i)
	{
		const FBlock& K = B.Blocks[i];
		Ground += K.Cell.Z == 0;
		if (!K.bAlive) continue;
		Mass += K.P * L[i].Weight;
		MassSum += L[i].Weight;
		Storeys = FMath::Max(Storeys, K.Cell.Z + 1);
		if (K.Cell.Z == 0) { ++Up; Feet += K.P; }
		if (L[i].Overhang < 0) Loose.Add(i);
	}
	Mass /= FMath::Max(MassSum, .01);
	bool bWhole = Up < Ground * .42f, bTip = false;
	FVector Lean = (From - Mass).GetSafeNormal2D(); // falls into the hole that was blown in it
	if (Up > 0)
	{
		Feet /= Up;
		const FVector Off = (Mass - Feet) * FVector(1, 1, 0);
		if (Off.Size() > 60) Lean = Off.GetSafeNormal();
		if (Storeys >= 2 && Off.Size() > 60)
		{
			// Tips once its weight is outside the walls that are left.
			double Reach = -1e9;
			for (const FBlock& K : B.Blocks) if (K.bAlive && K.Cell.Z == 0) Reach = FMath::Max(Reach, (K.P | Lean) + 200);
			bTip = (Mass | Lean) > Reach - 40;
		}
		bTip |= bWhole && Storeys >= 2;
	}
	if (B.Blocks[0].Skin == EZvAMat::Metal || B.Blocks.Num() < 6)
	{
		if (!bWhole && Loose.IsEmpty()) return;
		for (int32 i = 0; i < B.Blocks.Num(); ++i)
			if (B.Blocks[i].bAlive && (bWhole || L[i].Overhang < 0) && !Falling.ContainsByPredicate([&](const FFall& F) { return F.B == BI && F.I == i; }))
				Falling.Add({BI, i, (float)(.1f + Rng.FRandRange(0.f, .2f)), From, 190.f});
		return;
	}
	if (bWhole || bTip)
	{
		Loose.Reset();
		for (int32 i = 0; i < B.Blocks.Num(); ++i) if (B.Blocks[i].bAlive) Loose.Add(i);
		const int32 N = Detach(BI, Loose); // B is no longer valid after this
		Release(N, Lean, bTip);
		return;
	}
	for (int32 i = 0; i < L.Num(); ++i)
	{
		const float Strain = L[i].bAlive && L[i].Overhang >= 0 ? L[i].Load / FMath::Max(L[i].Strength, .01f) : 0;
		if (Strain <= 1 || Groans.ContainsByPredicate([&](const FGroan& Gr) { return Gr.B == BI && Gr.I == i; })) continue;
		Groans.Add({BI, i, FMath::Clamp(1.5f / Strain, .25f, 1.4f) + (float)Rng.FRandRange(0.f, .25f), 0});
	}
	// Whatever hangs in the air comes down in the lumps it still holds together in.
	TSet<int32> Todo(Loose);
	while (Todo.Num())
	{
		TArray<int32> Lump = {*Todo.CreateConstIterator()};
		Todo.Remove(Lump[0]);
		for (int32 h = 0; h < Lump.Num(); ++h)
			for (const FIntVector& D : {FIntVector(1, 0, 0), FIntVector(-1, 0, 0), FIntVector(0, 1, 0), FIntVector(0, -1, 0), FIntVector(0, 0, 1), FIntVector(0, 0, -1)})
				if (const int32* Nb = Buildings[BI].Map.Find(Buildings[BI].Blocks[Lump[h]].Cell + D))
					if (Todo.Remove(*Nb)) Lump.Add(*Nb);
		if (Lump.Num() < 2)
		{
			if (!Falling.ContainsByPredicate([&](const FFall& F) { return F.B == BI && F.I == Lump[0]; })) Falling.Add({BI, Lump[0], .1f, From, 190.f});
			continue;
		}
		const int32 N = Detach(BI, Lump);
		Release(N, (From - Buildings[N].Centre).GetSafeNormal2D(), false);
	}
}

/** Moves blocks into a structure of their own so they can fall as one. */
int32 AZvAWorld::Detach(int32 BI, const TArray<int32>& Which)
{
	const int32 N = Buildings.AddDefaulted();
	FBuilding &A = Buildings[BI], &B = Buildings[N];
	B.Rot = A.Rot;
	for (int32 i : Which)
	{
		FBlock& K = A.Blocks[i];
		if (K.Cell.Z == 0) MarkSolid(K, A.Rot, -1);
		const int32 I = B.Blocks.Add(K);
		B.Map.Add(K.Cell, I);
		if (BlockRef.IsValidIndex(K.Inst)) BlockRef[K.Inst] = {N, I};
		for (const FPiece& Pc : K.Pieces) if (Pc.bAlive && Pc.Inst >= 0 && ZvAMat(Pc.Mat).bSolid) HardRef[Pc.Inst] = {N, I};
		K.bAlive = false;
		K.Pieces.Reset();
		K.Trim.Reset();
		--A.Alive;
	}
	FBox Box(ForceInit);
	for (const FBlock& K : B.Blocks) Box += K.P;
	B.Centre = Box.GetCenter();
	B.Radius = Box.GetExtent().Size() + 6 * M;
	B.Alive = B.Blocks.Num();
	return N;
}

void AZvAWorld::Release(int32 BI, const FVector& Lean, bool bTopple)
{
	FBuilding& B = Buildings[BI];
	B.bFalling = true;
	B.bTopple = bTopple && !Lean.IsNearlyZero();
	double Low = 1e18, High = -1e18, Edge = -1e18;
	const FVector Dir = Lean.IsNearlyZero() ? FVector::XAxisVector : Lean;
	for (const FBlock& K : B.Blocks)
	{
		Low = FMath::Min(Low, K.P.Z - K.Size.Z / 2);
		High = FMath::Max(High, K.P.Z + K.Size.Z / 2);
	}
	for (const FBlock& K : B.Blocks) if (K.P.Z - K.Size.Z / 2 < Low + 60) Edge = FMath::Max(Edge, (K.P | Dir) + 150);
	B.Tall = FMath::Max(High - Low, 300.0);
	B.Axis = FVector::UpVector ^ Dir;
	B.Pivot = FVector(B.Centre.X, B.Centre.Y, Low);
	if (B.bTopple) { B.Pivot += Dir * (Edge - (B.Pivot | Dir)); B.Rate = .10; ++Toppled; }
	else B.Rate = Rng.FRandRange(.04f, .16f);
	++Collapses;
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (CollapseCd <= 0) { G->Sound(TEXT("collapse"), FMath::Clamp(.4f + B.Blocks.Num() * .02f, .4f, 1.2f), Rng.FRandRange(.88f, 1.05f), .4f); CollapseCd = .6f; }
	if (B.Blocks.Num() >= 8) G->Fx->Rumble(FVector(B.Centre.X, B.Centre.Y, Low), FMath::Sqrt((float)B.Blocks.Num()) * 170, ZvAMat(B.Blocks[0].Skin).Dust);
}

/** One step of a structure coming down. Budget limits how many blocks may shatter per frame. */
void AZvAWorld::Descend(int32 BI, float Dt, int32& Budget)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	{
		FBuilding& B = Buildings[BI];
		B.FallAge += Dt;
		B.DustIn -= Dt;
		if (B.bTopple)
		{
			// A falling chimney: slow at first, then faster as it leans; the crushed base lets it sink as well.
			B.Rate += .95 * 980 / B.Tall * FMath::Sin(B.Tilt + .07) * Dt;
			if (B.Tilt > .45) B.Vel.Z -= 420 * Dt;
		}
		else B.Vel.Z -= 640 * Dt;
		const double Turn = B.Rate * Dt;
		const FQuat Q(B.Axis, Turn);
		const FVector Move = B.Vel * Dt, Old = B.Pivot;
		B.Tilt += Turn;
		B.Pivot += Move;
		B.Rot = Q * B.Rot;
		B.Rot.Normalize();
		B.Centre = B.Pivot + Q.RotateVector(B.Centre - Old);
		for (FBlock& K : B.Blocks)
		{
			if (!K.bAlive) continue;
			K.P = B.Pivot + Q.RotateVector(K.P - Old);
			if (!K.bOpen)
			{
				BlockIsm->UpdateInstanceTransform(K.Inst, FTransform(B.Rot, K.P, K.Size / 100.0), true, false, true);
				for (int32 W : K.Trim)
				{
					FTransform T;
					TrimIsm->GetInstanceTransform(W, T, true);
					TrimIsm->UpdateInstanceTransform(W, FTransform(Q * T.GetRotation(), B.Pivot + Q.RotateVector(T.GetLocation() - Old), T.GetScale3D()), true, false, true);
				}
			}
			else
				for (const FPiece& Pc : K.Pieces)
					if (Pc.bAlive && Pc.Inst >= 0)
						(ZvAMat(Pc.Mat).bSolid ? HardIsm : SoftIsm)->UpdateInstanceTransform(Pc.Inst, FTransform(B.Rot, K.P + B.Rot.RotateVector(Pc.L), Pc.Size / 100.0), true, false, true);
		}
		for (UInstancedStaticMeshComponent* C : {BlockIsm, TrimIsm, HardIsm, SoftIsm}) C->MarkRenderInstancesDirty();
	}

	TArray<int32> Near;
	for (int32 o = 0; o < Buildings.Num(); ++o)
		if (o != BI && Buildings[o].Alive > 0 && !Buildings[o].bFalling && FVector::Dist(Buildings[o].Centre, Buildings[BI].Centre) < Buildings[o].Radius + Buildings[BI].Radius) Near.Add(o);
	const bool bLate = Buildings[BI].FallAge > 9;
	bool bHit = false;
	for (int32 i = 0; i < Buildings[BI].Blocks.Num() && Budget > 0; ++i)
	{
		FBuilding& B = Buildings[BI];
		FBlock& K = B.Blocks[i];
		if (!K.bAlive) continue;
		// Its lowest corner against the ground
		const FVector H = K.Size / 2;
		const double Down = FMath::Abs(B.Rot.GetAxisX().Z) * H.X + FMath::Abs(B.Rot.GetAxisY().Z) * H.Y + FMath::Abs(B.Rot.GetAxisZ().Z) * H.Z;
		const FVector V = B.VelAt(K.P);
		const double Sp = V.Size();
		bool bDown = bLate || K.P.Z - Down < HeightAt(K.P.X, K.P.Y) - 12;
		if (bDown && !bLate && Sp < 140) continue; // still resting on its edge
		for (int32 n = 0; n < Near.Num() && !bDown; ++n)
		{
			FBuilding& O = Buildings[Near[n]];
			for (const FBlock& T : O.Blocks)
			{
				if (!T.bAlive) continue;
				const FVector L = O.Rot.UnrotateVector(K.P - T.P).GetAbs() - T.Size / 2 - H * .72;
				if (L.GetMax() > 0 || Sp < 160) continue;
				if (O.Centre.Equals(B.Centre, 1.0)) continue;
				const FVector At = (K.P + T.P) / 2;
				// Tonnes of masonry at speed: this is what brings the house next door down too.
				if (!O.bIndestructible)
				{
					++Collateral;
					Hurt(At, 360, 45 + Sp * .26, FMath::Clamp(Sp * .5, 200.0, 800.0));
					CheckSupport(Near[n], At);
				}
				bDown = true;
				break;
			}
		}
		if (!bDown) continue;
		bHit = true;
		--Budget;
		Break(BI, i, Buildings[BI].Blocks[i].P - V.GetSafeNormal() * 260, FMath::Clamp(Sp * .4, 180.0, 700.0));
	}
	FBuilding& B = Buildings[BI];
	if (!bHit) return;
	B.Vel *= .84; // every storey it crushes takes some of the speed out
	if (B.DustIn <= 0)
	{
		B.DustIn = .16f;
		const FVector P(B.Centre.X, B.Centre.Y, HeightAt(B.Centre.X, B.Centre.Y));
		G->Fx->Rumble(P, FMath::Clamp(260.0 + B.Alive * 14, 260.0, 900.0), ZvAMat(B.Blocks[0].Skin).Dust);
		G->Gunship->Shake(.12f, .5f);
	}
	if (B.Alive == 0 && B.Blocks.Num() >= 8)
		for (int32 n = 0; n < 2; ++n)
		{
			const FVector P = B.Centre + FMath::VRand() * 400;
			G->Fx->AddSmolder(FVector(P.X, P.Y, HeightAt(P.X, P.Y) + 40), 1.1f, Rng.FRandRange(35.f, 60.f));
		}
}

int32 AZvAWorld::Damage(const FVector& P, EZvAWeapon W, float Scale)
{
	const FZvAWeaponSpec& S = ZvASpec(W);
	if (S.Punch == EZvAPunch::Large) PhysicsBudget = FMath::Max(PhysicsBudget, BodiesPerFrame);
	return Hurt(P, S.BlockRadius * FMath::Sqrt(Scale), S.BlockDamage * Scale, S.Throw, S.Punch != EZvAPunch::Small);
}

void AZvAWorld::Undermine(int32 BI, const FVector& Side)
{
	for (int32 i = 0; i < Buildings[BI].Blocks.Num(); ++i)
	{
		const FBlock& K = Buildings[BI].Blocks[i];
		if (K.Cell.Z == 0 && ((K.P - Buildings[BI].Centre) | Side) > -100) Break(BI, i, K.P - Side * 200, 200);
	}
	CheckSupport(BI, Buildings[BI].Centre + Side * 1000);
}

static bool Burns(EZvAMat Mt) { return Mt == EZvAMat::Plywood || Mt == EZvAMat::Stud || Mt == EZvAMat::Wood || Mt == EZvAMat::Drywall || Mt == EZvAMat::Roofing; }

void AZvAWorld::Burn(const FVector& P, double Radius, float Dmg)
{
	AZvAGameMode::Get(this)->Works->Burn(P, Radius, Dmg);
	for (int32 b = 0; b < Buildings.Num(); ++b)
	{
		FBuilding& B = Buildings[b];
		if (B.bIndestructible || B.bBridge || B.bFalling || B.Alive == 0 || B.Blocks[0].Skin == EZvAMat::Metal || FVector::Dist(P, B.Centre) > B.Radius + Radius) continue;
		for (int32 i = 0; i < B.Blocks.Num(); ++i)
		{
			FBlock& K = B.Blocks[i];
			if (!K.bAlive || FVector::Dist(P, K.P) > Radius + 200 || K.Skin == EZvAMat::Concrete) continue;
			if (!K.bOpen)
			{
				// Soot first; timber walls burn through, brick ones only blacken.
				if (K.Char < 1) { K.Char += Dmg * .012f; K.Col *= .97f; SetInst(BlockIsm, K.Inst, K.Col, K.Heat + .2f * K.Char, PatternOf(K.Skin)); }
				else if (K.Skin == EZvAMat::Plywood) { Open(B, K); ShowPieces(b, i); }
				continue;
			}
			const FVector L = B.Rot.UnrotateVector(P - K.P);
			bool bAny = false;
			for (FPiece& Pc : K.Pieces)
			{
				if (!Pc.bAlive || !Burns(Pc.Mat) || FVector::Dist(Pc.L, L) > Radius + 120) continue;
				Pc.Hp -= Dmg * Rng.FRandRange(.2f, 1.2f);
				Pc.Col = FMath::Lerp(Pc.Col, FLinearColor(.02f, .017f, .015f), .16f);
				if (Pc.Hp <= 0) { DropPiece(B, K, Pc, P, 60); bAny = true; }
				else if (Pc.Inst >= 0) SetInst(ZvAMat(Pc.Mat).bSolid ? HardIsm : SoftIsm, Pc.Inst, Pc.Col, .5f, 0);
			}
			if (bAny) { Weaken(b, i, P, 80); CheckSupport(b, P); }
		}
	}
}

bool AZvAWorld::FindFuel(const FVector& P, double Radius, FVector& Out, int32& OutB, int32& OutI)
{
	int32 Seen = 0;
	for (int32 b = 0; b < Buildings.Num(); ++b)
	{
		const FBuilding& B = Buildings[b];
		if (B.bIndestructible || B.bBridge || B.bFalling || B.Alive == 0 || FVector::Dist(P, B.Centre) > B.Radius + Radius) continue;
		for (int32 i = 0; i < B.Blocks.Num(); ++i)
		{
			const FBlock& K = B.Blocks[i];
			if (!K.bAlive || !K.bOpen || FVector::Dist(P, K.P) > Radius || Rng.RandRange(0, Seen++) != 0) continue;
			Out = K.P + FVector(Rng.FRandRange(-70.f, 70.f), Rng.FRandRange(-70.f, 70.f), -K.Size.Z / 2 + 20);
			OutB = b;
			OutI = i;
		}
	}
	return Seen > 0;
}

bool AZvAWorld::Weaken(int32 BI, int32 I, const FVector& From, float Push)
{
	FBlock& K = Buildings[BI].Blocks[I];
	int32 Bearing = 0, Standing = 0, Alive = 0;
	for (const FPiece& Pc : K.Pieces)
	{
		Bearing += ZvAMat(Pc.Mat).bBearing;
		Alive += Pc.bAlive;
		Standing += Pc.bAlive && ZvAMat(Pc.Mat).bBearing;
	}
	if (Standing >= Bearing * .4f && Alive >= K.Pieces.Num() * .3f) return false;
	Break(BI, I, From, Push);
	return true;
}

void AZvAWorld::ShowPieces(int32 BI, int32 I)
{
	FZvATimer Timer(TEXT("show pieces"));
	FBuilding& B = Buildings[BI];
	FBlock& K = B.Blocks[I];
	for (FPiece& Pc : K.Pieces)
	{
		if (!Pc.bAlive || Pc.Inst >= 0) continue;
		const bool bHard = ZvAMat(Pc.Mat).bSolid;
		UInstancedStaticMeshComponent* C = bHard ? HardIsm : SoftIsm;
		TArray<int32>& Free = bHard ? FreeHard : FreeSoft;
		const FTransform T(B.Rot, K.P + B.Rot.RotateVector(Pc.L), Pc.Size / 100.0);
		if (Free.Num()) { Pc.Inst = Free.Pop(EAllowShrinking::No); C->UpdateInstanceTransform(Pc.Inst, T, true, true, true); }
		else Pc.Inst = C->AddInstance(T, true);
		if (bHard) { HardRef.SetNum(FMath::Max(HardRef.Num(), Pc.Inst + 1)); HardRef[Pc.Inst] = {BI, I}; }
		// Pieces of the outer skin keep its pattern while they stand, so the wall still reads as one wall.
		const bool bSkin = Pc.Mat == K.Skin && (Pc.Mat != EZvAMat::Plywood || (Pc.Size.GetMin() == 8 && Pc.Size.Z > 8));
		SetInst(C, Pc.Inst, Pc.Col, .19f, bSkin ? PatternOf(Pc.Mat) : 0);
	}
}

double AZvAWorld::Ram(const FHitResult& H, const FVector& P, const FVector& Dir, double Speed, double Mass, double Area, double Reach)
{
	const TArray<FRef>* Refs = H.GetComponent() == BlockIsm ? &BlockRef : H.GetComponent() == HardIsm ? &HardRef : nullptr;
	if (!Refs || !Refs->IsValidIndex(H.Item)) return -1;
	const FRef Rf = (*Refs)[H.Item];
	if (Rf.B < 0) return -1;
	FBuilding& B = Buildings[Rf.B];
	FBlock& K = B.Blocks[Rf.I];
	// Vehicles and bridges take the knock as a whole instead.
	if (!K.bAlive || B.bIndestructible || B.bBridge || K.Skin == EZvAMat::Metal) return -1;
	// Cannot even break the outer skin: leave the wall whole and let it bounce.
	if (!K.bOpen && ZvAPunch(K.Skin, Mass, Speed, Area) < 0) return -1;
	const bool bWasOpen = K.bOpen;
	Open(B, K);
	const FVector A = B.Rot.UnrotateVector(P - K.P), Dl = B.Rot.UnrotateVector(Dir), E = A + Dl * (Reach + 90);
	const double Fat = FMath::Clamp(FMath::Sqrt(Area) * 32, 6.0, 55.0);
	TArray<TPair<double, int32>, TInlineAllocator<12>> Way;
	for (int32 n = 0; n < K.Pieces.Num(); ++n)
	{
		const FPiece& Pc = K.Pieces[n];
		if (Pc.bAlive && FMath::LineBoxIntersection(FBox(Pc.L - Pc.Size / 2 - FVector(Fat), Pc.L + Pc.Size / 2 + FVector(Fat)), A, E, E - A)) Way.Emplace((Pc.L - A) | Dl, n);
	}
	Way.Sort([](const TPair<double, int32>& X, const TPair<double, int32>& Y) { return X.Key < Y.Key; });
	int32 Through = 0;
	bool bStopped = false;
	for (const TPair<double, int32>& W : Way)
	{
		FPiece& Pc = K.Pieces[W.Value];
		const double Next = ZvAPunch(Pc.Mat, Mass, Speed, Area);
		if (Next < 0) { Pc.Hp -= 12; bStopped = true; break; }
		// What it hits is carried along with a share of the speed.
		const double Share = Mass / (Mass + FMath::Max(1.0, Pc.Size.X * Pc.Size.Y * Pc.Size.Z * 1e-6 * ZvAMat(Pc.Mat).Density));
		DropPiece(B, K, Pc, K.P + B.Rot.RotateVector(Pc.L) - Dir * 100, FMath::Clamp((float)(Speed * Share), 120.f, 1500.f));
		Speed = Next;
		++Through;
	}
	Punched += Through > 0;
	if (Weaken(Rf.B, Rf.I, P, 200)) CheckSupport(Rf.B, P);
	else if (!bWasOpen || Through) { ShowPieces(Rf.B, Rf.I); if (Through) CheckSupport(Rf.B, P); }
	return Through || !bStopped ? Speed : -1;
}

void AZvAWorld::Punch(FDebris& D, float Dt)
{
	const FVector V = D.C->GetPhysicsLinearVelocity();
	const double Speed = V.Size();
	if (Speed < 500 || D.Mass < 6 || D.Age < .12f) return;
	const FVector Dir = V / Speed, P = D.C->GetComponentLocation();
	const double Reach = D.Size.GetMax() * .5 + Speed * FMath::Max(Dt, .017f) * 1.5;
	FHitResult H;
	if (!GetWorld()->LineTraceSingleByObjectType(H, P, P + Dir * Reach, FCollisionObjectQueryParams(ECC_WorldStatic))) return;
	const double Left = Ram(H, P, Dir, Speed, D.Mass, ZvAFrontArea(D.C->GetComponentQuat(), D.Size, Dir), Reach);
	if (Left < 0 || !D.bOn) return;
	D.C->SetPhysicsLinearVelocity(Dir * Left);
	D.LastV = Dir * Left;
}

bool AZvAWorld::Collide(FVector& P, FVector& V, float Dt, float Mass, const FVector& Size, const FQuat& Q, EZvAMat Mt)
{
	const double Speed = V.Size();
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZvAGhostDebris")); // test aid: the old pass-through behaviour
	if (bOff || Speed < 150 || Traces >= MaxTraces) return false;
	const FVector Dir = V / Speed, End = P + Dir * (Speed * Dt + Size.GetMin() * .5 + 15);
	// Out in the open there is nothing to hit, so do not ask the physics engine.
	const int32 X = CellAt(End.X), Y = CellAt(End.Y);
	if (X < 1 || Y < 1 || X >= GridN - 1 || Y >= GridN - 1 || !(Solid[Y * GridN + X] | Solid[Y * GridN + X + 1] | Solid[Y * GridN + X - 1] | Solid[(Y + 1) * GridN + X] | Solid[(Y - 1) * GridN + X])) return false;
	++Traces;
	FHitResult H;
	if (!GetWorld()->LineTraceSingleByObjectType(H, P, End, FCollisionObjectQueryParams(ECC_WorldStatic)) || H.bStartPenetrating) return false;
	const double Left = Speed > 400 && Mass > 4 ? Ram(H, P, Dir, Speed, Mass, ZvAFrontArea(Q, Size, Dir), Speed * Dt + 60) : -1;
	if (Left >= 0) { V = Dir * Left; return true; }
	++Bounced;
	if (Mass > 25 && Speed > 550 && Knocks.Num() < 40) Knocks.Add({FVector(H.ImpactPoint), (float)(FMath::Sqrt(Mass) * Speed / 420)});
	P = H.ImpactPoint + H.ImpactNormal * 6;
	V = (V - H.ImpactNormal * (V | H.ImpactNormal) * (1 + ZvAMat(Mt).Bounce)) * (1 - .45 * ZvAMat(Mt).Grip);
	return true;
}

bool AZvAWorld::Pierce(const FHitResult& H, const FVector& Dir)
{
	return Ram(H, H.ImpactPoint - Dir * 5, Dir, 3000, 60, .03, 90) >= 0;
}

int32 AZvAWorld::Hurt(const FVector& P, double Radius, float Dmg, float Push, bool bScorch)
{
	int32 Broken = 0;
	for (int32 b = 0; b < Buildings.Num(); ++b)
	{
		FBuilding& B = Buildings[b];
		if (B.bIndestructible || B.Alive == 0 || FVector::Dist(P, B.Centre) > B.Radius + Radius) continue;
		int32 Here = 0;
		bool bTouched = false;
		for (int32 i = 0; i < B.Blocks.Num(); ++i)
		{
			FBlock& K = B.Blocks[i];
			if (!K.bAlive) continue;
			const FVector L = B.Rot.UnrotateVector(P - K.P), H = K.Size / 2;
			const double D = FVector(FMath::Max(FMath::Abs(L.X) - H.X, 0.0), FMath::Max(FMath::Abs(L.Y) - H.Y, 0.0), FMath::Max(FMath::Abs(L.Z) - H.Z, 0.0)).Size();
			if (D > Radius) continue;
			const float F = Dmg * FMath::Pow(1 - D / Radius, 1.5) / B.Thick;
			if (K.Skin == EZvAMat::Metal || K.Size.Z < 100) // vehicles and bridge decks go as a unit
			{
				K.Hp -= F;
				if (K.Hp <= 0) { Break(b, i, P, Push); ++Here; }
				else { K.Col *= .85f; SetInst(BlockIsm, K.Inst, K.Col, K.Heat + .1f, PatternOf(K.Skin)); }
				continue;
			}
			// Too weak to break anything: just scuff the wall and leave it whole.
			if (!K.bOpen && F < 7)
			{
				if (bScorch) { K.Col *= .88f; SetInst(BlockIsm, K.Inst, K.Col, K.Heat + .05f, PatternOf(K.Skin)); }
				continue;
			}
			Open(B, K);
			for (FPiece& Pc : K.Pieces)
			{
				if (!Pc.bAlive) continue;
				// Distance to the piece, not its middle, so long studs are hit along their length.
				const FVector Q = L - Pc.L, Hs = Pc.Size / 2;
				const double Dp = FVector(FMath::Max(FMath::Abs(Q.X) - Hs.X, 0.0), FMath::Max(FMath::Abs(Q.Y) - Hs.Y, 0.0), FMath::Max(FMath::Abs(Q.Z) - Hs.Z, 0.0)).Size();
				if (Dp < Radius) Pc.Hp -= Dmg * FMath::Pow(1 - Dp / Radius, 1.5) / B.Thick;
				if (Pc.Hp <= 0) DropPiece(B, K, Pc, P, Push);
				else if (bScorch && Dp < Radius)
				{
					// Burn marks fade out from the blast, black at the centre.
					Pc.Col *= FMath::Lerp(.22f, 1.f, FMath::SmoothStep(0.f, 1.f, (float)(Dp / Radius)));
					const bool bSkin = Pc.Mat == K.Skin && (Pc.Mat != EZvAMat::Plywood || (Pc.Size.GetMin() == 8 && Pc.Size.Z > 8));
					if (Pc.Inst >= 0) SetInst(ZvAMat(Pc.Mat).bSolid ? HardIsm : SoftIsm, Pc.Inst, Pc.Col, .3f, bSkin ? PatternOf(Pc.Mat) : 0);
				}
			}
			if (Weaken(b, i, P, Push * .5f)) ++Here;
			else ShowPieces(b, i);
			bTouched = true;
		}
		if (Here || bTouched) CheckSupport(b, P);
		Broken += Here;
	}
	return Broken;
}

void AZvAWorld::ShockPass(const FVector& P, double R0, double R1, float Speed)
{
	for (FDebris& D : Debris)
	{
		if (!D.bOn) continue;
		const FVector V = D.C->GetComponentLocation() - P;
		const double R = V.Size();
		if (R < R0 || R >= R1 || D.Age < .1f) continue;
		D.C->AddImpulse((V.GetSafeNormal() + FVector(0, 0, .5)) * Speed * FMath::Clamp(60.f / D.Mass, .1f, 1.f), NAME_None, true);
		D.Still = 0;
	}
}

void AZvAWorld::Tick(float Dt)
{
	Super::Tick(Dt);
	FZvATimer Timer(TEXT("world tick"));
	PhysicsBudget = BodiesPerFrame / 4;
	Traces = Woken = 0;
	if (Late.Num())
	{
		for (FLate& L : Late) L.Wait += Dt;
		const int32 Now = FMath::Min(Late.Num(), WakesPerFrame);
		for (int32 i = 0; i < Now; ++i) Wake(Late[i]);
		Late.RemoveAt(0, Now);
	}
	CollapseCd -= Dt;
	AZvAUnits* Units = AZvAGameMode::Get(this)->Units;
	for (int32 i = Falling.Num() - 1; i >= 0; --i)
	{
		if ((Falling[i].Delay -= Dt) > 0) continue;
		const FFall F = Falling[i];
		Falling.RemoveAtSwap(i);
		if (!Buildings[F.B].Blocks[F.I].bAlive) continue;
		Break(F.B, F.I, F.From, F.Push);
		CheckSupport(F.B, F.From);
	}
	for (int32 i = Groans.Num() - 1; i >= 0; --i)
	{
		// Too much weight: dust trickles, the frame creaks, then it goes.
		FGroan& Gr = Groans[i];
		FBuilding& B = Buildings[Gr.B];
		FBlock& K = B.Blocks[Gr.I];
		if (!K.bAlive || B.bFalling) { Groans.RemoveAtSwap(i); continue; }
		AZvAGameMode* G = AZvAGameMode::Get(this);
		if ((Gr.Next -= Dt) <= 0)
		{
			Gr.Next = .22f;
			G->Fx->Dust(K.P + FVector(0, 0, K.Size.Z * .4), 130, ZvAMat(K.Skin).Dust);
			if (Rng.FRand() < .4f) G->Sound(TEXT("creak"), .5f, Rng.FRandRange(.8f, 1.15f), .3f);
			else if (Buildings[Gr.B].Blocks[Gr.I].Skin == EZvAMat::Concrete && G->Audio) G->Audio->PlaySparse(TEXT("metal_bend"), 1.5f, .4f, Rng.FRandRange(.8f, 1.1f), .3f); // the steel inside
		}
		if ((Gr.Left -= Dt) > 0) continue;
		const int32 b = Gr.B, k = Gr.I;
		Groans.RemoveAtSwap(i);
		++Overloads;
		const FVector P = K.P;
		Break(b, k, P + FVector(0, 0, 250), 260);
		CheckSupport(b, P);
	}
	if (Unsettled.Num())
	{
		const TMap<int32, FVector> Now = MoveTemp(Unsettled);
		Unsettled.Reset();
		for (const auto& U : Now) Solve(U.Key, U.Value);
	}
	if (!Floaty())
	{
		FZvATimer Time(TEXT("hanging"));
		for (auto It = Hanging.CreateIterator(); It; ++It)
		{
			if ((It.Value() -= Dt) > 0) continue;
			const int32 b = It.Key();
			It.RemoveCurrent();
			FindHanging(b, Drops);
			Shaken.Emplace(Buildings[b].Centre, Buildings[b].Radius);
			break; // one building a frame is plenty
		}
		for (int32 n = 0; n < 10 && Drops.Num(); ++n)
		{
			const FHang H = Drops.Pop(EAllowShrinking::No);
			FBlock& K = Buildings[H.B].Blocks[H.I];
			if (!K.bAlive || Buildings[H.B].bFalling) continue;
			const FVector P = K.P;
			if (H.N < 0) { if (!K.bOpen) { ++Hung; Break(H.B, H.I, P, 60); CheckSupport(H.B, P); } continue; }
			if (!K.Pieces.IsValidIndex(H.N) || !K.Pieces[H.N].bAlive) continue;
			++Hung;
			DropPiece(Buildings[H.B], K, K.Pieces[H.N], P, 45);
			if (Weaken(H.B, H.I, P, 80)) CheckSupport(H.B, P);
		}
	}
	TickRubble(Dt);
	{
		FZvATimer Time(TEXT("collapse"));
		int32 Budget = 6;
		for (int32 b = 0; b < Buildings.Num(); ++b) if (Buildings[b].bFalling && Buildings[b].Alive > 0) Descend(b, Dt, Budget);
	}
	for (int32 i = Crushes.Num() - 1; i >= 0; --i)
	{
		if ((Crushes[i].Delay -= Dt) > 0) continue;
		Units->CrushAt(Crushes[i].P, Crushes[i].R, FVector(0, 0, -200));
		AZvAGameMode::Get(this)->Rides->CrushAt(Crushes[i].P, Crushes[i].R);
		Crushes.RemoveAtSwap(i);
	}
	const TArray<FDent> Hits = MoveTemp(Dents);
	Dents.Reset();
	for (const FDent& D : Hits) if (D.C.IsValid()) AZvAGameMode::Get(this)->Rides->Struck(D.C.Get(), D.P, (float)(FMath::Sqrt(D.Mass) * D.V.Size() / 420), D.V, D.Mass);
	TArray<FKnock> Now = MoveTemp(Knocks);
	Knocks.Reset();
	for (int32 i = 0; i < FMath::Min(Now.Num(), 10); ++i)
	{
		++DebrisHits;
		Hurt(Now[i].P, 170, Now[i].Dmg, 160);
	}
	int32 Checks = 0;
	static const bool bTunnel = FParse::Param(FCommandLine::Get(), TEXT("ZvATunnel")); // test aid: count pieces whose centre crossed a wall or the ground
	for (int32 n = 0; n < Debris.Num(); ++n)
	{
		FDebris& D = Debris[n];
		if (!D.bOn) continue;
		D.Age += Dt;
		D.SoundCd -= Dt;
		if (Checks < 60 && D.Mass > 6 && D.LastV.SizeSquared() > FMath::Square(400.)) { ++Checks; Punch(D, Dt); if (!D.bOn) continue; }
		FVector V = D.C->GetPhysicsLinearVelocity(), P = D.C->GetComponentLocation();
		Catch(D, P, V);
		const double Sp = V.Size();
		D.Still = Sp < 35 ? D.Still + Dt : 0;
		if (Sp > 380 && D.Mass > 12 && D.Age > .08f) Units->StrikeAt(P, D.Size.GetMax() * .5, V, D.Mass);
		D.LastV = V;
		Tell(D, Sp);
		if (bTunnel)
		{
			FHitResult H;
			if (GetWorld()->LineTraceSingleByObjectType(H, D.LastP, P, FCollisionObjectQueryParams(ECC_WorldStatic)) && !H.bStartPenetrating) ++Tunnelled;
		}
		D.LastP = P;
		const double Wl = Terrain->WaterAt(P.X, P.Y);
		if (Wl > AZvATerrain::NoWater && P.Z < Wl) { if (Sp > 250) AZvAGameMode::Get(this)->Fx->Splash(FVector(P.X, P.Y, Wl), FMath::Clamp(D.Mass / 60, .4f, 2.f)); Settle(D); continue; }
		const bool bSmall = D.Mass < 45 && !OldDebris(); // small bits come to rest sooner
		if (D.Still > (bSmall ? .4f : 1.2f) || D.Age > (bSmall ? 6 : 11) || P.Z < HeightAt(P.X, P.Y) - 400) Settle(D);
	}
	FlowTimer -= Dt;
	if (bFlowDirty && FlowTimer <= 0) { bFlowDirty = false; for (FField& F : Fields) F.bDirty = F.Half > 0; FlowTimer = .7f; }
	if (SolvingField >= 0 && Solving.IsReady()) { Fields[SolvingField].D = Solving.Consume(); SolvingField = -1; }
	for (int32 f = 0; f < MaxFields && SolvingField < 0; ++f)
	{
		if (!Fields[f].bDirty) continue;
		Fields[f].bDirty = false;
		SolvingField = f;
		Solving = Async(EAsyncExecution::ThreadPool, [So = Solid, We = Wet, P = Fields[f].P, H = Fields[f].Half] { return SolveFlow(So, We, P, H); });
	}
}
