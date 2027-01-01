#pragma once
#include "GameFramework/Actor.h"
#include "ZvACommon.h"
#include "ZvAFlight.generated.h"

class ACameraActor;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/** Where a mission is on the globe, and which way the aircraft comes in from. */
struct FZvAPin { const TCHAR* Region; double Lat, Lon, From; }; // From: compass bearing it arrives from
const FZvAPin& ZvAPin(int32 Mission);
/** A point on a globe of radius 1. North is +Z; east is to the right when seen from outside. */
FVector ZvAOnGlobe(double Lat, double Lon);
/** Land or sea, from hand-drawn outlines good to a couple of degrees. */
bool ZvAIsLand(double Lat, double Lon);

/**
 * The opening flight: out from the menu into space, round the Earth to the mission, down through the clouds,
 * once around the arriving gunship while the mission is explained, and in through its window to the sensor seat.
 */
UCLASS()
class AZvAFlight : public AActor
{
	GENERATED_BODY()
public:
	enum class EStage : uint8 { Rise, Space, Dive, Arrive, Circle, Seat, Cabin, Count };

	AZvAFlight();
	/** bFromSpace: the landscape has just been loaded, so the climb away from the menu is already behind us. */
	void Begin(int32 InMission, bool bFromSpace);
	virtual void Tick(float Dt) override;
	void Skip();
	/** Readies the flight's materials while the menu is up. On a first launch that takes some seconds, and the Earth would have holes in it. */
	static void Warm(UWorld* W);
	bool bWaiting = false;                             // holding a dark screen until the Earth can be drawn

	EStage Stage = EStage::Rise;
	float T = 0;                                       // seconds into this stage
	int32 Mission = 0;
	FLinearColor Cover = FLinearColor(0, 0, 0, 0);     // drawn over the picture
	FVector PinAt() const;                             // the mission on the globe
	FVector SiteAt = FVector::ZeroVector;              // the mission on the ground

private:
	UPROPERTY() TObjectPtr<ACameraActor> Cam;
	UPROPERTY() TObjectPtr<USceneComponent> Globe;
	UPROPERTY() TObjectPtr<USceneComponent> Toy;       // the aircraft as seen from space, larger than life
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Clouds;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY() TObjectPtr<USceneComponent> Cabin;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Dashes;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> ToyProps;
	FVector CamP = FVector::ZeroVector, Hover = FVector::ZeroVector, SeatFrom = FVector::ZeroVector, LookFrom = FVector::ZeroVector;
	FRotator CamR = FRotator::ZeroRotator;
	float CamFov = 62;
	double Phi = 0, Rate = 0, Took = 0, Worst = 0;
	bool bDone = false;
	float Held = 0;
	static constexpr float HoldMost = 12;

	UStaticMeshComponent* Add(USceneComponent* To, const FZvASoup& S, UMaterialInterface* Mat);
	UMaterialInstanceDynamic* Lit(const FVector& Sun, float Power, const FLinearColor& Shade);
	void BuildSpace();
	void BuildCabin();
	void BuildClouds();
	void Next(EStage S);
	void Turn(double Lat, double Lon);                 // brings a place to face the camera
	void FlyToy(double Way);                           // 0 setting out, 1 there
	void Put(const FVector& P, const FVector& At, float Fov);
	void Finish();
};
