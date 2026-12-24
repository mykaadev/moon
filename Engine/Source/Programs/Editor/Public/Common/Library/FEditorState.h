#pragma once

#include "CoreMinimal.h"

// What the editor is doing now, for whoever cannot see its window
class FEditorState final
{
public: // Functions
    FEditorState() = delete;

    /** Registers editor.state in Commands */
    static void RegisterCommand(class MEditor& Editor, class MCommands& Commands);

private: // Functions
    /** The state of Editor, one value for each row */
    [[nodiscard]] static struct FCommandTable Describe(class MEditor& Editor);

    /** What the game does: stopped, playing, simulating or paused */
    [[nodiscard]] static FString DescribePlay(const class MEditor& Editor);
};
