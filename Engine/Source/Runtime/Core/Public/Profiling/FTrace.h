#pragma once

#include "Containers/TArray.h"
#include "Containers/TArrayView.h"
#include "CoreTypes.h"
#include "Strings/FStringView.h"
#include "Templates/TFunction.h"
#include "Threading/TAtomic.h"
#include "Threading/MMutex.h"

// One timed region of code in a frame
struct FTraceZone final
{
    /** The name given to ENGINE_TRACE_SCOPE. A string literal, so it lives as long as the program */
    const char* Name = nullptr;

    /** When the zone began, in nanoseconds on the trace clock */
    uint64 StartNanoseconds = 0;

    /** When the zone ended, in nanoseconds on the trace clock */
    uint64 EndNanoseconds = 0;

    /** How many zones it is inside: 0 for a top-level zone */
    int32 Depth = 0;

    /** The thread the zone ran on: 0 for the thread that marks frames, then 1, 2, ... in order of first use */
    int32 Thread = 0;
};

// A named value recorded during a frame, such as the number of sprites drawn
struct FTraceCounter final
{
    /** The name given to ENGINE_TRACE_COUNTER. A string literal */
    const char* Name = nullptr;

    /** The value */
    double Value = 0.0;
};

// The time spent in all zones of one name during a frame
struct FTraceTimer final
{
    /** The zone name */
    FStringView Name;

    /** How many zones have the name */
    int32 Count = 0;

    /** Total time inside the zones, children included, in milliseconds */
    double InclusiveMilliseconds = 0.0;

    /** Total time inside the zones, minus their child zones, in milliseconds */
    double ExclusiveMilliseconds = 0.0;

    /** The longest zone, in milliseconds */
    double MaxMilliseconds = 0.0;
};

// One recorded frame: its zones and counters
struct FTraceFrame final
{
public: // Functions
    /** The length of the frame, in milliseconds */
    [[nodiscard]] double GetMilliseconds() const;

    /** The time spent in each zone name, the slowest first */
    [[nodiscard]] TArray<FTraceTimer> ComputeTimers() const;

public: // Variables
    /** Frames counted since the program started, from 1 */
    uint64 Index = 0;

    /** When the frame began, in nanoseconds on the trace clock */
    uint64 StartNanoseconds = 0;

    /** When the frame ended, in nanoseconds on the trace clock */
    uint64 EndNanoseconds = 0;

    /** The zones, in the order they ended */
    TArray<FTraceZone> Zones;

    /** The counters, in the order they were recorded */
    TArray<FTraceCounter> Counters;
};

// Records timed zones and counters into a history of recent frames, for profilers. Like
// the log, it is one service for the whole program, safe to use from any thread. Record
// with the macros below, which Shipping builds compile out:
//
//     void MPhysics::Step()
//     {
//         ENGINE_TRACE_SCOPE("Physics.Step");      // times the rest of this scope
//         ENGINE_TRACE_COUNTER("Physics.Bodies", Bodies.Num());
//     }
//
// The application marks each frame with ENGINE_TRACE_FRAME()
class FTrace final
{
public: // Functions
    FTrace() = delete;

    /** Ends the current frame, keeps it in the history while recording, and starts the next one */
    static void BeginFrame();

    /** Starts a zone on this thread. Name must be a string literal */
    static void BeginZone(const char* Name);

    /** Ends the zone that this thread started last */
    static void EndZone();

    /** Records a value in the current frame. Name must be a string literal */
    static void Counter(const char* Name, double Value);

    /** Starts or stops keeping frames. Stopping keeps the history as it is, for looking at it */
    static void SetRecording(bool bRecording);

    /** True while frames are kept */
    [[nodiscard]] static bool IsRecording() { return bIsRecording; }

    /** Calls Visitor with the kept frames, oldest first, while no frame can be added. Visitor must not call FTrace */
    static void ReadFrames(const TFunction<void(TArrayView<const FTraceFrame>)>& Visitor);

    /** Forgets the kept frames */
    static void Clear();

    /** The trace clock, in nanoseconds */
    [[nodiscard]] static uint64 Now();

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

// Times the scope it lives in, as a zone named Name
class FTraceScope final
{
public: // Functions
    /** Constructor */
    explicit FTraceScope(const char* Name) { FTrace::BeginZone(Name); }

    /** Ends the zone */
    ~FTraceScope() { FTrace::EndZone(); }

    FTraceScope(const FTraceScope&) = delete;
    FTraceScope& operator=(const FTraceScope&) = delete;
};

#define ENGINE_TRACE_JOIN_INNER(First, Second) First##Second
#define ENGINE_TRACE_JOIN(First, Second) ENGINE_TRACE_JOIN_INNER(First, Second)

#if ENGINE_BUILD_SHIPPING
    #define ENGINE_TRACE_SCOPE(Name)
    #define ENGINE_TRACE_FRAME()
    #define ENGINE_TRACE_COUNTER(Name, Value)
#else
    /** Times the rest of the scope as a zone. Name must be a string literal */
    #define ENGINE_TRACE_SCOPE(Name) const FTraceScope ENGINE_TRACE_JOIN(TraceScope, __LINE__)(Name "")

    /** Marks the start of a frame */
    #define ENGINE_TRACE_FRAME() FTrace::BeginFrame()

    /** Records a value in the current frame. Name must be a string literal */
    #define ENGINE_TRACE_COUNTER(Name, Value) FTrace::Counter(Name "", static_cast<double>(Value))
#endif
