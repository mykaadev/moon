#pragma once

#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperConsoleData.h"
#include "Settings/MSettings.h"
#include "UI/UITypes.h"

#if !ENGINE_BUILD_SHIPPING

// Draws the console of Debug and Development builds: a strip at the top of the window where the
// user types commands and settings, with suggestions; the stats corner that "stat fps" and
// "stat unit" show; and the Console Variables panel, which lists every setting with its value,
// its default and the layer it comes from. The FDeveloperConsole library does the work
class SDeveloperConsole final
{
public: // Functions
    /** The console of InApplication, opened and closed by InToggleKey when it has one */
    SDeveloperConsole(class MApplication& InApplication, TOptional<EKey> InToggleKey);

    /** Checks that Stop ran */
    ~SDeveloperConsole();

    SDeveloperConsole(const SDeveloperConsole&) = delete;
    SDeveloperConsole& operator=(const SDeveloperConsole&) = delete;

    /** Adds the stat commands and the Console Variables panel */
    void Start();

    /** Removes them */
    void Stop();

    /** Draws the strip while it is open, and the stats corner while it shows. Called once per frame */
    void Update();

private:
    /** Draws the strip: the output, the input line, then the suggestions */
    void DrawConsole();

    /** Draws the suggestions under the input, from Top down */
    void DrawSuggestions(float Top);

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

    /** The tone a console line is drawn in */
    [[nodiscard]] static EUITone GetLineTone(EConsoleTone Tone);

    /** The tone of the tag of a setting layer */
    [[nodiscard]] static EUITone GetLayerTone(ESettingLayer Layer);

private: // Variables
    /** The application */
    class MApplication& Application;

    /** The console's state, which only the FDeveloperConsole library writes */
    FDeveloperConsoleData Data;

    /** Where the open strip ends this frame, so the stats corner sits below it */
    float ConsoleBottom = 0.0f;
};

#endif
