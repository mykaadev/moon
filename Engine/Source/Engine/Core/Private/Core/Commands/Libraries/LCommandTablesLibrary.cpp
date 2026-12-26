#include "Core/Commands/Libraries/LCommandTablesLibrary.h"

#include "Core/Json/Libraries/LJsonWriterLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"

/** The most characters that a column is widened for; a longer text only moves the rest of its own line */
static constexpr int32 MaxColumnWidth = 40;

TArray<FCommandInput> LCommandTablesLibrary::GetInputs()
{
    return {
        FCommandInput::MakeOptional("search", "text", "Only the rows that have each of these words"),
        FCommandInput::MakeOptional("first", "number", "The first row to give, from 1"),
        FCommandInput::MakeOptional("count", "number", "The most rows to give; left out, all"),
    };
}

TResult<void> LCommandTablesLibrary::Cut(FCommandResult& Result, const FCommandArguments& Arguments)
{
    if (!Result.Table.IsSet())
    {
        return {};
    }
    const TResult<int32> First = GetNumber(Arguments, "first", 1);
    ENGINE_RETURN_IF_ERROR(First);
    const TResult<int32> Count = GetNumber(Arguments, "count", INT32_MAX);
    ENGINE_RETURN_IF_ERROR(Count);
    FCommandTable& Table = Result.Table.GetValue();
    const FString Search = Arguments.GetArgumentOr("search", "");
    if (!Search.IsEmpty())
    {
        Table.Rows.RemoveAll([&Search](const TArray<FString>& Row)
        {
            return !LTextSearchLibrary::Matches(Search, {FString::Join(Row, "\n")});
        });
    }

    Table.Total = Table.Rows.Num();
    const bool bEnd = Table.bNewestLast && Arguments.FindArgument("first") == nullptr;
    Table.First = bEnd ? LMathLibrary::Max(Table.Total - *Count, 0) : LMathLibrary::Min(*First - 1, Table.Total);
    const int32 Kept = LMathLibrary::Min(*Count, Table.Total - Table.First);
    TArray<TArray<FString>> Rows;
    Rows.Reserve(Kept);
    for (int32 Index = 0; Index < Kept; ++Index)
    {
        Rows.Add(MoveTemp(Table.Rows[Table.First + Index]));
    }
    Table.Rows = MoveTemp(Rows);
    if (Table.Total == 0)
    {
        // A command can say it better, such as "The scene has no problems."
        const FString Nothing = Result.Message.IsEmpty() ? FString("The list is empty.") : Result.Message;
        Result.Message = Search.IsEmpty() ? Nothing : FString::Format("Nothing has '{}'.", Search);
    }
    else if (Kept == Table.Total)
    {
        Result.Message = FString::Format("{}.", FString::FormatCount(Table.Total, "row", "rows"));
    }
    else if (Kept == 1)
    {
        Result.Message = FString::Format("Row {} of {}.", Table.First + 1, Table.Total);
    }
    else
    {
        Result.Message = Kept == 0 ? FString::Format("The list has only {}.", FString::FormatCount(Table.Total, "row", "rows"))
                                   : FString::Format("Rows {} to {} of {}.", Table.First + 1, Table.First + Kept, Table.Total);
    }
    return {};
}

TResult<int32> LCommandTablesLibrary::GetNumber(const FCommandArguments& Arguments, FStringView Name, int32 Default)
{
    const FString* const Text = Arguments.FindArgument(Name);
    if (Text == nullptr)
    {
        return Default;
    }
    const TOptional<int32> Number = Text->ToInt32();
    if (!Number.IsSet() || Number.GetValue() < 1)
    {
        return MakeError("--{} takes a whole number from 1, not '{}'.", Name, *Text);
    }
    return Number.GetValue();
}

FString LCommandTablesLibrary::GetText(const FCommandResult& Result)
{
    if (!Result.Table.IsSet() || Result.Table->Rows.IsEmpty())
    {
        return Result.Message;
    }
    const FCommandTable& Table = Result.Table.GetValue();
    TArray<int32> Widths;
    for (const FString& Column : Table.Columns)
    {
        Widths.Add(CountCharacters(Column));
    }
    for (const TArray<FString>& Row : Table.Rows)
    {
        for (int32 Index = 0; Index < Widths.Num(); ++Index)
        {
            const int32 Width = CountCharacters(Row[Index]);
            Widths[Index] = Width <= MaxColumnWidth ? LMathLibrary::Max(Widths[Index], Width) : Widths[Index];
        }
    }
    TArray<FString> Lines;
    if (!Result.Message.IsEmpty())
    {
        Lines.Add(Result.Message);
    }
    Lines.Add(MakeLine(Table.Columns, Widths));
    for (const TArray<FString>& Row : Table.Rows)
    {
        Lines.Add(MakeLine(Row, Widths));
    }
    return FString::Join(Lines, "\n");
}

FString LCommandTablesLibrary::MakeLine(TArrayView<const FString> Cells, TArrayView<const int32> Widths)
{
    // Nothing follows the last text, so the line ends with it
    int32 Last = Cells.Num() - 1;
    while (Last > 0 && Cells[Last].IsEmpty())
    {
        --Last;
    }
    FString Line;
    for (int32 Index = 0; Index <= Last; ++Index)
    {
        Line.Append(Cells[Index]);
        for (int32 Filled = CountCharacters(Cells[Index]); Index < Last && Filled < Widths[Index] + 2; ++Filled)
        {
            Line.AppendChar(' ');
        }
    }
    return Line;
}

int32 LCommandTablesLibrary::CountCharacters(FStringView Text)
{
    // In UTF-8 the bytes after the first of a character start with the bits 10
    int32 Count = 0;
    for (const char Character : Text)
    {
        Count += (static_cast<uint8>(Character) & 0xC0) != 0x80 ? 1 : 0;
    }
    return Count;
}

TArray<FJsonField> LCommandTablesLibrary::GetJson(const FCommandTable& Table)
{
    TArray<FString> Rows;
    for (const TArray<FString>& Row : Table.Rows)
    {
        TArray<FJsonField> Fields;
        for (int32 Index = 0; Index < Table.Columns.Num(); ++Index)
        {
            Fields.Add(FJsonField(Table.Columns[Index], LJsonWriterLibrary::String(Row[Index])));
        }
        Rows.Add(LJsonWriterLibrary::Object(Fields));
    }
    return {
        FJsonField("rows", LJsonWriterLibrary::Array(Rows)),
        FJsonField("total", LJsonWriterLibrary::Integer(LMathLibrary::Max(Table.Total, Table.Rows.Num()))),
    };
}
