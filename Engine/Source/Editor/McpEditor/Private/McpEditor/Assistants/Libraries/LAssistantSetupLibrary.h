#pragma once

#include "Core/CoreMinimal.h"

// What the person gives to their AI program so that it finds this editor
class LAssistantSetupLibrary final
{
public: // Functions
    LAssistantSetupLibrary() = delete;

    /** The command for a terminal that adds the project with the content folder ContentDirectory to Claude Code */
    [[nodiscard]] static FString GetClaudeCodeLine(FStringView ContentDirectory);

    /** The same as the JSON that other AI programs have in their settings */
    [[nodiscard]] static FString GetJson(FStringView ContentDirectory);

    /** The path of the project's command-line tool, which is beside the editor EditorPath */
    [[nodiscard]] static FString GetProgram(FStringView EditorPath);

private: // Functions
    /** The project file of the project with the content folder ContentDirectory */
    [[nodiscard]] static FString GetProjectFile(FStringView ContentDirectory);
};
