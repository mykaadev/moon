#pragma once

#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"

// The commands that watch and steer the Animators of a game that runs
class FAnimatorCommands final
{
public: // Functions
    FAnimatorCommands() = delete;

    /** The commands animation.show, animation.set, animation.go and animation.play, for the scene that Editor shows */
    [[nodiscard]] static TArray<FCommandDesc> Make(class MEditorContext& Editor);

private: // Functions
    /** The entity with an Animator that Arguments name, or the selected one */
    [[nodiscard]] static TResult<class MEntity> FindEntity(MEditorContext& Editor, const class MCommandArguments& Arguments);

    /** Says what the Animator of an entity does, and why its blueprint stays in its state */
    [[nodiscard]] static TResult<FCommandResult> Show(MEditorContext& Editor, const MCommandArguments& Arguments);

    /** Gives a value of a blueprint what a text says */
    [[nodiscard]] static TResult<FCommandResult> Set(MEditorContext& Editor, const MCommandArguments& Arguments);

    /** Makes a blueprint go to a state */
    [[nodiscard]] static TResult<FCommandResult> Go(MEditorContext& Editor, const MCommandArguments& Arguments);

    /** Plays a sequence on an Animator without a blueprint */
    [[nodiscard]] static TResult<FCommandResult> Play(MEditorContext& Editor, const MCommandArguments& Arguments);
};
