#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"

// The commands that read and change the values inside asset files, each a step that undo takes back
class FAssetValueCommands final
{
public: // Functions
    FAssetValueCommands() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommands& Commands, const FAuthoringCommandContext& Context);

private: // Functions
    /** asset.show */
    [[nodiscard]] static TResult<FCommandResult> Show(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.set */
    [[nodiscard]] static TResult<FCommandResult> Set(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context, class MTransactions& Transactions);

    /** asset.add */
    [[nodiscard]] static TResult<FCommandResult> Add(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context, class MTransactions& Transactions);

    /** asset.remove */
    [[nodiscard]] static TResult<FCommandResult> Remove(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context, class MTransactions& Transactions);

    /** The property that Path names in Values, which the editor may change */
    [[nodiscard]] static TResult<struct FPropertyTarget> FindEditable(const class MStructObject& Values, FStringView Path);
};
