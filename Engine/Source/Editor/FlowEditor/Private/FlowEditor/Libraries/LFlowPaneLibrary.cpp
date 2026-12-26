#include "FlowEditor/Libraries/LFlowPaneLibrary.h"

#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "FlowEditor/Types/FFlowPaneData.h"
#include "Flows/Subsystems/SFlowsSubsystem.h"
#include "World/Objects/MWorld.h"

void LFlowPaneLibrary::Update(FFlowPaneData& Data, IEditorContext& Editor)
{
    Data.Runs.SetNum(0);
    const SFlowsSubsystem* const Flows = Editor.IsPlaying() ? Editor.GetShownWorld().FindSubsystem<SFlowsSubsystem>() : nullptr;
    if (Flows != nullptr)
    {
        for (const MFlowRun* const Run : Flows->GetRuns())
        {
            if (Run->GetPlay().Flow == Data.Asset)
            {
                Data.Runs.Add(Run->GetId());
            }
        }
    }
    if (!Data.Runs.Contains(Data.Run))
    {
        Data.Run = Data.Runs.IsEmpty() ? 0 : Data.Runs.Last();
    }
}

MFlowRun* LFlowPaneLibrary::FindRun(const FFlowPaneData& Data, IEditorContext& Editor)
{
    const SFlowsSubsystem* const Flows = Data.Run != 0 && Editor.IsPlaying() ? Editor.GetShownWorld().FindSubsystem<SFlowsSubsystem>() : nullptr;
    return Flows != nullptr ? Flows->Find(Data.Run) : nullptr;
}

void LFlowPaneLibrary::Light(const FFlowPaneData& Data, IEditorContext& Editor, FGraphPicture& Picture)
{
    const MFlowRun* const Run = FindRun(Data, Editor);
    if (Run == nullptr)
    {
        return;
    }
    const SFlowsSubsystem* const Flows = Editor.GetShownWorld().FindSubsystem<SFlowsSubsystem>();
    TArray<FString> Arrived;
    for (const FFlowNodeState& State : Run->GetNodes())
    {
        FGraphNodeView* const Box = State.bActive ? Picture.Nodes.FindByPredicate([&State](const FGraphNodeView& Each) { return Each.Id == State.Id; }) : nullptr;
        if (Box != nullptr)
        {
            Box->bLit = true;
            Box->Progress = Flows->GetProgress(Run->GetId(), State.Id);
            Arrived.Append(State.Arrived);
        }
    }
    for (FGraphLinkView& Link : Picture.Links)
    {
        Link.bLit = Link.bLit || Arrived.Contains(Link.Id);
    }
}
