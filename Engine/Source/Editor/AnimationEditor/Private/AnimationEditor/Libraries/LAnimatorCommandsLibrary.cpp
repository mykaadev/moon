#include "AnimationEditor/Libraries/LAnimatorCommandsLibrary.h"

#include "Animation/AnimationGraphs/Components/CAnimationGraphStateComponent.h"
#include "Animation/AnimationGraphs/Libraries/LAnimationGraphStatesLibrary.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Animators/Components/CAnimatorStateComponent.h"
#include "Animation/Animators/Libraries/LAnimatorsLibrary.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "World/Objects/MWorld.h"

TArray<FCommandDesc> LAnimatorCommandsLibrary::Make(IEditorContext& Editor)
{
    TArray<FCommandDesc> Commands;
    const auto Add = [&Commands, &Editor](FStringView Name, FStringView Label, FStringView Description, TArray<FCommandInput> Inputs, auto Run)
    {
        FCommandDesc& Desc = Commands.Emplace(FString(Name), FString(Label));
        Desc.Category = "Animation";
        Desc.Description = FString(Description);
        Desc.Inputs = MoveTemp(Inputs);
        Desc.Inputs.Add(LWorldCommandsLibrary::GetEntityInput());
        Desc.CanRun = [&Editor]() { return Editor.IsPlaying(); };
        Desc.RunsWhen = "while the game runs";
        Desc.bBuiltIn = true;
        Desc.Run = [&Editor, Run](const FCommandArguments& Arguments) { return Run(Editor, Arguments); };
    };
    Add("animation.show", "Show Animator", "Says what an Animator plays, also over the slots of its graph, the states and values of its graph, and why each arrow out of the state is not taken.",
        {FCommandInput::MakeOptional("plays", "text", "A sequence; the command fails when it plays another one")}, &Show);
    Add("animation.set", "Set Animator Value", "Gives a value of an Animator's graph a new value, or turns a trigger on with true.",
        {FCommandInput::MakeRequired("name", "text", "The name of the value, such as Speed"), FCommandInput::MakeRequired("value", "text", "A number, true or false, a text, a direction such as 1, 0, or a place such as 1, 0, 90")}, &Set);
    Add("animation.go", "Go to Animation State", "Makes the graph of an Animator go to a state, whatever its arrows say.",
        {FCommandInput::MakeRequired("state", "text", "The name of the state")}, &Go);
    Add("animation.play", "Play Sequence", "Plays a sequence from its start. With an animation graph, it plays over a slot of that once.",
        {FCommandInput::MakeRequired("sequence", "text", "The name of a sequence of its set"), FCommandInput::MakeOptional("slot", "text", "The name of the slot, for a graph with named ones")}, &Play);
    return Commands;
}

TResult<FEntity> LAnimatorCommandsLibrary::FindEntity(IEditorContext& Editor, const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = LWorldCommandsLibrary::GetEntity(Editor.GetShownWorld(), Arguments, [&Editor]() { return Editor.GetSelection(); });
    ENGINE_RETURN_IF_ERROR(Entity);
    if (!Entity->HasComponent<CAnimatorComponent>())
    {
        return MakeError("'{}' has no Animator.", Entity->GetName());
    }
    return Entity;
}

TResult<FCommandResult> LAnimatorCommandsLibrary::Show(IEditorContext& Editor, const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = FindEntity(Editor, Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FAnimatorNow Now = LAnimatorsLibrary::GetNow(*Entity);
    const CAnimationGraphStateComponent* const Graph = Entity->FindComponent<CAnimationGraphStateComponent>();
    const TArray<FAnimationOver> Overs = Graph != nullptr && Graph->Program.IsValid() ? Graph->Overs : TArray<FAnimationOver>();
    const FString Wanted = Arguments.GetArgumentOr("plays", "");
    const bool bOver = Overs.ContainsByPredicate([&Wanted](const FAnimationOver& Over) { return Over.Sequence == Wanted; });
    if (!Wanted.IsEmpty() && Wanted != Now.Sequence && !bOver)
    {
        return MakeError("'{}' plays {}, not {}.", Entity->GetName(), Now.Sequence.IsEmpty() ? FString("nothing") : Now.Sequence, Wanted);
    }
    TArray<FString> Lines;
    Lines.Add(Now.Sequence.IsEmpty() ? FString("Plays nothing") : FString::Format("Plays {}, {:.2f} of {:.2f} s, direction {}", Now.Sequence, Now.Time, Now.Length, Now.Direction));
    if (const CAnimatorStateComponent* const State = Entity->FindComponent<CAnimatorStateComponent>())
    {
        for (const FAnimatorPlay& Layer : State->Layers)
        {
            Lines.Add(FString::Format("Layer {} plays {}, {:.2f} of {:.2f} s, direction {}", Layer.Layer, Layer.Play.Sequence, Layer.Play.Time, Layer.Length, Layer.Direction));
        }
    }
    for (int32 Index = 0; Index < Overs.Num(); ++Index)
    {
        if (!Overs[Index].Sequence.IsEmpty())
        {
            const FString& Slot = Graph->Program->Slots[Index];
            Lines.Add(FString::Format("Slot{}{} plays {}", Slot.IsEmpty() ? "" : " ", Slot, Overs[Index].Sequence));
        }
    }
    if (const FString States = Graph != nullptr && Graph->Program.IsValid() ? LAnimationGraphStatesLibrary::GetStateText(*Graph) : FString(); !States.IsEmpty())
    {
        Lines.Add(FString::Format("State {}", States));
    }
    for (const FNamedValue& Value : LAnimatorsLibrary::GetValues(*Entity))
    {
        Lines.Add(FString::Format("{} = {}", Value.Name, Value.ToText()));
    }
    Lines.Append(LAnimatorsLibrary::Explain(*Entity));
    return FCommandResult(FString::Join(Lines, "\n"));
}

TResult<FCommandResult> LAnimatorCommandsLibrary::Set(IEditorContext& Editor, const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = FindEntity(Editor, Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    ENGINE_RETURN_IF_ERROR(LAnimatorsLibrary::SetValue(*Entity, Arguments.GetArgument("name"), Arguments.GetArgument("value")));
    return FCommandResult();
}

TResult<FCommandResult> LAnimatorCommandsLibrary::Go(IEditorContext& Editor, const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = FindEntity(Editor, Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FString& State = Arguments.GetArgument("state");
    return LAnimatorsLibrary::Go(*Entity, State) ? TResult<FCommandResult>(FCommandResult()) : MakeError("The Animator of '{}' has no graph with a state called {}.", Entity->GetName(), State);
}

TResult<FCommandResult> LAnimatorCommandsLibrary::Play(IEditorContext& Editor, const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = FindEntity(Editor, Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FString& Sequence = Arguments.GetArgument("sequence");
    if (!Entity->GetComponent<CAnimatorComponent>().Graph.IsValid())
    {
        (void)LAnimatorsLibrary::Restart(*Entity, Sequence);
        return FCommandResult();
    }
    FPlayOver How;
    How.Slot = Arguments.GetArgumentOr("slot", "");
    if (!LAnimatorsLibrary::PlayOver(*Entity, Sequence, How))
    {
        return How.Slot.IsEmpty() ? MakeError("The graph of '{}' has no Slot without a name, or its set has no sequence {}.", Entity->GetName(), Sequence)
                                  : MakeError("The graph of '{}' has no Slot named {}, or its set has no sequence {}.", Entity->GetName(), How.Slot, Sequence);
    }
    return FCommandResult();
}
