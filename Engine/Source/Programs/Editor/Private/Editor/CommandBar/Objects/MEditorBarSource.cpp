#include "Editor/CommandBar/Objects/MEditorBarSource.h"

#include "Application/CommandBar/Types/FCommandBarSearch.h"
#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/Common/Libraries/LEditorUserFilesLibrary.h"
#include "Editor/Common/Libraries/LEntityIconsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsStepsLibrary.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

static constexpr FLogCategory LogEditorBar = FLogCategory("CommandBar");

MEditorBarSource::MEditorBarSource(MEditor& InEditor)
    : Editor(InEditor)
{
}

void MEditorBarSource::Find(FCommandBarSearch& Search)
{
    ReadRecent();
    if (Search.Wants("/"))
    {
        AddAssets(Search);
    }
    if (Search.GetSign().IsEmpty())
    {
        AddSettings(Search);
        AddPanels(Search);
    }
    if (Search.Wants("@"))
    {
        AddEntities(Search);
    }
}

void MEditorBarSource::FindEmpty(FCommandBarSearch& Search)
{
    ReadRecent();
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    TArray<FAssetId> Open;
    for (const MEditorDocument* const Document : Editor.GetDocuments())
    {
        const FAssetEntry* const Entry = Editor.FindDocumentAsset(Document->GetFile());
        if (Entry == nullptr)
        {
            continue;
        }
        FCommandBarItem Item = DescribeAsset(*Entry);
        Item.Head = FString(Open.IsEmpty() ? FStringView("Open") : FStringView());
        Search.Add(MoveTemp(Item));
        Open.Add(Entry->Id);
    }
    bool bFirst = true;
    for (const FAssetId Id : Recent)
    {
        const FAssetEntry* const Entry = Assets.FindAsset(Id);
        if (Entry == nullptr || Open.Contains(Id))
        {
            continue;
        }
        FCommandBarItem Item = DescribeAsset(*Entry);
        Item.Head = FString(bFirst ? FStringView("Recent") : FStringView());
        bFirst = false;
        Search.Add(MoveTemp(Item));
    }
}

FCommandBarItem MEditorBarSource::DescribeAsset(const FAssetEntry& Entry) const
{
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetTypeDesc* const Type = Assets.GetAssetTypes().FindDesc(Entry.Type);
    FCommandBarItem Item;
    Item.Kind = FEditorBarKinds::Asset;
    Item.Id = Entry.Id.ToString();
    Item.Name = MAssetRegistry::GetDisplayName(Entry);
    Item.Context = Assets.GetLabel(Entry.Type);
    Item.Tip = Assets.GetDisplayPath(Entry);
    Item.Icon = Type != nullptr ? Type->Icon : EUIIcon::File;
    Item.IconColor = Type != nullptr ? LUIStylesLibrary::GetHueColor(LUILibrary::GetStyle(), Type->Hue) : LUILibrary::GetStyle().Colors.EntityOther;
    for (const MEditorDocument* const Document : Editor.GetDocuments())
    {
        const FAssetEntry* const Shown = Editor.FindDocumentAsset(Document->GetFile());
        Item.bUnsaved = Item.bUnsaved || (Shown != nullptr && Shown->Id == Entry.Id && Document->GetFile().GetUnsavedCount() > 0);
    }
    return Item;
}

void MEditorBarSource::AddAssets(FCommandBarSearch& Search)
{
    for (const FAssetEntry& Entry : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetEntries())
    {
        // Only a match is worth its text
        int32 Rank = 0;
        TArray<int32> Lit;
        if (Search.Matches(MAssetRegistry::GetDisplayName(Entry), Rank, Lit))
        {
            Search.Add(DescribeAsset(Entry), Recent.Contains(Entry.Id) ? -2 : 0);
        }
    }
}

void MEditorBarSource::AddSettings(FCommandBarSearch& Search)
{
    const FColor Color = LUILibrary::GetStyle().Colors.TextMuted;
    for (const FSettingsSectionView& Section : LProjectSettingsLibrary::GetSections(FProjectSettingsData(), Editor))
    {
        FCommandBarItem Item;
        Item.Kind = FEditorBarKinds::Section;
        Item.Id = Section.Name;
        Item.Name = Section.Name;
        Item.Context = FString::Format("Settings \xE2\x80\xBA {}", Section.Group);
        Item.Icon = EUIIcon::Settings;
        Item.IconColor = Color;
        Search.Add(MoveTemp(Item));
    }
    for (const FSettingInfo& Info : Editor.GetApplication().GetSubsystem<MSettingRegistry>().GetSettings())
    {
        // The keys of commands have rows of their own in Keyboard Shortcuts
        const FString Section = LProjectSettingsStepsLibrary::GetSectionOf(Info);
        if (Section == MEditor::ShortcutsSection)
        {
            continue;
        }
        FCommandBarItem Item;
        Item.Kind = FEditorBarKinds::Setting;
        Item.Id = Info.Name;
        Item.Name = LProjectSettingsStepsLibrary::GetDisplayName(Info.Name);
        Item.Fill = FString::Format("{} ", Info.Name);
        Item.Context = FString::Format("Settings \xE2\x80\xBA {}", Section);
        Item.Tip = FString::Format("{}\n{}", Info.Name, Info.Description);
        Item.Icon = EUIIcon::Settings;
        Item.IconColor = Color;
        // A typed name such as editor.FlySpeed finds it too
        int32 Rank = 0;
        TArray<int32> Lit;
        const bool bByName = !Search.Matches(Item.Name, Rank, Lit) && Search.Matches(Info.Name, Rank, Lit);
        Search.Add(MoveTemp(Item), 0, bByName);
    }
}

void MEditorBarSource::AddPanels(FCommandBarSearch& Search)
{
    const FColor Color = LUILibrary::GetStyle().Colors.TextMuted;
    for (const FUIPanel& Panel : Editor.GetApplication().GetUI().GetPanels().GetPanels())
    {
        if (!Panel.Desc.bListed)
        {
            continue;
        }
        FCommandBarItem Item;
        Item.Kind = FEditorBarKinds::Panel;
        Item.Id = FString(Panel.Desc.Id.GetText());
        Item.Name = Panel.Desc.Title;
        Item.Context = FString(Panel.Desc.bMainSection ? FStringView("Window") : FStringView("Window \xE2\x80\xBA Debug"));
        Item.Icon = Panel.Desc.Icon == EUIIcon::None ? EUIIcon::LayoutTemplate : Panel.Desc.Icon;
        Item.IconColor = Color;
        Search.Add(MoveTemp(Item));
    }
}

void MEditorBarSource::AddEntities(FCommandBarSearch& Search)
{
    TArray<FEntity> Found;
    Editor.GetShownWorld().Each<CNameComponent>([&Search, &Found](FEntity Entity, const CNameComponent& Name)
    {
        // Only a match is worth its text
        int32 Rank = 0;
        TArray<int32> Lit;
        if (!Entity.HasComponent<CSceneSettingsComponent>() && !Entity.HasComponent<CGeneratedComponent>() && Search.Matches(Name.Name, Rank, Lit))
        {
            Found.Add(Entity);
        }
    });
    const TArray<FString> References = LWorldCommandsLibrary::GetReferences(Found);
    for (int32 Index = 0; Index < Found.Num(); ++Index)
    {
        const FEntity Entity = Found[Index];
        FCommandBarItem Item;
        Item.Kind = FEditorBarKinds::Entity;
        Item.Id = References[Index];
        Item.Name = FString(Entity.GetName());
        Item.Context = FString(Entity.GetParent().IsValid() ? Entity.GetParent().GetName() : Entity.GetFolder());
        Item.Tip = FString(LEntityIconsLibrary::GetName(LEntityIconsLibrary::GetType(Entity)));
        Item.Icon = LEntityIconsLibrary::GetIcon(Entity);
        Item.IconColor = LEntityIconsLibrary::GetColor(Entity);
        Search.Add(MoveTemp(Item));
    }
}

TOptional<TResult<FString>> MEditorBarSource::Run(const FCommandBarItem& Item)
{
    if (Item.Kind == FEditorBarKinds::Asset)
    {
        return RunCommand("asset.open", FCommandArguments().SetArgument("asset", Item.Id));
    }
    if (Item.Kind == FEditorBarKinds::Setting)
    {
        return RunCommand("settings.open", FCommandArguments().SetArgument("search", Item.Id));
    }
    if (Item.Kind == FEditorBarKinds::Section)
    {
        return RunCommand("settings.open", FCommandArguments().SetArgument("section", Item.Id));
    }
    if (Item.Kind == FEditorBarKinds::Panel)
    {
        return RunCommand("panel.show", FCommandArguments().SetArgument("panel", Item.Id));
    }
    if (Item.Kind == FEditorBarKinds::Entity)
    {
        return ShowEntity(Item.Id);
    }
    return {};
}

TResult<FString> MEditorBarSource::RunCommand(FStringView Id, const FCommandArguments& Arguments)
{
    const TResult<FCommandResult> Result = Editor.GetCommands().Run(Id, Arguments, EChangeSource::Editor);
    ENGINE_RETURN_IF_ERROR(Result);
    return Result->Message;
}

TResult<FString> MEditorBarSource::ShowEntity(FStringView Reference)
{
    const TResult<FEntity> Entity = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), Reference);
    ENGINE_RETURN_IF_ERROR(Entity);
    Editor.Select(*Entity);
    return Entity->HasComponent<CTransformComponent>() ? RunCommand("view.focus", {}) : TResult<FString>(FString());
}

bool MEditorBarSource::Browse(const FCommandBarItem& Item)
{
    FString Asset = Item.Kind == FEditorBarKinds::Asset ? Item.Id : FString();
    if (Item.Kind == FEditorBarKinds::Entity)
    {
        const TResult<FEntity> Entity = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), Item.Id);
        const TResult<FAssetId> Found = Entity.IsOk() ? LAssetPlacementLibrary::FindAssetOf(Editor.GetApplication(), *Entity) : TResult<FAssetId>(FAssetId());
        Asset = Found.IsOk() && Found->IsValid() ? Found->ToString() : FString();
    }
    return !Asset.IsEmpty() && RunCommand("content.browse", FCommandArguments().SetArgument("asset", Asset)).IsOk();
}

FString MEditorBarSource::GetScope(FStringView Sign) const
{
    if (Sign == "@")
    {
        const FAssetEntry* const Entry = Editor.FindDocumentAsset(Editor.GetActiveFile());
        return Entry != nullptr ? FString::Format("Entities in {}", MAssetRegistry::GetDisplayName(*Entry)) : FString("Entities");
    }
    return FString(Sign == "/" ? FStringView("Assets") : FStringView());
}

void MEditorBarSource::NoteOpened(FAssetId Id)
{
    ReadRecent();
    Recent.Remove(Id);
    Recent.Insert(Id, 0);
    if (Recent.Num() > MaxRecent)
    {
        Recent.SetNum(MaxRecent);
    }
    if (Editor.GetApplication().GetSubsystem<MSettingRegistry>().GetFile(ESettingLayer::User).IsEmpty())
    {
        return;
    }
    FString Text;
    for (const FAssetId Each : Recent)
    {
        Text.Append(FString::Format("{}\n", Each));
    }
    if (const TResult<void> Saved = LEditorUserFilesLibrary::Save(RecentFolder, Editor.GetProjectName(), Text); Saved.IsError())
    {
        LLogLibrary::Warning(LogEditorBar, "The recent assets are not kept: {}", Saved.GetError().Message);
    }
}

void MEditorBarSource::ReadRecent()
{
    if (bRecentRead)
    {
        return;
    }
    bRecentRead = true;
    if (Editor.GetApplication().GetSubsystem<MSettingRegistry>().GetFile(ESettingLayer::User).IsEmpty())
    {
        return;
    }
    const TResult<TOptional<FString>> Text = LEditorUserFilesLibrary::Load(RecentFolder, Editor.GetProjectName());
    if (Text.IsError() || !Text->IsSet())
    {
        return;
    }
    for (const FString& Line : Text->GetValue().Split("\n", true))
    {
        if (const TOptional<FAssetId> Id = FAssetId::Parse(Line.View().TrimStartAndEnd()); Id.IsSet() && Recent.Num() < MaxRecent)
        {
            Recent.Add(Id.GetValue());
        }
    }
}
