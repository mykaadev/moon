#include "DetailsPanel/UI/SDetailsPanel.h"

#include "Application/MApplication.h"
#include "Common/UI/SMenuList.h"
#include "Common/UI/SPropertyGrid.h"
#include "DetailsPanel/Library/FDetails.h"
#include "MEditor.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

SDetailsPanel::SDetailsPanel(MEditor& InEditor)
    : SEditorPanel(InEditor)
{
}

void SDetailsPanel::OpenAddMenu()
{
    Data.bOpenAddMenu = true;
}

TArray<FUIPanelDesc> SDetailsPanel::MakeTabs()
{
    TArray<FUIPanelDesc> Tabs;
    Tabs.Add({
        .Id = FString(FDetails::DetailsPanelId),
        .OldIds = {"Level.Details"},
        .Title = "Details",
        .Group = "Scene",
        .Icon = EUIIcon::Settings,
        .DefaultDock = EUIDock::RightBottom,
        .bOpenByDefault = true,
        .Draw = [this]()
    {
        Draw();
    },
    });
    Tabs.Add({
        .Id = FString(FDetails::WorldSettingsPanelId),
        .OldIds = {"Level.WorldSettings"},
        .Title = "World Settings",
        .Group = "Scene",
        .Icon = EUIIcon::Scene,
        .DefaultDock = EUIDock::RightBottom,
        .bOpenByDefault = false,
        .Draw = [this]()
    {
        DrawWorldSettings();
    },
    });
    return Tabs;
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
    if (const FStringView Banner = FDetails::GetPlayingBanner(Editor); !Banner.IsEmpty())
    {
        SUI::Message(EUITone::Warning, Banner);
    }
    // A request to open Add that this page cannot honor is dropped, so it never opens later on another entity
    const EDetailsPage Page = FDetails::GetPage(Editor);
    Data.bOpenAddMenu = Data.bOpenAddMenu && Page == EDetailsPage::One;
    switch (Page)
    {
    case EDetailsPage::Nothing:
        SUI::TextWrapped("Select an entity in the Outliner or the viewport.", EUITone::Faint);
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

    // An edit ends when no field is held any more
    FDetails::EndFrame(Data, Editor, SUI::IsAnyItemActive());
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
    // The kind's icon, the name, the Active switch and the More menu
    const FDetailsHeaderView Header = FDetails::GetHeader(Editor);
    SUI::Icon(Header.Icon, Header.IconColor);
    SUI::SameLine();
    const float SwitchWidth = SUI::MeasureText("Active") + SUI::GetFieldHeight() * 2.0f;
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SwitchWidth - SUI::GetFieldHeight() - SUI::GetItemSpacing().X * 2.0f);
    FString Name = Header.Name;
    if (SUI::TextField("Name", Name, "Name"))
    {
        FDetails::Rename(Data, Editor, Name);
    }
    SUI::SameLine();
    bool bActive = Header.bActive;
    if (SUI::Switch("Active", bActive))
    {
        FDetails::SetActive(Editor, bActive);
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
    if (SUI::IconButton(EUIIcon::More, "More\nCopy Id, Collapse All, Expand All and Delete."))
    {
        SUI::OpenPopupMenu("Details.More");
    }
    if (SUI::BeginPopupMenu("Details.More"))
    {
        DrawMenu(FDetails::BuildMoreMenu(Editor));
        SUI::EndPopupMenu();
    }
}

void SDetailsPanel::DrawPrefabBar(const FDetailsHeaderView& Header)
{
    SUI::Tag(Header.PrefabTag, EUITone::Prefab);
    SUI::SameLine(6.0f);
    SUI::Text(Header.PrefabLabel, Header.bPrefabMissing ? EUITone::Error : EUITone::Normal);
    if (!Header.PartOf.IsEmpty())
    {
        SUI::SameLine(6.0f);
        SUI::TextInFont(Header.PartOf, EUIFont::Small, EUITone::Faint);
    }
    const SUIDisabledScope Disabled(!Header.bCanUsePrefab);
    if (SUI::Button("Browse to Asset", EUIButton::Ghost))
    {
        (void)Editor.RunCommand("content.browse");
    }
    SUI::SameLine(4.0f);
    if (SUI::Button("Revert", EUIButton::Ghost))
    {
        FDetails::RevertToPrefab(Editor);
    }
    SUI::Tooltip(Header.RevertTooltip);
    if (Header.bCanApply)
    {
        SUI::SameLine(4.0f);
        if (SUI::Button("Apply", EUIButton::Secondary))
        {
            SMenuList::Notify(FDetails::ApplyToPrefab(Editor));
        }
        SUI::Tooltip("Write this instance's values into the prefab; every other instance follows them where it did not change a value");
    }
    SUI::SameLine(4.0f);
    if (SUI::Button("Unpack", EUIButton::Ghost))
    {
        FDetails::Unpack(Editor);
    }
    SUI::Tooltip(Header.UnpackTooltip);
}

void SDetailsPanel::DrawToolBar()
{
    // The search, and Add with its menu
    const float AddWidth = SUI::GetButtonWidth("Add", EUIIcon::Plus);
    SUI::SetNextWidth(SUI::GetAvailableSize().X - AddWidth - SUI::GetItemSpacing().X);
    FString Search = FDetails::GetSearch(Data);
    if (SUI::SearchBox("Properties", Search, "Search properties"))
    {
        FDetails::SetSearch(Data, Search);
    }
    SUI::SameLine();
    if (SUI::Button("Add", EUIButton::Secondary, EUIIcon::Plus) || Data.bOpenAddMenu)
    {
        Data.bOpenAddMenu = false;
        SUI::OpenPopupMenu("AddComponent");
    }
    SUI::Tooltip("Add a component");
    if (SUI::BeginPopupMenu("AddComponent"))
    {
        DrawMenu(FDetails::BuildAddMenu(Editor));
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
    SUI::Separator();
    if (SUI::IconButton(Block.bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, Block.bFolded ? "Show its properties" : "Fold it"))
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
    const TArray<FMenuItem> Items = FDetails::BuildComponentMenu(Block);
    if (Items.IsEmpty())
    {
        return true;
    }
    SUI::SameLine();
    SUI::AlignRight(SUI::GetFieldHeight());
    if (SUI::IconButton(EUIIcon::More, FString::Format("More\nRemove {}.", Block.DisplayName)))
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
        SMenuList::DrawAndRun(Items, Run);
        SUI::EndPopupMenu();
    }
    return bKept;
}

void SDetailsPanel::DrawFolder()
{
    // The folder's name, which renames it for every entity in it
    const FDetailsFolderView Folder = FDetails::GetFolder(Data, Editor);
    SUI::Icon(EUIIcon::FolderOpen, SUI::GetStyle().Colors.Folder);
    SUI::SameLine();
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    FString Name = Folder.Name;
    if (SUI::TextField("Folder", Name, "Folder name"))
    {
        FDetails::SetFolderName(Data, Name);
    }
    SUI::Space(4.0f);
    const SUIDisabledScope Disabled(!Folder.bCanRename);
    if (SUI::Button("Rename Folder", EUIButton::Secondary))
    {
        FDetails::RenameFolder(Data, Editor);
    }
}

void SDetailsPanel::DrawWorldSettings()
{
    // The open scene, then its settings entity's values
    const FWorldSettingsView View = FDetails::GetWorldSettings(Data, Editor);
    SUI::Heading(View.Heading);
    SUI::TextInFont(View.Where, EUIFont::Small, EUITone::Faint);
    if (View.bPlaying)
    {
        SUI::Message(EUITone::Warning, "Playing: these are the play world's settings, and changes are gone when Play stops.");
    }
    if (!View.Settings.IsValid())
    {
        SUI::TextWrapped("The world has no settings.", EUITone::Faint);
        return;
    }
    SUI::Space(4.0f);
    DrawComponents(FDetails::GetSettingsComponents(Data, Editor, View.Settings));
    SUI::Space(4.0f);
    SUI::TextInFont("Saved with the scene, in its World Settings object.", EUIFont::Small, EUITone::Faint);
    FDetails::EndSettingsFrame(Data, Editor, View.Settings, SUI::IsAnyItemActive());
}
