#include "Authoring/Commands/Libraries/LAssetMovesLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Libraries/LAssetTablesLibrary.h"
#include "Assets/Types/FAssetRow.h"
#include "Authoring/Commands/Libraries/LAssetChangeFileLibrary.h"
#include "Authoring/Commands/Objects/MFreePaths.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Authoring/Transactions/Objects/MScopedTransaction.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"

TResult<void> LAssetMovesLibrary::Run(
    FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context)
{
    for (const FAssetMove& Move : Moves)
    {
        ENGINE_RETURN_IF_ERROR(CheckNotOpen(Move.Before, Context));
    }
    ENGINE_RETURN_IF_ERROR(MoveAll(Moves, false, Context));
    Remember(Label, MoveTemp(Moves), Asset, Context);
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
        Moves.Num() == 1 ? LAssetChangeFileLibrary::Write(Content, Moves) : LAssetChangeFileLibrary::Append(Content, TArrayView<const FAssetMove>(&Moves.Last(), 1)));
    return bNew ? TResult<void>() : MoveOne(Moves.Last());
}

TResult<void> LAssetMovesLibrary::MakeAll(TArray<FAssetMove>& Moves, const TArray<FAssetMove>& More, const FAuthoringCommandContext& Context)
{
    for (const FAssetMove& Move : More)
    {
        ENGINE_RETURN_IF_ERROR(CheckMove(Move));
    }
    ENGINE_RETURN_IF_ERROR(LAssetChangeFileLibrary::Append(Context.Assets->GetContentDirectory(), More));
    Moves.Append(More);
    int32 Refused = IndexNone;
    return MoveSteps(More, Refused);
}

TResult<void> LAssetMovesLibrary::Finish(
    FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context)
{
    if (const TResult<void> Cleared = LAssetChangeFileLibrary::Clear(Context.Assets->GetContentDirectory()); Cleared.IsError())
    {
        return Fail(Cleared.GetError(), Context);
    }
    Remember(Label, MoveTemp(Moves), Asset, Context);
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
    MHistory* const History = Context.FileHistory;
    if (History == nullptr || !(bRedo ? History->CanRedo() : History->CanUndo()))
    {
        return MakeError("There is no change of an asset to {}.", Verb);
    }
    const FTransactionInfo Info = History->GetInfo(History->GetDoneCount() - (bRedo ? 0 : 1));
    if (const TResult<void> Moved = bRedo ? History->Redo() : History->Undo(); Moved.IsError())
    {
        return MakeError("Cannot {} {}: {}", Verb, Info.Title, Moved.GetError().Message);
    }
    NotifyChanged(Context);
    FCommandResult Result = FCommandResult(FString::Format("{} {}.", bRedo ? "Redid" : "Undid", Info.Title));
    Result.Asset = Info.Asset.Guid;
    return Result;
}

TResult<void> LAssetMovesLibrary::MoveAgain(TArray<FAssetMove>& Moves, bool bBack, const FAuthoringCommandContext& Context)
{
    for (const FAssetMove& Move : Moves)
    {
        ENGINE_RETURN_IF_ERROR(CheckNotOpen(bBack ? Move.After : Move.Before, Context));
    }
    FillMade(Moves, Context);
    return MoveAll(Moves, bBack, Context);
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
    int32 Refused = IndexNone;
    TResult<void> Moved = MoveSteps(Steps, Refused);
    if (Refused != IndexNone)
    {
        // Its files never moved, so what is in their place is not theirs, and stays where it is
        Steps.SetNum(Refused);
        ENGINE_RETURN_IF_ERROR(LAssetChangeFileLibrary::Write(Content, Steps));
    }
    if (Moved.IsOk())
    {
        Moved = LAssetChangeFileLibrary::Clear(Content);
    }
    return Moved.IsOk() ? Moved : TResult<void>(Fail(Moved.GetError(), Context));
}

TResult<void> LAssetMovesLibrary::MoveSteps(const TArray<FAssetMove>& Steps, int32& OutRefused)
{
    for (int32 Start = 0; Start < Steps.Num();)
    {
        const int32 Count = CountTogether(Steps, Start);
        for (int32 Step = Start; Step < Start + Count; ++Step)
        {
            if (const TResult<void> Checked = CheckMove(Steps[Step]); Checked.IsError())
            {
                // Nothing of these moved yet, so all of them count as refused
                OutRefused = Start;
                return Checked;
            }
        }
        ENGINE_RETURN_IF_ERROR(MoveTogether(TArrayView<const FAssetMove>(Steps.GetData() + Start, Count)));
        Start += Count;
    }
    return {};
}

int32 LAssetMovesLibrary::CountTogether(const TArray<FAssetMove>& Steps, int32 Start)
{
    const bool bIn = LAssetTablesLibrary::IsRow(Steps[Start].After);
    if (bIn == LAssetTablesLibrary::IsRow(Steps[Start].Before))
    {
        return 1;
    }

    // Each row one time only, as a second move of it depends on the first
    const FString Table = LAssetTablesLibrary::GetFile(bIn ? Steps[Start].After : Steps[Start].Before);
    TSet<FString> Seen;
    int32 Count = 0;
    for (int32 Step = Start; Step < Steps.Num(); ++Step, ++Count)
    {
        const FString& Row = bIn ? Steps[Step].After : Steps[Step].Before;
        const FString& Other = bIn ? Steps[Step].Before : Steps[Step].After;
        const FString Keys[] = {Row.ToLower(), Other.ToLower()};
        if (!LAssetTablesLibrary::IsRow(Row) || LAssetTablesLibrary::IsRow(Other) || LAssetTablesLibrary::GetFile(Row) != Table || Seen.Contains(Keys[0]) || Seen.Contains(Keys[1]))
        {
            break;
        }
        Seen.Add(Keys[0]);
        Seen.Add(Keys[1]);
    }
    return Count;
}

TResult<void> LAssetMovesLibrary::MoveTogether(TArrayView<const FAssetMove> Together)
{
    if (Together.Num() == 1)
    {
        return MoveOne(Together[0]);
    }

    // All in their new places first, so that nothing is lost when that fails
    const bool bIn = LAssetTablesLibrary::IsRow(Together[0].After);
    const FString Table = LAssetTablesLibrary::GetFile(bIn ? Together[0].After : Together[0].Before);
    TArray<FAssetRow> Rows;
    TArray<FString> Names;
    for (const FAssetMove& Move : Together)
    {
        TResult<FString> Text = LAssetFileLibrary::LoadWhole(Move.Before);
        ENGINE_RETURN_IF_ERROR(Text);
        if (bIn)
        {
            FAssetRow& Row = Rows.Emplace();
            Row.Name = LPathLibrary::GetBaseFileName(Move.After);
            Row.Text = Text.StealValue();
            continue;
        }
        ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Move.After)));
        ENGINE_RETURN_IF_ERROR(LAssetFileLibrary::SaveWhole(Move.After, *Text));
        Names.Add(LPathLibrary::GetBaseFileName(Move.Before));
    }
    if (!bIn)
    {
        return LAssetTablesLibrary::RemoveRows(Table, Names);
    }
    ENGINE_RETURN_IF_ERROR(LAssetTablesLibrary::PutRows(Table, Rows));
    for (const FAssetMove& Move : Together)
    {
        ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::DeleteFile(Move.Before));
    }
    return {};
}

TResult<void> LAssetMovesLibrary::CheckMove(const FAssetMove& Move)
{
    const FString& Moved = Move.Before;
    const FString& Target = Move.After;
    if (!LAssetFileLibrary::Exists(Moved))
    {
        return MakeError("There is nothing at '{}' any more.", Moved);
    }

    // A name that changes only its capitals finds itself
    if (!LPathLibrary::IsSame(Moved, Target) && LAssetFileLibrary::Exists(Target))
    {
        return MakeError("'{}' exists already.", Target);
    }
    return {};
}

TResult<void> LAssetMovesLibrary::MoveOne(const FAssetMove& Move)
{
    // An asset is one file, so it moves alone
    return LAssetFileLibrary::Move(Move.Before, Move.After);
}

void LAssetMovesLibrary::Remember(FStringView Label, TArray<FAssetMove> Moves, FAssetId Asset, const FAuthoringCommandContext& Context)
{
    if (Context.FileHistory != nullptr)
    {
        const TSharedPtr<TArray<FAssetMove>> Kept = MakeShared<TArray<FAssetMove>>(MoveTemp(Moves));
        const MScopedTransaction Transaction(*Context.FileHistory, Label, EChangeSource::Editor);
        Context.FileHistory->AddStep({[Kept, Context]() { return MoveAgain(*Kept, true, Context); },
            [Kept, Context]() { return MoveAgain(*Kept, false, Context); },
            [Kept](bool bBack)
            {
                return Kept->ContainsByPredicate([bBack](const FAssetMove& Move) { return !LAssetFileLibrary::Exists(bBack ? Move.After : Move.Before); });
            }}, Asset);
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
