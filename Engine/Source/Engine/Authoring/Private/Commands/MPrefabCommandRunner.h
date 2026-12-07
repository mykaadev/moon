#pragma once

#include "Commands/CommandsTypes.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "CoreMinimal.h"

// The prefab commands, which share the registry and what the tool gives. Without a registry it only compares
// instances with their prefabs and makes them follow changed prefabs
class MPrefabCommandRunner final
{
public: // Types
    /** An entity of an instance, with what it changed against its prefab, so it can take the prefab's new values and
     *  keep its own */
    struct FFollower
    {
        /** The entity */
        MEntity Entity;

        /** Its link to the prefab */
        FPrefabLinkComponent Link;

        /** The keys of its parts that the prefab's entity has too */
        TArray<FString> Keys;

        /** Its differences from the prefab, one text for each of Keys */
        TArray<FString> Differences;
    };

public: // Functions
    explicit MPrefabCommandRunner(MCommands* InCommands, const FPrefabCommandContext& InContext)
        : Commands(InCommands), Context(InContext)
    {
    }

    /** Registers the prefab commands */
    static void RegisterCommands(MCommands& Commands, const TSharedPtr<MPrefabCommandRunner>& Runner);

    /** What the instance whose root is Root holds differently from its prefab */
    [[nodiscard]] TArray<FPrefabOverride> ListOverrides(MEntity Root) const;

    /** What each entity of World's instances changed against its prefab as it is now; the instance whose root is
     *  Exclude is left out. A prefab that holds another changes with it */
    [[nodiscard]] TArray<FFollower> CaptureFollowers(MWorld& World, FEntityId Exclude) const;

    /** Gives each follower its prefab's values as the prefab's files now have them, then its own changes again */
    void RestoreFollowers(MWorld& World, const TArray<FFollower>& Followers) const;

private: // Functions
    /** The world */
    [[nodiscard]] MWorld& GetWorld() const { return Commands->GetTransactions().GetWorld(); }

    /** The undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return Commands->GetTransactions(); }

    /** The entity that the input Input names */
    [[nodiscard]] TResult<MEntity> GetEntity(const MCommandArguments& Arguments, FStringView Input = "entity") const;

    /** Root, then every authored entity under it */
    [[nodiscard]] TArray<MEntity> GetHierarchy(MEntity Root) const;

    /** The ids of Prefab's entities in its own world, and those of the same entities in the instance whose root has
     *  the id RootId, in the same order */
    void GetIds(FAssetId Prefab, FEntityId RootId, TArray<FString>& PrefabIds, TArray<FString>& InstanceIds) const;

    /** Copies each component of From into To, as text, so that an entity reference to an id in FromIds names the id
     *  at the same place in ToIds; a root keeps its own transform. A component that To lacks is added when
     *  bAddMissing */
    void CopyComponents(MEntity From, MEntity To, bool bKeepTransform, bool bAddMissing, const TArray<FString>& FromIds,
        const TArray<FString>& ToIds) const;

    /** Adds what Member holds differently from Base, the prefab's entity at its place, to Overrides */
    void AddOverrides(MEntity Member, MEntity Base, bool bRoot, const TArray<FString>& PrefabIds,
        const TArray<FString>& InstanceIds, TArray<FPrefabOverride>& Overrides) const;

    /** Writes every object of PrefabWorld into the prefab whose file is File; the number written */
    [[nodiscard]] TResult<int32> SavePrefab(const FString& File, MWorld& PrefabWorld) const;

    /** prefab.create */
    [[nodiscard]] TResult<FCommandResult> Create(const MCommandArguments& Arguments) const;

    /** Copies Entities, the first the root, into a new prefab file File named Name, with its .meta; the new prefab's
     *  id. InstanceIds gets each entity's id in an instance of it whose root keeps the root's id, where it differs */
    [[nodiscard]] TResult<FAssetId> WritePrefab(const FString& File, const FString& Name,
        const TArray<MEntity>& Entities, TMap<FEntityId, FEntityId>& InstanceIds) const;

    /** Puts an instance of Prefab in the place of Entities, the first the root, with the root's id, name, folder and
     *  place; references elsewhere to the entities move to the instance's through InstanceIds */
    [[nodiscard]] TResult<MEntity> ReplaceWithInstance(
        const TArray<MEntity>& Entities, FAssetId Prefab, const TMap<FEntityId, FEntityId>& InstanceIds) const;

    /** prefab.place */
    [[nodiscard]] TResult<FCommandResult> Place(const MCommandArguments& Arguments) const;

    /** The --location input as [X, Y, Z], or where the tool puts new things without it */
    [[nodiscard]] TResult<FVector> GetLocation(const MCommandArguments& Arguments) const;

    /** prefab.apply */
    [[nodiscard]] TResult<FCommandResult> Apply(const MCommandArguments& Arguments) const;

    /** Writes the property at Path of Entity, part of an instance of Prefab, into the prefab's entity at its place */
    [[nodiscard]] TResult<void> ApplyProperty(MEntity Entity, FAssetId Prefab, FStringView Path) const;

    /** Writes every value of the instance whose root is Root into Prefab's world; the root keeps its own place */
    void ApplyInstance(MEntity Root, FAssetId Prefab) const;

    /** prefab.revert */
    [[nodiscard]] TResult<FCommandResult> Revert(const MCommandArguments& Arguments) const;

    /** Gives Entity the value at Path of Base, its prefab's entity */
    [[nodiscard]] TResult<FCommandResult> RevertProperty(MEntity Entity, MEntity Base, FStringView Path) const;

    /** prefab.unpack */
    [[nodiscard]] TResult<FCommandResult> Unpack(const MCommandArguments& Arguments) const;

    /** True for the transform, which an instance's root keeps as its own */
    [[nodiscard]] static bool IsTransform(const FComponentType& Type)
    {
        return Type.Struct == &FReflection::GetStruct<FTransformComponent>();
    }

    /** Text with each id of FromIds replaced by the id at the same place in ToIds */
    [[nodiscard]] static FString SwapIds(FString Text, const TArray<FString>& FromIds, const TArray<FString>& ToIds);

    /** Why Name in Folder cannot be a prefab, if it cannot */
    [[nodiscard]] static TResult<void> CheckPrefabName(const FString& Name, const FString& Folder);

private: // Variables
    /** The registry, whose transactions the commands use; null when only comparing and following */
    MCommands* Commands = nullptr;

    /** What the tool gave */
    FPrefabCommandContext Context;
};
