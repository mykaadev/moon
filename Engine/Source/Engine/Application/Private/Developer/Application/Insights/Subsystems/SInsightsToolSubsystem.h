#pragma once

#include "Application/Insights/Types/FInsightsData.h"
#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"

// The Insights panel and the trace commands, added when developer tool panels are on
class SInsightsToolSubsystem final : public SSubsystem
{
public: // Functions
    /** Finds the program's objects, adds the panel and the commands, and opens the trace that -Trace names */
    void Initialize(class MSession& Session) override;

    /** Removes the panel, the commands and this program's live file */
    void Deinitialize() override;

    /** Refreshes the frames and runs the live link */
    void OnFrame(float DeltaTime) override;

private:
    /** Adds the trace.* console commands */
    void RegisterCommands();

private: // Variables
    /** The console commands' names, in the order they are added: save, open, export, live */
    static constexpr FStringView CommandNames[] = {"trace.save", "trace.open", "trace.export", "trace.live"};

    /** The panels the panel was added to; null while it is not added, when nothing uses the objects below */
    class MUIPanelRegistry* Panels = nullptr;

    /** The UI, which focuses the panel */
    class MUIContext* UI = nullptr;

    /** The console that has the commands */
    class MConsole* Console = nullptr;

    /** Writes the live file on a worker */
    class MJobSystem* Jobs = nullptr;

    /** The program's frame clock */
    const class MFrameClock* Clock = nullptr;

    /** True until the first frame focuses the panel for -Trace, over the layout that opens after the session starts */
    bool bFocusPanel = false;

    /** What Insights shows, which only the LInsightsLibrary libraries write */
    FInsightsData Data;
};
