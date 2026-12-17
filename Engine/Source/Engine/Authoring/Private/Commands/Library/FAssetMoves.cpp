#include "Commands/Library/FAssetMoves.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "Commands/Library/FWorldCommands.h"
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
    ENGINE_RETURN_IF_ERROR(MoveAll(Moves, false));
    Remember(Label, MoveTemp(Moves), Asset, Context);
    return {};
}

TResult<void> FAssetMoves::Make(TArray<FAssetMove>& Done, FAssetMove Move)
{
    ENGINE_RETURN_IF_ERROR(MoveOne(Move.Before, Move.After, Move.Type));
    Done.Add(MoveTemp(Move));
    return {};
}

void FAssetMoves::TakeBack(TArray<FAssetMove> Done, const FAuthoringCommandContext& Context)
{
    FillMade(Done, Context);
    (void)MoveAll(Done, true);
}

void FAssetMoves::Remember(
    FStringView Label, TArray<FAssetMove> Done, FAssetId Asset, const FAuthoringCommandContext& Context)
{
    FAssetChange Change;
    Change.Label = FString(Label);
    Change.Moves = MoveTemp(Done);
    Change.Asset = Asset;
    Remember(MoveTemp(Change), Context);
    NotifyChanged(Context);
}

void FAssetMoves::RememberNew(
    FStringView Label, const TArray<FString>& Sources, FAssetId Id, const FAuthoringCommandContext& Context)
{
    TArray<FAssetMove> Moves;
    for (const FString& Source : Sources)
    {
        const FAssetTypeDesc* const Type = Context.Assets->GetAssetTypes().FindByExtension(FPath::GetExtension(Source));
        FAssetMove Made;
        Made.After = Source;
        Made.Type = Type != nullptr && Type->bFolderAsset ? EAssetMoveType::FolderAsset : EAssetMoveType::File;
        Moves.Add(MoveTemp(Made));
    }
    Remember(Label, MoveTemp(Moves), Id, Context);
}

FAssetMove FAssetMoves::MakeDelete(FStringView Source, EAssetMoveType Type, const FAuthoringCommandContext& Context)
{
    const FString Content = FPath::Normalize(Context.Assets->GetContentDirectory());
    const FString Deleted = FPath::Combine(FPath::GetDirectory(Content), "Saved/Deleted");

    // What is moved: the file, or the folder that holds a scene's file
    const bool bFolderAsset = Type == EAssetMoveType::FolderAsset;
    const FString Moved = FPath::Normalize(bFolderAsset ? FPath::GetDirectory(Source) : FString(Source));
    const FString Place = FPath::GetDirectory(Moved.Mid(Content.Len() + 1));
    const FString Directory = Place.IsEmpty() ? Deleted : FPath::Combine(Deleted, Place);
    const bool bFile = Type == EAssetMoveType::File;
    const FString Free = FindFreePath(Directory, bFile ? FPath::GetBaseFileName(Moved) : FPath::GetFileName(Moved),
        bFile ? FPath::GetDottedExtension(Moved) : FString());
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

FString FAssetMoves::FindFreePath(FStringView Directory, FStringView Base, FStringView Extension)
{
    const auto GetPath = [&](FStringView Name)
    {
        return FPath::Combine(Directory, FString::Format("{}{}", Name, Extension));
    };
    const FString Name = FWorldCommands::FindFreeName(Base, '_',
        [&](FStringView Candidate)
    {
        const FString Path = GetPath(Candidate);
        return FFileSystem::Exists(Path) || FFileSystem::Exists(FAssetMetaFile::GetMetaPath(Path));
    });
    return GetPath(Name);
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

    // A change whose files are gone can never go back, so it leaves the list and the one before it can
    From.RemoveAt(From.Num() - 1);
    if (const TResult<void> Moved = MoveAll(Change.Moves, !bRedo); Moved.IsError())
    {
        return MakeError("Cannot {} {}: {}", Verb, Change.Label, Moved.GetError().Message);
    }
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

TResult<void> FAssetMoves::MoveAll(const TArray<FAssetMove>& Moves, bool bBack)
{
    for (int32 Step = 0; Step < Moves.Num(); ++Step)
    {
        const FAssetMove& Move = Moves[bBack ? Moves.Num() - 1 - Step : Step];
        TResult<void> Moved = MoveOne(bBack ? Move.After : Move.Before, bBack ? Move.Before : Move.After, Move.Type);
        if (Moved.IsOk())
        {
            continue;
        }
        while (--Step >= 0)
        {
            const FAssetMove& Done = Moves[bBack ? Moves.Num() - 1 - Step : Step];
            (void)MoveOne(bBack ? Done.Before : Done.After, bBack ? Done.After : Done.Before, Done.Type);
        }
        return Moved;
    }
    return {};
}

TResult<void> FAssetMoves::MoveOne(FStringView From, FStringView To, EAssetMoveType Type)
{
    // A scene moves as its folder, whose file and .meta then take the new name
    const bool bFolderAsset = Type == EAssetMoveType::FolderAsset;
    const FString Moved = bFolderAsset ? FPath::GetDirectory(From) : FString(From);
    const FString Target = bFolderAsset ? FPath::GetDirectory(To) : FString(To);
    if (!FFileSystem::Exists(Moved))
    {
        return MakeError("There is nothing at '{}' any more.", Moved);
    }

    // A name that changes only its capitals is the same file to the disk
    const bool bSame = FPath::Normalize(Moved).Equals(FPath::Normalize(Target), ECaseSensitivity::Insensitive);
    if (!bSame && (FFileSystem::Exists(Target) || (Type == EAssetMoveType::File && FFileSystem::Exists(FAssetMetaFile::GetMetaPath(Target)))))
    {
        return MakeError("'{}' exists already.", Target);
    }
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(Target)));
    if (Type == EAssetMoveType::File)
    {
        return MoveWithMeta(Moved, Target);
    }
    const FString File = FPath::GetFileName(From);
    if (Type == EAssetMoveType::Folder || File == FPath::GetFileName(To))
    {
        return FFileSystem::Move(Moved, Target);
    }
    ENGINE_RETURN_IF_ERROR(FFileSystem::Move(Moved, Target));
    TResult<void> Renamed = MoveWithMeta(FPath::Combine(Target, File), To);
    if (Renamed.IsError())
    {
        (void)FFileSystem::Move(Target, Moved);
    }
    return Renamed;
}

TResult<void> FAssetMoves::MoveWithMeta(FStringView From, FStringView To)
{
    ENGINE_RETURN_IF_ERROR(FFileSystem::Move(From, To));
    TResult<void> Moved = FFileSystem::Move(FAssetMetaFile::GetMetaPath(From), FAssetMetaFile::GetMetaPath(To));
    if (Moved.IsError())
    {
        (void)FFileSystem::Move(To, From);
    }
    return Moved;
}

void FAssetMoves::Remember(FAssetChange Change, const FAuthoringCommandContext& Context)
{
    if (Context.AssetHistory == nullptr)
    {
        return;
    }
    TArray<FAssetChange>& Done = Context.AssetHistory->Done;
    Done.Add(MoveTemp(Change));
    if (Done.Num() > MaxChanges)
    {
        Done.RemoveAt(0);
    }
    Context.AssetHistory->Undone.Clear();
}

void FAssetMoves::NotifyChanged(const FAuthoringCommandContext& Context)
{
    if (Context.OnFilesChanged)
    {
        Context.OnFilesChanged();
    }
}
