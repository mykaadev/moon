#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "ProjectSettingsPanel/Library/FProjectSettings.h"
#include "Settings/SettingsTypes.h"

// The steps that the Project Settings source files share
class FProjectSettingsSteps final
{
public: // Functions
    FProjectSettingsSteps() = delete;

    /** The section that the setting named Name belongs to: r is Rendering, p is Physics, ui is Appearance */
    [[nodiscard]] static FString GetSectionOf(FStringView Name);

    /** True for the sections of Editor Preferences, which always go to the user's own file */
    [[nodiscard]] static bool IsPreference(FStringView Section);

    /** True for a section with its own page instead of the settings list, such as Keyboard Shortcuts */
    [[nodiscard]] static bool HasOwnPage(FStringView Section);

    /** The name of a setting for people: "p.FixedStepRate" is "Fixed Step Rate"; "MoonMiner.Cheats.Seed" is "Cheats · Seed" */
    [[nodiscard]] static FString GetDisplayName(FStringView Name);

    /** The name of Layer for people, such as "Project", or "Linux" for the platform's file */
    [[nodiscard]] static FString GetLayerLabel(class MEditor& Editor, ESettingLayer Layer);

    /** The tone of Layer's chip */
    [[nodiscard]] static EUITone GetLayerTone(ESettingLayer Layer);

    /** The layer that changes to the setting Name go to: the user's file for preferences and keys */
    [[nodiscard]] static ESettingLayer GetTarget(const FProjectSettingsData& Data, FStringView Name);

    /** A warning with Result's error, or nothing when it worked */
    [[nodiscard]] static FRunResult Warn(const TResult<void>& Result);

    /** The text being typed for Key: the value itself while nothing is being edited */
    [[nodiscard]] static FString GetDraft(FProjectSettingsData& Data, FStringView Key, FStringView Value, bool bEditing);

    /** The label of the asset Id in a project field's button, and the assets of Type to choose from */
    static void DescribeAsset(class MEditor& Editor, FAssetId Id, EAssetType Type, FString& OutLabel, TArray<FAssetChoiceView>& OutChoices);

    /** True when Info shows: in the section, or matching the search; never in a section with its own page */
    [[nodiscard]] static bool IsListed(const FProjectSettingsData& Data, const struct FSettingInfo& Info);

    /** Sets the field of Row from Info: a check for a bool, choices for up to four options, otherwise text */
    static void SetField(FSettingRowView& Row, FProjectSettingsData& Data, const struct FSettingInfo& Info, bool bEditing);

    /** Adds to Row each layer that has a value of Info: the one in use, and those it overrides */
    static void AddLayers(FSettingRowView& Row, class MEditor& Editor, const struct FSettingInfo& Info);

    /** Saves Project to the project file, with a line for people */
    [[nodiscard]] static FRunResult SaveProject(class MEditor& Editor, const struct FProjectDescriptor& Project);

private:
    /** A first part of settings' names with the section they show in */
    struct FKnownArea
    {
        /** The first part of a setting's name */
        FStringView Area;

        /** The section its settings show in */
        FStringView Section;

        /** True when the section is an Editor Preference, saved in the user's own file */
        bool bPreference = false;

        /** True when the section has its own page instead of the settings list */
        bool bOwnPage = false;
    };

    /** The areas whose sections have their own names, or are preferences */
    [[nodiscard]] static TArrayView<const FKnownArea> GetKnownAreas();

    /** The known area whose section is Section, or null */
    [[nodiscard]] static const FKnownArea* FindSection(FStringView Section);
};
