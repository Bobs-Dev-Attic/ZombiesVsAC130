#include "ZvAHangar.h"
#include "ZvAOptions.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using EW = EZvAWeapon;
static constexpr int32 NumW = (int32)EW::Count;
static constexpr EW Stores[] = {EW::Griffin, EW::Hellfire, EW::SmallGlide, EW::SmallBomb};
// The two kinds in the ramp share ten tubes, and the two under the wings share eight places.
static EW Mate(EW W) { return W == EW::Griffin ? EW::SmallGlide : W == EW::SmallGlide ? EW::Griffin : W == EW::Hellfire ? EW::SmallBomb : EW::Hellfire; }
static bool IsStore(EW W) { return ZvASpec(W).Guide != EZvAGuide::None; }

FZvARig FZvARig::Standard(bool bGhost)
{
	FZvARig R;
	if (bGhost) R.Guns = {EW::Gun30, EW::Gun105}; else R.Guns = {EW::Gun25, EW::Gun40, EW::Gun105};
	for (int32 i = 0; i < NumW; ++i) R.Rounds[i] = ZvASpec((EW)i).Ammo;
	return R;
}

TArray<EZvAWeapon> FZvARig::Carried(bool bGhost) const
{
	TArray<EW> Out = Guns;
	if (bGhost) for (EW W : Stores) if (Rounds[(int32)W] > 0) Out.Add(W);
	return Out;
}

float FZvARig::Weight(bool bGhost) const
{
	float Kg = 0;
	for (EW W : Carried(bGhost)) Kg += Rounds[(int32)W] * FZvAHangar::KgOf(W);
	return Kg;
}

//                                                25mm  40mm  105mm  30mm  Griffin  Hellfire  glide  small bomb
float FZvAHangar::KgOf(EW W) { static const float Kg[] = {.5f, 2.5f, 19.f, .75f, 20.f, 50.f, 27.f, 130.f, .03f, 12.f, .26f, 430.f, 1.f, 340.f, 9800.f, .01f}; static_assert(UE_ARRAY_COUNT(Kg) == NumW); return Kg[(int32)W]; }
int32 FZvAHangar::StepOf(EW W) { static const int32 N[] = {500, 32, 10, 100, 1, 1, 1, 1, 1000, 1, 500, 1, 1, 1, 1, 500}; static_assert(UE_ARRAY_COUNT(N) == NumW); return N[(int32)W]; }
int32 FZvAHangar::MostOf(EW W) { static const int32 N[] = {6000, 512, 200, 1800, 10, 8, 10, 8, 24000, 20, 6000, 8, 1, 8, 1, 4000}; static_assert(UE_ARRAY_COUNT(N) == NumW); return N[(int32)W]; }

float FZvAHangar::Limit(bool bInGhost) const { return FMath::RoundToFloat((bInGhost ? 3800.f : 4200.f) * (1 + .12f * Level[Racks])); }

TArrayView<const EZvAWeapon> FZvAHangar::Choices(bool bInGhost, int32 Slot)
{
	// One of the two bigger guns is always aboard, because roadblocks need one.
	static const EW Front[] = {EW::Gun25, EW::Gun30}, GhostFront[] = {EW::Gun30, EW::Gun25}, Middle[] = {EW::Gun40, EW::Gun30}, Rear[] = {EW::Gun105, EW::Gun40};
	if (bInGhost) return Slot == 0 ? MakeArrayView(GhostFront) : MakeArrayView(Rear);
	return Slot == 0 ? MakeArrayView(Front) : Slot == 1 ? MakeArrayView(Middle) : MakeArrayView(Rear);
}

void FZvAHangar::NextGun(bool bInGhost, int32 Slot, int32 Dir)
{
	FZvARig& R = Rig[bInGhost];
	const TArrayView<const EW> C = Choices(bInGhost, Slot);
	for (int32 k = 1; k < C.Num(); ++k)
	{
		const EW W = C[(C.Find(R.Guns[Slot]) + Dir * k + C.Num() * 2) % C.Num()];
		if (R.Guns.Contains(W)) continue; // one of each
		R.Guns[Slot] = W;
		break;
	}
	Tidy();
}

bool FZvAHangar::AddRounds(bool bInGhost, EW W, int32 Dir)
{
	FZvARig& R = Rig[bInGhost];
	int32& N = R.Rounds[(int32)W];
	const int32 Was = N, Step = StepOf(W);
	N = FMath::Clamp(N + Dir * Step, IsStore(W) ? 0 : Step, MostOf(W));
	if (N > Was && (R.Weight(bInGhost) > Limit(bInGhost) || (IsStore(W) && N + R.Rounds[(int32)Mate(W)] > MostOf(W)))) N = Was;
	return N != Was;
}

void FZvAHangar::Tidy()
{
	Points = FMath::Clamp(Points, 0, 9999);
	for (int32 u = 0; u < NumUpgrades; ++u) Level[u] = FMath::Clamp(Level[u], 0, Top(u));
	for (int32 g = 0; g < 2; ++g)
	{
		FZvARig& R = Rig[g];
		const FZvARig Std = FZvARig::Standard(g > 0);
		bool bOk = R.Guns.Num() == Std.Guns.Num();
		for (int32 s = 0; bOk && s < R.Guns.Num(); ++s) bOk = Choices(g > 0, s).Contains(R.Guns[s]) && R.Guns.Find(R.Guns[s]) == s;
		if (!bOk) R.Guns = Std.Guns;
		for (int32 i = 0; i < NumW; ++i) R.Rounds[i] = FMath::Clamp(R.Rounds[i], IsStore((EW)i) ? 0 : StepOf((EW)i), MostOf((EW)i));
		for (EW W : {EW::Griffin, EW::Hellfire}) { int32& B = R.Rounds[(int32)Mate(W)]; B = FMath::Min(B, MostOf(W) - R.Rounds[(int32)W]); }
		// Too heavy: take from whatever weighs most until it flies.
		for (int32 n = 0; n < 200 && R.Weight(g > 0) > Limit(g > 0); ++n)
		{
			EW Big = R.Guns[0];
			for (EW W : R.Carried(g > 0)) if (R.Rounds[(int32)W] * KgOf(W) > R.Rounds[(int32)Big] * KgOf(Big)) Big = W;
			if (!AddRounds(g > 0, Big, -1)) { R = Std; break; }
		}
	}
}

int32 FZvAHangar::Cost(int32 U) const { static const int32 C[] = {3, 6, 10}; return Level[U] < Top(U) ? C[Level[U]] : 0; }

bool FZvAHangar::Buy(int32 U)
{
	const int32 C = Cost(U);
	if (C == 0 || C > Points) return false;
	Points -= C;
	++Level[U];
	return true;
}

int32 FZvAHangar::Worth(const FString& Grade, const FString& Before)
{
	auto Rank = [](const FString& S) { int32 I = -1; if (!S.IsEmpty()) FString(TEXT("CBAS")).FindChar(S[0], I); return I; };
	const int32 R = Rank(Grade);
	return R < 0 ? 0 : 1 + 2 * FMath::Max(0, R - Rank(Before)); // a first S earns 9, a repeat 1
}

static const TCHAR* const UpNames[] = {TEXT("Reload"), TEXT("Cooling"), TEXT("Racks"), TEXT("Aim"), TEXT("Optics")};

FZvAHangar& FZvAHangar::Get()
{
	static FZvAHangar H = []
	{
		FZvAHangar N;
		if (!FZvAOptions::IsTest()) N.Load(FZvAStore::Path(TEXT("ZvAHangar.txt")));
		// -ZvAHangar=Reload3,Cooling3,Racks3,Aim3,Optics2,Points20,Front1,Middle1,Rear1,Full for tests. Front1 takes the second choice; Full adds all it can lift.
		FString List;
		if (FParse::Value(FCommandLine::Get(), TEXT("ZvAHangar="), List, false))
		{
			N = FZvAHangar();
			auto Num = [&](const TCHAR* W) { const int32 I = List.Find(W); return I < 0 ? 0 : FMath::Max(0, FCString::Atoi(*List.Mid(I + FCString::Strlen(W)))); };
			for (int32 u = 0; u < NumUpgrades; ++u) N.Level[u] = Num(UpNames[u]);
			N.Points = Num(TEXT("Points"));
			N.Tidy();
			for (int32 g = 0; g < 2; ++g)
			{
				if (Num(TEXT("Rear"))) N.NextGun(g > 0, N.Rig[g].Guns.Num() - 1, 1);
				if (Num(TEXT("Middle")) && !g) { N.NextGun(false, 1, 1); if (Num(TEXT("Rear"))) N.NextGun(false, 2, 1); } // the 40mm is free now
				if (Num(TEXT("Front"))) N.NextGun(g > 0, 0, 1);
				if (List.Contains(TEXT("Full"))) for (bool bMore = true; bMore;) { bMore = false; for (EW W : N.Rig[g].Carried(g > 0)) bMore |= N.AddRounds(g > 0, W, 1); }
			}
		}
		return N;
	}();
	return H;
}

void FZvAHangar::Load(const FString& File)
{
	const TMap<FString, FString> In = FZvAStore::Load(File);
	bFound = In.Num() > 0;
	auto I = [&](const FString& Name, int32& V) { int32 X; if (const FString* S = In.Find(Name); S && LexTryParseString(X, **S)) V = X; };
	I(TEXT("Points"), Points);
	for (int32 u = 0; u < NumUpgrades; ++u) I(UpNames[u], Level[u]);
	for (int32 g = 0; g < 2; ++g)
	{
		const FString P = g ? TEXT("Ghostrider.") : TEXT("Spooky.");
		for (int32 s = 0; s < Rig[g].Guns.Num(); ++s) { int32 V = (int32)Rig[g].Guns[s]; I(FString::Printf(TEXT("%sGun%d"), *P, s), V); if (V >= 0 && V < NumW) Rig[g].Guns[s] = (EW)V; }
		for (int32 w = 0; w < NumW; ++w) I(P + ZvASpec((EW)w).Short, Rig[g].Rounds[w]);
	}
	Tidy();
}

bool FZvAHangar::Save(const FString& File) const
{
	TMap<FString, FString> Out;
	auto I = [&](const FString& Name, int32 V) { Out.Add(Name, FString::FromInt(V)); };
	I(TEXT("Points"), Points);
	for (int32 u = 0; u < NumUpgrades; ++u) I(UpNames[u], Level[u]);
	for (int32 g = 0; g < 2; ++g)
	{
		const FString P = g ? TEXT("Ghostrider.") : TEXT("Spooky.");
		for (int32 s = 0; s < Rig[g].Guns.Num(); ++s) I(FString::Printf(TEXT("%sGun%d"), *P, s), (int32)Rig[g].Guns[s]);
		for (int32 w = 0; w < NumW; ++w) I(P + ZvASpec((EW)w).Short, Rig[g].Rounds[w]);
	}
	return FZvAStore::Save(File, Out);
}

void FZvAHangar::Save() const { if (!FZvAOptions::IsTest()) Save(FZvAStore::Path(TEXT("ZvAHangar.txt"))); }

TArray<FZvAOptionsPage::FRow> FZvAOptionsPage::HangarRows() const
{
	const FZvAHangar& H = FZvAHangar::Get();
	const bool bG = H.bGhost;
	const FZvARig& Rig = H.Rig[bG];
	TArray<FRow> R;
	R.Add({TEXT(""), TEXT("Aircraft"), bG ? TEXT("AC-130J Ghostrider") : TEXT("AC-130U Spooky"), TEXT("Each has its own loadout. Upgrades count for both. Training is always flown in a standard Spooky."), [](int32) { bool& b = FZvAHangar::Get().bGhost; b = !b; }});
	static const TCHAR* const Three[] = {TEXT("Front gun"), TEXT("Middle gun"), TEXT("Rear gun")};
	for (int32 s = 0; s < Rig.Guns.Num(); ++s)
		R.Add({TEXT("Guns"), Three[bG && s ? 2 : s], ZvASpec(Rig.Guns[s]).Name, TEXT("The aircraft carries one of each kind, so a gun that is already fitted is skipped."), [s](int32 D) { FZvAHangar& X = FZvAHangar::Get(); X.NextGun(X.bGhost, s, D); }});
	auto Load = [&](EW W)
	{
		const int32 N = Rig.Rounds[(int32)W];
		const TCHAR* Help = !IsStore(W) ? TEXT("More of one means less of another once you reach the weight limit. Better racks raise it.")
			: W == EW::Griffin || W == EW::SmallGlide ? TEXT("Griffins and small glide bombs share ten tubes in the ramp.") : TEXT("Hellfires and small diameter bombs share eight places under the wings.");
		R.Add({TEXT("Ammo"), ZvASpec(W).Name, FString::Printf(TEXT("%s   %s kg"), *FText::AsNumber(N).ToString(), *FText::AsNumber(FMath::RoundToInt32(N * FZvAHangar::KgOf(W))).ToString()), Help,
			[W](int32 D) { FZvAHangar& X = FZvAHangar::Get(); X.AddRounds(X.bGhost, W, D); }});
	};
	for (EW W : Rig.Guns) Load(W);
	if (bG) for (EW W : Stores) Load(W);
	static const TCHAR* const Up[][2] = {
		{TEXT("Faster reload"), TEXT("Each level makes every weapon ready 12% sooner.")},
		{TEXT("Cooler barrels"), TEXT("Each level cuts the heat from firing the 25mm by a fifth.")},
		{TEXT("Better racks"), TEXT("Each level lets you carry 12% more weight in ammo.")},
		{TEXT("Tighter aim"), TEXT("Each level cuts the scatter of the guns by a quarter.")},
		{TEXT("Better zoom"), TEXT("Each level makes the closest zoom a quarter closer.")}};
	for (int32 u = 0; u < FZvAHangar::NumUpgrades; ++u)
	{
		const int32 C = H.Cost(u);
		R.Add({TEXT("Upgrades"), Up[u][0], FString::Printf(TEXT("%d of %d      %s"), H.Level[u], FZvAHangar::Top(u), C ? *FString::Printf(TEXT("next: %d points"), C) : TEXT("complete")), FString(Up[u][1]) + (!C ? TEXT("") : C <= H.Points ? TEXT("  ENTER buys it.") : TEXT("  Earn points from mission grades.")), nullptr, nullptr, [u] { FZvAHangar::Get().Buy(u); }});
	}
	R.Add({TEXT(""), TEXT("Standard loadout"), TEXT(""), TEXT("ENTER puts back this aircraft's usual guns and ammo. Upgrades and points stay."), nullptr, nullptr, [] { FZvAHangar& X = FZvAHangar::Get(); X.Rig[X.bGhost] = FZvARig::Standard(X.bGhost); }});
	return R;
}
