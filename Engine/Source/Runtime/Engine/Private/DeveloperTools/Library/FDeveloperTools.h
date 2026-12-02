#pragma once

#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperToolsData.h"

#if !ENGINE_BUILD_SHIPPING

// The developer overlay's work: showing and hiding it, the Stats panel's rows, the Output Log's
// filtering, and Insights: recording, choosing a frame or a zone, and finding hitches
class FDeveloperTools final
{
public: // Functions
    FDeveloperTools() = delete;

    /** Shows or hides the overlay's panels when its key was pressed this frame */
    static void Update(FDeveloperToolsData& Data, class MApplication& Application);

    /** True while the overlay's menu bar shows */
    [[nodiscard]] static bool IsMenuBarShown(const FDeveloperToolsData& Data, class MApplication& Application);

    /** The Stats panel's rows */
    [[nodiscard]] static TArray<FStatRow> GetStats(class MApplication& Application);

    /** The Output Log's lines through the filters */
    [[nodiscard]] static FLogView GetLog(const FDeveloperToolsData& Data, const class MLogHistory& History);

    /** Sets the Output Log's text filter, and its level filter */
    static void SetLogFilter(FDeveloperToolsData& Data, FStringView Filter);
    static void SetLogLevel(FDeveloperToolsData& Data, int32 Level);

    /** Forgets the kept log lines */
    static void ClearLog(class MLogHistory& History);

    /** The newest frames and the selected one */
    [[nodiscard]] static FInsightsView GetInsights(const FDeveloperToolsData& Data);

    /** Stops keeping frames, so they can be looked at, or starts again with the newest */
    static void ToggleRecording(FDeveloperToolsData& Data);

    /** The folder that traces are saved in: Traces in the user's data folder */
    [[nodiscard]] static TResult<FString> GetTracesDirectory();

    /** The .mtrace files in the traces folder, by name, last in name order first */
    [[nodiscard]] static TArray<FString> ListSavedTraces();

    /** Saves the shown frames, the opened trace's or the live trace's, as an .mtrace file in the traces folder; returns its path */
    static TResult<FString> SaveTrace(const FDeveloperToolsData& Data);

    /** Exports the shown frames as a Chrome trace, a JSON file beside where they are saved; returns its path */
    static TResult<FString> ExportTrace(const FDeveloperToolsData& Data);

    /** Shows the trace in the file Path, a full path or a name in the traces folder, instead of the live trace */
    static TResult<void> OpenTrace(FDeveloperToolsData& Data, FStringView Path);

    /** Shows the live trace again */
    static void ShowLiveTrace(FDeveloperToolsData& Data);

    /** Selects the frame Index, and stops keeping frames */
    static void SelectFrame(FDeveloperToolsData& Data, uint64 Index);

    /** Selects the next frame slower than the 60 fps budget after the selected one, or the first */
    static void SelectNextHitch(FDeveloperToolsData& Data, const FInsightsView& View);

    /** Selects the frame Step places after the selected one in the graph, such as -1 for the one before; it stops at the ends */
    static void SelectNearbyFrame(FDeveloperToolsData& Data, const FInsightsView& View, int32 Step);

    /** Highlights the zone Name, or stops highlighting it when it already is; empty highlights none */
    static void ToggleZone(FDeveloperToolsData& Data, FStringView Name);

    /** How fast a frame of Milliseconds was */
    [[nodiscard]] static EFrameSpeed GetFrameSpeed(float Milliseconds);

    /** A time for people: microseconds under a millisecond, else milliseconds */
    [[nodiscard]] static FString FormatMilliseconds(float Milliseconds);

    /** The color of a zone, the same for every frame */
    [[nodiscard]] static FColor GetZoneColor(FStringView Name);

public: // Variables
    /** How many frames the graph shows, and the time at its top */
    static constexpr int32 GraphFrames = 240;
    static constexpr float GraphTopMilliseconds = 30.0f;

    /** The frame budgets of 60 and 120 frames per second */
    static constexpr float Budget60Milliseconds = 16.7f;
    static constexpr float Budget120Milliseconds = 8.3f;

    /** A zone longer than this stands out in the timers */
    static constexpr float LongZoneMilliseconds = 4.0f;
};

#endif
