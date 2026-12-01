#pragma once

#include "AssetId.h"
#include "CoreMinimal.h"
#include "World/World.h"

// Who made a change, for History
enum class EChangeSource : uint8
{
    /** A person, through the editor's panels, menus and shortcuts */
    Editor,

    /** A typed command: the console, or -Exec */
    Console,

    /** A command-line tool, such as <Project>CLI, run by a person, a script or an agent */
    Tool,
};

// One change that can be undone, as History lists it
struct FTransactionInfo final
{
    /** What it did, for people, such as "Delete Entities" */
    FString Title{};

    /** Who made it */
    EChangeSource Source = EChangeSource::Editor;

    /** When it was made, in seconds on the trace clock (FTrace::Now), which starts with the program */
    double Time = 0.0;

    /** The commands it ran, as they would be typed, in order */
    TArray<FString> Commands{};
};

// The undo history of one world. A change happens inside a transaction: Begin it, call
// Modify on each entity before changing it (or Created after making one), make the change,
// and End it. The transaction keeps each entity's state before and after, as text of its
// registered components, its parent and its lasting id, so Undo and Redo set the states back.
// Entities come back with the numbers and ids they had, so later transactions still find them
//
//     Transactions.Begin("Rename Entity", EChangeSource::Editor);
//     Transactions.Modify(Ship);
//     Ship.Get<FNameComponent>().Name = "Hero";
//     Transactions.End();
//     Transactions.Undo();   // the ship is "Ship" again
//
// Transient properties and components that are not registered are not kept: undoing the
// deletion of an entity brings back its registered components only.
//
// Owner of:   the transactions, done and undone
// Writes:     Begin, Modify, Created, AddCommand, End, Undo, Redo, Clear
// Reads:      IsOpen, CanUndo, CanRedo, Num, GetDoneCount, GetInfo, GetWorld
// Events:     none
// Uses:       the world, the component registry, property text
// Saved:      nothing
class MTransactions final
{
public: // Functions
    /** The history of InWorld's changes, keeping the components that InTypes lists */
    MTransactions(MWorld& InWorld, const class MComponentRegistry& InTypes);

    ~MTransactions();

    MTransactions(const MTransactions&) = delete;
    MTransactions& operator=(const MTransactions&) = delete;

    /** Starts a transaction. Inside one, Begin and End pairs join it, so several changes undo together */
    void Begin(FStringView Title, EChangeSource Source);

    /** Keeps the state of Entity and its children before they change. Does nothing outside a transaction, or for an entity of another world */
    void Modify(FEntity Entity);

    /** Notes that Entity, just made, did not exist before, so undoing removes it */
    void Created(FEntity Entity);

    /** Adds a command line to the open transaction, for History */
    void AddCommand(FStringView Line);

    /** Ends the outermost transaction: keeps it, unless nothing changed, and forgets the undone ones */
    void End();

    /** True between Begin and its End */
    [[nodiscard]] bool IsOpen() const { return Depth > 0; }

    /** True when a done transaction can be undone */
    [[nodiscard]] bool CanUndo() const { return DoneCount > 0; }

    /** True when an undone transaction can be done again */
    [[nodiscard]] bool CanRedo() const { return DoneCount < Records.Num(); }

    /** Sets the entities back as they were before the last done transaction; ends an open one first. False when there is none */
    bool Undo();

    /** Does the last undone transaction again. False when there is none */
    bool Redo();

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

        /** Its values that differ from the defaults */
        FString Text{};

        [[nodiscard]] bool operator==(const FComponentState& Other) const = default;
    };

    /** An entity at one moment */
    struct FEntityState
    {
        /** The entity's number */
        uint32 Number = 0;

        /** False when the entity did not exist */
        bool bAlive = false;

        /** The name, to make the entity again */
        FString Name{};

        /** The lasting id */
        FEntityId Id{};

        /** The Outliner folder */
        FString Folder{};

        /** The prefab of the instance it is part of, its path there and the instance's root; an invalid prefab when it is not part of one */
        FAssetId Prefab{};
        FString PrefabPath{};
        FEntityId PrefabRoot{};

        /** The entity's own switch */
        bool bActiveSelf = true;

        /** True when the entity has a parent */
        bool bHasParent = false;

        /** The parent's number */
        uint32 ParentNumber = 0;

        /** The registered components */
        TArray<FComponentState> Components{};

        [[nodiscard]] bool operator==(const FEntityState& Other) const = default;
    };

    /** A transaction and the states of its entities */
    struct FRecord
    {
        /** What History shows */
        FTransactionInfo Info{};

        /** Each entity before the change */
        TArray<FEntityState> Before{};

        /** Each entity after it, in the same order */
        TArray<FEntityState> After{};
    };

private: // Functions
    /** The state of the entity with Number now */
    [[nodiscard]] FEntityState Capture(uint32 Number) const;

    /** Makes the entities as States say */
    void Apply(const TArray<FEntityState>& States);

    /** True when the open transaction already keeps the entity with Number */
    [[nodiscard]] bool IsKept(uint32 Number) const;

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

    /** How many Begin calls wait for their End */
    int32 Depth = 0;

    /** Grows with each change to the world */
    uint64 ChangeCount = 0;
};

// Begins a transaction and ends it when it goes out of scope
//
//     const FScopedTransaction Transaction(Transactions, "Delete Entities", EChangeSource::Editor);
class FScopedTransaction final
{
public: // Functions
    /** Begins a transaction titled Title */
    FScopedTransaction(MTransactions& InTransactions, FStringView Title, EChangeSource Source)
        : Transactions(InTransactions)
    {
        Transactions.Begin(Title, Source);
    }

    /** Ends it */
    ~FScopedTransaction() { Transactions.End(); }

    FScopedTransaction(const FScopedTransaction&) = delete;
    FScopedTransaction& operator=(const FScopedTransaction&) = delete;

private: // Variables
    /** The history */
    MTransactions& Transactions;
};
