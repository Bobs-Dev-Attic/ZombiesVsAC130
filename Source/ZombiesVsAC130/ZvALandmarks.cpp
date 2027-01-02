// Five places built round a landmark: the pyramids at Giza, the Great Wall, a monastery in Tibet, the Sydney Opera House and the Space Needle.
#include "ZvAWorld.h"
#include "ZvACities.h"
#include "ZvATerrain.h"

static const FLinearColor Asphalt(.115f, .117f, .122f), Conc(.31f, .30f, .28f);
static FVector2D At(double X, double Y) { return FVector2D(X, Y) * M; }

FVector AZvAWorld::LiftAt()
{
	switch (ZvAPlace())
	{
	case EZvAPlace::Midtown: return FVector(-26, 0, 0) * M;
	case EZvAPlace::Tibet: return FVector(62, 52, 0) * M;
	case EZvAPlace::Seattle: return FVector(-46, 6, 0) * M;
	default: return FVector(68, 22, 0) * M;
	}
}

void AZvAWorld::OnBlock(FBuilding& B, FBlock& K, const FVector& L, const FVector& Size, const FLinearColor& Col, const FRotator& Turn)
{
	K.Trim.Add(AddInst(TrimIsm, FTransform(B.Rot * Turn.Quaternion(), K.P + B.Rot.RotateVector(L * M), Size), Col, .16f));
}

/** The plateau: three great pyramids too heavy to hurt, the Sphinx, rows of old tombs, and the edge of Cairo below. */
void AZvAWorld::BuildGiza()
{
	const FLinearColor Lime(.43f, .345f, .225f), Casing(.53f, .47f, .36f), Brick(.34f, .235f, .15f);
	auto Pyramid = [&](double X, double Y, double W, double Tall, bool bCased)
	{
		const int32 N = FMath::RoundToInt32(Tall / 2.1);
		const double H = Tall / N, Z = HeightAt(X * M, Y * M) / M - 1;
		for (int32 k = 0; k < N; ++k)
		{
			const double T = (k + .35) / N, S = W * (1 - T);
			const bool bTop = bCased && T > .74; // Khafre still has its smooth skin round the top
			Fixed(FVector(X, Y, Z + (k + .5) * H) * M, FVector(S + (bTop ? .8 : 0), S + (bTop ? .8 : 0), H + .06) * M, FRotator::ZeroRotator, (bTop ? Casing : Lime) * Rng.FRandRange(.9f, 1.07f));
		}
		Obstruct(FVector(X * M, Y * M, HeightAt(X * M, Y * M) + 100), FVector(W * M, W * M, 400), FQuat::Identity, 1);
		// Blocks that have come down the sides
		for (int32 n = 0; n < W / 4; ++n)
		{
			const double A = Rng.FRandRange(0.f, 4.f), E = FMath::Frac(A) * W - W / 2, O = W / 2 + Rng.FRandRange(1.f, 5.f);
			const FVector2D P = A < 1 ? At(X + E, Y - O) : A < 2 ? At(X + O, Y + E) : A < 3 ? At(X + E, Y + O) : At(X - O, Y + E);
			Fixed(FVector(P, HeightAt(P.X, P.Y) + 30), FVector(Rng.FRandRange(1.f, 2.2f), Rng.FRandRange(.9f, 1.6f), Rng.FRandRange(.8f, 1.3f)) * M, FRotator(Rng.FRandRange(-16.f, 16.f), Rng.FRandRange(0.f, 90.f), 0), Lime * Rng.FRandRange(.8f, 1.f));
		}
	};
	Fields[0].P = FVector::ZeroVector;
	Pyramid(-24, -136, 118, 75, false);
	Pyramid(-190, 44, 110, 70, true);
	Pyramid(-322, 236, 54, 33, false);
	for (int32 k = 0; k < 3; ++k) Pyramid(62, -166 + k * 27, 20, 10 + k, false);
	for (int32 k = 0; k < 3; ++k) Pyramid(-352 + k * 27, 282, 17, 9, false);

	// The Sphinx looks east, over the heads of whatever comes up from the city.
	Sphinx = AddShape(At(138, 84), 0, FIntVector(13, 5, 4), Lime * 1.06f, EZvAMat::Concrete, [](int32 x, int32 y, int32 z)
	{
		const int32 S = FMath::Abs(y - 2);
		if (x >= 9) return S == 1 && z == 0;                       // paws
		if (z < 2) return S <= 1 || (S == 2 && z == 0 && x < 3);  // body and haunches
		return x >= 7 && S <= 1;                                   // head
	}, 0);
	{
		FBuilding& B = Buildings[Sphinx];
		for (FBlock& K : B.Blocks)
		{
			const int32 S = K.Cell.Y - 2;
			if (K.Cell.X < 7 && K.Cell.Z == 1) OnBlock(B, K, {0, 0, 1.9}, {4, 4.3, .7}, Lime * .92f);
			if (K.Cell.Z < 2 || K.Cell.X != 8) continue;
			if (!S)
			{
				OnBlock(B, K, {2.3, 0, 0}, {1.1, 4.2, 3.4}, Lime * 1.16f); // the face
				if (K.Cell.Z == 2) OnBlock(B, K, {2.9, 0, .5}, {.5, 1.6, .35}, Lime * .6f);
				else for (int32 e = -1; e <= 1; e += 2) OnBlock(B, K, {2.9, e * 1.1, -.7}, {.3, .9, .35}, Lime * .45f);
			}
			else for (int32 n = 0; n < 4; ++n) OnBlock(B, K, {2.05, S * (1.1 - K.Cell.Z * .25 + .5), -1.3 + n * .85}, {.5, 2.8, .4}, n & 1 ? FLinearColor(.34f, .26f, .15f) : Lime * 1.1f); // the headdress
		}
	}
	// Temples in front of it, and the streets of tombs west of the Great Pyramid
	AddShape(At(182, 74), 0, FIntVector(6, 6, 2), Lime * .95f, EZvAMat::Concrete, [](int32 x, int32 y, int32 z) { return (x == 0 || y == 0 || x == 5 || y == 5) ? z == 0 || (x + y) % 3 : z == 0 && (x + y) % 2 == 0; }, 0);
	AddShape(At(184, 104), 0, FIntVector(5, 5, 1), Lime * .9f, EZvAMat::Concrete, [](int32 x, int32 y, int32) { return x == 0 || y == 0 || x == 4 || y == 4; }, 0);
	for (int32 i = 0; i < 4; ++i) for (int32 j = 0; j < 6; ++j) if (Rng.FRand() < .85f) AddBuilding(At(-108 - i * 19, -196 + j * 19), 0, FIntVector(3, 2, 1), Lime * Rng.FRandRange(.78f, .95f), .3f, EZvAMat::Concrete);

	// Nazlet el-Samman, where the city stops at the sand
	for (int32 i = 0; i < 6; ++i)
		for (int32 j = 0; j < 17; ++j)
		{
			const double X = 246 + i * 24 + (j % 2) * 4, Y = -214 + j * 26;
			if (FMath::Abs(Y - 104) < 12 || FMath::Abs(Y + 20) < 10 || Rng.FRand() > .88f) continue;
			AddBuilding(At(X, Y), Rng.FRandRange(-4.f, 4.f), FIntVector(Rng.RandRange(3, 4), Rng.RandRange(3, 4), Rng.RandRange(2, 5)), Brick * Rng.FRandRange(.85f, 1.3f), .22f, EZvAMat::Brick);
		}
	for (double Y : {-46., 156.})
	{
		const int32 Id = AddShape(At(238, Y), 0, FIntVector(1, 1, 8), Casing, EZvAMat::Concrete, [](int32, int32, int32) { return true; }, 0);
		FBuilding& B = Buildings[Id];
		for (FBlock& K : B.Blocks) { if (K.Cell.Z == 5) OnBlock(B, K, {0, 0, 1.6}, {5.4, 5.4, .5}, Casing * .9f); if (K.Cell.Z == 7) { OnBlock(B, K, {0, 0, 2.6}, {2.6, 2.6, 2}, Casing, {0, 45, 0}); OnBlock(B, K, {0, 0, 4.4}, {1, 1, 2.4}, Casing * .8f); } }
	}
	auto Road = [&](double X0, double Y0, double X1, double Y1, double W) { Terrain->Pave(At(X0, Y0), At(X1, Y1), W * M, 5.5 * M, Asphalt * 1.35f); };
	Road(420, 104, 214, 104, 9); Road(214, 104, 118, 46, 8); Road(118, 46, 40, 14, 8); Road(40, 14, 40, -210, 7); Road(40, 14, -60, 20, 7); Road(-60, 20, -128, 130, 7); Road(-128, 130, -260, 190, 7);
	Road(400, -20, 232, -20, 8);
	const FLinearColor Coach(.42f, .41f, .38f), Taxi(.36f, .36f, .34f);
	Parked.Add({EZvARide::Bus, At(70, 34), 14, Coach}); Parked.Add({EZvARide::Bus, At(84, 41), 22, FLinearColor(.10f, .20f, .30f)}); Parked.Add({EZvARide::Bus, At(46, -58), 84, Coach});
	for (const FVector4d& V : {FVector4d(224, 100, 170, 0), FVector4d(196, 92, 35, 0), FVector4d(262, 108, 4, 0), FVector4d(-58, 27, 12, 0), FVector4d(250, -24, 95, 0), FVector4d(38, -130, 80, 0)}) Parked.Add({EZvARide::Car, At(V.X, V.Y), V.Z, Taxi});
	for (int32 n = 0; n < 330; ++n)
	{
		const FVector2D P(Rng.FRandRange(-600.f, 600.f) * M, Rng.FRandRange(-600.f, 600.f) * M);
		if (IsBlocked(FVector(P, 0)) || P.Size() < 60 * M || Terrain->SurfaceAt(FVector(P, 0)) == EZvASurf::Cement) continue;
		Terrain->Plant(P.X > 225 * M && Rng.FRand() < .5f ? 0 : 2, P, Rng.FRandRange(.5f, 1.5f));
	}
}

/** A wall along a mountain ridge, with towers, three breaches in it, and a farming village behind. */
void AZvAWorld::BuildGreatWall()
{
	const FLinearColor Stone(.33f, .305f, .26f), Tile(.13f, .135f, .14f), Plaster(.46f, .42f, .34f);
	Fields[0].P = FVector(0, 118, 0) * M;
	constexpr double Gaps[] = {-150, 8, 160}, Pitch = 20;
	auto Line = [](double X) { return At(X, AZvATerrain::WallY(X * M) / M); };
	auto Turn = [&](double X) { return FMath::RadiansToDegrees(FMath::Atan2(Line(X + 4).Y - Line(X - 4).Y, 8. * M)); };
	for (double X = -590; X <= 590; X += Pitch)
	{
		bool bGap = false;
		for (const double G : Gaps) bGap |= FMath::Abs(X - G) < Pitch * .5;
		if (bGap) continue;
		const int32 Id = AddShape(Line(X), Turn(X), FIntVector(6, 1, 2), Stone, EZvAMat::Concrete, [](int32, int32, int32) { return true; }, 0);
		FBuilding& B = Buildings[Id];
		for (FBlock& K : B.Blocks) if (K.Cell.Z == 1) for (int32 s = -1; s <= 1; s += 2)
		{
			OnBlock(B, K, {0, s * 1.95, 2.05}, {4, .5, .75}, Stone * .93f);
			for (int32 n = -1; n <= 1; n += 2) OnBlock(B, K, {n * 1., s * 1.95, 2.8}, {1.1, .5, .9}, Stone * 1.05f);
		}
	}
	for (const double X : {-520., -420., -320., -230., -110., -48., 62., 112., 222., 320., 420., 520.})
	{
		const int32 Id = AddShape(Line(X), Turn(X), FIntVector(3, 3, 4), Stone * 1.06f, EZvAMat::Concrete, [](int32 x, int32 y, int32 z) { return z < 3 || (x == 1 && y == 1); }, .2f);
		FBuilding& B = Buildings[Id];
		for (FBlock& K : B.Blocks)
		{
			if (K.Cell.Z == 2 && (K.Cell.X != 1 || K.Cell.Y != 1)) OnBlock(B, K, {(K.Cell.X - 1) * 1.9, (K.Cell.Y - 1) * 1.9, 2.3}, {1.6, 1.6, 1.2}, Stone);
			if (K.Cell.Z == 3) { OnBlock(B, K, {0, 0, 1.9}, {8.4, 8.4, .5}, Tile); OnBlock(B, K, {0, 0, 2.6}, {5.8, 5.8, .9}, Tile * 1.1f); OnBlock(B, K, {0, 0, 3.4}, {3, 3, .8}, Tile); }
		}
	}
	for (const double G : Gaps)
	{
		FBlockade& V = Avenues.AddDefaulted_GetRef();
		V.At = FVector(Line(G), 0);
		V.Wide = (Pitch + 4) * M;
		// What is left of the wall there
		for (int32 n = 0; n < 16; ++n)
		{
			const FVector2D P = Line(G) + At(Rng.FRandRange(-9.f, 9.f), Rng.FRandRange(-9.f, 9.f));
			Fixed(FVector(P, HeightAt(P.X, P.Y) + 5), FVector(Rng.FRandRange(.8f, 2.f), Rng.FRandRange(.7f, 1.4f), .9) * M, FRotator(Rng.FRandRange(-18.f, 18.f), Rng.FRandRange(0.f, 180.f), 0), Stone * Rng.FRandRange(.8f, 1.05f));
		}
	}
	// The village: low houses with grey roofs on one street
	Terrain->Pave(At(-420, 120), At(420, 120), 7 * M, 5.5 * M, Asphalt * 1.1f);
	for (int32 r = 0; r < 3; ++r)
		for (int32 k = -6; k <= 6; ++k)
		{
			const double X = k * 27 + (r & 1) * 9, Y = r == 0 ? 102 : r == 1 ? 140 : 164;
			if (Rng.FRand() > .86f || (FMath::Abs(X) < 16 && r == 0)) continue;
			const int32 Id = AddBuilding(At(X, Y), 0, FIntVector(Rng.RandRange(3, 4), 2, 1), Plaster * Rng.FRandRange(.8f, 1.1f), .08f, EZvAMat::Brick);
			Gable(Id, Tile * 1.3f);
		}
	Parked.Add({EZvARide::BoxTruck, At(-44, 121), 4, FLinearColor(.10f, .20f, .34f)}); Parked.Add({EZvARide::Car, At(58, 119), 176, FLinearColor(.34f, .34f, .33f)}); Parked.Add({EZvARide::Bus, At(104, 122), 2, FLinearColor(.36f, .10f, .07f)});
	for (int32 n = 0; n < 4600; ++n)
	{
		const FVector2D P(Rng.FRandRange(-600.f, 600.f) * M, Rng.FRandRange(-600.f, 600.f) * M);
		const double D = P.Y - AZvATerrain::WallY(P.X);
		if (FMath::Abs(D) < 9 * M || (D < 0 && D > -95 * M && Rng.FRand() < .8f) || (D > 0 && D < 190 * M && Rng.FRand() < .72f) || IsBlocked(FVector(P, 0)) || Terrain->SurfaceAt(FVector(P, 0)) == EZvASurf::Cement) continue;
		const float Pick = Rng.FRand();
		Terrain->Plant(Pick < .12f ? 0 : Pick < .55f ? 1 : Pick < .62f ? 2 : 3, P, Rng.FRandRange(.7f, 1.4f));
	}
}

/** A white and red monastery on a hill in a high valley, and four shelves of snow over the way in. */
void AZvAWorld::BuildTibet()
{
	const FLinearColor White(.60f, .575f, .53f), Red(.27f, .055f, .040f), Gold(.62f, .40f, .07f), Snow(.66f, .71f, .78f);
	Fields[0].P = LiftAt();
	auto Roofs = [&](int32 Id, const FLinearColor& Band)
	{
		FBuilding& B = Buildings[Id];
		for (FBlock& K : B.Blocks) if (K.bRoof) OnBlock(B, K, {0, 0, 1.35}, {4.2, 4.2, .55}, Band);
	};
	// White below, stepping up the hill; the red palace in the middle of it, with gold roofs
	const int32 Base = AddShape(At(0, -96), 0, FIntVector(19, 6, 5), White, EZvAMat::Concrete, [](int32 x, int32 y, int32 z) { const int32 S = FMath::Abs(x - 9); return z < 2 || (z < 3 && S < 9) || (z < 4 && S < 8 && y < 5) || (S > 3 && S < 7 && y < 4); }, .7f);
	Roofs(Base, Red);
	Temple = AddShape(At(0, -102), 0, FIntVector(7, 3, 9), Red, EZvAMat::Concrete, [](int32 x, int32 y, int32 z) { return z < 7 || (z < 8 && x > 0 && x < 6) || (x == 3 && y == 1); }, .8f);
	{
		FBuilding& B = Buildings[Temple];
		for (FBlock& K : B.Blocks)
		{
			if (!K.bRoof) continue;
			const bool bTop = K.Cell.Z == 8;
			OnBlock(B, K, {0, 0, 2}, {bTop ? 8.5 : 4.6, bTop ? 8.5 : 4.6, .4}, Gold);
			OnBlock(B, K, {0, 0, 2.7}, {bTop ? 5.5 : 2.8, bTop ? 5.5 : 2.8, 1}, Gold * .9f);
			OnBlock(B, K, {0, 0, 3.9}, {.5, .5, 1.6}, Gold * 1.1f);
		}
	}
	for (int32 s = -1; s <= 1; s += 2) { Roofs(AddBuilding(At(s * 58, -84), s * 12, FIntVector(5, 3, 3), White, 0, EZvAMat::Concrete), Red); Roofs(AddBuilding(At(s * 34, -62), 0, FIntVector(3, 2, 2), White * .95f, 0, EZvAMat::Concrete), Red); }
	// Shrines along the path down
	auto Shrine = [&](double X, double Y, double S)
	{
		double Z = HeightAt(X * M, Y * M) / M;
		for (const FVector2D& L : {FVector2D(5, 1.2), FVector2D(3.8, 1), FVector2D(2.9, 2.2), FVector2D(1.5, .9)}) { Fixed(FVector(X, Y, Z + L.Y * S / 2) * M, FVector(L.X, L.X, L.Y) * S * M, FRotator::ZeroRotator, White); Z += L.Y * S; }
		Fixed(FVector(X, Y, Z + 1.3 * S) * M, FVector(.6, .6, 2.6) * S * M, FRotator::ZeroRotator, Gold);
		Obstruct(FVector(X * M, Y * M, HeightAt(X * M, Y * M) + 100), FVector(3 * S * M, 3 * S * M, 300), FQuat::Identity, 1);
	};
	Shrine(-16, -30, 1); Shrine(22, -28, 1); Shrine(-26, 6, 1.5); Shrine(36, 2, 1.2);
	// The path itself, back and forth
	const FVector2D Path[] = {{0, -66}, {-14, -52}, {12, -40}, {-6, -22}, {8, -4}, {24, 22}, {50, 44}};
	for (int32 i = 0; i + 1 < UE_ARRAY_COUNT(Path); ++i)
	{
		const FVector2D A = Path[i] * M, D = Path[i + 1] * M - A;
		const int32 N = FMath::CeilToInt32(D.Size() / 220);
		for (int32 n = 0; n < N; ++n) Terrain->PaintMark(FVector(A + D * ((n + .5) / N), 2), FVector(240, 260, 8), FVector(D, 0).Rotation().Yaw, FLinearColor(.24f, .20f, .155f) * Rng.FRandRange(.85f, 1.1f));
	}
	PaintPad(LiftAt(), 8.5 * M);
	// Prayer flags from the hill to poles in the valley
	const FLinearColor Flags[] = {{.04f, .12f, .45f}, {.6f, .6f, .58f}, {.48f, .05f, .04f}, {.05f, .30f, .10f}, {.60f, .42f, .05f}};
	for (int32 k = 0; k < 4; ++k)
	{
		const FVector A(FVector2D(-40 + k * 26, -58) * M, HeightAt((-40 + k * 26) * M, -58 * M) + 9 * M), B(FVector2D(-54 + k * 36, 14) * M, HeightAt((-54 + k * 36) * M, 14 * M) + 6 * M);
		Fixed(B - FVector(0, 0, 3 * M), FVector(22, 22, 6 * M), FRotator::ZeroRotator, FLinearColor(.16f, .11f, .07f));
		for (int32 n = 1; n < 26; ++n) { const double T = n / 26.; AddInst(TrimIsm, FTransform(FRotator(0, (B - A).Rotation().Yaw, Rng.FRandRange(-25.f, 25.f)), FMath::Lerp(A, B, T) - FVector(0, 0, FMath::Sin(T * UE_DOUBLE_PI) * 4 * M), FVector(1.1, .06, 1)), Flags[n % 5], .16f); }
	}
	// Flat-roofed houses across the valley
	for (int32 k = -4; k <= 4; ++k) for (int32 r = 0; r < 2; ++r)
	{
		if (Rng.FRand() > .85f) continue;
		Roofs(AddBuilding(At(k * 25 + r * 11, 100 + r * 24), Rng.FRandRange(-8.f, 8.f), FIntVector(Rng.RandRange(2, 4), Rng.RandRange(2, 3), Rng.RandRange(1, 2)), White * Rng.FRandRange(.85f, 1.05f), .1f, EZvAMat::Concrete), Red * 1.1f);
	}
	// The snow shelves. Each stands on a cliff with the valley floor below it.
	for (const double X : {-196., -142., 142., 196.})
	{
		FShelf& S = Shelves.AddDefaulted_GetRef();
		S.Top = FVector(X * M, -92 * M, 0);
		S.To = FVector(X * .97 * M, 88 * M, 0);
		S.Building = AddShape(At(X, -84), 0, FIntVector(7, 3, 2), Snow, EZvAMat::Plywood, [](int32 x, int32 y, int32 z) { return z == 0 || (x > 0 && x < 6 && y < 2); }, 0);
		FBuilding& B = Buildings[S.Building];
		for (FBlock& K : B.Blocks) if (K.bRoof) OnBlock(B, K, {Rng.FRandRange(-.4f, .4f), Rng.FRandRange(-.4f, .6f), 2}, {4.7, 4.9, Rng.FRandRange(.7f, 1.5f)}, Snow * 1.06f, {Rng.FRandRange(-6.f, 6.f), Rng.FRandRange(-14.f, 14.f), Rng.FRandRange(-6.f, 6.f)});
	}
	for (const FVector4d& V : {FVector4d(-84, 62, 12, 1), FVector4d(96, 74, 166, 0), FVector4d(-38, 78, 84, 0), FVector4d(-180, 46, 8, 1)}) Parked.Add({V.W > 0 ? EZvARide::ArmyTruck : EZvARide::Car, At(V.X, V.Y), V.Z, V.W > 0 ? FLinearColor(.10f, .17f, .10f) : FLinearColor(.34f, .34f, .33f)});
	for (int32 n = 0; n < 1100; ++n)
	{
		const FVector2D P(Rng.FRandRange(-600.f, 600.f) * M, Rng.FRandRange(-600.f, 600.f) * M);
		if (IsBlocked(FVector(P, 0)) || FVector2D(P - FVector2D(LiftAt())).Size() < 24 * M || (FMath::Abs(P.X) < 60 * M && P.Y < 0 && P.Y > -130 * M)) continue;
		Terrain->Plant(Rng.FRand() < .62f ? 2 : 3, P, Rng.FRandRange(.5f, 1.4f));
	}
}

/** Bennelong Point on its real shoreline, with the Opera House, Circular Quay and the Harbour Bridge. */
void AZvAWorld::BuildSydney()
{
	const FLinearColor Shell(.70f, .69f, .64f), Glass(.05f, .07f, .09f), Pink(.33f, .25f, .22f), Steel(.20f, .215f, .22f), Sandstone(.44f, .35f, .22f);
	Fields[0].P = WharfAt();
	BuildCity({FLinearColor(.34f, .22f, .15f), Sandstone, FLinearColor(.36f, .33f, .28f)}, {FLinearColor(.22f, .27f, .31f), FLinearColor(.34f, .33f, .30f)}, Sandstone, FLinearColor(.14f, .11f, .10f), .12f);
	Terrain->Pave(At(-32, 0), At(20, -14), 24 * M, 5.5 * M, Pink * 1.1f); // the forecourt

	// The broad steps and the podium, turned with the point
	const FRotator Lie(0, 13, 0);
	const FVector Mid(6 * M, -66 * M, 0);
	const double Ground = HeightAt(Mid.X, Mid.Y), Deck = Ground + 4.2 * M;
	auto Put = [&](double X, double Y, double Z, const FVector& S, const FLinearColor& C) { Fixed(FVector(Mid.X, Mid.Y, Ground) + Lie.RotateVector(FVector(X, Y, Z) * M), S * M, Lie, C); };
	Put(0, 0, 1.2, {52, 76, 6}, Pink);
	for (int32 n = 0; n < 6; ++n) Put(0, 38.8 + n * 1.5, 3.3 - n * .75, {44, 1.6, 1}, Pink * (n & 1 ? 1.1f : .95f));
	Obstruct(Mid + FVector(0, 0, Ground + 100), FVector(52 * M, 76 * M, 400), Lie.Quaternion(), 1);

	// A hall: a dark glass body, and tiled shells standing over it one behind the other. Each half of a shell is a fan of slabs.
	auto Hall = [&](double X, double Y, double Turn, double Size, int32 Cells, std::initializer_list<FVector4d> Shells)
	{
		const FRotator R(0, Lie.Yaw + Turn, 0);
		const FVector C = Mid + Lie.RotateVector(FVector(X, Y, 0) * M);
		// Glass foyers all along the bottom, and the hall itself wherever a shell covers it.
		auto Inside = [&](double Px, double Py, double Pz)
		{
			for (const FVector4d& S : Shells)
				if (const double T = (Py - S.X * Size) * -S.W / (S.Z * Size); T > .08 && T < 1)
					if (const double H = S.Y * Size * FMath::Cos(T * UE_HALF_PI); Pz < H && Px < S.Y * Size * .5 * (1 - FMath::Abs(T - .42) / .75) * FMath::Pow(1 - Pz / H, .6)) return true;
			return false;
		};
		const int32 Id = AddShape(FVector2D(C), R.Yaw, FIntVector(3, Cells, 4), Glass * 1.6f, EZvAMat::Concrete, [&](int32 x, int32 y, int32 z) { const double Py = (y - (Cells - 1) * .5) * 4; return z == 0 ? y > 0 && y < Cells - 1 : Inside(FMath::Abs(x - 1) * 4 + 1.4, Py, (z + 1) * 3.4); }, .5f, Deck);
		FBuilding& B = Buildings[Id];
		for (const FVector4d& S : Shells) // where its mouth is along the hall, height, length, and which way it opens
		{
			// Half a shell is a curved triangle: every rib starts at one foot and ends on the ridge, and the ridge runs down to the back.
			constexpr int32 Us = 8, Vs = 5;
			const double Hi = S.Y * Size, Len = S.Z * Size;
			for (int32 s = -1; s <= 1; s += 2)
			{
				const FVector Foot(s * Hi * .5, S.X * Size - S.W * Len * .42, 0), Out = FVector(s, 0, .5).GetSafeNormal();
				auto On = [&](double U, double V)
				{
					const FVector Ridge(0, S.X * Size - S.W * Len * (U * 1.12 - .12), Hi * FMath::Pow(FMath::Max(0., FMath::Cos(U * UE_HALF_PI)), .85)), Rib = Ridge - Foot;
					return Foot + Rib * V + Out * (Rib.Size() * .5 * V * (1 - V));
				};
				for (int32 u = 0; u < Us; ++u)
					for (int32 v = 0; v < Vs; ++v)
					{
						const double U0 = u / (double)Us, U1 = (u + 1.) / Us, V0 = v / (double)Vs, V1 = (v + 1.) / Vs;
						const FVector Low = (On(U0, V0) + On(U1, V0)) / 2, Top = (On(U0, V1) + On(U1, V1)) / 2, L = (Low + Top) / 2, Across = On(U1, (V0 + V1) / 2) - On(U0, (V0 + V1) / 2);
						const FVector World_ = FVector(C.X, C.Y, Deck) + R.RotateVector(L * M);
						FBlock* Near = &B.Blocks[0];
						for (FBlock& O : B.Blocks) if (FVector::DistSquared(O.P, World_) < FVector::DistSquared(Near->P, World_)) Near = &O;
						const FQuat Lie_ = FRotationMatrix::MakeFromZY(Top - Low, Across).ToQuat();
						Near->Trim.Add(AddInst(TrimIsm, FTransform(R.Quaternion() * Lie_, World_, FVector(.35, Across.Size() * 1.12 + .1, (Top - Low).Size() * 1.06)), Shell * (v & 1 ? 1.03f : .97f), .16f));
					}
			}
		}
		return Id;
	};
	Opera = Hall(-9, -4, 3, 1, 14, {FVector4(-27, 17, 17, -1), FVector4(-14, 24, 20, -1), FVector4(0, 21, 16, -1), FVector4(22, 13, 14, 1)});
	Hall(13, -4, -4, .8, 11, {FVector4(-27, 17, 17, -1), FVector4(-14, 24, 20, -1), FVector4(0, 20, 15, -1), FVector4(21, 13, 13, 1)});
	Hall(-18, 29, 8, .42, 4, {FVector4(-8, 16, 15, -1), FVector4(10, 14, 14, 1)});

	// The jetty, and the Harbour Bridge in the distance
	Fixed(FVector(WharfAt().X + 15 * M, WharfAt().Y, 30), FVector(20, 5, .6) * M, FRotator::ZeroRotator, FLinearColor(.20f, .145f, .095f));
	{
		const FVector A(-268 * M, -226 * M, 0), B(-120 * M, -560 * M, 0), D = (B - A).GetSafeNormal(), Side(-D.Y, D.X, 0);
		const double Len = (B - A).Size(), Yaw = D.Rotation().Yaw, Road = 27 * M;
		Fixed((A + B) / 2 + FVector(0, 0, Road), FVector(Len + 90 * M, 20 * M, 200), FRotator(0, Yaw, 0), Steel);
		for (int32 e = 0; e < 2; ++e) for (int32 s = -1; s <= 1; s += 2) Fixed((e ? B : A) + Side * s * 13 * M + FVector(0, 0, 22 * M), FVector(9, 8, 46) * M, FRotator(0, Yaw, 0), Sandstone * 1.1f);
		constexpr int32 N = 16;
		auto Arch = [&](double T, double Over) { return Road * .55 + (Over + 62 * M - Road * .55) * (1 - FMath::Square(2 * T - 1)); };
		for (int32 s = -1; s <= 1; s += 2) for (int32 k = 0; k < N; ++k)
		{
			auto Beam = [&](const FVector& P, const FVector& Q, double Thick) { Fixed((P + Q) / 2, FVector((Q - P).Size() + 60, Thick, Thick), (Q - P).Rotation(), Steel * Rng.FRandRange(.9f, 1.1f)); };
			auto On = [&](double T, double Over) { return A + D * Len * T + Side * s * 11 * M + FVector(0, 0, Arch(T, Over)); };
			const double T = k / (double)N, U = (k + 1.) / N;
			Beam(On(T, 0), On(U, 0), 190);
			Beam(On(T, 11 * M) + FVector(0, 0, 5 * M), On(U, 11 * M) + FVector(0, 0, 5 * M), 170);
			Beam(On(T, 0), On(U, 11 * M) + FVector(0, 0, 5 * M), 90);
			if (k) { const FVector H = On(T, 0); Beam(FVector(H.X, H.Y, FMath::Min(H.Z, Road)), FVector(H.X, H.Y, FMath::Max(H.Z, Road) + 50), 70); }
		}
	}
	const FLinearColor Cars[] = {{.35f, .35f, .34f}, {.04f, .04f, .045f}, {.30f, .05f, .04f}};
	for (const FVector4d& V : {FVector4d(-40, -2, 12, 0), FVector4d(-64, 34, 130, 1), FVector4d(-112, 92, 84, 2), FVector4d(-88, 130, 82, 0), FVector4d(-140, 204, 6, 1), FVector4d(-96, 240, 86, 2)}) Parked.Add({EZvARide::Car, At(V.X, V.Y), V.Z, Cars[(int32)V.W]});
	Parked.Add({EZvARide::Bus, At(-114, 150), 84, FLinearColor(.10f, .26f, .36f)});
	// The Botanic Garden runs down to the water on the east side.
	for (int32 n = 0; n < 2600; ++n)
	{
		const FVector2D P(Rng.FRandRange(-600.f, 600.f) * M, Rng.FRandRange(-600.f, 600.f) * M);
		const bool bGarden = P.X > -75 * M && P.X < 110 * M && P.Y > 28 * M;
		if (Terrain->WaterAt(P.X, P.Y) > AZvATerrain::NoWater || IsBlocked(FVector(P, 0)) || Terrain->SurfaceAt(FVector(P, 0)) == EZvASurf::Cement || (P.Y < 28 * M && P.Y > -130 * M && P.X > -110 * M && P.X < 60 * M) || (bGarden && Rng.FRand() < .5f)) continue;
		const float Pick = Rng.FRand();
		Terrain->Plant(Pick < .42f ? 0 : Pick < .55f ? 1 : 3, P, Rng.FRandRange(.7f, 1.4f));
	}
	for (const FCityRoad& R : FZvACity::Now().Roads) for (int32 k = 1; k < R.P.Num(); ++k) if (R.W >= 7 && FVector2D::Distance(R.P[k - 1], R.P[k]) > 30) Lamps(R.P[k - 1] * M, R.P[k] * M, R.W * .5 * M);
}

/** Seattle Center on its real streets, round the Space Needle. */
void AZvAWorld::BuildSeattle()
{
	const FLinearColor White(.56f, .56f, .54f), Brick(.28f, .15f, .10f), Roof(.50f, .22f, .04f);
	Fields[0].P = LiftAt();
	BuildCity({Brick, FLinearColor(.34f, .30f, .24f), FLinearColor(.25f, .27f, .28f)}, {FLinearColor(.20f, .26f, .30f), FLinearColor(.34f, .34f, .33f)}, FLinearColor(.44f, .42f, .37f), FLinearColor(.12f, .11f, .11f), .12f);
	Terrain->Pave(At(-22, 2), At(22, 2), 34 * M, 5.5 * M, Conc * 1.1f);
	PaintPad(LiftAt(), 8.5 * M);
	// The core carries everything. The white legs go with it, pinched in at the waist.
	constexpr int32 Neck = 23;
	Needle = AddShape(At(0, 0), 0, FIntVector(7, 7, Neck + 4), White * .85f, EZvAMat::Concrete, [](int32 x, int32 y, int32 z)
	{
		const int32 Dx = FMath::Abs(x - 3), Dy = FMath::Abs(y - 3);
		if (z < Neck) return Dx + Dy <= 1;
		if (z == Neck) return Dx + Dy <= 2;
		if (z < Neck + 3) return Dx + Dy <= 4 && Dx <= 3 && Dy <= 3;
		return Dx + Dy <= 1;
	}, .35f);
	FBuilding& B = Buildings[Needle];
	for (FBlock& K : B.Blocks)
	{
		const int32 Dx = K.Cell.X - 3, Dy = K.Cell.Y - 3, Z = K.Cell.Z;
		auto Leg = [](double T) { return 5.2 + 9.5 * FMath::Square(FMath::Max(0., 1 - T / .62)) + 4.5 * FMath::Square(FMath::Max(0., T - .62) / .38); };
		if (Z < Neck && !Dx && !Dy)
			for (int32 k = 0; k < 3; ++k) for (int32 s = -1; s <= 1; s += 2)
			{
				const double R0 = Leg(Z / (double)Neck), R1 = Leg((Z + 1.) / Neck), R = (R0 + R1) / 2, A = k * 120 + 30;
				const FRotator Out(0, A, 0);
				OnBlock(B, K, Out.RotateVector(FVector(R, s * (1.3 + R * .05), 0)), {.9, .8, 3.9}, White * 1.15f, FRotator(FMath::RadiansToDegrees(FMath::Atan2(R0 - R1, 3.4)), A, 0));
			}
		if (Dx || Dy) continue;
		auto Ring = [&](double Z0, double W, double Tall, const FLinearColor& C) { for (int32 q = 0; q < 4; ++q) OnBlock(B, K, {0, 0, Z0}, {W, W * .4142, Tall}, C, {0, q * 45., 0}); };
		if (Z == 7) Ring(0, 21, 1.1, White);
		if (Z == Neck) { Ring(.8, 24, 1, White); Ring(2, 31, .8, White * .9f); }
		if (Z == Neck + 1) { Ring(0, 32, 2.6, FLinearColor(.06f, .09f, .11f)); Ring(1.7, 37, .6, White * 1.1f); }
		if (Z == Neck + 2) { Ring(0, 29, 2.4, FLinearColor(.07f, .10f, .12f)); Ring(1.6, 33, .7, Roof); Ring(2.3, 24, .8, Roof * 1.1f); Ring(3.1, 14, .9, Roof); }
		if (Z == Neck + 3) { Ring(1.5, 7, 3, White); OnBlock(B, K, {0, 0, 9}, {1.2, 1.2, 13}, White); OnBlock(B, K, {0, 0, 20}, {.5, .5, 11}, White); }
	}
	// The substation that runs the elevators
	Power = AddBuilding(At(8, -44), 0, FIntVector(3, 2, 1), FLinearColor(.34f, .33f, .30f), 0, EZvAMat::Concrete);
	for (int32 k = 0; k < 3; ++k) { const double X = -3 + k * 5.5; Fixed(FVector(X * M, -36 * M, HeightAt(X * M, -36 * M) + 110), FVector(2.6, 2, 2.4) * M, FRotator::ZeroRotator, FLinearColor(.22f, .25f, .24f)); }

	const FLinearColor Cars[] = {{.35f, .35f, .34f}, {.04f, .04f, .045f}, {.07f, .15f, .26f}};
	FRandomStream Own(5151);
	for (const FCityRoad& R : FZvACity::Now().Roads)
		for (int32 k = 1; k < R.P.Num(); ++k)
		{
			const FVector2D A = R.P[k - 1], D = R.P[k] - A, Along = D.GetSafeNormal();
			for (double T = 14; T < D.Size() - 14; T += Own.FRandRange(30.f, 70.f))
			{
				const FVector2D P = A + Along * T + FVector2D(-Along.Y, Along.X) * Own.FRandRange(-3.f, 3.f);
				if (Parked.Num() > 44 || P.GetAbsMax() > 230 || FVector2D::Distance(P, FVector2D(LiftAt()) / M) < 22) continue;
				const float Dice = Own.FRand();
				Parked.Add({Dice < .85f ? EZvARide::Car : Dice < .94f ? EZvARide::BoxTruck : EZvARide::Bus, P * M, FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X)) + Own.FRandRange(-20.f, 20.f), Cars[Own.RandRange(0, 2)]});
			}
		}
	for (int32 n = 0; n < 1900; ++n)
	{
		const FVector2D P(Rng.FRandRange(-560.f, 560.f) * M, Rng.FRandRange(-560.f, 560.f) * M);
		const bool bPark = P.X > -140 * M && P.X < 60 * M && FMath::Abs(P.Y) < 100 * M;
		if (IsBlocked(FVector(P, 0)) || Terrain->SurfaceAt(FVector(P, 0)) == EZvASurf::Cement || P.Size() < 30 * M || FVector2D(P - FVector2D(LiftAt())).Size() < 26 * M || (bPark && Rng.FRand() < .4f)) continue;
		Terrain->Plant(Rng.FRand() < .5f ? 1 : Rng.FRand() < .5f ? 0 : 3, P, Rng.FRandRange(.7f, 1.3f));
	}
	for (const FCityRoad& R : FZvACity::Now().Roads) for (int32 k = 1; k < R.P.Num(); ++k) if (R.W >= 8.5 && FVector2D::Distance(R.P[k - 1], R.P[k]) > 30) Lamps(R.P[k - 1] * M, R.P[k] * M, R.W * .5 * M);
}

/** What an avalanche leaves: a bank of snow across the valley that nobody can climb. */
void AZvAWorld::LaySnow(int32 I)
{
	const FShelf& S = Shelves[I];
	FRandomStream Own(311 + I);
	for (int32 n = 0; n < 60; ++n)
	{
		const double X = S.To.X + Own.FRandRange(-17.f, 17.f) * M, Y = Own.FRandRange(-34.f, 84.f) * M, Edge = 1 - FMath::Abs(X - S.To.X) / (22 * M);
		Fixed(FVector(X, Y, HeightAt(X, Y) + Edge * 60), FVector(Own.FRandRange(6.f, 12.f), Own.FRandRange(6.f, 12.f), Own.FRandRange(2.f, 4.2f) * Edge + .8) * M, FRotator(Own.FRandRange(-12.f, 12.f), Own.FRandRange(0.f, 180.f), Own.FRandRange(-12.f, 12.f)), FLinearColor(.62f, .66f, .73f) * Own.FRandRange(.88f, 1.06f));
	}
	Obstruct(FVector(S.To.X, 24 * M, HeightAt(S.To.X, 24 * M) + 100), FVector(24 * M, 112 * M, 400), FQuat::Identity, 1);
	bFlowDirty = true;
}
