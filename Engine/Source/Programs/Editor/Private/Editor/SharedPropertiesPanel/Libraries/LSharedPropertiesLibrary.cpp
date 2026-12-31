#include "Editor/SharedPropertiesPanel/Libraries/LSharedPropertiesLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetValuesRegistry.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "EditorFramework/Properties/Libraries/LPropertyChangesLibrary.h"
#include "UI/Objects/MUIContext.h"

void LSharedPropertiesLibrary::RegisterCommands(MEditorTool& Tool, FSharedPropertiesData& Data, MEditor& Editor)
{
    FCommandDesc Command("asset.editTogether", "Edit Assets Together");
    Command.Category = "Asset";
    Command.Description = "Shows the properties that several assets share in one small window, where a change goes to all of them.";
    Command.Inputs = {FCommandInput::MakeRequired(
        "asset", "asset", "The asset's name, its path in Content, or its id; several with commas between")};
    Command.Run = [&Data, &Editor](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
        TArray<FAssetId> Assets;
        for (const FString& Text : FString(Arguments.GetArgument("asset")).Split(","))
        {
            const TResult<FAssetEntry> Entry = Registry.Resolve(Text.View().TrimStartAndEnd());
            ENGINE_RETURN_IF_ERROR(Entry);
            Assets.AddUnique(Entry->Id);
        }
        Show(Data, Editor, MoveTemp(Assets));
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::SharedProperties);
        return FCommandResult(FString::Format("Showing the properties of {}.", FString::FormatCount(Data.Assets.Num(), "asset", "assets")));
    };
    Tool.RegisterCommand(MoveTemp(Command));
}

void LSharedPropertiesLibrary::Show(FSharedPropertiesData& Data, MEditor& Editor, TArray<FAssetId> Assets)
{
    Data.Assets = MoveTemp(Assets);
    Data.Revealed.Clear();
    Read(Data, Editor);
}

void LSharedPropertiesLibrary::Refresh(FSharedPropertiesData& Data, MEditor& Editor)
{
    if (Data.Assets.IsEmpty() || Data.Changed != IndexNone)
    {
        return;
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const bool bChanged = Registry.GetChangedAssets(Data.SeenChanges).ContainsByPredicate([&Data](FAssetId Id)
    {
        return Data.Assets.Contains(Id);
    });
    Data.SeenChanges = Registry.GetChangeCount();
    if (bChanged)
    {
        Read(Data, Editor);
    }
}

FString LSharedPropertiesLibrary::GetHeading(const FSharedGroup& Group)
{
    return FString::Format("{} \xC2\xB7 {}", Group.Name, Group.Assets.Num());
}

FPropertyGridContext LSharedPropertiesLibrary::MakeContext(FSharedPropertiesData& Data, MEditor& Editor, int32 Index)
{
    const FSharedGroup& Group = Data.Groups[Index];
    FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    Context.Base = Group.Assets.Last().Values.Base.Get();
    MMixedValues::SetHooks(Context, Group.Mixed, Group.Name, Data.Revealed);
    return Context;
}

void LSharedPropertiesLibrary::BeforeEdit(FSharedPropertiesData& Data, int32 Index, const FPropertyEdit& Edit)
{
    const MStructObject& Shown = Data.Groups[Index].Assets.Last().Values.Values;
    LPropertyChangesLibrary::Keep(Data.ChangedNow, Edit.Path, Edit, LPropertyPathsLibrary::Find(*Shown.GetStruct(), Shown.Get(), Edit.Path));
}

void LSharedPropertiesLibrary::AfterEdit(FSharedPropertiesData& Data, MEditor& Editor, int32 Index)
{
    FSharedGroup& Group = Data.Groups[Index];
    const MStructObject& Shown = Group.Assets.Last().Values.Values;
    const FStructInfo& Struct = *Shown.GetStruct();
    for (const FPropertyChange& Change : Data.ChangedNow)
    {
        const TResult<FPropertyTarget> From = LPropertyPathsLibrary::Find(Struct, Shown.Get(), Change.Path);
        for (int32 Other = 0; Other + 1 < Group.Assets.Num(); ++Other)
        {
            // A reset gives each asset back what it is based on itself
            const FAssetValues& Values = Group.Assets[Other].Values;
            const bool bOwnBase = Change.bReset && Values.Base.Get() != nullptr;
            const TResult<FPropertyTarget> To = LPropertyPathsLibrary::Find(Struct, Values.Values.Get(), Change.Path);
            const TResult<FPropertyTarget> Source = bOwnBase ? LPropertyPathsLibrary::Find(Struct, Values.Base.Get(), Change.Path) : From;
            if (To.IsOk() && Source.IsOk())
            {
                LPropertyChangesLibrary::Copy(Change, *Source, *To);
            }
        }
        const FString Path = FString::Format("{}.{}", Group.Name, Change.Path);
        if (Change.bReset)
        {
            Data.Revealed.Remove(Path);
        }
        else
        {
            Data.Revealed.AddUnique(Path);
        }
    }
    Data.ChangedNow.Clear();
    Data.Changed = Index;
    Group.Mixed->Forget();

    // What shows the assets, such as the viewport, follows while a value is dragged
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const MAssetValuesRegistry& Types = Editor.GetApplication().GetRegistries().GetRegistry<MAssetValuesRegistry>();
    for (const FSharedAsset& Asset : Group.Assets)
    {
        const FAssetEntry* const Entry = Registry.FindAsset(Asset.Id);
        const FAssetValuesDesc* const Type = Entry != nullptr ? Types.FindDesc(Entry->Type) : nullptr;
        if (Type != nullptr && Type->Show)
        {
            Type->Show(Editor, Asset.Id, Asset.Values);
        }
    }
}

TResult<FString> LSharedPropertiesLibrary::Save(FSharedPropertiesData& Data, MEditor& Editor)
{
    if (!Data.Groups.IsValidIndex(Data.Changed))
    {
        return FString();
    }
    const int32 Index = Data.Changed;
    Data.Changed = IndexNone;
    const TResult<TArray<FAssetId>> Written = Write(Editor, Data.Groups[Index]);

    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const MAssetValuesRegistry& Types = Editor.GetApplication().GetRegistries().GetRegistry<MAssetValuesRegistry>();
    if (Written.IsError())
    {
        // What the files still say counts
        Read(Data, Editor);
        for (const FSharedGroup& Group : Data.Groups)
        {
            for (const FSharedAsset& Asset : Group.Assets)
            {
                const FAssetValuesDesc* const Type = Types.FindDesc(Registry.FindAsset(Asset.Id)->Type);
                if (Type->Show)
                {
                    Type->Show(Editor, Asset.Id, Asset.Values);
                }
            }
        }
        return Written.GetError();
    }
    if (Written->IsEmpty())
    {
        return FString();
    }
    Editor.GetApplication().GetSubsystem<MAssetRegistry>().PollSoon();
    for (const FAssetTypeDesc* const Type : Registry.GetAssetTypes().GetSorted())
    {
        const FAssetValuesDesc* const Values = Types.FindDesc(Type->Name);
        if (Values == nullptr || !Values->OnSaved)
        {
            continue;
        }
        TArray<FAssetId> OfType;
        TArray<const FAssetValues*> TheirValues;
        for (const FSharedAsset& Asset : Data.Groups[Index].Assets)
        {
            if (Written->Contains(Asset.Id) && Registry.FindAsset(Asset.Id)->Type == Type->Name)
            {
                OfType.Add(Asset.Id);
                TheirValues.Add(&Asset.Values);
            }
        }
        if (!OfType.IsEmpty())
        {
            Values->OnSaved(Editor, OfType, TheirValues);
        }
    }
    return FString::Format("Changed {}.", FString::FormatCount(Written->Num(), "asset", "assets"));
}

TResult<TArray<FAssetId>> LSharedPropertiesLibrary::Write(MEditor& Editor, const FSharedGroup& Group)
{
    // Every change is made before the first file is written, so one that cannot be made leaves all files as they are
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const MAssetValuesRegistry& Types = Editor.GetApplication().GetRegistries().GetRegistry<MAssetValuesRegistry>();
    TArray<FFileEdit> Edits;
    TArray<FAssetId> Changed;
    for (const FSharedAsset& Asset : Group.Assets)
    {
        const FAssetEntry* const Entry = Registry.FindAsset(Asset.Id);
        const FAssetValuesDesc* const Type = Entry != nullptr ? Types.FindDesc(Entry->Type) : nullptr;
        if (Type == nullptr)
        {
            return MakeError("One of the assets is gone. Nothing is changed.");
        }
        TResult<FFileEdit> Edit = Type->MakeEdit(Editor, *Entry, Asset.Values);
        ENGINE_RETURN_IF_ERROR(Edit);
        if (Edit->Before != Edit->After)
        {
            Edit->Asset = Asset.Id;
            Edits.Add(MoveTemp(*Edit));
            Changed.Add(Asset.Id);
        }
    }
    MJobSystem& Jobs = Editor.GetApplication().GetSubsystem<MJobSystem>();
    ENGINE_RETURN_IF_ERROR(LFileEditsLibrary::Write(Edits, false, &Jobs));
    LFileEditsLibrary::Record(Editor.GetTransactions(),
        FString::Format("Change {} of {}", Group.Name, FString::FormatCount(Changed.Num(), "Asset", "Assets")), EChangeSource::Editor,
        MoveTemp(Edits), &Registry, &Jobs);
    return Changed;
}

FString LSharedPropertiesLibrary::GetEmptyText(const FSharedPropertiesData& Data, MEditor& Editor)
{
    if (Data.Assets.IsEmpty())
    {
        return FString("Select assets in the Content Browser, right-click them and choose Edit Together.");
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const MAssetValuesRegistry& Types = Editor.GetApplication().GetRegistries().GetRegistry<MAssetValuesRegistry>();
    TArray<FString> Labels;
    for (const FAssetTypeDesc* const Type : Registry.GetAssetTypes().GetSorted())
    {
        if (Types.FindDesc(Type->Name) != nullptr)
        {
            Labels.Add(Registry.GetLabel(Type->Name));
        }
    }
    return FString::Format("These assets have no properties to change here. These types do: {}.", FString::Join(Labels, ", "));
}

void LSharedPropertiesLibrary::Read(FSharedPropertiesData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    Data.Groups.Clear();
    Data.ChangedNow.Clear();
    Data.Changed = IndexNone;
    Data.SeenChanges = Registry.GetChangeCount();
    Data.Assets.RemoveAll([&Registry](FAssetId Id)
    {
        return Registry.FindAsset(Id) == nullptr;
    });
    TArray<FString> Names;
    TArray<FString> Reasons;
    for (const FAssetId Id : Data.Assets)
    {
        const FAssetEntry& Entry = *Registry.FindAsset(Id);
        Names.Add(Registry.GetDisplayPath(Entry));
        TResult<FAssetValues> Values = ReadValues(Editor, Entry);
        if (Values.IsError())
        {
            Reasons.Add(FString::Format("{}: {}", MAssetRegistry::GetDisplayName(Entry), Values.GetError().Message));
            continue;
        }

        // Assets with one struct change together
        FSharedGroup* Group = Data.Groups.FindByPredicate([&Values](const FSharedGroup& Known)
        {
            return Known.Assets[0].Values.Values.GetStruct() == Values->Values.GetStruct();
        });
        if (Group == nullptr)
        {
            Group = &Data.Groups.Emplace();
            Group->Name = Values->Name;
        }
        FSharedAsset Asset;
        Asset.Id = Id;
        Asset.Values = MoveTemp(*Values);
        Group->Assets.Add(MoveTemp(Asset));
    }
    for (int32 Index = 0; Index < Data.Groups.Num(); ++Index)
    {
        const MStructObject& Shown = Data.Groups[Index].Assets.Last().Values.Values;
        Data.Groups[Index].Mixed = MakeShared<MMixedValues>(*Shown.GetStruct(), Shown.Get(), [&Data, Index]()
        {
            const TArray<FSharedAsset>& Assets = Data.Groups[Index].Assets;
            TArray<const void*> Others;
            for (int32 Other = 0; Other + 1 < Assets.Num(); ++Other)
            {
                Others.Add(Assets[Other].Values.Values.Get());
            }
            return Others;
        });
    }
    Data.Title = FString::FormatCount(Data.Assets.Num(), "asset", "assets");
    Data.Names = FString::Join(Names, "\n");
    Data.LeftOut = Reasons.IsEmpty() ? FString() : FString::Format("{} left out", FString::FormatCount(Reasons.Num(), "asset", "assets"));
    Data.LeftOutReasons = FString::Join(Reasons, "\n");
}

TResult<FAssetValues> LSharedPropertiesLibrary::ReadValues(MEditor& Editor, const FAssetEntry& Entry)
{
    const FAssetValuesDesc* const Type = Editor.GetApplication().GetRegistries().GetRegistry<MAssetValuesRegistry>().FindDesc(Entry.Type);
    if (Type == nullptr)
    {
        return MakeError("It has no properties to change here.");
    }
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(Entry));
    return Type->Read(Editor, Entry);
}
