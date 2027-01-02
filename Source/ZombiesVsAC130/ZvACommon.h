#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "ZombiesVsAC130.h"

class UStaticMesh;
class UMaterialInterface;
class UInstancedStaticMeshComponent;

/** 1 metre in Unreal units. */
constexpr double M = 100.0;

/** Compass heading for a yaw. On this map +X is east and -Y is north. */
inline int32 ZvAHeading(double Yaw) { return ((FMath::RoundToInt32(Yaw) + 90) % 360 + 360) % 360; }

enum class EZvAWeapon : uint8 { Gun25, Gun40, Gun105, Gun30, Griffin, Hellfire, SmallGlide, SmallBomb, Mini, Flare, Gun20, Cluster, Bomblet, Napalm, Moab, Laser, Count };

/** How big a bang it makes: this picks the kind of explosion, crater and injuries. */
enum class EZvAPunch : uint8 { Small, Medium, Large };
/** Laser weapons fly to wherever the crosshair is; Fixed ones to the spot marked at release. */
enum class EZvAGuide : uint8 { None, Laser, Fixed };

struct FZvAWeaponSpec
{
	const TCHAR* Name;
	const TCHAR* Short;
	float Rpm;           // rounds per minute
	float Speed;         // muzzle velocity, cm/s
	float Fov, ZoomFov;  // degrees
	float SpreadDeg;
	float LethalRadius;  // full damage inside this, cm
	float ShockRadius;   // shockwave dies out here, cm
	float ShockSpeed;    // visible shock front speed, cm/s
	float Damage;
	float BlockRadius;   // structural damage radius, cm
	float BlockDamage;
	float Throw;         // ragdoll launch speed at the centre, cm/s
	int32 Ammo;
	EZvAPunch Punch;
	float Size;          // of the explosion, against the standard one of its kind
	float Danger;        // friendlies closer than this are at risk, cm
	EZvAGuide Guide = EZvAGuide::None;
	bool bPowered = false; // has a rocket motor
	float Interval() const { return 60.f / Rpm; }
};

const FZvAWeaponSpec& ZvASpec(EZvAWeapon W);
/** Guns whose barrels have to rest. */
inline bool ZvARunsHot(EZvAWeapon W) { return W == EZvAWeapon::Gun25 || W == EZvAWeapon::Gun20 || W == EZvAWeapon::Mini || W == EZvAWeapon::Laser; }
/** Rounds that leave with each shell that is worked out. The three miniguns fire far too many to follow every one. */
inline int32 ZvARoundsPer(EZvAWeapon W) { return W == EZvAWeapon::Mini ? 5 : W == EZvAWeapon::Gun20 ? 2 : 1; }

/** What a round does compared with the gun's standard shell. */
struct FZvAAmmoSpec
{
	const TCHAR* Short;
	const TCHAR* Name;
	float Blast;    // against people
	float Block;    // against structures
	float Crater;
	float Fire;     // seconds it leaves burning, 0 for none
	bool bPierce = false, bDelay = false, bAirburst = false;
};
/** Height a round with a proximity fuze goes off at. Cluster bombs open far higher. */
inline double ZvABurstAt(EZvAWeapon W) { return (W == EZvAWeapon::Cluster ? 45 : W == EZvAWeapon::Moab ? 14 : 9) * M; }
constexpr int32 ZvAMaxAmmo = 3;
int32 ZvAAmmoCount(EZvAWeapon W);
const FZvAAmmoSpec& ZvAAmmo(EZvAWeapon W, int32 Type);

/** Launch velocity that lands a shell on Target under gravity G (cm/s^2, negative Z). */
FVector ZvALaunchVelocity(const FVector& From, const FVector& Target, float Speed, float G);

constexpr float ZvAGravity = -980.f;
/** Collision types. The dead are not ordinary physics bodies, so heavy wreckage can hit them while crumbs and other bodies do not. */
constexpr ECollisionChannel ZvABodyChannel = ECC_Pawn;
/** Lying rubble. Only bodies and limbs feel it; shells, debris and sight lines pass as before. */
constexpr ECollisionChannel ZvARubbleChannel = ECC_Destructible;
/** -ZvASoftBodies: bodies pass through debris and rubble and limbs through walls, as they used to, to time one against the other. */
bool ZvASoftBodies();

/** Bag of flat-shaded triangles that becomes a static mesh. Winding is fixed up automatically. */
/** Landscapes. A mission names the one it is flown over. */
enum class EZvAPlace : uint8 { Town, Valley, Pass, Delta, Island, AnLoc, Panama, London, Moscow, Suburb, Capitol, Midtown, Giza, Wall, Tibet, Sydney, Seattle, Count };
/** Missions set in a real year are flown in that year's gunship. Pick: the player's choice from the hangar. See Design/ERAS.md. */
enum class EZvAPlane : uint8 { Pick, AC47, AC130A, AC130E, AC130H };
struct FZvAPlaneSpec { const TCHAR *Name, *Guns; const TCHAR* Sensors[3]; };
const FZvAPlaneSpec& ZvAPlane(EZvAPlane P);
/** Crews who watched the ground on a green low-light television. */
inline bool ZvAHasTube(EZvAPlane P) { return P == EZvAPlane::AC130E || P == EZvAPlane::AC130H; }
/** The one that is loaded. Set before the world is made. */
EZvAPlace& ZvAPlace();

struct FZvASoup
{
	struct FTri { FVector A, B, C; FLinearColor Col; };
	struct FSection { double X, CY, CZ, RY, RZ; };
	TArray<FTri> Tris;
	TFunction<FLinearColor(const FVector&)> Shade; // optional smooth colouring by position

	void Tri(const FVector& A, const FVector& B, const FVector& C, const FVector& Inside, const FLinearColor& Col);
	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Inside, const FLinearColor& Col);
	/** Corners: bottom ring 0-3, top ring 4-7, same order. */
	void Hex(const FVector (&P)[8], const FLinearColor& Col);
	void Box(const FVector& Centre, const FVector& Half, const FLinearColor& Col, const FRotator& Rot = FRotator::ZeroRotator);
	void Ico(const FVector& Centre, double Radius, int32 Subdiv, const FLinearColor& Col, double Jitter = 0.0, int32 Seed = 1);
	void Frustum(const FVector& A, const FVector& B, double RA, double RB, int32 Sides, const FLinearColor& Col);
	void Loft(const TArray<FSection>& S, int32 Sides, const FLinearColor& Col);
	/** Adds a model from Content/Data/models, made by Tools/make_props.py. Base is the colour its own shades are measured against. False if the file is missing. */
	bool Model(const TCHAR* Name, const FTransform& At = FTransform::Identity, FLinearColor* Base = nullptr);
	UStaticMesh* Build(UObject* Outer, UMaterialInterface* Mat, bool bCollision = false) const;
};

/** Pushes a changing number of coloured instances to one component every frame. */
/** What lies about in a street, a camp or a village. The first nine are drawn in ZvAStreet.cpp, the rest come from the table in ZvAThings.inl. */
enum class EZvAProp : uint8 { Mailbox, Can, Bag, Bike, Moto, Picket, Paper, Tyres, Pile,
	PhoneBox, PillarBox, Shelter, Dumpster, Drum, Crate, Stall, Jar, Cart, Hay, Pipes, Bench, Kiosk, Hedgehog, Barrier, Hydrant, Mixer, Laundry, Tent, Luggage, Cot, Count };

struct FZvAInstances
{
	static constexpr int32 Stride = 6; // r g b heat glow pattern
	UInstancedStaticMeshComponent* C = nullptr;
	TArray<FTransform> X;
	TArray<float> D;
	int32 Num = 0, Prev = 0;

	void Init(AActor* Owner, UStaticMesh* Mesh, UMaterialInterface* Mat, int32 Capacity, bool bShadow);
	void Begin() { Num = 0; }
	void Add(const FTransform& T, const FLinearColor& Col, float Heat, float Glow, float Extra = 0);
	void Flush();
	static UInstancedStaticMeshComponent* MakeComponent(AActor* Owner, UStaticMesh* Mesh, UMaterialInterface* Mat, bool bShadow, bool bCollide);
};

UMaterialInterface* ZvAMaterial(const TCHAR* Name);
UStaticMesh* ZvACube();
/** Turns a box so its thinnest side faces Up, keeping its heading. */
FQuat ZvALieFlat(const FQuat& Q, const FVector& Size, const FVector& Up);
/** Named timers, printed with the test statistics. */
/**
 * A small settings file of our own under Saved. Not through GConfig: it drops writes to a file that does not exist yet,
 * and the engine resets GameUserSettings.ini when it sees fit.
 */
struct FZvAStore
{
	static FString Path(const TCHAR* Name);
	/** -ZvASaveDir= gives a test a folder of its own. Other test runs save nothing. */
	static const FString& TestDir();
	static TMap<FString, FString> Load(const FString& File);
	static bool Save(const FString& File, const TMap<FString, FString>& Values);
};

struct FZvATimer
{
	struct FStat { double Sum = 0, Max = 0; int32 N = 0; };
	static TMap<FString, FStat>& All();
	/** What each timer has used since this was last emptied. Only kept with -ZvASlow. */
	static TMap<FString, FStat>& Lately();
	static bool Keeps();
	const TCHAR* Name; double T0;
	explicit FZvATimer(const TCHAR* In) : Name(In), T0(FPlatformTime::Seconds()) {}
	~FZvATimer() { FStat& S = All().FindOrAdd(Name); const double D = (FPlatformTime::Seconds() - T0) * 1000; S.Sum += D; S.Max = FMath::Max(S.Max, D); ++S.N; if (Keeps()) { FStat& L = Lately().FindOrAdd(Name); L.Sum += D; ++L.N; } }
};
FTransform ZvAStreak(const FVector& A, const FVector& B, float Width);
