#include "ZvATerrain.h"
#include "ZvACities.h"
#include "ZvAAudio.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"

static constexpr int32 FN = AZvATerrain::N * AZvATerrain::Sub, MaxDecals = 900;
static constexpr double Fine = AZvATerrain::Cell / AZvATerrain::Sub, PaveCell = 2 * M;
static constexpr int32 PaveN = 640;
static const FLinearColor Asphalt(.105f, .108f, .115f);
enum { DeadTree, Pine, Boulder, Bush };

static double Noise(double X, double Y, double Metres) { return FMath::PerlinNoise2D(FVector2D(X, Y) / (Metres * M)); }
static double Smooth(double A, double B, double V) { return FMath::SmoothStep(A, B, V); }

static bool InValley() { return ZvAPlace() == EZvAPlace::Valley; }
/** How much wider than the town's stream the water is. */
static bool InPass() { return ZvAPlace() == EZvAPlace::Pass; }
static bool InDelta() { return ZvAPlace() == EZvAPlace::Delta; }
static bool InIsland() { return ZvAPlace() == EZvAPlace::Island; }
static bool InAnLoc() { return ZvAPlace() == EZvAPlace::AnLoc; }
static bool InPanama() { return ZvAPlace() == EZvAPlace::Panama; }
static bool Jungle() { return InPass() || InDelta() || InIsland() || InAnLoc() || InPanama(); }
/** Tower Bridge. The Thames runs east past it, so here the river follows X instead of Y. */
static bool InLondon() { return ZvAPlace() == EZvAPlace::London; }
/** No lakes, no snow and no gunnery range. */
static bool InMoscow() { return ZvAPlace() == EZvAPlace::Moscow; }
static bool Flat() { return InLondon() || InMoscow(); } // a city with its river running across
/** A small town in the corn country: level ground, no water. */
static bool InSuburb() { return ZvAPlace() == EZvAPlace::Suburb; }
static bool InCapitol() { return ZvAPlace() == EZvAPlace::Capitol; }
static bool InMidtown() { return ZvAPlace() == EZvAPlace::Midtown; }
static bool InGiza() { return ZvAPlace() == EZvAPlace::Giza; }
static bool InWall() { return ZvAPlace() == EZvAPlace::Wall; }
static bool InTibet() { return ZvAPlace() == EZvAPlace::Tibet; }
static bool InSydney() { return ZvAPlace() == EZvAPlace::Sydney; }
static bool InSeattle() { return ZvAPlace() == EZvAPlace::Seattle; }
static bool Dry() { return InSuburb() || InCapitol() || InMidtown() || InGiza() || InWall() || InTibet() || InSydney() || InSeattle(); } // no river
static bool Plain() { return Jungle() || Flat() || Dry(); }
static constexpr double Spring = 70 * M; // the stream in the pass starts here and runs south
static double Broad() { return InValley() ? 3.5 : InPass() ? .55 : InDelta() ? 1.3 : InPanama() ? 1.9 : InLondon() ? 3.2 : InMoscow() ? 2.7 : 1; }

struct FLake { double X, Y, R; };
static const FLake TownLakes[] = {{-345 * M, -300 * M, 92 * M}, {150 * M, 415 * M, 46 * M}, {330 * M, -230 * M, 58 * M}};
static TArrayView<const FLake> Lakes() { return InValley() || Plain() ? TArrayView<const FLake>() : MakeArrayView(TownLakes); }

/** The Mekong Delta: rice paddies behind low dikes, canals, a hamlet on a road, and a three-sided earth fort inside a ditch. */
struct FWetland { double H, Water = AZvATerrain::NoWater; };
static FWetland Delta(double X, double Y)
{
	FWetland L{(.35 + Noise(X + 7000, Y - 3000, 120) * .5) * M};
	const double E = AZvATerrain::CampEdge(X, Y), Ay = FMath::Abs(Y);
	const double Road = X < 0 && X > -232 * M ? Smooth(4 * M, 9 * M, Ay) : 1; // 0 on the causeway
	const double Canal = FMath::Min(FMath::Abs(X + 248 * M), FMath::Abs(Y - 196 * M));
	if (E < 50 * M)
	{
		// Wall, then a ditch with water in it, then open ground
		L.H *= Smooth(20 * M, 50 * M, E);
		L.H += 2.5 * M * Road * (1 - Smooth(1.5 * M, 6 * M, FMath::Abs(E)));
		const double In = FMath::Abs(E - 15 * M);
		L.H -= 1.6 * M * Road * (1 - Smooth(1.5 * M, 6 * M, In));
		if (In < 7 * M && Road > .4) L.Water = -.45 * M;
		if (Road < 1) L.H = FMath::Lerp(.5 * M * Smooth(0, 10 * M, E), L.H, Road);
		return L;
	}
	if (Canal < 14 * M && (X > -260 * M && X < 150 * M))
	{
		L.H = FMath::Lerp(-1.7 * M, .6 * M, Smooth(4 * M, 11 * M, Canal));
		if (Canal < 11 * M) L.Water = -.5 * M;
		return L;
	}
	const bool bHamlet = FVector2D(X + 196 * M, Y).Size() < 50 * M;
	if (bHamlet || Road < 1 || X > 118 * M || X < -330 * M || Ay > 330 * M) { if (Road < 1) L.H = FMath::Lerp(.75 * M, L.H, Road); return L; }
	constexpr double Cw = 60 * M, Ch = 40 * M;
	const int32 Row = FMath::FloorToInt32(Y / Ch), Col = FMath::FloorToInt32((X + (Row & 1) * Cw / 2) / Cw);
	const double Fx = X + (Row & 1) * Cw / 2 - Col * Cw, Fy = Y - Row * Ch, Edge = FMath::Min(FMath::Min(Fx, Cw - Fx), FMath::Min(Fy, Ch - Fy));
	const bool bFlooded = FMath::Frac(FMath::Abs(FMath::Sin(Col * 12.9898 + Row * 78.233)) * 43758.547) < .62;
	L.H = FMath::Lerp(.6 * M, bFlooded ? -.22 * M : .1 * M, Smooth(2 * M, 5 * M, Edge));
	if (bFlooded && Edge > 2 * M) L.Water = .06 * M;
	return L;
}

/** The dry south-west corner of a Caribbean island: a low point of land with an airfield on it, green hills behind. */
double AZvATerrain::Inland(double X, double Y)
{
	const double South = 112 * M + Noise(X, 400 * M, 90) * 26 * M + Smooth(330 * M, 900 * M, X) * 260 * M, North = -330 * M - Smooth(-260 * M, 700 * M, X) * 900 * M + Noise(X, -900 * M, 120) * 40 * M;
	return FMath::Min3(South - Y, Y - North, X + 322 * M + Noise(Y, 700 * M, 80) * 22 * M);
}

static double Island(double X, double Y)
{
	const double In = AZvATerrain::Inland(X, Y), Hill = Smooth(128 * M, 290 * M, -Y) + Smooth(330 * M, 640 * M, X) * Smooth(-60 * M, 60 * M, -Y);
	double L = 3 * M + Smooth(62 * M, 90 * M, FMath::Abs(Y + 30 * M)) * Noise(X, Y, 60) * 1.2 * M;
	L += FMath::Min(Hill, 1.3) * (20 + 34 * (1 - FMath::Abs(Noise(X + 3000, Y, 180)) * 1.7) + Noise(X, Y, 50) * 9) * M;
	L += Smooth(700 * M, 2000 * M, X - Y) * 190 * M * (.5 + Noise(X, Y, 500) * .5);
	return FMath::Lerp(-8 * M, L, Smooth(-46 * M, 26 * M, In));
}

AZvATerrain::AZvATerrain()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

AZvATerrain::FCraterSpec AZvATerrain::CraterFor(EZvASurf S, EZvAWeapon W)
{
	if (ZvASpec(W).Punch == EZvAPunch::Small) return {0, 0};
	const bool b = ZvASpec(W).Punch == EZvAPunch::Large;
	switch (S)
	{
	case EZvASurf::Sand: return b ? FCraterSpec{9.0 * M, 2.1 * M} : FCraterSpec{3.1 * M, .75 * M};
	case EZvASurf::Rock: return b ? FCraterSpec{4.2 * M, 1.1 * M} : FCraterSpec{1.6 * M, .4 * M};
	case EZvASurf::Snow: return b ? FCraterSpec{10.5 * M, 2.3 * M} : FCraterSpec{3.8 * M, .95 * M};
	case EZvASurf::Cement: return b ? FCraterSpec{5.6 * M, 1.8 * M} : FCraterSpec{2.0 * M, .6 * M};
	case EZvASurf::Water: return b ? FCraterSpec{6.0 * M, .6 * M} : FCraterSpec{0, 0};
	default: return b ? FCraterSpec{7.6 * M, 2.8 * M} : FCraterSpec{2.7 * M, .95 * M};
	}
}

/** Land before water is cut into it. Flat at the shelter and range, gentle in town, broken country outside. */
double AZvATerrain::Raw(double X, double Y) const
{
	if (InDelta()) return Delta(X, Y).H;
	if (InIsland()) return Island(X, Y);
	if (InAnLoc() || InSuburb())
	{
		// Level red ground under the town, low swells of plantation round it, hills far off.
		const double Out = FMath::Max(FMath::Abs(X) - 20 * M, FMath::Abs(Y)), R = FMath::Sqrt(X * X + Y * Y);
		return Smooth(185 * M, 330 * M, Out) * (Noise(X, Y, 190) * 9 + Noise(X, Y, 64) * 2.5) * M + Smooth(700 * M, 1500 * M, R) * (Noise(X, Y, 420) + .5) * 60 * M;
	}
	if (InCapitol())
	{
		// The Capitol stands on a low hill. The Reflecting Pool lies below it to the west.
		const double Far = FMath::Sqrt(X * X + Y * Y), L = 1.5 * M + 7 * M * (1 - Smooth(62 * M, 175 * M, FMath::Sqrt(FMath::Square(FMath::Max(0., X > 0 ? X - 90 * M : -X)) + Y * Y * .6))) + Noise(X, Y, 130) * .5 * M;
		return FMath::Lerp(L, -3.4 * M, Smooth(0, 4 * M, FZvACity::Now().Dock(X, Y))) + Smooth(330 * M, 900 * M, Far) * (Noise(X, Y, 260) + .5) * 14 * M;
	}
	if (InGiza())
	{
		// A level plateau that drops to the city in the east, and dunes all round.
		const double R = FMath::Sqrt(X * X + Y * Y);
		return M + 9 * M * (1 - Smooth(150 * M, 236 * M, X)) + Noise(X, Y, 150) * .6 * M + Smooth(430 * M, 760 * M, R) * (Noise(X, Y, 130) * 12 + Noise(X, Y, 340) * 26 + 6) * M;
	}
	if (InWall())
	{
		// One long ridge with the wall on it, farmland behind, and mountains on both sides.
		const double D = Y - WallY(X), Ridge = 1 - FMath::Abs(Noise(X + 5000, Y + 2000, 170)) * 1.8;
		return 24 * M * (1 - Smooth(4 * M, 100 * M, FMath::Abs(D))) + 5 * M * FMath::Sin(X / (70 * M)) * (1 - Smooth(70 * M, 130 * M, D)) + Noise(X, Y, 44) * 1.1 * M * Smooth(8 * M, 40 * M, FMath::Abs(D))
			+ (Smooth(160 * M, 560 * M, -D) + Smooth(280 * M, 680 * M, D)) * (66 + 60 * Ridge) * M;
	}
	if (InTibet())
	{
		// A valley running east. The monastery hill is in the middle of its north side, with cliffs left and right of it.
		const double Sides = Smooth(86 * M, 112 * M, FMath::Abs(X)), Ridge = 1 - FMath::Abs(Noise(X + 5000, Y + 2000, 190)) * 1.8;
		return FMath::Lerp(18 * M * Smooth(24 * M, 66 * M, -Y), 34 * M * Smooth(38 * M, 76 * M, -Y), Sides) + Noise(X, Y, 52) * 1.1 * M * Smooth(20 * M, 60 * M, FVector2D(X - 62 * M, Y - 52 * M).Size())
			+ Smooth(125 * M, 460 * M, -Y) * (120 + 90 * Ridge) * M + Smooth(175 * M, 520 * M, Y) * (110 + 80 * Ridge) * M + Smooth(330 * M, 900 * M, FMath::Abs(X)) * 30 * M;
	}
	if (InSydney())
	{
		// Sandstone ground with the harbour cut into it. The water goes on past the edge of the map.
		const double Edge = 636 * M, L = 2.2 * M + Noise(X, Y, 130) * .5 * M + Smooth(230 * M, 800 * M, Y) * 16 * M + Smooth(700 * M, 1500 * M, FMath::Sqrt(X * X + Y * Y)) * (Noise(X, Y, 420) + .5) * 30 * M;
		return FMath::Lerp(L, -7 * M, Smooth(0, 7 * M, FZvACity::Now().Dock(FMath::Clamp(X, -Edge, Edge), FMath::Clamp(Y, -Edge, Edge))));
	}
	if (InSeattle()) return 1.8 * M + Noise(X, Y, 170) * .6 * M + Smooth(300 * M, 900 * M, FMath::Sqrt(X * X + Y * Y)) * (Noise(X, Y, 260) + .5) * 24 * M;
	if (InMidtown()) return 1.5 * M + Noise(X, Y, 200) * .5 * M + Smooth(420 * M, 900 * M, FMath::Sqrt(X * X + Y * Y)) * (Noise(X, Y, 260) + .5) * 10 * M;
	if (InLondon())
	{
		// Flat city ground, with St Katharine Docks cut into it.
		const double L = 1.3 * M + Noise(X, Y, 140) * .8 * M + Smooth(260 * M, 700 * M, FMath::Sqrt(X * X + Y * Y)) * (Noise(X, Y, 260) + .5) * 14 * M;
		return FMath::Lerp(L, -5 * M, Smooth(0, 5 * M, FZvACity::Now().Dock(X, Y)));
	}
	if (InMoscow())
	{
		// Level streets, and the low hill the Kremlin stands on.
		const double Hill = FMath::Max(FMath::Abs(X + 120 * M) - 105 * M, FMath::Abs(Y + 185 * M) - 88 * M);
		return 1.6 * M + Noise(X, Y, 150) * .7 * M + 5 * M * (1 - Smooth(0, 24 * M, Hill)) + Smooth(280 * M, 800 * M, FMath::Sqrt(X * X + Y * Y)) * (Noise(X, Y, 260) + .5) * 12 * M;
	}
	if (InPanama())
	{
		// Level ground by the road, with one high bank beside it at the west end of the bridge. Pasture to the south-west, rising forest beyond.
		const double Out = FMath::Max(FMath::Abs(Y), FMath::Abs(X) - 230 * M), R = FMath::Sqrt(X * X + Y * Y);
		const double Bank = FVector2D((X + 66 * M) / 1.5, Y + 40 * M).Size();
		return 9 * M * (1 - Smooth(9 * M, 29 * M, Bank)) + Smooth(60 * M, 260 * M, Out) * (Noise(X, Y, 170) * 8 + 3 + Noise(X, Y, 60) * 2.5) * M + Smooth(520 * M, 1500 * M, R) * (Noise(X, Y, 400) + .6) * 130 * M;
	}
	if (InPass())
	{
		// A road through a gap: it climbs to the middle from both ends, between walls with limestone towers on them.
		const double D = FMath::Abs(X - PassX(Y)), Ay = FMath::Abs(Y), Floor = (34 + 30 * Smooth(70 * M, 300 * M, Ay)) * M;
		const double Wall = Smooth(Floor, Floor + 95 * M, D), Ridge = 1 - FMath::Abs(Noise(X + 5000, Y * .8 + 2000, 170)) * 1.8;
		double V = 30 * M * (1 - Smooth(0, 380 * M, Ay)) + Noise(X, Y, 70) * 1.6 * M * Smooth(7 * M, 20 * M, D);
		V += Wall * ((46 + 34 * Ridge) * M + Noise(X, Y, 48) * 13 * M + Noise(X, Y, 21) * 5 * M);
		V += Smooth(Floor + 60 * M, Floor + 130 * M, D) * Smooth(.10, .26, Noise(X + 900, Y - 1700, 74)) * 58 * M;
		return V + Smooth(330 * M, 1400 * M, D) * (60 + 130 * Ridge) * M;
	}
	if (InValley())
	{
		// Flat by the river, then a mountain wall on each side, broken by side valleys.
		const double D = X - StreamX(Y), East = Smooth(335 * M, 640 * M, D), West = Smooth(135 * M, 430 * M, -D), Wall = East + West;
		const double Ridge = 1 - FMath::Abs(Noise(X * .8 + 9000, Y + 4000, 190)) * 1.9;
		double V = Noise(X + 7000, Y - 3000, 210) * (D > 0 ? .8 : 3.) * M + 2.5 * M;
		V += Wall * ((62 + 78 * Ridge) * M + Noise(X, Y, 62) * 22 * M + Noise(X, Y, 27) * 7 * M);
		return V + Smooth(640 * M, 1500 * M, FMath::Abs(D)) * (120 + 90 * Ridge) * M;
	}
	const double Edge = FMath::Max(FMath::Abs(X), FMath::Abs(Y)), Wild = Smooth(225 * M, 330 * M, Edge);
	double H = Noise(X + 7000, Y - 3000, 210) * 5.5 * M;
	H += Wild * (Noise(X, Y, 150) * 17 * M + Noise(X, Y, 52) * 6 * M);
	// A cliff line south of town and a lower one to the north-east.
	H += Smooth(0, 8 * M, Y - (300 * M + 34 * M * FMath::Sin(X / (70 * M)))) * 14 * M;
	H += Smooth(0, 9 * M, (X * .5 - Y * .86) - (345 * M + 22 * M * FMath::Sin((X + Y) / (60 * M)))) * 10 * M;
	H += Smooth(600 * M, 1300 * M, FMath::Sqrt(X * X + Y * Y)) * (Noise(X, Y, 420) * .7 + Noise(X, Y, 150) * .3 + .45) * 130 * M;
	H *= Smooth(56 * M, 105 * M, FMath::Sqrt(X * X + Y * Y));
	const double Rg = FMath::Sqrt(FMath::Square(X - AZvAWorld::RangeX) + Y * Y);
	return H * Smooth(108 * M, 165 * M, Rg);
}

double AZvATerrain::PassX(double Y) { return 32 * M * FMath::Sin(Y / (105 * M)); }

double AZvATerrain::StreamX(double Y) const
{
	if (InPass()) return PassX(Y) + 23 * M;
	if (InDelta()) return 172 * M + 20 * M * FMath::Sin(Y / (120 * M));
	if (InPanama()) return 20 * M * FMath::Sin(Y / (110 * M));
	if (InValley()) return 24 * M * FMath::Sin(Y / (105 * M));
	return -160 * M + 11 * M * FMath::Sin(Y / (46 * M)) + Smooth(230 * M, 420 * M, FMath::Abs(Y)) * 46 * M * FMath::Sin(Y / (95 * M));
}

double AZvATerrain::StreamDistance(double X, double Y) const { return InIsland() || InAnLoc() || Dry() || (InPass() && Y < Spring) ? 1e9 : InMoscow() ? FMath::Abs(Y - 20 * M - 6 * M * FMath::Sin(X / (190 * M))) : InLondon() ? FMath::Abs(Y - 7 * M * FMath::Sin(X / (170 * M))) : FMath::Abs(X - StreamX(Y)); }

double AZvATerrain::StreamLevel(double Y) const
{
	return StreamLvl[FMath::Clamp(FMath::FloorToInt32((Y + Half) / Cell), 0, N - 1)];
}

double AZvATerrain::Shaped(double X, double Y) const
{
	double H = Raw(X, Y);
	if (Flat() || FMath::Abs(Y) < Half + 100 * M)
	{
		const double D = StreamDistance(X, Y), L = StreamLevel(Y);
		const double B = Broad();
		if (D < 17 * M * B) H = FMath::Lerp(L - 1.35 * M * B, FMath::Max(H, L + .9 * M), Smooth(5 * M * B, 14 * M * B, D));
	}
	for (const FLake& K : Lakes())
	{
		const double Dx = X - K.X, Dy = Y - K.Y, R = K.R * (1 + .14 * FMath::Sin(FMath::Atan2(Dy, Dx) * 3 + K.X));
		const double D = FMath::Sqrt(Dx * Dx + Dy * Dy);
		if (D > R * 1.6) continue;
		const double L = Raw(K.X, K.Y) - 1.5 * M;
		H = D < R ? L - .2 * M - 6.5 * M * (1 - FMath::Square(D / R)) : FMath::Lerp(L + .7 * M, H, Smooth(R, R * 1.6, D));
	}
	return H;
}

double AZvATerrain::CoarseAt(double X, double Y) const
{
	const double GX = (X + Half) / Cell, GY = (Y + Half) / Cell;
	const int32 I = FMath::FloorToInt32(GX), J = FMath::FloorToInt32(GY);
	if (I < 0 || J < 0 || I >= N || J >= N) return Raw(X, Y);
	const double U = GX - I, V = GY - J;
	const double A = Base[J * (N + 1) + I], B = Base[J * (N + 1) + I + 1], C = Base[(J + 1) * (N + 1) + I + 1], D = Base[(J + 1) * (N + 1) + I];
	return U >= V ? A + U * (B - A) + V * (C - B) : A + U * (C - D) + V * (D - A);
}

double AZvATerrain::HeightAt(double X, double Y) const
{
	const double H = CoarseAt(X, Y);
	const double GX = (X + Half) / Fine, GY = (Y + Half) / Fine;
	const int32 I = FMath::FloorToInt32(GX), J = FMath::FloorToInt32(GY);
	if (I < 0 || J < 0 || I >= FN || J >= FN || !Refined[(J / Sub) * N + I / Sub]) return H;
	const double U = GX - I, V = GY - J;
	return H + FMath::BiLerp((double)FineDig(I, J), (double)FineDig(I + 1, J), (double)FineDig(I, J + 1), (double)FineDig(I + 1, J + 1), U, V);
}

FVector AZvATerrain::NormalAt(double X, double Y) const
{
	const double E = 1.5 * M;
	return FVector(HeightAt(X - E, Y) - HeightAt(X + E, Y), HeightAt(X, Y - E) - HeightAt(X, Y + E), 2 * E).GetSafeNormal();
}

double AZvATerrain::WaterAt(double X, double Y) const
{
	const int32 I = FMath::FloorToInt32((X + Half) / Cell), J = FMath::FloorToInt32((Y + Half) / Cell);
	if (I < 0 || J < 0 || I >= N || J >= N) return NoWater;
	const double L = WaterLvl[J * N + I];
	return L > HeightAt(X, Y) + 5 ? L : NoWater;
}

EZvASurf AZvATerrain::SurfaceAt(const FVector& P) const
{
	if (WaterAt(P.X, P.Y) > NoWater) return IceTop(P.X, P.Y) > NoWater ? EZvASurf::Snow : EZvASurf::Water;
	const int32 I = FMath::FloorToInt32((P.X + Half) / Cell), J = FMath::FloorToInt32((P.Y + Half) / Cell);
	if (I < 0 || J < 0 || I >= N || J >= N) return EZvASurf::Grass;
	const int32 A = FMath::Clamp(FMath::FloorToInt32((P.X + Half) / PaveCell), 0, PaveN - 1), B = FMath::Clamp(FMath::FloorToInt32((P.Y + Half) / PaveCell), 0, PaveN - 1);
	return Paved[B * PaveN + A] ? EZvASurf::Cement : (EZvASurf)CellSurf[J * N + I];
}

bool AZvATerrain::IsImpassable(double X, double Y) const
{
	const double W = WaterAt(X, Y);
	return (W > NoWater && W - HeightAt(X, Y) > 1.9 * M) || NormalAt(X, Y).Z < .62;
}

int32 AZvATerrain::AddInst(UInstancedStaticMeshComponent* C, const FTransform& T, const FLinearColor& Col, float Heat, float Pattern)
{
	const int32 I = C->AddInstance(T, true);
	const float D[] = {Col.R, Col.G, Col.B, Heat, 0.f, Pattern};
	C->SetCustomData(I, MakeArrayView(D), false);
	return I;
}

void AZvATerrain::Generate()
{
	// The stream only ever steps down as it runs south.
	double Lvl = 1e9;
	StreamLvl.SetNum(N);
	for (int32 j = 0; j < N; ++j)
	{
		const double Y = -Half + (j + .5) * Cell;
		if (InPass() && Y < Spring) { StreamLvl[j] = 0; continue; }
		if (InDelta()) { StreamLvl[j] = -.9 * M; continue; }
		if (InPanama()) { StreamLvl[j] = -3.2 * M; continue; }
		if (Flat()) { StreamLvl[j] = -1 * M; continue; }
		if (InIsland() || InAnLoc() || Dry()) { StreamLvl[j] = 0; continue; }
		StreamLvl[j] = Lvl = FMath::Min(Lvl, FMath::FloorToDouble((Raw(StreamX(Y), Y) - 2.0 * M) / (1.2 * M)) * 1.2 * M);
	}
	Base.SetNum((N + 1) * (N + 1));
	for (int32 j = 0; j <= N; ++j) for (int32 i = 0; i <= N; ++i) Base[j * (N + 1) + i] = Shaped(-Half + i * Cell, -Half + j * Cell);
	Dig.Init(0, (FN + 1) * (FN + 1));
	Refined.Init(false, N * N);
	Paved.Init(false, PaveN * PaveN);
	WaterLvl.Init(NoWater, N * N);
	CellSurf.Init(0, N * N);
	for (int32 j = 0; j < N; ++j)
		for (int32 i = 0; i < N; ++i)
		{
			const double X = -Half + (i + .5) * Cell, Y = -Half + (j + .5) * Cell, H = CoarseAt(X, Y);
			double L = NoWater;
			if (StreamDistance(X, Y) < 15 * M * Broad()) L = StreamLvl[j];
			for (const FLake& K : Lakes()) if (FVector2D(X - K.X, Y - K.Y).Size() < K.R * 1.25) L = Raw(K.X, K.Y) - 1.5 * M;
			const bool bRiver = L > NoWater;
			if (InDelta() && !bRiver) L = Delta(X, Y).Water;
			if (InIsland() && Inland(X, Y) < 30 * M) L = 0;
			if ((InLondon() || InCapitol() || InSydney()) && !bRiver && Raw(X, Y) < -1 * M) L = -1 * M; // the docks
			WaterLvl[j * N + i] = L;
			const double Slope = FVector2D(CoarseAt(X + Cell, Y) - CoarseAt(X - Cell, Y), CoarseAt(X, Y + Cell) - CoarseAt(X, Y - Cell)).Size() / (2 * Cell);
			EZvASurf S = Noise(X, Y, 60) + Noise(X, Y, 19) * .4 > .02 ? EZvASurf::Grass : EZvASurf::Dirt;
			if (InPass()) S = FMath::Abs(X - PassX(Y)) < 5 * M ? EZvASurf::Dirt : Noise(X, Y, 40) > .32 ? EZvASurf::Dirt : EZvASurf::Grass;
			else if (InDelta()) S = L > NoWater || CampEdge(X, Y) < 9 * M || (X < 0 && X > -236 * M && FMath::Abs(Y) < 5 * M) || Noise(X, Y, 34) > .3 ? EZvASurf::Dirt : EZvASurf::Grass;
			else if (InAnLoc()) S = FMath::Abs(X) < 130 * M && FMath::Abs(Y + 15 * M) < 142 * M ? (Noise(X, Y, 30) > .22 ? EZvASurf::Grass : EZvASurf::Dirt) : Noise(X, Y, 46) > .2 ? EZvASurf::Dirt : EZvASurf::Grass;
			else if (InMoscow()) S = EZvASurf::Snow;
			else if (InGiza()) S = Noise(X, Y, 42) + Noise(X, Y, 14) * .4 > .44 ? EZvASurf::Rock : X > 236 * M ? EZvASurf::Dirt : EZvASurf::Sand;
			else if (InWall()) S = FMath::Abs(Y - WallY(X)) < 7 * M || Noise(X, Y, 36) > .2 ? EZvASurf::Dirt : EZvASurf::Grass;
			else if (InTibet()) S = H > 27 * M + Noise(X, Y, 40) * 9 * M ? EZvASurf::Snow : Noise(X, Y, 40) + Noise(X, Y, 13) * .5 > .02 ? EZvASurf::Dirt : EZvASurf::Grass;
			else if (InSydney()) S = L > NoWater || Noise(X, Y, 34) > .3 ? EZvASurf::Dirt : EZvASurf::Grass;
			else if (InSeattle()) S = X > -145 * M && X < 62 * M && FMath::Abs(Y) < 105 * M && Noise(X, Y, 30) < .25 ? EZvASurf::Grass : EZvASurf::Dirt;
			else if (InCapitol()) S = Noise(X, Y, 50) + Noise(X, Y, 15) * .4 > .42 ? EZvASurf::Dirt : EZvASurf::Grass;
			else if (InMidtown()) S = X > -66 * M && X < 20 * M && FMath::Abs(Y) < 38 * M ? EZvASurf::Grass : EZvASurf::Dirt;
			else if (InSuburb()) S = Noise(X, Y, 44) + Noise(X, Y, 13) * .5 > .24 ? EZvASurf::Dirt : EZvASurf::Grass;
			else if (InLondon()) S = L > NoWater || Noise(X, Y, 38) > (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) < 290 * M ? -.38 : .1) ? EZvASurf::Dirt : EZvASurf::Grass;
			else if (InPanama()) S = Noise(X, Y, 46) > .24 ? EZvASurf::Dirt : EZvASurf::Grass;
			else if (InIsland()) S = L > NoWater && H < 1.7 * M ? EZvASurf::Sand : (FMath::Abs(Y + 20 * M) < 66 * M && X < 290 * M ? Noise(X, Y, 44) > -.12 : Noise(X, Y, 44) > .34) ? EZvASurf::Dirt : EZvASurf::Grass;
			else if (InValley() ? H > 104 * M + Noise(X, Y, 50) * 30 * M : Y < -165 * M + Noise(X, Y, 90) * 60 * M) S = EZvASurf::Snow;
			if (!InValley() && !Plain() && FVector2D(X - AZvAWorld::RangeX, Y).Size() < 112 * M) S = EZvASurf::Dirt;
			if (L > NoWater && H < L + 1.0 * M && !InMoscow() && (bRiver || !(InDelta() || InIsland() || InLondon() || InSydney()))) S = EZvASurf::Sand;
			if (Slope > (InValley() ? .58 : Plain() ? 1.05 : .72)) S = EZvASurf::Rock;
			CellSurf[j * N + i] = (uint8)S;
		}

	UMaterialInterface* Inst = ZvAMaterial(TEXT("M_Inst"));
	TileIsm = FZvAInstances::MakeComponent(this, ZvACube(), Inst, false, false);
	FZvASoup Disc;
	Disc.Frustum(FVector(0, 0, -14), FVector(0, 0, 5), 100, 84, 8, FLinearColor::White);
	DecalIsm = FZvAInstances::MakeComponent(this, Disc.Build(this, Inst), Inst, false, false);

	UMaterialInterface* Vert = ZvAMaterial(TEXT("M_Vert"));
	const int32 C = N / ChunkCells;
	for (int32 y = 0; y < C; ++y)
		for (int32 x = 0; x < C; ++x)
		{
			UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(this);
			P->SetupAttachment(RootComponent);
			P->bUseAsyncCooking = true;
			P->SetCollisionProfileName(TEXT("BlockAll"));
			P->SetCastShadow(true);
			P->SetMaterial(0, Vert);
			P->RegisterComponent();
			Chunks.Add(P);
			BuildChunk(x, y);
		}
	BuildFar();
	BuildWater();
	if (InMoscow()) BuildIce();
	BuildPlants();
}

FLinearColor AZvATerrain::SurfColor(EZvASurf S, int32 X, int32 Y) const
{
	const float J = .9f + .2f * FMath::Frac(FMath::Sin(X * 12.9898f + Y * 78.233f) * 43758.547f);
	switch (S)
	{
	case EZvASurf::Grass: if (InDelta()) return FLinearColor(.085f, .135f, .045f) * J;
		if (InIsland()) return FLinearColor(.135f, .165f, .060f) * J;
		if (InPass()) return FLinearColor(.062f, .100f, .040f) * J;
		if (InAnLoc()) return FLinearColor(.105f, .135f, .050f) * J;
		if (InPanama()) return FLinearColor(.090f, .140f, .045f) * J;
		if (InLondon() || InSydney() || InSeattle()) return FLinearColor(.100f, .135f, .065f) * J;
		if (InTibet()) return FLinearColor(.150f, .135f, .075f) * J;
		if (InWall()) return FLinearColor(.115f, .130f, .055f) * J;
		return FLinearColor(.165f, .19f, .095f) * J;
	case EZvASurf::Sand: return FLinearColor(.40f, .33f, .22f) * J;
	case EZvASurf::Rock: return FLinearColor(.215f, .20f, .185f) * J;
	case EZvASurf::Snow: return FLinearColor(.62f, .66f, .72f) * (.95f + .05f * J);
	default: return (InMidtown() || InSeattle() ? FLinearColor(.175f, .172f, .165f) : InSydney() ? FLinearColor(.250f, .195f, .130f) : InTibet() ? FLinearColor(.205f, .170f, .130f) : InGiza() ? FLinearColor(.300f, .230f, .145f) : InLondon() ? FLinearColor(.165f, .150f, .130f) : InAnLoc() ? FLinearColor(.270f, .105f, .055f) : InDelta() ? FLinearColor(.155f, .105f, .062f) : InIsland() ? FLinearColor(.255f, .165f, .105f) : InPass() ? FLinearColor(.205f, .108f, .062f) : FLinearColor(.24f, .185f, .125f)) * J;
	}
}

void AZvATerrain::BuildChunk(int32 CX, int32 CY)
{
	FZvATimer Timer(TEXT("ground chunk"));
	TArray<FVector> V, Nm;
	TArray<int32> Ix;
	TArray<FVector2D> Uv;
	TArray<FLinearColor> Cl;
	auto Tri = [&](const FVector& A, const FVector& B, const FVector& C, const FLinearColor& Col)
	{
		FVector Nn = (B - C) ^ (A - C);
		const bool bUp = Nn.Z > 0;
		Nn = (bUp ? Nn : -Nn).GetSafeNormal();
		for (const FVector& P : {A, bUp ? B : C, bUp ? C : B}) { Ix.Add(V.Num()); V.Add(P); Nm.Add(Nn); Uv.Add(FVector2D::ZeroVector); Cl.Add(Col); }
	};
	for (int32 j = CY * ChunkCells; j < (CY + 1) * ChunkCells; ++j)
		for (int32 i = CX * ChunkCells; i < (CX + 1) * ChunkCells; ++i)
		{
			const EZvASurf S = (EZvASurf)CellSurf[j * N + i];
			if (!Refined[j * N + i])
			{
				auto P = [&](int32 a, int32 b) { return FVector(-Half + a * Cell, -Half + b * Cell, Base[b * (N + 1) + a]); };
				Tri(P(i, j), P(i + 1, j), P(i + 1, j + 1), SurfColor(S, i * 2, j));
				Tri(P(i, j), P(i + 1, j + 1), P(i, j + 1), SurfColor(S, i * 2 + 1, j));
				continue;
			}
			for (int32 b = j * Sub; b < (j + 1) * Sub; ++b)
				for (int32 a = i * Sub; a < (i + 1) * Sub; ++a)
				{
					auto P = [&](int32 x, int32 y)
					{
						// Nudge inside the cell so the coarse lookup never slips to a neighbour.
						const double X = -Half + x * Fine, Y = -Half + y * Fine;
						const double IX = FMath::Clamp(X, -Half + i * Cell + .01, -Half + (i + 1) * Cell - .01), IY = FMath::Clamp(Y, -Half + j * Cell + .01, -Half + (j + 1) * Cell - .01);
						return FVector(X, Y, CoarseAt(IX, IY) + FineDig(x, y));
					};
					const float D = (FineDig(a, b) + FineDig(a + 1, b) + FineDig(a, b + 1) + FineDig(a + 1, b + 1)) / 4;
					// Topsoil gives way to darker earth, then burnt earth at the bottom.
					FLinearColor Top = SurfColor(S, a, b), Soil = S == EZvASurf::Sand ? FLinearColor(.25f, .19f, .12f) : S == EZvASurf::Rock ? FLinearColor(.13f, .125f, .12f) : FLinearColor(.105f, .072f, .045f);
					const float K = FMath::Clamp(D < 0 ? -D / 55.f : D / 26.f, 0.f, 1.f);
					FLinearColor Col = FMath::Lerp(Top, D < 0 ? Soil : FMath::Lerp(Soil, Top, S == EZvASurf::Snow ? .55f : .25f), K);
					Col = FMath::Lerp(Col, FLinearColor(.03f, .027f, .025f), FMath::Clamp((-D - 110) / 130.f, 0.f, .75f)) * (.88f + .24f * FMath::Frac(FMath::Sin(a * 5.31f + b * 17.7f) * 9173.f));
					Col.A = 1 - K; // falling snow does not hide fresh craters
					Tri(P(a, b), P(a + 1, b), P(a + 1, b + 1), Col);
					Tri(P(a, b), P(a + 1, b + 1), P(a, b + 1), Col * .96f);
				}
		}
	FZvATimer Set(TEXT("ground mesh"));
	Chunks[CY * (N / ChunkCells) + CX]->CreateMeshSection_LinearColor(0, V, Ix, Nm, Uv, Cl, TArray<FProcMeshTangent>(), true, true);
}

void AZvATerrain::BuildFar()
{
	FZvASoup S, Sea;
	const int32 K = 96;
	const double Step = 60 * M, O = -K / 2 * Step;
	auto P = [&](int32 i, int32 j)
	{
		const double X = O + i * Step, Y = O + j * Step;
		// Tucked under the detailed ground where the two overlap.
		return FVector(X, Y, (InIsland() ? FMath::Max(Raw(X, Y), -5.) : InSydney() ? FMath::Max(Raw(X, Y), -105.) : Raw(X, Y)) - (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) < Half ? (InDelta() ? 7 : InIsland() ? 12 : 60) * M : 0));
	};
	for (int32 i = 0; i < K; ++i)
		for (int32 j = 0; j < K; ++j)
		{
			const FVector A = P(i, j), B = P(i + 1, j), C = P(i + 1, j + 1), D = P(i, j + 1);
			const EZvASurf Sf = InMoscow() || (InTibet() && A.Z > 30 * M) ? EZvASurf::Snow : InGiza() ? EZvASurf::Sand : (Plain() ? false : InValley() ? A.Z > 112 * M : A.Y < -170 * M || A.Z > 62 * M) ? EZvASurf::Snow : Noise(A.X, A.Y, 200) > 0 ? EZvASurf::Grass : EZvASurf::Dirt;
			if ((InIsland() || InSydney()) && Raw(A.X, A.Y) < 0 && Raw(B.X, B.Y) < 0 && Raw(C.X, C.Y) < 0 && Raw(D.X, D.Y) < 0)
			{
				const FLinearColor Deep = FLinearColor(.025f, .085f, .12f, 0) * Rng.FRandRange(.92f, 1.1f);
				Sea.Tri(A, B, C, A - FVector(0, 0, 1e6), Deep);
				Sea.Tri(A, C, D, A - FVector(0, 0, 1e6), Deep);
				continue;
			}
			S.Tri(A, B, C, A - FVector(0, 0, 1e6), SurfColor(Sf, i * 2, j));
			S.Tri(A, C, D, A - FVector(0, 0, 1e6), SurfColor(Sf, i * 2 + 1, j));
		}
	UStaticMeshComponent* T = NewObject<UStaticMeshComponent>(this);
	T->SetupAttachment(RootComponent);
	T->SetStaticMesh(S.Build(this, ZvAMaterial(TEXT("M_Vert"))));
	T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	T->SetCastShadow(false);
	T->RegisterComponent();
	if (Sea.Tris.IsEmpty()) return;
	UStaticMeshComponent* W = NewObject<UStaticMeshComponent>(this);
	W->SetupAttachment(RootComponent);
	W->SetStaticMesh(Sea.Build(this, ZvAMaterial(TEXT("M_Water"))));
	W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	W->SetCastShadow(false);
	W->RegisterComponent();
}

void AZvATerrain::BuildWater()
{
	FZvASoup S;
	auto Lv = [&](int32 i, int32 j) { return i < 0 || j < 0 || i >= N || j >= N ? NoWater : (double)WaterLvl[j * N + i]; };
	auto Wet = [&](int32 i, int32 j)
	{
		const double L = Lv(i, j);
		if (L <= NoWater) return false;
		return Base[j * (N + 1) + i] < L || Base[j * (N + 1) + i + 1] < L || Base[(j + 1) * (N + 1) + i] < L || Base[(j + 1) * (N + 1) + i + 1] < L;
	};
	for (int32 j = 0; j < N; ++j)
		for (int32 i = 0; i < N; ++i)
		{
			if (!Wet(i, j)) continue;
			const double L = Lv(i, j), X = -Half + i * Cell, Y = -Half + j * Cell;
			const float Deep = FMath::Clamp((float)((L - CoarseAt(X + Cell / 2, Y + Cell / 2)) / (4 * M)), 0.f, 1.f);
			const FLinearColor Col = FMath::Lerp(InMoscow() ? FLinearColor(.012f, .022f, .030f) : InDelta() ? FLinearColor(.075f, .115f, .085f) : InIsland() ? FLinearColor(.07f, .30f, .30f) : InSydney() ? FLinearColor(.030f, .105f, .140f) : InLondon() || InCapitol() ? FLinearColor(.095f, .125f, .105f) : FLinearColor(.12f, .25f, .24f), InLondon() ? FLinearColor(.040f, .055f, .048f) : FLinearColor(.025f, .085f, .12f), Deep) * Rng.FRandRange(.92f, 1.1f);
			FLinearColor C0 = Col, C1 = Col * 1.05f;
			C0.A = C1.A = !Flat() && StreamDistance(X + Cell / 2, Y + Cell / 2) < 15 * M * Broad() ? 1 : 0; // rivers flow, lakes do not
			const FVector A(X, Y, L), B(X + Cell, Y, L), C(X + Cell, Y + Cell, L), D(X, Y + Cell, L), In(X, Y, L - 1e5);
			S.Tri(A, B, C, In, C0);
			S.Tri(A, C, D, In, C1);
			const double Next = Lv(i, j + 1);
			if (Next > NoWater && Next < L - 10 && Wet(i, j + 1)) // little falls where the stream steps down
				S.Quad(D, C, C + FVector(0, 60, Next - L), D + FVector(0, 60, Next - L), FVector(X, Y, L - 100), FLinearColor(.62f, .70f, .72f));
		}
	UStaticMeshComponent* T = NewObject<UStaticMeshComponent>(this);
	T->SetupAttachment(RootComponent);
	T->SetStaticMesh(S.Build(this, ZvAMaterial(TEXT("M_Water"))));
	T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	T->SetCastShadow(false);
	T->RegisterComponent();
}

void AZvATerrain::Pave(const FVector2D& From, const FVector2D& To, double Width, double TileLen, const FLinearColor& Col)
{
	const FVector2D D = (To - From).GetSafeNormal(), S(-D.Y, D.X);
	const double Len = (To - From).Size();
	const int32 NL = FMath::RoundToInt32(Len / TileLen), NW = FMath::Max(1, FMath::RoundToInt32(Width / TileLen));
	const double TW = Width / NW;
	auto Bit = [](double V) { return FMath::Clamp(FMath::FloorToInt32((V + Half) / PaveCell), 0, PaveN - 1); };
	for (int32 a = 0; a < NL; ++a)
		for (int32 b = 0; b < NW; ++b)
		{
			const FVector2D P = From + D * ((a + .5) * TileLen) + S * ((b + .5) * TW - Width / 2);
			if (Paved[Bit(P.Y) * PaveN + Bit(P.X)] || StreamDistance(P.X, P.Y) < 15 * M * Broad() || WaterAt(P.X, P.Y) > NoWater) continue;
			const FQuat Q = FRotationMatrix::MakeFromZX(NormalAt(P.X, P.Y), FVector(D, 0)).ToQuat();
			const FVector C(P.X, P.Y, HeightAt(P.X, P.Y) - 8), Sz(TileLen + 6, TW + 6, 44);
			const FLinearColor K = Col * Rng.FRandRange(.88f, 1.1f);
			Tiles.Add({C, Sz, Q, K, AddInst(TileIsm, FTransform(Q, C, Sz / 100.0), K, .22f, 6), true, false});
			for (double x = -TileLen / 2 + 50; x < TileLen / 2; x += M)
				for (double y = -TW / 2 + 50; y < TW / 2; y += M) { const FVector2D G = P + D * x + S * y; Paved[Bit(G.Y) * PaveN + Bit(G.X)] = true; }
		}
}

void AZvATerrain::PaintMark(const FVector& P, const FVector& Size, double Yaw, const FLinearColor& Col)
{
	if (StreamDistance(P.X, P.Y) < 15 * M * Broad()) return;
	const FQuat Q = FRotationMatrix::MakeFromZX(NormalAt(P.X, P.Y), FRotator(0, Yaw, 0).Vector()).ToQuat();
	const FVector C(P.X, P.Y, HeightAt(P.X, P.Y) + P.Z);
	Tiles.Add({C, Size, Q, Col, AddInst(TileIsm, FTransform(Q, C, Size / 100.0), Col, .19f), true, true});
}

double AZvATerrain::DeepestDig() const { float D = 0; for (float V : Dig) D = FMath::Min(D, V); return -D; }

EZvASurf AZvATerrain::Crater(const FVector& P, EZvAWeapon W, float Scale)
{
	const EZvASurf S = SurfaceAt(P);
	FCraterSpec K = CraterFor(S, W);
	K.Depth *= Scale;
	K.Radius *= FMath::Sqrt(Scale);
	if (HasIce() && WaterAt(P.X, P.Y) > NoWater)
	{
		const EZvAPunch H = ZvASpec(W).Punch;
		BreakIce(P, H == EZvAPunch::Large ? 8.5 * M * FMath::Sqrt(Scale) : H == EZvAPunch::Medium ? 3.6 * M * FMath::Sqrt(Scale) : 1.1 * M, H == EZvAPunch::Small ? .09f : 1.f);
		return S;
	}
	if (K.Radius <= 0 || P.Size2D() < 22 * M) return S;
	AZvAGameMode* G = AZvAGameMode::Get(this);

	// Pavement breaks into slabs: gone in the middle, heaved up around the edge.
	for (FTile& T : Tiles)
	{
		const double D = FVector::Dist2D(T.P, P);
		if (!T.bAlive || D > K.Radius * 2.1 + 3 * M) continue;
		FVector Away = (T.P - P).GetSafeNormal2D();
		if (D < K.Radius + (T.bMark ? 1.5 * M : .6 * M))
		{
			T.bAlive = false;
			TileIsm->UpdateInstanceTransform(T.Inst, FTransform(FQuat::Identity, FVector(0, 0, -300000), FVector(.01)), true, true, true);
			if (T.bMark) continue;
			++TilesBroken;
			const int32 Np = ZvASpec(W).Punch == EZvAPunch::Large ? 4 : 3;
			for (int32 n = 0; n < Np; ++n)
				G->WorldGen->SpawnDebris(EZvAMat::Concrete, FTransform(FRotator(Rng.FRandRange(-30.f, 30.f), Rng.FRandRange(0.f, 360.f), 0), T.P + FVector(Rng.FRandRange(-150.f, 150.f), Rng.FRandRange(-150.f, 150.f), 60)),
					FVector(Rng.FRandRange(90.f, 210.f), Rng.FRandRange(70.f, 160.f), 34), (Away * Rng.FRandRange(.3f, 1.f) + FVector(0, 0, Rng.FRandRange(.6f, 1.3f))) * (ZvASpec(W).Punch == EZvAPunch::Large ? 1250 : 620), T.Col * 1.35f);
		}
		else if (!T.bMark)
		{
			const double F = 1 - (D - K.Radius) / (K.Radius * 1.1 + 3 * M);
			T.Q = FQuat(FVector::UpVector ^ Away, -FMath::DegreesToRadians(F * Rng.FRandRange(8.f, 26.f))) * T.Q;
			T.P.Z += F * 42;
			T.Col *= .82f;
			TileIsm->UpdateInstanceTransform(T.Inst, FTransform(T.Q, T.P, T.Size / 100.0), true, true, true);
			const float C[] = {T.Col.R, T.Col.G, T.Col.B, .32f, 0.f, 6.f};
			TileIsm->SetCustomData(T.Inst, MakeArrayView(C), true);
		}
	}

	const int32 CI = FMath::RoundToInt32((P.X + Half) / Fine), CJ = FMath::RoundToInt32((P.Y + Half) / Fine), R = FMath::CeilToInt32(K.Radius * 1.5 / Fine);
	TSet<int32> Dirty;
	for (int32 j = FMath::Max(1, CJ - R); j <= FMath::Min(FN - 1, CJ + R); ++j)
		for (int32 i = FMath::Max(1, CI - R); i <= FMath::Min(FN - 1, CI + R); ++i)
		{
			const double T = FVector2D(-Half + i * Fine - P.X, -Half + j * Fine - P.Y).Size() / K.Radius * Rng.FRandRange(.9f, 1.1f);
			if (T >= 1.5) continue;
			float& D = Dig[j * (FN + 1) + i];
			// Hits on an old crater deepen it less and less.
			if (T < 1) D = FMath::Max(D - K.Depth * (1 - T * T) * FMath::Clamp(1 + D / (K.Depth * 2.2), .15, 1.0), -5.0 * M);
			else D += K.Depth * .24 * FMath::Sin((1.5 - T) * 2 * UE_DOUBLE_PI / 2) * (D < -20 ? .3 : 1);
			for (int32 b = (j - 1) / Sub; b <= j / Sub; ++b)
				for (int32 a = (i - 1) / Sub; a <= i / Sub; ++a)
					if (a < N && b < N) { Refined[b * N + a] = true; Dirty.Add((b / ChunkCells) * (N / ChunkCells) + a / ChunkCells); }
		}
	for (int32 C : Dirty) BuildChunk(C % (N / ChunkCells), C / (N / ChunkCells));
	++CratersDug;
	G->WorldGen->TerrainChanged(P, K.Radius * 1.5);
	return S;
}

void AZvATerrain::Trench(const FVector2D& A, const FVector2D& B, double HalfWide, double Depth)
{
	const FVector2D Dir = (B - A).GetSafeNormal();
	const double Long = FVector2D::Distance(A, B), Out = HalfWide + 180;
	auto At = [](double V) { return FMath::RoundToInt32((V + Half) / Fine); };
	TSet<int32> Dirty;
	for (int32 j = FMath::Max(1, At(FMath::Min(A.Y, B.Y) - Out)); j <= FMath::Min(FN - 1, At(FMath::Max(A.Y, B.Y) + Out)); ++j)
		for (int32 i = FMath::Max(1, At(FMath::Min(A.X, B.X) - Out)); i <= FMath::Min(FN - 1, At(FMath::Max(A.X, B.X) + Out)); ++i)
		{
			const FVector2D D = FVector2D(-Half + i * Fine, -Half + j * Fine) - A;
			const double L = D | Dir, S = FMath::Abs(D ^ Dir);
			if (L < 0 || L > Long || S > Out) continue;
			float& Z = Dig[j * (FN + 1) + i];
			if (S < HalfWide) Z = FMath::Min((double)Z, -Depth * FMath::Clamp((HalfWide - S) / (HalfWide * .55), .12, 1.) * FMath::Clamp(FMath::Min(L, Long - L) / 150, .15, 1.));
			else Z += 34 * (1 - (S - HalfWide) / 180) * Rng.FRandRange(.6f, 1.2f);
			for (int32 b = (j - 1) / Sub; b <= j / Sub; ++b)
				for (int32 a = (i - 1) / Sub; a <= i / Sub; ++a)
					if (a < N && b < N) { Refined[b * N + a] = true; Dirty.Add((b / ChunkCells) * (N / ChunkCells) + a / ChunkCells); }
		}
	for (int32 C : Dirty) BuildChunk(C % (N / ChunkCells), C / (N / ChunkCells));
	for (double s = 0; s < Long; s += 8 * M) AZvAGameMode::Get(this)->WorldGen->TerrainChanged(FVector(A + Dir * s, 0), 6 * M);
}

void AZvATerrain::Decal(const FVector& P, double Radius, const FLinearColor& Col, float Heat)
{
	const double W = WaterAt(P.X, P.Y), Top = IceTop(P.X, P.Y);
	if (W > NoWater && Top <= NoWater) return;
	const FQuat Q = FRotationMatrix::MakeFromZX(Top > NoWater ? FVector::UpVector : NormalAt(P.X, P.Y), FMath::VRand()).ToQuat();
	const bool bPaved = SurfaceAt(P) == EZvASurf::Cement;
	const FTransform T(Q, FVector(P.X, P.Y, FMath::Max(HeightAt(P.X, P.Y), Top) + (bPaved ? 17 : 5) + NextDecal % 9), FVector(Radius / 100, Radius / 100 * Rng.FRandRange(.65f, 1.f), 1));
	const float D[] = {Col.R, Col.G, Col.B, Heat, 0.f, 0.f};
	int32 I = NextDecal % MaxDecals;
	if (NextDecal < MaxDecals) I = DecalIsm->AddInstance(T, true);
	else DecalIsm->UpdateInstanceTransform(I, T, true, true, true);
	DecalIsm->SetCustomData(I, MakeArrayView(D), true);
	++NextDecal;
}

void AZvATerrain::BuildPlants()
{
	UMaterialInterface* Inst = ZvAMaterial(TEXT("M_Prop"));
	const FLinearColor W = FLinearColor::White;
	FZvASoup S[NumPlants];
	PlantCol[DeadTree] = FLinearColor(.17f, .125f, .095f); PlantCol[Pine] = FLinearColor(.075f, .125f, .06f); PlantCol[Boulder] = FLinearColor(.24f, .225f, .21f); PlantCol[Bush] = FLinearColor(.125f, .165f, .06f);
	if (Jungle()) { PlantCol[DeadTree] = FLinearColor(.10f, .17f, .05f); PlantCol[Pine] = FLinearColor(.045f, .115f, .035f); PlantCol[Bush] = FLinearColor(.07f, .15f, .035f); }
	FLinearColor Own;
	// A model, or the plain shape it replaces if its file is missing.
	auto Use = [&](int32 Kind, const TCHAR* Name, double Down) { if (!S[Kind].Model(Name, FTransform(FVector(0, 0, -Down)), &Own)) return false; if (!Jungle() || Kind == Boulder || Kind >= StreetLight) PlantCol[Kind] = Own; return true; };
	if (Jungle())
	{
		// Jungle instead: a palm, and a tall tree with a spreading crown.
		S[DeadTree].Frustum(FVector(0, 0, -50), FVector(70, 0, 620), 20, 12, 5, W);
		for (int32 k = 0; k < 7; ++k)
		{
			const double A = k * 2 * UE_DOUBLE_PI / 7, Cs = FMath::Cos(A), Sn = FMath::Sin(A);
			const FVector Top(70, 0, 620), Mid = Top + FVector(Cs * 170, Sn * 170, 60), Tip = Top + FVector(Cs * 330, Sn * 330, -90), Side(-Sn * 48, Cs * 48, -14), In = Top - FVector(0, 0, 900);
			S[DeadTree].Quad(Top, Mid + Side, Tip, Mid - Side, In, W);
			S[DeadTree].Quad(Top, Mid + Side, Tip, Mid - Side, Top + FVector(0, 0, 900), W);
		}
		S[Pine].Frustum(FVector(0, 0, -50), FVector(20, 10, 640), 34, 17, 5, W);
		S[Pine].Ico(FVector(20, 10, 720), 270, 1, W, .25, 5);
		S[Pine].Ico(FVector(190, 60, 620), 175, 1, W, .25, 8);
		S[Pine].Ico(FVector(-150, -90, 600), 190, 1, W, .25, 3);
	}
	else
	{
	if (!Use(DeadTree, TEXT("tree_dead"), 25))
	{
	S[DeadTree].Frustum(FVector(0, 0, -50), FVector(0, 0, 620), 26, 9, 5, W);
	S[DeadTree].Frustum(FVector(0, 0, 330), FVector(190, 40, 560), 11, 4, 4, W);
	S[DeadTree].Frustum(FVector(0, 0, 420), FVector(-130, 110, 640), 10, 3, 4, W);
	S[DeadTree].Frustum(FVector(0, 0, 260), FVector(-60, -170, 440), 10, 3, 4, W);
	}
	if (!Use(Pine, TEXT("tree_pine"), 25))
	{
	S[Pine].Frustum(FVector(0, 0, -50), FVector(0, 0, 200), 24, 20, 5, W);
	for (int32 k = 0; k < 3; ++k) S[Pine].Frustum(FVector(0, 0, 150 + k * 190), FVector(0, 0, 470 + k * 190), 230 - k * 60, 8, 6, W);
	}
	}
	if (!Use(Boulder, TEXT("boulder"), 45)) S[Boulder].Ico(FVector::ZeroVector, 100, 1, W, .22, 4);
	if (!Use(Bush, TEXT("bush"), 18)) { S[Bush].Ico(FVector(0, 0, 40), 80, 1, W, .3, 9); S[Bush].Ico(FVector(70, 30, 25), 50, 0, W, .2, 3); }
	if (!Use(StreetLight, TEXT("streetlight"), 10)) S[StreetLight].Frustum(FVector(0, 0, -20), FVector(0, 0, 700), 14, 8, 5, W);
	if (!Use(WaterTower, TEXT("water_tower"), 20)) S[WaterTower].Frustum(FVector(0, 0, 700), FVector(0, 0, 1400), 250, 250, 8, W);
	Shapes.Reset();
	auto Add = [&](int32 Kind, const FZvASoup& Body, float Share, const FLinearColor& Tint) { Shapes.Add({Kind, Tint, Share, FZvAInstances::MakeComponent(this, Body.Build(this, Inst), Inst, true, false)}); };
	for (int32 k = 0; k < NumPlants; ++k) Add(k, S[k], 1, W);
	// More looks for each kind. Bark is a share of the leaf colour, because the copy's colour goes over everything.
	const FLinearColor Bark(1, .55f, .62f);
	using FDraw = TFunctionRef<void(FZvASoup&)>;
	auto Look = [&](int32 Kind, float Share, const FLinearColor& Tint, FDraw Draw) { FZvASoup B; Draw(B); Add(Kind, B, Share, Tint); };
	auto Blade = [&](FZvASoup& B, double Turn, double Out, double High, double Wd, double Droop)
	{
		const double Cs = FMath::Cos(Turn), Sn = FMath::Sin(Turn);
		const FVector Foot(Cs * 6, Sn * 6, -8), Mid(Cs * Out * .5, Sn * Out * .5, High), Tip(Cs * Out, Sn * Out, High - Droop), Side(-Sn * Wd, Cs * Wd, 0);
		B.Quad(Foot, Mid + Side, Tip, Mid - Side, Mid - FVector(0, 0, 900), W);
		B.Quad(Foot, Mid + Side, Tip, Mid - Side, Mid + FVector(0, 0, 900), W * .7f);
	};
	if (Jungle())
	{
		Look(DeadTree, .7f, FLinearColor(1.1f, 1.05f, .9f), [&](FZvASoup& B) // banana: short, with a few broad leaves
		{
			B.Frustum(FVector(0, 0, -30), FVector(10, 0, 190), 15, 9, 5, W * .8f);
			for (int32 k = 0; k < 6; ++k) { FZvASoup L; Blade(L, k * 1.05, 230, 130, 40, 120); for (FZvASoup::FTri T : L.Tris) { T.A.Z += 170; T.B.Z += 170; T.C.Z += 170; B.Tris.Add(T); } }
		});
		Look(Pine, .5f, FLinearColor(1.5f, 1.25f, .9f), [&](FZvASoup& B) // a clump of bamboo
		{
			for (int32 k = 0; k < 7; ++k)
			{
				const double A = k * .9, R = 20 + 14 * (k % 3), H = 560 + 60 * (k % 4);
				const FVector Foot(FMath::Cos(A) * R, FMath::Sin(A) * R, -30), Top(FMath::Cos(A) * R * 3.6, FMath::Sin(A) * R * 3.6, H);
				B.Frustum(Foot, Top, 7, 4, 4, W);
				B.Ico(Top - FVector(0, 0, 50), 62, 0, W * .85f, .3, k + 1);
			}
		});
	}
	else
	{
		Look(Pine, .7f, FLinearColor(1.35f, 1.2f, .85f), [&](FZvASoup& B) // broad and round
		{
			B.Frustum(FVector(0, 0, -40), FVector(8, 0, 330), 30, 17, 6, Bark);
			B.Frustum(FVector(4, 0, 220), FVector(130, 50, 400), 12, 6, 4, Bark);
			B.Ico(FVector(0, 0, 470), 215, 1, W, .2, 21); B.Ico(FVector(150, 60, 420), 140, 1, W * .92f, .2, 22); B.Ico(FVector(-130, -80, 430), 150, 1, W * .86f, .2, 23);
		});
		Look(Pine, .3f, FLinearColor(1.15f, 1.12f, .9f), [&](FZvASoup& B) // tall and narrow
		{
			B.Frustum(FVector(0, 0, -40), FVector(0, 0, 160), 20, 15, 5, Bark);
			B.Frustum(FVector(0, 0, 110), FVector(0, 0, 420), 42, 88, 6, W * .9f); B.Frustum(FVector(0, 0, 420), FVector(6, 4, 930), 88, 8, 6, W);
		});
		Look(Pine, .28f, FLinearColor(2.6f, 1.15f, .55f), [&](FZvASoup& B) // turned for autumn, half its leaves gone
		{
			const FLinearColor Dark(.45f, .5f, .65f);
			B.Frustum(FVector(0, 0, -40), FVector(-10, 6, 390), 20, 9, 5, Dark);
			B.Frustum(FVector(-6, 3, 230), FVector(-120, 60, 400), 9, 4, 4, Dark); B.Frustum(FVector(-7, 3, 270), FVector(110, -40, 430), 8, 3, 4, Dark);
			B.Ico(FVector(-10, 10, 470), 120, 1, W, .3, 31); B.Ico(FVector(-130, 70, 420), 74, 0, W * .85f, .25, 32); B.Ico(FVector(118, -44, 450), 82, 0, W * .9f, .25, 33);
		});
		Look(DeadTree, .35f, FLinearColor(.9f, .9f, .95f), [&](FZvASoup& B) // snapped off half way up
		{
			B.Frustum(FVector(0, 0, -40), FVector(12, 0, 210), 33, 22, 6, W);
			B.Frustum(FVector(4, 6, 205), FVector(20, 14, 290), 12, 1, 4, W * .9f); B.Frustum(FVector(20, -6, 205), FVector(14, -10, 250), 9, 1, 4, W * .9f);
			B.Frustum(FVector(8, 0, 130), FVector(-70, 40, 190), 9, 3, 4, W);
		});
		Look(DeadTree, .45f, FLinearColor(2.2f, 2.7f, 3.1f), [&](FZvASoup& B) // bare birch, pale and thin
		{
			B.Frustum(FVector(0, 0, -40), FVector(18, 8, 700), 13, 4, 5, W);
			for (int32 k = 0; k < 7; ++k) { const double A = k * 2.4, Z = 270 + k * 56, L = 150 - k * 12; B.Frustum(FVector(Z * .026, Z * .011, Z), FVector(FMath::Cos(A) * L, FMath::Sin(A) * L, Z + 105), 5, 1.5, 3, W * .6f); }
		});
	}
	Look(Bush, .7f, FLinearColor(1.5f, 1.3f, .8f), [&](FZvASoup& B) { for (int32 k = 0; k < 11; ++k) Blade(B, k * 2.4, 34 + 9 * (k % 4), 58 + 13 * (k % 3), 6, 14); }); // tall grass
	Look(Bush, .45f, FLinearColor(.9f, 1.15f, .85f), [&](FZvASoup& B) { for (int32 k = 0; k < 8; ++k) Blade(B, k * .785 + .2 * (k % 2), 88 + 14 * (k % 2), 52, 17, 34); }); // fern
	Look(Bush, .5f, FLinearColor(.85f, .9f, .8f), [&](FZvASoup& B) { B.Ico(FVector(0, 0, 32), 64, 1, W, .25, 41); B.Ico(FVector(82, 24, 26), 54, 1, W * .9f, .25, 42); B.Ico(FVector(-76, 36, 24), 50, 1, W * .84f, .25, 43); B.Ico(FVector(20, -70, 20), 44, 0, W, .25, 44); }); // low and spreading
	Look(Bush, .25f, FLinearColor(2.1f, 1.1f, 1.f), [&](FZvASoup& B) { for (int32 k = 0; k < 9; ++k) { const double A = k * 2.4; B.Frustum(FVector(0, 0, -10), FVector(FMath::Cos(A) * (40 + 5 * k), FMath::Sin(A) * (40 + 5 * k), 125 - 7 * k), 3.5, 1, 3, W * (k % 2 ? 1.f : .75f)); } }); // dry brush
	Look(Boulder, .6f, FLinearColor(1.05f, 1.f, .95f), [&](FZvASoup& B) { B.Hex({{-120, -70, -40}, {115, -85, -40}, {130, 60, -40}, {-95, 90, -40}, {-90, -50, 48}, {80, -62, 70}, {96, 44, 62}, {-66, 62, 40}}, W); B.Ico(FVector(125, 70, 6), 42, 0, W * .9f, .2, 51); }); // a slab
}

void AZvATerrain::Plant(int32 Kind, const FVector2D& P, double Scale, double Yaw)
{
	const bool bMade = Kind >= StreetLight;
	const EZvASurf S = SurfaceAt(FVector(P, 0));
	if (S == EZvASurf::Water || (!bMade && (S == EZvASurf::Cement || (S == EZvASurf::Rock && Kind != Boulder)))) return;
	FPlant T;
	T.P = FVector(P.X, P.Y, HeightAt(P.X, P.Y));
	T.Kind = Kind; T.Scale = Scale; T.Yaw = Yaw >= 0 ? Yaw : Rng.FRandRange(0.f, 360.f); T.State = 0; T.T = T.Delay = 0; T.Dir = FVector::ForwardVector;
	T.Hp = Kind == Bush ? 8 : Kind == Boulder ? 220 : Kind == WaterTower ? 420 : Kind == StreetLight ? 70 : 55 * Scale;
	T.Col = PlantCol[Kind];
	if (S == EZvASurf::Snow && Kind != DeadTree) T.Col = FMath::Lerp(T.Col, FLinearColor(.55f, .6f, .66f), .45f);
	if (!bMade) T.Col *= Rng.FRandRange(.8f, 1.2f); // made things take nothing from the dice, so the rest of the place stays as it was
	float All = 0;
	for (const FShape& X : Shapes) if (X.Kind == Kind) All += X.Share;
	float Pick = Kin.FRand() * All;
	T.Shape = Kind;
	for (int32 i = 0; i < Shapes.Num(); ++i) if (Shapes[i].Kind == Kind && (Pick -= Shapes[i].Share) <= 0) { T.Shape = i; break; }
	T.Wide = bMade ? 1 : Kin.FRandRange(.84f, 1.18f);
	T.Col = T.Col * Shapes[T.Shape].Tint;
	T.Inst = AddInst(Shapes[T.Shape].Ism, FTransform(FRotator(0, T.Yaw, 0), T.P, FVector(T.Scale * T.Wide, T.Scale * T.Wide, T.Scale)), T.Col, .2f);
	Plants.Add(T);
}

void AZvATerrain::SetPlant(FPlant& T, const FQuat& Lean)
{
	Shapes[T.Shape].Ism->UpdateInstanceTransform(T.Inst, FTransform(Lean * FRotator(0, T.Yaw, 0).Quaternion(), T.P, FVector(T.Scale * T.Wide, T.Scale * T.Wide, T.Scale)), true, true, true);
}

void AZvATerrain::BreakPlant(FPlant& T, const FVector& From, float Force)
{
	T.State = 3;
	++PlantsBroken;
	Shapes[T.Shape].Ism->UpdateInstanceTransform(T.Inst, FTransform(FQuat::Identity, FVector(0, 0, -300000), FVector(.01)), true, true, true);
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FVector Away = (T.P - From).GetSafeNormal2D();
	if (T.Kind == Bush || T.Kind == Pine) G->Fx->Leaves(T.P + FVector(0, 0, T.Kind == Pine ? 350 * T.Scale : 40), Away * Force * .5, T.Col, T.Kind == Pine ? 22 : 7);
	if (T.Kind == Boulder)
		for (int32 n = 0; n < 4; ++n) G->WorldGen->SpawnDebris(EZvAMat::Concrete, FTransform(FMath::VRand().Rotation(), T.P + FMath::VRand() * 60 + FVector(0, 0, 60)), FVector(70, 60, 50) * T.Scale, (Away + FVector(0, 0, .8)) * Force * .7 + FMath::VRand() * 200, T.Col);
	else if (T.Kind >= StreetLight)
	{
		const double High = T.Kind == WaterTower ? 1400 : 700;
		const FLinearColor C = T.Col;
		for (int32 n = 0; n < (T.Kind == WaterTower ? 8 : 3); ++n)
		{
			const bool bSheet = T.Kind == WaterTower && n < 4; // the tank tears into plates, the legs into bars
			G->WorldGen->SpawnDebris(EZvAMat::Metal, FTransform(FRotator(Rng.FRandRange(-50.f, 50.f), Rng.FRandRange(0.f, 360.f), 0), T.P + FMath::VRand() * (bSheet ? 180 : 60) + FVector(0, 0, High * (bSheet ? .75 : .12 + .2 * (n % 4)))), bSheet ? FVector(210, 190, 9) : FVector(18, 18, High * .24), (Away + FVector(0, 0, .5)) * Force * Rng.FRandRange(.4f, .9f), C);
		}
		if (T.Kind == WaterTower) G->Fx->Splash(T.P + FVector(0, 0, 60), 2.2f);
		Decal(T.P, T.Kind == WaterTower ? 420 : 60, FLinearColor(.07f, .065f, .06f), .2f);
	}
	else if (T.Kind != Bush)
	{
		for (int32 n = 0; n < 3; ++n)
			G->WorldGen->SpawnDebris(EZvAMat::Wood, FTransform(FRotator(Rng.FRandRange(-40.f, 40.f), Rng.FRandRange(0.f, 360.f), 0), T.P + FVector(0, 0, (90 + n * 170) * T.Scale)), FVector(28, 28, 165) * T.Scale, (Away + FVector(0, 0, .7)) * Force * Rng.FRandRange(.5f, 1.f), FLinearColor(.20f, .145f, .095f));
		Decal(T.P, 45 * T.Scale, FLinearColor(.27f, .19f, .11f), .3f); // the stump
	}
}

void AZvATerrain::BlastPlants(const FVector& P, EZvAWeapon W)
{
	const FZvAWeaponSpec& S = ZvASpec(W);
	const double Reach = S.Punch == EZvAPunch::Small ? 260 : S.LethalRadius * 1.9;
	for (FPlant& T : Plants)
	{
		const bool bTall = T.Kind <= Pine || T.Kind >= StreetLight;
		if (T.State >= 2 || FMath::Abs(T.P.X - P.X) > Reach || FMath::Abs(T.P.Y - P.Y) > Reach) continue;
		const double D = FVector::Dist2D(T.P, P);
		if (D > Reach) continue;
		T.Hp -= S.Damage * FMath::Square(1 - D / Reach);
		if (T.Hp <= 0 && (D < S.LethalRadius * .6 || !bTall)) BreakPlant(T, P, S.Throw * .7f);
		else if (T.State == 0 && bTall && S.Punch != EZvAPunch::Small && (T.Hp <= 0 || (T.Kind != WaterTower && D < S.LethalRadius * 1.5)))
		{
			// Too far to shatter: snapped at the root and thrown over, away from the blast.
			T.State = 1; if (UZvAAudio* Au = AZvAGameMode::Get(this)->Audio) Au->PlaySparse(T.Kind >= StreetLight ? TEXT("metal_bend") : TEXT("tree_fall"), 1.5f, .35f, Rng.FRandRange(.85f, 1.15f), T.Delay);
			T.T = 0;
			T.Delay = D / S.ShockSpeed;
			T.Dir = ((T.P - P).GetSafeNormal2D() + FMath::VRand() * .2).GetSafeNormal2D();
			if (T.Kind == Pine) AZvAGameMode::Get(this)->Fx->Leaves(T.P + FVector(0, 0, 300 * T.Scale), T.Dir * 500, T.Col, 6);
		}
		else if (T.State == 0 && T.Kind == Bush) { T.Col *= .4f; const float C[] = {T.Col.R, T.Col.G, T.Col.B, .4f, 0.f, 0.f}; Shapes[T.Shape].Ism->SetCustomData(T.Inst, MakeArrayView(C), true); }
	}
}

/** The ice is a sheet of 2 m squares just above the water, drawn in patches of 40 m so that only what changes is made again. */
static constexpr int32 IcePatch = 20, IceSide = PaveN / IcePatch, MaxTracks = 2600;
static int32 IceAt(double X, double Y)
{
	const int32 I = FMath::FloorToInt32((X + AZvATerrain::Half) / PaveCell), J = FMath::FloorToInt32((Y + AZvATerrain::Half) / PaveCell);
	return I < 0 || J < 0 || I >= PaveN || J >= PaveN ? -1 : J * PaveN + I;
}

double AZvATerrain::IceTop(double X, double Y) const
{
	if (Ice.IsEmpty()) return NoWater;
	const int32 I = IceAt(X, Y);
	if (I < 0 || Ice[I] < .5f) return NoWater;
	const double W = WaterAt(X, Y);
	return W > NoWater ? W + 22 : NoWater;
}

bool AZvATerrain::IsHole(double X, double Y) const
{
	if (Ice.IsEmpty() || IceTop(X, Y) > NoWater) return false;
	const double W = WaterAt(X, Y);
	return W > NoWater && W - HeightAt(X, Y) > 1.2 * M;
}

double AZvATerrain::LevelAt(double X, double Y) const
{
	const int32 I = FMath::FloorToInt32((X + Half) / Cell), J = FMath::FloorToInt32((Y + Half) / Cell);
	return I < 0 || J < 0 || I >= N || J >= N ? NoWater : WaterLvl[J * N + I];
}

void AZvATerrain::BuildIce()
{
	Ice.Init(0, PaveN * PaveN);
	IceMesh.SetNum(IceSide * IceSide);
	TSet<int32> Any;
	for (int32 j = 0; j < PaveN; ++j)
		for (int32 i = 0; i < PaveN; ++i)
			if (const double X = -Half + (i + .5) * PaveCell, Y = -Half + (j + .5) * PaveCell, L = LevelAt(X, Y); L > NoWater && FMath::Min(FMath::Min(HeightAt(X - 1 * M, Y - 1 * M), HeightAt(X + 1 * M, Y - 1 * M)), FMath::Min(HeightAt(X - 1 * M, Y + 1 * M), HeightAt(X + 1 * M, Y + 1 * M))) < L + 25)
			{ Ice[j * PaveN + i] = 1; Any.Add((j / IcePatch) * IceSide + i / IcePatch); }
	for (int32 K : Any)
	{
		UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(this);
		P->SetupAttachment(RootComponent);
		P->bUseAsyncCooking = true;
		P->SetCollisionProfileName(TEXT("BlockAll"));
		P->SetCastShadow(false);
		P->SetMaterial(0, ZvAMaterial(TEXT("M_Vert")));
		P->RegisterComponent();
		IceMesh[K] = P;
		DrawIce(K);
	}
}

void AZvATerrain::DrawIce(int32 K)
{
	UProceduralMeshComponent* Mesh = IceMesh[K];
	if (!Mesh) return;
	FZvATimer Timer(TEXT("ice patch"));
	TArray<FVector> V, Nm;
	TArray<int32> Ix;
	TArray<FVector2D> Uv;
	TArray<FLinearColor> Cl;
	const int32 I0 = K % IceSide * IcePatch, J0 = K / IceSide * IcePatch;
	auto Sheet = [&](int32 i, int32 j) { return i >= 0 && j >= 0 && i < PaveN && j < PaveN ? Ice[j * PaveN + i] : 1.f; };
	for (int32 j = J0; j < J0 + IcePatch; ++j)
		for (int32 i = I0; i < I0 + IcePatch; ++i)
		{
			const float T = Sheet(i, j);
			const double X = -Half + i * PaveCell, Y = -Half + j * PaveCell, W = T < .5f ? NoWater : LevelAt(X + PaveCell / 2, Y + PaveCell / 2);
			if (W <= NoWater) continue;
			// Wind has swept some of it bare. New and cracked ice is dark.
			const bool bEdge = Sheet(i + 1, j) < .5f || Sheet(i - 1, j) < .5f || Sheet(i, j + 1) < .5f || Sheet(i, j - 1) < .5f;
			const float Bare = (float)Smooth(-.05, .3, Noise(X * .5, Y * 1.6, 34)), J = .93f + .14f * FMath::Frac(FMath::Sin(i * 12.9898f + j * 78.233f) * 43758.547f);
			FLinearColor C = FMath::Lerp(FLinearColor(.56f, .61f, .68f), FLinearColor(.27f, .38f, .45f), Bare);
			C = FMath::Lerp(FLinearColor(.13f, .21f, .26f), C, FMath::Clamp((T - .5f) * 2, 0.f, 1.f) * (bEdge ? .6f : 1.f)) * J;
			C.A = 0;
			const double Z = W + 22;
			const FVector P[4] = {{X, Y, Z}, {X + PaveCell, Y, Z}, {X + PaveCell, Y + PaveCell, Z}, {X, Y + PaveCell, Z}};
			for (const int32 n : {0, 2, 1, 0, 3, 2}) { Ix.Add(V.Num()); V.Add(P[n]); Nm.Add(FVector::UpVector); Uv.Add(FVector2D::ZeroVector); Cl.Add(C); }
		}
	if (V.Num()) Mesh->CreateMeshSection_LinearColor(0, V, Ix, Nm, Uv, Cl, TArray<FProcMeshTangent>(), true, true);
	else Mesh->ClearAllMeshSections();
}

int32 AZvATerrain::BreakIce(const FVector& P, double Radius, float Harm)
{
	if (Ice.IsEmpty()) return 0;
	const int32 R = FMath::CeilToInt32(Radius * 1.7 / PaveCell), CI = FMath::FloorToInt32((P.X + Half) / PaveCell), CJ = FMath::FloorToInt32((P.Y + Half) / PaveCell);
	int32 Open = 0;
	for (int32 j = FMath::Max(0, CJ - R); j <= FMath::Min(PaveN - 1, CJ + R); ++j)
		for (int32 i = FMath::Max(0, CI - R); i <= FMath::Min(PaveN - 1, CI + R); ++i)
		{
			const int32 K = j * PaveN + i;
			const FVector2D C(-Half + (i + .5) * PaveCell, -Half + (j + .5) * PaveCell);
			const double T = (C - FVector2D(P)).Size() / Radius * Rng.FRandRange(.88f, 1.12f);
			if (Ice[K] <= 0 || (T >= 1.6 && !(i == CI && j == CJ))) continue;
			const float Was = Ice[K];
			Ice[K] = FMath::Max(0.f, Was - Harm * (T < 1 ? 1.f : .4f));
			if (Was >= 1) Thin.Add(K);
			Open += Was >= .5f && Ice[K] < .5f;
			IceDirty.Add((j / IcePatch) * IceSide + i / IcePatch);
		}
	if (!Open) return 0;
	IceOpened += Open;
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const double W = WaterAt(P.X, P.Y);
	const FVector At(P.X, P.Y, W > NoWater ? W : P.Z);
	const bool bBig = Radius > 6 * M;
	G->Fx->Splash(At, bBig ? 3.2f : 1.1f);
	G->Sound(G->Audio && G->Audio->Has(TEXT("ice_crack")) ? TEXT("ice_crack") : TEXT("splash"), bBig ? 1.f : .55f, Rng.FRandRange(.9f, 1.1f));
	for (int32 n = 0; n < (bBig ? 9 : 3); ++n)
	{
		const FVector Out = FRotator(0, Rng.FRandRange(0.f, 360.f), 0).Vector();
		G->WorldGen->SpawnDebris(EZvAMat::Concrete, FTransform(FRotator(Rng.FRandRange(-35.f, 35.f), Rng.FRandRange(0.f, 360.f), 0), At + Out * Radius * Rng.FRandRange(.3f, .9f) + FVector(0, 0, 70)),
			FVector(Rng.FRandRange(90.f, 230.f), Rng.FRandRange(70.f, 170.f), 24), (Out * .5 + FVector(0, 0, Rng.FRandRange(.7f, 1.3f))) * (bBig ? 900 : 480), FLinearColor(.50f, .62f, .70f));
	}
	for (int32 i = 0; i < TrackAt.Num(); ++i)
		if (FVector::DistSquared2D(TrackAt[i], P) < Radius * Radius) { TrackAt[i].Z = -3e5; TrackAt[i].X = 1e7; TrackIsm->UpdateInstanceTransform(i, FTransform(FQuat::Identity, FVector(0, 0, -3e5), FVector(.01)), true, false, true); }
	if (TrackIsm) TrackIsm->MarkRenderStateDirty();
	G->WorldGen->Rewet(P, Radius * 1.3);
	return Open;
}

void AZvATerrain::Track(const FVector& A, const FVector& B, double Width)
{
	const FVector Mid = (A + B) / 2;
	const double Top = IceTop(Mid.X, Mid.Y);
	if (Top <= NoWater && WaterAt(Mid.X, Mid.Y) > NoWater) return;
	if (!TrackIsm) TrackIsm = FZvAInstances::MakeComponent(this, ZvACube(), ZvAMaterial(TEXT("M_Inst")), false, false);
	const FVector D = B - A;
	const FTransform T(FRotationMatrix::MakeFromXZ(D, Top > NoWater ? FVector::UpVector : NormalAt(Mid.X, Mid.Y)).ToQuat(), FVector(Mid.X, Mid.Y, FMath::Max(Top, HeightAt(Mid.X, Mid.Y)) + 2 + NextTrack % 5), FVector(D.Size() / 100 + .2, Width / 100, .05));
	const int32 I = NextTrack++ % MaxTracks;
	if (TrackAt.Num() < MaxTracks) { AddInst(TrackIsm, T, FLinearColor(.33f, .39f, .48f), .06f); TrackAt.Add(Mid); return; }
	TrackAt[I] = Mid;
	TrackIsm->UpdateInstanceTransform(I, T, true, true, true);
}

void AZvATerrain::Tick(float Dt)
{
	if (Thin.Num() && (IceIn -= Dt) <= 0)
	{
		IceIn += .5f;
		TArray<FVector> Mended;
		for (int32 n = Thin.Num() - 1; n >= 0; --n)
		{
			const int32 K = Thin[n];
			const float Was = Ice[K];
			Ice[K] = FMath::Min(1.f, Was + .5f * .5f / Refreeze);
			if (Was < .5f && Ice[K] >= .5f)
			{
				++IceMended;
				IceDirty.Add((K / PaveN / IcePatch) * IceSide + K % PaveN / IcePatch);
				Mended.Emplace(-Half + (K % PaveN + .5) * PaveCell, -Half + (K / PaveN + .5) * PaveCell, 0.);
			}
			if (Ice[K] >= 1) { IceDirty.Add((K / PaveN / IcePatch) * IceSide + K % PaveN / IcePatch); Thin.RemoveAtSwap(n); }
		}
		for (const FVector& P : Mended) AZvAGameMode::Get(this)->WorldGen->Rewet(P, PaveCell);
	}
	// One patch a frame is enough, and a big hit never touches more than four.
	if (IceDirty.Num()) { const int32 K = *IceDirty.CreateConstIterator(); IceDirty.Remove(K); DrawIce(K); }
	Super::Tick(Dt);
	for (FPlant& T : Plants)
	{
		if (T.State != 1 || (T.Delay -= Dt) > 0) continue;
		T.T += Dt;
		const double A = FMath::Min(86.0, 9 + 75 * FMath::Square(T.T / 1.1));
		SetPlant(T, FQuat(FVector::UpVector ^ T.Dir, FMath::DegreesToRadians(A)));
		if (A < 86) continue;
		T.State = 2;
		++PlantsBroken;
		T.Hp = FMath::Max(T.Hp, 20.f);
		AZvAGameMode* G = AZvAGameMode::Get(this);
		const double Long = T.Kind == WaterTower ? 2 : 1;
		for (int32 k = 1; k <= 3; ++k) G->Units->CrushAt(T.P + T.Dir * k * 190 * T.Scale * Long, 130 * T.Scale * Long, T.Dir * 200);
		G->Fx->Dust(T.P + T.Dir * 400 * T.Scale * Long, 260 * Long, FLinearColor(.3f, .25f, .18f));
		if (T.Kind == WaterTower) G->Fx->Splash(T.P + T.Dir * 1000, 3.f);
	}
}
