#pragma once

#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"

// Shows every flow of the game over it, with the steps where each one is. The console command flows shows and hides it
class SFlowsToolSubsystem final : public SSubsystem
{
public: // Functions
#if ENGINE_BUILD_SHIPPING
    /** Adds nothing: Shipping builds have no developer tools, so no session has this one */
    static void RegisterSubsystem(class MComponentRegistry&) {}
    void Watch(const class SFlowsSubsystem&) {}
    void Leave(const SFlowsSubsystem&) {}
};
#else
    /** Registers the subsystem with Types, which the session then makes */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    void Initialize(class MSession& Session) override;

    void Deinitialize() override;

    void OnFrame(float DeltaTime) override;

    /** Shows the flows of InFlows from now on, those of the world that plays */
    void Watch(const class SFlowsSubsystem& InFlows) { Flows = &InFlows; }

    /** Forgets InFlows, whose world ends */
    void Leave(const SFlowsSubsystem& InFlows) { Flows = Flows == &InFlows ? nullptr : Flows; }

private: // Variables
    /** The flows of the world that plays; null while none does */
    const SFlowsSubsystem* Flows = nullptr;

    /** The registry that has the command; null in a session without one */
    class MCommandRegistry* Commands = nullptr;

    /** True while it shows */
    bool bShown = false;
};
#endif
