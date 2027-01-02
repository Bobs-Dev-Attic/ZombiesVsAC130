#include "ZvACities.h"
#include "ZvACommon.h"

#include "Cities/London.inl"
#include "Cities/Capitol.inl"
#include "Cities/Midtown.inl"
#include "Cities/Sydney.inl"
#include "Cities/Seattle.inl"

const FZvACity& FZvACity::Now()
{
	static const FZvACity None;
	static const FZvACity London{LondonRoads, LondonBlocks, LondonWater};
	static const FZvACity Capitol{CapitolRoads, CapitolBlocks, CapitolWater};
	static const FZvACity Midtown{MidtownRoads, MidtownBlocks, MidtownWater, 1.6};
	static const FZvACity Sydney{SydneyRoads, SydneyBlocks, SydneyWater, 1.3};
	static const FZvACity Seattle{SeattleRoads, SeattleBlocks, SeattleWater, 1.3};
	switch (ZvAPlace()) { case EZvAPlace::London: return London; case EZvAPlace::Capitol: return Capitol; case EZvAPlace::Midtown: return Midtown; case EZvAPlace::Sydney: return Sydney; case EZvAPlace::Seattle: return Seattle; default: return None; }
}

double FZvACity::Dock(double X, double Y) const
{
	const FVector2D P(X / M, Y / M);
	for (const TArray<FVector2D>& W : Water)
	{
		if (!FBox2D(W).IsInside(P)) continue;
		bool bIn = false;
		double Near = 1e9;
		for (int32 i = 0, j = W.Num() - 1; i < W.Num(); j = i++)
		{
			const FVector2D &A = W[i], &B = W[j];
			if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X) bIn = !bIn;
			const double T = FMath::Clamp(FVector2D::DotProduct(P - A, B - A) / (B - A).SizeSquared(), 0., 1.);
			Near = FMath::Min(Near, FVector2D::Distance(P, A + (B - A) * T));
		}
		if (bIn) return Near * M;
	}
	return 0;
}
