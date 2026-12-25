#include "Library/FFlowCommands.h"

#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "EditorContext/MEditorContext.h"
#include "Flows/MFlows.h"
#include "World/MWorld.h"

TArray<FCommandDesc> FFlowCommands::Make(MEditorContext& Editor)
{
    TArray<FCommandDesc> Commands;
    const auto Add = [&Commands, &Editor](FStringView Name, FStringView Label, FStringView Description, TArray<FCommandInput> Inputs, auto Run)
    {
        FCommandDesc& Desc = Commands.Emplace(FString(Name), FString(Label));
        Desc.Category = "Flows";
        Desc.Description = FString(Description);
        Desc.Inputs = MoveTemp(Inputs);
        Desc.CanRun = [&Editor]() { return Editor.IsPlaying(); };
        Desc.RunsWhen = "while the game runs";
        Desc.bBuiltIn = true;
        Desc.Run = [&Editor, Run](const MCommandArguments& Arguments) { return Run(Editor, Arguments); };
    };
    const FCommandInput Run = FCommandInput::MakeOptional("run", "text", "The number of the run, as flow.list shows it, or the name of the entity that it is about; left out, the only one");
    Add("flow.play", "Play Flow", "Starts a flow beside those that run.",
        {FCommandInput::MakeRequired("flow", "text", "The name of the flow, its path in Content, or its id"), FCommandInput::MakeOptional("entity", "text", "The entity that it is about")}, &Play);
    Add("flow.list", "Show Flows", "Says which flows run, at which steps, what each step waits for, its answers, and the values.",
        {FCommandInput::MakeOptional("at", "text", "The name of a step, such as Delay; the command fails when no flow is there")}, &List);
    Add("flow.send", "Send Signal", "Sends a signal to every flow, as the game does.", {FCommandInput::MakeRequired("signal", "text", "The name of the signal")}, &Send);
    Add("flow.answer", "Answer Flow", "Gives a step that waits for a player an answer.", {FCommandInput::MakeRequired("answer", "text", "The text or the pin of the answer"), Run}, &Answer);
    Add("flow.skip", "Skip Flow", "Takes a flow to the next step that needs a player, as if all before were over.", {Run}, &Skip);
    Add("flow.stop", "Stop Flow", "Ends a flow where it is.", {Run}, &Stop);
    return Commands;
}

TResult<MFlows*> FFlowCommands::FindFlows(MEditorContext& Editor)
{
    MFlows* const Flows = Editor.GetShownWorld().FindSubsystem<MFlows>();
    return Flows != nullptr ? TResult<MFlows*>(Flows) : TResult<MFlows*>(MakeError("No flows run in this scene."));
}

TResult<MFlowRun*> FFlowCommands::FindRun(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MFlows*> Flows = FindFlows(Editor);
    ENGINE_RETURN_IF_ERROR(Flows);
    const FString Wanted = Arguments.GetArgumentOr("run", "");
    const TArray<MFlowRun*> Runs = (*Flows)->GetRuns();
    if (Wanted.IsEmpty() && Runs.Num() != 1)
    {
        return Runs.IsEmpty() ? MakeError("No flow runs.") : MakeError("{} flows run. Say which one with run.", Runs.Num());
    }
    if (Wanted.IsEmpty())
    {
        return Runs[0];
    }
    const int32 Number = FMath::RoundToInt(Wanted.ToFloat().Get(0.0f));
    MFlowRun* const* const Found = Runs.FindByPredicate([&Wanted, Number](const MFlowRun* Each)
    {
        return Each->GetId() == Number || (Each->GetEntity().IsValid() && Each->GetEntity().GetName() == Wanted);
    });
    return Found != nullptr ? TResult<MFlowRun*>(*Found) : TResult<MFlowRun*>(MakeError("No flow that runs is about '{}' or has this number.", Wanted));
}

TResult<FCommandResult> FFlowCommands::List(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MFlows*> Flows = FindFlows(Editor);
    ENGINE_RETURN_IF_ERROR(Flows);
    const FString Wanted = Arguments.GetArgumentOr("at", "");
    bool bFound = Wanted.IsEmpty();
    TArray<FString> Lines;
    for (const MFlowRun* const Run : (*Flows)->GetRuns())
    {
        const FString About = Run->GetEntity().IsValid() ? FString::Format(" of '{}'", Run->GetEntity().GetName()) : FString();
        Lines.Add(FString::Format("Run {}{}{}", Run->GetId(), About, Run->IsOver() ? ", over" : ""));
        for (const FFlowNodeState& State : Run->GetNodes())
        {
            if (!State.bActive)
            {
                continue;
            }
            const FString Title = Run->GetTitle(State.Id);
            const FString Waits = (*Flows)->Explain(Run->GetId(), State.Id);
            bFound = bFound || Title == Wanted || Title.StartsWith(FString::Format("{} ", Wanted));
            Lines.Add(FString::Format("  at {}{}{}", Title, Waits.IsEmpty() ? "" : ": ", Waits));
            for (const FFlowAnswer& Each : (*Flows)->GetAnswers(Run->GetId(), State.Id))
            {
                Lines.Add(FString::Format("    answer {}", Each.Text.IsEmpty() ? Each.Exit : Each.Text));
            }
        }
        for (const FNamedValue& Value : Run->GetConditionRun().Values)
        {
            Lines.Add(FString::Format("  {} = {}", Value.Name, Value.ToText()));
        }
    }
    const FString Text = Lines.IsEmpty() ? FString("No flow runs.") : FString::Join(Lines, "\n");
    return bFound ? TResult<FCommandResult>(FCommandResult(Text)) : TResult<FCommandResult>(MakeError("No flow is at {}.\n{}", Wanted, Text));
}

TResult<FCommandResult> FFlowCommands::Play(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MFlows*> Flows = FindFlows(Editor);
    ENGINE_RETURN_IF_ERROR(Flows);
    const TResult<FAssetEntry> Entry = Editor.GetAuthoringContext().Assets->Resolve(Arguments.GetArgument("flow"));
    ENGINE_RETURN_IF_ERROR(Entry);
    MEntity About;
    if (const FString Name = Arguments.GetArgumentOr("entity", ""); !Name.IsEmpty())
    {
        const TResult<MEntity> Found = FWorldCommands::FindEntity(Editor.GetShownWorld(), Name);
        ENGINE_RETURN_IF_ERROR(Found);
        About = *Found;
    }
    const TResult<int32> Run = (*Flows)->Play(Entry->Id, About);
    ENGINE_RETURN_IF_ERROR(Run);
    return FCommandResult(FString::Format("Run {}", *Run));
}

TResult<FCommandResult> FFlowCommands::Send(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MFlows*> Flows = FindFlows(Editor);
    ENGINE_RETURN_IF_ERROR(Flows);
    (*Flows)->Send(Arguments.GetArgument("signal"));
    return FCommandResult();
}

TResult<FCommandResult> FFlowCommands::Answer(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MFlowRun*> Run = FindRun(Editor, Arguments);
    ENGINE_RETURN_IF_ERROR(Run);
    MFlows& Flows = **FindFlows(Editor);
    const FString& Wanted = Arguments.GetArgument("answer");
    for (const FFlowNodeState& State : (*Run)->GetNodes())
    {
        const TArray<FFlowAnswer> Answers = State.bActive ? Flows.GetAnswers((*Run)->GetId(), State.Id) : TArray<FFlowAnswer>();
        if (const FFlowAnswer* const Found = Answers.FindByPredicate([&Wanted](const FFlowAnswer& Each) { return Each.Text == Wanted || Each.Exit == Wanted; }))
        {
            Flows.Answer((*Run)->GetId(), State.Id, Found->Exit);
            return FCommandResult();
        }
    }
    return MakeError("No step waits for the answer '{}'.", Wanted);
}

TResult<FCommandResult> FFlowCommands::Skip(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MFlowRun*> Run = FindRun(Editor, Arguments);
    ENGINE_RETURN_IF_ERROR(Run);
    return (*FindFlows(Editor))->Skip((*Run)->GetId()) ? TResult<FCommandResult>(FCommandResult()) : TResult<FCommandResult>(MakeError("Can Skip is off in this flow, or it is over."));
}

TResult<FCommandResult> FFlowCommands::Stop(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MFlowRun*> Run = FindRun(Editor, Arguments);
    ENGINE_RETURN_IF_ERROR(Run);
    (*FindFlows(Editor))->Stop((*Run)->GetId());
    return FCommandResult();
}
