#include "ZvACommon.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "MeshDescriptionBuilder.h"
#include "StaticMeshAttributes.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Actor.h"

const FZvAPlaneSpec& ZvAPlane(EZvAPlane P)
{
	static const FZvAPlaneSpec S[] = {
		{TEXT(""), TEXT(""), {TEXT("DAY TV"), TEXT("IR WHITE HOT"), TEXT("IR BLACK HOT")}},
		{TEXT("AC-47 SPOOKY, 1965"), TEXT("Three 7.62mm miniguns, 20 flares"), {TEXT("GUNSIGHT"), TEXT("GUNSIGHT"), TEXT("GUNSIGHT")}},
		{TEXT("AC-130A SPECTRE, 1970"), TEXT("Twin 20mm, twin 40mm, truck finder"), {TEXT("NIGHT TELESCOPE"), TEXT("INFRARED"), TEXT("INFRARED")}},
		{TEXT("AC-130E SPECTRE, 1972"), TEXT("Twin 20mm, 40mm, and the first 105mm"), {TEXT("LOW LIGHT TV"), TEXT("INFRARED WHITE"), TEXT("INFRARED BLACK")}},
		{TEXT("AC-130H SPECTRE, 1983-89"), TEXT("Twin 20mm, 40mm, 105mm"), {TEXT("LOW LIGHT TV"), TEXT("INFRARED WHITE"), TEXT("INFRARED BLACK")}},
	};
	return S[(int32)P];
}

const FZvAWeaponSpec& ZvASpec(EZvAWeapon W)
{
	static const FZvAWeaponSpec S[] = {
		//  name               short   rpm    speed    fov  zoom spread lethal shock  shkspd  dmg   blkR   blkD  throw  ammo  kind  size  danger  guidance  motor
		{ TEXT("25MM GAU-12/U"), TEXT("25MM"),  1800.f, 104000.f, 11.f, 5.5f, 0.16f,  170.f,  420.f, 9000.f,  60.f,  230.f,   9.f,  650.f, 3000, EZvAPunch::Small, 1.f, 400.f },
		{ TEXT("40MM L60 BOFORS"), TEXT("40MM"), 120.f,  88000.f, 16.f, 8.f,  0.05f,  550.f, 1500.f, 9000.f, 160.f,  520.f, 120.f, 1300.f,  256, EZvAPunch::Medium, 1.f, 1200.f },
		{ TEXT("105MM M102"),  TEXT("105MM"),      8.f,  47000.f, 24.f, 12.f, 0.02f, 1700.f, 6000.f, 14000.f, 900.f, 1300.f, 900.f, 2400.f,  100, EZvAPunch::Large, 1.f, 3200.f },
		// The Ghostrider's own. Ten tubes on the ramp and eight places under the wings.
		{ TEXT("30MM GAU-23/A"), TEXT("30MM"),   200.f, 103000.f, 13.f, 6.5f, 0.07f,  300.f,  800.f, 9000.f, 130.f,  330.f,  45.f,  950.f,  900, EZvAPunch::Small, 1.6f, 600.f },
		{ TEXT("AGM-176 GRIFFIN"), TEXT("AGM-176"), 20.f, 22000.f, 16.f, 8.f, 0.f,    900.f, 2800.f, 10000.f, 420.f, 650.f, 330.f, 1700.f,    6, EZvAPunch::Medium, 1.5f, 1800.f, EZvAGuide::Laser, true },
		{ TEXT("AGM-114 HELLFIRE"), TEXT("AGM-114"), 12.f, 30000.f, 18.f, 9.f, 0.f,  1300.f, 4200.f, 12000.f, 800.f, 950.f, 800.f, 2200.f,    4, EZvAPunch::Large, .8f, 2600.f, EZvAGuide::Laser, true },
		{ TEXT("GBU-69 SMALL GLIDE"), TEXT("GBU-69"), 15.f, 10500.f, 18.f, 9.f, 0.f, 1450.f, 4600.f, 12000.f, 800.f, 900.f, 500.f, 2200.f,    4, EZvAPunch::Large, .85f, 2800.f, EZvAGuide::Laser },
		{ TEXT("GBU-39 SMALL DIAMETER"), TEXT("GBU-39"), 10.f, 12000.f, 24.f, 12.f, 0.f, 2100.f, 7500.f, 15000.f, 1500.f, 1700.f, 1400.f, 3000.f, 4, EZvAPunch::Large, 1.3f, 4200.f, EZvAGuide::Fixed },
		// The first Spooky, an AC-47 of 1965: three miniguns on one trigger, and light to shoot by.
		{ TEXT("THREE 7.62MM MINIGUNS"), TEXT("7.62MM"), 3600.f, 85000.f, 20.f, 10.f, 0.30f, 120.f, 260.f, 9000.f, 34.f, 120.f,  3.f,  420.f, 24000, EZvAPunch::Small, .7f, 350.f },
		{ TEXT("MK 24 FLARE"), TEXT("FLARE"),     15.f,  30000.f, 30.f, 15.f, 0.f,    0.f,    1.f, 9000.f,   0.f,    0.f,   0.f,    0.f,   20, EZvAPunch::Small, 1.f, 0.f },
		// The Spectre of 1983 had a pair of these where the later Spooky has its 25 mm.
		{ TEXT("TWIN 20MM VULCANS"), TEXT("20MM"), 2400.f, 100000.f, 13.f, 6.5f, 0.22f, 150.f, 360.f, 9000.f, 48.f, 190.f, 6.f, 560.f, 6000, EZvAPunch::Small, .85f, 380.f },
		// For the scene builder only. The bomblets are what a cluster bomb lets go; nobody can fire them.
		{ TEXT("CBU-87 CLUSTER BOMB"), TEXT("CBU-87"), 8.f, 12000.f, 24.f, 12.f, 0.f, 0.f,    1.f, 9000.f,   0.f,    0.f,   0.f,    0.f,    8, EZvAPunch::Large, 1.f, 5500.f, EZvAGuide::Fixed },
		{ TEXT("BOMBLET"), TEXT("BOMBLET"),      600.f,  4000.f, 24.f, 12.f, 0.f,    380.f,  950.f, 9000.f, 150.f,  330.f,  38.f, 1000.f,    0, EZvAPunch::Small, 2.1f, 900.f },
		{ TEXT("MK 77 NAPALM"), TEXT("NAPALM"),     8.f, 13000.f, 24.f, 12.f, 0.f,    520.f, 1000.f, 7000.f, 120.f,  300.f,  14.f,  500.f,    8, EZvAPunch::Large, 1.f, 5000.f, EZvAGuide::Fixed },
		{ TEXT("GBU-43 MOAB"), TEXT("GBU-43"),      3.f,  9000.f, 30.f, 15.f, 0.f,   4600.f, 14000.f, 17000.f, 2600.f, 3000.f, 1900.f, 3800.f, 1, EZvAPunch::Large, 2.3f, 9000.f, EZvAGuide::Fixed },
		{ TEXT("HIGH ENERGY LASER"), TEXT("LASER"), 1200.f, 100000.f, 14.f, 7.f, 0.f, 140.f,  210.f, 9000.f,  52.f,  130.f,  10.f,  160.f, 4000, EZvAPunch::Small, .6f, 350.f },
	};
	static_assert(UE_ARRAY_COUNT(S) == (int32)EZvAWeapon::Count);
	return S[(int32)W];
}

int32 ZvAAmmoCount(EZvAWeapon W) { return W == EZvAWeapon::Gun105 ? 3 : W == EZvAWeapon::Flare || W == EZvAWeapon::Bomblet || W == EZvAWeapon::Laser ? 1 : 2; }

const FZvAAmmoSpec& ZvAAmmo(EZvAWeapon W, int32 T)
{
	static const FZvAAmmoSpec A[(int32)EZvAWeapon::Count][ZvAMaxAmmo] = {
		//   short        name                            blast  block  crater fire  pierce delay  air
		{ { TEXT("HEI"),   TEXT("High explosive incendiary"), 1,     1,     1,     0 },
		  { TEXT("API"),   TEXT("Armour piercing incendiary"), .3f,  .3f,   1,     0,   true },  {} },
		{ { TEXT("HE"),    TEXT("High explosive"),           1,     1,     1,     0 },
		  { TEXT("INC"),   TEXT("Incendiary"),               .75f,  .6f,   .5f,   16 },          {} },
		{ { TEXT("HE"),    TEXT("Impact fuze"),              1,     1,     1,     11 },
		  { TEXT("DELAY"), TEXT("Delay fuze, bursts inside"), .7f,  1.5f,  1.35f, 9,   false, true },
		  { TEXT("AIR"),   TEXT("Airburst over open ground"), 1.45f, .3f,   0,     0,   false, false, true } },
		{ { TEXT("HEI"),   TEXT("High explosive incendiary"), 1,     1,     1,     0 },
		  { TEXT("API"),   TEXT("Armour piercing incendiary"), .3f,  .3f,   1,     0,   true },  {} },
		{ { TEXT("IMPACT"), TEXT("Laser guided. Hold the crosshair on target"), 1, 1, 1, 5 },
		  { TEXT("AIR"),   TEXT("Laser guided, bursts overhead"), 1.35f, .3f, 0,   0,   false, false, true }, {} },
		{ { TEXT("BLAST"), TEXT("Laser guided. Hold the crosshair on target"), 1, 1, 1, 10 },
		  { TEXT("DELAY"), TEXT("Laser guided, bursts inside"), .7f, 1.5f, 1.2f,   9,   false, true }, {} },
		{ { TEXT("AIR"),   TEXT("Glide bomb, bursts overhead. Follows the crosshair"), 1, .4f, 0, 0, false, false, true },
		  { TEXT("IMPACT"), TEXT("Glide bomb, bursts on impact. Follows the crosshair"), .8f, 1, 1, 8 }, {} },
		{ { TEXT("IMPACT"), TEXT("Glide bomb. Flies to the spot you mark"), 1, 1,  1,     12 },
		  { TEXT("DELAY"), TEXT("Glide bomb to a marked spot, bursts inside"), .7f, 1.6f, 1.35f, 10, false, true }, {} },
		{ { TEXT("FAST"),  TEXT("Full rate, 100 rounds a second from each gun"), 1, 1, 0, 0 },
		  { TEXT("SLOW"),  TEXT("Half rate. Cooler, and the ammunition lasts"), 1, 1, 0, 0 }, {} },
		{ { TEXT(""),      TEXT("Parachute flare. Lights the ground under the crosshair"), 1, 1, 0, 0 }, {}, {} },
		{ { TEXT("HEI"),   TEXT("High explosive incendiary"), 1,     1,     1,     0 },
		  { TEXT("API"),   TEXT("Armour piercing incendiary"), .3f,  .3f,   1,     0,   true },  {} },
		{ { TEXT("WIDE"),  TEXT("Cluster bomb. Opens over the spot you mark and covers 60 m"), 1, 1, 0, 0, false, false, true },
		  { TEXT("TIGHT"), TEXT("Cluster bomb. Opens over the spot you mark and covers 30 m"), 1, 1, 0, 0, false, false, true }, {} },
		{ { TEXT(""),      TEXT("Bomblet"), 1, 1, .4f, 0 }, {}, {} },
		{ { TEXT("LINE"),  TEXT("Napalm. A wall of fire 70 m long, the way the aircraft is flying"), 1, 1, 0, 30 },
		  { TEXT("POOL"),  TEXT("Napalm. A pool of fire 35 m across"), 1, 1, 0, 30 }, {} },
		{ { TEXT("AIR"),   TEXT("Bursts overhead. Flies to the spot you mark"), 1, .8f, 0, 14, false, false, true },
		  { TEXT("IMPACT"), TEXT("Bursts on the ground. Flies to the spot you mark"), .8f, 1, 1, 14 }, {} },
		{ { TEXT(""),      TEXT("Laser. Hold the crosshair on it until it burns"), 1, 1, 0, 0 }, {}, {} },
	};
	return A[(int32)W][FMath::Clamp(T, 0, ZvAAmmoCount(W) - 1)];
}

FVector ZvALaunchVelocity(const FVector& From, const FVector& Target, float Speed, float G)
{
	const FVector D = Target - From;
	const double T = FMath::Max(D.Size() / Speed, 0.01);
	return D / T - FVector(0, 0, 0.5 * G * T);
}

void FZvASoup::Tri(const FVector& A, const FVector& B, const FVector& C, const FVector& Inside, const FLinearColor& Col)
{
	const FVector N = (B - C) ^ (A - C);
	if (N.SizeSquared() < 1e-9) return;
	const bool bOut = (N | ((A + B + C) / 3.0 - Inside)) >= 0;
	Tris.Add(bOut ? FTri{A, B, C, Col} : FTri{A, C, B, Col});
}

void FZvASoup::Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Inside, const FLinearColor& Col)
{
	Tri(A, B, C, Inside, Col);
	Tri(A, C, D, Inside, Col);
}

void FZvASoup::Hex(const FVector (&P)[8], const FLinearColor& Col)
{
	FVector O = FVector::ZeroVector;
	for (const FVector& V : P) O += V / 8.0;
	Quad(P[0], P[1], P[2], P[3], O, Col);
	Quad(P[4], P[5], P[6], P[7], O, Col);
	for (int32 i = 0; i < 4; ++i)
	{
		const int32 j = (i + 1) % 4;
		Quad(P[i], P[j], P[j + 4], P[i + 4], O, Col);
	}
}

void FZvASoup::Box(const FVector& Centre, const FVector& H, const FLinearColor& Col, const FRotator& Rot)
{
	const double SX[4] = {-1, 1, 1, -1}, SY[4] = {-1, -1, 1, 1};
	FVector P[8];
	for (int32 i = 0; i < 8; ++i)
		P[i] = Centre + Rot.RotateVector(FVector(SX[i % 4] * H.X, SY[i % 4] * H.Y, i < 4 ? -H.Z : H.Z));
	Hex(P, Col);
}

void FZvASoup::Ico(const FVector& Centre, double Radius, int32 Subdiv, const FLinearColor& Col, double Jitter, int32 Seed)
{
	const double T = (1.0 + FMath::Sqrt(5.0)) / 2.0;
	const FVector V[12] = { {-1,T,0},{1,T,0},{-1,-T,0},{1,-T,0},{0,-1,T},{0,1,T},{0,-1,-T},{0,1,-T},{T,0,-1},{T,0,1},{-T,0,-1},{-T,0,1} };
	const int32 F[20][3] = { {0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
		{3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1} };
	TArray<FVector> Pts;
	for (const auto& f : F) for (int32 k : f) Pts.Add(V[k].GetSafeNormal());
	for (int32 s = 0; s < Subdiv; ++s)
	{
		TArray<FVector> Next;
		for (int32 i = 0; i < Pts.Num(); i += 3)
		{
			const FVector A = Pts[i], B = Pts[i + 1], C = Pts[i + 2];
			const FVector AB = (A + B).GetSafeNormal(), BC = (B + C).GetSafeNormal(), CA = (C + A).GetSafeNormal();
			for (const FVector& Q : {A, AB, CA, AB, B, BC, CA, BC, C, AB, BC, CA}) Next.Add(Q);
		}
		Pts = MoveTemp(Next);
	}
	auto Pos = [&](const FVector& N)
	{
		// Same corner must get the same offset in every triangle that shares it.
		const FIntVector Q(FMath::RoundToInt32(N.X * 500), FMath::RoundToInt32(N.Y * 500), FMath::RoundToInt32(N.Z * 500));
		FRandomStream R((int32)(GetTypeHash(Q) ^ (uint32)(Seed * 7919)));
		R.FRand();
		return Centre + N * Radius * (1.0 + Jitter * (R.FRand() * 2 - 1));
	};
	for (int32 i = 0; i < Pts.Num(); i += 3) Tri(Pos(Pts[i]), Pos(Pts[i + 1]), Pos(Pts[i + 2]), Centre, Col);
}

void FZvASoup::Frustum(const FVector& A, const FVector& B, double RA, double RB, int32 Sides, const FLinearColor& Col)
{
	const FVector Ax = (B - A).GetSafeNormal();
	FVector U, W;
	Ax.FindBestAxisVectors(U, W);
	const FVector Mid = (A + B) / 2;
	for (int32 i = 0; i < Sides; ++i)
	{
		const double T0 = 2 * UE_DOUBLE_PI * i / Sides, T1 = 2 * UE_DOUBLE_PI * (i + 1) / Sides;
		const FVector D0 = U * FMath::Cos(T0) + W * FMath::Sin(T0), D1 = U * FMath::Cos(T1) + W * FMath::Sin(T1);
		Quad(A + D0 * RA, A + D1 * RA, B + D1 * RB, B + D0 * RB, Mid, Col);
		Tri(A, A + D0 * RA, A + D1 * RA, Mid, Col);
		Tri(B, B + D0 * RB, B + D1 * RB, Mid, Col);
	}
}

void FZvASoup::Loft(const TArray<FSection>& S, int32 Sides, const FLinearColor& Col)
{
	auto P = [&](const FSection& s, int32 i)
	{
		const double T = 2 * UE_DOUBLE_PI * (i + 0.5) / Sides;
		return FVector(s.X, s.CY + s.RY * FMath::Cos(T), s.CZ + s.RZ * FMath::Sin(T));
	};
	for (int32 k = 0; k + 1 < S.Num(); ++k)
	{
		const FVector Mid((S[k].X + S[k + 1].X) / 2, (S[k].CY + S[k + 1].CY) / 2, (S[k].CZ + S[k + 1].CZ) / 2);
		for (int32 i = 0; i < Sides; ++i) Quad(P(S[k], i), P(S[k], i + 1), P(S[k + 1], i + 1), P(S[k + 1], i), Mid, Col);
	}
	const int32 Ends[2] = {0, S.Num() - 1};
	for (int32 e : Ends)
	{
		const FVector O(S[e].X, S[e].CY, S[e].CZ), In(S[e ? e - 1 : 1].X, O.Y, O.Z);
		for (int32 i = 0; i < Sides; ++i) Tri(O, P(S[e], i), P(S[e], i + 1), In, Col);
	}
}

bool FZvASoup::Model(const TCHAR* Name, const FTransform& At, FLinearColor* Base)
{
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectContentDir() / TEXT("Data/models") / FString(Name) + TEXT(".txt"))) || Lines.Num() < 2)
	{
		UE_LOG(LogZvA, Warning, TEXT("model %s is missing"), Name);
		return false;
	}
	TArray<FString> V;
	auto At3 = [&V](int32 i) { return FVector(FCString::Atod(*V[i]), FCString::Atod(*V[i + 1]), FCString::Atod(*V[i + 2])); };
	FLinearColor Top = FLinearColor::White;
	Lines[0].ParseIntoArrayWS(V);
	if (V.Num() == 3) Top = FLinearColor(At3(0));
	if (Base) { *Base = Top; Top = FLinearColor::White; } // the caller multiplies it in
	for (int32 n = 1; n < Lines.Num(); ++n)
	{
		V.Reset();
		if (Lines[n].ParseIntoArrayWS(V) != 12) continue;
		Tris.Add({At.TransformPosition(At3(0)), At.TransformPosition(At3(3)), At.TransformPosition(At3(6)), FLinearColor(At3(9)) * Top});
	}
	return true;
}

UStaticMesh* FZvASoup::Build(UObject* Outer, UMaterialInterface* Mat, bool bCollision) const
{
	FMeshDescription MD;
	FStaticMeshAttributes(MD).Register();
	FMeshDescriptionBuilder B;
	B.SetMeshDescription(&MD);
	B.SetNumUVLayers(1);
	const FPolygonGroupID G = B.AppendPolygonGroup(TEXT("Mat"));
	for (const FTri& T : Tris)
	{
		const FVector N = ((T.B - T.C) ^ (T.A - T.C)).GetSafeNormal();
		const FVector Tan = (T.B - T.A).GetSafeNormal();
		FVertexInstanceID I[3];
		const FVector P[3] = {T.A, T.B, T.C};
		const FLinearColor Cols[3] = {Shade ? Shade(T.A) : T.Col, Shade ? Shade(T.B) : T.Col, Shade ? Shade(T.C) : T.Col};
		for (int32 k = 0; k < 3; ++k)
		{
			I[k] = B.AppendInstance(B.AppendVertex(P[k]));
			B.SetInstanceTangentSpace(I[k], N, Tan, 1.f);
			B.SetInstanceUV(I[k], FVector2D(k == 1, k == 2), 0);
			B.SetInstanceColor(I[k], FVector4f(Cols[k].R, Cols[k].G, Cols[k].B, Cols[k].A));
		}
		B.AppendTriangle(I[0], I[1], I[2], G);
	}
	UStaticMesh* Mesh = NewObject<UStaticMesh>(Outer);
	Mesh->GetStaticMaterials().Add(FStaticMaterial(Mat, TEXT("Mat"))); // the third name only exists in the editor
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bFastBuild = true;
	Params.bBuildSimpleCollision = bCollision;
	Params.bMarkPackageDirty = false;
	Params.bCommitMeshDescription = false;
	Mesh->BuildFromMeshDescriptions({&MD}, Params);
	return Mesh;
}

UInstancedStaticMeshComponent* FZvAInstances::MakeComponent(AActor* Owner, UStaticMesh* Mesh, UMaterialInterface* Mat, bool bShadow, bool bCollide)
{
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(Owner);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	C->SetMaterial(0, Mat);
	C->SetNumCustomDataFloats(Stride);
	C->SetCastShadow(bShadow);
	C->SetCanEverAffectNavigation(false);
	if (bCollide) C->SetCollisionProfileName(TEXT("BlockAll"));
	else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetupAttachment(Owner->GetRootComponent());
	C->RegisterComponent();
	Owner->AddInstanceComponent(C);
	return C;
}

static const FTransform GHidden(FQuat::Identity, FVector(0, 0, -200000), FVector(0.001));

void FZvAInstances::Init(AActor* Owner, UStaticMesh* Mesh, UMaterialInterface* Mat, int32 Capacity, bool bShadow)
{
	C = MakeComponent(Owner, Mesh, Mat, bShadow, false);
	// Bounds change every frame, so never cull the component as a whole.
	C->BoundsScale = 1.f;
	X.Init(GHidden, Capacity);
	D.Init(0.f, Capacity * Stride);
	C->AddInstances(X, false, true);
}

void FZvAInstances::Add(const FTransform& T, const FLinearColor& Col, float Heat, float Glow, float Extra)
{
	if (Num >= X.Num()) return;
	X[Num] = T;
	float* F = &D[Num * Stride];
	F[0] = Col.R; F[1] = Col.G; F[2] = Col.B; F[3] = Heat; F[4] = Glow; F[5] = Extra;
	++Num;
}

void FZvAInstances::Flush()
{
	const int32 N = FMath::Max(Num, Prev);
	for (int32 i = Num; i < Prev; ++i) X[i] = GHidden;
	Prev = Num;
	if (N == 0) return;
	C->BatchUpdateInstancesTransforms(0, TArrayView<const FTransform>(X.GetData(), N), true, false, true);
	for (int32 i = 0; i < Num; ++i) C->SetCustomData(i, TArrayView<const float>(&D[i * Stride], Stride), false);
	C->MarkRenderInstancesDirty();
}

UMaterialInterface* ZvAMaterial(const TCHAR* Name)
{
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name));
	if (!Mat) UE_LOG(LogZvA, Error, TEXT("Missing material %s: run Tools/build_assets.py"), Name);
	return Mat;
}

UStaticMesh* ZvACube()
{
	return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
}

FTransform ZvAStreak(const FVector& A, const FVector& B, float Width)
{
	const FVector D = B - A;
	return FTransform(D.ToOrientationQuat(), (A + B) / 2, FVector(FMath::Max(D.Size(), 1.0), Width, Width) / 100.0);
}

FQuat ZvALieFlat(const FQuat& Q, const FVector& Size, const FVector& Up)
{
	const FVector Thin = Size.X <= Size.Y && Size.X <= Size.Z ? FVector::XAxisVector : Size.Y <= Size.Z ? FVector::YAxisVector : FVector::ZAxisVector;
	const FVector Now = Q.RotateVector(Thin);
	return FQuat::FindBetweenNormals(Now, (Now | Up) < 0 ? -Up : Up) * Q;
}

TMap<FString, FZvATimer::FStat>& FZvATimer::All() { static TMap<FString, FStat> A; return A; }
TMap<FString, FZvATimer::FStat>& FZvATimer::Lately() { static TMap<FString, FStat> A; return A; }
bool FZvATimer::Keeps() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZvASlow")); return b; }

const FString& FZvAStore::TestDir()
{
	static const FString Dir = [] { FString D; FParse::Value(FCommandLine::Get(), TEXT("ZvASaveDir="), D); return D; }();
	return Dir;
}

FString FZvAStore::Path(const TCHAR* Name) { return FPaths::ConvertRelativePathToFull((TestDir().IsEmpty() ? FPaths::ProjectSavedDir() : TestDir()) / Name); }

TMap<FString, FString> FZvAStore::Load(const FString& File)
{
	TMap<FString, FString> Out;
	TArray<FString> Lines;
	if (!FPaths::FileExists(File) || !FFileHelper::LoadFileToStringArray(Lines, *File)) return Out;
	for (const FString& L : Lines) { FString K, V; if (L.Split(TEXT("="), &K, &V)) Out.Add(K.TrimStartAndEnd(), V.TrimStartAndEnd()); }
	return Out;
}

bool FZvAStore::Save(const FString& File, const TMap<FString, FString>& Values)
{
	FString S;
	for (const auto& P : Values) S += P.Key + TEXT("=") + P.Value + LINE_TERMINATOR;
	// Written beside the old file and then swapped in, so a crash half way leaves the old one.
	const FString New = File + TEXT(".new");
	const bool bOk = FFileHelper::SaveStringToFile(S, *New) && IFileManager::Get().Move(*File, *New);
	if (!bOk) UE_LOG(LogZvA, Error, TEXT("Could not save %s"), *File);
	return bOk;
}

bool ZvASoftBodies() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZvASoftBodies")); return b; }
