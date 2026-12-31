#include "ZvAAudio.h"
#include "Misc/Paths.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include "Windows/HideWindowsPlatformTypes.h"
#include "Microsoft/COMPointer.h"

bool FZvAClip::LoadCompressed(const FString& Path, FZvAClip& Out)
{
	const HRESULT Com = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED); // harmless if the thread already chose a mode
	bool bOk = false;
	if (SUCCEEDED(::MFStartup(MF_VERSION, MFSTARTUP_LITE)))
	{
		TComPtr<IMFSourceReader> Reader;
		TComPtr<IMFMediaType> Want, Got;
		const DWORD Stream = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM;
		const FString Full = FPaths::ConvertRelativePathToFull(Path).Replace(TEXT("/"), TEXT("\\"));
		UINT32 Ch = 0, Rate = 0;
		if (SUCCEEDED(::MFCreateSourceReaderFromURL(*Full, nullptr, &Reader)) && SUCCEEDED(::MFCreateMediaType(&Want))
			&& SUCCEEDED(Want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) && SUCCEEDED(Want->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float))
			&& SUCCEEDED(Want->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 32)) && SUCCEEDED(Reader->SetCurrentMediaType(Stream, nullptr, Want))
			&& SUCCEEDED(Reader->GetCurrentMediaType(Stream, &Got)) && SUCCEEDED(Got->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &Ch))
			&& SUCCEEDED(Got->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &Rate)) && Ch > 0 && Rate > 0)
		{
			Out.Rate = Rate;
			TArray<float> Raw; // generated MP3s often go past full scale, so stay in float until the level is known
			for (;;)
			{
				DWORD Flags = 0;
				TComPtr<IMFSample> Sample;
				if (FAILED(Reader->ReadSample(Stream, 0, nullptr, &Flags, nullptr, &Sample)) || (Flags & MF_SOURCE_READERF_ENDOFSTREAM)) break;
				TComPtr<IMFMediaBuffer> Buffer;
				BYTE* Data = nullptr;
				DWORD Len = 0;
				if (!Sample || FAILED(Sample->ConvertToContiguousBuffer(&Buffer)) || FAILED(Buffer->Lock(&Data, nullptr, &Len))) continue;
				const float* S = (const float*)Data;
				for (DWORD i = 0; i + Ch <= Len / 4; i += Ch)
				{
					float Sum = 0;
					for (UINT32 c = 0; c < Ch; ++c) Sum += S[i + c];
					Raw.Add(Sum / Ch);
				}
				Buffer->Unlock();
			}
			float Top = 1;
			for (float V : Raw) Top = FMath::Max(Top, FMath::Abs(V));
			Out.Pcm.SetNumUninitialized(Raw.Num());
			for (int32 i = 0; i < Raw.Num(); ++i) Out.Pcm[i] = (int16)(Raw[i] / Top * 32767);
			bOk = Raw.Num() > 0;
		}
		Reader.Reset(); Want.Reset(); Got.Reset();
		::MFShutdown();
	}
	if (SUCCEEDED(Com)) ::CoUninitialize();
	return bOk;
}
#else
bool FZvAClip::LoadCompressed(const FString&, FZvAClip&) { return false; }
#endif
