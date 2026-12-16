#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// The contents of the .project file of a project
//
//     [Project]
//     Name = "Sandbox"
//     Id = "d477ab66-4a2a-49ed-8311-c837cbdae3e1"
//     Version = "0.1.0"
//     Description = "A place to try things out."
//     GameSettings = "5b0f8c8e-2f5e-4c4b-9d0a-6c1e9d6a2f10"
//     StartupScene = "0e7c2d51-6a8b-4f1e-9b3c-2d4a5e6f7a8b"
//     InputActions = "9d1c4e70-3b52-4a86-8f0d-5e2b7c6a1f34"
//
// The file is named after the project (Sandbox.project) and is in the root folder of
// the project. FProjects reads, writes and checks it
struct FProjectDescriptor final
{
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

    /** The data file of the game's settings, which the game reads as it starts. Invalid when the project has none */
    FAssetId GameSettings;

    /** The scene that the game starts in, and that the editor opens. Invalid when the project has none */
    FAssetId StartupScene;

    /** The .input file with the player's actions, which are there before the game starts. Invalid when the project has none */
    FAssetId InputActions;
};
