#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"

// The commands about the flows of the game that plays
class LFlowCommandsLibrary final
{
public: // Functions
    LFlowCommandsLibrary() = delete;

    /** Every command, for Editor */
    [[nodiscard]] static TArray<FCommandDesc> Make(class IEditorContext& Editor);

private: // Functions
    /** The flows of the game, or why there are none */
    [[nodiscard]] static TResult<class SFlowsSubsystem*> FindFlows(IEditorContext& Editor);

    /** The run that the argument run names, or the only one there is */
    [[nodiscard]] static TResult<class MFlowRun*> FindRun(IEditorContext& Editor, const class FCommandArguments& Arguments);

    /** The commands, each as its description says */
    static TResult<FCommandResult> List(IEditorContext& Editor, const FCommandArguments& Arguments);
    static TResult<FCommandResult> Play(IEditorContext& Editor, const FCommandArguments& Arguments);
    static TResult<FCommandResult> Send(IEditorContext& Editor, const FCommandArguments& Arguments);
    static TResult<FCommandResult> Answer(IEditorContext& Editor, const FCommandArguments& Arguments);
    static TResult<FCommandResult> Skip(IEditorContext& Editor, const FCommandArguments& Arguments);
    static TResult<FCommandResult> Stop(IEditorContext& Editor, const FCommandArguments& Arguments);
};
