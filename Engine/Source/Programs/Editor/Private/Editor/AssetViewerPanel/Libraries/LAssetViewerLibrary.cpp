#include "Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Libraries/LAssetTablesLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Editor/Common/Libraries/LAssetMetaEditsLibrary.h"
#include "Editor/Common/Libraries/LEditorTextLibrary.h"
#include "Editor/DataEditor/Objects/MDataAssetEditor.h"
#include "Editor/GraphEditor/Objects/MGraphAssetEditor.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "Platform/Libraries/LPlatformShellLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Graphs/Registries/MGraphKindRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

void LAssetViewerLibrary::Stop(FAssetViewerData& Data, MEditor& Editor)
{
    // A change of what was shown until now is kept
    if (Data.bImportChanged)
    {
        (void)SaveImport(Data, Editor);
    }
    if (Data.AssetEditor.IsValid() && Data.AssetEditor->HasChange())
    {
        (void)Data.AssetEditor->Save();
    }
    Data.AssetEditor.Reset();
}

void LAssetViewerLibrary::Open(FAssetViewerData& Data, MEditor& Editor, const FAssetEntry& Entry)
{
    Data.Asset = Entry.Id;
    Data.Type = Entry.Type;
    Data.Fields.bReadOnly = MAssetRegistry::CheckCanChange(Entry).IsError();
    Data.FileBytes = LFileSystemLibrary::GetFileSize(LAssetTablesLibrary::GetFile(Entry.File));
    Data.Users = LAssetCommandsLibrary::FindUsers(Entry.Id, Editor.GetAuthoringContext());
    Data.ReferencesAt = Editor.GetTransactions().GetChangeCount();
    ReadImport(Data, Editor);
    const FAssetEditorDesc* const Own = Editor.GetApplication().GetRegistries().GetRegistry<MAssetEditorRegistry>().FindDesc(Entry.Type);
    if (Own != nullptr && Own->Create)
    {
        Data.AssetEditor = Own->Create(Editor, Entry.Id);
    }
    else if (Editor.GetAuthoringContext().GraphKinds->FindDesc(Entry.Type) != nullptr)
    {
        Data.AssetEditor = MakeUnique<MGraphAssetEditor>(Editor, Entry.Id);
    }
    else if (const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Entry.Type);
             Type != nullptr && Type->Struct != nullptr)
    {
        // A type of a project whose files hold one struct needs no window of its own
        Data.AssetEditor = MakeUnique<MDataAssetEditor>(Editor, Entry.Id);
    }
}

void LAssetViewerLibrary::ReadImport(FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    Data.Meta = Entry != nullptr ? LAssetFileLibrary::LoadMetaOf(Entry->File) : FAssetMeta();
    Data.bImportChanged = false;
}

TResult<FString> LAssetViewerLibrary::SaveImport(FAssetViewerData& Data, MEditor& Editor)
{
    // The head of the asset's file is read again, so only the import settings change
    Data.bImportChanged = false;
    const FString Title = GetTitle(Data, Editor);
    ENGINE_RETURN_IF_ERROR(LAssetMetaEditsLibrary::Change(Editor, Data.Asset, FString::Format("Import Settings of {}", Title), [&Data](FAssetMeta& Meta)
    {
        Meta.MeshImport = Data.Meta.MeshImport;
        Meta.TextureImport = Data.Meta.TextureImport;
    }));
    return FString::Format("Saved the import settings of {}.", Title);
}

TArray<FMenuItem> LAssetViewerLibrary::BuildAssetMenu(const FAssetViewerData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::Command(Editor, "content.browse", FCommandArguments().SetArgument("asset", Data.Asset.ToString())));
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Action("Copy Path", EAssetViewerAction::CopyPath, false, true, {}, "Puts its path in Content on the clipboard"));
    Items.Add(LMenusLibrary::Action("Show in File Manager", EAssetViewerAction::ShowInFileManager));
    Items.Add(LMenusLibrary::Action("Open in Default App", EAssetViewerAction::OpenInApp));
    return Items;
}

TResult<FString> LAssetViewerLibrary::RunAssetMenuItem(const FAssetViewerData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        return LMenusLibrary::Run(Editor, Item);
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Asset);
    if (Entry == nullptr)
    {
        return FString();
    }
    switch (static_cast<EAssetViewerAction>(Item.Action))
    {
    case EAssetViewerAction::CopyPath:
        LUILibrary::CopyToClipboard(Registry.GetDisplayPath(*Entry));
        return FString("Copied the path.");
    case EAssetViewerAction::ShowInFileManager:
        ENGINE_RETURN_IF_ERROR(LPlatformShellLibrary::OpenFile(LPathLibrary::GetDirectory(LAssetTablesLibrary::GetFile(Entry->File))));
        break;
    case EAssetViewerAction::OpenInApp:
        // The other program could save over it
        ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
        ENGINE_RETURN_IF_ERROR(LPlatformShellLibrary::OpenFile(LAssetTablesLibrary::GetFile(Entry->File)));
        break;
    }
    return FString();
}

FString LAssetViewerLibrary::GetTitle(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Data.Asset.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset) : nullptr;
    return Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString();
}

void LAssetViewerLibrary::Refresh(FAssetViewerData& Data, MEditor& Editor)
{
    if (!Data.Asset.IsValid())
    {
        return;
    }

    // An asset that went away has its tab closed by the tool
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    if (Entry == nullptr)
    {
        Data.Asset = FAssetId();
        Data.bImportChanged = false;
        Data.AssetEditor.Reset();
        return;
    }

    // Its file may have changed outside the tab or through undo; a change made here comes first
    const uint64 Changes = Editor.GetTransactions().GetChangeCount() + Data.History.GetChangeCount();
    const bool bChanges = Data.ReferencesAt != Changes;
    const bool bFile = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangedAssets().Contains(Data.Asset);
    if (!Data.bImportChanged && (bChanges || bFile))
    {
        // Undo writes the file too, and what it says shows at once
        const FAssetMeta Before = Data.Meta;
        ReadImport(Data, Editor);
        if (!Before.HasSameImport(Data.Meta))
        {
            Editor.GetApplication().GetSubsystem<MAssetRegistry>().PollSoon();
        }
    }
    if (Data.AssetEditor.IsValid())
    {
        if (!Data.AssetEditor->HasChange() && (bChanges || bFile))
        {
            Data.AssetEditor->Read();
        }
        Data.AssetEditor->Update();
    }
    if (!bChanges)
    {
        return;
    }
    Data.ReferencesAt = Changes;
    Data.FileBytes = LFileSystemLibrary::GetFileSize(LAssetTablesLibrary::GetFile(Entry->File));
    Data.Users = LAssetCommandsLibrary::FindUsers(Data.Asset, Editor.GetAuthoringContext());
}

TArray<FAssetFactSectionView> LAssetViewerLibrary::GetFacts(const FAssetViewerData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Data.Asset.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset) : nullptr;
    if (Entry == nullptr)
    {
        return {};
    }

    // What it is and where it lives, then what its type holds
    TArray<FAssetFactSectionView> Sections;
    const FString Folder = LPathLibrary::GetDirectory(Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetDisplayPath(*Entry));
    const FString TypeLabel = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetLabel(Data.Type);
    FAssetFactSectionView Identity = FAssetFactSectionView("Asset");
    Identity.AddFact("Type", TypeLabel);
    Identity.AddFact("Folder", Folder);
    Sections.Add(MoveTemp(Identity));
    const int32 First = Sections.Num();
    if (Data.AssetEditor.IsValid())
    {
        Data.AssetEditor->AddFacts(Sections);
    }
    if (Data.FileBytes.IsSet())
    {
        // It ends what the type says first
        if (Sections.Num() == First)
        {
            Sections.Emplace(TypeLabel);
        }
        Sections[First].AddFact("File Size", LEditorTextLibrary::FormatBytes(*Data.FileBytes));
    }
    Sections.Add(MakeUsers("Used By", Data.Users, Editor));

    // Only sections with rows, and with a search only what matches it
    TArray<FAssetFactSectionView> Shown;
    for (FAssetFactSectionView& Section : Sections)
    {
        if (!Data.Fields.Search.IsEmpty() && !Section.Name.Contains(Data.Fields.Search, ECaseSensitivity::Insensitive))
        {
            TArray<FAssetFactView> Kept;
            for (const FAssetFactView& Fact : Section.Facts)
            {
                if (Fact.Label.Contains(Data.Fields.Search, ECaseSensitivity::Insensitive) || Fact.Value.Contains(Data.Fields.Search, ECaseSensitivity::Insensitive))
                {
                    Kept.Add(Fact);
                }
            }
            Section.Facts = MoveTemp(Kept);
        }
        if (!Section.Facts.IsEmpty())
        {
            Section.bFolded = WAssetFieldsWidget::IsFolded(Data.Fields, Section.Name);
            Shown.Add(MoveTemp(Section));
        }
    }
    return Shown;
}

FAssetFactSectionView LAssetViewerLibrary::MakeUsers(FStringView Name, const FAssetUsers& Users, MEditor& Editor)
{
    // Each asset once, in the order found, counting how often it points at the shown one
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    FAssetFactSectionView Section = FAssetFactSectionView(FString(Name));
    TArray<int32> Counts;
    for (const FAssetReference& Reference : Users.References)
    {
        const FAssetEntry* const Holder = Reference.Holder.IsValid() ? Assets.FindAsset(Reference.Holder) : nullptr;
        if (Holder == nullptr)
        {
            continue;
        }
        const int32 Index = Section.Facts.IndexOfByPredicate([&Reference](const FAssetFactView& Fact)
        {
            return Fact.User == Reference.Holder;
        });
        if (Index >= 0)
        {
            ++Counts[Index];
            continue;
        }
        FAssetFactView User;
        User.Value = MAssetRegistry::GetDisplayName(*Holder);
        User.User = Holder->Id;
        User.UserType = Holder->Type;
        Section.Facts.Add(MoveTemp(User));
        Counts.Add(1);
    }
    for (int32 Index = 0; Index < Section.Facts.Num(); ++Index)
    {
        FAssetFactView& User = Section.Facts[Index];
        const FString Uses = LSceneLibrary::HoldsObjects(User.UserType) ? FString::FormatCount(Counts[Index], "entity", "entities")
                                                                 : FString::FormatCount(Counts[Index], "field", "fields");
        User.Tooltip = FString::Format("Open {} ({}){}{}", User.Value, Assets.GetLabel(User.UserType), LEditorTextLibrary::Separator, Uses);
    }
    for (const FUnreadAsset& Unread : Users.Unread)
    {
        Section.AddWarning(FString::Format("{} cannot be read and may use it too: {}", Unread.Where, Unread.Reason));
    }
    return Section;
}
