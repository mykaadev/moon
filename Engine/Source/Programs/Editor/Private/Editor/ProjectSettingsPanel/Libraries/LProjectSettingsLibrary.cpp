#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsLibrary.h"
#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsStepsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Objects/MUIContext.h"

void LProjectSettingsLibrary::RegisterCommands(MEditorTool& Tool, FProjectSettingsData& Data, MEditor& Editor)
{
    FCommandDesc Open = FCommandDesc("settings.open", "Settings");
    Open.Category = "Edit";
    Open.Description = "Opens the settings of the project and of the editor.";
    Open.Shortcut = "Ctrl ,";
    Open.Inputs = {FCommandInput::MakeOptional("section", "text", "The section to show; left out, General"),
        FCommandInput::MakeOptional("search", "text", "Shows only the settings with this in their name")};
    Open.Run = [&Data, &Editor](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        Show(Data, Editor, Arguments.GetArgumentOr("section", "General"));
        SetSearch(Data, Arguments.GetArgumentOr("search", ""));
        return FCommandResult();
    };
    Tool.RegisterCommand(MoveTemp(Open));
}

void LProjectSettingsLibrary::Show(FProjectSettingsData& Data, MEditor& Editor, FStringView Section)
{
    // "Keyboard Shortcuts", "keyboard" and "\"Scenes & Startup\"" all find their section
    const FString Wanted = FString(Section).Replace("\"", "").Replace(" ", "");
    for (const FSettingsSectionView& Candidate : GetSections(Data, Editor))
    {
        if (!Wanted.IsEmpty() && Candidate.Name.Replace(" ", "").StartsWith(Wanted, ECaseSensitivity::Insensitive))
        {
            Data.Section = Candidate.Name;
            break;
        }
    }
    Data.Search.Clear();
    Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::ProjectSettings);
}

TArray<FSettingsSectionView> LProjectSettingsLibrary::GetSections(const FProjectSettingsData& Data, MEditor& Editor)
{
    // The project file first, then each section of settings; the sections of preferences last
    TArray<FSettingsSectionView> Sections;
    Sections.Add(FSettingsSectionView("General", "Project", EUIIcon::Settings));
    Sections.Add(FSettingsSectionView("Scenes & Startup", "Project", EUIIcon::Settings));
    TArray<FString> ProjectSections;
    TArray<FString> PreferenceSections;
    for (const FSettingInfo& Info : Editor.GetApplication().GetSubsystem<MSettingRegistry>().GetSettings())
    {
        (Info.bPreference ? PreferenceSections : ProjectSections).AddUnique(LProjectSettingsStepsLibrary::GetSectionOf(Info));
    }
    ProjectSections.Sort();
    PreferenceSections.Sort();
    for (const FString& Name : ProjectSections)
    {
        Sections.Add(FSettingsSectionView(Name, "Project", EUIIcon::Settings));
    }
    for (const FString& Name : PreferenceSections)
    {
        const FUIIcon Icon = Name == MEditor::ShortcutsSection ? EUIIcon::Terminal : EUIIcon::Moon;
        FSettingsSectionView Preferences = FSettingsSectionView(Name, "Editor", Icon);
        Preferences.bPreference = true;
        Sections.Add(MoveTemp(Preferences));
    }
    for (FSettingsSectionView& Section : Sections)
    {
        Section.bSelected = Data.Search.IsEmpty() && Section.Name == Data.Section;
    }
    return Sections;
}

void LProjectSettingsLibrary::ChooseSection(FProjectSettingsData& Data, FStringView Name)
{
    Data.Section = FString(Name);
    Data.Search.Clear();
}

ESettingsPage LProjectSettingsLibrary::GetPage(const FProjectSettingsData& Data)
{
    if (!Data.Search.IsEmpty())
    {
        return ESettingsPage::Settings;
    }
    if (Data.Section == "General")
    {
        return ESettingsPage::General;
    }
    if (Data.Section == "Scenes & Startup")
    {
        return ESettingsPage::MapsStartup;
    }
    return Data.Section == MEditor::ShortcutsSection ? ESettingsPage::Shortcuts : ESettingsPage::Settings;
}

FString LProjectSettingsLibrary::GetHeading(const FProjectSettingsData& Data)
{
    return Data.Search.IsEmpty() ? Data.Section : FString::Format("Settings that match \"{}\"", Data.Search);
}

TArray<FSettingRowView> LProjectSettingsLibrary::GetSettingRows(const FProjectSettingsData& Data, MEditor& Editor, TArray<FString>& OutAdvanced)
{
    // A search goes through every section, so each has its name over its settings
    const bool bSearching = !Data.Search.IsEmpty();
    TArray<FSettingInfo> Infos = Editor.GetApplication().GetSubsystem<MSettingRegistry>().GetSettings();
    Infos.Sort([bSearching](const FSettingInfo& A, const FSettingInfo& B)
    {
        const FString SectionA = bSearching ? LProjectSettingsStepsLibrary::GetSectionOf(A) : FString();
        const FString SectionB = bSearching ? LProjectSettingsStepsLibrary::GetSectionOf(B) : FString();
        return SectionA != SectionB ? SectionA < SectionB : A.Order < B.Order;
    });
    TArray<FSettingRowView> Rows;
    TArray<FSettingRowView> AdvancedRows;
    FString Heading;
    for (const FSettingInfo& Info : Infos)
    {
        if (!LProjectSettingsStepsLibrary::IsListed(Data, Info))
        {
            continue;
        }
        const ESettingLayer Target = Info.bPreference ? ESettingLayer::User : ESettingLayer::Project;
        FSettingRowView Row;
        Row.Name = Info.Name;
        Row.DisplayName = LProjectSettingsStepsLibrary::GetDisplayName(Info.Name);
        if (Info.bAdvanced && !bSearching)
        {
            OutAdvanced.Add(Row.DisplayName);
            if (!IsOpened(Data))
            {
                continue;
            }
        }
        if (const FString Section = LProjectSettingsStepsLibrary::GetSectionOf(Info); bSearching && Section != Heading)
        {
            Heading = Section;
            Row.Heading = Section;
        }
        Row.Tooltip = FString::Format("{}\n{}\nDefault: {}{}", Info.Name, Info.Description,
            Info.DefaultValue.IsEmpty() ? FString("empty") : Info.DefaultValue,
            Info.bReadOnly ? "\nRead once at the start, so a change shows with the next one." : "");
        Row.bChanged = Info.Source != ESettingLayer::Default;
        Row.bReadOnly = Info.bReadOnly;
        LProjectSettingsStepsLibrary::SetField(Row, Info);
        if (Info.Source != ESettingLayer::Default && Info.Source != Target)
        {
            // Something else decides, so what is set here may do nothing
            Row.LayerLabel = LProjectSettingsStepsLibrary::GetLayerLabel(Editor, Info.Source);
            Row.LayerTone = LProjectSettingsStepsLibrary::GetLayerTone(Info.Source);
        }
        Row.bCheat = Info.bCheat;
        Row.bCanReset = Info.LayerValues.Num() > static_cast<int32>(Target) && Info.LayerValues[static_cast<int32>(Target)].IsSet();
        Row.ResetTooltip = FString::Format("Take the value out of the {} layer", LProjectSettingsStepsLibrary::GetLayerLabel(Editor, Target));
        Row.bHasLayers = Info.Source != ESettingLayer::Default;
        Row.bUnfolded = Row.bHasLayers && Data.Unfolded.Contains(Info.Name);
        if (Row.bUnfolded)
        {
            LProjectSettingsStepsLibrary::AddLayers(Row, Editor, Info);
        }
        (Info.bAdvanced && !bSearching ? AdvancedRows : Rows).Add(MoveTemp(Row));
    }
    Rows.Append(MoveTemp(AdvancedRows));
    return Rows;
}

void LProjectSettingsLibrary::ToggleOpened(FProjectSettingsData& Data)
{
    if (Data.OpenedSections.Remove(Data.Section) == 0)
    {
        Data.OpenedSections.Add(Data.Section);
    }
}

FStringView LProjectSettingsLibrary::GetNoRowsText()
{
    return "No setting matches.";
}

TResult<FString> LProjectSettingsLibrary::SetValue(MEditor& Editor, FStringView Name, FStringView Text)
{
    ENGINE_RETURN_IF_ERROR(Editor.GetApplication().SetSetting(Name, Text, LProjectSettingsStepsLibrary::GetTarget(Editor, Name)));
    return FString();
}

TResult<FString> LProjectSettingsLibrary::SetOn(MEditor& Editor, const FSettingRowView& Row, bool bOn)
{
    return SetValue(Editor, Row.Name, bOn ? "true" : "false");
}

TResult<FString> LProjectSettingsLibrary::SetChoice(MEditor& Editor, const FSettingRowView& Row, int32 Choice)
{
    if (Choice < 0 || Choice >= Row.Choices.Num())
    {
        return FString();
    }
    return SetValue(Editor, Row.Name, Row.Choices[Choice]);
}

float LProjectSettingsLibrary::GetNumber(const FProjectSettingsData& Data, const FSettingRowView& Row)
{
    return Data.DraggedSetting == Row.Name ? Data.DraggedValue : Row.Number;
}

void LProjectSettingsLibrary::DragNumber(FProjectSettingsData& Data, const FSettingRowView& Row, float Value)
{
    Data.DraggedSetting = Row.Name;
    Data.DraggedValue = Value;
}

TResult<FString> LProjectSettingsLibrary::DropNumber(FProjectSettingsData& Data, MEditor& Editor, const FSettingRowView& Row, bool bHeld)
{
    // Its file is written once, not in each frame of a drag
    if (Data.DraggedSetting != Row.Name || bHeld)
    {
        return FString();
    }
    const float Value = Data.DraggedValue;
    Data.DraggedSetting.Clear();
    if (Value == Row.Number)
    {
        return FString();
    }
    return SetValue(Editor, Row.Name, Row.Field == ESettingField::Integer ? FString::Format("{}", static_cast<int32>(Value)) : FString::Format("{}", Value));
}

TResult<void> LProjectSettingsLibrary::CheckText(MEditor& Editor, const FSettingRowView& Row, FStringView Text)
{
    return Editor.GetApplication().GetSubsystem<MSettingRegistry>().CheckValue(Row.Name, Text);
}

TResult<FString> LProjectSettingsLibrary::SetText(MEditor& Editor, const FSettingRowView& Row, FStringView Text)
{
    return SetValue(Editor, Row.Name, Text);
}

TResult<FString> LProjectSettingsLibrary::Reset(MEditor& Editor, FStringView Name)
{
    ENGINE_RETURN_IF_ERROR(Editor.GetApplication().ResetSetting(Name, LProjectSettingsStepsLibrary::GetTarget(Editor, Name)));
    return FString();
}

void LProjectSettingsLibrary::ToggleUnfolded(FProjectSettingsData& Data, FStringView Name)
{
    if (Data.Unfolded.Remove(FString(Name)) == 0)
    {
        Data.Unfolded.Add(FString(Name));
    }
}

TArray<FShortcutRowView> LProjectSettingsLibrary::GetShortcutRows(const FProjectSettingsData& Data, MEditor& Editor)
{
    // Which commands share keys, to warn about them
    MSettingRegistry& Settings = Editor.GetApplication().GetSubsystem<MSettingRegistry>();
    TMap<FString, TArray<FString>> ByKeys;
    for (const FCommandDesc& Command : Editor.GetCommands().GetCommands())
    {
        if (!Command.Shortcut.IsEmpty())
        {
            ByKeys.FindOrAdd(Command.Shortcut).Add(Command.Title);
        }
    }
    TArray<FShortcutRowView> Rows;
    for (const FCommandDesc& Command : Editor.GetCommands().GetCommands())
    {
        const TOptional<FSettingInfo> Info = Settings.FindSetting(FString::Format("keys.{}", Command.Id));
        if (!Info.IsSet())
        {
            continue;
        }
        if (!LTextSearchLibrary::Matches(Data.Search, {Command.Title, Command.Id, Command.Shortcut}))
        {
            continue;
        }
        const bool bRecording = Data.RecordingFor == Command.Id;
        const TArray<FString>* const Sharing = ByKeys.Find(Command.Shortcut);
        FShortcutRowView Row;
        Row.Id = Command.Id;
        Row.Title = Command.Title;
        Row.Category = Command.Category;
        Row.KeysLabel = bRecording ? FString("Press keys\xE2\x80\xA6")
                                   : (Command.Shortcut.IsEmpty() ? FString("\xE2\x80\x94") : Command.Shortcut);
        Row.bRecording = bRecording;
        Row.bConflict = Sharing != nullptr && Sharing->Num() > 1;
        Row.ConflictTooltip = Row.bConflict ? FString::Format("These keys also run: {}", FString::Join(*Sharing, ", ")) : FString();
        Row.bCanReset = Info->Source != ESettingLayer::Default;
        Row.ResetTooltip = FString::Format("Back to {}", Info->DefaultValue.IsEmpty() ? FString("no keys") : Info->DefaultValue);
        Rows.Add(MoveTemp(Row));
    }
    return Rows;
}

void LProjectSettingsLibrary::ToggleRecording(FProjectSettingsData& Data, FStringView Id)
{
    Data.RecordingFor = Data.RecordingFor == Id ? FString() : FString(Id);
}

TResult<FString> LProjectSettingsLibrary::TakeKeys(FProjectSettingsData& Data, MEditor& Editor, FStringView Pressed)
{
    if (Data.RecordingFor.IsEmpty() || Pressed.IsEmpty())
    {
        return FString();
    }
    const FString Command = MoveTemp(Data.RecordingFor);
    Data.RecordingFor.Clear();
    if (Pressed == "Esc")
    {
        return FString();
    }
    const FStringView Keys = Pressed == "Backspace" ? FStringView() : Pressed;
    ENGINE_RETURN_IF_ERROR(Editor.GetApplication().SetSetting(FString::Format("keys.{}", Command), Keys, ESettingLayer::User));
    return FString();
}

TResult<FString> LProjectSettingsLibrary::ResetKeys(MEditor& Editor, FStringView Id)
{
    ENGINE_RETURN_IF_ERROR(Editor.GetApplication().ResetSetting(FString::Format("keys.{}", Id), ESettingLayer::User));
    return FString();
}
