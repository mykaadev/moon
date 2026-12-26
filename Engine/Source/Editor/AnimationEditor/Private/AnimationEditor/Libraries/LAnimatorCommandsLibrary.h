#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"

// The commands that watch and steer the Animators of a game that runs
class LAnimatorCommandsLibrary final
{
public: // Functions
    LAnimatorCommandsLibrary() = delete;

    /** The commands animation.show, animation.set, animation.go and animation.play, for the scene that Editor shows */
    [[nodiscard]] static TArray<FCommandDesc> Make(class IEditorContext& Editor);

private: // Functions
    /** The entity with an Animator that Arguments name, or the selected one */
    [[nodiscard]] static TResult<class FEntity> FindEntity(IEditorContext& Editor, const class FCommandArguments& Arguments);

    /** Says what the Animator of an entity does, and why its graph stays in its state */
    [[nodiscard]] static TResult<FCommandResult> Show(IEditorContext& Editor, const FCommandArguments& Arguments);

    /** Gives a value of a graph what a text says */
    [[nodiscard]] static TResult<FCommandResult> Set(IEditorContext& Editor, const FCommandArguments& Arguments);

    /** Makes a graph go to a state */
    [[nodiscard]] static TResult<FCommandResult> Go(IEditorContext& Editor, const FCommandArguments& Arguments);

    /** Plays a sequence on an Animator, or over a slot of its graph */
    [[nodiscard]] static TResult<FCommandResult> Play(IEditorContext& Editor, const FCommandArguments& Arguments);
};
