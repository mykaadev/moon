#include "Flows/Subsystems/SFlowsToolSubsystem.h"

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Flows/Libraries/LFlowsViewsLibrary.h"
#include "Flows/Widgets/WFlowsViewWidget.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

/** The id of the command */
static constexpr FStringView CommandName = "flows";

void SFlowsToolSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    // Once the game updated: the view is drawn over it
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::AfterWorld;
    Types.RegisterSubsystem<SFlowsToolSubsystem>(MoveTemp(Type));
}

void SFlowsToolSubsystem::Initialize(MSession& Session)
{
    Commands = Session.FindSubsystem<MCommandRegistry>();
    if (Commands == nullptr)
    {
        return;
    }
    FCommandDesc Show(CommandName, "Show Flows");
    Show.Category = "Debug";
    Show.Description = "Shows or hides every flow that runs, with the steps where it is.";
    Show.Run = [this](const FCommandArguments&)
    {
        bShown = !bShown;
        return FCommandResult();
    };
    Commands->Register(MoveTemp(Show));
}

void SFlowsToolSubsystem::Deinitialize()
{
    if (Commands != nullptr)
    {
        Commands->Unregister(CommandName);
        Commands = nullptr;
    }
}

void SFlowsToolSubsystem::OnFrame(float)
{
    if (bShown)
    {
        WFlowsViewWidget::Draw(Flows != nullptr ? LFlowsViewsLibrary::Make(*Flows) : FFlowsView());
    }
}
