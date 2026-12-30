#include "FlowEditor/Tools/MFlowTool.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "FlowEditor/Libraries/LFlowCommandsLibrary.h"
#include "Flows/Subsystems/SFlowsSubsystem.h"
#include "Flows/Types/FFlowSettings.h"
#include "World/Objects/MWorld.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

static constexpr FLogCategory LogFlows = FLogCategory("Flows");

MFlowTool::MFlowTool(IEditorContext& InEditor)
    : MEditorTool(InEditor)
    , Editor(InEditor)
{
    for (FCommandDesc& Command : LFlowCommandsLibrary::Make(Editor))
    {
        RegisterCommand(MoveTemp(Command));
    }
    FCommandDesc From("flow.playFrom", "Play From Here");
    From.Category = "Flows";
    From.Description = "Plays the game with the flow at this step, as if all steps before it were over.";
    From.Inputs = {FCommandInput::MakeRequired("graph", "asset", "The flow"), FCommandInput::MakeRequired("node", "node id", "The step")};
    From.Menus = {"Graph.Flow.Node"};
    From.bBuiltIn = true;
    From.Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TResult<FAssetEntry> Entry = Editor.GetAuthoringContext().Assets->Resolve(Arguments.GetArgument("graph"));
        ENGINE_RETURN_IF_ERROR(Entry);
        return PlayFrom(Entry->Id, Arguments.GetArgument("node"));
    };
    RegisterCommand(MoveTemp(From));
}

TResult<FCommandResult> MFlowTool::PlayFrom(FAssetId Asset, FStringView Node)
{
    // A game that begins starts its flows itself, which can take some frames
    static constexpr int32 FramesToStart = 30;
    FramesLeft = 0;
    if (!Editor.IsPlaying())
    {
        FramesLeft = FramesToStart;
        (void)Editor.RunCommand("play.start");
    }
    if (!Editor.IsPlaying())
    {
        return MakeError("The game cannot play now.");
    }
    Pending = Asset;
    PendingNode = FString(Node);
    return FCommandResult();
}

void MFlowTool::Update()
{
    if (!Pending.IsValid())
    {
        return;
    }
    if (!Editor.IsPlaying())
    {
        Pending = FAssetId();
        return;
    }
    SFlowsSubsystem* const Flows = Editor.GetShownWorld().FindSubsystem<SFlowsSubsystem>();
    const TArray<MFlowRun*> Runs = Flows != nullptr ? Flows->GetRuns() : TArray<MFlowRun*>();
    for (int32 Index = Runs.Num() - 1; Index >= 0; --Index)
    {
        // Of several, the one that started last
        if (Runs[Index]->GetPlay().Flow != Pending || Runs[Index]->IsOver())
        {
            continue;
        }
        if (!Flows->Jump(Runs[Index]->GetId(), PendingNode))
        {
            LLogLibrary::Warning(LogFlows, "No way leads from Start to this step, so the flow began at its Start.");
        }
        Pending = FAssetId();
        return;
    }
    if (Flows == nullptr || --FramesLeft >= 0)
    {
        return;
    }

    // It is over, or nothing starts it here. The next frame finds it
    FFlowPlay Again;
    Again.Flow = Pending;
    for (const FSceneFlow& Each : LSceneLibrary::GetSettings<FFlowSettings>(Editor.GetShownWorld()).Flows)
    {
        if (Each.Flow == Pending)
        {
            Again.Entity = Each.Entity.Resolve(Editor.GetShownWorld());
        }
    }
    if (const TResult<int32> Started = Flows->Play(MoveTemp(Again)); Started.IsError())
    {
        LLogLibrary::Warning(LogFlows, "The flow cannot start: {}", Started.GetError().Message);
        Pending = FAssetId();
    }
}
