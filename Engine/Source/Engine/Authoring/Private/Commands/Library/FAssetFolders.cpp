#include "Commands/Library/FAssetFolders.h"

#include "Commands/Library/FAssetFiles.h"
#include "Commands/Library/FAssetMoves.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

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
    const TResult<FString> Folder = GetFolder(Arguments, "folder", Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    const TResult<FString> Target = GetFolder(Arguments, "to", Context);
    ENGINE_RETURN_IF_ERROR(Target);
    ENGINE_RETURN_IF_ERROR(CheckIsFolder(*Folder, Context));
    if (*Folder == *Target)
    {
        return FCommandResult("The folder is there already.");
    }
    if (Target->StartsWith(FString::Format("{}/", *Folder)))
    {
        return MakeError("A folder cannot go into itself.");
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
    const TResult<FString> Folder = GetFolder(Arguments, "folder", Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    ENGINE_RETURN_IF_ERROR(CheckIsFolder(*Folder, Context));
    const TArray<FAssetEntry> Assets = GetAssetsIn(*Folder, Context);
    const TResult<FString> Broken = FAssetFiles::CheckReferences(Assets, Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Broken);
    const FString Path = FPath::Combine(Context.Assets->GetContentDirectory(), *Folder);
    const FAssetMove Move = FAssetMoves::MakeDelete(Path, EAssetMoveType::Folder, Context);
    const FString Label = FString::Format("Delete {}", FPath::GetFileName(*Folder));
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Run(Label, {Move}, FAssetId(), Context));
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

TResult<void> FAssetFolders::CheckIsFolder(FStringView Folder, const FAuthoringCommandContext& Context)
{
    const FString Path = FPath::Normalize(FPath::Combine(Context.Assets->GetContentDirectory(), Folder));
    if (!FFileSystem::IsDirectory(Path))
    {
        return MakeError("There is no folder Content/{}.", Folder);
    }

    // A scene's folder is the scene: its own commands keep the names inside right
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Context.Assets->IsFolderAsset(Entry.Type) && FPath::Normalize(FPath::GetDirectory(Entry.SourcePath)) == Path)
        {
            return MakeError("Content/{} is {}, not a folder: change it as an asset.", Folder, MAssetRegistry::GetDisplayName(Entry));
        }
    }
    return {};
}

TArray<FAssetEntry> FAssetFolders::GetAssetsIn(FStringView Folder, const FAuthoringCommandContext& Context)
{
    const FString Start = FString::Format("{}/", FPath::Normalize(FPath::Combine(Context.Assets->GetContentDirectory(), Folder)));
    TArray<FAssetEntry> Assets;
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (FPath::Normalize(Entry.SourcePath).StartsWith(Start))
        {
            Assets.Add(Entry);
        }
    }
    return Assets;
}
