#pragma once

#include "CoreMinimal.h"
#include "Developer/InputMonitor/Data/FInputMonitorData.h"
#include "Developer/InputMonitor/UI/SInputMonitorPanel.h"
#include "World/MSubsystem.h"

// The Input Monitor as a tool: a session subsystem that keeps the newest action events of the
// input each frame, and adds its panel when the program has panels
class MInputMonitorTool final : public MSubsystem
{
public: // Functions
    /** A tool that has not started */
    MInputMonitorTool();

    /** Removes the panel */
    ~MInputMonitorTool() override;

    MInputMonitorTool(const MInputMonitorTool&) = delete;
    MInputMonitorTool& operator=(const MInputMonitorTool&) = delete;

    /** Finds the input, and adds the panel when the session has the panels */
    void Initialize(class MSession& Session) override;

    /** Removes the panel */
    void Deinitialize() override;

    /** Keeps this frame's action events */
    void OnFrame(float DeltaTime) override;

    /** The input the panel shows */
    [[nodiscard]] class MInput& GetInput() const { return *Input; }

    /** The newest events, to read */
    [[nodiscard]] const FInputMonitorData& GetData() const { return Data; }

private: // Variables
    /** The session's input; null before Initialize or when the session has none */
    class MInput* Input = nullptr;

    /** The panels the panel was added to; null while it is not added */
    class MUIPanelRegistry* Panels = nullptr;

    /** The newest events; only the FInputMonitor library writes it */
    FInputMonitorData Data;

    /** Draws the panel */
    SInputMonitorPanel Panel;
};
