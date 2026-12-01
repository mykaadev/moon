#pragma once

#include "CoreMinimal.h"
#include "Application/DeveloperConsole.h"
#include "Application/DeveloperInput.h"
#include "Input/Input.h"

#if !ENGINE_BUILD_SHIPPING

// The developer overlay of Debug and Development builds. A key shows or hides a menu bar
// and the panels; the engine adds the Stats, Output Log, Insights, Console Variables and
// Input panels and the console, and games add their own panels
//
// Owner of:   the recent log lines, the engine panels, the console, the Insights selection
// Writes:     Start, Stop, Update
// Reads:      nothing
// Events:     receives the log lines
// Uses:       the application, the UI layer, the log
// Saved:      nothing; the UI layer saves which panels are open
class SDeveloperTools final : public ILogListener
{
public: // Functions
    /** Tools that show and hide with InToggleKey and draw their menu bar, or that leave both to the client when it is empty; with a console that opens with InConsoleKey when it is set */
    SDeveloperTools(class MApplication& InApplication, TOptional<EKey> InToggleKey, TOptional<EKey> InConsoleKey);

    /** Checks that Stop was called */
    ~SDeveloperTools() override;

    SDeveloperTools(const SDeveloperTools&) = delete;
    SDeveloperTools& operator=(const SDeveloperTools&) = delete;

    //~ Begin ILogListener
    void OnLogLine(const FLogLine& Line) override;
    //~ End ILogListener

    /** Starts receiving log lines and adds the engine's panels */
    void Start();

    /** Stops receiving log lines and removes the engine's panels */
    void Stop();

    /** Shows or hides the overlay when the key is pressed, and draws the menu bar while it shows. The application calls it once per frame, after its client */
    void Update();

private:
    /** Draws the menu bar of the overlay */
    void DrawMenuBar();

    /** Sets Name to Value in the user's settings and saves them, so the choice lasts between runs */
    void SetUserSetting(FStringView Name, FStringView Value);

    /** Draws the Stats panel */
    void DrawStatsPanel();

    /** Draws the Log panel */
    void DrawLogPanel();

    /** Draws the Insights panel: the frame graph, the timeline of one frame and its timers */
    void DrawInsightsPanel();

    /** Draws the bars of the frame graph, and selects the frame that is clicked */
    void DrawFrameGraph(TArrayView<const float> Milliseconds, TArrayView<const uint64> Indices);

    /** Draws the zones of Frame on one row per thread and depth, and selects the zone that is clicked */
    void DrawTimeline(const struct FTraceFrame& Frame);

    /** Draws the timers of Frame, and selects the zone name that is clicked */
    void DrawTimers(const struct FTraceFrame& Frame);

    /** The color of the zones named Name, the same in every frame */
    [[nodiscard]] static FColor GetZoneColor(FStringView Name);

    /** A time for people: microseconds under one millisecond, such as "450 µs", and "1.25 ms" above */
    [[nodiscard]] static FString FormatMilliseconds(float Milliseconds);

private: // Variables
    /** The most log lines kept; older ones are dropped */
    static constexpr int32 MaxLogLines = 2000;

    /** The application, which owns this object */
    class MApplication& Application;

    /** The key that shows and hides the overlay, or empty when the client shows the panels and draws the menu bar */
    TOptional<EKey> ToggleKey;

    /** The console, its stats and the Console Variables panel */
    SDeveloperConsole Console;

    /** The Input panel */
    SDeveloperInput InputPanel;

    /** True between Start and Stop */
    bool bStarted = false;

    /** Guards LogLines, which other threads can add to */
    FMutex LogMutex;

    /** The most recent log lines, oldest first */
    TArray<FLogLine> LogLines;

    /** Text that shown log lines must contain */
    FString LogFilter;

    /** The lowest level shown: 0 for all, 1 for warnings and errors, 2 for errors */
    int32 LogLevelFilter = 0;

    /** Frames that the frame graph shows */
    static constexpr int32 GraphFrames = 240;

    /** Frame time of the top of the frame graph, in milliseconds: 30 frames per second */
    static constexpr float GraphTopMilliseconds = 30.0f;

    /** Frame time budget at 60 frames per second, in milliseconds */
    static constexpr float Budget60Milliseconds = 16.7f;

    /** Frame time budget at 120 frames per second, in milliseconds */
    static constexpr float Budget120Milliseconds = 8.3f;

    /** A zone longer than this, in milliseconds, shows its maximum in red */
    static constexpr float LongZoneMilliseconds = 4.0f;

    /** The frame that Insights shows, or 0 for the newest */
    uint64 SelectedFrameIndex = 0;

    /** The zone name that Insights highlights, or empty */
    FString SelectedZoneName;
};

#endif
