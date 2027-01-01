#include "ZvAVehicle.h"

namespace
{
const FLinearColor Drab(.17f, .19f, .115f), Dark(.045f, .05f, .05f), White(.62f, .62f, .58f), Red(.55f, .035f, .025f), Pane(.07f, .10f, .13f), Steel(.10f, .10f, .105f), Seat(.09f, .075f, .06f);
const FLinearColor One(1, 1, 1);

/** Puts a vehicle together. Sizes in cm. */
struct FBuild
{
	FZvAKit K;
	FBuild(const TCHAR* Name, float Mass, float Hp, const FLinearColor& Paint) { K.Name = Name; K.Mass = Mass; K.Hp = Hp; K.Paint = Paint; }

	FZvAPart& Add(EZvARole Role, const FVector& L, const FVector& S, const FLinearColor& C, bool bPaint, float Heat, float Hp, float Mass)
	{
		K.Parts.Add({Role, L, S, C, bPaint, FRotator::ZeroRotator, Heat, Hp, Mass});
		return K.Parts.Last();
	}
	FZvAPart& Frame(const FVector& L, const FVector& S, const FLinearColor& C = Dark, float Heat = .3f) { return Add(EZvARole::Frame, L, S, C, false, Heat, 1e9f, 500); }
	/** A sheet of bodywork. Shade is how light it is against the paint. */
	FZvAPart& Panel(const FVector& L, const FVector& S, float Shade = 1, float Heat = .3f, float Hp = 40) { return Add(EZvARole::Panel, L, S, One * Shade, true, Heat, Hp, FMath::Clamp((float)(S.X * S.Y * S.Z * 7e-4), 9.f, 420.f)); }
	FZvAPart& Trim(const FVector& L, const FVector& S, const FLinearColor& C, float Heat = .3f) { FZvAPart& P = Panel(L, S, 1, Heat, 30); P.C = C; P.bPaint = false; return P; }
	FZvAPart& Glass(const FVector& L, const FVector& S, double Pitch = 0, float Heat = .25f) { FZvAPart& P = Add(EZvARole::Glass, L, S, Pane, false, Heat, 6, 10); P.Q.Pitch = Pitch; return P; }
	void Engine(const FVector& L, const FVector& S) { Add(EZvARole::Engine, L, S, Steel, false, .95f, 110, 260); }
	void Fuel(const FVector& L, const FVector& S, const FLinearColor& C = Steel, float Hp = 90) { Add(EZvARole::Tank, L, S, C, false, .15f, Hp, 70); }
	FZvAPart& Gun(const FVector& L, const FVector& S, const FLinearColor& C, float Heat, float Hp = 90, float Mass = 60) { FZvAPart& P = Add(EZvARole::Gun, L, S, C, false, Heat, Hp, Mass); P.Swing = EZvASwing::Mount; return P; }
	/** The same thing on both sides. */
	template <typename F> void Both(F&& Do) { Do(-1); Do(1); }
	void Wheels(std::initializer_list<double> X, double Y, double R, double Wide = 34)
	{
		for (double x : X) Both([&](double s) { Add(EZvARole::Wheel, {x, s * Y, R}, {R * 2, Wide, R * 2}, Dark, false, .55f, 70, (float)(R * R * .036)); });
	}
	const FZvAKit& Done()
	{
		FBox B(ForceInit);
		for (const FZvAPart& P : K.Parts) if (P.Role < EZvARole::Gun) B += FBox(P.L - P.S / 2, P.L + P.S / 2);
		B.Min.Z = 8;
		K.HullC = B.GetCenter();
		K.HullH = B.GetExtent();
		return K;
	}
};

/** Cab of a lorry: X is its middle, Low and High its floor and roof. */
void Cab(FBuild& B, double X, double Long, double Wide, double Low, double High, float Heat = .6f)
{
	const double Mid = (Low + High) / 2, H = High - Low, W = Wide / 2;
	B.Frame({X, 0, Low + H * .3}, {Long * .8, Wide * .8, H * .5}, Seat, Heat);
	B.Both([&](double s) { B.Panel({X, s * W, Low + H * .28}, {Long, 9, H * .56}, .95f, Heat); B.Glass({X, s * W, Low + H * .74}, {Long * .8, 6, H * .34}, 0, Heat); });
	B.Panel({X, 0, High}, {Long, Wide, 10}, 1.05f, Heat);
	B.Panel({X + Long / 2, 0, Low + H * .28}, {9, Wide, H * .56}, .9f, Heat);
	B.Glass({X + Long / 2, 0, Low + H * .74}, {6, Wide * .88, H * .36}, 0, Heat);
	B.Panel({X - Long / 2, 0, Mid}, {9, Wide, H}, .8f, Heat);
}

/** Box body made of sheets with an open inside. */
void Shell(FBuild& B, double X, double Long, double Wide, double Low, double High, float Heat, int32 Bays)
{
	const double Mid = (Low + High) / 2, H = High - Low, Bay = Long / Bays;
	B.Frame({X, 0, Low}, {Long, Wide * .94, 14}, Steel * .7f, Heat);
	for (int32 n = 0; n < Bays; ++n)
	{
		const double x = X - Long / 2 + (n + .5) * Bay;
		B.Both([&](double s) { B.Panel({x, s * Wide / 2, Mid}, {Bay - 3, 9, H}, n & 1 ? .97f : 1.f, Heat); });
		B.Panel({x, 0, High}, {Bay - 3, Wide, 9}, 1.08f, Heat);
	}
	B.Both([&](double s) { B.Panel({X - Long / 2, s * Wide * .25, Mid}, {9, Wide * .49, H}, .92f, Heat); }); // back doors
	B.Panel({X + Long / 2, 0, Mid}, {9, Wide, H}, .9f, Heat);
}

void Saloon(FBuild& B, bool bPickup)
{
	B.Frame({0, 0, 42}, {420, 158, 22});
	B.Wheels({142, -138}, 84, 34, 24);
	B.Engine({156, 0, 76}, {88, 112, 46});
	B.Panel({156, 0, 104}, {132, 176, 9}, 1.05f, .5f); // bonnet
	B.Both([&](double s)
	{
		B.Panel({156, s * 92, 76}, {128, 9, 50}, .95f);
		B.Panel({22, s * 93, 76}, {bPickup ? 122. : 104., 9, 62}, 1.f);
		if (!bPickup) B.Panel({-78, s * 93, 76}, {88, 9, 62}, .98f);
		B.Panel({bPickup ? -128. : -172., s * 92, 80}, {bPickup ? 176. : 92., 9, 52}, .94f);
		B.Glass({bPickup ? 14. : -24., s * 82, 132}, {bPickup ? 96. : 172., 6, 44});
	});
	const double Mid = bPickup ? 12 : -26, Long = bPickup ? 112 : 186;
	B.Frame({Mid, 0, 78}, {Long * .8, 136, 44}, Seat);
	B.Panel({Mid, 0, 157}, {Long, 162, 9}, 1.08f);
	B.Glass({Mid + Long / 2 + 14, 0, 131}, {7, 156, 58}, 32);
	B.Glass({Mid - Long / 2 - (bPickup ? 0 : 10), 0, 131}, {7, 150, 50}, bPickup ? 0 : -24);
	if (bPickup) { B.Panel({-132, 0, 62}, {172, 168, 9}, .7f); B.Panel({-218, 0, 80}, {9, 178, 52}, .95f); }
	else B.Panel({-178, 0, 106}, {86, 174, 9}, 1.04f); // boot
	B.Fuel({-146, 0, 52}, {62, 104, 26});
	B.Trim({224, 0, 58}, {16, 186, 34}, Steel);
	B.Trim({-226, 0, 58}, {16, 186, 34}, Steel);
}

const FZvAKit& Make(EZvARide R)
{
	static TArray<TUniquePtr<FBuild>> Keep;
	auto New = [&](const TCHAR* Name, float Mass, float Hp, const FLinearColor& Paint) -> FBuild& { return *Keep.Add_GetRef(MakeUnique<FBuild>(Name, Mass, Hp, Paint)); };
	switch (R)
	{
	case EZvARide::GunTruck:
	{
		FBuild& B = New(TEXT("GUN TRUCK"), 7500, 170, FLinearColor(.36f, .30f, .19f));
		B.Frame({0, 0, 92}, {660, 190, 36});
		B.Wheels({230, -30, -210}, 112, 52);
		B.Engine({305, 0, 140}, {110, 130, 70});
		B.Panel({305, 0, 182}, {136, 200, 10}, .95f, .85f);
		B.Both([&](double s) { B.Panel({305, s * 100, 145}, {136, 10, 66}, .9f, .6f); });
		Cab(B, 150, 190, 215, 112, 268);
		B.Frame({-160, 0, 118}, {330, 215, 12}, Steel);
		B.Both([&](double s) { for (int32 n = 0; n < 2; ++n) B.Panel({-80 - n * 160., s * 112, 178}, {156, 12, 112}, n ? .82f : .86f, .3f, 60); });
		B.Panel({-324, 0, 178}, {12, 222, 112}, .8f, .3f, 60);
		B.Trim({380, 0, 95}, {50, 270, 110}, Dark).Q.Pitch = -18; // ram
		B.Fuel({40, 96, 88}, {90, 40, 44});
		B.K.Mount = {-90, 0, 290};
		B.Gun({-90, 0, 275}, {120, 120, 60}, Drab, .4f, 120, 120);
		B.Gun({40, 0, 290}, {200, 16, 16}, Dark, .75f, 60, 38);
		B.Gun({-120, 0, 330}, {45, 50, 60}, Drab, .95f, 25, 80); // gunner
		return B.Done();
	}
	case EZvARide::Bus:
	case EZvARide::Decker:
	{
		const bool bTall = R == EZvARide::Decker;
		const double Up = bTall ? 185 : 0; // a second deck under the roof
		FBuild& B = bTall ? New(TEXT("BUS"), 11500, 140, FLinearColor(.48f, .028f, .022f)) : New(TEXT("BUS"), 9500, 120, FLinearColor(.62f, .38f, .05f));
		B.Frame({0, 0, 84}, {850, 200, 34});
		B.Wheels({270, -230}, 108, 52);
		B.Engine({448, 0, 128}, {84, 130, 70});
		B.Panel({450, 0, 180}, {110, 220, 10}, .95f, .9f);
		B.Both([&](double s) { B.Panel({450, s * 108, 130}, {110, 10, 92}, .9f, .8f); });
		B.Trim({510, 0, 108}, {14, 230, 60}, Steel, .7f);
		B.Frame({-10, 0, 138}, {760, 150, 60}, Seat, .8f); // people inside
		B.Both([&](double s) { for (int32 n = 0; n < 5; ++n) { const double x = 316 - n * 164.; B.Panel({x, s * 119, 138}, {161, 10, 92}, n & 1 ? .96f : 1.f, .45f); B.Glass({x, s * 117, 218}, {146, 6, 64}, 0, .75f); } });
		for (int32 n = 0; n < 5; ++n) { FZvAPart& P = B.Panel({316 - n * 164., 0, 294 + Up}, {161, 238, 12}, 1, .25f); P.C = White; P.bPaint = false; }
		B.Both([&](double s) { B.Panel({-12, s * 117, 268}, {822, 9, 40}, .97f, .4f, 90); });
		if (bTall)
		{
			B.Frame({-10, 0, 300}, {790, 210, 10}, Seat, .5f);
			B.Frame({-10, 0, 345}, {760, 150, 60}, Seat, .8f);
			B.Both([&](double s) { for (int32 n = 0; n < 5; ++n) { const double x = 316 - n * 164.; B.Panel({x, s * 119, 322}, {161, 10, 68}, n & 1 ? .96f : 1.f, .45f); B.Glass({x, s * 117, 402}, {146, 6, 80}, 0, .75f); } B.Panel({-12, s * 117, 460}, {822, 9, 34}, .97f, .4f, 90); });
			B.Panel({400, 0, 322}, {8, 236, 68}, 1, .4f);
			B.Glass({400, 0, 402}, {7, 220, 84}, 0, .6f);
			B.Panel({-422, 0, 375}, {10, 236, 180}, .94f, .4f);
		}
		B.Glass({400, 0, 225}, {7, 220, 84}, 0, .6f);
		B.Panel({-422, 0, 185}, {10, 236, 200}, .94f, .4f);
		B.Fuel({-90, 92, 78}, {120, 40, 44});
		return B.Done();
	}
	case EZvARide::Fuel:
	{
		FBuild& B = New(TEXT("FUEL"), 12000, 120, Drab);
		const FLinearColor Shine(.40f, .41f, .40f);
		B.Frame({0, 0, 92}, {720, 180, 36});
		B.Wheels({270, -120, -260}, 108, 52);
		B.Engine({330, 0, 128}, {90, 130, 60});
		Cab(B, 290, 190, 225, 100, 282);
		B.Both([&](double s) { B.Trim({-110, s * 98, 116}, {600, 14, 24}, Dark); });
		// Three cells: any one of them is enough.
		for (int32 n = 0; n < 3; ++n) { const double x = 84 - n * 194.; B.Fuel({x, 0, 200}, {190, 212, 122}, Shine * (n & 1 ? .95f : 1.f), 110); B.Trim({x, 0, 266}, {186, 140, 14}, Shine * 1.08f, .12f); }
		B.Trim({-110, 0, 200}, {60, 219, 124}, Red, .12f);
		B.Trim({-380, 0, 104}, {16, 220, 50}, Steel);
		return B.Done();
	}
	case EZvARide::Ambulance:
	{
		FBuild& B = New(TEXT("AMBULANCE"), 5200, 120, White);
		B.Frame({10, 0, 78}, {640, 180, 32});
		B.Wheels({220, -190}, 106, 50);
		B.Engine({300, 0, 122}, {80, 120, 60});
		Cab(B, 240, 200, 215, 88, 236, .7f);
		Shell(B, -90, 460, 235, 94, 320, .45f, 3);
		B.Frame({-90, 0, 130}, {300, 90, 50}, Seat, .85f); // stretcher
		B.Both([&](double s) { B.Trim({-90, s * 121, 190}, {456, 5, 30}, Red, .45f); });
		B.Trim({-90, 0, 327}, {130, 40, 6}, Red); B.Trim({-90, 0, 327}, {40, 130, 6}, Red);
		B.Trim({200, 0, 250}, {40, 150, 22}, Red, .6f).Swing = EZvASwing::Beacon;
		B.Fuel({40, 92, 76}, {80, 36, 40});
		B.Trim({348, 0, 90}, {16, 220, 44}, Steel);
		return B.Done();
	}
	case EZvARide::Helo:
	{
		FBuild& B = New(TEXT("DUSTOFF"), 6500, 150, Drab);
		B.Frame({60, 0, 72}, {600, 200, 30}, Dark);
		B.Frame({40, 0, 120}, {480, 150, 70}, Seat, .7f);
		B.Both([&](double s)
		{
			B.Panel({250, s * 113, 150}, {180, 10, 170}, 1, .5f); B.Panel({-125, s * 113, 150}, {190, 10, 170}, .97f, .5f);
			B.Trim({60, s * 117., 150}, {170, 8, 140}, Dark, .9f);
			B.Trim({60, s * 122., 215}, {60, 6, 20}, Red); B.Trim({60, s * 122., 215}, {20, 6, 60}, Red);
			B.Add(EZvARole::Wheel, {190, s * 130., 35}, {70, 34, 70}, Dark, false, .3f, 70, 50);
			B.Gun({70, s * 140., 130}, {24, 110, 14}, Dark, .5f, 60, 30).Swing = EZvASwing::None;
		});
		B.Panel({60, 0, 240}, {560, 226, 12}, .95f, .5f);
		B.Panel({385, 0, 110}, {170, 200, 96}, 1, .4f, 70);
		B.Glass({440, 0, 178}, {90, 180, 80}, -24, .3f);
		B.Engine({20, 0, 275}, {380, 150, 84});
		B.Trim({-140, 0, 285}, {120, 190, 60}, Dark, 1.f); // exhausts
		B.Add(EZvARole::Tail, {-490, 0, 195}, {620, 70, 75}, One, true, .35f, 130, 420).Q.Pitch = -4;
		B.Add(EZvARole::Tail, {-790, 0, 290}, {110, 24, 250}, One, true, .25f, 90, 90).Q.Pitch = 18;
		B.Add(EZvARole::Tail, {-760, 0, 215}, {90, 330, 14}, One, true, .25f, 60, 60);
		B.Fuel({-190, 0, 100}, {90, 170, 60});
		B.K.Rotor = {20, 0, 370};
		B.K.TailRotor = {-835, 30, 385};
		B.Add(EZvARole::Rotor, {20, 0, 345}, {40, 40, 60}, Dark, false, .8f, 120, 90);
		for (int32 b = 0; b < 4; ++b) { const FRotator Q(1.5, b * 90, 0); FZvAPart& P = B.Add(EZvARole::Rotor, B.K.Rotor + Q.RotateVector(FVector(410, 0, 0)), {800, 46, 7}, Dark, false, .25f, 80, 95); P.Q = Q; P.Swing = EZvASwing::Rotor; }
		for (int32 b = 0; b < 2; ++b) { FZvAPart& P = B.Add(EZvARole::Tail, B.K.TailRotor, {300, 8, 20}, Dark, false, .25f, 50, 25); P.Q = FRotator(b * 90, 0, 0); P.Swing = EZvASwing::TailRotor; }
		return B.Done();
	}
	case EZvARide::Car:
	{
		FBuild& B = New(TEXT("CAR"), 1300, 45, FLinearColor(.30f, .085f, .06f));
		Saloon(B, false);
		return B.Done();
	}
	case EZvARide::Pickup:
	{
		FBuild& B = New(TEXT("PICKUP"), 1900, 55, FLinearColor(.21f, .13f, .075f));
		Saloon(B, true);
		return B.Done();
	}
	case EZvARide::BoxTruck:
	{
		FBuild& B = New(TEXT("TRUCK"), 5500, 110, FLinearColor(.36f, .14f, .07f));
		B.Frame({-20, 0, 78}, {760, 170, 34});
		B.Wheels({270, -130, -250}, 104, 48);
		B.Engine({318, 0, 120}, {90, 130, 60});
		Cab(B, 280, 190, 230, 92, 268);
		Shell(B, -115, 530, 246, 100, 336, .3f, 3);
		B.Fuel({110, 92, 72}, {90, 38, 40});
		B.Trim({384, 0, 84}, {16, 236, 44}, Steel);
		return B.Done();
	}
	case EZvARide::ArmyTruck:
	{
		FBuild& B = New(TEXT("ARMY TRUCK"), 8500, 130, Drab);
		B.Frame({-10, 0, 96}, {740, 180, 38});
		B.Wheels({260, -110, -240}, 112, 56, 40);
		B.Engine({325, 0, 146}, {110, 130, 66});
		B.Panel({330, 0, 186}, {130, 180, 10}, 1, .7f);
		B.Both([&](double s) { B.Panel({330, s * 92, 150}, {130, 10, 66}, .92f, .5f); });
		Cab(B, 180, 160, 220, 116, 272);
		B.Frame({-150, 0, 124}, {460, 226, 12}, Steel);
		B.Both([&](double s) { for (int32 n = 0; n < 3; ++n) { const double x = 4 - n * 154.; B.Panel({x, s * 116, 162}, {151, 10, 68}, .95f); B.Panel({x, s * 112, 246}, {151, 7, 98}, 1.25f, .3f, 12).Mass = 8; } }); // boards, and canvas above
		for (int32 n = 0; n < 3; ++n) B.Panel({4 - n * 154., 0, 298}, {151, 226, 7}, 1.3f, .3f, 12).Mass = 9;
		B.Panel({-382, 0, 162}, {10, 226, 68}, .9f);
		B.Fuel({70, 98, 88}, {100, 42, 48});
		B.Trim({400, 0, 104}, {18, 230, 44}, Dark);
		return B.Done();
	}
	case EZvARide::Humvee:
	{
		FBuild& B = New(TEXT("HUMVEE"), 3600, 120, FLinearColor(.36f, .30f, .19f));
		B.Frame({0, 0, 68}, {460, 170, 34});
		B.Wheels({160, -160}, 98, 46, 32);
		B.Engine({168, 0, 112}, {100, 130, 50});
		B.Panel({166, 0, 143}, {144, 200, 10}, 1, .6f, 70).Q.Pitch = -4;
		B.Both([&](double s)
		{
			B.Panel({166, s * 103, 114}, {140, 10, 48}, .94f, .4f, 70);
			for (int32 n = 0; n < 2; ++n) { const double x = 36 - n * 100.; B.Panel({x, s * 104, 110}, {97, 11, 60}, n ? .95f : 1.f, .3f, 80); B.Glass({x, s * 98, 162}, {78, 7, 38}); }
			B.Panel({-176, s * 103, 120}, {104, 10, 60}, .92f, .3f, 70);
		});
		B.Frame({-20, 0, 112}, {200, 160, 44}, Seat);
		B.Panel({-20, 0, 188}, {216, 204, 11}, 1.05f, .3f, 80);
		B.Glass({94, 0, 166}, {8, 186, 42}, 12);
		B.Panel({-184, 0, 154}, {110, 200, 10}, .97f, .3f, 70).Q.Pitch = 14;
		B.Panel({-232, 0, 118}, {10, 200, 60}, .9f, .3f, 70);
		B.K.Mount = {-20, 0, 214};
		B.Gun({-20, 0, 204}, {84, 84, 22}, Steel, .3f, 90, 70);
		B.Gun({46, 0, 226}, {140, 13, 13}, Dark, .5f, 60, 38);
		B.Gun({10, 0, 226}, {10, 90, 44}, Drab * 1.3f, .3f, 90, 60); // shield
		B.Fuel({-120, 0, 72}, {80, 120, 34});
		B.Trim({246, 0, 84}, {18, 210, 38}, Dark);
		return B.Done();
	}
	case EZvARide::Semi:
	{
		FBuild& B = New(TEXT("SEMI TRUCK"), 17000, 190, FLinearColor(.35f, .06f, .04f));
		B.Frame({-60, 0, 98}, {1500, 110, 26});
		B.Wheels({640, 330, 220, -560, -670}, 108, 50, 44);
		B.Engine({640, 0, 158}, {150, 120, 84});
		B.Panel({640, 0, 206}, {170, 176, 12}, 1.05f, .7f);
		B.Both([&](double s) { B.Panel({640, s * 88, 160}, {170, 10, 84}, .95f, .5f); B.Add(EZvARole::Frame, {415, s * 104, 250}, {20, 20, 250}, FLinearColor(.5f, .5f, .5f), false, .6f, 1e9f, 30); });
		B.Trim({732, 0, 158}, {12, 170, 90}, FLinearColor(.5f, .5f, .5f), .7f);
		Cab(B, 485, 150, 225, 112, 296);
		B.Both([&](double s) { B.Fuel({400, s * 96, 82}, {140, 46, 50}, FLinearColor(.45f, .45f, .45f)); });
		// The trailer keeps its own colour.
		const int32 From = B.K.Parts.Num();
		Shell(B, -250, 1120, 250, 128, 398, .22f, 6);
		for (int32 n = From; n < B.K.Parts.Num(); ++n) if (B.K.Parts[n].bPaint) { B.K.Parts[n].bPaint = false; B.K.Parts[n].C = FLinearColor(.50f, .50f, .47f) * B.K.Parts[n].C; }
		B.Trim({760, 0, 84}, {20, 230, 44}, Steel);
		return B.Done();
	}
	case EZvARide::Airliner:
	{
		// Narrow-bodied jet, a little short. The hull that things bump into is only the body: wings are out of reach.
		FBuild& B = New(TEXT("AIRLINER"), 36000, 420, FLinearColor(.62f, .63f, .64f));
		const FLinearColor Stripe(.07f, .16f, .34f);
		B.Frame({0, 0, 245}, {2500, 230, 50}, Steel * 1.6f, .2f);
		for (int32 n = 0; n < 9; ++n)
		{
			const double X = 1040 - n * 260;
			B.Panel({X, 0, 452}, {256, 250, 22}, 1.05f, .2f, 60);
			B.Panel({X, 0, 212}, {256, 230, 20}, .78f, .2f, 60);
			B.Both([&](double s) { B.Panel({X, s * 176, 330}, {256, 20, 180}, 1, .2f, 60); B.Trim({X, s * 188, 372}, {210, 5, 26}, FLinearColor(.05f, .07f, .09f), .2f); B.Trim({X, s * 188, 296}, {256, 5, 30}, Stripe, .2f); B.Panel({X, s * 152, 436}, {256, 90, 18}, 1.03f, .2f, 60).Q.Roll = s * 38; B.Panel({X, s * 148, 228}, {256, 90, 18}, .85f, .2f, 60).Q.Roll = -s * 38; });
		}
		B.Panel({1235, 0, 316}, {150, 290, 200}, 1, .2f, 90);
		B.Panel({1350, 0, 296}, {110, 190, 130}, .96f, .2f, 70);
		B.Glass({1262, 0, 404}, {110, 220, 50}, -28);
		B.Panel({-1290, 0, 366}, {330, 190, 150}, 1, .2f, 90).Q.Pitch = -7;
		B.Panel({-1500, 0, 396}, {170, 100, 90}, .95f, .2f, 60);
		B.Panel({-1370, 0, 640}, {270, 22, 400}, 1, .2f, 90).Q.Pitch = 0;
		B.Trim({-1400, 0, 800}, {250, 26, 150}, Stripe, .2f);
		B.Both([&](double s)
		{
			B.Panel({-1400, s * 250, 430}, {190, 420, 18}, .95f, .2f, 70).Q.Yaw = s * 22;
			B.Panel({60, s * 470, 262}, {420, 660, 34}, .9f, .2f, 160).Q.Yaw = s * 20;
			B.Panel({-165, s * 1040, 284}, {270, 680, 26}, .92f, .2f, 110).Q.Yaw = s * 20;
			B.Panel({-285, s * 1360, 330}, {130, 16, 110}, .9f, .2f, 30);
			B.Add(EZvARole::Engine, {190, s * 480, 176}, {330, 150, 150}, FLinearColor(.42f, .43f, .45f), false, .3f, 130, 1900);
			B.Trim({362, s * 480, 176}, {14, 124, 124}, Dark, .3f);
			B.Fuel({40, s * 300, 256}, {300, 240, 40}, Steel, 170);
			B.Add(EZvARole::Wheel, {-60, s * 230, 48}, {96, 70, 96}, Dark, false, .3f, 110, 220);
			B.Frame({-60, s * 230, 150}, {26, 26, 140}, Steel);
		});
		B.Add(EZvARole::Wheel, {1060, 0, 38}, {76, 60, 76}, Dark, false, .3f, 90, 120);
		B.Frame({1060, 0, 135}, {22, 22, 140}, Steel);
		B.Done();
		B.K.HullC = {-60, 0, 250};
		B.K.HullH = {1420, 190, 235};
		return B.K;
	}
	case EZvARide::Carrier:
	{
		// Armoured carrier: a boat-nosed box on eight wheels, with a gun on the roof and a ramp at the back.
		FBuild& B = New(TEXT("APC"), 14500, 330, FLinearColor(.20f, .22f, .13f));
		B.K.Teeth = .45f;
		B.Frame({-10, 0, 104}, {620, 190, 70}, FLinearColor(.16f, .17f, .105f));
		B.Wheels({235, 95, -75, -215}, 122, 54, 38);
		B.Panel({300, 0, 132}, {150, 250, 18}, 1, .35f, 260).Q.Pitch = -24;
		B.Panel({352, 0, 92}, {16, 240, 62}, .88f, .35f, 260).Q.Pitch = 28;
		B.Both([&](double s)
		{
			for (int32 n = 0; n < 4; ++n) B.Panel({190 - n * 148., s * 128, 158}, {146, 12, 66}, n & 1 ? .93f : .98f, .3f, 220).Q.Roll = s * 14;
			B.Trim({40, s * 142, 128}, {360, 10, 16}, FLinearColor(.24f, .20f, .13f)); // stowed tools
			B.Glass({268, s * 62, 168}, {16, 58, 20}, -20);
		});
		B.Panel({-34, 0, 194}, {590, 226, 14}, 1.07f, .35f, 240);
		B.Panel({-334, 0, 140}, {14, 220, 110}, .85f, .35f, 220); // ramp
		B.Frame({-150, 0, 150}, {280, 150, 30}, Seat, .55f);
		B.Engine({215, 60, 142}, {110, 90, 50});
		B.Fuel({-20, -60, 96}, {110, 80, 50}, Steel, 320);
		B.K.Mount = {40, 0, 210};
		B.Gun({40, 0, 214}, {110, 110, 30}, FLinearColor(.19f, .21f, .125f), .35f, 200, 160);
		B.Gun({58, 0, 246}, {70, 62, 36}, FLinearColor(.21f, .23f, .135f), .35f, 200, 120);
		B.Gun({150, 0, 248}, {150, 12, 12}, Dark, .55f, 110, 50);
		return B.Done();
	}
	case EZvARide::Tank:
	default:
	{
		// Heavy plate: small shells only strip what hangs on the outside.
		FBuild& B = New(TEXT("TANK"), 42000, 620, FLinearColor(.20f, .21f, .13f));
		B.K.Teeth = .22f;
		B.Frame({0, 0, 98}, {690, 210, 92}, FLinearColor(.17f, .18f, .11f));
		B.Panel({300, 0, 146}, {170, 330, 26}, 1, .3f, 520).Q.Pitch = -14;
		B.Panel({-30, 0, 158}, {500, 330, 22}, 1.05f, .3f, 480);
		B.Both([&](double s)
		{
			for (int32 n = 0; n < 6; ++n) B.Add(EZvARole::Wheel, {265 - n * 106., s * 140, 42}, {84, 58, 84}, Steel, false, .4f, 260, 190);
			B.Trim({0, s * 140, 92}, {700, 64, 14}, Dark, .4f).Hp = 240;  // track, top run
			B.Trim({0, s * 140, 8}, {600, 64, 14}, Dark, .4f).Hp = 240;
			for (int32 n = 0; n < 4; ++n) B.Panel({240 - n * 162., s * 176, 104}, {158, 9, 66}, n & 1 ? .9f : .95f, .25f, 60); // skirts
			B.Trim({-250, s * 128, 178}, {120, 50, 26}, FLinearColor(.24f, .20f, .13f)); // stowage
		});
		B.Engine({-270, 0, 140}, {160, 180, 50});
		B.Fuel({-180, 0, 110}, {90, 200, 50}, Steel, 560);
		B.K.Mount = {20, 0, 205};
		B.Gun({10, 0, 208}, {310, 250, 78}, FLinearColor(.21f, .22f, .135f), .35f, 560, 420);
		B.Gun({360, 0, 212}, {420, 24, 24}, Steel, .3f, 380, 300);
		B.Gun({-40, 60, 258}, {70, 70, 24}, Dark, .3f, 120, 50);
		return B.Done();
	}
	}
}
}

const FZvAKit& ZvAKit(EZvARide R)
{
	static const FZvAKit* All[(int32)EZvARide::Count] = {};
	const FZvAKit*& K = All[(int32)R];
	if (!K) K = &Make(R);
	return *K;
}
