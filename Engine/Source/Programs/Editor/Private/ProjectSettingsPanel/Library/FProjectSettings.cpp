#include "ProjectSettingsPanel/Library/FProjectSettings.h"

#include "Application/MApplication.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/Library/FAssetTypes.h"
#include "Assets/MAssetManager.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommands.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Projects/Library/FProjects.h"
#include "Reflection/Library/FPropertyText.h"
#include "Settings/MSettings.h"
#include "UI/MUIContext.h"

// The steps the public functions share
class FProjectSettingsSteps final
{
public: // Functions
    FProjectSettingsSteps() = delete;

    /** The section that the setting named Name belongs to: r is Rendering, p is Physics, ui is Appearance */
    [[nodiscard]] static FString GetSectionOf(FStringView Name)
    {
        const int32 Dot = Name.Find(".");
        const FStringView Area = Dot == IndexNone ? Name : Name.Left(Dot);
        struct FKnownArea
        {
            FStringView Area;
            FStringView Section;
        };
        static constexpr FKnownArea KnownAreas[] = {{"r", "Rendering"}, {"p", "Physics"}, {"log", "Logging"}, {"input", "Input"}, {"ui", "Appearance"}, {"editor", "Editor"}, {"keys", "Keyboard Shortcuts"}};
        for (const FKnownArea& Known : KnownAreas)
        {
            if (Area.Equals(Known.Area, ECaseSensitivity::Insensitive))
            {
                return FString(Known.Section);
            }
        }

        // Another area is its name with a capital first letter, such as Audio for audio
        FString Section(Area);
        if (!Section.IsEmpty() && Section[0] >= 'a' && Section[0] <= 'z')
        {
            Section = FString::Format("{}{}", static_cast<char>(Section[0] - 'a' + 'A'), Section.Mid(1));
        }
        return Section;
    }

    /** True for the sections of Editor Preferences, which always go to the user's own file */
    [[nodiscard]] static bool IsPreference(FStringView Section) { return Section == "Appearance" || Section == "Editor"; }

    /** The name of a setting for people: "p.FixedStepRate" is "Fixed Step Rate"; "MoonMiner.Cheats.Seed" is "Cheats · Seed" */
    [[nodiscard]] static FString GetDisplayName(FStringView Name)
    {
        const int32 Dot = Name.Find(".");
        const FString Rest(Dot == IndexNone ? Name : Name.Mid(Dot + 1));
        FString Spaced;
        for (int32 Index = 0; Index < Rest.Len(); ++Index)
        {
            const char Character = Rest[Index];
            if (Character == '.')
            {
                Spaced = FString::Format("{} \xC2\xB7 ", Spaced);
                continue;
            }
            const bool bWordStart = Index > 0 && Character >= 'A' && Character <= 'Z' && Rest[Index - 1] >= 'a' && Rest[Index - 1] <= 'z';
            Spaced = FString::Format("{}{}{}", Spaced, bWordStart ? " " : "", FStringView(&Character, 1));
        }
        return Spaced;
    }

    /** The name of Layer for people, such as "Project", or "Linux" for the platform's file */
    [[nodiscard]] static FString GetLayerLabel(MEditor& Editor, ESettingLayer Layer)
    {
        switch (Layer)
        {
        case ESettingLayer::Default:
            return FString("Default");
        case ESettingLayer::Project:
            return FString("Project");
        case ESettingLayer::Platform:
        {
            const FString& File = Editor.GetApplication().GetSettings().GetFile(ESettingLayer::Platform);
            return File.IsEmpty() ? FString("Platform") : FPath::GetBaseFileName(File);
        }
        case ESettingLayer::User:
            return FString("User");
        case ESettingLayer::CommandLine:
            return FString("Command line");
        case ESettingLayer::Console:
            return FString("Console");
        }
        return FString();
    }

    /** The tone of Layer's chip */
    [[nodiscard]] static EUITone GetLayerTone(ESettingLayer Layer)
    {
        switch (Layer)
        {
        case ESettingLayer::Default:
            return EUITone::Muted;
        case ESettingLayer::Project:
            return EUITone::Accent;
        case ESettingLayer::Platform:
            return EUITone::Normal;
        case ESettingLayer::User:
            return EUITone::Ok;
        case ESettingLayer::CommandLine:
        case ESettingLayer::Console:
            return EUITone::Prefab;
        }
        return EUITone::Muted;
    }

    /** The layer that changes to the setting Name go to */
    [[nodiscard]] static ESettingLayer GetTarget(const FProjectSettingsData& Data, FStringView Name)
    {
        if (IsPreference(GetSectionOf(Name)) || FStringView(Name).StartsWith("keys."))
        {
            return ESettingLayer::User;
        }
        return Data.TargetIndex == 0 ? ESettingLayer::Project : (Data.TargetIndex == 1 ? ESettingLayer::Platform : ESettingLayer::User);
    }

    /** Sets Name to Text in Layer and saves the layer's file; automated runs have no file and keep the change for this run only */
    [[nodiscard]] static FProjectSettings::FResult Write(MEditor& Editor, FStringView Name, FStringView Text, ESettingLayer Layer)
    {
        MSettings& Settings = Editor.GetApplication().GetSettings();
        if (const TResult<void> Set = Settings.SetValue(Name, Text, Layer); Set.IsError())
        {
            return {.Message = Set.GetError().Message, .bFailed = true};
        }
        const FString& File = Settings.GetFile(Layer);
        if (File.IsEmpty())
        {
            return {};
        }
        (void)FFileSystem::CreateDirectories(FPath::GetDirectory(File));
        if (const TResult<void> Saved = Settings.SaveFile(Layer); Saved.IsError())
        {
            return {.Message = Saved.GetError().Message, .bFailed = true};
        }
        return {};
    }

    /** Takes Name's value out of Layer and saves the layer's file */
    [[nodiscard]] static FProjectSettings::FResult Remove(MEditor& Editor, FStringView Name, ESettingLayer Layer)
    {
        MSettings& Settings = Editor.GetApplication().GetSettings();
        Settings.ResetValue(Name, Layer);
        if (!Settings.GetFile(Layer).IsEmpty())
        {
            if (const TResult<void> Saved = Settings.SaveFile(Layer); Saved.IsError())
            {
                return {.Message = Saved.GetError().Message, .bFailed = true};
            }
        }
        return {};
    }

    /** The text being typed for Key: the value itself while nothing is being edited */
    [[nodiscard]] static FString GetDraft(FProjectSettingsData& Data, FStringView Key, FStringView Value, bool bEditing)
    {
        FString& Draft = Data.Drafts.FindOrAdd(FString(Key));
        if (!bEditing || Draft.IsEmpty())
        {
            Draft = FString(Value);
        }
        return Draft;
    }

    /** The label of the asset Id in a project field's button, and the assets of Type to choose from */
    static void DescribeAsset(MEditor& Editor, FAssetId Id, EAssetType Type, FString& OutLabel, TArray<FAssetChoiceView>& OutChoices)
    {
        const MAssetRegistry& Registry = Editor.GetApplication().GetAssets().GetRegistry();
        const FAssetEntry* const Entry = Id.IsValid() ? Registry.Find(Id) : nullptr;
        OutLabel = !Id.IsValid() ? FString("None") : (Entry != nullptr ? FPath::GetFileName(Entry->SourcePath) : FString::Format("Missing \xC2\xB7 {}", Id.ToString().Left(8)));
        OutChoices.Add({.Id = FAssetId(), .Label = FString("None"), .bChosen = !Id.IsValid()});
        for (const FAssetEntry& Candidate : Registry.GetEntries())
        {
            if (Candidate.Type == Type)
            {
                OutChoices.Add({.Id = Candidate.Id, .Label = FPath::GetFileName(Candidate.SourcePath), .bChosen = Candidate.Id == Id});
            }
        }
    }

    /** Saves Project to the project file, with a line for people */
    [[nodiscard]] static FProjectSettings::FResult SaveProject(MEditor& Editor, const FProjectDescriptor& Project)
    {
        const FString File = Editor.GetProjectFile();
        if (const TResult<void> Saved = FProjects::SaveDescriptor(Project, File); Saved.IsError())
        {
            return {.Message = Saved.GetError().Message, .bFailed = true};
        }
        return {.Message = FString::Format("Saved {}. The game and the editor use it when they start.", FPath::GetFileName(File))};
    }
};

void FProjectSettings::RegisterCommands(FProjectSettingsData& Data, MEditor& Editor)
{
    Editor.GetCommands().Register({
        .Id = "settings.open",
        .Title = "Project Settings",
        .Category = "Edit",
        .Description = "Opens Project Settings and Editor Preferences, on a section such as --section=Rendering or --section=\"Keyboard Shortcuts\".",
        .Inputs = {{.Name = "section", .Type = "FString", .Description = "The section to show; left out, General"}},
        .Run = [&Data, &Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const FString* const Wanted = Arguments.Find("section");
            Show(Data, Editor, Wanted != nullptr ? FStringView(*Wanted) : FStringView("General"));
            return FCommandResult{};
        },
    });
}

void FProjectSettings::UnregisterCommands(MEditor& Editor)
{
    Editor.GetCommands().Unregister("settings.open");
}

void FProjectSettings::Show(FProjectSettingsData& Data, MEditor& Editor, FStringView Section)
{
    // "Keyboard Shortcuts", "keyboard" and "\"Maps & Startup\"" all find their section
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
    Editor.GetApplication().GetUI().FocusPanel(PanelId);
}

TArray<FString> FProjectSettings::GetTargets(MEditor& Editor)
{
    return {FString("Project"), FProjectSettingsSteps::GetLayerLabel(Editor, ESettingLayer::Platform), FString("User")};
}

TArray<FString> FProjectSettings::GetTargetTooltips()
{
    return {FString("Config/Project.toml: the whole team shares it"), FString("Config/Platforms: this platform only"), FString("Your own file, on this machine only")};
}

TArray<FSettingsSectionView> FProjectSettings::GetSections(const FProjectSettingsData& Data, MEditor& Editor)
{
    // The project file first, then one section for each area that has settings; the editor's own last
    TArray<FSettingsSectionView> Sections;
    Sections.Add({.Name = FString("General"), .Group = FString("Project"), .Icon = EUIIcon::Settings});
    Sections.Add({.Name = FString("Maps & Startup"), .Group = FString("Project"), .Icon = EUIIcon::Settings});
    TArray<FString> Areas;
    for (const FSettingInfo& Info : Editor.GetApplication().GetSettings().GetSettings())
    {
        const FString Name = FProjectSettingsSteps::GetSectionOf(Info.Name);
        if (!FProjectSettingsSteps::IsPreference(Name) && Name != "Keyboard Shortcuts")
        {
            Areas.AddUnique(Name);
        }
    }
    Areas.Sort();
    for (const FString& Area : Areas)
    {
        Sections.Add({.Name = Area, .Group = FString("Project"), .Icon = EUIIcon::Settings});
    }
    Sections.Add({.Name = FString("Appearance"), .Group = FString("Editor Preferences"), .Icon = EUIIcon::Moon});
    Sections.Add({.Name = FString("Editor"), .Group = FString("Editor Preferences"), .Icon = EUIIcon::Moon});
    Sections.Add({.Name = FString("Keyboard Shortcuts"), .Group = FString("Editor Preferences"), .Icon = EUIIcon::Terminal});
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
    if (Data.Section == "Maps & Startup")
    {
        return ESettingsPage::MapsStartup;
    }
    return Data.Section == "Keyboard Shortcuts" ? ESettingsPage::Shortcuts : ESettingsPage::Settings;
}

FString FProjectSettings::GetHeading(const FProjectSettingsData& Data)
{
    return Data.Search.IsEmpty() ? Data.Section : FString::Format("Settings that match \"{}\"", Data.Search);
}

FString FProjectSettings::DescribeTarget(const FProjectSettingsData& Data, MEditor& Editor)
{
    const ESettingLayer Target = Data.Search.IsEmpty() && FProjectSettingsSteps::IsPreference(Data.Section) ? ESettingLayer::User : FProjectSettingsSteps::GetTarget(Data, "");
    const FString& File = Editor.GetApplication().GetSettings().GetFile(Target);
    return File.IsEmpty() ? FString::Format("Changes go to the {} layer for this run only: it has no file", FProjectSettingsSteps::GetLayerLabel(Editor, Target)) : FString::Format("Changes go to {}", File);
}

TArray<FSettingRowView> FProjectSettings::GetSettingRows(FProjectSettingsData& Data, MEditor& Editor, bool bEditing)
{
    TArray<FSettingRowView> Rows;
    MSettings& Settings = Editor.GetApplication().GetSettings();
    for (const FSettingInfo& Info : Settings.GetSettings())
    {
        // The section's settings, or every match of the search; never the keys, which have their own page
        const FString Section = FProjectSettingsSteps::GetSectionOf(Info.Name);
        const bool bInArea = !Data.Search.IsEmpty() || Section == Data.Section;
        const bool bMatches = Data.Search.IsEmpty() || Info.Name.Contains(Data.Search, ECaseSensitivity::Insensitive) || Info.Description.Contains(Data.Search, ECaseSensitivity::Insensitive) || Section.Contains(Data.Search, ECaseSensitivity::Insensitive);
        if (!bInArea || !bMatches || Section == "Keyboard Shortcuts" || (Data.bModifiedOnly && Info.Source == ESettingLayer::Default))
        {
            continue;
        }
        const ESettingLayer Target = FProjectSettingsSteps::GetTarget(Data, Info.Name);
        FSettingRowView Row{.Name = Info.Name, .DisplayName = FProjectSettingsSteps::GetDisplayName(Info.Name), .Tooltip = FString::Format("{}\n{}", Info.Name, Info.Description)};
        Row.bChanged = Info.Source != ESettingLayer::Default;
        Row.bReadOnly = Info.bReadOnly;
        if (Info.Type == ESettingType::Bool)
        {
            Row.Field = ESettingField::Check;
            Row.bOn = Info.Value == "true";
        }
        else if (!Info.Options.IsEmpty() && Info.Options.Num() <= 4)
        {
            Row.Field = ESettingField::Choices;
            for (int32 Index = 0; Index < Info.Options.Num(); ++Index)
            {
                Row.Choices.Add(Info.Options[Index]);
                Row.Chosen = Info.Options[Index].Equals(Info.Value, ECaseSensitivity::Insensitive) ? Index : Row.Chosen;
            }
        }
        else
        {
            Row.Field = ESettingField::Text;
            Row.Text = FProjectSettingsSteps::GetDraft(Data, Info.Name, Info.Value, bEditing);
        }
        Row.LayerLabel = FProjectSettingsSteps::GetLayerLabel(Editor, Info.Source);
        Row.LayerTone = FProjectSettingsSteps::GetLayerTone(Info.Source);
        Row.bCheat = Info.bCheat;
        Row.bCanReset = Info.LayerValues.Num() > static_cast<int32>(Target) && Info.LayerValues[static_cast<int32>(Target)].IsSet();
        Row.ResetTooltip = FString::Format("Take the value out of the {} layer", FProjectSettingsSteps::GetLayerLabel(Editor, Target));
        Row.bUnfolded = Data.Unfolded.Contains(Info.Name);

        // Unfolded: each layer that has a value, the one in use bright, those under it faint
        if (Row.bUnfolded)
        {
            for (int32 Layer = 0; Layer < Info.LayerValues.Num(); ++Layer)
            {
                if (!Info.LayerValues[Layer].IsSet())
                {
                    continue;
                }
                const ESettingLayer Kind = static_cast<ESettingLayer>(Layer);
                const bool bInUse = Kind == Info.Source;
                const FString& File = Settings.GetFile(Kind);
                Row.Layers.Add({
                    .Label = FString::Format("   {}", FProjectSettingsSteps::GetLayerLabel(Editor, Kind)),
                    .Value = Info.LayerValues[Layer].GetValue(),
                    .Note = bInUse ? FString("in use") : (File.IsEmpty() ? FString("overridden") : FString::Format("overridden \xC2\xB7 {}", FPath::GetFileName(File))),
                    .bInUse = bInUse,
                });
            }
        }
        Rows.Add(MoveTemp(Row));
    }
    return Rows;
}

FStringView FProjectSettings::GetNoRowsText(const FProjectSettingsData& Data)
{
    return Data.bModifiedOnly ? FStringView("No value here differs from its default.") : FStringView("No setting matches.");
}

FProjectSettings::FResult FProjectSettings::SetValue(const FProjectSettingsData& Data, MEditor& Editor, FStringView Name, FStringView Text)
{
    return FProjectSettingsSteps::Write(Editor, Name, Text, FProjectSettingsSteps::GetTarget(Data, Name));
}

FProjectSettings::FResult FProjectSettings::SetOn(const FProjectSettingsData& Data, MEditor& Editor, const FSettingRowView& Row, bool bOn)
{
    return SetValue(Data, Editor, Row.Name, bOn ? "true" : "false");
}

FProjectSettings::FResult FProjectSettings::SetChoice(const FProjectSettingsData& Data, MEditor& Editor, const FSettingRowView& Row, int32 Choice)
{
    if (Choice < 0 || Choice >= Row.Choices.Num())
    {
        return {};
    }
    return SetValue(Data, Editor, Row.Name, Row.Choices[Choice]);
}

FProjectSettings::FResult FProjectSettings::TypeText(FProjectSettingsData& Data, MEditor& Editor, const FSettingRowView& Row, FStringView Text, bool bSubmitted)
{
    Data.Drafts.FindOrAdd(Row.Name) = FString(Text);
    const TOptional<FSettingInfo> Info = Editor.GetApplication().GetSettings().FindSetting(Row.Name);
    if (!bSubmitted || !Info.IsSet() || Info->Value == Text)
    {
        return {};
    }
    return SetValue(Data, Editor, Row.Name, Text);
}

FProjectSettings::FResult FProjectSettings::Reset(const FProjectSettingsData& Data, MEditor& Editor, FStringView Name)
{
    return FProjectSettingsSteps::Remove(Editor, Name, FProjectSettingsSteps::GetTarget(Data, Name));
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
    MSettings& Settings = Editor.GetApplication().GetSettings();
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
        const bool bMatches = Data.Search.IsEmpty() || Command.Title.Contains(Data.Search, ECaseSensitivity::Insensitive) || Command.Id.Contains(Data.Search, ECaseSensitivity::Insensitive) || Command.Shortcut.Contains(Data.Search, ECaseSensitivity::Insensitive);
        if (!bMatches || (Data.bModifiedOnly && Info->Source == ESettingLayer::Default))
        {
            continue;
        }
        const bool bRecording = Data.RecordingFor == Command.Id;
        const TArray<FString>* const Sharing = ByKeys.Find(Command.Shortcut);
        FShortcutRowView Row{.Id = Command.Id, .Title = Command.Title, .Category = Command.Category};
        Row.KeysLabel = bRecording ? FString("Press keys\xE2\x80\xA6") : (Command.Shortcut.IsEmpty() ? FString("\xE2\x80\x94") : Command.Shortcut);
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

FProjectSettings::FResult FProjectSettings::TakeKeys(FProjectSettingsData& Data, MEditor& Editor, FStringView Pressed)
{
    if (Data.RecordingFor.IsEmpty() || Pressed.IsEmpty())
    {
        return {};
    }
    const FString Command = MoveTemp(Data.RecordingFor);
    Data.RecordingFor.Clear();
    if (Pressed == "Esc")
    {
        return {};
    }
    return FProjectSettingsSteps::Write(Editor, FString::Format("keys.{}", Command), Pressed == "Backspace" ? FStringView() : Pressed, ESettingLayer::User);
}

FProjectSettings::FResult FProjectSettings::ResetKeys(MEditor& Editor, FStringView Id)
{
    return FProjectSettingsSteps::Remove(Editor, FString::Format("keys.{}", Id), ESettingLayer::User);
}

FProjectFileView FProjectSettings::GetProjectFile(FProjectSettingsData& Data, MEditor& Editor, bool bEditing)
{
    FProjectFileView View;
    const FString File = Editor.GetProjectFile();
    const TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(File);
    if (Loaded.IsError())
    {
        View.Error = Loaded.GetError().Message;
        return View;
    }
    View.SavedIn = FString::Format("Saved in {}", File);
    View.Name = Loaded->Name;
    View.Version = FProjectSettingsSteps::GetDraft(Data, "Project.Version", Loaded->Version, bEditing);
    View.Description = FProjectSettingsSteps::GetDraft(Data, "Project.Description", Loaded->Description, bEditing);
    FProjectSettingsSteps::DescribeAsset(Editor, Loaded->StartupScene, EAssetType::Scene, View.StartupSceneLabel, View.Scenes);
    FProjectSettingsSteps::DescribeAsset(Editor, Loaded->GameSettings, EAssetType::Data, View.GameSettingsLabel, View.DataFiles);
    for (const FStructInfo* const Struct : Loaded->GameSettings.IsValid() ? TArray<const FStructInfo*>() : Editor.GetApplication().GetComponentTypes().GetStructs())
    {
        View.CreatableSettings.Add(Struct->DisplayName);
    }
    return View;
}

FProjectSettings::FResult FProjectSettings::TypeProjectField(FProjectSettingsData& Data, MEditor& Editor, EProjectField Field, FStringView Text, bool bSubmitted)
{
    Data.Drafts.FindOrAdd(Field == EProjectField::Version ? FString("Project.Version") : FString("Project.Description")) = FString(Text);
    if (!bSubmitted)
    {
        return {};
    }
    TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(Editor.GetProjectFile());
    if (Loaded.IsError())
    {
        return {.Message = Loaded.GetError().Message, .bFailed = true};
    }
    FString& Value = Field == EProjectField::Version ? Loaded->Version : Loaded->Description;
    if (Value == Text)
    {
        return {};
    }
    Value = FString(Text);
    return FProjectSettingsSteps::SaveProject(Editor, Loaded.GetValue());
}

FProjectSettings::FResult FProjectSettings::SetProjectAsset(FProjectSettingsData& Data, MEditor& Editor, EProjectField Field, FAssetId Id)
{
    TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(Editor.GetProjectFile());
    if (Loaded.IsError())
    {
        return {.Message = Loaded.GetError().Message, .bFailed = true};
    }
    if (Field == EProjectField::StartupScene)
    {
        Loaded->StartupScene = Id;
        return FProjectSettingsSteps::SaveProject(Editor, Loaded.GetValue());
    }

    // The game settings take effect at once: the next Play reads the new file
    Loaded->GameSettings = Id;
    Editor.GetApplication().SetGameSettings(Id);
    Data.GameSettingsFile.Clear();
    return FProjectSettingsSteps::SaveProject(Editor, Loaded.GetValue());
}

FProjectSettings::FResult FProjectSettings::EditGameSettings(FProjectSettingsData& Data, MEditor& Editor, bool bEditing, const TFunction<bool(const FStructInfo& Struct, void* Object)>& DrawGrid)
{
    // The file the project names, read again when that changes
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(Editor.GetProjectFile());
    if (Project.IsError() || !Project->GameSettings.IsValid())
    {
        return {.Message = FString("The project names no game settings file."), .bFailed = true};
    }
    const TResult<FString> File = Editor.GetApplication().GetAssets().GetRegistry().FindSourcePath(Project->GameSettings, EAssetType::Data);
    if (File.IsError())
    {
        return {.Message = File.GetError().Message, .bFailed = true};
    }
    if (Data.GameSettingsFile != File.GetValue())
    {
        const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
        if (Text.IsError())
        {
            return {.Message = Text.GetError().Message, .bFailed = true};
        }
        Data.GameSettingsFile = File.GetValue();
        Data.GameSettingsText = Text.GetValue();
        Data.bGameSettingsChanged = false;
    }

    // Its one table names the struct
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    const TResult<TArray<FString>> Tables = FPropertyText::GetTableNames(Data.GameSettingsText);
    const FStructInfo* const Struct = Tables.IsOk() && Tables->Num() == 1 ? Types.FindStruct((*Tables)[0]) : nullptr;
    if (Struct == nullptr)
    {
        return {.Message = FString::Format("{} is not a file of game settings that the game registered: it needs one table, named as such a struct, such as [{}].", FPath::GetFileName(File.GetValue()), Types.GetStructs().IsEmpty() ? FString("ShipGameSettings") : MComponentRegistry::GetKey(*Types.GetStructs()[0])), .bFailed = true};
    }
    FResult Result;
    Struct->WithNew([&Data, &Result, &DrawGrid, Struct](void* Object)
        {
            if (const TResult<void> Read = FPropertyText::ReadDocument(*Struct, Object, Data.GameSettingsText, MComponentRegistry::GetKey(*Struct)); Read.IsError())
            {
                Result = {.Message = Read.GetError().Message, .bFailed = true};
                return;
            }
            if (DrawGrid(*Struct, Object))
            {
                Data.GameSettingsText = FPropertyText::WriteDocument(*Struct, Object, MComponentRegistry::GetKey(*Struct));
                Data.bGameSettingsChanged = true;
            } });

    // Saved once the field lets go, so a drag writes the file once
    if (Data.bGameSettingsChanged && !bEditing)
    {
        Data.bGameSettingsChanged = false;
        if (const TResult<void> Saved = FFileSystem::WriteTextFile(Data.GameSettingsFile, Data.GameSettingsText); Saved.IsError())
        {
            return {.Message = Saved.GetError().Message, .bFailed = true};
        }
    }
    return Result;
}

FProjectSettings::FResult FProjectSettings::CreateGameSettings(FProjectSettingsData& Data, MEditor& Editor, int32 Index)
{
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    if (!Types.GetStructs().IsValidIndex(Index))
    {
        return {};
    }
    const FStructInfo& Struct = *Types.GetStructs()[Index];
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(Editor.GetProjectFile());
    if (Project.IsError())
    {
        return {.Message = Project.GetError().Message, .bFailed = true};
    }

    // The file, with only its table: every value is its default
    const FString Folder = FPath::Combine(FPath::Combine(FPath::GetDirectory(Editor.GetProjectFile()), "Content"), "Settings");
    const FString File = FPath::Combine(Folder, FString::Format("{}.toml", Project->Name));
    if (FFileSystem::IsFile(File))
    {
        return {.Message = FString::Format("{} is there already. Pick it as the Game Settings, or move it away first.", File), .bFailed = true};
    }
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = EAssetType::Data;
    if (const TResult<void> Made = FFileSystem::CreateDirectories(Folder); Made.IsError())
    {
        return {.Message = Made.GetError().Message, .bFailed = true};
    }
    if (const TResult<void> Written = FFileSystem::WriteTextFile(File, FPropertyText::WriteDocument(Struct, Struct.Defaults, MComponentRegistry::GetKey(Struct))); Written.IsError())
    {
        return {.Message = Written.GetError().Message, .bFailed = true};
    }
    if (const TResult<void> Saved = FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(File)); Saved.IsError())
    {
        return {.Message = Saved.GetError().Message, .bFailed = true};
    }
    if (const TResult<void> Rescanned = Editor.GetApplication().GetAssets().RescanContent(); Rescanned.IsError())
    {
        return {.Message = Rescanned.GetError().Message, .bFailed = true};
    }
    return SetProjectAsset(Data, Editor, EProjectField::GameSettings, Meta.Id);
}
