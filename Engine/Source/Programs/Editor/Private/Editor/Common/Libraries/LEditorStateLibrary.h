#pragma once

#include "Core/CoreMinimal.h"

// What the editor is doing now, for whoever cannot see its window
class LEditorStateLibrary final
{
public: // Functions
    LEditorStateLibrary() = delete;

    /** Registers editor.state in Commands */
    static void RegisterCommand(class MEditor& Editor, class MCommandRegistry& Commands);

private: // Functions
    /** The state of Editor, one value for each row */
    [[nodiscard]] static struct FCommandTable Describe(class MEditor& Editor);

    /** What the game does: stopped, playing, simulating or paused */
    [[nodiscard]] static FString DescribePlay(const class MEditor& Editor);
};
