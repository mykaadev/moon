#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Containers/Types/TArrayView.h"
#include "Core/Logging/Types/LoggingTypes.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"
#include "Core/Templates/Types/TFunction.h"
#include "Core/Threading/Objects/MMutex.h"
#include "Core/Threading/Types/TAtomic.h"
#include "Core/Types/CoreTypes.h"

// What a trace records, each switched on or off while running
enum class ETraceChannel : uint8
{
    Cpu,      // timed zones
    Counters, // counter values
    Log,      // log lines
    Gpu,      // GPU zones
};

// A log line written during a frame
struct FTraceMessage final
{
    /** The log category */
    FString Category;

    /** How important it is */
    ELogLevel Level = ELogLevel::Info;

    /** The text */
    FString Text;
};

// One timed region of code in a frame
struct FTraceZone final
{
public: // Functions
    /** The length of the zone, in milliseconds */
    [[nodiscard]] double GetMilliseconds() const;

public: // Variables
    /** The name given to ENGINE_TRACE_SCOPE. A string literal, so it lives as long as the program */
    const char* Name = nullptr;

    /** When the zone began, in nanoseconds on the trace clock */
    uint64 StartNanoseconds = 0;

    /** When the zone ended, in nanoseconds on the trace clock */
    uint64 EndNanoseconds = 0;

    /** How many zones it is inside: 0 for a top-level zone */
    int32 Depth = 0;

    /** The thread the zone ran on: 0 for the one that marks frames */
    int32 Thread = 0;
};

// A part of the work in a zone that the work timed itself, such as one step of a library
struct FTracePart final
{
    /** The name of its zone. A string literal */
    const char* Name = nullptr;

    /** How long it took, in milliseconds */
    float Milliseconds = 0.0f;

    /** 0 for a part of the zone, 1 for a part of the last part with 0, and so on */
    int32 Depth = 0;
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

    /** The log lines, in the order they were written */
    TArray<FTraceMessage> Messages;
};
