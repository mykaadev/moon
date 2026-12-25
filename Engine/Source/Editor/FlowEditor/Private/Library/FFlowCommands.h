#pragma once

#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"

// The commands about the flows of the game that plays
class FFlowCommands final
{
public: // Functions
    FFlowCommands() = delete;

    /** Every command, for Editor */
    [[nodiscard]] static TArray<FCommandDesc> Make(class MEditorContext& Editor);

private: // Functions
    /** The flows of the game, or why there are none */
    [[nodiscard]] static TResult<class MFlows*> FindFlows(MEditorContext& Editor);

    /** The run that the argument run names, or the only one there is */
    [[nodiscard]] static TResult<class MFlowRun*> FindRun(MEditorContext& Editor, const class MCommandArguments& Arguments);

    /** The commands, each as its description says */
    static TResult<FCommandResult> List(MEditorContext& Editor, const MCommandArguments& Arguments);
    static TResult<FCommandResult> Play(MEditorContext& Editor, const MCommandArguments& Arguments);
    static TResult<FCommandResult> Send(MEditorContext& Editor, const MCommandArguments& Arguments);
    static TResult<FCommandResult> Answer(MEditorContext& Editor, const MCommandArguments& Arguments);
    static TResult<FCommandResult> Skip(MEditorContext& Editor, const MCommandArguments& Arguments);
    static TResult<FCommandResult> Stop(MEditorContext& Editor, const MCommandArguments& Arguments);
};
