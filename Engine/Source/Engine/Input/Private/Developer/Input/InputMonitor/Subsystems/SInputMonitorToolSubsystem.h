#pragma once

#include "Core/CoreMinimal.h"
#include "Input/InputMonitor/Types/FInputMonitorData.h"
#include "Input/InputMonitor/Widgets/WInputMonitorPanelWidget.h"
#include "World/Subsystems/SSubsystem.h"

// The Input Monitor as a session subsystem tool that adds its panel with the developer tools
class SInputMonitorToolSubsystem final : public SSubsystem
{
public: // Functions
    /** A tool that has not started */
    SInputMonitorToolSubsystem();

    SInputMonitorToolSubsystem(const SInputMonitorToolSubsystem&) = delete;
    SInputMonitorToolSubsystem& operator=(const SInputMonitorToolSubsystem&) = delete;

    /** Finds the input, and adds the panel when the session has the panels */
    void Initialize(class MSession& Session) override;

    /** Removes the panel */
    void Deinitialize() override;

    /** Keeps this frame's action events */
    void OnFrame(float DeltaTime) override;

    /** The input the panel shows */
    [[nodiscard]] class SInputSubsystem& GetInput() const { return *Input; }

    /** The newest events, to read */
    [[nodiscard]] const FInputMonitorData& GetData() const { return Data; }

private: // Variables
    /** The session's input; null while the panel is not added */
    class SInputSubsystem* Input = nullptr;

    /** The panels the panel was added to; null while it is not added */
    class MUIPanelRegistry* Panels = nullptr;

    /** The newest events; only the LInputMonitorLibrary library writes it */
    FInputMonitorData Data;

    /** Draws the panel */
    WInputMonitorPanelWidget Panel;
};
