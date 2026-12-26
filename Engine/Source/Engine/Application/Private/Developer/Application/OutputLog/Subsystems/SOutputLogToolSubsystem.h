#pragma once

#include "Application/OutputLog/Types/FOutputLogData.h"
#include "Application/OutputLog/Types/FOutputLogView.h"
#include "Application/OutputLog/Widgets/WOutputLogPanelWidget.h"
#include "Core/CoreMinimal.h"
#include "Core/Logging/Libraries/LLogLibrary.h"
#include "Core/Threading/Objects/MMutex.h"
#include "World/Subsystems/SSubsystem.h"

// A session subsystem keeping the newest log lines under a lock, as any thread may log
class SOutputLogToolSubsystem final : public SSubsystem, public ILogListener
{
public: // Functions
    /** A tool that has not started */
    SOutputLogToolSubsystem();

    SOutputLogToolSubsystem(const SOutputLogToolSubsystem&) = delete;
    SOutputLogToolSubsystem& operator=(const SOutputLogToolSubsystem&) = delete;

    /** Starts keeping log lines and adds the panel and log.list, when the session has the panels */
    void Initialize(class MSession& Session) override;

    /** Removes the panel and the command, and stops keeping lines */
    void Deinitialize() override;

    //~ Begin ILogListener
    void OnLogLine(const FLogLine& Line) override;
    //~ End ILogListener

    /** Of the kept lines that pass the filters, Count from the row First on, and the taller ones that reach these or the end */
    [[nodiscard]] FOutputLogView GetLog(int32 First, int32 Count) const;

    /** How many lines pass the filters, and how many are kept */
    [[nodiscard]] FString GetCountText() const;

    /** Sets the text filter */
    void SetFilter(FStringView Filter);

    /** Sets the level filter: 0 all, 1 warnings and errors, 2 errors */
    void SetLevel(int32 Level);

    /** Forgets every kept line */
    void Clear();

    /** The filters, to read; the lines are only read under the lock */
    [[nodiscard]] const FOutputLogData& GetData() const { return Data; }

private: // Functions
    /** Registers log.list */
    void RegisterCommands();

    /** log.list */
    [[nodiscard]] TResult<struct FCommandResult> ListLines(const class FCommandArguments& Arguments) const;

private: // Variables
    /** The panels the panel was added to; null while it is not added */
    class MUIPanelRegistry* Panels = nullptr;

    /** The commands that log.list was added to, or null */
    class MCommandRegistry* Commands = nullptr;

    /** Guards Data; the filters change only on the main thread, which may read them without it */
    mutable MMutex Mutex;

    /** The kept lines and the filters */
    FOutputLogData Data;

    /** Draws the panel */
    WOutputLogPanelWidget Panel;
};
