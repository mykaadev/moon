#pragma once

#include "Core/CoreMinimal.h"

// The debug drawing as tools show it: its groups, and switches that last between runs
class LDebugTogglesLibrary final
{
public: // Functions
    LDebugTogglesLibrary() = delete;

    /** The groups that the modules' categories are in, each once and in order of their names */
    [[nodiscard]] static TArray<FString> GetGroups(const class SDebugDrawSubsystem& Debug);

    /** Switches the category Name on or off, and remembers it for the next run */
    static void Toggle(class MEditor& Editor, FStringView Name);

    /** Switches every category that draws on or off; the view modes stay */
    static void SetAll(class MEditor& Editor, bool bShown);

    /** Until the user picks what to show, the editor's user file shows the light ranges */
    static void ShowEditorDefaults(class MEditor& Editor);

private:
    /** Writes what is on to the user's settings */
    static void Save(class MEditor& Editor);
};
