#include "Commands/Library/FAssetChangeFile.h"

#include "Commands/Library/FWorldCommands.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

/** The names of EAssetMoveType in the file, by its values */
static constexpr FStringView TypeNames[] = {"File", "Folder"};

/** Ends each record, so one that a crash cut off is told from a whole one */
static constexpr FStringView RecordEnd = "\n\n";

TResult<void> FAssetChangeFile::Write(FStringView ContentDirectory, TArrayView<const FAssetMove> Moves)
{
    return FFileSystem::WriteTextFile(GetFile(ContentDirectory), MakeRecord(ContentDirectory, Moves));
}

TResult<void> FAssetChangeFile::Append(FStringView ContentDirectory, const FAssetMove& Move)
{
    return FFileSystem::AppendTextFile(
        GetFile(ContentDirectory), MakeRecord(ContentDirectory, TArrayView<const FAssetMove>(&Move, 1)));
}

FString FAssetChangeFile::MakeRecord(FStringView ContentDirectory, TArrayView<const FAssetMove> Moves)
{
    // The paths start at the project, so a moved project still gets its files back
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
    FString Text = "[[Change]]\n";
    Text += FTomlWriter::Line("Before", FTomlWriter::Strings(Before));
    Text += FTomlWriter::Line("After", FTomlWriter::Strings(After));
    Text += FString::Format("Types = {}{}", FTomlWriter::Strings(Types), RecordEnd);
    return Text;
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

FString FAssetChangeFile::FindFreePath(
    FStringView Directory, FStringView Base, FStringView Extension, const TSet<FString>& Taken)
{
    const auto GetPath = [&](FStringView Name)
    {
        return FPath::Combine(Directory, FString::Format("{}{}", Name, Extension));
    };
    const FString Name = FWorldCommands::FindFreeName(Base, '_',
        [&](FStringView Candidate)
    {
        const FString Path = GetPath(Candidate);
        return Taken.Contains(Path.ToLower()) || FFileSystem::Exists(Path);
    });
    return GetPath(Name);
}

FString FAssetChangeFile::GetDeletedDirectory(FStringView ContentDirectory)
{
    return FPath::Combine(FPath::GetDirectory(FPath::Normalize(ContentDirectory)), "Saved/Deleted");
}

FString FAssetChangeFile::FindDeletedPath(
    FStringView ContentDirectory, FStringView Path, bool bFile, const TSet<FString>& Taken)
{
    const FString Content = FPath::Normalize(ContentDirectory);
    const FString Moved = FPath::Normalize(Path);
    const FString Deleted = GetDeletedDirectory(Content);
    const FString Place = FPath::GetDirectory(Moved.Mid(Content.Len() + 1));
    const FString Directory = Place.IsEmpty() ? Deleted : FPath::Combine(Deleted, Place);
    return FindFreePath(Directory, bFile ? FPath::GetBaseFileName(Moved) : FPath::GetFileName(Moved),
        bFile ? FPath::GetDottedExtension(Moved) : FString(), Taken);
}

FString FAssetChangeFile::GetFile(FStringView ContentDirectory)
{
    return FPath::Combine(FPath::GetDirectory(FPath::Normalize(ContentDirectory)), "Saved/AssetChange.toml");
}

TResult<TArray<FAssetMove>> FAssetChangeFile::Read(FStringView File, FStringView Project)
{
    const TResult<FString> Text = FFileSystem::ReadTextFile(File);
    ENGINE_RETURN_IF_ERROR(Text);

    // The move of a record that was cut off was never made, as each is made after its record
    const int32 End = Text->FindLast(RecordEnd);
    const TResult<FTomlNode> Root = FTomlNode::Parse(End == IndexNone ? Text->View() : Text->View().Left(End + 1), File);
    ENGINE_RETURN_IF_ERROR(Root);

    // Editors before this one wrote a single record, as a table of its own
    const FTomlNode Changes = (*Root)["Change"];
    TArray<FString> Before;
    TArray<FString> After;
    TArray<FString> Types;
    for (const FTomlNode& Change : Changes.IsTable() ? TArray<FTomlNode>({Changes}) : Changes.GetItems())
    {
        Before.Append(Change["Before"].GetStrings());
        After.Append(Change["After"].GetStrings());
        Types.Append(Change["Types"].GetStrings());
    }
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
    // Something new, perhaps half of it, goes to the deleted files
    if (Move.Before.IsEmpty())
    {
        return PutBack(Move.After, FindDeletedPath(ContentDirectory, Move.After, Move.Type == EAssetMoveType::File));
    }
    return PutBack(Move.After, Move.Before);
}

TResult<void> FAssetChangeFile::PutBack(FStringView From, FStringView To)
{
    // A name that changes only its capitals finds itself
    if (!FFileSystem::Exists(From) || (!FPath::IsSame(From, To) && FFileSystem::Exists(To)))
    {
        return {};
    }
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(To)));
    return FFileSystem::Move(From, To);
}
