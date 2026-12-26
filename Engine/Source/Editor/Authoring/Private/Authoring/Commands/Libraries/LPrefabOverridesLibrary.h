#pragma once

#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "World/Components/CPrefabLinkComponent.h"

// How prefab instances differ from their prefabs and follow their changes
class LPrefabOverridesLibrary final
{
public: // Functions
    LPrefabOverridesLibrary() = delete;

    /** Runs ChangePrefabs so instances in Worlds, except Exclude's, follow new prefab values */
    static TResult<int32> FollowPrefabs(TArrayView<MWorld* const> Worlds, const class MComponentRegistry& Types,
        class SPrefabLibrarySubsystem& Prefabs, FEntityId Exclude, const TFunction<TResult<int32>()>& ChangePrefabs,
        int32& OutFollowers);

    /** What the instance at Root holds differently from its prefab */
    [[nodiscard]] static TArray<FPrefabOverride> ListOverrides(
        FEntity Root, const class MComponentRegistry& Types, class SPrefabLibrarySubsystem& Prefabs);

    /** The id in Prefab of each entity of the instance whose root is RootId, by its id there */
    [[nodiscard]] static TMap<FEntityId, FEntityId> GetPrefabIds(
        class SPrefabLibrarySubsystem& Prefabs, FAssetId Prefab, FEntityId RootId);

    /** Copies From's components to To as text */
    static void CopyComponents(
        const class MComponentRegistry& Types, FEntity From, FEntity To, bool bKeepTransform, bool bAddMissing);

private: // Types
    /** An entity of an instance, with what it changed against its prefab */
    struct FFollower final
    {
        /** The entity */
        FEntity Entity;

        /** Its link to the prefab */
        CPrefabLinkComponent Link;

        /** The keys of the parts that the prefab gives it */
        TArray<FString> PrefabParts;

        /** Its differences from the prefab as text, by the key of each part; all of a part that it added */
        TMap<FString, FString> Differences;

        /** For a root, the text of its object when that changes inner entities; else empty */
        FString Object;

        /** True when its name is the prefab's, for an entity inside the instance */
        bool bFollowsName = false;

        /** True when its switch is as the prefab's, for an entity inside the instance */
        bool bFollowsActive = false;
    };

private: // Functions
    /** Adds to Followers what each instance entity changed against its prefab; skips Exclude's */
    static void CaptureFollowers(MWorld& World, const class MComponentRegistry& Types, class SPrefabLibrarySubsystem& Prefabs,
        FEntityId Exclude, TArray<FFollower>& Followers);

    /** Gives the instance at Root the entities of its prefab as it is now, under their parents there, and takes away the others */
    static void FollowEntities(const class MComponentRegistry& Types, class SPrefabLibrarySubsystem& Prefabs, const FFollower& Root);

    /** The inner entities of the instance at Root that its prefab does not have now; what the scene put under them goes under Root */
    [[nodiscard]] static TArray<FEntity> ReleaseGone(FEntity Root, const TMap<FEntityId, FEntityId>& Ids);

    /** The instance at Root read again in a world of its own; null unless its file may change one of Ids that is not in its world */
    [[nodiscard]] static TUniquePtr<MWorld> ReadUnread(const class MComponentRegistry& Types,
        class SPrefabLibrarySubsystem& Prefabs, const FFollower& Root, const TMap<FEntityId, FEntityId>& Ids);

    /** Gives each follower its prefab's parts and values, then its own changes again */
    static void RestoreFollowers(
        const class MComponentRegistry& Types, class SPrefabLibrarySubsystem& Prefabs, const TArray<FFollower>& Followers);

    /** Gives Follower the parts of Base, its prefab's entity now, and takes away those that Base no longer has */
    static void FollowParts(const class MComponentRegistry& Types, FEntity Base, const FFollower& Follower);

    /** Adds what Member holds differently from Base, which has its prefab's values, to Overrides */
    static void AddOverrides(const class MComponentRegistry& Types, FEntity Member, FEntity Base, bool bRoot,
        TArray<FPrefabOverride>& Overrides);

    /** True for the transform, which an instance's root keeps as its own */
    [[nodiscard]] static bool IsTransform(const struct FComponentType& Type);
};
