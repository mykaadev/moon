#include "Flows/Subsystems/SFlowsToolSubsystem.h"

#include "Application/Console/Objects/MConsole.h"
#include "Flows/Libraries/LFlowsViewsLibrary.h"
#include "Flows/Widgets/WFlowsViewWidget.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

/** The name of the command */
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
    Console = Session.FindSubsystem<MConsole>();
    if (Console == nullptr)
    {
        return;
    }
    FConsoleCommandDesc Show;
    Show.Name = FString(CommandName);
    Show.Description = "Show or hide every flow that runs, with the steps where it is";
    Show.Run = [this](MConsole&, TArrayView<const FString>)
    {
        bShown = !bShown;
    };
    Console->RegisterCommand(MoveTemp(Show));
}

void SFlowsToolSubsystem::Deinitialize()
{
    if (Console != nullptr)
    {
        Console->UnregisterCommand(CommandName);
        Console = nullptr;
    }
}

void SFlowsToolSubsystem::OnFrame(float)
{
    if (bShown)
    {
        WFlowsViewWidget::Draw(Flows != nullptr ? LFlowsViewsLibrary::Make(*Flows) : FFlowsView());
    }
}
