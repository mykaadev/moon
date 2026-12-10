#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

// What kind of file a document is
enum class EDocumentKind : uint8
{
    Scene,  // A .scene: a level, with its World Settings
    Prefab, // A .prefab: entities that scenes place as instances
};

// What the scene commands work on, and how a tool takes part in them
struct FSceneCommandContext final
{
    /** The scene document, which scene.new, scene.open and scene.saveAs change */
    TFunction<class MSceneDocument&()> GetScene{};

    /** The assets that scene.open and prefab.edit find their scene or prefab in by name, path or id. Required: without
     *  it they fail */
    const class MAssetRegistry* Assets = nullptr;

    /** Every open document, which file.saveAll saves. Null: only the scene */
    TFunction<TArray<class MSceneDocument*>()> GetDocuments{};

    /** False while the documents must not change, such as while a game plays. Null: they always can */
    TFunction<bool()> CanEdit{};

    /** Runs after scene.saveAs made a new scene asset. May be null */
    TFunction<void()> OnSceneAdded{};

    /** Opens a prefab file, such as .../Prefabs/Ship/Ship.prefab, as a tool shows it, such as in a tab of its own. Null: prefab.edit opens
     *  it in the scene document */
    TFunction<TResult<int32>(FStringView)> OpenPrefab{};
};

// Something wrong with an entity of a scene, and the command that fixes it
struct FSceneProblem final
{
    /** The entity */
    MEntity Entity;

    /** The property or component it is about, such as "Sprite.Texture" */
    FString Path;

    /** What is wrong, for people */
    FString Message;

    /** The label of the fix, such as "Clear", or empty when there is none */
    FString FixLabel{};

    /** The command line that fixes it */
    FString FixLine{};
};
