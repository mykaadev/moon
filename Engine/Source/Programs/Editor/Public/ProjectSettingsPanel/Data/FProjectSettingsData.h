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
    FString Search;

    /** The text that filters the colors on the Appearance page */
    FString ColorSearch;

    /** The settings whose layers are unfolded */
    TArray<FString> Unfolded;

    /** The command whose new keys are being recorded, or empty */
    FString RecordingFor;


    /** The game settings file whose values the draft holds */
    FAssetId GameSettingsId;

    /** The game settings as text, with the edits so far */
    FString GameSettingsText;

    /** True when GameSettingsText has edits that its file does not have yet */
    bool bGameSettingsChanged = false;

    /** The registry's change count when the page last looked for a changed game settings file */
    uint64 SeenChanges = 0;
};
