#pragma once

#include "Builds/BuildsTypes.h"
#include "CoreMinimal.h"

// What the Zip Project window shows, from the project file and the latest share
class FShareGame final
{
public: // Functions
    FShareGame() = delete;

    /** Reads the game's name, facts and icon from the project file, and whether it was shared, into View */
    static void ReadProject(FShareGameView& View, const class MEditor& Editor);

    /** Reads how the latest share goes into View */
    static void ReadBuild(FShareGameView& View, const class MEditor& Editor);

private: // Functions
    /** The note of Step with how far the build is, while it runs */
    static void AddProgress(FShareStep& Step, const class MEditor& Editor);

    /** "Version 1.0, 3 of 5 scenes" */
    [[nodiscard]] static FString DescribeGame(const class MEditor& Editor, const struct FProjectDescriptor& Project);
};
