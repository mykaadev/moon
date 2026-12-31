#pragma once

#include "Authoring/Transactions/Types/TransactionsTypes.h"
#include "Core/Commands/Interfaces/ICommandHistory.h"
#include "Core/CoreMinimal.h"

// An undo history. By itself it keeps outside steps, such as files that changed; a derived one adds what else it can take back
class MHistory : public ICommandHistory
{
public: // Functions
    /** An empty history */
    MHistory() = default;

    /** Ends the history; a transaction still open is dropped with a warning */
    ~MHistory() override;

    MHistory(const MHistory&) = delete;
    MHistory& operator=(const MHistory&) = delete;

    /** The history that Commands record into; checks that there is one */
    [[nodiscard]] static MHistory& FromCommands(const class MCommandRegistry& Commands);

    /** Starts a transaction. Inside one, Begin and End pairs join it, so several changes undo together */
    void Begin(FStringView Title, EChangeSource Source) override;

    /** Adds Step, an outside change already made, to the open transaction; ignored outside one. Asset is what it is about, if any */
    void AddStep(FTransactionStep Step, FAssetId Asset = FAssetId());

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

    /** Takes back the last done transaction. When a step fails, everything stays as it was; one with a lost step is then forgotten */
    TResult<void> Undo();

    /** Does the last undone transaction again. Fails as Undo does */
    TResult<void> Redo();

    /** The number of transactions kept, done and undone */
    [[nodiscard]] int32 Num() const { return Records.Num(); }

    /** How many transactions, from the oldest, are done; the rest were undone and can be done again */
    [[nodiscard]] int32 GetDoneCount() const { return DoneCount; }

    /** The transaction at Index, the oldest first */
    [[nodiscard]] const FTransactionInfo& GetInfo(int32 Index) const { return Records[Index].Info; }

    /** Forgets every transaction */
    virtual void Clear();

    /** A number that grows each time something changes through the history */
    [[nodiscard]] uint64 GetChangeCount() const { return ChangeCount; }

    /** The most transactions kept; the oldest go first */
    static constexpr int32 MaxTransactions = 100;

protected: // Functions
    /**
     * Gives what the derived history kept since the transaction began, and starts afresh; null when none of it changed.
     * It runs after the outside steps, back with true and again with false, and cannot fail
     */
    [[nodiscard]] virtual TFunction<void(bool bBack)> TakeOwn() { return {}; }

    /** Counts a change, once it was made */
    virtual void AddChange() { ++ChangeCount; }

private: // Types
    /** A transaction and how to take it back */
    struct FRecord
    {
        /** What History shows */
        FTransactionInfo Info;

        /** Its outside parts, in the order they were made */
        TArray<FTransactionStep> Steps;

        /** The part of the derived history; null when it has none */
        TFunction<void(bool bBack)> Own{};
    };

private: // Functions
    /** Runs the transaction at Index back or again, and forgets it when it failed and never can */
    [[nodiscard]] TResult<void> RunKept(int32 Index, bool bBack);

    /** Runs Record back or again; when a step fails, the others are as they were */
    [[nodiscard]] static TResult<void> Run(const FRecord& Record, bool bBack);

private: // Variables
    /** The kept transactions, the oldest first */
    TArray<FRecord> Records;

    /** How many of Records are done */
    int32 DoneCount = 0;

    /** The transaction being made */
    FRecord Open;

    /** How many Begin calls wait for their End */
    int32 Depth = 0;

    /** Grows with each change */
    uint64 ChangeCount = 0;
};
