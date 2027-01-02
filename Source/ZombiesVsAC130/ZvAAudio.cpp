#include "ZvAAudio.h"
#include "ZvAOptions.h"
#include "Async/ParallelFor.h"
#include "ZvACommon.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Async/Async.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Sound/SoundWaveProcedural.h"

bool FZvAClip::ParseWav(const TArray<uint8>& B, FZvAClip& Out)
{
	auto U16 = [&](int32 o) { return (uint32)B[o] | ((uint32)B[o + 1] << 8); };
	auto U32 = [&](int32 o) { return U16(o) | (U16(o + 2) << 16); };
	if (B.Num() < 12 || FMemory::Memcmp(B.GetData(), "RIFF", 4) || FMemory::Memcmp(B.GetData() + 8, "WAVE", 4)) return false;
	uint32 Fmt = 0, Ch = 0, Rate = 0, Bits = 0;
	for (int64 o = 12; o + 8 <= B.Num();)
	{
		const int64 Len = U32((int32)o + 4), Body = o + 8;
		if (!FMemory::Memcmp(&B[o], "fmt ", 4) && Len >= 16 && Body + Len <= B.Num())
		{
			Fmt = U16((int32)Body); Ch = U16((int32)Body + 2); Rate = U32((int32)Body + 4); Bits = U16((int32)Body + 14);
			if (Fmt == 0xFFFE && Len >= 26) Fmt = U16((int32)Body + 24);
		}
		else if (!FMemory::Memcmp(&B[o], "data", 4))
		{
			const bool bFloat = Fmt == 3 && Bits == 32;
			const bool bPcm = Fmt == 1 && (Bits == 8 || Bits == 16 || Bits == 24 || Bits == 32);
			if (!Ch || !Rate || !(bFloat || bPcm)) return false;
			const int32 S = Bits / 8, Frame = S * Ch;
			const int64 N = FMath::Min<int64>(Len, B.Num() - Body) / Frame;
			Out.Rate = Rate;
			Out.Pcm.SetNumUninitialized((int32)N);
			for (int64 i = 0; i < N; ++i)
			{
				double Sum = 0;
				for (uint32 c = 0; c < Ch; ++c)
				{
					const uint8* P = &B[Body + i * Frame + c * S];
					if (bFloat) { float F; FMemory::Memcpy(&F, P, 4); Sum += F; }
					else if (S == 1) Sum += (P[0] - 128) / 128.0;
					else if (S == 2) Sum += (int16)(P[0] | (P[1] << 8)) / 32768.0;
					else if (S == 3) Sum += ((int32)((uint32)P[0] << 8 | (uint32)P[1] << 16 | (uint32)P[2] << 24) >> 8) / 8388608.0;
					else { int32 V; FMemory::Memcpy(&V, P, 4); Sum += V / 2147483648.0; }
				}
				Out.Pcm[(int32)i] = (int16)FMath::Clamp(Sum / Ch * 32767.0, -32767.0, 32767.0);
			}
			return N > 0;
		}
		o = Body + Len + (Len & 1);
	}
	return false;
}

void FZvAClip::RadioFilter()
{
	// Band-pass to roughly 350-3000 Hz, then drive it a little.
	const double KL = 1 - FMath::Exp(-2 * UE_DOUBLE_PI * 3000 / Rate), KH = 1 - FMath::Exp(-2 * UE_DOUBLE_PI * 350 / Rate);
	double L1 = 0, L2 = 0, H1 = 0;
	FRandomStream R(7);
	for (int16& S : Pcm)
	{
		L1 += KL * (S / 32768.0 - L1);
		L2 += KL * (L1 - L2);
		H1 += KH * (L2 - H1);
		const double V = FMath::Tanh((L2 - H1) * 3.2) * 0.8 + R.FRandRange(-0.012f, 0.012f);
		S = (int16)(FMath::Clamp(V, -1.0, 1.0) * 32000);
	}
}

bool FZvAClip::Load(const FString& Path, FZvAClip& Out)
{
	TArray<uint8> Bytes;
	if (FPaths::GetExtension(Path).Equals(TEXT("wav"), ESearchCase::IgnoreCase)) return FFileHelper::LoadFileToArray(Bytes, *Path) && ParseWav(Bytes, Out);
	return LoadCompressed(Path, Out);
}

TArray<FString> FZvAClip::ListFolder(const TCHAR* Folder)
{
	TArray<FString> All;
	for (const TCHAR* Ext : {TEXT("*.mp3"), TEXT("*.wav")}) IFileManager::Get().FindFilesRecursive(All, *(FPaths::ProjectContentDir() / Folder), Ext, true, false, false);
	All.Sort();
	return All;
}

TArray<FString> FZvAClip::FindTakes(const TArray<FString>& Files, const FString& Id)
{
	TArray<FString> Out;
	for (const FString& F : Files)
	{
		const FString Base = FPaths::GetBaseFilename(F);
		if (!Base.StartsWith(Id, ESearchCase::IgnoreCase)) continue;
		const FString Rest = Base.Mid(Id.Len());
		bool bTake = Rest.IsEmpty() || Rest[0] == TEXT('_');
		for (TCHAR C : Rest) bTake &= C == TEXT('_') || FChar::IsDigit(C);
		if (bTake) Out.Add(F);
	}
	return Out;
}

void FZvAClip::Tidy()
{
	int32 Peak = 0;
	for (int16 S : Pcm) Peak = FMath::Max(Peak, FMath::Abs((int32)S));
	if (Peak < 200) return;
	const int32 Quiet = FMath::Max(Peak / 60, 60);
	int32 A = 0, B = Pcm.Num() - 1;
	while (A < B && FMath::Abs((int32)Pcm[A]) < Quiet) ++A;
	while (B > A && FMath::Abs((int32)Pcm[B]) < Quiet) --B;
	A = FMath::Max(A - Rate / 200, 0);
	B = FMath::Min(B + Rate / 20, Pcm.Num() - 1);
	Pcm = TArray<int16>(Pcm.GetData() + A, B - A + 1);
	for (int16& S : Pcm) S = (int16)FMath::Clamp((int32)S * 30000 / Peak, -32767, 32767);
}

void FZvAClip::Trim(float MaxSeconds, float Start)
{
	int32 Peak = 0, A = 0;
	for (int16 S : Pcm) Peak = FMath::Max(Peak, FMath::Abs((int32)S));
	while (A < Pcm.Num() && FMath::Abs((int32)Pcm[A]) < Peak * Start) ++A;
	A = FMath::Max(A - Rate / 125, 0); // keep 8 ms of the attack
	const int32 Max = (int32)(MaxSeconds * Rate), N = FMath::Min(Pcm.Num() - A, Max);
	if (N <= 0) return;
	const bool bCut = Pcm.Num() - A > Max;
	Pcm = TArray<int16>(Pcm.GetData() + A, N);
	const int32 In = FMath::Min(Rate / 500, N), Out = bCut ? (int32)(N * .4f) : FMath::Min(Rate / 50, N);
	for (int32 i = 0; i < In; ++i) Pcm[i] = (int16)(Pcm[i] * (float)i / In);
	for (int32 i = 0; i < Out; ++i) Pcm[N - 1 - i] = (int16)(Pcm[N - 1 - i] * FMath::Square((float)i / Out));
}

void FZvAClip::CapPauses(float MaxSeconds)
{
	int32 Peak = 0;
	for (int16 S : Pcm) Peak = FMath::Max(Peak, FMath::Abs((int32)S));
	const int32 W = FMath::Max(Rate / 50, 1), Keep = FMath::Max((int32)(MaxSeconds * 50), 2);
	TArray<bool> Still;
	for (int32 i = 0; i < Pcm.Num(); i += W)
	{
		int32 Top = 0;
		for (int32 k = i; k < FMath::Min(i + W, Pcm.Num()); ++k) Top = FMath::Max(Top, FMath::Abs((int32)Pcm[k]));
		Still.Add(Top < Peak * .04f);
	}
	TArray<int16> Out;
	for (int32 n = 0; n < Still.Num();)
	{
		int32 E = n;
		while (E < Still.Num() && Still[E]) ++E;
		// Keep both ends of the silence, where words fade out and breaths come in.
		const int32 Run = E - n, Cut = FMath::Max(Run - Keep, 0), From = n + Keep / 2;
		const int32 End = Run ? E : n + 1;
		for (int32 k = n; k < End; ++k) if (!Cut || k < From || k >= From + Cut) Out.Append(Pcm.GetData() + k * W, FMath::Min(W, Pcm.Num() - k * W));
		n = End;
	}
	Pcm = MoveTemp(Out);
}

float FZvAClip::Punch() const
{
	const int32 W = FMath::Clamp(Rate / 20, 1, FMath::Max(Pcm.Num(), 1));
	double Sum = 0, Best = 0;
	for (int32 i = 0; i < Pcm.Num(); ++i)
	{
		Sum += FMath::Square((double)Pcm[i]);
		if (i >= W) Sum -= FMath::Square((double)Pcm[i - W]);
		Best = FMath::Max(Best, Sum);
	}
	return (float)(FMath::Sqrt(Best / W) / 32768);
}

void FZvAClip::Gain(float K)
{
	// Straight up to 60% of full scale, then rounded off, so a peaky take can be raised without cracking.
	for (int16& S : Pcm)
	{
		const float V = S * K / 32767, Size = FMath::Abs(V);
		S = (int16)(FMath::Sign(V) * (Size < .6f ? Size : .6f + .4f * FMath::Tanh((Size - .6f) / .4f)) * 32767);
	}
}

void FZvAClip::MakeLoop()
{
	const int32 N = FMath::Min(Rate / 16, Pcm.Num() / 4), Keep = Pcm.Num() - N;
	for (int32 i = 0; i < N; ++i)
	{
		const float T = (i + .5f) / N;
		Pcm[i] = (int16)FMath::Clamp(Pcm[i] * FMath::Sqrt(T) + Pcm[Keep + i] * FMath::Sqrt(1 - T), -32767.f, 32767.f);
	}
	Pcm.SetNum(Keep);
}

static constexpr float EngineLevel = .32f;

bool UZvAAudio::Init(UWorld* InWorld)
{
	World = InWorld;
	// Restarting a mission reloads the map; the sounds are the same, so keep them.
	static TMap<FName, TArray<FZvAClip>> Kept;
	if (Kept.Num()) { Clips = Kept; KeepLoop(TEXT("engine"), .32f, 1e9f); return true; }
	int32 Used = 0;
	TArray<FString> Files;
	if (Jobs.IsEmpty())
	{
		ReadFrom = FPlatformTime::Seconds();
		Synth();
		Files = FZvAClip::ListFolder(TEXT("SFX"));
		NumFiles = Files.Num();
		Clips.GetKeys(Names);
	}
	// Whatever has been recorded, and not only what there is a built-in sound for: creak_00002_.mp3 is a take of creak.
	for (const FString& File : Files)
	{
		const FString Base = FPaths::GetBaseFilename(File);
		const int32 Take = Base.Find(TEXT("_0"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		Names.AddUnique(Take > 0 ? *Base.Left(Take) : *Base);
	}
	// Longest useful length of each one-shot. The rapid ones are short so they do not pile up.
	static const TMap<FName, float> Longest = {
		{TEXT("hit25"), .4f}, {TEXT("gun40"), .75f}, {TEXT("gun105"), 2.6f}, {TEXT("hit40"), 2.2f}, {TEXT("hit105"), 5.f}, {TEXT("gun25"), .25f}, {TEXT("gun25_tail"), 1.8f},
		{TEXT("click"), .15f}, {TEXT("ready"), .9f}, {TEXT("squelch"), .5f}, {TEXT("warn"), .5f}, {TEXT("good"), .7f}, {TEXT("hit_stone"), .6f}, {TEXT("hit_wood"), .6f},
		{TEXT("hit_metal"), 1.f}, {TEXT("glass"), 1.6f}, {TEXT("splash"), 2.5f}, {TEXT("creak"), 1.6f}, {TEXT("collapse"), 5.5f},
		{TEXT("burst_air"), 3.5f}, {TEXT("burst_inside"), 4.5f}, {TEXT("ignite"), 2.f}, {TEXT("debris_metal"), 1.2f}, {TEXT("debris_stone"), 1.2f}, {TEXT("metal_bend"), 2.5f},
		{TEXT("dirt_rain"), 3.f}, {TEXT("smoke_whoosh"), 3.f}, {TEXT("gun30"), .4f}, {TEXT("missile_launch"), 3.f}, {TEXT("bomb_release"), 1.6f}, {TEXT("tree_fall"), 5.3f}, {TEXT("plane_pass"), 8.5f}, {TEXT("transport_land"), 8.5f}, {TEXT("cluster_open"), 2.f}, {TEXT("cluster_burst"), 4.5f}, {TEXT("napalm_burst"), 5.5f}, {TEXT("thunder_near"), 6.f}, {TEXT("thunder_far"), 8.f}};
	if (Jobs.IsEmpty()) for (const FName Name : Names) for (const FString& F : FZvAClip::FindTakes(Files, Name.ToString())) Jobs.Add({Name, F});
	const int32 Now_ = FMath::Min(32, Jobs.Num() - JobAt);
	ParallelFor(Now_, [this](int32 n)
	{
		FJob& J = Jobs[JobAt + n];
		if (!(J.bRead = FZvAClip::Load(J.Path, J.Clip))) return;
		J.Clip.Tidy();
		if (J.Name == TEXT("engine") || J.Name == TEXT("gun25_loop") || J.Name == TEXT("fire") || J.Name == TEXT("rotor") || J.Name == TEXT("truck_engine") || J.Name == TEXT("jungle_night") || J.Name == TEXT("river_flow") || J.Name == TEXT("space_drift") || J.Name == TEXT("minigun_loop") || J.Name == TEXT("paddy_night") || J.Name == TEXT("surf") || J.Name == TEXT("rain") || J.Name == TEXT("wind_strong") || J.Name == TEXT("laser_beam") || J.Name == TEXT("laser_hit")) J.Clip.MakeLoop();
		else
		{
			// These build up to their loudest moment, so the quiet start is part of the sound.
			static const TSet<FName> Slow = {TEXT("tree_fall"), TEXT("metal_bend"), TEXT("smoke_whoosh"), TEXT("cloud_rush"), TEXT("plane_pass"), TEXT("missile_launch"), TEXT("bomb_release"), TEXT("creak"), TEXT("ice_crack"), TEXT("chute_open"), TEXT("transport_land"), TEXT("power_snap"), TEXT("power_zap")};
			J.Clip.Trim(Longest.FindRef(J.Name) > 0 ? Longest.FindRef(J.Name) : 5.f, Slow.Contains(J.Name) ? .06f : .4f);
		}
	});
	if ((JobAt += Now_) < Jobs.Num()) return false;
	const float GunLevel = Clips[TEXT("gun25")][0].Punch();
	for (const FName Name : Names)
	{
		TArray<FZvAClip> Takes;
		// Every take ends up as loud as the built-in sound it replaces, so the mix holds and no take jumps out.
		const float Level = Clips.Contains(Name) ? Clips[Name][0].Punch() : GunLevel;
		for (FJob& J : Jobs)
		{
			if (J.Name != Name) continue;
			const float P = J.bRead ? J.Clip.Punch() : 0.f;
			if (P < .02f) { UE_LOG(LogZvA, Warning, TEXT("Skipped %s: %s"), *J.Path, J.bRead ? TEXT("it is silent") : TEXT("could not read it")); continue; }
			Takes.Add(MoveTemp(J.Clip));
		}
		if (Takes.IsEmpty()) continue;
		FString Lens;
		for (FZvAClip& C : Takes) { const float Was = C.Punch(); C.Gain(FMath::Min(Level / Was, 3.f)); Lens += FString::Printf(TEXT(" %.2f(%.2f>%.2f)"), C.Seconds(), Was, C.Punch()); }
		UE_LOG(LogZvA, Display, TEXT("ZVA_SOUND %s takes=%d target=%.2f seconds(level before>after)=%s"), *Name.ToString(), Takes.Num(), Level, *Lens);
		Used += Takes.Num();
		Clips.Add(Name, MoveTemp(Takes));
	}
	UE_LOG(LogZvA, Display, TEXT("ZVA_SOUND loading took %.2f s"), FPlatformTime::Seconds() - ReadFrom);
	UE_LOG(LogZvA, Display, TEXT("ZVA_SOUNDS %d of %d sound files in use"), Used, NumFiles);
	Kept = Clips;
	KeepLoop(TEXT("engine"), EngineLevel, 1e9f);
	Jobs.Empty();
	return true;
}

/** Never quite nothing: the mixer drops a silent sound, and a loop would not come back when turned up again. */
static float Level(FName Loop, float Volume) { const FZvAOptions& O = FZvAOptions::Get(); return FMath::Max(Volume * (Loop == TEXT("engine") ? O.Engine : O.Effects), .001f); }

void UZvAAudio::ApplyVolumes() { for (FZvAVoice& L : Loops) if (L.Loop == TEXT("engine") && L.Comp) L.Comp->SetVolumeMultiplier(Level(L.Loop, EngineLevel * Hush)); }

void UZvAAudio::KeepLoop(FName Name, float Volume, float For, FName Tail)
{
	const TArray<FZvAClip>* Takes = Clips.Find(Name);
	if (!Takes || !World.IsValid()) return;
	const double Until = World->GetTimeSeconds() + For;
	for (FZvAVoice& L : Loops) if (L.Loop == Name) { L.StopAt = Until; if (L.Comp) L.Comp->SetVolumeMultiplier(Level(Name, Volume)); return; }
	++Plays.FindOrAdd(Name);
	const int32 T = FMath::RandHelper(Takes->Num());
	FZvAVoice V = Start((*Takes)[T], Level(Name, Volume), 1.f);
	V.Loop = Name; V.Take = T; V.StopAt = Until;
	Loops.Add(V);
	Tails.Add(Name, Tail);
}

void UZvAAudio::Synth()
{
	auto Make = [this](const TCHAR* Name, float Sec, TFunctionRef<double(double t, double n)> Fn)
	{
		FZvAClip C;
		FRandomStream R(GetTypeHash(FString(Name)));
		C.Pcm.SetNum((int32)(Sec * C.Rate));
		for (int32 i = 0; i < C.Pcm.Num(); ++i)
			C.Pcm[i] = (int16)(FMath::Clamp(FMath::Tanh(Fn((double)i / C.Rate, R.FRand() * 2 - 1)), -1.0, 1.0) * 30000);
		Clips.Add(Name, {MoveTemp(C)});
	};
	const double Tau = 2 * UE_DOUBLE_PI;
	double L = 0, L2 = 0;
	auto Reset = [&] { L = L2 = 0; };
	auto Low = [&](double n, double k) { L += k * (n - L); L2 += k * (L - L2); return L2; };

	Make(TEXT("gun25"), .11f, [&](double t, double n) { return (Low(n, .55) * 2.2 + FMath::Sin(Tau * 95 * t)) * FMath::Exp(-t * 34); });
	Reset(); Make(TEXT("gun40"), .55f, [&](double t, double n) { return (Low(n, .28) * 4 + FMath::Sin(Tau * (75 - 40 * t) * t) * 1.6) * FMath::Exp(-t * 9); });
	Reset(); Make(TEXT("gun105"), 1.6f, [&](double t, double n) { return (Low(n, .14) * 9 + FMath::Sin(Tau * (52 - 14 * t) * t) * 2.6) * FMath::Exp(-t * 3.4); });
	Reset(); Make(TEXT("gun30"), .3f, [&](double t, double n) { return (Low(n, .42) * 3 + FMath::Sin(Tau * (92 - 60 * t) * t) * 1.4) * FMath::Exp(-t * 17); });
	Reset(); Make(TEXT("missile_launch"), 2.2f, [&](double t, double n) { return (Low(n, .1 + .3 * FMath::Exp(-t * 3)) * 6 + n * .25 * FMath::Exp(-t * 2)) * FMath::Min(1.0, t * 40) * FMath::Exp(-t * 1.7); });
	Reset(); Make(TEXT("bomb_release"), .8f, [&](double t, double n) { return FMath::Sin(Tau * 190 * t) * .8 * FMath::Exp(-t * 30) + Low(n, .3) * 3 * FMath::Exp(-t * 24) + Low(n, .08) * 3 * FMath::Exp(-FMath::Square((t - .3) * 7)); });
	Reset(); Make(TEXT("laser_beam"), 2.f, [&](double t, double n) { return FMath::Sin(Tau * 110 * t) * .5 + (FMath::Fmod(t * 220, 1.0) - .5) * .3 + FMath::Sin(Tau * 1760 * t) * .08 * (1 + FMath::Sin(Tau * 11 * t)) + Low(n, .5) * .5; });
	Reset(); Make(TEXT("hit25"), .22f, [&](double t, double n) { return Low(n, .2) * 5 * FMath::Exp(-t * 22); });
	Reset(); Make(TEXT("hit40"), .9f, [&](double t, double n) { return (Low(n, .09) * 10 + FMath::Sin(Tau * 44 * t)) * FMath::Exp(-t * 5.5); });
	Reset(); Make(TEXT("hit105"), 3.4f, [&](double t, double n) { return (Low(n, .035 + .05 * FMath::Exp(-t * 3)) * 26 + FMath::Sin(Tau * 31 * t) * 1.7) * FMath::Exp(-t * 1.5) * FMath::Min(1.0, t * 60); });
	Reset(); Make(TEXT("collapse"), 2.6f, [&](double t, double n) { return Low(n, .07) * 11 * FMath::Exp(-t * 1.5) * (0.55 + 0.45 * FMath::Sin(Tau * 9 * t + 3 * FMath::Sin(Tau * 3.1 * t))); });
	Reset(); Make(TEXT("splash"), 1.5f, [&](double t, double n) { return (Low(n, .05) * 14 * FMath::Exp(-t * 7) + (n - Low(n, .3)) * .35 * FMath::Exp(-FMath::Square((t - .5) * 2.6))) * FMath::Min(1.0, t * 80); });
	Reset(); Make(TEXT("hit_stone"), .4f, [&](double t, double n) { return (Low(n, .22) * 5 + FMath::Sin(Tau * 120 * t) * .6) * FMath::Exp(-t * 20); });
	Reset(); Make(TEXT("hit_wood"), .3f, [&](double t, double n) { return (Low(n, .4) * 2 + FMath::Sin(Tau * 310 * t) * .8 + FMath::Sin(Tau * 540 * t) * .4) * FMath::Exp(-t * 26); });
	Make(TEXT("hit_metal"), .8f, [&](double t, double n) { return (n * .3 * FMath::Exp(-t * 40) + FMath::Sin(Tau * 830 * t) * .4 + FMath::Sin(Tau * 1370 * t) * .3 + FMath::Sin(Tau * 2210 * t) * .2) * FMath::Exp(-t * 7); });
	Make(TEXT("creak"), 1.1f, [&](double t, double n) { const double Hz = 95 + 60 * FMath::Sin(t * 5) + 30 * t; return (FMath::Fmod(t * Hz, 1.0) - .5) * .5 * (.4 + .6 * FMath::Square(FMath::Sin(Tau * 6.5 * t))) * FMath::Min(1.0, t * 12) * FMath::Exp(-t * 2); });
	Reset(); Make(TEXT("burst_air"), 1.8f, [&](double t, double n) { return (n * 1.6 * FMath::Exp(-t * 45) + Low(n, .12) * 9 * FMath::Exp(-t * 3.2)) * FMath::Min(1.0, t * 400); });
	Reset(); Make(TEXT("burst_inside"), 2.6f, [&](double t, double n) { return (Low(n, .03) * 24 + FMath::Sin(Tau * (46 - 9 * t) * t) * 1.5) * FMath::Exp(-t * 2.1) * FMath::Min(1.0, t * 90); });
	Reset(); Make(TEXT("ignite"), 1.1f, [&](double t, double n) { return Low(n, .16) * 5 * FMath::Min(1.0, t * 7) * FMath::Exp(-FMath::Max(t - .15, 0.0) * 3.6); });
	// A handful of little strikes, each quieter than the last.
	auto Patter = [&](double t, double Hz, double Ring) { double V = 0; for (int32 k = 0; k < 6; ++k) { const double At = .075 * k + .018 * k * k, u = t - At; if (u > 0) V += FMath::Sin(Tau * Hz * (1 + .17 * (k * 7 % 5)) * u) * FMath::Exp(-u * Ring) * FMath::Pow(.72, k); } return V; };
	Make(TEXT("debris_metal"), 1.1f, [&](double t, double n) { return Patter(t, 1850, 19) * .4 + Patter(t, 3120, 26) * .25; });
	Reset(); Make(TEXT("debris_stone"), 1.f, [&](double t, double n) { return Patter(t, 240, 60) * .7 + Low(n, .35) * 2 * FMath::Exp(-t * 7); });
	Make(TEXT("metal_bend"), 1.7f, [&](double t, double n) { const double F = 150 + 70 * FMath::Sin(t * 3.3) + 18 * FMath::Sin(t * 41); return (FMath::Sin(Tau * F * t) + .6 * FMath::Sin(Tau * F * 2.76 * t) + .35 * FMath::Sin(Tau * F * 5.4 * t)) * (.6 + .4 * n) * .35 * FMath::Min(1.0, t * 6) * FMath::Exp(-t * 1.6); });
	Reset(); Make(TEXT("dirt_rain"), 2.2f, [&](double t, double n) { return ((n - Low(n, .3)) * .22 + (FMath::Abs(n) > .985 ? n * .9 : 0)) * FMath::Min(1.0, t * 5) * FMath::Exp(-t * 1.7); });
	Reset(); Make(TEXT("smoke_whoosh"), 2.4f, [&](double t, double n) { return Low(n, .025 + .03 * FMath::Square(FMath::Sin(Tau * .42 * t))) * 7 * FMath::Square(FMath::Sin(UE_DOUBLE_PI * t / 2.4)); });
	Reset(); Make(TEXT("rain"), 5.f, [&](double t, double n) { return (n - Low(n, .35)) * .17 + Low(n, .06) * 1.1 + (FMath::Abs(n) > .9965 ? n * .35 : 0); });
	Reset(); Make(TEXT("wind_strong"), 6.f, [&](double t, double n) { return Low(n, .02 + .018 * FMath::Square(FMath::Sin(Tau * t / 6))) * 9 * (.55 + .45 * FMath::Sin(Tau * t / 3)); });
	Reset(); Make(TEXT("thunder_near"), 4.5f, [&](double t, double n) { return (n * 1.5 * FMath::Exp(-t * 16) + Low(n, .03 + .08 * FMath::Exp(-t * 4)) * 24 * (.5 + .5 * FMath::Abs(FMath::Sin(Tau * .9 * t + 2 * FMath::Sin(Tau * .37 * t))))) * FMath::Exp(-t * .95) * FMath::Min(1.0, t * 200); });
	Reset(); Make(TEXT("thunder_far"), 6.f, [&](double t, double n) { return Low(n, .016) * 26 * (.35 + .65 * FMath::Square(FMath::Sin(Tau * .31 * t + FMath::Sin(Tau * .17 * t)))) * FMath::Min(1.0, t * 2) * FMath::Exp(-t * .5); });
	double Snap = 0;
	Reset(); Make(TEXT("fire"), 5.f, [&](double t, double n) { if (FMath::Abs(n) > .9988) Snap = 1; Snap *= .985; return Low(n, .05) * 2.4 * (.8 + .2 * FMath::Sin(Tau * .6 * t)) + n * Snap * .8; });
	Make(TEXT("glass"), .7f, [&](double t, double n) { return (n * .35 + FMath::Sin(Tau * 3900 * t) * .2 + FMath::Sin(Tau * 5230 * t) * .2) * FMath::Exp(-t * 9) * (.5 + .5 * FMath::Sin(Tau * 31 * t)); });
	Make(TEXT("click"), .05f, [&](double t, double n) { return (n * .5 + FMath::Sin(Tau * 1700 * t)) * FMath::Exp(-t * 110) * .7; });
	Reset(); Make(TEXT("ready"), .3f, [&](double t, double n) { return (Low(n, .5) * FMath::Exp(-FMath::Abs(t - .16) * 60) * 3 + n * FMath::Exp(-t * 60)) * .7; });
	Make(TEXT("squelch"), .14f, [&](double t, double n) { return n * .28 * (t < .12 ? 1 : 0); });
	Make(TEXT("good"), .32f, [&](double t, double n) { return FMath::Sin(Tau * (t < .11 ? 880 : 1320) * t) * .3 * FMath::Min(1.0, (.32 - t) * 14); });
	Make(TEXT("warn"), .5f, [&](double t, double n) { return (FMath::Fmod(t, .16) < .09 ? FMath::Sin(Tau * 740 * t) : 0) * .42; });
	Reset(); Make(TEXT("rotor"), 4.f, [&](double t, double n) { const double Beat = FMath::Pow(.5 + .5 * FMath::Sin(Tau * 11 * t), 5); return Low(n, .08) * 9 * (.12 + Beat) + FMath::Sin(Tau * 44 * t) * .35 * Beat + FMath::Sin(Tau * 610.25 * t) * .04; });
	Reset(); Make(TEXT("truck_engine"), 4.f, [&](double t, double n) { return (FMath::Fmod(t * 38, 1.0) - .5) * .5 + (FMath::Fmod(t * 57, 1.0) - .5) * .3 + FMath::Sin(Tau * 76 * t) * .3 + Low(n, .1) * 1.6; });
	// Every partial is a whole number of cycles in 4 s, so the loop has no click.
	Reset(); Make(TEXT("engine"), 4.f, [&](double t, double n) { return (FMath::Sin(Tau * 68 * t) * .5 + FMath::Sin(Tau * 102.25 * t) * .3 + FMath::Sin(Tau * 136 * t) * .22 + Low(n, .06) * 2.2) * (.85 + .15 * FMath::Sin(Tau * 1.25 * t)); });
}

FZvAVoice UZvAAudio::Start(const FZvAClip& Clip, float Volume, float Pitch)
{
	FZvAVoice V;
	if (!World.IsValid() || Clip.Pcm.IsEmpty()) return V;
	V.Wave = NewObject<USoundWaveProcedural>(this);
	V.Wave->SetSampleRate(Clip.Rate);
	V.Wave->NumChannels = 1;
	V.Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	V.Wave->SoundGroup = SOUNDGROUP_Default;
	V.Wave->bLooping = false;
	V.Wave->QueueAudio((const uint8*)Clip.Pcm.GetData(), Clip.Pcm.Num() * sizeof(int16));
	V.Comp = UGameplayStatics::SpawnSound2D(World.Get(), V.Wave, Volume, Pitch, 0.f, nullptr, false, false);
	V.StopAt = World->GetTimeSeconds() + Clip.Seconds() / FMath::Max(Pitch, .1f) + .15;
	return V;
}

void UZvAAudio::Play(FName Name, float Volume, float Pitch, float Delay)
{
	if (Delay > 0) { Pending.Add({Name, Volume, Pitch, Delay}); return; }
	const TArray<FZvAClip>* Takes = Clips.Find(Name);
	if (!Takes) return;
	const FZvAClip* Clip = &(*Takes)[FMath::RandHelper(Takes->Num())];
	++Plays.FindOrAdd(Name);
	if (Voices.Num() >= 32)
	{
		if (Voices[0].Comp) Voices[0].Comp->Stop();
		Voices.RemoveAt(0);
	}
	Voices.Add(Start(*Clip, FMath::Max(Volume * FZvAOptions::Get().Effects, .001f), Pitch));
}

void UZvAAudio::PlaySparse(FName Name, float Gap, float Volume, float Pitch, float Delay)
{
	if (!World.IsValid()) return;
	double& Next = NextAt.FindOrAdd(Name);
	const double Now = World->GetTimeSeconds();
	if (Now < Next) return;
	Next = Now + Gap;
	Play(Name, Volume, Pitch, Delay);
}

int32 UZvAAudio::PrepareVoices(const TArray<TPair<FString, bool>>& IdAndFilter)
{
	const TArray<FString> Files = FZvAClip::ListFolder(TEXT("Voice"));
	for (const TPair<FString, bool>& L : IdAndFilter)
	{
		const TArray<FString> Takes = FZvAClip::FindTakes(Files, L.Key);
		if (Takes.IsEmpty()) continue;
		const FString Path = Takes[FMath::RandHelper(Takes.Num())];
		Speeches.Add(L.Key, Async(EAsyncExecution::ThreadPool, [Path, bFilter = L.Value]
		{
			FZvAClip C;
			if (!FZvAClip::Load(Path, C)) { UE_LOG(LogZvA, Warning, TEXT("Could not read voice %s"), *Path); return FZvAClip(); }
			C.Tidy();
			if (bFilter) { C.CapPauses(.45f); C.RadioFilter(); }
			if (const float P = C.Punch(); P > .02f) C.Gain(FMath::Min(.42f / P, 4.f)); // one level for every speaker and take
			return C;
		}).Share());
	}
	return Speeches.Num();
}

float UZvAAudio::PlayVoice(const FString& Id)
{
	StopVoice();
	const TSharedFuture<FZvAClip>* F = Speeches.Find(Id);
	if (!F || F->Get().Pcm.IsEmpty()) return 0.f;
	Speech = Start(F->Get(), FMath::Max(1.25f * FZvAOptions::Get().Voices, .001f), 1.f);
	return F->Get().Seconds();
}

void UZvAAudio::StopVoice()
{
	if (Speech.Comp) Speech.Comp->Stop();
	Speech = FZvAVoice();
}

void UZvAAudio::Tick(float Dt)
{
	if (!World.IsValid()) return;
	for (int32 i = Pending.Num() - 1; i >= 0; --i)
	{
		if ((Pending[i].Delay -= Dt) > 0) continue;
		const FPending P = Pending[i];
		Pending.RemoveAtSwap(i);
		Play(P.Name, P.Volume, P.Pitch);
	}
	const double Now = World->GetTimeSeconds();
	for (int32 i = Voices.Num() - 1; i >= 0; --i)
	{
		if (Now < Voices[i].StopAt) continue;
		if (Voices[i].Comp) Voices[i].Comp->Stop();
		Voices.RemoveAt(i);
	}
	if (Speech.Comp && Now >= Speech.StopAt) StopVoice();
	for (int32 i = Loops.Num() - 1; i >= 0; --i)
	{
		FZvAVoice& L = Loops[i];
		if (Now >= L.StopAt)
		{
			if (L.Comp) L.Comp->FadeOut(.05f, 0.f);
			const FName Tail = Tails.FindRef(L.Loop);
			Loops.RemoveAt(i);
			if (!Tail.IsNone()) Play(Tail, .5f);
			continue;
		}
		const FZvAClip& E = Clips[L.Loop][L.Take];
		if (L.Wave && L.Wave->GetAvailableAudioByteCount() < E.Pcm.Num())
			L.Wave->QueueAudio((const uint8*)E.Pcm.GetData(), E.Pcm.Num() * sizeof(int16));
	}
}

void UZvAAudio::Shutdown()
{
	for (FZvAVoice& V : Voices) if (V.Comp) V.Comp->Stop();
	Voices.Reset();
	StopVoice();
	for (FZvAVoice& L : Loops) if (L.Comp) L.Comp->Stop();
	Loops.Reset();
	for (auto& S : Speeches) S.Value.Wait();
}
