#include "ZvAHUD.h"
#include "ZvAOptions.h"
#include "ZvACombat.h"
#include "ZvAFlight.h"
#include "ZvAFx.h"
#include "ZvAGameMode.h"
#include "ZvAGunship.h"
#include "ZvAMission.h"
#include "ZvARides.h"
#include "ZvAUnits.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"

static const FLinearColor Amber(1.f, .72f, .2f), Red(1.f, .25f, .18f), Green(.35f, 1.f, .5f), Blue(.3f, .7f, 1.f), White(.95f, .97f, .95f), Shade(0, 0, 0, .5f);

FVector2D AZvAHUD::Measure(const FString& S, float Size, const TCHAR* Face) const
{
	if (!FSlateApplication::IsInitialized()) return FVector2D(S.Len() * Size * .8f, Size * 1.5f);
	return FVector2D(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, FCoreStyle::GetDefaultFontStyle(Face, FMath::Max(6, FMath::RoundToInt32(Size * K)))));
}

float AZvAHUD::Text(const FString& S, float X, float Y, float Size, const FLinearColor& C, float Align, const TCHAR* Face)
{
	const FVector2D M2 = Measure(S, Size, Face);
	FCanvasTextItem I(FVector2D(FMath::RoundToFloat(X - M2.X * Align), FMath::RoundToFloat(Y)), FText::FromString(S), FCoreStyle::GetDefaultFontStyle(Face, FMath::Max(6, FMath::RoundToInt32(Size * K))), C);
	I.Font = GEngine->GetMediumFont(); // the item refuses to draw without one, even with a Slate font set
	I.EnableShadow(FLinearColor(0, 0, 0, .75f), FVector2D(1, 1));
	Canvas->DrawItem(I);
	return M2.X;
}

void AZvAHUD::Ln(float X0, float Y0, float X1, float Y1, const FLinearColor& C, float T)
{
	FCanvasLineItem I(FVector2D(X0, Y0), FVector2D(X1, Y1));
	I.SetColor(C);
	I.LineThickness = FMath::Max(1.f, T * K);
	Canvas->DrawItem(I);
}

/** The round view of a telescope: everything outside the circle is black. */
void AZvAHUD::Eyepiece()
{
	const FVector2D C(W / 2, H / 2);
	auto Ring = [&](float R0, float R1, const FLinearColor& Col)
	{
		constexpr int32 N = 72;
		TArray<FCanvasUVTri> Tris;
		for (int32 i = 0; i < N; ++i)
		{
			const double A = i * 2 * UE_DOUBLE_PI / N, B = (i + 1) * 2 * UE_DOUBLE_PI / N;
			const FVector2D Da(FMath::Cos(A), FMath::Sin(A)), Db(FMath::Cos(B), FMath::Sin(B));
			const FVector2D P[4] = {C + Da * R0, C + Db * R0, C + Db * R1, C + Da * R1};
			for (int32 k = 0; k < 2; ++k)
			{
				FCanvasUVTri T;
				T.V0_Pos = P[0]; T.V1_Pos = P[1 + k]; T.V2_Pos = P[2 + k];
				T.V0_Color = T.V1_Color = T.V2_Color = Col;
				Tris.Add(T);
			}
		}
		FCanvasTriangleItem I(Tris, GWhiteTexture);
		I.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(I);
	};
	// Darker in steps towards the rim
	for (int32 i = 0; i < 6; ++i) Ring(H * (.455f + i * .008f), H * .505f, FLinearColor(0, .004f, 0, .22f));
	Ring(H * .503f, H * 1.3f, FLinearColor(0, .003f, 0, 1));
}

void AZvAHUD::Fill(float X, float Y, float SX, float SY, const FLinearColor& C)
{
	FCanvasTileItem I(FVector2D(X, Y), FVector2D(SX, SY), C);
	I.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(I);
}

void AZvAHUD::Box(float X, float Y, float SX, float SY, const FLinearColor& C, float T)
{
	Ln(X, Y, X + SX, Y, C, T); Ln(X + SX, Y, X + SX, Y + SY, C, T); Ln(X + SX, Y + SY, X, Y + SY, C, T); Ln(X, Y + SY, X, Y, C, T);
}

bool AZvAHUD::Spot(const FVector& P, FVector2D& Out) const
{
	const FVector S = Canvas->Project(P);
	Out = FVector2D(S.X, S.Y);
	return S.Z > 0 && S.X > 0 && S.Y > 0 && S.X < W && S.Y < H;
}

TArray<FString> AZvAHUD::Wrap(const FString& S, float Size, float Max, const TCHAR* Face) const
{
	TArray<FString> Words, Out;
	S.ParseIntoArray(Words, TEXT(" "));
	FString L;
	for (const FString& Wd : Words)
	{
		const FString T = L.IsEmpty() ? Wd : L + TEXT(" ") + Wd;
		if (!L.IsEmpty() && Measure(T, Size, Face).X > Max) { Out.Add(L); L = Wd; } else L = T;
	}
	if (!L.IsEmpty()) Out.Add(L);
	return Out;
}

void AZvAHUD::Reticle(AZvAGameMode* G)
{
	const AZvAGunship* S = G->Gunship;
	const float X = W / 2, Y = H / 2;
	auto Cross = [&](float In, float Out) { Ln(X - Out, Y, X - In, Y, Ink); Ln(X + In, Y, X + Out, Y, Ink); Ln(X, Y - Out, X, Y - In, Ink); Ln(X, Y + In, X, Y + Out, Ink); };
	auto Corners = [&](float R, float L)
	{
		for (int32 a = -1; a <= 1; a += 2) for (int32 b = -1; b <= 1; b += 2)
		{
			Ln(X + a * R, Y + b * R * .75f, X + a * (R - L), Y + b * R * .75f, Ink);
			Ln(X + a * R, Y + b * R * .75f, X + a * R, Y + b * (R * .75f - L), Ink);
		}
	};
	const FZvAWeaponSpec& Now = ZvASpec(S->Weapon);
	if (S->Weapon == EZvAWeapon::Flare)
	{
		// A lamp with rays
		Cross(20 * K, 50 * K);
		for (int32 i = 0; i < 12; ++i) { const float A = i * UE_PI / 6; Ln(X + FMath::Cos(A) * 70 * K, Y + FMath::Sin(A) * 70 * K, X + FMath::Cos(A) * 92 * K, Y + FMath::Sin(A) * 92 * K, Ink); }
		Text(FString::Printf(TEXT("%d BURNING"), G->Fx->LitFlares()), X + 110 * K, Y - 9 * K, 12, Ink);
	}
	else if (Now.Punch == EZvAPunch::Small)
	{
		Cross(16 * K, 74 * K);
		for (int32 i = 0; i < 24; ++i)
		{
			const float A = i * UE_PI / 12, B = A + UE_PI / 20;
			Ln(X + FMath::Cos(A) * 40 * K, Y + FMath::Sin(A) * 40 * K, X + FMath::Cos(B) * 40 * K, Y + FMath::Sin(B) * 40 * K, Ink);
		}
	}
	else if (Now.Guide != EZvAGuide::None)
	{
		// Laser weapons get a diamond on the spot; marked-spot bombs a circle.
		Cross(34 * K, 120 * K);
		Corners(150 * K, 40 * K);
		const float R = 26 * K;
		if (Now.Guide == EZvAGuide::Laser) { Ln(X, Y - R, X + R, Y, Ink); Ln(X + R, Y, X, Y + R, Ink); Ln(X, Y + R, X - R, Y, Ink); Ln(X - R, Y, X, Y - R, Ink); }
		else for (int32 i = 0; i < 20; ++i) { const float A = i * UE_PI / 10, B = A + UE_PI / 10; Ln(X + FMath::Cos(A) * R, Y + FMath::Sin(A) * R, X + FMath::Cos(B) * R, Y + FMath::Sin(B) * R, Ink); }
		Text(Now.Guide == EZvAGuide::Laser ? TEXT("LASER") : TEXT("MARK"), X + 160 * K, Y - 9 * K, 12, Ink);
	}
	else if (S->Weapon == EZvAWeapon::Gun40)
	{
		Cross(22 * K, 150 * K);
		for (int32 i = 1; i <= 4; ++i) { const float O = 30 * K * i, T = 7 * K; Ln(X - T, Y + O, X + T, Y + O, Ink); Ln(X - O, Y - T, X - O, Y + T, Ink); Ln(X + O, Y - T, X + O, Y + T, Ink); }
		Corners(210 * K, 26 * K);
	}
	else
	{
		Cross(40 * K, 330 * K);
		Box(X - 40 * K, Y - 40 * K, 80 * K, 80 * K, Ink);
		Corners(400 * K, 60 * K);
	}
	TArray<TPair<FVector, float>> Air;
	G->Combat->Guided(Air);
	for (const auto& A : Air)
		if (FVector2D P; Spot(A.Key, P)) { Box(P.X - 9 * K, P.Y - 9 * K, 18 * K, 18 * K, Amber); Text(FString::Printf(TEXT("%.0f"), A.Value), P.X + 14 * K, P.Y - 9 * K, 12, Amber); }
	const float Eta = G->Combat->TimeToImpact(S->Weapon);
	if (Now.Punch != EZvAPunch::Small && Eta >= 0) Text(FString::Printf(TEXT("SPLASH %.1f"), Eta), X, Y + 54 * K, 13, Amber, .5f);
	// Nearest friendly inside the danger area
	const double F = G->Units->NearestFriendly(S->Aim), D = Now.Danger;
	if (S->bWeaponsFree && F < D && FMath::Fmod(GetWorld()->GetTimeSeconds(), .5) < .32) Text(TEXT("DANGER CLOSE"), X, Y - 92 * K, 17, Red, .5f, TEXT("Bold"));
}

void AZvAHUD::Weapons(AZvAGameMode* G)
{
	const AZvAGunship* S = G->Gunship;
	const float BW = 250 * K, BH = 46 * K, X = W - BW - 36 * K;
	const float Top = H - 36 * K - S->Load.Num() * (BH + 8 * K);
	float Y = Top;
	for (int32 n = 0; n < S->Load.Num(); ++n, Y += BH + 8 * K)
	{
		const EZvAWeapon E = S->Load[n];
		const int32 i = (int32)E;
		const FZvAWeaponSpec& Sp = ZvASpec(E);
		const bool bOn = S->Weapon == E, bOpen = (S->Unlocked & (1 << i)) != 0;
		const FLinearColor C = !bOpen ? FLinearColor(.5f, .5f, .5f, .5f) : bOn ? White : FLinearColor(.7f, .74f, .7f, .8f);
		Fill(X, Y, BW, BH, bOn ? FLinearColor(0, 0, 0, .62f) : FLinearColor(0, 0, 0, .32f));
		if (bOn) Fill(X, Y, 4 * K, BH, Amber);
		Text(FString::Printf(TEXT("%d  %s"), n + 1, Sp.Short), X + 14 * K, Y + 7 * K, 14, C, 0, TEXT("Bold"));
		if (bOpen) Text(ZvAAmmo(E, S->AmmoType[i]).Short, X + 128 * K, Y + 9 * K, 12, bOn ? Amber : C);
		Text(bOpen ? S->bMaxAmmo || FZvAFun::Now().Has(&FZvAFun::bAmmo) ? FString(TEXT("MAX")) : FString::FromInt(S->Ammo[i]) : TEXT("LOCKED"), X + BW - 12 * K, Y + 9 * K, 12, bOpen && !S->Ammo[i] ? Red : C, 1);
		if (!bOpen) continue;
		const float Bar = BW - 26 * K;
		float F = 1.f;
		FLinearColor BC = Green;
		if (ZvARunsHot(E)) { F = S->Heat; BC = S->bJammedHot ? Red : F > .7f ? Amber : FLinearColor(.6f, .65f, .6f); }
		else { F = 1 - FMath::Clamp(S->Cooldown[i] / S->Wait(E), 0.f, 1.f); if (F < 1) BC = Amber; }
		Fill(X + 14 * K, Y + BH - 10 * K, Bar, 3 * K, FLinearColor(1, 1, 1, .15f));
		Fill(X + 14 * K, Y + BH - 10 * K, Bar * F, 3 * K, BC);
	}
	Text(ZvAAmmo(S->Weapon, S->AmmoType[(int32)S->Weapon]).Name, W - 36 * K, Top - 24 * K, 12, White, 1);
	if (S->bJammedHot && ZvARunsHot(S->Weapon)) Text(TEXT("BARRELS HOT"), W / 2, H / 2 + 88 * K, 15, Red, .5f, TEXT("Bold"));
}

void AZvAHUD::World(AZvAGameMode* G)
{
	const AZvAGunship* S = G->Gunship;
	FVector2D P;
	if (!S->bExternal)
		for (const AZvAUnits::FUnit& U : G->Units->Units)
		{
			if (!U.IsFriendly() || !Spot(U.P + FVector(0, 0, 110), P)) continue;
			const float R = FMath::Clamp(330.f / S->CurrentFov(), 9.f, 46.f) * K;
			Box(P.X - R * .6f, P.Y - R, R * 1.2f, R * 2, Blue, 1.3f);
		}
	if (S->bTracker && !S->bExternal)
		for (const AZvAUnits::FUnit& U : G->Units->Units)
		{
			if (!U.IsZombie() || !Spot(U.P + FVector(0, 0, 100), P)) continue;
			const float R = FMath::Clamp(190.f / S->CurrentFov(), 5.f, 30.f) * K;
			const FLinearColor C = U.Type == EZvAUnit::Brute ? Red : Amber;
			for (int32 s = -1; s <= 1; s += 2) { Ln(P.X + s * R, P.Y - R, P.X + s * R, P.Y + R, C); Ln(P.X + s * R, P.Y - R, P.X + s * R * .5f, P.Y - R, C); Ln(P.X + s * R, P.Y + R, P.X + s * R * .5f, P.Y + R, C); }
		}
	if (!S->bExternal)
		for (const AZvARides::FRide& R : G->Rides->Rides)
		{
			if (!Spot(R.P + FVector(0, 0, 170), P)) continue;
			const float X = FMath::Clamp(900.f / S->CurrentFov(), 16.f, 110.f) * K, Full = FMath::Clamp(R.Hp / R.MaxHp, 0.f, 1.f);
			Box(P.X - X * .6f, P.Y - X * .45f, X * 1.2f, X * .9f, Blue, 1.3f);
			Text(R.bAlly ? *R.Call : R.Name(), P.X, P.Y - X * .45f - 20 * K, 11, Blue, .5f);
			Fill(P.X - 30 * K, P.Y + X * .45f + 5 * K, 60 * K, 4 * K, FLinearColor(0, 0, 0, .5f));
			Fill(P.X - 30 * K, P.Y + X * .45f + 5 * K, 60 * K * Full, 4 * K, Full < .4f ? Red : Green);
		}
	for (const AZvAMission::FMarker& Mk : G->Mission->Markers)
	{
		const bool bIn = Spot(Mk.P, P);
		if (!bIn)
		{
			// Point towards it from the screen edge.
			const FVector V = GetOwningPlayerController()->PlayerCameraManager->GetCameraRotation().UnrotateVector(Mk.P - GetOwningPlayerController()->PlayerCameraManager->GetCameraLocation());
			FVector2D D(V.Y, -V.Z);
			if (V.X < 0) D *= 1;
			D = D.GetSafeNormal();
			P = FVector2D(W / 2 + D.X * H * .36f, H / 2 + D.Y * H * .36f);
			const FVector2D N(-D.Y, D.X), T = P + D * 18 * K, A = P - D * 6 * K + N * 11 * K, B = P - D * 6 * K - N * 11 * K;
			Ln(T.X, T.Y, A.X, A.Y, Mk.Col, 2.4f); Ln(T.X, T.Y, B.X, B.Y, Mk.Col, 2.4f);
			if (!Mk.Label.IsEmpty()) Text(Mk.Label, P.X - D.X * 30 * K, P.Y - D.Y * 30 * K - 8 * K, 11, Mk.Col, .5f);
			if (Mk.Label.IsEmpty()) break;
			continue;
		}
		const float R = 15 * K;
		Ln(P.X, P.Y - R, P.X + R, P.Y, Mk.Col); Ln(P.X + R, P.Y, P.X, P.Y + R, Mk.Col); Ln(P.X, P.Y + R, P.X - R, P.Y, Mk.Col); Ln(P.X - R, P.Y, P.X, P.Y - R, Mk.Col);
		if (!Mk.Label.IsEmpty()) Text(Mk.Label, P.X, P.Y - R - 22 * K, 12, Mk.Col, .5f);
	}
	if (G->Mission->HoldFrac > 0) { Fill(W / 2 - 60 * K, H / 2 + 88 * K, 120 * K, 5 * K, FLinearColor(1, 1, 1, .2f)); Fill(W / 2 - 60 * K, H / 2 + 88 * K, 120 * K * FMath::Min(1.f, G->Mission->HoldFrac), 5 * K, Amber); }
}

void AZvAHUD::Radio(AZvAGameMode* G)
{
	const FZvALine* L = G->Mission->Current();
	const int32 Subs = FZvAOptions::Get().Subs;
	if (!L || (Subs == 0 && G->Mission->bVoiced)) return;
	const float Size = Subs == 2 ? 26 : 18, Row = Size * 1.67f * K;
	const TArray<FString> T = Wrap(L->Text, Size, (Subs == 2 ? 1150 : 900) * K, TEXT("Regular"));
	float Y = H - 118 * K - T.Num() * Row;
	float Wide = 0;
	for (const FString& S : T) Wide = FMath::Max(Wide, (float)Measure(S, Size, TEXT("Regular")).X);
	Wide = FMath::Max(Wide, 180 * K);
	Fill(W / 2 - Wide / 2 - 18 * K, Y - 32 * K, Wide + 36 * K, T.Num() * Row + 46 * K, Shade);
	Text(L->Speaker.ToUpper(), W / 2, Y - 26 * K, 12, Amber, .5f, TEXT("Bold"));
	for (const FString& S : T) { Text(S, W / 2, Y, Size, White, .5f, TEXT("Regular")); Y += Row; }
}

/** One line on what the aircraft carries: 30mm, 105mm, 6 Griffin, 8 glide bombs. */
static FString Aboard(const AZvAGunship* S)
{
	TArray<FString> L;
	if (S->bOwn) { for (EZvAWeapon W : S->Load) L.Add(ZvASpec(W).Short); return FString::Join(L, TEXT(", ")); }
	for (EZvAWeapon W : S->Rig.Guns) L.Add(FString(ZvASpec(W).Short).ToLower());
	auto N = [S](EZvAWeapon W) { return S->Full[(int32)W]; };
	auto Add = [&](int32 C, const TCHAR* Name) { if (C) L.Add(FString::Printf(TEXT("%d %s"), C, Name)); };
	Add(N(EZvAWeapon::Griffin), TEXT("Griffin"));
	Add(N(EZvAWeapon::Hellfire), TEXT("Hellfire"));
	Add(N(EZvAWeapon::SmallGlide) + N(EZvAWeapon::SmallBomb), TEXT("glide bombs"));
	return FString::Join(L, TEXT(", "));
}

void AZvAHUD::Menus(AZvAGameMode* G)
{
	const AZvAMission* Ms = G->Mission;
	const AZvAUnits* U = G->Units;
	const float X = 110 * K;
	if (Ms->Phase == EZvAPhase::Title)
	{
		const float L = 80 * K;
		Fill(0, 0, 800 * K, H, FLinearColor(.01f, .012f, .012f, .70f));
		Text(TEXT("ZOMBIES VS AC130"), L, H * .07f, 46, White, 0, TEXT("Black"));
		float Y = H * .155f;
		// The list is longer than the space for it, so it moves with the choice.
		constexpr int32 Shown = 17, All = AZvAMission::NumMissions;
		const int32 Top0 = FMath::Clamp(Ms->Choice - Shown / 2, 0, All - Shown);
		if (Top0 > 0) Text(FString::Printf(TEXT("%d more above"), Top0), L + 640 * K, Y - 21 * K, 12, FLinearColor(.6f, .64f, .6f), 1, TEXT("Regular"));
		if (Top0 + Shown < All) Text(FString::Printf(TEXT("%d more below"), All - Shown - Top0), L + 640 * K, Y + (Shown * 23.5f - 2) * K, 12, FLinearColor(.6f, .64f, .6f), 1, TEXT("Regular"));
		for (int32 i = Top0; i < Top0 + Shown; ++i, Y += 23.5f * K)
		{
			const bool bOn = i == Ms->Choice;
			if (bOn) { Fill(L - 18 * K, Y - 5 * K, 680 * K, 26 * K, FLinearColor(1.f, .72f, .2f, .16f)); Fill(L - 18 * K, Y - 5 * K, 4 * K, 26 * K, Amber); }
			Text(i == (int32)EZvAJob::Custom ? FString(TEXT("B")) : FString::FromInt(i + 1), L, Y, 17, bOn ? Amber : FLinearColor(.6f, .64f, .6f));
			Text(ZvAMissionDef(i).Name, L + 40 * K, Y, 18, bOn ? White : FLinearColor(.75f, .78f, .75f), 0, bOn ? TEXT("Bold") : TEXT("Regular"));
			const bool bFun = FZvAFun::Get().bOn && i > 0;
			const FString& Top = Ms->Tops[i > 0 ? AZvAMission::TopSet(bFun, FZvAWeather::Mode()) : 0][i];
			if (!Top.IsEmpty()) Text((bFun ? TEXT("FUN ") : TEXT("BEST ")) + Top, L + 640 * K, Y + 3 * K, 14, Amber, 1);
		}
		const FZvAMissionDef& D = ZvAMissionDef(Ms->Choice);
		Y += 22 * K;
		Text(D.Place, L, Y, 15, Amber, 0, TEXT("Regular"));
		Y += 32 * K;
		for (const FString& S : Wrap(D.Brief, 17, 640 * K, TEXT("Regular"))) { Text(S, L, Y, 17, White, 0, TEXT("Regular")); Y += 28 * K; }
		Text((FZvAWeather::Mode() == FZvAWeather::Random && Ms->Choice > 0 ? TEXT("Random weather: ") : TEXT("Weather: ")) + FZvAWeather::Words(G->Weather.Now) + (G->Weather.Cast.Changes.Num() ? TEXT(", changing later") : TEXT("")), L, Y + 2 * K, 15, FLinearColor(.62f, .78f, .9f), 0, TEXT("Regular"));
		Y += 36 * K;
		const bool bGh = G->Gunship->bGhost, bOld = G->Gunship->Era != EZvAPlane::Pick, bOwn = G->Gunship->bOwn;
		Text(bOld ? ZvAPlane(G->Gunship->Era).Name : bOwn ? bGh ? TEXT("AC-130J GHOSTRIDER") : TEXT("AC-130U SPOOKY") : bGh ? TEXT("<  AC-130J GHOSTRIDER  >") : TEXT("<  AC-130U SPOOKY  >"), L, Y, 17, Amber, 0, TEXT("Bold"));
		Text(FZvAFun::Get().bOn ? TEXT("F  FUN MODE ON") : TEXT("F  fun mode"), L + 640 * K, Y, 17, FZvAFun::Get().bOn ? Amber : White, 1, TEXT("Bold"));
		Y += 28 * K;
		Text(FString::Printf(TEXT("H  hangar, %d points"), FZvAHangar::Get().Points), L + 640 * K, Y + 26 * K, 15, White, 1, TEXT("Bold"));
		Text(bOwn ? *Aboard(G->Gunship) : bOld ? ZvAPlane(G->Gunship->Era).Guns : Ms->Choice == 0 ? bGh ? TEXT("Training is always flown in the Spooky") : TEXT("25mm, 40mm, 105mm") : *Aboard(G->Gunship), L, Y, 15, FLinearColor(.85f, .87f, .85f), 0, TEXT("Regular"));
		const FZvAOptions& Opt = FZvAOptions::Get();
		const auto Nm = &FZvAOptions::Label;
		const FString Keys[][2] = {{TEXT("MOUSE"), TEXT("Aim")}, {Nm(Opt.Fire), TEXT("Fire")}, {TEXT("WHEEL"), TEXT("Zoom level")}, {Nm(Opt.Zoom), TEXT("Closest zoom")}, {TEXT("NUMBERS"), TEXT("Choose weapon")}, {TEXT("SAME KEY / ") + Nm(Opt.Shell), TEXT("Shell or fuze")}, {Nm(Opt.Sensor), TEXT("Day / thermal")}, {Nm(Opt.Outside), TEXT("Outside view")}, {Nm(Opt.Lower), TEXT("Lower orbit")}};
		for (int32 i = 0; i < 9; ++i)
		{
			const float X0 = L + (i % 2) * 340 * K, Y0 = H * .75f + (i / 2) * 25 * K;
			Text(Keys[i][0], X0, Y0, 12, White);
			Text(Keys[i][1], X0 + 160 * K, Y0, 12, FLinearColor(.85f, .87f, .85f));
		}
		Text(TEXT("UP / DOWN mission    LEFT / RIGHT aircraft    B build a scene    O options    SPACE fly"), L, H * .89f, 15, Amber, 0, TEXT("Bold"));
		if (D.Land == EZvAPlace::London || D.Land == EZvAPlace::Capitol || D.Land == EZvAPlace::Midtown || D.Land == EZvAPlace::Sydney || D.Land == EZvAPlace::Seattle) Text(TEXT("Street layout from OpenStreetMap. Map data \u00A9 OpenStreetMap contributors: openstreetmap.org/copyright"), L, H * .925f, 12, FLinearColor(.75f, .78f, .75f), 0, TEXT("Regular"));
		return;
	}
	if (Ms->Phase == EZvAPhase::Debrief || Ms->Phase == EZvAPhase::Failed)
	{
		const bool bWin = Ms->Phase == EZvAPhase::Debrief;
		Fill(X - 34 * K, H * .14f, 600 * K, H * .58f, FLinearColor(0, 0, 0, .62f));
		Text(bWin ? ZvAMissionDef(Ms->Index).Win : TEXT("MISSION FAILED"), X, H * .17f, 38, bWin ? White : Red, 0, TEXT("Black"));
		Text(bWin ? ZvAMissionDef(Ms->Index).WinSub : *Ms->FailReason, X, H * .17f + 62 * K, 17, Amber, 0, TEXT("Regular"));
		if (bWin) Text(Ms->Grade, X + 520 * K, H * .16f, 70, Amber, 1, TEXT("Black"));
		if (FZvAFun::Now().bOn) Text(TEXT("FUN MODE"), X, H * .17f - 20 * K, 12, Amber, 0, TEXT("Bold"));
		TArray<TPair<FString, FString>> R = Ms->Results;
		{
			int32 Smart = 0;
			for (EZvAWeapon E : G->Gunship->Load) if (ZvASpec(E).Guide != EZvAGuide::None) Smart += U->Kills[(int32)E];
			TArray<FString> Who, Num;
			TArray<EZvAWeapon> Guns = G->Gunship->Rig.Guns;
			if (G->Gunship->bOwn) Guns = G->Gunship->Load.FilterByPredicate([](EZvAWeapon E) { return ZvASpec(E).Guide == EZvAGuide::None && E != EZvAWeapon::Flare; });
			for (EZvAWeapon E : Guns) { Who.Add(FString(ZvASpec(E).Short).Replace(TEXT("MM"), TEXT(""))); Num.Add(FString::FromInt(U->Kills[(int32)E])); }
			if (G->Gunship->Load.Num() > Who.Num() && (G->Gunship->bOwn || G->Gunship->Era == EZvAPlane::Pick)) { Who.Add(TEXT("missiles, bombs")); Num.Add(FString::FromInt(Smart)); }
			R.Emplace(TEXT("Kills ") + FString::Join(Who, TEXT(" / ")), FString::Join(Num, TEXT(" / ")));
		}
		R.Append({{TEXT("Killed by wreckage / ground forces"), FString::Printf(TEXT("%d / %d"), U->Crushed, U->TheirKills)}, {TEXT("Biggest single blast"), FString::FromInt(U->BiggestBlast)}, {TEXT("People hit by your guns"), FString::FromInt(U->FriendlyFire)}});
		float Y = H * .17f + 130 * K;
		for (const auto& r : R) { Text(r.Key, X, Y, 16, White, 0, TEXT("Regular")); Text(r.Value, X + 520 * K, Y, 16, White, 1); Y += 38 * K; }
		Text(bWin ? TEXT("N  next mission      R  fly it again      M  missions") : TEXT("R  try again      M  missions"), X, Y + 24 * K, 14, Amber);
	}
}

/** Captions over the opening flight. */
void AZvAHUD::Opening(AZvAGameMode* G)
{
	using EStage = AZvAFlight::EStage;
	const AZvAFlight* F = G->Flight;
	const FZvAMissionDef& D = ZvAMissionDef(F->Mission);
	const FZvAPin& Pin = ZvAPin(F->Mission);
	const float Bar = 76 * K, L = 80 * K;
	auto Mark = [&](const FVector& P, const FString& Name, const FString& Sub, float A)
	{
		FVector2D At;
		if (A <= 0 || !Spot(P, At)) return;
		FLinearColor C = Amber, Wh = White;
		C.A = Wh.A = A;
		const float X1 = At.X + 46 * K, Y1 = At.Y - 46 * K;
		Ln(At.X + 9 * K, At.Y - 9 * K, X1, Y1, C);
		Ln(X1, Y1, X1 + FMath::Max(Measure(Name, 20, TEXT("Bold")).X, Measure(Sub, 13, TEXT("Mono")).X) + 12 * K, Y1, C);
		Text(Name, X1 + 8 * K, Y1 - 36 * K, 20, Wh, 0, TEXT("Bold"));
		Text(Sub, X1 + 8 * K, Y1 + 7 * K, 13, C);
	};
	if (F->Stage == EStage::Space || F->Stage == EStage::Dive)
		Mark(F->PinAt(), Pin.Region, FString::Printf(TEXT("%.1f %s  %.1f %s"), FMath::Abs(Pin.Lat), Pin.Lat < 0 ? TEXT("S") : TEXT("N"), FMath::Abs(Pin.Lon), Pin.Lon < 0 ? TEXT("W") : TEXT("E")), F->Stage == EStage::Dive ? 1.f : FMath::Clamp(F->T - 4.6f, 0.f, 1.f));
	if (F->Cover.A > 0) Fill(0, 0, W, H, F->Cover);
	if (F->Stage == EStage::Circle) Mark(F->SiteAt, TEXT("TARGET AREA"), FString::Printf(TEXT("%.0f M"), FVector::Dist(F->SiteAt, G->Gunship->GetActorLocation()) / M), FMath::Min(F->T, 1.f));
	const float In = F->Stage == EStage::Rise ? FMath::Min(F->T * 1.5f, 1.f) : 1;
	Fill(0, 0, W, Bar * In, FLinearColor::Black);
	Fill(0, H - Bar * In, W, Bar * In, FLinearColor::Black);
	if (F->Stage >= EStage::Arrive && F->Stage <= EStage::Seat)
	{
		const float Shown = F->Stage == EStage::Arrive ? F->T - 1.5f : F->Stage == EStage::Circle ? 99 : 3 - F->T * 3;
		if (Shown > 0)
		{
			auto Fade = [&](FLinearColor C, float From) { C.A = FMath::Clamp((Shown - From) * 2, 0.f, 1.f); return C; };
			const TArray<FString> Goal = Wrap(D.Objective[0] ? D.Objective : TEXT("Learn the camera and the three guns"), 19, 520 * K, TEXT("Bold")), Tip = Wrap(D.Hint[0] ? D.Hint : TEXT("Hit the targets on the range and nothing else"), 15, 520 * K, TEXT("Regular"));
			float Y = Bar + 40 * K;
			Fill(L - 22 * K, Y - 16 * K, 580 * K, (178 + Goal.Num() * 32 + Tip.Num() * 25) * K, Fade(FLinearColor(0, 0, 0, .5f), 0) * FLinearColor(1, 1, 1, .5f));
			Text(D.Name, L, Y, 30, Fade(White, 0), 0, TEXT("Black"));
			Text(D.Place, L, Y + 50 * K, 15, Fade(Amber, .4f), 0, TEXT("Regular"));
			Y += 92 * K;
			Text(TEXT("OBJECTIVE"), L, Y, 12, Fade(Amber, 1.2f), 0, TEXT("Bold"));
			Y += 24 * K;
			for (const FString& S : Goal) { Text(S, L, Y, 19, Fade(White, 1.2f), 0, TEXT("Bold")); Y += 32 * K; }
			Y += 10 * K;
			for (const FString& S : Tip) { Text(S, L, Y, 15, Fade(FLinearColor(.85f, .87f, .85f), 2.2f), 0, TEXT("Regular")); Y += 25 * K; }
		}
	}
	Radio(G);
	Text(TEXT("SPACE  skip"), W - 60 * K, H - Bar * .5f - 11 * K, 14, Amber, 1, TEXT("Bold"));
}

void AZvAHUD::Options(const FZvAOptionsPage& Page)
{
	const TArray<FZvAOptionsPage::FRow> R = Page.Rows();
	const float Wide = 900 * K, L = W / 2 - Wide / 2, Step = 35 * K;
	Fill(0, 0, W, H, FLinearColor(.01f, .012f, .012f, .86f));
	Text(Page.bScene ? TEXT("SCENE BUILDER") : Page.bHangar ? TEXT("HANGAR") : Page.bFun ? TEXT("FUN MODE") : TEXT("OPTIONS"), L, H * .05f, 38, White, 0, TEXT("Black"));
	if (Page.bHangar)
	{
		const FZvAHangar& Hg = FZvAHangar::Get();
		const float Kg = Hg.Rig[Hg.bGhost].Weight(Hg.bGhost), Lim = Hg.Limit(Hg.bGhost);
		auto Num = [](float V) { return FText::AsNumber(FMath::RoundToInt32(V)).ToString(); };
		Text(FString::Printf(TEXT("%d POINTS"), Hg.Points), L + Wide - 6 * K, H * .05f, 20, Amber, 1, TEXT("Bold"));
		Text(FString::Printf(TEXT("Ammo %s of %s kg"), *Num(Kg), *Num(Lim)), L + Wide - 6 * K, H * .05f + 32 * K, 15, White, 1, TEXT("Regular"));
		Fill(L + Wide - 306 * K, H * .05f + 60 * K, 300 * K, 5 * K, FLinearColor(1, 1, 1, .15f));
		Fill(L + Wide - 306 * K, H * .05f + 60 * K, 300 * K * FMath::Min(Kg / Lim, 1.f), 5 * K, Kg > Lim * .97f ? Amber : Green);
	}
	float Y = H * .135f;
	FString Group;
	for (int32 i = 0; i < R.Num(); ++i, Y += Step)
	{
		const bool bOn = i == Page.Line;
		if (R[i].Group != Group)
		{
			Group = R[i].Group;
			Y += 9 * K;
			if (!Group.IsEmpty()) Text(Group.ToUpper(), L - 24 * K, Y + 3 * K, 12, Amber, 1, TEXT("Bold"));
		}
		if (bOn) { Fill(L - 12 * K, Y - 5 * K, Wide + 24 * K, 34 * K, FLinearColor(1.f, .72f, .2f, .16f)); Fill(L - 12 * K, Y - 5 * K, 4 * K, 29 * K, Amber); }
		const bool bIdle = Page.bFun && i > 0 && !FZvAFun::Get().bOn; // picked, but not in use
		Text(R[i].Name, L + 6 * K, Y, 16, bOn ? White : bIdle ? FLinearColor(.45f, .47f, .45f) : FLinearColor(.75f, .78f, .75f), 0, bOn ? TEXT("Bold") : TEXT("Regular"));
		if (!R[i].Value.IsEmpty()) Text(bOn && R[i].Nudge ? TEXT("<  ") + R[i].Value + TEXT("  >") : R[i].Value, L + Wide - 6 * K, Y, 16, bOn ? Amber : bIdle ? FLinearColor(.5f, .5f, .5f) : White, 1, TEXT("Regular"));
	}
	if (R.IsValidIndex(Page.Line)) Text(R[Page.Line].Help, L, H * .9f, 16, White, 0, TEXT("Regular"));
	Text(Page.bListening ? TEXT("Press the new key. 1-6, SPACE, P, O, R, M and N are already in use.      ESC  keep the old key") : TEXT("UP / DOWN  line      LEFT / RIGHT  change      ENTER  choose      ESC  back"), L, H * .935f, 14, Amber);
}

/** Rain between the aircraft and the ground: one thin layer of streaks that falls the way the wind takes it. */
void AZvAHUD::Streaks(const AZvAGameMode* G)
{
	const FVector Aim = G->Gunship->Aim, Fall = (G->Weather.Air() + FVector(0, 0, G->Weather.Now.Snow > G->Weather.Now.Rain ? -260 : -950)) * .8;
	FVector2D Way = FVector2D(Project(Aim + Fall) - Project(Aim)).GetSafeNormal();
	if (Way.IsZero()) Way = FVector2D(0, 1);
	const FVector2D Side(-Way.Y, Way.X);
	const bool bTh = G->Gunship->Sensor != EZvASensor::Day;
	const bool bSnow = G->Weather.Now.Snow > G->Weather.Now.Rain;
	const float Rain = bSnow ? G->Weather.Now.Snow : G->Weather.Now.Rain;
	const int32 N = FMath::RoundToInt32((bSnow ? 460 : 170) * Rain);
	const double T = GetWorld()->GetTimeSeconds();
	// Every streak goes in one list, so the whole layer is a single draw.
	TArray<FCanvasUVTri> Tris;
	Tris.Reserve(N * 2);
	for (int32 i = 0; i < N; ++i)
	{
		auto Any = [i](double Salt) { return FMath::Frac(FMath::Abs(FMath::Sin(i * 12.9898 + Salt) * 43758.5453)); };
		const double A = Any(1), B = Any(2), Near = Any(3), Go = T * (bSnow ? 150 + 230 * Near : 1500 + 1500 * Near) * K;
		auto Wrap = [](double V, double Top) { V = FMath::Fmod(V, Top); return V < 0 ? V + Top : V; };
		FVector2D P(Wrap(A * (W + 200) + Way.X * Go, W + 200) - 100, Wrap(B * (H + 200) + Way.Y * Go, H + 200) - 100);
		const double Flake = FMath::Max(2., (2.2 + 5.5 * Near * Near) * K);
		if (bSnow) P += Side * FMath::Sin(T * (.7 + Any(4)) + i) * 14 * K;
		const FVector2D Long = Way * (bSnow ? Flake : (30 + 60 * Near) * K), Wide = Side * (bSnow ? Flake : FMath::Max(1., (1 + 1.3 * Near) * K));
		const FLinearColor Tint = bSnow ? FLinearColor(.92f, .95f, 1, (bTh ? .12f : .55f) + .35f * (float)Near * (bTh ? .3f : 1.f)) : FLinearColor(.72f, .78f, .84f, (bTh ? .06f : .12f) + .12f * (float)Near * (bTh ? .4f : 1.f));
		FCanvasUVTri One, Two;
		One.V0_Pos = P; One.V1_Pos = P + Long; One.V2_Pos = P + Long + Wide;
		Two.V0_Pos = P; Two.V1_Pos = P + Long + Wide; Two.V2_Pos = P + Wide;
		for (FCanvasUVTri* Tri : {&One, &Two}) { Tri->V0_Color = Tri->V1_Color = Tri->V2_Color = Tint; Tris.Add(*Tri); }
	}
	if (Tris.Num())
	{
		FCanvasTriangleItem Layer(Tris, GWhiteTexture);
		Layer.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Layer);
	}
}

void AZvAHUD::Loading(const FString& Name, int32 Percent)
{
	const float Bar = 520 * K, X = (W - Bar) / 2, Y = H * .5f;
	Fill(0, 0, W, H, FLinearColor::Black);
	Text(Name, W / 2, Y - 64 * K, 30, White, .5f, TEXT("Bold"));
	Fill(X, Y, Bar, 6 * K, FLinearColor(1, 1, 1, .15f));
	Fill(X, Y, Bar * Percent / 100, 6 * K, Amber);
	Text(FString::Printf(TEXT("LOADING %d%%"), Percent), W / 2, Y + 22 * K, 17, Amber, .5f, TEXT("Bold"));
}

void AZvAHUD::DrawHUD()
{
	Super::DrawHUD();
	AZvAGameMode* G = AZvAGameMode::Get(this);
	if (!Canvas || !G) return;
	W = Canvas->ClipX;
	H = Canvas->ClipY;
	K = H / 1080.f;
	if (!G->bReady) { Loading(G->Going(), G->Loaded()); return; }
	const AZvAGunship* S = G->Gunship;
	const AZvAMission* Ms = G->Mission;
	Ink = S->Sensor == EZvASensor::BlackHot ? FLinearColor(.08f, .1f, .08f) : White;
	if (S->bInputOn && FMath::Max(G->Weather.Now.Rain, G->Weather.Now.Snow) > .05f) Streaks(G);
	if (S->bInputOn)
	{
		// The lines of an old picture tube
		if (ZvAHasTube(S->Eyes) && !S->bExternal) for (float Y = 0; Y < H; Y += 5 * K) Fill(0, Y, W, 1.6f * K, FLinearColor(0, .02f, 0, .22f));
		if (S->Eyes == EZvAPlane::AC130A && !S->bExternal)
		{
			if (S->Sensor == EZvASensor::Day) Eyepiece();
			else for (float Y = 0; Y < H; Y += 9 * K) Fill(0, Y, W, 3.5f * K, FLinearColor(0, 0, 0, .30f)); // few lines to a picture
		}
		World(G);
		if (!S->bExternal) Reticle(G);
		Weapons(G);
		const float L = 36 * K;
		Fill(L - 12 * K, 28 * K, FMath::Max(520 * K, (float)FMath::Max(Measure(Ms->Progress, 13, TEXT("Mono")).X, Measure(Ms->Objective, 17, TEXT("Bold")).X) + 26 * K), 104 * K, Shade);
		Text(TEXT("OBJECTIVE"), L, 36 * K, 11, Amber, 0, TEXT("Bold"));
		Text(Ms->Objective, L, 56 * K, 17, White, 0, TEXT("Bold"));
		Text(Ms->Progress, L, 94 * K, 13, White);
		const float R = W - 36 * K;
		Text(FString::Printf(TEXT("%s   %.1fX"), ZvAPlane(S->Eyes).Sensors[(int32)S->Sensor], S->Magnification()), R, 36 * K, 13, White, 1);
		Text(FString::Printf(TEXT("%sALT %5.0f FT"), S->bLow ? TEXT("LOW ORBIT   ") : TEXT(""), S->GetActorLocation().Z / 30.48), R, 58 * K, 13, White, 1);
		Text(FString::Printf(TEXT("SLANT %4.0f M"), S->SlantRange() / 100), R, 80 * K, 13, White, 1);
		Text(FString::Printf(TEXT("HDG %03d"), ZvAHeading(S->GetActorRotation().Yaw)), R, 102 * K, 13, White, 1);
		// The wind, with an arrow for the way it blows across the picture
		const FZvAWeather& Sky = G->Weather;
		const bool bGust = Sky.IsGusting();
		const FString Blows = FString::Printf(TEXT("WIND %03d  %2.0f M/S%s"), ZvAHeading(Sky.Now.Yaw + 180), Sky.Air().Size2D() / M, bGust ? TEXT(" GUST") : TEXT(""));
		Text(Blows, R, 124 * K, 13, bGust ? Amber : White, 1);
		const FVector P0 = Project(S->Aim), P1 = Project(S->Aim + Sky.Now.Blow().GetSafeNormal() * 15 * M);
		if (const FVector2D Way = FVector2D(P1 - P0).GetSafeNormal(); !Way.IsZero())
		{
			const FVector2D C(R - Measure(Blows, 13, TEXT("Mono")).X - 26 * K, 132 * K), Side(-Way.Y, Way.X), Tip = C + Way * 13 * K, End = C - Way * 13 * K;
			for (const FVector2D& Q : {End, C + Way * 4 * K + Side * 7 * K, C + Way * 4 * K - Side * 7 * K}) Ln(Q.X, Q.Y, Tip.X, Tip.Y, bGust ? Amber : White);
		}
		const float Sees = Sky.See(S->Sensor != EZvASensor::Day);
		if (!S->bExternal && Sky.Hides(S->GetActorLocation(), S->Aim)) Text(TEXT("CLOUD IN THE WAY   ") + FZvAOptions::Label(FZvAOptions::Get().Lower) + TEXT(" GO LOWER"), R, 146 * K, 13, Amber, 1);
		else Text(Sees > .8f ? TEXT("SIGHT GOOD") : Sees > .55f ? TEXT("SIGHT FAIR") : TEXT("SIGHT POOR"), R, 146 * K, 13, Sees > .55f ? White : Amber, 1);
		const bool bFinder = S->Era == EZvAPlane::AC130A && !S->bOwn;
		if (S->bTracker) Text(FString::Printf(TEXT("TRACKING %d"), G->Units->CountZombies()), R, 168 * K, 13, Amber, 1);
		if (bFinder)
		{
			// The truck finder: a bar that fills as the aim nears a running engine
			const float Bw = 190 * K, By = 202 * K;
			Text(Ms->Crow > .8f ? TEXT("TRUCK FINDER: ENGINE") : TEXT("TRUCK FINDER"), R, 178 * K, 13, Ms->Crow > .8f ? Amber : White, 1);
			Fill(R - Bw, By, Bw, 9 * K, FLinearColor(1, 1, 1, .16f));
			Fill(R - Bw, By, Bw * FMath::Clamp(Ms->Crow, 0.f, 1.f), 9 * K, Ms->Crow > .8f ? Amber : Green);
		}
		if (FZvAFun::Now().bOn) Text(TEXT("FUN MODE"), R, (bFinder ? 220 : S->bTracker ? 190 : 168) * K, 13, Amber, 1);
		if (!Ms->Hint.IsEmpty() && Ms->PhaseTime < 16) Text(Ms->Hint, W / 2, 150 * K, 15, Amber, .5f, TEXT("Regular"));
	}
	const AZvAPlayerController* Mine = Cast<AZvAPlayerController>(GetOwningPlayerController());
	if (Mine && Mine->Page.bOpen) { Options(Mine->Page); return; }
	if (!G->Flight) Radio(G);
	if (G->Flight) Opening(G); else Menus(G);
	if (G->Flight && G->Flight->bWaiting && !G->IsLeaving()) Text(TEXT("GETTING READY"), W / 2, H * .9f, 15, Amber, .5f, TEXT("Bold"));
	if (G->IsLeaving()) Loading(G->Going(), 0);
	if (GetOwningPlayerController()->IsPaused())
	{
		Fill(0, 0, W, H, FLinearColor(0, 0, 0, .6f));
		Text(TEXT("PAUSED"), W / 2, H * .42f, 44, White, .5f, TEXT("Black"));
		Text(TEXT("P  resume      O  options      BACKSPACE  missions      Q  quit"), W / 2, H * .42f + 80 * K, 18, Amber, .5f);
	}
}
