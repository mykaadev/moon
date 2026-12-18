#pragma once

#include "CoreMinimal.h"
#include "ProjectBuild/MProjectBuildTask.h"

// Opens a project's code: writes its solution, then opens it in the user's code editor
class FProjectCode final
{
public: // Functions
    FProjectCode() = delete;

    /** Starts writing the solution of the project at ProjectFile; call Open once it succeeds */
    [[nodiscard]] static TResult<TUniquePtr<MProjectBuildTask>> Start(FStringView EngineDirectory, FStringView ProjectFile);

    /** Opens the solution with the program Windows picks, else the folder in VS Code; says what opened */
    [[nodiscard]] static TResult<FString> Open(FStringView ProjectFile);

private: // Functions
    /** The path of VS Code where it is usually installed, empty when it is not there */
    [[nodiscard]] static FString FindVsCode();
};
