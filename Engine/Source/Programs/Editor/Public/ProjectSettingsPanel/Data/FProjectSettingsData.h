#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "UI/UITypes.h"
#include "UI/Data/FUIStyle.h"
#include "ProjectSettingsPanel/ProjectSettingsPanelTypes.h"

// Project Settings' state: the one source of truth for the tool, which only its library reads and writes
struct FProjectSettingsData final
{
    /** The shown section */
    FString Section = "General";

    /** Text that names, descriptions and sections must contain */
    FString Search{};

    /** Show only values that a layer changed */
    bool bModifiedOnly = false;

    /** Where changes to project settings go: 0 the project, 1 the platform, 2 the user */
    int32 TargetIndex = 0;

    /** The settings whose layers are unfolded */
    TArray<FString> Unfolded{};

    /** The command whose new keys are being recorded, or empty */
    FString RecordingFor{};

    /** The values being typed, by setting name or project field */
    TMap<FString, FString> Drafts{};

    /** The game settings file being edited, and its text with the edits so far */
    FString GameSettingsFile{};
    FString GameSettingsText{};

    /** True when GameSettingsText has edits that its file does not have yet */
    bool bGameSettingsChanged = false;
};
