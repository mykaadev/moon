#pragma once

#include "Commands/Library/FAssetCommands.h"
#include "CoreMinimal.h"

// Moves the files of assets and folders, remembers each change, and takes changes back. Every command that changes
// files in Content goes through it, so a change that fails halfway leaves the files as they were
//
//     ENGINE_RETURN_IF_ERROR(FAssetMoves::Run("Rename Crate", {Move}, Entry->Id, Context));
class FAssetMoves final
{
public: // Functions
    FAssetMoves() = delete;

    /** Makes every move of Moves or none, remembers them as one change named Label about Asset, and tells the tool */
    [[nodiscard]] static TResult<void> Run(
        FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context);

    /** Remembers that the assets at Sources, the last of them Id, were made, so undo takes them away, and tells the tool */
    static void RememberNew(
        FStringView Label, const TArray<FString>& Sources, FAssetId Id, const FAuthoringCommandContext& Context);

    /** Makes Move and adds it to Done, the moves of a change that Remember then keeps or TakeBack takes back */
    [[nodiscard]] static TResult<void> Make(TArray<FAssetMove>& Done, FAssetMove Move);

    /** Takes back the moves of Done, of a change that could not be finished */
    static void TakeBack(TArray<FAssetMove> Done, const FAuthoringCommandContext& Context);

    /** Remembers the moves of Done as one change named Label about Asset, and tells the tool */
    static void Remember(FStringView Label, TArray<FAssetMove> Done, FAssetId Asset, const FAuthoringCommandContext& Context);

    /** The move that puts the files at Source in Saved/Deleted, under the same path and a free name */
    [[nodiscard]] static FAssetMove MakeDelete(FStringView Source, EAssetMoveType Type, const FAuthoringCommandContext& Context);

    /** How the files of an asset of the type Type move */
    [[nodiscard]] static EAssetMoveType GetMoveType(FName Type, const FAuthoringCommandContext& Context);

    /** Fails when Path, or a file under it, is open in a tab, whose document would keep the old path */
    [[nodiscard]] static TResult<void> CheckNotOpen(FStringView Path, EAssetMoveType Type, const FAuthoringCommandContext& Context);

    /** A path in Directory named Base and Extension (with its dot, or empty) that no file or directory has: Base,
     *  then "Base_2", "Base_3"... with a number Base ends in counting on */
    [[nodiscard]] static FString FindFreePath(FStringView Directory, FStringView Base, FStringView Extension);

    /** asset.undo */
    [[nodiscard]] static TResult<FCommandResult> Undo(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** asset.redo */
    [[nodiscard]] static TResult<FCommandResult> Redo(
        const MCommandArguments& Arguments, const FAuthoringCommandContext& Context);

private: // Functions
    /** Says where undo puts each asset that Moves made: in Saved/Deleted */
    static void FillMade(TArray<FAssetMove>& Moves, const FAuthoringCommandContext& Context);

    /** Makes every move of Moves, backwards with bBack; when one fails, the ones before it are taken back */
    [[nodiscard]] static TResult<void> MoveAll(const TArray<FAssetMove>& Moves, bool bBack);

    /** Moves the files at From to To */
    [[nodiscard]] static TResult<void> MoveOne(FStringView From, FStringView To, EAssetMoveType Type);

    /** Moves the file at From and its .meta to To, both or neither */
    [[nodiscard]] static TResult<void> MoveWithMeta(FStringView From, FStringView To);

    /** Takes the latest change of From to the other list, after its files went back, or forth with bRedo */
    [[nodiscard]] static TResult<FCommandResult> Replay(bool bRedo, const FAuthoringCommandContext& Context);

    /** Adds Change to the history, if there is one, where it ends what could be redone */
    static void Remember(FAssetChange Change, const FAuthoringCommandContext& Context);

    /** Tells the tool that the assets' files changed */
    static void NotifyChanged(const FAuthoringCommandContext& Context);
};
