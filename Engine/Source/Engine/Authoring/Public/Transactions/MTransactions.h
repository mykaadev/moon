#pragma once

#include "Commands/MCommandHistory.h"
#include "Components/Data/Components.h"
#include "CoreMinimal.h"
#include "Transactions/TransactionsTypes.h"
#include "World/MWorld.h"

// The undo history of one world. A change happens inside a transaction: Begin it, call
// Modify on each entity before changing it (or Created after making one), make the change,
// and End it. The transaction keeps each entity's state before and after, as text of its
// registered components, its parent and its lasting id, so Undo and Redo set the states back.
// Entities are found again by their lasting ids; one that comes back is a new entity with its old id
//
//     Transactions.Begin("Rename Entity", EChangeSource::Editor);
//     Transactions.Modify(Ship);
//     Ship.SetName("Hero");
//     Transactions.End();
//     TResult<void> Undone = Transactions.Undo();   // the ship is "Ship" again
//
// A change outside the world, such as to a file, joins the transaction as a step that can take it back
//
// Transient properties and components that are not registered are not kept: undoing the
// deletion of an entity brings back its registered components only.
class MTransactions final : public MCommandHistory
{
public: // Functions
    /** The history of InWorld's changes, keeping the components that InTypes lists */
    MTransactions(MWorld& InWorld, const class MComponentRegistry& InTypes);

    /** Ends the history; a transaction still open is dropped from it with a warning, its change left as it is */
    ~MTransactions() override;

    /** The history that Commands record into; checks that it is a world's transactions */
    [[nodiscard]] static MTransactions& FromCommands(const class MCommands& Commands);

    MTransactions(const MTransactions&) = delete;
    MTransactions& operator=(const MTransactions&) = delete;

    /** Starts a transaction. Inside one, Begin and End pairs join it, so several changes undo together */
    void Begin(FStringView Title, EChangeSource Source) override;

    /** Keeps the state of Entity and its children before they change. Does nothing outside a transaction, or for an
     *  entity of another world */
    void Modify(MEntity Entity);

    /** Notes that Entity, just made, did not exist before, so undoing removes it */
    void Created(MEntity Entity);

    /** Adds Step, a change already made outside the world, to the open transaction: Undo and Redo run it before they
     *  change the world. Does nothing outside a transaction */
    void AddStep(FTransactionStep Step);

    /** Adds a command line to the open transaction, for History */
    void AddCommand(FStringView Line) override;

    /** Ends the outermost transaction: keeps it, unless nothing changed, and forgets the undone ones */
    void End() override;

    /** Puts everything back as it was when the outermost transaction began, and forgets that one; the undone ones stay.
     *  Does nothing when none is open */
    void Cancel();

    /** True between Begin and its End */
    [[nodiscard]] bool IsOpen() const { return Depth > 0; }

    /** True when a done transaction can be undone */
    [[nodiscard]] bool CanUndo() const { return DoneCount > 0; }

    /** True when an undone transaction can be done again */
    [[nodiscard]] bool CanRedo() const { return DoneCount < Records.Num(); }

    /** Sets the entities back as they were before the last done transaction; ends an open one first. Fails when there
     *  is none, or when a step outside the world cannot be taken back, and then changes nothing */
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

    /** A number that grows each time the world changes through the history: a transaction kept, undone or done again */
    [[nodiscard]] uint64 GetChangeCount() const { return ChangeCount; }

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
        TOptional<FPrefabLinkComponent> Link;

        /** What its object file says that the scene could not use; not set when there is nothing */
        TOptional<FUnreadObjectComponent> Unread;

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
    [[nodiscard]] FEntityState Capture(MEntity Entity);

    /** The state of each entity of the open transaction now, in the order of its states */
    [[nodiscard]] TArray<FEntityState> CaptureOpen();

    /** Makes the entities that are as Current be as Wanted, entry by entry */
    void Apply(const TArray<FEntityState>& Wanted, const TArray<FEntityState>& Current);

    /** Takes back the steps of Record, the last one first, or makes them again in order; when one fails, the others go
     *  back as they were */
    [[nodiscard]] static TResult<void> RunSteps(const FRecord& Record, bool bUndo);

    /** Gives Entity the name and components State keeps, each property reset to its default before its text is read */
    void ApplyComponents(MEntity Entity, const FEntityState& State);

    /** Gives Entity the folder, prefab link, switch and parent State keeps */
    void ApplyPlacement(MEntity Entity, const FEntityState& State);

    /** True when the open transaction already keeps Entity */
    [[nodiscard]] bool IsKept(MEntity Entity) const;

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
    TArray<MEntity> OpenEntities;

    /** How many Begin calls wait for their End */
    int32 Depth = 0;

    /** Grows with each change to the world */
    uint64 ChangeCount = 0;
};
