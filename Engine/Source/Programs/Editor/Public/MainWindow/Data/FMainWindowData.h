#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"
#include "UI/Data/FUIStyle.h"
#include "MainWindow/MainWindowTypes.h"

// The main window's state: the one source of truth for the menu bar and the status bar, which
// only their library reads and writes. The editor keeps it
struct FMainWindowData final
{
    /** A dialog to open in the next frame: the failed build's, or About */
    bool bOpenBuildFailed = false;
    bool bOpenAbout = false;

    /** The branch of the project's repository, found once */
    FString Branch{};
    bool bBranchFound = false;
};
