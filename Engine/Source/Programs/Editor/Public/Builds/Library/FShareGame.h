#pragma once

#include "Builds/BuildsTypes.h"
#include "CoreMinimal.h"

// What the Zip Project window shows, from the project file and the latest share
class FShareGame final
{
public: // Functions
    FShareGame() = delete;

    /** What the window of Editor shows now */
    [[nodiscard]] static FShareGameView GetView(class MEditor& Editor);

private: // Functions
    /** The note of Step with how far the build is, while it runs */
    static void AddProgress(FShareStep& Step, const class MEditor& Editor);

    /** "Version 1.0, 3 of 5 scenes" */
    [[nodiscard]] static FString DescribeGame(const class MEditor& Editor, const struct FProjectDescriptor& Project);
};
