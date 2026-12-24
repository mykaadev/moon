#include "Library/FAnimatorCommands.h"

#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Library/FAnimators.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "EditorContext/MEditorContext.h"
#include "World/MWorld.h"

TArray<FCommandDesc> FAnimatorCommands::Make(MEditorContext& Editor)
{
    TArray<FCommandDesc> Commands;
    const auto Add = [&Commands, &Editor](FStringView Name, FStringView Label, FStringView Description, TArray<FCommandInput> Inputs, auto Run)
    {
        FCommandDesc& Desc = Commands.Emplace(FString(Name), FString(Label));
        Desc.Category = "Animation";
        Desc.Description = FString(Description);
        Desc.Inputs = MoveTemp(Inputs);
        Desc.Inputs.Add(FWorldCommands::GetEntityInput());
        Desc.CanRun = [&Editor]() { return Editor.IsPlaying(); };
        Desc.RunsWhen = "while the game runs";
        Desc.bBuiltIn = true;
        Desc.Run = [&Editor, Run](const MCommandArguments& Arguments) { return Run(Editor, Arguments); };
    };
    Add("animation.show", "Show Animator", "Says what an Animator plays, the states and values of its blueprint, and why each arrow out of the state is not taken.", {}, &Show);
    Add("animation.set", "Set Animator Value", "Gives a value of an Animator's blueprint a new value, or turns a trigger on with true.",
        {FCommandInput::MakeRequired("name", "text", "The name of the value, such as Speed"), FCommandInput::MakeRequired("value", "text", "A number, true or false, a text, or a direction such as 1, 0")}, &Set);
    Add("animation.go", "Go to Animation State", "Makes the blueprint of an Animator go to a state, whatever its arrows say.",
        {FCommandInput::MakeRequired("state", "text", "The name of the state")}, &Go);
    Add("animation.play", "Play Sequence", "Plays a sequence on an Animator without a blueprint, from its start.",
        {FCommandInput::MakeRequired("sequence", "text", "The name of a sequence of its set")}, &Play);
    return Commands;
}

TResult<MEntity> FAnimatorCommands::FindEntity(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = FWorldCommands::GetEntity(Editor.GetShownWorld(), Arguments, [&Editor]() { return Editor.GetSelection(); });
    ENGINE_RETURN_IF_ERROR(Entity);
    if (!Entity->HasComponent<FAnimatorComponent>())
    {
        return MakeError("'{}' has no Animator.", Entity->GetName());
    }
    return Entity;
}

TResult<FCommandResult> FAnimatorCommands::Show(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = FindEntity(Editor, Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FAnimatorNow Now = FAnimators::GetNow(*Entity);
    TArray<FString> Lines;
    Lines.Add(Now.Sequence.IsEmpty() ? FString("Plays nothing") : FString::Format("Plays {}, {:.2f} of {:.2f} s, direction {}", Now.Sequence, Now.Time, Now.Length, Now.Direction));
    if (const TArray<FString> States = FAnimators::GetStates(*Entity); !States.IsEmpty())
    {
        Lines.Add(FString::Format("State {}", FString::Join(States, " > ")));
    }
    for (const FNamedValue& Value : FAnimators::GetValues(*Entity))
    {
        Lines.Add(FString::Format("{} = {}", Value.Name, Value.ToText()));
    }
    Lines.Append(FAnimators::Explain(*Entity));
    return FCommandResult(FString::Join(Lines, "\n"));
}

TResult<FCommandResult> FAnimatorCommands::Set(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = FindEntity(Editor, Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    ENGINE_RETURN_IF_ERROR(FAnimators::SetValue(*Entity, Arguments.GetArgument("name"), Arguments.GetArgument("value")));
    return FCommandResult();
}

TResult<FCommandResult> FAnimatorCommands::Go(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = FindEntity(Editor, Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FString& State = Arguments.GetArgument("state");
    return FAnimators::Go(*Entity, State) ? TResult<FCommandResult>(FCommandResult()) : MakeError("The Animator of '{}' has no blueprint with a state called {}.", Entity->GetName(), State);
}

TResult<FCommandResult> FAnimatorCommands::Play(MEditorContext& Editor, const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = FindEntity(Editor, Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    if (Entity->GetComponent<FAnimatorComponent>().Blueprint.IsValid())
    {
        return MakeError("A blueprint says what '{}' plays. animation.go changes its state.", Entity->GetName());
    }
    (void)FAnimators::Restart(*Entity, Arguments.GetArgument("sequence"));
    return FCommandResult();
}
