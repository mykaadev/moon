#pragma once

#include "Assets/Types/AssetsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Settings/Types/SettingsTypes.h"
#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsLibrary.h"

// The steps that the Project Settings source files share
class LProjectSettingsStepsLibrary final
{
public: // Functions
    LProjectSettingsStepsLibrary() = delete;

    /** The section that Info shows in: its own, or Other when it has none */
    [[nodiscard]] static FString GetSectionOf(const struct FSettingInfo& Info);

    /** Name with spaces between its words: "FixedStepRate" becomes "Fixed Step Rate" */
    [[nodiscard]] static FString SplitWords(FStringView Name);

    /** The name of a setting for people: "p.FixedStepRate" becomes "Fixed Step Rate" */
    [[nodiscard]] static FString GetDisplayName(FStringView Name);

    /** The name of Layer for people, such as "Project", or "Linux" for the platform's file */
    [[nodiscard]] static FString GetLayerLabel(class MEditor& Editor, ESettingLayer Layer);

    /** The tone of Layer's chip */
    [[nodiscard]] static EUITone GetLayerTone(ESettingLayer Layer);

    /** The layer that changes to the setting Name go to: the user's file for preferences */
    [[nodiscard]] static ESettingLayer GetTarget(class MEditor& Editor, FStringView Name);

    /** True when Info shows: in the section or matching the search */
    [[nodiscard]] static bool IsListed(const FProjectSettingsData& Data, const struct FSettingInfo& Info);

    /** Sets the field of Row from Info, and its value */
    static void SetField(FSettingRowView& Row, const struct FSettingInfo& Info);

    /** Adds to Row each layer that has a value of Info: the one in use, and those it overrides */
    static void AddLayers(FSettingRowView& Row, class MEditor& Editor, const struct FSettingInfo& Info);

    /** Saves Project to the project file, and gives a line for people */
    [[nodiscard]] static TResult<FString> SaveProject(class MEditor& Editor, const struct FProjectDescriptor& Project);
};
