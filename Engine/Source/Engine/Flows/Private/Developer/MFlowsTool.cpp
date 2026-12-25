#include "Developer/MFlowsTool.h"

#include "Components/MComponentRegistry.h"
#include "Console/MConsole.h"
#include "Developer/Library/FFlowsViews.h"
#include "Developer/UI/SFlowsView.h"
#include "World/MSession.h"

/** The name of the command */
static constexpr FStringView CommandName = "flows";

void MFlowsTool::RegisterSubsystem(MComponentRegistry& Types)
{
    // Once the game updated: the view is drawn over it
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::AfterWorld;
    Types.RegisterSubsystem<MFlowsTool>(MoveTemp(Type));
}

void MFlowsTool::Initialize(MSession& Session)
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

void MFlowsTool::Deinitialize()
{
    if (Console != nullptr)
    {
        Console->UnregisterCommand(CommandName);
        Console = nullptr;
    }
}

void MFlowsTool::OnFrame(float)
{
    if (bShown)
    {
        SFlowsView::Draw(Flows != nullptr ? FFlowsViews::Make(*Flows) : FFlowsView());
    }
}
