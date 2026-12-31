#include "Authoring/Assets/Libraries/LDataTablesLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Libraries/LAssetTablesLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/Assets/Libraries/LAssetValuesLibrary.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LPropertyCommandsLibrary.h"
#include "Authoring/Commands/Types/FNumberedName.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/Reflection/Libraries/LPropertyIdsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Strings/Libraries/LTabbedTextLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"

void LDataTablesLibrary::Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    const FCommandInput Table = FCommandInput::MakeRequired("asset", "asset", "The table's name, its path in Content such as Rules/Items, or its id");

    FCommandDesc ShowDesc("table.show", "Show Data Table");
    ShowDesc.Category = "Asset";
    ShowDesc.Description = "Lists the rows of a data table with all their values.";
    ShowDesc.Inputs = {Table};
    ShowDesc.bReadsOnly = true;
    ShowDesc.bAnswersList = true;
    ShowDesc.Run = MCommandRegistry::Bind(&Show, Context);
    Commands.Register(MoveTemp(ShowDesc));

    FCommandDesc PasteDesc("table.paste", "Paste into Data Table");
    PasteDesc.Category = "Asset";
    PasteDesc.Description = "Changes and adds many rows of a data table at once, from text as a spreadsheet copies it: tabs between cells, a line for each row. "
        "The first line names the columns, such as Name, Price, Spawn.MinDepth. A row whose name is there changes, and another one is new.";
    PasteDesc.Inputs = {Table, FCommandInput::MakeOptional("text", "text", "The lines"), FCommandInput::MakeOptional("file", "path", "A text file with the lines, in place of --text")};
    PasteDesc.ChangesInput = "asset";
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(PasteDesc), Context, [&Commands, Context](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Arguments.GetArgument("asset"), FAssetsAssetTypes::DataTable);
        ENGINE_RETURN_IF_ERROR(Entry);
        const FString File = Arguments.GetArgumentOr("file", "");
        const TResult<FString> Text = File.IsEmpty() ? TResult<FString>(Arguments.GetArgumentOr("text", "")) : LFileSystemLibrary::ReadTextFile(File);
        ENGINE_RETURN_IF_ERROR(Text);
        const TResult<FString> Pasted = Paste(MHistory::FromCommands(Commands), *Context.Assets, *Context.Types, Entry->Id, *Text);
        ENGINE_RETURN_IF_ERROR(Pasted);
        return FCommandResult(*Pasted);
    });
}

TResult<FCommandResult> LDataTablesLibrary::Show(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Arguments.GetArgument("asset"), FAssetsAssetTypes::DataTable);
    ENGINE_RETURN_IF_ERROR(Entry);
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Name"};
    TArray<FString> Columns;
    for (const FAssetEntry& Row : Context.Assets->GetRows(*Entry))
    {
        const TResult<MStructObject> Values = LAssetValuesLibrary::Read(*Context.Assets, *Context.Types, Row.Id);
        ENGINE_RETURN_IF_ERROR(Values);
        if (Columns.IsEmpty())
        {
            Columns = GetColumns(*Values->GetStruct());
            Table.Columns.Append(Columns);
        }
        TArray<FString>& Cells = Table.Rows.Emplace();
        Cells.Add(MAssetRegistry::GetDisplayName(Row));
        for (const FString& Column : Columns)
        {
            Cells.Add(GetCell(*Context.Assets, *Values->GetStruct(), Values->Get(), Column));
        }
    }
    return Result;
}

TArray<FString> LDataTablesLibrary::GetColumns(const FStructInfo& Struct)
{
    TArray<FString> Columns;
    AddColumns(Columns, "", Struct);
    return Columns;
}

void LDataTablesLibrary::AddColumns(TArray<FString>& OutColumns, FStringView Prefix, const FStructInfo& Struct)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        const FString Path = FString::Format("{}{}", Prefix, Property.Name);
        if (Property.bVisible && Property.Type == EPropertyType::Struct)
        {
            AddColumns(OutColumns, FString::Format("{}.", Path), *Property.Struct);
        }
        else if (Property.bVisible)
        {
            OutColumns.Add(Path);
        }
    }
}

FString LDataTablesLibrary::GetCell(const MAssetRegistry& Assets, const FStructInfo& Struct, const void* Object, FStringView Path)
{
    const TResult<FPropertyTarget> Target = LPropertyPathsLibrary::Find(Struct, const_cast<void*>(Object), Path);
    if (Target.IsError())
    {
        return FString();
    }
    const FString Text = LPropertyCommandsLibrary::Write(*Target);
    if (!Text.StartsWith("\""))
    {
        return Text;
    }
    const FString Plain = FTomlNode::ParseValue(Text).GetString().Get(FString());
    const TOptional<FAssetId> Id = Target->Property->Type == EPropertyType::AssetId ? FAssetId::Parse(Plain) : TOptional<FAssetId>();
    const FAssetEntry* const Entry = Id.IsSet() ? Assets.FindAsset(*Id) : nullptr;
    return Entry != nullptr ? Assets.GetDisplayPath(*Entry) : Plain;
}

TResult<void> LDataTablesLibrary::SetCell(const MAssetRegistry& Assets, const FStructInfo& Struct, void* Object, FStringView Path, const FString& Text)
{
    const TResult<FPropertyTarget> Target = LPropertyPathsLibrary::Find(Struct, Object, Path);
    ENGINE_RETURN_IF_ERROR(Target);
    if (GetCell(Assets, Struct, Object, Path) == Text)
    {
        return {};
    }
    const FPropertyInfo& Property = *Target->Property;
    if (!Property.bEditable)
    {
        return MakeError("{} cannot be edited.", Path);
    }

    // An empty cell clears a text and an asset, and says nothing about a number
    const bool bText = Property.Type != EPropertyType::AssetId && LPropertyCommandsLibrary::Write(*Target).StartsWith("\"");
    if (Text.IsEmpty() && !bText && Property.Type != EPropertyType::AssetId)
    {
        return {};
    }

    // Spreadsheets write TRUE and FALSE
    const FString Word = Property.Type == EPropertyType::Bool ? Text.ToLower() : Text;
    const TResult<FString> Value = bText || Text.IsEmpty() ? TResult<FString>(LPropertyTextLibrary::Quote(Word)) : LPropertyCommandsLibrary::ReadWords(Assets, Property, Word);
    ENGINE_RETURN_IF_ERROR(Value);
    return LPropertyCommandsLibrary::Set(*Target, Path, *Value);
}

FString LDataTablesLibrary::WriteCells(
    const MAssetRegistry& Assets, const FStructInfo& Struct, TArrayView<const FString> Names, TArrayView<const void* const> Objects)
{
    const TArray<FString> Columns = GetColumns(Struct);
    TArray<TArray<FString>> Rows;
    TArray<FString>& Header = Rows.Emplace();
    Header.Add(FString("Name"));
    Header.Append(Columns);
    for (int32 Index = 0; Index < Names.Num(); ++Index)
    {
        TArray<FString>& Row = Rows.Emplace();
        Row.Add(Names[Index]);
        for (const FString& Column : Columns)
        {
            Row.Add(GetCell(Assets, Struct, Objects[Index], Column));
        }
    }
    return LTabbedTextLibrary::Write(Rows);
}

TResult<void> LDataTablesLibrary::Change(
    MHistory& History, MAssetRegistry& Assets, FStringView Title, FAssetId Table, const TFunction<TResult<void>(TArray<FAssetRow>& Rows)>& Edit)
{
    ENGINE_RETURN_IF_ERROR(LFileEditsLibrary::ChangeAsset(History, Assets, Title, Table, FAssetsAssetTypes::DataTable, [&Edit](const FString& Before) -> TResult<FString>
    {
        TArray<FAssetRow> Rows = LAssetTablesLibrary::ParseRows(Before);
        ENGINE_RETURN_IF_ERROR(Edit(Rows));
        return LAssetTablesLibrary::WriteRows(Rows);
    }));
    return {};
}

TResult<FString> LDataTablesLibrary::Paste(MHistory& History, MAssetRegistry& Assets, const MComponentRegistry& Types, FAssetId Table, FStringView Text)
{
    const FAssetEntry* const Entry = Assets.FindAsset(Table);
    const TArray<FAssetEntry> Known = Entry != nullptr ? Assets.GetRows(*Entry) : TArray<FAssetEntry>();
    if (Known.IsEmpty())
    {
        return MakeError("The table has no rows yet, so its columns are not known. Add a row first.");
    }
    const TResult<MStructObject> First = LAssetValuesLibrary::Read(Assets, Types, Known[0].Id);
    ENGINE_RETURN_IF_ERROR(First);
    const FStructInfo& Struct = *First->GetStruct();
    const FName Type = Known[0].Type;
    const TArray<TArray<FString>> Lines = LTabbedTextLibrary::Read(Text);
    if (Lines.Num() < 2)
    {
        return MakeError("There are no rows to paste. Copy them in a spreadsheet together with the line that names the columns.");
    }
    TArray<FString> Columns;
    for (int32 Index = 0; Index < Lines[0].Num(); ++Index)
    {
        const TResult<FString> Column = Index > 0 ? FindColumn(Struct, Lines[0][Index]) : TResult<FString>(FString());
        ENGINE_RETURN_IF_ERROR(Column);
        Columns.Add(*Column);
    }
    int32 New = 0;
    ENGINE_RETURN_IF_ERROR(Change(History, Assets, FString::Format("Paste into {}", MAssetRegistry::GetDisplayName(*Entry)), Table, [&](TArray<FAssetRow>& Rows) -> TResult<void>
    {
        for (int32 Line = 1; Line < Lines.Num(); ++Line)
        {
            const TResult<bool> Pasted = PasteRow(Assets, Struct, Type, Columns, Lines[Line], Rows);
            if (Pasted.IsError())
            {
                return MakeError("Line {}, {}: {}", Line + 1, Lines[Line][0], Pasted.GetError().Message);
            }
            New += *Pasted ? 1 : 0;
        }
        return {};
    }));
    return FString::Format("Pasted {}, {} of them new.", FString::FormatCount(Lines.Num() - 1, "row", "rows"), New);
}

TResult<bool> LDataTablesLibrary::PasteRow(const MAssetRegistry& Assets, const FStructInfo& Struct, FName Type,
    const TArray<FString>& Columns, const TArray<FString>& Row, TArray<FAssetRow>& Rows)
{
    const FString Name = FString(Row[0].View().TrimStartAndEnd());
    ENGINE_RETURN_IF_ERROR(LAssetCommandsLibrary::CheckName(Name, "a row"));
    int32 Place = Rows.IndexOfByPredicate([&Name](const FAssetRow& Each) { return Each.Name.Equals(Name, ECaseSensitivity::Insensitive); });
    const bool bNew = Place == IndexNone;
    if (bNew)
    {
        Place = Rows.Num();
        Rows.Add(MakeRow(Rows, Name, Type, LDataFilesLibrary::Write(Struct, Struct.Defaults)));
    }
    const FString Before = FString(LAssetFileLibrary::GetData(Rows[Place].Text));
    MStructObject Values = MStructObject(Struct);
    ENGINE_RETURN_IF_ERROR(LDataFilesLibrary::Read(Struct, Values.Get(), Before, Name));
    for (int32 Index = 1; Index < LMathLibrary::Min(Columns.Num(), Row.Num()); ++Index)
    {
        ENGINE_RETURN_IF_ERROR(SetCell(Assets, Struct, Values.Get(), Columns[Index], Row[Index]));
    }
    LPropertyIdsLibrary::Fill(Struct, Values.Get());
    Rows[Place].Text = LAssetFileLibrary::MakeText(LAssetFileLibrary::GetHead(Rows[Place].Text), LDataFilesLibrary::Write(Struct, Values.Get(), Before));
    return bNew;
}

TResult<FString> LDataTablesLibrary::FindColumn(const FStructInfo& Struct, FStringView Name)
{
    const FStringView Wanted = Name.TrimStartAndEnd();
    TArray<FString> Shown;
    const TArray<FString> Columns = GetColumns(Struct);
    for (const FString& Column : Columns)
    {
        if (Column.Equals(Wanted, ECaseSensitivity::Insensitive))
        {
            return Column;
        }
        const TResult<FPropertyTarget> Target = LPropertyPathsLibrary::Find(Struct, const_cast<void*>(Struct.Defaults), Column);
        if (Target.IsOk() && Wanted.Equals(Target->Property->DisplayName, ECaseSensitivity::Insensitive))
        {
            Shown.Add(Column);
        }
    }
    if (Shown.Num() == 1)
    {
        return Shown[0];
    }
    return Shown.IsEmpty() ? MakeError("{} has no column '{}'. It has: {}.", Struct.DisplayName, Wanted, FString::Join(Columns, ", "))
                           : MakeError("'{}' can be {}. Name the column by one of these.", Wanted, FString::Join(Shown, " or "));
}

FAssetRow LDataTablesLibrary::MakeRow(const TArray<FAssetRow>& Rows, FStringView Name, FName Type, FStringView Data)
{
    FAssetRow Row;
    Row.Name = FString(Name);
    const FNumberedName Parts(Name, '_');
    for (int32 Number = Parts.Number + 1; Rows.ContainsByPredicate([&Row](const FAssetRow& Each) { return Each.Name.Equals(Row.Name, ECaseSensitivity::Insensitive); }); ++Number)
    {
        Row.Name = FString::Format("{}_{}", Parts.Stem, Number);
    }
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = FString(Type.GetText());
    Row.Text = LAssetFileLibrary::MakeText(Meta, Data);
    return Row;
}
