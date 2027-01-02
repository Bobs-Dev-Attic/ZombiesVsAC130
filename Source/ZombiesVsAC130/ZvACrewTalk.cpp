// What the crew say to each other while they work. Mission lines always go first; these fill the quiet.
#include "ZvAMission.h"
#include "ZvAAudio.h"
#include "ZvACombat.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvAUnits.h"
#include "ZvAWorld.h"

/** Queues one of several lines if nobody is talking. The first Id also names the kind of remark, which rests for Cd seconds. */
bool AZvAMission::Chat(std::initializer_list<const TCHAR*> Pick, float Cd, float Rest)
{
	const double T = GetWorld()->GetTimeSeconds();
	const FName Kind(*(FString(*Pick.begin()) + TEXT("_kind")));
	const double* Was = LastSaid.Find(Kind);
	if (!Quiet() || ChatRest > 0 || (Was && T - *Was < Cd)) return false;
	// Whichever has gone unsaid the longest, so nothing repeats until the others have had a turn.
	const TCHAR* Line = nullptr;
	double Old = 1e12;
	for (const TCHAR* Id : Pick)
	{
		const double* L = LastSaid.Find(Id);
		const double At = (L ? *L : -1e6) + FMath::FRandRange(0.f, 5.f);
		if (At < Old) { Old = At; Line = Id; }
	}
	LastSaid.Add(Kind, T);
	LastSaid.Add(Line, T);
	Chatter.Add({Line, T + 4});
	ChatRest = Rest;
	return true;
}

/** A back-and-forth. It may be interrupted by mission lines and picks up again afterwards. */
void AZvAMission::Talk(std::initializer_list<const TCHAR*> Ids, float Patience)
{
	const double T = GetWorld()->GetTimeSeconds() + Patience;
	for (const TCHAR* I : Ids) Chatter.Add({I, I == *Ids.begin() ? T : T + 25, I != *Ids.begin()});
}

void AZvAMission::OnGuidedAway(EZvAWeapon W)
{
	if (Phase != EZvAPhase::Live) return;
	ChatRest = 0; // a launch is always worth calling if the intercom is free
	const bool bLast = AZvAGameMode::Get(this)->Gunship->Ammo[(int32)W] == 0;
	switch (W)
	{
	case EZvAWeapon::Griffin: if (bLast) Talk({TEXT("GST_020")}, 9); else Chat({TEXT("GST_010"), TEXT("GST_011")}, 3); break;
	case EZvAWeapon::Hellfire: if (bLast) Talk({TEXT("GST_021")}, 9); else Chat({TEXT("GST_012"), TEXT("GST_013")}, 3); break;
	case EZvAWeapon::SmallGlide: if (bLast) Talk({TEXT("GST_022")}, 9); else Chat({TEXT("GST_014")}, 3); break;
	case EZvAWeapon::SmallBomb: if (bLast) Talk({TEXT("GST_023")}, 9); else Chat({TEXT("GST_015")}, 3); break;
	case EZvAWeapon::Cluster: Chat({TEXT("CST_030")}, 14); break;
	case EZvAWeapon::Napalm: Chat({TEXT("CST_031")}, 14); break;
	case EZvAWeapon::Moab: Talk({TEXT("CST_032")}, 9); break;
	default: break;
	}
}

void AZvAMission::TickCrewTalk(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAGunship* S = G->Gunship;
	const AZvAUnits* U = G->Units;
	ChatRest -= Dt;

	// How the last big round did, once the blast has finished rolling out.
	if (Watch.In > 0 && (Watch.In -= Dt) <= 0)
	{
		const int32 Got = U->Kills[Watch.W] - Watch.Kills;
		int32 Near = 0;
		for (const AZvAUnits::FUnit& Z : U->Units) Near += Z.IsZombie() && FVector::Dist2D(Z.P, Watch.P) < 45 * M;
		if (Watch.bOurs)
		{
			// A warning worth waiting for a gap in the traffic.
			const double T = GetWorld()->GetTimeSeconds();
			if (T - LastOurs > 15) { LastOurs = T; Talk({FMath::RandBool() ? TEXT("CTK_010") : TEXT("CTK_011")}, 11); }
		}
		else if (G->WorldGen->Collapses > Watch.Fallen && Chat({TEXT("CTK_050")}, 40)) Talk({TEXT("CTK_051")}, 9);
		else if (U->Crawlers > Watch.Crawlers && Got > 0 && Got < 5 && Chat({TEXT("CTK_034")}, 60)) {}
		else if (Got >= 10 && Chat({TEXT("CTK_105")}, 45)) {}
		else if (Got >= 5 && Near <= 2) Chat({TEXT("CTK_033"), TEXT("CTK_032")}, 16);
		else if (Got >= 4) Chat({TEXT("CTK_030"), TEXT("CTK_031"), TEXT("CTK_032")}, 16);
		else if (Got == 0 && Near >= 3) Chat({TEXT("CTK_035")}, 25);
		else if (ZvASpec((EZvAWeapon)Watch.W).Guide != EZvAGuide::None) Chat({TEXT("GST_017")}, 10);
	}

	// Loader: the howitzer is ready again.
	const float Big = S->Cooldown[(int32)EZvAWeapon::Gun105];
	if (Big <= 0 && WasBig > 0 && S->Weapon == EZvAWeapon::Gun105) Chat({TEXT("CTK_040"), TEXT("CTK_041")}, 20);
	WasBig = Big;

	// Running out, once for each gun.
	for (EZvAWeapon W : S->Load)
	{
		const FZvAWeaponSpec& Sp = ZvASpec(W);
		const int32 Bit = 1 << (int32)W, A = S->Ammo[(int32)W];
		if (Sp.Guide != EZvAGuide::None || W == EZvAWeapon::Flare) continue;
		if (A == 0 && !(SaidEmpty & Bit)) { if (Chat({TEXT("CTK_043")}, 0)) SaidEmpty |= Bit; }
		else if (A > 0 && A < S->Full[(int32)W] * .15f && !(SaidLow & Bit)) { if (Chat({TEXT("CTK_042")}, 0)) SaidLow |= Bit; }
	}
	if (S->Weapon == EZvAWeapon::Gun105 && LiveTime > 8 && U->NearestFriendly(S->Aim) < ZvASpec(EZvAWeapon::Gun105).Danger) Chat({TEXT("CTK_103")}, 40);
	if (S->bJammedHot) Chat({TEXT("TRN_022")}, 25);
	const bool bIr = S->Sensor != EZvASensor::Day;
	if (!bIr || LiveTime < 3) bWasIr = bIr;
	else if (!bWasIr) bWasIr = Chat({TEXT("CTK_063")}, 60);

	// Three seconds to go on something that takes a while to arrive.
	TArray<TPair<FVector, float>> Air;
	G->Combat->Guided(Air);
	float Next = 99;
	for (const auto& A : Air) Next = FMath::Min(Next, A.Value);
	if (Next < 3.3f && WasNext >= 3.3f && WasNext < 90 && Quiet()) { ChatRest = 0; Chat({TEXT("GST_016")}, 12, 1); }
	WasNext = Next;

	// The slower remarks only need a look now and then.
	if ((LookIn -= Dt) > 0) return;
	LookIn = .5f;
	const int32 Dead = U->CountZombies();
	StillFor = Dead == 0 ? StillFor + .5f : 0;
	if (LiveTime > 12 && StillFor > 5 && Chat({TEXT("CTK_060"), TEXT("CTK_062"), TEXT("CTK_104")}, 30)) Talk({TEXT("CTK_061")}, 8);
	if (!bGreenAsked && LiveTime > 62 && Index > 0 && Index != (int32)EZvAJob::Convoy && Index < (int32)EZvAJob::Pass && Quiet() && ChatRest <= 0) { bGreenAsked = true; Talk({TEXT("CTK_007"), TEXT("CTK_008")}, 15); }

	// Point out a group outside the picture, in the gunner's own terms: left, right, top or bottom of the screen.
	if (S->bExternal || !Quiet() || ChatRest > 0 || LiveTime < 10) return;
	const FVector Fwd = (S->Aim - S->GetActorLocation()).GetSafeNormal2D(), Rt(-Fwd.Y, Fwd.X, 0);
	const double Half = S->SlantRange() * FMath::Tan(FMath::DegreesToRadians(S->CurrentFov() / 2));
	int32 Side[4] = {};
	for (const AZvAUnits::FUnit& Z : U->Units)
	{
		if (!Z.IsZombie()) continue;
		const FVector D = Z.P - S->Aim;
		// Looking down at a slant squeezes the picture from top to bottom.
		const double X = D | Rt, Y = (D | Fwd) * .65;
		if (FMath::Max(FMath::Abs(X), FMath::Abs(Y) * 1.78) < Half * 1.05 || D.Size2D() > 190 * M) continue;
		++Side[FMath::Abs(X) > FMath::Abs(Y) ? (X < 0 ? 0 : 1) : (Y > 0 ? 2 : 3)];
	}
	int32 B = 0;
	for (int32 i = 1; i < 4; ++i) if (Side[i] > Side[B]) B = i;
	if (Side[B] < 5) return;
	static const TCHAR* Call[4] = {TEXT("CTK_020"), TEXT("CTK_021"), TEXT("CTK_022"), TEXT("CTK_023")};
	const double Now_ = GetWorld()->GetTimeSeconds();
	if (Now_ - LastMovers < 22) return;
	if (Chat({Call[B]}, 30)) { LastMovers = Now_; if ((Movers++ & 1) == 0) Talk({Movers & 2 ? TEXT("CTK_024") : TEXT("CTK_025")}, 5); }
}

/** What the crew says about the weather. */
void AZvAMission::TickWeather()
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	FZvAWeather& Sky = G->Weather;
	AZvAGunship* S = G->Gunship;
	if (G->Audio)
	{
		if (Sky.Now.Rain > .05f) G->Audio->KeepLoop(TEXT("rain"), .05f + .16f * Sky.Now.Rain, .5f);
		const float Blow = (float)Sky.Air().Size2D() / M;
		if (Blow > 5) G->Audio->KeepLoop(TEXT("wind_strong"), FMath::Min(.22f, (Blow - 4) * .018f), .5f);
	}
	if (Index == 0) return;
	if (Sky.Cast.Changes.IsValidIndex(Sky.Called) && LiveTime > Sky.Cast.Changes[Sky.Called].At - 15) Say({Sky.Cast.Changes[Sky.Called++].Call});
	if (!bWindTold && LiveTime > 34 && Sky.Now.Wind >= 4.5f)
		bWindTold = Call(Sky.Help >= 1 ? TEXT("WTH_010") : Sky.Help > 0 ? TEXT("WTH_011") : TEXT("WTH_012"), 9999, 8);
	if (LiveTime > 24 && S->Era == EZvAPlane::Pick)
	{
		const bool bTh = S->Sensor != EZvASensor::Day;
		const float Mine = Sky.See(bTh), Other = Sky.See(!bTh);
		if (Mine < .6f && Other > Mine + .2f) Call(!bTh ? TEXT("WTH_030") : Sky.Now.Rain > Sky.Now.Heat ? TEXT("WTH_050") : TEXT("WTH_031"), 60);
	}
	if (Sky.IsGusting() && Sky.Now.Wind * Sky.Now.Gusts > 4) Call(TEXT("WTH_020"), 55, 2);
	// The fog has thinned enough to go back to the day camera.
	if (Sky.Cast.From.Fog > .5f && Sky.Now.Fog < .46f) Call(TEXT("WTH_032"), 9999, 6);
	if (Sky.Flash() > .4f && S->bOld && G->Units->CountZombies() > 6) Call(TEXT("WTH_051"), 50, 3);
	if (Sky.Mud > .6f && LiveTime > 20) Call(TEXT("WTH_052"), 9999, 8);
	Blind = !S->bExternal && Sky.Hides(S->GetActorLocation(), S->Aim) ? Blind + GetWorld()->GetDeltaSeconds() : 0;
	if (!S->bLow && Sky.Now.Cloud > .3f && LiveTime > 20 && Blind > 2) { if (!Call(TEXT("WTH_060"), 9999, 6)) Call(TEXT("WTH_061"), 45, 3); }
	if (bStruck) { bStruck = false; Call(TEXT("WTH_053"), 60, 4); }
	if (bDrifted) { bDrifted = false; Call(TEXT("WTH_021"), 50, 3); }
}

void AZvAMission::OnOrbit(bool bDown)
{
	if (!Call(bDown ? TEXT("WTH_062") : TEXT("WTH_063"), 20, 3)) AZvAGameMode::Get(this)->Sound(TEXT("click"), .5f);
}
