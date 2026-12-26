#pragma once

#include "Core/CoreMinimal.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"

// Opens a project's code: writes its solution, then opens it in the user's code editor
class LProjectCodeLibrary final
{
public: // Functions
    LProjectCodeLibrary() = delete;

    /** Starts writing the solution of the project at ProjectFile; call Open once it succeeds */
    [[nodiscard]] static TResult<TUniquePtr<MProjectBuildTask>> Start(FStringView EngineDirectory, FStringView ProjectFile);

    /** Opens the solution in the code editor that Settings name; says what opened */
    [[nodiscard]] static TResult<FString> Open(const class MSettingRegistry& Settings, FStringView ProjectFile);
};
