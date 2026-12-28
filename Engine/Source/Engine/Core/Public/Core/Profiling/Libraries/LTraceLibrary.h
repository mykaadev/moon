#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Containers/Types/TArrayView.h"
#include "Core/Profiling/Types/ProfilingTypes.h"
#include "Core/Strings/Types/FStringView.h"
#include "Core/Templates/Types/TFunction.h"
#include "Core/Threading/Objects/MMutex.h"
#include "Core/Threading/Types/TAtomic.h"
#include "Core/Types/CoreTypes.h"

// Records timed zones and counters into a history of recent frames, for profilers
class LTraceLibrary final
{
public: // Functions
    /** The time of SomeFrames for each zone name, the longest first */
    [[nodiscard]] static TArray<FTraceTimer> ComputeTimers(TArrayView<const FTraceFrame> SomeFrames);

    /** The same for one frame */
    [[nodiscard]] static TArray<FTraceTimer> ComputeTimers(const FTraceFrame& Frame);

    LTraceLibrary() = delete;

    /** Ends the current frame, keeps it in the history while recording, and starts the next one */
    static void BeginFrame();

    /** Starts a zone on this thread. Name must be a string literal */
    static void BeginZone(const char* Name);

    /** Text as the name of zones and counters, for names that are only known at runtime. Each text is kept until the program ends */
    [[nodiscard]] static const char* KeepName(FStringView Text);

    /** Ends the zone that this thread started last */
    static void EndZone();

    /** Adds a zone for each of Parts inside the open zone of this thread. The first begins at StartNanoseconds, each other
     * one where the part before it of its depth ended */
    static void AddParts(uint64 StartNanoseconds, TArrayView<const FTracePart> Parts);

    /** Adds a zone that the GPU ran to the frame FrameIndex */
    static void AddGpuZone(uint64 FrameIndex, const char* Name, uint64 StartNanoseconds, uint64 EndNanoseconds, int32 Depth);

    /** The index of the current frame */
    [[nodiscard]] static uint64 GetFrameIndex();

    /** Records a value in the current frame. Name must be a string literal */
    static void Counter(const char* Name, double Value);

    /** Records a log line in the current frame */
    static void Message(ELogLevel Level, FStringView Category, FStringView Text);

    /** Switches the channel Channel on or off; an off channel costs one check */
    static void SetChannel(ETraceChannel Channel, bool bOn);

    /** True while the channel Channel records */
    [[nodiscard]] static bool IsChannelOn(ETraceChannel Channel) { return (ChannelMask.Load() & (1u << static_cast<uint32>(Channel))) != 0; }

    /** Starts or stops keeping frames. Stopping keeps the history as it is, for looking at it */
    static void SetRecording(bool bRecording);

    /** True while frames are kept */
    [[nodiscard]] static bool IsRecording() { return bIsRecording; }

    /** Calls Visitor with the kept frames, oldest first */
    static void ReadFrames(const TFunction<void(TArrayView<const FTraceFrame>)>& Visitor);

    /** Forgets the kept frames */
    static void Clear();

    /** The trace clock, in nanoseconds */
    [[nodiscard]] static uint64 Now();

    /** The thread number of the GPU's zones */
    static constexpr int32 GpuThread = 100;

private:
    /** The number of this thread for zones: 0 for the frame thread, then 1, 2, ... */
    [[nodiscard]] static int32 GetThreadNumber();

private: // Variables
    /** The most frames kept; older ones are dropped */
    static constexpr int32 MaxFrames = 600;

    /** The deepest nesting of zones on one thread */
    static constexpr int32 MaxDepth = 64;

    /** Guards the frames */
    static MMutex Mutex;

    /** The kept frames, oldest first */
    static TArray<FTraceFrame> Frames;

    /** The frame being recorded */
    static FTraceFrame Current;

    /** True while frames are kept */
    static TAtomic<bool> bIsRecording;

    /** One bit per channel, set while it records */
    static TAtomic<uint32> ChannelMask;

    /** The number the next new thread gets */
    static TAtomic<int32> NextThreadNumber;

    /** Names of the open zones of this thread, innermost last */
    static thread_local const char* OpenNames[MaxDepth];

    /** Start times of the open zones of this thread, innermost last */
    static thread_local uint64 OpenStarts[MaxDepth];

    /** Number of open zones of this thread */
    static thread_local int32 OpenCount;

    /** The number of this thread for zones, or -1 before its first zone */
    static thread_local int32 ThreadNumber;
};

#if ENGINE_BUILD_SHIPPING
    #define ENGINE_TRACE_FRAME()
    #define ENGINE_TRACE_COUNTER(Name, Value)
#else
    /** Marks the start of a frame */
    #define ENGINE_TRACE_FRAME() LTraceLibrary::BeginFrame()

    /** Records a value in the current frame. Name must be a string literal */
    #define ENGINE_TRACE_COUNTER(Name, Value) LTraceLibrary::Counter(Name "", static_cast<double>(Value))
#endif
