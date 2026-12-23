#include "Commands/Library/FAssetFolders.h"

#include "Commands/Library/FAssetFiles.h"
#include "Commands/Library/FAssetMoves.h"
#include "Commands/MFreePaths.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Scenes/Library/FScene.h"

TResult<FCommandResult> FAssetFolders::Create(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FString> Folder = GetFolder(Arguments, "folder", Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    const FString Path = FPath::Combine(Context.Assets->GetContentDirectory(), *Folder);
    if (FFileSystem::Exists(Path))
    {
        return MakeError("Content/{} exists already.", *Folder);
    }
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(Path));
    if (Context.OnFilesChanged)
    {
        Context.OnFilesChanged();
    }
    return FCommandResult(FString::Format("Created the folder Content/{}.", *Folder));
}

TResult<FCommandResult> FAssetFolders::Move(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FString> Folder = FindFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    const TResult<FString> Target = GetFolder(Arguments, "to", Context);
    ENGINE_RETURN_IF_ERROR(Target);
    if (*Folder == *Target)
    {
        return FCommandResult("The folder is there already.");
    }
    if (Target->Mid(Folder->Len()).StartsWith("/"))
    {
        // It may name the folder in other capitals, which only the disk can tell
        const TResult<FString> Above = FindOnDisk(Target->Left(Folder->Len()), Context);
        if (Above.IsOk() && *Above == *Folder)
        {
            return MakeError("A folder cannot go into itself.");
        }
    }
    const FString Content(Context.Assets->GetContentDirectory());
    FAssetMove Move;
    Move.Before = FPath::Combine(Content, *Folder);
    Move.After = FPath::Combine(Content, *Target);
    Move.Type = EAssetMoveType::Folder;
    const bool bRenames = FPath::GetDirectory(*Folder) == FPath::GetDirectory(*Target);
    const FString Label = FString::Format("{} {}", bRenames ? "Rename" : "Move", FPath::GetFileName(*Folder));
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Run(Label, {Move}, FAssetId(), Context));
    return FCommandResult(FString::Format("Moved Content/{} to Content/{}.", *Folder, *Target));
}

TResult<FCommandResult> FAssetFolders::Delete(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FString> Folder = FindFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    const TArray<FAssetEntry> Assets = GetAssetsIn(*Folder, Context);
    const TResult<FString> Broken = FAssetFiles::CheckReferences(Assets, Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Broken);
    const FString Path = FPath::Combine(Context.Assets->GetContentDirectory(), *Folder);
    TArray<FAssetMove> Moves;
    MFreePaths Paths;
    Moves.Add(FAssetMoves::MakeDelete(Path, EAssetMoveType::Folder, Context, Paths));

    // The entity folders of its scenes and prefabs go with it
    for (const FAssetEntry& Entry : Assets)
    {
        const FString Owned = FAssetFiles::GetOwnFolder(Entry, Context);
        if (!Owned.IsEmpty() && FFileSystem::IsDirectory(Owned))
        {
            Moves.Add(FAssetMoves::MakeDelete(Owned, EAssetMoveType::Folder, Context, Paths));
        }
    }
    const FString Label = FString::Format("Delete {}", FPath::GetFileName(*Folder));
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Run(Label, MoveTemp(Moves), FAssetId(), Context));
    return FCommandResult(FString::Format("Deleted Content/{} with {}: it is in Saved/Deleted.{}", *Folder,
        FString::FormatCount(Assets.Num(), "asset", "assets"), *Broken));
}

TResult<FString> FAssetFolders::GetFolder(
    const MCommandArguments& Arguments, FStringView Input, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no content folder.");
    }
    TResult<FString> Folder = FAssetCommands::CheckFolder(Arguments.GetArgument(Input), *Context.Assets);
    if (Folder.IsOk() && Folder->IsEmpty())
    {
        return MakeError("Content itself stays: name a folder in it.");
    }
    return Folder;
}

TResult<FString> FAssetFolders::FindFolder(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FString> Typed = GetFolder(Arguments, "folder", Context);
    ENGINE_RETURN_IF_ERROR(Typed);
    TResult<FString> Folder = FindOnDisk(*Typed, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    ENGINE_RETURN_IF_ERROR(CheckIsFree(*Folder, Context));
    return Folder;
}

TResult<FString> FAssetFolders::FindOnDisk(FStringView Folder, const FAuthoringCommandContext& Context)
{
    // Windows finds a folder by its name in other capitals, but the assets in it are known by the name on the disk
    FString Path = FPath::Normalize(Context.Assets->GetContentDirectory());
    const int32 Start = Path.Len() + 1;
    for (const FString& Part : FString(Folder).Split("/"))
    {
        const FString Typed = FPath::Combine(Path, Part);
        const TResult<TArray<FString>> Folders = FFileSystem::ListDirectories(Path);
        const auto IsTyped = [&Typed](const FString& Other)
        {
            return Other.Equals(Typed, ECaseSensitivity::Insensitive);
        };
        const FString* const Found = Folders.IsOk() && FFileSystem::IsDirectory(Typed) ? Folders->FindByPredicate(IsTyped) : nullptr;
        if (Found == nullptr)
        {
            return MakeError("There is no folder Content/{}.", Folder);
        }

        // Where capitals matter both may be there, and the one that was typed is meant
        Path = Folders->Contains(Typed) ? Typed : *Found;
    }
    return Path.Mid(Start);
}

TResult<void> FAssetFolders::CheckIsFree(FStringView Folder, const FAuthoringCommandContext& Context)
{
    // The first folder may be named by a scene or prefab, whose entities go only with it
    const int32 Slash = Folder.Find("/");
    const TOptional<FAssetId> Id = FAssetId::Parse(Slash == IndexNone ? Folder : Folder.Left(Slash));
    const FAssetEntry* const Owner = Id.IsSet() ? Context.Assets->FindAsset(*Id) : nullptr;
    const FString Owned = Owner != nullptr ? FAssetFiles::GetOwnFolder(*Owner, Context) : FString();
    if (Owned.IsEmpty())
    {
        return {};
    }

    // Other folders in there are the project's own
    const FString Path = FPath::Combine(Context.Assets->GetContentDirectory(), Folder);
    if (FPath::IsSame(Path, Owned) || FPath::IsInside(Path, FPath::Combine(Owned, FScene::EntitiesFolder)))
    {
        return MakeError("Content/{} holds the entities of {}: move or delete that asset instead.", Folder,
            Context.Assets->GetDisplayPath(*Owner));
    }
    return {};
}

TArray<FAssetEntry> FAssetFolders::GetAssetsIn(FStringView Folder, const FAuthoringCommandContext& Context)
{
    // In the capitals of the disk: where they matter, a folder that differs in them keeps its assets
    const FString Start = FString::Format("{}/", FPath::Normalize(FPath::Combine(Context.Assets->GetContentDirectory(), Folder)));
    TArray<FAssetEntry> Assets;
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (FPath::Normalize(Entry.File).StartsWith(Start))
        {
            Assets.Add(Entry);
        }
    }
    return Assets;
}
