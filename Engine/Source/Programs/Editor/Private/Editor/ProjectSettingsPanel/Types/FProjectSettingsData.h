#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Settings/Types/SettingsTypes.h"
#include "Editor/ProjectSettingsPanel/Types/ProjectSettingsPanelTypes.h"
#include "UI/Types/FUIStyle.h"
#include "UI/Types/UITypes.h"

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

    /** The sections whose rarely changed settings show */
    TArray<FString> OpenedSections;

    /** The setting whose number is being dragged or typed, which is saved as it is let go; empty for none */
    FString DraggedSetting;

    /** That number */
    float DraggedValue = 0.0f;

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
