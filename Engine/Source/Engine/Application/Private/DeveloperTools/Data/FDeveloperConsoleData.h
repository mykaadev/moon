#pragma once

#include "Console/ConsoleTypes.h"
#include "CoreMinimal.h"
#include "Input/InputTypes.h"

#if !ENGINE_BUILD_SHIPPING

// The developer console's state: the strip, what is typed, the suggestions and the history
// position, the stats corner, and the Console Variables panel's filters. Only the
// FDeveloperConsole library writes it
struct FDeveloperConsoleData final
{
    /** The most suggestions shown under the input */
    static constexpr int32 MaxSuggestions = 6;

    /** The key that opens and closes the console, when it has one */
    TOptional<EKey> ToggleKey;

    /** True between Start and Stop */
    bool bStarted = false;

    /** True while the console strip is open */
    bool bOpen = false;

    /** True when the input should take the keyboard in the next frame */
    bool bFocusInput = false;

    /** True in the frame the console opened, so the key that opened it does not type into it */
    bool bJustOpened = false;

    /** What is typed */
    FString Input;

    /** The suggestions for what is typed, and the chosen one */
    TArray<FConsoleSuggestion> Suggestions;
    int32 SelectedSuggestion = 0;

    /** How far back in the history Up has gone; -1 at the newest */
    int32 HistoryIndex = -1;

    /** The stats corner: the frame rate ("stat fps") and the frame times ("stat unit") */
    bool bShowFrameRate = false;
    bool bShowFrameTimes = false;

    /** The Console Variables panel: the name filter, and which types of settings show (0 all, 1 cheats, 2 read at start) */
    FString VariableFilter;
    int32 VariableTypeFilter = 0;
};

#endif
