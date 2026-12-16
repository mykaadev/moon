#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "World/MSubsystem.h"
#include "World/MWorld.h"

// The project's prefabs: entities set up once, with their components and children, to place
// many times. A prefab is a folder, as a scene is: the prefab file, which is the asset, and one
// object file per object:
//
//     Content/Prefabs/Rock/Rock.prefab
//     Content/Prefabs/Rock/Objects/2f6c1d0e-8a43-4b5f-9a21-7c0d3e9b5a14.toml
//
// A prefab's objects can be instances of other prefabs, so prefabs nest, and a scene can be
// placed in another scene as an instance too; its root is then a new entity named after the
// scene, and its World Settings stay behind. An instance's entities carry an
// FPrefabLinkComponent: the prefab, where in it each entity comes from, and the instance's
// root. Their ids derive from the root's id and that place, so they are the same each time a
// scene opens. The library reads each prefab once, with its nested instances, into a world of
// its own, so instances can be made and compared with it. A prefab whose files break or go away
// makes no new instances, but the version read last stays to compare the instances there are with it.
// A subsystem of the session, which forgets the prefabs before each frame draws when their files
// changed
//
//     MPrefabLibrary& Prefabs = Session.GetSubsystem<MPrefabLibrary>();
//     TResult<MEntity> Rock = Prefabs.Instantiate(World, RockPrefab);
class MPrefabLibrary final : public MSubsystem
{
public: // Functions
    /** Registers the library with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's asset registry, which holds the prefab files, and the component types that make their entities */
    void Initialize(class MSession& Session) override;

    /** Forgets every prefab read so far when a prefab, scene or data file changed in this frame, as the registry found them */
    void OnFrame(float DeltaTime) override;

    /** The entity at Path in Prefab, with everything the prefab sets on it, in the library's world for the prefab; from the version read last when the prefab cannot be read now. Invalid when the prefab or the path is missing */
    [[nodiscard]] MEntity FindPath(FAssetId Prefab, FStringView Path);

    /** Every entity of Prefab, by its path; the root's path is empty. From the version read last, as FindPath, and empty without one */
    [[nodiscard]] TArray<FString> GetPaths(FAssetId Prefab);

    /** Why Prefab cannot be read, or nothing when it can */
    [[nodiscard]] TOptional<FString> GetProblem(FAssetId Prefab);

    /** The file of Prefab: a prefab, or a scene placed as an instance */
    [[nodiscard]] TResult<FString> GetFile(FAssetId Prefab) const;

    /** The world that holds Prefab's entities, for writing its files again; null when it cannot be read */
    [[nodiscard]] MWorld* GetWorld(FAssetId Prefab);

    /** The path of Entity, an entity of Prefab's world, in the prefab; empty for the root */
    [[nodiscard]] FString GetPathOf(FAssetId Prefab, MEntity Entity);

    /** True when Prefab is a scene placed as an instance, whose root is made, not read */
    [[nodiscard]] bool IsScene(FAssetId Prefab) const;

    /**
     * Makes an instance of Prefab in World, with the root's id RootId, or a new id: every entity
     * of the prefab, with what the prefab sets on it, ids derived from the root's, and the
     * entity references between them following. The root goes under Parent when one is given.
     * Returns the root
     */
    TResult<MEntity> Instantiate(MWorld& World, FAssetId Prefab, MEntity Parent = {}, FEntityId RootId = {});

    /** Forgets every prefab read so far, so the next use reads their files again, as after a prefab's files changed */
    void Forget();

    /** Sets what runs when files of prefabs changed on disk, in place of Forget: a tool that shows instances calls Forget there itself, between reading what they changed against the old prefabs and giving them the new values. Null takes it away */
    void SetOnFilesChanged(TFunction<void()> InOnFilesChanged) { OnFilesChanged = MoveTemp(InOnFilesChanged); }

    /** A number that grows each time the library forgets its prefabs */
    [[nodiscard]] uint64 GetForgetCount() const { return ForgetCount; }

    /** The root of the instance that Entity belongs to; invalid when Entity is not part of one */
    [[nodiscard]] static MEntity FindInstanceRoot(MEntity Entity);

    /** The entities of the instance whose root is Root, the root first */
    [[nodiscard]] static TArray<MEntity> GetInstanceEntities(MEntity Root);

    /** True for an entity that a scene saves as an object of its own: one that is not inside an instance, or an instance's root */
    [[nodiscard]] static bool IsSavedAsObject(MEntity Entity);

    /** The id that the entity at Path of the instance with the root RootId has */
    [[nodiscard]] static FEntityId GetInstanceId(FEntityId RootId, FStringView Path);

    /** The path of Entity, an entity of a prefab's world whose root has the id PrefabRoot */
    [[nodiscard]] static FString MakePath(MEntity Entity, FEntityId PrefabRoot);

    /** The text of a new prefab file */
    [[nodiscard]] static FString MakePrefabFileText();

    /** The version of the prefab file format */
    static constexpr int32 FileFormat = 1;

    /** The extension of prefab files, without the dot */
    static constexpr FStringView FileExtension = "prefab";

private: // Types
    /** An entity of a prefab with its path in it */
    struct FPrefabMember
    {
        /** Where in the prefab the entity is; empty for the root */
        FString Path;

        /** The entity, in the prefab's world */
        MEntity Entity;
    };

    /** A prefab read so far */
    struct FLoadedPrefab
    {
        /** The world that holds its entities */
        TUniquePtr<MWorld> World;

        /** Its entities, sorted by path, so the root comes first */
        TArray<FPrefabMember> Members;

        /** True for a scene placed as an instance */
        bool bScene = false;

        /** Why it cannot be read, or empty */
        FString Problem;
    };

private:
    /** Reads Prefab's files and makes its entities, unless it did already; null when it cannot */
    FLoadedPrefab* Load(FAssetId Prefab);

    /** Prefab as Load gives it, or else the version of it read last; null without one */
    [[nodiscard]] const FLoadedPrefab* FindLastRead(FAssetId Prefab);

    /** Gives the entities of a scene placed as an instance a new root named Name in World, without the scene's settings */
    static MEntity MakeSceneRoot(MWorld& World, FStringView Name, TArrayView<const MEntity> Entities);

    /** The one entity among Entities, those of the prefab file Name, that has no parent */
    [[nodiscard]] static TResult<MEntity> FindPrefabRoot(FStringView Name, TArrayView<const MEntity> Entities);

    /** The entity at Path among Members, sorted by path; invalid when none is there */
    [[nodiscard]] static MEntity FindMember(TArrayView<const FPrefabMember> Members, FStringView Path);

    /** Reads Prefab's files into Into's world, and finds its root and paths */
    TResult<void> Read(FAssetId Prefab, FLoadedPrefab& Into);

private: // Variables
    /** How many times the library forgot its prefabs */
    uint64 ForgetCount = 0;

    /** The project's assets */
    const class MAssetRegistry* Assets = nullptr;

    /** The registered components */
    const class MComponentRegistry* Types = nullptr;

    /** Each prefab read so far */
    TMap<FAssetId, FLoadedPrefab> Loaded;

    /** The version read last of each forgotten prefab, until it is read again */
    TMap<FAssetId, FLoadedPrefab> LastRead;

    /** What runs when files of prefabs changed, in place of Forget; may be null */
    TFunction<void()> OnFilesChanged;

    /** The prefabs being read now, to stop a prefab that holds itself */
    TArray<FAssetId> Loading;
};
