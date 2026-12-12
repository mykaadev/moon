#pragma once

#include "CoreMinimal.h"
#include "Developer/OutputLog/Data/FOutputLogData.h"
#include "Developer/OutputLog/Data/FOutputLogView.h"
#include "Developer/OutputLog/UI/SOutputLogPanel.h"
#include "Logging/Library/FLog.h"
#include "Threading/MMutex.h"
#include "World/MSubsystem.h"

// The Output Log as a tool: a session subsystem that keeps the newest log lines and adds its panel
// when the session has the developer tools' panels. Lines may come from any thread; the tool locks
// around every use of them
class MOutputLogTool final : public MSubsystem, public ILogListener
{
public: // Functions
    /** A tool that has not started */
    MOutputLogTool();

    MOutputLogTool(const MOutputLogTool&) = delete;
    MOutputLogTool& operator=(const MOutputLogTool&) = delete;

    /** Starts keeping log lines and adds the panel, when the session has the panels */
    void Initialize(class MSession& Session) override;

    /** Removes the panel and stops keeping lines */
    void Deinitialize() override;

    //~ Begin ILogListener
    void OnLogLine(const FLogLine& Line) override;
    //~ End ILogListener

    /** The kept lines that pass the filters */
    [[nodiscard]] FOutputLogView GetLog() const;

    /** Forgets every kept line */
    void Clear();

    /** The filters, to read */
    [[nodiscard]] const FOutputLogData& GetData() const { return Data; }

    /** The filters, for the FOutputLog library to change; the lines change only under the lock */
    [[nodiscard]] FOutputLogData& GetData() { return Data; }

private: // Variables
    /** The panels the panel was added to; null while it is not added */
    class MUIPanelRegistry* Panels = nullptr;

    /** Guards the kept lines of Data */
    mutable MMutex Mutex;

    /** The kept lines and the filters */
    FOutputLogData Data;

    /** Draws the panel */
    SOutputLogPanel Panel;
};
