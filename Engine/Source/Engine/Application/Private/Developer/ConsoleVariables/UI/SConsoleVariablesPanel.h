#pragma once

#include "CoreMinimal.h"
#include "Developer/ConsoleVariables/Data/FConsoleVariablesData.h"
#include "Settings/MSettings.h"
#include "UI/UITypes.h"

// The Console Variables panel: a table of all settings, each with the editor of its value
class SConsoleVariablesPanel final
{
public: // Functions
    /** Draws the panel of Settings, each frame while it is open */
    void Draw(MSettings& Settings);

private:
    /** Draws one setting's row: its name, value editor, default, layer and flags */
    static void DrawRow(MSettings& Settings, const FSettingInfo& Setting);

    /** Draws the footer, with the button that keeps this run's changes */
    static void DrawFooter(MSettings& Settings);

    /** Draws the editor of Setting's value in its row */
    static void DrawValueEditor(MSettings& Settings, const FSettingInfo& Setting);

    /** The tone of the tag of a setting layer */
    [[nodiscard]] static EUITone GetLayerTone(ESettingLayer Layer);

private: // Variables
    /** The filters */
    FConsoleVariablesData Data;
};
