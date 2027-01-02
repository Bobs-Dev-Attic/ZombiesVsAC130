#pragma once
#include "GameFramework/HUD.h"
#include "ZvAHUD.generated.h"

/** Gun-camera overlay, radio subtitles and menus. */
UCLASS()
class AZvAHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
private:
	float K = 1, W = 0, H = 0;
	FLinearColor Ink;
	float Text(const FString& S, float X, float Y, float Size, const FLinearColor& C, float Align = 0, const TCHAR* Face = TEXT("Mono"));
	FVector2D Measure(const FString& S, float Size, const TCHAR* Face) const;
	void Ln(float X0, float Y0, float X1, float Y1, const FLinearColor& C, float T = 1.6f);
	void Eyepiece();
	void Streaks(const class AZvAGameMode* G);
	void Loading(const FString& Name, int32 Percent);
	void Fill(float X, float Y, float SX, float SY, const FLinearColor& C);
	void Box(float X, float Y, float SX, float SY, const FLinearColor& C, float T = 1.4f);
	bool Spot(const FVector& P, FVector2D& Out) const;
	TArray<FString> Wrap(const FString& S, float Size, float Max, const TCHAR* Face) const;
	void Reticle(class AZvAGameMode* G);
	void Weapons(class AZvAGameMode* G);
	void World(class AZvAGameMode* G);
	void Radio(class AZvAGameMode* G);
	void Menus(class AZvAGameMode* G);
	void Opening(class AZvAGameMode* G);
	void Options(const class FZvAOptionsPage& Page);
};
