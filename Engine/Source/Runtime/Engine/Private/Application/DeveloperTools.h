#pragma once

#include "CoreMinimal.h"
#include "Input/Input.h"

#if !ENGINE_BUILD_SHIPPING

// The developer overlay of Debug and Development builds. A key shows or hides a menu bar
// and the panels; the engine adds a Stats panel and a Log panel, and games add their own
//
// Owner of:   the recent log lines, the Stats and Log panels
// Writes:     Start, Stop, Update
// Reads:      nothing
// Events:     receives the log lines
// Uses:       the application, the UI layer, the log
// Saved:      nothing; the UI layer saves which panels are open
class MDeveloperTools final : public ILogListener
{
public: // Functions
    /** Constructor */
    MDeveloperTools(class MApplication& InApplication, EKey InToggleKey);

    /** Checks that Stop was called */
    ~MDeveloperTools() override;

    MDeveloperTools(const MDeveloperTools&) = delete;
    MDeveloperTools& operator=(const MDeveloperTools&) = delete;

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

    /** Draws the Stats panel */
    void DrawStatsPanel();

    /** Draws the Log panel */
    void DrawLogPanel();

private: // Variables
    /** The most log lines kept; older ones are dropped */
    static constexpr int32 MaxLogLines = 2000;

    /** The application, which owns this object */
    class MApplication& Application;

    /** The key that shows and hides the overlay */
    EKey ToggleKey;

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
};

#endif
