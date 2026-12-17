#include "Commands/Library/FAssetChangeFile.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "Commands/Library/FWorldCommands.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

/** The names of EAssetMoveType in the file, by its values */
static constexpr FStringView TypeNames[] = {"File", "FolderAsset", "Folder"};

TResult<void> FAssetChangeFile::Write(FStringView ContentDirectory, TArrayView<const FAssetMove> Moves)
{
    // The paths start at the project, so a project that was moved after a crash still gets its files back
    const FString Project = FString::Format("{}/", FPath::GetDirectory(FPath::Normalize(ContentDirectory)));
    TArray<FString> Before;
    TArray<FString> After;
    TArray<FString> Types;
    for (const FAssetMove& Move : Moves)
    {
        const FString From = FPath::Normalize(Move.Before);
        const FString To = FPath::Normalize(Move.After);
        Before.Add(From.StartsWith(Project) ? From.Mid(Project.Len()) : From);
        After.Add(To.StartsWith(Project) ? To.Mid(Project.Len()) : To);
        Types.Add(FString(TypeNames[static_cast<int32>(Move.Type)]));
    }
    FString Text = FTomlWriter::Table("Change", true);
    Text += FTomlWriter::Line("Before", FTomlWriter::Strings(Before));
    Text += FTomlWriter::Line("After", FTomlWriter::Strings(After));
    Text += FTomlWriter::Line("Types", FTomlWriter::Strings(Types));
    return FFileSystem::WriteTextFile(GetFile(ContentDirectory), Text);
}

TResult<void> FAssetChangeFile::Clear(FStringView ContentDirectory)
{
    return FFileSystem::DeleteFile(GetFile(ContentDirectory));
}

TResult<bool> FAssetChangeFile::TakeBack(FStringView ContentDirectory)
{
    const FString File = GetFile(ContentDirectory);
    if (!FFileSystem::IsFile(File))
    {
        return false;
    }
    const TResult<TArray<FAssetMove>> Moves = Read(File, FPath::GetDirectory(FPath::Normalize(ContentDirectory)));
    ENGINE_RETURN_IF_ERROR(Moves);

    // The last one first. One that another program holds does not stop the others
    TResult<void> Result;
    for (int32 Index = Moves->Num() - 1; Index >= 0; --Index)
    {
        if (TResult<void> Back = TakeBackOne((*Moves)[Index], ContentDirectory); Back.IsError())
        {
            Result = MoveTemp(Back);
        }
    }
    if (Result.IsError())
    {
        return MakeError("A change of asset files is not all taken back yet, and the next change tries again: {}",
            Result.GetError().Message);
    }
    ENGINE_RETURN_IF_ERROR(Clear(ContentDirectory));
    return true;
}

FString FAssetChangeFile::FindFreePath(FStringView Directory, FStringView Base, FStringView Extension)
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

FString FAssetChangeFile::FindDeletedPath(FStringView ContentDirectory, FStringView Path, bool bFile)
{
    const FString Content = FPath::Normalize(ContentDirectory);
    const FString Moved = FPath::Normalize(Path);
    const FString Deleted = FPath::Combine(FPath::GetDirectory(Content), "Saved/Deleted");
    const FString Place = FPath::GetDirectory(Moved.Mid(Content.Len() + 1));
    const FString Directory = Place.IsEmpty() ? Deleted : FPath::Combine(Deleted, Place);
    return FindFreePath(Directory, bFile ? FPath::GetBaseFileName(Moved) : FPath::GetFileName(Moved),
        bFile ? FPath::GetDottedExtension(Moved) : FString());
}

FString FAssetChangeFile::GetFile(FStringView ContentDirectory)
{
    return FPath::Combine(FPath::GetDirectory(FPath::Normalize(ContentDirectory)), "Saved/AssetChange.toml");
}

TResult<TArray<FAssetMove>> FAssetChangeFile::Read(FStringView File, FStringView Project)
{
    const TResult<FTomlNode> Root = FTomlNode::ReadFile(File);
    ENGINE_RETURN_IF_ERROR(Root);
    const FTomlNode Change = (*Root)["Change"];
    const TArray<FString> Before = Change["Before"].GetStrings();
    const TArray<FString> After = Change["After"].GetStrings();
    const TArray<FString> Types = Change["Types"].GetStrings();
    if (Before.Num() != After.Num() || Before.Num() != Types.Num())
    {
        return MakeError("'{}' does not name each move whole. Delete it when the project's assets are as you want them.", File);
    }
    TArray<FAssetMove> Moves;
    for (int32 Index = 0; Index < Before.Num(); ++Index)
    {
        FAssetMove Move;
        Move.Before = Before[Index].IsEmpty() ? FString() : FPath::Combine(Project, Before[Index]);
        Move.After = FPath::Combine(Project, After[Index]);
        for (int32 Type = 0; Type < static_cast<int32>(std::size(TypeNames)); ++Type)
        {
            Move.Type = Types[Index] == TypeNames[Type] ? static_cast<EAssetMoveType>(Type) : Move.Type;
        }
        Moves.Add(MoveTemp(Move));
    }
    return Moves;
}

TResult<void> FAssetChangeFile::TakeBackOne(const FAssetMove& Move, FStringView ContentDirectory)
{
    const bool bFile = Move.Type == EAssetMoveType::File;
    const bool bFolderAsset = Move.Type == EAssetMoveType::FolderAsset;
    const FString After = bFolderAsset ? FPath::GetDirectory(Move.After) : Move.After;
    if (Move.Before.IsEmpty())
    {
        // Something new, perhaps half of it
        const FString Deleted = FindDeletedPath(ContentDirectory, After, bFile);
        return bFile ? PutBackWithMeta(After, Deleted) : PutBack(After, Deleted);
    }
    if (bFile)
    {
        return PutBackWithMeta(After, Move.Before);
    }
    if (!bFolderAsset)
    {
        return PutBack(After, Move.Before);
    }

    // The folder, then the file in it and its .meta, which may have their new names or still the old ones
    const FString Before = FPath::GetDirectory(Move.Before);
    ENGINE_RETURN_IF_ERROR(PutBack(After, Before));
    return PutBackWithMeta(FPath::Combine(Before, FPath::GetFileName(Move.After)), Move.Before);
}

TResult<void> FAssetChangeFile::PutBack(FStringView From, FStringView To)
{
    // A name that changes only its capitals finds itself
    const bool bSame = FPath::Normalize(From).Equals(FPath::Normalize(To), ECaseSensitivity::Insensitive);
    if (!FFileSystem::Exists(From) || (!bSame && FFileSystem::Exists(To)))
    {
        return {};
    }
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(To)));
    return FFileSystem::Move(From, To);
}

TResult<void> FAssetChangeFile::PutBackWithMeta(FStringView From, FStringView To)
{
    ENGINE_RETURN_IF_ERROR(PutBack(From, To));
    return PutBack(FAssetMetaFile::GetMetaPath(From), FAssetMetaFile::GetMetaPath(To));
}
