#include "Authoring/Commands/Libraries/LAssetChangeFileLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Libraries/LAssetTablesLibrary.h"
#include "Authoring/Commands/Objects/MFreePaths.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Toml/Libraries/LTomlWriterLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"

/** The names of EAssetMoveType in the file, by its values */
static constexpr FStringView TypeNames[] = {"File", "Folder"};

/** Ends each record, so one that a crash cut off is told from a whole one */
static constexpr FStringView RecordEnd = "\n\n";

TResult<void> LAssetChangeFileLibrary::Write(FStringView ContentDirectory, TArrayView<const FAssetMove> Moves)
{
    return LFileSystemLibrary::WriteTextFile(GetFile(ContentDirectory), MakeRecord(ContentDirectory, Moves));
}

TResult<void> LAssetChangeFileLibrary::Append(FStringView ContentDirectory, TArrayView<const FAssetMove> Moves)
{
    return LFileSystemLibrary::AppendTextFile(GetFile(ContentDirectory), MakeRecord(ContentDirectory, Moves));
}

FString LAssetChangeFileLibrary::MakeRecord(FStringView ContentDirectory, TArrayView<const FAssetMove> Moves)
{
    // The paths start at the project, so a moved project still gets its files back
    const FString Project = FString::Format("{}/", LPathLibrary::GetDirectory(LPathLibrary::Normalize(ContentDirectory)));
    TArray<FString> Before;
    TArray<FString> After;
    TArray<FString> Types;
    for (const FAssetMove& Move : Moves)
    {
        const FString From = LPathLibrary::Normalize(Move.Before);
        const FString To = LPathLibrary::Normalize(Move.After);
        Before.Add(From.StartsWith(Project) ? From.Mid(Project.Len()) : From);
        After.Add(To.StartsWith(Project) ? To.Mid(Project.Len()) : To);
        Types.Add(FString(TypeNames[static_cast<int32>(Move.Type)]));
    }
    FString Text = "[[Change]]\n";
    Text += LTomlWriterLibrary::Line("Before", LTomlWriterLibrary::Strings(Before));
    Text += LTomlWriterLibrary::Line("After", LTomlWriterLibrary::Strings(After));
    Text += FString::Format("Types = {}{}", LTomlWriterLibrary::Strings(Types), RecordEnd);
    return Text;
}

TResult<void> LAssetChangeFileLibrary::Clear(FStringView ContentDirectory)
{
    return LFileSystemLibrary::DeleteFile(GetFile(ContentDirectory));
}

TResult<bool> LAssetChangeFileLibrary::TakeBack(FStringView ContentDirectory)
{
    const FString File = GetFile(ContentDirectory);
    if (!LFileSystemLibrary::IsFile(File))
    {
        return false;
    }
    const TResult<TArray<FAssetMove>> Moves = Read(File, LPathLibrary::GetDirectory(LPathLibrary::Normalize(ContentDirectory)));
    ENGINE_RETURN_IF_ERROR(Moves);

    // The last one first. One that another program holds does not stop the others
    TResult<void> Result;
    MFreePaths Paths;
    for (int32 Index = Moves->Num() - 1; Index >= 0; --Index)
    {
        if (TResult<void> Back = TakeBackOne((*Moves)[Index], ContentDirectory, Paths); Back.IsError())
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

FString LAssetChangeFileLibrary::GetDeletedDirectory(FStringView ContentDirectory)
{
    return LPathLibrary::Combine(LPathLibrary::GetDirectory(LPathLibrary::Normalize(ContentDirectory)), "Saved/Deleted");
}

FString LAssetChangeFileLibrary::TakeDeletedPath(FStringView ContentDirectory, FStringView Path, bool bFile, MFreePaths& Paths)
{
    const FString Content = LPathLibrary::Normalize(ContentDirectory);
    // A row of a table becomes a file of its own there
    const FString Moved = LAssetTablesLibrary::GetShownPath(LPathLibrary::Normalize(Path));
    const FString Deleted = GetDeletedDirectory(Content);
    const FString Place = LPathLibrary::GetDirectory(Moved.Mid(Content.Len() + 1));
    const FString Directory = Place.IsEmpty() ? Deleted : LPathLibrary::Combine(Deleted, Place);
    return Paths.Take(Directory, bFile ? LPathLibrary::GetBaseFileName(Moved) : LPathLibrary::GetFileName(Moved),
        bFile ? LPathLibrary::GetDottedExtension(Moved) : FString());
}

FString LAssetChangeFileLibrary::GetFile(FStringView ContentDirectory)
{
    return LPathLibrary::Combine(LPathLibrary::GetDirectory(LPathLibrary::Normalize(ContentDirectory)), "Saved/AssetChange.toml");
}

TResult<TArray<FAssetMove>> LAssetChangeFileLibrary::Read(FStringView File, FStringView Project)
{
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(File);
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
        Move.Before = Before[Index].IsEmpty() ? FString() : LPathLibrary::Combine(Project, Before[Index]);
        Move.After = LPathLibrary::Combine(Project, After[Index]);
        for (int32 Type = 0; Type < static_cast<int32>(std::size(TypeNames)); ++Type)
        {
            Move.Type = Types[Index] == TypeNames[Type] ? static_cast<EAssetMoveType>(Type) : Move.Type;
        }
        Moves.Add(MoveTemp(Move));
    }
    return Moves;
}

TResult<void> LAssetChangeFileLibrary::TakeBackOne(const FAssetMove& Move, FStringView ContentDirectory, MFreePaths& Paths)
{
    // Something new, perhaps half of it, goes to the deleted files; what was not made takes no place there
    if (Move.Before.IsEmpty())
    {
        return LAssetFileLibrary::Exists(Move.After)
            ? PutBack(Move.After, TakeDeletedPath(ContentDirectory, Move.After, Move.Type == EAssetMoveType::File, Paths))
            : TResult<void>();
    }
    return PutBack(Move.After, Move.Before);
}

TResult<void> LAssetChangeFileLibrary::PutBack(FStringView From, FStringView To)
{
    // A move into a table or out of it writes the asset in its new place before it takes the old one away.
    // Cut off in between, it is in both, and the new one goes
    const bool bTable = LAssetTablesLibrary::IsRow(From) || LAssetTablesLibrary::IsRow(To);
    if (const FAssetId Id = bTable ? LAssetFileLibrary::LoadMetaOf(From).Id : FAssetId(); Id.IsValid() && LAssetFileLibrary::LoadMetaOf(To).Id == Id)
    {
        return LAssetTablesLibrary::IsRow(From) ? LAssetTablesLibrary::RemoveRow(From) : LFileSystemLibrary::DeleteFile(From);
    }

    // A name that changes only its capitals finds itself
    if (!LAssetFileLibrary::Exists(From) || (!LPathLibrary::IsSame(From, To) && LAssetFileLibrary::Exists(To)))
    {
        return {};
    }
    return LAssetFileLibrary::Move(From, To);
}
