#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Objects/MWorld.h"

// Scenes on disk: an asset file, and each authored entity in Content/<scene id>/__Entities__/<entity id>.entity
class LSceneLibrary final
{
public: // Functions
    LSceneLibrary() = delete;

    /** True for the types whose data is objects: scenes and prefabs */
    [[nodiscard]] static bool HoldsObjects(FName Type);

    /** The first line of a new scene's data */
    [[nodiscard]] static FString MakeSceneFileText();

    /** The folder of the entity files of the scene or prefab Id, in the content folder ContentRoot */
    [[nodiscard]] static FString GetEntitiesDirectory(FStringView ContentRoot, const FAssetId& Id);

    /** The folder of the entity files of the scene or prefab Entry */
    [[nodiscard]] static FString GetEntitiesDirectory(const class MAssetRegistry& Assets, const struct FAssetEntry& Entry);

    /** The entity file of the entity Id in Directory */
    [[nodiscard]] static FString GetEntityFile(FStringView Directory, FEntityId Id);

    /** True when Path is an entity file */
    [[nodiscard]] static bool IsEntityFile(FStringView Path);

    /** The scene or prefab whose entity files hold Path; invalid for another file */
    [[nodiscard]] static FAssetId GetOwner(FStringView Path);

    /** Object with line breaks as one \n and one at its end, as files compare it */
    [[nodiscard]] static FString Tidy(FStringView Object);

    /** The id that the text of an object names; empty when it names none */
    [[nodiscard]] static FString GetObjectId(FStringView Object);

    /** Writes a new scene or prefab of Type at Path with Objects in ContentRoot, keeping Id when it is valid; its id */
    static TResult<FAssetId> CreateFile(FStringView Path, FName Type, FStringView ContentRoot, TArrayView<const FString> Objects, FAssetId Id = FAssetId());

    /** Makes the entity files of Directory Objects, one per object, and deletes the others */
    static TResult<void> WriteObjects(FStringView Directory, TArrayView<const FString> Objects);

    /** The object file text of Entity; an instance root writes only its differences */
    [[nodiscard]] static FString WriteObject(FEntity Entity, const class MComponentRegistry& Types, class SPrefabLibrarySubsystem* Prefabs = nullptr);

    /** Entity as a plain object, with every component and no prefab, to make a copy from */
    [[nodiscard]] static FString WriteEntity(FEntity Entity, const class MComponentRegistry& Types);

    /** The entities of World that a scene saves as objects */
    [[nodiscard]] static TArray<FEntity> GetObjectEntities(MWorld& World);

    /** Copies Sources into Into with new ids and returns the copies in order */
    static TResult<TArray<FEntity>> CopyObjects(TArrayView<const FEntity> Sources, MWorld& Into, const class MComponentRegistry& Types, class SPrefabLibrarySubsystem* Prefabs, TMap<FEntityId, FEntityId>* OutIds = nullptr);

    /** Makes the entities that Objects describe in World, then links parents */
    static TResult<TArray<FEntity>> ReadObjects(MWorld& World, const class MComponentRegistry& Types, TArrayView<const FString> Objects, class SPrefabLibrarySubsystem* Prefabs = nullptr);

    /** Gives To the registered parts, name, Outliner folder and switch of From */
    static void CopyEntity(FEntity From, FEntity To, const class MComponentRegistry& Types, const TMap<FEntityId, FEntityId>& Ids);

    /** Gives each of Copies the copy of its source's parent, when Ids maps that parent into World */
    static void LinkParents(TArrayView<const FEntity> Sources, TArrayView<const FEntity> Copies, MWorld& World, const TMap<FEntityId, FEntityId>& Ids);

    /** Reads Objects as ReadObjects does, but as new entities with new ids */
    static TResult<TArray<FEntity>> ReadObjectsAsNew(MWorld& World, const class MComponentRegistry& Types, TArrayView<const FString> Objects, class SPrefabLibrarySubsystem* Prefabs = nullptr);

    /** The entity files in Directory, in the order of their ids; none when it is not there */
    [[nodiscard]] static TResult<TArray<FString>> FindEntityFiles(FStringView Directory);

    /** The texts of the entity files in Directory, in the same order, read on the threads of Jobs when it is given */
    [[nodiscard]] static TResult<TArray<FString>> ReadObjectTexts(FStringView Directory, class MJobSystem* Jobs = nullptr);

    /** Adds the entities of the entity files in Directory to World, reading instances through Prefabs and files on the threads of Jobs */
    static TResult<int32> Load(MWorld& World, const class MComponentRegistry& Types, FStringView Directory, class SPrefabLibrarySubsystem* Prefabs = nullptr, class MJobSystem* Jobs = nullptr);

    /** The entity of World that holds the scene's settings, or an invalid handle */
    [[nodiscard]] static FEntity FindSettings(MWorld& World);

    /** The scene settings SettingsType of World, or its defaults when the scene has none */
    template <typename SettingsType>
    [[nodiscard]] static SettingsType GetSettings(MWorld& World)
    {
        const FEntity Settings = FindSettings(World);
        const SettingsType* const Found = Settings.FindComponent<SettingsType>();
        return Found != nullptr ? *Found : SettingsType{};
    }

    /** What pulls everything that falls in World's scene, in centimeters per second squared */
    [[nodiscard]] static FVector GetGravity(MWorld& World);

    /** The version of the object file format that this engine writes */
    static constexpr int32 FileFormat = 1;

    /** The extension of entity files, without the dot */
    static constexpr FStringView EntityExtension = "entity";

    /** The folder in a scene's id folder that holds its entity files */
    static constexpr FStringView EntitiesFolder = "__Entities__";


    /** The log category of scene reading and writing */
    static constexpr FLogCategory LogScene = FLogCategory("Scene");

private:
    /** Makes a copy of Source in Into with a new id; Ids maps copied ids */
    static TResult<FEntity> MakeCopy(FEntity Source, MWorld& Into, class SPrefabLibrarySubsystem* Prefabs, TMap<FEntityId, FEntityId>& Ids, TArray<FEntity>& OutMembers);

    /** Makes the entities that Objects describe in World without parents */
    static TResult<TArray<FEntity>> ReadEntities(MWorld& World, const class MComponentRegistry& Types, TArrayView<const FString> Objects, class SPrefabLibrarySubsystem* Prefabs, TArray<FString>& OutParents);
};
