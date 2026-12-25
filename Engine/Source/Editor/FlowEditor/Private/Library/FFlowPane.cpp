#include "Library/FFlowPane.h"

#include "Data/FFlowPaneData.h"
#include "EditorContext/MEditorContext.h"
#include "Flows/MFlows.h"
#include "World/MWorld.h"

void FFlowPane::Update(FFlowPaneData& Data, MEditorContext& Editor)
{
    Data.Runs.SetNum(0);
    const MFlows* const Flows = Editor.IsPlaying() ? Editor.GetShownWorld().FindSubsystem<MFlows>() : nullptr;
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

MFlowRun* FFlowPane::FindRun(const FFlowPaneData& Data, MEditorContext& Editor)
{
    const MFlows* const Flows = Data.Run != 0 && Editor.IsPlaying() ? Editor.GetShownWorld().FindSubsystem<MFlows>() : nullptr;
    return Flows != nullptr ? Flows->Find(Data.Run) : nullptr;
}

void FFlowPane::Light(const FFlowPaneData& Data, MEditorContext& Editor, FGraphPicture& Picture)
{
    const MFlowRun* const Run = FindRun(Data, Editor);
    if (Run == nullptr)
    {
        return;
    }
    const MFlows* const Flows = Editor.GetShownWorld().FindSubsystem<MFlows>();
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
