#include "Editor/DataEditor/Libraries/LDataEditorLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/Registries/MComponentRegistry.h"

void LDataEditorLibrary::Read(FDataEditorData& Data, MEditor& Editor)
{
    Data.Struct = nullptr;
    Data.Problem.Clear();
    Data.Files.Clear();
    Data.Changed = IndexNone;
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    Data.SeenChanges = Registry.GetChangeCount();
    const FAssetEntry* const Open = Registry.FindAsset(Data.Asset);
    Data.Type = Open != nullptr ? Open->Type : FAssetsAssetTypes::Data;
    const TResult<FString> Own = Registry.LoadText(Data.Asset, Data.Type);
    if (Own.IsError())
    {
        Data.Problem = Own.GetError().Message;
        return;
    }
    if (const TResult<TArray<FString>> Tables = LPropertyTextLibrary::GetTableNames(*Own); Data.Type == FAssetsAssetTypes::Data && Tables.IsOk() && Tables->IsEmpty())
    {
        return;
    }
    const TResult<const FStructInfo*> Found = FindStruct(Editor, Data.Type, *Own, MAssetRegistry::GetDisplayName(*Open));
    if (Found.IsError())
    {
        Data.Problem = Found.GetError().Message;
        return;
    }

    // The open file, and every other one that holds the same struct
    for (const FAssetEntry& Entry : Registry.GetEntries(Data.Type))
    {
        const FString Name = MAssetRegistry::GetDisplayName(Entry);
        const TResult<FString> Text = Registry.LoadText(Entry.Id, Data.Type);
        const TResult<const FStructInfo*> Held =
            Text.IsOk() ? FindStruct(Editor, Data.Type, *Text, Name) : TResult<const FStructInfo*>(Text.GetError());
        if (Held.IsError() || *Held != *Found)
        {
            continue;
        }
        FDataEditorFile File;
        File.Asset = Entry.Id;
        File.Name = Name;
        File.Values = MStructObject(**Found);
        File.bReadOnly = MAssetRegistry::CheckCanChange(Entry).IsError();
        if (const TResult<void> Values = LDataFilesLibrary::Read(**Found, File.Values.Get(), *Text, Name); Values.IsOk())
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

TResult<const FStructInfo*> LDataEditorLibrary::FindStruct(MEditor& Editor, FName Type, FStringView Text, FStringView Name)
{
    // All files of such a type hold the same one; a data file names its own
    const FAssetTypeDesc* const Desc = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Type);
    return Desc != nullptr && Desc->Struct != nullptr ? TResult<const FStructInfo*>(Desc->Struct) : LDataFilesLibrary::FindStruct(Editor.GetApplication().GetComponentTypes(), Text, Name);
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
        return Entry == nullptr || Entry->Type == Data.Type;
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

    // What the files say counts, also after a change that failed
    Read(Data, Editor);
    return Saved;
}

TResult<FString> LDataEditorLibrary::ChooseStruct(FDataEditorData& Data, MEditor& Editor, int32 Index)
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

TResult<FString> LDataEditorLibrary::MakeAnother(const FDataEditorData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Asset);
    if (Entry == nullptr || Data.Struct == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    FCommandArguments Arguments;
    Arguments.SetArgument("name", FString::Format("New {}", Data.Struct->DisplayName));
    Arguments.SetArgument("type", Data.Type.GetText());
    Arguments.SetArgument("text", LDataFilesLibrary::Write(*Data.Struct, Data.Struct->Defaults));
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

TArray<FPropertyTableRow> LDataEditorLibrary::GetRows(const FDataEditorData& Data, MEditor& Editor)
{
    const FAssetTypeDesc* const Type =
        Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Data.Type);
    TArray<FPropertyTableRow> Rows;
    for (const FDataEditorFile& File : Data.Files)
    {
        FPropertyTableRow Row;
        Row.Name = File.Name;
        Row.Icon = Type != nullptr ? Type->Icon : EUIIcon::Package;
        Row.Color = Type != nullptr ? LUIStylesLibrary::GetHueColor(LUILibrary::GetStyle(), Type->Hue) : LUILibrary::GetStyle().Colors.TextMuted;
        Row.Struct = Data.Struct;
        Row.Object = File.Values.Get();
        Row.bSelected = File.Asset == Data.Asset;
        Row.bReadOnly = File.bReadOnly;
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
