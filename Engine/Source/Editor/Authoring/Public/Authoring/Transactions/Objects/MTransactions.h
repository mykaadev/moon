#pragma once

#include "Authoring/Transactions/Types/TransactionsTypes.h"
#include "Core/Commands/Interfaces/ICommandHistory.h"
#include "Core/CoreMinimal.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CUnreadObjectComponent.h"
#include "World/Objects/MWorld.h"

// The undo history of one world
class MTransactions final : public ICommandHistory
{
public: // Functions
    /** The history of InWorld's changes, keeping the components that InTypes lists */
    MTransactions(MWorld& InWorld, const class MComponentRegistry& InTypes);

    /** Ends the history; a transaction still open is dropped with a warning */
    ~MTransactions() override;

    /** The history that Commands record into; checks that it is a world's transactions */
    [[nodiscard]] static MTransactions& FromCommands(const class MCommandRegistry& Commands);

    MTransactions(const MTransactions&) = delete;
    MTransactions& operator=(const MTransactions&) = delete;

    /** Starts a transaction. Inside one, Begin and End pairs join it, so several changes undo together */
    void Begin(FStringView Title, EChangeSource Source) override;

    /** Keeps the state of Entity and its children before they change */
    void Modify(FEntity Entity);

    /** Notes that Entity, just made, did not exist before, so undoing removes it */
    void Created(FEntity Entity);

    /** Adds Step, an outside change already made, to the open transaction; ignored outside one */
    void AddStep(FTransactionStep Step);

    /** Adds a command line to the open transaction, for History */
    void AddCommand(FStringView Line) override;

    /** Ends the outermost transaction: keeps it, unless nothing changed, and forgets the undone ones */
    void End() override;

    /** Reverts to the start of the outermost transaction, and closes the one that the matching Begin opened. What the others
     * around it change from then on is still one transaction. An error tells which outside step stayed made */
    TResult<void> Cancel() override;

    /** True between Begin and its End */
    [[nodiscard]] bool IsOpen() const override { return Depth > 0; }

    /** True when a done transaction can be undone */
    [[nodiscard]] bool CanUndo() const { return DoneCount > 0; }

    /** True when an undone transaction can be done again */
    [[nodiscard]] bool CanRedo() const { return DoneCount < Records.Num(); }

    /** Sets entities back before the last done transaction */
    TResult<void> Undo();

    /** Does the last undone transaction again. Fails as Undo does */
    TResult<void> Redo();

    /** The number of transactions kept, done and undone */
    [[nodiscard]] int32 Num() const { return Records.Num(); }

    /** How many transactions, from the oldest, are done; the rest were undone and can be done again */
    [[nodiscard]] int32 GetDoneCount() const { return DoneCount; }

    /** The transaction at Index, the oldest first */
    [[nodiscard]] const FTransactionInfo& GetInfo(int32 Index) const;

    /** Forgets every transaction */
    void Clear();

    /** The world whose changes it keeps */
    [[nodiscard]] MWorld& GetWorld() const { return World; }

    /** A number that grows each time the world changes through the history */
    [[nodiscard]] uint64 GetChangeCount() const { return ChangeCount; }

    /** The entities that changed since the change count was Since; not set when that is no longer known */
    [[nodiscard]] TOptional<TSet<FEntityId>> FindChangedSince(uint64 Since) const;

    /** The most transactions kept; the oldest go first */
    static constexpr int32 MaxTransactions = 100;

private: // Types
    /** One component of an entity, as text */
    struct FComponentState
    {
        /** The component's type */
        const struct FStructInfo* Struct = nullptr;

        /** Its name on the entity, such as "Sprite" or "Spinner-2" */
        FString Key;

        /** Its values that differ from the defaults */
        FString Text;

        [[nodiscard]] bool operator==(const FComponentState& Other) const = default;
    };

    /** An entity at one moment */
    struct FEntityState
    {
        /** False when the entity did not exist */
        bool bAlive = false;

        /** The name, to make the entity again */
        FString Name;

        /** The lasting id */
        FEntityId Id;

        /** The Outliner folder */
        FString Folder;

        /** Its link to its prefab, whole; not set when it is not part of an instance */
        TOptional<CPrefabLinkComponent> Link;

        /** What its object file says that the scene could not use; not set when there is nothing */
        TOptional<CUnreadObjectComponent> Unread;

        /** The entity's own switch */
        bool bActiveSelf = true;

        /** The parent's lasting id; invalid when it has no parent */
        FEntityId Parent;

        /** The registered components */
        TArray<FComponentState> Components;

        [[nodiscard]] bool operator==(const FEntityState& Other) const = default;
    };

    /** A transaction and the states of its entities */
    struct FRecord
    {
        /** What History shows */
        FTransactionInfo Info;

        /** Each entity before the change */
        TArray<FEntityState> Before;

        /** Each entity after it, in the same order */
        TArray<FEntityState> After;

        /** Its parts outside the world, in the order they were made */
        TArray<FTransactionStep> Steps;
    };

private: // Functions
    /** The state of Entity now, giving it and its parent lasting ids when they have none */
    [[nodiscard]] FEntityState Capture(FEntity Entity);

    /** The state of each entity of the open transaction now, in the order of its states */
    [[nodiscard]] TArray<FEntityState> CaptureOpen();

    /** Makes the entities that are as Current be as Wanted, entry by entry */
    void Apply(const TArray<FEntityState>& Wanted, const TArray<FEntityState>& Current);

    /** Undoes the steps of Record last first, or redoes them in order */
    [[nodiscard]] static TResult<void> RunSteps(const FRecord& Record, bool bUndo);

    /** Gives Entity the name and components State keeps */
    void ApplyComponents(FEntity Entity, const FEntityState& State);

    /** Gives Entity the folder, prefab link, switch and parent State keeps */
    void ApplyPlacement(FEntity Entity, const FEntityState& State);

    /** Counts a change of the entities of Record */
    void AddChange(const FRecord& Record);

    /** True when the open transaction already keeps Entity */
    [[nodiscard]] bool IsKept(FEntity Entity) const;

    /** Keeps State as what Entity was before the open transaction */
    void Keep(FEntity Entity, FEntityState State);

private: // Variables
    /** The world */
    MWorld& World;

    /** The component types to keep */
    const class MComponentRegistry& Types;

    /** The kept transactions, the oldest first */
    TArray<FRecord> Records;

    /** How many of Records are done */
    int32 DoneCount = 0;

    /** The transaction being made */
    FRecord Open;

    /** The entities of the open transaction, in the order of its states */
    TArray<FEntity> OpenEntities;

    /** Their numbers, to find one among many at once */
    TSet<uint32> OpenNumbers;

    /** How many Begin calls wait for their End */
    int32 Depth = 0;

    /** Grows with each change to the world */
    uint64 ChangeCount = 0;

    /** The entities of each of the latest changes, the oldest first; the last made ChangeCount what it is */
    TArray<TSet<FEntityId>> Changes;
};
