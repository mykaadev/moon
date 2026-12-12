#pragma once

#include "Assets/TAssetRef.h"
#include "Audio/FAudioAssetTypes.h"
#include "CoreMinimal.h"

// A sound read into memory: its samples, ready to play any number of times at once. The audio
// loads each sound asset once
//
//     TResult<TSharedPtr<MSound>> Hit = Application.GetSubsystem<MAudio>().LoadSound(Application.GetSubsystem<MAssetRegistry>(), HitId);
class MSound final
{
public: // Functions
    /** Reads the .wav or .ogg file at Path */
    [[nodiscard]] static TResult<TUniquePtr<MSound>> Load(FStringView Path);

    /** Frees the samples */
    ~MSound();

    MSound(const MSound&) = delete;
    MSound& operator=(const MSound&) = delete;

    /** How long the sound lasts, in seconds */
    [[nodiscard]] float GetDuration() const { return Duration; }

    /** The loudest sample in each of Count equal parts of the sound, from 0 to 1, as a waveform shows it */
    [[nodiscard]] TArray<float> GetPeaks(int32 Count) const;

private:
    /** Decodes the Ogg Vorbis file at Path into 16-bit samples */
    [[nodiscard]] static TResult<TUniquePtr<MSound>> LoadOgg(FStringView Path);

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
};

// A reference to a sound holds a Sound asset
template <>
struct TAssetTypeName<MSound>
{
    static constexpr FName Name = FAudioAssetTypes::Sound;
};
