#include "DataEditor/Library/FDataEditor.h"

#include "Application/MApplication.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/Library/FDataFiles.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Properties/PropertiesTypes.h"
#include "Reflection/Library/FPropertyText.h"
#include "Transactions/Library/FFileEdits.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"

void FDataEditor::Read(FDataEditorData& Data, MEditor& Editor)
{
    Data.Struct = nullptr;
    Data.Problem.Clear();
    Data.Files.Clear();
    Data.Changed = IndexNone;
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    const TResult<FString> Own = Registry.LoadText(Data.Asset, FAssetsAssetTypes::Data);
    if (Own.IsError())
    {
        Data.Problem = Own.GetError().Message;
        return;
    }
    if (const TResult<TArray<FString>> Tables = FPropertyText::GetTableNames(*Own); Tables.IsOk() && Tables->IsEmpty())
    {
        return;
    }
    const TResult<const FStructInfo*> Found = FDataFiles::FindStruct(Types, *Own, MAssetRegistry::GetDisplayName(*Registry.FindAsset(Data.Asset)));
    if (Found.IsError())
    {
        Data.Problem = Found.GetError().Message;
        return;
    }

    // The open file, and every other one that holds the same struct
    for (const FAssetEntry& Entry : Registry.GetEntries(FAssetsAssetTypes::Data))
    {
        const FString Name = MAssetRegistry::GetDisplayName(Entry);
        const TResult<FString> Text = Registry.LoadText(Entry.Id, FAssetsAssetTypes::Data);
        const TResult<const FStructInfo*> Held =
            Text.IsOk() ? FDataFiles::FindStruct(Types, *Text, Name) : TResult<const FStructInfo*>(Text.GetError());
        if (Held.IsError() || *Held != *Found)
        {
            continue;
        }
        FDataEditorFile File;
        File.Asset = Entry.Id;
        File.Name = Name;
        File.Values = MStructObject(**Found);
        File.bReadOnly = MAssetRegistry::CheckCanChange(Entry).IsError();
        if (const TResult<void> Values = FDataFiles::Read(**Found, File.Values.Get(), *Text, Name); Values.IsOk())
        {
            Data.Files.Add(MoveTemp(File));
        }
        else if (Entry.Id == Data.Asset)
        {
            Data.Problem = Values.GetError().Message;
            return;
        }
    }
    Data.Struct = *Found;
    Data.Files.Sort([&Registry](const FDataEditorFile& A, const FDataEditorFile& B)
    {
        return A.Name != B.Name ? A.Name < B.Name
                                : Registry.GetDisplayPath(*Registry.FindAsset(A.Asset)) < Registry.GetDisplayPath(*Registry.FindAsset(B.Asset));
    });
}

void FDataEditor::Refresh(FDataEditorData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const bool bData = Registry.GetChangedAssets().ContainsByPredicate([&Registry](FAssetId Id)
    {
        const FAssetEntry* const Entry = Registry.FindAsset(Id);
        return Entry == nullptr || Entry->Type == FAssetsAssetTypes::Data;
    });
    if (bData && Data.Changed == IndexNone)
    {
        Read(Data, Editor);
    }
}

FDataEditorFile* FDataEditor::FindOpen(FDataEditorData& Data)
{
    return Data.Files.FindByPredicate([&Data](const FDataEditorFile& File)
    {
        return File.Asset == Data.Asset;
    });
}

void FDataEditor::MarkChanged(FDataEditorData& Data)
{
    Data.Changed = Data.Files.IndexOfByPredicate([&Data](const FDataEditorFile& File)
    {
        return File.Asset == Data.Asset;
    });
}

TResult<FString> FDataEditor::Save(FDataEditorData& Data, MEditor& Editor)
{
    if (!Data.Files.IsValidIndex(Data.Changed))
    {
        return FString();
    }
    const FDataEditorFile& File = Data.Files[Data.Changed];
    const TResult<FString> Saved = Write(Editor, File.Asset, *Data.Struct, File.Values.Get());

    // What the files say counts, also after a change that failed
    Read(Data, Editor);
    return Saved;
}

TResult<FString> FDataEditor::ChooseStruct(FDataEditorData& Data, MEditor& Editor, int32 Index)
{
    const TArray<const FStructInfo*>& Structs = Editor.GetApplication().GetComponentTypes().GetStructs();
    if (!Structs.IsValidIndex(Index))
    {
        return FString();
    }
    const TResult<FString> Saved = Write(Editor, Data.Asset, *Structs[Index], Structs[Index]->Defaults);
    Read(Data, Editor);
    return Saved;
}

TResult<FString> FDataEditor::MakeAnother(const FDataEditorData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Asset);
    if (Entry == nullptr || Data.Struct == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    MCommandArguments Arguments;
    Arguments.SetArgument("name", FString::Format("New {}", Data.Struct->DisplayName));
    Arguments.SetArgument("type", FAssetsAssetTypes::Data.GetText());
    Arguments.SetArgument("text", FDataFiles::Write(*Data.Struct, Data.Struct->Defaults));
    if (MAssetRegistry::CheckCanChange(*Entry).IsOk())
    {
        Arguments.SetArgument("folder", FPath::GetDirectory(Registry.GetDisplayPath(*Entry)));
    }
    const TOptional<FCommandResult> Made = Editor.RunCommand("asset.create", Arguments);
    if (!Made.IsSet())
    {
        return FString();
    }
    (void)Editor.RunCommand("asset.open", MCommandArguments().SetArgument("asset", FAssetId(Made->Asset).ToString()));
    return Made->Message;
}

TArray<FPropertyTableRow> FDataEditor::GetRows(const FDataEditorData& Data, MEditor& Editor)
{
    const FAssetTypeDesc* const Type =
        Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(FAssetsAssetTypes::Data);
    TArray<FPropertyTableRow> Rows;
    for (const FDataEditorFile& File : Data.Files)
    {
        FPropertyTableRow Row;
        Row.Name = File.Name;
        Row.Icon = Type != nullptr ? Type->Icon : EUIIcon::Package;
        Row.Color = Type != nullptr ? FUIStyles::GetHueColor(SUI::GetStyle(), Type->Hue) : SUI::GetStyle().Colors.TextMuted;
        Row.Struct = Data.Struct;
        Row.Object = File.Values.Get();
        Row.bSelected = File.Asset == Data.Asset;
        Row.bReadOnly = File.bReadOnly;
        Rows.Add(MoveTemp(Row));
    }
    return Rows;
}

TResult<FString> FDataEditor::Write(MEditor& Editor, FAssetId Asset, const FStructInfo& Struct, const void* Values)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    const TResult<FString> Before = Registry.LoadText(Asset, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(Before);
    const FString Name = MAssetRegistry::GetDisplayName(*Entry);
    ENGINE_RETURN_IF_ERROR(FFileEdits::Change(Editor.GetTransactions(), FString::Format("Change {}", Name), EChangeSource::Editor,
        Entry->SourcePath, FDataFiles::Write(Struct, Values, *Before)));
    return FString::Format("Saved {}.", Name);
}
