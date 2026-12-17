#include "ProjectSettingsPanel/Library/FProjectSettings.h"
#include "ProjectSettingsPanel/Library/FProjectSettingsSteps.h"

#include "Application/MApplication.h"
#include "Commands/MCommands.h"
#include "MEditor.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "Settings/MSettings.h"
#include "UI/MUIContext.h"

void FProjectSettings::RegisterCommands(MEditorTool& Tool, FProjectSettingsData& Data, MEditor& Editor)
{
    FCommandDesc Open = FCommandDesc("settings.open", "Settings\xE2\x80\xA6");
    Open.Category = "Edit";
    Open.Description = "Opens Settings on a section, such as --section=Rendering or "
                       "--section=\"Keyboard Shortcuts\".";
    Open.Shortcut = "Ctrl ,";
    Open.Inputs = {FCommandInput::MakeOptional("section", "text", "The section to show; left out, General"),
        FCommandInput::MakeOptional("search", "text", "Shows only the settings with this in their name")};
    Open.Run = [&Data, &Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        Show(Data, Editor, Arguments.GetArgumentOr("section", "General"));
        SetSearch(Data, Arguments.GetArgumentOr("search", ""));
        return FCommandResult();
    };
    Tool.RegisterCommand(MoveTemp(Open));
}

void FProjectSettings::Show(FProjectSettingsData& Data, MEditor& Editor, FStringView Section)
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

TArray<FString> FProjectSettings::GetTargets(MEditor& Editor)
{
    return {FString("Project"), FProjectSettingsSteps::GetLayerLabel(Editor, ESettingLayer::Platform), FString("User")};
}

TArray<FString> FProjectSettings::GetTargetTooltips()
{
    return {FString("Config/Project.toml: the whole team shares it"), FString("Config/Platforms: this platform only"),
        FString("Your own file, on this machine only")};
}

TArray<FSettingsSectionView> FProjectSettings::GetSections(const FProjectSettingsData& Data, MEditor& Editor)
{
    // The project file first, then each section of settings; the sections of preferences last
    TArray<FSettingsSectionView> Sections;
    Sections.Add(FSettingsSectionView("General", "Project", EUIIcon::Settings));
    Sections.Add(FSettingsSectionView("Scenes & Startup", "Project", EUIIcon::Settings));
    TArray<FString> ProjectSections;
    TArray<FString> PreferenceSections;
    for (const FSettingInfo& Info : Editor.GetApplication().GetSubsystem<MSettings>().GetSettings())
    {
        (Info.bPreference ? PreferenceSections : ProjectSections).AddUnique(FProjectSettingsSteps::GetSectionOf(Info));
    }
    ProjectSections.Sort();
    PreferenceSections.Sort();
    for (const FString& Name : ProjectSections)
    {
        Sections.Add(FSettingsSectionView(Name, "Project", EUIIcon::Settings));
    }
    for (const FString& Name : PreferenceSections)
    {
        const EUIIcon Icon = Name == MEditor::ShortcutsSection ? EUIIcon::Terminal : EUIIcon::Moon;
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

void FProjectSettings::ChooseSection(FProjectSettingsData& Data, FStringView Name)
{
    Data.Section = FString(Name);
    Data.Search.Clear();
}

ESettingsPage FProjectSettings::GetPage(const FProjectSettingsData& Data)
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

FString FProjectSettings::GetHeading(const FProjectSettingsData& Data)
{
    return Data.Search.IsEmpty() ? Data.Section : FString::Format("Settings that match \"{}\"", Data.Search);
}

FString FProjectSettings::DescribeTarget(const FProjectSettingsData& Data, MEditor& Editor, const TArray<FSettingsSectionView>& Sections)
{
    const FSettingsSectionView* const Shown = Sections.FindByPredicate([](const FSettingsSectionView& Section)
    {
        return Section.bSelected;
    });
    const ESettingLayer Target = Shown != nullptr && Shown->bPreference ? ESettingLayer::User : Data.Target;
    const FString& File = Editor.GetApplication().GetSubsystem<MSettings>().GetFile(Target);
    return File.IsEmpty() ? FString::Format("Changes go to the {} layer for this run only: it has no file",
                                FProjectSettingsSteps::GetLayerLabel(Editor, Target))
                          : FString::Format("Changes go to {}", File);
}

TArray<FSettingRowView> FProjectSettings::GetSettingRows(const FProjectSettingsData& Data, MEditor& Editor)
{
    TArray<FSettingRowView> Rows;
    for (const FSettingInfo& Info : Editor.GetApplication().GetSubsystem<MSettings>().GetSettings())
    {
        if (!FProjectSettingsSteps::IsListed(Data, Info))
        {
            continue;
        }
        const ESettingLayer Target = Info.bPreference ? ESettingLayer::User : Data.Target;
        FSettingRowView Row;
        Row.Name = Info.Name;
        Row.DisplayName = FProjectSettingsSteps::GetDisplayName(Info.Name);
        Row.Tooltip = FString::Format("{}\n{}", Info.Name, Info.Description);
        Row.bChanged = Info.Source != ESettingLayer::Default;
        Row.bReadOnly = Info.bReadOnly;
        FProjectSettingsSteps::SetField(Row, Info);
        Row.LayerLabel = FProjectSettingsSteps::GetLayerLabel(Editor, Info.Source);
        Row.LayerTone = FProjectSettingsSteps::GetLayerTone(Info.Source);
        Row.bCheat = Info.bCheat;
        Row.bCanReset = Info.LayerValues.Num() > static_cast<int32>(Target) && Info.LayerValues[static_cast<int32>(Target)].IsSet();
        Row.ResetTooltip = FString::Format("Take the value out of the {} layer", FProjectSettingsSteps::GetLayerLabel(Editor, Target));
        Row.bUnfolded = Data.Unfolded.Contains(Info.Name);
        if (Row.bUnfolded)
        {
            FProjectSettingsSteps::AddLayers(Row, Editor, Info);
        }
        Rows.Add(MoveTemp(Row));
    }
    return Rows;
}

FStringView FProjectSettings::GetNoRowsText(const FProjectSettingsData& Data)
{
    return Data.bModifiedOnly ? FStringView("No value here differs from its default.") : FStringView("No setting matches.");
}

TResult<FString> FProjectSettings::SetValue(const FProjectSettingsData& Data, MEditor& Editor, FStringView Name, FStringView Text)
{
    ENGINE_RETURN_IF_ERROR(Editor.GetApplication().SetSetting(Name, Text, FProjectSettingsSteps::GetTarget(Data, Editor, Name)));
    return FString();
}

TResult<FString> FProjectSettings::SetOn(const FProjectSettingsData& Data, MEditor& Editor, const FSettingRowView& Row, bool bOn)
{
    return SetValue(Data, Editor, Row.Name, bOn ? "true" : "false");
}

TResult<FString> FProjectSettings::SetChoice(const FProjectSettingsData& Data, MEditor& Editor, const FSettingRowView& Row, int32 Choice)
{
    if (Choice < 0 || Choice >= Row.Choices.Num())
    {
        return FString();
    }
    return SetValue(Data, Editor, Row.Name, Row.Choices[Choice]);
}

TResult<void> FProjectSettings::CheckText(MEditor& Editor, const FSettingRowView& Row, FStringView Text)
{
    return Editor.GetApplication().GetSubsystem<MSettings>().CheckValue(Row.Name, Text);
}

TResult<FString> FProjectSettings::SetText(const FProjectSettingsData& Data, MEditor& Editor, const FSettingRowView& Row, FStringView Text)
{
    return SetValue(Data, Editor, Row.Name, Text);
}

TResult<FString> FProjectSettings::Reset(const FProjectSettingsData& Data, MEditor& Editor, FStringView Name)
{
    ENGINE_RETURN_IF_ERROR(Editor.GetApplication().ResetSetting(Name, FProjectSettingsSteps::GetTarget(Data, Editor, Name)));
    return FString();
}

void FProjectSettings::ToggleUnfolded(FProjectSettingsData& Data, FStringView Name)
{
    if (Data.Unfolded.Remove(FString(Name)) == 0)
    {
        Data.Unfolded.Add(FString(Name));
    }
}

TArray<FShortcutRowView> FProjectSettings::GetShortcutRows(const FProjectSettingsData& Data, MEditor& Editor)
{
    // Which commands share keys, to warn about them
    MSettings& Settings = Editor.GetApplication().GetSubsystem<MSettings>();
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
        const bool bMatches = Data.Search.IsEmpty()
            || Command.Title.Contains(Data.Search, ECaseSensitivity::Insensitive)
            || Command.Id.Contains(Data.Search, ECaseSensitivity::Insensitive)
            || Command.Shortcut.Contains(Data.Search, ECaseSensitivity::Insensitive);
        if (!bMatches || (Data.bModifiedOnly && Info->Source == ESettingLayer::Default))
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

void FProjectSettings::ToggleRecording(FProjectSettingsData& Data, FStringView Id)
{
    Data.RecordingFor = Data.RecordingFor == Id ? FString() : FString(Id);
}

TResult<FString> FProjectSettings::TakeKeys(FProjectSettingsData& Data, MEditor& Editor, FStringView Pressed)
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

TResult<FString> FProjectSettings::ResetKeys(MEditor& Editor, FStringView Id)
{
    ENGINE_RETURN_IF_ERROR(Editor.GetApplication().ResetSetting(FString::Format("keys.{}", Id), ESettingLayer::User));
    return FString();
}
