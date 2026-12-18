#include "ProjectSettingsPanel/UI/SProjectSettingsPanel.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "Menus/UI/SMenuList.h"
#include "Panels/FEditorPanels.h"
#include "ProjectSettingsPanel/Library/FProjectSettings.h"
#include "Properties/UI/SPropertyGrid.h"
#include "Reflection/Library/FReflection.h"
#include "UI/Library/FUIColorGroups.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIScopes.h"

SProjectSettingsPanel::SProjectSettingsPanel(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FProjectSettings::RegisterCommands(*this, Data, Editor);
    FUIPanelDesc Panel = FUIPanelDesc(FEditorPanels::ProjectSettings, "Settings");
    Panel.Group = FUIPanelGroups::Editor;
    Panel.bMainSection = true;
    Panel.bListed = false;
    Panel.Icon = EUIIcon::Settings;
    Panel.DefaultDock = EUIDock::Center;
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void SProjectSettingsPanel::Draw()
{
    DrawBar();

    // The sections on the left, the rows on the right
    const FVector2 Room = SUI::GetAvailableSize();
    const TArray<FSettingsSectionView> Sections = FProjectSettings::GetSections(Data, Editor);
    DrawSections(Sections, Room.Y);
    SUI::SameLine();
    SUI::BeginRegion("Rows", FVector2(0.0f, Room.Y));
    SUI::Heading(FProjectSettings::GetHeading(Data));
    switch (FProjectSettings::GetPage(Data))
    {
    case ESettingsPage::Settings:
        DrawSettings(Sections);
        break;
    case ESettingsPage::General:
    case ESettingsPage::MapsStartup:
        DrawProjectFile(FProjectSettings::GetPage(Data) == ESettingsPage::General);
        break;
    case ESettingsPage::Shortcuts:
        DrawShortcuts();
        break;
    }
    SUI::EndRegion();
}

void SProjectSettingsPanel::DrawBar()
{
    SUI::SetNextWidth(SUI::Scaled(260.0f));
    FString Search = FProjectSettings::GetSearch(Data);
    if (SUI::SearchBox("Search", Search, "Search every setting"))
    {
        FProjectSettings::SetSearch(Data, Search);
    }
    SUI::SameLine();
    if (SUI::Button("Changed Only", FProjectSettings::IsModifiedOnly(Data) ? EUIButton::Outline : EUIButton::Ghost))
    {
        FProjectSettings::ToggleModifiedOnly(Data);
    }
    SUI::Tooltip("Show only the values that a layer changed");
    SUI::SameLine(16.0f);
    SUI::Text("Write to", EUITone::Muted);
    SUI::SameLine();
    const TArray<FString> TargetLabels = FProjectSettings::GetTargets(Editor);
    const TArray<FString> TargetTips = FProjectSettings::GetTargetTooltips();
    const FStringView Targets[] = {TargetLabels[0], TargetLabels[1], TargetLabels[2]};
    const FStringView Tips[] = {TargetTips[0], TargetTips[1], TargetTips[2]};
    static constexpr ESettingLayer Layers[] = {ESettingLayer::Project, ESettingLayer::Platform, ESettingLayer::User};
    int32 Target = 0;
    while (Target < 2 && Layers[Target] != FProjectSettings::GetTarget(Data))
    {
        ++Target;
    }
    if (SUI::Segmented("Target", Targets, Target, Tips))
    {
        FProjectSettings::SetTarget(Data, Layers[Target]);
    }
    SUI::SameLine();
    SUI::TextInFont("Editor settings always go to your own file", EUIFont::Small, EUITone::Faint);
}

void SProjectSettingsPanel::DrawSections(const TArray<FSettingsSectionView>& Sections, float Height)
{
    SUI::BeginRegion("Sections", FVector2(SUI::Scaled(190.0f), Height), true);
    FString Group;
    for (const FSettingsSectionView& Section : Sections)
    {
        if (Section.Group != Group)
        {
            Group = Section.Group;
            SUI::Space(4.0f);
            SUI::SectionLabel(Group);
        }
        if (SUI::NavItem(Section.Icon, Section.Name, Section.bSelected))
        {
            FProjectSettings::ChooseSection(Data, Section.Name);
        }
    }
    SUI::EndRegion();
}

void SProjectSettingsPanel::DrawSettings(const TArray<FSettingsSectionView>& Sections)
{
    SUI::TextInFont(FProjectSettings::DescribeTarget(Data, Editor, Sections), EUIFont::Small, EUITone::Faint);
    const TArray<FSettingRowView> Rows = FProjectSettings::GetSettingRows(Data, Editor);
    if (SUI::BeginProperties("Settings"))
    {
        for (const FSettingRowView& Row : Rows)
        {
            DrawSetting(Row);
        }
        SUI::EndProperties();
    }

    // A search finds shortcuts too, in the same table as on their own page
    const TArray<FShortcutRowView> Shortcuts =
        FProjectSettings::GetSearch(Data).IsEmpty() ? TArray<FShortcutRowView>() : FProjectSettings::GetShortcutRows(Data, Editor);
    if (!Shortcuts.IsEmpty())
    {
        SUI::Space();
        SUI::SectionLabel(MEditor::ShortcutsSection);
        DrawShortcutTable(Shortcuts, SUI::GetTableHeight(Shortcuts.Num()));
    }
    if (Rows.IsEmpty() && Shortcuts.IsEmpty())
    {
        SUI::Text(FProjectSettings::GetNoRowsText(Data), EUITone::Faint);
    }

    // Colors are the user's own, for every program, so they sit with the other looks
    if (FProjectSettings::GetSearch(Data).IsEmpty() && Data.Section == MUIContext::SettingsSection)
    {
        DrawColors();
    }
}

void SProjectSettingsPanel::DrawColors()
{
    MUIContext* const Context = MUIContext::FindCurrent();
    if (Context == nullptr)
    {
        return;
    }
    FUIColors Colors = Context->GetUserColors();
    const FUIColors Defaults;
    bool bChanged = false;
    SUI::Space();
    SUI::SectionLabel("Colors");

    // One click picks an accent; the Accent row below takes any other
    for (const FUIAccent& Accent : FUIColorGroups::GetAccents())
    {
        if (SUI::ToggleChip(Accent.Name, Accent.Name, Accent.Color, Colors.Accent == Accent.Color))
        {
            Colors.Accent = Accent.Color;
            bChanged = true;
        }
        SUI::SameLine(4.0f);
    }
    SUI::SameLine();
    SUI::AlignRight(SUI::MeasureText("Reset Colors") + SUI::Scaled(24.0f));
    {
        const bool bAllDefault = Colors == Defaults;
        const SUIDisabledScope Disabled(bAllDefault);
        if (SUI::Button("Reset Colors"))
        {
            Context->ResetUserColors();
            SUI::Notify(EUINotify::Success, "Every color is back to its default.");
            return;
        }
        SUI::Tooltip(bAllDefault ? "Every color is already the default." : "Puts every color back to its default, in every program.");
    }
    DrawColorPreview();

    // Every color, by group; text colors show their contrast on a panel
    SUI::Space();
    SUI::SearchBox("ColorSearch", Data.ColorSearch, "Search colors");
    const FStructInfo& Struct = FReflection::GetStruct<FUIColors>();
    for (const FStringView Group : FUIColorGroups::GetGroups())
    {
        TArray<const FPropertyInfo*> Shown;
        for (const FPropertyInfo& Property : Struct.Properties)
        {
            if (FUIColorGroups::GetGroup(Property.Name) == Group && (Data.ColorSearch.IsEmpty() || Property.DisplayName.Contains(Data.ColorSearch, ECaseSensitivity::Insensitive)))
            {
                Shown.Add(&Property);
            }
        }
        if (Shown.IsEmpty())
        {
            continue;
        }
        SUI::Space();
        SUI::SectionLabel(Group);
        if (!SUI::BeginProperties(FString::Format("Colors{}", Group)))
        {
            continue;
        }
        for (const FPropertyInfo* const Property : Shown)
        {
            const SUIIdScope Scope(Property->Name);
            FColor& Value = Property->GetValue<FColor>(&Colors);
            const FColor Default = Property->GetValue<FColor>(&Defaults);
            SUI::Property(Property->DisplayName, Value != Default);
            SUI::Tooltip(Property->Tooltip);
            SUI::SetNextWidth(SUI::Scaled(150.0f));
            bChanged |= SUI::ColorHexField(Property->Name, Value);
            if (FUIColorGroups::IsTextColor(Property->Name))
            {
                const float Contrast = FColor::GetContrastRatio(Value, Colors.Panel);
                SUI::SameLine(8.0f);
                SUI::Tag(FString::Format("{:.1f}:1", Contrast), Contrast < FUIColorGroups::MinTextContrast ? EUITone::Error : EUITone::Faint);
            }
            SUI::SameLine();
            SUI::AlignRight(SUI::GetFieldHeight());
            const SUIDisabledScope Disabled(Value == Default);
            if (SUI::IconButton(EUIIcon::RotateCcw, Value == Default ? FString("This color is the default.") : FString::Format("Put back {}", Default.ToText())))
            {
                Value = Default;
                bChanged = true;
            }
        }
        SUI::EndProperties();
    }
    if (bChanged)
    {
        Context->SetUserColors(Colors);
    }
}

void SProjectSettingsPanel::DrawColorPreview()
{
    // The editor already wears the colors, so this card only gathers the parts in one place
    SUI::Space();
    SUI::BeginFramedGroup();
    static_cast<void>(SUI::Button("Primary", EUIButton::Primary));
    SUI::SameLine();
    static_cast<void>(SUI::Button("Secondary"));
    SUI::SameLine();
    static_cast<void>(SUI::Button("Delete", EUIButton::Danger));
    SUI::SameLine(12.0f);
    SUI::Tag("Chip", EUITone::Accent);
    SUI::SameLine(4.0f);
    SUI::Tag("Warning", EUITone::Warning);
    SUI::Text("Text, then a label and a hint:");
    SUI::SameLine();
    SUI::Text("Label", EUITone::Muted);
    SUI::SameLine();
    SUI::Text("Hint", EUITone::Faint);
    const FUIStyle& Style = SUI::GetStyle();
    SUI::EndFramedGroup(Style.Colors.Panel, Style.Colors.Line);
}

void SProjectSettingsPanel::DrawSetting(const FSettingRowView& Row)
{
    // The name and its line, then the value, its layer, and the arrow that removes it
    const SUIIdScope Scope(Row.Name);
    SUI::Property(Row.DisplayName, Row.bChanged);
    SUI::Tooltip(Row.Tooltip);
    const float FieldWidth = FMath::Max(SUI::GetAvailableSize().X - SUI::Scaled(150.0f), SUI::Scaled(80.0f));
    if (Row.bReadOnly)
    {
        SUI::Icon(EUIIcon::Lock, EUITone::Dim);
        SUI::SameLine(5.0f);
    }
    SUI::SetNextWidth(Row.bReadOnly ? FieldWidth - SUI::Scaled(20.0f) : FieldWidth);
    DrawSettingField(Row);

    // The layer it comes from, then the arrow and the fold
    SUI::SameLine(8.0f);
    SUI::Tag(Row.LayerLabel, Row.LayerTone);
    if (Row.bCheat)
    {
        SUI::SameLine(4.0f);
        SUI::Tag("cheat", EUITone::Warning);
    }
    SUI::SameLine();
    SUI::AlignRight(SUI::GetFieldHeight() * 2.0f + SUI::GetItemSpacing().X);
    {
        const SUIDisabledScope Disabled(!Row.bCanReset);
        if (SUI::IconButton(EUIIcon::RotateCcw, Row.ResetTooltip))
        {
            SMenuList::Notify(FProjectSettings::Reset(Data, Editor, Row.Name));
        }
    }
    SUI::SameLine();
    if (SUI::IconButton(Row.bUnfolded ? EUIIcon::ChevronDown : EUIIcon::ChevronRight, "What each layer holds"))
    {
        FProjectSettings::ToggleUnfolded(Data, Row.Name);
    }

    // Unfolded: each layer that has a value, the one in use bright, those under it faint
    for (const FSettingLayerView& Layer : Row.Layers)
    {
        SUI::TableRow();
        SUI::TableColumn();
        SUI::TextInFont(Layer.Label, EUIFont::Small, Layer.bInUse ? EUITone::Normal : EUITone::Faint);
        SUI::TableColumn();
        SUI::TextInFont(Layer.Value, EUIFont::MonoSmall, Layer.bInUse ? EUITone::Normal : EUITone::Dim);
        SUI::SameLine(10.0f);
        SUI::TextInFont(Layer.Note, EUIFont::Small, EUITone::Faint);
    }
}

void SProjectSettingsPanel::DrawSettingField(const FSettingRowView& Row)
{
    switch (Row.Field)
    {
    case ESettingField::Check:
    {
        bool bOn = Row.bOn;
        if (SUI::Checkbox(FString::Format("##{}", Row.Name), bOn))
        {
            SMenuList::Notify(FProjectSettings::SetOn(Data, Editor, Row, bOn));
        }
        break;
    }
    case ESettingField::Choices:
    {
        TArray<FStringView> Choices;
        for (const FString& Choice : Row.Choices)
        {
            Choices.Add(Choice);
        }
        int32 Chosen = Row.Chosen;
        if (SUI::Segmented(Row.Name, Choices, Chosen))
        {
            SMenuList::Notify(FProjectSettings::SetChoice(Data, Editor, Row, Chosen));
        }
        break;
    }
    case ESettingField::Text:
    {
        FString Text = Row.Text;
        FUIValueField Options;
        Options.Check = [this, &Row](FStringView Typed)
        {
            return FProjectSettings::CheckText(Editor, Row, Typed);
        };
        if (SUI::ValueField(Row.Name, Text, Options) == EUIFieldEvent::Submitted && Text != Row.Text)
        {
            SMenuList::Notify(FProjectSettings::SetText(Data, Editor, Row, Text));
        }
        break;
    }
    }
}

void SProjectSettingsPanel::DrawProjectFile(bool bGeneral)
{
    // The project file's fields; a change is saved to the file at once
    const FProjectFileView File = FProjectSettings::GetProjectFile(Editor);
    if (!File.Error.IsEmpty())
    {
        SUI::TextWrapped(File.Error, EUITone::Error);
        return;
    }
    SUI::TextInFont(File.SavedIn, EUIFont::Small, EUITone::Faint);
    if (!SUI::BeginProperties("Project"))
    {
        return;
    }
    if (bGeneral)
    {
        SUI::Property("Project Name");
        SUI::Icon(EUIIcon::Lock, EUITone::Dim);
        SUI::SameLine(5.0f);
        SUI::Text(File.Name);
        SUI::Tooltip("The name is the project's folder and file name; the Launcher makes projects with it");
        DrawProjectText("Title", EProjectField::Title, File.Title);
        SUI::Tooltip("The name that players see; empty for the project's name");
        SUI::Property("Icon");
        if (File.IconId != 0)
        {
            SUI::Image(File.IconId, FVector2(SUI::GetLineHeight(EUIFont::Text), SUI::GetLineHeight(EUIFont::Text)) * 1.5f);
            SUI::SameLine(6.0f);
        }
        DrawProjectAsset("Icon", EProjectField::Icon, File.IconLabel, File.Icons, EUIIcon::Image);
        SUI::Tooltip("The picture of the game in Windows and in the Launcher; a square one of 256 pixels is best");
        DrawProjectText("Version", EProjectField::Version, File.Version);
        DrawProjectText("Description", EProjectField::Description, File.Description);
    }
    else
    {
        SUI::Property("Startup Scene");
        DrawProjectAsset("StartupScene", EProjectField::StartupScene, File.StartupSceneLabel, File.Scenes, EUIIcon::Map);
        SUI::Tooltip("The scene the game starts in, and the editor opens; File \xE2\x86\x92 Set as Startup Scene picks the open one");
        SUI::Property("Input Actions");
        DrawProjectAsset("InputActions", EProjectField::InputActions, File.InputActionsLabel, File.InputFiles, EUIIcon::File);
        SUI::Tooltip("The .input file with the player's actions, which are there when the game starts");
        SUI::Property("Game Settings");
        DrawProjectAsset("GameSettings", EProjectField::GameSettings, File.GameSettingsLabel, File.DataFiles, EUIIcon::File);
        SUI::Tooltip("The data file of the game's settings, which the game reads when it starts; edited below");
        SUI::Property("Default 2D Plane");
        SUI::Text("each scene's own, in World Settings", EUITone::Faint);
    }
    SUI::EndProperties();
    if (!bGeneral)
    {
        DrawSharedScenes(File);
        DrawGameSettings(File);
    }
}

void SProjectSettingsPanel::DrawSharedScenes(const FProjectFileView& File)
{
    SUI::Heading("Scenes in a Shared Game");
    SUI::Text(File.bEveryScene ? "Every scene goes in, new ones too." : "Only the ticked scenes go in, with what they use.", EUITone::Faint);
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Scene")};
    if (!SUI::BeginTable("SharedScenes", Columns, SUI::GetTableHeight(FMath::Min(File.SharedScenes.Num(), 8), false), false))
    {
        return;
    }
    for (const FAssetChoiceView& Scene : File.SharedScenes)
    {
        const SUIIdScope Scope(Scene.Path);
        const SUIDisabledScope Disabled(Scene.bLocked);
        SUI::TableRow();
        SUI::TableColumn();
        bool bShared = Scene.bChosen;
        if (SUI::Checkbox(Scene.Label, bShared))
        {
            SMenuList::Notify(FProjectSettings::SetSharedScene(Editor, Scene.Id, bShared));
        }
        SUI::Tooltip(Scene.Path);
    }
    SUI::EndTable();
}

void SProjectSettingsPanel::DrawGameSettings(const FProjectFileView& File)
{
    // Without a file, one button for each struct of game settings the game registered
    SUI::Heading("Game Settings");
    if (!File.CreatableSettings.IsEmpty())
    {
        SUI::Text("The project names no game settings file.", EUITone::Faint);
        for (int32 Index = 0; Index < File.CreatableSettings.Num(); ++Index)
        {
            if (SUI::Button(FString::Format("Create {}##CreateSettings{}", File.CreatableSettings[Index], Index),
                    EUIButton::Secondary, EUIIcon::Plus))
            {
                SMenuList::Notify(FProjectSettings::CreateGameSettings(Data, Editor, Index));
            }
        }
        return;
    }
    FPropertyGridContext Context;
    Context.Assets = &Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<void> Result = FProjectSettings::EditGameSettings(Data, Editor, SUI::IsFieldChanging(),
        [&Context](const FStructInfo& Struct, void* Object)
    {
        return SPropertyGrid::Draw("GameSettings", Struct, Object, Context);
    });
    if (Result.IsError())
    {
        SUI::TextWrapped(Result.GetError().Message, EUITone::Faint);
    }
}

void SProjectSettingsPanel::DrawProjectText(FStringView Label, EProjectField Field, FStringView Value)
{
    SUI::Property(Label);
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    FString Text(Value);
    if (SUI::ValueField(Label, Text) == EUIFieldEvent::Submitted && Text != Value)
    {
        SMenuList::Notify(FProjectSettings::SetProjectField(Editor, Field, Text));
    }
}

void SProjectSettingsPanel::DrawProjectAsset(
    FStringView Id, EProjectField Field, FStringView Label, const TArray<FAssetChoiceView>& Choices, EUIIcon Icon)
{
    const FString MenuId = FString::Format("{}.Menu", Id);
    if (SUI::Button(FString::Format("{}##{}", Label, Id), EUIButton::Secondary, Icon))
    {
        SUI::OpenPopupMenu(MenuId);
    }
    if (SUI::BeginPopupMenu(MenuId))
    {
        for (const FAssetChoiceView& Choice : Choices)
        {
            const bool bPicked = SUI::MenuItem(Choice.Label, "", Choice.bChosen);
            if (!Choice.Path.IsEmpty())
            {
                SUI::Tooltip(Choice.Path);
            }
            if (bPicked)
            {
                SMenuList::Notify(FProjectSettings::SetProjectAsset(Data, Editor, Field, Choice.Id));
            }
        }
        SUI::EndPopupMenu();
    }
}

void SProjectSettingsPanel::DrawShortcuts()
{
    SUI::TextInFont("Click a command's keys, then press new ones: Esc cancels, Backspace takes them away. Your keys go "
                    "to your own settings file, as keys.<command> settings.",
        EUIFont::Small, EUITone::Faint);
    DrawShortcutTable(FProjectSettings::GetShortcutRows(Data, Editor), 0.0f);
}

void SProjectSettingsPanel::DrawShortcutTable(const TArray<FShortcutRowView>& Rows, float Height)
{
    // Recording: the next keys go to the command, and they run no command meanwhile
    if (FProjectSettings::IsRecording(Data))
    {
        SUI::HoldShortcuts();
        SMenuList::Notify(FProjectSettings::TakeKeys(Data, Editor, SUI::TakePressedShortcut()));
    }
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Command"), FUIColumn::Fixed("Id", 170.0f),
        FUIColumn::Fixed("Keys", 150.0f), FUIColumn::Fixed("", 28.0f)};
    if (!SUI::BeginTable("Shortcuts", Columns, Height, true))
    {
        return;
    }
    for (const FShortcutRowView& Row : Rows)
    {
        const SUIIdScope Scope(Row.Id);
        SUI::TableRow();
        SUI::TableColumn();
        SUI::Text(Row.Title);
        SUI::SameLine(6.0f);
        SUI::TextInFont(Row.Category, EUIFont::Small, EUITone::Faint);
        SUI::TableColumn();
        SUI::TextInFont(Row.Id, EUIFont::MonoSmall, EUITone::Dim);
        SUI::TableColumn();

        // The keys, as a button that records new ones; shared keys show as a warning
        if (SUI::Button(FString::Format("{}##Keys.{}", Row.KeysLabel, Row.Id),
                Row.bRecording ? EUIButton::Primary : (Row.bConflict ? EUIButton::Danger : EUIButton::Secondary)))
        {
            FProjectSettings::ToggleRecording(Data, Row.Id);
            SUI::HoldShortcuts();
        }
        if (Row.bConflict)
        {
            SUI::Tooltip(Row.ConflictTooltip);
        }
        SUI::TableColumn();
        if (Row.bCanReset && SUI::IconButton(EUIIcon::RotateCcw, Row.ResetTooltip))
        {
            SMenuList::Notify(FProjectSettings::ResetKeys(Editor, Row.Id));
        }
    }
    SUI::EndTable();
}
