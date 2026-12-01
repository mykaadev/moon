#include "ProjectSettingsPanel.h"

#include "Application/Application.h"
#include "AssetRegistry.h"
#include "AssetType.h"
#include "Assets/AssetManager.h"
#include "Commands.h"
#include "Editor.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "ProjectDescriptor.h"
#include "UI/UI.h"
#include "UI/UIContext.h"

// The id of the window
static constexpr FStringView ProjectSettingsPanelId = "Editor.ProjectSettings";

SProjectSettingsPanel::SProjectSettingsPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SProjectSettingsPanel::Start()
{
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(ProjectSettingsPanelId),
        .Title = "Project Settings",
        .Group = "Editor",
        .Icon = EUIIcon::Settings,
        .DefaultDock = EUIDock::Center,
        .bOpenByDefault = false,
        .Draw = [this]()
        {
            Draw();
        },
    });
    Editor.GetCommands().Register({
        .Id = "settings.open",
        .Title = "Project Settings",
        .Category = "Edit",
        .Description = "Opens Project Settings and Editor Preferences, on a section such as --section=Rendering or --section=\"Keyboard Shortcuts\".",
        .Inputs = {{.Name = "section", .Type = "FString", .Description = "The section to show; left out, General"}},
        .Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const FString* const Wanted = Arguments.Find("section");
            Show(Wanted != nullptr ? FStringView(*Wanted) : FStringView("General"));
            return FCommandResult{};
        },
    });
}

void SProjectSettingsPanel::Stop()
{
    Editor.GetCommands().Unregister("settings.open");
    Editor.GetApplication().GetUI().GetPanels().Unregister(ProjectSettingsPanelId);
}

void SProjectSettingsPanel::Show(FStringView InSection)
{
    // "Keyboard Shortcuts", "keyboard" and "\"Maps & Startup\"" all find their section
    const FString Wanted = FString(InSection).Replace("\"", "").Replace(" ", "");
    for (const FSection& Candidate : GatherSections())
    {
        const FString Name = Candidate.Name.Replace(" ", "");
        if (!Wanted.IsEmpty() && Name.StartsWith(Wanted, ECaseSensitivity::Insensitive))
        {
            Section = Candidate.Name;
            break;
        }
    }
    Search.Clear();
    Editor.GetApplication().GetUI().FocusPanel(ProjectSettingsPanelId);
}

FString SProjectSettingsPanel::GetSectionOf(FStringView Name)
{
    // The first part of the name is its area: r is Rendering, p is Physics, ui is Appearance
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
    return FString(Area);
}

TArray<SProjectSettingsPanel::FSection> SProjectSettingsPanel::GatherSections() const
{
    // The project file first, then one section for each area that has settings; the editor's own last
    TArray<FSection> Sections{{"General", "Project", ""}, {"Maps & Startup", "Project", ""}};
    TArray<FString> ProjectAreas;
    for (const FSettingInfo& Info : Editor.GetApplication().GetSettings().GetSettings())
    {
        const FString Name = GetSectionOf(Info.Name);
        if (Name != "Appearance" && Name != "Editor" && Name != "Keyboard Shortcuts")
        {
            ProjectAreas.AddUnique(Name);
        }
    }
    ProjectAreas.Sort();
    for (const FString& Area : ProjectAreas)
    {
        Sections.Add({Area, "Project", Area});
    }
    Sections.Add({"Appearance", "Editor Preferences", "Appearance"});
    Sections.Add({"Editor", "Editor Preferences", "Editor"});
    Sections.Add({"Keyboard Shortcuts", "Editor Preferences", ""});
    return Sections;
}

FString SProjectSettingsPanel::GetDisplayName(FStringView Name)
{
    // "p.FixedStepRate" is "Fixed Step Rate"; "MoonMiner.Cheats.Seed" is "Cheats · Seed"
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

FString SProjectSettingsPanel::GetLayerLabel(ESettingLayer Layer) const
{
    switch (Layer)
    {
    case ESettingLayer::Default:
        return FString("Default");
    case ESettingLayer::Project:
        return FString("Project");
    case ESettingLayer::Platform:
    {
        // The platform's file is named for it, such as Platforms/Linux.toml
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

EUITone SProjectSettingsPanel::GetLayerTone(ESettingLayer Layer)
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

void SProjectSettingsPanel::Write(FStringView Name, FStringView Text, ESettingLayer Layer)
{
    MSettings& Settings = Editor.GetApplication().GetSettings();
    if (const TResult<void> Set = Settings.SetValue(Name, Text, Layer); Set.IsError())
    {
        SUI::Notify(EUINotify::Warning, Set.GetError().Message);
        return;
    }

    // Automated runs have no user file, and keep the change for this run only
    const FString& File = Settings.GetFile(Layer);
    if (File.IsEmpty())
    {
        return;
    }
    (void)FFileSystem::CreateDirectories(FPath::GetDirectory(File));
    if (const TResult<void> Saved = Settings.SaveFile(Layer); Saved.IsError())
    {
        SUI::Notify(EUINotify::Warning, Saved.GetError().Message);
    }
}

void SProjectSettingsPanel::Reset(FStringView Name, ESettingLayer Layer)
{
    MSettings& Settings = Editor.GetApplication().GetSettings();
    Settings.ResetValue(Name, Layer);
    if (!Settings.GetFile(Layer).IsEmpty())
    {
        if (const TResult<void> Saved = Settings.SaveFile(Layer); Saved.IsError())
        {
            SUI::Notify(EUINotify::Warning, Saved.GetError().Message);
        }
    }
}

void SProjectSettingsPanel::Draw()
{
    const TArray<FSection> Sections = GatherSections();

    // The bar: the search, Modified, and where project changes go
    SUI::SetNextWidth(SUI::Scaled(260.0f));
    (void)SUI::SearchBox("Search", Search, "Search every setting");
    SUI::SameLine();
    if (SUI::Button("Modified", bModifiedOnly ? EUIButton::Outline : EUIButton::Ghost))
    {
        bModifiedOnly = !bModifiedOnly;
    }
    SUI::Tooltip("Show only the values that a layer changed");
    SUI::SameLine(16.0f);
    SUI::Text("Write to", EUITone::Muted);
    SUI::SameLine();
    const FString PlatformLabel = GetLayerLabel(ESettingLayer::Platform);
    const FStringView Targets[] = {"Project", PlatformLabel, "User"};
    const FStringView TargetTips[] = {"Config/Project.toml: the whole team shares it", "Config/Platforms: this platform only", "Your own file, on this machine only"};
    (void)SUI::Segmented("Target", Targets, TargetIndex, TargetTips);
    SUI::SameLine();
    SUI::TextInFont("Editor Preferences always go to your own file", EUIFont::Small, EUITone::Faint);

    // The sections on the left, the rows on the right
    const FVector2 Room = SUI::GetAvailableSize();
    const float NavigationWidth = SUI::Scaled(190.0f);
    SUI::BeginRegion("Sections", {NavigationWidth, Room.Y}, true);
    FString Group;
    for (const FSection& Candidate : Sections)
    {
        if (Candidate.Group != Group)
        {
            Group = Candidate.Group;
            SUI::Space(4.0f);
            SUI::SectionLabel(Group);
        }
        if (SUI::NavItem(Candidate.Name == "Keyboard Shortcuts" ? EUIIcon::Terminal : (Candidate.Group == "Project" ? EUIIcon::Settings : EUIIcon::Moon), Candidate.Name, Search.IsEmpty() && Candidate.Name == Section))
        {
            Section = Candidate.Name;
            Search.Clear();
        }
    }
    SUI::EndRegion();
    SUI::SameLine();
    SUI::BeginRegion("Rows", {0.0f, Room.Y});
    if (!Search.IsEmpty())
    {
        SUI::Heading(FString::Format("Settings that match \"{}\"", Search));
        DrawSettings("", false);
    }
    else if (Section == "General" || Section == "Maps & Startup")
    {
        SUI::Heading(Section);
        DrawProjectFile(Section);
    }
    else if (Section == "Keyboard Shortcuts")
    {
        SUI::Heading(Section);
        DrawShortcuts();
    }
    else
    {
        SUI::Heading(Section);
        DrawSettings(Section, Section == "Appearance" || Section == "Editor");
    }
    SUI::EndRegion();
}

void SProjectSettingsPanel::DrawSettings(FStringView Area, bool bEditorPreference)
{
    const ESettingLayer Target = bEditorPreference ? ESettingLayer::User : (TargetIndex == 0 ? ESettingLayer::Project : (TargetIndex == 1 ? ESettingLayer::Platform : ESettingLayer::User));
    const FString& File = Editor.GetApplication().GetSettings().GetFile(Target);
    SUI::TextInFont(File.IsEmpty() ? FString::Format("Changes go to the {} layer for this run only: it has no file", GetLayerLabel(Target)) : FString::Format("Changes go to {}", File), EUIFont::Small, EUITone::Faint);
    int32 Shown = 0;
    if (SUI::BeginProperties("Settings"))
    {
        for (const FSettingInfo& Info : Editor.GetApplication().GetSettings().GetSettings())
        {
            const FString InSection = GetSectionOf(Info.Name);
            const bool bInArea = Area.IsEmpty() || InSection == Area;
            const bool bMatches = Search.IsEmpty() || Info.Name.Contains(Search, ECaseSensitivity::Insensitive) || Info.Description.Contains(Search, ECaseSensitivity::Insensitive) || InSection.Contains(Search, ECaseSensitivity::Insensitive);
            if (!bInArea || !bMatches || InSection == "Keyboard Shortcuts" || (bModifiedOnly && Info.Source == ESettingLayer::Default))
            {
                continue;
            }
            const bool bPreference = InSection == "Appearance" || InSection == "Editor";
            DrawSetting(Info, bPreference ? ESettingLayer::User : Target);
            ++Shown;
        }
        SUI::EndProperties();
    }
    if (Shown == 0)
    {
        SUI::Text(bModifiedOnly ? "No value here differs from its default." : "No setting matches.", EUITone::Faint);
    }
}

void SProjectSettingsPanel::DrawSetting(const FSettingInfo& Info, ESettingLayer Target)
{
    // The name and its line, then the value, the layer it comes from, and the arrow that takes the target's value away
    const SUIIdScope Scope(Info.Name);
    SUI::Property(GetDisplayName(Info.Name), Info.Source != ESettingLayer::Default);
    SUI::Tooltip(FString::Format("{}\n{}", Info.Name, Info.Description));
    const bool bUnfolded = Unfolded.Contains(Info.Name);
    const float EndWidth = SUI::Scaled(150.0f);
    const float FieldWidth = FMath::Max(SUI::GetAvailableSize().X - EndWidth, SUI::Scaled(80.0f));
    if (Info.bReadOnly)
    {
        SUI::Icon(EUIIcon::Lock, EUITone::Dim);
        SUI::SameLine(5.0f);
    }
    SUI::SetNextWidth(Info.bReadOnly ? FieldWidth - SUI::Scaled(20.0f) : FieldWidth);
    if (Info.Type == ESettingType::Bool)
    {
        bool bValue = Info.Value == "true";
        if (SUI::Checkbox(FString::Format("##{}", Info.Name), bValue))
        {
            Write(Info.Name, bValue ? "true" : "false", Target);
        }
    }
    else if (!Info.Options.IsEmpty() && Info.Options.Num() <= 4)
    {
        TArray<FStringView> Options;
        int32 Selected = 0;
        for (int32 Index = 0; Index < Info.Options.Num(); ++Index)
        {
            Options.Add(Info.Options[Index]);
            Selected = Info.Options[Index].Equals(Info.Value, ECaseSensitivity::Insensitive) ? Index : Selected;
        }
        if (SUI::Segmented(Info.Name, Options, Selected))
        {
            Write(Info.Name, Info.Options[Selected], Target);
        }
    }
    else
    {
        FString& Draft = Drafts.FindOrAdd(Info.Name);
        if (!SUI::IsAnyItemActive() || Draft.IsEmpty())
        {
            Draft = Info.Value;
        }
        if (SUI::RenameField(Info.Name, Draft, false) == EUIFieldEvent::Submitted && Draft != Info.Value)
        {
            Write(Info.Name, Draft, Target);
        }
    }

    // The layer it comes from, then the arrow and the fold
    SUI::SameLine(8.0f);
    SUI::Tag(GetLayerLabel(Info.Source), GetLayerTone(Info.Source));
    if (Info.bCheat)
    {
        SUI::SameLine(4.0f);
        SUI::Tag("cheat", EUITone::Warning);
    }
    const bool bTargetHasValue = Info.LayerValues.Num() > static_cast<int32>(Target) && Info.LayerValues[static_cast<int32>(Target)].IsSet();
    SUI::SameLine();
    SUI::AlignRight(SUI::GetFieldHeight() * 2.0f + SUI::GetItemSpacing().X);
    {
        const SUIDisabledScope Disabled(!bTargetHasValue);
        if (SUI::IconButton(EUIIcon::Reset, FString::Format("Take the value out of the {} layer", GetLayerLabel(Target))))
        {
            Reset(Info.Name, Target);
        }
    }
    SUI::SameLine();
    if (SUI::IconButton(bUnfolded ? EUIIcon::ChevronDown : EUIIcon::ChevronRight, "What each layer holds"))
    {
        if (bUnfolded)
        {
            Unfolded.RemoveAt(Unfolded.Find(Info.Name));
        }
        else
        {
            Unfolded.Add(Info.Name);
        }
    }

    // Unfolded: each layer that has a value, the one in use bright, those under it faint
    if (bUnfolded)
    {
        for (int32 Layer = 0; Layer < Info.LayerValues.Num(); ++Layer)
        {
            if (!Info.LayerValues[Layer].IsSet())
            {
                continue;
            }
            const ESettingLayer Kind = static_cast<ESettingLayer>(Layer);
            const bool bInUse = Kind == Info.Source;
            const FString& File = Editor.GetApplication().GetSettings().GetFile(Kind);
            SUI::TableRow();
            SUI::TableColumn();
            SUI::TextInFont(FString::Format("   {}", GetLayerLabel(Kind)), EUIFont::Small, bInUse ? EUITone::Normal : EUITone::Faint);
            SUI::TableColumn();
            SUI::TextInFont(Info.LayerValues[Layer].GetValue(), EUIFont::MonoSmall, bInUse ? EUITone::Normal : EUITone::Dim);
            SUI::SameLine(10.0f);
            SUI::TextInFont(bInUse ? FString("in use") : (File.IsEmpty() ? FString("overridden") : FString::Format("overridden \xC2\xB7 {}", FPath::GetFileName(File))), EUIFont::Small, EUITone::Faint);
        }
    }
}

void SProjectSettingsPanel::DrawProjectFile(FStringView InSection)
{
    // The project file's fields; a change is saved to the file at once
    const FString File = Editor.GetProjectFile();
    TResult<FProjectDescriptor> Loaded = FProjectDescriptor::Load(File);
    if (Loaded.IsError())
    {
        SUI::TextWrapped(Loaded.GetError().Message, EUITone::Error);
        return;
    }
    FProjectDescriptor Project = Loaded.StealValue();
    SUI::TextInFont(FString::Format("Saved in {}", File), EUIFont::Small, EUITone::Faint);
    bool bChanged = false;
    const MAssetRegistry& Registry = Editor.GetApplication().GetAssets().GetRegistry();
    if (SUI::BeginProperties("Project"))
    {
        if (InSection == "General")
        {
            SUI::Property("Project Name");
            SUI::Icon(EUIIcon::Lock, EUITone::Dim);
            SUI::SameLine(5.0f);
            SUI::Text(Project.Name);
            SUI::Tooltip("The name is the project's folder and file name; the Launcher makes projects with it");
            SUI::Property("Version");
            FString& Version = Drafts.FindOrAdd("Project.Version");
            if (!SUI::IsAnyItemActive() || Version.IsEmpty())
            {
                Version = Project.Version;
            }
            SUI::SetNextWidth(SUI::GetAvailableSize().X);
            if (SUI::RenameField("Version", Version, false) == EUIFieldEvent::Submitted && Version != Project.Version)
            {
                Project.Version = Version;
                bChanged = true;
            }
            SUI::Property("Description");
            FString& Description = Drafts.FindOrAdd("Project.Description");
            if (!SUI::IsAnyItemActive() || Description.IsEmpty())
            {
                Description = Project.Description;
            }
            SUI::SetNextWidth(SUI::GetAvailableSize().X);
            if (SUI::RenameField("Description", Description, false) == EUIFieldEvent::Submitted && Description != Project.Description)
            {
                Project.Description = Description;
                bChanged = true;
            }
        }
        else
        {
            // The level the game starts in, and the data it reads first
            const auto AssetMenu = [&Registry, &bChanged](FStringView Id, FAssetId& Value, EAssetType Type)
            {
                const FAssetEntry* const Entry = Value.IsValid() ? Registry.Find(Value) : nullptr;
                const FString Label = !Value.IsValid() ? FString("None") : (Entry != nullptr ? FPath::GetFileName(Entry->SourcePath) : FString::Format("Missing \xC2\xB7 {}", Value.ToString().Left(8)));
                const FString MenuId = FString::Format("{}.Menu", Id);
                if (SUI::Button(FString::Format("{}##{}", Label, Id), EUIButton::Secondary, Type == EAssetType::Level ? EUIIcon::Scene : EUIIcon::File))
                {
                    SUI::OpenPopupMenu(MenuId);
                }
                if (SUI::BeginPopupMenu(MenuId))
                {
                    if (SUI::MenuItem("None", "", !Value.IsValid()))
                    {
                        Value = FAssetId();
                        bChanged = true;
                    }
                    for (const FAssetEntry& Candidate : Registry.GetEntries())
                    {
                        if (Candidate.Type == Type && SUI::MenuItem(FPath::GetFileName(Candidate.SourcePath), "", Candidate.Id == Value))
                        {
                            Value = Candidate.Id;
                            bChanged = true;
                        }
                    }
                    SUI::EndPopupMenu();
                }
            };
            SUI::Property("Startup Level");
            AssetMenu("StartupLevel", Project.StartupLevel, EAssetType::Level);
            SUI::Tooltip("The level the game starts in, and the editor opens; File \xE2\x86\x92 Set as Startup Level picks the open one");
            SUI::Property("Startup Data");
            AssetMenu("StartupData", Project.StartupData, EAssetType::Data);
            SUI::Tooltip("The data file the game reads when it starts");
            SUI::Property("Default 2D Plane");
            SUI::Text("each level's own, in World Settings", EUITone::Faint);
        }
        SUI::EndProperties();
    }
    if (bChanged)
    {
        if (const TResult<void> Saved = Project.Save(File); Saved.IsError())
        {
            SUI::Notify(EUINotify::Warning, Saved.GetError().Message);
        }
        else
        {
            SUI::Notify(EUINotify::Success, FString::Format("Saved {}. The game and the editor use it when they start.", FPath::GetFileName(File)));
        }
    }
}

void SProjectSettingsPanel::DrawShortcuts()
{
    // Recording: the next keys go to the command, Esc cancels, Backspace clears
    if (!RecordingFor.IsEmpty())
    {
        const FString Pressed = SUI::TakePressedShortcut();
        if (Pressed == "Esc")
        {
            RecordingFor.Clear();
        }
        else if (!Pressed.IsEmpty())
        {
            Write(FString::Format("keys.{}", RecordingFor), Pressed == "Backspace" ? FString() : Pressed, ESettingLayer::User);
            RecordingFor.Clear();
        }
    }
    SUI::TextInFont("Click a command's keys, then press new ones: Esc cancels, Backspace takes them away. Your keys go to your own settings file, as keys.<command> settings.", EUIFont::Small, EUITone::Faint);

    // Every command with keys or with a keys setting, by category
    MSettings& Settings = Editor.GetApplication().GetSettings();
    TMap<FString, TArray<FString>> ByKeys;
    for (const FCommandDesc& Command : Editor.GetCommands().GetCommands())
    {
        if (!Command.Shortcut.IsEmpty())
        {
            ByKeys.FindOrAdd(Command.Shortcut).Add(Command.Title);
        }
    }
    const FUIColumn Columns[] = {{.Label = "Command", .Width = 0.0f}, {.Label = "Id", .Width = 170.0f}, {.Label = "Keys", .Width = 150.0f}, {.Label = "", .Width = 28.0f}};
    if (!SUI::BeginTable("Shortcuts", Columns, 0.0f, true))
    {
        return;
    }
    for (const FCommandDesc& Command : Editor.GetCommands().GetCommands())
    {
        const TOptional<FSettingInfo> Info = Settings.FindSetting(FString::Format("keys.{}", Command.Id));
        if (!Info.IsSet())
        {
            continue;
        }
        const bool bMatches = Search.IsEmpty() || Command.Title.Contains(Search, ECaseSensitivity::Insensitive) || Command.Id.Contains(Search, ECaseSensitivity::Insensitive) || Command.Shortcut.Contains(Search, ECaseSensitivity::Insensitive);
        if (!bMatches || (bModifiedOnly && Info->Source == ESettingLayer::Default))
        {
            continue;
        }
        const SUIIdScope Scope(Command.Id);
        SUI::TableRow();
        SUI::TableColumn();
        SUI::Text(Command.Title);
        SUI::SameLine(6.0f);
        SUI::TextInFont(Command.Category, EUIFont::Small, EUITone::Faint);
        SUI::TableColumn();
        SUI::TextInFont(Command.Id, EUIFont::MonoSmall, EUITone::Dim);
        SUI::TableColumn();

        // The keys, as a button that records new ones; shared keys show as a warning
        const bool bRecording = RecordingFor == Command.Id;
        const TArray<FString>* const Sharing = ByKeys.Find(Command.Shortcut);
        const bool bConflict = Sharing != nullptr && Sharing->Num() > 1;
        const FString Label = bRecording ? FString("Press keys\xE2\x80\xA6") : (Command.Shortcut.IsEmpty() ? FString("\xE2\x80\x94") : Command.Shortcut);
        if (SUI::Button(FString::Format("{}##Keys.{}", Label, Command.Id), bRecording ? EUIButton::Primary : (bConflict ? EUIButton::Danger : EUIButton::Secondary)))
        {
            RecordingFor = bRecording ? FString() : Command.Id;
        }
        if (bConflict)
        {
            SUI::Tooltip(FString::Format("These keys also run: {}", FString::Join(*Sharing, ", ")));
        }
        SUI::TableColumn();
        if (Info->Source != ESettingLayer::Default && SUI::IconButton(EUIIcon::Reset, FString::Format("Back to {}", Info->DefaultValue.IsEmpty() ? FString("no keys") : Info->DefaultValue)))
        {
            Reset(Info->Name, ESettingLayer::User);
        }
    }
    SUI::EndTable();
}
