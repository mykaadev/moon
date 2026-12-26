#pragma once

#include "Assets/Types/TAssetRef.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"

// A sound in memory: its samples, ready to play any number of times at once
class ASoundAsset final
{
public: // Functions
    /** Reads the sound at Path: an asset file, or a .wav or .ogg file. With Jobs, a worker decodes a long .ogg file afterwards */
    [[nodiscard]] static TResult<TUniquePtr<ASoundAsset>> Load(FStringView Path, class MJobSystem* Jobs = nullptr);

    ASoundAsset(const ASoundAsset&) = delete;
    ASoundAsset& operator=(const ASoundAsset&) = delete;

    /** How long the sound lasts, in seconds */
    [[nodiscard]] float GetDuration() const;

    /** How many channels: 1 for mono, 2 for stereo */
    [[nodiscard]] int32 GetChannels() const { return Channels; }

    /** Samples per second, for each channel */
    [[nodiscard]] int32 GetSampleRate() const { return SampleRate; }

    /** The loudest sample in each of Count equal parts of the sound; waits for a file that still decodes */
    [[nodiscard]] TArray<float> GetPeaks(int32 Count) const;

    /** The loudest sample left and right in the moment after Time, in seconds; 0 while the file still decodes */
    [[nodiscard]] FVector2 GetLevel(float Time) const;

private: // Types
    /** The samples, which a worker may still decode */
    struct FSampleData final
    {
        FSampleData() = default;
        FSampleData(const FSampleData&) = delete;
        FSampleData& operator=(const FSampleData&) = delete;

        /** Frees the samples */
        ~FSampleData();

        /** The samples, as the file holds them, or decoded from it; SDL's memory */
        uint8* Data = nullptr;

        /** How many bytes the samples take */
        uint32 ByteCount = 0;

        /** Why the file cannot be decoded, when it cannot */
        FString Error;

        /** The Ogg file, until it is decoded */
        TArray<uint8> File;
    };

private: // Functions
    /** How many bytes one sample of every channel takes */
    [[nodiscard]] int32 GetFrameBytes() const;

    /** The sound of Bytes, the Ogg Vorbis file at Path; a long one decodes on Jobs, when set */
    [[nodiscard]] static TResult<TUniquePtr<ASoundAsset>> LoadOgg(TArray<uint8> Bytes, FStringView Path, class MJobSystem* Jobs);

    /** Decodes Ogg, the file at Path that Into holds, into 16-bit samples, and closes it */
    static void DecodeOgg(struct stb_vorbis* Ogg, FStringView Path, FSampleData& Into);

    // The audio plays the samples
    friend class SAudioSubsystem;

    /** A sound of the samples InSamples, in the format SDL names InFormatCode */
    ASoundAsset(TSharedPtr<FSampleData> InSamples, int32 InFormatCode, int32 InChannels, int32 InSampleRate);

    /** True once the samples are there, or the file turned out to be damaged; no worker touches them any more */
    [[nodiscard]] bool IsDecoded() const;

    /** Why the file could not be decoded; empty when it could, or while it still decodes */
    [[nodiscard]] FStringView GetProblem() const;

private: // Variables
    /** The samples; only to be read once IsDecoded */
    TSharedPtr<FSampleData> Samples;

    /** The job that decodes the file; empty for a file that Load decoded */
    FJobHandle Decoding;

    /** Runs Decoding */
    class MJobSystem* Jobs = nullptr;

    /** How many samples of each channel the file says it has, until it is decoded */
    uint32 FileFrames = 0;

    /** The sample format, as SDL numbers it */
    int32 FormatCode = 0;

    /** How many channels: 1 for mono, 2 for stereo */
    int32 Channels = 0;

    /** Samples per second, for each channel */
    int32 SampleRate = 0;

    /** The asset it was loaded from; invalid for a sound without one */
    FAssetId Asset;
};

// A reference to a sound holds a Sound asset
template <>
struct TAssetTypeName<ASoundAsset>
{
    static constexpr FName Name = FAudioAssetTypes::Sound;
};
