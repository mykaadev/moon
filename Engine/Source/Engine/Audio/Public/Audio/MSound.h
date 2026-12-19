#pragma once

#include "Assets/TAssetRef.h"
#include "Audio/FAudioAssetTypes.h"
#include "CoreMinimal.h"

// A sound in memory: its samples, ready to play any number of times at once
class MSound final
{
public: // Functions
    /** Reads the sound at Path: an asset file, or a .wav or .ogg file */
    [[nodiscard]] static TResult<TUniquePtr<MSound>> Load(FStringView Path);

    /** Frees the samples */
    ~MSound();

    MSound(const MSound&) = delete;
    MSound& operator=(const MSound&) = delete;

    /** How long the sound lasts, in seconds */
    [[nodiscard]] float GetDuration() const { return Duration; }

    /** How many channels: 1 for mono, 2 for stereo */
    [[nodiscard]] int32 GetChannels() const { return Channels; }

    /** Samples per second, for each channel */
    [[nodiscard]] int32 GetSampleRate() const { return SampleRate; }

    /** The loudest sample in each of Count equal parts of the sound */
    [[nodiscard]] TArray<float> GetPeaks(int32 Count) const;

    /** The loudest sample left and right in the moment after Time, in seconds */
    [[nodiscard]] FVector2 GetLevel(float Time) const;

private:
    /** How many bytes one sample of every channel takes */
    [[nodiscard]] int32 GetFrameBytes() const;

    /** Decodes Bytes, the Ogg Vorbis file at Path, into 16-bit samples */
    [[nodiscard]] static TResult<TUniquePtr<MSound>> LoadOgg(TArrayView<const uint8> Bytes, FStringView Path);

    // The audio plays the samples
    friend class MAudio;

    /** A sound of the samples Samples, ByteCount bytes long, in the format SDL names FormatCode */
    MSound(uint8* InSamples, uint32 InByteCount, int32 InFormatCode, int32 InChannels, int32 InSampleRate);

private: // Variables
    /** The samples, as the file holds them, or decoded from it; SDL's memory */
    uint8* Samples = nullptr;

    /** How many bytes the samples take */
    uint32 ByteCount = 0;

    /** The sample format, as SDL numbers it */
    int32 FormatCode = 0;

    /** How many channels: 1 for mono, 2 for stereo */
    int32 Channels = 0;

    /** Samples per second, for each channel */
    int32 SampleRate = 0;

    /** How long the sound lasts, in seconds */
    float Duration = 0.0f;

    /** The asset it was loaded from; invalid for a sound without one */
    FAssetId Asset;
};

// A reference to a sound holds a Sound asset
template <>
struct TAssetTypeName<MSound>
{
    static constexpr FName Name = FAudioAssetTypes::Sound;
};
