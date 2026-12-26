#pragma once

#include "Application/Insights/Types/FInsightsData.h"
#include "Core/CoreMinimal.h"

// Insights' work: the shown trace and its sessions, the selection, and the timeline's window
class LInsightsLibrary final
{
public: // Functions
    LInsightsLibrary() = delete;

    /** Refreshes the frames, runs the live link and opens a chosen trace, at Now; returns an error once */
    [[nodiscard]] static TOptional<FString> Update(FInsightsData& Data, class MJobSystem& Jobs, double Now);

    /** Notes that the panel was drawn this frame */
    static void MarkPanelDrawn(FInsightsData& Data);

    /** This program's trace, other programs' live files as they are at Now, and the saved traces */
    [[nodiscard]] static TArray<FInsightsSession> GetSessions(const FInsightsData& Data, double Now);

    /** Shows Session */
    static TResult<void> ShowSession(FInsightsData& Data, const FInsightsSession& Session);

    /** Shows an .mtrace file: a path, or a name in the traces folder */
    static TResult<void> OpenTrace(FInsightsData& Data, FStringView Path);

    /** Shows this program's trace, following new frames */
    static void ShowLiveTrace(FInsightsData& Data);

    /** Opens the Open Trace dialog over Window, in the traces folder */
    static void OpenTraceDialog(FInsightsData& Data, class MWindow& Window);

    /** Starts or stops following new frames; for a saved file, shows this program's trace again */
    static void ToggleFollowing(FInsightsData& Data);

    /** The shown trace's name */
    [[nodiscard]] static FString GetShownName(const FInsightsData& Data);

    /** True when the shown trace gets new frames: this program's, or a live file */
    [[nodiscard]] static bool CanFollow(const FInsightsData& Data);

    /** The channels, and whether each records */
    [[nodiscard]] static TArray<FInsightsChannel> GetChannels();

    /** The folder that traces are saved in: Traces in the user's data folder */
    [[nodiscard]] static TResult<FString> GetTracesDirectory();

    /** Saves the shown frames in the traces folder, and returns the file's path */
    static TResult<FString> SaveTrace(FInsightsData& Data);

    /** Writes the shown frames as a Chrome trace in the traces folder, and returns the file's path */
    static TResult<FString> ExportTrace(FInsightsData& Data);

    /** The shown frames, oldest first */
    [[nodiscard]] static TArrayView<const FTraceFrame> GetFrames(const FInsightsData& Data);

    /** The selected frame, or the newest; null when there are no frames */
    [[nodiscard]] static const FTraceFrame* GetSelectedFrame(const FInsightsData& Data);

    /** The selected frame's place in the shown frames, or the newest's */
    [[nodiscard]] static int32 GetSelectedPlace(const FInsightsData& Data);

    /** Selects the frame with Index and stops following */
    static void SelectFrame(FInsightsData& Data, uint64 Index);

    /** Selects the next frame slower than the 60 fps budget, from the first again after the last */
    static void SelectNextHitch(FInsightsData& Data);

    /** Selects the zone at Zone in the selected frame, or none for IndexNone, and stops following */
    static void SelectZone(FInsightsData& Data, int32 Zone);

    /** Makes Name's zones stand out, or none when it already does */
    static void HighlightTimer(FInsightsData& Data, FStringView Name);

    /** Adds the timers of one frame, or of the 40 frames around it */
    static void SetTimersOverFrames(FInsightsData& Data, bool bOverFrames);

    /** Zooms the timeline by Factor around Around, in milliseconds */
    static void Zoom(FInsightsData& Data, double Factor, TOptional<double> Around = {});

    /** Shows the whole frame in the timeline */
    static void FitFrame(FInsightsData& Data);

    /** Moves the timeline's window by a third of its width, earlier for a negative Direction */
    static void Pan(FInsightsData& Data, int32 Direction);

    /** The milliseconds the timeline spans for Frame, GPU work included */
    [[nodiscard]] static double GetSpanMilliseconds(const FTraceFrame& Frame);

    /** The part of Frame the timeline shows */
    [[nodiscard]] static FInsightsWindow GetWindow(const FInsightsData& Data, const FTraceFrame& Frame);

private:
    /** The row of Channel, shown as Name, which costs little while on */
    [[nodiscard]] static FInsightsChannel MakeChannel(FStringView Name, ETraceChannel Channel);

    /** Shows Recording from Path, with nothing selected */
    static void Show(FInsightsData& Data, MTraceRecording Recording, FStringView Path, bool bLive);

    /** Takes new frames and lists the saved traces, four times a second while the panel is open */
    static void Refresh(FInsightsData& Data, double Now);

    /** Lists the trace files in the traces folder */
    static void ListSavedTraces(FInsightsData& Data);

    /** Reads this program's frames, or the shown live file when it changed, while following */
    static void TakeFrames(FInsightsData& Data);

    /** The middle of the selected zone, or of the window, in milliseconds into the frame */
    [[nodiscard]] static double GetFocus(const FInsightsData& Data, const FTraceFrame& Frame);

private: // Variables
    /** The most the timeline zooms in */
    static constexpr double MaxZoom = 64.0;
};
