#pragma once

#include "FAssetId.h"
#include "CoreMinimal.h"

// The contents of the .project file of a project
//
//     [Project]
//     Name = "Sandbox"
//     Id = "d477ab66-4a2a-49ed-8311-c837cbdae3e1"
//     Version = "0.1.0"
//     Description = "A place to try things out."
//     StartupData = "5b0f8c8e-2f5e-4c4b-9d0a-6c1e9d6a2f10"
//     StartupScene = "0e7c2d51-6a8b-4f1e-9b3c-2d4a5e6f7a8b"
//
// The file is named after the project (Sandbox.project) and is in the root folder of
// the project
struct FProjectDescriptor final
{
public: // Functions
    /** Reads and validates a .project file */
    [[nodiscard]] static TResult<FProjectDescriptor> Load(FStringView FilePath);

    /** Writes the descriptor, and replaces the file when it exists */
    TResult<void> Save(FStringView FilePath) const;

    /**
     * Checks that Name can name a project. The name becomes a folder, a C++ class prefix
     * and build target names, so it starts with a letter, contains only letters, digits
     * and underscores, has at most 32 characters, and is not a name that the engine build
     * already uses
     */
    [[nodiscard]] static TResult<void> ValidateName(FStringView Name);

public: // Variables
    /** The extension of project files, without the dot */
    static constexpr FStringView FileExtension = "project";

    /** The name of the project, which matches its file name */
    FString Name;

    /** Identifies the project when it is renamed or moved */
    FGuid Id;

    /** The version of the game */
    FString Version = "0.1.0";

    /** A short text for people */
    FString Description;

    /** The data asset that the game reads at startup. Invalid when the project has none */
    FAssetId StartupData;

    /** The scene that the game starts in, and that the editor opens. Invalid when the project has none */
    FAssetId StartupScene;

private:
    /** The longest project name, in characters */
    static constexpr int32 MaxNameLength = 32;
};
