#pragma once

#include "Containers/TArray.h"
#include "Containers/TArrayView.h"
#include "Containers/TMap.h"
#include "Misc/TResult.h"
#include "CoreTypes.h"
#include "Profiling/ProfilingTypes.h"
#include "Strings/FString.h"
#include "Templates/TUniquePtr.h"

// A copy of traced frames that outlives the trace: taken from the trace's history, saved to an
// .mtrace file and opened again, here or in the standalone Insights viewer, or exported for
// Chrome's and Perfetto's trace viewers. It owns its zone and counter names
//
//     const MTraceRecording Recording = MTraceRecording::Capture();
//     Recording.Save("Saved/Traces/Hitch.mtrace");
//     TResult<MTraceRecording> Opened = MTraceRecording::Open("Saved/Traces/Hitch.mtrace");
class MTraceRecording final
{
public: // Functions
    MTraceRecording() = default;
    MTraceRecording(MTraceRecording&&) = default;
    MTraceRecording& operator=(MTraceRecording&&) = default;
    MTraceRecording(const MTraceRecording&) = delete;
    MTraceRecording& operator=(const MTraceRecording&) = delete;

    /** The frames the trace keeps now */
    [[nodiscard]] static MTraceRecording Capture();

    /** Frames as a recording, with their names copied */
    [[nodiscard]] static MTraceRecording FromFrames(TArrayView<const FTraceFrame> Frames);

    /** Reads an .mtrace file */
    [[nodiscard]] static TResult<MTraceRecording> Open(FStringView Path);

    /** Writes the recording as an .mtrace file */
    TResult<void> Save(FStringView Path) const;

    /** Writes the recording as a Chrome trace, a JSON file that chrome://tracing and Perfetto open */
    TResult<void> ExportChromeTrace(FStringView Path) const;

    /** The recording as an .mtrace file's bytes */
    [[nodiscard]] TArray<uint8> Write() const;

    /** A recording from an .mtrace file's bytes */
    [[nodiscard]] static TResult<MTraceRecording> Read(TArrayView<const uint8> Bytes);

    /** The recording as a Chrome trace's JSON text */
    [[nodiscard]] FString WriteChromeTrace() const;

    /** The frames, oldest first */
    [[nodiscard]] TArrayView<const FTraceFrame> GetFrames() const { return Frames; }

    /** The file extension, without the dot */
    static constexpr FStringView FileExtension = "mtrace";

private:
    /** Name, kept by the recording, as text that lives as long as it */
    const char* Keep(FStringView Name);

private: // Variables
    /** The names of the zones and counters; each one stays where it is as more are added */
    TArray<TUniquePtr<FString>> Names;

    /** Where each name is in Names */
    TMap<FString, int32> NameIndices;

    /** The frames, whose names point into Names */
    TArray<FTraceFrame> Frames;
};
