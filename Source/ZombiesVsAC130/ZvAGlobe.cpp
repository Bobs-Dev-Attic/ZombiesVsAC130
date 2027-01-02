// The low-polygon Earth: coastlines, relief, colours and city lights.
#include "ZvAFlight.h"
#include "ZvAMission.h"

const FZvAPin& ZvAPin(int32 I)
{
	// Only the Trail, the delta, Point Salines, An Loc, the Pacora bridge, London and everything after it, except Iowa, are real places. The others are in made-up towns, so each has been given a part of the world that suits it.
	static const FZvAPin P[] = {
		{TEXT("Gulf coast, Florida"), 30.6, -86.3, 300}, {TEXT("Eastern Tennessee"), 35.9, -83.6, 215}, {TEXT("Ohio River valley"), 38.7, -85.0, 200}, {TEXT("Kansas"), 38.6, -97.4, 130},
		{TEXT("Northern California"), 39.6, -121.6, 90}, {TEXT("Northern Minnesota"), 47.4, -93.2, 160}, {TEXT("Laos"), 17.5, 105.7, 235}, {TEXT("Mekong Delta, South Vietnam"), 9.7, 105.6, 40}, {TEXT("Point Salines, Grenada"), 12.0, -61.8, 320}, {TEXT("An Loc, South Vietnam"), 11.65, 106.6, 70}, {TEXT("Pacora River, Panama"), 9.1, -79.3, 300}, {TEXT("London, England"), 51.5, -0.1, 25}, {TEXT("Moscow, Russia"), 55.75, 37.6, 20}, {TEXT("Iowa"), 42.0, -93.6, 75}, {TEXT("Washington DC"), 38.9, -77.0, 60}, {TEXT("New York City"), 40.75, -74.0, 210},
		{TEXT("Giza, Egypt"), 29.98, 31.13, 120}, {TEXT("The Great Wall, China"), 40.4, 116.6, 330}, {TEXT("Tibet"), 29.65, 91.1, 250}, {TEXT("Sydney, Australia"), -33.86, 151.2, 200}, {TEXT("Seattle"), 47.62, -122.35, 300}};
	static_assert(UE_ARRAY_COUNT(P) == (int32)EZvAJob::Custom);
	// A scene of the player's own is where its map is.
	if (I == (int32)EZvAJob::Custom) for (int32 k = 1; k < I; ++k) if (ZvAMissionDef(k).Land == ZvAMissionDef(I).Land) return P[k];
	return P[FMath::Clamp(I, 0, (int32)UE_ARRAY_COUNT(P) - 1)];
}

FVector ZvAOnGlobe(double Lat, double Lon)
{
	const double A = FMath::DegreesToRadians(Lat), O = FMath::DegreesToRadians(Lon);
	return FVector(FMath::Cos(A) * FMath::Cos(O), -FMath::Cos(A) * FMath::Sin(O), FMath::Sin(A));
}

using FLine = TArray<FVector2D>; // longitude, latitude

static const TArray<FLine>& Lands()
{
	static const TArray<FLine> L = {
		// North and Central America
		{{-168,66},{-162,70},{-156,71},{-141,70},{-128,70},{-115,68},{-108,68},{-95,68},{-94,72},{-85,69},{-81,68},{-87,64},{-94,61},{-94,58},{-88,56.5},{-82,55},{-82,52.5},{-79,51.5},{-79,55},{-77,60},{-78,62.5},{-70,61},{-65,59},{-62,57},{-56,53},{-60,50},{-66,50},{-65,48},{-61,46},{-66,44},{-70,43.5},{-70,41.5},{-74,40},{-76,37},{-76,35},{-81,31.5},{-80,26.5},{-81,25},{-83,29},{-85,30},{-90,29.5},{-94,29.5},{-97.5,27},{-97.5,22},{-96,19},{-94,18},{-91,19},{-90,21},{-87,21.5},{-88,16},{-83.5,15},{-83.5,11},{-81,9},{-77.5,9},{-78,7.5},{-82,8},{-85,10},{-87.5,13},{-92,14.5},{-96,16},{-102,18},{-105.5,20},{-106,23},{-109.5,26.5},{-113,31},{-114.5,31},{-110,24},{-110,23},{-112.5,26},{-115,29},{-117,32.5},{-120.5,34.5},{-124,40},{-124,48},{-128,51},{-134,57},{-140,60},{-148,60.5},{-152,59},{-158,56},{-164,54.5},{-158,58.5},{-165,61},{-166,64}},
		{{-80,73},{-72,71},{-62,66.5},{-65,63},{-72,64.5},{-74,68},{-85,70},{-88,73}}, {{-117,72.5},{-105,73},{-102,69},{-115,69}}, {{-90,77},{-80,76.5},{-64,81.5},{-70,83},{-90,81.5}},
		// Greenland
		{{-73,78},{-60,76},{-54,71},{-53,66},{-48,61},{-43,60},{-40,65},{-24,69.5},{-20,74},{-18,80},{-30,83.5},{-50,82.5},{-65,80.5}},
		// South America
		{{-77.5,8},{-72,12},{-62,10.5},{-52,5},{-50,0},{-44,-2.5},{-35,-6},{-35,-9},{-39,-14},{-40,-21},{-48,-26},{-53,-33.5},{-57,-35},{-57,-38},{-62,-39.5},{-65,-43},{-66,-47},{-69,-51},{-66,-55},{-72,-53.5},{-75,-48},{-73,-40},{-71.5,-30},{-70,-19},{-76,-14},{-81,-6},{-80,-2},{-80,1},{-77.5,4}},
		// Africa, Madagascar
		{{-6,35.5},{10,37.3},{11,33.5},{20,31},{24,32.5},{32.5,31},{32.5,30},{35.5,24},{37.5,19},{39.5,15},{43,12},{51,12},{48,5},{41,-2},{39.5,-7},{40.7,-15},{35,-20},{35.5,-24},{32.5,-28},{27,-34},{18.5,-34.5},{15,-27},{12,-17},{13.5,-9},{9,-1},{9.5,4},{4,6.3},{-7.5,4.5},{-13,9},{-17,14.5},{-17,21},{-13,27.5},{-9.5,31}},
		{{49,-12},{50.3,-16},{47,-25},{44,-24},{44,-17}},
		// Europe and Asia in one piece
		{{-9,37},{-9,43},{-2,43.5},{-1.5,46.5},{-4.5,48.5},{2,51},{5,53.3},{8.5,54},{8.3,57},{10.5,57.5},{10.5,54.5},{14,54},{19,54.5},{21,57},{24,59},{30,60},{23,60},{21.5,62.5},{25,65},{22,65.8},{17.5,62},{18.5,60},{16,56.5},{12.8,55.5},{11,59},{7,58},{5,61},{13,66},{20,70},{27,71},{41,67},{33,66.5},{40,64.5},{44,68},{54,68.5},{67,69},{68,73},{73,71.5},{80,73},{104,77.5},{113,74},{130,71},{140,72.5},{160,70},{180,69},{190,66},{180,63},{170,60},{163,59.5},{162,56},{157,51},{156,57},{163,61.5},{155,59.5},{142,59},{136,54.5},{141,52},{140,48},{135,43.5},{130,42},{127.5,40},{129.3,36},{126.5,34.5},{126,38},{121.5,39.5},{118,39},{122,37},{119.5,35},{122,31},{121,28},{117,23.5},{110,21},{106,20},{109,13.5},{107,10.5},{105,8.7},{105,10.5},{102,12.5},{100.5,13.5},{100,9.5},{103.5,2},{101.3,2.7},{98.3,8},{98,16},{94.5,16},{92,21.5},{87,21},{80.2,15},{79.8,10.5},{77.5,8},{74.5,14},{72.8,20.5},{69,22},{66.5,25},{57,26},{52,27.5},{48.5,30},{50.5,26},{51.5,24.5},{56,26},{59.5,22.5},{55,17},{44,12.8},{42.5,16},{39,21.5},{35,28},{35,31.5},{36,36.5},{30.5,36.5},{27,37.5},{26.5,40},{30,41.2},{36,41.5},{41.5,41.5},{38,44.5},{39,47},{35,46},{33.5,44.5},{31,46.5},{28,43},{27,41},{23,40.5},{23,37},{21.5,37},{19.5,41},{13.5,45.5},{13,43.5},{18.3,40},{16,38},{12,42},{8.5,44.3},{3.5,43.3},{0,39.5},{-2,37},{-5.5,36}},
		// Islands
		{{-5.5,50},{1.3,51.2},{0,53.5},{-2,56},{-3,58.6},{-6,57},{-3,54},{-4.8,52}}, {{-10,52},{-6,52.2},{-6,55},{-10,54.3}}, {{-24,65.5},{-18,63.4},{-14,65},{-16,66.5}},
		{{130,31.5},{132,33.5},{136,33.8},{140.5,35.5},{142,39.5},{141,41.5},{139.5,38},{136.5,36.8},{131,34.5},{129.7,33}}, {{140,42},{145,43.3},{142,45.5}}, {{120,23},{121,22},{122,25}}, {{80,9.5},{82,7},{80.3,6}},
		{{95.3,5.6},{104,-2},{106,-5.8},{102,-4}}, {{105.2,-6.5},{114.5,-7.6},{114,-8.7},{106,-7.5}}, {{109,1.5},{117,7},{119,5},{117.5,1},{116,-4},{110,-3}}, {{119,-5},{120,1},{125,1.5},{121,-1},{122.5,-5}},
		{{131,-1},{141,-2.6},{147,-6},{150.5,-10.5},{143,-9},{138,-8},{133,-4}}, {{120,18.5},{122.2,18.4},{124,12.8},{120.5,14}}, {{122,7.5},{125.5,9.8},{126.3,6.5},{124,6}},
		{{114,-22},{122,-18},{129,-15},{132,-11.5},{136,-12},{136,-15.5},{140.5,-17.5},{142.5,-11},{146,-19},{153,-25},{153,-31},{150,-37.5},{144,-38.5},{138,-35.5},{135.5,-34.8},{131,-31.5},{124,-33},{118,-35},{115,-34}},
		{{144.7,-40.8},{148.3,-41},{147,-43.5}}, {{173,-34.5},{178.3,-37.7},{175,-41.5},{174,-39}}, {{172.7,-40.6},{174,-42},{170.5,-46},{166.5,-46}},
		{{-85,22},{-80,23},{-74.5,20},{-78,20}}, {{-74.5,18.3},{-73,20},{-68.5,18.5}}, {{11,79},{18,80},{25,80},{17,76.6}}, {{52,71},{57,70.7},{68,76.8},{60,76}}};
	return L;
}

static const TArray<FLine>& Lakes()
{
	static const TArray<FLine> L = {{{47,45},{53,46.5},{52,41},{54,37},{49,37.5},{50,41}}, {{-92,47},{-84,48},{-80,45.5},{-80,43.5},{-83.5,43.5},{-85,45.5},{-86,42},{-88,42},{-87.5,45.5}}, {{32,0.5},{34.5,0.5},{33.5,-2.5},{31.8,-2}}};
	return L;
}

static bool Inside(const TArray<FLine>& Set, double Lat, double Lon)
{
	for (const FLine& P : Set)
		for (const double X : {Lon, Lon + 360}) // one outline runs on past the date line
		{
			bool b = false;
			for (int32 i = 0, j = P.Num() - 1; i < P.Num(); j = i++)
				if ((P[i].Y > Lat) != (P[j].Y > Lat) && X < (P[j].X - P[i].X) * (Lat - P[i].Y) / (P[j].Y - P[i].Y) + P[i].X) b = !b;
			if (b) return true;
		}
	return false;
}

bool ZvAIsLand(double Lat, double Lon)
{
	if (Lat < -69 - 4 * FMath::Sin(FMath::DegreesToRadians(Lon * 2 + 40))) return true; // Antarctica
	return Inside(Lands(), Lat, Lon) && !Inside(Lakes(), Lat, Lon);
}

/** Mountain height at a place, 0 to about 1. */
static double Peaks(const FVector& N)
{
	struct FRange { double Lat, Lon, Wide, High; };
	static const FRange R[] = {{31, 82, 7, 1}, {33, 92, 7, .9}, {37, 74, 5, .8}, {49, 89, 5, .5}, {33, 50, 5, .5}, {42, 44, 3, .5}, {46.5, 10, 3, .6}, {62, 9, 4, .35}, {9, 39, 5, .5}, {-3, 36, 4, .4}, {32, -4, 3, .4}, {64, -150, 5, .7}, {55, -124, 5, .6}, {46, -114, 5, .65},
		{39, -107, 5, .7}, {24, -104, 4, .45}, {-5, -78, 4, .7}, {-14, -73, 5, .9}, {-22, -67, 5, .95}, {-32, -70, 4, .8}, {-45, -72, 4, .5}, {-5, 140, 4, .6}, {36, 138, 2, .4}, {73, -40, 12, .5}, {-80, 60, 18, .6}, {65, 140, 7, .35}, {-43.5, 170.5, 2, .5}, {18, 103, 4, .2}};
	double H = 0;
	for (const FRange& K : R) H = FMath::Max(H, K.High * (1 - FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(N | ZvAOnGlobe(K.Lat, K.Lon), -1.0, 1.0))) / (K.Wide * 1.7)));
	return H;
}

/** The ground, the sea and the cities, to radius R. */
void ZvAGlobeSoup(FZvASoup& S, double R, bool bCities)
{
	S.Ico(FVector::ZeroVector, 1, 5, FLinearColor::White);
	struct FSpot { bool bLand = false; double Peak = 0; };
	TMap<FIntVector, FSpot> Known; // every corner is shared by about six triangles
	auto Look = [&](const FVector& N) -> const FSpot&
	{
		const FIntVector Key(FMath::RoundToInt32(N.X * 4000), FMath::RoundToInt32(N.Y * 4000), FMath::RoundToInt32(N.Z * 4000));
		if (const FSpot* Was = Known.Find(Key)) return *Was;
		FSpot& P = Known.Add(Key);
		P.bLand = ZvAIsLand(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(N.Z, -1.0, 1.0))), FMath::RadiansToDegrees(FMath::Atan2(-N.Y, N.X)));
		P.Peak = P.bLand ? FMath::Max(Peaks(N), 0.0) : 0;
		return P;
	};
	FRandomStream Rng(7);
	for (FZvASoup::FTri& Tr : S.Tris)
	{
		const FVector Mid = (Tr.A + Tr.B + Tr.C).GetSafeNormal();
		const FSpot A = Look(Tr.A), B = Look(Tr.B), C = Look(Tr.C), Me = Look(Mid);
		const int32 Shore = A.bLand + B.bLand + C.bLand;
		const double Lat = FMath::RadiansToDegrees(FMath::Asin(Mid.Z)), Lon = FMath::RadiansToDegrees(FMath::Atan2(-Mid.Y, Mid.X)), Abs = FMath::Abs(Lat);
		FLinearColor Col;
		if (!Me.bLand) Col = Abs > 79 ? FLinearColor(.72f, .80f, .86f) : Shore ? FLinearColor(.035f, .24f, .36f) : FMath::Lerp(FLinearColor(.012f, .085f, .22f), FLinearColor(.02f, .11f, .20f), (float)Abs / 80);
		else
		{
			auto In = [&](double La0, double La1, double Lo0, double Lo1) { return Lat > La0 && Lat < La1 && Lon > Lo0 && Lon < Lo1; };
			const bool bDry = In(15, 32, -17, 60) || In(25, 31, 60, 73) || In(37, 46, 55, 110) || In(-30, -19, 116, 144) || In(-28, -18, 12, 22) || In(24, 40, -119, -103) || In(-28, -17, -72, -67);
			const bool bWet = Abs < 11 || In(8, 25, 92, 110) || In(-20, 5, -75, -45);
			Col = Lat < -60 || In(60, 84, -73, -15) || Abs > 75 ? FLinearColor(.78f, .84f, .88f) : Abs > 66 ? FLinearColor(.34f, .36f, .28f) : bDry ? FLinearColor(.56f, .40f, .20f) : bWet ? FLinearColor(.045f, .20f, .05f) : Abs > 52 ? FLinearColor(.07f, .17f, .08f) : FLinearColor(.14f, .25f, .07f);
			if (Me.Peak > .55) Col = FMath::Lerp(Col, FLinearColor(.75f, .78f, .80f), .8f);
			else if (Me.Peak > .2) Col = FMath::Lerp(Col, FLinearColor(.26f, .21f, .16f), .7f);
		}
		Col *= .88f + .24f * Rng.FRand();
		Col.A = 1;
		Tr.Col = Col;
		auto Lift = [](FVector& N, const FSpot& P) { if (P.bLand) N *= 1.006 + .045 * P.Peak; };
		Lift(Tr.A, A); Lift(Tr.B, B); Lift(Tr.C, C);
		Tr.A *= R; Tr.B *= R; Tr.C *= R; // before the cities, which would be too small to draw at radius 1
	}
	if (!bCities) return; // by day they would only be dark specks
	// City lights show on the night side only, which an alpha of a half asks for.
	static const double City[][2] = {{40.7,-74},{42.3,-71},{39,-77},{33.7,-84.4},{25.8,-80.2},{41.9,-87.6},{42.3,-83},{29.8,-95.4},{32.8,-96.8},{39,-94.6},{39.7,-105},{33.4,-112},{34,-118.2},{37.8,-122.2},{47.6,-122.3},{45,-93.2},{43.7,-79.4},{45.5,-73.6},{19.4,-99.1},{30,-90},{35.1,-90},{39.1,-84.5},{38.6,-90.2},
		{-23.5,-46.6},{-22.9,-43.2},{-34.6,-58.4},{-12,-77},{4.7,-74},{-33.4,-70.6},{10.5,-66.9},{51.5,-.1},{48.9,2.3},{40.4,-3.7},{52.5,13.4},{41.9,12.5},{55.7,37.6},{59.9,30.3},{50.4,30.5},{41,29},{52.2,21},{48.2,16.4},{30,31.2},{6.5,3.4},{-26.2,28},{-1.3,36.8},{33.6,-7.6},{-4.3,15.3},
		{25.2,55.3},{24.7,46.7},{35.7,51.4},{24.9,67},{28.6,77.2},{19,73},{22.6,88.4},{13,80.2},{23.8,90.4},{13.7,100.5},{18,102.6},{16.5,107.3},{21,105.8},{10.8,106.7},{1.4,103.8},{-6.2,106.8},{14.6,121},{22.3,114.2},{31.2,121.5},{39.9,116.4},{30.6,114.3},{29.6,106.5},{37.6,127},{35.7,139.7},{34.7,135.5},{-33.9,151.2},{-37.8,145},{-31.9,115.9}};
	for (const auto& Ct : City)
	{
		const FVector N = ZvAOnGlobe(Ct[0], Ct[1]);
		FVector U, V;
		N.FindBestAxisVectors(U, V);
		for (int32 i = 0; i < 5; ++i) S.Ico((N * 1.0075 + (U * Rng.FRandRange(-1.f, 1.f) + V * Rng.FRandRange(-1.f, 1.f)) * (i ? .016 : 0)) * R, (i ? .0022 : .004) * R, 0, FLinearColor(1.f, .62f, .22f, .5f));
	}
}
