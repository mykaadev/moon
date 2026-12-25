#pragma once

#include "CoreMinimal.h"
#include "World/MSubsystem.h"

// Shows every flow of the game over it, with the steps where each one is. The console command flows shows and hides it
class MFlowsTool final : public MSubsystem
{
public: // Functions
    /** Registers the subsystem with Types, which the session then makes */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    void Initialize(class MSession& Session) override;

    void Deinitialize() override;

    void OnFrame(float DeltaTime) override;

    /** Shows the flows of InFlows from now on, those of the world that plays */
    void Watch(const class MFlows& InFlows) { Flows = &InFlows; }

    /** Forgets InFlows, whose world ends */
    void Leave(const MFlows& InFlows) { Flows = Flows == &InFlows ? nullptr : Flows; }

private: // Variables
    /** The flows of the world that plays; null while none does */
    const MFlows* Flows = nullptr;

    /** The console that has the command; null in a session without one */
    class MConsole* Console = nullptr;

    /** True while it shows */
    bool bShown = false;
};
