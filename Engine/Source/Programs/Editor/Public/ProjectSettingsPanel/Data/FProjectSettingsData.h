#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "ProjectSettingsPanel/ProjectSettingsPanelTypes.h"
#include "Settings/SettingsTypes.h"
#include "UI/Data/FUIStyle.h"
#include "UI/UITypes.h"

// Project Settings' state
struct FProjectSettingsData final
{
    /** The shown section */
    FString Section = "General";

    /** Text that names, descriptions and sections must contain */
    FString Search{};

    /** Show only values that a layer changed */
    bool bModifiedOnly = false;

    /** Where changes to project settings go: the project's, the platform's or the user's layer */
    ESettingLayer Target = ESettingLayer::Project;

    /** The settings whose layers are unfolded */
    TArray<FString> Unfolded{};

    /** The command whose new keys are being recorded, or empty */
    FString RecordingFor{};

    /** The values being typed, by setting name or project field */
    TMap<FString, FString> Drafts{};

    /** The game settings file whose values the draft holds */
    FAssetId GameSettingsId{};

    /** The game settings as text, with the edits so far */
    FString GameSettingsText{};

    /** True when GameSettingsText has edits that its file does not have yet */
    bool bGameSettingsChanged = false;
};
