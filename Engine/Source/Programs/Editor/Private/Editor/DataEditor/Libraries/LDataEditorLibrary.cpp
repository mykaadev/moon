#include "Editor/DataEditor/Libraries/LDataEditorLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetRow.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/Assets/Libraries/LAssetValuesLibrary.h"
#include "Authoring/Assets/Libraries/LDataTablesLibrary.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/Registries/MComponentRegistry.h"

void LDataEditorLibrary::Read(FDataEditorData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    const FStructInfo* const OldStruct = Data.Struct;
    TArray<FDataEditorFile> Old = MoveTemp(Data.Files);
    const int32 OldChanged = Data.Changed;
    const int32 OldPlace = Old.IndexOfByPredicate([&Data](const FDataEditorFile& File) { return File.Asset == Data.Asset; });
    Data.Struct = nullptr;
    Data.Problem.Clear();
    Data.Files.Clear();
    Data.Shown.Clear();
    Data.Changed = IndexNone;
    Data.SeenChanges = Registry.GetChangeCount();
    const FAssetEntry* const Tab = Registry.FindAsset(Data.Tab);
    if (Tab == nullptr)
    {
        return;
    }

    // The rows of the table, or the files that may hold what the open one does
    Data.bTable = Tab->Type == FAssetsAssetTypes::DataTable;
    Data.Asset = Data.bTable ? Data.Asset : Data.Tab;
    const TArray<FAssetEntry> Rows = Data.bTable ? Registry.GetRows(*Tab) : TArray<FAssetEntry>();
    if (Data.bTable && Rows.IsEmpty())
    {
        return;
    }
    const FAssetEntry& First = Data.bTable ? Rows[0] : *Tab;
    Data.Type = First.Type;
    const TResult<FString> Own = Registry.LoadText(First.Id, Data.Type);
    if (Own.IsError())
    {
        Data.Problem = Own.GetError().Message;
        return;
    }
    if (const TResult<TArray<FString>> Tables = LPropertyTextLibrary::GetTableNames(*Own);
        !Data.bTable && Data.Type == FAssetsAssetTypes::Data && Tables.IsOk() && Tables->IsEmpty())
    {
        return;
    }
    const TResult<const FStructInfo*> Found = LAssetValuesLibrary::FindStruct(Registry, Types, Data.Type, *Own, MAssetRegistry::GetDisplayName(First));
    if (Found.IsError())
    {
        Data.Problem = Found.GetError().Message;
        return;
    }
    TMap<FAssetId, int32> OldPlaces;
    for (int32 Index = 0; *Found == OldStruct && Index < Old.Num(); ++Index)
    {
        // What the file says counts, also after a change that failed
        if (Index != OldChanged)
        {
            OldPlaces.Add(Old[Index].Asset, Index);
        }
    }
    for (const FAssetEntry& Entry : Data.bTable ? Rows : Registry.GetEntries(Data.Type))
    {
        const FString Name = MAssetRegistry::GetDisplayName(Entry);
        const TResult<FString> Text = Registry.LoadText(Entry.Id, Data.Type);
        FDataEditorFile File;
        const int32* const Place = OldPlaces.Find(Entry.Id);
        if (Place != nullptr && Text.IsOk() && Old[*Place].Text == *Text)
        {
            // Reading the values takes longest, and most did not change
            File = MoveTemp(Old[*Place]);
        }
        else
        {
            const TResult<const FStructInfo*> Held =
                Text.IsOk() ? LAssetValuesLibrary::FindStruct(Registry, Types, Data.Type, *Text, Name) : TResult<const FStructInfo*>(Text.GetError());
            if (Held.IsError() || *Held != *Found)
            {
                continue;
            }
            File.Text = *Text;
            File.Values = MStructObject(**Found);
            if (const TResult<void> Values = LDataFilesLibrary::Read(**Found, File.Values.Get(), *Text, Name); Values.IsError())
            {
                if (Entry.Id == Data.Tab)
                {
                    Data.Problem = Values.GetError().Message;
                    return;
                }
                continue;
            }
        }
        File.Asset = Entry.Id;
        File.Name = Name;
        File.bReadOnly = MAssetRegistry::CheckCanChange(Entry).IsError();
        Data.Files.Add(MoveTemp(File));
    }
    Data.Struct = *Found;
    if (!Data.bTable)
    {
        Data.Files.Sort([&Registry](const FDataEditorFile& A, const FDataEditorFile& B)
        {
            return A.Name != B.Name ? A.Name < B.Name
                                    : Registry.GetDisplayPath(*Registry.FindAsset(A.Asset)) < Registry.GetDisplayPath(*Registry.FindAsset(B.Asset));
        });
    }

    // What is gone is chosen no more; a new row is, once it is there
    const auto IsHere = [&Data](FAssetId Id)
    {
        return Data.Files.ContainsByPredicate([Id](const FDataEditorFile& File) { return File.Asset == Id; });
    };
    Data.Selected.RemoveAll([&IsHere](FAssetId Id) { return !IsHere(Id); });
    const FDataEditorFile* const New = Data.NewRow.IsEmpty() ? nullptr : Data.Files.FindByPredicate([&Data](const FDataEditorFile& File) { return File.Name == Data.NewRow; });
    if (New != nullptr)
    {
        Data.NewRow.Clear();
        Choose(Data, Editor, New->Asset);
    }
    else if (!IsHere(Data.Asset) && !Data.Files.IsEmpty())
    {
        // What came to the place of the one that is gone, so that a hand can go on there
        Choose(Data, Editor, Data.bTable ? Data.Files[LMathLibrary::Clamp(OldPlace, 0, Data.Files.Num() - 1)].Asset : Data.Tab);
    }
    else
    {
        FindRowUsers(Data, Editor);
    }
    Arrange(Data, Editor);
}

void LDataEditorLibrary::Arrange(FDataEditorData& Data, MEditor& Editor)
{
    Data.Shown.Clear();
    if (Data.Struct == nullptr)
    {
        return;
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TArray<FString> Columns = LDataTablesLibrary::GetColumns(*Data.Struct);
    const bool bSearch = !Data.Search.View().TrimStart().IsEmpty();
    for (int32 Index = 0; Index < Data.Files.Num(); ++Index)
    {
        const FDataEditorFile& File = Data.Files[Index];
        FString Cells = File.Name;
        for (int32 Column = 0; bSearch && Column < Columns.Num(); ++Column)
        {
            Cells += FString::Format("\n{}", LDataTablesLibrary::GetCell(Registry, *Data.Struct, File.Values.Get(), Columns[Column]));
        }
        if (!bSearch || LTextSearchLibrary::Matches(Data.Search, {Cells}))
        {
            Data.Shown.Add(Index);
        }
    }
    if (!Columns.IsValidIndex(Data.Sort.Column - 1) && Data.Sort.Column != 0)
    {
        return;
    }

    // Numbers by what they are, and the rest by their letters
    TArray<FString> Texts;
    TArray<TOptional<double>> Numbers;
    for (const FDataEditorFile& File : Data.Files)
    {
        Texts.Add((Data.Sort.Column == 0 ? File.Name : LDataTablesLibrary::GetCell(Registry, *Data.Struct, File.Values.Get(), Columns[Data.Sort.Column - 1])).ToLower());
        Numbers.Add(Texts.Last().View().ToDouble());
    }
    Data.Shown.Sort([&Texts, &Numbers, bDown = Data.Sort.bDown](int32 A, int32 B)
    {
        const bool bNumbers = Numbers[A].IsSet() && Numbers[B].IsSet();
        const bool bSame = bNumbers ? *Numbers[A] == *Numbers[B] : Texts[A] == Texts[B];
        const bool bBefore = bNumbers ? *Numbers[A] < *Numbers[B] : Texts[A] < Texts[B];
        return bSame ? A < B : bBefore != bDown;
    });
}

void LDataEditorLibrary::Refresh(FDataEditorData& Data, MEditor& Editor)
{
    // A change that is being made comes first
    if (Data.Changed != IndexNone)
    {
        return;
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const bool bData = Registry.GetChangedAssets(Data.SeenChanges).ContainsByPredicate([&Registry, &Data](FAssetId Id)
    {
        const FAssetEntry* const Entry = Registry.FindAsset(Id);
        return Entry == nullptr || Id == Data.Tab || Entry->Type == Data.Type;
    });
    Data.SeenChanges = Registry.GetChangeCount();
    if (bData)
    {
        Read(Data, Editor);
    }
}

FDataEditorFile* LDataEditorLibrary::FindOpen(FDataEditorData& Data)
{
    return Data.Files.FindByPredicate([&Data](const FDataEditorFile& File)
    {
        return File.Asset == Data.Asset;
    });
}

void LDataEditorLibrary::MarkChanged(FDataEditorData& Data)
{
    Data.Changed = Data.Files.IndexOfByPredicate([&Data](const FDataEditorFile& File)
    {
        return File.Asset == Data.Asset;
    });
}

TResult<FString> LDataEditorLibrary::Save(FDataEditorData& Data, MEditor& Editor)
{
    if (!Data.Files.IsValidIndex(Data.Changed))
    {
        return FString();
    }
    const FDataEditorFile& File = Data.Files[Data.Changed];
    const TResult<FString> Saved = Write(Editor, File.Asset, *Data.Struct, File.Values.Get());

    // The rows stay where they are, as one that jumps away right after it was typed in is hard to follow
    const TArray<int32> Shown = Data.Shown;
    const int32 Count = Data.Files.Num();
    Read(Data, Editor);
    Data.Shown = Data.Files.Num() == Count ? Shown : Data.Shown;
    return Saved;
}

TResult<FString> LDataEditorLibrary::ChooseStruct(FDataEditorData& Data, MEditor& Editor, int32 Index)
{
    const TArray<const FStructInfo*>& Structs = Editor.GetApplication().GetComponentTypes().GetStructs();
    if (!Structs.IsValidIndex(Index))
    {
        return FString();
    }
    const FStructInfo& Struct = *Structs[Index];
    if (Data.bTable)
    {
        Data.NewRow = FString::Format("New {}", Struct.DisplayName);
        ENGINE_RETURN_IF_ERROR(ChangeRows(Data, Editor, FString::Format("Add {}", Data.NewRow), [&Data, &Struct](TArray<FAssetRow>& Rows) -> TResult<void>
        {
            Rows.Add(LDataTablesLibrary::MakeRow(Rows, Data.NewRow, FAssetsAssetTypes::Data, LDataFilesLibrary::Write(Struct, Struct.Defaults)));
            return {};
        }));
        return FString();
    }
    const TResult<FString> Saved = Write(Editor, Data.Asset, Struct, Struct.Defaults);
    Read(Data, Editor);
    return Saved;
}

TResult<FString> LDataEditorLibrary::MakeAnother(FDataEditorData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Tab);
    if (Entry == nullptr || Data.Struct == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    const FString Name = FString::Format("New {}", Data.Struct->DisplayName);
    const FString Text = LDataFilesLibrary::Write(*Data.Struct, Data.Struct->Defaults);
    if (Data.bTable)
    {
        // A search would hide it
        Data.Search.Clear();
        ENGINE_RETURN_IF_ERROR(ChangeRows(Data, Editor, FString::Format("Add {}", Name), [&Data, &Name, &Text](TArray<FAssetRow>& Rows) -> TResult<void>
        {
            FAssetRow Row = LDataTablesLibrary::MakeRow(Rows, Name, Data.Type, Text);
            Data.NewRow = Row.Name;
            Rows.Add(MoveTemp(Row));
            return {};
        }));
        return FString();
    }
    FCommandArguments Arguments;
    Arguments.SetArgument("name", Name);
    Arguments.SetArgument("type", Data.Type.GetText());
    Arguments.SetArgument("text", Text);
    if (MAssetRegistry::CheckCanChange(*Entry).IsOk())
    {
        Arguments.SetArgument("folder", LPathLibrary::GetDirectory(Registry.GetDisplayPath(*Entry)));
    }
    const TOptional<FCommandResult> Made = Editor.RunCommand("asset.create", Arguments);
    if (!Made.IsSet())
    {
        return FString();
    }
    (void)Editor.RunCommand("asset.open", FCommandArguments().SetArgument("asset", FAssetId(Made->Asset).ToString()));
    return Made->Message;
}

void LDataEditorLibrary::Press(FDataEditorData& Data, MEditor& Editor, int32 Row, bool bCtrl, bool bShift)
{
    if (!Data.Shown.IsValidIndex(Row))
    {
        return;
    }
    const FAssetId Asset = Data.Files[Data.Shown[Row]].Asset;
    const int32 Start = Data.Shown.IndexOfByPredicate([&Data](int32 Index) { return Data.Files[Index].Asset == Data.RangeStart; });
    if (bShift && Start != IndexNone)
    {
        // From where the range starts, so a second Shift click makes it shorter again
        const FAssetId From = Data.RangeStart;
        Choose(Data, Editor, Asset);
        Data.RangeStart = From;
        Data.Selected.Clear();
        for (int32 Index = LMathLibrary::Min(Start, Row); Index <= LMathLibrary::Max(Start, Row); ++Index)
        {
            Data.Selected.Add(Data.Files[Data.Shown[Index]].Asset);
        }
        return;
    }
    if (!bCtrl)
    {
        Choose(Data, Editor, Asset);
        return;
    }
    TArray<FAssetId> Selected = Data.Selected;
    if (Selected.Remove(Asset) == 0)
    {
        Selected.Add(Asset);
        Choose(Data, Editor, Asset);
    }
    Data.Selected = MoveTemp(Selected);
}

void LDataEditorLibrary::Choose(FDataEditorData& Data, MEditor& Editor, FAssetId Asset)
{
    Data.Selected = {Asset};
    Data.RangeStart = Asset;
    Data.Breaks.Clear();
    Data.Asset = Data.bTable ? Asset : Data.Tab;
    FindRowUsers(Data, Editor);
}

void LDataEditorLibrary::FindRowUsers(FDataEditorData& Data, MEditor& Editor)
{
    Data.Users = Data.bTable ? LAssetCommandsLibrary::FindUsers(Data.Asset, Editor.GetAuthoringContext()) : FAssetUsers();
}

TResult<void> LDataEditorLibrary::Select(FDataEditorData& Data, MEditor& Editor, FStringView Name)
{
    const FDataEditorFile* const File = Data.Files.FindByPredicate([Name](const FDataEditorFile& Each) { return Each.Name.Equals(Name, ECaseSensitivity::Insensitive); });
    if (File == nullptr)
    {
        return MakeError("The table has no row named '{}'.", Name);
    }
    const FAssetId Asset = File->Asset;
    if (!Data.Search.IsEmpty())
    {
        Data.Search.Clear();
        Arrange(Data, Editor);
    }
    Choose(Data, Editor, Asset);
    return {};
}

TArray<FMenuItem> LDataEditorLibrary::BuildMenu(const FDataEditorData& Data, MEditor& Editor, bool bAll)
{
    const FAssetEntry* const Tab = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Tab);
    const bool bCanEdit = !Editor.IsPlaying();
    const bool bOwn = bCanEdit && Tab != nullptr && MAssetRegistry::CheckCanChange(*Tab).IsOk();
    const bool bArranged = Data.Sort.Column != IndexNone || !Data.Search.IsEmpty();
    TArray<FMenuItem> Items;
    const auto Add = [&Items](FStringView Label, EDataEditorAction Action, bool bEnabled, FStringView Tooltip, FStringView Shortcut = {})
    {
        Items.Add(LMenusLibrary::Action(Label, Action, false, bEnabled, {}, Tooltip));
        Items.Last().Shortcut = FString(Shortcut);
    };
    if (bAll)
    {
        Add("Copy All Rows", EDataEditorAction::CopyAll, true, "Puts every row that shows on the clipboard, ready to paste into Excel or Google Sheets.");
        if (Data.bTable)
        {
            Add("Paste Rows", EDataEditorAction::Paste, bOwn, "Takes rows from Excel or Google Sheets. Copy them there with the line that names the columns.\nA row whose name is here changes; another one is new.", "Ctrl V");
            Add("Keep This Order", EDataEditorAction::KeepOrder, bOwn && Data.Sort.Column != IndexNone && Data.Search.IsEmpty(), "Saves the rows in the order that the sorted column shows them.");
            Items.Add(LMenusLibrary::Separator());
            Add("Turn into Files", EDataEditorAction::Split, bOwn, "Makes each row a file of its own, in a folder with the name of the table.\nEverything that uses them keeps working.");
        }
        else
        {
            Items.Add(LMenusLibrary::Separator());
            Add("Put into One Table", EDataEditorAction::Join, bOwn, "Makes one file of all these files, with a row for each.\nEverything that uses them keeps working.");
        }
        return Items;
    }
    const bool bOne = Data.Selected.Num() == 1;
    if (!Data.bTable)
    {
        Add("Open", EDataEditorAction::Open, bOne, "Opens the file in a tab of its own.");
        Items.Add(LMenusLibrary::Separator());
    }
    else
    {
        Add("Rename", EDataEditorAction::Rename, bOwn && bOne, "Everything that uses it keeps working.", "F2");
    }
    Add("Duplicate", EDataEditorAction::Duplicate, Data.bTable ? bOwn : bCanEdit, "Makes a copy, named _2.", "Ctrl D");
    Add("Copy", EDataEditorAction::Copy, true, "Puts the chosen rows on the clipboard, ready to paste into Excel or Google Sheets.", "Ctrl C");
    if (Data.bTable)
    {
        Items.Add(LMenusLibrary::Separator());
        const FStringView Why = bArranged ? "Clear the search and the sorted column first." : "Changes the order of the rows in the file.";
        Add("Move Up", EDataEditorAction::MoveUp, bOwn && !bArranged, Why);
        Add("Move Down", EDataEditorAction::MoveDown, bOwn && !bArranged, Why);
        Add("Move Out to a File", EDataEditorAction::MoveOut, bOwn, "Makes it a file of its own beside the table.\nEverything that uses it keeps working.");
    }
    if (bOne)
    {
        Items.Add(LMenusLibrary::Separator());
        Items.Add(LMenusLibrary::Command(Editor, "asset.references", FCommandArguments().SetArgument("asset", GetIds(Data))));
    }
    Items.Add(LMenusLibrary::Separator());
    Add("Delete", EDataEditorAction::Delete, Data.bTable ? bOwn : bCanEdit, "Asks first when something uses it.", "Delete");
    Items.Last().Tone = EUITone::Error;
    return Items;
}

TResult<FString> LDataEditorLibrary::Run(FDataEditorData& Data, MEditor& Editor, EDataEditorAction Action)
{
    const bool bAll = Action == EDataEditorAction::CopyAll || Action == EDataEditorAction::Paste || Action == EDataEditorAction::KeepOrder
        || Action == EDataEditorAction::Join || Action == EDataEditorAction::Split || Action == EDataEditorAction::SelectAll;
    if (Data.Struct == nullptr || (Data.Selected.IsEmpty() && !bAll))
    {
        return FString();
    }
    const FCommandArguments Chosen = FCommandArguments().SetArgument("asset", GetIds(Data));
    switch (Action)
    {
    case EDataEditorAction::Open:
        (void)Editor.RunCommand("asset.open", Chosen);
        return FString();
    case EDataEditorAction::Rename:
        if (Data.bTable && Data.Selected.Num() == 1)
        {
            Data.Renamed = Data.Selected[0];
            Data.NewName = GetNames(Data)[0];
            Data.bFocusName = true;
        }
        return FString();
    case EDataEditorAction::Duplicate:
        return Duplicate(Data, Editor);
    case EDataEditorAction::Copy:
    case EDataEditorAction::CopyAll:
        return Copy(Data, Editor, Action == EDataEditorAction::CopyAll);
    case EDataEditorAction::Paste:
        if (!Data.bTable)
        {
            return MakeError("Rows go into a data table. Put these files into one first: the menu at the right of the bar does it.");
        }
        return LDataTablesLibrary::Paste(Editor.GetAssetHistory(Data.Tab), Editor.GetApplication().GetSubsystem<MAssetRegistry>(),
            Editor.GetApplication().GetComponentTypes(), Data.Tab, LUILibrary::GetClipboard());
    case EDataEditorAction::MoveUp:
    case EDataEditorAction::MoveDown:
        return MoveRows(Data, Editor, Action == EDataEditorAction::MoveDown);
    case EDataEditorAction::KeepOrder:
        return KeepOrder(Data, Editor);
    case EDataEditorAction::MoveOut:
    {
        const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
        const FString Folder = LPathLibrary::GetDirectory(Registry.GetDisplayPath(*Registry.FindAsset(Data.Tab)));
        (void)Editor.RunCommand("asset.move", FCommandArguments(Chosen).SetArgument("folder", Folder));
        return FString();
    }
    case EDataEditorAction::Join:
        return Join(Data, Editor);
    case EDataEditorAction::Split:
        (void)Editor.RunCommand("table.split", FCommandArguments().SetArgument("asset", Data.Tab.ToString()));
        return FString();
    case EDataEditorAction::Delete:
    case EDataEditorAction::DeleteAnyway:
        return Delete(Data, Editor, Action == EDataEditorAction::DeleteAnyway);
    case EDataEditorAction::SelectAll:
        Data.Selected.Clear();
        for (const int32 Index : Data.Shown)
        {
            Data.Selected.Add(Data.Files[Index].Asset);
        }
        return FString();
    }
    return FString();
}

TResult<FString> LDataEditorLibrary::EndRename(FDataEditorData& Data, MEditor& Editor)
{
    const FDataEditorFile* const File = Data.Files.FindByPredicate([&Data](const FDataEditorFile& Each) { return Each.Asset == Data.Renamed; });
    Data.Renamed = FAssetId();
    if (File == nullptr || Data.NewName == File->Name)
    {
        return FString();
    }
    const FString Old = File->Name;
    const FString New = Data.NewName;
    ENGINE_RETURN_IF_ERROR(LAssetCommandsLibrary::CheckName(New, "a row"));
    ENGINE_RETURN_IF_ERROR(ChangeRows(Data, Editor, FString::Format("Rename {}", Old), [&Old, &New](TArray<FAssetRow>& Rows) -> TResult<void>
    {
        for (FAssetRow& Row : Rows)
        {
            if (Row.Name != Old && Row.Name.Equals(New, ECaseSensitivity::Insensitive))
            {
                return MakeError("There is already a row named {}.", New);
            }
        }
        for (FAssetRow& Row : Rows)
        {
            Row.Name = Row.Name == Old ? New : Row.Name;
        }
        return {};
    }));
    return FString();
}

TArray<FPropertyTableRow> LDataEditorLibrary::GetRows(FDataEditorData& Data, MEditor& Editor)
{
    const FAssetTypeDesc* const Type =
        Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Data.Type);
    TArray<FPropertyTableRow> Rows;
    for (const int32 Index : Data.Shown)
    {
        const FDataEditorFile& File = Data.Files[Index];
        FPropertyTableRow Row;
        Row.Name = File.Name;
        Row.Icon = Type != nullptr ? Type->Icon : EUIIcon::Package;
        Row.Color = Type != nullptr ? LUIStylesLibrary::GetHueColor(LUILibrary::GetStyle(), Type->Hue) : LUILibrary::GetStyle().Colors.TextMuted;
        Row.Struct = Data.Struct;
        Row.Object = File.Values.Get();
        Row.bSelected = Data.Selected.Contains(File.Asset);
        Row.bReadOnly = File.bReadOnly;
        if (Data.Renamed.IsValid() && File.Asset == Data.Renamed)
        {
            Row.NewName = &Data.NewName;
            Row.bFocusName = Data.bFocusName;
            Data.bFocusName = false;
        }
        Rows.Add(MoveTemp(Row));
    }
    return Rows;
}

TResult<FString> LDataEditorLibrary::Write(MEditor& Editor, FAssetId Asset, const FStructInfo& Struct, const void* Values)
{
    MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Asset);
    return LFileEditsLibrary::ChangeAsset(
        Editor.GetAssetHistory(Asset), Registry, "", Asset, Entry != nullptr ? Entry->Type : FAssetsAssetTypes::Data, [&Struct, Values](const FString& Before)
    {
        return LDataFilesLibrary::Write(Struct, Values, Before);
    });
}

TResult<void> LDataEditorLibrary::ChangeRows(
    FDataEditorData& Data, MEditor& Editor, FStringView Title, const TFunction<TResult<void>(TArray<FAssetRow>& Rows)>& Edit)
{
    return LDataTablesLibrary::Change(Editor.GetAssetHistory(Data.Tab), Editor.GetApplication().GetSubsystem<MAssetRegistry>(), Title, Data.Tab, Edit);
}

TArray<FString> LDataEditorLibrary::GetNames(const FDataEditorData& Data)
{
    TArray<FString> Names;
    for (const int32 Index : Data.Shown)
    {
        if (Data.Selected.Contains(Data.Files[Index].Asset))
        {
            Names.Add(Data.Files[Index].Name);
        }
    }
    return Names;
}

FString LDataEditorLibrary::Describe(const FDataEditorData& Data)
{
    const TArray<FString> Names = GetNames(Data);
    return Names.Num() == 1 ? Names[0] : FString::FormatCount(Names.Num(), "row", "rows");
}

FString LDataEditorLibrary::GetIds(const FDataEditorData& Data)
{
    TArray<FString> Ids;
    for (const FAssetId Id : Data.Selected)
    {
        Ids.Add(Id.ToString());
    }
    return FString::Join(Ids, ",");
}

FString LDataEditorLibrary::Copy(const FDataEditorData& Data, MEditor& Editor, bool bAll)
{
    TArray<FString> Names;
    TArray<const void*> Objects;
    for (const int32 Index : Data.Shown)
    {
        if (bAll || Data.Selected.Contains(Data.Files[Index].Asset))
        {
            Names.Add(Data.Files[Index].Name);
            Objects.Add(Data.Files[Index].Values.Get());
        }
    }
    LUILibrary::CopyToClipboard(LDataTablesLibrary::WriteCells(Editor.GetApplication().GetSubsystem<MAssetRegistry>(), *Data.Struct, Names, Objects));
    return FString::Format("Copied {}. Paste them into a spreadsheet, or here again.", FString::FormatCount(Names.Num(), "row", "rows"));
}

TResult<FString> LDataEditorLibrary::Duplicate(FDataEditorData& Data, MEditor& Editor)
{
    if (!Data.bTable)
    {
        (void)Editor.RunCommand("asset.duplicate", FCommandArguments().SetArgument("asset", GetIds(Data)));
        return FString();
    }
    const TArray<FString> Names = GetNames(Data);
    ENGINE_RETURN_IF_ERROR(ChangeRows(Data, Editor, FString::Format("Duplicate {}", Describe(Data)), [&Data, &Names](TArray<FAssetRow>& Rows) -> TResult<void>
    {
        for (const FString& Name : Names)
        {
            const int32 Place = Rows.IndexOfByPredicate([&Name](const FAssetRow& Row) { return Row.Name == Name; });
            if (Place != IndexNone)
            {
                FAssetRow Copy = LDataTablesLibrary::MakeRow(Rows, Name, Data.Type, LAssetFileLibrary::GetData(Rows[Place].Text));
                Data.NewRow = Copy.Name;
                Rows.Insert(MoveTemp(Copy), Place + 1);
            }
        }
        return {};
    }));
    return FString();
}

TResult<FString> LDataEditorLibrary::MoveRows(FDataEditorData& Data, MEditor& Editor, bool bDown)
{
    const TArray<FString> Names = GetNames(Data);
    ENGINE_RETURN_IF_ERROR(ChangeRows(Data, Editor, FString::Format("Move {}", Describe(Data)), [&Names, bDown](TArray<FAssetRow>& Rows) -> TResult<void>
    {
        // From the end that they move to, so that two beside each other both move; at the end itself they stay
        const int32 Step = bDown ? 1 : -1;
        for (int32 Count = 1; Count < Rows.Num(); ++Count)
        {
            const int32 Place = bDown ? Rows.Num() - 1 - Count : Count;
            if (Names.Contains(Rows[Place].Name) && !Names.Contains(Rows[Place + Step].Name))
            {
                Swap(Rows[Place], Rows[Place + Step]);
            }
        }
        return {};
    }));
    return FString();
}

TResult<FString> LDataEditorLibrary::KeepOrder(FDataEditorData& Data, MEditor& Editor)
{
    TMap<FString, int32> Places;
    for (int32 Place = 0; Place < Data.Shown.Num(); ++Place)
    {
        Places.Add(Data.Files[Data.Shown[Place]].Name, Place);
    }
    ENGINE_RETURN_IF_ERROR(ChangeRows(Data, Editor, "Sort Rows", [&Places](TArray<FAssetRow>& Rows) -> TResult<void>
    {
        Rows.StableSort([&Places](const FAssetRow& A, const FAssetRow& B)
        {
            const int32* const Left = Places.Find(A.Name);
            const int32* const Right = Places.Find(B.Name);
            return (Left != nullptr ? *Left : Places.Num()) < (Right != nullptr ? *Right : Places.Num());
        });
        return {};
    }));
    Data.Sort = FUITableSort();
    return FString("Saved the rows in this order.");
}

TResult<FString> LDataEditorLibrary::Delete(FDataEditorData& Data, MEditor& Editor, bool bAnyway)
{
    Data.Breaks.Clear();
    if (!Data.bTable)
    {
        (void)Editor.RunCommand("asset.delete", FCommandArguments().SetArgument("asset", GetIds(Data)));
        return FString();
    }
    if (const FAssetUsers Users = LAssetCommandsLibrary::FindUsers(Data.Selected, Editor.GetAuthoringContext()); !bAnyway && !Users.IsEmpty())
    {
        const FString Where = !Users.References.IsEmpty() ? Users.References[0].Where : Users.Unread[0].Where;
        const int32 More = Users.References.Num() + Users.Unread.Num() - 1;
        Data.Breaks = FString::Format("{} is used by {}{}.", Describe(Data), Where, More > 0 ? FString::Format(" and {} more", More) : FString());
        return FString();
    }
    const TArray<FString> Names = GetNames(Data);
    ENGINE_RETURN_IF_ERROR(ChangeRows(Data, Editor, FString::Format("Delete {}", Describe(Data)), [&Names](TArray<FAssetRow>& Rows) -> TResult<void>
    {
        Rows.RemoveAll([&Names](const FAssetRow& Row) { return Names.Contains(Row.Name); });
        return {};
    }));
    return FString();
}

TResult<FString> LDataEditorLibrary::Join(const FDataEditorData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Tab = Registry.FindAsset(Data.Tab);
    if (Tab == nullptr)
    {
        return MakeError("The asset is gone.");
    }

    // Those that are in one table already stay there. When the rest fills one folder, the table takes its place
    const FString Folder = LPathLibrary::GetDirectory(Registry.GetDisplayPath(*Tab));
    TArray<FString> Ids;
    bool bFolder = Folder != "Content";
    for (const FDataEditorFile& File : Data.Files)
    {
        const FAssetEntry* const Entry = Registry.FindAsset(File.Asset);
        if (Entry != nullptr && !File.bReadOnly && Registry.FindTable(*Entry) == nullptr)
        {
            Ids.Add(File.Asset.ToString());
            bFolder = bFolder && LPathLibrary::GetDirectory(Registry.GetDisplayPath(*Entry)) == Folder;
        }
    }
    FCommandArguments Arguments;
    Arguments.SetArgument(bFolder ? "folder" : "asset", bFolder ? Folder : FString::Join(Ids, ","));
    if (!bFolder)
    {
        Arguments.SetArgument("name", FString::Format("{} Table", Data.Struct->DisplayName));
    }
    if (const TOptional<FCommandResult> Made = Editor.RunCommand("table.make", Arguments); Made.IsSet())
    {
        (void)Editor.RunCommand("asset.open", FCommandArguments().SetArgument("asset", FAssetId(Made->Asset).ToString()));
    }
    return FString();
}
