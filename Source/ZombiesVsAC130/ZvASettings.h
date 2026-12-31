#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ZvASettings.generated.h"

class USkeletalMesh;
class UAnimSequenceBase;

/** One character slot. Leave Mesh empty to keep the built-in blocky stand-in. */
USTRUCT()
struct FZvACharacterArt
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Config, Category = Art) TSoftObjectPtr<USkeletalMesh> Mesh;
	UPROPERTY(EditAnywhere, Config, Category = Art) TSoftObjectPtr<UAnimSequenceBase> Move;
	UPROPERTY(EditAnywhere, Config, Category = Art) TSoftObjectPtr<UAnimSequenceBase> Idle;
	UPROPERTY(EditAnywhere, Config, Category = Art) TSoftObjectPtr<UAnimSequenceBase> Attack;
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
	UPROPERTY(EditAnywhere, Config, Category = Characters) FZvACharacterArt Zombie;
	UPROPERTY(EditAnywhere, Config, Category = Characters) FZvACharacterArt Runner;
	UPROPERTY(EditAnywhere, Config, Category = Characters) FZvACharacterArt Brute;
	UPROPERTY(EditAnywhere, Config, Category = Characters, meta = (TitleProperty = "Mesh")) TArray<FZvACharacterArt> Civilians; // each new person picks one
	UPROPERTY(EditAnywhere, Config, Category = Characters) FZvACharacterArt Soldier;
	/** Replaces the generated aircraft. Nose along +X, centimetres. */
	UPROPERTY(EditAnywhere, Config, Category = Aircraft) TSoftObjectPtr<UStaticMesh> Gunship;
};
