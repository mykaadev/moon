#pragma once

#include "Commands/Library/FAssetCommands.h"
#include "CoreMinimal.h"

// Moves the files of assets and folders, remembers each change, and takes changes back. Every command that changes
// files in Content goes through it, so a change that fails or is cut off halfway leaves the files as they were
//
//     ENGINE_RETURN_IF_ERROR(FAssetMoves::Run("Rename Crate", {Move}, Entry->Id, Context));
class FAssetMoves final
{
public: // Functions
    FAssetMoves() = delete;

    /** Makes every move of Moves or none, remembers them as one change named Label about Asset, and tells the tool */
    [[nodiscard]] static TResult<void> Run(
        FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context);

    /**
     * One step of a change whose steps are not known before: adds Move to Moves, writes that down, and moves the files.
     * For a new asset, whose Before is empty, the caller then makes the files
     */
    [[nodiscard]] static TResult<void> Make(TArray<FAssetMove>& Moves, FAssetMove Move, const FAuthoringCommandContext& Context);

    /** Ends a change that Make made, as one named Label about Asset, and tells the tool */
    [[nodiscard]] static TResult<void> Finish(
        FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context);

    /** Takes back a change that failed with Error; Error, and what could not go back yet */
    [[nodiscard]] static FError Fail(const FError& Error, const FAuthoringCommandContext& Context);

    /** The move that puts the files at Source in Saved/Deleted, under the same path and a free name */
    [[nodiscard]] static FAssetMove MakeDelete(FStringView Source, EAssetMoveType Type, const FAuthoringCommandContext& Context);

    /** How the files of an asset of the type Type move */
    [[nodiscard]] static EAssetMoveType GetMoveType(FName Type, const FAuthoringCommandContext& Context);

    /** Fails when Path, or a file under it, is open in a tab, whose document would keep the old path */
    [[nodiscard]] static TResult<void> CheckNotOpen(FStringView Path, EAssetMoveType Type, const FAuthoringCommandContext& Context);

    /** asset.undo */
    [[nodiscard]] static TResult<FCommandResult> Undo(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.redo */
    [[nodiscard]] static TResult<FCommandResult> Redo(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

private: // Functions
    /** Says where undo puts each asset that Moves made: in Saved/Deleted */
    static void FillMade(TArray<FAssetMove>& Moves, const FAuthoringCommandContext& Context);

    /** Makes every move of Moves or none, backwards with bBack */
    [[nodiscard]] static TResult<void> MoveAll(
        const TArray<FAssetMove>& Moves, bool bBack, const FAuthoringCommandContext& Context);

    /** Fails when there is nothing to move at Before, or something is at After already */
    [[nodiscard]] static TResult<void> CheckMove(const FAssetMove& Move);

    /** Moves the files at Before to After, which CheckMove found possible. A failure can leave half of it, which Fail takes back */
    [[nodiscard]] static TResult<void> MoveOne(const FAssetMove& Move);

    /** Moves the file at From and its .meta to To */
    [[nodiscard]] static TResult<void> MoveWithMeta(FStringView From, FStringView To);

    /** Takes the latest change of From to the other list, after its files went back, or forth with bRedo */
    [[nodiscard]] static TResult<FCommandResult> Replay(bool bRedo, const FAuthoringCommandContext& Context);

    /** Adds Change to the history, if there is one, where it ends what could be redone, and tells the tool */
    static void Remember(FAssetChange Change, const FAuthoringCommandContext& Context);

    /** Tells the tool that the assets' files changed */
    static void NotifyChanged(const FAuthoringCommandContext& Context);
};
