#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "CoreMinimal.h"
#include "Transactions/MTransactions.h"

// The prefab commands, which share the registry and what the tool gives
class MPrefabCommandRunner final
{
public: // Functions
    /** Constructor */
    MPrefabCommandRunner(MCommands& InCommands, const FAuthoringCommandContext& InContext)
        : Commands(InCommands),
          Context(InContext)
    {
    }

    /** Registers the prefab commands */
    static void RegisterCommands(MCommands& Commands, const TSharedPtr<MPrefabCommandRunner>& Runner);

    /** Fails when an instance of Placed in World would put the document open there in itself */
    [[nodiscard]] static TResult<void> CheckCanHold(
        const FAuthoringCommandContext& InContext, const MWorld& World, FAssetId Placed);

private: // Functions
    /** The world */
    [[nodiscard]] MWorld& GetWorld() const { return MTransactions::FromCommands(Commands).GetWorld(); }

    /** The undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return MTransactions::FromCommands(Commands); }

    /** The entity that --entity names */
    [[nodiscard]] TResult<MEntity> GetEntity(const MCommandArguments& Arguments) const
    {
        return FWorldCommands::GetEntity(GetWorld(), Arguments, {});
    }

    /** Writes every object of PrefabWorld into the entity folder Entities */
    [[nodiscard]] TResult<void> SavePrefab(const FString& Entities, MWorld& PrefabWorld) const;

    /** The entity files in Entities that differ from the objects of PrefabWorld */
    [[nodiscard]] TResult<TArray<FFileEdit>> FindEdits(const FString& Entities, MWorld& PrefabWorld) const;

    /** Fails when Entity is of an instance that was opened without its prefab, which is only its root */
    [[nodiscard]] static TResult<void> CheckWhole(MEntity Entity);

    /** The worlds whose instances follow a changed prefab: World and the open documents' */
    [[nodiscard]] static TArray<MWorld*> GetFollowingWorlds(const FAuthoringCommandContext& InContext, MWorld& World);

    /** prefab.create */
    [[nodiscard]] TResult<FCommandResult> Create(const MCommandArguments& Arguments);

    /** Copies Entities into a new prefab file named Name; returns the prefab id */
    [[nodiscard]] TResult<FAssetId> WritePrefab(const FString& File, const FString& Name,
        const TArray<MEntity>& Entities, TMap<FEntityId, FEntityId>& InstanceIds) const;

    /** Puts an instance of Prefab in place of Entities */
    [[nodiscard]] TResult<MEntity> ReplaceWithInstance(
        const TArray<MEntity>& Entities, FAssetId Prefab, const TMap<FEntityId, FEntityId>& InstanceIds) const;

    /** Points each reference in the world to an id that is in NewIds at its new id */
    void MoveReferences(const TMap<FEntityId, FEntityId>& NewIds) const;

    /** prefab.place */
    [[nodiscard]] TResult<FCommandResult> Place(const MCommandArguments& Arguments);

    /** prefab.apply */
    [[nodiscard]] TResult<FCommandResult> Apply(const MCommandArguments& Arguments);

    /** The step that rewrites Edits for the applied instance; every other instance follows */
    [[nodiscard]] FTransactionStep MakeFileStep(FEntityId Applied, TArray<FFileEdit> Edits) const;

    /** Writes the property at Path of Entity into the prefab's entity */
    [[nodiscard]] TResult<void> ApplyProperty(MEntity Entity, FAssetId Prefab, FStringView Path) const;

    /** Writes every value of the instance whose root is Root into Prefab's world */
    void ApplyInstance(MEntity Root, FAssetId Prefab) const;

    /** prefab.revert */
    [[nodiscard]] TResult<FCommandResult> Revert(const MCommandArguments& Arguments);

    /** Gives Entity the value at Path of Base, its prefab's entity */
    [[nodiscard]] TResult<FCommandResult> RevertProperty(MEntity Entity, MEntity Base, FStringView Path) const;

    /** prefab.unpack */
    [[nodiscard]] TResult<FCommandResult> Unpack(const MCommandArguments& Arguments);

private: // Variables
    /** The registry, whose transactions the commands use */
    MCommands& Commands;

    /** What the tool gave */
    FAuthoringCommandContext Context;
};
