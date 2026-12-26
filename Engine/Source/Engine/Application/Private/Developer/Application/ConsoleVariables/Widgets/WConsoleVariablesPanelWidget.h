#pragma once

#include "Application/ConsoleVariables/Types/FConsoleVariablesData.h"
#include "Core/CoreMinimal.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "UI/Types/UITypes.h"

// The Console Variables panel: a table of all settings, each with the editor of its value
class WConsoleVariablesPanelWidget final
{
public: // Functions
    /** Draws the panel of Settings, each frame while it is open */
    void Draw(MSettingRegistry& Settings);

private:
    /** Draws one setting's row: its name, value editor, default, layer and flags */
    static void DrawRow(MSettingRegistry& Settings, const FSettingInfo& Setting);

    /** Draws the footer, with the button that keeps this run's changes */
    static void DrawFooter(MSettingRegistry& Settings);

    /** Draws the editor of Setting's value in its row */
    static void DrawValueEditor(MSettingRegistry& Settings, const FSettingInfo& Setting);

    /** The tone of the tag of a setting layer */
    [[nodiscard]] static EUITone GetLayerTone(ESettingLayer Layer);

private: // Variables
    /** The filters */
    FConsoleVariablesData Data;
};
