#pragma once

#include "AssetId.h"
#include "CoreMinimal.h"
#include "World/World.h"

// The project's prefabs: hierarchies of entities to place many times. A prefab is a folder,
// as a level is: the prefab file, which is the asset, and one object file per entity:
//
//     Content/Prefabs/Rock/Rock.prefab
//     Content/Prefabs/Rock/Objects/2f6c1d0e-8a43-4b5f-9a21-7c0d3e9b5a14.toml
//
// An instance is a copy of the prefab's entities, each with new ids and an
// FPrefabLinkComponent that names the prefab and the object it came from. Levels save an
// instance's values as differences from those objects, so a change to the prefab reaches
// every instance that did not change the value itself. The library reads each prefab once,
// into a world of its own, so the objects can be compared and copied
//
//     MPrefabLibrary Prefabs(Assets, Types);
//     TResult<FEntity> Rock = Prefabs.Instantiate(World, RockPrefab);
//
// Owner of:   the prefabs read so far, as entities of its own world
// Writes:     Instantiate, Forget
// Reads:      FindSource, GetObjects, GetFile
// Events:     none
// Uses:       the asset registry, the component registry, levels
// Saved:      nothing; the prefab files are the saved data
class MPrefabLibrary final
{
public: // Functions
    /** A library that finds prefab files through InAssets, and makes their entities with InTypes */
    MPrefabLibrary(const class MAssetRegistry& InAssets, const class MComponentRegistry& InTypes);

    /** Destructor */
    ~MPrefabLibrary();

    MPrefabLibrary(const MPrefabLibrary&) = delete;
    MPrefabLibrary& operator=(const MPrefabLibrary&) = delete;

    /** The entity made from the object Source of Prefab, in the library's world; invalid when the prefab or the object is missing */
    [[nodiscard]] FEntity FindSource(FAssetId Prefab, FEntityId Source);

    /** The texts of Prefab's object files, read once */
    [[nodiscard]] TResult<TArray<FString>> GetObjects(FAssetId Prefab);

    /** The prefab file of Prefab */
    [[nodiscard]] TResult<FString> GetFile(FAssetId Prefab) const;

    /**
     * Makes an instance of Prefab in World: each object with a new id, also where the objects
     * name each other, and a link to the object it came from; the root goes under Parent when
     * one is given. Returns the root, the entity that has no parent among the instance's
     */
    TResult<FEntity> Instantiate(MWorld& World, FAssetId Prefab, FEntity Parent = {});

    /** Forgets what was read of Prefab, so the next use reads its files again */
    void Forget(FAssetId Prefab);

    /** The root of the instance that Entity belongs to: the farthest parent linked to the same prefab; invalid when Entity is not linked */
    [[nodiscard]] static FEntity FindInstanceRoot(FEntity Entity);

    /** The entities of the instance whose root is Root: the root and every entity under it linked to the same prefab */
    [[nodiscard]] static TArray<FEntity> GetInstanceEntities(FEntity Root);

    /** The text of a new prefab file */
    [[nodiscard]] static FString MakePrefabFileText();

    /** The version of the prefab file format */
    static constexpr int32 FileFormat = 1;

    /** The extension of prefab files, without the dot */
    static constexpr FStringView FileExtension = "prefab";

private: // Types
    /** A prefab read so far: its object texts, and the entities made from them */
    struct FLoadedPrefab
    {
        /** The texts of its object files */
        TArray<FString> Texts;

        /** The entities made from them, in the library's world */
        TArray<FEntity> Entities;
    };

private:
    /** Reads Prefab's files and makes its entities in the library's world, unless it did already */
    TResult<void> Load(FAssetId Prefab);

private: // Variables
    /** The project's assets */
    const class MAssetRegistry& Assets;

    /** The registered components */
    const class MComponentRegistry& Types;

    /** The world that holds the prefabs' entities, by their objects' ids */
    TUniquePtr<MWorld> Sources;

    /** Each prefab read so far */
    TMap<FAssetId, FLoadedPrefab> Loaded;
};
