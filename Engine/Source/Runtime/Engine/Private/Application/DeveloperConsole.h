#pragma once

#include "Console/Console.h"
#include "CoreMinimal.h"
#include "Input/Input.h"
#include "UI/UIStyle.h"
#include "UI/UITypes.h"

#if !ENGINE_BUILD_SHIPPING

// The console of Debug and Development builds: a strip at the top of the window where the
// user types commands and settings, with suggestions and history; the stats corner that
// "stat fps" and "stat unit" show; and the Console Variables panel, which lists every setting
// with its value, its default and the layer it comes from
//
// Owner of:   what is being typed, the selected suggestion, the place in the history, which stats show
// Writes:     Start, Stop, Update
// Reads:      nothing
// Events:     none
// Uses:       the application's console, settings and UI
// Saved:      the user's settings, when the user saves the console's changes to them
class MDeveloperConsole final
{
public: // Functions
    /** A console that opens with ToggleKey, or that only has its panel and commands when ToggleKey is empty */
    MDeveloperConsole(class MApplication& InApplication, TOptional<EKey> InToggleKey);

    /** Checks that Stop was called */
    ~MDeveloperConsole();

    MDeveloperConsole(const MDeveloperConsole&) = delete;
    MDeveloperConsole& operator=(const MDeveloperConsole&) = delete;

    /** Adds the stat commands and the Console Variables panel */
    void Start();

    /** Removes the stat commands and the Console Variables panel */
    void Stop();

    /** Opens or closes the console when the key is pressed, and draws it and the stats. The application calls it once per frame */
    void Update();

private:
    /** Draws the strip with the output and the input line, and the suggestions under it */
    void DrawConsole();

    /** Draws the suggestions for what is typed, under the console */
    void DrawSuggestions(float Top);

    /** Draws the frame rate and the frame times in the top-right corner */
    void DrawStats();

    /** Draws the last row of the Console Variables panel: what console changes do, and the button that keeps them */
    void DrawVariablesFooter();

    /** Draws the Console Variables panel */
    void DrawVariablesPanel();

    /** Draws the editor of one setting's value in the Console Variables panel */
    void DrawValueEditor(const FSettingInfo& Setting);

    /** Answers Tab, Up and Down in the input line: completes, moves through the suggestions, or walks the history */
    [[nodiscard]] TOptional<FString> OnFieldKey(EUIFieldKey Key);

    /** The tone of console output in the UI */
    [[nodiscard]] static EUITone GetLineTone(EConsoleTone Tone);

    /** The tone of a layer's badge */
    [[nodiscard]] static EUITone GetLayerTone(ESettingLayer Layer);

private: // Variables
    /** The most suggestions shown */
    static constexpr int32 MaxSuggestions = 6;

    /** The application, which owns the developer tools */
    class MApplication& Application;

    /** The key that opens and closes the console, or empty */
    TOptional<EKey> ToggleKey;

    /** True between Start and Stop */
    bool bStarted = false;

    /** True while the console shows */
    bool bOpen = false;

    /** True when the input line must take the keyboard in the next frame */
    bool bFocusInput = false;

    /** True in the frame the console opened */
    bool bJustOpened = false;

    /** The bottom of the console strip in the last frame it showed, in pixels */
    float ConsoleBottom = 0.0f;

    /** What is typed */
    FString Input;

    /** The suggestions for what is typed */
    TArray<FConsoleSuggestion> Suggestions;

    /** The suggestion that Tab completes */
    int32 SelectedSuggestion = 0;

    /** The history line shown in the input, or -1 for what the user typed */
    int32 HistoryIndex = -1;

    /** True while "stat fps" shows */
    bool bShowFrameRate = false;

    /** True while "stat unit" shows */
    bool bShowFrameTimes = false;

    /** Text that the names in the Console Variables panel must contain */
    FString VariableFilter;

    /** Which settings the panel lists: 0 for all, 1 for cheats, 2 for those read at start */
    int32 VariableKindFilter = 0;
};

#endif
