#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Components/Data/Components.h"
#include "CoreMinimal.h"

// How prefab instances compare with their prefabs and follow them: what an instance holds differently, values copied
// between an instance and its prefab with references between their entities kept inside each, and instances that take
// a changed prefab's new values while keeping their own
//
//     const TArray<FPrefabOverride> Overrides = FPrefabInstances::ListOverrides(Root, Types, Prefabs);
class FPrefabInstances final
{
public: // Functions
    FPrefabInstances() = delete;

    /** Runs ChangePrefabs, which writes prefab files, so that the instances in Worlds, but the one whose root is
     *  Exclude, take the prefabs' new values and keep their own changes. OutFollowers gets how many entities followed.
     *  Returns what ChangePrefabs returns */
    static TResult<int32> FollowPrefabs(TArrayView<MWorld* const> Worlds, const class MComponentRegistry& Types,
        class MPrefabLibrary& Prefabs, FEntityId Exclude, const TFunction<TResult<int32>()>& ChangePrefabs,
        int32& OutFollowers);

    /** What the instance whose root is Root holds differently from its prefab, entity by entity; the root's place is
     *  its own and never listed */
    [[nodiscard]] static TArray<FPrefabOverride> ListOverrides(
        MEntity Root, const class MComponentRegistry& Types, class MPrefabLibrary& Prefabs);

    /** The id of each of Prefab's entities in its own world, as text, with the id of the same entity in the instance
     *  whose root has the id RootId; from the instance's ids to the prefab's when bToPrefab */
    [[nodiscard]] static TMap<FString, FString> GetIds(
        class MPrefabLibrary& Prefabs, FAssetId Prefab, FEntityId RootId, bool bToPrefab);

    /** Copies each component of From into To, as text in which each id of Ids becomes the id it maps to; To keeps its
     *  own transform when bKeepTransform. A component that To lacks is added when bAddMissing */
    static void CopyComponents(const class MComponentRegistry& Types, MEntity From, MEntity To, bool bKeepTransform,
        bool bAddMissing, const TMap<FString, FString>& Ids);

private: // Types
    /** An entity of an instance, with what it changed against its prefab */
    struct FFollower final
    {
        /** The entity */
        MEntity Entity;

        /** Its link to the prefab */
        FPrefabLinkComponent Link;

        /** Its differences from the prefab as text, by the key of each of its parts that the prefab's entity has too */
        TMap<FString, FString> Differences;

        /** True when its name is the prefab's, for an entity inside the instance */
        bool bFollowsName = false;

        /** True when its switch is as the prefab's, for an entity inside the instance */
        bool bFollowsActive = false;
    };

private: // Functions
    /** Adds to Followers what each entity of World's instances changed against its prefab as it is now; the instance
     *  whose root is Exclude and the ones read without their prefab are left out */
    static void CaptureFollowers(MWorld& World, const class MComponentRegistry& Types, class MPrefabLibrary& Prefabs,
        FEntityId Exclude, TArray<FFollower>& Followers);

    /** Gives each follower its prefab's values as the prefab's files now have them, then its own changes again */
    static void RestoreFollowers(
        const class MComponentRegistry& Types, class MPrefabLibrary& Prefabs, const TArray<FFollower>& Followers);

    /** Adds what Member holds differently from Base, the prefab's entity at its place, to Overrides; PrefabToInstance
     *  maps the prefab's ids to the instance's */
    static void AddOverrides(const class MComponentRegistry& Types, MEntity Member, MEntity Base, bool bRoot,
        const TMap<FString, FString>& PrefabToInstance, TArray<FPrefabOverride>& Overrides);

    /** True for the transform, which an instance's root keeps as its own */
    [[nodiscard]] static bool IsTransform(const struct FComponentType& Type);

    /** Text with each id of Ids replaced by the id it maps to */
    [[nodiscard]] static FString SwapIds(FString Text, const TMap<FString, FString>& Ids);
};
