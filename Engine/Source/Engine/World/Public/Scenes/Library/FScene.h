#pragma once

#include "CoreMinimal.h"
#include "World/MWorld.h"

// Scenes on disk: a folder holding the scene file and one file per authored entity
class FScene final
{
public: // Functions
    FScene() = delete;

    /** The Objects folder of the scene whose file is SceneFile */
    [[nodiscard]] static FString GetObjectsDirectory(FStringView SceneFile);

    /** The file of the object with Id in the scene SceneFile */
    [[nodiscard]] static FString GetObjectFile(FStringView SceneFile, FEntityId Id);

    /** True for a .toml object file of a scene or prefab, in an Objects folder */
    [[nodiscard]] static bool IsObjectFile(FStringView Path);

    /** The text of a new scene file */
    [[nodiscard]] static FString MakeSceneFileText();

    /** The object file text of Entity; an instance root writes only its differences */
    [[nodiscard]] static FString WriteObject(MEntity Entity, const class MComponentRegistry& Types, class MPrefabLibrary* Prefabs = nullptr);

    /** Entity as a plain object, with every component and no prefab, to make a copy from */
    [[nodiscard]] static FString WriteEntity(MEntity Entity, const class MComponentRegistry& Types);

    /** The entities of World that a scene saves as objects */
    [[nodiscard]] static TArray<MEntity> GetObjectEntities(MWorld& World);

    /** Copies Sources into Into with new ids and returns the copies in order */
    static TResult<TArray<MEntity>> CopyObjects(TArrayView<const MEntity> Sources, MWorld& Into, const class MComponentRegistry& Types, class MPrefabLibrary* Prefabs, TMap<FEntityId, FEntityId>* OutIds = nullptr);

    /** Makes the entities that Objects describe in World, then links parents */
    static TResult<TArray<MEntity>> ReadObjects(MWorld& World, const class MComponentRegistry& Types, TArrayView<const FString> Objects, class MPrefabLibrary* Prefabs = nullptr);

    /** Gives To the registered parts, name, Outliner folder and switch of From */
    static void CopyEntity(MEntity From, MEntity To, const class MComponentRegistry& Types, const TMap<FEntityId, FEntityId>& Ids);

    /** Gives each of Copies the copy of its source's parent, when Ids maps that parent into World */
    static void LinkParents(TArrayView<const MEntity> Sources, TArrayView<const MEntity> Copies, MWorld& World, const TMap<FEntityId, FEntityId>& Ids);

    /** Reads Objects as ReadObjects does, but as new entities with new ids */
    static TResult<TArray<MEntity>> ReadObjectsAsNew(MWorld& World, const class MComponentRegistry& Types, TArrayView<const FString> Objects, class MPrefabLibrary* Prefabs = nullptr);

    /** The object files of the scene SceneFile, sorted; empty for a scene without objects */
    [[nodiscard]] static TResult<TArray<FString>> ListObjectFiles(FStringView SceneFile);

    /** The texts of the object files of the scene SceneFile, sorted by file name */
    [[nodiscard]] static TResult<TArray<FString>> ReadObjectFiles(FStringView SceneFile);

    /** Adds the entities of the scene SceneFile to World, reading instances through Prefabs */
    static TResult<int32> Load(MWorld& World, const class MComponentRegistry& Types, FStringView SceneFile, class MPrefabLibrary* Prefabs = nullptr);

    /** The entity of World that holds the scene's settings, or an invalid handle */
    [[nodiscard]] static MEntity FindSettings(MWorld& World);

    /** The scene settings SettingsType of World, or its defaults when the scene has none */
    template <typename SettingsType>
    [[nodiscard]] static SettingsType GetSettings(MWorld& World)
    {
        const MEntity Settings = FindSettings(World);
        const SettingsType* const Found = Settings.FindComponent<SettingsType>();
        return Found != nullptr ? *Found : SettingsType{};
    }

    /** The version of the object file format that this engine writes */
    static constexpr int32 FileFormat = 1;

    /** The extension of scene files, without the dot */
    static constexpr FStringView FileExtension = "scene";

    /** The extension of object files, without the dot */
    static constexpr FStringView ObjectExtension = "toml";

    /** The log category of scene reading and writing */
    static constexpr FLogCategory LogScene = FLogCategory("Scene");

private:
    /** Makes a copy of Source in Into with a new id; Ids maps copied ids */
    static TResult<MEntity> MakeCopy(MEntity Source, MWorld& Into, class MPrefabLibrary* Prefabs, TMap<FEntityId, FEntityId>& Ids, TArray<MEntity>& OutMembers);

    /** Makes the entities that Objects describe in World without parents */
    static TResult<TArray<MEntity>> ReadEntities(MWorld& World, const class MComponentRegistry& Types, TArrayView<const FString> Objects, class MPrefabLibrary* Prefabs, TArray<FString>& OutParents);
};
