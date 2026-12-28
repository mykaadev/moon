#include "Editor/ProjectSettingsPanel/Widgets/WProjectSettingsPanelWidget.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Math/Libraries/LMathLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsLibrary.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Properties/Widgets/WAssetPickerWidget.h"
#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"
#include "UI/Libraries/LUIColorGroupsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Types/FUIDragFloat.h"
#include "UI/Types/FUIDrop.h"

WProjectSettingsPanelWidget::WProjectSettingsPanelWidget(MEditor& InEditor, FProjectSettingsData& InData)
    : Editor(InEditor), Data(InData)
{
}

void WProjectSettingsPanelWidget::Draw()
{
    DrawBar();

    // The sections on the left, the rows on the right
    const FVector2 Room = LUILibrary::GetAvailableSize();
    const TArray<FSettingsSectionView> Sections = LProjectSettingsLibrary::GetSections(Data, Editor);
    DrawSections(Sections, Room.Y);
    LUILibrary::SameLine();
    LUILibrary::BeginRegion("Rows", FVector2(0.0f, Room.Y));
    LUILibrary::Heading(LProjectSettingsLibrary::GetHeading(Data));
    switch (LProjectSettingsLibrary::GetPage(Data))
    {
    case ESettingsPage::Settings:
        DrawSettings();
        break;
    case ESettingsPage::General:
    case ESettingsPage::MapsStartup:
        DrawProjectFile(LProjectSettingsLibrary::GetPage(Data) == ESettingsPage::General);
        break;
    case ESettingsPage::Shortcuts:
        DrawShortcuts();
        break;
    }
    LUILibrary::EndRegion();
}

void WProjectSettingsPanelWidget::DrawBar()
{
    LUILibrary::SetNextWidth(LUILibrary::Scaled(260.0f));
    FString Search = LProjectSettingsLibrary::GetSearch(Data);
    if (LUILibrary::SearchBox("Search", Search, "Search every setting"))
    {
        LProjectSettingsLibrary::SetSearch(Data, Search);
    }
}

void WProjectSettingsPanelWidget::DrawSections(const TArray<FSettingsSectionView>& Sections, float Height)
{
    LUILibrary::BeginRegion("Sections", FVector2(LUILibrary::Scaled(190.0f), Height), true);
    FString Group;
    for (const FSettingsSectionView& Section : Sections)
    {
        if (Section.Group != Group)
        {
            Group = Section.Group;
            LUILibrary::Space(4.0f);
            LUILibrary::SectionLabel(Group);
        }
        if (LUILibrary::NavItem(Section.Icon, Section.Name, Section.bSelected))
        {
            LProjectSettingsLibrary::ChooseSection(Data, Section.Name);
        }
    }
    LUILibrary::EndRegion();
}

void WProjectSettingsPanelWidget::DrawSettings()
{
    TArray<FString> Advanced;
    const TArray<FSettingRowView> Rows = LProjectSettingsLibrary::GetSettingRows(Data, Editor, Advanced);
    bool bTable = false;
    for (const FSettingRowView& Row : Rows)
    {
        if (!Row.Heading.IsEmpty())
        {
            if (bTable)
            {
                LUILibrary::EndProperties();
            }
            LUILibrary::Space();
            LUILibrary::SectionLabel(Row.Heading);
            bTable = false;
        }
        bTable = bTable || LUILibrary::BeginProperties(FString::Format("Settings{}", Row.Heading));
        if (!bTable)
        {
            break;
        }
        DrawSetting(Row);
    }
    if (bTable)
    {
        LUILibrary::EndProperties();
    }
    if (!Advanced.IsEmpty())
    {
        const bool bOpened = LProjectSettingsLibrary::IsOpened(Data);
        if (LUILibrary::Button(bOpened ? FString("Less") : FString::Format("{} More", Advanced.Num()), EUIButton::Ghost,
                bOpened ? EUIIcon::ChevronDown : EUIIcon::ChevronRight))
        {
            LProjectSettingsLibrary::ToggleOpened(Data);
        }
        LUILibrary::Tooltip(FString::Format("{} what is rarely needed: {}", bOpened ? "Hide" : "Show", FString::Join(Advanced, ", ")));
    }

    // A search finds shortcuts too, in the same table as on their own page
    const TArray<FShortcutRowView> Shortcuts =
        LProjectSettingsLibrary::GetSearch(Data).IsEmpty() ? TArray<FShortcutRowView>() : LProjectSettingsLibrary::GetShortcutRows(Data, Editor);
    if (!Shortcuts.IsEmpty())
    {
        LUILibrary::Space();
        LUILibrary::SectionLabel(MEditor::ShortcutsSection);
        DrawShortcutTable(Shortcuts, LUILibrary::GetTableHeight(Shortcuts.Num()));
    }
    if (Rows.IsEmpty() && Shortcuts.IsEmpty() && Advanced.IsEmpty())
    {
        LUILibrary::Text(LProjectSettingsLibrary::GetNoRowsText(), EUITone::Faint);
    }

    // Colors are the user's own, for every program, so they sit with the other looks
    if (LProjectSettingsLibrary::GetSearch(Data).IsEmpty() && Data.Section == MUIContext::SettingsSection)
    {
        DrawColors();
    }
}

void WProjectSettingsPanelWidget::DrawColors()
{
    MUIContext* const Context = MUIContext::FindCurrent();
    if (Context == nullptr)
    {
        return;
    }
    FUIColors Colors = Context->GetUserColors();
    const FUIColors Defaults;
    bool bChanged = false;
    LUILibrary::Space();
    LUILibrary::SectionLabel("Colors");

    // One click picks an accent; the Accent row below takes any other
    for (const FUIAccent& Accent : LUIColorGroupsLibrary::GetAccents())
    {
        if (LUILibrary::ToggleChip(Accent.Name, Accent.Name, Accent.Color, Colors.Accent == Accent.Color))
        {
            Colors.Accent = Accent.Color;
            bChanged = true;
        }
        LUILibrary::SameLine(4.0f);
    }
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::MeasureText("Reset Colors") + LUILibrary::Scaled(24.0f));
    {
        const bool bAllDefault = Colors == Defaults;
        const MUIDisabledScope Disabled(bAllDefault);
        if (LUILibrary::Button("Reset Colors"))
        {
            Context->ResetUserColors();
            LUILibrary::Notify(EUINotify::Success, "Every color is back to its default.");
            return;
        }
        LUILibrary::Tooltip(bAllDefault ? "Every color is already the default." : "Puts every color back to its default, in every program.");
    }
    DrawColorPreview();

    // Every color, by group; text colors show their contrast on a panel
    LUILibrary::Space();
    LUILibrary::SearchBox("ColorSearch", Data.ColorSearch, "Search colors");
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FUIColors>();
    for (const FStringView Group : LUIColorGroupsLibrary::GetGroups())
    {
        TArray<const FPropertyInfo*> Shown;
        for (const FPropertyInfo& Property : Struct.Properties)
        {
            if (LUIColorGroupsLibrary::GetGroup(Property.Name) == Group && LTextSearchLibrary::Matches(Data.ColorSearch, {Property.DisplayName}))
            {
                Shown.Add(&Property);
            }
        }
        if (Shown.IsEmpty())
        {
            continue;
        }
        LUILibrary::Space();
        LUILibrary::SectionLabel(Group);
        if (!LUILibrary::BeginProperties(FString::Format("Colors{}", Group)))
        {
            continue;
        }
        for (const FPropertyInfo* const Property : Shown)
        {
            const MUIIdScope Scope(Property->Name);
            FColor& Value = Property->GetValue<FColor>(&Colors);
            const FColor Default = Property->GetValue<FColor>(&Defaults);
            LUILibrary::Property(Property->DisplayName, Value != Default);
            LUILibrary::Tooltip(Property->Tooltip);
            LUILibrary::SetNextWidth(LUILibrary::Scaled(150.0f));
            bChanged |= LUILibrary::ColorHexField(Property->Name, Value);
            if (LUIColorGroupsLibrary::IsTextColor(Property->Name))
            {
                const float Contrast = FColor::GetContrastRatio(Value, Colors.Panel);
                LUILibrary::SameLine(8.0f);
                LUILibrary::Tag(FString::Format("{:.1f}:1", Contrast), Contrast < LUIColorGroupsLibrary::MinTextContrast ? EUITone::Error : EUITone::Faint);
            }
            LUILibrary::SameLine();
            LUILibrary::AlignRight(LUILibrary::GetFieldHeight());
            const MUIDisabledScope Disabled(Value == Default);
            if (LUILibrary::IconButton(EUIIcon::RotateCcw, Value == Default ? FString("This color is the default.") : FString::Format("Put back {}", Default.ToText())))
            {
                Value = Default;
                bChanged = true;
            }
        }
        LUILibrary::EndProperties();
    }
    if (bChanged)
    {
        Context->SetUserColors(Colors);
    }
}

void WProjectSettingsPanelWidget::DrawColorPreview()
{
    // The editor already wears the colors, so this card only gathers the parts in one place
    LUILibrary::Space();
    LUILibrary::BeginFramedGroup();
    static_cast<void>(LUILibrary::Button("Primary", EUIButton::Primary));
    LUILibrary::Tooltip("Primary\nA sample button that shows the colors; it does nothing.");
    LUILibrary::SameLine();
    static_cast<void>(LUILibrary::Button("Secondary"));
    LUILibrary::Tooltip("Secondary\nA sample button that shows the colors; it does nothing.");
    LUILibrary::SameLine();
    static_cast<void>(LUILibrary::Button("Delete", EUIButton::Danger));
    LUILibrary::Tooltip("Delete\nA sample button that shows the colors; it does nothing.");
    LUILibrary::SameLine(12.0f);
    LUILibrary::Tag("Chip", EUITone::Accent);
    LUILibrary::SameLine(4.0f);
    LUILibrary::Tag("Warning", EUITone::Warning);
    LUILibrary::Text("Text, then a label and a hint:");
    LUILibrary::SameLine();
    LUILibrary::Text("Label", EUITone::Muted);
    LUILibrary::SameLine();
    LUILibrary::Text("Hint", EUITone::Faint);
    const FUIStyle& Style = LUILibrary::GetStyle();
    LUILibrary::EndFramedGroup(Style.Colors.Panel, Style.Colors.Line);
}

void WProjectSettingsPanelWidget::DrawSetting(const FSettingRowView& Row)
{
    // The name, then the value, and beside it only what there is to know or do
    const MUIIdScope Scope(Row.Name);
    LUILibrary::Property(Row.DisplayName, Row.bChanged);
    LUILibrary::Tooltip(Row.Tooltip);
    const float FieldWidth = LMathLibrary::Max(LUILibrary::GetAvailableSize().X - LUILibrary::Scaled(150.0f), LUILibrary::Scaled(80.0f));
    DrawSettingField(Row, FieldWidth);
    if (!Row.LayerLabel.IsEmpty())
    {
        LUILibrary::SameLine(8.0f);
        LUILibrary::Tag(Row.LayerLabel, Row.LayerTone);
        LUILibrary::Tooltip("The value in use comes from here, over what this window sets");
    }
    if (Row.bCheat)
    {
        LUILibrary::SameLine(4.0f);
        LUILibrary::Tag("cheat", EUITone::Warning);
        LUILibrary::Tooltip("A shared game keeps the default");
    }

    // The arrow that takes the value back, and the fold with what each layer holds
    if (Row.bHasLayers)
    {
        LUILibrary::SameLine();
        LUILibrary::AlignRight(LUILibrary::GetFieldHeight() * (Row.bCanReset ? 2.0f : 1.0f) + (Row.bCanReset ? LUILibrary::GetItemSpacing().X : 0.0f));
        if (Row.bCanReset)
        {
            if (LUILibrary::IconButton(EUIIcon::RotateCcw, Row.ResetTooltip))
            {
                WMenuListWidget::Notify(LProjectSettingsLibrary::Reset(Editor, Row.Name));
            }
            LUILibrary::SameLine();
        }
        if (LUILibrary::IconButton(Row.bUnfolded ? EUIIcon::ChevronDown : EUIIcon::ChevronRight, "What each layer holds"))
        {
            LProjectSettingsLibrary::ToggleUnfolded(Data, Row.Name);
        }
    }

    // Unfolded: each layer that has a value, the one in use bright, those under it faint
    for (const FSettingLayerView& Layer : Row.Layers)
    {
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(Layer.Label, EUIFont::Small, Layer.bInUse ? EUITone::Normal : EUITone::Faint);
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(Layer.Value, EUIFont::MonoSmall, Layer.bInUse ? EUITone::Normal : EUITone::Dim);
        LUILibrary::SameLine(10.0f);
        LUILibrary::TextInFont(Layer.Note, EUIFont::Small, EUITone::Faint);
    }
}

void WProjectSettingsPanelWidget::DrawSettingField(const FSettingRowView& Row, float Width)
{
    LUILibrary::SetNextWidth(Width);
    switch (Row.Field)
    {
    case ESettingField::Check:
    {
        bool bOn = Row.bOn;
        if (LUILibrary::Checkbox(FString::Format("##{}", Row.Name), bOn))
        {
            WMenuListWidget::Notify(LProjectSettingsLibrary::SetOn(Editor, Row, bOn));
        }
        LUILibrary::Tooltip(Row.Tooltip);
        break;
    }
    case ESettingField::Choices:
    {
        TArray<FStringView> Choices;
        TArray<FString> Tips;
        for (const FString& Choice : Row.ChoiceLabels)
        {
            Choices.Add(Choice);
            Tips.Add(FString::Format("{}\nSets {} to this value.", Choice, Row.DisplayName));
        }
        TArray<FStringView> TipViews;
        for (const FString& Tip : Tips)
        {
            TipViews.Add(Tip);
        }
        int32 Chosen = Row.Chosen;
        if (LUILibrary::Segmented(Row.Name, Choices, Chosen, TipViews))
        {
            WMenuListWidget::Notify(LProjectSettingsLibrary::SetChoice(Editor, Row, Chosen));
        }
        break;
    }
    case ESettingField::List:
        DrawSettingList(Row, Width);
        break;
    case ESettingField::Integer:
    case ESettingField::Number:
        DrawSettingNumber(Row, Width);
        break;
    case ESettingField::Text:
    {
        FString Text = Row.Text;
        FUIValueField Options;
        Options.Check = [this, &Row](FStringView Typed)
        {
            return LProjectSettingsLibrary::CheckText(Editor, Row, Typed);
        };
        if (LUILibrary::ValueField(Row.Name, Text, Options) == EUIFieldEvent::Submitted && Text != Row.Text)
        {
            WMenuListWidget::Notify(LProjectSettingsLibrary::SetText(Editor, Row, Text));
        }
        break;
    }
    }
}

void WProjectSettingsPanelWidget::DrawSettingNumber(const FSettingRowView& Row, float Width)
{
    float Value = LProjectSettingsLibrary::GetNumber(Data, Row);
    bool bEdited = false;
    if (Row.Field == ESettingField::Integer)
    {
        int32 Whole = static_cast<int32>(Value);
        bEdited = LUILibrary::DragInt(Row.Name, Whole, Row.Min.IsSet() ? static_cast<int32>(*Row.Min) : INT32_MIN, Row.Max.IsSet() ? static_cast<int32>(*Row.Max) : INT32_MAX);
        Value = static_cast<float>(Whole);
    }
    else
    {
        FUIDragFloat Options;
        Options.Min = Row.Min.Get(Options.Min);
        Options.Max = Row.Max.Get(Options.Max);
        Options.Unit = Row.Units;
        Options.Speed = LMathLibrary::Clamp(LMathLibrary::Abs(Value) * 0.005f, 0.01f, 1000.0f);
        if (Row.Min.IsSet() && Row.Max.IsSet())
        {
            const float NumberWidth = LMathLibrary::Min(LUILibrary::Scaled(64.0f), Width * 0.35f);
            LUILibrary::SetNextWidth(Width - NumberWidth - LUILibrary::GetItemSpacing().X);
            bEdited = LUILibrary::SliderFloat(FString::Format("{}.Slider", Row.Name), Value, Options.Min, Options.Max, Options.Decimals, false);
            LUILibrary::SameLine();
            LUILibrary::SetNextWidth(NumberWidth);
        }
        bEdited = LUILibrary::DragFloat(Row.Name, Value, Options) || bEdited;
    }
    if (bEdited)
    {
        LProjectSettingsLibrary::DragNumber(Data, Row, Value);
    }
    WMenuListWidget::Notify(LProjectSettingsLibrary::DropNumber(Data, Editor, Row, LUILibrary::IsFieldChanging()));
}

void WProjectSettingsPanelWidget::DrawSettingList(const FSettingRowView& Row, float Width)
{
    FPropertyPickerView Picker;
    Picker.Label = Row.ChoiceLabels[Row.Chosen];
    Picker.Choices = Row.ChoiceLabels;
    Picker.Chosen = Row.Chosen;
    FUIDrop Drop;
    if (WAssetPickerWidget::DrawField(Row.Name, EUIIcon::None, LUILibrary::GetStyle().Colors.TextMuted, Picker.Label, false, false, Width, nullptr, false, Drop))
    {
        LUILibrary::OpenPopupMenu("Values");
    }
    if (!LUILibrary::BeginPopupMenu("Values"))
    {
        return;
    }
    if (const int32 Picked = WAssetPickerWidget::DrawMenu(Row.Name, Picker); Picked != IndexNone)
    {
        LUILibrary::ClosePopup();
        WMenuListWidget::Notify(LProjectSettingsLibrary::SetChoice(Editor, Row, Picked));
    }
    LUILibrary::EndPopupMenu();
}

void WProjectSettingsPanelWidget::DrawProjectFile(bool bGeneral)
{
    // The project file's fields; a change is saved to the file at once
    const FProjectFileView File = LProjectSettingsLibrary::GetProjectFile(Editor);
    if (!File.Error.IsEmpty())
    {
        LUILibrary::TextWrapped(File.Error, EUITone::Error);
        return;
    }
    if (!LUILibrary::BeginProperties("Project"))
    {
        return;
    }
    if (bGeneral)
    {
        LUILibrary::Property("Project Name");
        LUILibrary::Icon(EUIIcon::Lock, EUITone::Dim);
        LUILibrary::SameLine(5.0f);
        LUILibrary::Text(File.Name);
        LUILibrary::Tooltip("The name is the project's folder and file name; the Launcher makes projects with it");
        DrawProjectText("Title", EProjectField::Title, File.Title);
        LUILibrary::Tooltip("The name that players see; empty for the project's name");
        LUILibrary::Property("Icon");
        LUILibrary::Tooltip("Icon\nThe picture of the game in Windows and in the Launcher; a square one of 256 pixels is best.");
        DrawProjectAsset("Icon", EProjectField::Icon, File.Icon, EUIIcon::Image);
        DrawProjectText("Version", EProjectField::Version, File.Version);
        DrawProjectText("Description", EProjectField::Description, File.Description);
        bool bPacked = File.bPacked;
        bool bEncrypted = File.bEncrypted;
        LUILibrary::Property("Pack Files");
        LUILibrary::Tooltip("Pack Files\nA shared game has its content in packed files, which are smaller and start faster. Chunks need it.");
        bool bChanged = LUILibrary::Checkbox("##Packed", bPacked);
        LUILibrary::Property("Encrypt");
        LUILibrary::Tooltip("Encrypt\nPlayers cannot look into the packed files. The key is in Saved/PackKey.txt of the project: keep a copy, as files that you pack later need the same one.");
        {
            const MUIDisabledScope Disabled(!bPacked);
            bChanged = LUILibrary::Checkbox("##Encrypted", bEncrypted) || bChanged;
        }
        if (bChanged)
        {
            WMenuListWidget::Notify(LProjectSettingsLibrary::SetPacking(Editor, bPacked, bEncrypted));
        }
    }
    else
    {
        LUILibrary::Property("Startup Scene");
        LUILibrary::Tooltip("Startup Scene\nThe scene the game starts in, and the editor opens; File \xE2\x86\x92 Set as Startup Scene picks the open one.");
        DrawProjectAsset("StartupScene", EProjectField::StartupScene, File.StartupScene, EUIIcon::Map);
        LUILibrary::Property("Input Actions");
        LUILibrary::Tooltip("Input Actions\nThe input file with the player's actions, which are there when the game starts.");
        DrawProjectAsset("InputActions", EProjectField::InputActions, File.InputActions, EUIIcon::File);
        LUILibrary::Property("Game Settings");
        LUILibrary::Tooltip("Game Settings\nThe data file of the game's settings, which the game reads when it starts; edited below.");
        DrawProjectAsset("GameSettings", EProjectField::GameSettings, File.GameSettings, EUIIcon::File);
    }
    LUILibrary::EndProperties();
    if (!bGeneral)
    {
        DrawSharedScenes(File);
        DrawGameSettings(File);
    }
}

void WProjectSettingsPanelWidget::DrawSharedScenes(const FProjectFileView& File)
{
    LUILibrary::Heading("Scenes in the Zip");
    LUILibrary::Text(File.bEveryScene ? "Every scene goes in, new ones too." : "Only the ticked scenes go in, with what they use.", EUITone::Faint);
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Scene")};
    if (!LUILibrary::BeginTable("SharedScenes", Columns, LUILibrary::GetTableHeight(LMathLibrary::Min(File.SharedScenes.Num(), 8), false), false))
    {
        return;
    }
    for (const FAssetChoiceView& Scene : File.SharedScenes)
    {
        const MUIIdScope Scope(Scene.Path);
        const MUIDisabledScope Disabled(Scene.bLocked);
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        bool bShared = Scene.bChosen;
        if (LUILibrary::Checkbox(Scene.Label, bShared))
        {
            WMenuListWidget::Notify(LProjectSettingsLibrary::SetSharedScene(Editor, Scene.Id, bShared));
        }
        LUILibrary::Tooltip(Scene.Path);
    }
    LUILibrary::EndTable();
}

void WProjectSettingsPanelWidget::DrawGameSettings(const FProjectFileView& File)
{
    // Without a file, one button for each struct of game settings the game registered
    LUILibrary::Heading("Game Settings");
    if (!File.CreatableSettings.IsEmpty())
    {
        LUILibrary::Text("The project names no game settings file.", EUITone::Faint);
        for (int32 Index = 0; Index < File.CreatableSettings.Num(); ++Index)
        {
            if (LUILibrary::Button(FString::Format("Create {}##CreateSettings{}", File.CreatableSettings[Index], Index),
                    EUIButton::Secondary, EUIIcon::Plus))
            {
                WMenuListWidget::Notify(LProjectSettingsLibrary::CreateGameSettings(Data, Editor, Index));
            }
            LUILibrary::Tooltip(FString::Format("Create {}\nWrites a game settings file with default values and makes the project use it.", File.CreatableSettings[Index]));
        }
        return;
    }
    const FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    const TResult<void> Result = LProjectSettingsLibrary::EditGameSettings(Data, Editor, LUILibrary::IsFieldChanging(),
        [&Context](const FStructInfo& Struct, void* Object)
    {
        return WPropertyGridWidget::Draw("GameSettings", Struct, Object, Context);
    });
    if (Result.IsError())
    {
        LUILibrary::TextWrapped(Result.GetError().Message, EUITone::Faint);
    }
}

void WProjectSettingsPanelWidget::DrawProjectText(FStringView Label, EProjectField Field, FStringView Value)
{
    LUILibrary::Property(Label);
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
    FString Text(Value);
    if (LUILibrary::ValueField(Label, Text) == EUIFieldEvent::Submitted && Text != Value)
    {
        WMenuListWidget::Notify(LProjectSettingsLibrary::SetProjectField(Editor, Field, Text));
    }
}

void WProjectSettingsPanelWidget::DrawProjectAsset(FStringView Id, EProjectField Field, const FPropertyPickerView& Asset, FUIIcon Icon)
{
    const TFunction<FPropertyPickerView()> GetAssets = [this, Field]()
    {
        return LProjectSettingsLibrary::DescribeProjectAssets(Editor, Field);
    };
    const TOptional<FAssetId> Picked = WAssetPickerWidget::Draw(
        Id, Asset, GetAssets, Icon, LUILibrary::GetStyle().Colors.TextMuted, LMathLibrary::Min(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(280.0f)),
        &Editor.GetApplication().GetSubsystem<MAssetRegistry>(), LProjectSettingsLibrary::GetAssetType(Field));
    if (Picked.IsSet())
    {
        WMenuListWidget::Notify(LProjectSettingsLibrary::SetProjectAsset(Data, Editor, Field, Picked.GetValue()));
    }
}

void WProjectSettingsPanelWidget::DrawShortcuts()
{
    LUILibrary::TextInFont("Click a command's keys, then press new ones: Esc cancels, Backspace takes them away. Your keys go "
                    "to your own settings file, as keys.<command> settings.",
        EUIFont::Small, EUITone::Faint);
    DrawShortcutTable(LProjectSettingsLibrary::GetShortcutRows(Data, Editor), 0.0f);
}

void WProjectSettingsPanelWidget::DrawShortcutTable(const TArray<FShortcutRowView>& Rows, float Height)
{
    // Recording: the next keys go to the command, and they run no command meanwhile
    if (LProjectSettingsLibrary::IsRecording(Data))
    {
        LUILibrary::HoldShortcuts();
        WMenuListWidget::Notify(LProjectSettingsLibrary::TakeKeys(Data, Editor, LUILibrary::TakePressedShortcut()));
    }
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Command"), FUIColumn::Fixed("Keys", 150.0f), FUIColumn::Fixed("", 28.0f)};
    if (!LUILibrary::BeginTable("Shortcuts", Columns, Height, true))
    {
        return;
    }
    for (const FShortcutRowView& Row : Rows)
    {
        const MUIIdScope Scope(Row.Id);
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        LUILibrary::Text(Row.Title);
        LUILibrary::Tooltip(FString::Format("{}\nIts name for the command bar and scripts", Row.Id));
        LUILibrary::SameLine(6.0f);
        LUILibrary::TextInFont(Row.Category, EUIFont::Small, EUITone::Faint);
        LUILibrary::TableColumn();

        // The keys, as a button that records new ones; shared keys show as a warning
        if (LUILibrary::Button(FString::Format("{}##Keys.{}", Row.KeysLabel, Row.Id),
                Row.bRecording ? EUIButton::Primary : (Row.bConflict ? EUIButton::Danger : EUIButton::Secondary)))
        {
            LProjectSettingsLibrary::ToggleRecording(Data, Row.Id);
            LUILibrary::HoldShortcuts();
        }
        if (Row.bConflict)
        {
            LUILibrary::Tooltip(Row.ConflictTooltip);
        }
        LUILibrary::TableColumn();
        if (Row.bCanReset && LUILibrary::IconButton(EUIIcon::RotateCcw, Row.ResetTooltip))
        {
            WMenuListWidget::Notify(LProjectSettingsLibrary::ResetKeys(Editor, Row.Id));
        }
    }
    LUILibrary::EndTable();
}
