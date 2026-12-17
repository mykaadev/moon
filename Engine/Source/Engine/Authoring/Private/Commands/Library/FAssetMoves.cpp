#include "Commands/Library/FAssetMoves.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "Commands/Library/FAssetChangeFile.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "SceneEditing/MSceneDocument.h"

/** The most changes of files that can be undone */
static constexpr int32 MaxChanges = 100;

TResult<void> FAssetMoves::Run(
    FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context)
{
    for (const FAssetMove& Move : Moves)
    {
        ENGINE_RETURN_IF_ERROR(CheckNotOpen(Move.Before, Move.Type, Context));
    }
    ENGINE_RETURN_IF_ERROR(MoveAll(Moves, false, Context));
    Remember(FAssetChange(FString(Label), MoveTemp(Moves), Asset), Context);
    return {};
}

TResult<void> FAssetMoves::Make(TArray<FAssetMove>& Moves, FAssetMove Move, const FAuthoringCommandContext& Context)
{
    // What an earlier change left half done goes back first, or its record would be lost
    const FStringView Content = Context.Assets->GetContentDirectory();
    if (Moves.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(FAssetChangeFile::TakeBack(Content));
    }
    const bool bNew = Move.Before.IsEmpty();
    if (!bNew)
    {
        ENGINE_RETURN_IF_ERROR(CheckMove(Move));
    }
    Moves.Add(MoveTemp(Move));
    ENGINE_RETURN_IF_ERROR(FAssetChangeFile::Write(Content, Moves));
    return bNew ? TResult<void>() : MoveOne(Moves.Last());
}

TResult<void> FAssetMoves::Finish(
    FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context)
{
    if (const TResult<void> Cleared = FAssetChangeFile::Clear(Context.Assets->GetContentDirectory()); Cleared.IsError())
    {
        return Fail(Cleared.GetError(), Context);
    }
    Remember(FAssetChange(FString(Label), MoveTemp(Moves), Asset), Context);
    return {};
}

FError FAssetMoves::Fail(const FError& Error, const FAuthoringCommandContext& Context)
{
    const TResult<bool> Back = FAssetChangeFile::TakeBack(Context.Assets->GetContentDirectory());
    return Back.IsOk() ? Error : MakeError("{} {}", Error.Message, Back.GetError().Message);
}

FAssetMove FAssetMoves::MakeDelete(FStringView Source, EAssetMoveType Type, const FAuthoringCommandContext& Context)
{
    // What is moved: the file, or the folder that holds a scene's file
    const bool bFolderAsset = Type == EAssetMoveType::FolderAsset;
    const FString Free = FAssetChangeFile::FindDeletedPath(Context.Assets->GetContentDirectory(),
        bFolderAsset ? FPath::GetDirectory(Source) : FString(Source), Type == EAssetMoveType::File);
    FAssetMove Move;
    Move.Before = FString(Source);
    Move.After = bFolderAsset ? FPath::Combine(Free, FPath::GetFileName(Source)) : Free;
    Move.Type = Type;
    return Move;
}

EAssetMoveType FAssetMoves::GetMoveType(FName Type, const FAuthoringCommandContext& Context)
{
    return Context.Assets->IsFolderAsset(Type) ? EAssetMoveType::FolderAsset : EAssetMoveType::File;
}

TResult<void> FAssetMoves::CheckNotOpen(
    FStringView Path, EAssetMoveType Type, const FAuthoringCommandContext& Context)
{
    TArray<MSceneDocument*> Documents = Context.GetDocuments ? Context.GetDocuments() : TArray<MSceneDocument*>();
    if (Context.GetScene)
    {
        Documents.AddUnique(&Context.GetScene());
    }
    const FString Moved = FPath::Normalize(Path);
    for (const MSceneDocument* const Document : Documents)
    {
        if (Document == nullptr || Document->IsUntitled())
        {
            continue;
        }
        const FString File = FPath::Normalize(Document->GetSceneFile());
        const bool bInside = Type == EAssetMoveType::Folder && File.StartsWith(FString::Format("{}/", Moved));
        if (File != Moved && !bInside)
        {
            continue;
        }
        return Document == Documents[0]
            ? MakeError("{} is the open scene: open another scene first.", Document->GetName())
            : MakeError("{} is open: close its tab first.", Document->GetName());
    }
    return {};
}

TResult<FCommandResult> FAssetMoves::Undo(const MCommandArguments&, const FAuthoringCommandContext& Context)
{
    return Replay(false, Context);
}

TResult<FCommandResult> FAssetMoves::Redo(const MCommandArguments&, const FAuthoringCommandContext& Context)
{
    return Replay(true, Context);
}

TResult<FCommandResult> FAssetMoves::Replay(bool bRedo, const FAuthoringCommandContext& Context)
{
    const FStringView Verb = bRedo ? "redo" : "undo";
    if (Context.AssetHistory == nullptr || Context.Assets == nullptr)
    {
        return MakeError("This tool keeps no changes of assets to {}.", Verb);
    }
    TArray<FAssetChange>& From = bRedo ? Context.AssetHistory->Undone : Context.AssetHistory->Done;
    TArray<FAssetChange>& To = bRedo ? Context.AssetHistory->Done : Context.AssetHistory->Undone;
    if (From.IsEmpty())
    {
        return MakeError("There is no change of an asset to {}.", Verb);
    }
    FAssetChange Change = From.Last();
    for (const FAssetMove& Move : Change.Moves)
    {
        ENGINE_RETURN_IF_ERROR(CheckNotOpen(bRedo ? Move.Before : Move.After, Move.Type, Context));
    }
    FillMade(Change.Moves, Context);

    if (const TResult<void> Moved = MoveAll(Change.Moves, !bRedo, Context); Moved.IsError())
    {
        // A change whose files are gone can never go back, so it leaves the list and the one before it can. One that
        // is only in the way of another file stays
        const auto IsGone = [bRedo](const FAssetMove& Move)
        {
            return !FFileSystem::Exists(bRedo ? Move.Before : Move.After);
        };
        if (Change.Moves.ContainsByPredicate(IsGone))
        {
            From.RemoveAt(From.Num() - 1);
        }
        return MakeError("Cannot {} {}: {}", Verb, Change.Label, Moved.GetError().Message);
    }
    From.RemoveAt(From.Num() - 1);
    FCommandResult Result = FCommandResult(FString::Format("{} {}.", bRedo ? "Redid" : "Undid", Change.Label));
    Result.Asset = Change.Asset.Guid;
    To.Add(MoveTemp(Change));
    NotifyChanged(Context);
    return Result;
}

void FAssetMoves::FillMade(TArray<FAssetMove>& Moves, const FAuthoringCommandContext& Context)
{
    for (FAssetMove& Move : Moves)
    {
        if (Move.Before.IsEmpty())
        {
            Move.Before = MakeDelete(Move.After, Move.Type, Context).After;
        }
    }
}

TResult<void> FAssetMoves::MoveAll(
    const TArray<FAssetMove>& Moves, bool bBack, const FAuthoringCommandContext& Context)
{
    TArray<FAssetMove> Steps;
    for (int32 Step = 0; Step < Moves.Num(); ++Step)
    {
        FAssetMove Move = Moves[bBack ? Moves.Num() - 1 - Step : Step];
        if (bBack)
        {
            Swap(Move.Before, Move.After);
        }
        Steps.Add(MoveTemp(Move));
    }

    // Written down first, so a crash in between leaves what the next start needs to take it back
    const FStringView Content = Context.Assets->GetContentDirectory();
    ENGINE_RETURN_IF_ERROR(FAssetChangeFile::TakeBack(Content));
    ENGINE_RETURN_IF_ERROR(FAssetChangeFile::Write(Content, Steps));
    TResult<void> Moved;
    for (int32 Step = 0; Step < Steps.Num() && Moved.IsOk(); ++Step)
    {
        Moved = CheckMove(Steps[Step]);
        if (Moved.IsOk())
        {
            Moved = MoveOne(Steps[Step]);
            continue;
        }

        // Its files never moved, so what is in their place is not theirs, and stays where it is
        Steps.SetNum(Step);
        ENGINE_RETURN_IF_ERROR(FAssetChangeFile::Write(Content, Steps));
    }
    if (Moved.IsOk())
    {
        Moved = FAssetChangeFile::Clear(Content);
    }
    return Moved.IsOk() ? Moved : TResult<void>(Fail(Moved.GetError(), Context));
}

TResult<void> FAssetMoves::CheckMove(const FAssetMove& Move)
{
    const bool bFolderAsset = Move.Type == EAssetMoveType::FolderAsset;
    const FString Moved = bFolderAsset ? FPath::GetDirectory(Move.Before) : Move.Before;
    const FString Target = bFolderAsset ? FPath::GetDirectory(Move.After) : Move.After;
    if (!FFileSystem::Exists(Moved))
    {
        return MakeError("There is nothing at '{}' any more.", Moved);
    }

    // A name that changes only its capitals is the same file to the disk
    const bool bFile = Move.Type == EAssetMoveType::File;
    const bool bSame = FPath::Normalize(Moved).Equals(FPath::Normalize(Target), ECaseSensitivity::Insensitive);
    if (!bSame && (FFileSystem::Exists(Target) || (bFile && FFileSystem::Exists(FAssetMetaFile::GetMetaPath(Target)))))
    {
        return MakeError("'{}' exists already.", Target);
    }
    return {};
}

TResult<void> FAssetMoves::MoveOne(const FAssetMove& Move)
{
    // A scene moves as its folder, whose file and .meta then take the new name
    const bool bFolderAsset = Move.Type == EAssetMoveType::FolderAsset;
    const FString Moved = bFolderAsset ? FPath::GetDirectory(Move.Before) : Move.Before;
    const FString Target = bFolderAsset ? FPath::GetDirectory(Move.After) : Move.After;
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(Target)));
    if (Move.Type == EAssetMoveType::File)
    {
        return MoveWithMeta(Moved, Target);
    }
    ENGINE_RETURN_IF_ERROR(FFileSystem::Move(Moved, Target));
    const FString File = FPath::GetFileName(Move.Before);
    return !bFolderAsset || File == FPath::GetFileName(Move.After) ? TResult<void>()
                                                                   : MoveWithMeta(FPath::Combine(Target, File), Move.After);
}

TResult<void> FAssetMoves::MoveWithMeta(FStringView From, FStringView To)
{
    ENGINE_RETURN_IF_ERROR(FFileSystem::Move(From, To));
    return FFileSystem::Move(FAssetMetaFile::GetMetaPath(From), FAssetMetaFile::GetMetaPath(To));
}

void FAssetMoves::Remember(FAssetChange Change, const FAuthoringCommandContext& Context)
{
    if (Context.AssetHistory != nullptr)
    {
        TArray<FAssetChange>& Done = Context.AssetHistory->Done;
        Done.Add(MoveTemp(Change));
        if (Done.Num() > MaxChanges)
        {
            Done.RemoveAt(0);
        }
        Context.AssetHistory->Undone.Clear();
    }
    NotifyChanged(Context);
}

void FAssetMoves::NotifyChanged(const FAuthoringCommandContext& Context)
{
    if (Context.OnFilesChanged)
    {
        Context.OnFilesChanged();
    }
}
