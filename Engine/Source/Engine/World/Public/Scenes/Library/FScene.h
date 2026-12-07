#pragma once

#include "CoreMinimal.h"
#include "World/MWorld.h"

// Scenes on disk. A scene is a folder: the scene file, which is the asset that names the
// scene, and one file per authored entity in its Objects folder, named by the entity's id:
//
//     Content/Scenes/Arena/Arena.scene
//     Content/Scenes/Arena/Objects/ea3b9f24-4ea5-42b4-83fe-a34c820cba11.toml
//
// An object file holds the entity's id, name, parent and Outliner folder, then each
// registered component's values that differ from the defaults, as property text:
//
//     [Object]
//     Id = "ea3b9f24-4ea5-42b4-83fe-a34c820cba11"
//     Name = "Rock"
//     Format = 1
//     Parent = "5c1e02aa-9a1f-4c55-8f7e-0d2b6b1aa9f0"
//
//     [Components.Transform]
//     Local.Location = [0.0, 120.0, 0.0]
//
//     [Components.Sprite]
//
// A component is named by its type without the F and the word Component, so FSpriteComponent
// is Sprite. A component with only default values still has its table, which says the entity
// has it. A prefab instance is one object, its root, that names the prefab in its header as
// Prefab. Its tables hold only the values that differ from the prefab's root, and a table that
// differs in nothing is left out. The instance's other entities come from the prefab; what an
// instance changed on them is in Overrides tables, by their path in the prefab:
//
//     [Overrides.91b7e2c4-0d6f-4a3b-8e15-6c2a9f7d4b03]
//     Name = "Big Crystal"
//
//     [Overrides.91b7e2c4-0d6f-4a3b-8e15-6c2a9f7d4b03.Components.Sprite]
//     Tint = "#FF8040FF"
//
// Writing the same entity always gives the same text
//
//     TResult<int32> Loaded = FScene::Load(World, Application.GetComponentTypes(), SceneFile);
class FScene final
{
public: // Functions
    FScene() = delete;

    /** The Objects folder of the scene whose file is SceneFile */
    [[nodiscard]] static FString GetObjectsDirectory(FStringView SceneFile);

    /** The file of the object with Id in the scene SceneFile */
    [[nodiscard]] static FString GetObjectFile(FStringView SceneFile, FEntityId Id);

    /** True for a file that is an object of a scene or a prefab: a .toml file in an Objects folder beside a .scene or .prefab file */
    [[nodiscard]] static bool IsObjectFile(FStringView Path);

    /** The text of a new scene file */
    [[nodiscard]] static FString MakeSceneFileText();

    /** The object file of Entity, an entity with a lasting id. With Prefabs, an instance's root writes only what differs from its prefab, with the overrides of the instance's other entities; any other entity is written whole, as WriteEntity writes it */
    [[nodiscard]] static FString WriteObject(MEntity Entity, const class MComponentRegistry& Types, class MPrefabLibrary* Prefabs = nullptr);

    /** Entity as a plain object, with every component and no prefab: what a copy of the entity is made from */
    [[nodiscard]] static FString WriteEntity(MEntity Entity, const class MComponentRegistry& Types);

    /** The entities of World that a scene saves as objects: those with a lasting id that are not inside an instance, and the instances' roots */
    [[nodiscard]] static TArray<MEntity> GetObjectEntities(MWorld& World);

    /**
     * Copies Sources, entities that are saved as objects, into Into with new ids: a plain entity
     * with its registered parts, an instance's root as a new instance with each entity's values.
     * Parents and entity references among the copies point at the copies. Returns the copies, in
     * the order of Sources; OutIds, when given, gets each source entity's id and its copy's
     */
    static TResult<TArray<MEntity>> CopyObjects(TArrayView<const MEntity> Sources, MWorld& Into, const class MComponentRegistry& Types, class MPrefabLibrary* Prefabs, TMap<FEntityId, FEntityId>* OutIds = nullptr);

    /**
     * Makes in World the entities that Objects, texts of object files, describe, then gives them
     * their parents, which may be among them or already in World. A component that no
     * registered type has is skipped with a warning. Fails on a text that is not an object,
     * or an id that World already has. An instance's object makes the whole instance through
     * Prefabs, then gives it its own values and overrides. Returns the entities, in the order
     * of Objects: for an instance, its root
     */
    static TResult<TArray<MEntity>> ReadObjects(MWorld& World, const class MComponentRegistry& Types, TArrayView<const FString> Objects, class MPrefabLibrary* Prefabs = nullptr);

    /** Reads Objects as ReadObjects does, as new entities: each object, and each entity of an instance, gets a new id, and parents and entity references among them follow */
    static TResult<TArray<MEntity>> ReadObjectsAsNew(MWorld& World, const class MComponentRegistry& Types, TArrayView<const FString> Objects, class MPrefabLibrary* Prefabs = nullptr);

    /** The texts of the object files of the scene SceneFile, sorted by file name. Fails when the scene file is missing */
    [[nodiscard]] static TResult<TArray<FString>> ReadObjectFiles(FStringView SceneFile);

    /** Adds the entities of the scene SceneFile to World, reading prefab instances through Prefabs when given. Returns how many */
    static TResult<int32> Load(MWorld& World, const class MComponentRegistry& Types, FStringView SceneFile, class MPrefabLibrary* Prefabs = nullptr);

    /** The entity of World that holds the scene's settings, or an invalid handle */
    [[nodiscard]] static MEntity FindSettings(MWorld& World);

    /** The scene settings SettingsType of World, or its defaults when the scene has none */
    template <typename SettingsType>
    [[nodiscard]] static SettingsType GetSettings(MWorld& World)
    {
        const MEntity Settings = FindSettings(World);
        const SettingsType* const Found = Settings.IsValid() ? Settings.Find<SettingsType>() : nullptr;
        return Found != nullptr ? *Found : SettingsType{};
    }

    /** The version of the object file format that this engine writes */
    static constexpr int32 FileFormat = 1;

    /** The extension of scene files, without the dot */
    static constexpr FStringView FileExtension = "scene";

    /** The extension of object files, without the dot */
    static constexpr FStringView ObjectExtension = "toml";

private:
    /** Makes in Into the copy of Source with a new id, with a whole instance for an instance's root. Ids gets each copied entity's id and its copy's; OutMembers gets the entities whose values the copy takes */
    static TResult<MEntity> MakeCopy(MEntity Source, MWorld& Into, class MPrefabLibrary* Prefabs, TMap<FEntityId, FEntityId>& Ids, TArray<MEntity>& OutMembers);

    /** Gives To exactly the registered parts of From with From's values, name and switch; entity references to an id in Ids point at the id it maps to */
    static void CopyValues(MEntity From, MEntity To, const class MComponentRegistry& Types, const TMap<FEntityId, FEntityId>& Ids);
};
