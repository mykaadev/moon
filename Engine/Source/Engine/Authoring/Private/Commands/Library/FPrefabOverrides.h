#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Components/Data/Components.h"
#include "CoreMinimal.h"

// How prefab instances differ from their prefabs and follow their changes
class FPrefabOverrides final
{
public: // Functions
    FPrefabOverrides() = delete;

    /** Runs ChangePrefabs so instances in Worlds, except Exclude's, follow new prefab values */
    static TResult<int32> FollowPrefabs(TArrayView<MWorld* const> Worlds, const class MComponentRegistry& Types,
        class MPrefabLibrary& Prefabs, FEntityId Exclude, const TFunction<TResult<int32>()>& ChangePrefabs,
        int32& OutFollowers);

    /** What the instance at Root holds differently from its prefab */
    [[nodiscard]] static TArray<FPrefabOverride> ListOverrides(
        MEntity Root, const class MComponentRegistry& Types, class MPrefabLibrary& Prefabs);

    /** Maps each prefab entity's id to its instance's id as text, or back with bToPrefab */
    [[nodiscard]] static TMap<FString, FString> GetIds(
        class MPrefabLibrary& Prefabs, FAssetId Prefab, FEntityId RootId, bool bToPrefab);

    /** Copies From's components to To as text with Ids mapped */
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

        /** Its differences from the prefab as text, by the key of each part */
        TMap<FString, FString> Differences;

        /** True when its name is the prefab's, for an entity inside the instance */
        bool bFollowsName = false;

        /** True when its switch is as the prefab's, for an entity inside the instance */
        bool bFollowsActive = false;
    };

private: // Functions
    /** Adds to Followers what each instance entity changed against its prefab; skips Exclude's */
    static void CaptureFollowers(MWorld& World, const class MComponentRegistry& Types, class MPrefabLibrary& Prefabs,
        FEntityId Exclude, TArray<FFollower>& Followers);

    /** Gives each follower its prefab's values, then its own changes again */
    static void RestoreFollowers(
        const class MComponentRegistry& Types, class MPrefabLibrary& Prefabs, const TArray<FFollower>& Followers);

    /** Adds what Member holds differently from its prefab entity Base to Overrides */
    static void AddOverrides(const class MComponentRegistry& Types, MEntity Member, MEntity Base, bool bRoot,
        const TMap<FString, FString>& PrefabToInstance, TArray<FPrefabOverride>& Overrides);

    /** True for the transform, which an instance's root keeps as its own */
    [[nodiscard]] static bool IsTransform(const struct FComponentType& Type);

    /** Text with each id of Ids replaced by the id it maps to */
    [[nodiscard]] static FString SwapIds(FString Text, const TMap<FString, FString>& Ids);
};
