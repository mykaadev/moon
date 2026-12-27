#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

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

    /** The name that players see; empty to use Name */
    FString Title;

    /** The version of the game */
    FString Version = "0.1.0";

    /** A short text for people */
    FString Description;

    /** The picture that is the icon of the game; invalid when the project has none */
    FAssetId Icon;

    /** The data file of the game's settings; invalid when the project has none */
    FAssetId GameSettings;

    /** The scene that the game starts in, and that the editor opens. Invalid when the project has none */
    FAssetId StartupScene;

    /** The scenes that a shared game has; empty for every scene */
    TArray<FAssetId> Scenes;

    /** True when the content of a shared game goes into packed files, and true to encrypt that of the base game */
    bool bPacked = true;
    bool bEncrypted = false;

    /** The .input file with the player's actions; invalid when the project has none */
    FAssetId InputActions;

    /** The name that players see */
    [[nodiscard]] const FString& GetTitle() const { return Title.IsEmpty() ? Name : Title; }

    /** True when a shared game has Scene */
    [[nodiscard]] bool HasScene(const FAssetId& Scene) const { return Scenes.IsEmpty() || Scene == StartupScene || Scenes.Contains(Scene); }
};
