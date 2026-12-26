#include "Authoring/Commands/Libraries/LAssetMovesLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Authoring/Commands/Libraries/LAssetChangeFileLibrary.h"
#include "Authoring/Commands/Objects/MFreePaths.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"

/** The most changes of files that can be undone */
static constexpr int32 MaxChanges = 100;

TResult<void> LAssetMovesLibrary::Run(
    FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context)
{
    for (const FAssetMove& Move : Moves)
    {
        ENGINE_RETURN_IF_ERROR(CheckNotOpen(Move.Before, Context));
    }
    ENGINE_RETURN_IF_ERROR(MoveAll(Moves, false, Context));
    Remember(FAssetChange(FString(Label), MoveTemp(Moves), Asset), Context);
    return {};
}

TResult<void> LAssetMovesLibrary::Make(TArray<FAssetMove>& Moves, FAssetMove Move, const FAuthoringCommandContext& Context)
{
    // What an earlier change left half done goes back first, or its record would be lost
    const FStringView Content = Context.Assets->GetContentDirectory();
    if (Moves.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(LAssetChangeFileLibrary::TakeBack(Content));
    }
    const bool bNew = Move.Before.IsEmpty();
    if (!bNew)
    {
        ENGINE_RETURN_IF_ERROR(CheckMove(Move));
    }
    Moves.Add(MoveTemp(Move));
    ENGINE_RETURN_IF_ERROR(
        Moves.Num() == 1 ? LAssetChangeFileLibrary::Write(Content, Moves) : LAssetChangeFileLibrary::Append(Content, Moves.Last()));
    return bNew ? TResult<void>() : MoveOne(Moves.Last());
}

TResult<void> LAssetMovesLibrary::Finish(
    FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context)
{
    if (const TResult<void> Cleared = LAssetChangeFileLibrary::Clear(Context.Assets->GetContentDirectory()); Cleared.IsError())
    {
        return Fail(Cleared.GetError(), Context);
    }
    Remember(FAssetChange(FString(Label), MoveTemp(Moves), Asset), Context);
    return {};
}

FError LAssetMovesLibrary::Fail(const FError& Error, const FAuthoringCommandContext& Context)
{
    const TResult<bool> Back = LAssetChangeFileLibrary::TakeBack(Context.Assets->GetContentDirectory());
    return Back.IsOk() ? Error : MakeError("{} {}", Error.Message, Back.GetError().Message);
}

FAssetMove LAssetMovesLibrary::MakeDelete(
    FStringView Source, EAssetMoveType Type, const FAuthoringCommandContext& Context, MFreePaths& Paths)
{
    FAssetMove Move;
    Move.Before = FString(Source);
    Move.After = LAssetChangeFileLibrary::TakeDeletedPath(Context.Assets->GetContentDirectory(), Source, Type == EAssetMoveType::File, Paths);
    Move.Type = Type;
    return Move;
}

TResult<void> LAssetMovesLibrary::CheckNotOpen(FStringView Path, const FAuthoringCommandContext& Context)
{
    TArray<MSceneDocument*> Documents = Context.GetDocuments ? Context.GetDocuments() : TArray<MSceneDocument*>();
    if (Context.GetScene)
    {
        Documents.AddUnique(&Context.GetScene());
    }
    for (const MSceneDocument* const Document : Documents)
    {
        if (Document == nullptr || Document->IsUntitled() || !LPathLibrary::IsInside(Document->GetSceneFile(), Path))
        {
            continue;
        }
        return Document == Documents[0]
            ? MakeError("{} is the open scene: open another scene first.", Document->GetName())
            : MakeError("{} is open: close its tab first.", Document->GetName());
    }
    return {};
}

TResult<FCommandResult> LAssetMovesLibrary::Undo(const FCommandArguments&, const FAuthoringCommandContext& Context)
{
    return Replay(false, Context);
}

TResult<FCommandResult> LAssetMovesLibrary::Redo(const FCommandArguments&, const FAuthoringCommandContext& Context)
{
    return Replay(true, Context);
}

TResult<FCommandResult> LAssetMovesLibrary::Replay(bool bRedo, const FAuthoringCommandContext& Context)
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
        ENGINE_RETURN_IF_ERROR(CheckNotOpen(bRedo ? Move.Before : Move.After, Context));
    }
    FillMade(Change.Moves, Context);

    if (const TResult<void> Moved = MoveAll(Change.Moves, !bRedo, Context); Moved.IsError())
    {
        // A change whose files are gone leaves the list; one merely in the way stays
        const auto IsGone = [bRedo](const FAssetMove& Move)
        {
            return !LFileSystemLibrary::Exists(bRedo ? Move.Before : Move.After);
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

void LAssetMovesLibrary::FillMade(TArray<FAssetMove>& Moves, const FAuthoringCommandContext& Context)
{
    const FStringView Content = Context.Assets->GetContentDirectory();
    MFreePaths Paths;
    for (FAssetMove& Move : Moves)
    {
        if (Move.Before.IsEmpty())
        {
            Move.Before = LAssetChangeFileLibrary::TakeDeletedPath(Content, Move.After, Move.Type == EAssetMoveType::File, Paths);
        }
    }
}

TResult<void> LAssetMovesLibrary::MoveAll(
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
    ENGINE_RETURN_IF_ERROR(LAssetChangeFileLibrary::TakeBack(Content));
    ENGINE_RETURN_IF_ERROR(LAssetChangeFileLibrary::Write(Content, Steps));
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
        ENGINE_RETURN_IF_ERROR(LAssetChangeFileLibrary::Write(Content, Steps));
    }
    if (Moved.IsOk())
    {
        Moved = LAssetChangeFileLibrary::Clear(Content);
    }
    return Moved.IsOk() ? Moved : TResult<void>(Fail(Moved.GetError(), Context));
}

TResult<void> LAssetMovesLibrary::CheckMove(const FAssetMove& Move)
{
    const FString& Moved = Move.Before;
    const FString& Target = Move.After;
    if (!LFileSystemLibrary::Exists(Moved))
    {
        return MakeError("There is nothing at '{}' any more.", Moved);
    }

    // A name that changes only its capitals finds itself
    if (!LPathLibrary::IsSame(Moved, Target) && LFileSystemLibrary::Exists(Target))
    {
        return MakeError("'{}' exists already.", Target);
    }
    return {};
}

TResult<void> LAssetMovesLibrary::MoveOne(const FAssetMove& Move)
{
    // An asset is one file, so it moves alone
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Move.After)));
    return LFileSystemLibrary::Move(Move.Before, Move.After);
}

void LAssetMovesLibrary::Remember(FAssetChange Change, const FAuthoringCommandContext& Context)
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

void LAssetMovesLibrary::NotifyChanged(const FAuthoringCommandContext& Context)
{
    if (Context.OnFilesChanged)
    {
        Context.OnFilesChanged();
    }
}
