#pragma once

#include "CoreMinimal.h"
#include "MainWindow/MainWindowTypes.h"
#include "UI/Data/FUIStyle.h"

// The main window's state, read and written only by its library
struct FMainWindowData final
{
    /** Opens the failed build's dialog in the next frame */
    bool bOpenBuildFailed = false;

    /** Opens the About dialog in the next frame */
    bool bOpenAbout = false;

    /** The branch of the project's repository */
    FString Branch{};

    /** Whether the branch was looked for */
    bool bBranchFound = false;
};
