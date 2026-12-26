#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Threading/Types/TAtomic.h"

#include <SDL3/SDL_audio.h>

// Carries a stream's samples to the device as stereo, on a side that can change while they play
class MPannedStream final
{
public: // Functions
    /** A stream for a device of Output that takes the samples of Source, which must outlive it; null when SDL cannot make it */
    [[nodiscard]] static TUniquePtr<MPannedStream> Create(SDL_AudioStream& Source, const SDL_AudioSpec& Output);

    /** Takes the stream off the device and ends it */
    ~MPannedStream();

    MPannedStream(const MPannedStream&) = delete;
    MPannedStream& operator=(const MPannedStream&) = delete;

    /** The stream that goes on the device */
    [[nodiscard]] SDL_AudioStream* GetStream() const { return Stream; }

    /** Sets the side of the samples that play from now on: -1 on the left, 0 ahead, 1 on the right */
    void SetPan(float InPan) { Pan = InPan; }

private:
    /** Constructor */
    explicit MPannedStream(SDL_AudioStream& InSource) : Source(InSource) {}

    /** Runs on the audio thread: moves ByteCount bytes from Self's source to Target, with the gain of each speaker */
    static void SDLCALL TakeSamples(void* Self, SDL_AudioStream* Target, int ByteCount, int TotalByteCount);

private: // Variables
    /** The stream that holds the samples */
    SDL_AudioStream& Source;

    /** The stream that goes on the device */
    SDL_AudioStream* Stream = nullptr;

    /** The side, which the frame writes and the audio thread reads */
    TAtomic<float> Pan = 0.0f;
};
