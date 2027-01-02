// Landscapes other than the town, and the big structures that stand in them.
#include "ZvAWorld.h"
#include "ZvACombat.h"
#include "ZvAGameMode.h"
#include "ZvARides.h"
#include "ZvATerrain.h"
#include "ZvAUnits.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "HighResScreenshot.h"
#include "Misc/Paths.h"
#include "ZvACities.h"

static const FLinearColor Asphalt(.115f, .117f, .122f), Lines(.55f, .53f, .46f), Conc(.31f, .30f, .28f), Steel(.20f, .115f, .085f);

EZvAPlace& ZvAPlace() { static EZvAPlace P = EZvAPlace::Town; return P; }

void AZvAWorld::Fixed(const FVector& P, const FVector& Size, const FRotator& R, const FLinearColor& Col)
{
	AddInst(BaseIsm, FTransform(R, P, Size / 100), Col, .15f);
}

int32 AZvAWorld::AddGreatBridge(double X0, double X1, double Y)
{
	const int32 Id = Buildings.AddDefaulted();
	FBuilding& B = Buildings[Id];
	B.bBridge = true;
	const int32 N = FMath::RoundToInt32((X1 - X0) / (8.5 * M));
	const double L = (X1 - X0) / N, Z0 = HeightAt(X0, Y), Z1 = HeightAt(X1, Y), Tall = 6.4 * M, Side = 6.3 * M;
	for (int32 n = 0; n < N; ++n)
	{
		const double T = (n + .5) / N, X = FMath::Lerp(X0, X1, T), Z = FMath::Lerp(Z0, Z1, T) + 2.6 * M * FMath::Sin(UE_DOUBLE_PI * T) - 18;
		Decks.Add({Id, AddBlock(B, {n, 0, 0}, FVector(X, Y, Z), FVector(L + 10, 12 * M, 80), Conc * .9f, 150.f, EZvAMat::Concrete)});
		FBlock& K = B.Blocks.Last();
		auto Bar = [&](const FVector& P, const FVector& S, double Pitch) { K.Trim.Add(AddInst(TrimIsm, FTransform(FRotator(Pitch, 0, 0), K.P + P, S / 100), Steel * Rng.FRandRange(.9f, 1.12f), .15f)); };
		// A girder on each side: posts, a top rail and a slanting brace in every length.
		for (int32 s = -1; s <= 1; s += 2)
		{
			Bar(FVector(0, s * Side, 75), FVector(L, 22, 90), 0);
			if (n == 0 || n == N - 1) { const double Up = n ? -1 : 1; Bar(FVector(0, s * Side, Tall / 2 + 20), FVector(FVector2D(L, Tall).Size(), 44, 44), Up * FMath::RadiansToDegrees(FMath::Atan2(Tall, L))); continue; }
			Bar(FVector(-L / 2, s * Side, Tall / 2 + 20), FVector(38, 38, Tall), 0);
			Bar(FVector(0, s * Side, Tall + 30), FVector(L + 20, 48, 48), 0);
			Bar(FVector(0, s * Side, Tall / 2 + 20), FVector(FVector2D(L, Tall).Size(), 28, 28), (n * 2 < N ? -1 : 1) * FMath::RadiansToDegrees(FMath::Atan2(Tall, L)));
		}
		if (n > 0 && n < N - 1) Bar(FVector(-L / 2, 0, Tall + 30), FVector(34, Side * 2, 34), 0); // across the top
		if (n % 3 == 1)
		{
			const double Bed = HeightAt(X, Y) - 3 * M, Top = Z - 42;
			Fixed(FVector(X, Y, (Bed + Top) / 2), FVector(240, 9.5 * M, Top - Bed), FRotator::ZeroRotator, Conc * .8f);
			Fixed(FVector(X, Y, Bed + 3.2 * M), FVector(420, 12 * M, 2.4 * M), FRotator::ZeroRotator, Conc * .7f);
		}
	}
	B.Piers = 3;
	Finish(B);
	ReinforceBridge(Id, 700);
	return Id;
}

void AZvAWorld::DropSpans(int32 BI, const FVector& From)
{
	FBuilding& B = Buildings[BI];
	const int32 N = B.Blocks.Num();
	for (int32 i = 0; i < N;)
	{
		if (!B.Blocks[i].bAlive) { ++i; continue; }
		int32 End = i;
		bool bHeld = i == 0;
		for (; End < N && B.Blocks[End].bAlive && (End == i || End != B.Seam + 1); ++End) bHeld |= (B.Feet.Num() ? B.Feet.Contains(End) : End % B.Piers == 1) || End == N - 1;
		if (!bHeld) { Break(BI, i, From, 40); return; } // each break looks again, so the rest follows
		i = End;
	}
}

int32 AZvAWorld::AddTowerBridge(double Reach)
{
	const FLinearColor Stone(.36f, .335f, .285f), Blue(.075f, .20f, .30f), Pale(.50f, .54f, .55f), Slate(.085f, .095f, .11f), Gold(.55f, .38f, .08f);
	constexpr int32 N = 12, Foot = 3; // lengths of road, and the one that runs under the first tower
	const double L = 2 * Reach / N;
	auto Top = [&](double Y) { return FMath::Lerp(HeightAt(0, -Reach), HeightAt(0, Reach), (Y / Reach + 1) / 2) + 3.4 * M * FMath::Cos(Y / Reach * UE_DOUBLE_HALF_PI) + 22; };
	const int32 Id = Buildings.AddDefaulted();
	{
		FBuilding& B = Buildings[Id];
		B.bBridge = true;
		B.Rot = FRotator(0, 90, 0).Quaternion();
		for (int32 n = 0; n < N; ++n)
		{
			const double Y = (n + .5) * L - Reach;
			const bool bLeaf = n > Foot && n < N - 1 - Foot;
			Decks.Add({Id, AddBlock(B, {n, 0, 0}, FVector(0, Y, Top(Y) - 40), FVector(L + (bLeaf ? 0 : 10), 11 * M, 80), Conc * (bLeaf ? .72f : .9f), 150.f, EZvAMat::Concrete)});
			FBlock& K = B.Blocks.Last();
			auto Bar = [&](const FVector& P, const FVector& Q, double W, const FLinearColor& C) { K.Trim.Add(AddInst(TrimIsm, FTransform((Q - P).Rotation(), (P + Q) / 2, FVector((Q - P).Size(), W, W) / 100), C * Rng.FRandRange(.9f, 1.1f), .15f)); };
			for (int32 s = -1; s <= 1; s += 2)
			{
				const double X = s * 560;
				K.Trim.Add(AddInst(TrimIsm, FTransform(FQuat::Identity, K.P + FVector(X, 0, 75), FVector(.3, L / 100, 1.3)), Blue * Rng.FRandRange(.85f, 1.1f), .15f));
				// The chains: high on the towers, down to the road at each end. One has let go.
				if (n >= Foot && n <= N - 1 - Foot) continue;
				auto Hang = [&](double y) { const double U = FMath::Clamp((Reach - FMath::Abs(y)) / (Foot * L), 0., 1.); return Top(y) + 110 + 16 * M * U * U; };
				if (s > 0 && n == N - 3) { Bar(FVector(X, Y - L / 2, Hang(Y - L / 2)), FVector(X + 120, Y - L * .2, Top(Y) + 250), 46, Blue); continue; }
				if (s > 0 && n == N - 2) { Bar(FVector(X + 40, Y - L / 2, Top(Y) + 60), FVector(X, Y + L / 2, Hang(Y + L / 2)), 46, Blue); continue; }
				Bar(FVector(X, Y - L / 2, Hang(Y - L / 2)), FVector(X, Y + L / 2, Hang(Y + L / 2)), 62, Blue);
				for (double d : {-.25, .25}) if (const double y = Y + d * L; Hang(y) > Top(y) + 200) Bar(FVector(X, y, Top(y)), FVector(X, y, Hang(y)), 14, Pale);
			}
		}
		B.Feet = {0, Foot, N - 1 - Foot, N - 1};
		B.Seam = N / 2 - 1;
		Finish(B);
	}
	ReinforceBridge(Id, 1700);
	// The towers: two legs, an arch over the road, corner turrets and a steep roof. The south one has lost its top.
	for (int32 s = -1; s <= 1; s += 2)
	{
		const double Y = s * (Reach - (Foot + .5) * L), Floor = Top(Y) - 100;
		const bool bWhole = s < 0;
		const int32 T = AddShape(FVector2D(0, Y), 0, FIntVector(5, 3, 10), Stone, EZvAMat::Concrete, [&](int32 x, int32 y, int32 z)
		{
			if (x > 0 && x < 4 && z < 2) return false;
			if (z == 9) return bWhole && (x == 0 || x == 4) && y != 1;
			return bWhole || z < 6 || z < (x == 0 ? 9 : x == 1 ? 8 : x == 2 ? 7 : 6 + (y == 0));
		}, .7f, Floor);
		(bWhole ? TowerN : TowerS) = T;
		const double Bed = HeightAt(0, Y) - 3 * M;
		Fixed(FVector(0, Y, (Bed + Floor - 60) / 2), FVector(25 * M, 14 * M, Floor - 60 - Bed), FRotator::ZeroRotator, Stone * .62f);
		for (int32 e = -1; e <= 1; e += 2) Fixed(FVector(e * 12.5 * M, Y, (Bed + Floor - 160) / 2), FVector(9.9 * M, 9.9 * M, Floor - 160 - Bed), FRotator(0, 45, 0), Stone * .58f);
		FBuilding& B = Buildings[T];
		auto On = [&](const FIntVector& Cell, const FVector& Off, const FVector& Size, const FLinearColor& C, const FRotator& R = FRotator::ZeroRotator)
		{
			if (const int32* I = B.Map.Find(Cell)) B.Blocks[*I].Trim.Add(AddInst(TrimIsm, FTransform(R, B.Blocks[*I].P + Off * M, Size), C, .16f));
		};
		for (int32 x : {0, 4}) for (int32 y : {0, 2})
		{
			if (!bWhole) { if (x == 0) On({x, y, 8}, FVector(0, 0, 2.6), FVector(2.2, 2.2, 1.6), Slate, FRotator(14, 20, 0)); continue; }
			for (int32 k = 0; k < 4; ++k) On({x, y, 9}, FVector(0, 0, 2.2 + k * 1.5), FVector(3.6 - k * 1.0, 3.6 - k * 1.0, 1.6), Slate);
			On({x, y, 9}, FVector(0, 0, 8.4), FVector(.22, .22, 2.6), Gold);
		}
		if (bWhole)
		{
			for (int32 k = 0; k < 6; ++k) On({2, 1, 8}, FVector(0, 0, 2.5 + k * 1.5), FVector(12 - k * 1.5, 10.5 - k * 1.65, 1.6), Slate * (1 + .05f * (k & 1)));
			On({2, 1, 8}, FVector(0, 0, 12.4), FVector(.3, .3, 4), Gold);
			On({2, 1, 8}, FVector(3.5, 0, 9), FVector(.14, .14, 9), Pale); // the signal team's aerial
			On({2, 1, 8}, FVector(3.5, 0, 13.4), FVector(.5, .5, .5), FLinearColor(1.4f, .10f, .06f));
		}
		// Each tower still holds its half of the two high footways. On the south side they end in the air.
		for (int32 x : {1, 3}) On({x, s < 0 ? 2 : 0, 6}, FVector(0, -s * (bWhole ? 10.2 : 6.6), bWhole ? 0 : -.9), FVector(2.6, bWhole ? 16.4 : 9, 2.8), Blue * 1.15f, FRotator(0, 0, bWhole ? 0 : 9));
		for (int32 x : {0, 4}) for (int32 z : {3, 6, 8}) for (int32 y = 0; y < 3; ++y) On({x, y, z}, FVector(0, 0, 1.7), FVector(4.3, 4.3, .35), Pale * .75f);
	}
	return Id;
}

bool AZvAWorld::FindGap(int32 BI, FVector& Out) const
{
	for (int32 i = Buildings[BI].Blocks.Num() - 1; i >= 0; --i) if (const FBlock& K = Buildings[BI].Blocks[i]; !K.bAlive) { Out = K.P; return true; }
	return false;
}

int32 AZvAWorld::AddStadium(const FVector2D& At, double Yaw)
{
	const FIntVector D(27, 21, 4);
	const int32 Id = AddShape(At, Yaw, D, FLinearColor(.40f, .39f, .37f), EZvAMat::Concrete, [&](int32 x, int32 y, int32 z)
	{
		const double U = (x - (D.X - 1) / 2.) / (D.X / 2.), V = (y - (D.Y - 1) / 2.) / (D.Y / 2.), R = FMath::Max3(FMath::Abs(U), FMath::Abs(V), (FMath::Abs(U) + FMath::Abs(V)) * .68);
		// Stands that rise towards the outside, with a way in on each side.
		if (R > 1.01 || R < .58 || FMath::Abs(x - D.X / 2) < 2 || FMath::Abs(y - D.Y / 2) < 1) return false;
		return z < 1 + (int32)((R - .58) / .42 * 3.5);
	}, .2f);
	FBuilding& B = Buildings[Id];
	// Rows of seats on every step, in two colours.
	for (FBlock& K : B.Blocks)
		if (!B.Map.Contains(K.Cell + FIntVector(0, 0, 1)))
			for (int32 r = -1; r <= 1; ++r)
			{
				const bool bEnd = FMath::Abs(K.Cell.X - D.X / 2) * D.Y > FMath::Abs(K.Cell.Y - D.Y / 2) * D.X;
				const FVector Off = bEnd ? FVector(r * 125, 0, K.Size.Z / 2 + 24) : FVector(0, r * 125, K.Size.Z / 2 + 24);
				K.Trim.Add(AddInst(TrimIsm, FTransform(B.Rot, K.P + B.Rot.RotateVector(Off), bEnd ? FVector(.6, 3.6, .5) : FVector(3.6, .6, .5)), (K.Cell.X + K.Cell.Y) % 5 ? FLinearColor(.08f, .17f, .36f) : FLinearColor(.55f, .52f, .44f), .17f));
			}
	double Low = 1e9;
	for (const FBlock& K : B.Blocks) Low = FMath::Min(Low, K.P.Z - K.Size.Z / 2);
	const FRotator R(0, Yaw, 0);
	const FVector C(At, Low);
	auto Put = [&](double X, double Y, double Z, const FVector& S, const FLinearColor& Col) { Fixed(C + R.RotateVector(FVector(X * M, Y * M, Z)), S, R, Col); };
	for (int32 n = -3; n <= 3; ++n) Put(n * 7.2, 0, -8, FVector(720, 38 * M, 24), n & 1 ? FLinearColor(.11f, .21f, .075f) : FLinearColor(.135f, .25f, .09f)); // mown stripes
	for (int32 n = -1; n <= 1; ++n) Put(n * 24., 0, 6, FVector(24, 36 * M, 4), Lines * 1.3f);
	for (int32 s = -1; s <= 1; s += 2) { Put(0, s * 18., 6, FVector(48 * M, 24, 4), Lines * 1.3f); Put(s * 23.5, 0, 130, FVector(12, 7.3 * M, 14), FLinearColor(.7f, .7f, .7f)); for (int32 k = -1; k <= 1; k += 2) Put(s * 23.5, k * 3.6, 70, FVector(14, 14, 130), FLinearColor(.7f, .7f, .7f)); }
	for (int32 k = 0; k < 4; ++k)
	{
		const double X = (k & 1 ? 1 : -1) * 47., Y = (k & 2 ? 1 : -1) * 37.;
		Put(X, Y, 13 * M, FVector(70, 70, 26 * M), FLinearColor(.28f, .29f, .30f));
		Put(X, Y, 26.5 * M, FVector(120, 6 * M, 3.2 * M), FLinearColor(.75f, .74f, .66f));
	}
	return Id;
}

int32 AZvAWorld::AddControlTower(const FVector2D& At)
{
	// A narrow shaft with a wider cab on top, all windows.
	const int32 Id = AddShape(At, 0, FIntVector(4, 4, 9), FLinearColor(.47f, .46f, .43f), EZvAMat::Concrete, [](int32 x, int32 y, int32 z)
	{
		const bool bShaft = x > 0 && x < 3 && y > 0 && y < 3;
		return z < 1 || bShaft || z == 8;
	}, .4f);
	FBuilding& B = Buildings[Id];
	for (FBlock& K : B.Blocks)
		if (K.Cell.Z == 8)
			for (int32 f = 0; f < 4; ++f)
				if (K.Faces & (1 << f))
				{
					const FVector Out = f == 0 ? FVector(1, 0, 0) : f == 1 ? FVector(-1, 0, 0) : f == 2 ? FVector(0, 1, 0) : FVector(0, -1, 0);
					K.Trim.Add(AddInst(TrimIsm, FTransform(FQuat::Identity, K.P + Out * 2.02 * M + FVector(0, 0, 25), (f < 2 ? FVector(12, 396, 190) : FVector(396, 12, 190)) / 100), FLinearColor(.06f, .13f, .16f), .2f));
				}
	if (const int32* I = B.Map.Find(FIntVector(1, 1, 8)))
	{
		B.Blocks[*I].Trim.Add(AddInst(TrimIsm, FTransform(FQuat::Identity, B.Blocks[*I].P + FVector(0, 0, 5.2 * M), FVector(.2, .2, 7)), FLinearColor(.6f, .08f, .05f), .2f));
		B.Blocks[*I].Trim.Add(AddInst(TrimIsm, FTransform(FQuat::Identity, B.Blocks[*I].P + FVector(150, 150, 2.9 * M), FVector(3.2, .5, 1.1)), FLinearColor(.55f, .55f, .52f), .2f));
	}
	return Id;
}

void AZvAWorld::AddRadioMast(const FVector2D& At, double High)
{
	// Lattice: four legs that lean in, and a brace across each face of every stage.
	const double Z = HeightAt(At.X, At.Y) - 40, Stage = 5 * M;
	const int32 N = FMath::RoundToInt32(High / Stage);
	auto Half = [&](int32 n) { return FMath::Lerp(3.2 * M, .5 * M, (double)n / N); };
	auto Beam = [&](const FVector& A, const FVector& B, double W, const FLinearColor& C) { Fixed((A + B) / 2, FVector((B - A).Size(), W, W), (B - A).Rotation(), C); };
	for (int32 n = 0; n < N; ++n)
	{
		const FLinearColor C = n & 1 ? FLinearColor(.60f, .58f, .54f) : FLinearColor(.50f, .07f, .045f);
		const double A = Half(n), B = Half(n + 1), ZA = Z + n * Stage, ZB = ZA + Stage;
		for (int32 k = 0; k < 4; ++k)
		{
			auto Corner = [&](int32 c, double R, double H) { c &= 3; return FVector(At.X + (c == 0 || c == 3 ? R : -R), At.Y + (c < 2 ? R : -R), H); };
			Beam(Corner(k, A, ZA), Corner(k, B, ZB), 24, C);
			Beam(Corner(k, A, ZA), Corner(k + 1, B, ZB), 12, C * .9f);
			Beam(Corner(k, B, ZB), Corner(k + 1, B, ZB), 12, C * .9f);
		}
	}
	Obstruct(FVector(At, Z + 100), FVector(7 * M, 7 * M, 200), FQuat::Identity, 1);
}

/** A broad river between two walls of mountains: a small airport, a mall and a stadium on the flat side, one bridge over. */
void AZvAWorld::BuildValley()
{
	Fields[0].P = FVector(120 * M, 0, 0);
	auto Road = [&](double X0, double Y0, double X1, double Y1, double W)
	{
		const FVector2D A = FVector2D(X0, Y0) * M, B = FVector2D(X1, Y1) * M, D = (B - A).GetSafeNormal();
		Terrain->Pave(A, B, W * M, 5.5 * M, Asphalt);
		for (double s = 5 * M; s < (B - A).Size(); s += 10 * M) Terrain->PaintMark(FVector(A + D * s, 17), FVector(400, 34, 8), FVector(D, 0).Rotation().Yaw, Lines);
	};
	Bridges[1] = AddGreatBridge(-64 * M, 64 * M, 0);
	Road(64, 0, 176, 0, 11);
	Road(-64, 0, -106, 0, 11);
	Road(98, -330, 98, 330, 11);
	Road(-106, -330, -106, 330, 9);

	// Airport
	Terrain->Pave(FVector2D(262, -300) * M, FVector2D(262, 300) * M, 32 * M, 8 * M, Asphalt * .9f);
	Terrain->Pave(FVector2D(216, -90) * M, FVector2D(216, 90) * M, 60 * M, 10 * M, Conc);
	for (int32 d = -14; d <= 14; ++d) Terrain->PaintMark(FVector(262 * M, d * 20 * M, 17), FVector(1100, 70, 8), 90, Lines * 1.2f);
	for (int32 e = -1; e <= 1; e += 2) for (int32 k = -4; k <= 4; ++k) if (k) Terrain->PaintMark(FVector((262 + k * 3) * M, e * 290 * M, 17), FVector(1600, 130, 8), 90, Lines * 1.2f);
	Terminal = AddShape(FVector2D(182, 0) * M, 0, FIntVector(4, 22, 3), FLinearColor(.46f, .47f, .47f), EZvAMat::Concrete, [](int32 x, int32 y, int32 z) { return z < 2 || (y > 7 && y < 14 && x < 3); }, .95f);
	Tower = AddControlTower(FVector2D(182, -66) * M);
	for (int32 k = 0; k < 2; ++k) AddShape(FVector2D(206, 92 + k * 34) * M, 0, FIntVector(7, 6, 3), FLinearColor(.34f, .37f, .36f), EZvAMat::Plywood, [](int32 x, int32 y, int32 z) { return z < 2 || (y > 0 && y < 5); }, 0);

	// Mall: two floors of shops round a lower arcade
	Mall = AddShape(FVector2D(146, 168) * M, 0, FIntVector(13, 17, 2), FLinearColor(.50f, .43f, .33f), EZvAMat::Concrete, [](int32 x, int32 y, int32 z)
	{
		if ((x < 2 && FMath::Abs(y - 8) < 2) || (y < 2 && FMath::Abs(x - 6) < 2)) return false; // ways in
		return z < 1 || (FMath::Abs(x - 6) > 1 && FMath::Abs(y - 8) > 1);
	}, .45f);
	Terrain->Pave(FVector2D(146, 210) * M, FVector2D(146, 262) * M, 54 * M, 9 * M, Asphalt);
	Stadium = AddStadium(FVector2D(160, -176) * M, 90);

	// Houses along the far bank and by the road
	const FLinearColor Walls[] = {{.33f, .125f, .075f}, {.42f, .40f, .33f}, {.21f, .28f, .31f}, {.36f, .32f, .19f}};
	for (int32 n = 0; n < 9; ++n)
	{
		const double Y = -250 + n * 62.;
		if (FMath::Abs(Y) < 24) continue;
		AddBuilding(FVector2D(-127, Y) * M, Rng.FRandRange(-4.f, 4.f), FIntVector(Rng.RandRange(3, 4), Rng.RandRange(3, 5), Rng.RandRange(1, 2)), Walls[n % 4], .15f, n & 1 ? EZvAMat::Plywood : EZvAMat::Brick);
	}
	AddRadioMast(FVector2D(-150, 40) * M, 45 * M);
	AddWaterTower(FVector2D(128, -60) * M);
	AddRadioMast(FVector2D(312, -40) * M, 30 * M);

	auto Leave = [&](EZvARide T, double X, double Y, double Yaw, const FLinearColor& C) { Parked.Add({T, FVector2D(X, Y) * M, Yaw, C}); };
	for (int32 k = 0; k < 3; ++k) Leave(EZvARide::Airliner, 218, -44 + k * 44., 180, ZvAKit(EZvARide::Airliner).Paint);
	Leave(EZvARide::Semi, 104, 62, 90, FLinearColor(.35f, .06f, .04f));
	Leave(EZvARide::Semi, 103, -58, 84, FLinearColor(.08f, .16f, .28f));
	Leave(EZvARide::Semi, -30, 3, 4, FLinearColor(.45f, .40f, .28f));
	Leave(EZvARide::Bus, 130, -4, 176, ZvAKit(EZvARide::Bus).Paint);
	const FLinearColor Cars[] = {{.30f, .085f, .06f}, {.10f, .15f, .22f}, {.31f, .30f, .28f}, {.21f, .13f, .075f}};
	for (int32 r = 0; r < 3; ++r) for (int32 n = 0; n < 9; ++n) if (Rng.FRand() < .62f) Leave(Rng.FRand() < .7f ? EZvARide::Car : EZvARide::Pickup, 125 + n * 5.2, 220 + r * 15., 90 + Rng.FRandRange(-4.f, 4.f), Cars[Rng.RandRange(0, 3)]);

	// Woods: thin on the flat, thick up the sides
	for (int32 n = 0; n < 2300; ++n)
	{
		const FVector2D P(Rng.FRandRange(-600.f, 600.f) * M, Rng.FRandRange(-620.f, 620.f) * M);
		const double High = HeightAt(P.X, P.Y);
		if (IsBlocked(FVector(P, 0)) || (P.X > 76 * M && P.X < 330 * M && (FMath::Abs(P.Y) < 320 * M) && Rng.FRand() < .9f)) continue;
		const float Pick = Rng.FRand();
		Terrain->Plant(High > 85 * M ? 2 : Pick < .1f ? 0 : Pick < .72f ? 1 : Pick < .8f ? 2 : 3, P, Rng.FRandRange(.8f, 1.9f));
	}
}

TArray<FVector2D> AZvAWorld::PassRoad() const
{
	TArray<FVector2D> R;
	for (double Y = PassEnd; Y >= -PassEnd; Y -= 15 * M) R.Add(FVector2D(AZvATerrain::PassX(Y), Y));
	return R;
}

/** A dirt road over a gap in jungle mountains, with a radio relay at the top. */
void AZvAWorld::BuildPass()
{
	auto At = [](double Side, double Y) { return FVector2D(AZvATerrain::PassX(Y * M) + Side * M, Y * M); };
	Relay = AddBuilding(At(-21, 0), 0, FIntVector(3, 3, 2), FLinearColor(.36f, .35f, .30f), 0, EZvAMat::Concrete);
	AddRadioMast(At(-31, -3), 32 * M);
	for (int32 k = 0; k < 2; ++k) AddBuilding(At(-24, k ? 22 : -24), k ? 8 : -6, FIntVector(2, 2, 1), FLinearColor(.27f, .20f, .11f), 0, EZvAMat::Plywood);
	Fields[0].P = FVector(At(0, 0), 0);
	// Wheel ruts
	const TArray<FVector2D> R = PassRoad();
	for (int32 i = 0; i + 1 < R.Num(); ++i)
	{
		const FVector2D D = (R[i + 1] - R[i]).GetSafeNormal(), S(-D.Y, D.X);
		for (int32 k = 0; k < 4; ++k) for (int32 s = -1; s <= 1; s += 2)
			Terrain->PaintMark(FVector(FMath::Lerp(R[i], R[i + 1], (k + .5) / 4) + S * s * 95, 1), FVector(390, 42, 8), FVector(D, 0).Rotation().Yaw, FLinearColor(.12f, .062f, .038f) * Rng.FRandRange(.85f, 1.15f));
	}
	// What was left on the Trail, off to the side
	auto Leave = [&](EZvARide T, double Side, double Y, double Yaw) { Parked.Add({T, At(Side, Y), Yaw, FLinearColor(.12f, .13f, .085f)}); };
	Leave(EZvARide::ArmyTruck, 9, -150, 62);
	Leave(EZvARide::Fuel, -10, 128, 110);
	Leave(EZvARide::ArmyTruck, -11, 214, 78);
	Leave(EZvARide::ArmyTruck, 10, -236, 100);
	for (int32 n = 0; n < 5600; ++n)
	{
		const double Y = Rng.FRandRange(-620.f, 620.f), Side = Rng.FRandRange(-330.f, 330.f);
		const FVector2D P = At(Side, Y);
		const double D = FMath::Abs(Side);
		// Open by the road so that it can be seen from above, thick up the walls.
		if (D < 11 || (D < 34 && Rng.FRand() < .8f) || (D < 30 && FMath::Abs(Y) < 34) || IsBlocked(FVector(P, 0))) continue;
		const float Pick = Rng.FRand();
		Terrain->Plant(D < 34 ? (Pick < .25f ? 0 : 3) : Pick < .16f ? 0 : Pick < .76f ? 1 : Pick < .82f ? 2 : 3, P, Rng.FRandRange(.8f, 1.7f));
	}
}

void AZvAWorld::Gable(int32 Id, const FLinearColor& Col, float Gaps)
{
	FBuilding& B = Buildings[Id];
	FIntVector Top(0, 0, 0);
	for (const FBlock& K : B.Blocks) Top = FIntVector(FMath::Max(Top.X, K.Cell.X), FMath::Max(Top.Y, K.Cell.Y), FMath::Max(Top.Z, K.Cell.Z));
	const bool bLong = Top.X >= Top.Y; // the ridge runs along X
	const double Lean = FMath::DegreesToRadians(29), C = FMath::Cos(Lean), Si = FMath::Sin(Lean);
	for (FBlock& K : B.Blocks)
	{
		if (!K.bRoof || (Gaps > 0 && Rng.FRand() < Gaps)) continue;
		const double Side = (bLong ? K.Cell.Y : K.Cell.X) ? -1 : 1; // which way is up
		const FQuat Q = bLong ? FRotationMatrix::MakeFromXY(FVector::XAxisVector, FVector(0, Side * C, Si)).ToQuat() : FRotationMatrix::MakeFromXY(FVector(Side * C, 0, Si), FVector::YAxisVector).ToQuat();
		const FVector Out = (bLong ? FVector(0, -Side, 0) : FVector(-Side, 0, 0)) * 28 + FVector(0, 0, K.Size.Z / 2 + 108);
		K.Trim.Add(AddInst(TrimIsm, FTransform(B.Rot * Q, K.P + B.Rot.RotateVector(Out), bLong ? FVector(4.5, 5.1, .22) : FVector(5.1, 4.5, .22)), (Terrain->HasIce() ? FLinearColor(.58f, .62f, .69f) : Col) * Rng.FRandRange(.88f, 1.1f), .17f));
	}
}

/** Flat rice country by a brown river: a three-sided earth fort, and a hamlet at the other end of a causeway. */
void AZvAWorld::BuildDelta()
{
	const FLinearColor Thatch(.33f, .25f, .13f), Tin(.24f, .245f, .24f), Mat(.30f, .23f, .14f), Olive(.17f, .18f, .11f);
	auto At = [](double X, double Y) { return FVector2D(X, Y) * M; };
	Fields[0].P = FVector::ZeroVector;
	Bunker = AddBuilding(At(10, 0), 0, FIntVector(3, 3, 1), FLinearColor(.30f, .29f, .25f), 0, EZvAMat::Concrete);
	for (int32 s = -1; s <= 1; s += 2)
	{
		const int32 Hut = AddBuilding(At(-15, s * 25), 90, FIntVector(5, 2, 1), Olive * 1.5f, 0, EZvAMat::Plywood);
		Gable(Hut, Tin);
	}
	AddBuilding(At(33, 0), 0, FIntVector(1, 1, 3), FLinearColor(.25f, .18f, .10f), 0, EZvAMat::Plywood);
	AddRadioMast(At(17, -17), 25 * M);
	// The hamlet: thatched houses on both sides of the road, and a small pagoda
	const double Home[][3] = {{-168, 17, 4}, {-170, -18, -6}, {-188, 20, 92}, {-191, -19, 84}, {-210, 16, -3}, {-214, -17, 5}, {-182, 39, 15}, {-205, 38, 80}, {-176, -40, -12}, {-228, 22, 96}};
	for (const double (&H)[3] : Home) Gable(AddBuilding(At(H[0], H[1]), H[2], FIntVector(2, 2, 1), Mat * Rng.FRandRange(.8f, 1.15f), 0, EZvAMat::Plywood), Thatch);
	Gable(AddBuilding(At(-203, -41), 0, FIntVector(3, 2, 1), FLinearColor(.50f, .42f, .24f), 0, EZvAMat::Brick), FLinearColor(.34f, .07f, .04f));
	// Ruts on the causeway
	for (double X = -226; X < 20; X += 4) for (int32 s = -1; s <= 1; s += 2) Terrain->PaintMark(FVector(X * M, s * 95, 1), FVector(390, 42, 8), 0, FLinearColor(.10f, .07f, .045f) * Rng.FRandRange(.85f, 1.15f));
	// Sampans pulled up on the river and the canal
	const double Boat[][3] = {{157, 30, 80}, {159, 38, 97}, {149, -52, 70}, {-247, 12, 88}, {-249, -22, 95}, {-246, 52, 84}};
	for (const double (&B)[3] : Boat)
	{
		const FRotator R(0, B[2], 0);
		const FVector C(B[0] * M, B[1] * M, Terrain->WaterAt(B[0] * M, B[1] * M));
		if (C.Z <= AZvATerrain::NoWater) continue;
		const FLinearColor Wood(.13f, .085f, .05f);
		Fixed(C + FVector(0, 0, 12), FVector(520, 120, 46), R, Wood);
		for (int32 s = -1; s <= 1; s += 2) Fixed(C + R.RotateVector(FVector(s * 330, 0, 32)), FVector(190, 84, 34), FRotator(s * 14, B[2], 0), Wood * .9f);
		Fixed(C + R.RotateVector(FVector(-50, 0, 112)), FVector(210, 130, 22), R, Thatch * .9f);
	}
	Parked.Add({EZvARide::ArmyTruck, At(-4, 16), 95, FLinearColor(.12f, .13f, .085f)});
	Parked.Add({EZvARide::ArmyTruck, At(-96, 3.2), 172, FLinearColor(.09f, .08f, .065f)});
	for (int32 n = 0; n < 7200; ++n)
	{
		const FVector2D P(Rng.FRandRange(-610.f, 610.f) * M, Rng.FRandRange(-610.f, 610.f) * M);
		const double E = AZvATerrain::CampEdge(P.X, P.Y), River = Terrain->StreamDistance(P.X, P.Y);
		const bool bField = P.X > -330 * M && P.X < 128 * M && FMath::Abs(P.Y) < 330 * M, bHome = FVector2D::Distance(P, FVector2D(HamletAt())) < 56 * M;
		if (E < 44 * M || (P.X < 0 && P.X > -236 * M && FMath::Abs(P.Y) < 9 * M) || IsBlocked(FVector(P, 0))) continue;
		if (bField && !bHome && Rng.FRand() < .88f) continue;
		const float Pick = Rng.FRand();
		Terrain->Plant(bHome ? (Pick < .5f ? 0 : 3) : River < 34 * M ? (Pick < .25f ? 0 : 3) : bField ? (Pick < .55f ? 0 : 3) : Pick < .3f ? 0 : Pick < .8f ? 1 : 3, P, Rng.FRandRange(.8f, 1.6f));
	}
}

/** An airfield on a point of land by the sea, not quite finished: runway, apron, a terminal still going up, a workers' camp, and a school at the east end. */
void AZvAWorld::BuildIsland()
{
	auto At = [](double X, double Y) { return FVector2D(X, Y) * M; };
	const FLinearColor White_(.52f, .50f, .45f), Tin(.30f, .30f, .29f), Yellow(.46f, .30f, .035f), Rust(.24f, .11f, .06f);
	Fields[0].P = FVector::ZeroVector;
	Terrain->Pave(At(-272, 0), At(272, 0), 32 * M, 8 * M, Asphalt * .9f);
	Terrain->Pave(At(-20, -48), At(140, -48), 48 * M, 10 * M, Conc);
	Terrain->Pave(At(60, -24), At(60, -16), 24 * M, 8 * M, Conc);
	for (int32 d = -12; d <= 12; ++d) Terrain->PaintMark(FVector(d * 20 * M, 0, 17), FVector(1100, 70, 8), 0, Lines * 1.2f);
	for (int32 e = -1; e <= 1; e += 2) for (int32 k = -4; k <= 4; ++k) if (k) Terrain->PaintMark(FVector(e * 258 * M, k * 3 * M, 17), FVector(1600, 130, 8), 0, Lines * 1.2f);
	// Terminal: a concrete frame, its upper floor only begun
	Terminal = AddShape(At(74, -92), 0, FIntVector(20, 5, 3), FLinearColor(.43f, .42f, .39f), EZvAMat::Concrete, [](int32 x, int32 y, int32 z) { return z == 0 || (z == 1 && x < 14) || (z == 2 && x < 5); }, .5f);
	Tower = AddControlTower(At(6, -86));
	for (int32 r = 0; r < 2; ++r) for (int32 n = 0; n < 4; ++n) Gable(AddBuilding(At(-208 + n * 32, -74 - r * 22), 0, FIntVector(6, 2, 1), White_ * Rng.FRandRange(.8f, 1.05f), 0, EZvAMat::Plywood), Tin);
	// The school
	const FVector2D C(CampusAt());
	AddBuilding(C + At(0, -24), 0, FIntVector(7, 3, 2), White_, 0, EZvAMat::Concrete);
	Gable(AddBuilding(C + At(31, -2), 90, FIntVector(5, 2, 1), FLinearColor(.50f, .36f, .25f), 0, EZvAMat::Brick), FLinearColor(.36f, .10f, .06f));
	Gable(AddBuilding(C + At(-27, -20), 90, FIntVector(4, 2, 1), FLinearColor(.28f, .42f, .42f), 0, EZvAMat::Plywood), Tin);
	AddRadioMast(At(-60, -96), 30 * M);
	auto Leave = [&](EZvARide T, double X, double Y, double Yaw, const FLinearColor& Col) { Parked.Add({T, FVector2D(X, Y) * M, Yaw, Col}); };
	for (int32 n = 0; n < 4; ++n) Leave(n & 1 ? EZvARide::ArmyTruck : EZvARide::BoxTruck, -70 + n * 7, -52, 88 + n * 3, n & 1 ? Yellow : White_);
	Leave(EZvARide::Semi, -96, -46, 12, Yellow);
	Leave(EZvARide::Fuel, 132, -62, 90, Rust);
	Leave(EZvARide::Bus, C.X / M + 8, C.Y / M + 7, 4, FLinearColor(.50f, .46f, .36f));
	Leave(EZvARide::Pickup, C.X / M - 12, C.Y / M + 6, 30, FLinearColor(.12f, .24f, .30f));
	for (int32 n = 0; n < 5200; ++n)
	{
		const FVector2D P(Rng.FRandRange(-610.f, 610.f) * M, Rng.FRandRange(-610.f, 610.f) * M);
		const double In = AZvATerrain::Inland(P.X, P.Y);
		if (In < 20 * M || IsBlocked(FVector(P, 0)) || (FMath::Abs(P.X) < 292 * M && P.Y > -66 * M && P.Y < 34 * M)) continue;
		const bool bFlat = P.Y > -130 * M && P.X < 300 * M;
		if (bFlat && Rng.FRand() < .72f) continue;
		const float Pick = Rng.FRand();
		Terrain->Plant(In < 52 * M ? (Pick < .6f ? 0 : 3) : bFlat ? (Pick < .2f ? 0 : 3) : Pick < .12f ? 0 : Pick < .5f ? 1 : 3, P, Rng.FRandRange(.7f, 1.4f));
	}
}

/** A small town on a highway, in red earth and rubber trees. The dead have the north half, the last defenders the south, and supplies fall on a field at the bottom. */
void AZvAWorld::BuildAnLoc()
{
	auto At = [](double X, double Y) { return FVector2D(X, Y) * M; };
	const FLinearColor Tin(.27f, .255f, .24f), Tile(.33f, .12f, .07f);
	const FLinearColor Walls[] = {{.50f, .42f, .24f}, {.46f, .44f, .38f}, {.36f, .40f, .36f}, {.42f, .26f, .17f}};
	Fields[0].P = FVector::ZeroVector;
	// Highway 13, two side avenues and the cross streets
	Terrain->Pave(At(0, -330), At(0, 330), 10 * M, 5 * M, Asphalt);
	for (int32 d = -32; d <= 32; ++d) Terrain->PaintMark(FVector(0, d * 10 * M, 17), FVector(34, 380, 8), 0, Lines * .8f);
	for (int32 s = -1; s <= 1; s += 2) Terrain->Pave(At(s * 60, -150), At(s * 60, 100), 7 * M, 3.5 * M, Asphalt * 1.1f);
	for (int32 k = -3; k <= 2; ++k) for (int32 s = -1; s <= 1; s += 2) Terrain->Pave(At(s * 5, k * 50), At(s * 124, k * 50), 7 * M, 3.5 * M, Asphalt * 1.1f);
	for (int32 i = -2; i < 2; ++i)
		for (int32 j = -3; j < 2; ++j)
		{
			const FVector2D C = At(i * 60 + 30, j * 50 + 25);
			if (i == -2 && j == -2) { Hives[0] = AddBuilding(C, 0, FIntVector(8, 5, 2), FLinearColor(.47f, .43f, .33f), 0, EZvAMat::Concrete); continue; }
			if (i == 0 && j == -3) { Hives[1] = AddBuilding(C, 0, FIntVector(6, 4, 4), FLinearColor(.50f, .47f, .40f), 0, EZvAMat::Concrete); continue; }
			if (i == 1 && j == -2) { Hives[2] = AddBuilding(C, 0, FIntVector(6, 5, 3), FLinearColor(.44f, .36f, .33f), 0, EZvAMat::Concrete); continue; }
			if (i == 0 && j == 1)
			{
				Bunker = AddBuilding(C, 0, FIntVector(4, 3, 1), FLinearColor(.30f, .29f, .25f), 0, EZvAMat::Concrete);
				AddRadioMast(C + At(14, 12), 22 * M);
				continue;
			}
			// Shop-houses, four to a block. The north has been fought over for longer.
			const bool bNorth = j < 0;
			for (int32 q = 0; q < 4; ++q)
			{
				if (Rng.FRand() > .8f) continue;
				const FIntVector Dim(Rng.RandRange(4, 5), 3, Rng.FRand() < .45f ? 2 : 1);
				const int32 Id = AddBuilding(C + At((q & 1 ? 1 : -1) * 13, (q & 2 ? 1 : -1) * 9.5), 0, Dim, Walls[Rng.RandRange(0, 3)] * Rng.FRandRange(.8f, 1.05f), bNorth ? .3f : .1f, Rng.FRand() < .7f ? EZvAMat::Brick : EZvAMat::Concrete);
				if (Dim.Z == 1 && Rng.FRand() < (bNorth ? .35f : .8f)) Gable(Id, Rng.FRand() < .5f ? Tin : Tile);
			}
		}
	// Armour left where it stopped on the highway, and what the town drove
	const FLinearColor Olive(.10f, .115f, .06f);
	const double Left[][3] = {{2, -186, 84}, {-3, -138, 103}, {1.5, -62, 68}, {-60, -112, 92}};
	for (const double (&T)[3] : Left) Parked.Add({EZvARide::Tank, At(T[0], T[1]), T[2], Olive});
	Parked.Add({EZvARide::ArmyTruck, At(38, 102), 4, Olive * 1.3f});
	Parked.Add({EZvARide::Bus, At(-88, 2), 12, FLinearColor(.34f, .30f, .16f)});
	Parked.Add({EZvARide::ArmyTruck, At(4, 190), 86, Olive * 1.3f});
	Parked.Add({EZvARide::Car, At(63, 62), 88, FLinearColor(.40f, .40f, .36f)});
	// Shell holes
	for (int32 n = 0; n < 34; ++n) Terrain->PaintMark(FVector(Rng.FRandRange(-118.f, 118.f) * M, Rng.FRandRange(-170.f, 20.f) * M, 3), FVector(Rng.FRandRange(260.f, 560.f), Rng.FRandRange(260.f, 560.f), 6), Rng.FRandRange(0.f, 90.f), FLinearColor(.055f, .04f, .035f));
	// Rubber trees stand in rows
	auto Bare = [&](const FVector2D& P) { return FMath::Abs(P.X) < 9 * M || (FMath::Abs(P.X) < 128 * M && P.Y > -172 * M && P.Y < 112 * M) || FVector2D::Distance(P, FVector2D(DropAt())) < 52 * M; };
	for (int32 s = -1; s <= 1; s += 2)
		for (double X = 158; X < 330; X += 9)
			for (double Y = -230; Y < 250; Y += 9)
			{
				const FVector2D P = At(s * X, Y) + FVector2D(Rng.FRandRange(-60.f, 60.f), Rng.FRandRange(-60.f, 60.f));
				if (Rng.FRand() < .84f && !IsBlocked(FVector(P, 0))) Terrain->Plant(0, P, Rng.FRandRange(.9f, 1.15f));
			}
	for (int32 n = 0; n < 4600; ++n)
	{
		const FVector2D P(Rng.FRandRange(-610.f, 610.f) * M, Rng.FRandRange(-610.f, 610.f) * M);
		const bool bRows = FMath::Abs(P.X) > 150 * M && FMath::Abs(P.X) < 335 * M && P.Y > -235 * M && P.Y < 255 * M;
		if (bRows || Bare(P) || IsBlocked(FVector(P, 0))) continue;
		const float Pick = Rng.FRand();
		Terrain->Plant(Pick < .35f ? 0 : Pick < .55f ? 1 : 3, P, Rng.FRandRange(.8f, 1.5f));
	}
}

/** A steel bridge on the only road between a garrison and a city. High bank and cow pasture on the west side, forest on the east. */
void AZvAWorld::BuildPanama()
{
	auto At = [](double X, double Y) { return FVector2D(X, Y) * M; };
	const FLinearColor Walls[] = {{.50f, .46f, .36f}, {.30f, .40f, .42f}, {.48f, .32f, .26f}}, Tin(.27f, .22f, .19f);
	Fields[0].P = FVector(-58, 0, 0) * M;
	Bridges[1] = AddGreatBridge(-34 * M, 34 * M, 0);
	for (int32 s = -1; s <= 1; s += 2)
	{
		Terrain->Pave(At(s * 34, 0), At(s * 430, 0), 11 * M, 5.5 * M, Asphalt);
		for (int32 d = 4; d < 43; ++d) Terrain->PaintMark(FVector(s * d * 10 * M, 0, 17), FVector(400, 34, 8), 0, Lines);
	}
	// A farm behind the pasture, and a few houses and a store along the road
	const double Homes[][3] = {{-148, -24, 1}, {-176, -27, 1}, {-205, 24, 2}, {-150, 118, 1}, {92, 25, 1}, {128, -26, 1}, {163, 27, 2}, {214, -25, 1}};
	int32 n = 0;
	for (const double (&H)[3] : Homes)
	{
		const int32 Id = AddBuilding(At(H[0], H[1]), Rng.FRandRange(-5.f, 5.f), FIntVector(Rng.RandRange(3, 5), 3, (int32)H[2]), Walls[n % 3], .1f, n % 3 == 1 ? EZvAMat::Plywood : EZvAMat::Brick);
		if (H[2] < 2) Gable(Id, Tin);
		++n;
	}
	Parked.Add({EZvARide::Pickup, At(-136, 106), 30, FLinearColor(.33f, .07f, .05f)});
	Parked.Add({EZvARide::Car, At(-190, 14), 92, FLinearColor(.36f, .36f, .33f)});
	Parked.Add({EZvARide::Car, At(150, 17), 84, FLinearColor(.10f, .17f, .28f)});
	// Forest along the river and all over the east. The pasture is open.
	for (int32 k = 0; k < 7200; ++k)
	{
		const FVector2D P(Rng.FRandRange(-610.f, 610.f) * M, Rng.FRandRange(-610.f, 610.f) * M);
		const double River = Terrain->StreamDistance(P.X, P.Y);
		const bool bPasture = P.X < -40 * M && P.X > -260 * M && P.Y > 8 * M && P.Y < 190 * M, bBank = FVector2D::Distance(P, At(-66, -40)) < 36 * M;
		if (FMath::Abs(P.Y) < 17 * M || bBank || River < 27 * M || IsBlocked(FVector(P, 0)) || (bPasture && River > 44 * M && Rng.FRand() < .97f)) continue;
		if (FMath::Abs(P.Y) < 50 * M && Rng.FRand() < .55f) continue; // thinner by the road
		const float Pick = Rng.FRand();
		Terrain->Plant(Pick < .52f ? 0 : Pick < .7f ? 1 : 3, P, Rng.FRandRange(.8f, 1.6f));
	}
}

/** Lays out the real streets of the place, and its buildings on their real outlines. */
void AZvAWorld::BuildCity(const TArray<FLinearColor>& Walls, const TArray<FLinearColor>& Offices, const FLinearColor& Stone, const FLinearColor& Tile, float Ruin)
{
	const FZvACity& City = FZvACity::Now();
	for (const FCityRoad& R : City.Roads)
		for (int32 k = 1; k < R.P.Num(); ++k)
		{
			const FVector2D A = R.P[k - 1] * M, B = R.P[k] * M, Along = (B - A).GetSafeNormal();
			// A little over at each bend, so that the corners close.
			if (R.W < 5.6 && City.Big > 1) continue;
			Terrain->Pave(A - Along * (k > 1 ? R.W * .3 * M : 0), B + Along * (k + 1 < R.P.Num() ? R.W * .3 * M : 0), R.W * M, 5.5 * M, Asphalt);
			if (R.W >= 7) for (double s = 5 * M; s < (B - A).Size(); s += 10 * M) if (const FVector2D P = A + Along * s; Terrain->WaterAt(P.X, P.Y) <= AZvATerrain::NoWater) Terrain->PaintMark(FVector(P, 17), FVector(400, 20, 8), FVector(Along, 0).Rotation().Yaw, Lines);
		}
	for (const FCityBlock& K : City.Blocks)
	{
		TArray<int32> Tall;
		const bool bGutted = K.Skin < 2 && Rng.FRand() < .12f; // burned out, down to its first floors
		for (int32 n = 0; n < K.W * K.D; ++n) Tall.Add(bGutted ? Rng.RandRange(1, 2) : Rng.FRand() < Ruin * (K.Skin >= 2 ? .5f : 1.f) ? Rng.RandRange(1, K.H) : K.H);
		int32 Full = 0;
		for (const TCHAR* Bit = K.Bits; *Bit; ++Bit) Full += *Bit == '#';
		const FLinearColor Col = K.Skin >= 2 ? Stone * Rng.FRandRange(.85f, 1.05f) : K.Skin == 1 ? Offices[Rng.RandRange(0, Offices.Num() - 1)] * Rng.FRandRange(.85f, 1.1f) : Walls[Rng.RandRange(0, Walls.Num() - 1)] * Rng.FRandRange(.85f, 1.1f);
		const int32 Id = AddShape(FVector2D(K.X, K.Y) * M, K.Yaw, FIntVector(K.W, K.D, K.H + (K.Skin == 3)), Col, K.Skin ? EZvAMat::Concrete : EZvAMat::Brick, [&](int32 x, int32 y, int32 z)
		{
			if (K.Bits[x * K.D + y] != '#') return false;
			if (K.Skin == 3 && z == K.H) return (x == 0 || x == K.W - 1) && (y == 0 || y == K.D - 1) && x + y > 0; // turrets; one is down
			return z < Tall[x * K.D + y];
		}, K.Skin >= 2 ? .15f : .8f, 1e9, City.Big);
		if (K.Skin == 0 && !bGutted && Full == K.W * K.D && FMath::Min(K.W, K.D) == 2 && Rng.FRand() < .7f) Gable(Id, Tile);
	}
}

/** London after the fall: Tower Bridge, the Tower of London in flood water, a listing warship, and brick streets on both banks. */
void AZvAWorld::BuildLondon()
{
	auto At = [](double X, double Y) { return FVector2D(X, Y) * M; };
	const FLinearColor Walls[] = {{.30f, .155f, .095f}, {.36f, .27f, .17f}, {.25f, .12f, .085f}, {.33f, .315f, .285f}}, Tile(.12f, .10f, .10f), Keep(.47f, .45f, .385f), Navy(.25f, .28f, .31f);
	constexpr double Reach = 54;
	Fields[0].P = QuayAt();
	Bridges[1] = AddTowerBridge(Reach * M);
	BuildCity({Walls[0], Walls[1], Walls[2]}, {Walls[3]}, Keep, Tile, .2f);
	Terrain->Pave(At(40, -58), At(128, -58), 15 * M, 5 * M, Conc * .9f); // the quay
	for (double X : {62., 100.}) Fixed(FVector(X * M, -43 * M, 20), FVector(5 * M, 19 * M, 50), FRotator::ZeroRotator, FLinearColor(.20f, .145f, .095f));

	// A museum cruiser that has broken her moorings and lies over on her side
	{
		const FVector C(-205 * M, 16 * M, 100);
		const FRotator R(1.5, 7, 13);
		auto Put = [&](double X, double Y, double Z, const FVector& S, const FLinearColor& Col, double Yaw = 0) { Fixed(C + R.RotateVector(FVector(X, Y, Z) * M), S * M, (R.Quaternion() * FRotator(0, Yaw, 0).Quaternion()).Rotator(), Col); };
		Put(0, 0, 0, FVector(82, 13, 8), Navy);
		Put(41, 0, 0, FVector(9.2, 9.2, 7.9), Navy, 45);
		Put(-41, 0, 0, FVector(9.2, 9.2, 7.9), Navy * .95f, 45);
		Put(0, 0, 4.1, FVector(80, 11.5, .3), FLinearColor(.21f, .16f, .11f));
		Put(10, 0, 7, FVector(20, 9, 6), Navy * 1.25f);
		Put(14, 0, 11.5, FVector(9, 7, 4), Navy * 1.35f);
		Put(-12, 0, 6, FVector(16, 8, 4), Navy * 1.2f);
		for (double X : {2., -11.}) Put(X, 0, 12, FVector(4, 3, 9), Navy * 1.1f);
		for (double X : {8., -6.}) Put(X, 0, 17, FVector(.5, .5, 18), Navy * .8f);
		for (double X : {34., 25.5, -25.5, -34.}) { const double e = X > 0 ? 1 : -1; Put(X, 0, FMath::Abs(X) < 30 ? 7.4 : 5.6, FVector(5, 6, 2.6), Navy * 1.3f); for (double y : {-1.5, 0., 1.5}) Put(X + e * 5.5, y, FMath::Abs(X) < 30 ? 7.8 : 6, FVector(6.5, .35, .35), Navy * .7f); }
	}

	// What was left in the road. The buses coming through push it aside.
	const FLinearColor Red(.42f, .025f, .02f), Black(.035f, .035f, .04f);
	auto Leave = [&](EZvARide T, double X, double Y, double Yaw, const FLinearColor& C) { Parked.Add({T, At(X, Y), Yaw, C}); };
	Leave(EZvARide::Decker, 6, 150, 104, Red);
	Leave(EZvARide::Decker, -70, 176, 8, Red);
	Leave(EZvARide::Decker, -30, -232, 108, Red);
	Leave(EZvARide::Car, 3, 92, 75, Black);
	Leave(EZvARide::Car, 3.5, 126, 98, Black);
	Leave(EZvARide::Car, -2, 222, 60, FLinearColor(.28f, .28f, .27f));
	Leave(EZvARide::BoxTruck, 6, 246, 95, FLinearColor(.38f, .37f, .34f));
	Leave(EZvARide::Ambulance, 24, -80, 12, ZvAKit(EZvARide::Ambulance).Paint);
	Leave(EZvARide::Car, -4, -128, 75, Black);
	Leave(EZvARide::Car, 58, 131, 8, FLinearColor(.09f, .15f, .25f));
	Leave(EZvARide::Car, -120, 173, 5, Black);
	// Gardens gone wild, and weed along the water
	for (int32 n = 0; n < 2600; ++n)
	{
		const FVector2D P(Rng.FRandRange(-600.f, 600.f) * M, Rng.FRandRange(-600.f, 600.f) * M);
		const double River = Terrain->StreamDistance(P.X, P.Y), Far = P.Size();
		if (FMath::Abs(P.X) < 9 * M || River < 48 * M || IsBlocked(FVector(P, 0)) || (P.X > 0 && P.X < 190 * M && P.Y < 0 && P.Y > -82 * M) || Terrain->SurfaceAt(FVector(P, 0)) == EZvASurf::Cement || Terrain->WaterAt(P.X, P.Y) > AZvATerrain::NoWater || (Far < 300 * M && Rng.FRand() < .35f)) continue;
		const float Pick = Rng.FRand();
		Terrain->Plant(Pick < .34f ? 0 : Pick < .42f ? 1 : 3, P, Rng.FRandRange(.7f, 1.35f));
	}
	for (const FCityRoad& R : FZvACity::Now().Roads) for (int32 k = 1; k < R.P.Num(); ++k) if (R.W >= 8.5 && FVector2D::Distance(R.P[k - 1], R.P[k]) > 30) Lamps(R.P[k - 1] * M, R.P[k] * M, R.W * .5 * M);
}

/** Moscow in winter: the Kremlin on its hill, St Basil's and Red Square, and a frozen river with a fallen bridge in it. */
void AZvAWorld::BuildMoscow()
{
	auto At = [](double X, double Y) { return FVector2D(X, Y) * M; };
	const FLinearColor Brick(.33f, .085f, .06f), White(.55f, .55f, .52f), Gold(.62f, .40f, .07f), Copper(.10f, .25f, .17f), Slush(.20f, .21f, .225f);
	const FLinearColor Walls[] = {{.50f, .39f, .20f}, {.47f, .44f, .36f}, {.30f, .38f, .31f}, {.45f, .27f, .19f}, {.34f, .34f, .33f}};
	Fields[0].P = SquareAt();
	auto Road = [&](double X0, double Y0, double X1, double Y1, double W) { Terrain->Pave(At(X0, Y0), At(X1, Y1), W * M, 5.5 * M, Slush); };
	struct FLane { double X0, Y0, X1, Y1, W; };
	const FLane Lanes[] = {{-240, -62, 240, -62, 10}, {-240, 92, 240, 92, 10}, {110, 92, 110, 430, 11}, {28, 92, 28, 430, 11}, {-240, 172, 240, 172, 9}, {-240, 254, 240, 254, 9}, {60, -245, 60, -430, 11}, {6, -62, 6, -126, 9}, {54, -62, 54, -126, 9}, {110, -62, 110, -400, 9}};
	for (const FLane& L : Lanes) Road(L.X0, L.Y0, L.X1, L.Y1, L.W);
	Terrain->Pave(At(28, -126), At(28, -245), 72 * M, 5.5 * M, Slush * .95f); // Red Square

	// A dome like an onion, in rings of crossed slabs, on top of one room. It comes down with the room.
	auto Spire = [&](int32 Id, int32 X, int32 Y, double R, const FLinearColor& A, const FLinearColor& B, double Drum, bool bOnion = true)
	{
		FBuilding& H = Buildings[Id];
		FBlock* K = nullptr;
		for (FBlock& T : H.Blocks) if (T.Cell.X == X && T.Cell.Y == Y && (!K || T.Cell.Z > K->Cell.Z)) K = &T;
		if (!K) return;
		double Z = K->Size.Z / 2;
		auto Ring = [&](double W, double Tall, const FLinearColor& C)
		{
			for (int32 k = 0; k < 2; ++k) K->Trim.Add(AddInst(TrimIsm, FTransform(H.Rot * FRotator(0, k * 45, 0).Quaternion(), K->P + FVector(0, 0, Z + Tall / 2), FVector(W, W, Tall) / 100), C, .16f));
			Z += Tall;
		};
		if (Drum > 0) Ring(R * 1.15, Drum, White);
		if (bOnion) { int32 n = 0; for (const double W : {1.45, 1.8, 1.85, 1.6, 1.15, .6, .25}) Ring(R * W, R * (n < 5 ? .36 : .55), n & 1 ? B : A), ++n; }
		else { int32 n = 0; for (const double W : {1.7, 1.4, 1.1, .8, .5, .25}) Ring(R * W, R * .7, n & 1 ? B : A), ++n; }
		K->Trim.Add(AddInst(TrimIsm, FTransform(H.Rot, K->P + FVector(0, 0, Z + 60), FVector(.14, .14, 1.6)), Gold, .16f));
		K->Trim.Add(AddInst(TrimIsm, FTransform(H.Rot, K->P + FVector(0, 0, Z + 100), FVector(.14, .9, .14)), Gold, .16f));
	};

	// St Basil's: a tall tent roof in the middle and eight towers round it, no two alike
	static const int32 Tall[5][5] = {{3, 1, 4, 1, 3}, {1, 2, 2, 2, 1}, {4, 2, 6, 2, 4}, {1, 2, 2, 2, 1}, {3, 1, 4, 1, 3}};
	Basil = AddShape(At(30, -112), 0, FIntVector(5, 5, 6), Brick * 1.15f, EZvAMat::Brick, [](int32 x, int32 y, int32 z) { return z < Tall[x][y]; }, .35f);
	Spire(Basil, 2, 2, 210, Brick * 1.3f, White, 0, false);
	const FLinearColor Domes[][2] = {{{.05f, .24f, .10f}, {.60f, .46f, .10f}}, {{.06f, .14f, .42f}, White}, {{.48f, .07f, .05f}, {.08f, .28f, .14f}}, {{.60f, .44f, .08f}, {.06f, .20f, .32f}}, {{.10f, .34f, .36f}, {.52f, .12f, .06f}}, {White, {.50f, .08f, .06f}}, {{.07f, .28f, .12f}, {.50f, .09f, .06f}}, {{.10f, .18f, .46f}, {.60f, .46f, .10f}}};
	int32 d = 0;
	for (int32 x = 0; x < 5; x += 2) for (int32 y = 0; y < 5; y += 2) if (x != 2 || y != 2) { Spire(Basil, x, y, (x == 2 || y == 2) ? 165 : 135, Domes[d][0], Domes[d][1], 90); ++d; }

	// The Kremlin wall in lengths, a tower at each join, and a breach on the river side
	auto Turret = [&](double X, double Y, int32 H)
	{
		const int32 Id = AddShape(At(X, Y), 0, FIntVector(3, 3, H), Brick, EZvAMat::Brick, [H](int32 x, int32 y, int32 z) { return z < H - 2 || (x == 1 && y == 1); }, .2f);
		Spire(Id, 1, 1, 185, Copper, Copper * .8f, 0, false);
	};
	auto Wall = [&](double X, double Y, bool bEast, int32 N, int32 Gap) { AddShape(At(X, Y), 0, bEast ? FIntVector(1, N, 2) : FIntVector(N, 1, 2), Brick * .95f, EZvAMat::Brick, [=](int32 x, int32 y, int32 z) { const int32 n = bEast ? y : x; return Gap < 0 || n < Gap || n > Gap + 2 || (z == 0 && n == Gap); }, 0); };
	for (int32 k = 0; k < 4; ++k) Turret(-216 + k * 66, -104, k == 0 || k == 3 ? 5 : 4);
	for (int32 k = 0; k < 3; ++k) Wall(-183 + k * 66, -104, false, 13, k == 1 ? 5 : -1);
	Turret(-18, -180, 9); // the clock tower
	Turret(-18, -262, 5);
	Turret(-216, -262, 5);
	Wall(-18, -142, true, 15, -1);
	Wall(-18, -221, true, 16, -1);
	Wall(-216, -183, true, 34, 20);
	for (int32 k = 0; k < 3; ++k) Wall(-183 + k * 66, -262, false, 13, -1);
	// Inside it: a bell tower, a white cathedral with five gold domes, and two palaces
	const int32 Bell = AddShape(At(-78, -168), 0, FIntVector(3, 3, 9), White, EZvAMat::Concrete, [](int32 x, int32 y, int32 z) { return z < 5 || (z < 7 && (x == 1 || y == 1)) || (x == 1 && y == 1); }, .4f);
	Spire(Bell, 1, 1, 210, Gold, Gold * .9f, 120);
	const int32 White_ = AddBuilding(At(-112, -150), 0, FIntVector(5, 5, 4), White, 0, EZvAMat::Concrete);
	for (int32 x = 0; x < 5; x += 4) for (int32 y = 0; y < 5; y += 4) Spire(White_, x, y, 135, Gold, Gold * .9f, 150);
	Spire(White_, 2, 2, 200, Gold, Gold * .9f, 220);
	AddBuilding(At(-166, -142), 0, FIntVector(13, 5, 3), FLinearColor(.55f, .40f, .15f), .06f, EZvAMat::Brick);
	AddBuilding(At(-70, -222), 0, FIntVector(12, 6, 3), FLinearColor(.55f, .42f, .18f), .1f, EZvAMat::Brick);
	AddBuilding(At(-160, -220), 90, FIntVector(11, 5, 4), White * .9f, .12f, EZvAMat::Concrete);

	// Round the square: the long arcade of shops, and the red museum at the north end
	AddBuilding(At(86, -182), 0, FIntVector(5, 19, 3), FLinearColor(.47f, .41f, .31f), .08f, EZvAMat::Brick);
	const int32 Mus = AddShape(At(20, -266), 0, FIntVector(10, 5, 6), Brick * 1.05f, EZvAMat::Brick, [](int32 x, int32 y, int32 z) { return z < 3 || (z < 6 && y > 2 && (x == 1 || x == 8)); }, .7f);
	Spire(Mus, 1, 4, 150, White * .8f, Brick, 0, false);
	Spire(Mus, 8, 4, 150, White * .8f, Brick, 0, false);
	// One of the seven great towers of the 1950s
	const int32 Giant = AddShape(At(168, -232), 0, FIntVector(11, 7, 17), FLinearColor(.45f, .41f, .33f), EZvAMat::Concrete, [](int32 x, int32 y, int32 z)
	{
		const int32 Dx = FMath::Abs(x - 5), Dy = FMath::Abs(y - 3);
		return z < 4 || (z < 7 && Dx < 4 && Dy < 3) || (z < 12 && Dx < 3 && Dy < 2) || (z < 15 && Dx < 2 && Dy < 2) || (Dx == 0 && Dy == 0);
	}, .7f);
	Spire(Giant, 5, 3, 200, White * .8f, Gold, 0, false);

	// The bridge fell months ago. What is left of it is frozen in.
	{
		const double W = Terrain->WaterAt(110 * M, 26 * M);
		for (const double Y : {-4., 22., 48.}) Fixed(FVector(110 * M, Y * M, W - 1 * M), FVector(13 * M, 3 * M, 9 * M), FRotator::ZeroRotator, FLinearColor(.34f, .33f, .31f));
		for (const FVector4d& S : {FVector4d(-16, 1.2, -9, 4), FVector4d(9, .2, 14, -7), FVector4d(36, .8, -12, 6), FVector4d(62, 1.6, 8, 3)}) Fixed(FVector(110 * M, S.X * M, W + S.Y * M), FVector(12 * M, 21 * M, 90), FRotator(S.W, S.Z * .4, S.Z), Slush * 1.2f);
	}

	// Plastered town houses in rows, with an office block here and there
	const double Rows[] = {116, 148, 196, 230, 278, 312, -88, -124, -290, -326};
	for (const double Y : Rows)
		for (int32 k = -7; k <= 7; ++k)
		{
			const double X = k * 31 + (Y > 0 ? 69 - 62 : 0);
			if (Rng.FRand() > .88f || FMath::Abs(X - 110) < 20 || (Y > 0 && FMath::Abs(X - 28) < 20)) continue;
			if (Y < 0 && (Y > -200 ? X < 122 : (X > -232 && X < 74 && Y > -300) || FMath::Abs(X - 60) < 20)) continue;
			const bool bOffice = Rng.FRand() < .2f;
			const FIntVector D(bOffice ? 5 : Rng.RandRange(5, 6), bOffice ? 4 : 2, bOffice ? Rng.RandRange(5, 8) : Rng.RandRange(2, 4));
			const int32 Id = AddBuilding(At(X, Y), 0, D, Walls[bOffice ? 4 : Rng.RandRange(0, 3)] * Rng.FRandRange(.85f, 1.08f), .2f, bOffice ? EZvAMat::Concrete : EZvAMat::Brick);
			if (!bOffice && Rng.FRand() < .7f) Gable(Id, Copper);
		}
	auto Leave = [&](EZvARide T, double X, double Y, double Yaw, const FLinearColor& C) { Parked.Add({T, At(X, Y), Yaw, C}); };
	const FLinearColor Black(.035f, .035f, .04f), Pale(.34f, .35f, .35f), Blue_(.06f, .12f, .26f);
	Leave(EZvARide::Car, 31, 118, 80, Black);
	Leave(EZvARide::Car, 24, 152, 97, Pale);
	Leave(EZvARide::Bus, 33, 206, 84, Blue_);
	Leave(EZvARide::Car, -44, 92, 8, FLinearColor(.30f, .05f, .04f));
	Leave(EZvARide::BoxTruck, 78, 94, 172, Pale);
	Leave(EZvARide::Car, 112, 128, 101, Black);
	Leave(EZvARide::Ambulance, -96, -62, 12, ZvAKit(EZvARide::Ambulance).Paint);
	Leave(EZvARide::Car, 96, -60, 176, Blue_);
	Leave(EZvARide::Car, -140, 90, 20, Black);
	Leave(EZvARide::Bus, -96, 174, 4, Pale);
	// Parks gone wild and the woods at the edge of the city
	for (int32 n = 0; n < 2400; ++n)
	{
		const FVector2D P(Rng.FRandRange(-600.f, 600.f) * M, Rng.FRandRange(-600.f, 600.f) * M);
		const double River = Terrain->StreamDistance(P.X, P.Y), Far = P.Size();
		const bool bSquare = P.X > -12 * M && P.X < 72 * M && P.Y < 0 && P.Y > -250 * M;
		if (River < 46 * M || bSquare || IsBlocked(FVector(P, 0)) || (Far < 300 * M && Rng.FRand() < .55f)) continue;
		const float Pick = Rng.FRand();
		Terrain->Plant(Pick < .6f ? 0 : Pick < .72f ? 1 : 3, P, Rng.FRandRange(.7f, 1.35f));
	}
	for (const FLane& L : Lanes) Lamps(At(L.X0, L.Y0), At(L.X1, L.Y1), L.W * .5 * M);
}

int32 AZvAWorld::AddHouse(const FVector2D& At, double Yaw, int32 Kind, bool bBurnt)
{
	const FLinearColor Sides[] = {{.47f, .46f, .42f}, {.24f, .31f, .36f}, {.43f, .38f, .22f}, {.28f, .33f, .25f}, {.40f, .24f, .18f}, {.38f, .36f, .40f}, {.50f, .43f, .33f}}, Shingles[] = {{.075f, .075f, .08f}, {.14f, .075f, .05f}, {.09f, .11f, .10f}, {.13f, .12f, .11f}};
	const bool bBrick = Rng.FRand() < .25f;
	FLinearColor Col = bBrick ? FLinearColor(.30f, .13f, .085f) * Rng.FRandRange(.85f, 1.2f) : Sides[Rng.RandRange(0, 6)] * Rng.FRandRange(.85f, 1.1f), Roof = Shingles[Rng.RandRange(0, 3)];
	if (bBurnt) { Col = FLinearColor(.05f, .045f, .042f); Roof = Col; }
	const EZvAMat Skin = bBrick ? EZvAMat::Brick : EZvAMat::Plywood;
	// Along the street, back from it, and storeys. The ridge runs along the street.
	static const FIntVector Dims[] = {{3, 2, 1}, {5, 2, 1}, {3, 2, 2}, {4, 2, 2}, {4, 3, 1}, {3, 3, 2}, {5, 2, 2}};
	const FIntVector D = Dims[Kind % 7];
	TArray<uint8> Lost; // rooms the fire took
	for (int32 n = 0; n < D.X * D.Y * D.Z; ++n) Lost.Add(bBurnt && Rng.FRand() < .42f);
	const int32 Id = AddShape(At, Yaw - 90, D, Col, Skin, [&](int32 x, int32 y, int32 z)
	{
		for (int32 k = 0; k <= z; ++k) if (Lost[(k * D.Y + y) * D.X + x]) return false;
		if (Kind % 7 == 4) return y < 2 || x == 0;     // an L
		if (Kind % 7 == 3) return z == 0 || x < 2;      // half of it with an upper floor
		if (Kind % 7 == 6) return z == 0 || (x > 0 && x < 4);
		return true;
	}, bBurnt ? .3f : .72f);
	FBuilding& B = Buildings[Id];
	if (!B.Blocks.Num()) return Id;
	if (D.Y == 2 && !bBurnt) Gable(Id, Roof, .09f);
	if (bBurnt) { Embers.Add(At); Terrain->Decal(FVector(At, HeightAt(At.X, At.Y)), 8.5 * M, FLinearColor(.035f, .03f, .027f), .2f); return Id; }
	// A porch on the front, and a chimney
	FBlock* Front = nullptr;
	FBlock* High = nullptr;
	for (FBlock& K : B.Blocks)
	{
		if (K.Cell == FIntVector(D.X / 2, D.Y - 1, 0)) Front = &K;
		if (K.Cell.X == 0 && K.Cell.Y == 0 && (!High || K.Cell.Z > High->Cell.Z)) High = &K;
	}
	auto Trim = [&](FBlock& K, const FVector& L, const FVector& S, const FLinearColor& C) { K.Trim.Add(AddInst(TrimIsm, FTransform(B.Rot, K.P + B.Rot.RotateVector(L), S / 100), C, .16f)); };
	if (Front && (Kind & 1) == 0)
	{
		Trim(*Front, {0, 330, 95}, {400, 270, 12}, Roof * 1.3f);
		for (int32 s = -1; s <= 1; s += 2) Trim(*Front, {s * 180., 440, -40}, {14, 14, 260}, FLinearColor(.5f, .49f, .46f));
		Trim(*Front, {0, 330, -160}, {400, 270, 22}, FLinearColor(.24f, .18f, .12f));
	}
	if (Front) Trim(*Front, {Kind & 1 ? -90. : 70., 206, -60}, {100, 10, 215}, FLinearColor(.19f, .07f, .05f) * Rng.FRandRange(.6f, 2.f));
	// Boards nailed over the windows, by people who meant to come back
	if (Rng.FRand() < .6f)
		for (FBlock& K : B.Blocks)
			if (K.Cell.Y == D.Y - 1 && K.Cell.Z == 0 && &K != Front && Rng.FRand() < .7f)
				for (int32 n = 0; n < 3; ++n) K.Trim.Add(AddInst(TrimIsm, FTransform(B.Rot * FRotator(Rng.FRandRange(-13.f, 13.f), 0, 0).Quaternion(), K.P + B.Rot.RotateVector(FVector(0, 208, -38 + n * 40)), FVector(1.9, .07, .24)), FLinearColor(.33f, .24f, .14f) * Rng.FRandRange(.7f, 1.2f), .16f));
	if (High && Kind % 3 != 2) Trim(*High, {-120, 40, 300}, {75, 75, 300}, FLinearColor(.27f, .12f, .08f));
	return Id;
}

/** Maple Falls, Iowa: three streets of houses, what people left in them, and the school bus that is still running. */
void AZvAWorld::BuildSuburb()
{
	auto At = [](double X, double Y) { return FVector2D(X, Y) * M; };
	const FLinearColor Tar(.095f, .097f, .102f);
	Fields[0].P = FVector::ZeroVector;
	constexpr double Row = 64;
	for (int32 k = -1; k <= 1; ++k)
	{
		const double W = k ? 210 : 350;
		Terrain->Pave(At(-W, k * Row), At(k == 1 ? 350 : W, k * Row), 10 * M, 5 * M, Tar);
		for (double X = -W + 6; X < W; X += 12) Terrain->PaintMark(FVector(X * M, k * Row * M, 17), FVector(330, 26, 8), 0, FLinearColor(.42f, .33f, .08f));
		Streets.Add({At(-W, k * Row), At(k == 1 ? 350 : W, k * Row), (k ? k * 8.2 : 8.2) * M});
	}
	for (const double X : {-192., -64., 64., 192.}) for (int32 k = -2; k < 2; ++k) Terrain->Pave(At(X, k * Row + (k > -2 ? 5 : 0)), At(X, (k + 1) * Row - (k < 1 ? 5 : 0)), 9 * M, 4.5 * M, Tar);
	Streets.Add({At(64, -58), At(64, 58), -7.6 * M});

	// The church on the corner, a diner, and a filling station with its roof on posts
	const int32 Church = AddShape(At(-96, -98), 0, FIntVector(3, 6, 4), FLinearColor(.50f, .49f, .46f), EZvAMat::Plywood, [](int32 x, int32 y, int32 z) { return z < 2 || (x == 1 && y == 5); }, .5f);
	for (FBlock& K : Buildings[Church].Blocks) if (K.Cell == FIntVector(1, 5, 3))
	{
		double Z = K.Size.Z / 2;
		for (const double W : {430., 330., 235., 145., 60.}) { K.Trim.Add(AddInst(TrimIsm, FTransform(FQuat::Identity, K.P + FVector(0, 0, Z + 65), FVector(W, W, 130) / 100), FLinearColor(.09f, .10f, .11f), .16f)); Z += 130; }
	}
	AddBuilding(At(213, 24), 90, FIntVector(5, 3, 1), FLinearColor(.45f, .44f, .42f), .1f, EZvAMat::Concrete);
	AddBuilding(At(213, -26), 90, FIntVector(4, 2, 1), FLinearColor(.42f, .10f, .07f), .1f, EZvAMat::Brick);

	const FLinearColor Cars[] = {{.30f, .085f, .06f}, {.10f, .15f, .22f}, {.31f, .30f, .28f}, {.21f, .13f, .075f}, {.09f, .17f, .12f}}, Burnt(.035f, .03f, .028f);
	auto Leave = [&](EZvARide T, const FVector2D& P, double Yaw, const FLinearColor& C) { if (IsBlocked(FVector(P, 0))) return; Parked.Add({T, P, Yaw, C}); Obstruct(FVector(P, HeightAt(P.X, P.Y) + 60), ZvAKit(T).HullH * 2, FRotator(0, Yaw, 0).Quaternion(), 1); };
	int32 n = 0;
	for (int32 k = -1; k <= 1; ++k)
		for (int32 s = -1; s <= 1; s += 2)
			for (int32 Seg = -1; Seg <= 1; ++Seg)
				for (int32 L = 0; L < 5; ++L, ++n)
				{
					const double X = Seg * 128 + (L - 2) * 22.5, Y = k * Row, Out = s > 0 ? -90 : 90; // Out faces the road
					if (k == -1 && s == -1 && Seg == -1 && L > 1 && L < 5) continue; // the church
					if (Rng.FRand() < .1f) { Piles.Add(At(X, Y + s * 19)); continue; } // an empty plot
					bool bStop = false;
					for (const double (&P)[2] : StopsAt) bStop |= FMath::Abs(P[0] - X) < 26 && FMath::Abs(P[1] - Y) < 20;
					const bool bFire = !bStop && Rng.FRand() < .2f;
					AddHouse(At(X + Rng.FRandRange(-1.5f, 1.5f), Y + s * (17.5 + Rng.FRandRange(0.f, 2.f))), Out + Rng.FRandRange(-2.f, 2.f), (n * 3 + Rng.RandRange(0, 2)) % 7, bFire);
					Lots.Add({At(X, Y + s * 8.9), Out, 11, Rng.FRand() < .5f});
					// A car on the drive, a shed at the back
					if (Rng.FRand() < .4f) { const EZvARide T = Rng.FRand() < .6f ? EZvARide::Car : EZvARide::Pickup; Leave(T, At(X + 9.6, Y + s * 13), Out + Rng.FRandRange(-9.f, 9.f), Rng.FRand() < .3f ? Burnt : Cars[Rng.RandRange(0, 4)]); }
					if (Rng.FRand() < .42f && (k == s || k == 0))
					{
						const int32 Shed = AddShape(At(X + Rng.FRandRange(-6.f, 6.f), Y + s * (k == 0 ? 29.5 : 31)), Out + Rng.FRandRange(-8.f, 8.f), FIntVector(1, 1, 1), FLinearColor(.25f, .17f, .10f) * Rng.FRandRange(.7f, 1.4f), EZvAMat::Plywood, [](int32, int32, int32) { return true; }, .1f);
						Buildings[Shed].Blocks[0].Strength *= .6f;
					}
				}
	// Left in the road, but never where the school bus has to get by
	for (const FVector4& V : {FVector4(-150, 64, 20, 0), FVector4(-98, 60, 100, 1), FVector4(-30, 66, -35, 2), FVector4(-96, -66, 15, 1), FVector4(-170, -61, 160, 0), FVector4(112, -64, 40, 2), FVector4(160, -67, 5, 0), FVector4(20, 2, 30, 1), FVector4(128, 3, 205, 0), FVector4(-20, -2, 8, 2), FVector4(168, -2, 85, 1), FVector4(-192, 30, 80, 0), FVector4(192, -96, 100, 1), FVector4(-64, 96, 75, 2)})
		Leave(V.W == 0 ? EZvARide::Car : V.W == 1 ? EZvARide::Pickup : EZvARide::BoxTruck, At(V.X, V.Y), V.Z, Rng.FRand() < .55f ? Burnt : Cars[Rng.RandRange(0, 4)]);
	Leave(EZvARide::Bus, At(-192, -34), 74, FLinearColor(.50f, .31f, .03f)); // another school bus, which got no further
	Leave(EZvARide::Semi, At(152, 2), 12, FLinearColor(.28f, .08f, .06f));
	for (const FVector2D& P : {At(-58, 74), At(74, -74), At(-182, 9), At(40, -74)}) Piles.Add(P);

	// Street trees and gardens, then windbreaks and scrub outside
	for (int32 i = 0; i < 400; ++i)
	{
		const FVector2D P = At(Rng.FRandRange(-205.f, 205.f), Rng.FRandRange(-125.f, 125.f));
		if (!IsBlocked(FVector(P, 0)) && Terrain->SurfaceAt(FVector(P, 0)) != EZvASurf::Cement) Terrain->Plant(Rng.FRand() < .62f ? 3 : Rng.RandRange(0, 1), P, Rng.FRandRange(.6f, 1.15f));
	}
	for (int32 i = 0; i < 1300; ++i)
	{
		const double A = Rng.FRandRange(0.f, 2 * UE_PI), Far = FMath::Sqrt(Rng.FRandRange(.06f, 1.f)) * 950;
		const FVector2D P = At(FMath::Cos(A) * Far, FMath::Sin(A) * Far);
		if ((FMath::Abs(P.X) < 225 * M && FMath::Abs(P.Y) < 145 * M) || (FMath::Abs(P.Y) < 12 * M && FMath::Abs(P.X) < 360 * M) || (FMath::Abs(P.Y - Row * M) < 12 * M && P.X > 0 && P.X < 360 * M)) continue;
		const bool bBelt = FMath::Abs(FMath::Fmod(FMath::Abs(P.X) + 30 * M, 170 * M) - 20 * M) < 9 * M;
		if (!bBelt && Rng.FRand() < .55f) continue;
		Terrain->Plant(Rng.FRand() < .5f ? 1 : Rng.FRand() < .5f ? 0 : 3, P, Rng.FRandRange(.8f, 1.6f));
	}
	for (const double X : {-128., 0., 128.}) for (int32 k = -1; k <= 1; ++k) Lamps(At(X - 56, k * Row), At(X + 56, k * Row), 5 * M);
	AddWaterTower(At(168, 104));
	for (const FParked& K : Parked) Obstruct(FVector(K.At, HeightAt(K.At.X, K.At.Y) + 60), ZvAKit(K.Type).HullH * 2, FRotator(0, K.Yaw, 0).Quaternion(), -1);
}

/** A landing circle: twenty white bars and an H. */
void AZvAWorld::PaintPad(const FVector& P, double R)
{
	for (int32 n = 0; n < 20; ++n) { const double A = n * 18.; Terrain->PaintMark(FVector(P.X, P.Y, 20) + FRotator(0, A, 0).Vector() * R, FVector(36, R * .22, 8), A, FLinearColor(.55f, .50f, .16f)); }
	for (int32 s = -1; s <= 1; ++s) Terrain->PaintMark(FVector(P.X, P.Y + s * 130, 20), s ? FVector(420, 50, 8) : FVector(50, 240, 8), 0, FLinearColor(.6f, .6f, .57f));
}

/** Capitol Hill on its real streets: the Capitol, the Court, the Library and the offices round them. */
void AZvAWorld::BuildCapitol()
{
	auto At = [](double X, double Y) { return FVector2D(X, Y) * M; };
	const FLinearColor Marble(.56f, .55f, .52f), Lime(.47f, .45f, .40f), Slate(.16f, .19f, .18f);
	Fields[0].P = LiftAt();
	// The East Plaza, and the landing circle on it
	Terrain->Pave(At(58, -58), At(58, 58), 62 * M, 6 * M, Conc * 1.05f);
	BuildCity({Lime, Lime * .92f, FLinearColor(.40f, .36f, .30f)}, {Marble * .95f}, Lime, Slate, .12f);
	PaintPad(LiftAt(), 8.5 * M);

	// The Capitol: two wings, the links between them, and the dome over the middle
	Capitol = AddShape(At(4, 0), 0, FIntVector(15, 31, 12), Marble, EZvAMat::Concrete, [](int32 x, int32 y, int32 z)
	{
		const double Cx = (x - 7) * 7.27 + 8, Cy = FMath::Abs(y - 15) * 7.27;
		const double Lo = Cy > 62 ? -42 : Cy > 50 ? -12 : Cy > 27 ? -22 : -46, Hi = Cy > 62 ? 62 : Cy > 50 ? 24 : Cy > 27 ? 36 : 52;
		if (Cx < Lo || Cx > Hi) return false;
		if (z < (Cy > 50 && Cy <= 62 ? 2 : 3)) return true;
		const double R = FMath::Sqrt(FMath::Square(x - 7.) + FMath::Square(y - 15.));
		return R < (z < 7 ? 2.3 : z < 9 ? 1.5 : z < 10 ? 1.1 : .5);
	}, .55f);
	FBuilding& B = Buildings[Capitol];
	for (FBlock& K : B.Blocks)
	{
		auto On = [&](const FVector& L, const FVector& Sz, const FLinearColor& C, double Yaw = 0) { K.Trim.Add(AddInst(TrimIsm, FTransform(FRotator(0, Yaw, 0), K.P + L * M, Sz), C, .16f)); };
		const int32 Cx = K.Cell.X - 7, Cy = K.Cell.Y - 15, Cz = K.Cell.Z;
		if (!Cx && !Cy)
		{
			// The dome, as a stack of sixteen-sided discs round the rooms inside it
			auto Disc = [&](double Z, double Wide, double High, const FLinearColor& C) { for (int32 n = 0; n < 8; ++n) On({0, 0, Z}, {Wide, Wide * .199, High}, C, n * 22.5); };
			if (Cz >= 3 && Cz < 6) Disc(0, 23.6, 3.42, Marble * .98f);
			if (Cz == 3 || Cz == 4) for (int32 n = 0; n < 16; ++n) { const double A = FMath::DegreesToRadians(n * 22.5 + 11.25); On({FMath::Cos(A) * 12.7, FMath::Sin(A) * 12.7, 0}, {.9, .9, 3.42}, Marble * 1.14f, n * 22.5 + 11.25); }
			if (Cz == 3) Disc(-1.3, 27.6, .9, Marble * 1.08f);
			if (Cz == 5) { Disc(-1.5, 27.4, .7, Marble * 1.1f); Disc(1.6, 25, .5, Marble * 1.1f); }
			if (Cz >= 6 && Cz < 11) for (int32 h = 0; h < 2; ++h) { const double Up = ((Cz - 6) * 2 + h + .5) / 10.4; Disc(h * 1.7 - .85, 24.4 * FMath::Sqrt(FMath::Max(.03, 1 - Up * Up)), 1.74, Marble * (1.05f + .05f * h)); }
			if (Cz == 11) { Disc(0, 5.6, 3.42, Marble * 1.1f); Disc(1.8, 6.6, .4, Marble); On({0, 0, 3.2}, {1.7, 1.7, 2.6}, FLinearColor(.18f, .22f, .19f)); On({0, 0, 5.2}, {.9, .9, 1.6}, FLinearColor(.18f, .22f, .19f)); }
		}
		// Columns along the east and west fronts
		if (Cz < 3 && Cz > 0 && (K.Faces & 3)) for (int32 c = -1; c <= 1; ++c) On({(K.Faces & 1 ? 2.5 : -2.5), c * 1.4, 0}, {.6, .6, 3.4}, Marble * 1.12f);
	}
	// Steps on both fronts
	for (int32 s = -1; s <= 1; s += 2) for (int32 k = -1; k <= 1; ++k) for (int32 n = 0; n < 5; ++n) { const double X = s > 0 ? 34.5 + n * 1.1 : -28 - n * 1.1, Y = k * 41; if (s > 0 && X > 39) continue; Fixed(FVector(X * M, Y * M, HeightAt(X * M, Y * M) + 20 + (4 - n) * 35), FVector(1.1 * M, 17 * M, 60 + (4 - n) * 70), FRotator::ZeroRotator, Marble * .8f); }

	const FLinearColor Black(.035f, .035f, .04f), White(.40f, .40f, .38f);
	for (const FVector4& V : {FVector4(-60, -140, 8, 0), FVector4(20, 133, 170, 1), FVector4(143, -60, 95, 0), FVector4(146, 62, 80, 2), FVector4(110, -2, 12, 1), FVector4(-150, 60, 70, 0), FVector4(60, 200, 75, 0), FVector4(-120, 134, 5, 1), FVector4(85, -135, 160, 2), FVector4(200, 1, 25, 0), FVector4(-152, -110, 100, 2)})
		Parked.Add({V.W == 0 ? EZvARide::Car : V.W == 1 ? EZvARide::Bus : EZvARide::BoxTruck, At(V.X, V.Y), V.Z, V.W == 1 ? White : Black});
	// The grounds: big old trees in loose groves, open lawn to the west
	for (int32 n = 0; n < 2600; ++n)
	{
		const FVector2D P(Rng.FRandRange(-520.f, 520.f) * M, Rng.FRandRange(-520.f, 520.f) * M);
		const bool bGrounds = FMath::Abs(P.X) < 140 * M && FMath::Abs(P.Y) < 128 * M, bLawn = P.X < -30 * M && FMath::Abs(P.Y) < 34 * M;
		if (bLawn || IsBlocked(FVector(P, 0)) || Terrain->SurfaceAt(FVector(P, 0)) == EZvASurf::Cement || Terrain->WaterAt(P.X, P.Y) > AZvATerrain::NoWater || FVector2D(P - FVector2D(LiftAt())).Size() < 40 * M || (!bGrounds && Rng.FRand() < .4f)) continue;
		const float Sort = Rng.FRand();
		Terrain->Plant(Sort < .3f ? 0 : Sort < .66f ? 1 : 3, P, Rng.FRandRange(.8f, 1.5f));
	}
	for (const FCityRoad& R : FZvACity::Now().Roads) for (int32 k = 1; k < R.P.Num(); ++k) if (R.W >= 8.5 && FVector2D::Distance(R.P[k - 1], R.P[k]) > 30) Lamps(R.P[k - 1] * M, R.P[k] * M, R.W * .5 * M);
}

/** Midtown Manhattan on its real grid: Bryant Park and the library in the middle, Grand Central to the east, Times Square to the west. */
void AZvAWorld::BuildMidtown()
{
	auto At = [](double X, double Y) { return FVector2D(X, Y) * M; };
	const FLinearColor Lime(.42f, .39f, .33f), Curtain(.20f, .25f, .30f);
	Fields[0].P = LiftAt();
	BuildCity({FLinearColor(.30f, .16f, .105f), FLinearColor(.36f, .28f, .19f), Lime}, {Curtain, Lime, Lime * .85f, FLinearColor(.29f, .215f, .15f), FLinearColor(.13f, .115f, .10f), FLinearColor(.33f, .33f, .32f)}, FLinearColor(.50f, .485f, .44f), FLinearColor(.12f, .10f, .10f), .1f);
	Terrain->Pave(At(-56, -40), At(14, -40), 4 * M, 4 * M, Conc);
	Terrain->Pave(At(-56, 40), At(14, 40), 4 * M, 4 * M, Conc);
	PaintPad(LiftAt(), 8.5 * M);
	// The towers beside each avenue, and where they would come down
	for (const FVector2D& P : {FVector2D(97, -78), FVector2D(97, 64), FVector2D(-76, -78), FVector2D(-76, 64)})
	{
		FBlockade& V = Avenues.AddDefaulted_GetRef();
		V.At = FVector(P * M, 0);
		V.Wide = 26 * M;
		for (int32 s = -1; s <= 1; s += 2)
		{
			int32 Best = -1; double Near = 48 * M;
			for (int32 b = 0; b < Buildings.Num(); ++b) if ((Buildings[b].Centre.X - V.At.X) * s > 0) if (const double D = FVector::Dist2D(Buildings[b].Centre, V.At); D < Near) { Near = D; Best = b; }
			if (Best >= 0) V.Towers.Add(Best);
		}
	}
	const FLinearColor Cab(.50f, .33f, .02f), Black(.035f, .035f, .04f), White(.40f, .40f, .38f);
	FRandomStream Own(4242);
	for (const FCityRoad& R : FZvACity::Now().Roads)
		for (int32 k = 1; k < R.P.Num(); ++k)
		{
			const FVector2D A = R.P[k - 1], D = R.P[k] - A, Along = D.GetSafeNormal();
			for (double T = 12; T < D.Size() - 12; T += Own.FRandRange(18.f, 46.f))
			{
				const FVector2D P = A + Along * T + FVector2D(-Along.Y, Along.X) * Own.FRandRange(-3.f, 3.f);
				if (Parked.Num() > 60 || FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) > 235) continue;
				const float Dice = Own.FRand();
				Parked.Add({Dice < .8f ? EZvARide::Car : Dice < .9f ? EZvARide::BoxTruck : Dice < .95f ? EZvARide::Bus : EZvARide::Ambulance, P * M, FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X)) + Own.FRandRange(-25.f, 25.f), Dice < .5f ? Cab : Dice < .7f ? Black : White});
			}
		}
	for (int32 n = 0; n < 34; ++n) for (int32 s = -1; s <= 1; s += 2) if (Rng.FRand() < .85f) Terrain->Plant(0, At(-60 + n * 2.3 * 1.05, s * (n & 1 ? 34 : 29.5)), Rng.FRandRange(.55f, .85f)); // the plane trees down both sides of the lawn
	for (const FCityRoad& R : FZvACity::Now().Roads) for (int32 k = 1; k < R.P.Num(); ++k) if (R.W >= 9 && FVector2D::Distance(R.P[k - 1], R.P[k]) > 30) Lamps(R.P[k - 1] * M, R.P[k] * M, R.W * .5 * M);
}

/** A tower is down: the avenue beside it fills with rubble nobody can climb. */
void AZvAWorld::ShutAvenue(int32 I)
{
	FBlockade& V = Avenues[I];
	if (V.bShut) return;
	V.bShut = true;
	FRandomStream Own(77 + I);
	for (int32 n = 0; n < 34; ++n)
	{
		const double X = Own.FRandRange(-.5f, .5f) * V.Wide, Y = Own.FRandRange(-5.f, 5.f) * M, Hi = (1 - FMath::Abs(Y) / (7 * M)) * 3.2 * M;
		Fixed(V.At + FVector(X, Y, HeightAt(V.At.X + X, V.At.Y + Y) + Hi * .4), FVector(Own.FRandRange(2.f, 4.6f), Own.FRandRange(1.6f, 3.6f), Own.FRandRange(1.f, 2.6f)) * M, FRotator(Own.FRandRange(-24.f, 24.f), Own.FRandRange(0.f, 180.f), Own.FRandRange(-24.f, 24.f)), FLinearColor(.27f, .25f, .225f) * Own.FRandRange(.7f, 1.2f));
	}
	Obstruct(FVector(V.At.X, V.At.Y, HeightAt(V.At.X, V.At.Y) + 100), FVector(V.Wide, 9 * M, 400), FQuat::Identity, 1);
	bFlowDirty = true;
}

/** What people left lying about, place by place and only what belongs to the year. It has its own dice, so nothing else on the map moves. */
void AZvAWorld::Furnish()
{
	using P = EZvAProp;
	FRandomStream Own(8808 + (int32)ZvAPlace());
	auto Put = [&](P K, double X, double Y, double Yaw) { Things.Add({K, FVector2D(X, Y) * M, Yaw}); };
	// A loose group round a point
	auto Heap = [&](std::initializer_list<P> Kinds, double X, double Y, double R, int32 N)
	{
		for (int32 n = 0; n < N; ++n) { const double A = Own.FRandRange(0.f, 2 * UE_PI), D = R * FMath::Sqrt(Own.FRand()); Put(Kinds.begin()[n % (int32)Kinds.size()], X + FMath::Cos(A) * D, Y + FMath::Sin(A) * D, Own.FRandRange(0.f, 360.f)); }
	};
	// Along both sides of a road, facing it, Off metres from the middle. Nothing is put in a carriageway.
	auto Verge = [&](std::initializer_list<P> Kinds, double X0, double Y0, double X1, double Y1, double Off, double Gap, float Chance)
	{
		const FVector2D A(X0, Y0), D = (FVector2D(X1, Y1) - A).GetSafeNormal(), S(-D.Y, D.X);
		const double Long = FVector2D::Distance(A, FVector2D(X1, Y1)), Yaw = FMath::RadiansToDegrees(FMath::Atan2(S.Y, S.X));
		for (int32 s = -1; s <= 1; s += 2)
			for (double T = Gap * Own.FRandRange(.3f, .9f); T < Long; T += Gap * Own.FRandRange(.7f, 1.3f))
			{
				const FVector2D Q = A + D * T + S * s * (Off + Own.FRandRange(0.f, .7f));
				if (Own.FRand() < Chance && Terrain->SurfaceAt(FVector(Q * M, 0)) != EZvASurf::Cement) Put(Kinds.begin()[Own.RandRange(0, (int32)Kinds.size() - 1)], Q.X, Q.Y, s > 0 ? Yaw + 180 : Yaw);
			}
	};
	switch (ZvAPlace())
	{
	case EZvAPlace::Town:
		for (int32 k : {-2, -1, 1, 2})
		{
			Verge({P::Hydrant, P::Bench, P::Dumpster, P::Bag, P::Can, P::Luggage}, -190, k * 64, 190, k * 64, 7.4, 19, .6f);
			Verge({P::Hydrant, P::Shelter, P::Bench, P::Bag, P::Can, P::Barrier}, k * 64, -190, k * 64, 190, 7.4, 24, .55f);
		}
		// Aid tents by the school and the fire station, and a hunters' camp in the woods
		Heap({P::Tent, P::Cot, P::Crate, P::Cot, P::Luggage}, -104, -112, 9, 10);
		Heap({P::Crate, P::Drum, P::Cot, P::Barrier}, 72, -76, 8, 8);
		Heap({P::Luggage, P::Cot, P::Crate}, 118, 78, 8, 8);
		Heap({P::Tent, P::Crate, P::Bench, P::Drum}, 8, -262, 13, 9);
		break;
	case EZvAPlace::Valley:
		Streets.Add({FVector2D(98, -320) * M, FVector2D(98, 320) * M, 9 * M});
		Streets.Add({FVector2D(-106, -320) * M, FVector2D(-106, 320) * M, -8 * M});
		Verge({P::Barrier, P::Tyres, P::Bag, P::Luggage, P::Hydrant}, 98, -300, 98, 300, 7.6, 24, .6f);
		Verge({P::Mailbox, P::Can, P::Bag, P::Hay, P::Bench}, -106, -300, -106, 300, 7.2, 21, .6f);
		Heap({P::Luggage, P::Barrier, P::Luggage, P::Bench}, 168, 0, 24, 26);       // the terminal kerb
		Heap({P::Luggage, P::Luggage, P::Paper}, 206, 0, 26, 24);                     // dropped on the apron
		Heap({P::Crate, P::Drum, P::Crate}, 190, 108, 22, 18);                        // hangars
		Heap({P::Dumpster, P::Bag, P::Can, P::Paper}, 110, 168, 12, 14);              // behind the mall
		Heap({P::Paper, P::Bag, P::Can, P::Barrier, P::Luggage}, 146, 236, 30, 34);   // its car park
		Heap({P::Stall, P::Bench, P::Can, P::Barrier}, 118, -176, 15, 14);            // outside the stadium
		for (int32 k = -3; k <= 3; ++k) { Put(P::Barrier, 84, k * 3.6, 90 + k * 4); Put(P::Barrier, -84, k * 3.6, 90 - k * 5); }
		Things.RemoveAll([](const FThing& T) { return T.Kind == P::Barrier && FMath::Abs(T.P.Y) < 5 * M && FMath::Abs(FMath::Abs(T.P.X) - 84 * M) < M; }); // way through
		break;
	case EZvAPlace::Pass:
	{
		// 1970: a supply road on foot and by truck. Loads under canvas, fuel, and bicycles that carried both.
		for (int32 k = -4; k <= 4; ++k)
		{
			const double Y = k * 52 + 14, X = AZvATerrain::PassX(Y * M) / M, S = k & 1 ? 15 : -15;
			if (FMath::Abs(Y) < 40) continue;
			Heap({P::Crate, P::Drum, P::Bike, P::Crate, P::Tent, P::Tyres}, X + S, Y, 7, 11);
		}
		const double X0 = AZvATerrain::PassX(0) / M;
		Heap({P::Crate, P::Drum, P::Crate, P::Cot, P::Bench}, X0 - 24, 9, 7, 9);
		break;
	}
	case EZvAPlace::Delta:
		// 1965: stores in the camp, and village life along the causeway
		Heap({P::Crate, P::Drum, P::Crate}, -4, -12, 9, 11);
		Heap({P::Tent, P::Cot, P::Crate, P::Laundry}, 22, 24, 10, 10);
		for (const FVector2D& H : {FVector2D(-168., 9.), FVector2D(-170., -9.), FVector2D(-188., 11.), FVector2D(-191., -10.), FVector2D(-210., 9.), FVector2D(-214., -9.), FVector2D(-182., 30.), FVector2D(-205., 30.), FVector2D(-176., -31.)})
		{
			Heap({P::Jar, P::Crate, P::Jar}, H.X + 5, H.Y, 3, 2 + Own.RandRange(0, 1));
			if (Own.FRand() < .5f) Put(P::Laundry, H.X - 7, H.Y, Own.FRandRange(0.f, 180.f));
		}
		Heap({P::Cart, P::Hay, P::Bike, P::Cart, P::Stall, P::Hay}, -196, 2, 32, 20);
		Put(P::Stall, -183, 8, -90); Put(P::Stall, -199, -8, 90); Put(P::Cart, -120, 6, 8);
		for (int32 k = 0; k < 9; ++k) Put(P::Hay, -60 - Own.FRandRange(0.f, 190.f), (k & 1 ? 1 : -1) * Own.FRandRange(58.f, 200.f), 0);
		break;
	case EZvAPlace::Island:
		// 1983: a building site by the sea
		Streets.Add({FVector2D(-225, -112) * M, FVector2D(-90, -112) * M, 0, true});
		Heap({P::Pipes, P::Mixer, P::Drum, P::Crate, P::Barrier}, 74, -72, 26, 26);
		Heap({P::Pipes, P::Pipes, P::Crate, P::Drum}, -78, -66, 16, 14);
		Heap({P::Drum, P::Drum, P::Crate}, 128, -76, 10, 12);
		for (int32 r = 0; r < 2; ++r) for (int32 n = 0; n < 4; ++n) { Put(P::Laundry, -208 + n * 32, -63 - r * 22, 90); Heap({P::Bench, P::Drum, P::Can, P::Crate}, -204 + n * 32, -64 - r * 22, 6, 3); }
		Heap({P::Bench, P::Bike, P::Bag, P::Luggage, P::Bench}, CampusAt().X / M, CampusAt().Y / M - 8, 20, 18);
		for (int32 k = -6; k <= 6; ++k) { Put(P::Drum, k * 42, 21, 0); Put(P::Drum, k * 42 + 1, 21.6, 0); }
		break;
	case EZvAPlace::AnLoc:
		// 1972: a market town under siege. The power has been off for weeks.
		Streets.Add({FVector2D(0, -310) * M, FVector2D(0, 310) * M, 7.6 * M, true});
		for (int32 k = -2; k <= 2; ++k) Verge({P::Stall, P::Jar, P::Crate, P::Bike, P::Drum, P::Laundry, P::Cart}, -118, k * 50, 118, k * 50, 5.4, 8.5, .7f);
		for (int32 s = -1; s <= 1; s += 2) Verge({P::Jar, P::Bag, P::Crate, P::Bike, P::Bench}, s * 60, -140, s * 60, 95, 5.4, 10, .6f);
		Heap({P::Stall, P::Cart, P::Stall, P::Jar, P::Crate}, 12, 12, 11, 12);
		Heap({P::Cot, P::Crate, P::Drum, P::Tent, P::Cot}, 30, 90, 11, 14);
		Heap({P::Tent, P::Crate, P::Cot}, -30, 88, 9, 8);
		break;
	case EZvAPlace::Panama:
		// 1989: farms and roadside stands, with the power still on
		for (int32 s = -1; s <= 1; s += 2) Streets.Add({FVector2D(s * 60, 0) * M, FVector2D(s * 410, 0) * M, s * 8.4 * M});
		for (int32 s = -1; s <= 1; s += 2) Verge({P::Mailbox, P::Can, P::Stall, P::Tyres, P::Bag, P::Drum}, s * 80, 0, s * 320, 0, 8, 21, .55f);
		for (double X = -250; X < -62; X += 3) if (Own.FRand() < .86f) Put(P::Picket, X, 13.5, 0);
		for (int32 k = 0; k < 16; ++k) Put(P::Hay, Own.FRandRange(-250.f, -70.f), Own.FRandRange(50.f, 185.f), 0);
		Heap({P::Hay, P::Drum, P::Crate, P::Cart, P::Laundry}, -150, 102, 11, 12);
		for (const FVector2D& H : {FVector2D(92., 15.), FVector2D(128., -16.), FVector2D(163., 16.), FVector2D(214., -15.), FVector2D(-148., -14.), FVector2D(-176., -17.)}) Heap({P::Laundry, P::Bench, P::Drum}, H.X, H.Y, 5, 4);
		break;
	case EZvAPlace::London:
		for (const FCityRoad& R : FZvACity::Now().Roads)
			for (int32 k = 1; k < R.P.Num(); ++k)
			{
				const FVector2D A = R.P[k - 1], B = R.P[k];
				if (FVector2D::Distance(A, B) < 14) continue;
				Verge({P::PillarBox, P::PhoneBox, P::Bench, P::Can, P::Bag, P::Bike, P::Barrier, P::Luggage}, A.X, A.Y, B.X, B.Y, R.W / 2 + 1, 12, R.W > 8 ? .65f : .4f);
				if (R.W > 8) Verge({P::Shelter}, A.X, A.Y, B.X, B.Y, R.W / 2 + 1.8, 70, .6f);
			}
		Heap({P::Stall, P::Crate, P::Stall, P::Bag}, -52, 74, 13, 14);                 // a street market
		Heap({P::Luggage, P::Crate, P::Luggage, P::Drum, P::Barrier}, 104, -60, 20, 26); // what they could not take on the boats
		break;
	case EZvAPlace::Moscow:
		for (const double Y : {92., 172., 254., -62.}) Verge({P::Bench, P::Kiosk, P::Can, P::Bag, P::Luggage, P::Barrier}, -210, Y, 210, Y, 7, 11, .65f);
		for (const double X : {28., 110.}) Verge({P::Kiosk, P::Bench, P::Bag, P::Shelter}, X, 105, X, 320, 7.4, 14, .6f);
		// Tank traps across the roads to the square, with gaps for the trucks
		for (int32 k = -4; k <= 4; ++k) { if (FMath::Abs(k) > 1) { Put(P::Hedgehog, 30 + k * 5.5, -74, k * 23); Put(P::Hedgehog, 29 + k * 6, -138, k * 31); } }
		Heap({P::Luggage, P::Crate, P::Bench, P::Luggage, P::Drum}, 40, -232, 17, 20);
		break;
	case EZvAPlace::Suburb:
		for (int32 k = -1; k <= 1; ++k) Verge({P::Hydrant, P::Dumpster, P::Luggage, P::Bench, P::Barrier}, -200, k * 64, 200, k * 64, 7.2, 31, .5f);
		Heap({P::Dumpster, P::Bench, P::Bag, P::Can}, 200, 22, 8, 8);
		Heap({P::Drum, P::Tyres, P::Can, P::Drum}, 201, -28, 8, 9);
		Heap({P::Cot, P::Tent, P::Crate, P::Luggage}, -96, -78, 7, 8);
		break;
	case EZvAPlace::Capitol:
	case EZvAPlace::Midtown:
	{
		const bool bCity = ZvAPlace() == EZvAPlace::Midtown;
		for (const FCityRoad& R : FZvACity::Now().Roads)
			for (int32 k = 1; k < R.P.Num(); ++k)
			{
				const FVector2D A = R.P[k - 1], B = R.P[k];
				if (FVector2D::Distance(A, B) < 14 || FMath::Max(A.GetAbsMax(), B.GetAbsMax()) > 300) continue;
				if (bCity) Verge({P::Hydrant, P::Dumpster, P::Bag, P::Can, P::Mailbox, P::Bag, P::Luggage, P::Stall, P::Bike}, A.X, A.Y, B.X, B.Y, R.W / 2 + 1, 13, .55f);
				else Verge({P::Bench, P::Can, P::Barrier, P::Hydrant, P::Luggage, P::Barrier}, A.X, A.Y, B.X, B.Y, R.W / 2 + 1, 17, .5f);
			}
		if (bCity)
		{
			Heap({P::Bench, P::Luggage, P::Cot, P::Crate, P::Bench}, 2, 8, 14, 18);                // the camp on the lawn
			Heap({P::Tent, P::Cot, P::Crate}, 4, -18, 9, 8);
			Heap({P::Luggage, P::Barrier, P::Paper, P::Luggage}, 222, -50, 14, 18);              // outside Grand Central
		}
		else
		{
			Heap({P::Tent, P::Crate, P::Cot, P::Crate}, 62, -38, 12, 14);                         // the aid station on the plaza
			Heap({P::Barrier, P::Barrier, P::Luggage}, 96, 0, 15, 14);
			Heap({P::Luggage, P::Bench, P::Paper}, 160, -48, 9, 12);
		}
		break;
	}
	case EZvAPlace::Giza:
		Heap({P::Tent, P::Crate, P::Cot, P::Tent, P::Drum}, -8, -14, 14, 20);                     // the camp
		Heap({P::Stall, P::Cart, P::Jar, P::Crate, P::Stall}, 206, 92, 16, 20);                   // the market at the gate
		Heap({P::Luggage, P::Bench, P::Barrier}, 74, 44, 12, 14);                                 // the coach park
		for (int32 j = -4; j <= 9; ++j) Heap({P::Jar, P::Laundry, P::Crate, P::Bag}, 234, j * 26 - 60, 7, 4);
		break;
	case EZvAPlace::Wall:
		Verge({P::Jar, P::Cart, P::Hay, P::Crate, P::Bike, P::Laundry}, -180, 120, 180, 120, 6, 12, .6f);
		for (int32 k = 0; k < 26; ++k) Put(P::Hay, Own.FRandRange(-260.f, 260.f), Own.FRandRange(184.f, 240.f), 0);
		for (const double X : {-150., 10., 170.}) Heap({P::Crate, P::Mixer, P::Crate, P::Drum}, X, AZvATerrain::WallY(X * M) / M + 22, 7, 7); // stone and mortar for the gaps
		break;
	case EZvAPlace::Tibet:
		Heap({P::Crate, P::Drum, P::Tent, P::Crate}, 78, 62, 8, 9);
		Heap({P::Hay, P::Cart, P::Jar, P::Laundry}, -40, 88, 22, 20);
		Heap({P::Luggage, P::Crate, P::Jar}, 2, -60, 9, 9);
		break;
	case EZvAPlace::Sydney:
	case EZvAPlace::Seattle:
	{
		for (const FCityRoad& R : FZvACity::Now().Roads)
			for (int32 k = 1; k < R.P.Num(); ++k)
				if (const FVector2D A = R.P[k - 1], B = R.P[k]; FVector2D::Distance(A, B) > 14 && FMath::Max(A.GetAbsMax(), B.GetAbsMax()) < 290) Verge({P::Bench, P::Can, P::Hydrant, P::Bike, P::Bag, P::Luggage, P::Dumpster}, A.X, A.Y, B.X, B.Y, R.W / 2 + 1, 14, .5f);
		if (ZvAPlace() == EZvAPlace::Sydney) { Heap({P::Luggage, P::Barrier, P::Bench, P::Luggage}, -4, 2, 20, 26); Heap({P::Stall, P::Bench, P::Can}, -128, 184, 14, 14); }
		else { Heap({P::Tent, P::Cot, P::Crate, P::Luggage}, -40, 26, 11, 16); Heap({P::Stall, P::Bench, P::Can, P::Bag}, 26, 14, 9, 12); }
		break;
	}
	default: break;
	}
}

/** -ZvATour: photographs the landmarks of a place, then shells them. Use with -ZvAPlace=1. */
void AZvAGameMode::Tour()
{
	static ACameraActor* Cam = nullptr;
	static int32 Shown = -1;
	struct FView { const TCHAR* Name; FVector Eye, At; };
	static const FView Views[] = {
		{TEXT("valley"), FVector(40, 560, 150), FVector(60, 0, 0)}, {TEXT("bridge"), FVector(75, 62, 24), FVector(0, 0, 4)}, {TEXT("river"), FVector(-30, -150, 16), FVector(12, -60, 0)},
		{TEXT("airport"), FVector(300, -120, 48), FVector(200, -10, 4)}, {TEXT("mall"), FVector(70, 255, 42), FVector(146, 172, 2)}, {TEXT("stadium"), FVector(75, -250, 58), FVector(160, -176, 2)},
		{TEXT("plane"), FVector(244, -34, 14), FVector(218, -44, 3)}, {TEXT("semi"), FVector(116, 78, 8), FVector(104, 62, 2)},
		{TEXT("after"), FVector(262, -100, 36), FVector(184, -50, 6)}, {TEXT("afterbridge"), FVector(75, 62, 24), FVector(0, 0, 4)}};
	static const FView Over[] = {{TEXT("pass"), FVector(20, 330, 170), FVector(0, 0, 0)}, {TEXT("relay"), FVector(38, 52, 32), FVector(-12, 0, 3)}, {TEXT("stream"), FVector(14, 170, 20), FVector(44, 105, 0)}, {TEXT("walls"), FVector(-10, -330, 60), FVector(0, -60, 20)}};
	static const FView Low[] = {{TEXT("pass"), FVector(-120, 190, 120), FVector(-50, 0, 0)}, {TEXT("relay"), FVector(-70, 62, 34), FVector(4, 0, 2)}, {TEXT("stream"), FVector(-140, 46, 18), FVector(-200, -4, 2)}, {TEXT("walls"), FVector(110, 110, 34), FVector(160, 20, 0)}};
	static const FView Sea[] = {{TEXT("pass"), FVector(-330, 260, 150), FVector(0, -40, 0)}, {TEXT("relay"), FVector(20, 40, 40), FVector(70, -80, 2)}, {TEXT("stream"), FVector(150, 0, 30), FVector(200, -75, 2)}, {TEXT("walls"), FVector(-90, -40, 22), FVector(-170, -84, 0)}};
	static const FView City[] = {{TEXT("pass"), FVector(-190, 230, 190), FVector(0, 0, 0)}, {TEXT("relay"), FVector(-20, -40, 30), FVector(34, -120, 5)}, {TEXT("stream"), FVector(-110, 190, 45), FVector(-10, 90, 0)}, {TEXT("walls"), FVector(20, -210, 26), FVector(0, -90, 2)}};
	static const FView Ford[] = {{TEXT("pass"), FVector(-170, 190, 130), FVector(0, 0, 0)}, {TEXT("relay"), FVector(-112, -72, 24), FVector(0, 0, 2)}, {TEXT("stream"), FVector(24, 95, 14), FVector(0, 0, 0)}, {TEXT("walls"), FVector(120, 40, 34), FVector(-40, -10, 0)}};
	static const FView Thames[] = {{TEXT("pass"), FVector(190, 210, 130), FVector(-20, -10, 0)}, {TEXT("relay"), FVector(78, 30, 22), FVector(0, -2, 14)}, {TEXT("stream"), FVector(-30, -20, 42), FVector(-96, -100, 0)}, {TEXT("walls"), FVector(-60, 75, 40), FVector(-150, 10, 2)}};
	static const FView Moskva[] = {{TEXT("pass"), FVector(215, 190, 130), FVector(-10, -90, 0)}, {TEXT("relay"), FVector(64, -40, 22), FVector(26, -118, 10)}, {TEXT("stream"), FVector(-60, 60, 40), FVector(-90, -130, 8)}, {TEXT("walls"), FVector(150, 70, 26), FVector(60, 10, 0)}};
	static const FView Maple[] = {{TEXT("pass"), FVector(-215, 150, 120), FVector(0, 0, 0)}, {TEXT("relay"), FVector(36, -61, 6), FVector(-20, -66, 2)}, {TEXT("stream"), FVector(-58, 50, 22), FVector(-20, 4, 3)}, {TEXT("walls"), FVector(92, 34, 14), FVector(60, 0, 4)}};
	static const FView Hill[] = {{TEXT("pass"), FVector(-190, 170, 130), FVector(0, 0, 0)}, {TEXT("relay"), FVector(-120, -20, 14), FVector(0, 0, 16)}, {TEXT("stream"), FVector(90, -60, 26), FVector(0, 0, 14)}, {TEXT("walls"), FVector(130, 40, 18), FVector(180, -45, 6)}};
	static const FView Park[] = {{TEXT("pass"), FVector(-190, 210, 210), FVector(0, 0, 0)}, {TEXT("relay"), FVector(-60, 30, 30), FVector(40, -10, 10)}, {TEXT("stream"), FVector(90, -52, 10), FVector(220, -60, 16)}, {TEXT("walls"), FVector(-180, -30, 50), FVector(-76, -70, 10)}};
	static const FView Sand[] = {{TEXT("pass"), FVector(230, 260, 150), FVector(-70, 0, 10)}, {TEXT("relay"), FVector(196, 84, 20), FVector(140, 84, 18)}, {TEXT("stream"), FVector(70, 70, 30), FVector(-30, -120, 25)}, {TEXT("walls"), FVector(150, -150, 60), FVector(-20, -130, 30)}};
	static const FView Long[] = {{TEXT("pass"), FVector(-210, 210, 130), FVector(0, -20, 10)}, {TEXT("relay"), FVector(-60, 10, 50), FVector(60, -30, 22)}, {TEXT("stream"), FVector(10, 40, 40), FVector(10, -40, 20)}, {TEXT("walls"), FVector(60, 180, 40), FVector(-20, 110, 2)}};
	static const FView Snowy[] = {{TEXT("pass"), FVector(190, 210, 110), FVector(0, -50, 10)}, {TEXT("relay"), FVector(50, 10, 40), FVector(0, -90, 30)}, {TEXT("stream"), FVector(-90, 40, 50), FVector(-170, -80, 30)}, {TEXT("walls"), FVector(90, 80, 26), FVector(0, -90, 26)}};
	static const FView Cove[] = {{TEXT("pass"), FVector(150, 110, 90), FVector(0, -60, 12)}, {TEXT("relay"), FVector(70, -10, 26), FVector(6, -70, 16)}, {TEXT("stream"), FVector(-110, -20, 40), FVector(0, -66, 14)}, {TEXT("walls"), FVector(60, -160, 40), FVector(-190, -380, 40)}};
	static const FView Spire[] = {{TEXT("pass"), FVector(-190, 170, 150), FVector(0, 0, 40)}, {TEXT("relay"), FVector(-60, 40, 20), FVector(0, 0, 50)}, {TEXT("stream"), FVector(40, -30, 95), FVector(0, 0, 86)}, {TEXT("walls"), FVector(60, -90, 24), FVector(6, -40, 4)}};
	static_assert(UE_ARRAY_COUNT(Maple) == UE_ARRAY_COUNT(Over));
	static_assert(UE_ARRAY_COUNT(Thames) == UE_ARRAY_COUNT(Over) && UE_ARRAY_COUNT(Moskva) == UE_ARRAY_COUNT(Over));
	static_assert(UE_ARRAY_COUNT(City) == UE_ARRAY_COUNT(Over) && UE_ARRAY_COUNT(Ford) == UE_ARRAY_COUNT(Over));
	static_assert(UE_ARRAY_COUNT(Low) == UE_ARRAY_COUNT(Over) && UE_ARRAY_COUNT(Sea) == UE_ARRAY_COUNT(Over));
	const bool bPass = ZvAPlace() != EZvAPlace::Valley; // no shelling there
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Cam)
	{
		Cam = GetWorld()->SpawnActor<ACameraActor>();
		Cam->GetCameraComponent()->SetConstraintAspectRatio(false);
		Cam->GetCameraComponent()->SetFieldOfView(60);
		if (FParse::Param(FCommandLine::Get(), TEXT("ZvAMoon"))) WorldGen->SetLook(EZvALook::Moon);
		if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
	}
	const int32 K = FMath::FloorToInt32((Clock - 4) / 2);
	auto Say = [&](const TCHAR* When)
	{
		const AZvAWorld* W = WorldGen;
		const FIntPoint F = W->CountFloating();
		UE_LOG(LogZvA, Display, TEXT("ZVA_TOUR %s: tower %.2f terminal %.2f mall %.2f stadium %.2f bridge %.2f | collapses %d floating %d/%d buildings %d"), When, W->Buildings[W->Tower].Integrity(), W->Buildings[W->Terminal].Integrity(),
			W->Buildings[W->Mall].Integrity(), W->Buildings[W->Stadium].Integrity(), W->BridgeHealth(W->Bridges[1]), W->Collapses, F.X, F.Y, W->Buildings.Num());
	};
	// The shelling starts after the last undamaged picture and has six seconds to settle.
	static bool bShelled = false;
	const float Now = Clock - 4;
	constexpr int32 Before = 8, Count = UE_ARRAY_COUNT(Views);
	if (!bPass && !bShelled && Now > Before * 2)
	{
		bShelled = true;
		Say(TEXT("before"));
		for (const FVector2D& P : {FVector2D(190, -66), FVector2D(174, -62), FVector2D(194, -12), FVector2D(140, 168), FVector2D(182, -205), FVector2D(6, 0)})
		{
			const FVector At(P * M, WorldGen->StandAt(P.X * M, P.Y * M) + 150);
			Combat->Detonate(At, EZvAWeapon::Gun105);
		}
	}
	if (bPass && K >= UE_ARRAY_COUNT(Over)) return;
	const int32 I = K < Before ? K : Now > Before * 2 + 6 ? FMath::FloorToInt32((Now - Before * 2 - 6) / 2) + Before : -1;
	if (I < 0 || I >= Count) { static bool bSaid = false; if (I >= Count && !bSaid) { bSaid = true; Say(TEXT("after")); } return; }
	const FView& V = ZvAPlace() == EZvAPlace::Delta ? Low[I] : ZvAPlace() == EZvAPlace::Island ? Sea[I] : ZvAPlace() == EZvAPlace::AnLoc ? City[I] : ZvAPlace() == EZvAPlace::Panama ? Ford[I] : ZvAPlace() == EZvAPlace::London ? Thames[I] : ZvAPlace() == EZvAPlace::Giza ? Sand[I] : ZvAPlace() == EZvAPlace::Wall ? Long[I] : ZvAPlace() == EZvAPlace::Tibet ? Snowy[I] : ZvAPlace() == EZvAPlace::Sydney ? Cove[I] : ZvAPlace() == EZvAPlace::Seattle ? Spire[I] : ZvAPlace() == EZvAPlace::Capitol ? Hill[I] : ZvAPlace() == EZvAPlace::Midtown ? Park[I] : ZvAPlace() == EZvAPlace::Suburb ? Maple[I] : ZvAPlace() == EZvAPlace::Moscow ? Moskva[I] : bPass ? Over[I] : Views[I];
	auto Up = [&](const FVector& P) { return FVector(P.X * M, P.Y * M, WorldGen->HeightAt(P.X * M, P.Y * M) * .5 + P.Z * M); };
	FVector Eye = Up(V.Eye);
	Eye.Z = FMath::Max(Eye.Z, WorldGen->HeightAt(Eye.X, Eye.Y) + 4 * M);
	Cam->SetActorLocationAndRotation(Eye, (Up(V.At) - Eye).Rotation());
	PC->SetViewTarget(Cam);
	static float Since = 0;
	if (Shown != I) { Shown = I; Since = Clock; return; }
	if (Since > 0 && Clock - Since > 1.2f) { Since = 0; FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / FString::Printf(TEXT("ZvAShots/tour%d_%s.png"), I, V.Name)), false, false); }
}
