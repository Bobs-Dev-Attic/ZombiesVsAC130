#include "ZvAWeather.h"
#include "ZvAMission.h"
#include "ZvAOptions.h"
#include "ZvAScene.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

int32 FZvAWeather::Dice = 0;

const FZvAWeather::FForecast& FZvAWeather::Plan(int32 I)
{
	// Wind in m/s, the way it blows, gusts, fog, heat. Chosen for the game, not a record of any real day.
	static const FForecast P[] = {
		/* Training    */ {{1.4f, 23, 0, 0, 0}, {}},
		/* Mercy       */ {{2, 60, .3f, .38f, 0}, {{85, {3, 60, .4f, .10f, 0}, TEXT("WTH_002")}}},
		/* Stonewater  */ {{5, 15, .7f, 0, 0}, {{70, {9, 30, .9f, .08f, 0}, TEXT("WTH_001")}}},
		/* Three lights*/ {{3, 200, .5f, 0, .8f}, {}},
		/* Long haul   */ {{4, 160, .6f, 0, .4f}, {}},
		/* Crash site  */ {{4, 110, .6f, .12f, 0}, {{80, {8, 130, .9f, .05f, 0}, TEXT("WTH_001")}}},
		/* Laos        */ {{6, 70, .5f, .10f, .1f, 0, 0, .3f}, {{48, {7, 75, .5f, .10f, .1f, 0, 0, .9f}, TEXT("WTH_005")}, {155, {5, 70, .4f, .08f, .1f, 0, 0, .2f}, TEXT("WTH_006")}}},
		/* Delta       */ {{3, 40, .3f, .12f, 0, .35f, 0}, {{58, {7, 55, .8f, .05f, 0, 1, 1}, TEXT("WTH_041")}, {150, {3, 60, .4f, .08f, 0, .3f, 0}, TEXT("WTH_042")}}},
		/* Salines     */ {{7, 250, .4f, 0, .2f}, {{50, {9, 250, .7f, 0, 0, .85f, 0}, TEXT("WTH_040")}, {125, {4, 250, .3f, 0, .2f}, TEXT("WTH_042")}}},
		/* An Loc      */ {{3, 130, .4f, .08f, .4f}, {}},
		/* Pacora      */ {{2.5f, 290, .3f, .25f, .2f}, {}},
		/* London      */ {{2, 75, .3f, .68f, 0}, {{125, {7, 75, .8f, .42f, 0}, TEXT("WTH_002")}}},
		/* Moscow      */ {{3, 60, .4f, .06f, 0, 0, 0, 0, .35f, 1}, {{78, {6, 70, .7f, .08f, 0, 0, 0, 0, .85f, 1}, TEXT("WTH_070")}}},
		/* Maple Falls */ {{4, 230, .6f, .06f, .2f}, {}},
		/* Washington  */ {{3, 210, .4f, .14f, .1f}, {}},
		/* New York    */ {{5, 300, .8f, .04f, .1f}, {}},
		/* Giza        */ {{3, 80, .4f, .02f, .6f}, {{96, {10, 85, .9f, .62f, 0}, TEXT("GIZ_030")}}},
		/* Great Wall  */ {{5, 160, .6f, .10f, .1f}, {}},
		/* Tibet       */ {{4, 70, .6f, .04f, 0, 0, 0, 0, .25f, 1}, {{110, {7, 75, .8f, .08f, 0, 0, 0, 0, .6f, 1}, TEXT("WTH_070")}}},
		/* Sydney      */ {{4, 140, .5f, .03f, .3f}, {}},
		/* Seattle     */ {{3, 200, .4f, .12f, 0, .5f}, {{120, {2, 200, .3f, .08f, 0, .25f}, TEXT("WTH_042")}}},
	};
	static_assert(UE_ARRAY_COUNT(P) == (int32)EZvAJob::Custom);
	return I == (int32)EZvAJob::Custom ? P[0] : P[FMath::Clamp(I, 0, (int32)UE_ARRAY_COUNT(P) - 1)];
}

FZvAWeather::FForecast FZvAWeather::Roll(int32 I, int32 Seed)
{
	if (I <= 0) return Plan(0);
	const FZvAMissionDef& D = ZvAMissionDef(I);
	const bool bDark = D.Look == EZvALook::Night || D.Look == EZvALook::Moon || D.Look == EZvALook::Mist;
	const bool bTropics = D.Land == EZvAPlace::Delta || D.Land == EZvAPlace::Pass || D.Land == EZvAPlace::Island || D.Land == EZvAPlace::AnLoc || D.Land == EZvAPlace::Panama;
	FRandomStream R(HashCombine(GetTypeHash(Seed * 7919 + I), 0x9E3779B9)); // small seeds alone give a low first roll every time
	R.FRand();
	auto Any = [&](float Windy)
	{
		FZvASky S;
		S.Wind = FMath::Lerp(1.5f, Windy, FMath::Square(R.FRand()));
		S.Yaw = R.FRandRange(0.f, 360.f);
		S.Gusts = R.FRandRange(.2f, 1.f);
		// Wind and fog do not go together, and fog does not lie on hot ground.
		if (S.Wind < 5 && R.FRand() < .45f) S.Fog = R.FRandRange(.15f, D.Plane == EZvAPlane::Pick ? .7f : .32f); // older cameras cannot see through thick fog
		else if (R.FRand() < .5f) S.Heat = R.FRandRange(.1f, bDark ? .4f : D.Land == EZvAPlace::London ? .3f : bTropics || D.Look == EZvALook::Noon ? .9f : .5f);
		if (S.Fog < .2f && R.FRand() < .35f) { S.Rain = R.FRandRange(.4f, 1.f); S.Heat = 0; if (S.Rain > .7f && R.FRand() < .6f) { S.Storm = 1; S.Wind = FMath::Max(S.Wind, 5.f); S.Gusts = FMath::Max(S.Gusts, .6f); } }
		if (D.Land == EZvAPlace::Giza && S.Rain > 0) { S.Fog = S.Rain * .6f; S.Wind = FMath::Max(S.Wind, 7.f); S.Rain = S.Storm = 0; } // dust instead
		if ((I == (int32)EZvAJob::Crash || D.Land == EZvAPlace::Moscow || D.Land == EZvAPlace::Tibet) && S.Rain > 0) { S.Snow = S.Rain; S.Cold = 1; S.Rain = S.Storm = 0; }
		if (D.Land == EZvAPlace::Moscow) { S.Cold = 1; S.Heat = 0; } // the river has to be frozen
		// Not with thick fog, and not for the old gunship, which has enough to do in the dark.
		if (S.Fog < .2f && D.Plane != EZvAPlane::AC47 && R.FRand() < .35f) S.Cloud = R.FRandRange(.4f, 1.f);
		return S;
	};
	FForecast F;
	F.From = Any(11);
	if (R.FRand() < .7f)
	{
		FZvASky To = Any(11);
		To.Yaw = F.From.Yaw + R.FRandRange(-50.f, 50.f);
		const TCHAR* Call = To.Snow > F.From.Snow + .3f ? TEXT("WTH_070") : F.From.Snow > To.Snow + .3f ? TEXT("WTH_071") : To.Storm > F.From.Storm ? TEXT("WTH_041") : To.Rain > F.From.Rain + .3f ? TEXT("WTH_040") : F.From.Rain > To.Rain + .3f ? TEXT("WTH_042") : To.Cloud > F.From.Cloud + .3f ? TEXT("WTH_005") : To.Fog > F.From.Fog + .2f ? TEXT("WTH_003") : F.From.Fog > To.Fog + .2f ? TEXT("WTH_002") : F.From.Cloud > To.Cloud + .3f ? TEXT("WTH_006") : To.Wind > F.From.Wind + 2 ? TEXT("WTH_001") : F.From.Wind > To.Wind + 2 ? TEXT("WTH_004") : nullptr;
		if (Call) F.Changes.Add({(float)R.FRandRange(60.f, 120.f), To, Call});
	}
	return F;
}

float FZvAWeather::Drift10(EZvAWeapon W)
{
	if (ZvASpec(W).Guide != EZvAGuide::None) return 0;
	switch (W)
	{
	case EZvAWeapon::Mini: return 3;
	case EZvAWeapon::Gun40: return 2.5f;
	case EZvAWeapon::Gun105: return 4;
	case EZvAWeapon::Laser: return 0; // light does not mind the wind
	case EZvAWeapon::Flare: return 0; // it hangs in the wind afterwards
	default: return 1.5f;
	}
}

float FZvAWeather::ComputerHelp(EZvAPlane P) { return P == EZvAPlane::Pick ? 1.f : P == EZvAPlane::AC130H ? .5f : 0.f; }

float FZvAWeather::See(const FZvASky& S, bool bThermal)
{
	return FMath::Clamp(bThermal ? 1 - .8f * FMath::Max(0.f, (S.Fog - .6f) / .4f) - .75f * S.Heat - .5f * S.Rain - .08f * S.Snow : 1 - .95f * S.Fog - .1f * S.Heat - .22f * S.Rain - .36f * S.Snow, .1f, 1.f);
}

FString FZvAWeather::Words(const FZvASky& S)
{
	static const TCHAR* const From[] = {TEXT("north"), TEXT("north-east"), TEXT("east"), TEXT("south-east"), TEXT("south"), TEXT("south-west"), TEXT("west"), TEXT("north-west")};
	FString T = S.Wind < 2 ? FString(TEXT("calm")) : FString::Printf(TEXT("%s wind from the %s, %.0f m/s"), S.Wind < 4.5f ? TEXT("light") : S.Wind < 7.5f ? TEXT("fresh") : TEXT("strong"), From[FMath::RoundToInt32(ZvAHeading(S.Yaw + 180) / 45.f) % 8], S.Wind);
	if (S.Fog > .5f) T += TEXT(", thick fog"); else if (S.Fog > .2f) T += TEXT(", fog"); else if (S.Fog > .07f) T += TEXT(", haze");
	if (S.Storm > .3f) T += TEXT(", thunderstorm"); else if (S.Rain > .6f) T += TEXT(", heavy rain"); else if (S.Rain > .15f) T += TEXT(", rain");
	if (S.Snow > .6f) T += TEXT(", heavy snow"); else if (S.Snow > .15f) T += TEXT(", snow");
	if (S.Cold > .5f) T += TEXT(", hard frost");
	if (S.Cloud > .25f) T += TEXT(", low cloud");
	if (S.Heat > .55f) T += TEXT(", hot ground"); else if (S.Heat > .25f) T += TEXT(", warm ground");
	return T;
}

int32 FZvAWeather::Mode()
{
	static const int32 Forced = [] { int32 N = -1; FParse::Value(FCommandLine::Get(), TEXT("ZvASky="), N); return N; }();
	return FMath::Clamp(Forced >= 0 ? Forced : FZvAOptions::Get().Weather, 0, 2);
}

void FZvAWeather::Load(int32 Mission)
{
	if (!Dice) { Dice = 1; if (!FZvAOptions::IsTest()) Dice = (int32)(FPlatformTime::Cycles64() & 0xFFFFF) + 1; else FParse::Value(FCommandLine::Get(), TEXT("ZvASeed="), Dice); }
	Flown = Mode();
	const int32 Kind = Mission > 0 ? Flown : Planned; // training is always calm
	Cast = Kind == Random ? Roll(Mission, Dice) : Kind == Clear ? FForecast() : Plan(Mission);
	if (Mission == (int32)EZvAJob::Custom) Cast = FZvAScene::Get().Forecast(Dice); // the player's own sky, whatever the options say
	static const bool bStorm = FParse::Param(FCommandLine::Get(), TEXT("ZvAStorm")); // test aid: a full storm from the first second
	static const bool bCloud = FParse::Param(FCommandLine::Get(), TEXT("ZvACloud")); // and as much low cloud as there can be
	if (bCloud && Mission > 0) Cast = {{6, 70, .5f, 0, 0, 0, 0, 1}, {}};
	if (bStorm && Mission > 0) Cast = {{7, 55, .8f, .05f, 0, 1, 1}, {}};
	Now = Cast.From;
	Called = 0;
	Clock = 0;
	GustFrom = 9;
	BoltAt = -100;
	NextBolt = FMath::FRandRange(4.f, 12.f);
	Bolts = 0;
	Mud = Cast.From.Rain;
	White = Cast.From.Snow > 0 || Cast.From.Cold > .5f;
}

void FZvAWeather::Begin(int32 Mission, EZvAPlane Plane)
{
	Load(Mission);
	++Dice; // the next try has other weather
	Help = ComputerHelp(Plane);
	UE_LOG(LogZvA, Display, TEXT("ZVA_WEATHER %s, %d changes, computer %.0f%%"), *Words(Now), Cast.Changes.Num(), Help * 100);
}

float FZvAWeather::Flash() const
{
	const float T = Clock - BoltAt;
	if (T < 0 || T > 1.6f) return 0;
	// Soft: one slow swell, half as bright. It lasts longer, so as much can be found by it.
	if (FZvAOptions::Get().bSoftFlash) return .5f * FMath::Min(1.f, T / .25f) * FMath::Min(1.f, (1.6f - T) / .9f);
	return FMath::Max(FMath::Exp(-T * 3.2f), T > .2f ? .85f * FMath::Exp(-(T - .2f) * 3.f) : 0.f);
}

FZvAWeather::FBank FZvAWeather::Bank(int32 I) const
{
	// One to each square of a four by four board, a little out of place, so there are always gaps between them.
	auto Any = [I](double Salt) { return FMath::Frac(FMath::Abs(FMath::Sin(I * 78.233 + Salt * 12.9898) * 43758.5453)); };
	constexpr double Cell = Field / 4;
	FVector2D P((I % 4 + .3 + .4 * Any(1)) * Cell, (I / 4 + .3 + .4 * Any(2)) * Cell);
	P += Blown - Mid;
	auto Wrap = [](double V) { V = FMath::Fmod(V, Field); return (V < 0 ? V + Field : V) - Field / 2; };
	P = FVector2D(Wrap(P.X), Wrap(P.Y));
	FBank B;
	B.At = Mid + P;
	B.Half = FVector2D(62 + 30 * Any(3), 46 + 20 * Any(4)) * M;
	B.Yaw = 360 * Any(5);
	// Each has its turn to form as the cover grows, and they thin out at the edge of the board.
	const double Turn = (I * 7 % Banks) / (double)Banks;
	const double Edge = Field / 2 - FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y));
	B.Size = (float)(FMath::SmoothStep(0., 1., (Now.Cloud * 1.15 - Turn) / .15) * FMath::SmoothStep(0., 1., Edge / (35 * M)));
	return B;
}

bool FZvAWeather::Hides(const FVector& From, const FVector& To) const
{
	if (Now.Cloud <= .01f || (From.Z - Ceiling) * (To.Z - Ceiling) >= 0) return false;
	const FVector2D P(FMath::Lerp(From, To, (Ceiling - From.Z) / (To.Z - From.Z)));
	for (int32 i = 0; i < Banks; ++i)
	{
		const FBank B = Bank(i);
		if (B.Size < .1f) continue;
		const FVector2D D = (P - B.At).GetRotated(-B.Yaw);
		if (FMath::Square(D.X / B.Half.X) + FMath::Square(D.Y / B.Half.Y) < FMath::Square(.9 * B.Size)) return true;
	}
	return false;
}

float FZvAWeather::GustAt(float Late) const
{
	const float T = Clock - Late - GustFrom;
	return T <= 0 || T >= GustFor ? 0.f : FMath::Min3(1.f, T / .6f, (GustFor - T) / .9f);
}

void FZvAWeather::Tick(float Dt, float Live)
{
	Clock += Dt;
	if (Clock > GustFrom + GustFor + 1) { GustFrom = Clock + FMath::FRandRange(4.f, 11.f); GustFor = FMath::FRandRange(2.4f, 4.4f); }
	// Each change takes twenty seconds to come in.
	Now = Cast.From;
	for (const FChange& C : Cast.Changes)
	{
		const float A = FMath::SmoothStep(0.f, 1.f, (Live - C.At) / 20);
		if (A <= 0) break;
		const float Turn = FMath::FindDeltaAngleDegrees(Now.Yaw, C.To.Yaw);
		Now = {FMath::Lerp(Now.Wind, C.To.Wind, A), Now.Yaw + Turn * A, FMath::Lerp(Now.Gusts, C.To.Gusts, A), FMath::Lerp(Now.Fog, C.To.Fog, A), FMath::Lerp(Now.Heat, C.To.Heat, A), FMath::Lerp(Now.Rain, C.To.Rain, A), FMath::Lerp(Now.Storm, C.To.Storm, A), FMath::Lerp(Now.Cloud, C.To.Cloud, A), FMath::Lerp(Now.Snow, C.To.Snow, A), FMath::Lerp(Now.Cold, C.To.Cold, A)};
	}
	Blown += FVector2D(Now.Blow()) * Dt;
	Mud = FMath::FInterpConstantTo(Mud, Now.Rain, Dt, Now.Rain > Mud ? 1 / 35.f : 1 / 150.f);
	White = FMath::FInterpConstantTo(White, Now.Snow > .05f || Now.Cold > .5f ? 1.f : 0.f, Dt, Now.Snow > .05f ? Now.Snow / 60 : Now.Cold > .5f ? 0.f : 1 / 200.f);
	if (Now.Storm > .3f && Clock > NextBolt)
	{
		NextBolt = Clock + FMath::FRandRange(6.f, 15.f) / Now.Storm;
		BoltAt = Clock;
		++Bolts;
	}
}
