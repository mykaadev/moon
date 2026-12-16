#pragma once

#include "Assets/AssetsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "SceneEditing/ScenesTypes.h"

// The commands that make, open and save scenes and open prefabs for editing. Leaving a document with unsaved changes
// fails unless --discard is given
//
//     FSceneCommands::Register(Commands, {.GetScene = [&]() -> MSceneDocument& { return Scene; }});
//     Commands.RunLine("scene.open Arena", EChangeSource::Console);
class FSceneCommands final
{
public: // Functions
    FSceneCommands() = delete;

    /** Registers the commands, working on what Context gives */
    static void Register(MCommands& Commands, const FSceneCommandContext& Context);

private: // Functions
    /** The file of the scene or prefab, of the type Type, that Text names */
    [[nodiscard]] static TResult<FString> FindFile(
        FStringView Text, FName Type, const FSceneCommandContext& Context);

    /** scene.new */
    [[nodiscard]] static TResult<FCommandResult> New(
        const MCommandArguments& Arguments, const FSceneCommandContext& Context);

    /** scene.open */
    [[nodiscard]] static TResult<FCommandResult> Open(
        const MCommandArguments& Arguments, const FSceneCommandContext& Context);

    /** scene.saveAs */
    [[nodiscard]] static TResult<FCommandResult> SaveAs(
        const MCommandArguments& Arguments, const FSceneCommandContext& Context);

    /** prefab.edit */
    [[nodiscard]] static TResult<FCommandResult> EditPrefab(
        const MCommandArguments& Arguments, const FSceneCommandContext& Context);

    /** file.saveAll */
    [[nodiscard]] static TResult<FCommandResult> SaveAll(
        const MCommandArguments& Arguments, const FSceneCommandContext& Context);

    /** Saves Document, over files that other programs changed with bForce; the instances of a prefab in the other
     *  ones of Documents follow it */
    [[nodiscard]] static TResult<int32> Save(
        class MSceneDocument& Document, const TArray<class MSceneDocument*>& Documents, bool bForce);

    /** Why Document cannot be left: it has unsaved changes and --discard is not given */
    [[nodiscard]] static TResult<void> CheckDiscard(
        class MSceneDocument& Document, const MCommandArguments& Arguments);
};
