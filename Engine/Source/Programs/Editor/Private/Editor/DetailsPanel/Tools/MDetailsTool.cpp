#include "Editor/DetailsPanel/Tools/MDetailsTool.h"

#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Editor/Common/Libraries/LEntityEditsLibrary.h"
#include "Editor/DetailsPanel/Libraries/LDetailsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"
#include "UI/Libraries/LUILibrary.h"

MDetailsTool::MDetailsTool(MEditor& InEditor)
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

void MDetailsTool::OpenAddMenu()
{
    Data.bOpenAddMenu = true;
}

void MDetailsTool::DrawMenu(const TArray<FMenuItem>& Items)
{
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return LDetailsLibrary::RunMenuItem(Data, Editor, Item);
    };
    WMenuListWidget::DrawAndRun(Items, Run);
}

void MDetailsTool::Draw()
{
    LDetailsLibrary::BeginFrame(Data, Editor);
    // A request to open Add that this page cannot honor is dropped
    const EDetailsPage Page = LDetailsLibrary::GetPage(Editor);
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
        LUILibrary::TextWrapped(LDetailsLibrary::GetViewedAssetText(Editor), EUITone::Faint);
        break;
    case EDetailsPage::Many:
        DrawMany();
        break;
    case EDetailsPage::One:
        DrawHeader();
        DrawToolBar();
        DrawComponents(LDetailsLibrary::GetComponents(Data, Editor));
        break;
    }

    // An edit ends when the field that made it is let go
    LDetailsLibrary::EndFrame(Data, Editor, LUILibrary::IsFieldChanging());
}

void MDetailsTool::DrawMany()
{
    // How many, with their names in the tooltip, then the components that every one of them has
    const FDetailsManyView Many = LDetailsLibrary::GetMany(Editor);
    LUILibrary::Text(Many.Title);
    LUILibrary::Tooltip(Many.Names);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetFieldHeight());
    DrawMoreButton();
    DrawComponents(LDetailsLibrary::GetSharedComponents(Data, Editor));
}

void MDetailsTool::DrawHeader()
{
    // The type's icon, the name, the Active switch and the More menu
    const FDetailsHeaderView Header = LDetailsLibrary::GetHeader(Editor);
    LUILibrary::Icon(Header.Icon, Header.IconColor);
    LUILibrary::SameLine();
    const float SwitchWidth = LUILibrary::MeasureText("Active") + LUILibrary::GetFieldHeight() * 2.0f;
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X - SwitchWidth - LUILibrary::GetFieldHeight() - LUILibrary::GetItemSpacing().X * 2.0f);
    FString Name = Header.Name;
    FUIValueField Options;
    Options.Hint = "Name";
    Options.Check = LWorldCommandsLibrary::CheckName;
    if (LUILibrary::ValueField("Name", Name, Options) == EUIFieldEvent::Submitted && Name != Header.Name)
    {
        LDetailsLibrary::Rename(Editor, Name);
    }
    LUILibrary::SameLine();
    bool bActive = Header.bActive;
    if (LUILibrary::Switch("Active", bActive))
    {
        LEntityEditsLibrary::SetActive(Editor, Editor.GetSelection(), bActive);
    }
    LUILibrary::Tooltip(Header.ActiveTooltip);
    LUILibrary::SameLine();
    DrawMoreButton();
    if (Header.bPrefab)
    {
        DrawPrefabBar(Header);
    }
}

void MDetailsTool::DrawMoreButton()
{
    if (LUILibrary::IconButton(EUIIcon::Ellipsis, "More\nCopy Id, Collapse All, Expand All and Delete."))
    {
        LUILibrary::OpenPopupMenu("Details.More");
    }
    if (LUILibrary::BeginPopupMenu("Details.More"))
    {
        DrawMenu(LDetailsLibrary::BuildMoreMenu(Editor));
        LUILibrary::EndPopupMenu();
    }
}

void MDetailsTool::SameLineIfFits(FStringView Label)
{
    LUILibrary::SameLine(4.0f);
    if (LUILibrary::GetAvailableSize().X < LUILibrary::GetButtonWidth(Label))
    {
        LUILibrary::Space(0.0f);
    }
}

void MDetailsTool::DrawPrefabBar(const FDetailsHeaderView& Header)
{
    LUILibrary::Tag(Header.PrefabTag, EUITone::Code);
    LUILibrary::SameLine(6.0f);
    LUILibrary::Text(Header.PrefabLabel, Header.bPrefabMissing ? EUITone::Error : EUITone::Normal);
    if (!Header.PartOf.IsEmpty())
    {
        LUILibrary::SameLine(6.0f);
        LUILibrary::TextInFont(Header.PartOf, EUIFont::Small, EUITone::Faint);
    }
    const MUIDisabledScope Disabled(!Header.bCanUsePrefab);
    SameLineIfFits("Show in Content Browser");
    if (LUILibrary::Button("Show in Content Browser", EUIButton::Ghost))
    {
        (void)Editor.RunCommand("content.browse");
    }
    if (LUILibrary::Button("Revert to Prefab", EUIButton::Ghost))
    {
        LDetailsLibrary::RevertToPrefab(Editor);
    }
    LUILibrary::Tooltip(Header.RevertTooltip);
    if (Header.bCanApply)
    {
        SameLineIfFits("Apply to Prefab");
        if (LUILibrary::Button("Apply to Prefab", EUIButton::Secondary))
        {
            WMenuListWidget::Notify(LDetailsLibrary::ApplyToPrefab(Editor));
        }
        LUILibrary::Tooltip("Apply to Prefab\nChanges the prefab and every instance that kept its value.");
    }
    SameLineIfFits("Unpack Prefab");
    if (LUILibrary::Button("Unpack Prefab", EUIButton::Ghost))
    {
        LDetailsLibrary::Unpack(Editor);
    }
    LUILibrary::Tooltip(Header.UnpackTooltip);
}

void MDetailsTool::DrawToolBar()
{
    // The search, and Add with its menu
    const float AddWidth = LUILibrary::GetButtonWidth("Add Component", EUIIcon::Plus);
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X - AddWidth - LUILibrary::GetItemSpacing().X);
    FString Search = LDetailsLibrary::GetSearch(Data);
    if (LUILibrary::SearchBox("Properties", Search, "Search properties"))
    {
        LDetailsLibrary::SetSearch(Data, Search);
    }
    LUILibrary::SameLine();
    if (LUILibrary::Button("Add Component", EUIButton::Secondary, EUIIcon::Plus) || Data.bOpenAddMenu)
    {
        Data.bOpenAddMenu = false;
        LUILibrary::OpenPopupMenu("AddComponent");
    }
    LUILibrary::Tooltip("Add a component");
    if (LUILibrary::BeginPopupMenu("AddComponent"))
    {
        const TArray<FMenuItem> Items = LDetailsLibrary::BuildAddMenu(Editor);
        if (const FMenuChoice Choice = WMenuListWidget::DrawSearched(Items, "Search components"); Choice.IsSet())
        {
            WMenuListWidget::Notify(LDetailsLibrary::RunMenuItem(Data, Editor, Items[Choice.Index]));
        }
        LUILibrary::EndPopupMenu();
    }
}

void MDetailsTool::DrawComponents(const FDetailsComponentsView& View)
{
    for (const FDetailsComponentView& Block : View.Components)
    {
        const MUIIdScope Scope(Block.Key);
        if (!DrawComponentHeader(Block))
        {
            continue;
        }
        if (!Block.bFolded && WPropertyGridWidget::Draw(Block.Key, *Block.Struct, Block.Component, Block.Context, Block.OnBeforeEdit))
        {
            LDetailsLibrary::AfterEdit(Data, Editor);
        }
    }

    // A right-clicked label's menu opens here, outside the grids
    if (LDetailsLibrary::TakePropertyMenuRequest(Data))
    {
        LUILibrary::OpenPopupMenu("Details.Property");
    }
    if (LUILibrary::BeginPopupMenu("Details.Property"))
    {
        DrawMenu(LDetailsLibrary::BuildPropertyMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }
    if (!View.NoMatchText.IsEmpty())
    {
        LUILibrary::Text(View.NoMatchText, EUITone::Faint);
    }
}

bool MDetailsTool::DrawComponentHeader(const FDetailsComponentView& Block)
{
    if (LUILibrary::IconButton(Block.bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, Block.bFolded ? "Expand" : "Collapse"))
    {
        LDetailsLibrary::ToggleFolded(Data, Block.Key);
    }
    LUILibrary::SameLine(2.0f);
    if (Block.bBehavior)
    {
        // A behavior's switch sits before its name
        bool bEnabled = Block.bEnabled;
        if (LUILibrary::Checkbox("##Enabled", bEnabled))
        {
            LDetailsLibrary::SetBehaviorEnabled(Data, Editor, Block, bEnabled);
        }
        LUILibrary::Tooltip(Block.EnabledTooltip);
        LUILibrary::SameLine(2.0f);
    }
    LUILibrary::Heading(Block.DisplayName);
    if (!Block.bHasMenu)
    {
        return true;
    }
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetFieldHeight());
    if (LUILibrary::IconButton(EUIIcon::Ellipsis, "More\nReset, copy, paste values and remove."))
    {
        LUILibrary::OpenPopupMenu("Details.Component");
    }
    bool bKept = true;
    if (LUILibrary::BeginPopupMenu("Details.Component"))
    {
        const auto Run = [this, &bKept](const FMenuItem& Item, const FMenuChoice&)
        {
            bKept = static_cast<EDetailsAction>(Item.Action) != EDetailsAction::RemoveComponent;
            return LDetailsLibrary::RunMenuItem(Data, Editor, Item);
        };
        const TArray<FMenuItem> Items = LDetailsLibrary::BuildComponentMenu(Editor, Block);
        WMenuListWidget::DrawAndRun(Items, Run);
        LUILibrary::EndPopupMenu();
    }
    return bKept;
}

void MDetailsTool::DrawFolder()
{
    // The folder's name, which renames it for every entity in it
    const FString Folder = Editor.GetSelectedFolder();
    LUILibrary::Icon(EUIIcon::FolderOpen, LUILibrary::GetStyle().Colors.Folder);
    LUILibrary::SameLine();
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
    const MUIDisabledScope Disabled(Editor.IsPlaying());
    FString Name = Folder;
    FUIValueField Options;
    Options.Hint = "Folder name";
    Options.Check = LDetailsLibrary::CheckFolderName;
    if (LUILibrary::ValueField("Folder", Name, Options) == EUIFieldEvent::Submitted && Name != Folder)
    {
        LDetailsLibrary::RenameFolder(Editor, Name);
    }
}

void MDetailsTool::DrawWorldSettings()
{
    // The open scene, with where it is kept in its name's tooltip, then its settings entity's values
    const FWorldSettingsView View = LDetailsLibrary::GetWorldSettings(Editor);
    LUILibrary::Icon(EUIIcon::Map, View.IconColor);
    LUILibrary::SameLine();
    LUILibrary::Text(View.Heading, View.HeadingTone);
    LUILibrary::Tooltip(View.Where);
    if (!View.Settings.IsValid())
    {
        return;
    }
    LUILibrary::Space(4.0f);
    DrawComponents(LDetailsLibrary::GetSettingsComponents(Data, Editor, View.Settings));
}
