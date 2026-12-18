#pragma once

#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperConsoleData.h"
#include "Settings/MSettings.h"
#include "UI/UITypes.h"

#if !ENGINE_BUILD_SHIPPING

// Draws the console's stats corner and Console Variables panel in Debug and Development builds
class SDeveloperConsole final
{
public: // Functions
    /** The console tools of InApplication */
    explicit SDeveloperConsole(class MApplication& InApplication);

    /** Checks that Stop ran */
    ~SDeveloperConsole();

    SDeveloperConsole(const SDeveloperConsole&) = delete;
    SDeveloperConsole& operator=(const SDeveloperConsole&) = delete;

    /** Adds the stat commands and the Console Variables panel */
    void Start();

    /** Removes them */
    void Stop();

    /** Draws the stats corner while it shows. Called once per frame */
    void Update();

private:
    /** Draws the stats corner */
    void DrawStats();

    /** Draws the Console Variables panel */
    void DrawVariablesPanel();

    /** Draws one setting's row: its name, value editor, default, layer and flags */
    void DrawVariableRow(const struct FSettingInfo& Setting);

    /** Draws the panel's footer, with the button that keeps this run's changes */
    void DrawVariablesFooter();

    /** Draws the editor of Setting's value in its row */
    void DrawValueEditor(const FSettingInfo& Setting);

    /** The tone of the tag of a setting layer */
    [[nodiscard]] static EUITone GetLayerTone(ESettingLayer Layer);

private: // Variables
    /** The application */
    class MApplication& Application;

    /** The console's state, which only the FDeveloperConsole library writes */
    FDeveloperConsoleData Data;
};

#endif
