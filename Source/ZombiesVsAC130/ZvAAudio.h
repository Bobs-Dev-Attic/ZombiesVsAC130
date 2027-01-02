#pragma once
#include "CoreMinimal.h"
#include "Async/Future.h"
#include "UObject/Object.h"
#include "ZvAAudio.generated.h"

class UAudioComponent;
class USoundWaveProcedural;

/** Mono 16-bit sound held in memory. */
struct FZvAClip
{
	TArray<int16> Pcm;
	int32 Rate = 22050;
	float Seconds() const { return Rate > 0 ? (float)Pcm.Num() / Rate : 0.f; }
	/** Reads PCM 8/16/24/32-bit or 32-bit float WAV with any channel count. */
	static bool ParseWav(const TArray<uint8>& Bytes, FZvAClip& Out);
	/** MP3 through Windows' own decoder. */
	static bool LoadCompressed(const FString& Path, FZvAClip& Out);
	static bool Load(const FString& Path, FZvAClip& Out);
	/**
	 * Files for one Id. ComfyUI numbers its takes (<Id>_00001_.mp3), so every kept take counts, as does a plain <Id>.mp3 or .wav.
	 * Subfolders are searched too.
	 */
	static TArray<FString> FindTakes(const TArray<FString>& Files, const FString& Id);
	static TArray<FString> ListFolder(const TCHAR* Folder);
	void RadioFilter();
	/** Cuts silence off both ends and evens out the level. */
	void Tidy();
	/** Starts at the first real hit and fades out by MaxSeconds, so a pause in front or a second shot behind is not heard. */
	void Trim(float MaxSeconds, float Start = .4f);
	/** Shortens any silence longer than this. Generated speech can stop for two seconds between sentences. */
	void CapPauses(float MaxSeconds);
	/** Loudness of the loudest twentieth of a second, 0 to 1. */
	float Punch() const;
	void Gain(float K);
	/** Blends the end into the start, because MP3 pads both ends and would leave a gap in a loop. */
	void MakeLoop();
};

USTRUCT()
struct FZvAVoice
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<UAudioComponent> Comp;
	UPROPERTY() TObjectPtr<USoundWaveProcedural> Wave;
	double StopAt = 0;
	FName Loop;
	int32 Take = 0;
};

/** Plays synthesised effects, or files of the same name from Content/SFX when there are any. */
UCLASS()
class UZvAAudio : public UObject
{
	GENERATED_BODY()
public:
	/** Reads the recordings a few at a time. Call it until it returns true. */
	bool Init(UWorld* InWorld);
	/** How much of Init is done, 0 to 1. */
	float Read() const { return Jobs.Num() ? (float)JobAt / Jobs.Num() : 0.f; }
	void Tick(float Dt);
	void Play(FName Name, float Volume = 1.f, float Pitch = 1.f, float Delay = 0.f);
	/** Same, but never more often than every Gap seconds: for debris, where hundreds of pieces land at once. */
	void PlaySparse(FName Name, float Gap, float Volume, float Pitch = 1.f, float Delay = 0.f);
	bool Has(FName Name) const { return Clips.Contains(Name); }
	/** Keeps a loop running. Call it again before it lapses; when it does, the Tail sound plays. */
	void KeepLoop(FName Name, float Volume, float For, FName Tail = NAME_None);
	/** Picks one take per line and starts decoding in the background. Returns how many lines have a recording. */
	int32 PrepareVoices(const TArray<TPair<FString, bool>>& IdAndFilter);
	/** Returns the length, or 0 when nothing has been recorded for this Id. */
	float PlayVoice(const FString& Id);
	void StopVoice();
	/** After the player has changed a volume: the sounds that go on and on follow at once. */
	void ApplyVolumes();
	float Hush = 1; // the engines are not heard in space
	void Shutdown();
	TMap<FName, int32> Plays; // how often each sound has been used, for the test log
private:
	struct FJob { FName Name; FString Path; FZvAClip Clip; bool bRead = false; };
	TArray<FJob> Jobs;
	TArray<FName> Names;
	int32 JobAt = 0, NumFiles = 0;
	double ReadFrom = 0;
	struct FPending { FName Name; float Volume, Pitch, Delay; };
	UPROPERTY() TArray<FZvAVoice> Voices;
	UPROPERTY() FZvAVoice Speech;
	UPROPERTY() TArray<FZvAVoice> Loops;
	TMap<FName, FName> Tails;
	TMap<FName, TArray<FZvAClip>> Clips;
	TMap<FString, TSharedFuture<FZvAClip>> Speeches;
	TArray<FPending> Pending;
	TMap<FName, double> NextAt;
	TWeakObjectPtr<UWorld> World;
	FZvAVoice Start(const FZvAClip& Clip, float Volume, float Pitch);
	void Synth();
};
