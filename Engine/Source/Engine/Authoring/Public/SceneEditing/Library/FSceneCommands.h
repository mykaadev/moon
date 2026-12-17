#pragma once

#include "Assets/AssetsTypes.h"
#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"

// The commands that make, open and save scenes and open prefabs for editing. Leaving a document with unsaved changes
// fails unless --discard is given
//
// Of the context it reads GetScene, which must be set, Assets, without which scene.open and prefab.edit fail,
// GetDocuments, OpenPrefab, CanEdit and OnFilesChanged
//
//     FAuthoringCommandContext Context;
//     Context.GetScene = GetOpenScene;
//     Context.Assets = &Registry;
//     FSceneCommands::Register(Commands, Context);
//     Commands.RunLine("scene.open Arena", EChangeSource::Console);
class FSceneCommands final
{
public: // Functions
    FSceneCommands() = delete;

    /** Registers the commands, working on what Context gives */
    static void Register(MCommands& Commands, const FAuthoringCommandContext& Context);

private: // Functions
    /** The file of the scene or prefab, of the type Type, that Text names */
    [[nodiscard]] static TResult<FString> FindFile(
        FStringView Text, FName Type, const FAuthoringCommandContext& Context);

    /** scene.new */
    [[nodiscard]] static TResult<FCommandResult> New(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** scene.open */
    [[nodiscard]] static TResult<FCommandResult> Open(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** scene.saveAs */
    [[nodiscard]] static TResult<FCommandResult> SaveAs(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** prefab.edit */
    [[nodiscard]] static TResult<FCommandResult> EditPrefab(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** file.saveAll */
    [[nodiscard]] static TResult<FCommandResult> SaveAll(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** Saves Document, over files that other programs changed with bForce; the instances of a prefab in the other
     *  ones of Documents follow it */
    [[nodiscard]] static TResult<int32> Save(
        class MSceneDocument& Document, const TArray<class MSceneDocument*>& Documents, bool bForce);

    /** Why Document cannot be left: it has unsaved changes and --discard is not given */
    [[nodiscard]] static TResult<void> CheckDiscard(
        class MSceneDocument& Document, const MCommandArguments& Arguments);
};
