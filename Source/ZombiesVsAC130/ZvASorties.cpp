// The support missions: what happens in each, and how it is won and lost.
#include "ZvAMission.h"
#include "ZvAOptions.h"
#include "ZvAScene.h"
#include "ZvAAudio.h"
#include "ZvABoat.h"
#include "ZvACombat.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvARides.h"
#include "ZvASupply.h"
#include "ZvATerrain.h"
#include "ZvATransport.h"
#include "ZvAStreet.h"
#include "ZvAWorks.h"
#include "ZvAWorld.h"
#include "Algo/Reverse.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

static const FLinearColor Amber(1.f, .72f, .2f), Red(1.f, .25f, .18f), Green(.35f, 1.f, .5f), Blue(.3f, .7f, 1.f);

const FZvAMissionDef& ZvAMissionDef(int32 I)
{
	if (I == (int32)EZvAJob::Custom) return ZvASceneDef();
	static const FZvAMissionDef D[(int32)EZvAJob::Custom] = {
		{TEXT("Training sortie"), TEXT("Range Kilo, dusk"), TEXT("Learn the cameras and the Spooky's three guns on the range. The day does not end the way anyone planned."),
			TEXT(""), TEXT(""), TEXT("SHELTER HELD"), TEXT("Crew rated for combat"), EZvALook::Dusk},
		{TEXT("Last lift from Mercy"), TEXT("Mercy Clinic, dawn"), TEXT("Twenty-four survivors are barricaded inside a clinic. Keep the building standing while a helicopter makes three trips for them."),
			TEXT("Protect the clinic until everyone is flown out"), TEXT("The clinic can fall to your shells as well as theirs. Clear the helipad before each landing"), TEXT("CLINIC EVACUATED"), TEXT("The last helicopter is away"), EZvALook::Dawn},
		{TEXT("Hold the bridge"), TEXT("Stonewater crossing, overcast"), TEXT("Refugees are walking in from the west with the dead behind them. The bridge is their only way over, so do not drop it yourself."),
			TEXT("Hold the bridge until the refugees are across"), TEXT("Your 105 can break the bridge. Hit the far bank. Brutes will try to pound it down"), TEXT("BRIDGE HELD"), TEXT("The last group is across"), EZvALook::Overcast},
		{TEXT("Three lights"), TEXT("Town centre, midday"), TEXT("The clinic, the school and the fire station still have power and people. They will be attacked from every side. Lose two and the town is gone."),
			TEXT("Defend the clinic, school and fire station"), TEXT("Three places, one gunship. Watch the health of each and go where you are needed"), TEXT("TOWN DEFENDED"), TEXT("The lights are still on"), EZvALook::Noon},
		{TEXT("Long haul"), TEXT("Main supply route, dusk"), TEXT("Five vehicles have to cross the infected town. They push cars aside, but roadblocks are yours to clear. Three have to make it."),
			TEXT("Escort the convoy through town"), TEXT("Clear the road ahead. When the column stops, break the roadblock with something heavier than bullets"), TEXT("CONVOY THROUGH"), TEXT("The column reached the highway"), EZvALook::Dusk},
		{TEXT("Dustoff at midnight"), TEXT("North woods, night"), TEXT("A rescue helicopter is down in the woods with ten people around it. Hold the tree line in thermal until the next one can land."),
			TEXT("Protect the crash site until rescue arrives"), TEXT("T changes the camera. People show hotter than the dead. Trees hide what is close"), TEXT("CREW RECOVERED"), TEXT("Everyone who could walk is aboard"), EZvALook::Night},
		{TEXT("Over the top"), TEXT("Ho Chi Minh Trail, Laos, 1970, night"), TEXT("The dead own the Trail, and one mountain pass is the only way out for five trucks. Clear it in an AC-130A, the first Spectre, which sees by night telescope and can hear engines."),
			TEXT("Clear the pass, then get the trucks over it"), TEXT("T swaps telescope and infrared. The truck finder ticks faster near a running engine"), TEXT("PASS OPEN"), TEXT("The trucks are down in the valley"), EZvALook::Moon, EZvAPlace::Pass, EZvAPlane::AC130A},
		{TEXT("Until first light"), TEXT("Mekong Delta, South Vietnam, 1965, night"), TEXT("A small camp is surrounded in the dark. Fly the first Spooky, an AC-47 with three miniguns. It has no night camera, so you bring the light."),
			TEXT("Hold the camp until first light"), TEXT("2 drops a flare where you aim. The camp's guns need the light as much as you do"), TEXT("THE CAMP HELD"), TEXT("The sun is up over the delta"), EZvALook::Night, EZvAPlace::Delta, EZvAPlane::AC47},
		{TEXT("Morning at Salines"), TEXT("Point Salines, Grenada, 1983, dawn"), TEXT("Trucks are parked across the only runway. Cover the Rangers in an AC-130H Spectre while they move them, then bring in the transport for the students."),
			TEXT("Cover the Rangers while they clear the runway"), TEXT("The 20mm will not harm the runway. The 40 and the 105 leave holes in it, and a transport cannot land on holes"), TEXT("RUNWAY OPEN"), TEXT("The transport is away over the sea"), EZvALook::Dawn, EZvAPlace::Island, EZvAPlane::AC130H},
		{TEXT("Highway Thirteen"), TEXT("An Loc, South Vietnam, 1972, night"), TEXT("The road is cut and the dead hold half the town. Cover four supply drops from an AC-130E, the first Spectre to carry a 105mm howitzer."),
			TEXT("Help Hammer bring in three of the four supply drops"), TEXT("The dead come out of three big buildings in the north. Bring those down with the 105, and keep big shells off the crates"), TEXT("TOWN HELD"), TEXT("The south half has food and ammunition"), EZvALook::Moon, EZvAPlace::AnLoc, EZvAPlane::AC130E},
		{TEXT("The Pacora Crossing"), TEXT("Pacora River, Panama, 1989, night"), TEXT("A garrison has turned and its trucks are rolling for the city. One small team holds the only bridge. Stop the column from an AC-130H Spectre."),
			TEXT("Stop the trucks. If three get through, the city is lost"), TEXT("Trucks drive round wrecks on the road, but not on the bridge. They unload where they stop. Use the 105 on the road and the 40 on the bridge, which has to be standing at dawn"), TEXT("BRIDGE HELD"), TEXT("The relief column has the bridge"), EZvALook::Moon, EZvAPlace::Panama, EZvAPlane::AC130H},
		{TEXT("Falling Down"), TEXT("Tower Bridge, London, night, fog"), TEXT("The last boats out of London are loading on the north bank, and the roadway of Tower Bridge is jammed down. Bring everyone across, then drop it before the horde follows."),
			TEXT("Cover the crossing, then drop the roadway"), TEXT("T changes to thermal, which sees through fog. Wait for the order, then put the 105 on the middle of the span. Both towers must stand"), TEXT("THE BOATS ARE AWAY"), TEXT("Nothing followed them over the river"), EZvALook::Mist, EZvAPlace::London},
		{TEXT("Thin Ice"), TEXT("Moscow River, midwinter, snow"), TEXT("The last trucks out of Moscow are loading on Red Square. The bridge is down, but the river has frozen hard, and the dead are walking over it behind the survivors."),
			TEXT("Hold Red Square until the trucks leave"), TEXT("The 40 and the 105 break the ice, and whoever stands on it goes under. Holes freeze over in under a minute. Our people need a way across too"), TEXT("THE TRUCKS ARE AWAY"), TEXT("The river kept the rest"), EZvALook::Overcast, EZvAPlace::Moscow},
		{TEXT("School run"), TEXT("Maple Falls, Iowa, dusk"), TEXT("The power is still on in Maple Falls, and so is the school bus. Four families are waiting along its old route. See it round the town and out again."),
			TEXT("Cover the school bus while it picks up four families"), TEXT("Hit a power pole and the sparks draw the dead onto the live wire. It kills our people too, so drop poles well away from the families"), TEXT("EVERYONE IS ABOARD"), TEXT("The school bus is on the highway"), EZvALook::Dusk, EZvAPlace::Suburb},
		{TEXT("The Hill"), TEXT("The Capitol, Washington DC, dawn"), TEXT("The last people in Washington are hiding in the Court, the Library and the House offices. Helicopters will take them off the East Plaza of the Capitol, if they can get there."),
			TEXT("Cover three groups to the plaza, and keep the Capitol standing"), TEXT("The west lawn is open ground, so use the big guns there. On the plaza side, use small ones. Your shells can bring down the dome too"), TEXT("THE HILL IS CLEAR"), TEXT("The last helicopter is over the river"), EZvALook::Dawn, EZvAPlace::Capitol},
		{TEXT("Forty-Second Street"), TEXT("Midtown, New York City, dusk"), TEXT("Three groups are coming out of Grand Central and walking to helicopters in Bryant Park. The dead pour down the avenues from both ends. Close the avenues."),
			TEXT("Get the people from Grand Central to Bryant Park"), TEXT("Bring down a marked tower and it blocks the avenue beside it. Do it before our people are underneath"), TEXT("MIDTOWN IS EMPTY"), TEXT("The last helicopter cleared the rooftops"), EZvALook::Dusk, EZvAPlace::Midtown},
		{TEXT("The Long Shadow"), TEXT("The Pyramids, Giza, Egypt, midday"), TEXT("People have been hiding among the tombs at Giza for a month. Four army trucks wait by the Great Pyramid, and the dead are climbing up from Cairo to the plateau."),
			TEXT("Get everyone to the trucks, and hold the camp until they leave"), TEXT("Dust is blowing in from the desert. T changes to thermal, which sees through it. The pyramids can take anything. The Sphinx cannot"), TEXT("THE TRUCKS ARE AWAY"), TEXT("Only footprints left on the plateau"), EZvALook::Noon, EZvAPlace::Giza},
		{TEXT("The Long Wall"), TEXT("The Great Wall, north of Beijing, dawn"), TEXT("The Great Wall is doing its old job again, but it is broken in three places. A village shelters behind it. Cover the squad that is closing the gaps with stone."),
			TEXT("Cover the squad while it closes three breaches"), TEXT("They cannot work with four of the dead on top of them. Your 105 breaks the wall too, and every hole is one more way in"), TEXT("THE WALL HOLDS"), TEXT("Nothing came through that day"), EZvALook::Dawn, EZvAPlace::Wall},
		{TEXT("Roof of the World"), TEXT("A mountain monastery, Tibet, overcast, snow"), TEXT("A monastery high in the mountains has taken in everyone from the valley. The air is so thin that a helicopter can lift only ten at a time. Snow hangs over both ways in."),
			TEXT("Cover the walk down to the helicopters, and keep the monastery standing"), TEXT("Put the 105 into a marked snow shelf and it comes down on whoever is below. There are only four, so wait for a crowd"), TEXT("THE VALLEY IS EMPTY"), TEXT("The flags are still flying"), EZvALook::Overcast, EZvAPlace::Tibet},
		{TEXT("Last Ferry"), TEXT("Sydney Opera House, Australia, dusk"), TEXT("The ferries still run on Sydney Harbour, and the Opera House is the last stop. Keep the wharf clear while people get aboard."),
			TEXT("Hold the wharf while the ferries load"), TEXT("If a ferry does not answer its radio, it is full of the dead. Sink it before it reaches the wharf. Do not hit the others"), TEXT("THE HARBOUR IS CLEAR"), TEXT("The last ferry is past the bridge"), EZvALook::Dusk, EZvAPlace::Sydney},
		{TEXT("The Needle"), TEXT("The Space Needle, Seattle, night, rain"), TEXT("Forty-two people are at the top of the Space Needle. The elevator brings five down at a time, as long as the power station beside it is running."),
			TEXT("Get everyone down the Needle and into the helicopters"), TEXT("The elevator stops while five of the dead are at the power station. Keep heavy shells away from both"), TEXT("THE NEEDLE IS EMPTY"), TEXT("Somebody left the lights on"), EZvALook::Moon, EZvAPlace::Seattle},
	};
	return D[FMath::Clamp(I, 0, (int32)EZvAJob::Custom - 1)];
}

/** Metres along the bus route, for the front of the column. The bus is one length behind. */
static const double SchoolStops[4] = {220 + 24, 414 + 24, 574 + 24, 672 + 24};
static const FVector BridgeC(-160 * M, 0, 0), Block(-116 * M, 0, 0), CrashC(40 * M, -290 * M, 0), CrashPad(66 * M, -276 * M, 0);
static constexpr double FieldBlock[] = {-150, 10, 165}; // where the runway is blocked, in metres
static constexpr int32 RescueMaxLost = 14, BridgeMaxLost = 15, TownMaxLost = 16, CrashMinAlive = 5, ConvoyMinLeft = 3;

void AZvAMission::TickMenu()
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (PhaseTime < .4f || G->Flight) return;
	const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero, EKeys::Hyphen, EKeys::Equals, EKeys::LeftBracket, EKeys::RightBracket, EKeys::Semicolon, EKeys::Apostrophe, EKeys::Comma, EKeys::Period, EKeys::Slash, EKeys::Backslash, EKeys::Tilde, EKeys::Insert};
	static_assert(UE_ARRAY_COUNT(Keys) >= NumMissions);
	const int32 Was = Choice;
	for (int32 i = 0; i < NumMissions; ++i) if (Pressed({Keys[i]})) Choice = i;
	if (Pressed({EKeys::Down, EKeys::S, EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down})) Choice = (Choice + 1) % NumMissions;
	if (Pressed({EKeys::Up, EKeys::W, EKeys::MouseScrollUp, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up})) Choice = (Choice + NumMissions - 1) % NumMissions;
	if (Pressed({EKeys::Left, EKeys::Right, EKeys::A, EKeys::D, EKeys::Tab, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right})) { if (PlaneOf(Choice) != EZvAPlane::Pick || Choice == (int32)EZvAJob::Custom) G->Sound(TEXT("warn"), .25f); else { G->Sound(TEXT("click"), .5f, .8f); PickAircraft(!bPickGhost); } }
	if (Choice == Was && G->Weather.Flown != FZvAWeather::Mode()) G->Weather.Load(Choice); // the option was changed
	if (Choice != Was) { G->Sound(TEXT("click"), .5f); Choose(Choice); }
	// Not the mouse button: the click that gives the editor's game window focus would start training.
	if (!Pressed({EKeys::SpaceBar, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_Special_Right}) && !(bBot && PhaseTime > 4)) return;
	Depart();
}

const TCHAR* AZvAMission::Locals() { return ZvAPlace() == EZvAPlace::London ? TEXT("LANCER") : ZvAPlace() == EZvAPlace::Moscow ? TEXT("VOLGA") : ZvAPlace() == EZvAPlace::Giza ? TEXT("FALCON") : ZvAPlace() == EZvAPlace::Wall ? TEXT("RAMPART") : ZvAPlace() == EZvAPlace::Tibet ? TEXT("SUMMIT") : ZvAPlace() == EZvAPlace::Sydney ? TEXT("HARBOUR") : TEXT("HAMMER"); }

void AZvAMission::Choose(int32 I)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	Choice = I;
	G->WorldGen->SetLook(ZvAMissionDef(I).Look);
	G->Weather.Load(I);
	if (PlaneOf(I) != G->Gunship->Era || G->Gunship->bOwn || I == (int32)EZvAJob::Custom) Dress();
}

void AZvAMission::Depart()
{
	if (FZvAOptions::Get().bFlight && !bBot) AZvAGameMode::Get(this)->StartFlight(Choice, false);
	else Launch();
}

void AZvAMission::Launch()
{
	// Nothing has been damaged while the menu was up, so this world will do.
	if (ZvAMissionDef(Choice).Land != ZvAPlace()) { AZvAGameMode::Get(this)->Restart(Choice, 0); return; } // unless it is the wrong landscape
	Index = Choice;
	Go(Index > 0 ? EZvAPhase::Live : EZvAPhase::Intro);
}

FVector AZvAMission::Ground(int32 I) const
{
	const AZvAGameMode* G = AZvAGameMode::Get(this);
	const AZvAWorld* World = G->WorldGen;
	const bool bPass = (EZvAJob)I == EZvAJob::Pass || ((EZvAJob)I == EZvAJob::Custom && ZvAPlace() == EZvAPlace::Pass);
	G->Gunship->Climb = bPass ? 150 * M : 0;
	G->Gunship->Tuck = bPass ? 60 * M : 0;
	switch ((EZvAJob)I)
	{
	case EZvAJob::Training: return FVector(AZvAWorld::RangeX, 0, 0);
	case EZvAJob::Rescue: return World->Buildings[World->Clinic].Centre;
	case EZvAJob::Bridge: return World->Buildings[World->Bridges[1]].Centre;
	case EZvAJob::Convoy: return FVector(-200, 128, 0) * M;
	case EZvAJob::Crash: return CrashC;
	case EZvAJob::Pass: return FVector(AZvATerrain::PassX(0), 0, 0);
	case EZvAJob::Delta: return FVector(-20, 0, 0) * M;
	case EZvAJob::Field: return FVector(0, -20, 0) * M;
	case EZvAJob::AnLoc: return FVector(0, 15, 0) * M;
	case EZvAJob::Pacora: return FVector(0, 0, 0);
	case EZvAJob::London: return FVector(5, 0, 0) * M;
	case EZvAJob::Moscow: return FVector(20, -35, 0) * M;
	case EZvAJob::School: return FVector(-130, 0, 0) * M;
	case EZvAJob::Capitol: return FVector(50, 0, 0) * M;
	case EZvAJob::Midtown: return FVector(40, -20, 0) * M;
	case EZvAJob::Giza: return FVector(50, 10, 0) * M;
	case EZvAJob::Wall: return FVector(10, 10, 0) * M;
	case EZvAJob::Tibet: return FVector(10, 0, 0) * M;
	case EZvAJob::Sydney: return FVector(30, 30, 0) * M;
	case EZvAJob::Seattle: return FVector(-10, -10, 0) * M;
	case EZvAJob::Custom: return bPass ? FVector(AZvATerrain::PassX(0), 0, 0) : FVector(FZvAScene::Get().Where().X, FZvAScene::Get().Where().Y, 0) * M;
	default: return FVector::ZeroVector;
	}
}

void AZvAMission::Brief(int32 I) { for (int32 k = 1; k <= 2; ++k) Queue.Add(*FString::Printf(TEXT("BRF_%03d"), I * 10 + k)); }

void AZvAMission::Wave(EZvAUnit T, int32 N, double X, double Y, double Spread, int32 Goal)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	// The squads must not be able to win it alone, so there are more to deal with where they fight.
	static const float More[] = {1, 2.2f, 1.3f, 1.35f, 1.15f, 1.7f, 1.7f, 2, 1.7f, 1.7f, 2.1f, 2.1f, 2.1f, 1.55f, 2, 1.8f, 1.8f, 1.8f, 1.8f, 1.8f, 1.8f, 1}, Bigger[] = {1, 2.5f, 1, 1.25f, 1, 2, 1.5f, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
	static_assert(UE_ARRAY_COUNT(More) == NumMissions && UE_ARRAY_COUNT(Bigger) == NumMissions);
	N = FMath::CeilToInt32(N * (T == EZvAUnit::Brute ? Bigger[Index] : More[Index]) - .01f);
	if (FZvAFun::Now().Has(&FZvAFun::bHorde)) N *= 2;
	for (int32 i = 0; i < N; ++i) G->Units->Spawn(T, G->WorldGen->FindOpen(FVector(X, Y, 0) * M, 0, Spread * M), 10, false, Goal);
	// Say where they are coming from, as seen from whatever they are after.
	const FVector Home = Index == (int32)EZvAJob::Convoy ? Tracked : G->WorldGen->GoalAt(Goal);
	if (T == EZvAUnit::Runner) { Call(TEXT("CTK_102"), 50); return; }
	if (N < 12) return;
	const double Dx = X * M - Home.X, Dy = Y * M - Home.Y;
	const bool bEw = FMath::Abs(Dx) > FMath::Abs(Dy);
	if (!Call(bEw ? (Dx > 0 ? TEXT("SQD_031") : TEXT("SQD_033")) : (Dy > 0 ? TEXT("SQD_032") : TEXT("SQD_030")), 35)) Call(TEXT("CTK_101"), 60);
}

bool AZvAMission::Call(const TCHAR* Id, float Cd, float Patience)
{
	const double T = GetWorld()->GetTimeSeconds();
	const double* L = LastSaid.Find(Id);
	if ((L && T - *L < Cd) || Chatter.Num() > 1 || Queue.Num() > 1) return false;
	LastSaid.Add(Id, T);
	Chatter.Add({Id, T + Patience});
	return true;
}

int32 AZvAMission::Casualties() const { const AZvAUnits* U = AZvAGameMode::Get(this)->Units; return U->CiviliansLost + U->SoldiersLost; }

void AZvAMission::AddSquad(const TCHAR* Name, const FVector& From, const FVector& Post, int32 Goal, int32 N)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	FSquad& Q = Squads.AddDefaulted_GetRef();
	Q.Name = Name;
	Q.Group = 20 + Squads.Num();
	const FVector C = G->WorldGen->FindOpen(From, 0, 8 * M);
	for (int32 i = 0; i < N; ++i) if (G->Units->Spawn(EZvAUnit::Soldier, G->WorldGen->FindOpen(C, 0, 4 * M), Q.Group, false, Goal)) ++Q.Size;
	Q.Left = Q.Size;
	Q.P = C;
	G->Units->Order(Q.Group, Post, Goal);
}

/** What the squads see and say. They ask for fire where they need it. */
void AZvAMission::TickSquads(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	for (const FSquad& Q : Squads) if (Q.Left) Markers.Add({Q.P + FVector(0, 0, 260), FString::Printf(TEXT("%s %d/%d"), *Q.Name, Q.Left, Q.Size), Q.Left * 2 <= Q.Size ? Red : Blue});
	if ((SquadIn -= Dt) > 0) return;
	SquadIn = .4f;
	for (FSquad& Q : Squads)
	{
		if (Q.bGone) continue;
		const int32 Was = Q.Left;
		FVector Sum = FVector::ZeroVector;
		Q.Left = 0;
		for (const AZvAUnits::FUnit& U : G->Units->Units) if (U.Group == Q.Group) { Sum += U.P; ++Q.Left; }
		if (!Q.Left) { Q.bGone = true; Say({TEXT("SQD_022")}); continue; }
		Q.P = Sum / Q.Left;
		if (Q.Left < Was) { if (Q.Left <= 2) Bark(TEXT("SQD_021"), 60); else Bark(TEXT("SQD_020"), 16); }
		int32 Near = 0, Far = 0, Side[4] = {};
		bool bBig = false;
		for (const AZvAUnits::FUnit& Z : G->Units->Units)
		{
			if (!Z.IsZombie()) continue;
			const FVector D = Z.P - Q.P;
			const double L = D.Size2D();
			Near += L < 20 * M;
			if (L > 75 * M) continue;
			++Far;
			bBig |= Z.Type == EZvAUnit::Brute;
			++Side[FMath::Abs(D.X) > FMath::Abs(D.Y) ? (D.X > 0 ? 1 : 3) : (D.Y > 0 ? 2 : 0)];
		}
		int32 B = 0;
		for (int32 i = 1; i < 4; ++i) if (Side[i] > Side[B]) B = i;
		if (Near >= 4) Bark(TEXT("SQD_014"), 25);
		else if (bBig && Call(TEXT("SQD_015"), 40, 10)) {}
		else if (Side[B] >= 4)
		{
			static const TCHAR* Dir[4] = {TEXT("SQD_010"), TEXT("SQD_011"), TEXT("SQD_012"), TEXT("SQD_013")};
			Call(Dir[B], 24, 10);
		}
		if (Far >= 4) { Q.bContact = true; Q.Clear = 0; }
		else if (Far == 0 && Q.bContact && (Q.Clear += .4f) > 2.5f) { Q.bContact = false; Call(TEXT("SQD_016"), 40); }
	}
}

bool AZvAMission::NearSite(const FVector& P, double Margin) const
{
	return Sites.ContainsByPredicate([&](const FSite& S) { return S.Building >= 0 && !S.bLost && FVector::Dist2D(P, S.P) - S.Radius < Margin; });
}

void AZvAMission::OnAllyHurt(int32 Id, bool bTank, float Was, float Left, bool bYou)
{
	if (Phase != EZvAPhase::Live) return;
	if (bYou && Was - Left > .03f) Bark(TEXT("MIS_082"), 10);
	else if (Left > 0 && FMath::FloorToInt32(Was * 4) != FMath::FloorToInt32(Left * 4)) Bark(bTank ? TEXT("ALY_011") : TEXT("ALY_024"), 20);
	if (Left > 0) return;
	Bark(bTank ? TEXT("ALY_013") : TEXT("ALY_025"), 5);
	if (Id != Carrier) return;
	// Whoever was riding in it is lost with it.
	AZvAUnits* U = AZvAGameMode::Get(this)->Units;
	U->CiviliansSaved -= Aboard;
	U->CiviliansLost += Aboard;
	Aboard = 0;
}

/** Radio traffic of the ground forces, and what happens when they get somewhere. */
void AZvAMission::TickAllies(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (const AZvARides::FRide* T = Tank ? G->Rides->Find(Tank) : nullptr)
		if (T->Shells != WasShells) { WasShells = T->Shells; Call(TEXT("ALY_010"), 45, 2); }
	for (AZvAWorks::FNest& N : G->Works->Nests)
	{
		if (N.Left > 0) Markers.Add({N.P + FVector(0, 0, 250), FString::Printf(TEXT("MG NEST %d/%d"), N.Left, N.Size), N.Left < N.Size ? Red : Blue});
		if (N.bContact && N.Rounds > 0) { N.bContact = false; N.Rounds = -1000000; Call(TEXT("ALY_030"), 60, 8); }
		if (N.bGone && N.Size) { N.Size = 0; Bark(TEXT("ALY_032"), 10); }
	}
	if (G->Works->Broken >= WasBroken + 3) { WasBroken = G->Works->Broken; Call(TEXT("ALY_033"), 50, 6); }
	TickCarrier(Dt);
	TickFences();
	TickStreet();
}

/** What the crew and the people on the ground say about fences and ditches. */
void AZvAMission::TickFences()
{
	const AZvAWorks* W = AZvAGameMode::Get(this)->Works;
	if (W->Ours > WasOurs) { WasOurs = W->Ours; Bark(TEXT("FNC_014"), 40); }
	if (W->Caved > WasCaved) { WasCaved = W->Caved; Bark(TEXT("FNC_016"), 40); }
	if (W->Breached > WasBreached) { WasBreached = W->Breached; Call(TEXT("FNC_011"), 45, 5); }
	if (W->Mended > WasMended) { WasMended = W->Mended; Call(TEXT("FNC_015"), 70, 8); }
	if (W->Held >= 5) Call(TEXT("FNC_010"), 60, 4);
	if (W->Fullest > .75f) Call(TEXT("FNC_013"), 1000, 8); else if (W->Buried >= 3) Call(TEXT("FNC_012"), 1000, 6);
}

/** The carrier: drives out, drops its ramp, and brings people back. On the crash site it only delivers soldiers. */
void AZvAMission::TickCarrier(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvARides::FRide* R = Carrier ? G->Rides->Find(Carrier) : nullptr;
	AZvAUnits* U = G->Units;
	if (!R) { U->bOpen[3] = false; if (CarrierRun == ERun::Load) for (AZvAUnits::FUnit& X : U->Units) if (X.Goal == 3) X.Goal = 1; CarrierRun = ERun::Idle; return; }
	constexpr int32 Seats_ = 8;
	if (CarrierRun == ERun::Out && R->bThere)
	{
		RampFor = 0;
		if (Index == (int32)EZvAJob::Crash)
		{
			// Four of Hammer, out of the back.
			const FVector Back = R->P - FRotator(0, R->R.Yaw, 0).Vector() * 5.5 * M;
			AddSquad(TEXT("HAMMER"), Back, FMath::Lerp(R->P, CrashC, .45), 1, 4);
			Joined = Squads.Last().Size;
			CivTotal += Joined;
			Say({TEXT("ALY_027")});
			CarrierRun = ERun::Idle;
			return;
		}
		CarrierRun = ERun::Load;
		G->WorldGen->SetGoal(3, R->P, 6 * M, false);
		U->Boarded[3] = 0;
		Say({TEXT("ALY_021")});
	}
	else if (CarrierRun == ERun::Load)
	{
		RampFor += Dt;
		U->bOpen[3] = RampFor > 1;
		Aboard = U->Boarded[3];
		// Call over whoever is closest, as many as there is room for.
		int32 Coming = 0;
		for (const AZvAUnits::FUnit& X : U->Units) Coming += X.Type == EZvAUnit::Civilian && X.Goal == 3;
		if (RampFor > 1 && Aboard + Coming < Seats_)
		{
			AZvAUnits::FUnit* Next = nullptr;
			double Near = 75 * M;
			for (AZvAUnits::FUnit& X : U->Units) if (X.Type == EZvAUnit::Civilian && X.Goal != 3 && X.P.X < BridgeC.X - 20 * M) if (const double D = FVector::Dist2D(X.P, R->P); D < Near) { Near = D; Next = &X; }
			if (Next) { Next->Goal = 3; ++Coming; }
		}
		Markers.Add({R->P + FVector(0, 0, 420), FString::Printf(TEXT("LOADING %d/%d"), Aboard, Seats_), Amber});
		if (Aboard >= Seats_ || RampFor > 32 || (RampFor > 12 && !Coming))
		{
			for (AZvAUnits::FUnit& X : U->Units) if (X.Goal == 3) X.Goal = 1; // the rest walk
			U->bOpen[3] = false;
			TArray<FVector2D> Back = WayOut;
			Algo::Reverse(Back);
			Back.RemoveAt(0);
			G->Rides->OrderAlly(Carrier, Back);
			CarrierRun = ERun::Home;
			Say({TEXT("ALY_022")});
		}
	}
	else if (CarrierRun == ERun::Home && R->bThere)
	{
		if (Aboard) Say({TEXT("ALY_023")});
		Aboard = 0; // safe now, whatever happens to it
		CarrierRun = ERun::Idle;
	}
}

int32 AZvAMission::AddSite(const TCHAR* Name, int32 Building, int32 Field)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const AZvAWorld::FBuilding& B = G->WorldGen->Buildings[Building];
	FSite& S = Sites.AddDefaulted_GetRef();
	S.Name = Name;
	S.P = B.Centre;
	S.Building = Building;
	S.Field = Field;
	S.Radius = B.Radius;
	double Half = 0;
	for (const AZvAWorld::FBlock& K : B.Blocks) Half = FMath::Max3(Half, FMath::Abs(K.P.X - B.Centre.X), FMath::Abs(K.P.Y - B.Centre.Y));
	G->WorldGen->SetGoal(Field, B.Centre, Half + 5 * M);
	return Sites.Num() - 1;
}

void AZvAMission::Guard(const FVector& P, double R, int32 N)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	for (int32 i = 0; i < N; ++i)
	{
		const double A = (i + .5) * 2 * UE_DOUBLE_PI / N;
		G->Units->Spawn(EZvAUnit::Soldier, G->WorldGen->FindOpen(P + FVector(FMath::Cos(A), FMath::Sin(A), 0) * R, 0, 2 * M), 5, true);
	}
}

void AZvAMission::Run(TArrayView<const FEvent> Events)
{
	while (NextEvent < Events.Num() && LiveTime >= Events[NextEvent].T) Events[NextEvent++].Do();
	bDone = NextEvent >= Events.Num();
}

void AZvAMission::StartSortie()
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAWorld* World = G->WorldGen;
	AZvAUnits* U = G->Units;
	const FZvAMissionDef& D = ZvAMissionDef(Index);
	World->SetLook(D.Look);
	G->Weather.Begin(Index, G->Gunship->Era);
	bDrifted = bWindTold = false;
	Objective = D.Objective;
	Hint = D.Hint;
	Sites.Reset();
	Squads.Reset();
	Told = 0;
	Tank = Carrier = Trips = Aboard = WasShells = WasBroken = Joined = 0;
	CarrierRun = ERun::Idle;
	AZvARides* Rd = G->Rides;
	AZvAWorks* Wk = G->Works;
	auto Spot = [](double X, double Y) { return FVector2D(X, Y) * M; };
	CivTotal = NextEvent = Lift = Seats = Helo = Called = 0;
	LiveTime = DoorCd = HeldFor = 0;
	HeldWaves = 0;
	WasSnapped = WasFried = WasOursFried = 0;
	WasOurs = WasCaved = WasBreached = WasMended = 0;
	bDone = false;
	FailReason.Reset();
	FVector Orbit = FVector::ZeroVector;
	// How far a building reaches from its middle each way, for a fence round it
	auto Reach = [World](int32 B) { FVector2D H(0, 0); for (const AZvAWorld::FBlock& K : World->Buildings[B].Blocks) H = FVector2D(FMath::Max(H.X, FMath::Abs(K.P.X - World->Buildings[B].Centre.X) + 2 * M), FMath::Max(H.Y, FMath::Abs(K.P.Y - World->Buildings[B].Centre.Y) + 2 * M)); return H; };
	switch ((EZvAJob)Index)
	{
	case EZvAJob::Rescue:
		AddSite(TEXT("CLINIC"), World->Clinic, 1);
		World->SetGoal(2, AZvAWorld::PadAt(), 5 * M);
		U->bOpen[2] = false;
		U->TurnGoal = 1;
		Orbit = Sites[0].P;
		Guard(Sites[0].P, 17 * M, 4);
		CivTotal = 24;
		AddSquad(TEXT("HAMMER"), AZvAWorld::PadAt() + FVector(-35, 25, 0) * M, AZvAWorld::PadAt() + FVector(-11, 11, 0) * M, 2, 6);
		Say({TEXT("RSQ_001"), TEXT("RSQ_002"), TEXT("RSQ_003"), TEXT("SQD_001"), TEXT("ALY_001"), TEXT("RSQ_120")});
		Tank = Rd->SendAlly(EZvARide::Tank, TEXT("GRIZZLY"), 4, {Spot(128, 30), Spot(128, 108)});
		Rd->Clear(FVector(64, 128, 0) * M, 9 * M);
		Wk->AddNest(FVector(64, 128, 0) * M, 135);
		Wk->Line(EZvAWork::Wire, FVector(56, 150, 0) * M, FVector(73, 150, 0) * M, 3);
		Wk->Line(EZvAWork::Wire, FVector(42, 120, 0) * M, FVector(42, 137, 0) * M, 3);
		Wk->Line(EZvAWork::Block, FVector(118, 148, 0) * M, FVector(139, 148, 0) * M, 4);
		Wk->Yard(Sites[0].P, Reach(World->Clinic), 7 * M, AZvAWorld::PadAt());
		Say({TEXT("FNC_001"), TEXT("FNC_002")});
		break;
	case EZvAJob::Bridge:
	{
		const FVector Mid = World->Buildings[World->Bridges[1]].Centre;
		Sites.Add({TEXT("ROADBLOCK"), Block, 100, -1, 1, 8 * M});
		World->SetGoal(1, Block, 8 * M);
		World->SetGoal(2, Mid, 7 * M);
		World->ReinforceBridge(World->Bridges[1], 1000);
		U->TurnGoal = 1;
		Orbit = Mid;
		for (int32 s = -1; s <= 1; s += 2)
		{
			G->Rides->Park(s < 0 ? EZvARide::Humvee : EZvARide::ArmyTruck, FVector2D(Block) + FVector2D(1.5, s * 11) * M, 90 + s * 8, FLinearColor(.17f, .19f, .115f), .4f);
			Wk->Line(EZvAWork::Bags, Block + FVector(-7, s * 3, 0) * M, Block + FVector(-7, s * 15, 0) * M);
			Wk->AddNest(Block + FVector(-5, s * 20, 0) * M, 180 + s * 12);
			Wk->Line(EZvAWork::Block, Block + FVector(-14, s * 7, 0) * M, Block + FVector(-14, s * 16, 0) * M);
			Wk->Line(EZvAWork::Wire, Block + FVector(-20, s * 5, 0) * M, Block + FVector(-20, s * 26, 0) * M);
			Wk->Dig(FVector(-224, s * 4, 0) * M, FVector(-224, s * 46, 0) * M, true); // on the far bank, in front of Hammer
		}
		for (int32 i = 0; i < 8; ++i) U->Spawn(EZvAUnit::Soldier, World->FindOpen(Block + FVector(-5 + (i & 1) * 2.5, -10.5 + i * 3, 0) * M, 0, 1 * M), 5, true);
		AddSquad(TEXT("HAMMER"), FVector(-196, 0, 0) * M, FVector(-212, 0, 0) * M, 2, 6);
		Say({TEXT("BRG_001"), TEXT("BRG_002"), TEXT("BRG_003"), TEXT("SQD_002"), TEXT("BRG_120")});
		WayOut = {Spot(-131, 3), Spot(-142, 0), Spot(-178, 0), Spot(-228, 0)};
		Carrier = Rd->SendAlly(EZvARide::Carrier, TEXT("MULE"), 3, {WayOut[0], WayOut[0] + Spot(-.5, 0)});
		break;
	}
	case EZvAJob::Town:
		AddSite(TEXT("CLINIC"), World->Clinic, 1);
		AddSite(TEXT("SCHOOL"), World->School, 2);
		AddSite(TEXT("FIRE STATION"), World->Station, 3);
		for (const FSite& K : Sites) Guard(K.P, 18 * M, 4);
		AddSquad(TEXT("HAMMER"), Sites[1].P + FVector(28, 28, 0) * M, Sites[1].P + FVector(0, -(Sites[1].Radius / M + 12), 0) * M, 2, 6);
		Say({TEXT("TWN_001"), TEXT("TWN_002"), TEXT("TWN_101"), TEXT("TWN_003"), TEXT("SQD_003"), TEXT("ALY_004")});
		Tank = Rd->SendAlly(EZvARide::Tank, TEXT("GRIZZLY"), 4, {Spot(64, -64), Spot(64, -104)});
		Rd->Clear(FVector(128, 128, 0) * M, 9 * M);
		Wk->AddNest(FVector(128, 128, 0) * M, 45);
		Wk->Line(EZvAWork::Wire, FVector(150, 119, 0) * M, FVector(150, 137, 0) * M, 3);
		Wk->Line(EZvAWork::Wire, FVector(119, 150, 0) * M, FVector(137, 150, 0) * M, 3);
		Wk->Line(EZvAWork::Block, FVector(-139, -128, 0) * M, FVector(-118, -128, 0) * M, 4);
		for (const FSite& K : Sites) Wk->Yard(K.P, Reach(K.Building), 7 * M, FVector::ZeroVector);
		// A ditch outside the school's fence on its two open sides
		{
			const FVector2D H = Reach(World->School) + FVector2D(13, 13) * M;
			const FVector C = Sites[1].P;
			for (int32 s = -1; s <= 1; s += 2) { Wk->Dig(C + FVector(-H.X, s * H.Y, 0), C + FVector(H.X, s * H.Y, 0), false); Wk->Dig(C + FVector(s * H.X, -H.Y, 0), C + FVector(s * H.X, H.Y, 0), false); }
		}
		Say({TEXT("FNC_001")});
		break;
	case EZvAJob::Convoy:
	{
		const TArray<FVector2D> Road = {FVector2D(-262, 128) * M, FVector2D(64, 128) * M, FVector2D(64, 64) * M, FVector2D(192, 64) * M, FVector2D(192, 0) * M, FVector2D(330, 0) * M};
		// Two places where someone parked trucks across the road.
		const FVector2D At[2] = {FVector2D(-20, 128) * M, FVector2D(132, 64) * M};
		G->Rides->Roadblocks.Reset();
		for (int32 r = 0; r < 2; ++r)
		{
			Roadblock[r].Reset();
			G->Rides->Clear(FVector(At[r], 0), 14 * M);
			for (int32 n = -1; n <= 1; ++n) Roadblock[r].Add(G->Rides->Park(n ? EZvARide::BoxTruck : EZvARide::ArmyTruck, At[r] + FVector2D((n & 1) * 2.5, n * 5.5) * M, 90 + n * 9, FLinearColor(.36f, .14f, .07f), .2f));
			G->Rides->Roadblocks.Append(Roadblock[r]);
		}
		G->Rides->StartConvoy(Road, {EZvARide::GunTruck, EZvARide::Bus, EZvARide::Fuel, EZvARide::Ambulance, EZvARide::GunTruck}, 62 * M);
		Tracked = G->Rides->ConvoyCentre();
		World->SetGoal(1, Tracked, 10 * M);
		U->TurnGoal = 1;
		Orbit = Tracked;
		AddSquad(TEXT("HAMMER"), FVector(208, 18, 0) * M, FVector(206, 14, 0) * M, 1, 6);
		Say({TEXT("CVY_001"), TEXT("CVY_002"), TEXT("CVY_003"), TEXT("CVY_120")});
		Tank = Rd->SendAlly(EZvARide::Tank, TEXT("GRIZZLY"), 4, {FVector2D(312, 13) * M, FVector2D(226, 13) * M});
		Rd->Clear(FVector(206, -12, 0) * M, 7 * M);
		Wk->AddNest(FVector(206, -12, 0) * M, -90);
		break;
	}
	case EZvAJob::Crash:
		World->AddCrash(FVector2D(CrashC), 35);
		World->SetGoal(1, CrashC, 9 * M);
		World->SetGoal(2, CrashPad, 5 * M);
		U->bOpen[2] = false;
		U->TurnGoal = 1;
		Orbit = CrashC;
		G->Fx->AddFire(World->FindOpen(CrashC, 4 * M, 6 * M), .9f, 70);
		G->Fx->AddSmolder(CrashC + FVector(0, 0, World->HeightAt(CrashC.X, CrashC.Y) + 250), 1.5f, 200);
		Guard(CrashC, 13 * M, 6);
		for (int32 i = 0; i < 4; ++i) U->Spawn(EZvAUnit::Civilian, World->FindOpen(CrashC, 4 * M, 7 * M), 11, true);
		CivTotal = 10;
		Wk->Line(EZvAWork::Bags, CrashC + FVector(-9, 16, 0) * M, CrashC + FVector(3, 16, 0) * M);
		Wk->Line(EZvAWork::Bags, CrashC + FVector(-9, -16, 0) * M, CrashC + FVector(3, -16, 0) * M);
		G->Gunship->SetSensor(EZvASensor::WhiteHot);
		Say({TEXT("CRS_001"), TEXT("CRS_002"), TEXT("CRS_003")});
		break;
	case EZvAJob::Pass:
	{
		auto Trail = [](double Side, double Y) { return FVector(AZvATerrain::PassX(Y * M) + Side * M, Y * M, 0); };
		RolledAt = -1;
		AddSite(TEXT("RELAY"), World->Relay, 1);
		World->SetGoal(2, Trail(0, 285), 10 * M);
		U->TurnGoal = 1;
		Orbit = Trail(0, 0);
		G->Gunship->Climb = 150 * M;
		G->Gunship->Tuck = 60 * M;
		Guard(Sites[0].P, 11 * M, 4);
		AddSquad(TEXT("HAMMER"), Trail(-9, 8), Trail(-8, 4), 1, 6);
		for (int32 s = -1; s <= 1; s += 2)
		{
			Wk->AddNest(Trail(-9, s * 19), s * 90);
			Wk->Line(EZvAWork::Bags, Trail(-26, s * 13), Trail(-14, s * 13));
			Wk->Line(EZvAWork::Wire, Trail(-27, s * 34), Trail(-7, s * 34), 3);
		}
		// They stand about on the road until something wakes them.
		const double Stand[3] = {-205, -92, 165};
		for (int32 c = 0; c < 3; ++c) for (int32 i = 0; i < 17; ++i) U->Spawn(EZvAUnit::Zombie, World->FindOpen(Trail(0, Stand[c]), 0, 13 * M), 30 + c, true, 1);
		// Burnt-out trucks nose to tail across the road
		Rd->Roadblocks.Reset();
		Roadblock[0].Reset();
		Roadblock[1].Reset();
		const double Ry = -128;
		Rd->Clear(Trail(0, Ry), 12 * M);
		for (int32 n = -1; n <= 1; ++n) Roadblock[0].Add(Rd->Park(EZvARide::ArmyTruck, FVector2D(Trail(n * 5.5, Ry + (n & 1) * 2.5)), 90 + n * 9, FLinearColor(.07f, .06f, .05f), .2f));
		Rd->Roadblocks.Append(Roadblock[0]);
		// Abandoned trucks with their engines still going, off the road under the trees
		Engines.Reset();
		const double Idle[3][2] = {{-25, -172}, {-27, 76}, {-24, 214}};
		for (const auto& E : Idle)
		{
			Rd->Clear(Trail(E[0], E[1]), 6 * M);
			Engines.Add(Rd->Park(EZvARide::ArmyTruck, FVector2D(Trail(E[0], E[1])), 70 + E[1] * .2, FLinearColor(.10f, .12f, .07f), .62f));
		}
		EnginesOn = Engines.Num();
		NextDraw = 30;
		Crow = Tick_ = 0;
		G->Gunship->SetSensor(EZvASensor::Day);
		Say({TEXT("LAO_001"), TEXT("LAO_005"), TEXT("LAO_006"), TEXT("LAO_013"), TEXT("LAO_002"), TEXT("LAO_003"), TEXT("LAO_007"), TEXT("LAO_004")});
		break;
	}
	case EZvAJob::Delta:
	{
		AddSite(TEXT("COMMAND BUNKER"), World->Bunker, 1);
		World->SetGoal(2, FVector(-24, 0, 0) * M, 5 * M); // just inside the gate
		U->TurnGoal = 1;
		DarkFor = 0;
		Orbit = FVector(-20, 0, 0) * M;
		Guard(Sites[0].P, 11 * M, 5);
		AddSquad(TEXT("HAMMER"), FVector(-20, 6, 0) * M, FVector(-25, 4, 0) * M, 1, 6);
		// A machine gun on each corner of the wall, wire outside the ditch
		const FVector Corner[3] = {FVector(-31, -53, 0) * M, FVector(60, 0, 0) * M, FVector(-31, 53, 0) * M};
		const double Out[3] = {240, 0, 120};
		for (int32 k = 0; k < 3; ++k)
		{
			Wk->AddNest(Corner[k], Out[k]);
			const FVector A = Corner[k], B = Corner[(k + 1) % 3], Along = (B - A).GetSafeNormal2D(), Side(Along.Y, -Along.X, 0);
			const double L = FVector::Dist2D(A, B);
			if (k == 2) { Wk->Line(EZvAWork::Wire, A + Side * 25 * M, A + Side * 25 * M + Along * (L / 2 - 10 * M), 3); Wk->Line(EZvAWork::Wire, B + Side * 25 * M - Along * (L / 2 - 10 * M), B + Side * 25 * M, 3); }
			else Wk->Line(EZvAWork::Wire, A + Side * 25 * M, B + Side * 25 * M, 3);
		}
		for (int32 s = -1; s <= 1; s += 2) Wk->Line(EZvAWork::Bags, FVector(-27, s * 5, 0) * M, FVector(-27, s * 14, 0) * M);
		Say({TEXT("DLT_001"), TEXT("DLT_002"), TEXT("DLT_003"), TEXT("DLT_004"), TEXT("DLT_005"), TEXT("DLT_006")});
		break;
	}
	case EZvAJob::Field:
	{
		World->SetGoal(2, AZvATransport::Ramp(), 4 * M);
		World->SetGoal(1, FVector(FieldBlock[0], 0, 0) * M, 9 * M);
		U->bOpen[2] = false;
		U->TurnGoal = 1;
		Orbit = FVector(0, -20, 0) * M;
		Transport = nullptr;
		Cleared = 0;
		Work = Waited = 0;
		Holed = 0;
		AddSquad(TEXT("HAMMER"), FVector(-236, 4, 0) * M, FVector(FieldBlock[0] - 15, 0, 0) * M, 1, 12);
		const FLinearColor Yellow(.50f, .33f, .035f), Dull(.22f, .20f, .17f), Blue_(.09f, .15f, .22f);
		for (TArray<int32>& B : Blocks) B.Reset();
		const EZvARide Kinds[3][3] = {{EZvARide::ArmyTruck, EZvARide::BoxTruck, EZvARide::ArmyTruck}, {EZvARide::Semi, EZvARide::ArmyTruck, EZvARide::BoxTruck}, {EZvARide::ArmyTruck, EZvARide::Semi, EZvARide::ArmyTruck}};
		for (int32 b = 0; b < 3; ++b)
		{
			Rd->Clear(FVector(FieldBlock[b], 0, 0) * M, 20 * M);
			for (int32 n = 0; n < 3; ++n) Blocks[b].Add(Rd->Park(Kinds[b][n], FVector2D(FieldBlock[b] + (n - 1) * 4.5, (n - 1) * 10.5) * M, 90 + (n - 1) * 14 + b * 5, n == 1 ? Yellow : b & 1 ? Blue_ : Dull, .14f));
		}
		// Crowds stand about on the runway until the Rangers come near or somebody shoots at them.
		for (int32 b = 0; b < 3; ++b) for (int32 i = 0; i < 12 + b * 6; ++i) U->Spawn(EZvAUnit::Zombie, World->FindOpen(FVector(FieldBlock[b] + 16, 0, 0) * M, 0, 15 * M), 30 + b, true, 1);
		// The students wait behind the school with a few Rangers.
		const FVector Campus = AZvAWorld::CampusAt();
		Guard(Campus, 13 * M, 5);
		Wk->AddNest(Campus + FVector(-14, 12, 0) * M, 135);
		Wk->Line(EZvAWork::Bags, Campus + FVector(-8, 13, 0) * M, Campus + FVector(14, 13, 0) * M);
		for (int32 i = 0; i < 16; ++i) if (U->Spawn(EZvAUnit::Civilian, World->FindOpen(Campus, 0, 7 * M), 11, true, 2)) ++CivTotal;
		G->Gunship->SetSensor(EZvASensor::Day);
		Say({TEXT("GRN_001"), TEXT("GRN_002"), TEXT("GRN_003"), TEXT("GRN_004"), TEXT("GRN_005"), TEXT("GRN_006")});
		break;
	}
	case EZvAJob::AnLoc:
	{
		AddSite(TEXT("COMMAND POST"), World->Bunker, 1);
		World->SetGoal(2, AZvAWorld::DropAt(), 6 * M);
		U->bOpen[2] = false;
		U->TurnGoal = 1;
		Orbit = FVector(0, 15, 0) * M;
		Drops.Reset();
		Carried = Broken = Sent = 0;
		Fetching = -1;
		Work = 0;
		float Thick = 4;
		FParse::Value(FCommandLine::Get(), TEXT("ZvAThick="), Thick); // for trying out
		for (int32 h = 0; h < 3; ++h) { World->Fortify(World->Hives[h], Thick); bHiveUp[h] = true; HiveNext[h] = 5 + h * 6; }
		Guard(Sites[0].P, 14 * M, 5);
		AddSquad(TEXT("HAMMER"), FVector(-14, 112, 0) * M, FVector(-20, 120, 0) * M, 2, 12);
		// The line: a gun on every road south, sandbags beside it and wire across the road.
		for (int32 k = -1; k <= 1; ++k)
		{
			const double X = k * 60;
			Wk->AddNest(FVector(X, 11, 0) * M, -90);
			for (int32 s = -1; s <= 1; s += 2) Wk->Line(EZvAWork::Bags, FVector(X + s * 5, 7, 0) * M, FVector(X + s * 13, 7, 0) * M);
			Wk->Line(EZvAWork::Wire, FVector(X - 12, -7, 0) * M, FVector(X + 12, -7, 0) * M, 3);
		}
		Wk->AddNest(FVector(-92, 122, 0) * M, 180);
		Wk->Dig(FVector(-100, -14, 0) * M, FVector(100, -14, 0) * M, true); // roads stay open
		G->Gunship->SetSensor(EZvASensor::Day);
		Say({TEXT("ANL_001"), TEXT("ANL_002"), TEXT("ANL_003"), TEXT("ANL_005"), TEXT("ANL_006"), TEXT("ANL_004")});
		break;
	}
	case EZvAJob::Pacora:
	{
		const FVector Head = FVector(-58, 0, 0) * M, High = FVector(-62, -38, 0) * M;
		Sites.Add({TEXT("BRIDGEHEAD"), Head, 100, -1, 1, 8 * M});
		World->SetGoal(1, Head, 8 * M);
		World->ReinforceBridge(World->Bridges[1], 2200);
		U->TurnGoal = 1;
		Orbit = FVector(20, 0, 0) * M;
		Haulers.Reset();
		Halted = GotBy = 0;
		Laws = 3;
		LawIn = 0;
		bRelief = false;
		// They have only just landed: one machine gun on the high bank, and no wire or sandbags.
		Guard(Head, 11 * M, 6);
		AddSquad(TEXT("HAMMER"), FVector(-96, 34, 0) * M, High, 1, 12);
		Wk->AddNest(FVector(-54, -36, 0) * M, 20);
		SendTrucks(3, -1);
		Say({TEXT("PAN_001"), TEXT("PAN_002"), TEXT("PAN_005"), TEXT("PAN_006"), TEXT("PAN_003"), TEXT("PAN_004")});
		break;
	}
	case EZvAJob::London:
	{
		const FVector Quay = AZvAWorld::QuayAt();
		Sites.Add({TEXT("QUAY"), Quay, 100, -1, 1, 8 * M});
		for (int32 b : {World->TowerN, World->TowerS})
		{
			World->Fortify(b, 5);
			Sites.Add({b == World->TowerN ? TEXT("NORTH TOWER") : TEXT("SOUTH TOWER"), World->Buildings[b].Centre, 100, b, 3, World->Buildings[b].Radius});
		}
		World->SetGoal(1, Quay, 8 * M);
		World->SetGoal(2, FVector(0, 70, 0) * M, 6 * M);
		U->TurnGoal = 1;
		Orbit = FVector(5, 0, 0) * M;
		RoadStep = ESpan::Crossing;
		SpanAt = 0;
		BusesIn = BusesLost = Pushes = 0;
		CutY = 0;
		// Hammer holds the south end. Gun crews and sandbags cover the quay.
		AddSquad(Locals(), FVector(8, 66, 0) * M, FVector(-9, 72, 0) * M, 2, 10);
		for (int32 s = -1; s <= 1; s += 2) Wk->Line(EZvAWork::Bags, FVector(s * 7, 88, 0) * M, FVector(s * 17, 88, 0) * M);
		Guard(Quay, 9 * M, 9);
		Wk->AddNest(FVector(38, -84, 0) * M, 200);
		Wk->AddNest(FVector(104, -84, 0) * M, -75);
		Wk->Line(EZvAWork::Bags, FVector(44, -88, 0) * M, FVector(62, -88, 0) * M);
		Wk->Fence(FVector(-22, -98, 0) * M, FVector(17, -98, 0) * M, FVector(0, -85, 0) * M, FVector(0, -115, 0) * M);
		Wk->Fence(FVector(98, -100, 0) * M, FVector(128, -93, 0) * M, FVector(112, -85, 0) * M, FVector(112, -115, 0) * M);
		Wk->Fence(FVector(-14, 101, 0) * M, FVector(12, 101, 0) * M, FVector(0, 80, 0) * M, FVector(0, 120, 0) * M);
		Wk->Dig(FVector(-26, 72, 0) * M, FVector(-88, 88, 0) * M, false); // across the park
		// Two groups of three buses, on the left side of the road
		Rd->StartConvoy({Spot(-2.5, 345), Spot(-2.5, -72.5), Spot(74, -72.5)}, {EZvARide::Decker, EZvARide::Decker, EZvARide::Decker}, 130 * M);
		Boats.Reset();
		for (int32 k = 0; k < 2; ++k)
		{
			const FVector At(62 * M + k * 38 * M, -30 * M, World->Terrain->WaterAt((62 + k * 38) * M, -20 * M) + 60);
			AZvABoat* B = GetWorld()->SpawnActor<AZvABoat>();
			B->Setup(At, k ? FLinearColor(.05f, .13f, .20f) : FLinearColor(.30f, .05f, .04f));
			Boats.Add(B);
		}
		CivTotal = 48;
		if (G->Weather.Now.Fog > .3f) Say({TEXT("LON_001")}); // random or clear weather may have none
		Say({TEXT("LON_002"), TEXT("LON_003"), TEXT("LON_004"), TEXT("LON_005")});
		break;
	}
	case EZvAJob::Capitol:
	case EZvAJob::Midtown:
	{
		const bool bHill = Index == (int32)EZvAJob::Capitol;
		const FVector Pad = AZvAWorld::LiftAt();
		World->SetGoal(1, Pad, 6 * M);
		U->bOpen[1] = false;
		U->TurnGoal = 1;
		CivTotal = Shut = AtDoor = 0;
		if (bHill)
		{
			World->Fortify(World->Capitol, 3);
			World->SetGoal(2, FVector(-32, 0, 0) * M, 7 * M);
			Sites.Add({TEXT("CAPITOL"), World->Buildings[World->Capitol].Centre, 100, World->Capitol, 2, 30 * M});
			AddSquad(TEXT("HAMMER"), FVector(60, -12, 0) * M, FVector(84, -6, 0) * M, 1, 10);
			AddSquad(TEXT("ANVIL"), FVector(-36, 6, 0) * M, FVector(-44, 0, 0) * M, 2, 8);
			Wk->AddNest(FVector(88, 20, 0) * M, 0);
			Wk->AddNest(FVector(-42, -18, 0) * M, 180);
			Wk->Line(EZvAWork::Bags, FVector(-48, -14, 0) * M, FVector(-48, 14, 0) * M);
			Wk->Dig(FVector(-70, -44, 0) * M, FVector(-70, 44, 0) * M, false);
			Wk->Fence(FVector(98, -34, 0) * M, FVector(98, 34, 0) * M, FVector(85, 0, 0) * M, FVector(115, 0, 0) * M);
			Say({TEXT("CAP_001"), TEXT("CAP_002"), TEXT("CAP_003"), TEXT("CAP_004")});
		}
		else
		{
			AddSquad(TEXT("HAMMER"), FVector(-10, 4, 0) * M, FVector(-8, -14, 0) * M, 1, 12);
			Wk->AddNest(FVector(-50, -24, 0) * M, 200);
			Wk->AddNest(FVector(12, 24, 0) * M, 60);
			Wk->Line(EZvAWork::Bags, FVector(-62, -14, 0) * M, FVector(-62, 14, 0) * M);
			Wk->Fence(FVector(-66, 46, 0) * M, FVector(20, 46, 0) * M, FVector(-20, 30, 0) * M, FVector(-20, 60, 0) * M);
			Say({TEXT("NYC_001"), TEXT("NYC_002"), TEXT("NYC_003"), TEXT("NYC_004")});
		}
		break;
	}
	case EZvAJob::School:
	{
		World->SetGoal(1, FVector(-300, 0, 0) * M, 6 * M);
		U->bOpen[1] = false;
		U->TurnGoal = 1;
		Calls = OnBus = Gathered = 0;
		bBoarding = false;
		CallAt = 0;
		Orbit = FVector(-130, 0, 0) * M;
		Tracked = Orbit;
		// A gun truck at each end, and the bus between them
		Rd->StartConvoy({Spot(-350, 0), Spot(-64, 0), Spot(-64, -64), Spot(64, -64), Spot(64, 64), Spot(350, 64)}, {EZvARide::GunTruck, EZvARide::Bus, EZvARide::GunTruck}, 96 * M);
		Rd->StopAt = SchoolStops[0] * M;
		CivTotal = 40;
		for (int32 k = 0; k < 4; ++k)
		{
			// Each family has put up a fence across the front.
			FVector Side;
			const FVector Home = SchoolHome(k, Side), Along(Side.Y, -Side.X, 0);
			Wk->Fence(Home - Along * (k == 2 ? 9 : 17) * M + Side * 15 * M, Home + Along * (k == 2 ? 9 : 17) * M + Side * 15 * M);
			SchoolHouse[k] = INDEX_NONE;
			double Near = 1e12;
			for (int32 b = 0; b < World->Buildings.Num(); ++b) if (const double HowFar = FVector::Dist2D(World->Buildings[b].Centre, Home); HowFar < Near) { Near = HowFar; SchoolHouse[k] = b; }
		}
		ComeOut(0);
		Say({TEXT("SCH_001"), TEXT("SCH_002"), TEXT("SCH_004")});
		break;
	}
	case EZvAJob::Moscow:
	{
		const FVector Square = AZvAWorld::SquareAt();
		Sites.Add({TEXT("RED SQUARE"), Square, 100, -1, 1, 10 * M});
		World->SetGoal(1, Square, 9 * M);
		World->SetGoal(2, FVector(30, -58, 0) * M, 6 * M);
		U->TurnGoal = 1;
		Orbit = FVector(20, -35, 0) * M;
		OursSunk = Mended = Pushes = 0;
		bAcross = bSankSome = bTrucksOff = false;
		// Hammer has the near bank. The guard on the square has sandbags and two guns.
		AddSquad(TEXT("HAMMER"), FVector(28, -52, 0) * M, FVector(28, -56, 0) * M, 2, 10);
		for (int32 s = -1; s <= 1; s += 2) Wk->Line(EZvAWork::Bags, FVector(28 + s * 8, -49, 0) * M, FVector(28 + s * 22, -49, 0) * M);
		Guard(Square, 11 * M, 8);
		Wk->AddNest(FVector(2, -134, 0) * M, 75);
		Wk->AddNest(FVector(58, -134, 0) * M, 105);
		Wk->Fence(FVector(-14, -127, 0) * M, FVector(18, -127, 0) * M, FVector(8, -120, 0) * M, FVector(8, -136, 0) * M);
		Wk->Fence(FVector(42, -127, 0) * M, FVector(74, -127, 0) * M, FVector(52, -120, 0) * M, FVector(52, -136, 0) * M);
		for (int32 s = -1; s <= 1; s += 2) Wk->Dig(FVector(28 + s * 10, -42, 0) * M, FVector(28 + s * 84, -42, 0) * M, true);
		// The trucks wait nose to tail along the shops.
		Rd->StartConvoy({Spot(60, -130), Spot(60, -430)}, {EZvARide::ArmyTruck, EZvARide::ArmyTruck, EZvARide::ArmyTruck, EZvARide::ArmyTruck}, 100 * M);
		Rd->StopAt = 109 * M;
		CivTotal = 0;
		if (G->Weather.Now.Cold > .5f) Say({TEXT("MOS_001")});
		Say({TEXT("MOS_002"), TEXT("MOS_003"), TEXT("MOS_004"), TEXT("MOS_005")});
		break;
	}
	case EZvAJob::Giza: case EZvAJob::Wall: case EZvAJob::Tibet: case EZvAJob::Sydney: case EZvAJob::Seattle: StartFar(); Orbit = Ground(Index); break;
	case EZvAJob::Custom: StartCustom(); Orbit = Sites[0].P; break;
	default: break;
	}
	G->Gunship->SetOrbit(Orbit, true);
	// Then ask for permission to fire, and read the answer back. The convoy is under attack too soon for that.
	if (Index == (int32)EZvAJob::Convoy) return;
	// Each year has its own way of saying who is friendly.
	if (Index == (int32)EZvAJob::Delta) Talk({TEXT("DLT_050"), TEXT("DLT_051"), TEXT("DLT_052")}, 29);
	else if (Index == (int32)EZvAJob::Pass) Talk({TEXT("LAO_050"), TEXT("LAO_051"), TEXT("LAO_052")}, 36);
	else if (Index == (int32)EZvAJob::Field) Talk({TEXT("GRN_050"), TEXT("GRN_051"), TEXT("GRN_052")}, 29);
	else if (Index == (int32)EZvAJob::AnLoc) Talk({TEXT("ANL_050"), TEXT("ANL_051"), TEXT("ANL_052")}, 36);
	else if (Index == (int32)EZvAJob::Pacora) Talk({TEXT("PAN_050"), TEXT("PAN_051"), TEXT("PAN_052")}, 36);
	else if (G->Gunship->bGhost && Index != (int32)EZvAJob::Custom) Talk({TEXT("GST_001"), TEXT("GST_002"), TEXT("GST_003")}, 29);
	else if (Index % 2) Talk({TEXT("CTK_001"), TEXT("CTK_002"), TEXT("CTK_003")}, 29);
	else Talk({TEXT("CTK_004"), TEXT("CTK_005"), TEXT("CTK_006")}, 29);
}

/** Health of the places being defended: hands at the walls, and whatever has been shot away. */
void AZvAMission::TickSites(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	for (FSite& S : Sites)
	{
		float& Dmg = G->Units->Gnaw[S.Field];
		if (!S.bLost) { S.Hp -= Dmg; S.Clawed += Dmg; }
		Dmg = 0;
		if (S.Building < 0 || S.bLost) continue;
		const AZvAWorld::FBuilding& B = G->WorldGen->Buildings[S.Building];
		S.Hp = FMath::Min(S.Hp, FMath::Clamp((B.Integrity() - .5f) / .5f, 0.f, 1.f) * 100);
		if (S.Clawed > 5)
		{
			S.Clawed = 0;
			// Let the damage show where they are.
			for (const AZvAUnits::FUnit& U : G->Units->Units)
				if (U.IsZombie() && U.State == AZvAUnits::EState::Attack && U.Goal == S.Field && FMath::FRand() < .4f) { G->WorldGen->Claw(U.P + (S.P - U.P).GetSafeNormal2D() * 170 + FVector(0, 0, 150)); break; }
		}
	}
	for (FSite& S : Sites) S.Hp = FMath::Max(S.Hp, 0.f);
}

void AZvAMission::TickSortie(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	LiveTime += Dt;
	Markers.Reset();
	Results.Reset();
	TickSites(Dt);
	TickSquads(Dt);
	TickAllies(Dt);
	switch ((EZvAJob)Index)
	{
	case EZvAJob::Rescue: TickRescue(Dt); break;
	case EZvAJob::Bridge: TickBridge(Dt); break;
	case EZvAJob::Town: TickTown(Dt); break;
	case EZvAJob::Convoy: TickConvoy(Dt); break;
	case EZvAJob::Pass: TickPass(Dt); break;
	case EZvAJob::Delta: TickDelta(Dt); break;
	case EZvAJob::Field: TickField(Dt); break;
	case EZvAJob::AnLoc: TickAnLoc(Dt); break;
	case EZvAJob::Pacora: TickPacora(Dt); break;
	case EZvAJob::London: TickLondon(Dt); break;
	case EZvAJob::Moscow: TickMoscow(Dt); break;
	case EZvAJob::School: TickSchool(Dt); break;
	case EZvAJob::Capitol: TickCapitol(Dt); break;
	case EZvAJob::Midtown: TickMidtown(Dt); break;
	case EZvAJob::Giza: TickGiza(Dt); break;
	case EZvAJob::Wall: TickWall(Dt); break;
	case EZvAJob::Tibet: TickTibet(Dt); break;
	case EZvAJob::Sydney: TickSydney(Dt); break;
	case EZvAJob::Seattle: TickNeedle(Dt); break;
	case EZvAJob::Custom: TickCustom(Dt); break;
	default: TickCrash(Dt); break;
	}
	static const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("ZvATrace"));
	if (bTrace && FMath::Fmod(LiveTime, 15.f) < Dt) UE_LOG(LogZvA, Display, TEXT("ZVA_TRACE %.0f s  %s  zombies %d  ragdolls %d"), LiveTime, *Progress, G->Units->CountZombies(), G->Units->LiveRagdolls());
	if (bTrace && FMath::Fmod(LiveTime, 15.f) < Dt)
	{
		TMap<FIntPoint, int32> Where;
		for (const AZvAUnits::FUnit& U : G->Units->Units) if (U.IsZombie()) ++Where.FindOrAdd(FIntPoint(FMath::RoundToInt32(U.P.X / (16 * M)) * 16, FMath::RoundToInt32(U.P.Y / (16 * M)) * 16));
		Where.ValueSort(TGreater<int32>());
		FString Thick;
		int32 n = 0;
		for (const auto& W : Where) if (n++ < 6) Thick += FString::Printf(TEXT(" %d at (%d,%d)"), W.Value, W.Key.X, W.Key.Y);
		UE_LOG(LogZvA, Display, TEXT("ZVA_CROWD%s | ground forces killed %d, barriers broken %d, fences breached %d, by us %d, put up again %d, caved %d, in ditches %d (%d ditches, fullest %.2f)"), *Thick, G->Units->TheirKills, G->Works->Broken, G->Works->Breached, G->Works->Ours, G->Works->Mended, G->Works->Caved, G->Works->Buried, G->Works->Ditches.Num(), G->Works->Fullest);
		if (const AZvAStreet* St = G->Street) UE_LOG(LogZvA, Display, TEXT("ZVA_STREETS shocked %d, ours %d, wires %d, pushed over %d, props %d, fires %d"), St->Shocked, St->ShockedOurs, St->Snapped, St->Shoved, St->PropsBroken, St->Lit);
	}
	if (Phase != EZvAPhase::Live) return;
	if (G->Units->FriendlyFire + G->Rides->LostToYou * 2 >= 6 && !(Index == (int32)EZvAJob::Custom && !FZvAScene::Get().bLose)) Fail(TEXT("Too many friendlies hit by your guns"));
	if (!FailReason.IsEmpty()) Go(EZvAPhase::Failed);
}

void AZvAMission::OnRideHurt(float Was, float Left, bool bYou)
{
	if (Phase != EZvAPhase::Live) return;
	if (bYou && Was - Left > .05f) Bark(FMath::RandBool() ? TEXT("MIS_082") : TEXT("CVY_107"), 10);
	else if (Was >= .5f && Left < .5f) Bark(TEXT("MIS_083"), 15);
	if (Left <= 0) Bark(Index == (int32)EZvAJob::Convoy && FMath::RandBool() ? TEXT("CVY_106") : TEXT("MIS_084"), 12);
}

void AZvAMission::TickRescue(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	auto Fly = [&](const TCHAR* Line) { ++Lift; Seats += 8; Helo = G->Rides->SendHelo(AZvAWorld::PadAt(), AZvAWorld::PadAt() + FVector(-430, 380, 85) * M, Lift == 3 ? 60 : 42); Say({Line}); };
	const FEvent Events[] = {
		{4,   [&] { Wave(Z, 14, 106, 235, 24, 1); }},
		{16,  [&] { Wave(Z, 14, 240, 100, 24, 1); }},
		{26,  [&] { Say({TEXT("RSQ_101")}); }},
		{32,  [&] { Fly(TEXT("RSQ_010")); }},
		{36,  [&] { Wave(Rn, 8, 96, -55, 16, 1); }},
		{52,  [&] { Wave(Z, 18, -40, 110, 24, 1); }},
		{67,  [&] { Say({TEXT("RSQ_105")}); }},
		{70,  [&] { Say({TEXT("RSQ_020")}); Wave(Br, 2, 220, 128, 10, 1); Wave(Z, 12, 230, 120, 20, 1); }},
		{88,  [&] { Fly(TEXT("RSQ_011")); Wave(Z, 14, 64, 230, 20, 1); }},
		{98,  [&] { Wave(Rn, 9, 240, 64, 16, 1); }},
		{116, [&] { Say({TEXT("RSQ_102")}); if (G->Rides->Find(Tank)) { Say({TEXT("ALY_005")}); G->Rides->OrderAlly(Tank, {FVector2D(128, 76) * M}); } Wave(Z, 20, 100, -50, 26, 1); }},
		{125, [&] { Say({TEXT("RSQ_105")}); }},
		{130, [&] { Say({TEXT("RSQ_021")}); Wave(Br, 3, -30, 128, 10, 1); Wave(Z, 14, 128, 240, 20, 1); }},
		{146, [&] { Fly(TEXT("RSQ_012")); Wave(Z, 34, 235, 100, 34, 1); }},
		{158, [&] { Wave(Rn, 10, 60, -60, 16, 1); }},
	};
	Run(Events);
	FSite& Home = Sites[0];
	AZvARides::FRide* H = Helo ? G->Rides->Find(Helo) : nullptr;
	const bool bDown = H && H->Fly == AZvARides::EFly::Landed;
	U->bOpen[2] = bDown;
	int32 Out = U->CountType(EZvAUnit::Civilian);
	if (bDown && Seats > 0 && (DoorCd -= Dt) <= 0 && Home.Hp > 0)
	{
		if (Called < Lift) { Called = Lift; Say({Lift == 2 ? TEXT("RSQ_106") : TEXT("RSQ_013")}); }
		DoorCd = .8f;
		--Seats;
		U->Spawn(EZvAUnit::Civilian, G->WorldGen->FindOpen(Home.P + FVector(-13, -9, 0) * M, 0, 2 * M), 11, false, 2);
		++Out;
	}
	if (bDown && Seats == 0 && Out == 0) H->bGo = true;
	if (Helo && !H && G->Rides->Lost > 0) Fail(TEXT("The rescue helicopter was destroyed"));
	const int32 Inside = 24 - Lift * 8 + Seats;
	if (H && H->Fly == AZvARides::EFly::Outbound && Told < Lift && Lift < 3) { Told = Lift; Say({TEXT("RSQ_107")}); }
	if (H && H->Fly == AZvARides::EFly::Inbound && H->T > 5 && LiveTime > 40)
		for (const AZvAUnits::FUnit& X : U->Units) if (X.IsZombie() && FVector::Dist2D(X.P, AZvAWorld::PadAt()) < 45 * M) { Call(TEXT("RSQ_122"), 50); break; }
	if (Home.Hp < 20) Bark(TEXT("RSQ_104"), 60);
	else if (Home.Hp < 35) Bark(TEXT("RSQ_108"), 60);
	else if (Home.Hp < 50) Bark(TEXT("RSQ_030"), 45);
	else if (Home.Hp < 65) Call(TEXT("RSQ_121"), 90);
	const int32 Dead = Casualties();
	Progress = FString::Printf(TEXT("FLOWN OUT %d/24   INSIDE %d   CASUALTIES %d/%d   CLINIC %.0f%%"), U->CiviliansSaved, Inside, Dead, RescueMaxLost, Home.Hp);
	Markers.Add({Home.P + FVector(0, 0, 700), FString::Printf(TEXT("CLINIC %.0f%%"), Home.Hp), Home.Hp < 40 ? Red : Green});
	if (H && H->Fly != AZvARides::EFly::Outbound) Markers.Add({AZvAWorld::PadAt() + FVector(0, 0, 100), bDown ? TEXT("LOADING") : TEXT("KEEP PAD CLEAR"), Amber});
	Results = {{TEXT("Survivors flown out"), FString::Printf(TEXT("%d of 24"), U->CiviliansSaved)}, {TEXT("Clinic"), FString::Printf(TEXT("%.0f%%"), Home.Hp)}};
	if (Home.Hp <= 0) Fail(TEXT("The clinic was overrun"));
	if (Dead >= RescueMaxLost) Fail(TEXT("Too many survivors and soldiers were lost"));
	if (FailReason.IsEmpty() && bDone && Lift == 3 && !H)
	{
		// Anyone left on the pad when it lifted did not make it.
		U->CiviliansLost += Out;
		Finish(U->CiviliansSaved / 24.f, Home.Hp);
		Go(EZvAPhase::Debrief);
		Say({U->CiviliansSaved >= 21 ? TEXT("RSQ_090") : TEXT("RSQ_091")});
		if (U->CiviliansSaved >= 21) Say({TEXT("RSQ_109")});
		if (U->CiviliansSaved == 24) Say({TEXT("RSQ_123")}); else Say({TEXT("CTK_107")});
	}
}

void AZvAMission::TickBridge(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	const int32 Id = G->WorldGen->Bridges[1];
	auto Send = [&] { if (CarrierRun != ERun::Idle || !G->Rides->Find(Carrier)) return; G->Rides->OrderAlly(Carrier, WayOut); CarrierRun = ERun::Out; ++Trips; Say({Trips == 1 ? TEXT("ALY_020") : TEXT("ALY_028")}); };
	auto Refugees = [&](int32 N, double X, double Y) { const FVector C = G->WorldGen->FindOpen(FVector(X, Y, 0) * M, 0, 10 * M); for (int32 i = 0; i < N; ++i) if (U->Spawn(EZvAUnit::Civilian, G->WorldGen->FindOpen(C, 0, 7 * M), 11, false, 1)) ++CivTotal; };
	const FEvent Events[] = {
		{3,   [&] { Refugees(7, -268, 0); Wave(Z, 14, -345, 0, 22, 1); }},
		{22,  [&] { Say({TEXT("BRG_101")}); Wave(Z, 14, -300, 90, 22, 1); }},
		{36,  [&] { Say({TEXT("BRG_010")}); Refugees(7, -285, 45); Wave(Rn, 7, -370, 60, 18, 1); Wave(Z, 12, -345, 40, 22, 1); }},
		{40,  [&] { Send(); }},
		{58,  [&] { Say({TEXT("BRG_020")}); Wave(Br, 2, -290, 0, 10, 2); Wave(Z, 12, -320, -40, 20, 1); }},
		{76,  [&] { Say({TEXT("BRG_011")}); Refugees(8, -280, -55); Wave(Z, 16, -350, -70, 24, 1); Wave(Rn, 5, -380, -40, 14, 1); }},
		{84,  [&] { Send(); }},
		{98,  [&] { Say({TEXT("BRG_104")}); Wave(Z, 18, -215, 140, 22, 1); }},
		{112, [&] { Say({TEXT("BRG_012")}); Refugees(8, -290, 0); Wave(Rn, 9, -390, 0, 18, 1); Wave(Z, 10, -350, 25, 18, 1); }},
		{128, [&] { if (Squads[0].Left) { Say({TEXT("SQD_004")}); U->Order(Squads[0].Group, Block + FVector(9, 0, 0) * M, 1); } }},
		{136, [&] { Say({TEXT("BRG_021"), TEXT("BRG_022")}); Wave(Z, 55, -330, 0, 36, 1); Wave(Br, 3, -315, 0, 14, 2); }},
	};
	Run(Events);
	// Brutes that reach the middle hammer on the deck.
	if (U->Gnaw[2] > 0) { G->WorldGen->PoundBridge(Id, G->WorldGen->GoalAt(2), U->Gnaw[2] * 9); U->Gnaw[2] = 0; Bark(TEXT("BRG_031"), 25); }
	const float Span = G->WorldGen->BridgeHealth(Id) * 100;
	FSite& Post = Sites[0];
	const int32 Left = U->CountType(EZvAUnit::Civilian);
	if (Post.Hp < 50) Bark(TEXT("BRG_030"), 40);
	if (Span < 35) Bark(TEXT("BRG_107"), 60);
	int32 OnDeck = 0, Through = 0;
	for (const AZvAUnits::FUnit& X : U->Units)
	{
		OnDeck += X.Type == EZvAUnit::Civilian && X.P.X > -190 * M && X.P.X < -130 * M;
		Through += X.IsZombie() && X.P.X > -106 * M;
	}
	if (OnDeck >= 3 && Call(TEXT("BRG_102"), 34)) Talk({TEXT("BRG_121")}, 8);
	if (Through >= 2) Bark(TEXT("BRG_106"), 40);
	if (Told < 3 && U->CiviliansSaved >= 6 * (Told + 1) && OnDeck == 0) { ++Told; Call(TEXT("BRG_103"), 15); }
	const int32 Dead = Casualties();
	Progress = FString::Printf(TEXT("ACROSS %d   STILL OUT %d   CASUALTIES %d/%d   BRIDGE %.0f%%   ROADBLOCK %.0f%%"), U->CiviliansSaved - Aboard, Left + Aboard, Dead, BridgeMaxLost, Span, Post.Hp);
	Markers.Add({G->WorldGen->GoalAt(2) + FVector(0, 0, 250), FString::Printf(TEXT("BRIDGE %.0f%%"), Span), Span < 45 ? Red : Green});
	Markers.Add({Post.P + FVector(0, 0, 300), TEXT("ROADBLOCK"), Post.Hp < 40 ? Red : Green});
	Results = {{TEXT("Refugees across"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("Bridge / roadblock"), FString::Printf(TEXT("%.0f%% / %.0f%%"), Span, Post.Hp)}};
	if (Span <= 0) Fail(TEXT("The bridge is down"));
	if (Post.Hp <= 0) Fail(TEXT("The roadblock was overrun"));
	if (Dead >= BridgeMaxLost) Fail(TEXT("Too many refugees and soldiers were lost"));
	if (FailReason.IsEmpty() && bDone && LiveTime > 150 && Left + Aboard == 0 && (U->CountZombies() <= 5 || LiveTime > 235))
	{
		Finish((float)U->CiviliansSaved / FMath::Max(CivTotal, 1), (Span + Post.Hp) / 2);
		Go(EZvAPhase::Debrief);
		Say({TEXT("BRG_090"), TEXT("CTK_107")});
	}
}

void AZvAMission::TickTown(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	const FEvent Events[] = {
		{4,   [&] { Wave(Z, 12, 230, 130, 20, 1); }},
		{18,  [&] { Say({TEXT("TWN_010")}); Wave(Z, 12, -120, -235, 20, 2); }},
		{38,  [&] { Say({TEXT("TWN_011")}); Wave(Rn, 7, 240, -100, 16, 3); Wave(Z, 7, 215, -128, 16, 3); }},
		{60,  [&] { Wave(Z, 13, 90, 240, 20, 1); }},
		{76,  [&] { Say({TEXT("TWN_020")}); Wave(Br, 2, -200, -128, 8, 2); Wave(Z, 9, -128, -235, 18, 2); }},
		{84,  [&] { if (Squads[0].Left) { Say({TEXT("SQD_005")}); U->Order(Squads[0].Group, Sites[2].P + FVector(0, -(Sites[2].Radius / M + 12), 0) * M, 3); } }},
		{92,  [&] { if (G->Rides->Find(Tank)) { Say({TEXT("ALY_002")}); G->Rides->OrderAlly(Tank, {FVector2D(64, -64) * M, FVector2D(-64, -64) * M, FVector2D(-64, -98) * M}); } }},
		{98,  [&] { Say({TEXT("TWN_102"), TEXT("TWN_120")}); Wave(Z, 12, 90, -240, 20, 3); Wave(Rn, 5, 235, 60, 14, 1); }},
		{118, [&] { Wave(Rn, 7, -64, -240, 16, 2); Wave(Br, 1, 235, -64, 8, 3); }},
		{138, [&] { Say({TEXT("TWN_021"), TEXT("TWN_022")}); Wave(Z, 17, 235, 128, 22, 1); Wave(Z, 15, -128, -240, 22, 2); }},
		{150, [&] { Wave(Z, 15, 128, -240, 22, 3); Wave(Br, 1, 128, 235, 10, 1); }},
	};
	Run(Events);
	int32 Lost = 0;
	float Sum = 0;
	FString Line;
	for (FSite& S : Sites)
	{
		if (!S.bLost && S.Hp <= 0)
		{
			S.bLost = true;
			Say({TEXT("TWN_031")});
			G->Fx->AddFire(FVector(S.P.X, S.P.Y, G->WorldGen->HeightAt(S.P.X, S.P.Y) + 150), 1.3f, 60);
		}
		else if (!S.bLost && S.Hp < 50) Bark(S.Field == 1 ? TEXT("TWN_032") : S.Field == 2 ? TEXT("TWN_033") : TEXT("TWN_034"), 60);
		Lost += S.bLost;
		Sum += S.Hp;
		Line += FString::Printf(TEXT("%s%s %s"), Line.IsEmpty() ? TEXT("") : TEXT("   "), *S.Name, S.bLost ? TEXT("LOST") : *FString::Printf(TEXT("%.0f%%"), S.Hp));
		Markers.Add({S.P + FVector(0, 0, 500), S.bLost ? S.Name + TEXT(" LOST") : FString::Printf(TEXT("%s %.0f%%"), *S.Name, S.Hp), S.bLost || S.Hp < 40 ? Red : Green});
		Results.Add({S.Name.Left(1) + S.Name.Mid(1).ToLower(), S.bLost ? TEXT("Lost") : FString::Printf(TEXT("%.0f%%"), S.Hp)});
	}
	const int32 Dead = Casualties();
	Progress = Line + FString::Printf(TEXT("   CASUALTIES %d/%d"), Dead, TownMaxLost);
	if (Dead >= TownMaxLost) Fail(TEXT("Too many soldiers were lost"));
	// When a place falls, its attackers move on to the next one.
	for (AZvAUnits::FUnit& X : U->Units)
		if (X.IsZombie())
			if (const FSite* S = Sites.FindByPredicate([&](const FSite& K) { return K.Field == X.Goal; }); !S || S->bLost)
			{
				double Near = 1e12;
				for (const FSite& K : Sites) if (!K.bLost) if (const double D = FVector::Dist2D(K.P, X.P); D < Near) { Near = D; X.Goal = (uint8)K.Field; }
			}
	if (Lost >= 2) Fail(TEXT("The town has fallen"));
	if (FailReason.IsEmpty() && bDone && LiveTime > 160 && (U->CountZombies() <= 5 || LiveTime > 245))
	{
		Finish(Sum / 300, Lost ? 0 : 100);
		Go(EZvAPhase::Debrief);
		Say({Lost ? TEXT("TWN_091") : TEXT("TWN_090"), TEXT("MIS_092")});
	}
}

void AZvAMission::TickConvoy(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvARides* Rd = G->Rides;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	const FVector C = Rd->ConvoyCentre();
	if (FVector::Dist2D(C, Tracked) > 12 * M) { Tracked = C; G->WorldGen->SetGoal(1, C, 10 * M, false); G->Gunship->Follow(C); }
	// Ambushes wait for the column, not the clock: distances are metres driven by the lead vehicle.
	const double S = Rd->LeadAlong() / M;
	const FEvent Events[] = {
		{25,  [&] { Say({TEXT("CVY_101")}); }},
		{66,  [&] { Say({TEXT("CVY_102")}); Wave(Z, 12, -120, 175, 16, 1); Wave(Z, 8, -110, 75, 14, 1); }},
		{120, [&] { Say({TEXT("CVY_010")}); Wave(Rn, 8, -64, 225, 14, 1); Wave(Z, 12, -60, 60, 16, 1); }},
		{195, [&] { Say({TEXT("CVY_020"), TEXT("CVY_021")}); Wave(Z, 16, 30, 205, 20, 1); Wave(Z, 12, -64, 215, 18, 1); }},
		{250, [&] { Wave(Br, 2, 64, 200, 8, 1); Wave(Rn, 8, 140, 140, 14, 1); }},
		{335, [&] { Say({TEXT("CVY_011")}); Wave(Z, 16, 64, -35, 18, 1); Wave(Z, 10, 150, 140, 16, 1); }},
		{425, [&] { Say({TEXT("CVY_022")}); Wave(Z, 16, 200, 150, 20, 1); Wave(Br, 2, 200, -30, 8, 1); Wave(Rn, 7, 128, -40, 14, 1); }},
		{520, [&] { Say({TEXT("CVY_012")}); Wave(Z, 26, 200, -95, 26, 1); Wave(Rn, 10, 285, 85, 18, 1); }},
	};
	while (NextEvent < UE_ARRAY_COUNT(Events) && S >= Events[NextEvent].T) Events[NextEvent++].Do();
	// Held up too long and more of them find it.
	const float WasHeld = HeldFor;
	if (Rd->bHeld && WasHeld < 3 && WasHeld + Dt >= 3) Say({TEXT("CVY_103")});
	if (Rd->bHeld && WasHeld < 9 && WasHeld + Dt >= 9) { Call(TEXT("CVY_122"), 20); Call(TEXT("CVY_121"), 20, 9); }
	if (!Rd->bHeld && WasHeld > 2) Say({TEXT("CVY_104")});
	const AZvARides::FRide* Tail = nullptr;
	for (const AZvARides::FRide& R : Rd->Rides) if (R.Type != EZvARide::Helo) Tail = &R;
	if (Tail)
	{
		int32 Chasing = 0;
		for (const AZvAUnits::FUnit& X : U->Units) Chasing += X.Type == EZvAUnit::Runner && FVector::Dist2D(X.P, Tail->P) < 45 * M && ((X.P - Tail->P) | Tail->R.Vector()) < 0;
		if (Chasing >= 2) Bark(TEXT("CVY_105"), 45);
	}
	if (S > 330 && Told == 0 && Squads[0].Left) { Told = 1; Say({TEXT("SQD_006")}); if (Rd->Find(Tank)) Say({TEXT("ALY_003")}); }
	if (Rd->bHeld) { if ((HeldFor += Dt) > 24 + HeldWaves * 11) { ++HeldWaves; Wave(Z, 7 + HeldWaves * 2, C.X / M - 40, C.Y / M + 75, 18, 1); if (HeldWaves > 2) Wave(Br, HeldWaves - 1, C.X / M + 70, C.Y / M + 40, 10, 1); Bark(TEXT("CVY_023"), 20); } }
	else { HeldFor = 0; HeldWaves = 0; }
	const int32 Left = Rd->Trucks(), Safe = Left + Rd->Arrived;
	Progress = FString::Printf(TEXT("VEHICLES %d/5   NEED %d   ROUTE %.0f%%   CASUALTIES %d%s"), Safe, ConvoyMinLeft, FMath::Min(100.0, 100 * S * M / FMath::Max(Rd->RoadLength(), 1.0)), Casualties(), Rd->bHeld ? TEXT("   STOPPED: CLEAR THE ROADBLOCK") : TEXT(""));
	for (const auto& R : Roadblock)
		for (int32 B : R)
			if (Rd->Integrity(B) >= .5f && FVector::Dist2D(Rd->Where(B), C) < 170 * M) Markers.Add({Rd->Where(B), TEXT("ROADBLOCK"), Rd->bHeld ? Red : Amber});
	Results = {{TEXT("Vehicles through"), FString::Printf(TEXT("%d of 5"), Rd->Arrived)}, {TEXT("Lost to your own guns"), FString::FromInt(Rd->LostToYou)}};
	if (Safe < ConvoyMinLeft) Fail(TEXT("The convoy was destroyed"));
	if (FailReason.IsEmpty() && Left == 0)
	{
		Finish(Rd->Arrived / 5.f, 100);
		Go(EZvAPhase::Debrief);
		Say({Rd->Arrived == 5 ? TEXT("CVY_090") : TEXT("CVY_091"), TEXT("CTK_107")});
	}
}

void AZvAMission::TickCrash(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	const FEvent Events[] = {
		{6,   [&] { Wave(Z, 12, 40, -160, 20, 1); }},
		{20,  [&] { Say({TEXT("CRS_010")}); Wave(Z, 12, -90, -300, 20, 1); }},
		{36,  [&] { Wave(Rn, 7, 150, -200, 16, 1); }},
		{40,  [&]
		{
			const FVector From = G->WorldGen->FindOpen(FVector(64, -196, 0) * M, 0, 3 * M);
			Say({TEXT("ALY_026")});
			Carrier = G->Rides->SendAlly(EZvARide::Carrier, TEXT("MULE"), 3, G->WorldGen->Route(From, 1, 2));
			CarrierRun = ERun::Out;
		}},
		{50,  [&] { Say({TEXT("CRS_011")}); Wave(Z, 16, 60, -420, 24, 1); }},
		{66,  [&] { Say({TEXT("CTK_106")}); }},
		{70,  [&] { Say({TEXT("CRS_020")}); Wave(Br, 2, -80, -230, 10, 1); Wave(Z, 10, -90, -260, 18, 1); }},
		{88,  [&] { Wave(Rn, 9, 90, -430, 16, 1); }},
		{102, [&] { Wave(Z, 18, 40, -150, 26, 1); }},
		{116, [&] { Say({TEXT("CRS_012")}); ++Lift; Helo = G->Rides->SendHelo(CrashPad, CrashPad + FVector(480, 330, 90) * M, 50); }},
		{122, [&] { Say({TEXT("CRS_021")}); Wave(Z, 22, -100, -320, 28, 1); Wave(Br, 2, 150, -180, 10, 1); }},
		{132, [&] { Wave(Rn, 10, 40, -440, 18, 1); }},
	};
	Run(Events);
	AZvARides::FRide* H = Helo ? G->Rides->Find(Helo) : nullptr;
	const bool bDown = H && H->Fly == AZvARides::EFly::Landed;
	U->bOpen[2] = bDown;
	if (bDown && Seats == 0) { Seats = 1; U->Evacuate(2); Say({TEXT("CRS_013")}); }
	const int32 Ground = U->CountType(EZvAUnit::Civilian) + U->CountType(EZvAUnit::Soldier), Lost = U->CiviliansLost + U->SoldiersLost;
	if (bDown && Ground == 0) H->bGo = true;
	if (Helo && !H && G->Rides->Lost > 0) Fail(TEXT("The rescue helicopter was destroyed"));
	if (Lost >= 3) Bark(TEXT("CRS_030"), 60);
	const int32 Eta = FMath::Max(0, FMath::CeilToInt32(129 - LiveTime));
	Progress = FString::Printf(TEXT("ALIVE %d/%d   ABOARD %d   NEED %d   %s"), Ground + U->CiviliansSaved, 10 + Joined, U->CiviliansSaved, CrashMinAlive, bDown ? TEXT("BOARDING") : Eta > 0 ? *FString::Printf(TEXT("RESCUE IN %d:%02d"), Eta / 60, Eta % 60) : TEXT("RESCUE AWAY"));
	Markers.Add({CrashC + FVector(0, 0, G->WorldGen->HeightAt(CrashC.X, CrashC.Y) + 450), TEXT("CRASH SITE"), Green});
	if (H && H->Fly != AZvARides::EFly::Outbound) Markers.Add({CrashPad + FVector(0, 0, G->WorldGen->HeightAt(CrashPad.X, CrashPad.Y) + 100), bDown ? TEXT("BOARDING") : TEXT("LANDING ZONE"), Amber});
	Results = {{TEXT("People recovered"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, 10 + Joined)}, {TEXT("Lost on the ground"), FString::FromInt(Lost)}};
	if (Ground + U->CiviliansSaved < CrashMinAlive) Fail(TEXT("The crash site was overrun"));
	if (FailReason.IsEmpty() && Lift && !H)
	{
		if (U->CiviliansSaved < CrashMinAlive) { Fail(TEXT("Too few made it to the helicopter")); return; }
		Finish((float)U->CiviliansSaved / (10 + Joined), 100);
		Go(EZvAPhase::Debrief);
		Say({U->CiviliansSaved >= 9 + Joined ? TEXT("CRS_090") : TEXT("CRS_091"), TEXT("MIS_092")});
	}
}

/** A crowd that was standing about has noticed something. */
void AZvAMission::Wake(int32 Group)
{
	for (AZvAUnits::FUnit& X : AZvAGameMode::Get(this)->Units->Units) if (X.Group == Group && X.State == AZvAUnits::EState::Hold) X.State = AZvAUnits::EState::Move;
}

void AZvAMission::TickPass(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvARides* Rd = G->Rides;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	constexpr float Patience = 85, Ends = 245;
	if (G->Audio) { G->Audio->KeepLoop(TEXT("jungle_night"), .10f, 1.f); G->Audio->KeepLoop(TEXT("river_flow"), .05f, 1.f); }
	auto Come = [&](EZvAUnit T, int32 N, double Y, double Spread, int32 Goal) { Wave(T, N, AZvATerrain::PassX(Y * M) / M, Y, Spread, Goal); };
	int32 Standing = 0;
	for (int32 c = 0; c < 3; ++c)
	{
		const int32 N = U->CountGroup(30 + c);
		if (N > 0 && N < 17) Wake(30 + c);
		if (N < 17) { Queue.Remove(TEXT("LAO_005")); Queue.Remove(TEXT("LAO_006")); } // no longer true
		Standing += N;
	}
	// The truck finder hears spark plugs. Every engine left running brings more of them in from that end.
	int32 On = 0;
	float Heard = 0;
	for (int32 E : Engines)
	{
		if (Rd->Integrity(E) < .5f) continue;
		++On;
		Heard = FMath::Max(Heard, 1 - (float)(FVector::Dist2D(Rd->Where(E), G->Gunship->Aim) / (130 * M)));
	}
	Crow = FMath::FInterpTo(Crow, FMath::Max(Heard, 0.f), Dt, 5);
	if (Crow > .12f && (Tick_ -= Dt) <= 0) { Tick_ = FMath::Lerp(1.1f, .14f, Crow); G->Sound(TEXT("click"), .22f, 1.6f); }
	if (Crow > .45f) Call(TEXT("LAO_023"), 70);
	if (On < EnginesOn) { Talk({On ? TEXT("LAO_024") : TEXT("LAO_025")}, 12); EnginesOn = On; }
	if (LiveTime > NextDraw && !bDone)
	{
		NextDraw += 42;
		for (int32 E : Engines) if (Rd->Integrity(E) >= .5f) Come(Z, 3, Rd->Where(E).Y < 0 ? -Ends : Ends, 14, 1);
	}
	const bool bRolling = RolledAt >= 0;
	if (!bRolling)
	{
		if (Called == 0 && LiveTime > 24) { Called = 1; Come(Z, 9, -Ends, 16, 1); }
		if (Called == 1 && LiveTime > 52) { Called = 2; Say({TEXT("LAO_020")}); Come(Z, 10, Ends, 16, 1); Come(Rn, 4, -Ends, 12, 1); }
		if ((Standing == 0 && LiveTime > 30) || LiveTime > Patience)
		{
			Say({Standing ? TEXT("LAO_011") : TEXT("LAO_010"), TEXT("LAO_012"), TEXT("LAO_014")});
			for (int32 c = 0; c < 3; ++c) Wake(30 + c);
			RolledAt = LiveTime;
			Rd->StartConvoy(G->WorldGen->PassRoad(), {EZvARide::GunTruck, EZvARide::ArmyTruck, EZvARide::Fuel, EZvARide::ArmyTruck, EZvARide::GunTruck}, 62 * M);
			Tracked = Rd->ConvoyCentre();
		}
	}
	const double S = bRolling ? Rd->LeadAlong() / M : 0;
	if (bRolling)
	{
		const FVector C = Rd->ConvoyCentre();
		if (FVector::Dist2D(C, Tracked) > 12 * M && Rd->Trucks()) { Tracked = C; G->WorldGen->SetGoal(2, C, 10 * M, false); G->Gunship->Follow(FMath::Lerp(Sites[0].P, C, .6)); }
		// By how far up the road the first truck has come, in metres.
		const FEvent Events[] = {
			{90,  [&] { Come(Z, 14, -Ends, 18, 1); }},
			{150, [&] { Say({TEXT("LAO_021")}); Come(Z, 12, Ends + 10, 14, 2); Come(Rn, 6, Ends + 10, 12, 2); }},
			{225, [&] { Say({TEXT("LAO_031")}); Come(Z, 16, -Ends, 18, 1); }},
			{300, [&] { Say({TEXT("LAO_022")}); Come(Br, 2, -Ends, 10, 2); Come(Z, 12, -Ends, 18, 2); }},
			{385, [&] { Say({TEXT("LAO_030")}); Come(Rn, 7, Ends, 14, 2); }},
			{450, [&] { Say({TEXT("LAO_040"), TEXT("LAO_041")}); Come(Z, 30, Ends, 26, 1); Come(Br, 2, Ends - 10, 10, 1); }},
			{530, [&] { Come(Z, 14, -Ends + 60, 18, 1); Come(Rn, 7, Ends, 14, 1); }},
		};
		const double Gone_ = Rd->Trucks() ? S : 1e9;
		while (NextEvent < UE_ARRAY_COUNT(Events) && Gone_ >= Events[NextEvent].T) Events[NextEvent++].Do();
		bDone = NextEvent >= UE_ARRAY_COUNT(Events);
		if (Rd->bHeld) { if ((HeldFor += Dt) > 20 + HeldWaves * 10) { ++HeldWaves; Come(Z, 7 + HeldWaves * 2, -Ends, 16, 2); Bark(TEXT("CVY_023"), 20); } }
		else { HeldFor = 0; HeldWaves = 0; }
	}
	FSite& Home = Sites[0];
	if (Home.Hp < 50) Bark(TEXT("LAO_032"), 50);
	const int32 Left = Rd->Trucks(), Safe = bRolling ? Left + Rd->Arrived : 5;
	Progress = bRolling ? FString::Printf(TEXT("TRUCKS %d/5   NEED %d   ROUTE %.0f%%   RELAY %.0f%%   ENGINES %d%s"), Safe, ConvoyMinLeft, Left ? FMath::Min(100.0, 100 * S * M / FMath::Max(Rd->RoadLength(), 1.0)) : 100.0, Home.Hp, On, Rd->bHeld ? TEXT("   STOPPED: CLEAR THE ROADBLOCK") : TEXT(""))
		: FString::Printf(TEXT("CLEAR THE PASS: %d LEFT   TRUCKS LEAVE IN %.0f   RELAY %.0f%%   ENGINES %d"), Standing, FMath::Max(Patience - LiveTime, 0.f), Home.Hp, On);
	Markers.Add({Home.P + FVector(0, 0, 600), FString::Printf(TEXT("RELAY %.0f%%"), Home.Hp), Home.Hp < 40 ? Red : Green});
	if (!bRolling)
		for (int32 c = 0; c < 3; ++c)
		{
			FVector Sum = FVector::ZeroVector;
			int32 N = 0;
			for (const AZvAUnits::FUnit& X : U->Units) if (X.Group == 30 + c) { Sum += X.P; ++N; }
			if (N) Markers.Add({Sum / N + FVector(0, 0, 300), FString::Printf(TEXT("CROWD %d"), N), Amber});
		}
	for (int32 B : Roadblock[0]) if (Rd->Integrity(B) >= .5f) Markers.Add({Rd->Where(B), TEXT("ROADBLOCK"), Rd->bHeld ? Red : Amber});
	Results = {{TEXT("Trucks through"), FString::Printf(TEXT("%d of 5"), Rd->Arrived)}, {TEXT("Relay"), FString::Printf(TEXT("%.0f%%"), Home.Hp)}, {TEXT("Engines found"), FString::Printf(TEXT("%d of %d"), Engines.Num() - On, Engines.Num())}};
	if (Home.Hp <= 0) Fail(TEXT("The relay was overrun"));
	if (Safe < ConvoyMinLeft) Fail(TEXT("The trucks were lost"));
	if (FailReason.IsEmpty() && bRolling && bDone && Left == 0 && (U->CountZombies() <= 8 || LiveTime > RolledAt + 175))
	{
		Finish(Rd->Arrived / 5.f, Home.Hp);
		Go(EZvAPhase::Debrief);
		Say({Rd->Arrived == 5 ? TEXT("LAO_090") : TEXT("LAO_091"), TEXT("LAO_092")});
	}
}

void AZvAMission::OnFlare()
{
	if (Phase != EZvAPhase::Live) return;
	const int32 Left = AZvAGameMode::Get(this)->Gunship->Ammo[(int32)EZvAWeapon::Flare];
	if (Left == 0) Say({TEXT("DLT_023")});
	else if (Left == 8) Talk({TEXT("DLT_022")}, 10);
	else Chat({TEXT("DLT_020"), TEXT("DLT_021")}, 18);
}

/** The camp in the delta: bring the villagers in along the causeway, then hold until the sun is up. */
void AZvAMission::TickDelta(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	constexpr float Dawn = 212;
	constexpr int32 MaxLost = 14;
	if (G->Audio) G->Audio->KeepLoop(G->Audio->Has(TEXT("paddy_night")) ? TEXT("paddy_night") : TEXT("jungle_night"), .10f, 1.f);
	auto Villagers = [&](int32 N)
	{
		const FVector C = G->WorldGen->FindOpen(AZvAWorld::HamletAt() + FVector(8, 0, 0) * M, 0, 8 * M);
		for (int32 i = 0; i < N; ++i) if (U->Spawn(EZvAUnit::Civilian, G->WorldGen->FindOpen(C, 0, 7 * M), 11, false, 2)) ++CivTotal;
	};
	const FEvent Events[] = {
		{5,   [&] { Wave(Z, 10, -120, -190, 20, 1); }},
		{18,  [&] { Wave(Z, 10, 30, 210, 22, 1); }},
		{34,  [&] { Say({TEXT("DLT_011")}); Villagers(8); Wave(Z, 11, -262, 60, 18, 2); }},
		{48,  [&] { Wave(Rn, 5, -150, 170, 14, 2); }},
		{56,  [&] { Villagers(8); Wave(Z, 11, -262, -70, 18, 2); }},
		{74,  [&] { Say({TEXT("DLT_026")}); Wave(Z, 18, -10, 250, 26, 1); }},
		{94,  [&] { Say({TEXT("DLT_025")}); Wave(Z, 15, 214, -20, 20, 1); Wave(Br, 1, 214, 10, 8, 1); }},
		{114, [&] { Say({TEXT("DLT_027")}); Wave(Z, 20, -40, -270, 26, 1); Wave(Rn, 6, 60, -240, 16, 1); }},
		{134, [&] { Wave(Z, 14, -230, 0, 20, 1); Wave(Br, 2, -210, 0, 8, 1); }},
		{148, [&] { Say({TEXT("DLT_040")}); Wave(Z, 28, 20, -280, 28, 1); }},
		{154, [&] { Say({TEXT("CTK_106")}); }},
		{160, [&] { Wave(Z, 14, 212, 30, 20, 1); Wave(Rn, 7, 20, 250, 16, 1); }},
		{176, [&] { Wave(Z, 20, -80, 250, 26, 1); Wave(Br, 2, -60, 230, 8, 1); }},
		{190, [&] { Wave(Rn, 9, -200, -160, 18, 1); }},
	};
	Run(Events);
	const int32 Walking = U->CountType(EZvAUnit::Civilian), Lit = G->Fx->LitFlares();
	// What the camp says about the light
	if (Lit && Told == 0) { Told = 1; Say({TEXT("DLT_010")}); }
	DarkFor = Lit ? 0 : DarkFor + Dt;
	if (DarkFor > 14 && LiveTime > 30 && U->CountZombies() > 5 && G->Gunship->Ammo[(int32)EZvAWeapon::Flare] > 0) Bark(TEXT("DLT_012"), 35);
	if (NextEvent > 4 && Walking == 0 && Called == 0) { Called = 1; if (U->CiviliansSaved) Say({TEXT("DLT_013")}); }
	int32 Inside = 0;
	for (const AZvAUnits::FUnit& X : U->Units) Inside += X.IsZombie() && AZvATerrain::CampEdge(X.P.X, X.P.Y) < -5 * M;
	if (Inside > 2) Bark(TEXT("DLT_030"), 45);
	FSite& Home = Sites[0];
	if (Home.Hp < 55) Bark(TEXT("DLT_031"), 50);
	const int32 Left = FMath::Max(0, FMath::CeilToInt32(Dawn - LiveTime));
	Progress = FString::Printf(TEXT("FIRST LIGHT IN %d:%02d   BUNKER %.0f%%   VILLAGERS SAFE %d/16   LOST %d/%d"), Left / 60, Left % 60, Home.Hp, U->CiviliansSaved, Casualties(), MaxLost);
	Markers.Add({Home.P + FVector(0, 0, 600), FString::Printf(TEXT("COMMAND BUNKER %.0f%%"), Home.Hp), Home.Hp < 40 ? Red : Green});
	if (Walking) Markers.Add({FVector(-32 * M, 0, 300), TEXT("GATE"), Amber});
	else if (LiveTime < 56) Markers.Add({AZvAWorld::HamletAt() + FVector(0, 0, 500), TEXT("HAMLET"), Amber});
	Results = {{TEXT("Villagers safe"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("Command bunker"), FString::Printf(TEXT("%.0f%%"), Home.Hp)}};
	if (Home.Hp <= 0) Fail(TEXT("The command bunker was overrun"));
	if (Casualties() >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && bDone && LiveTime >= Dawn && Walking == 0)
	{
		Finish(CivTotal ? (float)U->CiviliansSaved / CivTotal : 0, Home.Hp);
		Go(EZvAPhase::Debrief);
		G->WorldGen->SetLook(EZvALook::Dawn);
		Say({Casualties() < 6 ? TEXT("DLT_090") : TEXT("DLT_091"), TEXT("DLT_092")});
	}
}

float AZvAMission::RunwayLeft() const { return FMath::Max(0.f, 100 - Holed); }

void AZvAMission::OnBlast(const FVector& P, EZvAWeapon W)
{
	AZvAGunship* S = AZvAGameMode::Get(this)->Gunship;
	if (ZvASpec(W).Punch != EZvAPunch::Small && FVector::Dist2D(P, S->Aim) < 70 * M) S->Flash = FMath::Min(S->Flash + .45f, 1.f);
	if (Phase == EZvAPhase::Live && Index == (int32)EZvAJob::AnLoc && ZvASpec(W).Punch != EZvAPunch::Small)
		if (AZvASupply* C = CrateNear(P, (ZvASpec(W).Punch == EZvAPunch::Large ? 13 : 5) * M)) C->Hp -= ZvASpec(W).Punch == EZvAPunch::Large ? 100 : 26;
	if (Phase != EZvAPhase::Live || Index != (int32)EZvAJob::Field || ZvASpec(W).Punch == EZvAPunch::Small) return;
	if (FMath::Abs(P.Y) < 17 * M && FMath::Abs(P.X) < 272 * M)
	{
		Holed += ZvASpec(W).Punch == EZvAPunch::Large ? 20 : 2.5f;
		Bark(TEXT("GRN_040"), 20);
	}
	if (Transport && Transport->OnGround() && Sites.Num() && FVector::Dist2D(P, Transport->GetActorLocation()) < 20 * M) { Sites[0].Hp -= ZvASpec(W).Punch == EZvAPunch::Large ? 60 : 15; Bark(TEXT("MIS_082"), 10); }
}

/** The airfield: three blocks of parked trucks to be moved by hand, then a transport to cover while it is on the ground. */
void AZvAMission::TickField(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvARides* Rd = G->Rides;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	using EStep = AZvATransport::EStep;
	constexpr int32 MaxLost = 16; if (G->Audio && G->Audio->Has(TEXT("surf"))) G->Audio->KeepLoop(TEXT("surf"), .08f, 1.f);
	const FEvent Events[] = {
		{4,   [&] { Wave(Z, 12, -150, -150, 18, 1); }},
		{20,  [&] { Say({TEXT("GRN_021")}); Wave(Z, 12, -110, 100, 20, 1); }},
		{36,  [&] { Wave(Rn, 6, -40, -180, 14, 1); }},
		{52,  [&] { Say({TEXT("GRN_020")}); Wave(Z, 18, 30, -190, 24, 1); }},
		{72,  [&] { Wave(Z, 14, 90, 100, 22, 1); }},
		{90,  [&] { Wave(Br, 2, 40, -185, 10, 1); Wave(Z, 10, -60, -170, 18, 1); }},
		{108, [&] { Wave(Z, 20, 120, -200, 26, 1); }},
		{126, [&] { Say({TEXT("GRN_021")}); Wave(Rn, 8, 190, 100, 14, 1); Wave(Z, 10, 60, 100, 18, 1); }},
		{146, [&] { Wave(Z, 20, 50, -205, 26, 1); Wave(Br, 2, 90, -190, 10, 1); }},
		{168, [&] { Wave(Z, 18, 130, 102, 26, 1); }},
		{188, [&] { Wave(Z, 20, 20, -200, 26, 1); Wave(Rn, 8, 220, -190, 14, 1); }},
		{212, [&] { Wave(Z, 22, 100, -210, 26, 1); Wave(Br, 2, 60, -200, 10, 1); }},
		{236, [&] { Wave(Z, 20, 160, 102, 24, 1); }},
	};
	if (!Transport || Transport->Step < EStep::Turning) Run(Events);

	FSquad* Hammer = Squads.Num() ? &Squads[0] : nullptr;
	for (int32 b = 0; b < 3; ++b)
	{
		const int32 N = U->CountGroup(30 + b);
		if (N && (N < 12 + b * 6 || (b == Cleared && Hammer && Hammer->P.X > (FieldBlock[b] - 60) * M))) Wake(30 + b);
	}
	const int32 Rangers = Hammer ? Hammer->Left : 0;
	if (Cleared < 3)
	{
		const FVector B = FVector(FieldBlock[Cleared], 0, 0) * M;
		int32 Close = 0, Hands = 0, Wrecks = 0;
		for (const AZvAUnits::FUnit& X : U->Units)
		{
			const double D = FVector::Dist2D(X.P, B);
			Close += X.IsZombie() && D < 24 * M;
			Hands += Hammer && X.Group == Hammer->Group && D < 24 * M;
		}
		for (int32 Id : Blocks[Cleared]) Wrecks += Rd->Integrity(Id) < .3f;
		const float Need = 11 + Wrecks * 6;
		if (Hands >= 2 && Work == 0) { Bark(Wrecks ? TEXT("GRN_014") : TEXT("GRN_010"), 30); Work = .01f; }
		if (Hands >= 2 && Close < 4) Work += Dt;
		else if (Hands >= 2) Bark(TEXT("GRN_013"), 25);
		if (Work >= Need)
		{
			for (int32 n = 0; n < 3; ++n) Rd->DriveOff(Blocks[Cleared][n], FVector2D(FieldBlock[Cleared] - 12 + n * 12, 27 + (n & 1) * 3) * M);
			G->Sound(TEXT("truck_engine"), .4f);
			Work = 0;
			if (++Cleared < 3)
			{
				Say({TEXT("GRN_011")});
				const FVector Next = FVector(FieldBlock[Cleared], 0, 0) * M;
				U->Order(Hammer->Group, Next - FVector(15 * M, 0, 0), 1);
				G->WorldGen->SetGoal(1, Next, 9 * M, false);
			}
			else
			{
				Say({TEXT("GRN_012"), TEXT("GRN_030")});
				U->Order(Hammer->Group, FVector(AZvATransport::StopX + 4 * M, -27 * M, 0), 1);
				G->WorldGen->SetGoal(1, FVector(AZvATransport::StopX, 0, 0), 9 * M, false);
				LandIn = 11;
			}
		}
		Progress = FString::Printf(TEXT("ROADBLOCK %d/3   %s   RUNWAY %.0f%%   STUDENTS %d   LOST %d/%d"), Cleared + 1, Work <= 0 ? TEXT("RANGERS MOVING UP") : Close >= 4 ? TEXT("TOO MANY DEAD NEARBY") : *FString::Printf(TEXT("MOVING TRUCKS %.0f%%"), FMath::Min(100.f, 100 * Work / Need)), RunwayLeft(), CivTotal - U->CiviliansLost, Casualties(), MaxLost);
	}
	else if (!Transport)
	{
		int32 On = 0;
		for (const AZvAUnits::FUnit& X : U->Units) On += X.IsZombie() && FMath::Abs(X.P.Y) < 19 * M && FMath::Abs(X.P.X) < 250 * M;
		LandIn -= Dt;
		if (LandIn <= 0 && On > 8 && (Waited += Dt) < 40) Bark(TEXT("GRN_031"), 30);
		else if (LandIn <= 0)
		{
			Transport = GetWorld()->SpawnActor<AZvATransport>();
			Transport->Setup();
		}
		Progress = FString::Printf(TEXT("%s   RUNWAY %.0f%%   STUDENTS %d   LOST %d/%d"), LandIn > 0 ? *FString::Printf(TEXT("TRANSPORT ON FINAL IN %.0f"), LandIn) : *FString::Printf(TEXT("CLEAR THE RUNWAY: %d LEFT"), On), RunwayLeft(), CivTotal - U->CiviliansLost, Casualties(), MaxLost);
	}
	else
	{
		const FVector P = Transport->GetActorLocation();
		if (Transport->Step == EStep::Waiting && Called == 0)
		{
			Called = 1;
			Waited = 0;
			FSite& S = Sites.AddDefaulted_GetRef();
			S.Name = TEXT("TRANSPORT");
			S.P = FVector(P.X, P.Y, 0);
			S.Field = 1;
			S.Radius = 14 * M;
			U->Gnaw[1] = 0;
			U->bOpen[2] = true;
			for (AZvAUnits::FUnit& X : U->Units) if (X.Type == EZvAUnit::Civilian) { X.Goal = 2; X.bRun = true; X.State = AZvAUnits::EState::Move; }
			Say({TEXT("GRN_032")});
		}
		const int32 Waiting = U->CountType(EZvAUnit::Civilian);
		if (Transport->Step == EStep::Waiting && ((Waited += Dt) > 75 || Waiting == 0))
		{
			U->bOpen[2] = false;
			Sites[0].Field = 3; // out of their reach from here on
			Say({TEXT("GRN_034")});
			Transport->Depart();
		}
		if (Sites.Num() && Sites[0].Hp < 65) Bark(TEXT("GRN_033"), 40);
		Progress = FString::Printf(TEXT("%s   ABOARD %d/%d   TRANSPORT %.0f%%   LOST %d/%d"), Transport->Step < EStep::Waiting ? TEXT("TRANSPORT LANDING") : Transport->Step == EStep::Waiting ? TEXT("BOARDING") : TEXT("TRANSPORT LEAVING"), U->CiviliansSaved, CivTotal, Sites.Num() ? FMath::Max(Sites[0].Hp, 0.f) : 100.f, Casualties(), MaxLost);
		if (Transport->Step != EStep::Gone) Markers.Add({P + FVector(0, 0, 900), TEXT("TRANSPORT"), Sites.Num() && Sites[0].Hp < 40 ? Red : Green});
	}
	if (Cleared < 3) Markers.Add({FVector(FieldBlock[Cleared] * M, 0, 700), FString::Printf(TEXT("ROADBLOCK %d"), Cleared + 1), Amber});
	if (!Called) Markers.Add({AZvAWorld::CampusAt() + FVector(0, 0, 900), TEXT("STUDENTS"), Green});
	Results = {{TEXT("Students aboard"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("Runway"), FString::Printf(TEXT("%.0f%%"), RunwayLeft())}};
	if (RunwayLeft() <= 0 && (!Transport || Transport->Step == EStep::Final)) Fail(TEXT("The runway has too many holes in it"));
	if (Hammer && LiveTime > 2 && Rangers == 0 && Cleared < 3) Fail(TEXT("The Rangers were overrun"));
	if (Casualties() >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (Sites.Num() && Sites[0].Hp <= 0) Fail(TEXT("The transport was destroyed on the ground"));
	if (FailReason.IsEmpty() && Transport && Transport->Step == EStep::Gone)
	{
		Finish(CivTotal ? (float)U->CiviliansSaved / CivTotal : 0, FMath::Min(RunwayLeft(), Sites[0].Hp));
		Go(EZvAPhase::Debrief);
		Say({U->CiviliansSaved == CivTotal ? TEXT("GRN_090") : TEXT("GRN_091"), TEXT("GRN_092")});
	}
}

AZvASupply* AZvAMission::CrateNear(const FVector& P, double Within) const
{
	for (AZvASupply* C : Drops) if (C && C->IsLying() && FVector::Dist2D(C->Crate, P) < Within) return C;
	return nullptr;
}

/** An Loc: strongpoints that keep sending crowds until they are brought down, and crates to be carried in from a small field. */
void AZvAMission::TickAnLoc(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvAWorld* World = G->WorldGen;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	constexpr int32 MaxLost = 17, AllDrops = 4, Need = 3;
	static const TCHAR* const HiveName[3] = {TEXT("MARKET"), TEXT("HOTEL"), TEXT("CINEMA")};
	if (G->Audio) G->Audio->KeepLoop(TEXT("jungle_night"), .06f, 1.f);
	auto Plane = [&](double Dx, double Dy)
	{
		AZvASupply* C = GetWorld()->SpawnActor<AZvASupply>();
		C->Setup(AZvAWorld::DropAt() + FVector(Dx, Dy, 0) * M);
		Drops.Add(C);
		++Sent;
		if (Sent == 1) Say({TEXT("ANL_010")}); else Bark(TEXT("ANL_010"), 60);
	};
	const FEvent Events[] = {
		{30,  [&] { Plane(0, 2); }},
		{52,  [&] { Say({TEXT("ANL_023")}); Wave(Z, 11, -190, 130, 18, 2); }},
		{76,  [&] { Plane(16, -12); }},
		{64,  [&] { Wave(Z, 12, 185, 20, 20, 1); }},
		{84,  [&] { Wave(Z, 14, 0, -215, 24, 1); }},
		{92,  [&] { Wave(Rn, 8, -180, 60, 14, 2); }},
		{104, [&] { Wave(Z, 14, -60, 240, 18, 2); }},
		{114, [&] { Wave(Z, 16, 20, -220, 26, 1); Wave(Rn, 5, 180, 130, 14, 1); }},
		{122, [&] { Plane(-14, -20); }},
		{130, [&] { Say({TEXT("CTK_106")}); }},
		{138, [&] { Bark(TEXT("ANL_023"), 30); Wave(Z, 18, -195, 120, 18, 2); Wave(Br, 2, -170, 100, 8, 2); }},
		{148, [&] { Wave(Z, 20, -10, -215, 28, 1); Wave(Br, 2, 0, -190, 10, 1); }},
		{158, [&] { Wave(Z, 16, 180, 70, 20, 1); }},
		{168, [&] { Plane(10, 14); }},
		{182, [&] { Wave(Rn, 4, -30, 250, 14, 2); Wave(Z, 8, -185, 150, 18, 2); }},
		{192, [&] { Wave(Z, 10, 10, -220, 28, 1); }},
	};
	Run(Events);

	// The strongpoints
	int32 Up = 0;
	for (int32 h = 0; h < 3; ++h)
	{
		if (!bHiveUp[h]) continue;
		const AZvAWorld::FBuilding& B = World->Buildings[World->Hives[h]];
		const float Whole = B.Integrity();
		if (Whole < .5f || B.bFalling)
		{
			bHiveUp[h] = false;
			UE_LOG(LogZvA, Display, TEXT("ZVA_HIVE %s down at %.0f s"), HiveName[h], LiveTime);
			Say({bHiveUp[0] || bHiveUp[1] || bHiveUp[2] ? TEXT("ANL_020") : TEXT("ANL_021")});
			continue;
		}
		++Up;
		Markers.Add({FVector(B.Centre.X, B.Centre.Y, 1700), FString::Printf(TEXT("%s %.0f%%"), HiveName[h], FMath::Max(0.f, (Whole - .5f) * 200)), Red});
		if (LiveTime < HiveNext[h]) continue;
		HiveNext[h] = LiveTime + 15;
		if (U->CountZombies() > (LiveTime > 140 ? 75 : 105)) continue; // the last crates are hard enough to reach
		const double X = B.Centre.X / M, Y = B.Centre.Y / M + 17;
		Wave(Z, 9, X, Y, 9, 1);
		if (LiveTime > 60 && FMath::RandBool()) Wave(Rn, 3, X, Y, 9, 1);
		if (LiveTime > 90 && FMath::RandRange(0, 3) == 0) Wave(Br, 1, X, Y, 9, 1);
	}
	if (Up == 3 && LiveTime > 55) Bark(TEXT("ANL_022"), 50);

	// The crates
	FSquad* Hammer = Squads.Num() ? &Squads[0] : nullptr;
	FString Doing = Sent < AllDrops ? TEXT("WAITING FOR THE HERCULES") : TEXT("HOLD ON");
	int32 Open = AllDrops - Sent;
	for (int32 i = 0; i < Drops.Num(); ++i)
	{
		AZvASupply* C = Drops[i];
		if (!C || C->IsOver()) continue;
		++Open;
		if (!C->IsLying())
		{
			if (C->bOut && !C->bTold) { C->bTold = true; Bark(TEXT("ANL_011"), 30); }
			if (C->bOut) Markers.Add({C->Crate + FVector(0, 0, 500), TEXT("SUPPLIES"), Amber});
			if (Fetching < 0) Doing = C->bOut ? TEXT("CRATE COMING DOWN") : TEXT("HERCULES RUNNING IN");
			continue;
		}
		// -ZvAHoles: every crate is hit, to check that losing them loses the mission
		static const bool bHoles = FParse::Param(FCommandLine::Get(), TEXT("ZvAHoles"));
		if (bHoles) OnBlast(C->Crate, EZvAWeapon::Gun105);
		if (C->Hp <= 0)
		{
			C->Smash();
			++Broken;
			--Open;
			Say({TEXT("ANL_015")});
			if (Fetching == i) Fetching = -1;
			continue;
		}
		if (Fetching < 0 && Hammer)
		{
			Fetching = i;
			Work = 0;
			World->SetGoal(2, C->Crate, 4 * M, false);
			U->Order(Hammer->Group, C->Crate, 2);
			Say({TEXT("ANL_012")});
		}
		Markers.Add({C->Crate + FVector(0, 0, 500), FString::Printf(TEXT("CRATE %.0f%%"), C->Hp), C->Hp < 50 ? Red : Amber});
		if (Fetching != i) continue;
		int32 Hands = 0, Close = 0;
		for (const AZvAUnits::FUnit& X : U->Units)
		{
			const double D = FVector::Dist2D(X.P, C->Crate);
			Hands += Hammer && X.Group == Hammer->Group && D < 13 * M;
			Close += X.IsZombie() && D < 20 * M;
		}
		constexpr float Takes = 10;
		if (Hands >= 2 && Close < 4) Work += Dt; else if (Hands >= 2) Bark(TEXT("ANL_014"), 25);
		Doing = Hands < 2 ? TEXT("HAMMER MOVING TO THE CRATE") : Close >= 4 ? TEXT("TOO MANY DEAD AT THE CRATE") : *FString::Printf(TEXT("UNLOADING %.0f%%"), FMath::Min(100.f, 100 * Work / Takes));
		if (Work < Takes) continue;
		C->Take();
		++Carried;
		--Open;
		Fetching = -1;
		Work = 0;
		Say({TEXT("ANL_013")});
		U->Order(Hammer->Group, FVector(-20, 120, 0) * M, 2);
	}

	FSite& Home = Sites[0];
	if (Home.Hp < 65) Bark(TEXT("ANL_030"), 45);
	Progress = FString::Printf(TEXT("SUPPLIES %d/%d   %s   STRONGPOINTS %d   POST %.0f%%   LOST %d/%d"), Carried, AllDrops, *Doing, Up, FMath::Max(Home.Hp, 0.f), Casualties(), MaxLost);
	Markers.Add({Home.P + FVector(0, 0, 600), FString::Printf(TEXT("COMMAND POST %.0f%%"), FMath::Max(Home.Hp, 0.f)), Home.Hp < 40 ? Red : Green});
	Results = {{TEXT("Supply drops brought in"), FString::Printf(TEXT("%d of %d"), Carried, AllDrops)}, {TEXT("Strongpoints destroyed"), FString::Printf(TEXT("%d of 3"), 3 - Up)}, {TEXT("Command post"), FString::Printf(TEXT("%.0f%%"), FMath::Max(Home.Hp, 0.f))}};
	if (Home.Hp <= 0) Fail(TEXT("The command post was overrun"));
	if (Carried + Open < Need) Fail(TEXT("Too many supply drops were lost"));
	if (Hammer && LiveTime > 2 && Hammer->Left == 0) Fail(TEXT("Nobody is left to fetch the supplies"));
	if (Casualties() >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && bDone && Open == 0)
	{
		Finish((float)Carried / AllDrops, FMath::Min(Home.Hp, 100.f - Up * 12));
		Go(EZvAPhase::Debrief);
		Say({Carried == AllDrops ? TEXT("ANL_090") : TEXT("ANL_091"), TEXT("ANL_092")});
	}
}

void AZvAMission::SendTrucks(int32 N, int32 Way, int32 Armoured)
{
	AZvARides* Rd = AZvAGameMode::Get(this)->Rides;
	for (int32 i = 0; i < N; ++i)
	{
		const bool bArmour = i < Armoured;
		const double Lane = (i & 1 ? 2.5 : -2.5) * M;
		const int32 Id = Rd->Park(bArmour ? EZvARide::Carrier : i == N - 1 && N > 2 ? EZvARide::Pickup : EZvARide::ArmyTruck, FVector2D(-Way * (335 + i * 19) * M, Lane), Way > 0 ? 0 : 180, FLinearColor(.12f, .135f, .075f), .75f);
		float Tough = 3.5f;
		FParse::Value(FCommandLine::Get(), TEXT("ZvAThick="), Tough); // for trying out
		Rd->Toughen(Id, bArmour ? Tough * .7f : Tough, Haulers.Num() < 3 ? 8 : bArmour ? 9.5f : 11); // the first three give the player time to look round
		Haulers.Add({Id, Way, Lane, bArmour ? 10 : i == N - 1 && N > 2 ? 5 : 12, bArmour, false});
	}
}

void AZvAMission::Unload(FHauler& H, float Share)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	const FVector P = G->Rides->Where(H.Id);
	int32 N = FMath::RoundToInt32(H.Load * Share);
	if (FZvAFun::Now().Has(&FZvAFun::bHorde)) N *= 2;
	const bool bDeck = FMath::Abs(P.X) < 42 * M;
	for (int32 i = 0; i < N; ++i)
	{
		const FVector Q(P.X + FMath::FRandRange(-7., 7.) * M, bDeck ? FMath::FRandRange(-4.5, 4.5) * M : P.Y + FMath::FRandRange(-6., 6.) * M, 0);
		G->Units->Spawn(i % 5 == 4 ? EZvAUnit::Runner : EZvAUnit::Zombie, bDeck ? Q : G->WorldGen->FindOpen(Q, 0, 2 * M), 10, false, 1);
	}
	G->Rides->Halt(H.Id);
	H.bDone = true;
	UE_LOG(LogZvA, Display, TEXT("ZVA_TRUCK ends at %.0f m, %d get out, %.0f s"), P.X / M, N, LiveTime);
}

/** The Pacora bridge: columns of trucks that unload wherever they are stopped, and a bridge that has to outlast them. */
void AZvAMission::TickPacora(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvAWorld* World = G->WorldGen;
	AZvARides* Rd = G->Rides;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	constexpr int32 MaxLost = 12, MaxThrough = 3, AllTrucks = 21;
	const int32 Span_ = World->Bridges[1];
	if (G->Audio) G->Audio->KeepLoop(TEXT("jungle_night"), .07f, 1.f);
	const FEvent Events[] = {
		{26,  [&] { Wave(Z, 9, 120, -60, 20, 1); }},
		{46,  [&] { Say({TEXT("PAN_010")}); SendTrucks(4, -1); }},
		{60,  [&] { Wave(Z, 12, -130, -170, 20, 1); }},
		{78,  [&] { Wave(Rn, 6, 150, 70, 16, 1); Wave(Z, 10, 190, 20, 18, 1); }},
		{88,  [&] { Say({TEXT("PAN_011")}); SendTrucks(4, 1); }},
		{92,  [&] { SendTrucks(3, -1); }},
		{112, [&] { Wave(Z, 12, 130, -50, 22, 1); Wave(Br, 2, 150, 0, 8, 1); }},
		{134, [&] { Say({TEXT("PAN_012"), TEXT("PAN_013")}); SendTrucks(7, -1, 2); }},
		{150, [&] { Wave(Z, 16, -110, -180, 20, 1); Wave(Rn, 5, -230, -60, 14, 1); }},
		{168, [&] { Wave(Z, 16, 170, 30, 24, 1); Wave(Br, 2, 180, 0, 8, 1); }},
		{186, [&] { Say({TEXT("PAN_040")}); Wave(Z, 12, 150, -40, 22, 1); }},
	};
	Run(Events);

	// The trucks
	int32 Rolling = 0;
	LawIn -= Dt;
	const bool bTeam = Squads.Num() && Squads[0].Left > 0;
	for (int32 i = 0; i < Haulers.Num(); ++i)
	{
		FHauler& H = Haulers[i];
		if (H.bDone) continue;
		const FVector P = Rd->Where(H.Id);
		const double End = H.Way < 0 ? -50 * M : -74 * M; // just past the bridge, or up to the team's back
		if (!Rd->Steer(H.Id, FVector2D(FMath::Abs(P.Y - H.Lane) > 50 ? P.X + H.Way * 11 * M : End + H.Way * 6 * M, H.Lane)))
		{
			++Halted;
			const bool bBurnt = Rd->Integrity(H.Id) <= 0;
			Unload(H, bBurnt ? .4f : .8f);
			if (!Call(bBurnt ? TEXT("PAN_024") : TEXT("PAN_020"), 22)) Call(TEXT("PAN_020"), 40);
			continue;
		}
		if ((P.X - End) * H.Way >= 0)
		{
			++GotBy;
			Unload(H, 1);
			Say({GotBy == MaxThrough - 1 ? TEXT("PAN_023") : TEXT("PAN_022")});
			continue;
		}
		// On the open road they swerve out over the grass. The bridge has two lanes and no more.
		const double ToGo = -P.X * H.Way - 34 * M; // to the near end of the bridge; the western trucks stop before it
		const bool bNarrow = H.Way < 0 && ToGo < 21 * M;
		if (bNarrow && FMath::Abs(H.Lane) > 3 * M) H.Lane = H.Lane > 0 ? 2.5 * M : -2.5 * M;
		if (!Rd->LaneClear(H.Id, H.Way, H.Lane, 13 * M))
		{
			static const double Try[] = {-1, 3.2, -3.2, 5.4, -5.4};
			const double Base = H.Lane > 0 ? 2.5 * M : -2.5 * M;
			bool bFound = false;
			for (int32 t = 0; t < (bNarrow ? 1 : 5) && !bFound; ++t)
				if (Rd->LaneClear(H.Id, H.Way, Base * Try[t], 17 * M)) { H.Lane = Base * Try[t]; bFound = true; }
			if (!bFound)
			{
				// Something that is itself moving may get out of the way; a wreck will not.
				bool bMoving = false;
				for (const FHauler& O : Haulers) bMoving |= !O.bDone && O.Id != H.Id && O.Way == H.Way && (Rd->Where(O.Id).X - P.X) * H.Way > 0 && FMath::Abs(Rd->Where(O.Id).X - P.X) < 20 * M;
				if (!bMoving) { ++Halted; Unload(H, 1); Call(TEXT("PAN_025"), 30); continue; }
				Rd->Halt(H.Id);
			}
		}
		++Rolling;
		Markers.Add({P + FVector(0, 0, 350), H.bArmour ? TEXT("ARMOR") : TEXT("TRUCK"), Red});
		// The team has three rockets, for what the gunship misses. The second one goes wide.
		if (bTeam && Laws > 0 && LawIn <= 0 && FMath::Abs(P.X + 58 * M) < 62 * M)
		{
			LawIn = 5;
			--Laws;
			Say({TEXT("PAN_021")});
			const FVector Hit = P + (Laws == 1 ? FVector(5, 6, 0) * M : FVector(0, 0, 60));
			G->Fx->Explosion(Hit, EZvAWeapon::Gun40, World->Terrain->SurfaceAt(Hit), true, 1.f);
			Rd->BlastHulks(Hit, 4 * M, 170, 300, true);
		}
	}

	if (LiveTime > 192 && !bRelief)
	{
		bRelief = true;
		for (int32 k = 0; k < 2; ++k) Rd->SendAlly(EZvARide::Carrier, k ? TEXT("RELIEF TWO") : TEXT("RELIEF ONE"), 2, {FVector2D(-330 - k * 16, 0) * M, FVector2D(-84 - k * 16, k ? 3. : -3.) * M});
	}

	FSite& Post = Sites[0];
	const float Deck = World->BridgeHealth(Span_) * 100;
	int32 Over = 0;
	for (const AZvAUnits::FUnit& X : U->Units) Over += X.IsZombie() && X.P.X < -36 * M && FVector::Dist2D(X.P, Post.P) < 45 * M;
	if (Over > 6) Bark(TEXT("PAN_031"), 40);
	if (Deck < 55) Bark(TEXT("PAN_030"), 35);
	const int32 Dead = Casualties();
	Progress = FString::Printf(TEXT("TRUCKS STOPPED %d/%d   THROUGH %d/%d   BRIDGE %.0f%%   BRIDGEHEAD %.0f%%   LOST %d/%d"), Halted, AllTrucks, GotBy, MaxThrough, Deck, FMath::Max(Post.Hp, 0.f), Dead, MaxLost);
	Markers.Add({World->Buildings[Span_].Centre + FVector(0, 0, 900), FString::Printf(TEXT("BRIDGE %.0f%%"), Deck), Deck < 45 ? Red : Green});
	Markers.Add({Post.P + FVector(0, 0, 300), FString::Printf(TEXT("BRIDGEHEAD %.0f%%"), FMath::Max(Post.Hp, 0.f)), Post.Hp < 40 ? Red : Green});
	Results = {{TEXT("Trucks stopped"), FString::Printf(TEXT("%d of %d"), Halted, AllTrucks)}, {TEXT("Bridge"), FString::Printf(TEXT("%.0f%%"), Deck)}, {TEXT("Bridgehead"), FString::Printf(TEXT("%.0f%%"), FMath::Max(Post.Hp, 0.f))}};
	if (Deck <= 0) Fail(TEXT("The bridge is down"));
	if (GotBy >= MaxThrough) Fail(TEXT("Too many trucks got through"));
	if (Post.Hp <= 0) Fail(TEXT("The bridgehead was overrun"));
	if (Dead >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && bDone && Rolling == 0 && LiveTime > 214 && (U->CountZombies() <= 8 || LiveTime > 245))
	{
		Finish(1 - (float)GotBy / MaxThrough, FMath::Min(Post.Hp, Deck));
		Go(EZvAPhase::Debrief);
		Say({GotBy ? TEXT("PAN_091") : TEXT("PAN_090"), TEXT("PAN_092")});
	}
}

/** Tower Bridge: the road has to last until everyone is over, and not a minute longer. */
void AZvAMission::TickLondon(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvAWorld* World = G->WorldGen;
	AZvARides* Rd = G->Rides;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	constexpr int32 MaxLost = 30, PerBus = 8, AllBuses = 6;
	const double BankS = 54 * M;
	const int32 Id = World->Bridges[1];
	auto Walkers = [&](int32 N, double X, double Y) { const FVector C = World->FindOpen(FVector(X, Y, 0) * M, 0, 6 * M); for (int32 i = 0; i < N; ++i) if (U->Spawn(EZvAUnit::Civilian, World->FindOpen(C, 0, 5 * M), 11, false, 1)) ++CivTotal; };
	// They come out of the side streets, close enough to reach the road while people are still on it.
	const FEvent Events[] = {
		{2,   [&] { Walkers(8, 7, 106); Wave(Z, 10, 80, 192, 14, 1); Wave(Z, 7, -92, 168, 12, 1); }},
		{14,  [&] { Wave(Rn, 5, -140, 172, 14, 1); Wave(Z, 8, 130, 210, 14, 1); }},
		{28,  [&] { Say({TEXT("LON_010")}); Walkers(8, -8, 118); Wave(Z, 12, -72, 186, 18, 1); Wave(Br, 1, 45, 228, 6, 1); }},
		{42,  [&] { Say({TEXT("LON_012")}); Wave(Z, 12, -110, -232, 16, 1); Wave(Rn, 3, 140, 142, 10, 1); }},
		{54,  [&] { Say({TEXT("LON_011")}); Rd->StartConvoy({FVector2D(-2.5, 345) * M, FVector2D(-2.5, -72.5) * M, FVector2D(74, -72.5) * M}, {EZvARide::Decker, EZvARide::Decker, EZvARide::Decker}, 48 * M, true); }},
		{60,  [&] { Wave(Z, 14, 100, 240, 16, 1); Wave(Rn, 5, 8, 280, 14, 1); }},
		{80,  [&] { Walkers(8, 9, 112); Wave(Z, 14, -96, 176, 16, 1); Wave(Rn, 5, 100, 134, 12, 1); }},
		{96,  [&] { Wave(Z, 12, 196, -92, 16, 1); Wave(Br, 2, -30, 184, 8, 1); Wave(Z, 12, 62, 132, 14, 1); }},
		{108, [&] { Say({TEXT("LON_013")}); Wave(Z, 40, 0, 255, 34, 1); Wave(Br, 2, 0, 230, 10, 1); }},
	};
	Run(Events);

	// Whoever was on the road when it went is in the river now.
	TArray<FVector> Under;
	for (const AZvAUnits::FUnit& X : U->Units) if (const double W = World->Terrain->WaterAt(X.P.X, X.P.Y); W > X.P.Z + 2 * M) Under.Add(X.P);
	for (const FVector& P : Under) { G->Fx->Splash(FVector(P.X, P.Y, World->Terrain->WaterAt(P.X, P.Y)), .7f); U->CrushAt(P, 20, FVector(0, 0, -200)); }
	Rd->Sink();

	// Buses that got there, and buses that did not
	if (Rd->Arrived > BusesIn) { U->CiviliansSaved += (Rd->Arrived - BusesIn) * PerBus; BusesIn = Rd->Arrived; }
	if (Rd->Lost > BusesLost) { U->CiviliansLost += (Rd->Lost - BusesLost) * PerBus; BusesLost = Rd->Lost; Say({TEXT("LON_033")}); }

	const AZvAWorld::FBuilding& Road = World->Buildings[Id];
	FVector Hole;
	const bool bGap = World->FindGap(Id, Hole);
	const double Line = bGap ? Hole.Y : BankS; // anyone south of this has not crossed
	int32 South = 0, North = 0, OnRoad = 0, Over = 0;
	for (const AZvAUnits::FUnit& X : U->Units)
	{
		if (X.Type == EZvAUnit::Civilian) ++(X.P.Y > (bGap ? Line : -BankS) ? South : North);
		if (X.IsZombie()) { OnRoad += FMath::Abs(X.P.Y) < BankS && FMath::Abs(X.P.X) < 7 * M; Over += X.P.Y < -BankS && FVector::Dist2D(X.P, Sites[0].P) < 40 * M; }
	}
	int32 BusSouth = 0, BusAll = 0;
	for (const AZvARides::FRide& R : Rd->Rides)
	{
		if (!R.InConvoy()) continue;
		++BusAll;
		BusSouth += R.P.Y > (bGap ? Line : -BankS);
		Markers.Add({R.P + FVector(0, 0, 620), TEXT("BUS"), Blue});
	}
	const bool bHammer = Squads.Num() && Squads[0].Left > 0;
	auto Step_ = [&](ESpan S) { RoadStep = S; SpanAt = LiveTime; UE_LOG(LogZvA, Display, TEXT("ZVA_TOWERS step %d at %.0f s: north %.0f%% south %.0f%%"), (int32)S, LiveTime, Sites[1].Hp, Sites[2].Hp); };
	const float In = LiveTime - SpanAt;
	FString Doing;
	switch (RoadStep)
	{
	case ESpan::Crossing:
		Doing = TEXT("CROSSING: KEEP THE ROAD OPEN");
		if (LiveTime > 112 && BusesIn + BusesLost + BusAll >= AllBuses && ((BusSouth == 0 && South == 0) || LiveTime > 172))
		{
			Step_(ESpan::PullBack);
			if (bHammer) { Say({TEXT("LON_020")}); World->SetGoal(2, FVector(14, -72, 0) * M, 7 * M, false); U->Order(Squads[0].Group, FVector(20, -76, 0) * M, 2); }
		}
		break;
	case ESpan::PullBack:
	{
		Doing = TEXT("LANCER IS CROSSING: WAIT");
		bool bBehind = false;
		if (bHammer) for (const AZvAUnits::FUnit& X : U->Units) bBehind |= X.Group == Squads[0].Group && X.P.Y > -34 * M;
		if (In > 2 && (!bBehind || In > 60)) { Step_(ESpan::Drop); if (bHammer) Say({TEXT("LON_021"), TEXT("LON_022")}); else Say({TEXT("LON_031"), TEXT("LON_022")}); }
		break;
	}
	case ESpan::Drop:
		Doing = TEXT("DROP THE ROADWAY NOW");
		Markers.Add({FVector(0, 0, Road.Centre.Z + 150), TEXT("DROP IT HERE"), Amber});
		if (In > 15) Bark(TEXT("LON_031"), 22);
		break;
	case ESpan::Cut:
		Doing = FString::Printf(TEXT("HOLD THE QUAY: %d s"), FMath::Max(0, FMath::CeilToInt32(40 - In)));
		break;
	}
	// The dead do not stop coming while there is a way over.
	if (!bGap && LiveTime > 128 + Pushes * 14 && Pushes < 12) { ++Pushes; Wave(Z, 16 + Pushes * 2, Pushes & 1 ? 25 : -25, 215, 24, 1); if (Pushes % 2) Wave(Rn, 6, 0, 240, 14, 1); if (Pushes % 3 == 0) Wave(Br, 2, 0, 280, 8, 1); }

	if (bGap && RoadStep != ESpan::Cut)
	{
		const bool bSoon = RoadStep != ESpan::Drop;
		UE_LOG(LogZvA, Display, TEXT("ZVA_SPAN road cut at %.0f m, %.0f s, %d people and %d buses left behind"), Hole.Y / M, LiveTime, South, BusSouth);
		Step_(ESpan::Cut);
		CutY = Hole.Y;
		Rd->StopAt = FMath::Max(345 * M - (Hole.Y + 9 * M), 0.0);
		G->Sound(TEXT("collapse"), 1.f);
		if (bSoon && South + BusSouth > 0) Say({TEXT("LON_032")}); else Say({TEXT("LON_023"), TEXT("LON_024")});
		// What is already on the north side makes for the noise.
		Wave(Z, 16, -105, -230, 18, 1);
		Wave(Rn, 7, 20, -242, 14, 1);
	}
	if (RoadStep == ESpan::Cut)
	{
		if (Told == 0 && In > 14) { Told = 1; Wave(Z, 14, 196, -92, 18, 1); Wave(Br, 1, -36, -235, 8, 1); Wave(Rn, 4, -48, -252, 12, 1); }
		if (Told == 1 && In > 40 && North == 0) { Told = 2; Say({TEXT("LON_040")}); Boats[1]->Leave(); }
	}
	// The first boat goes as soon as it is full.
	if (Boats.Num() == 2 && !Boats[0]->IsLeaving() && U->CiviliansSaved >= 32) Boats[0]->Leave();

	FSite& Quay = Sites[0];
	const float Deck = World->BridgeHealth(Id) * 100, Worst = FMath::Min(Sites[1].Hp, Sites[2].Hp);
	if (Over > 7) Bark(TEXT("LON_034"), 35);
	if (Worst < 75) Bark(TEXT("LON_030"), 30);
	const int32 Dead = Casualties();
	Progress = FString::Printf(TEXT("%s   SAFE %d/%d   LOST %d/%d   ROADWAY %.0f%%   TOWERS %.0f%% %.0f%%   QUAY %.0f%%"), *Doing, U->CiviliansSaved, CivTotal, Dead, MaxLost, Deck, Sites[1].Hp, Sites[2].Hp, Quay.Hp);
	for (int32 i : {1, 2}) Markers.Add({Sites[i].P + FVector(0, 0, 22 * M), FString::Printf(TEXT("%s %.0f%%"), *Sites[i].Name, Sites[i].Hp), Sites[i].Hp < 50 ? Red : Green});
	Markers.Add({Quay.P + FVector(0, 0, 300), FString::Printf(TEXT("QUAY %.0f%%"), Quay.Hp), Quay.Hp < 40 ? Red : Green});
	Results = {{TEXT("People on the boats"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("Buses across"), FString::Printf(TEXT("%d of %d"), BusesIn, AllBuses)}, {TEXT("Towers"), FString::Printf(TEXT("%.0f%% / %.0f%%"), Sites[1].Hp, Sites[2].Hp)}, {TEXT("Quay"), FString::Printf(TEXT("%.0f%%"), Quay.Hp)}};
	if (Worst <= 0) Fail(TEXT("A tower fell"));
	if (Quay.Hp <= 0) Fail(TEXT("The quay was overrun"));
	if (Dead >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && Told == 2 && Boats[1]->IsAway())
	{
		// Anyone still on the far side has been left there.
		const int32 Left = South + BusSouth * PerBus;
		U->CiviliansLost += Left;
		if (Casualties() >= MaxLost) { Fail(TEXT("Too many people were left behind")); return; }
		Finish((float)U->CiviliansSaved / FMath::Max(CivTotal, 1), (Quay.Hp + Worst) / 2);
		Go(EZvAPhase::Debrief);
		Say({U->CiviliansSaved >= CivTotal * .8f ? TEXT("LON_090") : TEXT("LON_091"), TEXT("LON_092")});
	}
}

/** Where the family at a stop waits. Side points away from the road. */
FVector AZvAMission::SchoolHome(int32 k, FVector& Side) const
{
	Side = k == 2 ? FVector(-1, 0, 0) : FVector(0, k == 3 ? 1 : -1, 0);
	return AZvAGameMode::Get(this)->WorldGen->FindOpen(FVector(AZvAWorld::StopsAt[k][0], AZvAWorld::StopsAt[k][1], 0) * M + Side * 11.5 * M, 0, 3 * M);
}

/** They stay indoors until they hear the bus. Anybody in a house that has been shot to pieces does not come out. */
void AZvAMission::ComeOut(int32 k)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	FVector Side;
	const FVector Home = SchoolHome(k, Side);
	const float Whole = SchoolHouse[k] == INDEX_NONE ? 1.f : G->WorldGen->Buildings[SchoolHouse[k]].Integrity();
	const int32 Alive = FMath::Clamp(FMath::CeilToInt32(10 * (Whole + .35f)), 0, 10);
	for (int32 i = 0; i < Alive; ++i) G->Units->Spawn(EZvAUnit::Civilian, G->WorldGen->FindOpen(Home, 0, 4 * M), 41 + k, true, 1);
	for (int32 i = 0; i < 3; ++i) G->Units->Spawn(EZvAUnit::Soldier, G->WorldGen->FindOpen(Home, 1 * M, 6 * M), 45 + k, true, 1);
	G->Units->CiviliansLost += 10 - Alive;
	if (Alive < 10) UE_LOG(LogZvA, Display, TEXT("ZVA_SCHOOL %d lost in the house at stop %d, %.0f%% of it left"), 10 - Alive, k + 1, Whole * 100);
}

/** What the crew says about power lines. */
void AZvAMission::TickStreet()
{
	const AZvAStreet* T = AZvAGameMode::Get(this)->Street;
	if (T->Snapped > WasSnapped) { WasSnapped = T->Snapped; if (T->HotEnds()) Call(TEXT("PWR_001"), 45, 5); }
	if (T->ShockedOurs > WasOursFried) { WasOursFried = T->ShockedOurs; Bark(TEXT("PWR_003"), 20); }
	else if (T->Shocked >= WasFried + 4) { WasFried = T->Shocked; Call(TEXT("PWR_002"), 45, 4); }
	const AZvARides* Rd = AZvAGameMode::Get(this)->Rides;
	for (const AZvAStreet::FLive& E : T->Ends)
	{
		if (!E.bHot || T->Power[E.Line] <= 0) continue;
		Markers.Add({E.P + FVector(0, 0, 200), FString::Printf(TEXT("LIVE WIRE %d s"), FMath::CeilToInt32(T->Power[E.Line])), Amber});
		if (Index == (int32)EZvAJob::School) for (const AZvARides::FRide& R : Rd->Rides) if (FVector::Dist2D(R.P, E.P) < 25 * M) { Call(TEXT("PWR_004"), 60, 5); break; }
	}
}

void AZvAMission::CallLift(const TCHAR* Line)
{
	const FVector Pad = AZvAWorld::LiftAt();
	++Lift;
	AtDoor = AZvAGameMode::Get(this)->Units->CiviliansSaved;
	Helo = AZvAGameMode::Get(this)->Rides->SendHelo(Pad, Pad + (Index == (int32)EZvAJob::Capitol ? FVector(430, 300, 90) : FVector(-420, 60, 150)) * M, 60);
	Say({Line});
}

int32 AZvAMission::TickLift(int32 Most, const TCHAR* Down, const TCHAR* Off)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvARides::FRide* H = Helo ? G->Rides->Find(Helo) : nullptr;
	const bool bDown = H && H->Fly == AZvARides::EFly::Landed;
	const int32 Waiting = U->CountType(EZvAUnit::Civilian), On = U->CiviliansSaved - AtDoor;
	int32 Close = 0;
	for (const AZvAUnits::FUnit& X : U->Units) Close += X.Type == EZvAUnit::Civilian && FVector::Dist2D(X.P, AZvAWorld::LiftAt()) < 45 * M;
	U->bOpen[1] = bDown && On < Most;
	if (bDown && Called < Lift) { Called = Lift; Say({Down}); }
	if (bDown && (On >= Most || (Close == 0 && H->T > 8))) H->bGo = true;
	if (H && H->Fly == AZvARides::EFly::Outbound && Told < Lift) { Told = Lift; Say({Off}); }
	if (Helo && !H && G->Rides->Lost > 0) Fail(TEXT("A rescue helicopter was destroyed"));
	if (!H || H->Fly != AZvARides::EFly::Outbound) Markers.Add({AZvAWorld::LiftAt() + FVector(0, 0, G->WorldGen->HeightAt(AZvAWorld::LiftAt().X, AZvAWorld::LiftAt().Y) + 150), bDown ? TEXT("BOARDING") : TEXT("LANDING ZONE"), bDown ? Green : Amber});
	return Waiting;
}

/** Washington: three groups from the buildings round the Capitol, with the worst of the dead coming up the west lawn. */
void AZvAMission::TickCapitol(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvAWorld* World = G->WorldGen;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	constexpr int32 MaxLost = 18;
	auto Walkers = [&](const TCHAR* Line, int32 N, double X, double Y) { Say({Line}); const FVector C = World->FindOpen(FVector(X, Y, 0) * M, 0, 6 * M); for (int32 i = 0; i < N; ++i) if (U->Spawn(EZvAUnit::Civilian, World->FindOpen(C, 0, 9 * M), 11, false, 1)) ++CivTotal; };
	const FEvent Events[] = {
		{4,   [&] { Wave(Z, 14, -170, -20, 18, 2); }},
		{12,  [&] { Walkers(TEXT("CAP_010"), 12, 158, -46); Wave(Z, 7, 146, -130, 12, 1); }},
		{30,  [&] { Wave(Z, 12, -120, 120, 16, 2); Wave(Rn, 5, 146, 110, 10, 1); }},
		{48,  [&] { Wave(Br, 1, -165, 10, 8, 2); Wave(Z, 10, 70, -165, 14, 1); }},
		{58,  [&] { CallLift(TEXT("CAP_020")); }},
		{70,  [&] { Walkers(TEXT("CAP_011"), 12, 156, 70); Wave(Z, 9, 200, 2, 12, 1); }},
		{84,  [&] { Wave(Z, 18, -170, 0, 24, 2); Wave(Rn, 5, 148, 130, 10, 1); }},
		{104, [&] { Wave(Br, 2, -160, -30, 10, 2); Wave(Z, 12, -70, 168, 14, 1); }},
		{118, [&] { CallLift(TEXT("CAP_021")); }},
		{128, [&] { Walkers(TEXT("CAP_012"), 14, 75, 134); Wave(Z, 10, -90, 160, 14, 1); Wave(Rn, 6, -100, -130, 12, 2); }},
		{146, [&] { Say({TEXT("CAP_013")}); Wave(Z, 34, -175, 0, 34, 2); Wave(Br, 2, -185, 0, 12, 2); }},
		{166, [&] { Wave(Z, 16, 146, -120, 14, 1); Wave(Rn, 8, 148, 128, 12, 1); }},
		{176, [&] { CallLift(TEXT("CAP_022")); }},
	};
	Run(Events);
	const int32 Left = TickLift(16, TEXT("CAP_023"), TEXT("CAP_024"));
	const AZvARides::FRide* H = Helo ? G->Rides->Find(Helo) : nullptr;
	if (bDone && !H && Left > 0 && Lift < 5) CallLift(TEXT("CAP_022")); // nobody is left on the plaza
	FSite& Dome = Sites[0];
	if (Dome.Hp < 60) Bark(TEXT("CAP_030"), 40);
	const int32 Dead = Casualties();
	Progress = FString::Printf(TEXT("FLOWN OUT %d/38   ON THE GROUND %d   LOST %d/%d   CAPITOL %.0f%%"), U->CiviliansSaved, Left, Dead, MaxLost, Dome.Hp);
	Markers.Add({Dome.P + FVector(0, 0, 26 * M), FString::Printf(TEXT("CAPITOL %.0f%%"), Dome.Hp), Dome.Hp < 50 ? Red : Green});
	Results = {{TEXT("People flown out"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("The Capitol"), FString::Printf(TEXT("%.0f%%"), Dome.Hp)}, {TEXT("Our people lost"), FString::FromInt(Dead)}};
	if (Dome.Hp <= 0) Fail(TEXT("The Capitol fell"));
	if (Dead >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && bDone && !H && (Left == 0 || Lift >= 5)) // five trips are all there are: whoever could not get to the pad is left behind
	{
		U->CiviliansLost += Left;
		if (Casualties() >= MaxLost) { Fail(TEXT("Too many people were left behind")); return; }
		Finish((float)U->CiviliansSaved / FMath::Max(CivTotal, 1), Dome.Hp);
		Go(EZvAPhase::Debrief);
		Say({U->CiviliansSaved >= CivTotal * .8f ? TEXT("CAP_090") : TEXT("CAP_091"), TEXT("CAP_092")});
	}
}

/** New York: a walk along 42nd Street, and four avenues that a fallen tower will close. */
void AZvAMission::TickMidtown(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvAWorld* World = G->WorldGen;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	constexpr int32 MaxLost = 15;
	static const TCHAR* const Names[] = {TEXT("FIFTH AVE NORTH"), TEXT("FIFTH AVE SOUTH"), TEXT("SIXTH AVE NORTH"), TEXT("SIXTH AVE SOUTH")};
	auto Walkers = [&](const TCHAR* Line, int32 N, double X, double Y) { Say({Line}); const FVector C = World->FindOpen(FVector(X, Y, 0) * M, 0, 6 * M); for (int32 i = 0; i < N; ++i) if (U->Spawn(EZvAUnit::Civilian, World->FindOpen(C, 0, 5 * M), 11, false, 1)) ++CivTotal; };
	// What comes down an avenue that has been shut is held up behind the rubble.
	auto Down = [&](int32 K, EZvAUnit T, int32 N) { static const double From[4][2] = {{97, -176}, {97, 168}, {-76, -176}, {-76, 168}}; Wave(T, World->Avenues[K].bShut ? FMath::CeilToInt32(N * .35f) : N, From[K][0], From[K][1], 14, 1); };
	const FEvent Events[] = {
		{6,   [&] { Walkers(TEXT("NYC_010"), 10, 176, -50); Down(2, Z, 12); }},
		{20,  [&] { Down(3, Z, 12); }},
		{36,  [&] { Down(0, Z, 12); Down(1, Rn, 4); }},
		{56,  [&] { Walkers(TEXT("NYC_011"), 12, 205, -50); Down(1, Z, 12); }},
		{72,  [&] { CallLift(TEXT("NYC_020")); Down(2, Br, 1); Down(3, Z, 12); }},
		{92,  [&] { Down(0, Z, 16); Wave(Z, 7, 180, 100, 12, 1); }},
		{112, [&] { Walkers(TEXT("NYC_012"), 14, 205, -50); Down(1, Z, 14); Down(2, Rn, 7); }},
		{130, [&] { CallLift(TEXT("NYC_021")); Down(0, Br, 2); Down(3, Z, 16); }},
		{152, [&] { Say({TEXT("NYC_013")}); Down(0, Z, 24); Down(1, Z, 20); Down(2, Z, 24); Down(3, Rn, 8); }},
		{176, [&] { Down(1, Br, 2); Down(2, Z, 16); Wave(Rn, 5, -190, -50, 12, 1); }},
		{194, [&] { CallLift(TEXT("NYC_022")); }},
	};
	Run(Events);
	for (int32 k = 0; k < World->Avenues.Num(); ++k)
	{
		AZvAWorld::FBlockade& V = World->Avenues[k];
		if (V.bShut) continue;
		for (int32 b : V.Towers)
		{
			const AZvAWorld::FBuilding& B = World->Buildings[b];
			if (B.Integrity() < .55f)
			{
				World->ShutAvenue(k);
				++Shut;
				G->Fx->Dust(V.At + FVector(0, 0, 200), 9, FLinearColor(.3f, .28f, .25f));
				Say({Shut == 1 ? TEXT("NYC_030") : TEXT("NYC_031")});
				UE_LOG(LogZvA, Display, TEXT("ZVA_AVENUE %d shut at %.0f s"), k, LiveTime);
				break;
			}
			Markers.Add({B.Centre + FVector(0, 0, 24 * M), FString::Printf(TEXT("%s: %.0f%%"), Names[k], FMath::Max(0.f, (B.Integrity() - .55f) / .45f) * 100), Amber});
		}
	}
	const int32 Left = TickLift(16, TEXT("NYC_023"), TEXT("NYC_024"));
	const AZvARides::FRide* H = Helo ? G->Rides->Find(Helo) : nullptr;
	if (bDone && !H && Left > 0 && Lift < 5) CallLift(TEXT("NYC_022"));
	const int32 Dead = Casualties();
	Progress = FString::Printf(TEXT("FLOWN OUT %d/36   ON THE GROUND %d   LOST %d/%d   AVENUES SHUT %d/4"), U->CiviliansSaved, Left, Dead, MaxLost, Shut);
	Results = {{TEXT("People flown out"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("Avenues shut"), FString::Printf(TEXT("%d of 4"), Shut)}, {TEXT("Our people lost"), FString::FromInt(Dead)}};
	if (Dead >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && bDone && !H && (Left == 0 || Lift >= 5)) // five trips are all there are: whoever could not get to the pad is left behind
	{
		U->CiviliansLost += Left;
		if (Casualties() >= MaxLost) { Fail(TEXT("Too many people were left behind")); return; }
		Finish((float)U->CiviliansSaved / FMath::Max(CivTotal, 1), 100);
		Go(EZvAPhase::Debrief);
		Say({U->CiviliansSaved >= CivTotal * .8f ? TEXT("NYC_090") : TEXT("NYC_091"), TEXT("NYC_092")});
	}
}

void AZvAMission::TickSchool(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvAWorld* World = G->WorldGen;
	AZvARides* Rd = G->Rides;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	constexpr int32 MaxLost = 18;
	const FEvent Events[] = {
		{3,   [&] { Wave(Z, 10, -150, 110, 14, 1); Wave(Z, 8, -190, -100, 14, 1); }},
		{45,  [&] { Call(TEXT("SCH_003"), 60, 20); Wave(Z, 12, 10, -140, 16, 1); }},
		{80,  [&] { Wave(Z, 14, 0, 125, 18, 1); Wave(Br, 1, 110, -120, 6, 1); }},
		{120, [&] { Wave(Z, 16, 215, 0, 14, 1); Wave(Br, 1, 205, 110, 8, 1); }},
		{160, [&] { Wave(Z, 16, 40, 0, 16, 1); Wave(Rn, 9, 225, -20, 12, 1); }},
		{200, [&] { Wave(Z, 20, 215, 110, 20, 1); Wave(Br, 2, 230, 20, 8, 1); }},
	};
	// They hear the engine. Some are waiting by the time the bus gets to a stop, and more come while it loads.
	auto Gather = [&](int32 k, bool bLoading)
	{
		static const double Ways[4][3] = {{40, 90, 155}, {30, 90, 150}, {-60, 20, 90}, {200, 270, 335}}; // degrees round each stop, from across the road
		for (int32 w = 0; w < 3; ++w)
		{
			const double A = FMath::DegreesToRadians(Ways[k][w]), D = bLoading ? 58 : 62, X = AZvAWorld::StopsAt[k][0] + FMath::Cos(A) * D, Y = AZvAWorld::StopsAt[k][1] + FMath::Sin(A) * D;
			if (bLoading) Wave(Rn, 3 + k / 2, X, Y, 9, 1); else Wave(Z, 7 + k * 2, X, Y, 12, 1);
		}
		if (!bLoading && k > 0) Wave(Br, k > 1 ? 2 : 1, AZvAWorld::StopsAt[k][0] - 30, AZvAWorld::StopsAt[k][1] + 50, 8, 1);
	};
	if (!bBoarding && Gathered == Calls && Calls < 4 && LiveTime > 8) { Gather(Calls, false); ++Gathered; }
	Run(Events);

	const AZvARides::FRide* Bus = Rd->Rides.FindByPredicate([](const AZvARides::FRide& R) { return R.Type == EZvARide::Bus; });
	if (Bus) { Tracked = Bus->P; Markers.Add({Bus->P + FVector(0, 0, 820), FString::Printf(TEXT("SCHOOL BUS %.0f%%"), 100 * Bus->Hp / FMath::Max(Bus->MaxHp, 1.f)), Bus->Hp < Bus->MaxHp * .4f ? Red : Blue}); }
	if (FVector::Dist2D(Tracked, World->GoalAt(1)) > (bBoarding ? 2 : 10) * M) { World->SetGoal(1, Tracked, 4.5 * M, false); G->Gunship->Follow(Tracked); }

	int32 Waiting[4] = {}, Left = 0;
	for (const AZvAUnits::FUnit& X : U->Units) if (X.Type == EZvAUnit::Civilian && X.Group >= 41 && X.Group < 45) { ++Waiting[X.Group - 41]; ++Left; }
	for (int32 k = Calls + 1; k < 4; ++k) Waiting[k] = 10; // still indoors
	for (int32 k = Calls; k < 4; ++k) if (Waiting[k]) Markers.Add({FVector(AZvAWorld::StopsAt[k][0], AZvAWorld::StopsAt[k][1], 0) * M + FVector(0, 0, 600), FString::Printf(TEXT("STOP %d: %d"), k + 1, Waiting[k]), k == Calls ? Green : FLinearColor(.95f, .97f, .95f)});
	static const TCHAR* const Here[] = {TEXT("SCH_010"), TEXT("SCH_011"), TEXT("SCH_012"), TEXT("SCH_013")};
	FString Doing(TEXT("LEAVING TOWN"));
	if (Calls < 4)
	{
		Doing = FString(bBoarding ? TEXT("LOADING AT STOP ") : TEXT("DRIVING TO STOP ")) + FString::FromInt(Calls + 1);
		if (!bBoarding && Bus && Rd->LeadAlong() > SchoolStops[Calls] * M - 10.5 * M)
		{
			bBoarding = true;
			CallAt = LiveTime;
			U->bOpen[1] = true;
			World->SetGoal(1, Tracked, 4.5 * M, false);
			for (AZvAUnits::FUnit& X : U->Units) if (X.Group == 41 + Calls) X.State = AZvAUnits::EState::Move;
			Say({Here[Calls]});
			Gather(Calls, true);
			UE_LOG(LogZvA, Display, TEXT("ZVA_SCHOOL stop %d at %.0f s, %d waiting"), Calls + 1, LiveTime, Waiting[Calls]);
		}
		else if (bBoarding && LiveTime > CallAt + 15 && (Waiting[Calls] == 0 || LiveTime > CallAt + 32))
		{
			bBoarding = false;
			OnBus = U->CiviliansSaved;
			UE_LOG(LogZvA, Display, TEXT("ZVA_SCHOOL left stop %d at %.0f s, %d aboard, %d left behind"), Calls + 1, LiveTime, OnBus, Waiting[Calls]);
			++Calls;
			if (Calls < 4) ComeOut(Calls);
			Rd->StopAt = Calls < 4 ? SchoolStops[Calls] * M : 1e12;
			Say({Calls < 4 ? TEXT("SCH_020") : TEXT("SCH_021")});
		}
	}
	const int32 Dead = Casualties();
	Progress = FString::Printf(TEXT("%s   ABOARD %d/%d   LOST %d/%d   SHOCKED %d"), *Doing, U->CiviliansSaved, CivTotal, Dead, MaxLost, G->Street->Shocked);
	Results = {{TEXT("People on the bus"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("Dead killed by power lines"), FString::FromInt(G->Street->Shocked)}, {TEXT("Our people killed by power lines"), FString::FromInt(G->Street->ShockedOurs)}, {TEXT("Our people lost"), FString::FromInt(Dead)}};
	const bool bThrough = !Bus && Calls >= 4 && Rd->Arrived > 0;
	if (!Bus && !bThrough) Fail(TEXT("The school bus was lost"));
	if (Dead >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && bThrough)
	{
		U->CiviliansLost += Left;
		UE_LOG(LogZvA, Display, TEXT("ZVA_SCHOOL done: shocked %d, ours %d, wires %d, props %d, fires %d"), G->Street->Shocked, G->Street->ShockedOurs, G->Street->Snapped, G->Street->PropsBroken, G->Street->Lit);
		Finish((float)U->CiviliansSaved / FMath::Max(CivTotal, 1), 100);
		Go(EZvAPhase::Debrief);
		Say({U->CiviliansSaved >= CivTotal * .8f ? TEXT("SCH_090") : TEXT("SCH_091"), TEXT("SCH_092")});
	}
}

void AZvAMission::TickMoscow(float Dt)
{
	AZvAGameMode* G = AZvAGameMode::Get(this);
	AZvAUnits* U = G->Units;
	AZvAWorld* World = G->WorldGen;
	AZvARides* Rd = G->Rides;
	AZvATerrain* Land = World->Terrain;
	const EZvAUnit Z = EZvAUnit::Zombie, Rn = EZvAUnit::Runner, Br = EZvAUnit::Brute;
	constexpr int32 MaxLost = 20;
	constexpr double NearBank = -24 * M;
	auto Walkers = [&](int32 N, double X, double Y) { const FVector C = World->FindOpen(FVector(X, Y, 0) * M, 0, 6 * M); for (int32 i = 0; i < N; ++i) if (U->Spawn(EZvAUnit::Civilian, World->FindOpen(C, 0, 5 * M), 11, false, 1)) ++CivTotal; };
	const FEvent Events[] = {
		// Out of the streets on the south side, and along the river itself from both ends, where nothing but the ice can stop them.
		{1,   [&] { Walkers(10, 30, 76); Wave(Z, 12, -60, 140, 14, 1); Wave(Z, 10, 100, 120, 12, 1); }},
		{10,  [&] { Wave(Z, 12, -205, 18, 10, 1); Wave(Rn, 6, -70, 84, 10, 1); }},
		{24,  [&] { Say({TEXT("MOS_010")}); Walkers(10, 46, 86); Wave(Z, 14, 24, 160, 16, 1); Wave(Z, 12, 215, 22, 10, 1); }},
		{40,  [&] { Wave(Z, 16, -140, 100, 16, 1); Wave(Br, 1, 64, 180, 6, 1); Wave(Rn, 9, 130, 20, 10, 1); }},
		{52,  [&] { Walkers(10, 12, 88); Wave(Z, 16, 135, 110, 16, 1); Wave(Z, 12, -200, 20, 12, 1); }},
		{70,  [&] { Say({TEXT("MOS_011")}); Walkers(10, 30, 86); Wave(Z, 16, -30, 190, 18, 1); Wave(Z, 14, 210, 20, 12, 1); }},
		{86,  [&] { Wave(Z, 20, 150, 105, 18, 1); Wave(Br, 2, -80, 150, 8, 1); }},
		{100, [&] { Wave(Z, 22, -100, 105, 18, 1); Wave(Rn, 11, 70, 88, 12, 1); Wave(Z, 16, 150, 22, 14, 1); }},
		{114, [&] { Say({TEXT("MOS_015")}); Wave(Z, 44, 10, 135, 34, 1); Wave(Br, 2, 0, 150, 10, 1); }},
		{128, [&] { Wave(Z, 24, -130, 20, 16, 1); Wave(Z, 24, 150, 20, 16, 1); }},
		{142, [&] { Wave(Rn, 14, -40, 88, 14, 1); Wave(Z, 26, 30, 130, 24, 1); }},
		{158, [&] { Say({TEXT("MOS_020")}); Wave(Z, 28, -80, 105, 22, 1); Wave(Br, 3, 50, 120, 10, 1); }},
		{172, [&] { Wave(Z, 26, 120, 105, 20, 1); Wave(Rn, 14, -110, 20, 14, 1); }},
	};
	Run(Events);

	int32 South = 0, Ours = 0, Over = 0;
	for (const AZvAUnits::FUnit& X : U->Units)
	{
		if (X.Type == EZvAUnit::Civilian) { ++Ours; South += X.P.Y > NearBank; }
		Over += X.IsZombie() && X.P.Y < NearBank;
	}
	if (LiveTime > 73 && !bAcross && South == 0) { bAcross = true; Say({TEXT("MOS_012")}); UE_LOG(LogZvA, Display, TEXT("ZVA_ICE everyone over at %.0f s"), LiveTime); }
	if (U->Sunk >= 8 && !bSankSome) { bSankSome = true; Say({TEXT("MOS_013")}); }
	if (Land->IceMended > 5 && !Mended) { Mended = 1; Say({TEXT("MOS_014")}); }
	if (U->SunkOurs > OursSunk) { OursSunk = U->SunkOurs; Bark(TEXT("MOS_030"), 25); }
	if (Over > 9) Bark(TEXT("MOS_031"), 35);

	FSite& Square = Sites[0];
	const int32 Dead = Casualties();
	if (!bTrucksOff && LiveTime > 208 && (Ours == 0 || LiveTime > 226))
	{
		bTrucksOff = true;
		SpanAt = LiveTime;
		Rd->StopAt = 1e12;
		Say({TEXT("MOS_021")});
	}
	const FString Doing = bTrucksOff ? FString(TEXT("TRUCKS ARE ROLLING")) : !bAcross ? FString(TEXT("LEAVE OUR PEOPLE A WAY OVER")) : FString::Printf(TEXT("BREAK THE ICE: %d s"), FMath::Max(0, FMath::CeilToInt32(208 - LiveTime)));
	Progress = FString::Printf(TEXT("%s   SAFE %d/%d   LOST %d/%d   UNDER THE ICE %d   SQUARE %.0f%%"), *Doing, U->CiviliansSaved, FMath::Max(CivTotal, 40), Dead, MaxLost, U->Sunk, Square.Hp);
	Markers.Add({Square.P + FVector(0, 0, World->HeightAt(Square.P.X, Square.P.Y) + 300), FString::Printf(TEXT("RED SQUARE %.0f%%"), Square.Hp), Square.Hp < 40 ? Red : Green});
	if (!bAcross)
	{
		// Where the people are on the ice, so that nobody shells it by mistake.
		FVector Sum = FVector::ZeroVector;
		for (const AZvAUnits::FUnit& X : U->Units) if (X.Type == EZvAUnit::Civilian && X.P.Y > NearBank) Sum += X.P;
		if (South) Markers.Add({Sum / South + FVector(0, 0, 350), TEXT("OUR PEOPLE"), Blue});
	}
	Results = {{TEXT("People on the trucks"), FString::Printf(TEXT("%d of %d"), U->CiviliansSaved, CivTotal)}, {TEXT("Dead under the ice"), FString::FromInt(U->Sunk)}, {TEXT("Our people lost in the river"), FString::FromInt(U->SunkOurs)}, {TEXT("Red Square"), FString::Printf(TEXT("%.0f%%"), Square.Hp)}};
	if (Square.Hp <= 0) Fail(TEXT("Red Square was overrun"));
	if (Rd->Lost >= 3) Fail(TEXT("The trucks were lost"));
	if (Dead >= MaxLost) Fail(TEXT("Too many people were lost"));
	if (FailReason.IsEmpty() && bTrucksOff && LiveTime > SpanAt + 9)
	{
		U->CiviliansLost += Ours;
		UE_LOG(LogZvA, Display, TEXT("ZVA_ICE opened %d, frozen over %d, dead under %d, ours under %d"), Land->IceOpened, Land->IceMended, U->Sunk, U->SunkOurs);
		Finish((float)U->CiviliansSaved / FMath::Max(CivTotal, 1), Square.Hp);
		Go(EZvAPhase::Debrief);
		Say({U->CiviliansSaved >= CivTotal * .8f ? TEXT("MOS_090") : TEXT("MOS_091"), TEXT("MOS_092")});
	}
}
