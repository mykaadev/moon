#pragma once

#include "Audio/Mixer/Types/FMixFrame.h"
#include "Core/Threading/Types/TAtomic.h"

// Mixes sounds into what the speakers play. The game says with Show what should play, and Mix makes the samples on the thread of the
// audio device. Neither ever waits for the other
class MSoundMixer final
{
public: // Types
    /** How far a sound is */
    struct FProgress final
    {
        /** The Serial that this is about */
        uint32 Serial = 0;

        /** Where it is, in seconds of the sound; below 0 once it is over */
        float Time = 0.0f;
    };

public: // Functions
    /** A mixer for Voices sounds at once, that makes Rate samples a second */
    MSoundMixer(int32 Voices, float InRate);

    MSoundMixer(const MSoundMixer&) = delete;
    MSoundMixer& operator=(const MSoundMixer&) = delete;

    /** The frame to fill and give to Show. It holds an older one */
    [[nodiscard]] FMixFrame& GetNext() { return Frames[Back]; }

    /** Plays what GetNext gave from the next samples on. A sound that is no longer in it falls silent first */
    void Show();

    /** True when no sound has Place, also none that still falls silent */
    [[nodiscard]] bool IsFree(int32 Place) const { return Shown[Place].Serial == 0; }

    /** How many sounds can play at once */
    [[nodiscard]] int32 GetPlaceCount() const { return Shown.Num(); }

    /** How far the sound at Place is */
    [[nodiscard]] FProgress GetProgress(int32 Place) const;

    /** Makes the next Count samples of each side, left and right in turns. On the thread of the device only */
    void Mix(float* Out, int32 Count);

    /** Samples a second */
    [[nodiscard]] float GetRate() const { return Rate; }

public: // Variables
    /** The most buses */
    static constexpr int32 MostBuses = 16;

    /** The longest way round that a bounce can take, in seconds */
    static constexpr float LongestBounce = 0.3f;

    /** The longest time after which an echo comes, in seconds */
    static constexpr float LongestEcho = 3.0f;

private: // Types
    /** How many samples are made at once */
    static constexpr int32 BlockSize = 256;

    /** Set in Shared while the frame there is new */
    static constexpr int32 NewBit = 4;

    /** A path as it is now, on its way to what it should be */
    struct FPathRun final
    {
        float Delay = 0.0f;
        float Left = 0.0f;
        float Right = 0.0f;
        float Share = 1.0f;

        /** What the filter keeps */
        float Kept[2] = {0.0f, 0.0f};
    };

    /** A sound as it plays */
    struct FVoiceRun final
    {
        uint32 Serial = 0;

        /** Where it is, in samples */
        double Position = 0.0;

        /** How many samples of silence came after its end */
        int32 Quiet = 0;

        /** How loud it is as a whole, for its start and its end */
        float Volume = 1.0f;

        /** What it played last, as long as a bounce can take; empty for one without a place */
        TArray<float> Past;
        int32 Place = 0;

        /** Its ways, and how much the room gets of it */
        FPathRun Ears[2];
        FPathRun Bounces[FMixVoice::MostBounces];
        float Room = 0.0f;
    };

    /** The samples of both sides of a block */
    struct FSides final
    {
        float Left[BlockSize];
        float Right[BlockSize];
    };

private: // Functions
    /** Adds Count samples of the sound at Place to its bus and to the room */
    void MixVoice(const FMixFrame& Frame, int32 Place, int32 Count);

    /** Reads Count samples of Voice at Run into Into; false once it is past its end */
    static bool Read(const FMixVoice& Voice, FVoiceRun& Run, float Step, int32 Count, FSides& Into);

    /** Adds to Into what comes on Path of the samples Past, which end at End, at Volume */
    void AddPath(const FMixPath& Path, FPathRun& Run, TArrayView<const float> Past, int32 End, int32 Count, bool bStarts, FSides& Into) const;

    /** Lets the room ring and the echoes come, into Master */
    void MixRoom(const FMixFrame& Frame, int32 Count);

    /** Tells the game how far the sound at Place is */
    void Report(int32 Place, uint32 Serial, float Time);

private: // Variables
    /** Samples a second */
    float Rate = 48000.0f;

    /** One frame that plays, one that the game fills, and one between them */
    FMixFrame Frames[3];
    int32 Front = 0;
    int32 Back = 1;
    TAtomic<int32> Shared = 2;

    /** The sounds that the game showed last, for those that end */
    TArray<FMixVoice> Shown;

    /** The sounds as they play */
    TArray<FVoiceRun> Runs;

    /** How far each is: its serial, and the bits of its time */
    TArray<TUniquePtr<TAtomic<uint64>>> Progress;

    /** What goes to each bus, and all of it */
    TArray<FSides> Buses;
    FSides Master;

    /** How loud each bus and all of it was at the end of the last block */
    float BusVolumes[MostBuses] = {};
    float Volume = 0.0f;

    /** What goes to the room, and what went there before, for the echoes */
    float Room[BlockSize] = {};
    TArray<float> RoomPast;
    int32 RoomPlace = 0;
    TArray<float> RoomMemory;
    FPathRun Echoes[FMixFrame::MostEchoes];
    float RoomVolume = 0.0f;

    /** How long the room still rings, in samples: without a sound for that long, it costs nothing */
    int64 RoomRings = 0;

    /** How loud it was of late, so that nothing gets louder than the speakers can play */
    float Loudest = 0.0f;
};
