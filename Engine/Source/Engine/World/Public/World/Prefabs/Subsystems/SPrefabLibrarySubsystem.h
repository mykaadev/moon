#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Objects/MWorld.h"
#include "World/Subsystems/SSubsystem.h"

// The project's prefabs: entities set up once, to place many times
class SPrefabLibrarySubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the library with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's asset registry and the component types that make the prefab entities */
    void Initialize(class MSession& Session) override;

    /** Forgets every prefab read so far when a prefab, scene or data file changed this frame */
    void OnFrame(float DeltaTime) override;

    /** The entity at Path in Prefab, from the last version read if it cannot be read now */
    [[nodiscard]] FEntity FindPath(FAssetId Prefab, FStringView Path);

    /** Every entity of Prefab by path, the root's path being empty; empty without a version read */
    [[nodiscard]] TArray<FString> GetPaths(FAssetId Prefab);

    /** The id that each entity of Prefab, by its id there, has in the instance whose root is RootId */
    [[nodiscard]] TMap<FEntityId, FEntityId> GetInstanceIds(FAssetId Prefab, FEntityId RootId);

    /** True when an entity of Prefab refers to an entity of Prefab, so its instances hold other ids than it does */
    [[nodiscard]] bool HasInnerReferences(FAssetId Prefab);

    /** Why Prefab cannot be read, or nothing when it can */
    [[nodiscard]] TOptional<FString> GetProblem(FAssetId Prefab);

    /** True when Prefab was read for an instance or a tool, so there may be entities made from it */
    [[nodiscard]] bool HasRead(FAssetId Prefab) const { return Loaded.Contains(Prefab) || LastRead.Contains(Prefab) || Ahead.Contains(Prefab); }

    /** The file of Prefab: a prefab, or a scene placed as an instance */
    [[nodiscard]] TResult<FString> GetFile(FAssetId Prefab) const;

    /** The folder of the entity files of Prefab */
    [[nodiscard]] TResult<FString> GetEntitiesDirectory(FAssetId Prefab) const;

    /** The world that holds Prefab's entities; null when it cannot be read */
    [[nodiscard]] MWorld* GetWorld(FAssetId Prefab);

    /** The path of Entity, an entity of Prefab's world, in the prefab; empty for the root */
    [[nodiscard]] FString GetPathOf(FAssetId Prefab, FEntity Entity);

    /** True when Prefab is a scene placed as an instance, whose root is made, not read */
    [[nodiscard]] bool IsScene(FAssetId Prefab) const;

    /** Makes an instance of Prefab in World with RootId or a new id, under Parent when given; the next update finds its places */
    TResult<FEntity> Instantiate(MWorld& World, FAssetId Prefab, FEntity Parent = {}, FEntityId RootId = {});

    /** Forgets every prefab read so far, so the next use reads their files again */
    void Forget();

    /** Sets what runs when prefab files change on disk instead of Forget; null takes it away */
    void SetOnFilesChanged(TFunction<void()> InOnFilesChanged) { OnFilesChanged = MoveTemp(InOnFilesChanged); }

    /** A number that grows each time the library forgets its prefabs */
    [[nodiscard]] uint64 GetForgetCount() const { return ForgetCount; }

    /** The root of the instance that Entity belongs to; invalid when Entity is not part of one */
    [[nodiscard]] static FEntity FindInstanceRoot(FEntity Entity);

    /** The entities of the instance whose root is Root that its prefab has, the root first; quick in a world of many instances */
    [[nodiscard]] TArray<FEntity> FindInstanceEntities(FEntity Root);

    /** The entities of the instance whose root is Root, the root first, from a search through every instance of the world */
    [[nodiscard]] static TArray<FEntity> GetInstanceEntities(FEntity Root);

    /** True for an entity a scene saves as its own object */
    [[nodiscard]] static bool IsSavedAsObject(FEntity Entity);

    /** The id that the entity at Path of the instance with the root RootId has */
    [[nodiscard]] static FEntityId GetInstanceId(FEntityId RootId, FStringView Path);

    /** The path of Entity, an entity of a prefab's world whose root has the id PrefabRoot */
    [[nodiscard]] static FString MakePath(FEntity Entity, FEntityId PrefabRoot);

    /** The first line of a new prefab's data */
    [[nodiscard]] static FString MakePrefabFileText();

    /** The version of the prefab file format */
    static constexpr int32 FileFormat = 1;

private: // Types
    /** An entity of a prefab with its path in it */
    struct FPrefabMember
    {
        /** Where in the prefab the entity is; empty for the root */
        FString Path;

        /** The entity, in the prefab's world */
        FEntity Entity;
    };

    /** What makes a copy of a member, found once and not for each instance */
    struct FPrefabCopy
    {
        /** The member it copies, and the place among the members of its parent; IndexNone without one */
        FEntity Source;
        int32 Parent = IndexNone;

        /** What the entity is called, and where the Outliner keeps it */
        FString Name;
        FString Folder;

        /** False for an entity that starts inactive */
        bool bActive = true;

        /** The types of its parts */
        TArray<const struct FComponentType*> PartTypes;
    };

    /** A prefab read so far */
    struct FLoadedPrefab
    {
        /** The world that holds its entities */
        TUniquePtr<MWorld> World;

        /** Its entities, sorted by path, so the root comes first */
        TArray<FPrefabMember> Members;

        /** What copies each member, in the same order; empty before the first instance */
        TArray<FPrefabCopy> Copies;

        /** True for a scene placed as an instance */
        bool bScene = false;

        /** True when one of its entities refers to another; not set before HasInnerReferences is asked */
        TOptional<bool> bInnerReferences;

        /** Why it cannot be read, or empty */
        FString Problem;
    };

private: // Functions
    /** Reads ahead the prefabs of a scene */
    friend class LSceneLibrary;

    /** Reads the files of the prefabs that Objects place, and of those in them, on the worker threads, for the Load that follows */
    void ReadAhead(TArrayView<const FString> Objects);

    /** Finds what copies the members of Prefab */
    void PlanCopies(FLoadedPrefab& Prefab) const;

    /** True when an entity of Prefab refers to another one of it */
    [[nodiscard]] bool HasInnerReferences(FLoadedPrefab& Prefab) const;

    /** Reads Prefab's files and makes its entities, unless it did already; null when it cannot */
    FLoadedPrefab* Load(FAssetId Prefab);

    /** Prefab as Load gives it, or else the version of it read last; null without one */
    [[nodiscard]] FLoadedPrefab* FindLastRead(FAssetId Prefab);

    /** Gives the entities of a scene placed as an instance a new root named Name in World */
    static FEntity MakeSceneRoot(MWorld& World, FStringView Name, TArrayView<const FEntity> Entities);

    /** The one entity among Entities, those of the prefab file Name, that has no parent */
    [[nodiscard]] static TResult<FEntity> FindPrefabRoot(FStringView Name, TArrayView<const FEntity> Entities);

    /** The id that each of Members has in the instance whose root is RootId */
    [[nodiscard]] static TMap<FEntityId, FEntityId> MakeInstanceIds(TArrayView<const FPrefabMember> Members, FEntityId RootId);

    /** The entity at Path among Members, sorted by path; invalid when none is there */
    [[nodiscard]] static FEntity FindMember(TArrayView<const FPrefabMember> Members, FStringView Path);

    /** Reads Prefab's files into Into's world, and finds its root and paths */
    TResult<void> Read(FAssetId Prefab, FLoadedPrefab& Into);

private: // Variables
    /** How many times the library forgot its prefabs */
    uint64 ForgetCount = 0;

    /** The project's assets */
    const class MAssetRegistry* Assets = nullptr;

    /** The registered components */
    const class MComponentRegistry* Types = nullptr;

    /** The worker threads, or null */
    class MJobSystem* Jobs = nullptr;

    /** The object texts of prefabs read ahead, until Load takes them or the library forgets */
    TMap<FAssetId, TArray<FString>> Ahead;

    /** Each prefab read so far */
    TMap<FAssetId, FLoadedPrefab> Loaded;

    /** The version read last of each forgotten prefab, until it is read again */
    TMap<FAssetId, FLoadedPrefab> LastRead;

    /** What runs when files of prefabs changed, in place of Forget; may be null */
    TFunction<void()> OnFilesChanged;

    /** The prefabs being read now, to stop a prefab that holds itself */
    TArray<FAssetId> Loading;
};
