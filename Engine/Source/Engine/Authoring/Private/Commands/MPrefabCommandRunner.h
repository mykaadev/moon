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
    MPrefabCommandRunner(MCommands& InCommands, const FPrefabCommandContext& InContext)
        : Commands(InCommands),
          Context(InContext)
    {
    }

    /** Registers the prefab commands */
    static void RegisterCommands(MCommands& Commands, const TSharedPtr<MPrefabCommandRunner>& Runner);

private: // Types
    /** A file that prefab.apply changes */
    struct FFileEdit final
    {
        /** The file */
        FString Path;

        /** Its text before the change */
        FString Before;

        /** Its text after it */
        FString After;
    };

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

    /** Writes every object of PrefabWorld into the new prefab whose file is File */
    [[nodiscard]] TResult<void> SavePrefab(const FString& File, MWorld& PrefabWorld) const;

    /** The object files of the prefab whose file is File that differ from the objects of PrefabWorld */
    [[nodiscard]] TResult<TArray<FFileEdit>> FindEdits(const FString& File, MWorld& PrefabWorld) const;

    /** Fails when Entity is of an instance that was opened without its prefab, which is only its root */
    [[nodiscard]] static TResult<void> CheckWhole(MEntity Entity);

    /** Fails when a file of Edits does not hold the text before its change, or with bBack the one after it, any more */
    [[nodiscard]] static TResult<void> CheckEdits(const TArray<FFileEdit>& Edits, bool bBack);

    /** Writes the text after each of Edits, or with bBack the one before it; when a file cannot be written, the others
     *  go back as they were */
    [[nodiscard]] static TResult<void> WriteEdits(const TArray<FFileEdit>& Edits, bool bBack);

    /** The worlds whose instances follow a changed prefab: World and the open documents' */
    [[nodiscard]] static TArray<MWorld*> GetFollowingWorlds(const FPrefabCommandContext& InContext, MWorld& World);

    /** prefab.create */
    [[nodiscard]] TResult<FCommandResult> Create(const MCommandArguments& Arguments);

    /** Copies Entities, the first the root, into a new prefab file File named Name, with its .meta; the new prefab's
     *  id. InstanceIds gets each entity's id in an instance of it whose root keeps the root's id, where it differs */
    [[nodiscard]] TResult<FAssetId> WritePrefab(const FString& File, const FString& Name,
        const TArray<MEntity>& Entities, TMap<FEntityId, FEntityId>& InstanceIds) const;

    /** Puts an instance of Prefab in the place of Entities, the first the root, with the root's id, name, folder and
     *  place; references elsewhere to the entities move to the instance's through InstanceIds */
    [[nodiscard]] TResult<MEntity> ReplaceWithInstance(
        const TArray<MEntity>& Entities, FAssetId Prefab, const TMap<FEntityId, FEntityId>& InstanceIds) const;

    /** prefab.place */
    [[nodiscard]] TResult<FCommandResult> Place(const MCommandArguments& Arguments);

    /** prefab.apply */
    [[nodiscard]] TResult<FCommandResult> Apply(const MCommandArguments& Arguments);

    /** The step that writes Edits back and again, for the transaction that applied the instance whose root has the id
     *  Applied; every other instance follows */
    [[nodiscard]] FTransactionStep MakeFileStep(FEntityId Applied, TArray<FFileEdit> Edits) const;

    /** Writes the property at Path of Entity, part of an instance of Prefab, into the prefab's entity at its place */
    [[nodiscard]] TResult<void> ApplyProperty(MEntity Entity, FAssetId Prefab, FStringView Path) const;

    /** Writes every value of the instance whose root is Root into Prefab's world; the root keeps its own place */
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
    FPrefabCommandContext Context;
};
