#pragma once

#include "Assets/Types/AssetsTypes.h"
#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"

// The commands that make, open and save scenes and open prefabs
class LSceneCommandsLibrary final
{
public: // Functions
    LSceneCommandsLibrary() = delete;

    /** Registers the commands, working on what Context gives */
    static void Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

private: // Functions
    /** The file of the scene or prefab, of the type Type, that Text names */
    [[nodiscard]] static TResult<FString> FindFile(
        FStringView Text, FName Type, const FAuthoringCommandContext& Context);

    /** scene.new */
    [[nodiscard]] static TResult<FCommandResult> New(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** scene.open */
    [[nodiscard]] static TResult<FCommandResult> Open(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** scene.saveAs */
    [[nodiscard]] static TResult<FCommandResult> SaveAs(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** prefab.edit */
    [[nodiscard]] static TResult<FCommandResult> EditPrefab(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** file.saveAll */
    [[nodiscard]] static TResult<FCommandResult> SaveAll(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** What is wrong with the entities of World, for scene.problems */
    [[nodiscard]] static TResult<FCommandResult> ListProblems(class MWorld& World, const FAuthoringCommandContext& Context);

    /** Saves Document, looking for conflicts unless bChecked or bForce; other documents' prefab instances follow */
    [[nodiscard]] static TResult<int32> Save(
        class MSceneDocument& Document, const TArray<class MSceneDocument*>& Documents, bool bForce, bool bChecked);

    /** Why Document cannot be left: it has unsaved changes and --discard is not given */
    [[nodiscard]] static TResult<void> CheckDiscard(
        class MSceneDocument& Document, const FCommandArguments& Arguments);
};
