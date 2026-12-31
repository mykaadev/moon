#include "Assets/Libraries/LAssetTablesLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"

/** What starts the line before each row; its name follows */
static constexpr FStringView RowMark = "#~ asset ";

/** What ends the path of a table in the path of its row */
static constexpr FStringView TableEnd = ".asset/";

/** How many tables stay read. A game reads the rows of a few tables, one after the other */
static constexpr int32 MaxKeptTables = 8;

// A table as it was last read
struct FKeptTable final
{
    /** Its file, and the change stamp of it then */
    FString File;
    TOptional<uint64> Stamp;

    /** Its rows, and the place of each by its name in lowercase */
    TArray<FAssetRow> Rows;
    TMap<FString, int32> Places;
};

/** The tables read last, the latest at the end */
static TArray<TSharedPtr<const FKeptTable>> KeptTables;

/** Guards KeptTables */
static MMutex KeptMutex;

/** Held while a table is read, changed and written */
static MMutex ChangeMutex;

/** Where each row that went away was, by its table and name in lowercase, so that undo puts it there again */
static TMap<FString, int32> OldPlaces;

/** The key in OldPlaces of the row Name of the table file Table */
static FString GetPlaceKey(FStringView Table, FStringView Name)
{
    return FString::Format("{}/{}", LPathLibrary::Normalize(Table), Name).ToLower();
}

/** Keeps Rows as what the table File holds since Stamp */
static TSharedPtr<const FKeptTable> KeepRows(FStringView File, TOptional<uint64> Stamp, TArray<FAssetRow> Rows)
{
    FKeptTable Read;
    Read.File = FString(File);
    Read.Stamp = Stamp;
    Read.Rows = MoveTemp(Rows);
    for (int32 Index = Read.Rows.Num() - 1; Index >= 0; --Index)
    {
        // Of two with one name the first counts
        Read.Places.Add(Read.Rows[Index].Name.ToLower(), Index);
    }
    const TSharedPtr<const FKeptTable> Table = MakeShared<const FKeptTable>(MoveTemp(Read));
    const MScopeLock Lock(KeptMutex);
    KeptTables.RemoveAll([File](const TSharedPtr<const FKeptTable>& Each) { return Each->File == File; });
    if (KeptTables.Num() == MaxKeptTables)
    {
        KeptTables.RemoveAt(0);
    }
    KeptTables.Add(Table);
    return Table;
}

// The table File, read again only when it changed
static TResult<TSharedPtr<const FKeptTable>> ReadKept(FStringView File)
{
    // Asked before the read, so that a change right after it is found the next time
    const TOptional<uint64> Stamp = LFileSystemLibrary::GetChangeStamp(File);
    {
        const MScopeLock Lock(KeptMutex);
        const TSharedPtr<const FKeptTable>* const Known = KeptTables.FindByPredicate([File](const TSharedPtr<const FKeptTable>& Table)
        {
            return Table->File == File;
        });
        if (Known != nullptr && Stamp.IsSet() && (*Known)->Stamp == Stamp)
        {
            return *Known;
        }
    }
    TResult<TArray<FAssetRow>> Rows = LAssetTablesLibrary::ReadRows(File);
    ENGINE_RETURN_IF_ERROR(Rows);
    return KeepRows(File, Stamp, Rows.StealValue());
}

int32 LAssetTablesLibrary::FindSplit(FStringView Path)
{
    // Windows paths may still have their own slashes
    for (int32 At = Path.Find(TableEnd.Left(TableEnd.Len() - 1), ECaseSensitivity::Insensitive); At != IndexNone;
         At = Path.Find(TableEnd.Left(TableEnd.Len() - 1), ECaseSensitivity::Insensitive, At + 1))
    {
        const int32 End = At + TableEnd.Len() - 1;
        if (End < Path.Len() && (Path[End] == '/' || Path[End] == '\\'))
        {
            return End;
        }
    }
    return IndexNone;
}

FString LAssetTablesLibrary::GetFile(FStringView Path)
{
    const int32 Split = FindSplit(Path);
    return FString(Split == IndexNone ? Path : Path.Left(Split));
}

FString LAssetTablesLibrary::GetShownPath(FStringView Path)
{
    const int32 Split = FindSplit(Path);
    return Split == IndexNone ? FString(Path) : FString::Format("{}{}", Path.Left(Split - (TableEnd.Len() - 1)), Path.Mid(Split));
}

TResult<TArray<FAssetRow>> LAssetTablesLibrary::ReadRows(FStringView Table)
{
    const TResult<FString> Data = LAssetFileLibrary::LoadText(Table);
    ENGINE_RETURN_IF_ERROR(Data);
    return ParseRows(*Data);
}

TArray<FAssetRow> LAssetTablesLibrary::ParseRows(FStringView Data)
{
    TArray<FAssetRow> Rows;
    int32 Start = 0;
    while (Start < Data.Len())
    {
        int32 End = Start;
        while (End < Data.Len() && Data[End] != '\n')
        {
            ++End;
        }
        const FStringView Line = Data.Mid(Start, End - Start);
        const int32 Next = LMathLibrary::Min(End + 1, Data.Len());
        if (Line.StartsWith(RowMark))
        {
            FAssetRow& Row = Rows.Emplace();
            Row.Name = FString(Line.Mid(RowMark.Len()).TrimStartAndEnd());
        }
        else if (!Rows.IsEmpty())
        {
            Rows.Last().Text += Data.Mid(Start, Next - Start);
        }
        Start = Next;
    }
    return Rows;
}

FString LAssetTablesLibrary::WriteRows(TArrayView<const FAssetRow> Rows)
{
    FString Data;
    for (const FAssetRow& Row : Rows)
    {
        Data += FString::Format("{}{}\n{}{}", RowMark, Row.Name, Row.Text, Row.Text.IsEmpty() || Row.Text.EndsWith("\n") ? "" : "\n");
    }
    return Data;
}

int32 LAssetTablesLibrary::FindRow(const TArray<FAssetRow>& Rows, FStringView Name)
{
    return Rows.IndexOfByPredicate([&Name](const FAssetRow& Row) { return Row.Name.Equals(Name, ECaseSensitivity::Insensitive); });
}

bool LAssetTablesLibrary::HasRow(FStringView Path)
{
    const FString File = GetFile(Path);
    const TResult<TSharedPtr<const FKeptTable>> Table =
        LFileSystemLibrary::IsFile(File) ? ReadKept(File) : TResult<TSharedPtr<const FKeptTable>>(TSharedPtr<const FKeptTable>());
    return Table.IsOk() && Table->IsValid() && (*Table)->Places.Contains(LPathLibrary::GetBaseFileName(Path).ToLower());
}

TResult<FString> LAssetTablesLibrary::ReadRow(FStringView Path)
{
    const TResult<TSharedPtr<const FKeptTable>> Table = ReadKept(GetFile(Path));
    ENGINE_RETURN_IF_ERROR(Table);
    const FString Name = LPathLibrary::GetBaseFileName(Path);
    const int32* const Place = (*Table)->Places.Find(Name.ToLower());
    if (Place == nullptr)
    {
        return MakeError("The table '{}' has no row named '{}'.", (*Table)->File, Name);
    }
    return (*Table)->Rows[*Place].Text;
}

TResult<void> LAssetTablesLibrary::WriteRow(FStringView Path, FStringView Text)
{
    FAssetRow Row;
    Row.Name = LPathLibrary::GetBaseFileName(Path);
    Row.Text = FString(Text);
    return PutRows(GetFile(Path), TArrayView<const FAssetRow>(&Row, 1));
}

TResult<void> LAssetTablesLibrary::PutRows(FStringView Table, TArrayView<const FAssetRow> New)
{
    // A line like the ones between the rows would cut the row in two
    for (const FAssetRow& Row : New)
    {
        if (Row.Text.StartsWith(RowMark) || Row.Text.Contains(FString::Format("\n{}", RowMark)))
        {
            return MakeError("'{}' has a line that starts with '{}', which a table cannot hold.", Row.Name, RowMark);
        }
    }
    return ChangeRows(Table, [Table, New](TArray<FAssetRow>& Rows) -> TResult<void>
    {
        for (const FAssetRow& Each : New)
        {
            int32 Place = FindRow(Rows, Each.Name);
            if (Place == IndexNone)
            {
                const int32* const Old = OldPlaces.Find(GetPlaceKey(Table, Each.Name));
                Place = Old != nullptr ? LMathLibrary::Min(*Old, Rows.Num()) : Rows.Num();
                FAssetRow Row;
                Row.Name = Each.Name;
                Rows.Insert(MoveTemp(Row), Place);
            }

            // With the line end that the file has after it, as reading it again would give
            Rows[Place].Text = FString::Format("{}{}", Each.Text, Each.Text.IsEmpty() || Each.Text.EndsWith("\n") ? "" : "\n");
        }
        return {};
    });
}

TResult<void> LAssetTablesLibrary::RemoveRow(FStringView Path)
{
    const FString Name = LPathLibrary::GetBaseFileName(Path);
    return RemoveRows(GetFile(Path), TArrayView<const FString>(&Name, 1));
}

TResult<void> LAssetTablesLibrary::RemoveRows(FStringView Table, TArrayView<const FString> Names)
{
    return ChangeRows(Table, [Table, Names](TArray<FAssetRow>& Rows) -> TResult<void>
    {
        for (const FString& Name : Names)
        {
            const int32 Place = FindRow(Rows, Name);
            if (Place == IndexNone)
            {
                return MakeError("The table '{}' has no row named '{}' any more.", Table, Name);
            }
            Rows.RemoveAt(Place);
            OldPlaces.Add(GetPlaceKey(Table, Name), Place);
        }
        return {};
    });
}

TResult<void> LAssetTablesLibrary::RenameRow(FStringView Path, FStringView Name)
{
    return ChangeRows(GetFile(Path), [Path, Name](TArray<FAssetRow>& Rows) -> TResult<void>
    {
        const int32 Place = FindRow(Rows, LPathLibrary::GetBaseFileName(Path));
        if (Place == IndexNone)
        {
            return MakeError("There is no row at '{}' any more.", Path);
        }
        Rows[Place].Name = FString(Name);
        return {};
    });
}

TResult<void> LAssetTablesLibrary::ChangeRows(FStringView Table, const TFunction<TResult<void>(TArray<FAssetRow>& Rows)>& Change)
{
    const MScopeLock Lock(ChangeMutex);
    const TResult<TSharedPtr<const FKeptTable>> Kept = ReadKept(Table);
    ENGINE_RETURN_IF_ERROR(Kept);
    TArray<FAssetRow> Rows = (*Kept)->Rows;
    ENGINE_RETURN_IF_ERROR(Change(Rows));
    const TResult<void> Written = LAssetFileLibrary::SaveData(Table, WriteRows(Rows));

    // Kept as it was written: two changes can come so fast that the stamp of the file stays the same
    if (Written.IsOk())
    {
        KeepRows(Table, LFileSystemLibrary::GetChangeStamp(Table), MoveTemp(Rows));
    }
    return Written;
}
