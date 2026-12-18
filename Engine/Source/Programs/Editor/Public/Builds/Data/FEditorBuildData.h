#pragma once

#include "Builds/BuildsTypes.h"
#include "CoreMinimal.h"
#include "Settings/MSettings.h"

// The editor's builds: the latest one, its configuration and its first errors
struct FEditorBuildData final
{
    /** The latest build, running or finished, or null */
    TUniquePtr<class MProjectBuildTask> Task;

    /** The number of the latest build's background task, or 0 before the first build */
    int32 TaskId = 0;

    /** True while a build runs that restarts the editor once it is done */
    bool bRestartAfterBuild = false;

    /** The configuration of Build and Build & Run Game */
    TSetting<FString> Configuration;

    /** The first lines of the latest build that report errors */
    TArray<FString> Errors;

    /** The steps of the latest Zip Project; empty before the first one */
    TArray<FShareStep> ShareSteps;

    /** The command that shows where to fix what stopped Zip Project; empty for none */
    FString ShareFix;
};
