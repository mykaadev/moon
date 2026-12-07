#pragma once

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "ProjectSettingsPanel/Library/FProjectSettings.h"
#include "Projects/Library/FProjects.h"
#include "Settings/MSettings.h"

// The steps that the Project Settings source files share
class FProjectSettingsSteps final
{
public: // Functions
    FProjectSettingsSteps() = delete;

    /** A failed result that says Error */
    [[nodiscard]] static FProjectSettings::FResult Fail(const FError& Error) { return {.Message = Error.Message, .bFailed = true}; }

    /** The section that the setting named Name belongs to: r is Rendering, p is Physics, ui is Appearance */
    [[nodiscard]] static FString GetSectionOf(FStringView Name)
    {
        const int32 Dot = Name.Find(".");
        const FStringView Area = Dot == IndexNone ? Name : Name.Left(Dot);
        struct FKnownArea
        {
            /** The first part of a setting's name */
            FStringView Area;

            /** The section its settings show in */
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
        if (!Section.IsEmpty())
        {
            Section[0] = FChar::ToUpper(Section[0]);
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
                Spaced += " \xC2\xB7 ";
                continue;
            }
            if (Index > 0 && FChar::IsUpper(Character) && FChar::IsLower(Rest[Index - 1]))
            {
                Spaced += ' ';
            }
            Spaced += Character;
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
            return Fail(Set.GetError());
        }
        const FString& File = Settings.GetFile(Layer);
        if (File.IsEmpty())
        {
            return {};
        }
        (void)FFileSystem::CreateDirectories(FPath::GetDirectory(File));
        if (const TResult<void> Saved = Settings.SaveFile(Layer); Saved.IsError())
        {
            return Fail(Saved.GetError());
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
                return Fail(Saved.GetError());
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
        const MAssetRegistry& Registry = Editor.GetApplication().GetAssetRegistry();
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

    /** True when Info shows: in the section, or matching the search; never the keys, which have their own page */
    [[nodiscard]] static bool IsListed(const FProjectSettingsData& Data, const FSettingInfo& Info)
    {
        const FString Section = GetSectionOf(Info.Name);
        const bool bInArea = !Data.Search.IsEmpty() || Section == Data.Section;
        const bool bMatches = Data.Search.IsEmpty() || Info.Name.Contains(Data.Search, ECaseSensitivity::Insensitive) || Info.Description.Contains(Data.Search, ECaseSensitivity::Insensitive) || Section.Contains(Data.Search, ECaseSensitivity::Insensitive);
        return bInArea && bMatches && Section != "Keyboard Shortcuts" && !(Data.bModifiedOnly && Info.Source == ESettingLayer::Default);
    }

    /** Sets the field of Row from Info: a check for a bool, choices for up to four options, otherwise text */
    static void SetField(FSettingRowView& Row, FProjectSettingsData& Data, const FSettingInfo& Info, bool bEditing)
    {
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
            Row.Text = GetDraft(Data, Info.Name, Info.Value, bEditing);
        }
    }

    /** Adds to Row each layer that has a value of Info: the one in use, and those it overrides */
    static void AddLayers(FSettingRowView& Row, MEditor& Editor, const FSettingInfo& Info)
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
            Row.Layers.Add({
                .Label = FString::Format("   {}", GetLayerLabel(Editor, Kind)),
                .Value = Info.LayerValues[Layer].GetValue(),
                .Note = bInUse ? FString("in use") : (File.IsEmpty() ? FString("overridden") : FString::Format("overridden \xC2\xB7 {}", FPath::GetFileName(File))),
                .bInUse = bInUse,
            });
        }
    }

    /** Saves Project to the project file, with a line for people */
    [[nodiscard]] static FProjectSettings::FResult SaveProject(MEditor& Editor, const FProjectDescriptor& Project)
    {
        const FString File = Editor.GetProjectFile();
        if (const TResult<void> Saved = FProjects::SaveDescriptor(Project, File); Saved.IsError())
        {
            return Fail(Saved.GetError());
        }
        return {.Message = FString::Format("Saved {}. The game and the editor use it when they start.", FPath::GetFileName(File))};
    }
};
