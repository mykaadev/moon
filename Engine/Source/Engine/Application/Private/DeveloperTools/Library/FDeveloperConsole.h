#pragma once

#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperConsoleData.h"
#include "Settings/MSettings.h"
#include "UI/UITypes.h"

#if !ENGINE_BUILD_SHIPPING

// The developer console's work: opening and closing, suggestions, history, running what was
// typed, the stats corner's lines, and the Console Variables panel's settings: which show,
// changing them for this run, undoing a change, and keeping the changes for the user
class FDeveloperConsole final
{
public: // Functions
    FDeveloperConsole() = delete;

    /** Adds the stat and exposure commands and greets in the console */
    static void Start(FDeveloperConsoleData& Data, class MApplication& Application);

    /** Removes the stat and exposure commands */
    static void Stop(FDeveloperConsoleData& Data, class MApplication& Application);

    /** Opens or closes the strip when the toggle key was pressed, and takes the suggestions for what is typed. Called once per frame */
    static void Update(FDeveloperConsoleData& Data, class MApplication& Application);

    /** Takes what the input field holds now; Before is what it held before the frame's typing */
    static void SetInput(FDeveloperConsoleData& Data, FStringView Input, FStringView Before);

    /** Runs what is typed, and clears the input */
    static void Submit(FDeveloperConsoleData& Data, class MApplication& Application);

    /** Closes the strip */
    static void Close(FDeveloperConsoleData& Data);

    /** Puts the suggestion Index into the input */
    static void PickSuggestion(FDeveloperConsoleData& Data, int32 Index);

    /** Tab completes, Up and Down choose a suggestion or walk the history; the text the field takes, if any */
    [[nodiscard]] static TOptional<FString> OnFieldKey(FDeveloperConsoleData& Data, class MApplication& Application, EUIFieldKey Key);

    /** Marks the input's focus request as handled */
    static void FocusHandled(FDeveloperConsoleData& Data);

    /** True while the stats corner shows */
    [[nodiscard]] static bool IsStatsShown(const FDeveloperConsoleData& Data);

    /** The stats corner's lines; "Insights paused" is the last one while the trace does not record */
    [[nodiscard]] static TArray<FString> GetStatsLines(const FDeveloperConsoleData& Data, class MApplication& Application);

    /** Filters the Console Variables panel by name, and by kind (0 all, 1 cheats, 2 read at start) */
    static void SetVariableFilter(FDeveloperConsoleData& Data, FStringView Filter);
    static void SetVariableKind(FDeveloperConsoleData& Data, int32 Kind);

    /** The settings the panel shows, through its filters */
    [[nodiscard]] static TArray<FSettingInfo> GetShownSettings(const FDeveloperConsoleData& Data, const MSettings& Settings);

    /** Changes the setting Name to Value for this run */
    static TResult<void> SetValue(class MApplication& Application, FStringView Name, FStringView Value);

    /** Undoes this run's change to the setting Name */
    static void ResetValue(class MApplication& Application, FStringView Name);

    /** True when this run changed settings and the user has a settings file to keep them in */
    [[nodiscard]] static bool CanKeepChanges(const MSettings& Settings);

    /** True when the user has a settings file */
    [[nodiscard]] static bool HasUserFile(const MSettings& Settings);

    /** Moves this run's changes into the user's settings and saves them */
    static TResult<void> KeepChanges(class MApplication& Application);
};

#endif
