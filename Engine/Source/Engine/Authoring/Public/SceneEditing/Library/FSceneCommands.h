#pragma once

#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "SceneEditing/ScenesTypes.h"

// The document commands: scene.new, scene.open (Ctrl O), scene.saveAs, prefab.edit and file.saveAll (Ctrl S). Leaving
// a document with unsaved changes fails unless --discard is given
//
//     FSceneCommands::Register(Commands, {.GetScene = [&]() -> MSceneDocument& { return Scene; }});
//     Commands.RunLine("scene.open --scene=Scenes/Arena", EChangeSource::Console);
class FSceneCommands final
{
public: // Functions
    FSceneCommands() = delete;

    /** Registers the commands, working on what Context gives */
    static void Register(MCommands& Commands, const FSceneCommandContext& Context);

    /** Removes them */
    static void Unregister(MCommands& Commands);

private: // Functions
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

    /** Saves Document; a prefab saved while Scene is open beside it makes the scene's instances follow it */
    [[nodiscard]] static TResult<int32> Save(class MSceneDocument& Document, class MSceneDocument& Scene);

    /** Why Document cannot be left: it has unsaved changes and --discard is not given */
    [[nodiscard]] static TResult<void> CheckDiscard(
        class MSceneDocument& Document, const MCommandArguments& Arguments);
};
