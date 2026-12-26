#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/MainWindow/Types/MainWindowTypes.h"
#include "UI/Types/FUIStyle.h"

// The main window's state, read and written only by its library
struct FMainWindowData final
{
    /** Opens the failed build's dialog in the next frame */
    bool bOpenBuildFailed = false;

    /** Opens the About dialog in the next frame */
    bool bOpenAbout = false;

    /** The branch of the project's repository */
    FString Branch;

    /** Whether the branch was looked for */
    bool bBranchFound = false;

    /** How far the documents' row is scrolled, in pixels */
    float TabScroll = 0.0f;

    /** What the row last came to rest on */
    FDocumentRowRest TabRest;

    /** The tab that the mouse went down on, while it is held; IndexNone otherwise */
    int32 PressedTab = IndexNone;
};
