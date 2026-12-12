#pragma once

#include "CoreMinimal.h"
#include "Developer/OutputLog/Data/FOutputLogData.h"
#include "Developer/OutputLog/MLogHistory.h"
#include "Developer/OutputLog/UI/SOutputLogPanel.h"
#include "World/MSubsystem.h"

// The Output Log as a tool: a session subsystem that keeps the newest log lines and adds its panel
// when the program shows developer tools
class MOutputLogTool final : public MSubsystem
{
public: // Functions
    /** A tool that has not started */
    MOutputLogTool();

    /** Removes the panel */
    ~MOutputLogTool() override;

    MOutputLogTool(const MOutputLogTool&) = delete;
    MOutputLogTool& operator=(const MOutputLogTool&) = delete;

    /** Starts keeping log lines and adds the panel, when the program shows developer tools */
    void Initialize(class MSession& Session) override;

    /** Removes the panel and stops keeping lines */
    void Deinitialize() override;

    /** The kept log lines; only while the panel is added */
    [[nodiscard]] MLogHistory& GetHistory() { return *History; }

    /** The filters; only the FOutputLog library writes them */
    [[nodiscard]] FOutputLogData& GetData() { return Data; }

private: // Variables
    /** The panels the panel was added to; null while it is not added */
    class MUIPanelRegistry* Panels = nullptr;

    /** The kept log lines from the start of the session; null while the panel is not added */
    TUniquePtr<MLogHistory> History;

    /** The filters */
    FOutputLogData Data;

    /** Draws the panel */
    SOutputLogPanel Panel;
};
