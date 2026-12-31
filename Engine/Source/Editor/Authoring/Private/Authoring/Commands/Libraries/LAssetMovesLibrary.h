#pragma once

#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Core/CoreMinimal.h"

// Moves asset and folder files, records each change and undoes them
class LAssetMovesLibrary final
{
public: // Functions
    LAssetMovesLibrary() = delete;

    /** Makes every move of Moves or none, as one change named Label */
    [[nodiscard]] static TResult<void> Run(
        FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context);

    /** Adds Move to Moves, writes it down and moves the files; the caller then makes new files */
    [[nodiscard]] static TResult<void> Make(TArray<FAssetMove>& Moves, FAssetMove Move, const FAuthoringCommandContext& Context);

    /** The same for all of More, after a first Make; rows of one table are written at once */
    [[nodiscard]] static TResult<void> MakeAll(TArray<FAssetMove>& Moves, const TArray<FAssetMove>& More, const FAuthoringCommandContext& Context);

    /** Ends a change that Make made, as one named Label about Asset, and tells the tool */
    [[nodiscard]] static TResult<void> Finish(
        FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context);

    /** Takes back a change that failed with Error; Error, and what could not go back yet */
    [[nodiscard]] static FError Fail(const FError& Error, const FAuthoringCommandContext& Context);

    /** The move that puts the files at Source in Saved/Deleted, under the same path and a free name of Paths */
    [[nodiscard]] static FAssetMove MakeDelete(
        FStringView Source, EAssetMoveType Type, const FAuthoringCommandContext& Context, class MFreePaths& Paths);

    /** Fails when Path, or a file under it, is open in a tab, whose document would keep the old path */
    [[nodiscard]] static TResult<void> CheckNotOpen(FStringView Path, const FAuthoringCommandContext& Context);

    /** asset.undo */
    [[nodiscard]] static TResult<FCommandResult> Undo(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.redo */
    [[nodiscard]] static TResult<FCommandResult> Redo(
        const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

private: // Functions
    /** Says where undo puts each asset that Moves made: in Saved/Deleted */
    static void FillMade(TArray<FAssetMove>& Moves, const FAuthoringCommandContext& Context);

    /** Makes every move of Moves or none, backwards with bBack */
    [[nodiscard]] static TResult<void> MoveAll(
        const TArray<FAssetMove>& Moves, bool bBack, const FAuthoringCommandContext& Context);

    /** Makes Steps one after the other, those of one table at once. OutRefused is the first that CheckMove refused, or IndexNone */
    [[nodiscard]] static TResult<void> MoveSteps(const TArray<FAssetMove>& Steps, int32& OutRefused);

    /** How many of Steps from Start on can be made at once: they all go into one table, or all come out of one */
    [[nodiscard]] static int32 CountTogether(const TArray<FAssetMove>& Steps, int32 Start);

    /** Makes the moves Together that CountTogether found */
    [[nodiscard]] static TResult<void> MoveTogether(TArrayView<const FAssetMove> Together);

    /** Fails when there is nothing to move at Before, or something is at After already */
    [[nodiscard]] static TResult<void> CheckMove(const FAssetMove& Move);

    /** Moves the files from Before to After, which CheckMove allowed; Fail can undo a half move */
    [[nodiscard]] static TResult<void> MoveOne(const FAssetMove& Move);

    /** Takes back the latest change, or makes the last one that was taken back again with bRedo */
    [[nodiscard]] static TResult<FCommandResult> Replay(bool bRedo, const FAuthoringCommandContext& Context);

    /** Makes the Moves of a kept change again, or backwards with bBack */
    [[nodiscard]] static TResult<void> MoveAgain(TArray<FAssetMove>& Moves, bool bBack, const FAuthoringCommandContext& Context);

    /** Keeps Moves, already made, in the history as a change named Label about Asset, and tells the tool */
    static void Remember(FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context);

    /** Tells the tool that the assets' files changed */
    static void NotifyChanged(const FAuthoringCommandContext& Context);
};
