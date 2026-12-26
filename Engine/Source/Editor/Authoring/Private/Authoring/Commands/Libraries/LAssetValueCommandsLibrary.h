#pragma once

#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"

// The commands that read and change the values inside asset files, each a step that undo takes back
class LAssetValueCommandsLibrary final
{
public: // Functions
    LAssetValueCommandsLibrary() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

private: // Functions
    /** asset.show */
    [[nodiscard]] static TResult<FCommandResult> Show(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.set */
    [[nodiscard]] static TResult<FCommandResult> Set(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context, class MTransactions& Transactions);

    /** asset.add */
    [[nodiscard]] static TResult<FCommandResult> Add(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context, class MTransactions& Transactions);

    /** asset.remove */
    [[nodiscard]] static TResult<FCommandResult> Remove(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context, class MTransactions& Transactions);

    /** The property that Path names in Values, which the editor may change */
    [[nodiscard]] static TResult<struct FPropertyTarget> FindEditable(const class MStructObject& Values, FStringView Path);
};
