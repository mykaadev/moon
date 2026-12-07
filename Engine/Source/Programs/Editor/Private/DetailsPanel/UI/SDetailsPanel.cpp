#include "DetailsPanel/UI/SDetailsPanel.h"

#include "Application/MApplication.h"
#include "Common/UI/SMenuList.h"
#include "Common/UI/SPropertyGrid.h"
#include "DetailsPanel/Library/FDetails.h"
#include "MEditor.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

SDetailsPanel::SDetailsPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SDetailsPanel::Start()
{
    MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    Panels.Register({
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
    Panels.Register({
        .Id = FString(FDetails::WorldSettingsPanelId),
        .OldIds = {"Level.WorldSettings"},
        .Title = "World Settings",
        .Group = "Scene",
        .Icon = EUIIcon::Scene,
        .DefaultDock = EUIDock::RightBottom,
        .bOpenByDefault = true,
        .Draw = [this]()
    {
        DrawWorldSettings();
    },
    });
}

void SDetailsPanel::Stop()
{
    MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    Panels.Unregister(FDetails::DetailsPanelId);
    Panels.Unregister(FDetails::WorldSettingsPanelId);
}

void SDetailsPanel::Notify(const FMenus::FRunResult& Result)
{
    if (!Result.Message.IsEmpty())
    {
        SUI::Notify(Result.Kind, Result.Message);
    }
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
    switch (FDetails::GetPage(Editor))
    {
    case EDetailsPage::Nothing:
        SUI::TextWrapped("Select an entity in the Outliner or the viewport.", EUITone::Faint);
        break;
    case EDetailsPage::Folder:
        DrawFolder();
        break;
    case EDetailsPage::Many:
        DrawMany();
        break;
    case EDetailsPage::One:
        DrawHeader();
        DrawToolBar();
        DrawComponents(FDetails::GetComponents(Data, Editor));
        SUI::Space(6.0f);
        if (SUI::Button("Delete Entity", EUIButton::Danger, EUIIcon::Delete))
        {
            FDetails::DeleteSelection(Editor);
        }
        SUI::Tooltip("Destroys the entity and its children");
        break;
    }

    // An edit ends when no field is held any more
    FDetails::EndFrame(Data, Editor, SUI::IsAnyItemActive());
}

void SDetailsPanel::DrawMany()
{
    // How many, and which, then the components that every one of them has
    const FDetailsManyView Many = FDetails::GetMany(Editor);
    SUI::Icon(EUIIcon::Entity, EUITone::Accent);
    SUI::SameLine();
    SUI::Heading(Many.Title);
    SUI::TextInFont(Many.Names, EUIFont::Small, EUITone::Faint);
    SUI::TextInFont("A change here goes to every one of them, as one step to undo.", EUIFont::Small, EUITone::Faint);
    DrawComponents(FDetails::GetSharedComponents(Data, Editor));
    SUI::Space(6.0f);
    if (SUI::Button(Many.DeleteLabel, EUIButton::Danger, EUIIcon::Delete))
    {
        FDetails::DeleteSelection(Editor);
    }
    SUI::Tooltip("Destroys every selected entity and their children");
}

void SDetailsPanel::DrawHeader()
{
    // The kind's icon, the name, and the Active switch
    const FDetailsHeaderView Header = FDetails::GetHeader(Editor);
    SUI::Icon(Header.Icon, EUITone::Accent);
    SUI::SameLine();
    const float SwitchWidth = SUI::MeasureText("Active") + SUI::GetFieldHeight() * 2.0f;
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SwitchWidth - SUI::GetItemSpacing().X);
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

    // The id, which can be copied, and where the entity is
    SUI::TextInFont("Id", EUIFont::Small, EUITone::Faint);
    SUI::SameLine();
    SUI::TextInFont(Header.IdText, EUIFont::MonoSmall, EUITone::Muted);
    if (Header.bHasId)
    {
        SUI::SameLine();
        if (SUI::IconButton(EUIIcon::Copy, "Copy the id"))
        {
            Notify(FDetails::CopyId(Editor));
        }
    }
    SUI::TextInFont(Header.Place, EUIFont::Small, EUITone::Faint);
    if (Header.bPrefab)
    {
        DrawPrefabBar(Header);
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
    if (SUI::Button("Select Asset", EUIButton::Ghost))
    {
        FDetails::SelectPrefabAsset(Editor);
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
            Notify(FDetails::ApplyToPrefab(Editor));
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
    // The search, Changed, and Add with its menu
    const float ChangedWidth = SUI::GetButtonWidth("Changed");
    const float AddWidth = SUI::GetButtonWidth("Add", EUIIcon::Plus);
    SUI::SetNextWidth(SUI::GetAvailableSize().X - ChangedWidth - AddWidth - SUI::GetItemSpacing().X * 2.0f);
    FString Search = FDetails::GetSearch(Data);
    if (SUI::SearchBox("Properties", Search, "Search properties"))
    {
        FDetails::SetSearch(Data, Search);
    }
    SUI::SameLine();
    if (SUI::Button("Changed", FDetails::IsChangedOnly(Data) ? EUIButton::Outline : EUIButton::Ghost))
    {
        FDetails::ToggleChangedOnly(Data);
    }
    SUI::Tooltip("Show only the values that differ from their defaults");
    SUI::SameLine();
    if (SUI::Button("Add", EUIButton::Secondary, EUIIcon::Plus))
    {
        SUI::OpenPopupMenu("AddComponent");
    }
    SUI::Tooltip("Add a component");
    if (SUI::BeginPopupMenu("AddComponent"))
    {
        DrawMenu(FDetails::BuildAddMenu(Editor));
        SUI::EndPopupMenu();
    }

    // How the markers in code turn into these fields
    if (SUI::Button("How Fields Map \xE2\x80\xBA", EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Details.FieldMap");
    }
    if (SUI::BeginPopupMenu("Details.FieldMap"))
    {
        DrawFieldMap();
        SUI::EndPopupMenu();
    }
}

void SDetailsPanel::DrawFieldMap()
{
    struct FFieldMapRow
    {
        FStringView Code;
        FStringView Field;
    };
    static constexpr FFieldMapRow Rows[] = {
        {"MPROPERTY(EditAnywhere)", "a field that can be edited"},
        {"MPROPERTY(VisibleAnywhere)", "a value behind a lock"},
        {"Transient", "\"not saved\" beside it"},
        {"Category(\"Look\")", "a CATEGORY \xC2\xB7 LOOK header"},
        {"ClampMin and ClampMax", "a slider between them"},
        {"FVector, FVector2", "X, Y, Z fields in red, green, blue"},
        {"FQuat", "roll, pitch and yaw in degrees"},
        {"FColor", "a swatch and its #RRGGBBAA text"},
        {"an enum", "a menu of its values"},
        {"FAssetId", "a menu of the project's assets"},
        {"FEntityRef", "a menu of the scene's entities"},
        {"a struct with MPROPERTY members", "its properties, indented"},
    };
    SUI::SectionLabel("How fields map");
    if (SUI::BeginProperties("FieldMap"))
    {
        for (const FFieldMapRow& Row : Rows)
        {
            SUI::TableRow();
            SUI::TableColumn();
            SUI::TextInFont(Row.Code, EUIFont::MonoSmall, EUITone::Normal);
            SUI::TableColumn();
            SUI::Text(Row.Field, EUITone::Muted);
        }
        SUI::EndProperties();
    }
    SUI::TextInFont("A dot before a label marks a value that differs from its default; the arrow sets it back.", EUIFont::Small, EUITone::Faint);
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

    // Components that reflection does not describe, by name
    if (!View.Others.IsEmpty())
    {
        SUI::Separator();
        SUI::SectionLabel("Other components");
        for (const FString& Component : View.Others)
        {
            SUI::TextMono(Component, EUITone::Muted);
        }
        SUI::Tooltip("Mark a component's members with MPROPERTY and register it to show its values here.");
    }
}

bool SDetailsPanel::DrawComponentHeader(const FDetailsComponentView& Block)
{
    // A component with changed values has the changed mark at its left edge
    SUI::Separator();
    if (Block.bChanged)
    {
        SUI::MarkRowChanged();
    }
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
    if (Block.bRemovable)
    {
        SUI::SameLine();
        SUI::AlignRight(SUI::GetFieldHeight());
        if (SUI::IconButton(EUIIcon::Close, Block.RemoveTooltip))
        {
            FDetails::RemoveComponent(Editor, Block);
            return false;
        }
    }
    return true;
}

void SDetailsPanel::DrawFolder()
{
    // The folder's name, which renames it for every entity in it, and what it holds
    const FDetailsFolderView Folder = FDetails::GetFolder(Data, Editor);
    SUI::Icon(EUIIcon::FolderOpen, EUITone::Warning);
    SUI::SameLine();
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    FString Name = Folder.Name;
    if (SUI::TextField("Folder", Name, "Folder name"))
    {
        FDetails::SetFolderName(Data, Name);
    }
    SUI::TextInFont(Folder.CountLine, EUIFont::Small, EUITone::Faint);
    SUI::Space(4.0f);
    SUI::TextWrapped("Folders only organise the Outliner; they have no transform and are not part of the game.", EUITone::Muted);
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
