#pragma once

#include "CoreMinimal.h"
#include "Settings/MSettings.h"

// The editor's builds: the latest one, the configuration they use and the first errors of the
// latest one, read and written only by their library
struct FEditorBuildData final
{
    /** The latest build, running or finished, or null */
    TUniquePtr<class MProjectBuildTask> Task;

    /** True while a build runs that restarts the editor once it is done */
    bool bRestartAfterBuild = false;

    /** The configuration of Build and Build & Run */
    TSetting<FString> Configuration;

    /** The first lines of the latest build that report errors */
    TArray<FString> Errors;
};
