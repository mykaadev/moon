#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// The contents of a project's .project file, named after the project in its root folder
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

    /** The data file of the game's settings; invalid when the project has none */
    FAssetId GameSettings;

    /** The scene that the game starts in, and that the editor opens. Invalid when the project has none */
    FAssetId StartupScene;

    /** The .input file with the player's actions; invalid when the project has none */
    FAssetId InputActions;
};
