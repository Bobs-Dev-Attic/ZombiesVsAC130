#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ZvASettings.generated.h"

class USkeletalMesh;
class UAnimSequenceBase;

/** A looping walk, run or crawl, and how fast it really covers ground so the feet do not slide. */
USTRUCT()
struct FZvAStride
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Config, Category = Art) TSoftObjectPtr<UAnimSequenceBase> Clip;
	/** Centimetres a second for a model at scale 1. Zero plays the clip at its own pace. */
	UPROPERTY(EditAnywhere, Config, Category = Art) float Speed = 0.f;
};

/** One character model and its movements. */
USTRUCT()
struct FZvACharacterArt
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Config, Category = Art) TSoftObjectPtr<USkeletalMesh> Mesh;
	/** Each new character picks one of these. */
	UPROPERTY(EditAnywhere, Config, Category = Art) TArray<FZvAStride> Moves;
	UPROPERTY(EditAnywhere, Config, Category = Art) TSoftObjectPtr<UAnimSequenceBase> Idle;
	UPROPERTY(EditAnywhere, Config, Category = Art) TArray<TSoftObjectPtr<UAnimSequenceBase>> Attacks;
	/** Used once a leg is gone. */
	UPROPERTY(EditAnywhere, Config, Category = Art) FZvAStride Crawl;
	/** Turn the model so it faces its walking direction. Most FBX characters need -90. */
	UPROPERTY(EditAnywhere, Config, Category = Art) float YawOffset = -90.f;
	UPROPERTY(EditAnywhere, Config, Category = Art) float Scale = 1.3f;
};

/** Project Settings > Game > Zombies vs AC130 Art. Point these at your imported FBX files. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Zombies vs AC130 Art"))
class UZvASettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }
	// Every new character picks one entry from its list. An empty list keeps the built-in blocky figure;
	// empty Runners or Brutes borrow the Zombies.
	UPROPERTY(EditAnywhere, Config, Category = Characters) TArray<FZvACharacterArt> Zombies;
	UPROPERTY(EditAnywhere, Config, Category = Characters) TArray<FZvACharacterArt> Runners;
	UPROPERTY(EditAnywhere, Config, Category = Characters) TArray<FZvACharacterArt> Brutes;
	UPROPERTY(EditAnywhere, Config, Category = Characters) TArray<FZvACharacterArt> Civilians;
	UPROPERTY(EditAnywhere, Config, Category = Characters) TArray<FZvACharacterArt> Soldiers;
	/** Training targets. */
	UPROPERTY(EditAnywhere, Config, Category = Characters) TArray<FZvACharacterArt> Dummies;
	/** Replaces the generated aircraft. Nose along +X, centimetres. */
	UPROPERTY(EditAnywhere, Config, Category = Aircraft) TSoftObjectPtr<UStaticMesh> Gunship;
	UPROPERTY(EditAnywhere, Config, Category = Aircraft) TSoftObjectPtr<UStaticMesh> Ghostrider;
};
