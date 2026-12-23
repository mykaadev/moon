#include "DetailsPanel/UI/SDetailsPanel.h"

#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FEntityEdits.h"
#include "DetailsPanel/Library/FDetails.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "Menus/UI/SMenuList.h"
#include "Panels/FEditorPanels.h"
#include "Properties/UI/SPropertyGrid.h"
#include "UI/Widgets/SUI.h"

SDetailsPanel::SDetailsPanel(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc Panel = FUIPanelDesc(FEditorPanels::Details, "Details");
    Panel.bSceneOnly = true;
    Panel.OldIds = {"Level.Details", "Scene.WorldSettings", "Level.WorldSettings"};
    Panel.Group = FUIPanelGroups::Scene;
    Panel.bMainSection = true;
    Panel.MenuOrder = 30;
    Panel.Icon = EUIIcon::Settings;
    Panel.DefaultDock = EUIDock::RightBottom;
    Panel.bOpenByDefault = true;
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void SDetailsPanel::OpenAddMenu()
{
    Data.bOpenAddMenu = true;
}

void SDetailsPanel::DrawMenu(const TArray<FMenuItem>& Items)
{
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return FDetails::RunMenuItem(Data, Editor, Item);
    };
    SMenuList::DrawAndRun(Items, Run);
}

void SDetailsPanel::Draw()
{
    FDetails::BeginFrame(Data, Editor);
    // A request to open Add that this page cannot honor is dropped
    const EDetailsPage Page = FDetails::GetPage(Editor);
    Data.bOpenAddMenu = Data.bOpenAddMenu && Page == EDetailsPage::One;
    switch (Page)
    {
    case EDetailsPage::Nothing:
        DrawWorldSettings();
        break;
    case EDetailsPage::Folder:
        DrawFolder();
        break;
    case EDetailsPage::Asset:
        SUI::TextWrapped(FDetails::GetViewedAssetText(Editor), EUITone::Faint);
        break;
    case EDetailsPage::Many:
        DrawMany();
        break;
    case EDetailsPage::One:
        DrawHeader();
        DrawToolBar();
        DrawComponents(FDetails::GetComponents(Data, Editor));
        break;
    }

    // An edit ends when the field that made it is let go
    FDetails::EndFrame(Data, Editor, SUI::IsFieldChanging());
}

void SDetailsPanel::DrawMany()
{
    // How many, with their names in the tooltip, then the components that every one of them has
    const FDetailsManyView Many = FDetails::GetMany(Editor);
    SUI::Text(Many.Title);
    SUI::Tooltip(Many.Names);
    SUI::SameLine();
    SUI::AlignRight(SUI::GetFieldHeight());
    DrawMoreButton();
    DrawComponents(FDetails::GetSharedComponents(Data, Editor));
}

void SDetailsPanel::DrawHeader()
{
    // The type's icon, the name, the Active switch and the More menu
    const FDetailsHeaderView Header = FDetails::GetHeader(Editor);
    SUI::Icon(Header.Icon, Header.IconColor);
    SUI::SameLine();
    const float SwitchWidth = SUI::MeasureText("Active") + SUI::GetFieldHeight() * 2.0f;
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SwitchWidth - SUI::GetFieldHeight() - SUI::GetItemSpacing().X * 2.0f);
    FString Name = Header.Name;
    FUIValueField Options;
    Options.Hint = "Name";
    Options.Check = FWorldCommands::CheckName;
    if (SUI::ValueField("Name", Name, Options) == EUIFieldEvent::Submitted && Name != Header.Name)
    {
        FDetails::Rename(Editor, Name);
    }
    SUI::SameLine();
    bool bActive = Header.bActive;
    if (SUI::Switch("Active", bActive))
    {
        FEntityEdits::SetActive(Editor, Editor.GetSelection(), bActive);
    }
    SUI::Tooltip(Header.ActiveTooltip);
    SUI::SameLine();
    DrawMoreButton();
    if (Header.bPrefab)
    {
        DrawPrefabBar(Header);
    }
}

void SDetailsPanel::DrawMoreButton()
{
    if (SUI::IconButton(EUIIcon::Ellipsis, "More\nCopy Id, Collapse All, Expand All and Delete."))
    {
        SUI::OpenPopupMenu("Details.More");
    }
    if (SUI::BeginPopupMenu("Details.More"))
    {
        DrawMenu(FDetails::BuildMoreMenu(Editor));
        SUI::EndPopupMenu();
    }
}

void SDetailsPanel::SameLineIfFits(FStringView Label)
{
    SUI::SameLine(4.0f);
    if (SUI::GetAvailableSize().X < SUI::GetButtonWidth(Label))
    {
        SUI::Space(0.0f);
    }
}

void SDetailsPanel::DrawPrefabBar(const FDetailsHeaderView& Header)
{
    SUI::Tag(Header.PrefabTag, EUITone::Code);
    SUI::SameLine(6.0f);
    SUI::Text(Header.PrefabLabel, Header.bPrefabMissing ? EUITone::Error : EUITone::Normal);
    if (!Header.PartOf.IsEmpty())
    {
        SUI::SameLine(6.0f);
        SUI::TextInFont(Header.PartOf, EUIFont::Small, EUITone::Faint);
    }
    const SUIDisabledScope Disabled(!Header.bCanUsePrefab);
    SameLineIfFits("Show in Content Browser");
    if (SUI::Button("Show in Content Browser", EUIButton::Ghost))
    {
        (void)Editor.RunCommand("content.browse");
    }
    if (SUI::Button("Revert to Prefab", EUIButton::Ghost))
    {
        FDetails::RevertToPrefab(Editor);
    }
    SUI::Tooltip(Header.RevertTooltip);
    if (Header.bCanApply)
    {
        SameLineIfFits("Apply to Prefab");
        if (SUI::Button("Apply to Prefab", EUIButton::Secondary))
        {
            SMenuList::Notify(FDetails::ApplyToPrefab(Editor));
        }
        SUI::Tooltip("Apply to Prefab\nChanges the prefab and every instance that kept its value.");
    }
    SameLineIfFits("Unpack Prefab");
    if (SUI::Button("Unpack Prefab", EUIButton::Ghost))
    {
        FDetails::Unpack(Editor);
    }
    SUI::Tooltip(Header.UnpackTooltip);
}

void SDetailsPanel::DrawToolBar()
{
    // The search, and Add with its menu
    const float AddWidth = SUI::GetButtonWidth("Add Component", EUIIcon::Plus);
    SUI::SetNextWidth(SUI::GetAvailableSize().X - AddWidth - SUI::GetItemSpacing().X);
    FString Search = FDetails::GetSearch(Data);
    if (SUI::SearchBox("Properties", Search, "Search properties"))
    {
        FDetails::SetSearch(Data, Search);
    }
    SUI::SameLine();
    if (SUI::Button("Add Component", EUIButton::Secondary, EUIIcon::Plus) || Data.bOpenAddMenu)
    {
        Data.bOpenAddMenu = false;
        SUI::OpenPopupMenu("AddComponent");
    }
    SUI::Tooltip("Add a component");
    if (SUI::BeginPopupMenu("AddComponent"))
    {
        const TArray<FMenuItem> Items = FDetails::BuildAddMenu(Editor);
        if (const FMenuChoice Choice = SMenuList::DrawSearched(Items, "Search components"); Choice.IsSet())
        {
            SMenuList::Notify(FDetails::RunMenuItem(Data, Editor, Items[Choice.Index]));
        }
        SUI::EndPopupMenu();
    }
}

void SDetailsPanel::DrawComponents(const FDetailsComponentsView& View)
{
    for (const FDetailsComponentView& Block : View.Components)
    {
        const SUIIdScope Scope(Block.Key);
        if (!DrawComponentHeader(Block))
        {
            continue;
        }
        if (!Block.bFolded && SPropertyGrid::Draw(Block.Key, *Block.Struct, Block.Component, Block.Context, Block.OnBeforeEdit))
        {
            FDetails::AfterEdit(Data, Editor);
        }
    }

    // A right-clicked label's menu opens here, outside the grids
    if (FDetails::TakePropertyMenuRequest(Data))
    {
        SUI::OpenPopupMenu("Details.Property");
    }
    if (SUI::BeginPopupMenu("Details.Property"))
    {
        DrawMenu(FDetails::BuildPropertyMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
    if (!View.NoMatchText.IsEmpty())
    {
        SUI::Text(View.NoMatchText, EUITone::Faint);
    }
}

bool SDetailsPanel::DrawComponentHeader(const FDetailsComponentView& Block)
{
    if (SUI::IconButton(Block.bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, Block.bFolded ? "Expand" : "Collapse"))
    {
        FDetails::ToggleFolded(Data, Block.Key);
    }
    SUI::SameLine(2.0f);
    if (Block.bBehavior)
    {
        // A behavior's switch sits before its name
        bool bEnabled = Block.bEnabled;
        if (SUI::Checkbox("##Enabled", bEnabled))
        {
            FDetails::SetBehaviorEnabled(Data, Editor, Block, bEnabled);
        }
        SUI::Tooltip(Block.EnabledTooltip);
        SUI::SameLine(2.0f);
    }
    SUI::Heading(Block.DisplayName);
    if (!Block.bHasMenu)
    {
        return true;
    }
    SUI::SameLine();
    SUI::AlignRight(SUI::GetFieldHeight());
    if (SUI::IconButton(EUIIcon::Ellipsis, "More\nReset, copy, paste values and remove."))
    {
        SUI::OpenPopupMenu("Details.Component");
    }
    bool bKept = true;
    if (SUI::BeginPopupMenu("Details.Component"))
    {
        const auto Run = [this, &bKept](const FMenuItem& Item, const FMenuChoice&)
        {
            bKept = static_cast<EDetailsAction>(Item.Action) != EDetailsAction::RemoveComponent;
            return FDetails::RunMenuItem(Data, Editor, Item);
        };
        const TArray<FMenuItem> Items = FDetails::BuildComponentMenu(Editor, Block);
        SMenuList::DrawAndRun(Items, Run);
        SUI::EndPopupMenu();
    }
    return bKept;
}

void SDetailsPanel::DrawFolder()
{
    // The folder's name, which renames it for every entity in it
    const FString Folder = Editor.GetSelectedFolder();
    SUI::Icon(EUIIcon::FolderOpen, SUI::GetStyle().Colors.Folder);
    SUI::SameLine();
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    const SUIDisabledScope Disabled(Editor.IsPlaying());
    FString Name = Folder;
    FUIValueField Options;
    Options.Hint = "Folder name";
    Options.Check = FDetails::CheckFolderName;
    if (SUI::ValueField("Folder", Name, Options) == EUIFieldEvent::Submitted && Name != Folder)
    {
        FDetails::RenameFolder(Editor, Name);
    }
}

void SDetailsPanel::DrawWorldSettings()
{
    // The open scene, with where it is kept in its name's tooltip, then its settings entity's values
    const FWorldSettingsView View = FDetails::GetWorldSettings(Editor);
    SUI::Icon(EUIIcon::Map, View.IconColor);
    SUI::SameLine();
    SUI::Text(View.Heading, View.HeadingTone);
    SUI::Tooltip(View.Where);
    if (!View.Settings.IsValid())
    {
        return;
    }
    SUI::Space(4.0f);
    DrawComponents(FDetails::GetSettingsComponents(Data, Editor, View.Settings));
}
