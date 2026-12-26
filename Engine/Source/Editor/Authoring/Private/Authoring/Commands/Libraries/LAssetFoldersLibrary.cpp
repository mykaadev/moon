#include "Authoring/Commands/Libraries/LAssetFoldersLibrary.h"

#include "Authoring/Commands/Libraries/LAssetFilesLibrary.h"
#include "Authoring/Commands/Libraries/LAssetMovesLibrary.h"
#include "Authoring/Commands/Objects/MFreePaths.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

TResult<FCommandResult> LAssetFoldersLibrary::Create(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FString> Folder = GetFolder(Arguments, "folder", Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    const FString Path = LPathLibrary::Combine(Context.Assets->GetContentDirectory(), *Folder);
    if (LFileSystemLibrary::Exists(Path))
    {
        return MakeError("Content/{} exists already.", *Folder);
    }
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(Path));
    if (Context.OnFilesChanged)
    {
        Context.OnFilesChanged();
    }
    return FCommandResult(FString::Format("Created the folder Content/{}.", *Folder));
}

TResult<FCommandResult> LAssetFoldersLibrary::Move(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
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
    Move.Before = LPathLibrary::Combine(Content, *Folder);
    Move.After = LPathLibrary::Combine(Content, *Target);
    Move.Type = EAssetMoveType::Folder;
    const bool bRenames = LPathLibrary::GetDirectory(*Folder) == LPathLibrary::GetDirectory(*Target);
    const FString Label = FString::Format("{} {}", bRenames ? "Rename" : "Move", LPathLibrary::GetFileName(*Folder));
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Run(Label, {Move}, FAssetId(), Context));
    return FCommandResult(FString::Format("Moved Content/{} to Content/{}.", *Folder, *Target));
}

TResult<FCommandResult> LAssetFoldersLibrary::Delete(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FString> Folder = FindFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    const TArray<FAssetEntry> Assets = GetAssetsIn(*Folder, Context);
    const TResult<FString> Broken = LAssetFilesLibrary::CheckReferences(Assets, Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Broken);
    const FString Path = LPathLibrary::Combine(Context.Assets->GetContentDirectory(), *Folder);
    TArray<FAssetMove> Moves;
    MFreePaths Paths;
    Moves.Add(LAssetMovesLibrary::MakeDelete(Path, EAssetMoveType::Folder, Context, Paths));

    // The entity folders of its scenes and prefabs go with it
    for (const FAssetEntry& Entry : Assets)
    {
        const FString Owned = LAssetFilesLibrary::GetOwnFolder(Entry, Context);
        if (!Owned.IsEmpty() && LFileSystemLibrary::IsDirectory(Owned))
        {
            Moves.Add(LAssetMovesLibrary::MakeDelete(Owned, EAssetMoveType::Folder, Context, Paths));
        }
    }
    const FString Label = FString::Format("Delete {}", LPathLibrary::GetFileName(*Folder));
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Run(Label, MoveTemp(Moves), FAssetId(), Context));
    return FCommandResult(FString::Format("Deleted Content/{} with {}: it is in Saved/Deleted.{}", *Folder,
        FString::FormatCount(Assets.Num(), "asset", "assets"), *Broken));
}

TResult<FString> LAssetFoldersLibrary::GetFolder(
    const FCommandArguments& Arguments, FStringView Input, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no content folder.");
    }
    TResult<FString> Folder = LAssetCommandsLibrary::CheckFolder(Arguments.GetArgument(Input), *Context.Assets);
    if (Folder.IsOk() && Folder->IsEmpty())
    {
        return MakeError("Content itself stays: name a folder in it.");
    }
    return Folder;
}

TResult<FString> LAssetFoldersLibrary::FindFolder(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FString> Typed = GetFolder(Arguments, "folder", Context);
    ENGINE_RETURN_IF_ERROR(Typed);
    TResult<FString> Folder = FindOnDisk(*Typed, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    ENGINE_RETURN_IF_ERROR(CheckIsFree(*Folder, Context));
    return Folder;
}

TResult<FString> LAssetFoldersLibrary::FindOnDisk(FStringView Folder, const FAuthoringCommandContext& Context)
{
    // Windows finds a folder by its name in other capitals, but the assets in it are known by the name on the disk
    FString Path = LPathLibrary::Normalize(Context.Assets->GetContentDirectory());
    const int32 Start = Path.Len() + 1;
    for (const FString& Part : FString(Folder).Split("/"))
    {
        const FString Typed = LPathLibrary::Combine(Path, Part);
        const TResult<TArray<FString>> Folders = LFileSystemLibrary::ListDirectories(Path);
        const auto IsTyped = [&Typed](const FString& Other)
        {
            return Other.Equals(Typed, ECaseSensitivity::Insensitive);
        };
        const FString* const Found = Folders.IsOk() && LFileSystemLibrary::IsDirectory(Typed) ? Folders->FindByPredicate(IsTyped) : nullptr;
        if (Found == nullptr)
        {
            return MakeError("There is no folder Content/{}.", Folder);
        }

        // Where capitals matter both may be there, and the one that was typed is meant
        Path = Folders->Contains(Typed) ? Typed : *Found;
    }
    return Path.Mid(Start);
}

TResult<void> LAssetFoldersLibrary::CheckIsFree(FStringView Folder, const FAuthoringCommandContext& Context)
{
    // The first folder may be named by a scene or prefab, whose entities go only with it
    const int32 Slash = Folder.Find("/");
    const TOptional<FAssetId> Id = FAssetId::Parse(Slash == IndexNone ? Folder : Folder.Left(Slash));
    const FAssetEntry* const Owner = Id.IsSet() ? Context.Assets->FindAsset(*Id) : nullptr;
    const FString Owned = Owner != nullptr ? LAssetFilesLibrary::GetOwnFolder(*Owner, Context) : FString();
    if (Owned.IsEmpty())
    {
        return {};
    }

    // Other folders in there are the project's own
    const FString Path = LPathLibrary::Combine(Context.Assets->GetContentDirectory(), Folder);
    if (LPathLibrary::IsSame(Path, Owned) || LPathLibrary::IsInside(Path, LPathLibrary::Combine(Owned, LSceneLibrary::EntitiesFolder)))
    {
        return MakeError("Content/{} holds the entities of {}: move or delete that asset instead.", Folder,
            Context.Assets->GetDisplayPath(*Owner));
    }
    return {};
}

TArray<FAssetEntry> LAssetFoldersLibrary::GetAssetsIn(FStringView Folder, const FAuthoringCommandContext& Context)
{
    // In the capitals of the disk: where they matter, a folder that differs in them keeps its assets
    const FString Start = FString::Format("{}/", LPathLibrary::Normalize(LPathLibrary::Combine(Context.Assets->GetContentDirectory(), Folder)));
    TArray<FAssetEntry> Assets;
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (LPathLibrary::Normalize(Entry.File).StartsWith(Start))
        {
            Assets.Add(Entry);
        }
    }
    return Assets;
}
