#pragma once

#include "CoreMinimal.h"

// A sound read into memory: its samples, ready to play any number of times at once. The asset
// manager loads each sound asset once
//
//     TResult<TSharedPtr<MSound>> Hit = Application.GetAssets().LoadSound(HitId);
//
// Owner of:   the sound's samples
// Writes:     nothing; a sound never changes after it is read
// Reads:      GetDuration
// Events:     none
// Uses:       SDL's WAV reader
// Saved:      nothing; the .wav file is the saved data
class MSound final
{
public: // Functions
    /** Reads the .wav file at Path */
    [[nodiscard]] static TResult<TUniquePtr<MSound>> Load(FStringView Path);

    /** Frees the samples */
    ~MSound();

    MSound(const MSound&) = delete;
    MSound& operator=(const MSound&) = delete;

    /** How long the sound lasts, in seconds */
    [[nodiscard]] float GetDuration() const { return Duration; }

private:
    // The audio plays the samples
    friend class MAudio;

    /** A sound of the samples Samples, ByteCount bytes long, in the format SDL names FormatCode */
    MSound(uint8* InSamples, uint32 InByteCount, int32 InFormatCode, int32 InChannels, int32 InSampleRate);

private: // Variables
    /** The samples, as the file holds them */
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
