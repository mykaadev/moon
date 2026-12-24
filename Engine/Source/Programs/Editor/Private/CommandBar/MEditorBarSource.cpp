#include "CommandBar/MEditorBarSource.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "CommandBar/Library/FCommandBarSearch.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FEditorUserFiles.h"
#include "Common/Library/FEntityIcons.h"
#include "Components/Data/Components.h"
#include "Documents/MEditorDocument.h"
#include "MEditor.h"
#include "ProjectSettingsPanel/Library/FProjectSettingsSteps.h"
#include "SceneEditing/MSceneDocument.h"
#include "Settings/MSettings.h"
#include "UI/Library/FUIStyles.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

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
    Item.IconColor = Type != nullptr ? FUIStyles::GetHueColor(SUI::GetStyle(), Type->Hue) : SUI::GetStyle().Colors.EntityOther;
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
    const FColor Color = SUI::GetStyle().Colors.TextMuted;
    for (const FSettingsSectionView& Section : FProjectSettings::GetSections(FProjectSettingsData(), Editor))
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
    for (const FSettingInfo& Info : Editor.GetApplication().GetSubsystem<MSettings>().GetSettings())
    {
        // The keys of commands have rows of their own in Keyboard Shortcuts
        const FString Section = FProjectSettingsSteps::GetSectionOf(Info);
        if (Section == MEditor::ShortcutsSection)
        {
            continue;
        }
        FCommandBarItem Item;
        Item.Kind = FEditorBarKinds::Setting;
        Item.Id = Info.Name;
        Item.Name = FProjectSettingsSteps::GetDisplayName(Info.Name);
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
    const FColor Color = SUI::GetStyle().Colors.TextMuted;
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
    TArray<MEntity> Found;
    Editor.GetShownWorld().Each<FNameComponent>([&Search, &Found](MEntity Entity, const FNameComponent& Name)
    {
        // Only a match is worth its text
        int32 Rank = 0;
        TArray<int32> Lit;
        if (!Entity.HasComponent<FSceneSettingsComponent>() && !Entity.HasComponent<FGeneratedComponent>() && Search.Matches(Name.Name, Rank, Lit))
        {
            Found.Add(Entity);
        }
    });
    const TArray<FString> References = FWorldCommands::GetReferences(Found);
    for (int32 Index = 0; Index < Found.Num(); ++Index)
    {
        const MEntity Entity = Found[Index];
        FCommandBarItem Item;
        Item.Kind = FEditorBarKinds::Entity;
        Item.Id = References[Index];
        Item.Name = FString(Entity.GetName());
        Item.Context = FString(Entity.GetParent().IsValid() ? Entity.GetParent().GetName() : Entity.GetFolder());
        Item.Tip = FString(FEntityIcons::GetName(FEntityIcons::GetType(Entity)));
        Item.Icon = FEntityIcons::GetIcon(Entity);
        Item.IconColor = FEntityIcons::GetColor(Entity);
        Search.Add(MoveTemp(Item));
    }
}

TOptional<TResult<FString>> MEditorBarSource::Run(const FCommandBarItem& Item)
{
    if (Item.Kind == FEditorBarKinds::Asset)
    {
        return RunCommand("asset.open", MCommandArguments().SetArgument("asset", Item.Id));
    }
    if (Item.Kind == FEditorBarKinds::Setting)
    {
        return RunCommand("settings.open", MCommandArguments().SetArgument("search", Item.Id));
    }
    if (Item.Kind == FEditorBarKinds::Section)
    {
        return RunCommand("settings.open", MCommandArguments().SetArgument("section", Item.Id));
    }
    if (Item.Kind == FEditorBarKinds::Panel)
    {
        return RunCommand("panel.show", MCommandArguments().SetArgument("panel", Item.Id));
    }
    if (Item.Kind == FEditorBarKinds::Entity)
    {
        return ShowEntity(Item.Id);
    }
    return {};
}

TResult<FString> MEditorBarSource::RunCommand(FStringView Id, const MCommandArguments& Arguments)
{
    const TResult<FCommandResult> Result = Editor.GetCommands().Run(Id, Arguments, EChangeSource::Editor);
    ENGINE_RETURN_IF_ERROR(Result);
    return Result->Message;
}

TResult<FString> MEditorBarSource::ShowEntity(FStringView Reference)
{
    const TResult<MEntity> Entity = FWorldCommands::FindEntity(Editor.GetShownWorld(), Reference);
    ENGINE_RETURN_IF_ERROR(Entity);
    Editor.Select(*Entity);
    return Entity->HasComponent<FTransformComponent>() ? RunCommand("view.focus", {}) : TResult<FString>(FString());
}

bool MEditorBarSource::Browse(const FCommandBarItem& Item)
{
    FString Asset = Item.Kind == FEditorBarKinds::Asset ? Item.Id : FString();
    if (Item.Kind == FEditorBarKinds::Entity)
    {
        const TResult<MEntity> Entity = FWorldCommands::FindEntity(Editor.GetShownWorld(), Item.Id);
        const TResult<FAssetId> Found = Entity.IsOk() ? FAssetPlacement::FindAssetOf(Editor.GetApplication(), *Entity) : TResult<FAssetId>(FAssetId());
        Asset = Found.IsOk() && Found->IsValid() ? Found->ToString() : FString();
    }
    return !Asset.IsEmpty() && RunCommand("content.browse", MCommandArguments().SetArgument("asset", Asset)).IsOk();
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
    if (Editor.GetApplication().GetSubsystem<MSettings>().GetFile(ESettingLayer::User).IsEmpty())
    {
        return;
    }
    FString Text;
    for (const FAssetId Each : Recent)
    {
        Text.Append(FString::Format("{}\n", Each));
    }
    if (const TResult<void> Saved = FEditorUserFiles::Save(RecentFolder, Editor.GetProjectName(), Text); Saved.IsError())
    {
        FLog::Warning(LogEditorBar, "The recent assets are not kept: {}", Saved.GetError().Message);
    }
}

void MEditorBarSource::ReadRecent()
{
    if (bRecentRead)
    {
        return;
    }
    bRecentRead = true;
    if (Editor.GetApplication().GetSubsystem<MSettings>().GetFile(ESettingLayer::User).IsEmpty())
    {
        return;
    }
    const TResult<TOptional<FString>> Text = FEditorUserFiles::Load(RecentFolder, Editor.GetProjectName());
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
